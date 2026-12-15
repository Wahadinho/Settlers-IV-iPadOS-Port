/* whole_panel: the side panel opens a box only where the screen holds it whole. The game knew
 * only heights of 600, 768 and 1024 lines and opens a box above the one before, so any height
 * between (a monitor's mode, or the interface size dividing it) cut the lowest box off. */
#include "addr.h"
#include "patchlist.h"

MOD_HOOK(HOOK_PANEL_BOXES)
{
    if (!patch_on(P_WHOLE_PANEL))
        return 0;
    int h = (int)ECX;
    int fits = h >= PANEL_LAST_BOX_END ? h : h >= PANEL_FIRST_BOX_END ? PANEL_FIRST_BOX_END : PANEL_SHORT_HEIGHT;
    /* the game never closes the small view; GfxEngine would go on drawing it over the map */
    if (fits < PANEL_LAST_BOX_END)
        WD(CAMERA_W, 0);
    ECX = (uint32_t)fits;
    return fits > PANEL_SHORT_HEIGHT ? PANEL_BOXES_MORE : PANEL_BOXES_NONE;
}

MOD("whole_panel", NULL);
