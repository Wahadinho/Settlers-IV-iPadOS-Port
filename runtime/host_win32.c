/* host.h for Windows. */
#define WIN32_LEAN_AND_MEAN
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>

#include "host.h"
#include "compat.h"

#ifndef CREATE_WAITABLE_TIMER_HIGH_RESOLUTION
#define CREATE_WAITABLE_TIMER_HIGH_RESOLUTION 0x2
#endif

/* kernel32's functions that older Windows lack: an import of one would stop the program from loading */
static void (*kernel_fn(const char *name))(void)
{
    return (void (*)(void))GetProcAddress(GetModuleHandleA("kernel32.dll"), name);
}

static uint64_t reserved_base, reserved_size;

void *host_reserve_any(uint64_t size)
{
    if (size > SIZE_MAX) {
        return NULL;
    }
    return VirtualAlloc(NULL, (SIZE_T)size, MEM_RESERVE, PAGE_NOACCESS);
}

bool host_reserve(void *base, uint64_t size)
{
    void *p = VirtualAlloc(base, size, MEM_RESERVE, PAGE_NOACCESS);
    if (p != base) {
        if (p)
            VirtualFree(p, 0, MEM_RELEASE);
        return false;
    }
    reserved_base = (uint64_t)(uintptr_t)base;
    reserved_size = size;
    return true;
}

/* Committed pages are zero until first touched, like fresh mmap pages, but
 * they count against the commit limit right away. */
bool host_commit(void *p, uint64_t size)
{
    return VirtualAlloc(p, size, MEM_COMMIT, PAGE_READWRITE) == p;
}

typedef struct {
    void *(*fn)(void *);
} ThreadStart;

static DWORD WINAPI thread_start(void *arg)
{
    ThreadStart start = *(ThreadStart *)arg;
    HeapFree(GetProcessHeap(), 0, arg);
    start.fn(NULL);
    return 0;
}

bool host_thread(void *(*fn)(void *), uint64_t stack_size)
{
    ThreadStart *start = HeapAlloc(GetProcessHeap(), 0, sizeof *start);
    if (!start)
        return false;
    start->fn = fn;
    DWORD thread_id;    /* Windows 9x fails without a place for it */
    /* Without the flag the size is committed at once instead of reserved */
    HANDLE t = CreateThread(NULL, (SIZE_T)stack_size, thread_start, start,
                            STACK_SIZE_PARAM_IS_A_RESERVATION, &thread_id);
    /* Windows 2000 and older do not know the flag */
    if (!t && GetLastError() == ERROR_INVALID_PARAMETER) {
        t = CreateThread(NULL, 64 * 1024, thread_start, start, 0, &thread_id);
    }
    if (!t) {
        HeapFree(GetProcessHeap(), 0, start);
        return false;
    }
    CloseHandle(t);
    return true;
}

/* Coroutines are Windows fibers. FIBER_FLAG_FLOAT_SWITCH keeps the x87
 * and SSE state per fiber, which the C code of each guest thread uses. */
struct HostCoro {
    void *fiber;
    void (*fn)(void *);
    void *arg;
    bool main;
#ifdef __i386__
    unsigned char fpu[108];     /* the x87 state, for classic fibers */
#endif
};

/* Windows 2000 and older have only the classic fibers, which do not keep the x87 state:
 * host_coro_switch does */
static bool legacy_fibers;
typedef VOID (WINAPI *SwitchFiber)(LPVOID);
static SwitchFiber switch_fiber;

#ifdef __i386__
static HostCoro *current_coro;

static void coro_capture_fpu(HostCoro *c)
{
    __asm__ volatile("fnsave %0\n\tfwait\n\tfrstor %0" : "=m"(c->fpu) : : "memory");
}
#endif // __i386__

HostCoro *host_coro_main(void)
{
    static HostCoro main_coro;
    main_coro.main = true;
    typedef LPVOID (WINAPI *ConvertEx)(LPVOID, DWORD);
    switch_fiber = (SwitchFiber)kernel_fn("SwitchToFiber");
    if (!switch_fiber) {
        return NULL;
    }
    ConvertEx convert_ex = (ConvertEx)kernel_fn("ConvertThreadToFiberEx");
    legacy_fibers = !convert_ex || !kernel_fn("CreateFiberEx");
    if (!legacy_fibers) {
        main_coro.fiber = convert_ex(NULL, FIBER_FLAG_FLOAT_SWITCH);
    } else {
        typedef LPVOID (WINAPI *Convert)(LPVOID);
        Convert convert = (Convert)kernel_fn("ConvertThreadToFiber");
        main_coro.fiber = convert ? convert(NULL) : NULL;
    }
#ifdef __i386__
    coro_capture_fpu(&main_coro);
    current_coro = &main_coro;
#endif // __i386__
    return main_coro.fiber ? &main_coro : NULL;
}

static VOID CALLBACK coro_entry(LPVOID p)
{
    HostCoro *c = p;
    c->fn(c->arg);
    ExitProcess(3);             /* fn must not return: the fiber has no caller */
}

HostCoro *host_coro_new(void (*fn)(void *), void *arg, uint64_t stack_size)
{
    HostCoro *c = HeapAlloc(GetProcessHeap(), 0, sizeof *c);
    if (!c)
        return NULL;
    c->fn = fn;
    c->arg = arg;
    /* the stack is reserved, 64 KiB committed: pages come as it grows */
    if (!legacy_fibers) {
        typedef LPVOID (WINAPI *CreateEx)(SIZE_T, SIZE_T, DWORD, LPFIBER_START_ROUTINE, LPVOID);
        CreateEx create_ex = (CreateEx)kernel_fn("CreateFiberEx");
        c->fiber = create_ex(64 * 1024, (SIZE_T)stack_size, FIBER_FLAG_FLOAT_SWITCH, coro_entry, c);
    } else {
        /* the stack size is the one in the EXE's header (the Makefile's --stack) */
        typedef LPVOID (WINAPI *Create)(SIZE_T, LPFIBER_START_ROUTINE, LPVOID);
        Create create = (Create)kernel_fn("CreateFiber");
        c->fiber = create ? create(64 * 1024, coro_entry, c) : NULL;
    }
#ifdef __i386__
    coro_capture_fpu(c);
#endif
    if (!c->fiber) {
        HeapFree(GetProcessHeap(), 0, c);
        return NULL;
    }
    return c;
}

void host_coro_switch(HostCoro *to)
{
#ifdef __i386__
    if (legacy_fibers) {
        __asm__ volatile("fnsave %0\n\tfwait" : "=m"(current_coro->fpu) : : "memory");
        __asm__ volatile("frstor %0" : : "m"(to->fpu) : "memory");
    }
    current_coro = to;
#endif // __i386__
    switch_fiber(to->fiber);
}

void host_coro_free(HostCoro *c)
{
    if (!c || c->main)
        return;
    typedef VOID (WINAPI *Delete)(LPVOID);
    Delete delete_fiber = (Delete)kernel_fn("DeleteFiber");
    if (!delete_fiber) {
        return;
    }
    delete_fiber(c->fiber);
    HeapFree(GetProcessHeap(), 0, c);
}

static void (*fault_report)(uint64_t, uint64_t, int);

static int fault_signal(DWORD code)
{
    switch (code) {
    case EXCEPTION_ACCESS_VIOLATION:
    case EXCEPTION_IN_PAGE_ERROR:
    case EXCEPTION_STACK_OVERFLOW:
        return SIGSEGV;
    case EXCEPTION_ILLEGAL_INSTRUCTION:
    case EXCEPTION_PRIV_INSTRUCTION:
        return SIGILL;
    case EXCEPTION_INT_DIVIDE_BY_ZERO:
    case EXCEPTION_INT_OVERFLOW:
        return SIGFPE;
    default:
        return 0;
    }
}

static uint64_t fault_address(EXCEPTION_RECORD *er)
{
    if ((er->ExceptionCode == EXCEPTION_ACCESS_VIOLATION
         || er->ExceptionCode == EXCEPTION_IN_PAGE_ERROR)
        && er->NumberParameters >= 2)
        return (uint64_t)er->ExceptionInformation[1];
    return (uint64_t)(uintptr_t)er->ExceptionAddress;
}

/* Vectored handlers see first-chance exceptions, also ones SDL or a driver catch: a fault
 * in the guest range is always fatal and reported here, others only when nobody handled them. */
static LONG WINAPI on_guest_fault(EXCEPTION_POINTERS *ep)
{
    EXCEPTION_RECORD *er = ep->ExceptionRecord;
    if (er->ExceptionCode != EXCEPTION_ACCESS_VIOLATION || er->NumberParameters < 2)
        return EXCEPTION_CONTINUE_SEARCH;
    uint64_t a = (uint64_t)er->ExceptionInformation[1];
    if (a >= reserved_base && a - reserved_base < reserved_size)
        fault_report(a, (uint64_t)(uintptr_t)er->ExceptionAddress, SIGSEGV);
    return EXCEPTION_CONTINUE_SEARCH;
}

static LONG WINAPI on_unhandled(EXCEPTION_POINTERS *ep)
{
    EXCEPTION_RECORD *er = ep->ExceptionRecord;
    int sig = fault_signal(er->ExceptionCode);
    if (sig)
        fault_report(fault_address(er), (uint64_t)(uintptr_t)er->ExceptionAddress, sig);
    return EXCEPTION_CONTINUE_SEARCH;
}

void host_code_name(uint64_t pc, char *out, size_t n)
{
    HMODULE m;
    char path[MAX_PATH];
    out[0] = 0;
    MEMORY_BASIC_INFORMATION info;
    if (!pc || !VirtualQuery((LPCVOID)(uintptr_t)pc, &info, sizeof info)) {
        return;
    }
    m = (HMODULE)info.AllocationBase;
    if (!GetModuleFileNameA(m, path, sizeof path)) {
        return;
    }
    const char *file = strrchr(path, '\\');
    snprintf(out, n, "%s+0x%llx", file ? file + 1 : path, (unsigned long long)(pc - (uint64_t)(uintptr_t)m));
}

void host_backtrace(void)
{
    void *pcs[48];
    typedef USHORT (WINAPI *CaptureTrace)(ULONG, ULONG, PVOID *, PULONG);
    CaptureTrace capture = (CaptureTrace)kernel_fn("RtlCaptureStackBackTrace");
    USHORT n = capture ? capture(0, 48, pcs, NULL) : 0;
    fprintf(stderr, "host call stack:\n");
    for (USHORT i = 0; i < n; i++) {
        char name[512];
        host_code_name((uint64_t)(uintptr_t)pcs[i], name, sizeof name);
        fprintf(stderr, "  %p  %s\n", pcs[i], name[0] ? name : "TinyCC's code or none");
    }
}

void host_fault_handler(void (*report)(uint64_t host_addr, uint64_t pc, int sig))
{
    fault_report = report;
    typedef PVOID (WINAPI *AddHandler)(ULONG, PVECTORED_EXCEPTION_HANDLER);
    AddHandler add_handler = (AddHandler)kernel_fn("AddVectoredExceptionHandler");
    if (add_handler) {
        add_handler(1, on_guest_fault);
    }
    SetUnhandledExceptionFilter(on_unhandled);
}

uint64_t host_time_us(void)
{
    static LARGE_INTEGER freq;
    LARGE_INTEGER now;
    if (!freq.QuadPart)
        QueryPerformanceFrequency(&freq);
    QueryPerformanceCounter(&now);
    return (uint64_t)(now.QuadPart / freq.QuadPart) * 1000000u
           + (uint64_t)(now.QuadPart % freq.QuadPart) * 1000000u / (uint64_t)freq.QuadPart;
}

/* Sleep() waits whole timer ticks (often 15.6 ms); a high-resolution waitable timer
 * (Windows 10 1803 on) waits to about 0.5 ms, one per thread as each has one due time. */
void host_sleep_us(uint64_t us)
{
    if (s4r_win9x()) {
        Sleep((DWORD)((us + 999) / 1000));
        return;
    }
    typedef BOOL (WINAPI *SetTimer)(HANDLE, const LARGE_INTEGER *, LONG, PTIMERAPCROUTINE, LPVOID, BOOL);
    static __thread HANDLE timer;
    static __thread bool tried;
    static __thread SetTimer set_timer;
    if (!tried) {
        tried = true;
        set_timer = (SetTimer)kernel_fn("SetWaitableTimer");
        typedef HANDLE (WINAPI *CreateTimerEx)(LPSECURITY_ATTRIBUTES, LPCWSTR, DWORD, DWORD);
        CreateTimerEx create_ex = (CreateTimerEx)kernel_fn("CreateWaitableTimerExW");
        if (set_timer && create_ex) {
            timer = create_ex(NULL, NULL, CREATE_WAITABLE_TIMER_HIGH_RESOLUTION, TIMER_ALL_ACCESS);
        }
        if (set_timer && !timer) {
            typedef HANDLE (WINAPI *CreateTimer)(LPSECURITY_ATTRIBUTES, BOOL, LPCWSTR);
            CreateTimer create = (CreateTimer)kernel_fn("CreateWaitableTimerW");
            if (create) {
                timer = create(NULL, FALSE, NULL);
            }
        }
    }
    if (timer) {
        LARGE_INTEGER due;
        due.QuadPart = -(LONGLONG)(us * 10);    /* relative, in 100 ns units */
        if (set_timer(timer, &due, 0, NULL, NULL, FALSE)) {
            WaitForSingleObject(timer, INFINITE);
            return;
        }
    }
    Sleep((DWORD)((us + 999) / 1000));
}

void host_sleep_until_us(uint64_t deadline)
{
    uint64_t now = host_time_us();
    if (deadline > now)
        host_sleep_us(deadline - now);
}

/* Without a share mode the file is this process's: opening it again fails. */
/* GetVersionEx says 6.2 to a program without a manifest naming newer Windows */
void host_os_name(char *out, size_t n)
{
    typedef LONG(WINAPI * RtlGetVersionFn)(OSVERSIONINFOW *);
    HMODULE ntdll = GetModuleHandleA("ntdll.dll");
    RtlGetVersionFn get = ntdll ? (RtlGetVersionFn)(void (*)(void))GetProcAddress(ntdll, "RtlGetVersion") : NULL;
    OSVERSIONINFOW v = {sizeof v};
    if (get && get(&v) == 0)
        snprintf(out, n, "Windows %lu.%lu build %lu", (unsigned long)v.dwMajorVersion,
                 (unsigned long)v.dwMinorVersion, (unsigned long)v.dwBuildNumber);
    else
        snprintf(out, n, "Windows%s", s4r_win9x() ? " 9x" : "");
}

bool host_lock_instance(const char *path)
{
    static HANDLE lock = INVALID_HANDLE_VALUE;
    if (lock != INVALID_HANDLE_VALUE)
        return true;
    wchar_t *w = s4r_wide_path(path);
    if (!w)
        return true;        /* cannot lock: running beats refusing to start */
    for (int i = 0; i < 30 && lock == INVALID_HANDLE_VALUE; i++) {
        HANDLE h = CreateFileW(w, GENERIC_READ | GENERIC_WRITE, 0, NULL, OPEN_ALWAYS,
                               FILE_ATTRIBUTE_NORMAL, NULL);
        if (h != INVALID_HANDLE_VALUE)
            lock = h;
        else if (GetLastError() == ERROR_SHARING_VIOLATION)
            Sleep(100);     /* a restart starts before the old process is gone */
        else
            break;
    }
    DWORD err = lock == INVALID_HANDLE_VALUE ? GetLastError() : 0;
    free(w);
    return lock != INVALID_HANDLE_VALUE || err != ERROR_SHARING_VIOLATION;
}

/* Quoted so that the C runtime's command line parser gives back each argument as it was. */
static char *join_args(const char *const *args)
{
    size_t cap = 1;
    for (int i = 0; args[i]; i++)
        cap += 2 * strlen(args[i]) + 3;
    char *s = malloc(cap), *p = s;
    if (!s)
        return NULL;
    for (int i = 0; args[i]; i++) {
        const char *a = args[i];
        if (i)
            *p++ = ' ';
        if (*a && !strpbrk(a, " \t\n\v\"")) {
            size_t len = strlen(a);
            memcpy(p, a, len);
            p += len;
            continue;
        }
        *p++ = '"';
        for (;; a++) {
            size_t bs = 0;
            while (*a == '\\') {
                a++;
                bs++;
            }
            /* backslashes double only before a quote, the closing one included */
            size_t out = !*a ? 2 * bs : *a == '"' ? 2 * bs + 1 : bs;
            memset(p, '\\', out);
            p += out;
            if (!*a)
                break;
            *p++ = *a;
        }
        *p++ = '"';
    }
    *p = 0;
    return s;
}

static char *env_with_path_ansi(const char *dir)
{
    typedef LPCH (WINAPI *GetEnvironment)(void);
    typedef BOOL (WINAPI *FreeEnvironment)(LPCH);
    GetEnvironment get = (GetEnvironment)kernel_fn("GetEnvironmentStringsA");
    if (!get) {
        get = (GetEnvironment)kernel_fn("GetEnvironmentStrings");
    }
    FreeEnvironment release = (FreeEnvironment)kernel_fn("FreeEnvironmentStringsA");
    char *ansi_dir = s4r_ansi(dir), *env = get ? get() : NULL;
    if (!ansi_dir || !env) {
        free(ansi_dir);
        if (env && release) {
            release(env);
        }
        return NULL;
    }
    size_t len = 0, dlen = strlen(ansi_dir);
    while (env[len]) {
        len += strlen(env + len) + 1;
    }
    char *block = malloc(len + dlen + 8), *p = block;
    bool have_path = false;
    for (const char *v = env; block && *v; v += strlen(v) + 1) {
        if (!_strnicmp(v, "PATH=", 5)) {
            have_path = true;
            p += sprintf(p, "PATH=%s;%s", ansi_dir, v + 5) + 1;
        } else {
            size_t size = strlen(v) + 1;
            memcpy(p, v, size);
            p += size;
        }
    }
    if (block && !have_path) {
        p += sprintf(p, "PATH=%s", ansi_dir) + 1;
    }
    if (block) {
        *p = 0;
    }
    if (release) {
        release(env);
    }
    free(ansi_dir);
    return block;
}

/* this process's environment with dir in front of PATH */
static wchar_t *env_with_path(const char *dir)
{
    wchar_t *wdir = s4r_wide_path(dir), *env = GetEnvironmentStringsW();
    if (!wdir || !env) {
        free(wdir);
        if (env)
            FreeEnvironmentStringsW(env);
        return NULL;
    }
    size_t len = 0;
    while (env[len])
        len += wcslen(env + len) + 1;
    size_t dlen = wcslen(wdir);
    /* room for a PATH entry of its own when there is none */
    wchar_t *block = malloc((len + dlen + 8) * sizeof *block), *p = block;
    bool have_path = false;
    for (const wchar_t *v = env; block && *v; v += wcslen(v) + 1) {
        if (!_wcsnicmp(v, L"PATH=", 5)) {
            have_path = true;
            p += swprintf(p, len + dlen + 8 - (size_t)(p - block), L"PATH=%ls;%ls", wdir, v + 5) + 1;
        } else {
            wcscpy(p, v);
            p += wcslen(v) + 1;
        }
    }
    if (block && !have_path)
        p += swprintf(p, len + dlen + 8 - (size_t)(p - block), L"PATH=%ls", wdir) + 1;
    if (block)
        *p = 0;
    FreeEnvironmentStringsW(env);
    free(wdir);
    return block;
}

/* A console program started by one without a console (the launcher) gets a console window
 * of its own, which SDL's processes do not prevent; gcc would open one per file. */
bool host_run_hidden(const char *const *args, const char *dir_first, char **out, size_t *n, int *code)
{
    *out = NULL;
    *n = 0;
    bool win9x = s4r_win9x();
    char *line = join_args(args);
    wchar_t *cmd = line && !win9x ? s4r_wide_path(line) : NULL;
    wchar_t *env = dir_first && !win9x ? env_with_path(dir_first) : NULL;
    char *ansi_cmd = line && win9x ? s4r_ansi(line) : NULL;
    char *ansi_env = dir_first && win9x ? env_with_path_ansi(dir_first) : NULL;
    free(line);
    SECURITY_ATTRIBUTES sa = {sizeof sa, NULL, TRUE};
    HANDLE rd = NULL, wr = NULL, nul = INVALID_HANDLE_VALUE;
    LPPROC_THREAD_ATTRIBUTE_LIST list = NULL;
    typedef BOOL (WINAPI *InitAttributes)(LPPROC_THREAD_ATTRIBUTE_LIST, DWORD, DWORD, PSIZE_T);
    typedef BOOL (WINAPI *UpdateAttributes)(LPPROC_THREAD_ATTRIBUTE_LIST, DWORD, DWORD_PTR,
                                          PVOID, SIZE_T, PVOID, PSIZE_T);
    typedef VOID (WINAPI *DeleteAttributes)(LPPROC_THREAD_ATTRIBUTE_LIST);
    InitAttributes init_attributes = (InitAttributes)kernel_fn("InitializeProcThreadAttributeList");
    UpdateAttributes update_attributes = (UpdateAttributes)kernel_fn("UpdateProcThreadAttribute");
    DeleteAttributes delete_attributes = (DeleteAttributes)kernel_fn("DeleteProcThreadAttributeList");
    HANDLE spawn_lock = NULL;
    PROCESS_INFORMATION pi = {0};
    bool started = false;
    DWORD error = ERROR_OUTOFMEMORY;
    if ((!cmd && !ansi_cmd) || (dir_first && !env && !ansi_env)) {
        goto done;
    }
    bool have_attributes = !win9x && init_attributes && update_attributes && delete_attributes;
    if (!have_attributes) {
        /* without a handle list each child inherits every inheritable handle, also the pipe
         * another thread makes for its child: one at a time */
        static PVOID shared_lock;
        HANDLE fresh = CreateMutexA(NULL, FALSE, NULL);
        if (!fresh) {
            error = GetLastError();
            goto done;
        }
        HANDLE previous = InterlockedCompareExchangePointer(&shared_lock, fresh, NULL);
        if (previous) {
            CloseHandle(fresh);
        }
        spawn_lock = previous ? previous : fresh;
        DWORD wait = WaitForSingleObject(spawn_lock, INFINITE);
        if (wait != WAIT_OBJECT_0 && wait != WAIT_ABANDONED) {
            spawn_lock = NULL;
            error = GetLastError();
            goto done;
        }
    }
    if (!CreatePipe(&rd, &wr, &sa, 0) || (!win9x && !SetHandleInformation(rd, HANDLE_FLAG_INHERIT, 0))) {
        error = GetLastError();
        goto done;
    }
    nul = CreateFileA("NUL", GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, &sa, OPEN_EXISTING, 0, NULL);
    if (nul == INVALID_HANDLE_VALUE) {
        error = GetLastError();
        goto done;
    }
    /* only these two handles go to the child: gcc runs on several threads at once, and a
     * write end another child inherited would keep that pipe open until it exits */
    HANDLE inherit[2] = {wr, nul};
    SIZE_T size = 0;
    if (have_attributes) {
        init_attributes(NULL, 1, 0, &size);
        list = malloc(size);
        if (!list || !init_attributes(list, 1, 0, &size)) {
            error = list ? GetLastError() : ERROR_OUTOFMEMORY;
            free(list);
            list = NULL;
            goto done;
        }
        if (!update_attributes(list, 0, PROC_THREAD_ATTRIBUTE_HANDLE_LIST, inherit, sizeof inherit, NULL, NULL)) {
            error = GetLastError();
            goto done;
        }
    }
    STARTUPINFOEXW si = {0};
    si.StartupInfo.cb = have_attributes ? sizeof si : sizeof si.StartupInfo;
    si.StartupInfo.dwFlags = STARTF_USESTDHANDLES;
    si.StartupInfo.hStdInput = nul;
    si.StartupInfo.hStdOutput = wr;
    si.StartupInfo.hStdError = wr;
    si.lpAttributeList = list;
    /* A program Windows cannot load (the package's gcc on XP x64) would wait for a click on
     * an error box; children inherit this mode and fail with a code instead. */
    SetErrorMode(SetErrorMode(SEM_FAILCRITICALERRORS) | SEM_FAILCRITICALERRORS);
    if (win9x) {
        STARTUPINFOA ansi_si = {0};
        ansi_si.cb = sizeof ansi_si;
        ansi_si.dwFlags = STARTF_USESTDHANDLES;
        ansi_si.hStdInput = nul;
        ansi_si.hStdOutput = wr;
        ansi_si.hStdError = wr;
        started = CreateProcessA(NULL, ansi_cmd, NULL, NULL, TRUE, CREATE_NO_WINDOW, ansi_env, NULL, &ansi_si, &pi);
    } else {
        started = CreateProcessW(NULL, cmd, NULL, NULL, TRUE,
                                 CREATE_NO_WINDOW | CREATE_UNICODE_ENVIRONMENT
                                     | (have_attributes ? EXTENDED_STARTUPINFO_PRESENT : 0), env,
                                 NULL, &si.StartupInfo, &pi);
    }
    if (!started)
        error = GetLastError();
done:
    /* the child holds its own copies; without ours the pipe ends when it exits */
    if (wr)
        CloseHandle(wr);
    if (nul != INVALID_HANDLE_VALUE)
        CloseHandle(nul);
    if (list) {
        delete_attributes(list);
        free(list);
    }
    if (spawn_lock) {
        ReleaseMutex(spawn_lock);
    }
    free(cmd);
    free(env);
    free(ansi_cmd);
    free(ansi_env);
    if (!started) {
        if (rd)
            CloseHandle(rd);
        *code = (int)error;
        return false;
    }
    size_t len = 0, cap = 4096;
    char *buf = malloc(cap + 1);
    DWORD got;
    while (buf && ReadFile(rd, buf + len, (DWORD)(cap - len), &got, NULL) && got) {
        len += got;
        if (len == cap) {
            char *more = realloc(buf, 2 * cap + 1);
            if (!more)
                break;
            buf = more;
            cap *= 2;
        }
    }
    CloseHandle(rd);
    WaitForSingleObject(pi.hProcess, INFINITE);
    DWORD rc = 1;
    GetExitCodeProcess(pi.hProcess, &rc);
    CloseHandle(pi.hProcess);
    CloseHandle(pi.hThread);
    if (buf)
        buf[len] = 0;
    *out = buf;
    *n = buf ? len : 0;
    *code = (int)rc;
    return true;
}

/* Winsock 2 is loaded when the game first asks for it: Windows 95 has none, and an
 * import of WS2_32.dll would stop the program from starting there. */
const bool host_bound_gets_broadcasts = true;

static int net_error;
static int(WSAAPI *p_WSAStartup)(WORD, LPWSADATA);
static int(WSAAPI *p_WSAGetLastError)(void);
static int(WSAAPI *p_WSAIoctl)(SOCKET, DWORD, LPVOID, DWORD, LPVOID, DWORD, LPDWORD, LPWSAOVERLAPPED,
                               LPWSAOVERLAPPED_COMPLETION_ROUTINE);
static SOCKET(WSAAPI *p_socket)(int, int, int);
static int(WSAAPI *p_closesocket)(SOCKET);
static int(WSAAPI *p_ioctlsocket)(SOCKET, long, u_long *);
static int(WSAAPI *p_bind)(SOCKET, const struct sockaddr *, int);
static int(WSAAPI *p_setsockopt)(SOCKET, int, int, const char *, int);
static int(WSAAPI *p_getsockopt)(SOCKET, int, int, char *, int *);
static int(WSAAPI *p_getsockname)(SOCKET, struct sockaddr *, int *);
static int(WSAAPI *p_getpeername)(SOCKET, struct sockaddr *, int *);
static int(WSAAPI *p_sendto)(SOCKET, const char *, int, int, const struct sockaddr *, int);
static int(WSAAPI *p_recvfrom)(SOCKET, char *, int, int, struct sockaddr *, int *);
static int(WSAAPI *p_connect)(SOCKET, const struct sockaddr *, int);
static int(WSAAPI *p_listen)(SOCKET, int);
static SOCKET(WSAAPI *p_accept)(SOCKET, struct sockaddr *, int *);
static int(WSAAPI *p_send)(SOCKET, const char *, int, int);
static int(WSAAPI *p_recv)(SOCKET, char *, int, int);
static int(WSAAPI *p_shutdown)(SOCKET, int);
static int(WSAAPI *p_select)(int, fd_set *, fd_set *, fd_set *, const struct timeval *);
static int(WSAAPI *p_gethostname)(char *, int);

#define WS_FN(name) (*(FARPROC *)&p_##name = GetProcAddress(ws2, #name)) != NULL

static bool net_fail(void)
{
    net_error = p_WSAGetLastError();
    return false;
}

bool host_net_init(void)
{
    static int state;           /* 0 not tried, 1 ready, 2 missing */
    if (state)
        return state == 1;
    state = 2;
    HMODULE ws2 = LoadLibraryA("ws2_32.dll");
    if (!ws2)
        return false;
    if (!(WS_FN(WSAStartup) && WS_FN(WSAGetLastError) && WS_FN(WSAIoctl) && WS_FN(socket) && WS_FN(closesocket) &&
          WS_FN(ioctlsocket) && WS_FN(bind) && WS_FN(setsockopt) && WS_FN(getsockopt) && WS_FN(getsockname) &&
          WS_FN(getpeername) && WS_FN(sendto) && WS_FN(recvfrom) && WS_FN(connect) && WS_FN(listen) &&
          WS_FN(accept) && WS_FN(send) && WS_FN(recv) && WS_FN(shutdown) && WS_FN(select) && WS_FN(gethostname)))
        return false;
    WSADATA data;
    if (p_WSAStartup(MAKEWORD(2, 2), &data))
        return false;
    state = 1;
    return true;
}

int host_net_error(void) { return net_error; }

int host_net_ifaces(HostIface *out, int max)
{
    INTERFACE_INFO list[32];
    DWORD bytes = 0;
    SOCKET s = p_socket(AF_INET, SOCK_DGRAM, 0);
    if (s == INVALID_SOCKET)
        return 0;
    int r = p_WSAIoctl(s, SIO_GET_INTERFACE_LIST, NULL, 0, list, sizeof list, &bytes, NULL, NULL);
    p_closesocket(s);
    if (r)
        return 0;
    int n = 0;
    for (DWORD i = 0; i < bytes / sizeof *list && n < max; i++) {
        if (!(list[i].iiFlags & IFF_UP) || (list[i].iiFlags & IFF_LOOPBACK) ||
            list[i].iiAddress.Address.sa_family != AF_INET)
            continue;
        out[n].addr = list[i].iiAddress.AddressIn.sin_addr.s_addr;
        out[n].mask = list[i].iiNetmask.AddressIn.sin_addr.s_addr;
        n++;
    }
    return n;
}

bool host_net_hostname(char *out, size_t n)
{
    if (p_gethostname(out, (int)n))
        return net_fail();
    out[n - 1] = 0;
    return true;
}

HostSock host_sock_open(bool stream)
{
    SOCKET s = p_socket(AF_INET, stream ? SOCK_STREAM : SOCK_DGRAM, 0);
    if (s == INVALID_SOCKET) {
        net_fail();
        return HOST_SOCK_NONE;
    }
    u_long on = 1;
    p_ioctlsocket(s, FIONBIO, &on);
    if (!stream) {
        /* SIO_UDP_CONNRESET off: a port unreachable for a datagram sent earlier would
         * otherwise fail the socket's next recvfrom */
        BOOL off = FALSE;
        DWORD bytes;
        p_WSAIoctl(s, _WSAIOW(IOC_VENDOR, 12), &off, sizeof off, NULL, 0, &bytes, NULL, NULL);
    }
    return (HostSock)s;
}

void host_sock_close(HostSock s) { p_closesocket((SOCKET)s); }

static struct sockaddr_in sock_addr(uint32_t addr, uint16_t port)
{
    struct sockaddr_in a = {0};
    a.sin_family = AF_INET;
    a.sin_addr.s_addr = addr;
    a.sin_port = port;
    return a;
}

bool host_sock_bind(HostSock s, uint32_t addr, uint16_t port, bool reuse)
{
    if (reuse) {
        BOOL on = TRUE;
        p_setsockopt((SOCKET)s, SOL_SOCKET, SO_REUSEADDR, (const char *)&on, sizeof on);
    }
    struct sockaddr_in a = sock_addr(addr, port);
    return !p_bind((SOCKET)s, (struct sockaddr *)&a, sizeof a) || net_fail();
}

bool host_sock_broadcast(HostSock s, bool on)
{
    BOOL v = on;
    return !p_setsockopt((SOCKET)s, SOL_SOCKET, SO_BROADCAST, (const char *)&v, sizeof v) || net_fail();
}

bool host_sock_option(HostSock s, int level, int name, int value)
{
    return !p_setsockopt((SOCKET)s, level, name, (const char *)&value, sizeof value) || net_fail();
}

bool host_sock_name(HostSock s, bool peer, uint32_t *addr, uint16_t *port)
{
    struct sockaddr_in a;
    int n = sizeof a;
    if ((peer ? p_getpeername : p_getsockname)((SOCKET)s, (struct sockaddr *)&a, &n))
        return net_fail();
    *addr = a.sin_addr.s_addr;
    *port = a.sin_port;
    return true;
}

int host_sock_sendto(HostSock s, const void *buf, int len, uint32_t addr, uint16_t port)
{
    struct sockaddr_in a = sock_addr(addr, port);
    int r = p_sendto((SOCKET)s, buf, len, 0, (struct sockaddr *)&a, sizeof a);
    return r == SOCKET_ERROR ? (net_fail(), -1) : r;
}

int host_sock_recvfrom(HostSock s, void *buf, int len, uint32_t *addr, uint16_t *port)
{
    struct sockaddr_in a = {0};
    int n = sizeof a;
    int r = p_recvfrom((SOCKET)s, buf, len, 0, (struct sockaddr *)&a, &n);
    if (r == SOCKET_ERROR) {
        net_fail();
        if (net_error != WSAEMSGSIZE)
            return -1;
        r = len;                /* cut, as on Linux and macOS */
    }
    *addr = a.sin_addr.s_addr;
    *port = a.sin_port;
    return r;
}

bool host_sock_connect(HostSock s, uint32_t addr, uint16_t port)
{
    struct sockaddr_in a = sock_addr(addr, port);
    return !p_connect((SOCKET)s, (struct sockaddr *)&a, sizeof a) || net_fail();
}

bool host_sock_listen(HostSock s, int backlog) { return !p_listen((SOCKET)s, backlog) || net_fail(); }

HostSock host_sock_accept(HostSock s, uint32_t *addr, uint16_t *port)
{
    struct sockaddr_in a = {0};
    int n = sizeof a;
    SOCKET c = p_accept((SOCKET)s, (struct sockaddr *)&a, &n);
    if (c == INVALID_SOCKET) {
        net_fail();
        return HOST_SOCK_NONE;
    }
    u_long on = 1;
    p_ioctlsocket(c, FIONBIO, &on);
    *addr = a.sin_addr.s_addr;
    *port = a.sin_port;
    return (HostSock)c;
}

int host_sock_send(HostSock s, const void *buf, int len)
{
    int r = p_send((SOCKET)s, buf, len, 0);
    return r == SOCKET_ERROR ? (net_fail(), -1) : r;
}

int host_sock_recv(HostSock s, void *buf, int len, bool peek)
{
    int r = p_recv((SOCKET)s, buf, len, peek ? MSG_PEEK : 0);
    return r == SOCKET_ERROR ? (net_fail(), -1) : r;
}

bool host_sock_shutdown(HostSock s, int how) { return !p_shutdown((SOCKET)s, how) || net_fail(); }

/* FD_ISSET calls __WSAFDIsSet, an import of WS2_32.dll */
static bool in_set(const fd_set *set, SOCKET s)
{
    for (u_int i = 0; i < set->fd_count; i++)
        if (set->fd_array[i] == s)
            return true;
    return false;
}

int host_sock_poll(HostSock s)
{
    fd_set r, w, e;
    FD_ZERO(&r);
    FD_ZERO(&w);
    FD_ZERO(&e);
    FD_SET((SOCKET)s, &r);
    FD_SET((SOCKET)s, &w);
    FD_SET((SOCKET)s, &e);
    struct timeval zero = {0, 0};
    if (p_select(0, &r, &w, &e, &zero) <= 0)
        return 0;
    return (in_set(&r, (SOCKET)s) ? HOST_SOCK_READ : 0) | (in_set(&w, (SOCKET)s) ? HOST_SOCK_WRITE : 0) |
           (in_set(&e, (SOCKET)s) ? HOST_SOCK_FAILED : 0);
}

int host_sock_pending(HostSock s)
{
    u_long n = 0;
    return p_ioctlsocket((SOCKET)s, FIONREAD, &n) ? 0 : (int)n;
}

int host_sock_error(HostSock s)
{
    int e = 0, n = sizeof e;
    p_getsockopt((SOCKET)s, SOL_SOCKET, SO_ERROR, (char *)&e, &n);
    return e;
}
