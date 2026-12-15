/* text_field, always on: the host learns where the game's focused text field is on the
 * screen, so Android can open its keyboard for it and keep the field above it (video.c). */
#include "addr.h"
#include "patchlist.h"

/* the GUI set's format (docs/game-notes.md, GUI sets, dialogs and GUI surfaces) */
#define SET_OFFSETS 16u
#define DIALOG_TYPE 0u
#define DIALOG_X 2u
#define DIALOG_Y 4u

MOD_REPLACE(FN_GUI_RENDER)
{
    MOD_ORIGINAL(FN_GUI_RENDER);
    uint32_t field = RD(GUI_FOCUS), set = RD(GUI_SET);
    if (!field || !set) {
        video_text_field(0, 0, 0, 0);
        return;
    }
    uint32_t dialog = set + RD(set + SET_OFFSETS + 4 * RB(field + GUI_FIELD_DIALOG));
    int x = (int16_t)RW(dialog + DIALOG_X) + (int16_t)RW(field);
    int y = panel_shown_y(RW(dialog + DIALOG_TYPE), (int16_t)RW(dialog + DIALOG_Y) + (int16_t)RW(field + 2));
    /* GuiEngine lays out the GUI smaller by the interface size (uiscale.c) */
    video_text_field(ui_scaled(x), ui_scaled(y), ui_scaled(RW(field + 4)), ui_scaled(RW(field + 6)));
}

MOD("text_field", NULL);
