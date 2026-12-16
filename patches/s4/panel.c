/* The side panel on a screen shorter than its 1024 lines (a monitor's mode, or the interface size
 * dividing it). The game opens a box above the one before by the height alone, so between 600, 768
 * and 1024 lines it cut the lowest box off. panel_scroll opens all boxes and scrolls everything
 * below the minimap, by a bar beside the column and by the wheel; without it, whole_panel opens
 * only the boxes the screen holds whole. */
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "addr.h"
#include "patchlist.h"

/* the GUI set's format (docs/game-notes.md, GUI sets, dialogs and GUI surfaces) */
#define SET_DIALOGS 4u
#define SET_SIZE 12u
#define SET_OFFSETS 16u
#define DIALOG_X 2u
#define DIALOG_Y 4u
#define DIALOG_W 6u
#define DIALOG_H 8u
#define DIALOG_CONTROLS 12u
#define DIALOG_HEAD 14u
#define CONTROL 36u
#define C_X 2u
#define C_Y 4u
#define C_W 6u
#define C_H 8u
#define C_TYPE 26u
/* control types that take the wheel themselves: slider parts and list rows */
#define C_SLIDER 0x07u
#define C_SLIDER_2 0x10u
#define C_LIST_ROWS 0x13u

/* the bar in GUI lines, and how far a wheel notch and an arrow scroll */
#define BAR_W 20
#define BUTTON_H 16
#define THUMB_MIN 28
#define NOTCH_LINES 40
#define ARROW_LINES 20
/* GuiEngine's 100 ms events before a held arrow or track repeats */
#define REPEAT_AFTER 4

/* panel_scroll as the boxes opened for this map and size: switched in a game, it waits for the
 * next, where GfxEngine makes the surfaces again */
static bool scrolling;

bool panel_scrolling(void) { return scrolling; }

MOD_HOOK(HOOK_PANEL_BOXES)
{
    int h = (int)ECX, fits;
    scrolling = patch_on(P_PANEL_SCROLL);
    if (scrolling && h < PANEL_LAST_BOX_END)
        fits = PANEL_LAST_BOX_END;
    else if (patch_on(P_WHOLE_PANEL))
        fits = h >= PANEL_LAST_BOX_END ? h : h >= PANEL_FIRST_BOX_END ? PANEL_FIRST_BOX_END : PANEL_SHORT_HEIGHT;
    else
        return 0;
    /* the game never closes the small view; GfxEngine would go on drawing it over the map */
    if (fits < PANEL_LAST_BOX_END)
        WD(CAMERA_W, 0);
    ECX = (uint32_t)fits;
    return fits > PANEL_SHORT_HEIGHT ? PANEL_BOXES_MORE : PANEL_BOXES_NONE;
}

static bool in_column(uint32_t type) { return type < 32 && (PANEL_TYPES >> type & 1); }

/* GfxEngine makes a surface only from the class its table names: below 1024x768 the statistics box
 * and the small view's box get none, GuiEngine stops drawing the boxes after them, and without
 * surface 13 the small view is not drawn. With panel_scroll the column's surfaces and that one come
 * in every class, at the largest class's size. */
MOD_REPLACE(FN_GFX_MAKE_GUI_SURFACES)
{
    if (!patch_on(P_PANEL_SCROLL)) {
        MOD_ORIGINAL(FN_GFX_MAKE_GUI_SURFACES);
        return;
    }
    uint32_t table[GFX_GUI_SURFACES * GFX_GUI_SIZE_ENTRY / 4];
    for (uint32_t i = 0; i < GFX_GUI_SURFACES * GFX_GUI_SIZE_ENTRY / 4; i++)
        table[i] = RD(GFX_GUI_SIZES + 4 * i);
    for (uint32_t i = 0; i < GFX_GUI_SURFACES; i++) {
        uint32_t e = GFX_GUI_SIZES + GFX_GUI_SIZE_ENTRY * i;
        if (!in_column(i) && i != GFX_VIEW_SURFACE)
            continue;
        for (uint32_t k = 0; k < GFX_GUI_SIZE_LARGEST; k += 8) {
            WD(e + k, RD(e + GFX_GUI_SIZE_LARGEST));
            WD(e + k + 4, RD(e + GFX_GUI_SIZE_LARGEST + 4));
        }
        WD(e + GFX_GUI_NEEDS, 1);
    }
    MOD_ORIGINAL(FN_GFX_MAKE_GUI_SURFACES);
    for (uint32_t i = 0; i < GFX_GUI_SURFACES * GFX_GUI_SIZE_ENTRY / 4; i++)
        WD(GFX_GUI_SIZES + 4 * i, table[i]);
}

typedef struct {
    int x0, y0, x1, y1;
} Rect;

typedef struct {
    int top, bottom, track_top, track_bottom, thumb_top, thumb_bottom;
} Bar;

enum { HELD_NONE, HELD_UP, HELD_DOWN, HELD_PAGE_UP, HELD_PAGE_DOWN, HELD_THUMB };

static int offset;              /* the lines the column is scrolled by */
static int pointer_shift;       /* what GuiEngine's last pointer was moved by */
static int held, held_ticks, grab_y, grab_offset, last_y;
static int wheel_rest;          /* wheel delta short of a line, times NOTCH_LINES */

static int gui_lines(void)
{
    int w, h;
    video_mode_size(&w, &h);
    return h * 100 / ui_percent();
}

/* 0 in the menus, with the patch off or the column on the screen whole */
static int scroll_max(void)
{
    int m = PANEL_LAST_BOX_END - gui_lines();
    m = scrolling && RD(MAP_HANDLER) && m > 0 ? m : 0;
    if (offset > m)
        offset = m;
    return m;
}

static void scroll_to(int v, int max) { offset = v < 0 ? 0 : v > max ? max : v; }

/* GuiEngine's open dialog of a type in the set, 0 for none, and where the set places it in GUI
 * lines. While a map starts the table still holds the menus' indices for the new set. */
static uint32_t open_dialog(uint32_t type, Rect *r)
{
    uint32_t n = RD(GUI_OPEN_DIALOGS + 4 * type), set = RD(GUI_SET);
    if (!n || !set || n > RD(set + SET_DIALOGS))
        return 0;
    uint32_t at = RD(set + SET_OFFSETS + 4 * (n - 1)), size = RD(set + SET_SIZE);
    if (at + DIALOG_HEAD > size || at + DIALOG_HEAD + CONTROL * RW(set + at + DIALOG_CONTROLS) > size)
        return 0;
    uint32_t d = set + at;
    r->x0 = (int16_t)RW(d + DIALOG_X), r->y0 = (int16_t)RW(d + DIALOG_Y);
    r->x1 = r->x0 + (int16_t)RW(d + DIALOG_W), r->y1 = r->y0 + (int16_t)RW(d + DIALOG_H);
    return d;
}

static bool inside(const Rect *r, int x, int y) { return x >= r->x0 && x < r->x1 && y >= r->y0 && y < r->y1; }

/* a list or its slider of a column's dialog at a point of the column's layout */
static bool list_at(int x, int y)
{
    for (uint32_t t = 0; t < GUI_DIALOG_TYPES; t++) {
        Rect r;
        uint32_t d = in_column(t) ? open_dialog(t, &r) : 0;
        if (!d || !inside(&r, x, y))
            continue;
        for (uint32_t i = 0, n = RW(d + DIALOG_CONTROLS); i < n; i++) {
            uint32_t c = d + DIALOG_HEAD + CONTROL * i, type = RB(c + C_TYPE);
            Rect cr = {r.x0 + (int16_t)RW(c + C_X), r.y0 + (int16_t)RW(c + C_Y), 0, 0};
            cr.x1 = cr.x0 + (int16_t)RW(c + C_W), cr.y1 = cr.y0 + (int16_t)RW(c + C_H);
            if ((type == C_SLIDER || type == C_SLIDER_2 || type == C_LIST_ROWS) && inside(&cr, x, y))
                return true;
        }
    }
    return false;
}

/* Under the minimap's dialog down to the screen's end, or to a window GfxEngine shows beside the
 * column (the message window's envelope); the thumb as long as the share of the column shown. */
static Bar bar_for(int max)
{
    int h = gui_lines();
    Bar b = {PANEL_TOP, h, 0, 0, 0, 0};
    for (uint32_t i = 0; i < GFX_GUI_SURFACES; i++) {
        uint32_t r = GFX_GUI_RECT + GFX_GUI_RECT_SIZE * i;
        int left = (int)RD(r), top = (int)RD(r + 4), right = (int)RD(r + 8);
        if (!in_column(i) && i != GUI_TOOLTIP_SURFACE && RB(GFX_GUI_SHOWN + i) && left < PANEL_W + BAR_W &&
            right > PANEL_W && top > b.top && top < b.bottom)
            b.bottom = top;
    }
    b.track_top = b.top + BUTTON_H, b.track_bottom = b.bottom - BUTTON_H;
    int len = b.track_bottom - b.track_top, thumb = len * (h - PANEL_TOP) / (PANEL_LAST_BOX_END - PANEL_TOP);
    thumb = thumb < THUMB_MIN ? THUMB_MIN : thumb > len ? len : thumb;
    b.thumb_top = b.track_top + (len - thumb) * offset / max;
    b.thumb_bottom = b.thumb_top + thumb;
    return b;
}

/* a point on the column as it is shown: left of the bar, or on one of its dialogs reaching over
 * it (the boxes beside the menu, the wide menus) */
static bool on_column(int x, int y)
{
    if (y < PANEL_TOP || y >= gui_lines())
        return false;
    if (x < PANEL_W)
        return true;
    for (uint32_t t = 0; t < GUI_DIALOG_TYPES; t++) {
        Rect r;
        if (in_column(t) && open_dialog(t, &r) && inside(&r, x, y + offset))
            return true;
    }
    return false;
}

static void step(const Bar *b, int max)
{
    int page = gui_lines() - PANEL_TOP - NOTCH_LINES;
    if (held == HELD_UP)
        scroll_to(offset - ARROW_LINES, max);
    else if (held == HELD_DOWN)
        scroll_to(offset + ARROW_LINES, max);
    /* the track pages until the thumb reaches the pointer */
    else if (held == HELD_PAGE_UP && last_y < b->thumb_top)
        scroll_to(offset - page, max);
    else if (held == HELD_PAGE_DOWN && last_y >= b->thumb_bottom)
        scroll_to(offset + page, max);
}

static void press(const Bar *b, int y, int max)
{
    held_ticks = 0, last_y = y;
    held = y < b->track_top ? HELD_UP : y >= b->track_bottom ? HELD_DOWN : y < b->thumb_top ? HELD_PAGE_UP
         : y >= b->thumb_bottom ? HELD_PAGE_DOWN : HELD_THUMB;
    grab_y = y, grab_offset = offset;
    step(b, max);
}

static void wheel(uint32_t ev, int max)
{
    wheel_rest += (int16_t)(RD(ev + GUI_EV_WPARAM) >> 16) * NOTCH_LINES;
    scroll_to(offset - wheel_rest / 120, max);
    wheel_rest %= 120;
}

/* Over the column the pointer moves into it by the offset; the bar keeps its events from
 * GuiEngine and the map. A press on it holds until the left button is up again, which a move
 * without the button also tells. */
PanelPointer panel_pointer(uint32_t ev, int x, int *y)
{
    uint32_t code = RD(ev);
    int max = scroll_max();
    pointer_shift = 0;
    if (!max) {
        held = HELD_NONE;
        return PANEL_PASS;
    }
    Bar b = bar_for(max);
    if (held) {
        if (code == GUI_EV_LEFT_UP || (code == GUI_EV_MOVE && !(RD(ev + GUI_EV_WPARAM) & MK_LBUTTON))) {
            held = HELD_NONE;
        } else if (code == GUI_EV_MOVE) {
            last_y = *y;
            int room = (b.track_bottom - b.track_top) - (b.thumb_bottom - b.thumb_top);
            if (held == HELD_THUMB && room > 0)
                scroll_to(grab_offset + (*y - grab_y) * max / room, max);
        } else if (code == GUI_EV_TICK && ++held_ticks > REPEAT_AFTER) {
            step(&b, max);
        }
        return PANEL_TAKEN;
    }
    if (on_column(x, *y)) {
        /* GuiEngine takes the wheel on any dialog and does nothing with it */
        if (code == GUI_EV_WHEEL && !list_at(x, *y + offset)) {
            wheel(ev, max);
            return PANEL_TAKEN;
        }
        *y += pointer_shift = offset;
        return PANEL_PASS;
    }
    if (x < PANEL_W || x >= PANEL_W + BAR_W || *y < b.top || *y >= b.bottom)
        return PANEL_PASS;
    if (code == GUI_EV_WHEEL)
        wheel(ev, max);
    else if (code == GUI_EV_LEFT_DOWN)
        press(&b, *y, max);
    return PANEL_TAKEN;
}

int panel_pointer_shift(void) { return pointer_shift; }

int panel_bar_width(void) { return scroll_max() ? BAR_W : 0; }

/* where a line of a dialog of that type is on the screen */
int panel_shown_y(uint32_t type, int y)
{
    return scroll_max() && in_column(type) ? y - offset : y;
}

/* GfxEngine's GUI surfaces moved up and cut, for its blits of one frame */
static struct {
    uint32_t top, dest[4], src[4];
    uint8_t shown;
} kept[GFX_GUI_SURFACES];
static uint32_t moved;

static void move_surface(uint32_t i, int by, int from, int to)
{
    uint32_t r = GFX_GUI_RECT + GFX_GUI_RECT_SIZE * i, d = GFX_GUI_DEST + 16 * i, s = GFX_GUI_SRC + 16 * i;
    moved |= 1u << i;
    kept[i].top = RD(r + 4), kept[i].shown = RB(GFX_GUI_SHOWN + i);
    for (uint32_t k = 0; k < 4; k++)
        kept[i].dest[k] = RD(d + 4 * k), kept[i].src[k] = RD(s + 4 * k);
    int top = (int)RD(r + 4) - by, bottom = (int)RD(r + 12) - by;
    int y0 = top > from ? top : from, y1 = bottom < to ? bottom : to;
    if (y1 <= y0) {
        WB(GFX_GUI_SHOWN + i, 0);
        return;
    }
    /* GfxEngine skips a surface whose top is below the screen */
    WD(r + 4, (uint32_t)y0);
    WD(d + 4, (uint32_t)ui_scaled(y0));
    WD(d + 12, (uint32_t)ui_scaled(y1));
    WD(s + 4, (uint32_t)(y0 - top));
    WD(s + 12, (uint32_t)(y1 - top));
}

/* the column below the minimap, cut to the lines under it; GuiEngine's tooltip, which it puts by
 * the pointer it saw, by as much as that was moved */
void panel_draw_begin(void)
{
    moved = 0;
    if (!scroll_max())
        return;
    int h = gui_lines();
    for (uint32_t i = 0; i < GFX_GUI_SURFACES; i++)
        if (in_column(i) && RB(GFX_GUI_SHOWN + i))
            move_surface(i, offset, PANEL_TOP, h);
    if (pointer_shift && RB(GFX_GUI_SHOWN + GUI_TOOLTIP_SURFACE))
        move_surface(GUI_TOOLTIP_SURFACE, pointer_shift, 0, h);
}

void panel_draw_end(void)
{
    for (uint32_t i = 0; i < GFX_GUI_SURFACES; i++) {
        if (!(moved >> i & 1))
            continue;
        uint32_t d = GFX_GUI_DEST + 16 * i, s = GFX_GUI_SRC + 16 * i;
        WD(GFX_GUI_RECT + GFX_GUI_RECT_SIZE * i + 4, kept[i].top);
        WB(GFX_GUI_SHOWN + i, kept[i].shown);
        for (uint32_t k = 0; k < 4; k++)
            WD(d + 4 * k, kept[i].dest[k]), WD(s + 4 * k, kept[i].src[k]);
    }
    moved = 0;
}

/* The bar's picture in the panel's look: its stone with a gold rim, a dark groove framed in gold,
 * buttons with a gold pyramid and a gold capsule as the thumb. Lengths in GUI lines. */
typedef struct {
    float r, g, b;
} Rgb;

static float clamp01(float t) { return t < 0 ? 0 : t > 1 ? 1 : t; }

static Rgb mix(Rgb a, Rgb b, float t)
{
    t = clamp01(t);
    return (Rgb){a.r + (b.r - a.r) * t, a.g + (b.g - a.g) * t, a.b + (b.b - a.b) * t};
}

static Rgb scale(Rgb a, float k) { return (Rgb){a.r * k, a.g * k, a.b * k}; }

static float lattice(int x, int y)
{
    uint32_t h = (uint32_t)x * 374761393u + (uint32_t)y * 668265263u;
    h = (h ^ h >> 13) * 1274126177u;
    return (float)((h ^ h >> 16) & 0xffff) / 65535.f;
}

static float noise(float x, float y)
{
    int ix = (int)floorf(x), iy = (int)floorf(y);
    float fx = x - (float)ix, fy = y - (float)iy;
    fx = fx * fx * (3 - 2 * fx), fy = fy * fy * (3 - 2 * fy);
    float a = lattice(ix, iy), b = lattice(ix + 1, iy), c = lattice(ix, iy + 1), d = lattice(ix + 1, iy + 1);
    return a + (b - a) * fx + (c - a) * fy + (a - b - c + d) * fx * fy;
}

/* signed distance to a box with round corners */
static float box(float u, float v, float x0, float y0, float x1, float y1, float r)
{
    float dx = fabsf(u - (x0 + x1) / 2) - ((x1 - x0) / 2 - r), dy = fabsf(v - (y0 + y1) / 2) - ((y1 - y0) / 2 - r);
    float ox = dx > 0 ? dx : 0, oy = dy > 0 ? dy : 0;
    return sqrtf(ox * ox + oy * oy) + fminf(fmaxf(dx, dy), 0) - r;
}

/* signed distance to the side of a line through a and b, positive to the right of a to b */
static float side(float u, float v, float ax, float ay, float bx, float by)
{
    float ex = bx - ax, ey = by - ay;
    return ((u - ax) * ey - (v - ay) * ex) / sqrtf(ex * ex + ey * ey);
}

static uint32_t *pic;
static int pic_size, pic_key[7];
static float edge_px;           /* screen pixels per GUI line, for the smoothing of edges */

static Rgb over(Rgb under, Rgb c, float distance) { return mix(under, c, 0.5f - distance * edge_px); }

/* a button's frame, face and pyramid, pointing up or down */
static Rgb button(Rgb c, float u, float v, float y0, bool up, bool pressed)
{
    float y1 = y0 + BUTTON_H - 1, f = up ? v : 2 * y0 + BUTTON_H - 1 - v;
    c = over(c, (Rgb){45, 28, 4}, box(u, v, 1.5f, y0, 15.5f, y1, 1.2f));
    bool lit = (u - 1.5f) + (v - y0) < (15.5f - u) + (y1 - v);
    c = over(c, lit != pressed ? (Rgb){245, 205, 95} : (Rgb){150, 98, 12}, box(u, v, 2.3f, y0 + 0.8f, 14.7f, y1 - 0.8f, 0.8f));
    Rgb face = mix((Rgb){82, 84, 68}, (Rgb){42, 44, 34}, (v - y0) / (BUTTON_H - 1));
    c = over(c, pressed ? scale(face, 0.7f) : face, box(u, v, 3.6f, y0 + 2.1f, 13.4f, y1 - 2.1f, 0.5f));
    /* in the button's own lines, the pyramid's tip at the top */
    float top = y0 + 3.4f + (pressed ? 0.5f : 0), base = y0 + 11.2f + (pressed ? 0.5f : 0);
    float d = fmaxf(f - base, fmaxf(side(u, f, 4.4f, base, 8.5f, top), side(u, f, 8.5f, top, 12.6f, base)));
    Rgb gold = u < 8.5f ? (Rgb){252, 220, 120} : (Rgb){196, 140, 30};
    if (f > base - 1.3f)
        gold = (Rgb){150, 100, 15};
    c = over(c, (Rgb){60, 38, 4}, d - 0.5f);
    return over(c, pressed ? scale(gold, 0.85f) : gold, d + 0.3f);
}

static Rgb thumb(Rgb c, float u, float v, float t0, float t1, bool held_now)
{
    float body = box(u, v, 3.4f, t0 + 2.2f, 13.6f, t1 - 2.2f, 4.6f);
    float knobs = fminf(box(u, v, 6.5f, t0 + 0.2f, 10.5f, t0 + 3, 1.4f), box(u, v, 6.5f, t1 - 3, 10.5f, t1 - 0.2f, 1.4f));
    float d = fminf(body, knobs);
    c = over(c, scale(c, 0.55f), fminf(box(u - 0.7f, v - 0.8f, 3.4f, t0 + 2.2f, 13.6f, t1 - 2.2f, 4.6f), knobs));
    /* a cylinder lit from the upper left, engraved, with a collar near each end */
    float s = (u - 7.6f) / 5.1f, light = clamp01(1 - s * s);
    Rgb gold = mix((Rgb){92, 56, 0}, (Rgb){206, 148, 18}, light * 1.6f);
    gold = mix(gold, (Rgb){255, 228, 120}, (light - 0.75f) * 3);
    float engraving = noise(u * 1.5f + 3, (v - t0) * 1.1f), grain = noise(u * 3.1f, (v - t0) * 3.1f);
    gold = scale(gold, (1 - 0.45f * clamp01((engraving - 0.5f) * 4)) * (0.9f + 0.2f * grain) * (held_now ? 1.1f : 1));
    float collar = fminf(fabsf(v - (t0 + 5)), fabsf(v - (t1 - 5)));
    gold = mix(gold, (Rgb){90, 54, 0}, 1 - collar / 0.7f);
    gold = mix(gold, (Rgb){80, 48, 0}, (d + 1.1f) / 1.1f);
    c = over(c, (Rgb){55, 32, 2}, d);
    return over(c, gold, d + 0.6f);
}

/* the picture for the bar, made again only when it changes; true when it did */
static bool paint(const Bar *b, int w, int h)
{
    int key[7] = {w, h, b->track_top - b->top, b->thumb_top - b->top, b->thumb_bottom - b->top, held, ui_percent()};
    if (pic && !memcmp(key, pic_key, sizeof key))
        return false;
    if (w * h > pic_size) {
        free(pic);
        if (!(pic = malloc((size_t)w * h * 4)))
            fatal("out of memory for the side panel's bar");
        pic_size = w * h;
    }
    memcpy(pic_key, key, sizeof key);
    float len = (float)(b->bottom - b->top), su = (float)BAR_W / (float)w, sv = len / (float)h;
    float t0 = (float)(b->thumb_top - b->top), t1 = (float)(b->thumb_bottom - b->top);
    edge_px = 1 / su;
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++) {
            float u = ((float)x + 0.5f) * su, v = ((float)y + 0.5f) * sv;
            float grain = 0.6f * noise(u * 0.9f, v * 0.9f) + 0.4f * noise(u * 2.3f + 17, v * 2.3f);
            Rgb c = mix((Rgb){72, 52, 28}, (Rgb){158, 128, 86}, grain);
            /* the gold rim at the right, as the panel's own edge */
            c = over(c, mix((Rgb){247, 186, 16}, (Rgb){150, 90, 8}, fabsf(u - 18.1f) / 1.1f), box(u, v, 17, -1, 19.2f, len + 1, 0));
            c = over(c, (Rgb){60, 36, 6}, 19.2f - u);
            /* the groove under the thumb, framed in gold */
            float g0 = BUTTON_H - 1.0f, g1 = len - BUTTON_H + 1;
            c = over(c, (Rgb){50, 30, 5}, box(u, v, 2.8f, g0, 14.2f, g1, 0.8f));
            c = over(c, u < 8.5f ? (Rgb){230, 175, 50} : (Rgb){160, 105, 15}, box(u, v, 3.4f, g0, 13.6f, g1, 0.6f));
            Rgb groove = mix((Rgb){20, 20, 18}, (Rgb){46, 46, 42}, fminf((u - 4.4f) / 1.2f, (v - g0) / 1.5f));
            c = over(c, groove, box(u, v, 4.4f, g0, 12.6f, g1, 0.4f));
            c = thumb(c, u, v, t0, t1, held == HELD_THUMB);
            c = button(c, u, v, 0, true, held == HELD_UP);
            c = button(c, u, v, len - BUTTON_H, false, held == HELD_DOWN);
            pic[y * w + x] = (uint32_t)lroundf(clamp01(c.r / 255) * 255) | (uint32_t)lroundf(clamp01(c.g / 255) * 255) << 8 |
                             (uint32_t)lroundf(clamp01(c.b / 255) * 255) << 16 | 0xff000000u;
        }
    return true;
}

/* drawn before the GUI, so the column's dialogs that reach over it (the boxes beside the menu,
 * the wide menus) and the message window stay on top */
void panel_draw_bar(void)
{
    int max = scroll_max();
    uint32_t engine = RD(GFX_ENGINE), wrap = engine ? RD(engine + GFX_ENGINE_BACK) : 0, back;
    if (!max || !wrap || !(back = RD(wrap + GFX_WRAPPED_SURFACE)))
        return;
    Bar b = bar_for(max);
    int x = ui_scaled(PANEL_W), y = ui_scaled(b.top), w = ui_scaled(PANEL_W + BAR_W) - x, h = ui_scaled(b.bottom) - y;
    if (w > 0 && h > 0)
        ddraw_overlay(back, x, y, w, h, pic, paint(&b, w, h));
}

/* The small view moves with its box and is cut to the screen for one frame: a blit off it makes
 * GfxEngine start again every frame. */
static uint32_t view_y, view_w, view_h;

void panel_view_begin(void)
{
    if (!scrolling)
        return;
    view_y = RD(CAMERA_Y), view_w = RD(CAMERA_W), view_h = RD(CAMERA_H);
    int y = (int)view_y - (scroll_max() ? ui_scaled(offset) : 0), h = (int)view_h;
    int top = scroll_max() ? ui_scaled(PANEL_TOP) : 0, bottom = (int)RD(GFX_SCREEN_H);
    if (y + h > bottom)
        h = bottom - y;
    WD(CAMERA_Y, (uint32_t)y);
    WD(CAMERA_H, (uint32_t)(h > 0 ? h : 0));
    if (h <= 0 || y < top)
        WD(CAMERA_W, 0);
}

void panel_view_end(void)
{
    if (!scrolling)
        return;
    WD(CAMERA_Y, view_y);
    WD(CAMERA_W, view_w);
    WD(CAMERA_H, view_h);
}

/* A point of the frame on the game's GUI, where a touch drag holds the left button: the menus, a
 * shown GUI surface but the tooltip, the scrolling column and its bar */
static bool gui_at(int x, int y)
{
    if (!RD(MAP_HANDLER))
        return true;
    x = x * 100 / ui_percent(), y = y * 100 / ui_percent();
    if (scroll_max() && x < PANEL_W + BAR_W && y < gui_lines())
        return true;
    for (uint32_t i = 0; i < GFX_GUI_SURFACES; i++) {
        uint32_t r = GFX_GUI_RECT + GFX_GUI_RECT_SIZE * i;
        if (i != GUI_TOOLTIP_SURFACE && RB(GFX_GUI_SHOWN + i) && x >= (int)RD(r) && y >= (int)RD(r + 4) &&
            x < (int)RD(r + 8) && y < (int)RD(r + 12))
            return true;
    }
    return false;
}

static void init(void) { video_gui_test(gui_at); }

MOD("whole_panel", init);
