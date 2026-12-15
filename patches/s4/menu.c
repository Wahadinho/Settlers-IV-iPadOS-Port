/* The game's main menu, as ReSettlered II's patches/s2/name.c and options.c do it (owner,
 * 2026-12-07): "ReSettlered IV - Windows x86_64 - <revision> - for The Settlers IV Gold Edition"
 * one line above the copyright line, as the launcher shows it, and a ReSettlered IV button above
 * Exit that opens ReSettlered IV's menu in the game's window: settings that apply at once and
 * the Patches page (owner, 2026-12-08; until then the button was Patches). Both are controls added to
 * dialog 0 of a copy of the menus' GUI set, so they get the game's font, pictures and click
 * sound. Always on. */
#include <stdio.h>
#include <string.h>

#include "addr.h"
#include "patchlist.h"

/* the GUI set's format (docs/game-notes.md, GUI sets, and The main menu) */
#define SET_DIALOGS 4u
#define SET_SIZE 12u
#define SET_OFFSETS 16u
#define DIALOG_CONTROLS 12u
#define DIALOG_HEAD 14u
#define CONTROL 36u
#define C_X 2u
#define C_Y 4u
#define C_W 6u
#define C_H 8u
#define C_ID 12u
#define C_TIP 22u
#define C_TIP_EXT 24u
#define ADDED 2u                        /* the line and the button */
#define LINE_RIGHT 730u                 /* where the Blue Byte logo begins */

/* The column's buttons top to bottom, 35 lines apart. The menu state (which extras the
 * copy has) shows some of them and puts Exit on the last one shown. */
#define ROWS 12
static const uint16_t row_ids[ROWS] = {0x9e7, 0x9f4, 0x9e3, 0x9e4, 0x9e6, 0x9e8,
                                       0x9e9, 0x9ea, 0x9e5, 0x9f5, 0x9f6, 0x9f7};
#define ROW_STRIDE 0xc0u
#define STATE_STRIDE 12u
#define STATES 16u

static uint32_t from_set, to_set, line_id, patches_id, line_text, patches_text;
static uint16_t row_y[ROWS];

static uint32_t control_of(uint32_t dialog, uint32_t id)
{
    for (uint32_t k = 0; k < RW(dialog + DIALOG_CONTROLS); k++)
        if (RW(dialog + DIALOG_HEAD + k * CONTROL + C_ID) == id)
            return dialog + DIALOG_HEAD + k * CONTROL;
    return 0;
}

/* The menus' set with two controls more in the main menu (dialog 0): a copy of the copyright
 * line one line higher, and a copy of the column's last button for Patches; 0 for any other set */
static uint32_t with_additions(uint32_t set)
{
    uint32_t count = RD(set + SET_DIALOGS), size = RD(set + SET_SIZE), menu = set + RD(set + SET_OFFSETS);
    uint32_t copyright = control_of(menu, MENU_COPYRIGHT), button = control_of(menu, row_ids[ROWS - 1]);
    if (!count || !copyright || !button || !control_of(menu, MENU_VERSION))
        return 0;
    for (int r = 0; r < ROWS; r++) {
        uint32_t c = control_of(menu, row_ids[r]);
        if (!c)
            return 0;
        row_y[r] = RW(c + C_Y);
    }
    uint32_t last = 0;
    for (uint32_t i = 0; i < count; i++) {
        uint32_t d = set + RD(set + SET_OFFSETS + 4 * i);
        for (uint32_t k = 0; k < RW(d + DIALOG_CONTROLS); k++)
            last = RW(d + DIALOG_HEAD + k * CONTROL + C_ID) > last ? RW(d + DIALOG_HEAD + k * CONTROL + C_ID) : last;
    }
    if (last + ADDED >= 0xffff)
        return 0;
    uint32_t n = RW(menu + DIALOG_CONTROLS), end = menu + DIALOG_HEAD + n * CONTROL - set;
    uint32_t copy = guest_alloc(size + ADDED * CONTROL);
    memcpy(MEM_PTR(copy), MEM_PTR(set), end);
    memcpy(MEM_PTR(copy) + end + ADDED * CONTROL, MEM_PTR(set) + end, size - end);
    WD(copy + SET_SIZE, size + ADDED * CONTROL);
    for (uint32_t i = 0; i < count; i++)
        if (RD(copy + SET_OFFSETS + 4 * i) >= end)
            WD(copy + SET_OFFSETS + 4 * i, RD(copy + SET_OFFSETS + 4 * i) + ADDED * CONTROL);
    uint32_t c = copy + end;
    memcpy(MEM_PTR(c), MEM_PTR(copyright), CONTROL);
    line_id = last + 1;
    WW(c + C_ID, line_id);
    WW(c + C_Y, RW(copyright + C_Y) - RW(copyright + C_H));
    /* the copyright's own width cuts the English line */
    WW(c + C_W, LINE_RIGHT - RW(copyright + C_X));
    memcpy(MEM_PTR(c) + CONTROL, MEM_PTR(button), CONTROL);
    patches_id = last + 2;
    WW(c + CONTROL + C_ID, patches_id);
    for (uint32_t k = 0; k < ADDED; k++) {
        WW(c + k * CONTROL + C_TIP, 0xffff);
        WW(c + k * CONTROL + C_TIP_EXT, 0xffff);
    }
    WW(copy + RD(copy + SET_OFFSETS) + DIALOG_CONTROLS, n + ADDED);
    return copy;
}

MOD_REPLACE(FN_GUI_INIT)
{
    uint32_t set = ARG(3);
    if (set && set != from_set) {
        uint32_t copy = with_additions(set);
        if (copy) {
            /* GuiEngine reads the set it gets and keeps nothing of the one before */
            guest_free(to_set);
            from_set = set;
            to_set = copy;
        }
    }
    if (set && set == from_set)
        WD(ESP + 4 + 3 * 4, to_set);
    MOD_ORIGINAL(FN_GUI_INIT);
}

/* IGuiEngine's (this, dialog 0, control, value), stdcall */
static void gui(uint32_t import, uint32_t id, uint32_t value)
{
    PUSH32(value);
    PUSH32(id);
    PUSH32(0);
    PUSH32(RD(GUI_OBJECT));
    guest_call(RD(import));
}

static uint32_t guest_text(uint32_t *buffer, size_t room, const char *s)
{
    if (!*buffer)
        *buffer = guest_alloc((uint32_t)room);
    snprintf((char *)MEM_PTR(*buffer), room, "%s", s);
    return *buffer;
}

/* Patches takes Exit's row and Exit moves one row down, so Exit stays last; with all twelve
 * rows in use there is no room and the button stays hidden. */
static void place_patches(uint32_t menu)
{
    uint32_t state = RD(MENU_STATE);
    int last = -1;
    for (int r = 0; r < ROWS; r++) {
        WW(control_of(menu, row_ids[r]) + C_Y, row_y[r]);
        if (state < STATES && RB(MENU_ROW_SHOWN + r * ROW_STRIDE + state * STATE_STRIDE))
            last = r;
    }
    bool room = last >= 0 && last + 1 < ROWS;
    gui(IMP_GUI_SET_TEXT, patches_id, guest_text(&patches_text, 16, "ReSettlered IV"));
    gui(IMP_GUI_VISIBILITY, patches_id, room);
    if (!room)
        return;
    /* Exit and the hidden button below it change places: a hidden button is drawn as the
     * background, which would cover Exit's picture */
    WW(control_of(menu, patches_id) + C_Y, row_y[last]);
    WW(control_of(menu, row_ids[last]) + C_Y, row_y[last + 1]);
    WW(control_of(menu, row_ids[last + 1]) + C_Y, row_y[last]);
}

/* the game's main menu first, then the line and the button */
MOD_REPLACE(FN_MAIN_MENU)
{
    MOD_ORIGINAL(FN_MAIN_MENU);
    discord_scene(RD(GAME_LANGUAGE), NULL, NULL);
    if (!to_set || RD(GUI_SET) != to_set)
        return;
    uint32_t eax = EAX, ecx = ECX, edx = EDX, last_ret = cpu.last_ret;
    char s[160];
    /* German dates as the launcher writes them, ISO for the other languages */
    snprintf(s, sizeof s, "%s", rt_build_line(RD(GAME_LANGUAGE) == 1 ? '.' : 0));
    gui(IMP_GUI_SET_TEXT, line_id, guest_text(&line_text, sizeof s, s));
    place_patches(to_set + RD(to_set + SET_OFFSETS));
    EAX = eax;
    ECX = ecx;
    EDX = edx;
    cpu.last_ret = last_ret;
}

MOD_REPLACE(FN_DARK_TRIBE_MENU)
{
    uint32_t completed = RD(DARK_TRIBE_COMPLETED), engine = RD(GUI_OBJECT);
    if (completed && engine && settings_get("dark_tribe_unlock_fix", 1)) {
        CPU saved = cpu;
        /* The original menu disables locked buttons but leaves unlocked ones as they were. */
        for (uint32_t i = 1; i < DARK_TRIBE_MISSIONS && i <= completed; i++) {
            PUSH32(1);
            PUSH32(DARK_TRIBE_FIRST_CONTROL + i);
            PUSH32(DARK_TRIBE_DIALOG);
            PUSH32(engine);
            if (!guest_call(RD(IMP_GUI_ENABLE)))
                return;
        }
        cpu = saved;
    }
    MOD_ORIGINAL(FN_DARK_TRIBE_MENU);
}

static uint32_t map_path;

MOD_HOOK(HOOK_MAP_NAME)
{
    map_path = EAX;
    return 0;
}

MOD_HOOK(HOOK_GAME_TYPE)
{
    discord_scene(RD(GAME_LANGUAGE), gstr(EAX), gstr(map_path));
    return 0;
}

/* a click on ReSettlered IV: the game's click, then its menu until it is left */
MOD_REPLACE(FN_MENU_EVENT)
{
    if (!patches_id || RD(GUI_SET) != to_set || ARG(0) != MENU_EVENT_CLICK || (ARG(1) & 0xffff) != patches_id) {
        MOD_ORIGINAL(FN_MENU_EVENT);
        return;
    }
    PUSH32(MENU_SOUND_CLICK);
    guest_call(FN_MENU_SOUND);
    ESP += 4;
    video_game_menu();
    MOD_RETURN(0, 1);
}

MOD("menu", 0);
