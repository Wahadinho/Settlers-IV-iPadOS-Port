/* GfxEngine's Direct3D path on the card through SDL_GPU: RGBA8 textures that can be
 * render targets, draws collected per frame and replayed after one upload pass. */
#include <SDL3/SDL.h>
#include <stdlib.h>
#include <string.h>

#include "gpu_shaders.h"
#include "patchlist.h"
#include "rt.h"

struct GpuTex {
    SDL_GPUTexture *tex;
    int w, h;
    uint64_t used_in;           /* the batch whose draws read or write it */
    bool cleared;               /* has content (else the first pass clears) */
};

typedef struct {
    float x, y, z, rhw;
    uint32_t diffuse, specular; /* BGRA */
    float u, v;
} Vertex;

typedef struct {
    GpuTex *target, *tex;
    GpuState st;
    uint32_t first, count;
} Draw;

typedef struct {
    GpuTex *tex;
    void *pixels;               /* RGBA8, w * h */
    int x, y, w, h;
} Upload;

static SDL_GPUDevice *device;
static SDL_GPUGraphicsPipeline *pipe_blend, *pipe_opaque;
static SDL_GPUSampler *samplers[2][2];      /* [linear][wrap] */
static GpuTex *white;

static Vertex *verts;
static uint32_t nverts, cap_verts;
static Draw *draws;
static uint32_t ndraws, cap_draws;
static Upload *uploads;
static uint32_t nuploads, cap_uploads;
static uint64_t batch = 1;
static void record(void);
static SDL_GPUBuffer *vbuf;
static uint32_t vbuf_bytes;

static void *grow(void *p, uint32_t *cap, uint32_t need, size_t size)
{
    if (need <= *cap)
        return p;
    uint32_t n = *cap ? *cap : 256;
    while (n < need)
        n *= 2;
    p = realloc(p, n * size);
    if (!p)
        fatal("out of memory for the GPU batch");
    *cap = n;
    return p;
}

static SDL_GPUShader *shader(const unsigned char *spirv, size_t nspirv, const unsigned char *msl, size_t nmsl,
                             const unsigned char *dxbc, size_t ndxbc, SDL_GPUShaderStage stage, int samplers_n)
{
    SDL_GPUShaderFormat have = SDL_GetGPUShaderFormats(device);
    SDL_GPUShaderCreateInfo ci = {.stage = stage, .num_samplers = (Uint32)samplers_n, .num_uniform_buffers = 1};
    if (have & SDL_GPU_SHADERFORMAT_SPIRV) {
        ci.code = spirv, ci.code_size = nspirv, ci.format = SDL_GPU_SHADERFORMAT_SPIRV, ci.entrypoint = "main";
    } else if (have & SDL_GPU_SHADERFORMAT_DXBC) {
        ci.code = dxbc, ci.code_size = ndxbc, ci.format = SDL_GPU_SHADERFORMAT_DXBC, ci.entrypoint = "main";
    } else if (have & SDL_GPU_SHADERFORMAT_MSL) {
        /* spirv-cross names the MSL entry point main0 */
        ci.code = msl, ci.code_size = nmsl - 1, ci.format = SDL_GPU_SHADERFORMAT_MSL, ci.entrypoint = "main0";
    } else {
        fatal("the GPU takes none of the shader formats built in");
    }
    SDL_GPUShader *s = SDL_CreateGPUShader(device, &ci);
    if (!s)
        fatal("GPU shader: %s", SDL_GetError());
    return s;
}

static SDL_GPUGraphicsPipeline *pipeline(SDL_GPUShader *vs, SDL_GPUShader *fs, bool blend)
{
    SDL_GPUVertexBufferDescription vb = {.slot = 0, .pitch = sizeof(Vertex),
                                         .input_rate = SDL_GPU_VERTEXINPUTRATE_VERTEX};
    SDL_GPUVertexAttribute attrs[4] = {
        {0, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT4, offsetof(Vertex, x)},
        {1, 0, SDL_GPU_VERTEXELEMENTFORMAT_UBYTE4_NORM, offsetof(Vertex, diffuse)},
        {2, 0, SDL_GPU_VERTEXELEMENTFORMAT_UBYTE4_NORM, offsetof(Vertex, specular)},
        {3, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT2, offsetof(Vertex, u)},
    };
    SDL_GPUColorTargetDescription ct = {.format = SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM};
    if (blend)
        /* SRCALPHA / INVSRCALPHA, the one blend GfxEngine sets; the target
         * keeps alpha 1 like a 16-bit back buffer without alpha */
        ct.blend_state = (SDL_GPUColorTargetBlendState){
            .src_color_blendfactor = SDL_GPU_BLENDFACTOR_SRC_ALPHA,
            .dst_color_blendfactor = SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_ALPHA,
            .color_blend_op = SDL_GPU_BLENDOP_ADD,
            .src_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ZERO,
            .dst_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ONE,
            .alpha_blend_op = SDL_GPU_BLENDOP_ADD,
            .enable_blend = true,
        };
    SDL_GPUGraphicsPipelineCreateInfo ci = {
        .vertex_shader = vs,
        .fragment_shader = fs,
        .vertex_input_state = {.vertex_buffer_descriptions = &vb, .num_vertex_buffers = 1,
                               .vertex_attributes = attrs, .num_vertex_attributes = 4},
        .primitive_type = SDL_GPU_PRIMITIVETYPE_TRIANGLELIST,
        .rasterizer_state = {.fill_mode = SDL_GPU_FILLMODE_FILL, .cull_mode = SDL_GPU_CULLMODE_NONE},
        .target_info = {.color_target_descriptions = &ct, .num_color_targets = 1},
    };
    SDL_GPUGraphicsPipeline *p = SDL_CreateGPUGraphicsPipeline(device, &ci);
    if (!p)
        fatal("GPU pipeline: %s", SDL_GetError());
    return p;
}

/* The card draws the Direct3D path unless software_render is on or SDL_GPU finds no
 * card (old or virtual machines); then GfxEngine renders in software. Decided once. */
bool render_on_gpu(void)
{
    static int on = -1;
    if (on < 0) {
        on = !patch_on(P_SOFTWARE_RENDER) && gpu_device();
        if (!on && !patch_on(P_SOFTWARE_RENDER))
            rt_log("no graphics card SDL_GPU can use: the game draws in software");
    }
    return on;
}

SDL_GPUDevice *gpu_device(void)
{
    static bool tried;
    if (device || tried)
        return device;
    tried = true;
    if (!SDL_WasInit(SDL_INIT_VIDEO)) {
        /* headless: SDL_GPU still wants the video subsystem, though no
         * window will ever open */
        if (opt.headless)
            SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "offscreen");
        if (!SDL_InitSubSystem(SDL_INIT_VIDEO)) {
            rt_log("no GPU device: %s", SDL_GetError());
            return NULL;
        }
    }
    device = SDL_CreateGPUDevice(SDL_GPU_SHADERFORMAT_SPIRV | SDL_GPU_SHADERFORMAT_DXBC | SDL_GPU_SHADERFORMAT_MSL,
                                 false, NULL);
    if (!device) {
        rt_log("no GPU device: %s", SDL_GetError());
        return NULL;
    }
    SDL_GPUShader *vs = shader(tl_vert_spirv, sizeof tl_vert_spirv, tl_vert_msl, sizeof tl_vert_msl, tl_vert_dxbc,
                               sizeof tl_vert_dxbc, SDL_GPU_SHADERSTAGE_VERTEX, 0);
    SDL_GPUShader *fs = shader(tl_frag_spirv, sizeof tl_frag_spirv, tl_frag_msl, sizeof tl_frag_msl, tl_frag_dxbc,
                               sizeof tl_frag_dxbc, SDL_GPU_SHADERSTAGE_FRAGMENT, 1);
    pipe_blend = pipeline(vs, fs, true);
    pipe_opaque = pipeline(vs, fs, false);
    SDL_ReleaseGPUShader(device, vs);
    SDL_ReleaseGPUShader(device, fs);
    for (int lin = 0; lin < 2; lin++)
        for (int wrap = 0; wrap < 2; wrap++) {
            SDL_GPUSamplerAddressMode a = wrap ? SDL_GPU_SAMPLERADDRESSMODE_REPEAT
                                               : SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE;
            SDL_GPUFilter f = lin ? SDL_GPU_FILTER_LINEAR : SDL_GPU_FILTER_NEAREST;
            SDL_GPUSamplerCreateInfo ci = {.min_filter = f, .mag_filter = f,
                                           .mipmap_mode = SDL_GPU_SAMPLERMIPMAPMODE_NEAREST,
                                           .address_mode_u = a, .address_mode_v = a, .address_mode_w = a};
            if (!(samplers[lin][wrap] = SDL_CreateGPUSampler(device, &ci)))
                fatal("GPU sampler: %s", SDL_GetError());
        }
    white = gpu_tex_new(1, 1);
    uint32_t px = 0xffffffffu;
    gpu_tex_upload(white, &px, 0, 0, 1, 1);
    SDL_PropertiesID props = SDL_GetGPUDeviceProperties(device);
    rt_log("GPU: %s, %s, driver %s", SDL_GetGPUDeviceDriver(device),
           SDL_GetStringProperty(props, SDL_PROP_GPU_DEVICE_NAME_STRING, "unnamed"),
           SDL_GetStringProperty(props, SDL_PROP_GPU_DEVICE_DRIVER_VERSION_STRING, "of unknown version"));
    return device;
}

GpuTex *gpu_tex_new(int w, int h)
{
    GpuTex *t = calloc(1, sizeof *t);
    SDL_GPUTextureCreateInfo ci = {.type = SDL_GPU_TEXTURETYPE_2D, .format = SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM,
                                   .usage = SDL_GPU_TEXTUREUSAGE_SAMPLER | SDL_GPU_TEXTUREUSAGE_COLOR_TARGET,
                                   .width = (Uint32)w, .height = (Uint32)h, .layer_count_or_depth = 1,
                                   .num_levels = 1};
    if (!t || !(t->tex = SDL_CreateGPUTexture(device, &ci)))
        fatal("GPU texture %dx%d: %s", w, h, SDL_GetError());
    t->w = w;
    t->h = h;
    return t;
}

void gpu_tex_free(GpuTex *t)
{
    if (!t)
        return;
    if (t->used_in == batch)
        record();
    video_gpu_freed(t);
    SDL_ReleaseGPUTexture(device, t->tex);
    free(t);
}

SDL_GPUTexture *gpu_tex_handle(GpuTex *t) { return t->tex; }

void gpu_tex_upload(GpuTex *t, const uint32_t *rgba, int x, int y, int w, int h)
{
    if (t->used_in == batch)
        record();
    uploads = grow(uploads, &cap_uploads, nuploads + 1, sizeof *uploads);
    Upload *u = &uploads[nuploads++];
    *u = (Upload){t, malloc((size_t)w * h * 4), x, y, w, h};
    if (!u->pixels)
        fatal("out of memory for a texture upload");
    memcpy(u->pixels, rgba, (size_t)w * h * 4);
    if (x == 0 && y == 0 && w == t->w && h == t->h)
        t->cleared = true;
}

static void add_draw(GpuTex *target, GpuTex *tex, const GpuState *st, const Vertex *v, uint32_t n)
{
    verts = grow(verts, &cap_verts, nverts + n, sizeof *verts);
    memcpy(verts + nverts, v, n * sizeof *v);
    draws = grow(draws, &cap_draws, ndraws + 1, sizeof *draws);
    draws[ndraws++] = (Draw){target, tex, *st, nverts, n};
    nverts += n;
    target->used_in = batch;
    tex->used_in = batch;
}

void gpu_draw_tl(GpuTex *target, GpuTex *tex, const void *vertices, uint32_t n, const GpuState *st)
{
    if (n)
        add_draw(target, tex ? tex : white, st, vertices, n);
}

/* a quad over target pixels x0..x1, y0..y1, texels u0..u1, v0..v1; the corners sit half
 * a pixel up and left, where Direct3D 7 puts pixel edges (tl.vert) */
static void quad(GpuTex *target, GpuTex *tex, const GpuState *st, float x0, float y0, float x1, float y1, float u0,
                 float v0, float u1, float v1, uint32_t color)
{
    x0 -= 0.5f, y0 -= 0.5f, x1 -= 0.5f, y1 -= 0.5f;
    Vertex q[6] = {
        {x0, y0, 0, 1, color, 0, u0, v0}, {x1, y0, 0, 1, color, 0, u1, v0}, {x0, y1, 0, 1, color, 0, u0, v1},
        {x1, y0, 0, 1, color, 0, u1, v0}, {x1, y1, 0, 1, color, 0, u1, v1}, {x0, y1, 0, 1, color, 0, u0, v1},
    };
    add_draw(target, tex, st, q, 6);
}

void gpu_fill(GpuTex *target, int x0, int y0, int x1, int y1, uint32_t bgra)
{
    GpuState st = {.blend = false, .scissor = {x0, y0, x1 - x0, y1 - y0}};
    quad(target, white, &st, (float)x0, (float)y0, (float)x1, (float)y1, 0, 0, 1, 1, bgra);
}

void gpu_blit(GpuTex *target, int dx0, int dy0, int dx1, int dy1, GpuTex *src, int sx0, int sy0, int sx1, int sy1,
              bool keyed)
{
    /* nearest texels, so a colour key's alpha 0 never bleeds into its
     * neighbours; with a key, blending drops the keyed texels */
    GpuState st = {.blend = keyed, .scissor = {dx0, dy0, dx1 - dx0, dy1 - dy0}};
    quad(target, src, &st, (float)dx0, (float)dy0, (float)dx1, (float)dy1, (float)sx0 / (float)src->w,
         (float)sy0 / (float)src->h, (float)sx1 / (float)src->w, (float)sy1 / (float)src->h, 0xffffffffu);
}

/* Records the waiting uploads and draws, a copy pass and then a render pass per target;
 * nothing is submitted, and a later upload of a texture cannot reach earlier draws. */
static SDL_GPUCommandBuffer *cmd;
static SDL_GPUTransferBuffer *tbuf;
static uint32_t tcap, toff, voff;

static void record(void)
{
    if (!ndraws && !nuploads)
        return;
    if (!cmd && !(cmd = SDL_AcquireGPUCommandBuffer(device)))
        fatal("GPU command buffer: %s", SDL_GetError());
    uint32_t vbytes = nverts * (uint32_t)sizeof *verts, tbytes = vbytes;
    for (uint32_t i = 0; i < nuploads; i++)
        tbytes += (uint32_t)(uploads[i].w * uploads[i].h * 4);
    if (voff + vbytes > vbuf_bytes) {
        /* a bigger buffer; the old one lives on until the card is done */
        if (vbuf)
            SDL_ReleaseGPUBuffer(device, vbuf);
        vbuf_bytes = (voff + vbytes) * 2 > (4u << 20) ? (voff + vbytes) * 2 : (4u << 20);
        SDL_GPUBufferCreateInfo bi = {.usage = SDL_GPU_BUFFERUSAGE_VERTEX, .size = vbuf_bytes};
        if (!(vbuf = SDL_CreateGPUBuffer(device, &bi)))
            fatal("GPU vertex buffer: %s", SDL_GetError());
        voff = 0;
    }
    bool cycle_t = toff == 0;
    if (toff + tbytes > tcap) {
        if (tbuf)
            SDL_ReleaseGPUTransferBuffer(device, tbuf);
        tcap = tbytes > (16u << 20) ? tbytes : (16u << 20);
        SDL_GPUTransferBufferCreateInfo ti = {.usage = SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD, .size = tcap};
        if (!(tbuf = SDL_CreateGPUTransferBuffer(device, &ti)))
            fatal("GPU transfer buffer: %s", SDL_GetError());
        toff = 0;
        cycle_t = false;
    }
    /* the first use in a frame takes fresh memory if the card still reads
     * last frame's */
    uint8_t *map = SDL_MapGPUTransferBuffer(device, tbuf, cycle_t);
    uint32_t off = toff;
    memcpy(map + off, verts, vbytes);
    off += vbytes;
    for (uint32_t i = 0; i < nuploads; i++) {
        size_t n = (size_t)uploads[i].w * uploads[i].h * 4;
        memcpy(map + off, uploads[i].pixels, n);
        off += (uint32_t)n;
    }
    SDL_UnmapGPUTransferBuffer(device, tbuf);
    SDL_GPUCopyPass *cp = SDL_BeginGPUCopyPass(cmd);
    if (vbytes) {
        SDL_GPUTransferBufferLocation src = {tbuf, toff};
        SDL_GPUBufferRegion dst = {vbuf, voff, vbytes};
        SDL_UploadToGPUBuffer(cp, &src, &dst, voff == 0);
    }
    off = toff + vbytes;
    for (uint32_t i = 0; i < nuploads; i++) {
        Upload *u = &uploads[i];
        SDL_GPUTextureTransferInfo src = {.transfer_buffer = tbuf, .offset = off, .pixels_per_row = (Uint32)u->w,
                                          .rows_per_layer = (Uint32)u->h};
        SDL_GPUTextureRegion dst = {.texture = u->tex->tex, .x = (Uint32)u->x, .y = (Uint32)u->y,
                                    .w = (Uint32)u->w, .h = (Uint32)u->h, .d = 1};
        SDL_UploadToGPUTexture(cp, &src, &dst, false);
        off += (uint32_t)(u->w * u->h * 4);
        free(u->pixels);
    }
    SDL_EndGPUCopyPass(cp);
    toff = off;
    nuploads = 0;
    for (uint32_t i = 0; i < ndraws;) {
        GpuTex *target = draws[i].target;
        SDL_GPUColorTargetInfo ct = {.texture = target->tex, .store_op = SDL_GPU_STOREOP_STORE,
                                     .load_op = target->cleared ? SDL_GPU_LOADOP_LOAD : SDL_GPU_LOADOP_CLEAR,
                                     .clear_color = {0, 0, 0, 1}};
        target->cleared = true;
        SDL_GPURenderPass *rp = SDL_BeginGPURenderPass(cmd, &ct, 1, NULL);
        SDL_GPUViewport vp = {0, 0, (float)target->w, (float)target->h, 0, 1};
        SDL_SetGPUViewport(rp, &vp);
        float size[4] = {(float)target->w, (float)target->h, 0, 0};
        SDL_PushGPUVertexUniformData(cmd, 0, size, sizeof size);
        SDL_BindGPUVertexBuffers(rp, 0, &(SDL_GPUBufferBinding){vbuf, voff}, 1);
        SDL_GPUGraphicsPipeline *bound = NULL;
        for (; i < ndraws && draws[i].target == target; i++) {
            Draw *d = &draws[i];
            SDL_GPUGraphicsPipeline *p = d->st.blend ? pipe_blend : pipe_opaque;
            if (p != bound)
                SDL_BindGPUGraphicsPipeline(rp, bound = p);
            SDL_Rect sc = {d->st.scissor[0], d->st.scissor[1], d->st.scissor[2], d->st.scissor[3]};
            SDL_Rect all = {0, 0, target->w, target->h}, cut;
            if (!SDL_GetRectIntersection(&sc, &all, &cut))
                continue;
            SDL_SetGPUScissor(rp, &cut);
            SDL_GPUTextureSamplerBinding tsb = {d->tex->tex, samplers[d->st.linear][d->st.wrap]};
            SDL_BindGPUFragmentSamplers(rp, 0, &tsb, 1);
            float mode[4] = {d->st.flat ? 1.0f : 0.0f, d->st.specular ? 1.0f : 0.0f, 0, 0};
            SDL_PushGPUFragmentUniformData(cmd, 0, mode, sizeof mode);
            SDL_DrawGPUPrimitives(rp, d->count, 1, d->first, 0);
        }
        SDL_EndGPURenderPass(rp);
    }
    voff += vbytes;
    ndraws = nverts = 0;
    batch++;
}

/* everything recorded goes to the card; the next frame starts the
 * buffers from the front */
void gpu_flush(void)
{
    record();
    if (cmd && !SDL_SubmitGPUCommandBuffer(cmd))
        fatal("GPU submit: %s", SDL_GetError());
    cmd = NULL;
    toff = voff = 0;
}

/* the target's pixels as RGB565, for screenshots; waits for the card */
void gpu_download_rgb565(GpuTex *t, uint16_t *out)
{
    gpu_flush();
    uint32_t bytes = (uint32_t)(t->w * t->h * 4);
    SDL_GPUTransferBufferCreateInfo ti = {.usage = SDL_GPU_TRANSFERBUFFERUSAGE_DOWNLOAD, .size = bytes};
    SDL_GPUTransferBuffer *tb = SDL_CreateGPUTransferBuffer(device, &ti);
    SDL_GPUCommandBuffer *cmd = SDL_AcquireGPUCommandBuffer(device);
    if (!tb || !cmd)
        fatal("GPU download: %s", SDL_GetError());
    SDL_GPUCopyPass *cp = SDL_BeginGPUCopyPass(cmd);
    SDL_GPUTextureRegion src = {.texture = t->tex, .w = (Uint32)t->w, .h = (Uint32)t->h, .d = 1};
    SDL_GPUTextureTransferInfo dst = {.transfer_buffer = tb, .pixels_per_row = (Uint32)t->w,
                                      .rows_per_layer = (Uint32)t->h};
    SDL_DownloadFromGPUTexture(cp, &src, &dst);
    SDL_EndGPUCopyPass(cp);
    SDL_GPUFence *fence = SDL_SubmitGPUCommandBufferAndAcquireFence(cmd);
    if (!fence)
        fatal("GPU download: %s", SDL_GetError());
    SDL_WaitForGPUFences(device, true, &fence, 1);
    SDL_ReleaseGPUFence(device, fence);
    const uint8_t *p = SDL_MapGPUTransferBuffer(device, tb, false);
    for (int i = 0; i < t->w * t->h; i++, p += 4)
        out[i] = (uint16_t)((p[0] >> 3) << 11 | (p[1] >> 2) << 5 | p[2] >> 3);
    SDL_UnmapGPUTransferBuffer(device, tb);
    SDL_ReleaseGPUTransferBuffer(device, tb);
}
