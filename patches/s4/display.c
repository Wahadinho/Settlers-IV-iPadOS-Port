/* modern_display, always on: the rebuilt graphics panel and the size the player chose from the
 * monitor's modes, which GfxEngine's mode 3 becomes (without a choice the monitor's own mode,
 * or 1280x1024 when SDL is not running). */
#include <stdio.h>
#include <string.h>

#include "addr.h"
#include "patchlist.h"

MOD_HOOK(HOOK_GFX_MODE_SIZE)
{
    int w = settings_get(SET_DISPLAY_WIDTH, 0), h = settings_get(SET_DISPLAY_HEIGHT, 0);
    /* the runtime's DirectDraw takes modes up to 4096 lines and columns */
    if (RD(ESI + RENDER_CONFIG_MODE) != MODE_FOR_CHOSEN_SIZE)
        return 0;
    if (w < 640 || h < 480 || w > 4096 || h > 4096) {
        /* no size chosen: the monitor's own mode (runtime/video.c) */
        if (!video_desktop_size(&w, &h))
            return 0;
    }
    EBP = (uint32_t)w;
    EBX = (uint32_t)h;
    return 0;
}

/* a new data folder gets mode 3, the monitor's own, where the game's 800x600 would stay until
 * the player chose a size; a saved Screenmode still overrides it */
MOD_REPLACE(FN_SCREENMODE_DEFAULT)
{
    MOD_ORIGINAL(FN_SCREENMODE_DEFAULT);
    WD(SCREENMODE, MODE_FOR_CHOSEN_SIZE);
}

/* The GUI set's format (docs/game-notes.md, Graphics options) */
#define SET_DIALOGS 4u                  /* dword: how many */
#define SET_SIZE 12u
#define SET_OFFSETS 16u                 /* a dword per dialog, from the set's start */
#define DIALOG_TYPE 0u                  /* words: the type is also its GUI surface's number */
#define DIALOG_X 2u
#define DIALOG_Y 4u
#define DIALOG_W 6u
#define DIALOG_H 8u
#define DIALOG_PIC 10u
#define DIALOG_CONTROLS 12u
#define DIALOG_FLAGS 14u                /* overlaps the first control's record */
#define DIALOG_PLAIN 2u                 /* a plain fill instead of the background picture */
#define DIALOG_HEAD 14u
#define CONTROL 36u
#define C_X 2u
#define C_Y 4u
#define C_W 6u
#define C_H 8u
#define C_PIC 10u
#define C_ID 12u
#define C_PIC_PRESSED 16u
#define C_TIP 22u
#define C_TIP_EXT 24u
#define C_TYPE 26u                      /* byte */
#define C_GROUP 30u                     /* word, the radio group */
#define C_DIALOG 33u                    /* byte, the index of its dialog */
#define TYPE_BUTTON 0x00u
#define TYPE_RADIO 0x02u
#define TYPE_TEXT 0x04u
#define TYPE_PICTURE 0x06u

/* Above 1024 lines the side panel's last box (the small view's) grows to the screen's bottom
 * (owner, 2026-12-07): its frame's sides go on down, its bottom edge moves to the bottom, and
 * the small view is as much taller. GuiEngine draws a picture only at its own size or smaller,
 * so the box keeps its dialog and picture, a filler dialog below it has a plain background,
 * and both get their rows from the box's picture once GuiEngine drew the box. */
#define FILL_LAST_LINE 4096             /* the runtime's DirectDraw takes up to 4096 lines */
#define FILL_BYTES (DIALOG_HEAD + 2)
static uint32_t filler, filler_set, filler_index, filler_type, column_end_index, pitch_word;
static uint32_t end_box, end_type;      /* the box that grows, in the patch's set */
/* the box's rows as GuiEngine drew them from its picture, for both surfaces */
#define BOX_ROWS_MAX 512
#define BOX_ROW_BYTES 1024
static uint8_t box_rows[BOX_ROWS_MAX][BOX_ROW_BYTES];
static uint32_t box_saved_rows;
/* the small view as the game asked for it: on, x, y, width, height */
static uint32_t camera_args[5];
static bool camera_known, composing;
/* GuiEngine reads the set this patch hands it until the next one (it keeps no copy); the one
 * before is freed once GuiEngine has moved on */
static uint32_t set_copy, old_copy;

/* the controls the panel gains, as offsets from the first free id */
enum { NEW_UP, NEW_DOWN, NEW_RADIO_WINDOW, NEW_LABEL_WINDOW, NEW_APPLY, NEW_LABEL_APPLY, NEW_COUNT };
static uint32_t new_first;              /* 0 until a set was rebuilt */

/* Where every control goes (x, y, width; -1 keeps it): resolutions with arrows, display
 * mode, renderer with texture quality and filtering, Apply (owner, 2026-12-07) */
static const struct {
    uint16_t id;
    int16_t x, y, w;
} layout[] = {
    {GFX_TITLE_RES, 25, 4, -1},
    {GFX_RADIO_ROW1, 30, 27, -1},
    {GFX_RADIO_ROW1 + 1, 30, 46, -1},
    {GFX_RADIO_ROW1 + 2, 30, 65, -1},
    {GFX_LABEL_ROW1, 55, 26, 105},
    {GFX_LABEL_ROW1 + 1, 55, 45, 105},
    {GFX_LABEL_ROW1 + 2, 55, 64, 105},
    {GFX_LINE_UPPER, 15, 86, -1},
    {GFX_TITLE_LSC, 25, 91, -1},
    {GFX_RADIO_LSC_SW, 30, 114, -1},
    {GFX_LABEL_LSC_SW, 55, 113, 140},
    {GFX_RADIO_LSC_HW, 30, 133, -1},
    {GFX_LABEL_LSC_HW, 55, 132, 140},
    {GFX_LINE_LOWER, 15, 173, -1},
    {GFX_TITLE_OBJ, 25, 178, -1},
    {GFX_RADIO_OBJ_HW, 30, 201, -1},
    {GFX_LABEL_OBJ_HW, 55, 200, 140},
    {GFX_RADIO_OBJ_SW, 30, 220, -1},
    {GFX_LABEL_OBJ_SW, 55, 219, 140},
    {GFX_TREE_TEX, 36, 237, -1},
    {GFX_LABEL_TEX, 60, 240, 140},
    {GFX_RADIO_TEX_LOW, 60, 261, -1},
    {GFX_LABEL_TEX_LOW, 80, 260, 45},
    {GFX_RADIO_TEX_HIGH, 128, 261, -1},
    {GFX_LABEL_TEX_HIGH, 148, 260, 50},
    {GFX_TREE_FILTER, 36, 278, -1},
    {GFX_CHECK_FILTER, 60, 282, -1},
    {GFX_LABEL_FILTER, 80, 283, 120},
};

static uint32_t control_of(uint32_t dialog, uint32_t id)
{
    uint32_t n = RW(dialog + DIALOG_CONTROLS);
    for (uint32_t k = 0; k < n; k++)
        if (RW(dialog + DIALOG_HEAD + k * CONTROL + C_ID) == id)
            return dialog + DIALOG_HEAD + k * CONTROL;
    return 0;
}

static bool id_used(uint32_t set, uint32_t id)
{
    for (uint32_t i = 0; i < RD(set + SET_DIALOGS); i++)
        if (control_of(set + RD(set + SET_OFFSETS + 4 * i), id))
            return true;
    return false;
}

/* a control of the panel made from one of its own */
static void add_control(uint32_t at, uint32_t from, uint32_t id, uint8_t type, int x, int y, int w, int h, uint32_t pic,
                        uint32_t pressed)
{
    memcpy(MEM_PTR(at), MEM_PTR(from), CONTROL);
    WW(at + C_ID, id);
    WB(at + C_TYPE, type);
    WW(at + C_X, x);
    WW(at + C_Y, y);
    WW(at + C_W, w);
    WW(at + C_H, h);
    WW(at + C_TIP, 0xffff);
    WW(at + C_TIP_EXT, 0xffff);
    if (type != TYPE_RADIO)
        WW(at + C_GROUP, 0);
    if (pic) {
        WW(at + C_PIC, pic);
        WW(at + C_PIC_PRESSED, pressed);
    }
}

/* the screen's height as GuiEngine lays it out (uiscale.c) */
static int gui_height(void)
{
    int w, h;
    video_mode_size(&w, &h);
    return h * 100 / ui_percent();
}

/* the lines of a view at y that the screen holds */
static uint32_t on_screen(uint32_t y, uint32_t h)
{
    uint32_t gh = (uint32_t)gui_height();
    return y >= gh ? 0 : y + h > gh ? gh - y : h;
}

/* the lines the screen has below the column, 0 at 1024 lines and less */
static int below_column(int screen_h)
{
    int rows = screen_h - (int)RW(filler + DIALOG_Y), most = FILL_LAST_LINE - (int)RW(filler + DIALOG_Y);
    return rows < 0 ? 0 : rows > most ? most : rows;
}

/* The filler as high as the screen leaves below the column; with nothing left a line of it,
 * off the screen */
static void fit_filler(int screen_h)
{
    if (!filler)
        return;
    int rows = below_column(screen_h);
    WW(filler + DIALOG_H, rows > 0 ? (uint32_t)rows : 1);
}

/* The set as the game loaded it, or a copy with the panel rebuilt (more controls in dialog
 * 0x24, the dialogs after it moved by as much) and the filler as one more dialog at the end. */
static uint32_t rebuild_set(uint32_t set)
{
    uint32_t count = RD(set + SET_DIALOGS), size = RD(set + SET_SIZE), panel = 0;
    for (uint32_t i = 0; i < count && !panel; i++)
        if (control_of(set + RD(set + SET_OFFSETS + 4 * i), GFX_TITLE_RES))
            panel = set + RD(set + SET_OFFSETS + 4 * i);
    if (!panel)
        return set;
    for (new_first = 0x480; new_first < 0xfff0; new_first++) {
        uint32_t k = 0;
        while (k < NEW_COUNT && !id_used(set, new_first + k))
            k++;
        if (k == NEW_COUNT)
            break;
    }
    /* the column: the boxes as wide as the panel at the left edge; the lowest is the box that
     * grows, its end the line the filler starts at; the filler's type is one no dialog has */
    uint32_t column_w = RW(panel + DIALOG_W), box = 0, column_end = 0, types_used = 0;
    for (uint32_t i = 0; i < count; i++) {
        uint32_t d = set + RD(set + SET_OFFSETS + 4 * i);
        types_used |= RW(d + DIALOG_TYPE) < 32 ? 1u << RW(d + DIALOG_TYPE) : 0;
        if (RW(d + DIALOG_X) || RW(d + DIALOG_W) != column_w)
            continue;
        if (RW(d + DIALOG_Y) + RW(d + DIALOG_H) > column_end) {
            column_end = RW(d + DIALOG_Y) + RW(d + DIALOG_H);
            column_end_index = i;
            box = d;
        }
    }
    uint32_t fill_type = 0;
    while (fill_type < GUI_SURFACES && (types_used >> fill_type & 1))
        fill_type++;
    bool can_fill = fill_type < GUI_SURFACES && box && column_end < FILL_LAST_LINE && RW(box + DIALOG_H) <= BOX_ROWS_MAX &&
                    column_w * 2 <= BOX_ROW_BYTES;
    uint32_t fill = can_fill ? FILL_BYTES : 0, slot = fill ? 4 : 0;

    uint32_t n = RW(panel + DIALOG_CONTROLS), end = panel + DIALOG_HEAD + n * CONTROL - set;
    uint32_t table = SET_OFFSETS + 4 * count, extra = NEW_COUNT * CONTROL;
    uint32_t copy = guest_alloc(size + slot + extra + fill);
    if (old_copy && RD(GUI_SET) != old_copy)
        guest_free(old_copy);
    old_copy = set_copy;
    set_copy = copy;
    memcpy(MEM_PTR(copy), MEM_PTR(set), table);
    memcpy(MEM_PTR(copy) + table + slot, MEM_PTR(set) + table, end - table);
    memcpy(MEM_PTR(copy) + end + slot + extra, MEM_PTR(set) + end, size - end);
    WD(copy + SET_SIZE, size + slot + extra + fill);
    for (uint32_t i = 0; i < count; i++) {
        uint32_t o = RD(copy + SET_OFFSETS + 4 * i);
        WD(copy + SET_OFFSETS + 4 * i, o + slot + (o >= end ? extra : 0));
    }
    panel += copy - set + slot;
    WW(panel + DIALOG_CONTROLS, n + NEW_COUNT);
    for (size_t i = 0; i < sizeof layout / sizeof *layout; i++) {
        uint32_t c = control_of(panel, layout[i].id);
        if (!c)
            continue;
        WW(c + C_X, layout[i].x);
        WW(c + C_Y, layout[i].y);
        if (layout[i].w >= 0)
            WW(c + C_W, layout[i].w);
    }
    /* the game's tooltips of these name what they did before */
    static const uint16_t new_meaning[] = {GFX_RADIO_ROW1, GFX_RADIO_ROW1 + 1, GFX_RADIO_ROW1 + 2, GFX_RADIO_LSC_SW,
                                           GFX_RADIO_LSC_HW, GFX_RADIO_OBJ_SW, GFX_RADIO_OBJ_HW};
    for (size_t i = 0; i < sizeof new_meaning / sizeof *new_meaning; i++) {
        uint32_t c = control_of(panel, new_meaning[i]);
        if (c) {
            WW(c + C_TIP, 0xffff);
            WW(c + C_TIP_EXT, 0xffff);
        }
    }
    uint32_t radio = control_of(panel, GFX_RADIO_LSC_HW), label = control_of(panel, GFX_LABEL_LSC_HW);
    uint32_t at = copy + end + slot;
    add_control(at, radio, new_first + NEW_UP, TYPE_BUTTON, 170, 26, 24, 24, PIC_ARROW_UP, PIC_ARROW_UP_PRESSED);
    add_control(at + CONTROL, radio, new_first + NEW_DOWN, TYPE_BUTTON, 170, 66, 24, 24, PIC_ARROW_DOWN,
                PIC_ARROW_DOWN_PRESSED);
    add_control(at + 2 * CONTROL, radio, new_first + NEW_RADIO_WINDOW, TYPE_RADIO, 30, 152, 17, 17, 0, 0);
    add_control(at + 3 * CONTROL, label, new_first + NEW_LABEL_WINDOW, TYPE_TEXT, 55, 151, 140, 20, 0, 0);
    add_control(at + 4 * CONTROL, radio, new_first + NEW_APPLY, TYPE_BUTTON, 30, 307, 30, 30, PIC_THUMB_UP,
                PIC_THUMB_UP_PRESSED);
    add_control(at + 5 * CONTROL, label, new_first + NEW_LABEL_APPLY, TYPE_TEXT, 66, 312, 140, 20, 0, 0);

    filler = 0;
    if (!fill)
        return copy;
    end_box = box + (copy - set) + slot + (box - set >= end ? extra : 0);
    end_type = RW(end_box + DIALOG_TYPE);
    box_saved_rows = 0;
    camera_known = false;
    filler = copy + size + slot + extra;
    filler_set = copy;
    filler_index = count;
    filler_type = fill_type;
    WD(copy + SET_DIALOGS, count + 1);
    WD(copy + SET_OFFSETS + 4 * count, filler - copy);
    memset(MEM_PTR(filler), 0, fill);
    WW(filler + DIALOG_TYPE, fill_type);
    WW(filler + DIALOG_Y, column_end);
    WW(filler + DIALOG_W, column_w);
    WW(filler + DIALOG_PIC, RW(end_box + DIALOG_PIC));
    WW(filler + DIALOG_FLAGS, DIALOG_PLAIN);
    if (!pitch_word)
        pitch_word = guest_alloc(4);
    fit_filler(FILL_LAST_LINE);
    return copy;
}

MOD_HOOK(HOOK_GUI_SET_LOADED)
{
    EDX = rebuild_set(EDX);
    return 0;
}

/* The panel's choice: three of the sizes visible from top, the one chosen, the display mode.
 * Size and display mode wait for Apply (owner, 2026-12-07). */
#define ROWS 3
#define MAX_SIZES 64
static int sizes[MAX_SIZES][2], nsizes, top, chosen, chosen_mode;
enum { TEXT_ROW1, TEXT_DISPLAY = ROWS, TEXT_FULLSCREEN, TEXT_BORDERLESS, TEXT_WINDOW, TEXT_RENDERER, TEXT_CARD, TEXT_APPLY,
       TEXT_COUNT };
#define TEXT_ROOM 64u
static uint32_t texts;                  /* guest memory for the labels */

/* The labels whose meaning changed, in the game's languages (GAME_LANGUAGE; English for any
 * other), in its fonts' code pages: 1250 for Polish, Hungarian and Czech, 1251 for Russian,
 * 1252 for the rest. The game's own texts have none of these words (its "Graphics" is the
 * credits' heading for the artists). */
enum { L_DISPLAY, L_FULLSCREEN, L_BORDERLESS, L_WINDOW, L_GRAPHICS, L_CARD, L_APPLY, L_COUNT };
static const struct {
    uint32_t language;
    const char *text[L_COUNT];
} labels[] = {
    {0, {"Display", "Fullscreen", "Borderless", "Window", "Graphics", "Graphics card", "Apply"}},
    {1, {"Anzeige", "Vollbild", "Randlos", "Fenster", "Grafik", "Grafikkarte", "\xdc" "bernehmen"}},
    {2, {"Affichage", "Plein \xe9" "cran", "Sans bordure", "Fen\xea" "tre", "Graphismes", "Carte graphique", "Appliquer"}},
    {3, {"Pantalla", "Pantalla completa", "Sin bordes", "Ventana", "Gr\xe1" "ficos", "Tarjeta gr\xe1" "fica", "Aplicar"}},
    {4, {"Schermo", "Schermo intero", "Senza bordi", "Finestra", "Grafica", "Scheda grafica", "Applica"}},
    {5, {"Ekran", "Pe\xb3" "ny ekran", "Bez ramki", "Okno", "Grafika", "Karta graficzna", "Zastosuj"}},
    {8, {"Visning", "Helsk\xe4" "rm", "Kantl\xf6" "s", "F\xf6" "nster", "Grafik", "Grafikkort", "Verkst\xe4" "ll"}},
    {9, {"Visning", "Fuld sk\xe6" "rm", "Uden kant", "Vindue", "Grafik", "Grafikkort", "Anvend"}},
    {10, {"Visning", "Fullskjerm", "Uten ramme", "Vindu", "Grafikk", "Skjermkort", "Bruk"}},
    {11, {"Megjelen\xed" "t\xe9" "s", "Teljes k\xe9" "perny\xf5", "Keret n\xe9" "lk\xfc" "l", "Ablak", "Grafika",
          "Videok\xe1" "rtya", "Alkalmaz"}},
    {13, {"Zobrazen\xed", "Cel\xe1" " obrazovka", "Bez okraj\xf9", "Okno", "Grafika", "Grafick\xe1" " karta",
          "Pou\x9e\xed" "t"}},
    {14, {"N\xe4" "ytt\xf6", "Koko n\xe4" "ytt\xf6", "Reunaton", "Ikkuna", "Grafiikka", "N\xe4" "yt\xf6" "nohjain",
          "K\xe4" "yt\xe4"}},
    {16, {"\xdd\xea\xf0\xe0\xed", "\xcf\xee\xeb\xed\xfb\xe9 \xfd\xea\xf0\xe0\xed", "\xc1\xe5\xe7 \xf0\xe0\xec\xea\xe8",
          "\xce\xea\xed\xee", "\xc3\xf0\xe0\xf4\xe8\xea\xe0", "\xc2\xe8\xe4\xe5\xee\xea\xe0\xf0\xf2\xe0",
          "\xcf\xf0\xe8\xec\xe5\xed\xe8\xf2\xfc"}},
};

static const char *label(int which)
{
    for (size_t i = 0; i < sizeof labels / sizeof *labels; i++)
        if (labels[i].language == RD(GAME_LANGUAGE))
            return labels[i].text[which];
    return labels[0].text[which];
}

/* IGuiEngine::<method>(this, dialog 0x24, control[, value]) */
static void gui(uint32_t import, uint32_t control, bool with_value, uint32_t value)
{
    if (with_value)
        PUSH32(value);
    PUSH32(control);
    PUSH32(GFX_PANEL);
    PUSH32(RD(GUI_OBJECT));
    guest_call(RD(import));
}

static void enable(uint32_t control, bool on) { gui(IMP_GUI_ENABLE, control, true, on); }

/* texts in the game's Windows-1252 */
static void set_text(uint32_t control, int slot, const char *text)
{
    uint32_t p = texts + slot * TEXT_ROOM;
    snprintf((char *)MEM_PTR(p), TEXT_ROOM, "%s", text);
    gui(IMP_GUI_SET_TEXT, control, true, p);
}

static void read_choice(void)
{
    static const int game_sizes[4][2] = {{800, 600}, {800, 600}, {1024, 768}, {1280, 1024}};
    nsizes = video_display_modes(sizes, MAX_SIZES);
    int w = settings_get(SET_DISPLAY_WIDTH, 0), h = settings_get(SET_DISPLAY_HEIGHT, 0);
    if (w <= 0 || h <= 0) {
        /* no size chosen: the monitor's own mode, as a game runs (runtime/video.c) */
        if (!video_desktop_size(&w, &h)) {
            uint32_t m = RD(RD(PANEL_OPTIONS) + OPT_MODE);
            m = m >= 1 && m <= 3 ? m : 1;
            w = game_sizes[m][0];
            h = game_sizes[m][1];
        }
    }
    chosen = 0;
    for (int i = 0; i < nsizes; i++)
        if (sizes[i][0] == w && sizes[i][1] == h)
            chosen = i;
    top = chosen > 0 ? chosen - 1 : 0;
    if (top > nsizes - ROWS)
        top = nsizes > ROWS ? nsizes - ROWS : 0;
    chosen_mode = settings_get(SET_DISPLAY_MODE, DISPLAY_WINDOW);
}

static void label_rows(void)
{
    for (int r = 0; r < ROWS; r++) {
        char t[32] = "";
        if (top + r < nsizes)
            snprintf(t, sizeof t, "%d x %d", sizes[top + r][0], sizes[top + r][1]);
        set_text(GFX_LABEL_ROW1 + r, TEXT_ROW1 + r, t);
    }
}

static void show_choice(void)
{
    WB(PANEL_BUSY, 1);
    for (int r = 0; r < ROWS; r++) {
        enable(GFX_RADIO_ROW1 + r, top + r < nsizes);
        enable(GFX_LABEL_ROW1 + r, top + r < nsizes);
    }
    enable(new_first + NEW_UP, top > 0);
    enable(new_first + NEW_DOWN, top + ROWS < nsizes);
    static const uint16_t always[] = {GFX_RADIO_LSC_SW, GFX_RADIO_LSC_HW, GFX_LABEL_LSC_SW, GFX_LABEL_LSC_HW,
                                      GFX_RADIO_OBJ_SW, GFX_RADIO_OBJ_HW, GFX_LABEL_OBJ_SW, GFX_LABEL_OBJ_HW};
    for (size_t i = 0; i < sizeof always / sizeof *always; i++)
        enable(always[i], true);
    for (uint32_t k = NEW_RADIO_WINDOW; k < NEW_COUNT; k++)
        enable(new_first + k, true);
    gui(IMP_GUI_RESET_RADIOS, GFX_RADIO_ROW1, false, 0);
    if (chosen >= top && chosen < top + ROWS)
        gui(IMP_GUI_SELECT, GFX_RADIO_ROW1 + (uint32_t)(chosen - top), true, 1);
    gui(IMP_GUI_RESET_RADIOS, GFX_RADIO_LSC_SW, false, 0);
    uint32_t mode = chosen_mode == DISPLAY_FULLSCREEN   ? GFX_RADIO_LSC_SW
                    : chosen_mode == DISPLAY_BORDERLESS ? GFX_RADIO_LSC_HW
                                                        : new_first + NEW_RADIO_WINDOW;
    gui(IMP_GUI_SELECT, mode, true, 1);
    gui(IMP_GUI_RESET_RADIOS, GFX_RADIO_OBJ_SW, false, 0);
    bool card = RD(RD(PANEL_OPTIONS) + OPT_LANDSCAPE) != 0;
    gui(IMP_GUI_SELECT, card ? GFX_RADIO_OBJ_HW : GFX_RADIO_OBJ_SW, true, 1);
    WB(PANEL_BUSY, 0);
}

/* Registers the game's code still needs after the panel's own calls into GuiEngine, and the
 * return address a replaced function's caller checks (cpu.last_ret) */
typedef struct {
    uint32_t eax, ecx, edx, last_ret;
} Kept;

static Kept keep(void) { return (Kept){EAX, ECX, EDX, cpu.last_ret}; }

static void restore(Kept k)
{
    EAX = k.eax;
    ECX = k.ecx;
    EDX = k.edx;
    cpu.last_ret = k.last_ret;
}

/* the game's labels first; the ones whose meaning changed are replaced */
MOD_REPLACE(FN_PANEL_LABELS)
{
    MOD_ORIGINAL(FN_PANEL_LABELS);
    if (!new_first)
        return;
    Kept k = keep();
    if (!texts)
        texts = guest_alloc(TEXT_COUNT * TEXT_ROOM);
    read_choice();
    label_rows();
    set_text(GFX_TITLE_LSC, TEXT_DISPLAY, label(L_DISPLAY));
    set_text(GFX_LABEL_LSC_SW, TEXT_FULLSCREEN, label(L_FULLSCREEN));
    set_text(GFX_LABEL_LSC_HW, TEXT_BORDERLESS, label(L_BORDERLESS));
    set_text(new_first + NEW_LABEL_WINDOW, TEXT_WINDOW, label(L_WINDOW));
    set_text(GFX_TITLE_OBJ, TEXT_RENDERER, label(L_GRAPHICS));
    set_text(GFX_LABEL_OBJ_HW, TEXT_CARD, label(L_CARD));
    set_text(new_first + NEW_LABEL_APPLY, TEXT_APPLY, label(L_APPLY));
    restore(k);
}

/* GfxEngine's CreateGuiSurface (this, number, rect): in a game it only moves the surface that
 * f_18c08a40 made at a fixed size (the filler's number 210x256). The filler's is made again
 * at the filler's size the way f_18c08a40 makes them, with GUI_ONLY set meanwhile. */
MOD_REPLACE(FN_GFX_CREATE_GUI_SURFACE)
{
    uint32_t gfx = ARG(0), id = ARG(1);
    if (!filler || id != filler_type || RD(GUI_SET) != filler_set) {
        MOD_ORIGINAL(FN_GFX_CREATE_GUI_SURFACE);
        return;
    }
    uint8_t gui_only = RB(GFX_GUI_ONLY);
    WB(GFX_GUI_ONLY, 1);
    Kept k = keep();
    PUSH32(id);
    PUSH32(gfx);
    guest_call(FN_GFX_DESTROY_GUI_SURFACE);
    restore(k);
    MOD_ORIGINAL(FN_GFX_CREATE_GUI_SURFACE);
    WB(GFX_GUI_ONLY, gui_only);
}

/* GuiEngine's OpenDialog: when the game opens the side panel's lowest box of the set this
 * patch built, the filler below it opens too, as high as the screen needs */
MOD_REPLACE(FN_GUI_OPEN_DIALOG)
{
    uint32_t index = ARG(1);
    MOD_ORIGINAL(FN_GUI_OPEN_DIALOG);
    if (old_copy && RD(GUI_SET) != old_copy) {
        guest_free(old_copy);
        old_copy = 0;
    }
    if (!filler || RD(GUI_SET) != filler_set || index != column_end_index)
        return;
    Kept k = keep();
    fit_filler(gui_height());
    PUSH32(FN_RETURN_TRUE);
    PUSH32(filler_index);
    PUSH32(RD(GUI_OBJECT));
    guest_call(RD(IMP_GUI_OPEN));
    restore(k);
}

static bool is_open(uint32_t type, uint32_t index) { return RD(GUI_OPEN + 4 * type) == index + 1; }

/* a GUI surface's pixels (0 if it has none) and its pitch in bytes; unlock_surface after */
static uint32_t lock_surface(uint32_t number, uint32_t *pitch)
{
    PUSH32(pitch_word);
    PUSH32(number);
    PUSH32(RD(GUI_GFX));
    guest_call(FN_GFX_BEGIN_WRITE);
    *pitch = RD(pitch_word);
    return EAX;
}

static void unlock_surface(uint32_t number)
{
    PUSH32(number);
    PUSH32(RD(GUI_GFX));
    guest_call(FN_GFX_END_WRITE);
}

/* the lines a GUI surface really has, which after GfxEngine was made again can still be its
 * fixed size until GuiEngine asks for it */
static uint32_t surface_rows(uint32_t number)
{
    int32_t top = (int32_t)RD(GFX_GUI_RECTS + number * GFX_GUI_RECT + 4);
    int32_t bottom = (int32_t)RD(GFX_GUI_RECTS + number * GFX_GUI_RECT + 12);
    return bottom > top ? (uint32_t)(bottom - top) : 0;
}

/* The small view inside the box, in the box's lines and columns; false before the game asked
 * for it */
typedef struct {
    uint32_t x0, x1, y0, y1;
} View;

static bool view_in_box(View *v)
{
    if (!camera_known)
        return false;
    v->x0 = camera_args[1] - RW(end_box + DIALOG_X);
    v->x1 = v->x0 + camera_args[3];
    v->y0 = camera_args[2] - RW(end_box + DIALOG_Y);
    v->y1 = v->y0 + camera_args[4];
    return v->y1 <= RW(end_box + DIALOG_H) && v->x1 <= RW(end_box + DIALOG_W) && v->y1 > v->y0 + 2;
}

static int channel_diff(uint16_t a, uint16_t b)
{
    int dr = (a >> 11) - (b >> 11), dg = (a >> 5 & 63) - (b >> 5 & 63), db = (a & 31) - (b & 31);
    return (dr < 0 ? -dr : dr) + (dg < 0 ? -dg : dg) + (db < 0 ? -db : db);
}

/* The sides along the view repeat from this line to the view's last: the line whose line above
 * looks most like the view's last line, outside the view, so the seam hardly shows (as
 * ReSettlered II widens its frame) */
#define REPEAT_MIN 32
static uint32_t repeat_from(const View *v)
{
    uint32_t w = RW(end_box + DIALOG_W), best = v->y0 + 1;
    long best_diff = -1;
    for (uint32_t r = v->y0 + 1; r + REPEAT_MIN <= v->y1; r++) {
        long diff = 0;
        for (uint32_t x = 0; x < w; x++)
            if (x < v->x0 || x >= v->x1)
                diff += channel_diff((uint16_t)(box_rows[r - 1][2 * x] | box_rows[r - 1][2 * x + 1] << 8),
                                     (uint16_t)(box_rows[v->y1 - 1][2 * x] | box_rows[v->y1 - 1][2 * x + 1] << 8));
        if (best_diff < 0 || diff < best_diff) {
            best_diff = diff;
            best = r;
        }
    }
    return best;
}

/* The box's picture line that line r of the grown box shows (the box's lines first, then the
 * filler's): the box as drawn down to the view's end, the sides repeated, the frame's bottom
 * at the screen's bottom */
static uint32_t source_line(uint32_t r, uint32_t lines, const View *v, uint32_t from)
{
    uint32_t box_h = RW(end_box + DIALOG_H), bottom = box_h - v->y1;
    if (r >= lines - bottom)
        return v->y1 + (r - (lines - bottom));
    if (r < v->y1)
        return r;
    return from + (r - v->y1) % (v->y1 - from);
}

/* the box's own surface (lines from the view's end) or the filler's, from the saved lines */
static void compose(uint32_t number)
{
    View v;
    if (!box_saved_rows || !view_in_box(&v))
        return;
    int sh = gui_height();
    uint32_t box_h = RW(end_box + DIALOG_H), bytes = RW(end_box + DIALOG_W) * 2;
    uint32_t extra = (uint32_t)below_column(sh), lines = box_h + extra, from = repeat_from(&v);
    uint32_t first = number == end_type ? v.y1 : box_h, last = number == end_type ? box_h : lines;
    if (number == end_type && !extra)
        return;
    uint32_t pitch, pixels = lock_surface(number, &pitch);
    if (!pixels)
        return;
    uint32_t rows = surface_rows(number), offset = number == end_type ? 0 : box_h;
    for (uint32_t r = first; r < last && r - offset < rows && pitch >= bytes; r++)
        memcpy(MEM_PTR(pixels) + (r - offset) * pitch, box_rows[source_line(r, lines, &v, from)], bytes);
    unlock_surface(number);
}

/* the box's lines as GuiEngine just drew them from its picture */
static void save_box(void)
{
    uint32_t pitch, pixels = lock_surface(end_type, &pitch);
    uint32_t box_h = RW(end_box + DIALOG_H), bytes = RW(end_box + DIALOG_W) * 2;
    box_saved_rows = 0;
    if (pixels && pitch >= bytes && surface_rows(end_type) >= box_h) {
        for (uint32_t r = 0; r < box_h; r++)
            memcpy(box_rows[r], MEM_PTR(pixels) + r * pitch, bytes);
        box_saved_rows = box_h;
    }
    if (pixels)
        unlock_surface(end_type);
}

/* the small view as high as the screen lets the box grow, asked again with the game's values */
static void fit_camera(void)
{
    if (!camera_known || RD(CAMERA_H) == (uint32_t)ui_scaled((int)on_screen(camera_args[2],
                                       camera_args[4] + (uint32_t)below_column(gui_height()))))
        return;
    for (int i = 4; i >= 0; i--)
        PUSH32(camera_args[i]);
    PUSH32(RD(GAME_GFX));
    guest_call(FN_GFX_CAMERA_WINDOW_ADDR);
}

/* GuiEngine's drawing of the open dialogs (one type, or -1 for what changed): after the box or
 * the filler was drawn whole, their lines below the view are put together anew */
MOD_REPLACE(FN_GUI_RENDER)
{
    uint32_t type = ARG(0);
    MOD_ORIGINAL(FN_GUI_RENDER);
    if (!filler || composing || RD(GUI_SET) != filler_set ||
        (type != end_type && type != filler_type))
        return;
    Kept k = keep();
    composing = true;
    if (type == end_type && is_open(end_type, column_end_index)) {
        save_box();
        fit_camera();
        compose(end_type);
    } else if (type == filler_type && is_open(filler_type, filler_index)) {
        compose(filler_type);
    }
    composing = false;
    restore(k);
}

/* GfxEngine takes views below 210x256 only: cuts the view in the arguments to the screen (a
 * blit off it makes GfxEngine start again every frame), enlarges it with the GUI and raises
 * those limits until unlimit_view() */
static uint32_t view_max_w, view_max_h;

static void fit_view(void)
{
    uint32_t h = on_screen(ARG(3), ARG(5)), w = h ? ARG(4) : 0;    /* GfxEngine draws while it has a width */
    WD(ESP + 4 + 2 * 4, (uint32_t)ui_scaled((int)ARG(2)));
    WD(ESP + 4 + 3 * 4, (uint32_t)ui_scaled((int)ARG(3)));
    WD(ESP + 4 + 4 * 4, (uint32_t)ui_scaled((int)w));
    WD(ESP + 4 + 5 * 4, (uint32_t)ui_scaled((int)h));
    view_max_w = RD(CAMERA_MAX_W), view_max_h = RD(CAMERA_MAX_H);
    WD(CAMERA_MAX_W, 0x7fff);
    WD(CAMERA_MAX_H, 0x7fff);
}

static void unlimit_view(void)
{
    WD(CAMERA_MAX_W, view_max_w);
    WD(CAMERA_MAX_H, view_max_h);
}

/* GfxEngine's EnableCameraWindow (this, on, x, y, width, height): the small view in the box
 * grows with it */
MOD_REPLACE(FN_GFX_CAMERA_WINDOW)
{
    uint32_t x = ARG(2), y = ARG(3), w = ARG(4), h = ARG(5);
    if (!filler || RD(GUI_SET) != filler_set || x < RW(end_box + DIALOG_X) ||
        y < RW(end_box + DIALOG_Y) || x + w > RW(end_box + DIALOG_X) + RW(end_box + DIALOG_W) ||
        y + h > RW(end_box + DIALOG_Y) + RW(end_box + DIALOG_H)) {
        fit_view();
        MOD_ORIGINAL(FN_GFX_CAMERA_WINDOW);
        unlimit_view();
        return;
    }
    for (int i = 0; i < 5; i++)
        camera_args[i] = ARG(1 + i);
    camera_known = true;
    WD(ESP + 4 + 5 * 4, h + (uint32_t)below_column(gui_height()));
    fit_view();
    MOD_ORIGINAL(FN_GFX_CAMERA_WINDOW);
    unlimit_view();
    if (composing)
        return;
    /* the view's place is known now: the box and the filler get their lines */
    Kept k = keep();
    composing = true;
    if (is_open(end_type, column_end_index))
        compose(end_type);
    if (is_open(filler_type, filler_index))
        compose(filler_type);
    composing = false;
    restore(k);
}

/* the game's states first, then the rows, arrows and modes it does not know */
MOD_REPLACE(FN_PANEL_REFRESH)
{
    MOD_ORIGINAL(FN_PANEL_REFRESH);
    if (!new_first || !texts)
        return;
    Kept k = keep();
    show_choice();
    restore(k);
}

/* A click in the panel: the rows, arrows and display modes stay here until Apply; the
 * renderer goes on as the game's landscape switch (objects follow, objects.c); texture
 * quality and filtering are the game's own. */
MOD_HOOK(HOOK_PANEL_CLICK)
{
    if (!new_first || !texts)
        return 0;
    uint32_t id = EDX & 0xffff, target = PANEL_CLICK_DONE;
    bool ours = (id >= GFX_RADIO_ROW1 && id < GFX_RADIO_ROW1 + ROWS) || (id >= new_first && id < new_first + NEW_COUNT) ||
                id == GFX_RADIO_LSC_SW || id == GFX_RADIO_LSC_HW || id == GFX_RADIO_OBJ_SW || id == GFX_RADIO_OBJ_HW;
    if (!ours)
        return 0;
    if (RB(PANEL_BUSY))
        return PANEL_CLICK_DONE;
    Kept k = keep();
    if (id >= GFX_RADIO_ROW1 && id < GFX_RADIO_ROW1 + ROWS) {
        if (top + (int)(id - GFX_RADIO_ROW1) < nsizes) {
            chosen = top + (int)(id - GFX_RADIO_ROW1);
            show_choice();
        }
    } else if (id == new_first + NEW_UP || id == new_first + NEW_DOWN) {
        int to = top + (id == new_first + NEW_UP ? -1 : 1);
        if (to >= 0 && to + ROWS <= nsizes) {
            top = to;
            label_rows();
        }
        show_choice();
    } else if (id == GFX_RADIO_LSC_SW) {
        chosen_mode = DISPLAY_FULLSCREEN;
        show_choice();
    } else if (id == GFX_RADIO_LSC_HW) {
        chosen_mode = DISPLAY_BORDERLESS;
        show_choice();
    } else if (id == new_first + NEW_RADIO_WINDOW) {
        chosen_mode = DISPLAY_WINDOW;
        show_choice();
    } else if (id == GFX_RADIO_OBJ_HW) {
        target = PANEL_CASE_LSC_HW;
    } else if (id == GFX_RADIO_OBJ_SW) {
        target = PANEL_CASE_LSC_SW;
    } else if (id == new_first + NEW_APPLY || id == new_first + NEW_LABEL_APPLY) {
        int w, h;
        video_mode_size(&w, &h);
        settings_set(SET_DISPLAY_WIDTH, sizes[chosen][0]);
        settings_set(SET_DISPLAY_HEIGHT, sizes[chosen][1]);
        settings_set(SET_DISPLAY_MODE, chosen_mode);
        video_show_as_chosen();
        WD(SCREENMODE, MODE_FOR_CHOSEN_SIZE);
        WD(RD(PANEL_OPTIONS) + OPT_MODE, MODE_FOR_CHOSEN_SIZE);
        guest_call(FN_SAVE_SETTINGS);
        /* every size is mode 3, so the game's own mode click would see nothing new */
        if (w != sizes[chosen][0] || h != sizes[chosen][1]) {
            /* GuiEngine makes the surfaces again at the dialogs' sizes after the rebuild */
            fit_filler(sizes[chosen][1] * 100 / ui_percent_for(sizes[chosen][0], sizes[chosen][1]));
            ESI = MODE_FOR_CHOSEN_SIZE;
            target = PANEL_SEND_MODE;
        }
    }
    restore(k);
    return target;
}

MOD("modern_display", 0);
