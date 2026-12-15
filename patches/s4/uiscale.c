/* ui_scale: the in-game GUI enlarged, the map at the screen's own size. GuiEngine lays out and
 * hit-tests a screen smaller by the scale; GfxEngine enlarges its rectangles as it blits them. */
#include "addr.h"
#include "patchlist.h"

/* the smallest screen the game's GUI is laid out for */
#define GUI_MIN_W 800
#define GUI_MIN_H 600

static int left_border = -1;    /* as GuiEngine asked for it */

int ui_percent_for(int w, int h)
{
    int want = settings_get(SET_UI_SCALE, DEFAULT_UI_SCALE);
    int most = w * 100 / GUI_MIN_W < h * 100 / GUI_MIN_H ? w * 100 / GUI_MIN_W : h * 100 / GUI_MIN_H;
    want = want < most ? want : most;
    return want > 100 ? want : 100;
}

int ui_percent(void)
{
    int w, h;
    video_mode_size(&w, &h);
    return ui_percent_for(w, h);
}

int ui_scaled(int v) { return (int)((int64_t)v * ui_percent() / 100); }

static int logical(int v) { return (int)((int64_t)v * 100 / ui_percent()); }

static uint32_t screen_w, screen_h;

/* GfxEngine's screen as GuiEngine lays it out, until output_screen() */
static void gui_screen(void)
{
    screen_w = RD(GFX_SCREEN_W), screen_h = RD(GFX_SCREEN_H);
    WD(GFX_SCREEN_W, (uint32_t)logical((int)screen_w));
    WD(GFX_SCREEN_H, (uint32_t)logical((int)screen_h));
}

static void output_screen(void)
{
    WD(GFX_SCREEN_W, screen_w);
    WD(GFX_SCREEN_H, screen_h);
}

/* a surface that starts below or right of that screen must not be blitted: its clipped
 * rectangle is empty, and a failed blit makes GfxEngine start again every frame */
MOD_REPLACE(FN_GFX_DRAW_GUI)
{
    panel_draw_bar();
    gui_screen();
    panel_draw_begin();
    MOD_ORIGINAL(FN_GFX_DRAW_GUI);
    panel_draw_end();
    output_screen();
}

/* GfxEngine clips a GUI surface to the screen: clip to the GUI's smaller one, then enlarge */
MOD_REPLACE(FN_GFX_CLIP_GUI_SURFACE)
{
    uint32_t id = ARG(0);
    gui_screen();
    MOD_ORIGINAL(FN_GFX_CLIP_GUI_SURFACE);
    output_screen();
    if (id >= GFX_GUI_SURFACES)
        return;
    for (uint32_t i = 0; i < 4; i++) {
        uint32_t at = GFX_GUI_DEST + 16 * id + 4 * i;
        WD(at, (uint32_t)ui_scaled((int)RD(at)));
    }
}

/* the map starts where the enlarged side panel ends; with map_under_panel at the left edge,
 * under the panel and below its last box as in the History Edition. GfxEngine reads this one
 * border for drawing and for every point of the map, so the map handler follows. */
static uint32_t map_left(int border)
{
    return patch_on(P_MAP_UNDER_PANEL) ? 0 : (uint32_t)ui_scaled(border + panel_bar_width());
}

/* The small view is drawn into the surface that keeps the landscape between frames, at its place
 * under the panel's last box, and scrolling moves that surface: with the map under the panel the
 * view would be dragged into the map. Its rectangle is set aside first and put back after the
 * frame. */
MOD_REPLACE(FN_GFX_SET_VIEWPORT)
{
    int w = (int)ARG(2), h = (int)ARG(3);
    if (patch_on(P_MAP_UNDER_PANEL) && (w < (int)RD(GFX_SCREEN_W) || h < (int)RD(GFX_SCREEN_H)))
        ddraw_keep_rect(RD(RD(RD(GFX_ENGINE) + GFX_ENGINE_SCENE) + GFX_WRAPPED_SURFACE), (int)ARG(0), (int)ARG(1), w, h);
    MOD_ORIGINAL(FN_GFX_SET_VIEWPORT);
}

/* the minimap's picture is a blit of its own, its rectangle set once at the program's start */
MOD_REPLACE(FN_GFX_RENDER_FRAME)
{
    int x = (int)RD(GFX_MINIMAP_CORNER), y = (int)RD(GFX_MINIMAP_CORNER + 4);
    WD(GFX_MINIMAP_RECT, (uint32_t)ui_scaled(x));
    WD(GFX_MINIMAP_RECT + 4, (uint32_t)ui_scaled(y));
    WD(GFX_MINIMAP_RECT + 8, (uint32_t)ui_scaled(x + MINIMAP_W));
    WD(GFX_MINIMAP_RECT + 12, (uint32_t)ui_scaled(y + MINIMAP_H));
    /* a size change may change the scale and the switch may change in the game; GuiEngine sets
     * the border only with a new set */
    if (left_border >= 0)
        WD(GFX_LEFT_BORDER, map_left(left_border));
    panel_view_begin();
    MOD_ORIGINAL(FN_GFX_RENDER_FRAME);
    panel_view_end();
    ddraw_put_back_rect();
}

MOD_REPLACE(FN_GFX_LEFT_BORDER)
{
    left_border = (int)ARG(1);
    WD(ESP + 8, map_left(left_border));
    MOD_ORIGINAL(FN_GFX_LEFT_BORDER);
}

static bool from_gui_engine(void)
{
    return RD(ESP) >= GUI_ENGINE_BASE && RD(ESP) < GUI_ENGINE_END;
}

/* GuiEngine asks for the screen to keep its tooltips on it */
MOD_REPLACE(FN_GFX_OUTPUT_WIDTH)
{
    bool gui = from_gui_engine();
    MOD_ORIGINAL(FN_GFX_OUTPUT_WIDTH);
    if (gui)
        EAX = (uint32_t)logical((int)EAX);
}

/* with the pointer moved into the scrolled side panel, as much more: panel.c moves the tooltip
 * back up by that */
MOD_REPLACE(FN_GFX_OUTPUT_HEIGHT)
{
    bool gui = from_gui_engine();
    MOD_ORIGINAL(FN_GFX_OUTPUT_HEIGHT);
    if (gui)
        EAX = (uint32_t)(logical((int)EAX) + panel_pointer_shift());
}

/* GuiEngine sees the pointer on its own screen, in the scrolled side panel where its dialogs
 * are (panel.c); the event is shared with the map's handler, which needs it as it was and gets it
 * only when GuiEngine returns false. GuiEngine's own move after opening a dialog (0x18803c36)
 * has the pointer it already got, moved into the panel. */
MOD_REPLACE(FN_GUI_EVENT)
{
    uint32_t ev = ARG(0), code = RD(ev), pos = RD(ev + GUI_EV_POINTER);
    bool pointer = code == GUI_EV_MOVE || (code >= GUI_EV_LEFT_DOWN && code <= GUI_EV_RIGHT_UP) ||
                   code == GUI_EV_WHEEL || code == GUI_EV_TICK;
    if (!pointer || (panel_scrolling() && from_gui_engine())) {
        MOD_ORIGINAL(FN_GUI_EVENT);
        return;
    }
    int x = logical((int16_t)pos), y = logical((int16_t)(pos >> 16));
    if (panel_pointer(ev, x, &y) == PANEL_TAKEN)
        MOD_RETURN(4, 1);
    WD(ev + GUI_EV_POINTER, (uint32_t)(uint16_t)x | (uint32_t)(uint16_t)y << 16);
    MOD_ORIGINAL(FN_GUI_EVENT);
    WD(ev + GUI_EV_POINTER, pos);
}

/* the map's handler reads the minimap's part of the enlarged panel itself */
MOD_REPLACE(FN_MINIMAP_POINT)
{
    uint32_t at = ARG(0), x = RD(at), y = RD(at + 4);
    WD(at, (uint32_t)logical((int)x));
    WD(at + 4, (uint32_t)logical((int)y));
    MOD_ORIGINAL(FN_MINIMAP_POINT);
    WD(at, x);
    WD(at + 4, y);
}

/* the game's own GUI places its boxes and the message window: on GuiEngine's screen too */
MOD_REPLACE(FN_GAME_GUI_EVENT)
{
    uint32_t ev = ARG(1);
    if (RD(ev + 4) != EVENT_SCREEN_SIZE) {
        MOD_ORIGINAL(FN_GAME_GUI_EVENT);
        return;
    }
    uint32_t rect = RD(ev + 8), right = RD(rect + 8), bottom = RD(rect + 12);
    int percent = ui_percent_for((int)right, (int)bottom);
    WD(rect + 8, (uint32_t)((int64_t)right * 100 / percent));
    WD(rect + 12, (uint32_t)((int64_t)bottom * 100 / percent));
    MOD_ORIGINAL(FN_GAME_GUI_EVENT);
    WD(rect + 8, right);
    WD(rect + 12, bottom);
}

MOD("ui_scale", NULL);
