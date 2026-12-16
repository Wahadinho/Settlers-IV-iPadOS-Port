/* Italian texts of the launcher window (launcher.h). */
#include "launcher.h"

static const char *const texts[T_COUNT] = {
    [T_SUBTITLE] = "per The Settlers IV Gold Edition",
    [T_QUIT] = "Esci",
    [T_BACK] = "Indietro",
    [T_NEXT] = "Avanti",
    [T_OK] = "OK",
    [T_ERROR] = "Errore",
    [T_ANDROID_GAME] = "Serve una copia di The Settlers IV Gold Edition acquistata su GOG.",
    [T_ANDROID_SOURCE] = "Scelga l'installer offline di GOG (.exe) o la cartella del gioco che contiene "
        "la cartella Exe. ReSettlered IV copia il gioco nella memoria dell'app.",
    [T_DATA_TITLE] = "Cartella dati",
    [T_DATA_TEXT] = "Salvataggi, impostazioni e registro stanno in una cartella che può aprire con un gestore "
        "di file o da un computer via USB. Per questo Android chiede una volta l'accesso a tutti i file. Il "
        "gioco e la sua traduzione restano nella memoria dell'app.",
    [T_DATA_MOVE] = "Quello che ReSettlered IV ha salvato finora viene spostato lì.",
    [T_DATA_AT] = "Cartella dati: %s",
    [T_DATA_LOST] = "ReSettlered IV non può più scrivere in %s. Consenta di nuovo l'accesso o scelga un'altra "
        "cartella.",
    [T_DATA_USE] = "Usa questa cartella",
    [T_DATA_PICK] = "Altra cartella…",
    [T_DATA_CHANGE] = "Cambia cartella dati…",
    [T_DATA_MOVING] = "Spostamento dei dati…",
    [T_DATA_ACCESS] = "Senza l'accesso a tutti i file ReSettlered IV non può scrivere fuori dalla memoria "
        "dell'app. Può invece tenere i dati nell'app.",
    [T_DATA_OCCUPIED] = "Questa cartella contiene altri file. Scelga una cartella vuota o una già usata da "
        "ReSettlered IV.",
    [T_DATA_REMOTE] = "Scelga una cartella nella memoria di questo dispositivo.",
    [T_DATA_FAILED] = "Non è stato possibile spostare i dati. Controlli lo spazio libero e l'accesso alla "
        "cartella.",
    [T_DATA_APP] = "Tieni nell'app…",
    [T_DATA_APP_WARN] = "Salvataggi, impostazioni e registro restano allora nell'app. Nessun gestore di file e "
        "nessun computer via USB può aprirli: non potrà fare copie dei salvataggi né allegare il registro a una "
        "segnalazione. Disinstallare l'app o cancellarne i dati li elimina. Può comunque scegliere una cartella "
        "dati più tardi in Strumenti.",
    [T_DATA_APP_USE] = "Tieni nell'app",
    [T_DATA_IN_APP] = "Cartella dati: nell'app, fuori dalla portata dei gestori di file.",
    [T_ANDROID_INVALID] = "La cartella scelta non contiene Exe/S4_Main.exe.",
    [T_COPYING] = "Copia dei file di gioco…",
    [T_WELCOME_TITLE] = "Benvenuto",
    [T_WELCOME_TEXT] = "ReSettlered IV esegue The Settlers IV Gold Edition come programma "
        "nativo su questo computer. Il gioco non è incluso. Serve una copia propria, la "
        "Gold Edition di GOG.",
    [T_WELCOME_FOLDER] = "Scelga la cartella in cui è installato The Settlers IV (quella "
        "che contiene la cartella Exe); viene solo letta. Oppure scelga l'installer offline "
        "di GOG: ReSettlered IV estrae il gioco da lì nella propria cartella dati, senza "
        "bisogno di Windows. Anche i salvataggi e le impostazioni vanno nella cartella dati.",
    [T_CHOOSE_FOLDER] = "Cartella del gioco…",
    [T_NO_GAME] = "%s non contiene The Settlers IV: manca Exe/S4_Main.exe.",
    [T_CHOOSE_INSTALLER] = "Installer GOG…",
    [T_INSTALLER_FILES] = "Installer offline di GOG (.exe)",
    [T_FOUND_GAME] = "%s ha installato The Settlers IV in %s. Usi questa copia, oppure "
        "scelga un'altra cartella del gioco o l'installer offline di GOG.",
    [T_USE_FOUND] = "Usa questa copia",
    [T_UNPACK_TITLE] = "Estrazione del gioco",
    [T_UNPACK_TEXT] = "ReSettlered IV estrae i file del gioco dall'installer di GOG e li "
        "mette nella propria cartella dati: %d di %d MB.",
    [T_UNPACK_FAILED] = "Impossibile estrarre l'installer.",
    [T_TRANSLATE_TITLE] = "Traduzione del gioco",
    [T_TRANSLATE_TEXT] = "Il gioco viene tradotto in codice per questo computer. Richiede "
        "qualche secondo e viene ripetuto quando ReSettlered IV o il gioco cambiano.",
    [T_TRANSLATE_FAILED] = "Impossibile tradurre il gioco.",
    [T_HOT_TITLE] = "Ottimizzazione del gioco",
    [T_HOT_TEXT] = "%s sta ottimizzando il gioco tradotto: %d di %d.",
    [T_TIME_SPENT] = "%s finora",
    [T_TIME_LEFT] = "%s finora, circa %s rimanenti",
    [T_HOT_FAILED] = "Impossibile compilare il codice più veloce. Il gioco funziona, solo più lentamente.",
    [T_TRANSLATED] = "Il gioco è stato tradotto di nuovo.",
    [T_PLAY] = "Gioca",
    [T_SETTINGS] = "Impostazioni",
    [T_PATCHES] = "Patch",
    [T_TOOLS] = "Strumenti",
    [T_GAME_AT] = "Cartella del gioco: %s",
    [T_GAME_FAILED] = "Il gioco si è fermato con un errore.",
    [T_GAME_CRASHED] = "Il gioco è terminato inaspettatamente (codice %d).",
    [T_SEE_LOG] = "I dettagli sono nel log.",
    [T_SETTINGS_TEXT] = "Le impostazioni si applicano dal prossimo avvio del gioco.",
    [T_SET_LANGUAGE] = "Lingua: %s",
    [T_SET_RENDERER] = "Rendering: %s",
    [T_RENDER_GPU] = "scheda grafica",
    [T_RENDER_SOFTWARE] = "software",
    [T_SET_LOG] = "Log: %s",
    [T_SET_FPS] = "Mostra frame rate: %s",
    [T_ON] = "sì",
    [T_SET_VSYNC] = "VSync: %s",
    [T_SET_UI_SCALE] = "Interfaccia: %d %%",
    [T_UI_SCALE_HINT] = "Per l'interfaccia di gioco, dalla prossima mappa. Il massimo, 200 %, richiede 1200 righe.",
    [T_SET_DISCORD] = "Stato Discord: %s",
    [T_GAME_MENU_TEXT] = "Impostazioni e patch di ReSettlered IV, qui nel gioco.",
    [T_GAME_SETTINGS_TEXT] = "Queste impostazioni si applicano subito; la lingua del gioco vale dal prossimo avvio, la dimensione dell'interfaccia dalla prossima mappa.",
    [T_LOG_NORMAL] = "normale",
    [T_LOG_DETAILED] = "dettagliato",
    [T_LOG_EVERYTHING] = "tutto",
    [T_PATCHES_TEXT] = "Piccole modifiche al gioco, ognuna disattivabile. Se disattivata, "
        "il gioco si comporta come l'originale. Si applicano dal prossimo avvio del gioco.",
    [T_PATCHES_TEXT_GAME] = "Piccole modifiche al gioco, ognuna disattivabile. Se disattivata, "
        "il gioco si comporta come l'originale. Una modifica si applica subito, a meno che la "
        "pagina non richieda un riavvio.",
    [T_GROUP_COMFORT] = "Comodità",
    [T_RESTART_HINT] = "Ha effetto al prossimo avvio del gioco.",
    [T_RESTART_NOW] = "Riavvia ora",
    [T_PATCH_DRAG_SCROLL] = "Trascinamento con il tasto destro",
    [T_PATCH_DRAG_SCROLL_HINT] = "Anche con lo scorrimento ai bordi dello schermo attivo. "
        "L'originale disattiva allora il trascinamento a schermo intero.",
    [T_PATCH_DRAG_BOARD] = "Afferra la mappa",
    [T_PATCH_DRAG_BOARD_HINT] = "Il tasto destro afferra la mappa come in ReSettlered II: "
        "la mappa segue il puntatore e il puntatore resta libero.",
    [T_PATCH_KEYBOARD_SCROLL] = "Scorri con i tasti freccia",
    [T_PATCH_KEYBOARD_SCROLL_HINT] = "Lo scorrimento ai bordi dello schermo del gioco, "
        "con il puntatore sul bordo; il puntatore resta dove si trova. Lo scorrimento ai "
        "bordi dello schermo deve essere attivo.",
    [T_PATCH_MIDDLE_SCROLL] = "Il tasto centrale afferra la mappa",
    [T_PATCH_MIDDLE_SCROLL_HINT] = "Il tasto centrale funziona come il destro: afferra "
        "la mappa e trascinandolo si scorre.",
    [T_PATCH_SKIP_INTRO] = "Salta l'intro",
    [T_PATCH_SKIP_INTRO_HINT] = "Nessun logo Ubisoft o Blue Byte e nessun filmato iniziale: "
        "il gioco parte dal menu principale.",
    [T_PATCH_WHEEL_ZOOM] = "Zoom fine con la rotella",
    [T_PATCH_WHEEL_ZOOM_HINT] = "La mappa zooma anche con parti di uno scatto della rotella, "
        "subito nei passi del gioco: così il pizzico su Android zooma senza scatti. Uno scatto "
        "intero zooma cinque passi come l'originale, che ignora le parti.",
    [T_PATCH_WHOLE_PANEL] = "Pannello laterale intero",
    [T_PATCH_WHOLE_PANEL_HINT] = "Con il pannello scorrevole disattivato, il pannello laterale "
        "mostra solo i riquadri che entrano interi nello schermo, con ogni risoluzione e "
        "dimensione dell'interfaccia. L'originale taglia l'ultimo riquadro tra 600, 768 e "
        "1024 righe.",
    [T_PATCH_PANEL_SCROLL] = "Pannello laterale scorrevole",
    [T_PATCH_PANEL_SCROLL_HINT] = "Se il pannello laterale è più alto dello schermo, tutti i "
        "riquadri restano aperti e tutto ciò che sta sotto la minimappa scorre, con la barra "
        "accanto al pannello o con la rotella sopra di esso.",
    [T_PATCH_MAP_UNDER_PANEL] = "Mappa sotto il pannello laterale",
    [T_PATCH_MAP_UNDER_PANEL_HINT] = "La mappa continua sotto il pannello laterale e sotto "
        "il suo ultimo riquadro. Nell'originale la striscia sotto il pannello resta nera.",
    [T_PATCH_SHARP_SCALING] = "Interfaccia ingrandita uniforme",
    [T_PATCH_SHARP_SCALING_HINT] = "Oltre il 100 %, ogni pixel dell'interfaccia cresce allo "
        "stesso modo, sfumato solo dove due pixel si toccano. Se disattivato, alcune righe "
        "e colonne si raddoppiano e altre no.",
    [T_TOOLS_TEXT] = "La cartella del gioco, la traduzione e le cartelle di ReSettlered IV.",
    [T_CHANGE_FOLDER] = "Scegli un'altra cartella del gioco…",
    [T_UNPACK_INSTALLER] = "Estrai un installer GOG…",
    [T_RETRANSLATE] = "Traduci di nuovo",
    [T_OPEN_SAVES] = "Apri i salvataggi",
    [T_OPEN_DATA] = "Apri la cartella dati",
    [T_OPEN_LOG] = "Apri il log",
    [T_OPEN_LOG_SHORT] = "Apri il log",
    [T_LANGUAGE_TITLE] = "Lingua",
    [T_SET_GAME_LANGUAGE] = "Lingua del gioco: %s",
    [T_GAME_LANGUAGE_TITLE] = "Lingua del gioco",
    [T_AS_INSTALLED] = "Come installata: %s",
    [T_UPDATE_AVAILABLE] = "ReSettlered IV %s è disponibile.",
    [T_UPDATE_BUTTON] = "Aggiorna",
    [T_UPDATE_VERSION] = "%s è disponibile.",
    [T_UPDATE_TITLE] = "Aggiornamento di ReSettlered IV",
    [T_UPDATE_TEXT] = "Download e installazione della versione %s. Al termine ReSettlered IV si riavvia.",
    [T_UPDATE_AMOUNT] = "%.1f di %.1f MB (%d %%)",
    [T_UPDATE_RATE] = ", %.1f MB/s, circa %s rimanenti",
    [T_UPDATE_FAILED] = "Aggiornamento non riuscito.",
    [T_SET_UPDATES] = "Aggiornamenti: %s",
    [T_UPD_STABLE] = "stabile",
    [T_UPD_NIGHTLY] = "nightly",
    [T_OFF] = "no",
    [T_CHECK_UPDATES] = "Controlla gli aggiornamenti",
    [T_UPDATE_NONE] = "ReSettlered IV è aggiornato.",
    [T_UPDATE_CHECK_FAILED] = "Impossibile raggiungere GitHub per controllare gli aggiornamenti. "
        "I dettagli sono nel log.",
    [T_UPDATE_SELF_BUILT] = "Questa copia è compilata dai sorgenti e non si aggiorna da sola. Usi "
        "git pull e make tcc per ottenere la nuova versione.",
    [T_DOWNGRADE_TITLE] = "Versione precedente",
    [T_DOWNGRADE_TEXT] = "Questa versione è più vecchia di quella eseguita l'ultima volta (compilata "
        "%s, questa %s). Non è un problema: salvataggi, impostazioni e gioco restano come sono. Le "
        "patch che questa versione non ha ancora qui mancano.",
    [T_PROJECTS] = "Altri progetti",
    [T_PROJECTS_TITLE] = "Progetti ReSettlered",
    [T_PROJECT_S2] = "The Settlers II Gold Edition, ricompilato in un programma nativo nello stesso "
        "modo di ReSettlered IV.",
    [T_PROJECT_OPEN] = "Apri su GitHub",
    [T_DISCORD] = "Unisciti al Discord",
};

const Language language_it = {"it", "Italiano", '/', true, texts};
