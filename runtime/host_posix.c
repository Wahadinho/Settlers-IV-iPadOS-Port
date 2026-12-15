/* host.h for Linux and macOS. */
#define _GNU_SOURCE
#ifdef __APPLE__
/* ucontext.h refuses to build without _XOPEN_SOURCE (it also puts the machine context
 * into ucontext_t); _DARWIN_C_SOURCE keeps the rest of the system's API visible */
#define _XOPEN_SOURCE 700
#define _DARWIN_C_SOURCE
#endif
#include <dlfcn.h>
#include <errno.h>
#include <fcntl.h>
#if defined(__GLIBC__) || defined(__APPLE__)
#include <execinfo.h>
#define HAVE_BACKTRACE 1
#endif
#include <pthread.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/file.h>
#include <ucontext.h>
#include <sys/mman.h>
#include <sys/utsname.h>
#ifdef __ANDROID__
#include <sys/system_properties.h>
#endif
#include <time.h>
#include <unistd.h>
#include <arpa/inet.h>
#include <ifaddrs.h>
#include <net/if.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <poll.h>
#include <sys/ioctl.h>
#include <sys/socket.h>

#include "host.h"
#include "rt.h"

#ifndef MAP_NORESERVE
#define MAP_NORESERVE 0
#endif

void *host_reserve_any(uint64_t size)
{
    if (size > SIZE_MAX) {
        return NULL;
    }
    void *p = mmap(NULL, (size_t)size, PROT_NONE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_NORESERVE, -1, 0);
    return p == MAP_FAILED ? NULL : p;
}

bool host_reserve(void *base, uint64_t size)
{
#ifdef MAP_FIXED_NOREPLACE
    int fixed = MAP_FIXED_NOREPLACE;
#else
    int fixed = 0;   /* macOS: the address is a hint, checked below */
#endif
    void *p = mmap(base, size, PROT_NONE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_NORESERVE | fixed, -1, 0);
    if (p == MAP_FAILED)
        return false;
    if (p != base) {
        munmap(p, size);
        return false;
    }
    return true;
}

/* The guest asks in 4 KiB pages; Apple Silicon has 16 KiB pages and
 * mprotect refuses an address that is not aligned to them. */
bool host_commit(void *p, uint64_t size)
{
    uintptr_t page = (uintptr_t)sysconf(_SC_PAGESIZE);
    uintptr_t start = (uintptr_t)p & ~(page - 1);
    uintptr_t end = ((uintptr_t)p + size + page - 1) & ~(page - 1);
    return mprotect((void *)start, end - start, PROT_READ | PROT_WRITE) == 0;
}

bool host_thread(void *(*fn)(void *), uint64_t stack_size)
{
    pthread_attr_t attr;
    pthread_t th;
    pthread_attr_init(&attr);
    pthread_attr_setstacksize(&attr, stack_size);
    pthread_attr_setdetachstate(&attr, PTHREAD_CREATE_DETACHED);
    return pthread_create(&th, &attr, fn, NULL) == 0;
}

/* Coroutines are ucontext contexts with mmap'd stacks (deprecated on
 * macOS, but still working there). */
struct HostCoro {
#ifdef __ANDROID__
    void *sp;
#else
    ucontext_t ctx;
#endif
    void (*fn)(void *);
    void *arg;
    void *stack;
    uint64_t stack_size;
    bool main;
};

static HostCoro *coro_current;

HostCoro *host_coro_main(void)
{
    static HostCoro main_coro;
    main_coro.main = true;
    coro_current = &main_coro;
    return &main_coro;
}

static void coro_entry(void)
{
    coro_current->fn(coro_current->arg);
    _exit(3);                   /* fn must not return */
}

HostCoro *host_coro_new(void (*fn)(void *), void *arg, uint64_t stack_size)
{
    /* getcontext returns twice, as setjmp does; the pointer must survive the second return */
    HostCoro *volatile c = calloc(1, sizeof *c);
    void *stack = mmap(NULL, stack_size, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANON | MAP_NORESERVE, -1, 0);
    if (!c || stack == MAP_FAILED) {
        free(c);
        return NULL;
    }
    c->fn = fn;
    c->arg = arg;
    c->stack = stack;
    c->stack_size = stack_size;
#ifdef __ANDROID__
    /* Bionic has no makecontext. Match the saved frame in android/app/switch.S. */
    uintptr_t *top = (uintptr_t *)((char *)stack + stack_size);
#ifdef __aarch64__
    c->sp = top - 20;
    top[-1] = (uintptr_t)coro_entry;
#else
    c->sp = top - 8;
    top[-2] = (uintptr_t)coro_entry;
#endif
#else
    getcontext(&c->ctx);
    c->ctx.uc_stack.ss_sp = stack;
    c->ctx.uc_stack.ss_size = stack_size;
    c->ctx.uc_link = NULL;
    makecontext(&c->ctx, coro_entry, 0);
#endif
    return c;
}

void host_coro_switch(HostCoro *to)
{
    HostCoro *from = coro_current;
    coro_current = to;
#ifdef __ANDROID__
    extern void s4r_switch(void **save, void *next);
    s4r_switch(&from->sp, to->sp);
#else
    swapcontext(&from->ctx, &to->ctx);
#endif
}

void host_coro_free(HostCoro *c)
{
    if (!c || c->main)
        return;
    munmap(c->stack, (size_t)c->stack_size);
    free(c);
}

static void (*fault_report)(uint64_t, uint64_t, int);

/* Only write() here: the detailed report may need a lock the faulting code held. */
static void fault_write(const char *s, size_t n)
{
    while (n) {
        ssize_t k = write(STDERR_FILENO, s, n);
        if (k <= 0)
            return;
        s += k;
        n -= (size_t)k;
    }
}

static void fault_text(const char *s)
{
    size_t n = 0;
    while (s[n])
        n++;
    fault_write(s, n);
}

static void fault_hex(uint64_t v)
{
    char b[16];
    int i = 16;
    do {
        b[--i] = "0123456789abcdef"[v & 15];
        v >>= 4;
    } while (v && i > 0);
    fault_write(b + i, (size_t)(16 - i));
}

static void fault_uint(unsigned v)
{
    char b[10];
    int i = 10;
    do {
        b[--i] = (char)('0' + v % 10);
        v /= 10;
    } while (v && i > 0);
    fault_write(b + i, (size_t)(10 - i));
}

static void on_fault(int sig, siginfo_t *si, void *uc)
{
    static volatile sig_atomic_t in_fault;
    const ucontext_t *u = uc;
    uint64_t pc = 0;
#if defined(__linux__) && defined(__x86_64__)
    pc = (uint64_t)u->uc_mcontext.gregs[REG_RIP];
#elif defined(__linux__) && defined(__aarch64__)
    pc = (uint64_t)u->uc_mcontext.pc;
#elif defined(__APPLE__) && defined(__x86_64__)
    pc = (uint64_t)u->uc_mcontext->__ss.__rip;
#elif defined(__APPLE__) && defined(__aarch64__)
    pc = (uint64_t)u->uc_mcontext->__ss.__pc;
#else
    (void)u;
#endif
    if (in_fault)
        _exit(2);
    in_fault = 1;
    uint64_t a = (uint64_t)(uintptr_t)si->si_addr;
    bool guest = a >= MEMBASE && a < MEMBASE + 0x100000000ULL;
    fault_text("[fatal] ");
    fault_text(guest ? "guest memory fault" : "host fault");
    fault_text(" (signal ");
    fault_uint((unsigned)sig);
    fault_text(guest ? ") at guest address 0x" : ") at 0x");
    fault_hex(guest ? a - MEMBASE : a);
    fault_text(", code at 0x");
    fault_hex(pc);
    fault_text("\n");
    if (fault_report)
        fault_report(a, pc, sig);
    _exit(2);
}

void host_code_name(uint64_t pc, char *out, size_t n)
{
    Dl_info di;
    out[0] = 0;
    if (!pc || !dladdr((void *)(uintptr_t)pc, &di) || !di.dli_fname)
        return;
    const char *file = strrchr(di.dli_fname, '/');
    snprintf(out, n, "%s+0x%llx%s%s", file ? file + 1 : di.dli_fname,
             (unsigned long long)(pc - (uint64_t)(uintptr_t)di.dli_fbase), di.dli_sname ? ", in " : "",
             di.dli_sname ? di.dli_sname : "");
}

void host_backtrace(void)
{
    void *pcs[48];
#ifdef HAVE_BACKTRACE
    int n = backtrace(pcs, 48);
#else
    int n = 0;
#endif
    fprintf(stderr, "host call stack:\n");
    for (int i = 0; i < n; i++) {
        char name[512];
        host_code_name((uint64_t)(uintptr_t)pcs[i], name, sizeof name);
        fprintf(stderr, "  %p  %s\n", pcs[i], name[0] ? name : "TinyCC's code or none");
    }
}

void host_fault_handler(void (*report)(uint64_t host_addr, uint64_t pc, int sig))
{
    static char alt_stack[64 * 1024] __attribute__((aligned(16)));
    stack_t ss;
    memset(&ss, 0, sizeof ss);
    ss.ss_sp = alt_stack;
    ss.ss_size = sizeof alt_stack;
    sigaltstack(&ss, NULL);
    fault_report = report;
    struct sigaction sa;
    memset(&sa, 0, sizeof sa);
    sa.sa_sigaction = on_fault;
    sa.sa_flags = SA_SIGINFO | SA_ONSTACK;
    sigaction(SIGSEGV, &sa, NULL);
    sigaction(SIGBUS, &sa, NULL);
}

uint64_t host_time_us(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint64_t)ts.tv_sec * 1000000u + (uint64_t)ts.tv_nsec / 1000u;
}

void host_sleep_us(uint64_t us)
{
    struct timespec ts = {(time_t)(us / 1000000u), (long)(us % 1000000u) * 1000};
    nanosleep(&ts, NULL);
}

void host_sleep_until_us(uint64_t deadline)
{
    uint64_t now = host_time_us();
    if (deadline > now)
        host_sleep_us(deadline - now);
}

/* The open descriptor is the lock: the system drops it when the process ends. */
void host_os_name(char *out, size_t n)
{
#ifdef __ANDROID__
    char release[PROP_VALUE_MAX] = "", sdk[PROP_VALUE_MAX] = "";
    __system_property_get("ro.build.version.release", release);
    __system_property_get("ro.build.version.sdk", sdk);
    snprintf(out, n, "Android %s (API %s)", release, sdk);
#else
    struct utsname u;
    if (uname(&u))
        snprintf(out, n, "unknown");
    else
        snprintf(out, n, "%s %s", u.sysname, u.release);
#endif
}

bool host_lock_instance(const char *path)
{
    static int fd = -1;
    if (fd >= 0)
        return true;
    fd = open(path, O_WRONLY | O_CREAT | O_CLOEXEC, 0600);
    if (fd < 0)
        return true;        /* cannot lock here: running beats refusing to start */
    for (int i = 0; i < 30; i++) {
        if (flock(fd, LOCK_EX | LOCK_NB) == 0)
            return true;
        if (errno != EWOULDBLOCK && errno != EAGAIN) {
            /* a network folder that cannot lock: two copies beat none */
            close(fd);
            fd = -1;
            return true;
        }
        host_sleep_us(100000);   /* a restart starts before the old process is gone */
    }
    close(fd);
    fd = -1;
    return false;
}

const bool host_bound_gets_broadcasts = false;

static int net_error;

static int wsa_error(int e)
{
    switch (e) {
    case EWOULDBLOCK: return 10035;
#if EAGAIN != EWOULDBLOCK
    case EAGAIN: return 10035;
#endif
    case EINPROGRESS: return 10036;
    case EALREADY: return 10037;
    case ENOTSOCK: return 10038;
    case EDESTADDRREQ: return 10039;
    case EMSGSIZE: return 10040;
    case ENOPROTOOPT: return 10042;
    case EAFNOSUPPORT: return 10047;
    case EADDRINUSE: return 10048;
    case EADDRNOTAVAIL: return 10049;
    case ENETDOWN: return 10050;
    case ENETUNREACH: return 10051;
    case ECONNABORTED: return 10053;
    case ECONNRESET: return 10054;
    case ENOBUFS: return 10055;
    case EISCONN: return 10056;
    case ENOTCONN: return 10057;
    case ETIMEDOUT: return 10060;
    case ECONNREFUSED: return 10061;
    case EHOSTUNREACH: return 10065;
    case EACCES: return 10013;
    case EMFILE: return 10024;
    default: return 10022;      /* WSAEINVAL */
    }
}

static bool net_fail(void)
{
    net_error = wsa_error(errno);
    return false;
}

bool host_net_init(void)
{
    /* a send to a peer that has gone must not end the program */
    signal(SIGPIPE, SIG_IGN);
    return true;
}

int host_net_error(void) { return net_error; }

int host_net_ifaces(HostIface *out, int max)
{
    struct ifaddrs *list;
    if (getifaddrs(&list))
        return 0;
    int n = 0;
    for (struct ifaddrs *i = list; i && n < max; i = i->ifa_next) {
        if (!i->ifa_addr || i->ifa_addr->sa_family != AF_INET || !(i->ifa_flags & IFF_UP) ||
            (i->ifa_flags & IFF_LOOPBACK))
            continue;
        out[n].addr = ((struct sockaddr_in *)i->ifa_addr)->sin_addr.s_addr;
        out[n].mask = i->ifa_netmask ? ((struct sockaddr_in *)i->ifa_netmask)->sin_addr.s_addr : 0xffffffffu;
        n++;
    }
    freeifaddrs(list);
    return n;
}

bool host_net_hostname(char *out, size_t n)
{
    if (gethostname(out, n))
        return net_fail();
    out[n - 1] = 0;
    return true;
}

HostSock host_sock_open(bool stream)
{
    int s = socket(AF_INET, stream ? SOCK_STREAM : SOCK_DGRAM, 0);
    if (s < 0) {
        net_fail();
        return HOST_SOCK_NONE;
    }
    fcntl(s, F_SETFL, fcntl(s, F_GETFL) | O_NONBLOCK);
    fcntl(s, F_SETFD, FD_CLOEXEC);
#ifdef SO_NOSIGPIPE
    int one = 1;
    setsockopt(s, SOL_SOCKET, SO_NOSIGPIPE, &one, sizeof one);
#endif
    return s;
}

void host_sock_close(HostSock s) { close((int)s); }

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
    int one = 1;
    if (reuse) {
        setsockopt((int)s, SOL_SOCKET, SO_REUSEADDR, &one, sizeof one);
#ifdef __APPLE__
        /* BSD lets a wildcard and a specific address share a UDP port only so */
        setsockopt((int)s, SOL_SOCKET, SO_REUSEPORT, &one, sizeof one);
#endif
    }
    struct sockaddr_in a = sock_addr(addr, port);
    return !bind((int)s, (struct sockaddr *)&a, sizeof a) || net_fail();
}

bool host_sock_broadcast(HostSock s, bool on)
{
    int v = on;
    return !setsockopt((int)s, SOL_SOCKET, SO_BROADCAST, &v, sizeof v) || net_fail();
}

bool host_sock_option(HostSock s, int level, int name, int value)
{
    int lv, nm;
    if (level == 0xffff && name == 0x1001)
        lv = SOL_SOCKET, nm = SO_SNDBUF;
    else if (level == 0xffff && name == 0x1002)
        lv = SOL_SOCKET, nm = SO_RCVBUF;
    else if (level == 0xffff && name == 0x8)
        lv = SOL_SOCKET, nm = SO_KEEPALIVE;
    else if (level == 6 && name == 1)
        lv = IPPROTO_TCP, nm = TCP_NODELAY;
    else {
        net_error = 10042;       /* WSAENOPROTOOPT */
        return false;
    }
    return !setsockopt((int)s, lv, nm, &value, sizeof value) || net_fail();
}

bool host_sock_name(HostSock s, bool peer, uint32_t *addr, uint16_t *port)
{
    struct sockaddr_in a;
    socklen_t n = sizeof a;
    if ((peer ? getpeername((int)s, (struct sockaddr *)&a, &n) : getsockname((int)s, (struct sockaddr *)&a, &n)))
        return net_fail();
    *addr = a.sin_addr.s_addr;
    *port = a.sin_port;
    return true;
}

int host_sock_sendto(HostSock s, const void *buf, int len, uint32_t addr, uint16_t port)
{
    struct sockaddr_in a = sock_addr(addr, port);
    ssize_t r = sendto((int)s, buf, (size_t)len, 0, (struct sockaddr *)&a, sizeof a);
    return r < 0 ? (net_fail(), -1) : (int)r;
}

int host_sock_recvfrom(HostSock s, void *buf, int len, uint32_t *addr, uint16_t *port)
{
    struct sockaddr_in a = {0};
    socklen_t n = sizeof a;
    ssize_t r = recvfrom((int)s, buf, (size_t)len, 0, (struct sockaddr *)&a, &n);
    if (r < 0) {
        net_fail();
        return -1;
    }
    *addr = a.sin_addr.s_addr;
    *port = a.sin_port;
    return (int)r;
}

bool host_sock_connect(HostSock s, uint32_t addr, uint16_t port)
{
    struct sockaddr_in a = sock_addr(addr, port);
    if (!connect((int)s, (struct sockaddr *)&a, sizeof a))
        return true;
    net_fail();
    if (net_error == 10036)
        net_error = 10035;      /* Winsock says WSAEWOULDBLOCK for a connection under way */
    return false;
}

bool host_sock_listen(HostSock s, int backlog) { return !listen((int)s, backlog) || net_fail(); }

HostSock host_sock_accept(HostSock s, uint32_t *addr, uint16_t *port)
{
    struct sockaddr_in a = {0};
    socklen_t n = sizeof a;
    int c = accept((int)s, (struct sockaddr *)&a, &n);
    if (c < 0) {
        net_fail();
        return HOST_SOCK_NONE;
    }
    fcntl(c, F_SETFL, fcntl(c, F_GETFL) | O_NONBLOCK);
    fcntl(c, F_SETFD, FD_CLOEXEC);
    *addr = a.sin_addr.s_addr;
    *port = a.sin_port;
    return c;
}

int host_sock_send(HostSock s, const void *buf, int len)
{
#ifdef MSG_NOSIGNAL
    ssize_t r = send((int)s, buf, (size_t)len, MSG_NOSIGNAL);
#else
    ssize_t r = send((int)s, buf, (size_t)len, 0);
#endif
    return r < 0 ? (net_fail(), -1) : (int)r;
}

int host_sock_recv(HostSock s, void *buf, int len, bool peek)
{
    ssize_t r = recv((int)s, buf, (size_t)len, peek ? MSG_PEEK : 0);
    return r < 0 ? (net_fail(), -1) : (int)r;
}

bool host_sock_shutdown(HostSock s, int how) { return !shutdown((int)s, how) || net_fail(); }

int host_sock_poll(HostSock s)
{
    struct pollfd p = {(int)s, POLLIN | POLLOUT, 0};
    if (poll(&p, 1, 0) <= 0)
        return 0;
    return (p.revents & (POLLIN | POLLHUP) ? HOST_SOCK_READ : 0) | (p.revents & POLLOUT ? HOST_SOCK_WRITE : 0) |
           (p.revents & POLLERR ? HOST_SOCK_FAILED : 0);
}

int host_sock_pending(HostSock s)
{
    int n = 0;
    return ioctl((int)s, FIONREAD, &n) ? 0 : n;
}

int host_sock_error(HostSock s)
{
    int e = 0;
    socklen_t n = sizeof e;
    getsockopt((int)s, SOL_SOCKET, SO_ERROR, &e, &n);
    return e ? wsa_error(e) : 0;
}
