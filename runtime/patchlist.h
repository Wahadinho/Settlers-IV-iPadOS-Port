/* The patches a player can switch, keys in settings.ini (or --set key=0/1); off, a patch
 * falls through to the original function and the game is as it shipped. */
#ifndef S4R_PATCHLIST_H
#define S4R_PATCHLIST_H

#include "mod.h"

typedef enum {
    P_SOFTWARE_RENDER,
    P_DRAG_SCROLL,
    P_DRAG_BOARD,
    P_KEYBOARD_SCROLL,
    P_MIDDLE_SCROLL,
    P_SKIP_INTRO,
    P_WHEEL_ZOOM,
    P_WHOLE_PANEL,
    P_PANEL_SCROLL,
    P_MAP_UNDER_PANEL,
    P_SHARP_SCALING,
    P_COUNT
} PatchId;

/* Where the launcher's Patches page lists a patch: comfort on the page,
 * technical switches under Settings */
typedef enum {
    PATCH_COMFORT,
    PATCH_TECH,
} PatchGroup;

typedef struct {
    const char *key;
    int fallback;               /* the value when settings.ini has none */
    PatchGroup group;
    bool at_start;              /* read only as the game starts: switched in the game, it needs a restart */
} PatchDef;

static const PatchDef patch_defs[P_COUNT] = {
    /* the game's own software renderer for landscape and objects; off, the card draws
     * the Direct3D path when SDL_GPU finds one (patches/s4/render.c) */
    [P_SOFTWARE_RENDER] = {"software_render", 0, PATCH_TECH},
    /* scrolling by dragging with the right button also when scrolling at
     * the screen border is on (patches/s4/scroll.c) */
    [P_DRAG_SCROLL] = {"drag_scroll", 1, PATCH_COMFORT},
    /* the right button grabs the map, as in ReSettlered II: the map
     * follows the pointer, which stays free (patches/s4/scroll.c) */
    [P_DRAG_BOARD] = {"drag_board", 1, PATCH_COMFORT},
    /* the arrow keys put the pointer the game sees at the screen edge, so its
     * own scrolling at the screen border runs (runtime/win32/window.c) */
    [P_KEYBOARD_SCROLL] = {"keyboard_scroll", 1, PATCH_COMFORT},
    /* the middle button sends the right button's messages, so it grabs the map
     * like the right one (runtime/win32/window.c) */
    [P_MIDDLE_SCROLL] = {"middle_scroll", 1, PATCH_COMFORT},
    /* none of the startup videos (both logos and S4.bik), straight to the
     * main menu (patches/s4/intro.c) */
    [P_SKIP_INTRO] = {"skip_intro", 0, PATCH_COMFORT, true},
    /* the game's wheel zoom also for parts of a notch, at once: a pinch on Android
     * (patches/s4/zoom.c) */
    [P_WHEEL_ZOOM] = {"wheel_zoom", 1, PATCH_COMFORT},
    /* with panel_scroll off, the side panel opens a box only where the screen holds it whole,
     * at any height and interface size; the game's own tests cut boxes off between 600, 768
     * and 1024 lines (patches/s4/panel.c) */
    [P_WHOLE_PANEL] = {"whole_panel", 1, PATCH_COMFORT},
    /* the side panel opens all its boxes on a screen shorter than its 1024 lines and scrolls
     * below the minimap, by a bar beside it and the wheel (patches/s4/panel.c) */
    [P_PANEL_SCROLL] = {"panel_scroll", 0, PATCH_COMFORT},
    /* the map also under and below the side panel, which ends at line 1024; off, the strip
     * below it stays black (patches/s4/uiscale.c) */
    [P_MAP_UNDER_PANEL] = {"map_under_panel", 1, PATCH_COMFORT},
    /* an enlarged blit (the GUI above 100 %, the minimap's picture) as sharp bilinear: every
     * source pixel the same size, blended only along its edges; off, nearest neighbour
     * (runtime/win32/ddraw.c) */
    [P_SHARP_SCALING] = {"sharp_scaling", 1, PATCH_COMFORT},
};

/* The chosen size (0, the game's own mode) and how it is shown (patches/s4/display.c,
 * always on like patches/s4/objects.c: no switches, the game needs them on a modern screen) */
#define SET_DISPLAY_WIDTH "display_width"
#define SET_DISPLAY_HEIGHT "display_height"
#define SET_DISPLAY_MODE "display_mode"
enum { DISPLAY_FULLSCREEN, DISPLAY_BORDERLESS, DISPLAY_WINDOW };

/* the in-game GUI's size in percent, 100 to 200; the map stays at the screen's own size
 * (patches/s4/uiscale.c) */
#define SET_UI_SCALE "ui_scale"
#ifdef __ANDROID__
#define DEFAULT_UI_SCALE 200
#else
#define DEFAULT_UI_SCALE 100
#endif

/* the game's text language, an index of Txt/S4_Texts.dat<n>; unset or -1 is
 * the copy's own (patches/s4/language.c) */
#define SET_GAME_LANGUAGE "game_language"

/* the frame rate and frame times in the game window's top left corner (video.c) */
#define SET_SHOW_FPS "show_fps"
/* the game window waits for the display's refresh, against tearing; on unless switched off (video.c) */
#define SET_VSYNC "vsync"
#define SET_DISCORD "discord"

/* patches/s4/uiscale.c: the scale in force (the setting, as far as the screen holds the GUI),
 * and a length of the GUI's picture on the screen */
int ui_percent(void);
int ui_percent_for(int w, int h);
int ui_scaled(int v);

/* patches/s4/panel.c for uiscale.c: the scrolled column around GfxEngine's GUI blits and its
 * small view, and a GuiEngine event with the pointer in GUI lines (y moved into the column) */
typedef enum {
    PANEL_PASS,                 /* on to GuiEngine */
    PANEL_TAKEN,                /* the panel's: neither GuiEngine nor the map gets it */
} PanelPointer;
bool panel_scrolling(void);
void panel_draw_bar(void);
void panel_draw_begin(void);
void panel_draw_end(void);
void panel_view_begin(void);
void panel_view_end(void);
PanelPointer panel_pointer(uint32_t event, int x, int *y);
int panel_bar_width(void);
int panel_shown_y(uint32_t dialog_type, int y);
int panel_pointer_shift(void);

static inline int patch_get(PatchId p) { return settings_get(patch_defs[p].key, patch_defs[p].fallback); }
static inline bool patch_on(PatchId p) { return patch_get(p) != 0; }

#endif
