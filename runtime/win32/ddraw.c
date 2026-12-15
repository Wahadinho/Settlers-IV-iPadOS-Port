/* DirectDraw 7 for GfxEngine: RGB565 surfaces in guest memory, so Lock hands out
 * a pointer; video.c shows what reaches the primary. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "patchlist.h"
#include "rt.h"

/* from GfxEngine's own copies (dxguid) */
static const uint8_t IID_IDirectDraw7[16] = {0xc0, 0x5e, 0xe6, 0x15, 0x9c, 0x3b, 0xd2, 0x11,
                                             0xb9, 0x2f, 0x00, 0x60, 0x97, 0x97, 0xea, 0x5b};
static const uint8_t IID_IDirectDrawSurface7[16] = {0x80, 0x5a, 0x67, 0x06, 0x9b, 0x3b, 0xd2, 0x11,
                                                    0xb9, 0x2f, 0x00, 0x60, 0x97, 0x97, 0xea, 0x5b};
static const uint8_t IID_IDirect3D7[16] = {0x77, 0x9e, 0x04, 0xf5, 0x61, 0x48, 0xd2, 0x11,
                                           0xa4, 0x07, 0x00, 0xa0, 0xc9, 0x06, 0x29, 0xa8};

uint32_t d3d7_object(void);

#define DD_OK 0u
#define VIDMEM (64u << 20)      /* what the device reports as video memory */
#define E_NOINTERFACE 0x80004002u
#define DDERR_INVALIDPARAMS 0x80070057u
#define DDERR_INVALIDRECT 0x88760096u
#define DDERR_NOTFOUND 0x887600ffu
#define DDERR_NOTLOCKED 0x88760248u

enum {
    DDSD_CAPS = 0x1, DDSD_HEIGHT = 0x2, DDSD_WIDTH = 0x4, DDSD_PITCH = 0x8, DDSD_BACKBUFFERCOUNT = 0x20,
    DDSD_LPSURFACE = 0x800, DDSD_PIXELFORMAT = 0x1000, DDSD_CKSRCBLT = 0x10000, DDSD_REFRESHRATE = 0x40000,
};
enum {
    DDSCAPS_BACKBUFFER = 0x4, DDSCAPS_COMPLEX = 0x8, DDSCAPS_FLIP = 0x10, DDSCAPS_FRONTBUFFER = 0x20,
    DDSCAPS_OFFSCREENPLAIN = 0x40, DDSCAPS_PRIMARYSURFACE = 0x200, DDSCAPS_SYSTEMMEMORY = 0x800,
    DDSCAPS_TEXTURE = 0x1000, DDSCAPS_3DDEVICE = 0x2000, DDSCAPS_VIDEOMEMORY = 0x4000, DDSCAPS_VISIBLE = 0x8000,
    DDSCAPS_ZBUFFER = 0x20000, DDSCAPS_LOCALVIDMEM = 0x10000000,
};
enum { DDBLT_COLORFILL = 0x400, DDBLT_KEYSRC = 0x8000, DDBLT_KEYSRCOVERRIDE = 0x10000, DDBLT_ROP = 0x20000,
       DDBLT_DDFX = 0x800, DDBLT_KEYDEST = 0x2000, DDBLT_KEYDESTOVERRIDE = 0x4000 };
enum { DDCKEY_DESTBLT = 0x2, DDCKEY_SRCBLT = 0x8 };

/* DDSURFACEDESC2 (124 bytes) field offsets; DDSURFACEDESC (108) shares
 * them up to ddsCaps */
#define SD_FLAGS 4
#define SD_HEIGHT 8
#define SD_WIDTH 12
#define SD_PITCH 16
#define SD_BACKBUFFERS 20
#define SD_REFRESH 24
#define SD_SURFACE 36
#define SD_CKSRCBLT 64
#define SD_PIXELFORMAT 72
#define SD_CAPS 104

static uint32_t dd_obj, dd_refs, coop_hwnd, coop_flags;
static int mode_w, mode_h;

typedef struct {
    bool used;
    uint32_t obj, refs, caps;
    int w, h;
    uint32_t pitch, pixels;
    int back;                   /* the next surface in a flip chain, or -1 */
    bool chained;               /* part of a primary's chain, released with it */
    bool has_ck_src;
    uint16_t ck_src;
    uint32_t clipper;
    int locks;
    /* its DDPIXELFORMAT as created: RGB565 unless the game asked for
     * another 16-bit format (textures with alpha, z-buffers) */
    uint8_t pf[32];
    /* on the card (gpu.c), uploaded again when the pixels or the colour key change;
     * a surface Direct3D draws into lives only there from then on */
    GpuTex *gpu;
    bool gpu_owned;
    uint32_t version, gpu_version;
    bool gpu_keyed;
    uint16_t gpu_key;
    /* changed since the last upload, and what open locks may change (x0, y0, x1, y1);
     * GfxEngine loads single sprites into big cache pages */
    int dirty[4], locked[4];
    /* sharp_scaling: its last enlarged copy (a part of it at a size) as RGBA8, the colour
     * key as alpha, with its texture; big_dirty is what changed in it since, big_up what
     * the texture lacks */
    uint32_t *big;
    GpuTex *big_gpu;
    int big_src[4], big_w, big_h, big_dirty[4], big_up[4];
    bool big_keyed;
    uint16_t big_key;
    int big_live;               /* blits in a row that found the whole part changed */
} Surface;

#define MAX_SURFACES 256
static Surface surfaces[MAX_SURFACES];

typedef struct {
    bool used;
    uint32_t obj, refs, hwnd;
} Clipper;

#define MAX_CLIPPERS 8
static Clipper clippers[MAX_CLIPPERS];

static const char *const dd7_methods[] = {
    "QueryInterface", "AddRef", "Release", "Compact", "CreateClipper", "CreatePalette", "CreateSurface",
    "DuplicateSurface", "EnumDisplayModes", "EnumSurfaces", "FlipToGDISurface", "GetCaps", "GetDisplayMode",
    "GetFourCCCodes", "GetGDISurface", "GetMonitorFrequency", "GetScanLine", "GetVerticalBlankStatus",
    "Initialize", "RestoreDisplayMode", "SetCooperativeLevel", "SetDisplayMode", "WaitForVerticalBlank",
    "GetAvailableVidMem", "GetSurfaceFromDC", "RestoreAllSurfaces", "TestCooperativeLevel",
    "GetDeviceIdentifier", "StartModeTest", "EvaluateMode", NULL,
};

static const char *const surface7_methods[] = {
    "QueryInterface", "AddRef", "Release", "AddAttachedSurface", "AddOverlayDirtyRect", "Blt", "BltBatch",
    "BltFast", "DeleteAttachedSurface", "EnumAttachedSurfaces", "EnumOverlayZOrders", "Flip",
    "GetAttachedSurface", "GetBltStatus", "GetCaps", "GetClipper", "GetColorKey", "GetDC", "GetFlipStatus",
    "GetOverlayPosition", "GetPalette", "GetPixelFormat", "GetSurfaceDesc", "Initialize", "IsLost", "Lock",
    "ReleaseDC", "Restore", "SetClipper", "SetColorKey", "SetOverlayPosition", "SetPalette", "Unlock",
    "UpdateOverlay", "UpdateOverlayDisplay", "UpdateOverlayZOrder", "GetDDInterface", "PageLock",
    "PageUnlock", "SetSurfaceDesc", "SetPrivateData", "GetPrivateData", "FreePrivateData",
    "GetUniquenessValue", "ChangeUniquenessValue", "SetPriority", "GetPriority", "SetLOD", "GetLOD", NULL,
};

static const char *const clipper_methods[] = {
    "QueryInterface", "AddRef", "Release", "GetClipList", "GetHWnd", "Initialize", "IsClipListChanged",
    "SetClipList", "SetHWnd", NULL,
};

static Surface *surface_of(uint32_t obj, const char *fn)
{
    uint32_t i = obj ? COM_INDEX(obj) : MAX_SURFACES;
    if (i >= MAX_SURFACES || !surfaces[i].used || surfaces[i].obj != obj)
        fatal("%s: 0x%08x is not a surface, called from 0x%08x", fn, obj, RD(ESP));
    return &surfaces[i];
}

static Clipper *clipper_of(uint32_t obj, const char *fn)
{
    uint32_t i = obj ? COM_INDEX(obj) : MAX_CLIPPERS;
    if (i >= MAX_CLIPPERS || !clippers[i].used || clippers[i].obj != obj)
        fatal("%s: 0x%08x is not a clipper, called from 0x%08x", fn, obj, RD(ESP));
    return &clippers[i];
}

/* DDPIXELFORMAT of RGB565, the display's format */
static void rgb565_format(uint8_t pf[32])
{
    static const uint32_t f[8] = {32, 0x40 /* DDPF_RGB */, 0, 16, 0xf800, 0x07e0, 0x001f, 0};
    memcpy(pf, f, 32);
}

static uint32_t new_surface(int w, int h, uint32_t caps)
{
    int i = 0;
    while (i < MAX_SURFACES && surfaces[i].used)
        i++;
    if (i == MAX_SURFACES)
        fatal("more than %d DirectDraw surfaces", MAX_SURFACES);
    Surface *s = &surfaces[i];
    uint32_t pitch = ((uint32_t)w * 2 + 3) & ~3u;
    *s = (Surface){.used = true, .refs = 1, .caps = caps, .w = w, .h = h, .pitch = pitch, .back = -1};
    rgb565_format(s->pf);
    s->pixels = heap_alloc(process_heap(), pitch * (uint32_t)h, true);
    if (!s->pixels)
        fatal("out of guest memory for a %dx%d surface", w, h);
    s->obj = com_new(com_vtable("ddraw", "IDirectDrawSurface7", surface7_methods), (uint32_t)i);    TRACE("surface %d: %dx%d caps 0x%x at 0x%08x", i, w, h, caps, s->pixels);
    return s->obj;
}

static void free_surface(Surface *s)
{
    gpu_tex_free(s->gpu);
    gpu_tex_free(s->big_gpu);
    free(s->big);
    heap_free(process_heap(), s->pixels);
    com_free(s->obj);
    s->used = false;
}

static uint32_t RD32(const uint8_t *p)
{
    uint32_t v;
    memcpy(&v, p, 4);
    return v;
}

/* a channel of a 16-bit pixel scaled to 8 bits; 255 without a mask */
static uint32_t channel(uint16_t px, uint32_t mask)
{
    if (!mask)
        return 255;
    int shift = 0, bits = 0;
    while (!(mask >> shift & 1))
        shift++;
    while (mask >> (shift + bits) & 1)
        bits++;
    uint32_t v = (px & mask) >> shift, max = (1u << bits) - 1;
    return (v * 255 + max / 2) / max;
}

static uint32_t surface_bgra(const Surface *s, uint16_t color)
{
    uint32_t r = channel(color, RD32(s->pf + 16));
    uint32_t g = channel(color, RD32(s->pf + 20));
    uint32_t b = channel(color, RD32(s->pf + 24));
    return b | g << 8 | r << 16 | 0xff000000u;
}

/* 16-bit pixels to RGBA8 through a table per format and colour key: the
 * texture cache converts many pixels a frame */
typedef struct {
    uint32_t masks[4];
    bool keyed;
    uint16_t key;
    uint32_t *rgba;
} Lut;

static const uint32_t *lut(const Surface *s, bool keyed, uint16_t key)
{
    static Lut luts[8];
    static int next;
    uint32_t m[4] = {RD32(s->pf + 16), RD32(s->pf + 20), RD32(s->pf + 24),
                     (RD32(s->pf + 4) & 0x1) ? RD32(s->pf + 28) : 0};   /* alpha only with DDPF_ALPHAPIXELS */
    for (int i = 0; i < 8; i++)
        if (luts[i].rgba && !memcmp(luts[i].masks, m, sizeof m) && luts[i].keyed == keyed &&
            (!keyed || luts[i].key == key))
            return luts[i].rgba;
    Lut *l = &luts[next];
    next = (next + 1) % 8;
    if (!l->rgba && !(l->rgba = malloc(65536 * 4)))
        fatal("out of memory for a pixel table");
    memcpy(l->masks, m, sizeof m);
    l->keyed = keyed;
    l->key = key;
    for (uint32_t px = 0; px < 65536; px++) {
        uint32_t a = keyed && px == key ? 0 : channel((uint16_t)px, m[3]);
        l->rgba[px] = channel((uint16_t)px, m[0]) | channel((uint16_t)px, m[1]) << 8 |
                      channel((uint16_t)px, m[2]) << 16 | a << 24;
    }
    return l->rgba;
}

static void grow_rect(int r[4], int x0, int y0, int x1, int y1, int w, int h)
{
    x0 = x0 < 0 ? 0 : x0, y0 = y0 < 0 ? 0 : y0, x1 = x1 > w ? w : x1, y1 = y1 > h ? h : y1;
    if (x0 >= x1 || y0 >= y1)
        return;
    if (r[0] >= r[2]) {
        r[0] = x0, r[1] = y0, r[2] = x1, r[3] = y1;
        return;
    }
    r[0] = x0 < r[0] ? x0 : r[0], r[1] = y0 < r[1] ? y0 : r[1];
    r[2] = x1 > r[2] ? x1 : r[2], r[3] = y1 > r[3] ? y1 : r[3];
}

/* the surface's pixels as RGBA8 into its texture on the card: all of
 * them for a new texture or another colour key, else the changed part */
static void upload(Surface *s, bool keyed, uint16_t key)
{
    bool full = !s->gpu || s->gpu_keyed != keyed || (keyed && s->gpu_key != key);
    if (!s->gpu)
        s->gpu = gpu_tex_new(s->w, s->h);
    int x0 = 0, y0 = 0, x1 = s->w, y1 = s->h;
    if (!full) {
        if (s->dirty[0] >= s->dirty[2]) {
            s->gpu_version = s->version;
            return;
        }
        x0 = s->dirty[0], y0 = s->dirty[1], x1 = s->dirty[2], y1 = s->dirty[3];
    }
    const uint32_t *table = lut(s, keyed, key);
    int w = x1 - x0, h = y1 - y0;
    uint32_t *rgba = malloc((size_t)w * h * 4);
    if (!rgba)
        fatal("out of memory for a texture upload");
    for (int y = 0; y < h; y++) {
        const uint16_t *row = (const uint16_t *)(MEM_PTR(s->pixels) + (uint32_t)(y0 + y) * s->pitch) + x0;
        uint32_t *out = rgba + (size_t)y * w;
        for (int x = 0; x < w; x++)
            out[x] = table[row[x]];
    }
    gpu_tex_upload(s->gpu, rgba, x0, y0, w, h);
    free(rgba);
    s->gpu_version = s->version;
    s->gpu_keyed = keyed;
    s->gpu_key = key;
    s->dirty[0] = s->dirty[2] = 0;
}

/* the surface as a texture on the card, current, keyed as asked */
static GpuTex *gpu_source(Surface *s, bool keyed, uint16_t key)
{
    if (s->gpu_owned)
        fatal("a surface on the graphics card used as a blit source (not seen in the game yet), called from "
              "0x%08x",
              RD(ESP));
    if (!s->gpu || s->gpu_version != s->version || s->gpu_keyed != keyed || (keyed && s->gpu_key != key))
        upload(s, keyed, key);
    return s->gpu;
}

/* the CPU changed part of the surface */
static void touch_rect(Surface *s, int x0, int y0, int x1, int y1)
{
    s->version++;
    grow_rect(s->dirty, x0, y0, x1, y1, s->w, s->h);
    grow_rect(s->big_dirty, x0, y0, x1, y1, s->w, s->h);
}

static void touch(Surface *s) { touch_rect(s, 0, 0, s->w, s->h); }
static void own_on_gpu(Surface *s);
static void own_on_cpu(Surface *s);

static Surface *primary(void)
{
    for (int i = 0; i < MAX_SURFACES; i++)
        if (surfaces[i].used && (surfaces[i].caps & DDSCAPS_PRIMARYSURFACE))
            return &surfaces[i];
    return NULL;
}

static void present(void)
{
    Surface *p = primary();
    if (p && p->gpu_owned)
        video_present_gpu(p->gpu, p->w, p->h);
    else if (p)
        video_present_rgb565(p->pixels, (int)p->pitch, p->w, p->h);
}

static void put_pixel_format(const Surface *s, uint32_t pf)
{
    memcpy(MEM_PTR(pf), s->pf, 32);
}

/* fill a DDSURFACEDESC2 or DDSURFACEDESC the game passes (its dwSize says
 * which) */
static void describe(const Surface *s, uint32_t d, uint32_t surface_ptr)
{
    uint32_t size = RD(d);
    if (size != 124 && size != 108)
        fatal("surface description of %u bytes, called from 0x%08x", size, RD(ESP));
    memset(MEM_PTR(d) + 4, 0, size - 4);
    uint32_t flags = DDSD_CAPS | DDSD_HEIGHT | DDSD_WIDTH | DDSD_PITCH | DDSD_PIXELFORMAT;
    if (surface_ptr)
        flags |= DDSD_LPSURFACE;
    if (s->has_ck_src) {
        flags |= DDSD_CKSRCBLT;
        WD(d + SD_CKSRCBLT, s->ck_src);
        WD(d + SD_CKSRCBLT + 4, s->ck_src);
    }
    WD(d + SD_FLAGS, flags);
    WD(d + SD_HEIGHT, (uint32_t)s->h);
    WD(d + SD_WIDTH, (uint32_t)s->w);
    WD(d + SD_PITCH, s->pitch);
    WD(d + SD_SURFACE, surface_ptr);
    put_pixel_format(s, d + SD_PIXELFORMAT);
    WD(d + SD_CAPS, s->caps);
}

/* DirectDrawCreateEx(guid, lplpDD, iid, outer) */
static void dd_DirectDrawCreateEx(void)
{
    uint32_t guid = ARG(0), out = ARG(1), iid = ARG(2);
    if (guid > 2)
        fatal("DirectDrawCreateEx for a particular display device, called from 0x%08x", RD(ESP));
    if (!guid_is(iid, IID_IDirectDraw7)) {
        RET_STD(4, DDERR_INVALIDPARAMS);
        return;
    }
    if (dd_obj)
        fatal("a second DirectDraw object, called from 0x%08x", RD(ESP));
    dd_obj = com_new(com_vtable("ddraw", "IDirectDraw7", dd7_methods), 0);
    dd_refs = 1;
    WD(out, dd_obj);
    DEBUG("DirectDrawCreateEx: IDirectDraw7 0x%08x", dd_obj);
    RET_STD(4, DD_OK);
}

static void dd_QueryInterface(void)
{
    uint32_t iid = ARG(1), out = ARG(2);
    if (guid_is(iid, IID_IDirectDraw7)) {
        dd_refs++;
        WD(out, dd_obj);
        RET_STD(3, DD_OK);
        return;
    }
    if (guid_is(iid, IID_IDirect3D7)) {
        uint32_t d3d = d3d7_object();
        WD(out, d3d);
        DEBUG("IDirectDraw7::QueryInterface: IDirect3D7 0x%08x", d3d);
        RET_STD(3, DD_OK);
        return;
    }
    const uint8_t *g = MEM_PTR(iid);
    rt_log("IDirectDraw7::QueryInterface: interface %02x%02x%02x%02x-... not offered, called from 0x%08x", g[3],
           g[2], g[1], g[0], RD(ESP));
    WD(out, 0);
    RET_STD(3, E_NOINTERFACE);
}

static void dd_AddRef(void) { RET_STD(1, ++dd_refs); }

static void dd_Release(void)
{
    if (dd_refs)
        dd_refs--;
    RET_STD(1, dd_refs);
}

/* GetDeviceIdentifier(DDDEVICEIDENTIFIER2 *, flags): driver[512], description[512],
 * version, vendor, device, subsystem, revision, guid, WHQL level; only traced */
static void dd_GetDeviceIdentifier(void)
{
    uint32_t id = ARG(1);
    memset(MEM_PTR(id), 0, 0x42c);
    gstrcpy(id, "resettlered4");
    gstrcpy(id + 0x200, "ReSettlered IV software DirectDraw");
    RET_STD(3, DD_OK);
}

static void dd_SetCooperativeLevel(void)
{
    coop_hwnd = ARG(1);
    coop_flags = ARG(2);
    DEBUG("IDirectDraw7::SetCooperativeLevel(0x%08x, 0x%x)", coop_hwnd, coop_flags);
    RET_STD(3, DD_OK);
}

/* SetDisplayMode(w, h, bpp, refresh, flags): the software surfaces are
 * 16-bit only */
static void dd_SetDisplayMode(void)
{
    int w = (int)ARG(1), h = (int)ARG(2), bpp = (int)ARG(3);
    DEBUG("IDirectDraw7::SetDisplayMode(%d, %d, %d)", w, h, bpp);
    if (bpp != 16)
        fatal("display mode with %d bits per pixel, called from 0x%08x", bpp, RD(ESP));
    if (w < 1 || h < 1 || w > 4096 || h > 4096)
        fatal("display mode %dx%d, called from 0x%08x", w, h, RD(ESP));
    mode_w = w;
    mode_h = h;
    video_set_mode(w, h);
    if ((coop_flags & 0x11) == 0x11 && !window_cover_screen(coop_hwnd, w, h))  /* DDSCL_FULLSCREEN | DDSCL_EXCLUSIVE */
        return;
    RET_STD(6, DD_OK);
}

/* GetCaps(DDCAPS *driver, DDCAPS *emulation), DDCAPS_DX7 (380 bytes): GfxEngine
 * wants colour fill and source key blits and 8,000,000 bytes of video memory. */
static void dd_GetCaps(void)
{
    for (int k = 1; k <= 2; k++) {
        uint32_t c = ARG(k);
        if (!c)
            continue;
        uint32_t size = RD(c);
        if (size != 380)
            fatal("IDirectDraw7::GetCaps with a DDCAPS of %u bytes, called from 0x%08x", size, RD(ESP));
        memset(MEM_PTR(c) + 4, 0, size - 4);
        WD(c + 4, 0x1 | 0x40 | 0x200 | 0x400000 | 0x4000000); /* 3D, BLT, BLTSTRETCH, COLORKEY, BLTCOLORFILL */
        WD(c + 12, 0x200);                                      /* DDCKEYCAPS_SRCBLT */
        WD(c + 60, VIDMEM);                                     /* video memory total and free */
        WD(c + 64, VIDMEM);
    }
    RET_STD(3, DD_OK);
}

/* GetAvailableVidMem(DDSCAPS2 *, total *, free *): GetCaps' amount, all free,
 * since the surfaces live in guest memory */
static void dd_GetAvailableVidMem(void)
{
    if (ARG(2))
        WD(ARG(2), VIDMEM);
    if (ARG(3))
        WD(ARG(3), VIDMEM);
    RET_STD(4, DD_OK);
}

/* EnumDisplayModes(flags, filter, context, callback): the five 16-bit modes the
 * game's callback (0x18c100a0) looks for; callback(desc *, context), 0 stops */
static void dd_EnumDisplayModes(void)
{
    uint32_t filter = ARG(2), ctx = ARG(3), cb = ARG(4);
    static const int modes[][2] = {{640, 480}, {800, 600}, {1024, 768}, {1280, 1024}, {1600, 1200}};
    if (filter)
        fatal("IDirectDraw7::EnumDisplayModes with a filter, called from 0x%08x", RD(ESP));
    ESP -= 124;
    uint32_t d = ESP;
    for (size_t i = 0; i < sizeof modes / sizeof *modes; i++) {
        Surface s = {.w = modes[i][0], .h = modes[i][1], .pitch = (uint32_t)modes[i][0] * 2};
        /* the callback takes a mode only with 16 bits in its pixel format */
        rgb565_format(s.pf);
        WD(d, 124);
        describe(&s, d, 0);
        WD(d + SD_FLAGS, RD(d + SD_FLAGS) | DDSD_REFRESHRATE);
        WD(d + SD_REFRESH, 60);
        PUSH32(ctx);
        PUSH32(d);
        if (!guest_call(cb))
            return;
        if (!EAX)
            break;
    }
    ESP += 124;
    RET_STD(5, DD_OK);
}

static void dd_RestoreDisplayMode(void) { RET_STD(1, DD_OK); }
static void dd_TestCooperativeLevel(void) { RET_STD(1, DD_OK); }

static void dd_GetDisplayMode(void)
{
    uint32_t d = ARG(1);
    Surface s = {.w = mode_w, .h = mode_h, .pitch = (uint32_t)mode_w * 2};
    rgb565_format(s.pf);
    if (!mode_w)
        fatal("IDirectDraw7::GetDisplayMode before SetDisplayMode, called from 0x%08x", RD(ESP));
    describe(&s, d, 0);
    WD(d + SD_FLAGS, RD(d + SD_FLAGS) | DDSD_REFRESHRATE);
    WD(d + SD_REFRESH, 60);
    RET_STD(2, DD_OK);
}

/* CreateSurface(DDSURFACEDESC2 *, LPDIRECTDRAWSURFACE7 *, outer) */
static void dd_CreateSurface(void)
{
    uint32_t d = ARG(1), out = ARG(2);
    uint32_t flags = RD(d + SD_FLAGS), caps = (flags & DDSD_CAPS) ? RD(d + SD_CAPS) : 0;
    if (RD(d) != 124)
        fatal("IDirectDraw7::CreateSurface with a description of %u bytes", RD(d));
    /* 16-bit formats only: RGB with or without alpha (textures: 565, 1555,
     * 4444), and 16-bit z-buffers */
    uint8_t pf[32];
    rgb565_format(pf);
    if (flags & DDSD_PIXELFORMAT) {
        uint32_t p = d + SD_PIXELFORMAT, pflags = RD(p + 4);
        bool rgb16 = (pflags & ~0x1u) == 0x40 && RD(p + 12) == 16;      /* DDPF_RGB, maybe DDPF_ALPHAPIXELS */
        bool z16 = pflags == 0x400 && RD(p + 12) == 16;                  /* DDPF_ZBUFFER */
        if (!rgb16 && !z16)
            fatal("IDirectDraw7::CreateSurface with pixel format flags 0x%x, %u bits, masks %x %x %x %x, called "
                  "from 0x%08x",
                  pflags, RD(p + 12), RD(p + 16), RD(p + 20), RD(p + 24), RD(p + 28), RD(ESP));
        memcpy(pf, MEM_PTR(p), 32);
    }
    if ((caps & DDSCAPS_ZBUFFER) && !(flags & DDSD_PIXELFORMAT))
        fatal("IDirectDraw7::CreateSurface of a z-buffer without a pixel format, called from 0x%08x", RD(ESP));
    TRACE("IDirectDraw7::CreateSurface(flags 0x%x, caps 0x%x, %ux%u, %u back buffers)", flags, caps,
         RD(d + SD_WIDTH), RD(d + SD_HEIGHT), RD(d + SD_BACKBUFFERS));
    if (caps & DDSCAPS_PRIMARYSURFACE) {
        if (!mode_w)
            fatal("a primary surface without a display mode, called from 0x%08x", RD(ESP));
        if (primary())
            fatal("a second primary surface, called from 0x%08x", RD(ESP));
        uint32_t nback = (flags & DDSD_BACKBUFFERCOUNT) ? RD(d + SD_BACKBUFFERS) : 0;
        if (nback && !(caps & DDSCAPS_FLIP))
            fatal("back buffers without DDSCAPS_FLIP");
        if (nback > 2)
            fatal("a flip chain with %u back buffers", nback);
        uint32_t keep = caps & (DDSCAPS_COMPLEX | DDSCAPS_FLIP | DDSCAPS_3DDEVICE);
        uint32_t obj = new_surface(mode_w, mode_h,
                                   keep | DDSCAPS_PRIMARYSURFACE | DDSCAPS_VISIBLE | DDSCAPS_VIDEOMEMORY |
                                       DDSCAPS_LOCALVIDMEM | (nback ? DDSCAPS_FRONTBUFFER : 0));
        Surface *prev = surface_of(obj, "CreateSurface");
        for (uint32_t k = 0; k < nback; k++) {
            uint32_t b = new_surface(mode_w, mode_h,
                                     keep | (k == 0 ? DDSCAPS_BACKBUFFER : 0) | DDSCAPS_VIDEOMEMORY |
                                         DDSCAPS_LOCALVIDMEM);
            Surface *bs = surface_of(b, "CreateSurface");
            bs->chained = true;
            prev->back = (int)COM_INDEX(b);
            prev = bs;
        }
        DEBUG("primary surface %dx%d with %u back buffers", mode_w, mode_h, nback);
        WD(out, obj);
        RET_STD(4, DD_OK);
        return;
    }
    if (!(flags & DDSD_WIDTH) || !(flags & DDSD_HEIGHT))
        fatal("IDirectDraw7::CreateSurface without a size (caps 0x%x), called from 0x%08x", caps, RD(ESP));
    int w = (int)RD(d + SD_WIDTH), h = (int)RD(d + SD_HEIGHT);
    if (w < 1 || h < 1 || w > 8192 || h > 8192)
        fatal("IDirectDraw7::CreateSurface of %dx%d, called from 0x%08x", w, h, RD(ESP));
    if (!(caps & (DDSCAPS_SYSTEMMEMORY | DDSCAPS_VIDEOMEMORY)))
        caps |= DDSCAPS_VIDEOMEMORY | DDSCAPS_LOCALVIDMEM;
    if (!(caps & (DDSCAPS_3DDEVICE | DDSCAPS_TEXTURE | DDSCAPS_ZBUFFER)))
        caps |= DDSCAPS_OFFSCREENPLAIN;
    uint32_t obj = new_surface(w, h, caps);
    memcpy(surface_of(obj, "CreateSurface")->pf, pf, 32);
    if (flags & DDSD_CKSRCBLT) {
        Surface *s = surface_of(obj, "CreateSurface");
        s->has_ck_src = true;
        s->ck_src = (uint16_t)RD(d + SD_CKSRCBLT);
    }
    WD(out, obj);
    RET_STD(4, DD_OK);
}

/* CreateClipper(flags, LPDIRECTDRAWCLIPPER *, outer) */
static void dd_CreateClipper(void)
{
    int i = 0;
    while (i < MAX_CLIPPERS && clippers[i].used)
        i++;
    if (i == MAX_CLIPPERS)
        fatal("more than %d clippers", MAX_CLIPPERS);
    clippers[i] = (Clipper){true, com_new(com_vtable("ddraw", "IDirectDrawClipper", clipper_methods), (uint32_t)i), 1,
                            0};
    WD(ARG(2), clippers[i].obj);
    RET_STD(4, DD_OK);
}

static void clip_AddRef(void) { RET_STD(1, ++clipper_of(ARG(0), "IDirectDrawClipper::AddRef")->refs); }

static void clip_Release(void)
{
    Clipper *c = clipper_of(ARG(0), "IDirectDrawClipper::Release");
    uint32_t left = --c->refs;
    if (!left) {
        com_free(c->obj);
        c->used = false;
    }
    RET_STD(1, left);
}

/* The window covers the whole display mode, so clipping to the window is
 * clipping to the surface, which every Blt does anyway. */
static void clip_SetHWnd(void)
{
    clipper_of(ARG(0), "IDirectDrawClipper::SetHWnd")->hwnd = ARG(2);
    RET_STD(3, DD_OK);
}

static void clip_GetHWnd(void)
{
    WD(ARG(1), clipper_of(ARG(0), "IDirectDrawClipper::GetHWnd")->hwnd);
    RET_STD(2, DD_OK);
}

static void surf_QueryInterface(void)
{
    Surface *s = surface_of(ARG(0), "IDirectDrawSurface7::QueryInterface");
    if (guid_is(ARG(1), IID_IDirectDrawSurface7)) {
        s->refs++;
        WD(ARG(2), s->obj);
        RET_STD(3, DD_OK);
        return;
    }
    const uint8_t *g = MEM_PTR(ARG(1));
    rt_log("IDirectDrawSurface7::QueryInterface: interface %02x%02x%02x%02x-... not offered, called from 0x%08x",
           g[3], g[2], g[1], g[0], RD(ESP));
    WD(ARG(2), 0);
    RET_STD(3, E_NOINTERFACE);
}

static void surf_AddRef(void) { RET_STD(1, ++surface_of(ARG(0), "IDirectDrawSurface7::AddRef")->refs); }

static void surf_Release(void)
{
    Surface *s = surface_of(ARG(0), "IDirectDrawSurface7::Release");
    uint32_t left = --s->refs;
    if (!left && !s->chained) {
        /* a primary takes its back buffers along */
        for (int b = s->back; b >= 0;) {
            int next = surfaces[b].back;
            free_surface(&surfaces[b]);
            b = next;
        }
        free_surface(s);
    } else if (!left) {
        s->refs = 1;            /* lives as long as its primary */
    }
    RET_STD(1, left);
}

/* GetAttachedSurface(DDSCAPS2 *, LPDIRECTDRAWSURFACE7 *) */
static void surf_GetAttachedSurface(void)
{
    Surface *s = surface_of(ARG(0), "IDirectDrawSurface7::GetAttachedSurface");
    uint32_t want = RD(ARG(1));
    if ((want & DDSCAPS_BACKBUFFER) && s->back >= 0) {
        Surface *b = &surfaces[s->back];
        b->refs++;
        WD(ARG(2), b->obj);
        RET_STD(3, DD_OK);
        return;
    }
    if (want & ~(uint32_t)(DDSCAPS_BACKBUFFER | DDSCAPS_FLIP))
        fatal("IDirectDrawSurface7::GetAttachedSurface for caps 0x%x, called from 0x%08x", want, RD(ESP));
    WD(ARG(2), 0);
    RET_STD(3, DDERR_NOTFOUND);
}

static void surf_GetSurfaceDesc(void)
{
    describe(surface_of(ARG(0), "IDirectDrawSurface7::GetSurfaceDesc"), ARG(1), 0);
    RET_STD(2, DD_OK);
}

static void surf_GetCaps(void)
{
    uint32_t c = ARG(1);
    memset(MEM_PTR(c), 0, 16);
    WD(c, surface_of(ARG(0), "IDirectDrawSurface7::GetCaps")->caps);
    RET_STD(2, DD_OK);
}

static void surf_GetPixelFormat(void)
{
    put_pixel_format(surface_of(ARG(0), "IDirectDrawSurface7::GetPixelFormat"), ARG(1));
    RET_STD(2, DD_OK);
}

/* RECT pointer or NULL for the whole surface; false if it is outside */
static bool get_rect(const Surface *s, uint32_t r, int *x0, int *y0, int *x1, int *y1)
{
    if (!r) {
        *x0 = *y0 = 0;
        *x1 = s->w;
        *y1 = s->h;
        return true;
    }
    *x0 = (int32_t)RD(r);
    *y0 = (int32_t)RD(r + 4);
    *x1 = (int32_t)RD(r + 8);
    *y1 = (int32_t)RD(r + 12);
    return *x0 >= 0 && *y0 >= 0 && *x1 <= s->w && *y1 <= s->h && *x0 <= *x1 && *y0 <= *y1;
}

/* Lock(rect, DDSURFACEDESC2 *, flags, event): the pixels stay where they
 * are, so the pointer is valid until Unlock and beyond */
static void surf_Lock(void)
{
    Surface *s = surface_of(ARG(0), "IDirectDrawSurface7::Lock");
    own_on_cpu(s);
    int x0, y0, x1, y1;
    if (!get_rect(s, ARG(1), &x0, &y0, &x1, &y1)) {
        RET_STD(5, DDERR_INVALIDRECT);
        return;
    }
    s->locks++;
    grow_rect(s->locked, x0, y0, x1, y1, s->w, s->h);
    describe(s, ARG(2), s->pixels + (uint32_t)y0 * s->pitch + 2 * (uint32_t)x0);
    RET_STD(5, DD_OK);
}

static void surf_Unlock(void)
{
    Surface *s = surface_of(ARG(0), "IDirectDrawSurface7::Unlock");
    if (!s->locks) {
        RET_STD(2, DDERR_NOTLOCKED);
        return;
    }
    s->locks--;
    if (s->locked[0] < s->locked[2])
        touch_rect(s, s->locked[0], s->locked[1], s->locked[2], s->locked[3]);
    if (!s->locks)
        s->locked[0] = s->locked[2] = 0;
    if (s->caps & DDSCAPS_PRIMARYSURFACE)
        present();
    RET_STD(2, DD_OK);
}

/* GetDC(HDC *): GDI draws straight into the pixels, which never move, so
 * the DC needs no copy. The primary is shown again on ReleaseDC. */
static void surf_GetDC(void)
{
    Surface *s = surface_of(ARG(0), "IDirectDrawSurface7::GetDC");
    uint8_t rgb565[32];
    rgb565_format(rgb565);
    if (memcmp(s->pf + 4, rgb565 + 4, 28))
        fatal("IDirectDrawSurface7::GetDC on a surface that is not RGB565, called from 0x%08x", RD(ESP));
    own_on_cpu(s);
    s->locks++;
    WD(ARG(1), gdi_surface_dc(s->pixels, s->pitch, s->w, s->h));
    RET_STD(2, DD_OK);
}

static void surf_ReleaseDC(void)
{
    Surface *s = surface_of(ARG(0), "IDirectDrawSurface7::ReleaseDC");
    if (!gdi_release_surface_dc(ARG(1), s->pixels))
        fatal("IDirectDrawSurface7::ReleaseDC of 0x%08x, not a DC of this surface, called from 0x%08x", ARG(1),
              RD(ESP));
    s->locks--;
    touch(s);
    if (s->caps & DDSCAPS_PRIMARYSURFACE)
        present();
    RET_STD(2, DD_OK);
}

static void surf_IsLost(void)
{
    surface_of(ARG(0), "IDirectDrawSurface7::IsLost");
    RET_STD(1, DD_OK);
}

static void surf_Restore(void)
{
    surface_of(ARG(0), "IDirectDrawSurface7::Restore");
    RET_STD(1, DD_OK);
}

static void surf_SetClipper(void)
{
    Surface *s = surface_of(ARG(0), "IDirectDrawSurface7::SetClipper");
    if (ARG(1))
        clipper_of(ARG(1), "IDirectDrawSurface7::SetClipper");
    s->clipper = ARG(1);
    RET_STD(2, DD_OK);
}

/* SetColorKey(flags, DDCOLORKEY *): only source keys, as one color */
static void surf_SetColorKey(void)
{
    Surface *s = surface_of(ARG(0), "IDirectDrawSurface7::SetColorKey");
    uint32_t flags = ARG(1), ck = ARG(2);
    if (flags & ~(uint32_t)DDCKEY_SRCBLT)
        fatal("IDirectDrawSurface7::SetColorKey with flags 0x%x, called from 0x%08x", flags, RD(ESP));
    if (ck && RD(ck) != RD(ck + 4))
        fatal("IDirectDrawSurface7::SetColorKey with a color range 0x%x..0x%x", RD(ck), RD(ck + 4));
    s->has_ck_src = ck != 0;
    s->ck_src = ck ? (uint16_t)RD(ck) : 0;
    RET_STD(3, DD_OK);
}

static inline uint16_t *pix(const Surface *s, int x, int y)
{
    return (uint16_t *)(MEM_PTR(s->pixels) + (uint32_t)y * s->pitch) + x;
}

/* Sharp bilinear along one axis, n_src pixels enlarged to n_dst: pixel i shows source pixel a[i],
 * mixed with b[i] by w[i] / 256 where it covers the edge between them. Each source pixel thus
 * becomes a block of equal size, whatever the fraction, instead of nearest's one or two rows. */
static void sharp_axis(int n_src, int n_dst, int *a, int *b, int *w)
{
    for (int i = 0; i < n_dst; i++) {
        /* the pixel's centre and how far it reaches over its source pixel's edges, in steps of
         * 1 / (2 * n_dst) and 1 / (2 * n_src) of a source pixel */
        int64_t centre = (int64_t)(2 * i + 1) * n_src;
        int t = (int)(centre / (2 * n_dst)), rem = (int)(centre % (2 * n_dst));
        int left = n_src - rem, right = rem - 2 * n_dst + n_src;
        a[i] = b[i] = t;
        w[i] = 0;
        if (left > 0 && t > 0) {
            b[i] = t - 1;
            w[i] = (int)((int64_t)left * 256 / (2 * n_src));
        } else if (right > 0 && t + 1 < n_src) {
            b[i] = t + 1;
            w[i] = (int)((int64_t)right * 256 / (2 * n_src));
        }
    }
}

/* a and b, RGBA8, mixed with b's share w / 256, two channels per multiplication */
static inline uint32_t mix(uint32_t a, uint32_t b, int w)
{
    uint32_t v = (uint32_t)w, u = 256 - v;
    uint32_t rb = ((a & 0xff00ffu) * u + (b & 0xff00ffu) * v) >> 8 & 0xff00ffu;
    uint32_t ga = ((a >> 8 & 0xff00ffu) * u + (b >> 8 & 0xff00ffu) * v) & 0xff00ff00u;
    return rb | ga;
}

/* the enlarged copy's pixels x0..x1, y0..y1 from the source part sx0, sy0 */
static void sharp_fill(Surface *s, int sx0, int sy0, const int *xa, const int *xb, const int *xw, const int *ya,
                       const int *yb, const int *yw, int x0, int y0, int x1, int y1)
{
    const uint32_t *rgb = lut(s, false, 0);
    bool keyed = s->big_keyed;
    uint16_t key = s->big_key;
    for (int y = y0; y < y1; y++) {
        const uint16_t *ra = pix(s, sx0, sy0 + ya[y]), *rb = pix(s, sx0, sy0 + yb[y]);
        uint32_t *out = s->big + (size_t)y * s->big_w;
        for (int x = x0; x < x1; x++) {
            const uint16_t p[4] = {ra[xa[x]], ra[xb[x]], rb[xa[x]], rb[xb[x]]};
            /* the common cases first: inside a source pixel, or an edge without the colour key
             * (the minimap's picture changes whole every frame) */
            if (!xw[x] && !yw[y]) {
                out[x] = keyed && p[0] == key ? 0 : rgb[p[0]];
                continue;
            }
            if (!keyed || (p[0] != key && p[1] != key && p[2] != key && p[3] != key)) {
                out[x] = mix(mix(rgb[p[0]], rgb[p[1]], xw[x]), mix(rgb[p[2]], rgb[p[3]], xw[x]), yw[y]);
                continue;
            }
            const uint32_t wt[4] = {(uint32_t)((256 - xw[x]) * (256 - yw[y])), (uint32_t)(xw[x] * (256 - yw[y])),
                                    (uint32_t)((256 - xw[x]) * yw[y]), (uint32_t)(xw[x] * yw[y])};
            uint32_t r = 0, g = 0, b = 0, cover = 0;
            for (int k = 0; k < 4; k++) {
                if (!wt[k] || (s->big_keyed && p[k] == s->big_key))
                    continue;
                uint32_t c = rgb[p[k]];
                r += (c & 0xff) * wt[k], g += (c >> 8 & 0xff) * wt[k], b += (c >> 16 & 0xff) * wt[k];
                cover += wt[k];
            }
            /* keyed pixels count as transparent: the rest decides the colour, its share the alpha */
            out[x] = cover ? (r + cover / 2) / cover | ((g + cover / 2) / cover) << 8 |
                                 ((b + cover / 2) / cover) << 16 | (cover * 255 + 32768) / 65536 << 24
                           : 0;
        }
    }
}

/* the source part sx0..sx1, sy0..sy1 of s enlarged to dw x dh in s->big, computed again
 * only where the source changed since; what changed is added to big_up */
static void sharp_update(Surface *s, int sx0, int sy0, int sx1, int sy1, int dw, int dh, bool keyed, uint16_t key)
{
    int sw = sx1 - sx0, sh = sy1 - sy0;
    int *t = malloc(sizeof(int) * 3 * (size_t)(dw + dh));
    if (!t)
        fatal("out of memory for an enlarged blit");
    int *xa = t, *xb = xa + dw, *xw = xb + dw, *ya = xw + dw, *yb = ya + dh, *yw = yb + dh;
    sharp_axis(sw, dw, xa, xb, xw);
    sharp_axis(sh, dh, ya, yb, yw);
    bool full = !s->big || s->big_w != dw || s->big_h != dh || s->big_src[0] != sx0 || s->big_src[1] != sy0 ||
                s->big_src[2] != sx1 || s->big_src[3] != sy1 || s->big_keyed != keyed || (keyed && s->big_key != key);
    int x0 = 0, y0 = 0, x1 = dw, y1 = dh;
    if (full) {
        free(s->big);
        if (!(s->big = malloc((size_t)dw * dh * 4)))
            fatal("out of memory for an enlarged blit");
        if (s->big_gpu && (s->big_w != dw || s->big_h != dh)) {
            gpu_tex_free(s->big_gpu);
            s->big_gpu = NULL;
        }
        s->big_w = dw, s->big_h = dh, s->big_keyed = keyed, s->big_key = key;
        s->big_src[0] = sx0, s->big_src[1] = sy0, s->big_src[2] = sx1, s->big_src[3] = sy1;
    } else {
        if (s->big_dirty[0] >= s->big_dirty[2]) {
            free(t);
            return;
        }
        /* the enlarged pixels that read a changed source pixel */
        int c0 = s->big_dirty[0] - sx0, r0 = s->big_dirty[1] - sy0, c1 = s->big_dirty[2] - sx0, r1 = s->big_dirty[3] - sy0;
        x0 = dw, x1 = 0, y0 = dh, y1 = 0;
        for (int x = 0; x < dw; x++)
            if ((xa[x] >= c0 && xa[x] < c1) || (xb[x] >= c0 && xb[x] < c1))
                x0 = x < x0 ? x : x0, x1 = x + 1;
        for (int y = 0; y < dh; y++)
            if ((ya[y] >= r0 && ya[y] < r1) || (yb[y] >= r0 && yb[y] < r1))
                y0 = y < y0 ? y : y0, y1 = y + 1;
    }
    s->big_dirty[0] = s->big_dirty[2] = 0;
    if (x0 < x1 && y0 < y1) {
        sharp_fill(s, sx0, sy0, xa, xb, xw, ya, yb, yw, x0, y0, x1, y1);
        grow_rect(s->big_up, x0, y0, x1, y1, dw, dh);
    }
    free(t);
}

/* An enlargement of a whole-colour surface the CPU owns (the GUI at an interface size above
 * 100 %, the minimap's picture) goes through sharp_update unless sharp_scaling is off */
static bool sharp_blit(Surface *d, int dx0, int dy0, int dx1, int dy1, Surface *s, int sx0, int sy0, int sx1, int sy1,
                       bool keyed, uint16_t key)
{
    int dw = dx1 - dx0, dh = dy1 - dy0, sw = sx1 - sx0, sh = sy1 - sy0;
    uint8_t rgb565[32];
    rgb565_format(rgb565);
    if (d == s || s->gpu_owned || dw < sw || dh < sh || (dw == sw && dh == sh) || memcmp(s->pf + 4, rgb565 + 4, 28) ||
        !patch_on(P_SHARP_SCALING))
        return false;
    /* a part drawn anew for every frame (the minimap's picture) would be computed whole each
     * time: it stays nearest */
    bool whole = s->big_dirty[0] <= sx0 && s->big_dirty[1] <= sy0 && s->big_dirty[2] >= sx1 && s->big_dirty[3] >= sy1 &&
                 s->big_dirty[0] < s->big_dirty[2];
    s->big_live = whole ? s->big_live + 1 : 0;
    if (s->big_live > 2)
        return false;
    sharp_update(s, sx0, sy0, sx1, sy1, dw, dh, keyed, key);
    if (d->gpu_owned) {
        if (!s->big_gpu) {
            s->big_gpu = gpu_tex_new(dw, dh);
            s->big_up[0] = 0, s->big_up[1] = 0, s->big_up[2] = dw, s->big_up[3] = dh;
        }
        if (s->big_up[0] < s->big_up[2]) {
            int x0 = s->big_up[0], y0 = s->big_up[1], w = s->big_up[2] - x0, h = s->big_up[3] - y0;
            uint32_t *part = malloc((size_t)w * h * 4);
            if (!part)
                fatal("out of memory for a texture upload");
            for (int y = 0; y < h; y++)
                memcpy(part + (size_t)y * w, s->big + (size_t)(y0 + y) * dw + x0, (size_t)w * 4);
            gpu_tex_upload(s->big_gpu, part, x0, y0, w, h);
            free(part);
            s->big_up[0] = s->big_up[2] = 0;
        }
        gpu_blit(d->gpu, dx0, dy0, dx1, dy1, s->big_gpu, 0, 0, dw, dh, keyed);
        return true;
    }
    static uint16_t red[256], green[256], blue[256];
    if (!red[255])
        for (uint32_t i = 0; i < 256; i++) {
            red[i] = (uint16_t)((i * 31 + 127) / 255 << 11);
            green[i] = (uint16_t)((i * 63 + 127) / 255 << 5);
            blue[i] = (uint16_t)((i * 31 + 127) / 255);
        }
    touch_rect(d, dx0, dy0, dx1, dy1);
    for (int y = 0; y < dh; y++) {
        const uint32_t *in = s->big + (size_t)y * dw;
        uint16_t *out = pix(d, dx0, dy0 + y);
        for (int x = 0; x < dw; x++) {
            uint32_t c = in[x];
            /* without blending the colour key stays a hard edge, at half cover */
            if (c >> 24 >= 128)
                out[x] = red[c & 0xff] | green[c >> 8 & 0xff] | blue[c >> 16 & 0xff];
        }
    }
    return true;
}

/* copy src (sx0..sx1, sy0..sy1) to dst (dx0..dx1, dy0..dy1), stretching
 * by nearest neighbour; key: skip source pixels of that color */
static void blit(Surface *d, int dx0, int dy0, int dx1, int dy1, const Surface *s, int sx0, int sy0, int sx1,
                 int sy1, bool keyed, uint16_t key)
{
    int dw = dx1 - dx0, dh = dy1 - dy0, sw = sx1 - sx0, sh = sy1 - sy0;
    if (dw <= 0 || dh <= 0 || sw <= 0 || sh <= 0)
        return;
    if (memcmp(d->pf + 4, s->pf + 4, 28))
        fatal("blit between surfaces of different pixel formats (masks %x %x %x %x to %x %x %x %x), called from "
              "0x%08x",
              RD32(s->pf + 16), RD32(s->pf + 20), RD32(s->pf + 24), RD32(s->pf + 28), RD32(d->pf + 16),
              RD32(d->pf + 20), RD32(d->pf + 24), RD32(d->pf + 28), RD(ESP));
    if (sharp_blit(d, dx0, dy0, dx1, dy1, (Surface *)s, sx0, sy0, sx1, sy1, keyed, key))
        return;
    if (s->gpu_owned) {
        /* GfxEngine draws its scene into a surface and blits that to the back
         * buffer: the back buffer follows it onto the card */
        if (keyed)
            fatal("a colour keyed blit from a surface on the graphics card (not seen in the game yet), called "
                  "from 0x%08x",
                  RD(ESP));
        if (d == s) {
            /* the scene surface onto itself while the map scrolls (0x18c04632): one
             * pass cannot read and draw a texture, so through a copy SDL keeps until done */
            GpuTex *tmp = gpu_tex_new(sw, sh);
            gpu_blit(tmp, 0, 0, sw, sh, s->gpu, sx0, sy0, sx1, sy1, false);
            gpu_blit(d->gpu, dx0, dy0, dx1, dy1, tmp, 0, 0, sw, sh, false);
            gpu_tex_free(tmp);
            return;
        }
        own_on_gpu(d);
        gpu_blit(d->gpu, dx0, dy0, dx1, dy1, s->gpu, sx0, sy0, sx1, sy1, false);
        return;
    }
    if (d->gpu_owned) {
        gpu_blit(d->gpu, dx0, dy0, dx1, dy1, gpu_source((Surface *)s, keyed, key), sx0, sy0, sx1, sy1, keyed);
        return;
    }
    touch_rect(d, dx0, dy0, dx1, dy1);
    bool overlap = d == s;
    uint16_t *tmp = NULL;
    if (overlap) {
        /* a surface onto itself: read from a copy */
        tmp = malloc((size_t)sw * sh * 2);
        for (int y = 0; y < sh; y++)
            memcpy(tmp + (size_t)y * sw, pix(s, sx0, sy0 + y), (size_t)sw * 2);
    }
    for (int y = 0; y < dh; y++) {
        int sy = sh == dh ? y : (int)((int64_t)y * sh / dh);
        const uint16_t *src = overlap ? tmp + (size_t)sy * sw : pix(s, sx0, sy0 + sy);
        uint16_t *dst = pix(d, dx0, dy0 + y);
        if (sw == dw && !keyed) {
            memmove(dst, src, (size_t)dw * 2);
            continue;
        }
        for (int x = 0; x < dw; x++) {
            uint16_t p = src[sw == dw ? x : (int)((int64_t)x * sw / dw)];
            if (!keyed || p != key)
                dst[x] = p;
        }
    }
    free(tmp);
}

void ddraw_overlay(uint32_t obj, int x, int y, int w, int h, const uint32_t *rgba, bool changed)
{
    static GpuTex *tex;
    static int tex_w, tex_h;
    Surface *d = surface_of(obj, "ddraw_overlay");
    if (w <= 0 || h <= 0)
        return;
    if (d->gpu_owned) {
        if (!tex || tex_w < w || tex_h < h) {
            gpu_tex_free(tex);
            tex = gpu_tex_new(w, h);
            tex_w = w, tex_h = h;
            changed = true;
        }
        if (changed)
            gpu_tex_upload(tex, rgba, 0, 0, w, h);
        gpu_blit(d->gpu, x, y, x + w, y + h, tex, 0, 0, w, h, false);
        return;
    }
    if (RD32(d->pf + 16) != 0xf800 || RD32(d->pf + 20) != 0x7e0 || RD32(d->pf + 24) != 0x1f)
        return;
    int x0 = x < 0 ? 0 : x, y0 = y < 0 ? 0 : y, x1 = x + w > d->w ? d->w : x + w, y1 = y + h > d->h ? d->h : y + h;
    for (int py = y0; py < y1; py++) {
        const uint32_t *in = rgba + (size_t)(py - y) * w;
        uint16_t *out = pix(d, 0, py);
        for (int px = x0; px < x1; px++) {
            uint32_t c = in[px - x];
            out[px] = (uint16_t)((c & 0xf8) << 8 | (c >> 10 & 0x3f) << 5 | (c >> 19 & 0x1f));
        }
    }
    if (x0 < x1 && y0 < y1)
        touch_rect(d, x0, y0, x1, y1);
}

/* Blt(dst rect, src surface, src rect, flags, DDBLTFX *) */
static void surf_Blt(void)
{
    Surface *d = surface_of(ARG(0), "IDirectDrawSurface7::Blt");
    uint32_t drect = ARG(1), srcobj = ARG(2), srect = ARG(3), flags = ARG(4), fx = ARG(5);
    int dx0, dy0, dx1, dy1;
    bool dok = get_rect(d, drect, &dx0, &dy0, &dx1, &dy1);
    if (flags & (DDBLT_ROP | DDBLT_DDFX | DDBLT_KEYDEST | DDBLT_KEYDESTOVERRIDE | DDBLT_KEYSRCOVERRIDE))
        fatal("IDirectDrawSurface7::Blt with flags 0x%x, called from 0x%08x", flags, RD(ESP));
    if (!dok && !d->clipper) {
        RET_STD(6, DDERR_INVALIDRECT);
        return;
    }
    if (flags & DDBLT_COLORFILL) {
        /* DDBLTFX.dwFillColor is at offset 80 */
        uint16_t c = (uint16_t)RD(fx + 80);
        int x0 = dx0 < 0 ? 0 : dx0, y0 = dy0 < 0 ? 0 : dy0;
        int x1 = dx1 > d->w ? d->w : dx1, y1 = dy1 > d->h ? d->h : dy1;
        if (d->gpu_owned) {
            gpu_fill(d->gpu, x0, y0, x1, y1, surface_bgra(d, c));
        } else {
            for (int y = y0; y < y1; y++)
                for (int x = x0; x < x1; x++)
                    *pix(d, x, y) = c;
            touch_rect(d, x0, y0, x1, y1);
        }
    } else {
        Surface *s = surface_of(srcobj, "IDirectDrawSurface7::Blt source");
        int sx0, sy0, sx1, sy1;
        if (!get_rect(s, srect, &sx0, &sy0, &sx1, &sy1)) {
            RET_STD(6, DDERR_INVALIDRECT);
            return;
        }
        if (!dok) {
            /* a clipper: cut the destination to the surface, the source
             * along with it when the sizes match */
            if (dx1 - dx0 != sx1 - sx0 || dy1 - dy0 != sy1 - sy0)
                fatal("IDirectDrawSurface7::Blt: a clipped stretch, called from 0x%08x", RD(ESP));
            if (dx0 < 0) sx0 -= dx0, dx0 = 0;
            if (dy0 < 0) sy0 -= dy0, dy0 = 0;
            if (dx1 > d->w) sx1 -= dx1 - d->w, dx1 = d->w;
            if (dy1 > d->h) sy1 -= dy1 - d->h, dy1 = d->h;
        }
        bool keyed = (flags & DDBLT_KEYSRC) && s->has_ck_src;
        blit(d, dx0, dy0, dx1, dy1, s, sx0, sy0, sx1, sy1, keyed, s->ck_src);
    }
    if (d->caps & DDSCAPS_PRIMARYSURFACE)
        present();
    RET_STD(6, DD_OK);
}

/* BltFast(x, y, src surface, src rect, trans): no clipping, no stretch */
static void surf_BltFast(void)
{
    Surface *d = surface_of(ARG(0), "IDirectDrawSurface7::BltFast");
    int x = (int)ARG(1), y = (int)ARG(2);
    Surface *s = surface_of(ARG(3), "IDirectDrawSurface7::BltFast source");
    uint32_t trans = ARG(5);
    int sx0, sy0, sx1, sy1;
    if (trans & 0x2)            /* DDBLTFAST_DESTCOLORKEY */
        fatal("IDirectDrawSurface7::BltFast with a destination color key, called from 0x%08x", RD(ESP));
    if (!get_rect(s, ARG(4), &sx0, &sy0, &sx1, &sy1) || x < 0 || y < 0 || x + (sx1 - sx0) > d->w ||
        y + (sy1 - sy0) > d->h) {
        RET_STD(6, DDERR_INVALIDRECT);
        return;
    }
    bool keyed = (trans & 0x1) && s->has_ck_src; /* DDBLTFAST_SRCCOLORKEY */
    blit(d, x, y, x + (sx1 - sx0), y + (sy1 - sy0), s, sx0, sy0, sx1, sy1, keyed, s->ck_src);
    if (d->caps & DDSCAPS_PRIMARYSURFACE)
        present();
    RET_STD(6, DD_OK);
}

/* Flip(override, flags): the pixels move along the chain, the objects stay */
static void surf_Flip(void)
{
    Surface *p = surface_of(ARG(0), "IDirectDrawSurface7::Flip");
    if (!(p->caps & DDSCAPS_PRIMARYSURFACE) || p->back < 0)
        fatal("IDirectDrawSurface7::Flip on a surface without a flip chain, called from 0x%08x", RD(ESP));
    if (ARG(1))
        fatal("IDirectDrawSurface7::Flip to a particular surface, called from 0x%08x", RD(ESP));
    /* the buffers move along the chain; on the card with them */
    uint32_t first = p->pixels, first_v = p->version, first_gv = p->gpu_version;
    GpuTex *first_gpu = p->gpu;
    bool first_owned = p->gpu_owned;
    Surface *s = p;
    while (s->back >= 0) {
        Surface *n = &surfaces[s->back];
        s->pixels = n->pixels;
        s->gpu = n->gpu;
        s->gpu_owned = n->gpu_owned;
        s->version = n->version;
        s->gpu_version = n->gpu_version;
        s = n;
    }
    s->pixels = first;
    s->gpu = first_gpu;
    s->gpu_owned = first_owned;
    s->version = first_v;
    s->gpu_version = first_gv;
    present();
    RET_STD(3, DD_OK);
}

static void surf_GetDDInterface(void)
{
    surface_of(ARG(0), "IDirectDrawSurface7::GetDDInterface");
    dd_refs++;
    WD(ARG(1), dd_obj);
    RET_STD(2, DD_OK);
}

bool ddraw_is_3d_surface(uint32_t obj)
{
    uint32_t i = obj ? COM_INDEX(obj) : MAX_SURFACES;
    return i < MAX_SURFACES && surfaces[i].used && surfaces[i].obj == obj && (surfaces[i].caps & DDSCAPS_3DDEVICE);
}

/* IDirect3DDevice7::Load: the src rect (NULL: all of src) to dx, dy of
 * dst; both are textures of one format */
bool ddraw_load(uint32_t dst, int dx, int dy, uint32_t src, uint32_t rect)
{
    if (!ddraw_is_texture(dst) || !ddraw_is_texture(src))
        return false;
    Surface *d = &surfaces[COM_INDEX(dst)], *s = &surfaces[COM_INDEX(src)];
    int x0, y0, x1, y1;
    if (!get_rect(s, rect, &x0, &y0, &x1, &y1))
        return false;
    blit(d, dx, dy, dx + (x1 - x0), dy + (y1 - y0), s, x0, y0, x1, y1, false, 0);
    return true;
}

/* d3d.c: the surface Direct3D draws into, on the card from now on; what
 * the CPU drew into it so far goes along */
GpuTex *ddraw_gpu_target(uint32_t obj)
{
    Surface *s = surface_of(obj, "Direct3D render target");
    own_on_gpu(s);
    return s->gpu;
}

/* A lock would download the scene just to change its outline pixels. */
bool ddraw_gpu_outline(uint32_t obj, uint32_t rect, uint16_t color)
{
    Surface *s = surface_of(obj, "DirectDraw outline");
    if (!s->gpu_owned)
        return false;

    int ax = (int32_t)RD(rect), ay = (int32_t)RD(rect + 4);
    int bx = (int32_t)RD(rect + 8), by = (int32_t)RD(rect + 12);
    int x0 = ax < bx ? ax : bx, y0 = ay < by ? ay : by;
    int x1 = ax > bx ? ax : bx, y1 = ay > by ? ay : by;
    if (x0 < 0) x0 = 0;
    if (y0 < 0) y0 = 0;
    if (x1 >= s->w) x1 = s->w - 1;
    if (y1 >= s->h) y1 = s->h - 1;
    if (x0 > x1 || y0 > y1)
        return true;

    uint32_t bgra = surface_bgra(s, color);
    gpu_fill(s->gpu, x0, y0, x1 + 1, y0 + 1, bgra);
    gpu_fill(s->gpu, x0, y1, x1 + 1, y1 + 1, bgra);
    gpu_fill(s->gpu, x0, y0, x0 + 1, y1 + 1, bgra);
    gpu_fill(s->gpu, x1, y0, x1 + 1, y1 + 1, bgra);
    return true;
}

/* from now on the surface's pixels live on the card */
static void own_on_gpu(Surface *s)
{
    if (!s->gpu_owned) {
        if (s->locks)
            fatal("a locked surface becomes a Direct3D render target, called from 0x%08x", RD(ESP));
        upload(s, false, 0);
        s->gpu_owned = true;
        TRACE("surface %d now on the graphics card", (int)(s - surfaces));
    }
}

/* The CPU wants pixels the card owns: they come back into guest memory. GfxEngine
 * does this every frame with the landscape in hardware and the objects in software. */
static void own_on_cpu(Surface *s)
{
    if (!s->gpu_owned)
        return;
    uint8_t rgb565[32];
    rgb565_format(rgb565);
    if (memcmp(s->pf + 4, rgb565 + 4, 28))
        fatal("a surface on the graphics card that is not RGB565 goes back to the CPU, called from 0x%08x",
              RD(ESP));
    uint16_t *px = malloc((size_t)s->w * s->h * 2);
    if (!px)
        fatal("out of memory for a surface download");
    gpu_download_rgb565(s->gpu, px);
    for (int y = 0; y < s->h; y++)
        memcpy(MEM_PTR(s->pixels) + (uint32_t)y * s->pitch, px + (size_t)y * s->w, (size_t)s->w * 2);
    free(px);
    s->gpu_owned = false;
    s->gpu_version = s->version;
    /* its enlarged copy reads the pixels again */
    s->big_dirty[0] = 0, s->big_dirty[1] = 0, s->big_dirty[2] = s->w, s->big_dirty[3] = s->h;
    s->gpu_keyed = false;
    s->dirty[0] = s->dirty[2] = 0;
    TRACE("surface %d back from the graphics card", (int)(s - surfaces));
}

/* the rectangle ddraw_keep_rect set aside: on the card or in host memory, as the surface was */
static struct {
    Surface *s;
    int x, y, w, h;
    bool on_gpu;
    GpuTex *tex;
    int tex_w, tex_h;
    uint16_t *px;
    size_t px_cap;
} kept;

void ddraw_keep_rect(uint32_t obj, int x, int y, int w, int h)
{
    Surface *s = surface_of(obj, "ddraw_keep_rect");
    int x1 = x + w > s->w ? s->w : x + w, y1 = y + h > s->h ? s->h : y + h;
    x = x < 0 ? 0 : x, y = y < 0 ? 0 : y;
    kept.s = NULL;
    if (x >= x1 || y >= y1)
        return;
    w = x1 - x, h = y1 - y;
    kept.x = x, kept.y = y, kept.w = w, kept.h = h, kept.on_gpu = s->gpu_owned;
    if (s->gpu_owned) {
        if (!kept.tex || kept.tex_w < w || kept.tex_h < h) {
            gpu_tex_free(kept.tex);
            kept.tex = gpu_tex_new(w, h);
            kept.tex_w = w, kept.tex_h = h;
        }
        gpu_blit(kept.tex, 0, 0, w, h, s->gpu, x, y, x1, y1, false);
    } else {
        if ((size_t)w * h > kept.px_cap) {
            free(kept.px);
            if (!(kept.px = malloc((size_t)w * h * 2)))
                fatal("out of memory for a kept rectangle");
            kept.px_cap = (size_t)w * h;
        }
        for (int r = 0; r < h; r++)
            memcpy(kept.px + (size_t)r * w, pix(s, x, y + r), (size_t)w * 2);
    }
    kept.s = s;
}

void ddraw_put_back_rect(void)
{
    Surface *s = kept.s;
    kept.s = NULL;
    if (!s || !s->used || s->gpu_owned != kept.on_gpu)
        return;
    if (s->gpu_owned) {
        gpu_blit(s->gpu, kept.x, kept.y, kept.x + kept.w, kept.y + kept.h, kept.tex, 0, 0, kept.w, kept.h, false);
        return;
    }
    for (int r = 0; r < kept.h; r++)
        memcpy(pix(s, kept.x, kept.y + r), kept.px + (size_t)r * kept.w, (size_t)kept.w * 2);
    touch_rect(s, kept.x, kept.y, kept.x + kept.w, kept.y + kept.h);
}

/* d3d.c: a texture as the card has to see it */
GpuTex *ddraw_gpu_texture(uint32_t obj)
{
    Surface *s = surface_of(obj, "Direct3D texture");
    /* a colour key on a texture would have to become alpha here; GfxEngine
     * uses textures with alpha instead */
    if (s->has_ck_src)
        fatal("a texture with a colour key (not seen in the game yet), called from 0x%08x", RD(ESP));
    return gpu_source(s, false, 0);
}

bool ddraw_is_texture(uint32_t obj)
{
    uint32_t i = obj ? COM_INDEX(obj) : MAX_SURFACES;
    return i < MAX_SURFACES && surfaces[i].used && surfaces[i].obj == obj && (surfaces[i].caps & DDSCAPS_TEXTURE);
}

const NativeExport ddraw_exports[] = {
    {"ddraw", "DirectDrawCreateEx", dd_DirectDrawCreateEx},
    {"ddraw", "IDirectDraw7::QueryInterface", dd_QueryInterface},
    {"ddraw", "IDirectDraw7::AddRef", dd_AddRef},
    {"ddraw", "IDirectDraw7::Release", dd_Release},
    {"ddraw", "IDirectDraw7::GetDeviceIdentifier", dd_GetDeviceIdentifier},
    {"ddraw", "IDirectDraw7::GetCaps", dd_GetCaps},
    {"ddraw", "IDirectDraw7::GetAvailableVidMem", dd_GetAvailableVidMem},
    {"ddraw", "IDirectDraw7::EnumDisplayModes", dd_EnumDisplayModes},
    {"ddraw", "IDirectDraw7::SetCooperativeLevel", dd_SetCooperativeLevel},
    {"ddraw", "IDirectDraw7::SetDisplayMode", dd_SetDisplayMode},
    {"ddraw", "IDirectDraw7::RestoreDisplayMode", dd_RestoreDisplayMode},
    {"ddraw", "IDirectDraw7::TestCooperativeLevel", dd_TestCooperativeLevel},
    {"ddraw", "IDirectDraw7::GetDisplayMode", dd_GetDisplayMode},
    {"ddraw", "IDirectDraw7::CreateSurface", dd_CreateSurface},
    {"ddraw", "IDirectDraw7::CreateClipper", dd_CreateClipper},
    {"ddraw", "IDirectDrawClipper::AddRef", clip_AddRef},
    {"ddraw", "IDirectDrawClipper::Release", clip_Release},
    {"ddraw", "IDirectDrawClipper::SetHWnd", clip_SetHWnd},
    {"ddraw", "IDirectDrawClipper::GetHWnd", clip_GetHWnd},
    {"ddraw", "IDirectDrawSurface7::QueryInterface", surf_QueryInterface},
    {"ddraw", "IDirectDrawSurface7::AddRef", surf_AddRef},
    {"ddraw", "IDirectDrawSurface7::Release", surf_Release},
    {"ddraw", "IDirectDrawSurface7::GetAttachedSurface", surf_GetAttachedSurface},
    {"ddraw", "IDirectDrawSurface7::GetSurfaceDesc", surf_GetSurfaceDesc},
    {"ddraw", "IDirectDrawSurface7::GetCaps", surf_GetCaps},
    {"ddraw", "IDirectDrawSurface7::GetPixelFormat", surf_GetPixelFormat},
    {"ddraw", "IDirectDrawSurface7::Lock", surf_Lock},
    {"ddraw", "IDirectDrawSurface7::Unlock", surf_Unlock},
    {"ddraw", "IDirectDrawSurface7::GetDC", surf_GetDC},
    {"ddraw", "IDirectDrawSurface7::ReleaseDC", surf_ReleaseDC},
    {"ddraw", "IDirectDrawSurface7::IsLost", surf_IsLost},
    {"ddraw", "IDirectDrawSurface7::Restore", surf_Restore},
    {"ddraw", "IDirectDrawSurface7::SetClipper", surf_SetClipper},
    {"ddraw", "IDirectDrawSurface7::SetColorKey", surf_SetColorKey},
    {"ddraw", "IDirectDrawSurface7::Blt", surf_Blt},
    {"ddraw", "IDirectDrawSurface7::BltFast", surf_BltFast},
    {"ddraw", "IDirectDrawSurface7::Flip", surf_Flip},
    {"ddraw", "IDirectDrawSurface7::GetDDInterface", surf_GetDDInterface},
    {NULL, NULL, NULL},
};
