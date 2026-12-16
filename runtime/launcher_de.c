/* German texts of the launcher window (launcher.h). */
#include "launcher.h"

static const char *const texts[T_COUNT] = {
    [T_SUBTITLE] = "für Die Siedler IV Gold",
    [T_QUIT] = "Beenden",
    [T_BACK] = "Zurück",
    [T_NEXT] = "Weiter",
    [T_OK] = "OK",
    [T_ERROR] = "Fehler",
    [T_ANDROID_GAME] = "Du brauchst die GOG-Version von Die Siedler IV Gold.",
    [T_ANDROID_SOURCE] = "Wähle den Offline-Installer von GOG (.exe) oder den Spielordner mit dem "
        "Unterordner Exe. ReSettlered IV kopiert das Spiel in den App-Speicher.",
    [T_DATA_TITLE] = "Datenordner",
    [T_DATA_TEXT] = "Spielstände, Einstellungen und Log liegen in einem Ordner, den du mit einem Dateimanager "
        "oder per USB vom Computer öffnen kannst. Dafür fragt Android einmal nach dem Zugriff auf alle "
        "Dateien. Das Spiel und seine Übersetzung bleiben im App-Speicher.",
    [T_DATA_MOVE] = "Was ReSettlered IV bisher gespeichert hat, wird dorthin verschoben.",
    [T_DATA_AT] = "Datenordner: %s",
    [T_DATA_LOST] = "ReSettlered IV kann nicht mehr in %s schreiben. Erlaube den Zugriff erneut oder "
        "wähle einen anderen Ordner.",
    [T_DATA_USE] = "Diesen Ordner nehmen",
    [T_DATA_PICK] = "Anderer Ordner…",
    [T_DATA_CHANGE] = "Datenordner wechseln…",
    [T_DATA_MOVING] = "Deine Daten werden verschoben…",
    [T_DATA_ACCESS] = "Ohne Zugriff auf alle Dateien kann ReSettlered IV nicht außerhalb des App-Speichers "
        "schreiben. Du kannst die Daten stattdessen in der App behalten.",
    [T_DATA_OCCUPIED] = "Dieser Ordner enthält andere Dateien. Wähle einen leeren Ordner oder einen, den "
        "ReSettlered IV schon genutzt hat.",
    [T_DATA_REMOTE] = "Wähle einen Ordner im Speicher dieses Geräts.",
    [T_DATA_FAILED] = "Die Daten konnten nicht verschoben werden. Prüfe den freien Speicher und den "
        "Zugriff auf den Ordner.",
    [T_DATA_APP] = "In der App behalten…",
    [T_DATA_APP_WARN] = "Spielstände, Einstellungen und Log bleiben dann in der App. Kein Dateimanager und kein "
        "Computer per USB kommt an sie heran: Du kannst deine Spielstände nicht sichern und das Log keinem "
        "Fehlerbericht anhängen. Deinstallieren oder App-Daten löschen entfernt sie. Einen Datenordner kannst "
        "du später unter Werkzeuge wählen.",
    [T_DATA_APP_USE] = "In der App behalten",
    [T_DATA_IN_APP] = "Datenordner: in der App, für Dateimanager nicht erreichbar.",
    [T_ANDROID_INVALID] = "Im gewählten Ordner fehlt Exe/S4_Main.exe.",
    [T_COPYING] = "Spieldateien werden kopiert…",
    [T_WELCOME_TITLE] = "Willkommen",
    [T_WELCOME_TEXT] = "Mit ReSettlered IV spielst du Die Siedler IV Gold als natives "
        "Programm auf diesem Rechner. Das Spiel ist nicht enthalten. Du brauchst deine "
        "eigene Kopie, die Gold-Fassung von GOG.",
    [T_WELCOME_FOLDER] = "Wähle den Ordner, in dem Die Siedler IV installiert ist "
        "(mit dem Ordner Exe darin); er wird nur gelesen. Oder wähle den "
        "Offline-Installer von GOG: ReSettlered IV entpackt das Spiel daraus in seinen "
        "Datenordner, ganz ohne Windows. Spielstände und Einstellungen kommen ebenfalls "
        "dorthin.",
    [T_CHOOSE_FOLDER] = "Spielordner…",
    [T_NO_GAME] = "In %s ist kein Die Siedler IV: Exe/S4_Main.exe fehlt.",
    [T_CHOOSE_INSTALLER] = "GOG-Installer…",
    [T_INSTALLER_FILES] = "Offline-Installer von GOG (.exe)",
    [T_FOUND_GAME] = "%s hat Die Siedler IV in %s installiert. Nimm diese Kopie, "
        "oder wähle einen anderen Spielordner oder den Offline-Installer von GOG.",
    [T_USE_FOUND] = "Diese Kopie nehmen",
    [T_UNPACK_TITLE] = "Das Spiel wird entpackt",
    [T_UNPACK_TEXT] = "ReSettlered IV holt die Spieldateien aus dem Installer von GOG und "
        "legt sie in seinen Datenordner: %d von %d MB.",
    [T_UNPACK_FAILED] = "Der Installer ließ sich nicht entpacken.",
    [T_TRANSLATE_TITLE] = "Das Spiel wird übersetzt",
    [T_TRANSLATE_TEXT] = "Das Spiel wird in Code für diesen Rechner übersetzt. Das dauert "
        "einige Sekunden und geschieht erneut, wenn sich ReSettlered IV oder das Spiel "
        "ändert.",
    [T_TRANSLATE_FAILED] = "Das Spiel ließ sich nicht übersetzen.",
    [T_HOT_TITLE] = "Das Spiel wird optimiert",
    [T_HOT_TEXT] = "%s optimiert das übersetzte Spiel: %d von %d.",
    [T_TIME_SPENT] = "bisher %s",
    [T_TIME_LEFT] = "bisher %s, noch etwa %s",
    [T_HOT_FAILED] = "Der schnellere Code ließ sich nicht bauen. Das Spiel läuft, nur langsamer.",
    [T_TRANSLATED] = "Das Spiel ist neu übersetzt.",
    [T_PLAY] = "Spielen",
    [T_SETTINGS] = "Einstellungen",
    [T_PATCHES] = "Patches",
    [T_TOOLS] = "Werkzeuge",
    [T_GAME_AT] = "Spielordner: %s",
    [T_GAME_FAILED] = "Das Spiel wurde mit einem Fehler beendet.",
    [T_GAME_CRASHED] = "Das Spiel wurde unerwartet beendet (Code %d).",
    [T_SEE_LOG] = "Genaueres steht im Log.",
    [T_SETTINGS_TEXT] = "Die Einstellungen gelten ab dem nächsten Spielstart.",
    [T_SET_LANGUAGE] = "Sprache: %s",
    [T_SET_RENDERER] = "Darstellung: %s",
    [T_RENDER_GPU] = "Grafikkarte",
    [T_RENDER_SOFTWARE] = "Software",
    [T_SET_LOG] = "Log: %s",
    [T_SET_FPS] = "Bildrate anzeigen: %s",
    [T_ON] = "an",
    [T_SET_VSYNC] = "VSync: %s",
    [T_SET_UI_SCALE] = "Größe der Oberfläche: %d %%",
    [T_UI_SCALE_HINT] = "Für die Oberfläche im Spiel, ab der nächsten Karte. Die größte, 200 %, braucht 1200 Bildzeilen.",
    [T_SET_DISCORD] = "Discord-Status: %s",
    [T_GAME_MENU_TEXT] = "Einstellungen und Patches von ReSettlered IV, hier im Spiel.",
    [T_GAME_SETTINGS_TEXT] = "Diese Einstellungen gelten sofort; die Spielsprache ab dem nächsten Start, die Größe der Oberfläche ab der nächsten Karte.",
    [T_LOG_NORMAL] = "normal",
    [T_LOG_DETAILED] = "ausführlich",
    [T_LOG_EVERYTHING] = "alles",
    [T_PATCHES_TEXT] = "Kleine Änderungen am Spiel, jede einzeln abschaltbar. Abgeschaltet "
        "verhält sich das Spiel wie das Original. Sie gelten ab dem nächsten Spielstart.",
    [T_PATCHES_TEXT_GAME] = "Kleine Änderungen am Spiel, jede einzeln abschaltbar. Abgeschaltet "
        "verhält sich das Spiel wie das Original. Eine Änderung gilt sofort, außer die Seite bittet "
        "um einen Neustart.",
    [T_GROUP_COMFORT] = "Komfort",
    [T_RESTART_HINT] = "Gilt ab dem nächsten Start des Spiels.",
    [T_RESTART_NOW] = "Jetzt neu starten",
    [T_PATCH_DRAG_SCROLL] = "Ziehen mit der rechten Maustaste",
    [T_PATCH_DRAG_SCROLL_HINT] = "Auch wenn das Scrollen am Bildrand eingeschaltet ist. "
        "Das Original schaltet das Ziehen dann im Vollbild ab.",
    [T_PATCH_DRAG_BOARD] = "Karte greifen",
    [T_PATCH_DRAG_BOARD_HINT] = "Die rechte Maustaste greift die Karte wie in "
        "ReSettlered II: Die Karte folgt dem Zeiger, der Zeiger bleibt frei.",
    [T_PATCH_KEYBOARD_SCROLL] = "Mit den Pfeiltasten scrollen",
    [T_PATCH_KEYBOARD_SCROLL_HINT] = "Das eigene Scrollen des Spiels am Bildrand, "
        "mit dem Zeiger am Rand; der Zeiger selbst bleibt, wo er ist. Das Scrollen "
        "am Bildrand muss eingeschaltet sein.",
    [T_PATCH_MIDDLE_SCROLL] = "Mittlere Maustaste greift die Karte",
    [T_PATCH_MIDDLE_SCROLL_HINT] = "Die mittlere Maustaste wirkt wie die rechte: Sie "
        "greift die Karte, und Ziehen scrollt.",
    [T_PATCH_SKIP_INTRO] = "Intro überspringen",
    [T_PATCH_SKIP_INTRO_HINT] = "Keine Logos von Ubisoft und Blue Byte, kein Vorspann: "
        "Das Spiel startet im Hauptmenü.",
    [T_PATCH_WHEEL_ZOOM] = "Feiner Rad-Zoom",
    [T_PATCH_WHEEL_ZOOM_HINT] = "Die Karte zoomt auch bei Teilen einer Raste, sofort in den "
        "Schritten des Spiels, so zoomt Pinch auf Android stufenlos. Eine ganze Raste zoomt fünf "
        "Schritte wie im Original, das die Teile übergeht.",
    [T_PATCH_WHOLE_PANEL] = "Ganze Seitenleiste",
    [T_PATCH_WHOLE_PANEL_HINT] = "Ist die scrollbare Seitenleiste aus, zeigt die Seitenleiste "
        "nur die Kästen, die ganz auf den Bildschirm passen, bei jeder Auflösung und Größe der "
        "Oberfläche. Das Original schneidet zwischen 600, 768 und 1024 Zeilen den untersten "
        "Kasten ab.",
    [T_PATCH_PANEL_SCROLL] = "Scrollbare Seitenleiste",
    [T_PATCH_PANEL_SCROLL_HINT] = "Ist die Seitenleiste höher als der Bildschirm, bleiben alle "
        "Kästen offen und alles unter der Minimap scrollt, mit der Leiste daneben oder dem "
        "Mausrad darüber.",
    [T_PATCH_MAP_UNDER_PANEL] = "Karte unter der Seitenleiste",
    [T_PATCH_MAP_UNDER_PANEL_HINT] = "Die Karte geht unter der Seitenleiste und unter "
        "ihrem letzten Kasten weiter. Im Original bleibt der Streifen unter der Leiste "
        "schwarz.",
    [T_PATCH_SHARP_SCALING] = "Gleichmäßig vergrößerte Oberfläche",
    [T_PATCH_SHARP_SCALING_HINT] = "Ist die Oberfläche größer als 100 %, wird jedes Pixel "
        "gleich groß, weich nur dort, wo zwei Pixel aneinanderstoßen. Aus verdoppeln sich manche "
        "Zeilen und Spalten und andere nicht.",
    [T_TOOLS_TEXT] = "Spielordner, Übersetzung und die Ordner von ReSettlered IV.",
    [T_CHANGE_FOLDER] = "Anderen Spielordner wählen…",
    [T_UNPACK_INSTALLER] = "GOG-Installer entpacken…",
    [T_RETRANSLATE] = "Neu übersetzen",
    [T_OPEN_SAVES] = "Spielstände öffnen",
    [T_OPEN_DATA] = "Datenordner öffnen",
    [T_OPEN_LOG] = "Log öffnen",
    [T_OPEN_LOG_SHORT] = "Log öffnen",
    [T_LANGUAGE_TITLE] = "Sprache",
    [T_SET_GAME_LANGUAGE] = "Spielsprache: %s",
    [T_GAME_LANGUAGE_TITLE] = "Spielsprache",
    [T_AS_INSTALLED] = "Wie installiert: %s",
    [T_UPDATE_AVAILABLE] = "ReSettlered IV %s ist verfügbar.",
    [T_UPDATE_BUTTON] = "Aktualisieren",
    [T_UPDATE_VERSION] = "%s ist verfügbar.",
    [T_UPDATE_TITLE] = "ReSettlered IV wird aktualisiert",
    [T_UPDATE_TEXT] = "Version %s wird heruntergeladen und installiert. Danach startet ReSettlered IV neu.",
    [T_UPDATE_AMOUNT] = "%.1f von %.1f MB (%d %%)",
    [T_UPDATE_RATE] = ", %.1f MB/s, noch etwa %s",
    [T_UPDATE_FAILED] = "Das Update ist fehlgeschlagen.",
    [T_SET_UPDATES] = "Updates: %s",
    [T_UPD_STABLE] = "stabil",
    [T_UPD_NIGHTLY] = "Nightly",
    [T_OFF] = "aus",
    [T_CHECK_UPDATES] = "Nach Updates suchen",
    [T_UPDATE_NONE] = "ReSettlered IV ist auf dem neuesten Stand.",
    [T_UPDATE_CHECK_FAILED] = "GitHub war nicht erreichbar, die Suche nach Updates ist fehlgeschlagen. "
        "Einzelheiten stehen im Log.",
    [T_UPDATE_SELF_BUILT] = "Diese Kopie ist selbst gebaut und aktualisiert sich nicht. Die neue Version "
        "holst du mit git pull und make tcc.",
    [T_DOWNGRADE_TITLE] = "Ältere Version",
    [T_DOWNGRADE_TEXT] = "Diese Version ist älter als die zuletzt gestartete (Stand %s, diese hier %s). "
        "Das ist kein Problem: Spielstände, Einstellungen und das Spiel bleiben, wie sie sind. Patches, "
        "die es in dieser Version noch nicht gibt, fehlen hier.",
    [T_PROJECTS] = "Weitere Projekte",
    [T_PROJECTS_TITLE] = "ReSettlered-Projekte",
    [T_PROJECT_S2] = "Die Siedler II Gold Edition, auf dieselbe Weise wie ReSettlered IV in ein natives "
        "Programm übersetzt.",
    [T_PROJECT_OPEN] = "Auf GitHub öffnen",
    [T_DISCORD] = "Discord beitreten",
};

const Language language_de = {"de", "Deutsch", '.', true, texts};
