/* English texts of the launcher window (launcher.h). */
#include "launcher.h"

static const char *const texts[T_COUNT] = {
    [T_SUBTITLE] = "for The Settlers IV Gold Edition",
    [T_QUIT] = "Quit",
    [T_BACK] = "Back",
    [T_NEXT] = "Next",
    [T_OK] = "OK",
    [T_ERROR] = "Error",
    [T_ANDROID_GAME] = "You need your own copy of The Settlers IV Gold Edition from GOG.",
    [T_ANDROID_SOURCE] = "Select GOG's offline installer (.exe) or the game folder containing Exe. "
        "ReSettlered IV copies the game into app storage.",
    [T_DATA_TITLE] = "Data folder",
    [T_DATA_TEXT] = "Your saves, settings and log go into a folder you can open with a file manager or from "
        "a computer over USB. For that, Android asks once for access to all files. The game and its "
        "translation stay in app storage.",
    [T_DATA_MOVE] = "What ReSettlered IV has saved so far moves there.",
    [T_DATA_AT] = "Data folder: %s",
    [T_DATA_LOST] = "ReSettlered IV can no longer write to %s. Allow access again or choose another folder.",
    [T_DATA_USE] = "Use this folder",
    [T_DATA_PICK] = "Other folder…",
    [T_DATA_CHANGE] = "Change data folder…",
    [T_DATA_MOVING] = "Moving your data…",
    [T_DATA_ACCESS] = "Without access to all files, ReSettlered IV cannot write outside app storage. You can "
        "keep the data in the app instead.",
    [T_DATA_OCCUPIED] = "This folder holds other files. Choose an empty folder or one ReSettlered IV used "
        "before.",
    [T_DATA_REMOTE] = "Choose a folder on this device's storage.",
    [T_DATA_FAILED] = "The data could not be moved. Check the free space and the folder's access.",
    [T_DATA_APP] = "Keep in the app…",
    [T_DATA_APP_WARN] = "Your saves, settings and log then stay inside the app. No file manager and no "
        "computer over USB can open them, so you cannot back up your saves or attach the log to a bug report. "
        "Uninstalling the app or clearing its data deletes them. You can still choose a data folder later "
        "under Tools.",
    [T_DATA_APP_USE] = "Keep in the app",
    [T_DATA_IN_APP] = "Data folder: inside the app, out of reach of file managers.",
    [T_ANDROID_INVALID] = "The selected folder does not contain Exe/S4_Main.exe.",
    [T_COPYING] = "Copying game files…",
    [T_WELCOME_TITLE] = "Welcome",
    [T_WELCOME_TEXT] = "ReSettlered IV runs The Settlers IV Gold Edition as a native "
        "program on this computer. The game is not included. You need your own copy, "
        "the Gold Edition from GOG.",
    [T_WELCOME_FOLDER] = "Choose the folder The Settlers IV is installed in (the one "
        "with the folder Exe in it); it is only read. Or choose GOG's offline installer: "
        "ReSettlered IV unpacks the game from it into its data folder, no Windows "
        "needed. Saved games and settings go to the data folder.",
    [T_CHOOSE_FOLDER] = "Game folder…",
    [T_NO_GAME] = "%s holds no Settlers IV: Exe/S4_Main.exe is missing.",
    [T_CHOOSE_INSTALLER] = "GOG installer…",
    [T_INSTALLER_FILES] = "GOG offline installer (.exe)",
    [T_FOUND_GAME] = "%s has The Settlers IV installed in %s. Use this copy, or choose "
        "another game folder or GOG's offline installer.",
    [T_USE_FOUND] = "Use this copy",
    [T_UNPACK_TITLE] = "Unpacking the game",
    [T_UNPACK_TEXT] = "ReSettlered IV takes the game files out of GOG's installer and puts "
        "them into its data folder: %d of %d MB.",
    [T_UNPACK_FAILED] = "The installer could not be unpacked.",
    [T_TRANSLATE_TITLE] = "Translating the game",
    [T_TRANSLATE_TEXT] = "The game is translated into code for this computer. This takes "
        "a few seconds and happens again when ReSettlered IV or the game changes.",
    [T_TRANSLATE_FAILED] = "The game could not be translated.",
    [T_HOT_TITLE] = "Optimizing the game",
    [T_HOT_TEXT] = "%s is optimizing the translated game: %d of %d.",
    [T_TIME_SPENT] = "%s so far",
    [T_TIME_LEFT] = "%s so far, about %s left",
    [T_HOT_FAILED] = "The faster code could not be built. The game runs, only slower.",
    [T_TRANSLATED] = "The game has been translated again.",
    [T_PLAY] = "Play",
    [T_SETTINGS] = "Settings",
    [T_PATCHES] = "Patches",
    [T_TOOLS] = "Tools",
    [T_GAME_AT] = "Game folder: %s",
    [T_GAME_FAILED] = "The game stopped with an error.",
    [T_GAME_CRASHED] = "The game ended unexpectedly (code %d).",
    [T_SEE_LOG] = "The log has the details.",
    [T_SETTINGS_TEXT] = "Settings apply from the next start of the game.",
    [T_SET_LANGUAGE] = "Language: %s",
    [T_SET_RENDERER] = "Drawing: %s",
    [T_RENDER_GPU] = "graphics card",
    [T_RENDER_SOFTWARE] = "software",
    [T_SET_LOG] = "Log: %s",
    [T_SET_FPS] = "Show frame rate: %s",
    [T_ON] = "on",
    [T_SET_VSYNC] = "VSync: %s",
    [T_SET_UI_SCALE] = "Interface size: %d %%",
    [T_UI_SCALE_HINT] = "For the in-game interface, from the next map. The largest, 200 %, needs 1200 screen lines.",
    [T_SET_DISCORD] = "Discord status: %s",
    [T_GAME_MENU_TEXT] = "ReSettlered IV's settings and patches, here in the game.",
    [T_GAME_SETTINGS_TEXT] = "These settings apply at once; the game language counts from the next start, the interface size from the next map.",
    [T_LOG_NORMAL] = "normal",
    [T_LOG_DETAILED] = "detailed",
    [T_LOG_EVERYTHING] = "everything",
    [T_PATCHES_TEXT] = "Small changes to the game, each of which can be switched off. "
        "Switched off, the game behaves as the original. They apply from the next start "
        "of the game.",
    [T_PATCHES_TEXT_GAME] = "Small changes to the game, each of which can be switched off. "
        "Switched off, the game behaves as the original. A change applies at once, unless the page "
        "asks for a restart.",
    [T_GROUP_COMFORT] = "Comfort",
    [T_RESTART_HINT] = "Takes effect when the game starts again.",
    [T_RESTART_NOW] = "Restart now",
    [T_PATCH_DRAG_SCROLL] = "Dragging with the right button",
    [T_PATCH_DRAG_SCROLL_HINT] = "Also with scrolling at the screen border on. The "
        "original turns dragging off in fullscreen then.",
    [T_PATCH_DRAG_BOARD] = "Grab the map",
    [T_PATCH_DRAG_BOARD_HINT] = "The right button grabs the map as in ReSettlered II: "
        "the map follows the pointer, and the pointer stays free.",
    [T_PATCH_KEYBOARD_SCROLL] = "Scroll with the arrow keys",
    [T_PATCH_KEYBOARD_SCROLL_HINT] = "The game's own scrolling at the screen border, "
        "with the pointer at the edge; the pointer itself stays where it is. Scrolling "
        "at the screen border must be on.",
    [T_PATCH_MIDDLE_SCROLL] = "Middle button grabs the map",
    [T_PATCH_MIDDLE_SCROLL_HINT] = "The middle button works like the right one: it "
        "grabs the map, and dragging scrolls.",
    [T_PATCH_SKIP_INTRO] = "Skip intro",
    [T_PATCH_SKIP_INTRO_HINT] = "No Ubisoft or Blue Byte logo and no opening cinematic: "
        "the game starts in the main menu.",
    [T_PATCH_WHEEL_ZOOM] = "Fine wheel zoom",
    [T_PATCH_WHEEL_ZOOM_HINT] = "The map also zooms by parts of a wheel notch, at once in the "
        "game's own steps, so pinching on Android zooms without steps. A whole notch zooms five "
        "steps, as in the original, which ignores the parts.",
    [T_PATCH_WHOLE_PANEL] = "Whole side panel",
    [T_PATCH_WHOLE_PANEL_HINT] = "With the scrolling side panel off, the side panel shows "
        "only the boxes that fit on the screen whole, at any resolution and interface size. "
        "The original cuts the lowest box off between 600, 768 and 1024 lines.",
    [T_PATCH_PANEL_SCROLL] = "Scrolling side panel",
    [T_PATCH_PANEL_SCROLL_HINT] = "When the side panel is taller than the screen, all its "
        "boxes stay open and everything below the minimap scrolls, by the bar beside the "
        "panel or the mouse wheel over it.",
    [T_PATCH_MAP_UNDER_PANEL] = "Map below the side panel",
    [T_PATCH_MAP_UNDER_PANEL_HINT] = "The map goes on under the side panel and below "
        "its last box. The original leaves the strip below the panel black.",
    [T_PATCH_SHARP_SCALING] = "Even interface size",
    [T_PATCH_SHARP_SCALING_HINT] = "Above 100 %, every pixel of the interface grows by the "
        "same amount, softened only where two pixels meet. Off, some rows and columns "
        "are doubled and others are not.",
    [T_TOOLS_TEXT] = "The game folder, the translation and ReSettlered IV's folders.",
    [T_CHANGE_FOLDER] = "Choose another game folder…",
    [T_UNPACK_INSTALLER] = "Unpack a GOG installer…",
    [T_RETRANSLATE] = "Translate again",
    [T_OPEN_SAVES] = "Open saved games",
    [T_OPEN_DATA] = "Open data folder",
    [T_OPEN_LOG] = "Open log",
    [T_OPEN_LOG_SHORT] = "Open log",
    [T_LANGUAGE_TITLE] = "Language",
    [T_SET_GAME_LANGUAGE] = "Game language: %s",
    [T_GAME_LANGUAGE_TITLE] = "Game language",
    [T_AS_INSTALLED] = "As installed: %s",
    [T_UPDATE_AVAILABLE] = "ReSettlered IV %s is available.",
    [T_UPDATE_BUTTON] = "Update",
    [T_UPDATE_VERSION] = "%s is available.",
    [T_UPDATE_TITLE] = "Updating ReSettlered IV",
    [T_UPDATE_TEXT] = "Downloading and installing version %s. ReSettlered IV restarts when it is done.",
    [T_UPDATE_AMOUNT] = "%.1f of %.1f MB (%d %%)",
    [T_UPDATE_RATE] = ", %.1f MB/s, about %s left",
    [T_UPDATE_FAILED] = "The update failed.",
    [T_SET_UPDATES] = "Updates: %s",
    [T_UPD_STABLE] = "stable",
    [T_UPD_NIGHTLY] = "nightly",
    [T_OFF] = "off",
    [T_CHECK_UPDATES] = "Check for updates",
    [T_UPDATE_NONE] = "ReSettlered IV is up to date.",
    [T_UPDATE_CHECK_FAILED] = "Could not reach GitHub to check for updates. Details are in the log.",
    [T_UPDATE_SELF_BUILT] = "This copy was built from source and does not update itself. Use git pull "
        "and make tcc to get the new version.",
    [T_DOWNGRADE_TITLE] = "Older version",
    [T_DOWNGRADE_TEXT] = "This version is older than the one that ran last (built %s, this one %s). That "
        "is fine: saved games, settings and the game stay as they are. Patches this version does not "
        "have yet are missing here.",
    [T_PROJECTS] = "Other projects",
    [T_PROJECTS_TITLE] = "ReSettlered projects",
    [T_PROJECT_S2] = "The Settlers II Gold Edition, recompiled into a native program the same way as "
        "ReSettlered IV.",
    [T_PROJECT_OPEN] = "Open on GitHub",
    [T_DISCORD] = "Join Discord",
};

const Language language_en = {"en", "English", 0, false, texts};
