#include <math.h>
#include <SDL3/SDL.h>
#include "android.h"
#include "patchlist.h"
#include "rt.h"

typedef struct {
    SDL_FingerID id;
    float x, y;
} Finger;

static struct {
    Finger fingers[2];
    int count;
    bool dragging, ignore;
    float x, y, distance;
    Uint64 down;
} touch;

static void release_drag(void)
{
    if (touch.dragging)
        window_mouse_button(1, false);
    touch.dragging = false;
}

void android_cancel_touch(void)
{
    release_drag();
    touch.count = 0;
    touch.ignore = false;
}

/* SDL converts normalized touch coordinates through the same letterbox as the mouse. */
void android_touch(SDL_Window *window, const SDL_TouchFingerEvent *f, int w, int h)
{
    Finger *a = touch.fingers, *b = a + 1;
    if (f->type == SDL_EVENT_FINGER_CANCELED) {
        android_cancel_touch();
        return;
    }
    if (f->type == SDL_EVENT_FINGER_DOWN) {
        if (touch.count == 2) {
            if (SDL_TextInputActive(window))
                SDL_StopTextInput(window);
            else
                SDL_StartTextInput(window);
            return;
        }
        if (f->x < 0 || f->x >= w || f->y < 0 || f->y >= h)
            return;
        touch.fingers[touch.count++] = (Finger){f->fingerID, f->x, f->y};
        if (touch.count == 1) {
            touch.down = f->timestamp;
            touch.x = f->x;
            touch.y = f->y;
            touch.ignore = false;
            window_mouse_move((int)f->x, (int)f->y);
        } else {
            release_drag();
            touch.ignore = true;
            touch.distance = hypotf(a->x - b->x, a->y - b->y);
        }
        return;
    }
    int i = 0;
    while (i < touch.count && touch.fingers[i].id != f->fingerID)
        i++;
    if (i == touch.count)
        return;
    if (f->type == SDL_EVENT_FINGER_UP) {
        if (touch.dragging)
            release_drag();
        else if (!touch.ignore) {
            int button = f->timestamp - touch.down >= SDL_MS_TO_NS(450) ? 1 : 0;
            window_mouse_button(button, true);
            window_mouse_button(button, false);
        }
        touch.fingers[i] = touch.fingers[--touch.count];
        return;
    }
    touch.fingers[i].x = SDL_clamp(f->x, 0, w - 1);
    touch.fingers[i].y = SDL_clamp(f->y, 0, h - 1);
    if (touch.count == 2) {
        float d = hypotf(a->x - b->x, a->y - b->y);
        if (d < 8 || touch.distance < 8) {
            touch.distance = d;
            return;
        }
        /* The smooth wheel zoom takes deltas under a notch: a game step every 4 pixels, as
         * dragging with both buttons zooms (patches/s4/zoom.c). Without it, whole notches. */
        int delta = patch_on(P_WHEEL_ZOOM) ? (int)((d - touch.distance) * (120 / 5 / 4))
                    : d > touch.distance * 1.18f ? 120 : d * 1.18f < touch.distance ? -120 : 0;
        if (delta) {
            window_mouse_move((int)((a->x + b->x) / 2), (int)((a->y + b->y) / 2));
            window_wheel_delta(delta);
            touch.distance = patch_on(P_WHEEL_ZOOM) ? touch.distance + delta / (120.f / 5 / 4) : d;
        }
    } else if (!touch.ignore) {
        if (!touch.dragging && hypotf(a->x - touch.x, a->y - touch.y) > h / 60.f) {
            window_mouse_button(1, true);
            touch.dragging = true;
        }
        if (touch.dragging)
            window_mouse_move((int)a->x, (int)a->y);
    }
}
