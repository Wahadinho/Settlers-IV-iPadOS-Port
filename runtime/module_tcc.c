/* module.h for make tcc, the program players get: it translates their copy itself
 * (--translate, a child process) and compiles gen/ and the patches with TinyCC. */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <SDL3/SDL.h>

#include "../recomp/recomp.h"
#include "../third_party/tinycc/libtcc.h"
#ifdef __ANDROID__
#include "android.h"
#include <sys/stat.h>
#endif
#include "host.h"
#include "launcher.h"
#include "mod.h"
#include "rt.h"

const FuncEntry *gen_functable;
size_t gen_nfuncs;
const ModuleInfo *gen_modules;
size_t gen_nmodules;
const uint32_t *gen_hooks;
size_t gen_nhooks;

/* G and V: the generated code's, which the hot module imports too (V a variable) */
enum { FOR_TCC, FOR_GEN, FOR_GEN_DATA };
#define S(name) {#name, (const void *)&name, FOR_TCC},
#define G(name) {#name, (const void *)&name, FOR_GEN},
#define V(name) {#name, (const void *)&name, FOR_GEN_DATA},
static const struct {
    const char *name;
    const void *addr;
    int use;
} exports[] = {
    /* runtime, for the generated code */
    V(cpu) V(rt_shadow) V(rt_shadow_top) V(rt_yield_pending) G(rt_yield)
    G(rt_bad_jump) G(rt_bad_ret) G(rt_call) G(rt_div0) G(rt_fallthrough) G(rt_in8) G(rt_in16) G(rt_in32)
    G(rt_int) G(rt_jump) G(rt_load_seg) G(rt_noreturn) G(rt_out8) G(rt_out16) G(rt_out32)
    G(rt_ret_mismatch) G(rt_special) G(rt_unimpl)
    G(mod_hook) G(rt_bad_hook) S(mod_note_hook)
    /* runtime, for the patches */
    S(mod_note_replace) S(mod_register) S(rt_log) S(host_time_us) S(settings_get) S(fatal)
    S(discord_scene) S(gstr)
    S(render_on_gpu) S(ddraw_gpu_outline) S(vfs_lookup) S(vfs_lookup_game) S(vfs_write_path) S(vfs_delete)
    S(settings_set) S(guest_alloc) S(guest_free) S(guest_call) S(rt_build_line) S(video_game_menu) S(video_display_modes) S(video_mode_size) S(video_show_as_chosen) S(video_game_size) S(video_text_field) S(ddraw_keep_rect) S(ddraw_put_back_rect)
    S(video_has_window_modes) S(video_gui_test)
    S(ddraw_overlay) S(window_cursor) S(opt)
    /* C library, as declared in runtime/tcclibc */
    S(memcpy) S(memmove) S(memset) S(memcmp) S(strlen) S(strcmp) S(strstr) S(strchr) S(atoi) S(snprintf)
    S(malloc) S(free) S(fopen) S(fread) S(fwrite) S(fclose) S(fflush)
    S(fabs) S(floor) S(ceil) S(trunc) S(nearbyint) S(sqrt) S(sin) S(cos) S(tan) S(atan2) S(exp2) S(log2)
    S(remainder) S(frexp) S(ldexp) S(floorf) S(fabsf) S(sqrtf) S(fminf) S(fmaxf) S(lroundf)
};
#undef S
#undef G
#undef V

#ifdef _WIN32
/* What the hot module takes from the C library (runtime/tcclibc's), it imports from the
 * program as s4r_crt_*: the program's C library may be msvcrt.dll, which lacks the C99
 * functions, and ucrtbase.dll is missing on Windows 7 without its update. Elsewhere the
 * process's C library supplies them when the module is loaded. */
#define CRT_IMPORTS(F) \
    F(void *, memcpy, (void *d, const void *s, size_t n), (d, s, n)) \
    F(void *, memmove, (void *d, const void *s, size_t n), (d, s, n)) \
    F(void *, memset, (void *d, int c, size_t n), (d, c, n)) \
    F(int, memcmp, (const void *a, const void *b, size_t n), (a, b, n)) \
    F(double, fabs, (double x), (x)) \
    F(double, floor, (double x), (x)) \
    F(double, ceil, (double x), (x)) \
    F(double, trunc, (double x), (x)) \
    F(double, nearbyint, (double x), (x)) \
    F(double, sqrt, (double x), (x)) \
    F(double, sin, (double x), (x)) \
    F(double, cos, (double x), (x)) \
    F(double, tan, (double x), (x)) \
    F(double, atan2, (double y, double x), (y, x)) \
    F(double, exp2, (double x), (x)) \
    F(double, log2, (double x), (x)) \
    F(double, remainder, (double x, double y), (x, y)) \
    F(double, frexp, (double x, int *e), (x, e)) \
    F(double, ldexp, (double x, int e), (x, e)) \
    F(double, scalbn, (double x, int e), (x, e)) \
    F(int, ilogb, (double x), (x))
#define CRT_WRAPPER(ret, name, params, args) \
    __declspec(dllexport) ret s4r_crt_##name params { return name args; }
CRT_IMPORTS(CRT_WRAPPER)
#define CRT_NAME(ret, name, params, args) #name,
static const char *const crt_imports[] = {CRT_IMPORTS(CRT_NAME)};
#undef CRT_WRAPPER
#undef CRT_NAME
#endif // _WIN32

static void on_error(void *opaque, const char *msg)
{
    (void)opaque;
    rt_log("tcc: %s", msg);
}

static void add_file(TCCState *s, const char *path)
{
    if (tcc_add_file(s, path) < 0)
        fatal("TinyCC could not compile %s (see the messages above)", path);
}

static void add_dir(TCCState *s, const char *dir, const char *prefix)
{
    DIR *d = opendir(dir);
    if (!d)
        fatal("cannot open %s", dir);
    struct dirent *e;
    char path[2048];
    while ((e = readdir(d))) {
        size_t n = strlen(e->d_name);
        if (n > 2 && !strcmp(e->d_name + n - 2, ".c") && !strncmp(e->d_name, prefix, strlen(prefix))) {
            snprintf(path, sizeof path, "%s/%s", dir, e->d_name);
            add_file(s, path);
        }
    }
    closedir(d);
}

static const char *self;        /* argv[0]: the program starts itself to translate */

static void rc_fatal_to_runtime(const char *msg)
{
    fatal("%s", msg);
}

void module_init(int argc, char **argv)
{
#ifdef __ANDROID__
    self = "files.txt";
    rc_fatal_handler = rc_fatal_to_runtime;
    return;
#else
    self = argv[0];
    if (argc != 4 || strcmp(argv[1], "--translate")) {
        rc_fatal_handler = rc_fatal_to_runtime;
        return;
    }
    char config[1024];
    snprintf(config, sizeof config, "%stcc/config", SDL_GetBasePath());
    /* unbuffered: Microsoft's library has no line buffering and aborts on _IOLBF with size 0 */
    setvbuf(stdout, NULL, _IONBF, 0);
    recomp_run(argv[2], argv[3], config);
    fflush(stdout);
    exit(0);
#endif
}

/* What gen/ was made from. A revision with "+" may hide another recompiler under
 * the same name, so such builds translate at every start. */
static void source_stamp(const char *game, char *out, size_t n)
{
    char digest[65] = "none";
    char *exe_dir = find_file(game, "Exe");
    char *exe = exe_dir ? find_file(exe_dir, "S4_Main.exe") : NULL;
    uint8_t *data;
    size_t size;
    if (exe && read_file(exe, &data, &size)) {
        sha256_hex(data, size, digest);
        free(data);
    }
    free(exe);
    free(exe_dir);
    /* a build from uncommitted changes shares its revision with the next one: the
     * program file's time tells them apart, so each translates once, not at every start */
    char build[48] = "";
    SDL_PathInfo info;
    if (strchr(rt_revision, '+'))
        snprintf(build, sizeof build, " built %lld",
                 self && SDL_GetPathInfo(self, &info) ? (long long)info.modify_time : -1LL);
    snprintf(out, n, "ReSettlered IV %s%s\nS4_Main.exe %s\n", rt_revision, build, digest);
}

bool module_translated(const char *game, const char *gen_dir)
{
    char path[2048], stamp[256];
    snprintf(path, sizeof path, "%s/source.txt", gen_dir);
    source_stamp(game, stamp, sizeof stamp);
    uint8_t *old;
    size_t n;
    bool fresh = false;
    if (read_file(path, &old, &n)) {
        fresh = n == strlen(stamp) && !memcmp(old, stamp, n) && !strstr(stamp, " built -1");
        free(old);
    }
    return fresh;
}

static SDL_AtomicInt translate_done, translate_total;

int module_translate_progress(int *total)
{
    *total = SDL_GetAtomicInt(&translate_total);
    return SDL_GetAtomicInt(&translate_done);
}

static void translation_line(const char *line)
{
    unsigned mods;
    if (sscanf(line, "translating %u modules", &mods) == 1)
        SDL_SetAtomicInt(&translate_total, (int)mods);
    else if (strstr(line, " functions, ") && strstr(line, " jump tables"))
        SDL_AddAtomicInt(&translate_done, 1);
}

bool module_translate(const char *game, const char *gen_dir, char *err, size_t errsz)
{
    char path[2048], stamp[256];
    /* new code wants a new hot module, also when the stamp stays the same */
    snprintf(path, sizeof path, "%s/hot/built.txt", gen_dir);
    remove(path);
    snprintf(path, sizeof path, "%s/hot/failed.txt", gen_dir);
    remove(path);
    snprintf(path, sizeof path, "%s/source.txt", gen_dir);
    remove(path);
    source_stamp(game, stamp, sizeof stamp);
    uint64_t t0 = host_time_us();
    SDL_SetAtomicInt(&translate_done, 0);
    SDL_SetAtomicInt(&translate_total, 0);
#ifdef __ANDROID__
    char tool[1100];
    snprintf(tool, sizeof tool, "%s/librecomp.so", android_lib_dir);
    const char *args[] = {tool, game, gen_dir, "tcc/config", NULL};
    if (!android_run(args, translation_line, err, errsz))
        return false;
#else
    const char *args[] = {self, "--translate", game, gen_dir, NULL};
    SDL_PropertiesID props = SDL_CreateProperties();
    SDL_SetPointerProperty(props, SDL_PROP_PROCESS_CREATE_ARGS_POINTER, (void *)args);
    SDL_SetNumberProperty(props, SDL_PROP_PROCESS_CREATE_STDOUT_NUMBER, SDL_PROCESS_STDIO_APP);
    SDL_SetBooleanProperty(props, SDL_PROP_PROCESS_CREATE_STDERR_TO_STDOUT_BOOLEAN, true);
    SDL_Process *proc = SDL_CreateProcessWithProperties(props);
    SDL_DestroyProperties(props);
    if (!proc) {
        snprintf(err, errsz, "cannot start %s to translate the game: %s", self, SDL_GetError());
        return false;
    }
    /* every line goes to the log as it comes, each module's line moves the bar, and the
     * last line says what went wrong */
    SDL_IOStream *pipe = SDL_GetProcessOutput(proc);
    char buf[4096], line[1024], last[1024] = "";
    size_t len = 0, got;
    while (pipe) {
        /* SDL's pipe does not block: nothing yet is not the end */
        if (!(got = SDL_ReadIO(pipe, buf, sizeof buf))) {
            if (SDL_GetIOStatus(pipe) != SDL_IO_STATUS_NOT_READY)
                break;
            SDL_Delay(10);
            continue;
        }
        for (size_t i = 0; i < got; i++) {
            if (buf[i] != '\n' && buf[i] != '\r') {
                if (len + 1 < sizeof line)
                    line[len++] = buf[i];
                continue;
            }
            if (!len)
                continue;
            line[len] = 0;
            len = 0;
            rt_log("translate: %s", line);
            snprintf(last, sizeof last, "%s", line);
            translation_line(line);
        }
    }
    int code = -1;
    SDL_WaitProcess(proc, true, &code);
    SDL_DestroyProcess(proc);
    if (code != 0) {
        snprintf(err, errsz, "translating the game in %s failed: %s", game, last[0] ? last : "no message");
        return false;
    }
#endif
    char pending[2080];
    snprintf(pending, sizeof pending, "%s.new", path);
    if (!SDL_SaveFile(pending, stamp, strlen(stamp)) || !SDL_RenamePath(pending, path)) {
        snprintf(err, errsz, "cannot write the translation stamp: %s", SDL_GetError());
        return false;
    }
    rt_log("translated the game into %s in %llu ms", gen_dir, (unsigned long long)((host_time_us() - t0) / 1000));
    return true;
}

int module_launcher(int argc, char **argv)
{
    return launcher_run(argc, argv);
}

void module_prepare(void)
{
    if (opt.gen_dir)
        return;
    if (!opt.user_dir)
        fatal("translating the game needs a data folder: give --user-dir DIR (or --gen DIR for sources made "
              "already)");
    static char gen[1100];
    snprintf(gen, sizeof gen, "%s/gen", opt.user_dir);
    char err[1400];
    if (module_translated(opt.game_dir, gen))
        rt_log("the game code in %s is current", gen);
    else if (!module_translate(opt.game_dir, gen, err, sizeof err))
        fatal("%s", err);
    if (module_hot_wanted(gen))
        module_build_hot(gen, err, sizeof err);
    opt.gen_dir = gen;
}

#ifdef _WIN32
#define HOT_FILE "hot/hot.dll"
#else
#define HOT_FILE "hot/hot.so"
#endif

/* a missing file reads as empty */
static char *read_text(const char *dir, const char *name)
{
    char path[2048];
    snprintf(path, sizeof path, "%s/%s", dir, name);
    uint8_t *data = NULL;
    size_t n;
    if (!read_file(path, &data, &n)) {
        data = malloc(1);
        if (!data)
            fatal("out of memory");
        data[0] = 0;
    }
    return (char *)data;
}

static bool exists(const char *path)
{
    FILE *f = fopen(path, "rb");
    if (f)
        fclose(f);
    return f != NULL;
}

/* gen/hot/NAME holds gen/source.txt's text: the builder writes built.txt after a build
 * and failed.txt after a failed one, so it does not try again for the same code */
static bool stamped(const char *gen, const char *name)
{
    char path[64];
    snprintf(path, sizeof path, "hot/%s", name);
    char *source = read_text(gen, "source.txt"), *mark = read_text(gen, path);
    bool same = !strcmp(source, mark);
    free(source);
    free(mark);
    return same;
}

/* The hot functions gcc compiled (module.h), if they were built from this gen/. */
static const HotModule *hot_open(const char *gen)
{
    char path[2048];
    snprintf(path, sizeof path, "%s/%s", gen, HOT_FILE);
    if (!exists(path))
        return NULL;
    if (!stamped(gen, "built.txt")) {
        rt_log("%s was built from other game code; TinyCC compiles everything", path);
        return NULL;
    }
    SDL_SharedObject *so = SDL_LoadObject(path);
    if (!so)
        fatal("cannot load %s: %s", path, SDL_GetError());
    const HotModule *hot = (const HotModule *)(void *)SDL_LoadFunction(so, "hot_module_def");
    if (!hot)
        fatal("%s has no hot_module_def", path);
    return hot;
}

static GuestFn hot_fn(const HotModule *hot, uint32_t addr)
{
    for (size_t i = 0; i < hot->nfuncs; i++)
        if (hot->funcs[i].addr == addr)
            return hot->funcs[i].fn;
    return NULL;
}

#ifdef _WIN32
#define EXE_SUFFIX ".exe"
#else
#define EXE_SUFFIX ""
#endif

/* the compiler the package brings for the hot module, in the folder of its name: gcc, or
 * clang with lld on macOS and where MSYS2 has no gcc, as on arm64 Windows
 * (tools/gcc-bundle.sh, tools/clang-bundle.sh) */
#ifdef __ANDROID__
static const char *compiler_here(char *bin, size_t n)
{
    snprintf(bin, n, "%s/", android_lib_dir);
    return "clang";
}
#else
#ifdef __APPLE__
static const char *const compilers[] = {"clang"};
#elif defined(_WIN32)
static const char *const compilers[] = {"gcc", "clang"};
#else
static const char *const compilers[] = {"gcc"};
#endif

/* the name of the compiler the package brings, and its folder in bin; NULL if it has none */
static const char *compiler_here(char *bin, size_t n)
{
    for (size_t i = 0; i < sizeof compilers / sizeof compilers[0]; i++) {
        snprintf(bin, n, "%s%s/bin/", SDL_GetBasePath(), compilers[i]);
        char path[1200];
        snprintf(path, sizeof path, "%s%s" EXE_SUFFIX, bin, compilers[i]);
        if (exists(path)) {
            return compilers[i];
        }
    }
    return NULL;
}

#endif

bool module_hot_wanted(const char *gen)
{
    char bin[1100], path[2048];
    snprintf(path, sizeof path, "%s/hot/link.c", gen);
    if (!compiler_here(bin, sizeof bin) || !exists(path) || stamped(gen, "failed.txt"))
        return false;
    snprintf(path, sizeof path, "%s/%s", gen, HOT_FILE);
    return !exists(path) || !stamped(gen, "built.txt");
}

static SDL_AtomicInt hot_done;
static int hot_total;

int module_hot_progress(int *total)
{
    *total = hot_total;
    return SDL_GetAtomicInt(&hot_done);
}

const char *module_hot_compiler(void)
{
    /* asked every frame while the module is built, which looks only once */
    static const char *shown;
    if (!shown) {
        char bin[1100];
        const char *name = compiler_here(bin, sizeof bin);
        shown = name && !strcmp(name, "clang") ? "Clang" : "GCC";
    }
    return shown;
}

/* Runs a program to its end; its output goes to the log, the last line into err. */
static bool run(const char *const *args, char *err, size_t errsz)
{
#ifdef __ANDROID__
    return android_run(args, NULL, err, errsz);
#else
    size_t n = 0;
    int code = -1;
#ifdef _WIN32
    /* the toolchain's DLLs are in the tool's own folder, and gcc's cc1 sits deeper; started
     * through SDL, every gcc would open a console window */
    char bin[1200];
    snprintf(bin, sizeof bin, "%s", args[0]);
    for (char *p = bin; *p; p++) {
        if (*p == '/') {
            *p = '\\';
        }
    }
    if (strrchr(bin, '\\')) {
        *strrchr(bin, '\\') = 0;
    }
    char *out;
    if (!host_run_hidden(args, bin, &out, &n, &code)) {
        snprintf(err, errsz, "cannot start %s: Windows error %d", args[0], code);
        return false;
    }
#else
    SDL_PropertiesID props = SDL_CreateProperties();
    SDL_SetPointerProperty(props, SDL_PROP_PROCESS_CREATE_ARGS_POINTER, (void *)args);
    SDL_SetNumberProperty(props, SDL_PROP_PROCESS_CREATE_STDOUT_NUMBER, SDL_PROCESS_STDIO_APP);
    SDL_SetBooleanProperty(props, SDL_PROP_PROCESS_CREATE_STDERR_TO_STDOUT_BOOLEAN, true);
    SDL_Process *proc = SDL_CreateProcessWithProperties(props);
    SDL_DestroyProperties(props);
    if (!proc) {
        snprintf(err, errsz, "cannot start %s: %s", args[0], SDL_GetError());
        return false;
    }
    char *out = SDL_ReadProcess(proc, &n, &code);
    SDL_DestroyProcess(proc);
#endif
    const char *tool = args[0];
    for (const char *p = args[0]; *p; p++) {
        if (*p == '/' || *p == '\\') {
            tool = p + 1;
        }
    }
    /* line by line by hand: strtok is not for several threads */
    const char *last = "";
    for (char *p = out, *end = out ? out + n : NULL; p && p < end;) {
        char *nl = p;
        while (nl < end && *nl != '\n' && *nl != '\r')
            nl++;
        *nl = 0;
        if (*p) {
            rt_log("%s: %s", tool, p);
            last = p;
        }
        p = nl + 1;
    }
    if (code != 0)
        snprintf(err, errsz, "%s failed (%d): %s", args[0], code, last[0] ? last : "no message");
#ifdef _WIN32
    free(out);
#else
    SDL_free(out);
#endif
    return code == 0;
#endif
}

typedef struct {
    const char *gen, *cc, *bin, *tcc;
    char **files;               /* in gen/hot */
    int nfiles;
    SDL_AtomicInt next, failed;
    SDL_Mutex *lock;
    char err[1024];
} HotJob;

static int SDLCALL compile_files(void *data)
{
    HotJob *j = data;
    for (int i; !SDL_GetAtomicInt(&j->failed) && (i = SDL_AddAtomicInt(&j->next, 1)) < j->nfiles;) {
        char cc[1200], b[1200], inc[1200], rt[1200], hot[2048], src[2048], obj[2048];
#ifdef __ANDROID__
        snprintf(cc, sizeof cc, "%slibclang.so", j->bin);
#else
        snprintf(cc, sizeof cc, "%s%s" EXE_SUFFIX, j->bin, j->cc);
#endif
        snprintf(b, sizeof b, "-B%s", j->bin);
        snprintf(inc, sizeof inc, "%s/include", j->tcc);
        snprintf(rt, sizeof rt, "-I%s/runtime", j->tcc);
        snprintf(hot, sizeof hot, "-I%s/hot", j->gen);
        snprintf(src, sizeof src, "%s/hot/%s", j->gen, j->files[i]);
        snprintf(obj, sizeof obj, "%s/hot/obj/%.*s.o", j->gen, (int)strlen(j->files[i]) - 2, j->files[i]);
        char gen_inc[2048];
        snprintf(gen_inc, sizeof gen_inc, "-I%s", j->gen);
        /* the flags of make's gen/ build, with TinyCC's headers: the module needs no C library's */
        const char *args[] = {cc, b, "-nostdinc", "-isystem", inc, "-O1", "-std=gnu11", "-fno-strict-aliasing",
                              "-fwrapv", "-w", "-DS4R_HOT_MODULE", gen_inc, hot, rt,
#ifndef _WIN32
                              "-fPIC",
#ifdef __ANDROID__
                              "-fno-stack-protector",
#ifdef __aarch64__
                              "--target=aarch64-linux-android29",
#else
                              "--target=x86_64-linux-android29",
#endif
#endif
#endif
#ifdef __APPLE__
                              /* no SDK: every Mac compiles alike, with or without Apple's tools */
                              "-isysroot", j->tcc,
#endif
                              "-c", "-o", obj, src, NULL};
        char err[1024];
        if (!run(args, err, sizeof err)) {
            SDL_LockMutex(j->lock);
            if (!SDL_GetAtomicInt(&j->failed))
                snprintf(j->err, sizeof j->err, "%s", err);
            SDL_SetAtomicInt(&j->failed, 1);
            SDL_UnlockMutex(j->lock);
        }
        SDL_AddAtomicInt(&hot_done, 1);
    }
    return 0;
}

static bool write_text(const char *path, const char *text)
{
    FILE *f = fopen(path, "wb");
    if (!f)
        return false;
    bool ok = fputs(text, f) >= 0;
    return fclose(f) == 0 && ok;
}

#ifdef _WIN32
#ifdef __aarch64__
#define DLLTOOL_MACHINE "arm64"
#else
#define DLLTOOL_MACHINE "i386:x86-64"
#endif // __aarch64__

/* an import library for what the module takes from dll, by dlltool (LLVM's beside clang)
 * from a .def */
static bool import_lib(const char *bin, bool clang, const char *obj, const char *dll, const char *name,
                       const char *def_text, char *err, size_t errsz)
{
    char def[2048], lib[2048], tool[1200];
    snprintf(def, sizeof def, "%s/%s.def", obj, name);
    snprintf(lib, sizeof lib, "%s/lib%s.a", obj, name);
    snprintf(tool, sizeof tool, "%s%s", bin, clang ? "llvm-dlltool.exe" : "dlltool.exe");
    if (!write_text(def, def_text)) {
        snprintf(err, errsz, "cannot write %s", def);
        return false;
    }
    const char *args[] = {tool, "-m", DLLTOOL_MACHINE, "-D", dll, "-d", def, "-l", lib, NULL};
    return run(args, err, errsz);
}
#endif

bool module_build_hot(const char *gen, char *err, size_t errsz)
{
    uint64_t t0 = host_time_us();
    char bin[1100], tcc[1100], dir[2048], obj[2048], out[2048], tmp[2100];
    const char *cc_name = compiler_here(bin, sizeof bin);
    if (!cc_name) {
        snprintf(err, errsz, "no compiler for the hot module in %s", SDL_GetBasePath());
        return false;
    }
#ifndef __ANDROID__
    bool clang = !strcmp(cc_name, "clang");
#endif
    snprintf(tcc, sizeof tcc, "%stcc", SDL_GetBasePath());
    snprintf(dir, sizeof dir, "%s/hot", gen);
    snprintf(obj, sizeof obj, "%s/hot/obj", gen);
    SDL_CreateDirectory(obj);
    HotJob j = {.gen = gen, .cc = cc_name, .bin = bin, .tcc = tcc};
    DIR *d = opendir(dir);
    if (!d) {
        snprintf(err, errsz, "cannot open %s", dir);
        return false;
    }
    for (struct dirent *e; (e = readdir(d));) {
        size_t n = strlen(e->d_name);
        if (n > 2 && !strcmp(e->d_name + n - 2, ".c") && strcmp(e->d_name, "stubs.c")) {
            j.files = realloc(j.files, (size_t)(j.nfiles + 1) * sizeof *j.files);
            j.files[j.nfiles++] = SDL_strdup(e->d_name);
        }
    }
    closedir(d);
    hot_total = j.nfiles + 1;
    SDL_SetAtomicInt(&hot_done, 0);
    /* three quarters of the cores, so the machine stays usable meanwhile */
    int jobs = SDL_GetNumLogicalCPUCores() * 3 / 4;
#ifdef __ANDROID__
    /* Limit simultaneous LLVM working sets on phones. */
    jobs = SDL_min(jobs, 4);
#endif
    jobs = jobs < 1 ? 1 : jobs > j.nfiles ? j.nfiles : jobs;
    j.lock = SDL_CreateMutex();
    SDL_Thread *threads[64];
    jobs = jobs > 64 ? 64 : jobs;
    for (int i = 0; i < jobs; i++)
        threads[i] = SDL_CreateThread(compile_files, cc_name, &j);
    for (int i = 0; i < jobs; i++)
        SDL_WaitThread(threads[i], NULL);
    SDL_DestroyMutex(j.lock);
    bool ok = !SDL_GetAtomicInt(&j.failed);
    if (!ok)
        snprintf(err, errsz, "%s", j.err);

    snprintf(out, sizeof out, "%s/%s", gen, HOT_FILE);
    snprintf(tmp, sizeof tmp, "%s.new", out);
    const char **args = calloc((size_t)j.nfiles + 16, sizeof *args);
    char **objs = calloc((size_t)j.nfiles, sizeof *objs);
    int na = 0;
#ifdef __ANDROID__
    char lld[1200], runtime[1200];
    snprintf(lld, sizeof lld, "%sliblld.so", bin);
    snprintf(runtime, sizeof runtime, "%slibmain.so", bin);
    args[na++] = lld;
    args[na++] = "-flavor";
    args[na++] = "gnu";
    args[na++] = "-shared";
    args[na++] = "-Bsymbolic";
    args[na++] = "-z";
    args[na++] = "max-page-size=16384";
    args[na++] = "--allow-shlib-undefined";
    args[na++] = runtime;
#else
    char cc[1200], b[1200];
    snprintf(cc, sizeof cc, "%s%s" EXE_SUFFIX, bin, cc_name);
    snprintf(b, sizeof b, "-B%s", bin);
    args[na++] = cc;
    args[na++] = b;
    args[na++] = "-nostdlib";
    args[na++] = "-shared";
    if (clang) {
        args[na++] = "-fuse-ld=lld";
    } else {
        /* the bundle has no LTO plugin */
        args[na++] = "-fno-use-linker-plugin";
    }
#ifdef __APPLE__
    /* the program's functions are found when the module is loaded, as on Linux */
    args[na++] = "-Wl,-undefined,dynamic_lookup";
    args[na++] = "-isysroot";
    args[na++] = tcc;
    /* a dylib must link libSystem, and a Mac without Apple's tools has no SDK to name
     * it: a text stub does, its functions come with dynamic_lookup */
    char system_lib[2100], system_dir[2100];
    snprintf(system_lib, sizeof system_lib, "%s/libSystem.tbd", obj);
    snprintf(system_dir, sizeof system_dir, "-L%s", obj);
    write_text(system_lib, "--- !tapi-tbd\ntbd-version: 4\ntargets: [ x86_64-macos, arm64-macos ]\n"
                           "install-name: '/usr/lib/libSystem.B.dylib'\ncurrent-version: 1351\n...\n");
    args[na++] = system_dir;
    args[na++] = "-lSystem";
#endif
#ifdef _WIN32
    args[na++] = "-Wl,-e,DllMainCRTStartup";
#endif
#endif
    args[na++] = "-o";
    args[na++] = tmp;
    for (int i = 0; i < j.nfiles; i++) {
        size_t len = strlen(obj) + strlen(j.files[i]) + 4;
        objs[i] = malloc(len);
        snprintf(objs[i], len, "%s/%.*s.o", obj, (int)strlen(j.files[i]) - 2, j.files[i]);
        args[na++] = objs[i];
    }
#ifdef _WIN32
    /* the program by its own file name, which the module imports from */
    char *self_path = NULL, prog_lib[2100], crt_lib[2100];
    _get_pgmptr(&self_path);
    const char *self_name = self_path && strrchr(self_path, '\\') ? strrchr(self_path, '\\') + 1 : "ReSettlered4.exe";
    size_t cap = 4096;
    char *def = malloc(cap);
    size_t len = (size_t)snprintf(def, cap, "EXPORTS\n");
    for (size_t i = 0; i < sizeof exports / sizeof exports[0]; i++)
        if (exports[i].use != FOR_TCC)
            len += (size_t)snprintf(def + len, cap - len, "%s%s\n", exports[i].name,
                                    exports[i].use == FOR_GEN_DATA ? " DATA" : "");
    ok = ok && import_lib(bin, clang, obj, self_name, "program", def, err, errsz);
    /* memcpy == s4r_crt_memcpy: the module's memcpy is the program's s4r_crt_memcpy */
    len = (size_t)snprintf(def, cap, "EXPORTS\n");
    for (size_t i = 0; i < sizeof crt_imports / sizeof crt_imports[0]; i++) {
        len += (size_t)snprintf(def + len, cap - len, "%s == s4r_crt_%s\n", crt_imports[i], crt_imports[i]);
    }
    ok = ok && import_lib(bin, clang, obj, self_name, "crt", def, err, errsz);
    free(def);
    snprintf(prog_lib, sizeof prog_lib, "%s/libprogram.a", obj);
    snprintf(crt_lib, sizeof crt_lib, "%s/libcrt.a", obj);
    args[na++] = prog_lib;
    args[na++] = crt_lib;
#endif
    args[na] = NULL;
    ok = ok && run(args, err, errsz);
#ifdef __ANDROID__
    if (ok && chmod(tmp, 0400)) {
        snprintf(err, errsz, "cannot make the hot module read-only");
        ok = false;
    }
#endif
    for (int i = 0; i < j.nfiles; i++) {
        free(objs[i]);
        SDL_free(j.files[i]);
    }
    free(objs);
    free(args);
    free(j.files);
    /* a module the game still has loaded cannot be replaced on Windows */
    remove(out);
    if (ok && rename(tmp, out) != 0) {
        snprintf(err, errsz, "cannot replace %s (is the game still running?)", out);
        ok = false;
    }
    char *stamp = read_text(gen, "source.txt");
    snprintf(tmp, sizeof tmp, "%s/hot/%s", gen, ok ? "built.txt" : "failed.txt");
    write_text(tmp, stamp);
    free(stamp);
    SDL_SetAtomicInt(&hot_done, hot_total);
    if (ok)
        rt_log("%s compiled the hot functions into %s on %d cores in %llu ms", cc_name, out, jobs,
               (unsigned long long)((host_time_us() - t0) / 1000));
    else
        rt_log("the hot module was not built, TinyCC compiles everything: %s", err);
    return ok;
}

void module_load(void)
{
    const char *gen = opt.gen_dir ? opt.gen_dir : "gen";
    uint64_t t0 = host_time_us();
    char base[1024], path[2048];
    const HotModule *hot = hot_open(gen);
    snprintf(base, sizeof base, "%stcc", SDL_GetBasePath());
    TCCState *s = tcc_new();
    if (!s)
        fatal("cannot start TinyCC");
    tcc_set_error_func(s, NULL, on_error);
    tcc_set_lib_path(s, base);
    tcc_set_options(s, "-nostdinc -nostdlib -w");
    tcc_set_output_type(s, TCC_OUTPUT_MEMORY);
#ifdef __ANDROID__
    tcc_define_symbol(s, "__ANDROID__", "1");
#endif
    snprintf(path, sizeof path, "%s/include", base);
    tcc_add_sysinclude_path(s, path);
    snprintf(path, sizeof path, "%s/runtime", base);
    tcc_add_include_path(s, path);
    snprintf(path, sizeof path, "%s/patches/s4/gog", base);
    tcc_add_include_path(s, path);
    tcc_add_include_path(s, gen);
    add_dir(s, gen, "");
    snprintf(path, sizeof path, "%s/hot", gen);
    if (hot) {
        snprintf(path, sizeof path, "%s/hot/stubs.c", gen);
        add_file(s, path);
        for (size_t i = 0; i < hot->nfuncs; i++) {
            char name[32];
            snprintf(name, sizeof name, "f_%08x_orig", hot->funcs[i].addr);
            tcc_add_symbol(s, name, (const void *)hot->funcs[i].fn);
        }
    } else
        add_dir(s, path, "code_");
    snprintf(path, sizeof path, "%s/patches/s4", base);
    add_dir(s, path, "");
    snprintf(path, sizeof path, "%s/lib/builtin.c", base);
    add_file(s, path);
#ifdef __x86_64__
    /* helpers for conversions x86-64 has no instruction for */
    snprintf(path, sizeof path, "%s/lib/libtcc1.c", base);
    add_file(s, path);
#endif
#ifdef _WIN32
    /* TinyCC's own __chkstk for stack frames of 4 KiB and more */
    snprintf(path, sizeof path, "%s/lib/chkstk.S", base);
    add_file(s, path);
#endif
    /* the constructors that register the patches (mod.h), named as in
     * TinyCC's runmain.c */
    if (tcc_compile_string(s, "#ifdef __leading_underscore\n# define _(s) s\n#else\n# define _(s) _##s\n#endif\n"
                              "extern void (*_(_init_array_start)[])(void);\n"
                              "extern void (*_(_init_array_end)[])(void);\n"
                              "void s4r_run_ctors(void)\n"
                              "{ for (void (**p)(void) = _(_init_array_start); p != _(_init_array_end); p++) (*p)(); }\n") < 0)
        fatal("TinyCC could not compile the constructor call");
    for (size_t i = 0; i < sizeof exports / sizeof exports[0]; i++)
        tcc_add_symbol(s, exports[i].name, exports[i].addr);
    if (tcc_relocate(s) < 0)
        fatal("TinyCC could not link the game code (see the messages above)");
    void (*run_ctors)(void) = tcc_get_symbol(s, "s4r_run_ctors");
    const FuncEntry *ft = tcc_get_symbol(s, "gen_functable_def");
    const size_t *nf = tcc_get_symbol(s, "gen_nfuncs_def");
    const ModuleInfo *mt = tcc_get_symbol(s, "gen_modules_def");
    const size_t *nm = tcc_get_symbol(s, "gen_nmodules_def");
    const uint32_t *hk = tcc_get_symbol(s, "gen_hooks_def");
    const size_t *nh = tcc_get_symbol(s, "gen_nhooks_def");
    if (!run_ctors || !ft || !nf || !mt || !nm || !hk || !nh)
        fatal("the code TinyCC compiled from %s lacks its tables", gen);
    run_ctors();
    /* a hot function calls a hot one directly unless a patch replaces it */
    for (size_t i = 0; hot && i < hot->nslots; i++) {
        uint32_t a = hot->slots[i].addr;
        GuestFn f = mod_replaced(a) ? NULL : hot_fn(hot, a);
        if (!f) {
            char name[32];
            snprintf(name, sizeof name, "f_%08x", a);
            f = (GuestFn)tcc_get_symbol(s, name);
        }
        if (!f)
            fatal("the hot module calls 0x%08x, which the code TinyCC compiled lacks", a);
        *hot->slots[i].slot = f;
    }
    gen_functable = ft;
    gen_nfuncs = *nf;
    gen_modules = mt;
    gen_nmodules = *nm;
    gen_hooks = hk;
    gen_nhooks = *nh;
    /* the state stays alive: the code TinyCC made lives in it */
    rt_log("TinyCC compiled %s in %llu ms%s", gen, (unsigned long long)((host_time_us() - t0) / 1000),
           hot ? ", the hot functions came from " HOT_FILE : "");
}
