/* wheel_zoom: the game's own wheel zoom (docs/game-notes.md, Window) also for parts of a
 * notch, at once, as dragging with both buttons zooms: a pinch on Android sends such parts. */
#include "addr.h"
#include "patchlist.h"

/* wheel delta short of a step */
static int32_t rest;

static bool from_wheel(void)
{
    uint32_t ret = RD(ESP);
    return ret == WHEEL_IN_RET || ret == WHEEL_IN_SHIFT_RET || ret == WHEEL_OUT_RET;
}

/* The case divides the delta by 120 before it counts 5 steps a notch; the event in ESI still
 * has the delta, so a step comes every 24 of it. Its sign always matches the call's. */
static void steps(void)
{
    rest += (int16_t)(RD(ESI + WHEEL_EVENT_VALUE) >> 16);
    int32_t n = rest / (120 / WHEEL_STEPS);
    rest %= 120 / WHEEL_STEPS;
    WD(ESP + 4, (uint32_t)(n < 0 ? -n : n));
}

MOD_REPLACE(FN_ZOOM_IN)
{
    if (patch_on(P_WHEEL_ZOOM) && from_wheel())
        steps();
    MOD_ORIGINAL(FN_ZOOM_IN);
}

MOD_REPLACE(FN_ZOOM_OUT)
{
    if (patch_on(P_WHEEL_ZOOM) && from_wheel())
        steps();
    MOD_ORIGINAL(FN_ZOOM_OUT);
}

MOD("wheel_zoom", NULL);
