#pragma once
#include <SDL3/SDL.h>
#include <stdbool.h>
#include <stddef.h>

extern char android_lib_dir[1024];
void android_init(void);
void android_pick(bool installer, const char *stage);
void android_selected(const char *path, const char *error);
bool android_fetch(const char *url, const char *dest, const char *accept, char *error, size_t n);
bool android_run(const char *const *args, void (*progress)(const char *), char *error, size_t n);
void android_cancel_touch(void);
void android_touch(SDL_Window *window, const SDL_TouchFingerEvent *f, int w, int h);
