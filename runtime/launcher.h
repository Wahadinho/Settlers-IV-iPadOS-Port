/* The launcher window (docs/launcher.md). Only the program's own files include this, never
 * the game code TinyCC compiles, so it may use SDL. */
#ifndef S4R_LAUNCHER_H
#define S4R_LAUNCHER_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* The window's texts, UTF-8, in the language of the system or the one chosen in the
 * window. Each launcher_<code>.c holds one language (docs/launcher.md, Languages). */
typedef enum {
    T_SUBTITLE,
    T_QUIT,
    T_BACK,
    T_NEXT,
    T_OK,
    T_ERROR,
    T_WELCOME_TITLE,
    T_ANDROID_GAME,
    T_ANDROID_SOURCE,
    T_COPYING,
    T_ANDROID_INVALID,
    T_DATA_TITLE,
    T_DATA_TEXT,
    T_DATA_MOVE,
    T_DATA_AT,              /* %s: the folder */
    T_DATA_LOST,            /* %s: the folder */
    T_DATA_USE,
    T_DATA_PICK,
    T_DATA_CHANGE,
    T_DATA_MOVING,
    T_DATA_ACCESS,
    T_DATA_OCCUPIED,
    T_DATA_REMOTE,
    T_DATA_FAILED,
    T_DATA_APP,
    T_DATA_APP_WARN,
    T_DATA_APP_USE,
    T_DATA_IN_APP,
    T_WELCOME_TEXT,
    T_WELCOME_FOLDER,
    T_CHOOSE_FOLDER,
    T_NO_GAME,              /* %s: the folder */
    T_CHOOSE_INSTALLER,
    T_INSTALLER_FILES,      /* the file dialog's filter */
    T_FOUND_GAME,           /* %s: Heroic or Lutris, %s: the folder */
    T_USE_FOUND,
    T_UNPACK_TITLE,
    T_UNPACK_TEXT,          /* %d of %d MB */
    T_UNPACK_FAILED,
    T_TRANSLATE_TITLE,
    T_TRANSLATE_TEXT,
    T_TRANSLATE_FAILED,
    T_HOT_TITLE,
    T_HOT_TEXT,             /* %s: GCC or Clang, %d of %d files */
    T_HOT_FAILED,
    T_TIME_SPENT,           /* %s: minutes:seconds the step has taken */
    T_TIME_LEFT,            /* %s: taken so far, %s: about how much is left */
    T_TRANSLATED,
    T_PLAY,
    T_SETTINGS,
    T_PATCHES,
    T_TOOLS,
    T_GAME_AT,              /* %s: the folder */
    T_GAME_FAILED,
    T_GAME_CRASHED,         /* %d: the exit code */
    T_SEE_LOG,
    T_SETTINGS_TEXT,
    T_SET_LANGUAGE,         /* %s: the language's own name */
    T_SET_RENDERER,         /* %s: T_RENDER_GPU or T_RENDER_SOFTWARE */
    T_RENDER_GPU,
    T_RENDER_SOFTWARE,
    T_SET_LOG,              /* %s: T_LOG_NORMAL, T_LOG_DETAILED or T_LOG_EVERYTHING */
    T_SET_FPS,              /* %s: T_ON or T_OFF */
    T_SET_VSYNC,            /* %s: T_ON or T_OFF */
    T_SET_UI_SCALE,         /* %d: percent */
    T_UI_SCALE_HINT,
    T_SET_DISCORD,
    T_GAME_MENU_TEXT,       /* ReSettlered IV's menu in the game */
    T_GAME_SETTINGS_TEXT,
    T_ON,
    T_LOG_NORMAL,
    T_LOG_DETAILED,
    T_LOG_EVERYTHING,
    T_PATCHES_TEXT,
    T_PATCHES_TEXT_GAME,    /* the same page in the game */
    T_GROUP_COMFORT,
    T_RESTART_HINT,         /* the Patches page in the game, after a patch read only at the start */
    T_RESTART_NOW,
    T_PATCH_DRAG_SCROLL,
    T_PATCH_DRAG_SCROLL_HINT,
    T_PATCH_DRAG_BOARD,
    T_PATCH_DRAG_BOARD_HINT,
    T_PATCH_KEYBOARD_SCROLL,
    T_PATCH_KEYBOARD_SCROLL_HINT,
    T_PATCH_MIDDLE_SCROLL,
    T_PATCH_MIDDLE_SCROLL_HINT,
    T_PATCH_SKIP_INTRO,
    T_PATCH_SKIP_INTRO_HINT,
    T_PATCH_WHEEL_ZOOM,
    T_PATCH_WHEEL_ZOOM_HINT,
    T_PATCH_WHOLE_PANEL,
    T_PATCH_WHOLE_PANEL_HINT,
    T_PATCH_PANEL_SCROLL,
    T_PATCH_PANEL_SCROLL_HINT,
    T_PATCH_MAP_UNDER_PANEL,
    T_PATCH_MAP_UNDER_PANEL_HINT,
    T_PATCH_SHARP_SCALING,
    T_PATCH_SHARP_SCALING_HINT,
    T_TOOLS_TEXT,
    T_CHANGE_FOLDER,
    T_UNPACK_INSTALLER,
    T_RETRANSLATE,
    T_OPEN_SAVES,
    T_OPEN_DATA,
    T_OPEN_LOG,
    T_OPEN_LOG_SHORT,
    T_LANGUAGE_TITLE,
    T_SET_GAME_LANGUAGE,    /* %s: the language's own name */
    T_GAME_LANGUAGE_TITLE,
    T_AS_INSTALLED,         /* %s: the copy's own language */
    T_UPDATE_AVAILABLE,     /* %s: the version */
    T_UPDATE_VERSION,       /* %s: the version, under the game look's Update */
    T_UPDATE_BUTTON,
    T_UPDATE_TITLE,
    T_UPDATE_TEXT,          /* %s: the version */
    T_UPDATE_AMOUNT,        /* %.1f of %.1f MB, %d percent */
    T_UPDATE_RATE,          /* %.1f MB a second, %s: minutes:seconds left */
    T_UPDATE_FAILED,
    T_SET_UPDATES,          /* %s: T_UPD_STABLE, T_UPD_NIGHTLY or T_OFF */
    T_UPD_STABLE,
    T_UPD_NIGHTLY,
    T_OFF,
    T_CHECK_UPDATES,
    T_UPDATE_NONE,
    T_UPDATE_CHECK_FAILED,
    T_UPDATE_SELF_BUILT,
    T_DOWNGRADE_TITLE,
    T_DOWNGRADE_TEXT,       /* %s, %s: when the last build and this one were made */
    T_PROJECTS,             /* the main page's button to the other ReSettlered projects */
    T_PROJECTS_TITLE,
    T_PROJECT_S2,
    T_PROJECT_OPEN,
    T_DISCORD,              /* the main page's button to the project's Discord server */
    T_COUNT
} Text;

typedef struct {
    const char *code;         /* ISO 639-1: matched against the system's locales, saved as the setting */
    const char *name;         /* in the language itself */
    char date_separator;      /* day, month, year with this between them; 0 for year-month-day */
    bool decimal_comma;
    const char *const *texts; /* T_COUNT entries; a missing one falls back to English */
} Language;

extern const Language language_en, language_de, language_it;

bool launcher_is_game_folder(const char *dir);
const char *tr(Text t);

/* s4pics.c: the menu pictures of the player's copy (docs/game-notes.md,
 * Menu pictures), as ARGB with alpha 0 where the game draws other pictures */
typedef struct {
    int w, h;
    uint32_t *argb;
} Picture;
bool pictures_open(const char *game_dir);
void pictures_close(void);
bool picture_load(int index, Picture *p);
/* whether gfx.lib or game.lib at path holds a file of that name */
bool lib_has(const char *path, const char *name);
void picture_free(Picture *p);
void picture_draw(Picture *p, const Picture *q, int x, int y);

/* drawn.c: the scroll's roll, sheet and rod and a wooden bar, drawn */
bool drawn_roll(Picture *p);
bool drawn_sheet(Picture *p);
bool drawn_rod(Picture *p);
bool drawn_bar(Picture *p, bool pressed);

/* elsewhere.c: a copy another launcher (Heroic, Lutris) installed, and which one */
bool elsewhere_find_game(char *path, size_t n, const char **found_in);

/* a file, or a folder with all it holds; true when nothing is left at path */
bool remove_tree(const char *path);

/* The window: returns the program's exit code once the player quits. */
int launcher_run(int argc, char **argv);
/* ReSettlered IV's menu in the game's own window, settings and patches (video_game_menu) */
struct SDL_Window;
struct SDL_Renderer;
void launcher_game_menu(struct SDL_Window *w, struct SDL_Renderer *r, void (*wait)(void));

#endif
