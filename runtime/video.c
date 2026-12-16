/* The SDL3 window showing what the game presents through DirectDraw, called from the
 * guest thread; its renderer shares the Direct3D path's SDL_GPU device if there is one. */
#include <SDL3/SDL.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef __ANDROID__
#include "android.h"
#endif
#include "host.h"
#include "icon.h"
#include "launcher.h"
#include "mod.h"
#include "patchlist.h"
#include "rt.h"

static SDL_Window *window;
static SDL_Renderer *renderer;
static SDL_Texture *texture;
static int mode_w, mode_h, tex_w, tex_h;

/* the last frame, for the screenshot */
static uint16_t *last_frame;
static int last_w, last_h;
static int frame_w, frame_h;    /* last_frame's own size; a GPU frame changes last_w, last_h only */
static bool last_saved;
static bool cursor_shown = true;  /* applied when the window opens */
/* the last frame when the card drew it, read back only for a screenshot */
static GpuTex *last_gpu;
/* the game's focused text field (display mode pixels, width 0 for none), and how far the frame
 * is drawn higher so Android's screen keyboard leaves the field in sight */
static SDL_Rect text_field;
static float lift;
/* Android: frame pixels left of and above the frame, a camera cutout's strip kept black */
static SDL_FPoint pad;
static bool (*gui_test)(int x, int y);
static void fit_frame(bool again);
static SDL_Texture *gpu_view;           /* last_gpu wrapped for the renderer */
static GpuTex *gpu_view_of;

/* Pixel art scaled by a fraction (an 800x600 menu on a 1080-line screen): whole pixels, with
 * only their edges blended, so no rows come out doubled */
#if SDL_VERSION_ATLEAST(3, 4, 0)
#define PIXEL_SCALING SDL_SCALEMODE_PIXELART
#else
#define PIXEL_SCALING SDL_SCALEMODE_NEAREST
#endif

/* The largest whole multiple of the mode that fits 80% of the desktop:
 * an 800x600 menu would be tiny on a modern screen at 1:1. */
static int window_scale(SDL_DisplayID display, int w, int h)
{
    const SDL_DisplayMode *dm = SDL_GetDesktopDisplayMode(display);
    int scale = 1;
    while (dm && (scale + 1) * w <= dm->w * 4 / 5 && (scale + 1) * h <= dm->h * 4 / 5)
        scale++;
    return scale;
}

/* --display N, for a test window on another monitor than the one being played on */
static SDL_DisplayID window_display(void)
{
    if (!opt.display)
        return SDL_GetPrimaryDisplay();
    int n = 0;
    SDL_DisplayID *ids = SDL_GetDisplays(&n);
    if (!ids || opt.display < 1 || opt.display > n)
        fatal("--display %d: there are %d displays", opt.display, n);
    SDL_DisplayID id = ids[opt.display - 1];
    SDL_free(ids);
    SDL_Rect r;
    SDL_GetDisplayBounds(id, &r);
    rt_log("window on display %d, \"%s\", %dx%d at %d,%d", opt.display, SDL_GetDisplayName(id), r.w, r.h, r.x,
           r.y);
    return id;
}

/* the logo in all its sizes, largest first: SDL takes the first as the icon */
void video_window_icon(SDL_Window *w)
{
    SDL_Surface *icon = NULL;
    for (int i = 0; i < icon_count; i++) {
        const IconImage *im = &icon_images[i];
        SDL_Surface *s = SDL_CreateSurfaceFrom(im->w, im->h, SDL_PIXELFORMAT_RGBA32, (void *)im->rgba, im->w * 4);
        if (!s)
            continue;
        if (!icon) {
            icon = s;
            continue;
        }
        SDL_AddSurfaceAlternateImage(icon, s);
        SDL_DestroySurface(s);
    }
    if (icon && !SDL_SetWindowIcon(w, icon))
        rt_log("no window icon: %s", SDL_GetError());
    SDL_DestroySurface(icon);
}

/* the size chosen in the panel; the runtime's DirectDraw takes modes up to 4096 lines and columns */
static bool chosen_size(int *w, int *h)
{
    int cw = settings_get(SET_DISPLAY_WIDTH, 0), ch = settings_get(SET_DISPLAY_HEIGHT, 0);
    if (cw < 640 || ch < 480 || cw > 4096 || ch > 4096)
        return false;
    *w = cw, *h = ch;
    return true;
}

/* The chosen display_mode; unset, the window keeps the size it opened with. A chosen size
 * holds for the 800x600 menus too, scaled into it, so the screen and the window stay put. */
static void show_as_chosen(int w, int h)
{
#ifdef __ANDROID__
    return;
#endif
    int how = settings_get(SET_DISPLAY_MODE, -1);
    if (how < 0)
        return;
    bool chosen = chosen_size(&w, &h);
    SDL_DisplayID display = SDL_GetDisplayForWindow(window);
    if (!chosen && how == DISPLAY_FULLSCREEN) {
        /* no size chosen: the monitor's own mode, not the 4:3 mode the game ships */
        int dw, dh;
        if (video_desktop_size(&dw, &dh))
            w = dw, h = dh;
    }
    if (how == DISPLAY_WINDOW) {
        SDL_SetWindowFullscreen(window, false);
        int s = window_scale(display, w, h);
        SDL_SetWindowSize(window, w * s, h * s);
        return;
    }
    SDL_DisplayMode m;
    /* NULL is the desktop's own mode: borderless over the whole screen */
    bool exclusive = how == DISPLAY_FULLSCREEN && SDL_GetClosestFullscreenDisplayMode(display, w, h, 0.0f, false, &m);
    if (!SDL_SetWindowFullscreenMode(window, exclusive ? &m : NULL) || !SDL_SetWindowFullscreen(window, true))
        rt_log("display mode %d for %dx%d: %s", how, w, h, SDL_GetError());
}

void video_show_as_chosen(void)
{
    if (window)
        show_as_chosen(mode_w, mode_h);
}

void video_mode_size(int *w, int *h)
{
    *w = mode_w;
    *h = mode_h;
}

#ifdef __ANDROID__
/* the window's pixels beside a camera cutout, which a frame fills */
static bool screen_room(int *w, int *h)
{
    int l, t, r, b;
    if (!window || !SDL_GetWindowSizeInPixels(window, w, h))
        return false;
    android_cutout(&l, &t, &r, &b);
    *w -= l + r, *h -= t + b;
    return *w > 0 && *h > 0;
}

/* Android has one screen mode and no window: the panel offers that room's own size and smaller
 * ones of its shape down to the GUI's 600 lines, all filling it. Widths are kept to a multiple of
 * 4 (as desktop modes are) and rounded down, so the room's own size stays 1:1. */
static int screen_sizes(int (*sizes)[2], int max)
{
    static const int heights[] = {600, 720, 900, 1080, 1200, 1440, 1600, 2160};
    const int count = (int)(sizeof heights / sizeof *heights);
    int rw, rh, n = 0;
    if (!screen_room(&rw, &rh))
        return 0;
    for (int i = 0; i <= count && n < max; i++) {
        int h = i < count ? heights[i] : rh;
        if (i < count ? h >= rh && h != 600 : h <= 600)
            continue;
        int w = (int)((int64_t)rw * h / rh) & ~3;
        if (w < 800)
            w = 800;
        if (w > 4096)
            h = h * 4096 / w, w = 4096;
        sizes[n][0] = w, sizes[n][1] = h, n++;
    }
    return n;
}
#endif

/* The monitor's own mode: the size a game runs at when the player chose none; on Android the
 * screen beside a camera cutout. False before SDL opened, as in a headless run; the caller then
 * keeps the game's 1280x1024. */
bool video_desktop_size(int *w, int *h)
{
#ifdef __ANDROID__
    int s[16][2], n = screen_sizes(s, 16);
    if (n) {
        *w = s[n - 1][0], *h = s[n - 1][1];
        return true;
    }
#endif
    if (!SDL_WasInit(SDL_INIT_VIDEO))
        return false;
    const SDL_DisplayMode *m = SDL_GetDesktopDisplayMode(window ? SDL_GetDisplayForWindow(window) : window_display());
    if (!m)
        return false;
    *w = m->w;
    *h = m->h;
    return true;
}

/* The size a game runs at: the one chosen in the panel, else the monitor's own mode. On Android
 * the panel's row nearest the chosen height, so a size saved before, or on another screen, fills
 * this one too. */
bool video_game_size(int *w, int *h)
{
    if (!chosen_size(w, h))
        return video_desktop_size(w, h);
#ifdef __ANDROID__
    int s[16][2], n = screen_sizes(s, 16), best = 0;
    for (int i = 1; i < n; i++)
        if (abs(s[i][1] - *h) < abs(s[best][1] - *h))
            best = i;
    if (n)
        *w = s[best][0], *h = s[best][1];
#endif
    return true;
}

bool video_has_window_modes(void)
{
#ifdef __ANDROID__
    return false;
#else
    return true;
#endif
}

void video_gui_test(bool (*on_gui)(int x, int y)) { gui_test = on_gui; }

bool video_on_gui(int x, int y) { return gui_test && gui_test(x, y); }

int video_display_modes(int (*sizes)[2], int max)
{
#ifdef __ANDROID__
    int on_screen = screen_sizes(sizes, max);
    if (on_screen)
        return on_screen;
#endif
    static const int game_modes[][2] = {{800, 600}, {1024, 768}, {1280, 1024}};
    int n = 0;
    for (int i = 0; i < 3 && n < max; i++, n++)
        sizes[n][0] = game_modes[i][0], sizes[n][1] = game_modes[i][1];
    int count = 0;
    SDL_DisplayMode **modes = NULL;
    if (SDL_WasInit(SDL_INIT_VIDEO))
        modes = SDL_GetFullscreenDisplayModes(window ? SDL_GetDisplayForWindow(window) : window_display(), &count);
    for (int i = 0; modes && i < count && n < max; i++) {
        int w = modes[i]->w, h = modes[i]->h, k = 0;
        while (k < n && (sizes[k][0] != w || sizes[k][1] != h))
            k++;
        if (k == n && w >= 800 && h >= 600 && w <= 4096 && h <= 4096)
            sizes[n][0] = w, sizes[n][1] = h, n++;
    }
    SDL_free(modes);
    /* smallest first, by area, then width */
    for (int i = 1; i < n; i++)
        for (int k = i; k > 0 && (long)sizes[k][0] * sizes[k][1] < (long)sizes[k - 1][0] * sizes[k - 1][1]; k--) {
            int t0 = sizes[k][0], t1 = sizes[k][1];
            sizes[k][0] = sizes[k - 1][0], sizes[k][1] = sizes[k - 1][1];
            sizes[k - 1][0] = t0, sizes[k - 1][1] = t1;
        }
    return n;
}

void video_set_mode(int w, int h)
{
    mode_w = w;
    mode_h = h;
    if (opt.headless)
        return;
    if (!window) {
        SDL_SetHint(SDL_HINT_APP_NAME, "ReSettlered IV");
        SDL_SetHint(SDL_HINT_APP_ID, "resettlered4");
        if (!SDL_Init(SDL_INIT_VIDEO))
            fatal("SDL_Init: %s", SDL_GetError());
        SDL_DisplayID display = window_display();
        int s = window_scale(display, w, h);
        SDL_PropertiesID p = SDL_CreateProperties();
        SDL_SetStringProperty(p, SDL_PROP_WINDOW_CREATE_TITLE_STRING, "The Settlers IV");
        SDL_SetNumberProperty(p, SDL_PROP_WINDOW_CREATE_X_NUMBER, SDL_WINDOWPOS_CENTERED_DISPLAY(display));
        SDL_SetNumberProperty(p, SDL_PROP_WINDOW_CREATE_Y_NUMBER, SDL_WINDOWPOS_CENTERED_DISPLAY(display));
        SDL_SetNumberProperty(p, SDL_PROP_WINDOW_CREATE_WIDTH_NUMBER, w * s);
        SDL_SetNumberProperty(p, SDL_PROP_WINDOW_CREATE_HEIGHT_NUMBER, h * s);
#ifdef __ANDROID__
        SDL_SetBooleanProperty(p, SDL_PROP_WINDOW_CREATE_FULLSCREEN_BOOLEAN, true);
#else
        SDL_SetBooleanProperty(p, SDL_PROP_WINDOW_CREATE_RESIZABLE_BOOLEAN, true);
#endif
        window = SDL_CreateWindowWithProperties(p);
        SDL_DestroyProperties(p);
        if (!window)
            fatal("SDL window: %s", SDL_GetError());
#ifndef __ANDROID__
        video_window_icon(window);
#endif
        /* the GPU device only for the Direct3D path, so the software
         * path keeps the renderer it was tested with */
        struct SDL_GPUDevice *dev = render_on_gpu() ? gpu_device() : NULL;
        renderer = dev ? SDL_CreateGPURenderer(dev, window) : NULL;
        if (!renderer) {
            if (dev)
                rt_log("no renderer on the GPU device: %s", SDL_GetError());
            renderer = SDL_CreateRenderer(window, NULL);
        }
        if (!renderer)
            fatal("SDL renderer: %s", SDL_GetError());
        const SDL_DisplayMode *dm = SDL_GetDesktopDisplayMode(display);
        const char *name = SDL_GetDisplayName(display);
        char hz[24] = "";
        if (dm && dm->refresh_rate > 0)
            snprintf(hz, sizeof hz, " at %.0f Hz", (double)dm->refresh_rate);
        if (dm)
            rt_log("screen: %s, %dx%d%s, scale %.2f; renderer %s", name ? name : "unnamed", dm->w, dm->h, hz,
                   (double)SDL_GetDisplayContentScale(display), SDL_GetRendererName(renderer));
        video_apply_vsync();
        video_show_cursor(cursor_shown);
        /* WM_CHAR for typed text (player names, chat); on Android only while a field has the
         * focus (video_text_field), as the screen keyboard covers the game */
#ifndef __ANDROID__
        SDL_StartTextInput(window);
#endif
    }
    show_as_chosen(w, h);
    fit_frame(true);
    rt_log("display mode %dx%d", w, h);
}

/* --fps: frames shown per five seconds, for comparing builds */
static void count_frame(int w, int h)
{
    if (!opt.fps)
        return;
    static uint64_t since;
    static int frames;
    uint64_t now = SDL_GetTicks();
    if (!since)
        since = now;
    if (++frames, now - since >= 5000) {
        rt_log("fps %.1f (%dx%d)", frames * 1000.0 / (double)(now - since), w, h);
        since = now;
        frames = 0;
    }
}

/* Show frame rate: once a second, how many frames the game presented, their
 * spacing with the longest gap, and what presenting took, for the corner of
 * the window. SDL's 8x8 font, so the units are the labels in every language. */
static struct {
    uint64_t start, last, gap_max, present, present_max;
    int frames, shown;          /* shown: the setting, read once a second */
    char line[2][96];
} stats = {.shown = -1};

static void stats_frame(int w, int h, bool gpu)
{
    uint64_t now = host_time_us();
    if (!stats.start)
        stats.start = now;
    if (stats.last && now - stats.last > stats.gap_max)
        stats.gap_max = now - stats.last;
    stats.last = now;
    stats.frames++;
    if (now - stats.start < 1000000)
        return;
    double secs = (double)(now - stats.start) / 1e6;
    const SDL_DisplayMode *dm = window ? SDL_GetCurrentDisplayMode(SDL_GetDisplayForWindow(window)) : NULL;
    snprintf(stats.line[0], sizeof stats.line[0], "%3.0f fps  frame %4.1f ms  longest %5.1f ms",
             stats.frames / secs, secs * 1000 / stats.frames, (double)stats.gap_max / 1000);
    snprintf(stats.line[1], sizeof stats.line[1], "%dx%d %s  display %.0f Hz  present %4.1f (%4.1f) ms", w, h,
             gpu ? "gpu" : "software", dm ? dm->refresh_rate : 0.0, (double)stats.present / stats.frames / 1000,
             (double)stats.present_max / 1000);
    stats.start = now;
    stats.frames = 0;
    stats.gap_max = stats.present = stats.present_max = 0;
    stats.shown = settings_get(SET_SHOW_FPS, 0);
}

/* the lines over the frame, in screen pixels of a readable size */
static void stats_draw(void)
{
    if (stats.shown < 0)
        stats.shown = settings_get(SET_SHOW_FPS, 0);
    if (!stats.shown || !stats.line[0][0])
        return;
    /* the text goes into the game's logical picture, which SDL scales into the window */
    int ow, oh, lw, lh;
    SDL_RendererLogicalPresentation mode;
    SDL_GetCurrentRenderOutputSize(renderer, &ow, &oh);
    SDL_GetRenderLogicalPresentation(renderer, &lw, &lh, &mode);
    float f = mode != SDL_LOGICAL_PRESENTATION_DISABLED && lw > 0 && lh > 0
                  ? SDL_min((float)ow / (float)lw, (float)oh / (float)lh) : 1.f;
    float s = (oh >= 1400 ? 3.f : oh >= 700 ? 2.f : 1.f) / f;
    SDL_SetRenderScale(renderer, s, s);
    SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);
    SDL_SetRenderDrawColor(renderer, 0, 0, 0, 160);
    float x = pad.x / s, y = pad.y / s;
    SDL_FRect box = {x, y, 4 + 8.f * (float)SDL_max(strlen(stats.line[0]), strlen(stats.line[1])), 24};
    SDL_RenderFillRect(renderer, &box);
    SDL_SetRenderDrawColor(renderer, 255, 255, 160, 255);
    SDL_RenderDebugText(renderer, x + 2, y + 2, stats.line[0]);
    SDL_RenderDebugText(renderer, x + 2, y + 13, stats.line[1]);
    SDL_SetRenderScale(renderer, 1, 1);
}

/* The frame keeps its aspect and fills the window, with bars if needed. On Android a frame that
 * would reach under a camera cutout moves beside it: the logical size takes in the cutout's strip,
 * which stays black. Fitted again when the size, the window or the cutout (a turned phone) changes. */
static void fit_frame(bool again)
{
    static int fitted[8];
    int cut[4] = {0}, ow = 0, oh = 0;
#ifdef __ANDROID__
    android_cutout(&cut[0], &cut[1], &cut[2], &cut[3]);
    SDL_GetWindowSizeInPixels(window, &ow, &oh);
#endif
    int now[8] = {mode_w, mode_h, ow, oh, cut[0], cut[1], cut[2], cut[3]};
    if (!again && !memcmp(now, fitted, sizeof now))
        return;
    memcpy(fitted, now, sizeof now);
    pad = (SDL_FPoint){0, 0};
    int lw = mode_w, lh = mode_h, rw = ow - cut[0] - cut[2], rh = oh - cut[1] - cut[3];
    if (mode_w > 0 && mode_h > 0 && rw > 0 && rh > 0 && (cut[0] | cut[1] | cut[2] | cut[3])) {
        /* where plain letterboxing would put the frame */
        float s = SDL_min((float)ow / (float)mode_w, (float)oh / (float)mode_h);
        float x0 = ((float)ow - (float)mode_w * s) / 2, y0 = ((float)oh - (float)mode_h * s) / 2;
        if (x0 < (float)cut[0] || x0 < (float)cut[2] || y0 < (float)cut[1] || y0 < (float)cut[3]) {
            float f = SDL_min((float)rw / (float)mode_w, (float)rh / (float)mode_h);
            pad = (SDL_FPoint){(float)cut[0] / f, (float)cut[1] / f};
            lw += (int)SDL_ceilf((float)(cut[0] + cut[2]) / f);
            lh += (int)SDL_ceilf((float)(cut[1] + cut[3]) / f);
        }
    }
    SDL_SetRenderLogicalPresentation(renderer, lw, lh, SDL_LOGICAL_PRESENTATION_LETTERBOX);
}

/* Android: the frame goes up until the focused field, half its height again below it, ends
 * above the screen keyboard; never so far that the field leaves the top */
static void update_lift(void)
{
    lift = 0;
#ifdef __ANDROID__
    float covered = android_keyboard_cover();
    int ww, wh;
    float x, top;
    if (text_field.w <= 0 || covered <= 0 || !SDL_GetWindowSize(window, &ww, &wh) ||
        !SDL_RenderCoordinatesFromWindow(renderer, 0, (float)wh * (1 - covered), &x, &top))
        return;
    float bottom = (float)(text_field.y + text_field.h + text_field.h / 2);
    lift = SDL_clamp(bottom - (top - pad.y), 0, (float)text_field.y);
#endif
}

static void draw_frame(SDL_Texture *t)
{
    fit_frame(false);
    update_lift();
    SDL_FRect at = {pad.x, pad.y - lift, (float)mode_w, (float)mode_h};
    SDL_SetRenderDrawColor(renderer, 0, 0, 0, 255);
    SDL_RenderClear(renderer);
    if (t)
        SDL_RenderTexture(renderer, t, NULL, &at);
}

static void present(void)
{
    stats_draw();
    uint64_t t0 = host_time_us();
    SDL_RenderPresent(renderer);
    uint64_t took = host_time_us() - t0;
    stats.present += took;
    if (took > stats.present_max)
        stats.present_max = took;
}

void video_present_gpu(GpuTex *t, int w, int h)
{
    last_gpu = t;
    last_w = w;
    last_h = h;
    last_saved = false;
    count_frame(w, h);
    stats_frame(w, h, true);
    gpu_flush();
    if (renderer) {
        if (gpu_view_of != t) {
            if (gpu_view)
                SDL_DestroyTexture(gpu_view);
            SDL_PropertiesID props = SDL_CreateProperties();
            SDL_SetPointerProperty(props, SDL_PROP_TEXTURE_CREATE_GPU_TEXTURE_POINTER, gpu_tex_handle(t));
            SDL_SetNumberProperty(props, SDL_PROP_TEXTURE_CREATE_FORMAT_NUMBER, SDL_PIXELFORMAT_ABGR8888);
            SDL_SetNumberProperty(props, SDL_PROP_TEXTURE_CREATE_WIDTH_NUMBER, w);
            SDL_SetNumberProperty(props, SDL_PROP_TEXTURE_CREATE_HEIGHT_NUMBER, h);
            gpu_view = SDL_CreateTextureWithProperties(renderer, props);
            SDL_DestroyProperties(props);
            if (!gpu_view)
                fatal("showing a GPU frame: %s", SDL_GetError());
            SDL_SetTextureScaleMode(gpu_view, PIXEL_SCALING);
            gpu_view_of = t;
        }
        draw_frame(gpu_view);
        present();
    }
    video_pump();
}

/* gpu.c: a texture goes away; forget it if it was the frame shown */
void video_gpu_freed(GpuTex *t)
{
    if (gpu_view_of == t) {
        SDL_DestroyTexture(gpu_view);
        gpu_view = NULL;
        gpu_view_of = NULL;
    }
    if (last_gpu == t && !last_saved && opt.screenshot) {
        /* keep the picture for a screenshot at exit */
        uint16_t *f = realloc(last_frame, (size_t)last_w * last_h * 2);
        if (f) {
            last_frame = f;
            frame_w = last_w;
            frame_h = last_h;
            gpu_download_rgb565(t, last_frame);
        }
    }
    if (last_gpu == t)
        last_gpu = NULL;
}

void video_present_rgb565(uint32_t pixels, int pitch, int w, int h)
{
    last_gpu = NULL;
    if (!last_frame || frame_w != w || frame_h != h) {
        free(last_frame);
        last_frame = malloc((size_t)w * h * 2);
        if (!last_frame)
            fatal("out of memory for a %dx%d frame", w, h);
        frame_w = w;
        frame_h = h;
    }
    last_w = w;
    last_h = h;
    last_saved = false;
    count_frame(w, h);
    stats_frame(w, h, false);
    for (int y = 0; y < h; y++)
        memcpy(last_frame + (size_t)y * w, MEM_PTR(pixels) + (uint32_t)(y * pitch), (size_t)w * 2);
    if (!renderer)
        return;
    if (!texture || tex_w != w || tex_h != h) {
        if (texture)
            SDL_DestroyTexture(texture);
        texture = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_RGB565, SDL_TEXTUREACCESS_STREAMING, w, h);
        if (!texture)
            fatal("SDL texture: %s", SDL_GetError());
        SDL_SetTextureScaleMode(texture, PIXEL_SCALING);
        tex_w = w;
        tex_h = h;
    }
    SDL_UpdateTexture(texture, NULL, last_frame, w * 2);
    draw_frame(texture);
    present();
    video_pump();
}

/* Scripted clicks: press at the given time, release 100 ms later, so
 * the game sees the button down for a few frames as with a real click. */
typedef struct {
    unsigned ms;
    int x, y, stage;            /* 0 waiting, 1 pressed, 2 done */
} Click;

#define MAX_CLICKS 32
static Click clicks[MAX_CLICKS];
static int nclicks;

/* Scripted typing (--type MS:TEXT): each character as key down, WM_CHAR
 * and key up; '|' is Enter */
typedef struct {
    unsigned ms;
    char text[64];
    bool done;
} Typing;

static Typing typings[MAX_CLICKS];
static int ntypings;

void video_add_typing(unsigned ms, const char *text)
{
    if (ntypings == MAX_CLICKS)
        fatal("more than %d --type options", MAX_CLICKS);
    typings[ntypings].ms = ms;
    snprintf(typings[ntypings].text, sizeof typings[ntypings].text, "%s", text);
    ntypings++;
}

static void run_typings(void)
{
    uint64_t now = SDL_GetTicks();
    for (int i = 0; i < ntypings; i++) {
        Typing *t = &typings[i];
        if (t->done || now < t->ms)
            continue;
        t->done = true;
        rt_log("--type %u:%s", t->ms, t->text);
        for (const char *c = t->text; *c; c++) {
            if (*c == '|') {
                window_key(0x0d, 0x1c, false, true, false);
                window_char('\r');
                window_key(0x0d, 0x1c, false, false, false);
                continue;
            }
            int vk = *c >= 'a' && *c <= 'z' ? *c - 'a' + 'A' : (*c >= 'A' && *c <= 'Z') || (*c >= '0' && *c <= '9') ? *c : 0;
            if (vk)
                window_key(vk, 0, false, true, false);
            window_char((uint8_t)*c);
            if (vk)
                window_key(vk, 0, false, false, false);
        }
    }
}

void video_add_click(unsigned ms, int x, int y)
{
    if (nclicks == MAX_CLICKS)
        fatal("more than %d --click options", MAX_CLICKS);
    clicks[nclicks++] = (Click){ms, x, y, 0};
}

/* Scripted right-button drags (--drag MS:X,Y:DX,DY): press at X,Y, move by DX,DY every
 * 16 ms for a second from wherever the game put the pointer, then release. */
typedef struct {
    unsigned ms;
    int x, y, dx, dy, stage;    /* 0 waiting, 1 held, 2 done */
    uint64_t last;
} Drag;

static Drag drags[MAX_CLICKS];
static int ndrags;

void video_add_drag(unsigned ms, int x, int y, int dx, int dy)
{
    if (ndrags == MAX_CLICKS)
        fatal("more than %d --drag options", MAX_CLICKS);
    drags[ndrags++] = (Drag){ms, x, y, dx, dy, 0, 0};
}

static void run_drags(void)
{
    uint64_t now = SDL_GetTicks();
    for (int i = 0; i < ndrags; i++) {
        Drag *d = &drags[i];
        if (d->stage == 0 && now >= d->ms) {
            rt_log("--drag %u:%d,%d:%d,%d", d->ms, d->x, d->y, d->dx, d->dy);
            window_mouse_move(d->x, d->y);
            window_mouse_button(1, true);
            d->stage = 1;
            d->last = now;
        } else if (d->stage == 1 && now >= d->ms + 1000) {
            window_mouse_button(1, false);
            d->stage = 2;
        } else if (d->stage == 1 && now >= d->last + 16) {
            int cx, cy;
            window_cursor(&cx, &cy);
            window_mouse_move(cx + d->dx, cy + d->dy);
            d->last = now;
        }
    }
}

/* --wheel MS:X,Y:N: the pointer to X,Y, then N notches of the wheel */
typedef struct {
    unsigned ms;
    int x, y, notches;
    bool done;
} Wheel;

static Wheel wheels[MAX_CLICKS];
static int nwheels;

void video_add_wheel(unsigned ms, int x, int y, int notches)
{
    if (nwheels == MAX_CLICKS)
        fatal("more than %d --wheel options", MAX_CLICKS);
    wheels[nwheels++] = (Wheel){ms, x, y, notches, false};
}

static void run_wheels(void)
{
    uint64_t now = SDL_GetTicks();
    for (int i = 0; i < nwheels; i++) {
        Wheel *w = &wheels[i];
        if (!w->done && now >= w->ms) {
            rt_log("--wheel %u:%d,%d:%d", w->ms, w->x, w->y, w->notches);
            window_mouse_move(w->x, w->y);
            window_mouse_wheel(w->notches);
            w->done = true;
        }
    }
}

static void run_clicks(void)
{
    run_drags();
    run_wheels();
    uint64_t now = SDL_GetTicks();
    for (int i = 0; i < nclicks; i++) {
        Click *c = &clicks[i];
        if (c->stage == 0 && now >= c->ms) {
            rt_log("--click %u:%d,%d", c->ms, c->x, c->y);
            window_mouse_move(c->x, c->y);
            window_mouse_button(0, true);
            c->stage = 1;
        } else if (c->stage == 1 && now >= c->ms + 100) {
            window_mouse_button(0, false);
            c->stage = 2;
        }
    }
}

/* SDL key to Windows virtual key: letters by the layout (the key typing 'z' is VK_Z),
 * the rest by position; *ext marks the keys Windows flags as extended. */
static int virtual_key(const SDL_KeyboardEvent *k, bool *ext)
{
    *ext = false;
    SDL_Keycode kc = k->key;
    if (kc >= 'a' && kc <= 'z')
        return (int)(kc - 'a' + 'A');
    SDL_Scancode s = k->scancode;
    if (s >= SDL_SCANCODE_A && s <= SDL_SCANCODE_Z)
        return 'A' + (s - SDL_SCANCODE_A);
    if (s >= SDL_SCANCODE_1 && s <= SDL_SCANCODE_9)
        return '1' + (s - SDL_SCANCODE_1);
    if (s == SDL_SCANCODE_0)
        return '0';
    if (s >= SDL_SCANCODE_F1 && s <= SDL_SCANCODE_F12)
        return 0x70 + (s - SDL_SCANCODE_F1);
    if (s >= SDL_SCANCODE_KP_1 && s <= SDL_SCANCODE_KP_9)
        return 0x61 + (s - SDL_SCANCODE_KP_1);
    switch (s) {
    case SDL_SCANCODE_KP_0: return 0x60;
    case SDL_SCANCODE_RETURN: return 0x0d;
    case SDL_SCANCODE_KP_ENTER: *ext = true; return 0x0d;
    case SDL_SCANCODE_ESCAPE: return 0x1b;
    case SDL_SCANCODE_BACKSPACE: return 0x08;
    case SDL_SCANCODE_TAB: return 0x09;
    case SDL_SCANCODE_SPACE: return 0x20;
    case SDL_SCANCODE_PAUSE: return 0x13;
    case SDL_SCANCODE_LSHIFT: case SDL_SCANCODE_RSHIFT: return 0x10;
    case SDL_SCANCODE_RCTRL: *ext = true; return 0x11;
    case SDL_SCANCODE_LCTRL: return 0x11;
    case SDL_SCANCODE_RALT: *ext = true; return 0x12;
    case SDL_SCANCODE_LALT: return 0x12;
    case SDL_SCANCODE_KP_MULTIPLY: return 0x6a;
    case SDL_SCANCODE_KP_PLUS: return 0x6b;
    case SDL_SCANCODE_KP_MINUS: return 0x6d;
    case SDL_SCANCODE_KP_PERIOD: return 0x6e;
    case SDL_SCANCODE_KP_DIVIDE: *ext = true; return 0x6f;
    case SDL_SCANCODE_PAGEUP: *ext = true; return 0x21;
    case SDL_SCANCODE_PAGEDOWN: *ext = true; return 0x22;
    case SDL_SCANCODE_END: *ext = true; return 0x23;
    case SDL_SCANCODE_HOME: *ext = true; return 0x24;
    case SDL_SCANCODE_LEFT: *ext = true; return 0x25;
    case SDL_SCANCODE_UP: *ext = true; return 0x26;
    case SDL_SCANCODE_RIGHT: *ext = true; return 0x27;
    case SDL_SCANCODE_DOWN: *ext = true; return 0x28;
    case SDL_SCANCODE_INSERT: *ext = true; return 0x2d;
    case SDL_SCANCODE_DELETE: *ext = true; return 0x2e;
    default: return 0;
    }
}

/* the PC (set 1) scan code Windows reports in lParam, for the keys games
 * look at; 0 for the rest */
static int pc_scancode(SDL_Scancode s)
{
    static const struct { SDL_Scancode s; uint8_t pc; } map[] = {
        {SDL_SCANCODE_ESCAPE, 0x01}, {SDL_SCANCODE_RETURN, 0x1c}, {SDL_SCANCODE_SPACE, 0x39},
        {SDL_SCANCODE_BACKSPACE, 0x0e}, {SDL_SCANCODE_TAB, 0x0f}, {SDL_SCANCODE_LSHIFT, 0x2a},
        {SDL_SCANCODE_RSHIFT, 0x36}, {SDL_SCANCODE_LCTRL, 0x1d}, {SDL_SCANCODE_RCTRL, 0x1d},
        {SDL_SCANCODE_LALT, 0x38}, {SDL_SCANCODE_RALT, 0x38}, {SDL_SCANCODE_UP, 0x48},
        {SDL_SCANCODE_DOWN, 0x50}, {SDL_SCANCODE_LEFT, 0x4b}, {SDL_SCANCODE_RIGHT, 0x4d},
        {SDL_SCANCODE_F1, 0x3b}, {SDL_SCANCODE_F2, 0x3c}, {SDL_SCANCODE_F3, 0x3d}, {SDL_SCANCODE_F4, 0x3e},
        {SDL_SCANCODE_F5, 0x3f}, {SDL_SCANCODE_F6, 0x40}, {SDL_SCANCODE_F7, 0x41}, {SDL_SCANCODE_F8, 0x42},
        {SDL_SCANCODE_F9, 0x43}, {SDL_SCANCODE_F10, 0x44}, {SDL_SCANCODE_F11, 0x57}, {SDL_SCANCODE_F12, 0x58},
    };
    for (size_t i = 0; i < sizeof map / sizeof *map; i++)
        if (map[i].s == s)
            return map[i].pc;
    return 0;
}

/* UTF-8 text from SDL as WM_CHAR in Windows-1252, the game's code page;
 * characters outside it are dropped */
static void post_text(const char *t)
{
    static const uint16_t high[32] = {
        0x20ac, 0, 0x201a, 0x0192, 0x201e, 0x2026, 0x2020, 0x2021, 0x02c6, 0x2030, 0x0160, 0x2039, 0x0152, 0, 0x017d, 0,
        0, 0x2018, 0x2019, 0x201c, 0x201d, 0x2022, 0x2013, 0x2014, 0x02dc, 0x2122, 0x0161, 0x203a, 0x0153, 0, 0x017e,
        0x0178,
    };
    while (*t) {
        Uint32 cp = SDL_StepUTF8(&t, NULL);
        if (cp == '\b')
            continue;
        if (cp < 0x80 || (cp >= 0xa0 && cp <= 0xff)) {
            window_char((uint8_t)cp);
            continue;
        }
        for (int i = 0; i < 32; i++)
            if (high[i] && high[i] == cp)
                window_char((uint8_t)(0x80 + i));
    }
}

static int clamp_i(int v, int n) { return v < 0 ? 0 : v >= n ? n - 1 : v; }

/* The game draws its own pointer and hides the system one; the host
 * pointer follows ShowCursor and SetCursor the same way. */
/* the last frame again, after something else was drawn over the window */
static void show_last_frame(void)
{
    draw_frame(last_gpu ? gpu_view : texture);
    present();
}

/* the game pumps its queue every frame, so a test run ends there (or in the ReSettlered IV menu) */
static void end_test_run(void)
{
    if (opt.exit_after_ms && SDL_GetTicks() >= opt.exit_after_ms) {
        rt_log("--exit-after %u reached", opt.exit_after_ms);
        exit(0);
    }
}

/* a frame's time for the game's other threads (sound) while the page has the window */
static void page_wait(void)
{
    end_test_run();
    thread_wait(host_time_us() + 16000, NULL, NULL);
}

void video_game_menu(void)
{
    if (!window) {
        rt_log("the ReSettlered IV menu needs a window");
        return;
    }
    rt_log("the ReSettlered IV menu opens");
    SDL_SetRenderLogicalPresentation(renderer, 0, 0, SDL_LOGICAL_PRESENTATION_DISABLED);
    SDL_ShowCursor();
    launcher_game_menu(window, renderer, page_wait);
    video_show_cursor(cursor_shown);
    fit_frame(true);
    show_last_frame();
    rt_log("the ReSettlered IV menu closed");
}

void video_apply_vsync(void)
{
    int on = settings_get(SET_VSYNC, 1) != 0;
    if (renderer && !SDL_SetRenderVSync(renderer, on))
        rt_log("vsync %s: %s", on ? "on" : "off", SDL_GetError());
}

void video_show_cursor(bool show)
{
    cursor_shown = show;
    if (!window)
        return;
    if (show)
        SDL_ShowCursor();
    else
        SDL_HideCursor();
}

/* SDL reports the warp as the motion Windows sends after SetCursorPos. Only with
 * the input focus: Windows would take the pointer from whatever the player switched to. */
void video_warp_mouse(int x, int y)
{
    if (!window || !(SDL_GetWindowFlags(window) & SDL_WINDOW_INPUT_FOCUS))
        return;
    float wx, wy;
    if (SDL_RenderCoordinatesToWindow(renderer, (float)x + pad.x + 0.5f, (float)y + pad.y + 0.5f, &wx, &wy))
        SDL_WarpMouseInWindow(window, wx, wy);
}

void video_text_field(int x, int y, int w, int h)
{
    bool had = text_field.w > 0;
    if (had != (w > 0))
        DEBUG("text field %s at %d,%d %dx%d", w > 0 ? "focused" : "left", x, y, w, h);
    text_field = (SDL_Rect){x, y, w, h};
#ifdef __ANDROID__
    if (window && had != (w > 0)) {
        if (w > 0)
            SDL_StartTextInput(window);
        else
            SDL_StopTextInput(window);
    }
#endif
}

void video_pump(void)
{
    end_test_run();
    run_clicks();
    run_typings();
    window_scroll_keys();
    if (!window)
        return;
    SDL_Event e;
    while (SDL_PollEvent(&e)) {
#ifdef __ANDROID__
        /* Keep SDL's touch mouse for launcher pages, including the in-game menu. */
        if ((e.type == SDL_EVENT_MOUSE_MOTION && e.motion.which == SDL_TOUCH_MOUSEID) ||
            ((e.type == SDL_EVENT_MOUSE_BUTTON_DOWN || e.type == SDL_EVENT_MOUSE_BUTTON_UP) &&
             e.button.which == SDL_TOUCH_MOUSEID))
            continue;
#endif
        switch (e.type) {
#ifdef __ANDROID__
        case SDL_EVENT_WINDOW_FOCUS_LOST:
            android_cancel_touch();
            break;
        case SDL_EVENT_FINGER_DOWN:
        case SDL_EVENT_FINGER_MOTION:
        case SDL_EVENT_FINGER_UP:
        case SDL_EVENT_FINGER_CANCELED:
            if (!SDL_ConvertEventToRenderCoordinates(renderer, &e))
                break;
            e.tfinger.x -= pad.x;
            e.tfinger.y += lift - pad.y;
            /* a tap on the focused field brings back the keyboard the player closed */
            if (e.type == SDL_EVENT_FINGER_DOWN && text_field.w > 0 && !SDL_ScreenKeyboardShown(window) &&
                SDL_PointInRect(&(SDL_Point){(int)e.tfinger.x, (int)e.tfinger.y}, &text_field))
                SDL_StartTextInput(window);
            android_touch(window, &e.tfinger, mode_w, mode_h);
            break;
#endif
        case SDL_EVENT_QUIT:
            /* the game decides what closing means, as with Alt+F4 */
            window_post(0x10, 0, 0);    /* WM_CLOSE */
            break;
        case SDL_EVENT_KEY_DOWN:
        case SDL_EVENT_KEY_UP: {
            bool ext;
#ifdef __ANDROID__
            if (e.key.scancode == SDL_SCANCODE_AC_BACK)
                e.key.scancode = SDL_SCANCODE_ESCAPE;
#endif
            int vk = virtual_key(&e.key, &ext);
            bool down = e.type == SDL_EVENT_KEY_DOWN;
            if (vk)
                window_key(vk, pc_scancode(e.key.scancode), ext, down, e.key.repeat);
            /* Windows also sends WM_CHAR for Backspace, Tab, Enter and Escape, which SDL leaves out
             * of its text: the game's fields delete, take or drop what was typed with them. With
             * Alt it would be WM_SYSCHAR. */
            if (down && !(e.key.mod & SDL_KMOD_ALT) && (vk == 0x08 || vk == 0x09 || vk == 0x0d || vk == 0x1b))
                window_char((uint8_t)vk);
            break;
        }
        case SDL_EVENT_TEXT_INPUT:
            post_text(e.text.text);
            break;
        case SDL_EVENT_MOUSE_MOTION:
            SDL_ConvertEventToRenderCoordinates(renderer, &e);
            window_mouse_move(clamp_i((int)(e.motion.x - pad.x), mode_w),
                              clamp_i((int)(e.motion.y + lift - pad.y), mode_h));
            break;
        case SDL_EVENT_MOUSE_BUTTON_DOWN:
        case SDL_EVENT_MOUSE_BUTTON_UP: {
            /* SDL numbers left, middle, right; Windows left, right, middle */
            int b = e.button.button == SDL_BUTTON_LEFT ? 0 : e.button.button == SDL_BUTTON_RIGHT ? 1
                    : e.button.button == SDL_BUTTON_MIDDLE ? 2 : -1;
            SDL_ConvertEventToRenderCoordinates(renderer, &e);
            window_mouse_move(clamp_i((int)(e.button.x - pad.x), mode_w),
                              clamp_i((int)(e.button.y + lift - pad.y), mode_h));
            window_mouse_button(b, e.type == SDL_EVENT_MOUSE_BUTTON_DOWN);
            break;
        }
        case SDL_EVENT_MOUSE_WHEEL: {
            /* whole notches; touchpads deliver fractions */
            static float acc;
            acc += e.wheel.direction == SDL_MOUSEWHEEL_FLIPPED ? -e.wheel.y : e.wheel.y;
            int notches = (int)acc;
            if (notches) {
                acc -= (float)notches;
                window_mouse_wheel(notches);
            }
            break;
        }
        default:
            break;
        }
    }
}

char *video_pref_path(void)
{
    char *p = SDL_GetPrefPath("", "ReSettlered4");
    if (!p)
        fatal("no folder for user data: %s; give one with --user-dir", SDL_GetError());
    size_t n = strlen(p);
    while (n > 1 && (p[n - 1] == '/' || p[n - 1] == '\\'))
        p[--n] = 0;
    return p;
}

/* 24-bit bottom-up BMP: no library needed, and every viewer opens it */
void video_save_screenshot(void)
{
    /* a stop calls this, and exit() then again */
    if (!opt.screenshot || last_saved || (!last_frame && !last_gpu))
        return;
    if (last_gpu) {
        uint16_t *f = realloc(last_frame, (size_t)last_w * last_h * 2);
        if (!f)
            return;
        last_frame = f;
        frame_w = last_w;
        frame_h = last_h;
        gpu_download_rgb565(last_gpu, last_frame);
    }
    last_saved = true;
    FILE *f = fopen(opt.screenshot, "wb");
    if (!f) {
        rt_log("cannot write the screenshot %s", opt.screenshot);
        return;
    }
    uint32_t row = ((uint32_t)last_w * 3 + 3) & ~3u, size = 54 + row * (uint32_t)last_h;
    uint8_t hdr[54] = {'B', 'M'};
    uint32_t v[] = {size, 0, 54, 40, (uint32_t)last_w, (uint32_t)last_h};
    memcpy(hdr + 2, &v[0], 4);
    memcpy(hdr + 10, &v[2], 4);
    memcpy(hdr + 14, &v[3], 4);
    memcpy(hdr + 18, &v[4], 4);
    memcpy(hdr + 22, &v[5], 4);
    hdr[26] = 1;    /* planes */
    hdr[28] = 24;   /* bits per pixel */
    fwrite(hdr, 1, sizeof hdr, f);
    uint8_t *line = calloc(1, row);
    for (int y = last_h - 1; y >= 0; y--) {
        for (int x = 0; x < last_w; x++) {
            uint16_t p = last_frame[(size_t)y * last_w + x];
            uint8_t r = (uint8_t)((p >> 11) & 31), g = (uint8_t)((p >> 5) & 63), b = (uint8_t)(p & 31);
            line[3 * x] = (uint8_t)(b << 3 | b >> 2);
            line[3 * x + 1] = (uint8_t)(g << 2 | g >> 4);
            line[3 * x + 2] = (uint8_t)(r << 3 | r >> 2);
        }
        fwrite(line, 1, row, f);
    }
    free(line);
    fclose(f);
    rt_log("screenshot %dx%d written to %s", last_w, last_h, opt.screenshot);
}
