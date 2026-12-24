#ifndef S4R_IOS_PLATFORM_H
#define S4R_IOS_PLATFORM_H

#include <SDL3/SDL.h>
#include <stdbool.h>

const char *ios_documents_path(void);
void ios_init(void);
void ios_show_launcher(void);

void android_touch(SDL_Window *window, const SDL_TouchFingerEvent *f, int w, int h);
void android_cancel_touch(void);
void android_cutout(int *left, int *top, int *right, int *bottom);
int ios_panel_inset(void);
float android_keyboard_cover(void);

#endif
