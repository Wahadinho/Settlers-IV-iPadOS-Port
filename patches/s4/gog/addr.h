/* Game addresses the patches use, GOG version (S4_Main.exe 2.50.1516 and its GfxEngine.dll),
 * each in docs/game-notes.md; functions as 8 hex digits for MOD_REPLACE. */
#ifndef S4R_ADDR_H
#define S4R_ADDR_H

/* GfxEngine's IGfxEngine::InitEngine and RebuildRenderEnvironment (stdcall): the render
 * configuration comes by value after this, so its flags dword is the second stack argument */
#define FN_GFX_INIT_ENGINE 18c05220
#define FN_GFX_REBUILD_RENDER 18c05cd0

/* Selection drawing before Lock: EAX points to the RECT, ECX to the renderer. */
#define HOOK_SELECTION_OUTLINE 18c15915
#define SELECTION_OUTLINE_DONE 0x18c15a8cu
#define SELECTION_COLOR 0x18c39068u
#define GFX_SCENE_WRAPPER 0x3cu
#define GFX_WRAPPER_SURFACE 4u

/* the right-button drag in the map's input handler: the test whether dragging may scroll
 * (BorderScroll off, or not fullscreen), and where dragging goes on (a config hook) */
#define HOOK_DRAG_SCROLL_TEST 004c8287
#define DRAG_SCROLL_ALLOWED 0x4c829bu
/* the map input handler's this (EBX) during the drag: the press point in
 * client pixels */
#define DRAG_PRESS_X 0x98u
#define DRAG_PRESS_Y 0x9cu
/* scroll mode set; FixCursor and the jump to the middle follow */
#define HOOK_DRAG_START 004c82dc
/* a move while scrolling: pointer in ECX, ESI (client pixels); the distance
 * goes to EDI and [EBP+8], and the camera moves from DRAG_MOVE_CAMERA on */
#define HOOK_DRAG_MOVE 004c8378
#define DRAG_MOVE_CAMERA 0x4c83b2u
#define HOOK_DRAG_RECENTER 004c83cc      /* the pointer back to the middle */
#define HOOK_DRAG_RELEASE 004c8762       /* the pointer back to the press point */
#define DRAG_DONE 0x4ca47du              /* the handler's common exit */

/* the map handler's zoom, thiscall (steps), ret 4: the triangle size grows or shrinks by
 * 20000 (16.16 pixels) a step within 14 and 72 pixels, the camera with it */
#define FN_ZOOM_IN 004ca6c0
#define FN_ZOOM_OUT 004ca7c0
/* where the wheel's case (event 0xe, WM_MOUSEWHEEL) returns from them: 5 steps a notch, the
 * delta divided by 120 first; the event in ESI keeps WM_MOUSEWHEEL's wParam at +8 */
#define WHEEL_IN_RET 0x4c869fu
#define WHEEL_IN_SHIFT_RET 0x4c86bdu
#define WHEEL_OUT_RET 0x4c86e7u
#define WHEEL_STEPS 5
#define WHEEL_EVENT_VALUE 8u
/* GfxEngine's IGfxEngine::SetWidthOfLeftGuiBorder value: the map is drawn from there */
#define GFX_LEFT_BORDER 0x18c39028u

/* the startup path's block that queues the Ubisoft logo, the Blue Byte logo and S4.bik;
 * the main menu is queued after it, where the game goes when its video flag is off */
#define HOOK_QUEUE_VIDEOS 004eb2d4
#define QUEUE_MAIN_MENU 0x4eb381u

/* f_004ec270 builds GfxEngine's render flags in EAX (bit 0 landscape, bit 1 objects on the
 * card); here the objects bit is set, and the game later writes the flags back into its
 * settings. 0x7b8e70: GfxEngine refused hardware objects (InitEngine error 0x1b). */
#define HOOK_RENDER_FLAGS 004ec3ec
#define HW_OBJECTS_REFUSED 0x7b8e70u

/* GfxEngine's f_18c10520 after its table of mode sizes: the size in EBP x EBX, ESI its copy
 * of the render configuration with the mode index (Screenmode) at +8 */
#define HOOK_GFX_MODE_SIZE 18c106c7
#define RENDER_CONFIG_MODE 8u
#define MODE_FOR_CHOSEN_SIZE 3u          /* 1280x1024, the game's largest choice */
/* the static initializer that registers Screenmode with its default, 1 (800x600) */
#define FN_SCREENMODE_DEFAULT 004e74f0

/* The graphics panel, dialog 0x24 of the people's GUI set (docs/game-notes.md, Graphics
 * options): the set goes to f_004c6f10 in EDX here */
#define HOOK_GUI_SET_LOADED 004c6333
#define GFX_PANEL 0x24u
/* its controls: titles, radios and their labels, lines and tree pictures */
#define GFX_TITLE_RES 0x480u
#define GFX_LABEL_ROW1 0x481u            /* 0x482, 0x483: the three mode rows */
#define GFX_RADIO_ROW1 0x48du            /* 0x48e, 0x48f */
#define GFX_RADIO_TEX_LOW 0x490u
#define GFX_RADIO_TEX_HIGH 0x491u
#define GFX_RADIO_OBJ_SW 0x492u
#define GFX_RADIO_OBJ_HW 0x493u
#define GFX_RADIO_LSC_SW 0x494u
#define GFX_RADIO_LSC_HW 0x495u
#define GFX_CHECK_FILTER 0x496u
#define GFX_LABEL_TEX_HIGH 0x484u
#define GFX_LABEL_TEX_LOW 0x485u
#define GFX_TITLE_OBJ 0x486u
#define GFX_LABEL_OBJ_HW 0x487u
#define GFX_LABEL_OBJ_SW 0x488u
#define GFX_TITLE_LSC 0x489u
#define GFX_LABEL_LSC_HW 0x48au
#define GFX_LABEL_LSC_SW 0x48bu
#define GFX_LABEL_FILTER 0x48cu
#define GFX_LINE_LOWER 0x497u
#define GFX_LINE_UPPER 0x498u
#define GFX_LABEL_TEX 0x499u
#define GFX_TREE_TEX 0x49au
#define GFX_TREE_FILTER 0x49bu
/* pictures of the set: the arrows of a list (dialog 0x21), up and down, each with its
 * pressed picture */
#define PIC_ARROW_UP 0x20eu
#define PIC_ARROW_UP_PRESSED 0x20fu
#define PIC_ARROW_DOWN 0x210u
#define PIC_ARROW_DOWN_PRESSED 0x211u
/* the thumb up of the set's yes and no questions (dialogs 0x22 and 0x2b) */
#define PIC_THUMB_UP 0xaau
#define PIC_THUMB_UP_PRESSED 0xabu
/* the panel's code: labels, refresh, and the click dispatch with EDX the control id
 * (EBX 0), its common exit and the cases this patch sends clicks on to */
#define FN_PANEL_LABELS 00565150
#define FN_PANEL_REFRESH 00564dd0
#define HOOK_PANEL_CLICK 00565446
#define PANEL_CLICK_DONE 0x565a75u
#define PANEL_CASE_LSC_SW 0x565737u      /* option 1, landscape in software */
#define PANEL_CASE_LSC_HW 0x5657bau      /* option 1, landscape on the card */
/* the mode radios' event 0x1f (option 4, mode in ESI) to the map handler, past their test
 * that the mode is new; the handler checks the mode and rebuilds GfxEngine at its size */
#define PANEL_SEND_MODE 0x5655b8u
#define PANEL_BUSY 0xa30ca0u             /* byte: the refresh is selecting, clicks wait */
#define GUI_OBJECT 0xa32a0cu             /* the in-game IGuiEngine */
#define MAP_HANDLER 0xa32a04u            /* the map handler while a map runs, 0 in the menus; its options: */
#define OPT_MODE 0xe8u
#define OPT_LANDSCAPE 0xf8u
#define GAME_LANGUAGE 0x7b8d48u          /* 1 German */
#define SCREENMODE 0x7b8d88u             /* the GameSettings value Screenmode */
#define FN_SAVE_SETTINGS 0x4bf870u       /* writes Config\GameSettings.cfg, no arguments */
/* IGuiEngine::OpenDialog, stdcall (this, dialog, callback); GUI_SET is GuiEngine's current set */
#define FN_GUI_OPEN_DIALOG 188039f0
#define GUI_SET 0x18811b08u
/* IGfxEngine::EnableCameraWindow (this, on, x, y, width, height), stdcall: the side panel's small
 * view, which the game asks for at 16,818 174x190 (0x55f6a7); GfxEngine takes only views below
 * CAMERA_MAX_W (210) by CAMERA_MAX_H (256) */
#define FN_GFX_CAMERA_WINDOW 18c07d10
#define CAMERA_MAX_W 0x18c333e4u
#define CAMERA_MAX_H 0x18c333e8u
/* GuiEngine's text field with the input focus (control types 5 and 0x14), 0 for none. The
 * record's words from +0 are x, y, width and height in its dialog; the byte at +0x1f is the
 * dialog's index in the set. IGuiEngine::RenderGui (stdcall this) runs every frame. */
#define GUI_FOCUS 0x18811b14u
#define GUI_FIELD_DIALOG 0x1fu
#define FN_GUI_RENDER 18807850
/* IGuiEngine's imports, each stdcall (this, dialog, control[, value]) */
#define IMP_GUI_SET_TEXT 0x5c127cu
#define IMP_GUI_SELECT 0x5c12b8u
#define IMP_GUI_RESET_RADIOS 0x5c1290u
#define IMP_GUI_ENABLE 0x5c1298u
#define IMP_GUI_VISIBILITY 0x5c124cu

/* The main menu (menu.c): IGuiEngine::Init (this, IGfxEngine *, CGfxManager *, set, int,
 * callback, language), stdcall, the one place a set reaches GuiEngine; the menus' set is
 * Menu\GUISetStartscreens.dat, whose dialog 0 is the main menu. f_0053f1d0 builds it:
 * the state, the column's labels and which rows show, the copyright line (0x540257:
 * "(c) " and text 0x466) and the version (0x53ff5e). */
#define FN_GUI_INIT 188075d0
#define FN_MAIN_MENU 0053f1d0

#define FN_DARK_TRIBE_MENU 00534fb0
#define DARK_TRIBE_COMPLETED 0x7b4504u
#define DARK_TRIBE_DIALOG 9u
#define DARK_TRIBE_FIRST_CONTROL 0x821u
#define DARK_TRIBE_MISSIONS 12u

/* The next two logs after a map starts get their string arguments in EAX. */
#define HOOK_MAP_NAME 004c4c42
#define HOOK_GAME_TYPE 004c4c6c
#define MENU_COPYRIGHT 0x9f3u
#define MENU_VERSION 0x9ebu
/* which extras the copy has (0 to 15); a row's byte "shown" at + 0xc0 * row + 12 * state */
#define MENU_STATE 0xa161a8u
#define MENU_ROW_SHOWN 0xa158b0u
/* the main menu dialog's callback, cdecl (kind, control | flags << 16, tooltip): kind 3 a click */
#define FN_MENU_EVENT 00540420
#define MENU_EVENT_CLICK 3u
/* cdecl (n): the menus' sound n, 2 the click every button of the column makes */
#define FN_MENU_SOUND 0x5723d0u
#define MENU_SOUND_CLICK 2u

/* GameRun::Run, one tick of the simulation (no arguments). The game's state object: its
 * tick at +0, the random generator's state at +0x2c and its call count at +0x30. The CRC
 * the update check sends, and the two sync trace rings: an index (negative: off), then
 * SYNC_RING_SIZE entries of a format string and five dwords from +8. */
#define FN_GAME_RUN 004e5030
#define GAME_STATE_PTR 0xa326c0u
#define GAME_TICK 0x0u
#define GAME_SEED 0x2cu
#define GAME_SEED_COUNT 0x30u
#define UPDATE_CRC 0x62c980u
#define SYNC_RING_A_PTR 0x65d588u
#define SYNC_RING_B_PTR 0x65d58cu
#define SYNC_RING_SIZE 0x800u
#define SYNC_RING_ENTRY 0x18u

/* ui_scale (patches/s4/uiscale.c). GfxEngine: the output size, the per-surface clip of the GUI
 * surfaces (cdecl, number) with its destination rectangles, RenderFrame, the minimap's picture
 * (its corner and the rectangle it is blitted to), SetWidthOfLeftGuiBorder (stdcall this, width).
 * GuiEngine: its event procedure (cdecl, event; code, two parameters, the second the pointer) */
#define GFX_SCREEN_W 0x18c38fd8u
#define GFX_SCREEN_H 0x18c38fdcu
#define FN_GFX_CLIP_GUI_SURFACE 18c08920
#define GFX_GUI_DEST 0x18c40b88u
#define GFX_GUI_SURFACES 14
#define FN_GFX_DRAW_GUI 18c08560          /* blits them; skips those that start off the screen */
#define FN_GFX_RENDER_FRAME 18c055c0
#define GFX_MINIMAP_CORNER 0x18c39070u
#define GFX_MINIMAP_RECT 0x18c40940u
#define MINIMAP_W 240
#define MINIMAP_H 160
#define FN_GFX_LEFT_BORDER 18c06db0
/* the renderer's viewport, thiscall (x, y, width, height), for the main view and the small one
 * (0x18c058ce); the engine object, whose +0x38 wraps the surface the landscape is kept and the
 * small view drawn in (the wrapper's +4, as its Blt 0x18c04600 uses it) */
#define FN_GFX_SET_VIEWPORT 18c0e910
#define GFX_ENGINE 0x18c664f4u
#define GFX_ENGINE_SCENE 0x38u
#define GFX_WRAPPED_SURFACE 4u
/* IGfxEngine::GetOutputWidth and GetOutputHeight (stdcall this); GuiEngine2.dll's own calls
 * keep its tooltips on the screen */
#define FN_GFX_OUTPUT_WIDTH 18c05e10
#define FN_GFX_OUTPUT_HEIGHT 18c05e20
#define GUI_ENGINE_BASE 0x18800000u
#define GUI_ENGINE_END 0x18900000u
#define FN_GUI_EVENT 18804b60
/* the map handler's test whether a screen point lies in the minimap (stdcall, point, out): it
 * subtracts the picture's corner (15,8) itself */
#define FN_MINIMAP_POINT 004c6690
/* the in-game GUI's event handler (object, event), and the event that tells it the screen: a
 * rectangle at +8. It places its boxes and the message window by that size */
#define FN_GAME_GUI_EVENT 0055f860
#define EVENT_SCREEN_SIZE 0x272u

/* panel.c: f_00561430 opens the side panel's boxes by the screen's height in ECX, tested at
 * 0x561566 (above 600: the box at 0,600, which ends at line 768) and 0x56161c (above 768: the
 * box at 0,768 with the small view, which ends at 1024). At the hook the flags of the first
 * test are set; the height stays at [esp+0x70] for the message window. */
#define HOOK_PANEL_BOXES 00561570
#define PANEL_BOXES_MORE 0x56161cu      /* above 600: the second test */
#define PANEL_BOXES_NONE 0x561576u      /* up to 600: both boxes closed */
#define PANEL_FIRST_BOX_END 768
#define PANEL_LAST_BOX_END 1024
#define PANEL_SHORT_HEIGHT 600
/* the small view in screen pixels (y with the window's origin), as EnableCameraWindow keeps it;
 * RenderFrame draws the view while the width is above 0 (0x18c05889) */
#define CAMERA_Y 0x18c39044u
#define CAMERA_W 0x18c39048u
#define CAMERA_H 0x18c3904cu

/* panel_scroll (panel.c). The column's dialogs by type, which is also their GUI surface's
 * number: 2 the menu boxes (some 399 wide), 3 the boxes beside them, 4 the statistics, 5 the
 * small view's box, 6 the tab rows, 8 a button at its edge. Below the minimap's dialog they
 * scroll. GuiEngine keeps its open dialog per type (0 none, else the dialog's index + 1). */
#define PANEL_TYPES 0x17cu
#define PANEL_W 210
#define PANEL_TOP 210
#define GUI_OPEN_DIALOGS 0x18811ac4u
#define GUI_DIALOG_TYPES 17u
/* GfxEngine's GUI surfaces, per number: the rectangle in GUI lines (left, top, right, bottom,
 * then a dword), the source rectangle and a byte "shown"; f_18c08560 blits each shown one whose
 * left and top lie on the screen. The engine's +0x3c wraps the back buffer they go to. */
#define GFX_GUI_RECT 0x18c40a68u
#define GFX_GUI_RECT_SIZE 20u
#define GFX_GUI_SRC 0x18c40d60u
#define GFX_GUI_SHOWN 0x18c40d50u
#define GFX_ENGINE_BACK 0x3cu
#define GUI_TOOLTIP_SURFACE 10u         /* GuiEngine's tooltip, put by the pointer */
/* f_18c08a40 makes the GUI surfaces for a game from the table at 0x18c33470, 0x1c bytes each: width
 * and height for the classes up to 800x600, up to 1024x768 and larger, then the lowest class that
 * gets one; the class by width or height (0x18c08b17) */
#define FN_GFX_MAKE_GUI_SURFACES 18c08a40
#define GFX_GUI_SIZES 0x18c33470u
#define GFX_GUI_SIZE_ENTRY 0x1cu
#define GFX_GUI_SIZE_LARGEST 16u
#define GFX_GUI_NEEDS 0x18u
/* RenderFrame draws the small view only while the engine has GUI surface 13 (its +0x144,
 * 0x18c05875), which the table makes 210x256 for the largest class and 2x2 for none before;
 * no dialog of the set shows it */
#define GFX_VIEW_SURFACE 13u
/* GuiEngine's events: code, wParam, lParam. The pointer's codes have it in lParam (x in the low
 * word), the wheel's its delta in wParam's high word, a move MK_LBUTTON in wParam. */
#define GUI_EV_WPARAM 4u
#define GUI_EV_POINTER 8u
#define GUI_EV_MOVE 5u
#define GUI_EV_LEFT_DOWN 7u
#define GUI_EV_LEFT_UP 8u
#define GUI_EV_RIGHT_UP 10u
#define GUI_EV_WHEEL 14u
#define GUI_EV_TICK 21u                 /* every 100 ms (f_004eab90) */
#define MK_LBUTTON 1u

#endif
