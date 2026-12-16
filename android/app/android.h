#pragma once
#include <SDL3/SDL.h>
#include <stdbool.h>
#include <stddef.h>

extern char android_lib_dir[1024];
void android_init(void);
void android_pick(bool installer, const char *stage);
void android_selected(const char *path, const char *error);
/* the data folder: docs/android.md */
bool android_data_access(void);
void android_ask_access(void);
void android_access_done(bool granted);
void android_pick_data(void);
void android_data_picked(const char *path, const char *error);
void android_default_data_folder(char *out, size_t n);
bool android_data_folder(char *dir, size_t n);
bool android_keep_data_folder(const char *dir);
bool android_holds_data(const char *dir);
bool android_folder_free(const char *dir);
bool android_move_data(const char *from, const char *to, SDL_AtomicInt *done, SDL_AtomicInt *total, char *error,
                       size_t n);
bool android_move_log(const char *dir);
bool android_fetch(const char *url, const char *dest, const char *accept, char *error, size_t n);
bool android_run(const char *const *args, void (*progress)(const char *), char *error, size_t n);
/* the share of the window's height the screen keyboard covers, 0 when it is closed
 * (Android 11 and later) */
float android_keyboard_cover(void);
/* a camera cutout's strips at the window's edges, in its pixels (Android 11 and later) */
void android_cutout(int *left, int *top, int *right, int *bottom);
void android_cancel_touch(void);
void android_touch(SDL_Window *window, const SDL_TouchFingerEvent *f, int w, int h);
