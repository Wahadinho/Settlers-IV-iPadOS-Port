/* ReSettlered IV: options, logging, and the start of the game. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <SDL3/SDL.h>
#ifdef __ANDROID__
#include <android/log.h>
#include <sys/stat.h>
#include "android.h"
#else
#define SDL_MAIN_HANDLED
#endif
#include <SDL3/SDL_main.h>

#include "host.h"
#include "module.h"
#include "rt.h"
#include "update.h"

Options opt;
static FILE *log_file;
static char log_name[1100];

/* "[s4r 12.345]": seconds since the program started. "[fatal] " stays as it is: the
 * fault handler writes it without formatting and the launcher looks for it. */
static void log_line(FILE *f, const char *tag, const char *msg)
{
    static uint64_t start;
    uint64_t now = host_time_us();
    if (!start)
        start = now;
    char head[48];
    if (strcmp(tag, "fatal"))
        snprintf(head, sizeof head, "[%s %.3f]", tag, (double)(now - start) / 1e6);
    else
        snprintf(head, sizeof head, "[%s]", tag);
#ifdef __ANDROID__
    if (f == stderr)
        __android_log_print(ANDROID_LOG_INFO, "ReSettlered4", "%s %s", head, msg);
#endif
    fprintf(f, "%s %s\n", head, msg);
    fflush(f);
}

void rt_log(const char *fmt, ...)
{
    char msg[2048];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(msg, sizeof msg, fmt, ap);
    va_end(ap);
    log_line(stderr, "s4r", msg);
    if (log_file)
        log_line(log_file, "s4r", msg);
}

void fatal(const char *fmt, ...)
{
    char msg[4096];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(msg, sizeof msg, fmt, ap);
    va_end(ap);
    log_line(stderr, "fatal", msg);
    if (log_file)
        log_line(log_file, "fatal", msg);
    /* before the screenshot, which a broken state can make fault again */
    fprintf(stderr, "registers: eax=%08x ebx=%08x ecx=%08x edx=%08x esi=%08x edi=%08x ebp=%08x esp=%08x\n", EAX,
            EBX, ECX, EDX, ESI, EDI, EBP, ESP);
    print_backtrace();
    host_backtrace();
    video_save_screenshot();
    /* a player started the program without a console: say it in a window */
    if (!opt.headless && !opt.launched && !(opt.game_dir && update_managed())) {
        char box[4096 + 1200];
        snprintf(box, sizeof box, "%s%s%s", msg, log_name[0] ? "\n\nThe log: " : "", log_name);
        SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "ReSettlered IV", box, NULL);
    }
    exit(2);
}

#ifndef __ANDROID__
static void fault_report(uint64_t a, uint64_t pc, int sig)
{
    /* code no module holds is what TinyCC compiled */
    char code[512];
    host_code_name(pc, code, sizeof code);
    if (!code[0])
        snprintf(code, sizeof code, "TinyCC's code or none");
#ifdef MEMBASE
    if (a >= MEMBASE && a < MEMBASE + 0x100000000ULL)
        fatal("guest memory fault (signal %d) at guest address 0x%08llx, host code at 0x%llx (%s)", sig,
              (unsigned long long)(a - MEMBASE), (unsigned long long)pc, code);
#endif // MEMBASE
    fatal("host fault (signal %d) at 0x%llx, host code at 0x%llx (%s)", sig, (unsigned long long)a,
          (unsigned long long)pc, code);
}

#endif

static void usage(void)
{
    fprintf(stderr,
            "usage: resettlered4 [options]\n"
            "  -g DIR          the game's install folder, holding Exe/ and Gfx/ (default: .;\n"
            "                  resettlered4-tcc opens its launcher window instead)\n"
            "  --prepare       set up the game without a window for RecompLauncher\n"
            "  --game=PATH     game folder, or GOG offline installer with --prepare\n"
            "  --script FILE   the launcher window's test script (docs/development.md)\n"
            "  --launched      started by the launcher window, which shows the errors\n"
            "  --user-dir DIR  folder for saved games and settings (default: the system's\n"
            "                  per-user data folder, none when headless)\n"
            "  --headless      no window, and sound plays to nowhere\n"
            "  --log FILE      also write the log to FILE\n"
            "  --screenshot F  write the last frame to F (BMP) at exit and on a stop\n"
            "  --exit-after MS leave after MS milliseconds (for tests)\n"
            "  --click MS:X,Y  left click at X,Y after MS milliseconds (for tests, repeatable)\n"
            "  --drag MS:X,Y:DX,DY  hold the right button at X,Y and move by DX,DY every 16 ms\n"
            "                  for a second (for tests, repeatable)\n"
            "  --wheel MS:X,Y:N  N notches of the mouse wheel at X,Y (for tests, repeatable)\n"
            "  --type MS:TEXT type TEXT after MS milliseconds, '|' is Enter (for tests, repeatable)\n"
            "  --wav FILE      also write the sound to FILE (WAV, for tests)\n"
            "  --display N     open the window on display N (1 is the first SDL lists)\n"
            "  --lan-test N    be copy N (1 to 9) of a LAN on 127.0.0.1 (for tests)\n"
            "  --sync-log FILE write a line per tick of the simulation and the game's sync\n"
            "                  trace to FILE (tools/synccmp.py compares two)\n"
            "  --set KEY=N    a runtime setting or patch switch, over settings.ini (repeatable)\n"
            "  -v              log every native call\n");
    exit(1);
}

/* resettlered4.log in the user folder unless --log names one; the run before is
 * kept as resettlered4-previous.log, and a launched game appends to the window's. */
static void open_log(const char *path)
{
    char previous[1200];
    if (!path && opt.user_dir && opt.launched) {
        snprintf(log_name, sizeof log_name, "%s/resettlered4.log", opt.user_dir);
        if (!(log_file = fopen(log_name, "a")))
            fatal("cannot write the log %s", log_name);
        return;
    }
    if (!path && opt.user_dir) {
        snprintf(log_name, sizeof log_name, "%s/resettlered4.log", opt.user_dir);
        snprintf(previous, sizeof previous, "%s/resettlered4-previous.log", opt.user_dir);
        remove(previous);
        rename(log_name, previous);
        path = log_name;
    } else if (path)
        snprintf(log_name, sizeof log_name, "%s", path);
    if (!path)
        return;
    /* append mode, so the window's later lines go after the game's, not over them */
    FILE *f = fopen(path, "w");
    if (f)
        fclose(f);
    if (!f || !(log_file = fopen(path, "a")))
        fatal("cannot write the log %s", path);
}

#ifdef __ANDROID__
/* The data folder moved: this run's log goes on in the new one. A log the
 * folder kept from an earlier run becomes its previous log. */
bool android_move_log(const char *dir)
{
    char log[1200], prev[1200], old_prev[1200];
    snprintf(log, sizeof log, "%s/resettlered4.log", dir);
    snprintf(prev, sizeof prev, "%s/resettlered4-previous.log", dir);
    const char *slash = strrchr(log_name, '/');
    struct stat now, there;
    if (!log_file || !slash ||
        (!stat(log_name, &now) && !stat(log, &there) && now.st_dev == there.st_dev && now.st_ino == there.st_ino))
        return true;
    snprintf(old_prev, sizeof old_prev, "%.*s/resettlered4-previous.log", (int)(slash - log_name), log_name);
    fflush(log_file);
    if (SDL_GetPathInfo(log, NULL)) {
        SDL_RemovePath(prev);
        SDL_RenamePath(log, prev);
    } else if (SDL_GetPathInfo(old_prev, NULL)) {
        SDL_CopyFile(old_prev, prev);
    }
    FILE *f = SDL_CopyFile(log_name, log) ? fopen(log, "a") : NULL;
    if (!f)
        return false;
    FILE *old = log_file;
    log_file = f;
    fclose(old);
    remove(log_name);
    remove(old_prev);
    snprintf(log_name, sizeof log_name, "%s", log);
    return true;
}
#endif

void rt_restart(void)
{
    rt_log("restarting");
    if (!opt.launched) {
        SDL_Process *p = SDL_CreateProcess((const char *const *)opt.argv, false);
        if (!p) {
            rt_log("cannot start again: %s", SDL_GetError());
            return;
        }
        /* the new one runs on without this one */
        SDL_DestroyProcess(p);
    }
    exit(opt.launched ? RT_EXIT_RESTART : 0);
}

static int run(int argc, char **argv)
{
    opt.argv = argv;
#ifdef __ANDROID__
    android_init();
#endif
    module_init(argc, argv);
    const char *log_path = NULL;
    bool prepare = false;
    for (int i = 1; i < argc; i++) {
        const char *a = argv[i];
        if ((!strcmp(a, "-g") || !strcmp(a, "--game")) && i + 1 < argc)
            opt.game_dir = argv[++i];
        else if (!strncmp(a, "--game=", 7) && a[7])
            opt.game_dir = a + 7;
        else if (!strcmp(a, "--prepare"))
            prepare = opt.headless = true;
        else if (!strcmp(a, "--user-dir") && i + 1 < argc)
            opt.user_dir = argv[++i];
        else if (!strcmp(a, "--headless"))
            opt.headless = true;
        else if (!strcmp(a, "--screenshot") && i + 1 < argc)
            opt.screenshot = argv[++i];
        else if (!strcmp(a, "--exit-after") && i + 1 < argc)
            opt.exit_after_ms = (unsigned)strtoul(argv[++i], NULL, 10);
        else if (!strcmp(a, "--click") && i + 1 < argc) {
            unsigned ms;
            int x, y;
            if (sscanf(argv[++i], "%u:%d,%d", &ms, &x, &y) != 3)
                usage();
            video_add_click(ms, x, y);
        } else if (!strcmp(a, "--drag") && i + 1 < argc) {
            unsigned ms;
            int x, y, dx, dy;
            if (sscanf(argv[++i], "%u:%d,%d:%d,%d", &ms, &x, &y, &dx, &dy) != 5)
                usage();
            video_add_drag(ms, x, y, dx, dy);
        } else if (!strcmp(a, "--wheel") && i + 1 < argc) {
            unsigned ms;
            int x, y, n;
            if (sscanf(argv[++i], "%u:%d,%d:%d", &ms, &x, &y, &n) != 4)
                usage();
            video_add_wheel(ms, x, y, n);
        } else if (!strcmp(a, "--type") && i + 1 < argc) {
            char *colon = strchr(argv[++i], ':');
            if (!colon)
                usage();
            video_add_typing((unsigned)strtoul(argv[i], NULL, 10), colon + 1);
        } else if (!strcmp(a, "--gen") && i + 1 < argc) {
            opt.gen_dir = argv[++i];
        } else if (!strcmp(a, "--profile") && i + 1 < argc) {
            char *colon = strchr(argv[++i], ':');
            if (!colon)
                usage();
            profile_start((unsigned)strtoul(argv[i], NULL, 10), colon + 1);
        } else if (!strcmp(a, "--wav") && i + 1 < argc) {
            opt.wav = argv[++i];
        } else if (!strcmp(a, "--fps")) {
            opt.fps = true;
        } else if (!strcmp(a, "--display") && i + 1 < argc) {
            opt.display = atoi(argv[++i]);
        } else if (!strcmp(a, "--script") && i + 1 < argc) {
            opt.script = argv[++i];
        } else if (!strcmp(a, "--launched")) {
            opt.launched = true;
        } else if (!strcmp(a, "--set") && i + 1 < argc)
            settings_override(argv[++i]);
        else if (!strcmp(a, "--log") && i + 1 < argc)
            log_path = argv[++i];
        else if (!strcmp(a, "--sync-log") && i + 1 < argc)
            opt.sync_log = argv[++i];
        else if (!strcmp(a, "--lan-test") && i + 1 < argc) {
            opt.lan_test = atoi(argv[++i]);
            if (opt.lan_test < 1 || opt.lan_test > 9)
                usage();
        } else if (!strcmp(a, "-v"))
            opt.verbose++;
        else if (!strncmp(a, "-psn_", 5))
            ;                   /* older macOS Finders pass the process serial number */
        else
            usage();
    }
    const char *data = SDL_getenv("RECOMPLAUNCHER_DATA");
    if (!opt.user_dir && data && *data)
        opt.user_dir = data;
#ifdef __ANDROID__
    /* without the folder the player chose, the launcher asks for one (docs/android.md) */
    static char data_folder[1100];
    if (!opt.user_dir && !opt.headless && android_data_folder(data_folder, sizeof data_folder))
        opt.user_dir = data_folder;
#endif
    if (!opt.user_dir && !opt.headless)
        opt.user_dir = video_pref_path();
    /* the folder comes first: the log, the translation and the lock live in it */
    if (opt.user_dir && !SDL_CreateDirectory(opt.user_dir))
        fatal("cannot make the user folder %s: %s", opt.user_dir, SDL_GetError());
    /* The launcher window starts the game as a child process and takes no lock itself;
     * a game, a setup run and a headless run do. */
    if (opt.user_dir && (prepare || opt.game_dir || opt.headless)) {
        char lock[1200];
        snprintf(lock, sizeof lock, "%s/resettlered4.lock", opt.user_dir);
        if (!host_lock_instance(lock))
            fatal("ReSettlered IV is already running with the data folder %s", opt.user_dir);
    }
    if (prepare)
        return recomplauncher_prepare(opt.user_dir, opt.game_dir);
    open_log(log_path);
    rt_log("%s", rt_build_line(0));
    char os[160];
    host_os_name(os, sizeof os);
    int sdl = SDL_GetVersion();
    rt_log("system: %s, %d logical cores, %d MB memory, SDL %d.%d.%d", os, SDL_GetNumLogicalCPUCores(),
           SDL_GetSystemRAM(), SDL_VERSIONNUM_MAJOR(sdl), SDL_VERSIONNUM_MINOR(sdl), SDL_VERSIONNUM_MICRO(sdl));
    if (opt.user_dir)
        rt_log("user folder %s", opt.user_dir);
    /* Without a game folder the program for players opens its launcher
     * window; the build with make plays the folder it is started in. */
    if (!opt.game_dir) {
        if (!opt.headless) {
            int code = module_launcher(argc, argv);
            if (code >= 0)
                exit(code);
        }
        if (!opt.game_dir)
            opt.game_dir = ".";
    }

    /* ExitProcess ends in exit() */
    atexit(video_save_screenshot);
    module_prepare();
    module_load();
    mem_init();
#ifndef __ANDROID__
    /* ART uses SIGSEGV for Java null checks. */
    host_fault_handler(fault_report);
#endif
    load_modules();
    settings_load();
#ifndef __ANDROID__
    discord_init();
#endif
    mods_init();
    run_dll_mains();
    run_entry();
}

int main(int argc, char **argv)
{
#ifdef _WIN32
    /* SDL makes the arguments UTF-8 on every Windows, with a function Windows 9x lacks */
    if (!s4r_win9x()) {
        return SDL_RunApp(0, NULL, run, NULL);
    }
    for (int i = 0; i < argc; i++) {
        char *utf8 = s4r_utf8(argv[i]);
        argv[i] = utf8 ? utf8 : argv[i];
    }
#endif // _WIN32
    return run(argc, argv);
}
