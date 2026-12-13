/* WS2_32 and WSOCK32: the Winsock the game's SimpleNet (UDP on port 3105, broadcasts to
 * find games) and the Game Channel client use, over the host's sockets (host.h).
 * docs/game-notes.md, Network, has what the game does with it. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "host.h"
#include "rt.h"

#define WSAEFAULT 10014
#define WSAEINVAL 10022
#define WSAEMFILE 10024
#define WSAEWOULDBLOCK 10035
#define WSAENOTSOCK 10038
#define WSAEMSGSIZE 10040
#define WSAESOCKTNOSUPPORT 10044
#define WSAEAFNOSUPPORT 10047
#define WSAETIMEDOUT 10060
#define WSAECONNREFUSED 10061
#define WSASYSNOTREADY 10091
#define WSAVERNOTSUPPORTED 10092
#define WSANOTINITIALISED 10093
#define WSAHOST_NOT_FOUND 11001

#define SOCKET_ERROR 0xffffffffu
#define INVALID_SOCKET 0xffffffffu
#define SOCK_BASE 0x1000u           /* the guest's SOCKET values: SOCK_BASE + 4 * slot */
#define MAX_SOCKS 128
#define MAX_IFACES 32
#define QUEUE_MAX 256
#define DGRAM_MAX 65536

typedef struct Dgram {
    struct Dgram *next;
    uint32_t addr;
    uint16_t port;
    int len;
    uint8_t data[];
} Dgram;

typedef struct {
    bool used, stream, nonblocking, listening, broadcast, bound;
    HostSock h;
    uint32_t addr;              /* the local address the guest bound, network order */
    uint16_t port;
    Dgram *head, *tail;         /* broadcasts the port's catcher passed on */
    int queued;
} GSock;

/* Linux and macOS hand broadcasts only to a socket on the wildcard address: one per UDP
 * port the guest bound to a single address, which passes them on by the sender's subnet */
typedef struct {
    uint16_t port;
    HostSock h;
    int refs;
} Catcher;

static GSock socks[MAX_SOCKS];
static Catcher catchers[8];
static int started;
static HostIface ifaces[MAX_IFACES];
static int nifaces;
static uint32_t hostent_buf, ntoa_buf;
static uint8_t dgram_buf[DGRAM_MAX];

/* --lan-test N: copy N of up to 9 on one computer sees itself as 10.99.0.N in a LAN of
 * its own. Every guest port lives on 127.0.0.1 at LAN_PORT(N, port), so the sender's
 * copy and port come back from the host port; broadcasts go to all nine copies. */
#define LAN_NET 0x0000630au     /* 10.99.0.0 in network order */
#define LAN_ADDR(n) (LAN_NET | (uint32_t)(n) << 24)
#define LAN_LOOPBACK 0x0100007fu
static int lan_next_port[10];

static uint16_t bswap16(uint16_t v) { return (uint16_t)(v << 8 | v >> 8); }
static uint32_t bswap32(uint32_t v) { return v << 24 | (v & 0xff00) << 8 | (v >> 8 & 0xff00) | v >> 24; }

/* guest port 3000..3499 at 40000 + 1000 * N + (port - 3000); 0 (any) at 40500 + 1000 * N + k */
static uint16_t lan_host_port(int n, uint16_t guest_port)
{
    unsigned p = bswap16(guest_port);
    if (p >= 3000 && p < 3500)
        return bswap16((uint16_t)(40000 + 1000 * n + p - 3000));
    fatal("--lan-test: port %u is outside 3000..3499", p);
}

static bool lan_from_host(uint16_t host_port, uint32_t *addr, uint16_t *port)
{
    unsigned p = bswap16(host_port);
    if (p < 41000 || p >= 50000)
        return false;
    int n = (int)(p - 40000) / 1000, rest = (int)(p - 40000) % 1000;
    *addr = LAN_ADDR(n);
    *port = bswap16((uint16_t)(rest < 500 ? 3000 + rest : 60000 + rest));
    return true;
}

static void refresh_ifaces(void)
{
    if (opt.lan_test) {
        ifaces[0].addr = LAN_ADDR(opt.lan_test);
        ifaces[0].mask = 0x00ffffffu;
        nifaces = 1;
        return;
    }
    nifaces = host_net_ifaces(ifaces, MAX_IFACES);
}

static const HostIface *iface_of(uint32_t addr)
{
    for (int i = 0; i < nifaces; i++)
        if (ifaces[i].addr == addr)
            return &ifaces[i];
    return NULL;
}

static void wsa_fail(uint32_t err) { win_set_last_error(err); }

static GSock *sock_of(uint32_t s)
{
    uint32_t i = (s - SOCK_BASE) / 4;
    if (s < SOCK_BASE || (s - SOCK_BASE) % 4 || i >= MAX_SOCKS || !socks[i].used) {
        wsa_fail(WSAENOTSOCK);
        return NULL;
    }
    return &socks[i];
}

static uint32_t sock_id(const GSock *g) { return SOCK_BASE + 4 * (uint32_t)(g - socks); }

static bool read_sockaddr(uint32_t name, uint32_t len, uint32_t *addr, uint16_t *port)
{
    if (!name || len < 16) {
        wsa_fail(WSAEFAULT);
        return false;
    }
    if (RW(name) != 2) {
        wsa_fail(WSAEAFNOSUPPORT);
        return false;
    }
    memcpy(port, MEM_PTR(name + 2), 2);
    memcpy(addr, MEM_PTR(name + 4), 4);
    return true;
}

static void write_sockaddr(uint32_t name, uint32_t lenp, uint32_t addr, uint16_t port)
{
    if (!name)
        return;
    if (lenp && RD(lenp) < 16)
        return;
    memset(MEM_PTR(name), 0, 16);
    WW(name, 2);
    memcpy(MEM_PTR(name + 2), &port, 2);
    memcpy(MEM_PTR(name + 4), &addr, 4);
    if (lenp)
        WD(lenp, 16);
}

static Catcher *catcher_for(uint16_t port)
{
    for (size_t i = 0; i < sizeof catchers / sizeof *catchers; i++)
        if (catchers[i].refs && catchers[i].port == port)
            return &catchers[i];
    return NULL;
}

static bool catcher_open(uint16_t port)
{
    Catcher *c = catcher_for(port);
    if (c) {
        c->refs++;
        return true;
    }
    for (size_t i = 0; i < sizeof catchers / sizeof *catchers; i++) {
        c = &catchers[i];
        if (c->refs)
            continue;
        c->h = host_sock_open(false);
        if (c->h == HOST_SOCK_NONE)
            return false;
        if (!host_sock_bind(c->h, 0, port, true)) {
            rt_log("ws2_32: no broadcasts on port %u: error %d", bswap16(port), host_net_error());
            host_sock_close(c->h);
            return false;
        }
        c->port = port;
        c->refs = 1;
        return true;
    }
    fatal("ws2_32: more than %zu UDP ports bound to single addresses", sizeof catchers / sizeof *catchers);
}

static void catcher_release(uint16_t port)
{
    Catcher *c = catcher_for(port);
    if (c && !--c->refs)
        host_sock_close(c->h);
}

static void queue_push(GSock *g, uint32_t addr, uint16_t port, const void *data, int len)
{
    if (g->queued == QUEUE_MAX) {
        Dgram *old = g->head;
        g->head = old->next;
        if (!g->head)
            g->tail = NULL;
        free(old);
        g->queued--;
    }
    Dgram *d = malloc(sizeof *d + (size_t)len);
    if (!d)
        fatal("out of memory");
    d->next = NULL;
    d->addr = addr;
    d->port = port;
    d->len = len;
    memcpy(d->data, data, (size_t)len);
    if (g->tail)
        g->tail->next = d;
    else
        g->head = d;
    g->tail = d;
    g->queued++;
}

/* the broadcast goes to the socket bound to an address of the sender's subnet */
static void catcher_pump(uint16_t port)
{
    Catcher *c = catcher_for(port);
    if (!c)
        return;
    for (;;) {
        uint32_t addr;
        uint16_t from_port;
        int n = host_sock_recvfrom(c->h, dgram_buf, sizeof dgram_buf, &addr, &from_port);
        if (n < 0)
            return;
        GSock *to = NULL;
        for (int i = 0; i < MAX_SOCKS; i++) {
            GSock *g = &socks[i];
            if (!g->used || g->stream || !g->bound || g->port != port || !g->addr)
                continue;
            const HostIface *f = iface_of(g->addr);
            if (!to || (f && (f->addr & f->mask) == (addr & f->mask)))
                to = g;
        }
        if (to)
            queue_push(to, addr, from_port, dgram_buf, n);
    }
}

static void sock_free(GSock *g)
{
    if (g->h != HOST_SOCK_NONE)
        host_sock_close(g->h);
    if (!opt.lan_test && !host_bound_gets_broadcasts && !g->stream && g->bound && g->addr && g->port)
        catcher_release(g->port);
    while (g->head) {
        Dgram *d = g->head;
        g->head = d->next;
        free(d);
    }
    memset(g, 0, sizeof *g);
    g->h = HOST_SOCK_NONE;
}

/* the host socket's state, and readable while the catcher has queued datagrams */
static int sock_state(GSock *g)
{
    if (!g->stream && g->bound)
        catcher_pump(g->port);
    int st = host_sock_poll(g->h);
    if (g->head)
        st |= HOST_SOCK_READ;
    return st;
}

typedef struct {
    GSock *g;
    int want;
} WaitFor;

static bool wait_ready(void *ctx)
{
    WaitFor *w = ctx;
    return (sock_state(w->g) & w->want) != 0;
}

/* blocks the guest thread, others running, until the socket gets there; deadline 0 none */
static bool sock_wait(GSock *g, int want, uint64_t deadline)
{
    WaitFor w = {g, want | HOST_SOCK_FAILED};
    for (;;) {
        if (wait_ready(&w))
            return true;
        uint64_t now = host_time_us();
        if (deadline && now >= deadline)
            return false;
        uint64_t step = now + 5000;
        thread_wait(deadline && deadline < step ? deadline : step, wait_ready, &w);
    }
}

static void ws_WSAStartup(void)
{
    uint32_t version = ARG(0), data = ARG(1);
    if ((version & 0xff) < 1) {
        RET_STD(2, WSAVERNOTSUPPORTED);
        return;
    }
    if (!started && !host_net_init()) {
        RET_STD(2, WSASYSNOTREADY);
        return;
    }
    if (!started) {
        for (int i = 0; i < MAX_SOCKS; i++)
            socks[i].h = HOST_SOCK_NONE;
        hostent_buf = guest_alloc(1024);
        ntoa_buf = guest_alloc(16);
    }
    started++;
    if (data) {
        /* WSADATA: versions, description, status, limits, vendor info: 400 bytes */
        memset(MEM_PTR(data), 0, 400);
        WW(data, (version & 0xff) >= 2 ? 0x0202 : version & 0xffff);
        WW(data + 2, 0x0202);
        gstrcpy(data + 4, "WinSock 2.0");
        gstrcpy(data + 261, "Running");
        WW(data + 390, 0x7fff);
        WW(data + 392, 65467);
    }
    rt_log("ws2_32: WSAStartup %u.%u%s", version & 0xff, version >> 8 & 0xff,
           opt.lan_test ? ", test LAN on 127.0.0.1" : "");
    RET_STD(2, 0);
}

static void ws_WSACleanup(void)
{
    if (!started) {
        wsa_fail(WSANOTINITIALISED);
        RET_STD(0, SOCKET_ERROR);
        return;
    }
    if (!--started)
        for (int i = 0; i < MAX_SOCKS; i++)
            if (socks[i].used)
                sock_free(&socks[i]);
    RET_STD(0, 0);
}

static void ws_WSAGetLastError(void) { RET_STD(0, win_last_error()); }

static void ws_WSASetLastError(void)
{
    win_set_last_error(ARG(0));
    RET_STD(1, 0);
}

static void ws_socket(void)
{
    uint32_t af = ARG(0), type = ARG(1);
    if (af != 2) {
        wsa_fail(WSAEAFNOSUPPORT);
        RET_STD(3, INVALID_SOCKET);
        return;
    }
    if (type != 1 && type != 2) {
        wsa_fail(WSAESOCKTNOSUPPORT);
        RET_STD(3, INVALID_SOCKET);
        return;
    }
    int i = 0;
    while (i < MAX_SOCKS && socks[i].used)
        i++;
    if (i == MAX_SOCKS) {
        wsa_fail(WSAEMFILE);
        RET_STD(3, INVALID_SOCKET);
        return;
    }
    GSock *g = &socks[i];
    g->h = host_sock_open(type == 1);
    if (g->h == HOST_SOCK_NONE) {
        wsa_fail((uint32_t)host_net_error());
        RET_STD(3, INVALID_SOCKET);
        return;
    }
    g->used = true;
    g->stream = type == 1;
    RET_STD(3, sock_id(g));
}

static bool sock_bind(GSock *g, uint32_t addr, uint16_t port)
{
    if (opt.lan_test) {
        if (g->stream) {
            wsa_fail(WSAEAFNOSUPPORT);
            return false;
        }
        if (addr && addr != LAN_ADDR(opt.lan_test)) {
            wsa_fail(10049);   /* WSAEADDRNOTAVAIL */
            return false;
        }
        uint16_t hp;
        if (port)
            hp = lan_host_port(opt.lan_test, port);
        else {
            /* the copy's own range for ports the system would choose */
            int k = lan_next_port[opt.lan_test]++ % 500;
            hp = bswap16((uint16_t)(40500 + 1000 * opt.lan_test + k));
            port = bswap16((uint16_t)(60500 + k));
        }
        if (!host_sock_bind(g->h, LAN_LOOPBACK, hp, true)) {
            wsa_fail((uint32_t)host_net_error());
            return false;
        }
        g->addr = LAN_ADDR(opt.lan_test);
        g->port = port;
        g->bound = true;
        return true;
    }
    bool catch = !host_bound_gets_broadcasts && !g->stream && addr && addr != LAN_LOOPBACK;
    if (!host_sock_bind(g->h, addr, port, catch)) {
        wsa_fail((uint32_t)host_net_error());
        return false;
    }
    if (!port) {
        uint32_t a;
        if (!host_sock_name(g->h, false, &a, &port)) {
            wsa_fail((uint32_t)host_net_error());
            return false;
        }
    }
    g->addr = addr;
    g->port = port;
    g->bound = true;
    if (catch && !catcher_open(port))
        rt_log("ws2_32: %u.%u.%u.%u:%u gets no broadcasts", addr & 0xff, addr >> 8 & 0xff, addr >> 16 & 0xff,
               addr >> 24, bswap16(port));
    return true;
}

static void ws_bind(void)
{
    GSock *g = sock_of(ARG(0));
    uint32_t addr;
    uint16_t port;
    if (!g || !read_sockaddr(ARG(1), ARG(2), &addr, &port) || !sock_bind(g, addr, port)) {
        RET_STD(3, SOCKET_ERROR);
        return;
    }
    RET_STD(3, 0);
}

static void ws_closesocket(void)
{
    GSock *g = sock_of(ARG(0));
    if (!g) {
        RET_STD(1, SOCKET_ERROR);
        return;
    }
    sock_free(g);
    RET_STD(1, 0);
}

static void ws_shutdown(void)
{
    GSock *g = sock_of(ARG(0));
    if (!g) {
        RET_STD(2, SOCKET_ERROR);
        return;
    }
    /* Winsock accepts it on a datagram socket; Linux and macOS refuse an unconnected one */
    if (g->stream && !host_sock_shutdown(g->h, (int)ARG(1))) {
        wsa_fail((uint32_t)host_net_error());
        RET_STD(2, SOCKET_ERROR);
        return;
    }
    RET_STD(2, 0);
}

static void ws_setsockopt(void)
{
    GSock *g = sock_of(ARG(0));
    uint32_t level = ARG(1), name = ARG(2), val = ARG(3), len = ARG(4);
    if (!g) {
        RET_STD(5, SOCKET_ERROR);
        return;
    }
    uint32_t v = len >= 4 ? RD(val) : len ? RB(val) : 0;
    bool ok = true;
    if (level == 0xffff && name == 0x20) {
        g->broadcast = v != 0;
        ok = opt.lan_test || host_sock_broadcast(g->h, g->broadcast);
    } else if (level == 0xffff && name == 0x4)
        ;   /* SO_REUSEADDR: bind sets it where it is needed */
    else if (level == 0xffff && name == 0x80)
        ;   /* SO_LINGER: closing never waits here */
    else if ((level == 0xffff && (name == 0x1001 || name == 0x1002 || name == 0x8)) || (level == 6 && name == 1))
        ok = host_sock_option(g->h, (int)level, (int)name, (int)v);
    else
        fatal("ws2_32: setsockopt level 0x%x option 0x%x", level, name);
    if (!ok) {
        wsa_fail((uint32_t)host_net_error());
        RET_STD(5, SOCKET_ERROR);
        return;
    }
    RET_STD(5, 0);
}

static void ws_getsockopt(void)
{
    GSock *g = sock_of(ARG(0));
    uint32_t level = ARG(1), name = ARG(2), val = ARG(3), lenp = ARG(4);
    if (!g) {
        RET_STD(5, SOCKET_ERROR);
        return;
    }
    if (!val || !lenp || RD(lenp) < 4) {
        wsa_fail(WSAEFAULT);
        RET_STD(5, SOCKET_ERROR);
        return;
    }
    uint32_t v;
    if (level == 0xffff && name == 0x1007)
        v = (uint32_t)host_sock_error(g->h);
    else if (level == 0xffff && name == 0x1008)
        v = g->stream ? 1 : 2;
    else if (level == 0xffff && name == 0x20)
        v = g->broadcast;
    else if (level == 0xffff && (name == 0x1001 || name == 0x1002))
        v = 65536;
    else
        fatal("ws2_32: getsockopt level 0x%x option 0x%x", level, name);
    WD(val, v);
    WD(lenp, 4);
    RET_STD(5, 0);
}

static void ws_ioctlsocket(void)
{
    GSock *g = sock_of(ARG(0));
    uint32_t cmd = ARG(1), argp = ARG(2);
    if (!g) {
        RET_STD(3, SOCKET_ERROR);
        return;
    }
    if (cmd == 0x8004667e)       /* FIONBIO */
        g->nonblocking = RD(argp) != 0;
    else if (cmd == 0x4004667f) { /* FIONREAD */
        sock_state(g);
        WD(argp, g->head ? (uint32_t)g->head->len : (uint32_t)host_sock_pending(g->h));
    } else
        fatal("ws2_32: ioctlsocket 0x%08x", cmd);
    RET_STD(3, 0);
}

static void ws_getsockname(void)
{
    GSock *g = sock_of(ARG(0));
    if (!g) {
        RET_STD(3, SOCKET_ERROR);
        return;
    }
    if (!g->bound) {
        wsa_fail(WSAEINVAL);
        RET_STD(3, SOCKET_ERROR);
        return;
    }
    write_sockaddr(ARG(1), ARG(2), g->addr, g->port);
    RET_STD(3, 0);
}

static void ws_getpeername(void)
{
    GSock *g = sock_of(ARG(0));
    uint32_t addr;
    uint16_t port;
    if (!g) {
        RET_STD(3, SOCKET_ERROR);
        return;
    }
    if (!host_sock_name(g->h, true, &addr, &port)) {
        wsa_fail((uint32_t)host_net_error());
        RET_STD(3, SOCKET_ERROR);
        return;
    }
    write_sockaddr(ARG(1), ARG(2), addr, port);
    RET_STD(3, 0);
}

static int lan_sendto(GSock *g, const void *buf, int len, uint32_t addr, uint16_t port)
{
    if (!g->bound && !sock_bind(g, 0, 0))
        return -1;
    bool all = addr == 0xffffffffu || addr == (LAN_NET | 0xff000000u);
    int sent = -1;
    for (int n = 1; n <= 9; n++)
        if (all || addr == LAN_ADDR(n)) {
            int r = host_sock_sendto(g->h, buf, len, LAN_LOOPBACK, lan_host_port(n, port));
            if (r >= 0)
                sent = r;
        }
    /* a copy that is not running is no error: UDP does not tell either */
    return sent < 0 ? len : sent;
}

static void ws_sendto(void)
{
    GSock *g = sock_of(ARG(0));
    uint32_t buf = ARG(1), len = ARG(2), to = ARG(4), tolen = ARG(5);
    uint32_t addr;
    uint16_t port;
    if (!g) {
        RET_STD(6, SOCKET_ERROR);
        return;
    }
    if (!to) {
        int r = host_sock_send(g->h, MEM_PTR(buf), (int)len);
        if (r < 0)
            wsa_fail((uint32_t)host_net_error());
        RET_STD(6, r < 0 ? SOCKET_ERROR : (uint32_t)r);
        return;
    }
    if (!read_sockaddr(to, tolen, &addr, &port)) {
        RET_STD(6, SOCKET_ERROR);
        return;
    }
    int r;
    if (opt.lan_test)
        r = lan_sendto(g, MEM_PTR(buf), (int)len, addr, port);
    else {
        /* the limited broadcast leaves by one interface only; the subnet's own broadcast
         * address reaches the LAN (or VPN) of the address the socket is bound to */
        const HostIface *f = addr == 0xffffffffu && g->bound && g->addr ? iface_of(g->addr) : NULL;
        if (f && f->mask != 0xffffffffu)
            addr = f->addr | ~f->mask;
        r = host_sock_sendto(g->h, MEM_PTR(buf), (int)len, addr, port);
        if (r < 0)
            wsa_fail((uint32_t)host_net_error());
    }
    RET_STD(6, r < 0 ? SOCKET_ERROR : (uint32_t)r);
}

static void ws_recvfrom(void)
{
    GSock *g = sock_of(ARG(0));
    uint32_t buf = ARG(1), len = ARG(2), from = ARG(4), fromlen = ARG(5);
    if (!g) {
        RET_STD(6, SOCKET_ERROR);
        return;
    }
    if (g->stream) {
        fatal("ws2_32: recvfrom on a stream socket");
    }
    if (!g->bound) {
        wsa_fail(WSAEINVAL);
        RET_STD(6, SOCKET_ERROR);
        return;
    }
    for (;;) {
        uint32_t addr = 0;
        uint16_t port = 0;
        int n;
        sock_state(g);
        if (g->head) {
            Dgram *d = g->head;
            g->head = d->next;
            if (!g->head)
                g->tail = NULL;
            g->queued--;
            n = d->len;
            addr = d->addr;
            port = d->port;
            memcpy(dgram_buf, d->data, (size_t)n);
            free(d);
        } else
            n = host_sock_recvfrom(g->h, dgram_buf, sizeof dgram_buf, &addr, &port);
        if (n < 0) {
            int e = host_net_error();
            if (e == WSAEWOULDBLOCK && !g->nonblocking) {
                sock_wait(g, HOST_SOCK_READ, 0);
                continue;
            }
            wsa_fail((uint32_t)e);
            RET_STD(6, SOCKET_ERROR);
            return;
        }
        if (opt.lan_test && addr == LAN_LOOPBACK && !lan_from_host(port, &addr, &port))
            continue;
        write_sockaddr(from, fromlen, addr, port);
        memcpy(MEM_PTR(buf), dgram_buf, (size_t)n < len ? (size_t)n : len);
        if ((uint32_t)n > len) {
            wsa_fail(WSAEMSGSIZE);
            RET_STD(6, SOCKET_ERROR);
            return;
        }
        RET_STD(6, (uint32_t)n);
        return;
    }
}

static void ws_connect(void)
{
    GSock *g = sock_of(ARG(0));
    uint32_t addr;
    uint16_t port;
    if (!g || !read_sockaddr(ARG(1), ARG(2), &addr, &port)) {
        RET_STD(3, SOCKET_ERROR);
        return;
    }
    if (opt.lan_test) {
        wsa_fail(WSAECONNREFUSED);
        RET_STD(3, SOCKET_ERROR);
        return;
    }
    if (!host_sock_connect(g->h, addr, port)) {
        int e = host_net_error();
        if (e != WSAEWOULDBLOCK || g->nonblocking) {
            wsa_fail((uint32_t)e);
            RET_STD(3, SOCKET_ERROR);
            return;
        }
        /* about as long as Windows tries */
        if (!sock_wait(g, HOST_SOCK_WRITE, host_time_us() + 21000000)) {
            wsa_fail(WSAETIMEDOUT);
            RET_STD(3, SOCKET_ERROR);
            return;
        }
        if ((e = host_sock_error(g->h))) {
            wsa_fail((uint32_t)e);
            RET_STD(3, SOCKET_ERROR);
            return;
        }
    }
    RET_STD(3, 0);
}

static void ws_listen(void)
{
    GSock *g = sock_of(ARG(0));
    if (!g || !host_sock_listen(g->h, (int)ARG(1))) {
        if (g)
            wsa_fail((uint32_t)host_net_error());
        RET_STD(2, SOCKET_ERROR);
        return;
    }
    g->listening = true;
    RET_STD(2, 0);
}

static void ws_accept(void)
{
    GSock *g = sock_of(ARG(0));
    if (!g) {
        RET_STD(3, INVALID_SOCKET);
        return;
    }
    for (;;) {
        uint32_t addr;
        uint16_t port;
        HostSock h = host_sock_accept(g->h, &addr, &port);
        if (h == HOST_SOCK_NONE) {
            int e = host_net_error();
            if (e == WSAEWOULDBLOCK && !g->nonblocking) {
                sock_wait(g, HOST_SOCK_READ, 0);
                continue;
            }
            wsa_fail((uint32_t)e);
            RET_STD(3, INVALID_SOCKET);
            return;
        }
        int i = 0;
        while (i < MAX_SOCKS && socks[i].used)
            i++;
        if (i == MAX_SOCKS) {
            host_sock_close(h);
            wsa_fail(WSAEMFILE);
            RET_STD(3, INVALID_SOCKET);
            return;
        }
        GSock *c = &socks[i];
        c->used = c->stream = c->bound = true;
        c->h = h;
        c->nonblocking = g->nonblocking;
        write_sockaddr(ARG(1), ARG(2), addr, port);
        RET_STD(3, sock_id(c));
        return;
    }
}

static void ws_send(void)
{
    GSock *g = sock_of(ARG(0));
    uint32_t buf = ARG(1), len = ARG(2);
    if (!g) {
        RET_STD(4, SOCKET_ERROR);
        return;
    }
    for (;;) {
        int r = host_sock_send(g->h, MEM_PTR(buf), (int)len);
        if (r < 0 && host_net_error() == WSAEWOULDBLOCK && !g->nonblocking) {
            sock_wait(g, HOST_SOCK_WRITE, 0);
            continue;
        }
        if (r < 0)
            wsa_fail((uint32_t)host_net_error());
        RET_STD(4, r < 0 ? SOCKET_ERROR : (uint32_t)r);
        return;
    }
}

static void ws_recv(void)
{
    GSock *g = sock_of(ARG(0));
    uint32_t buf = ARG(1), len = ARG(2), flags = ARG(3);
    if (!g) {
        RET_STD(4, SOCKET_ERROR);
        return;
    }
    if (flags & ~2u)
        fatal("ws2_32: recv flags 0x%x", flags);
    for (;;) {
        int r = host_sock_recv(g->h, MEM_PTR(buf), (int)len, flags & 2);
        if (r < 0 && host_net_error() == WSAEWOULDBLOCK && !g->nonblocking) {
            sock_wait(g, HOST_SOCK_READ, 0);
            continue;
        }
        if (r < 0)
            wsa_fail((uint32_t)host_net_error());
        RET_STD(4, r < 0 ? SOCKET_ERROR : (uint32_t)r);
        return;
    }
}

/* fd_set: a count and up to 64 SOCKETs */

typedef struct {
    uint32_t sets[3];
} SelectArgs;

static int select_scan(const SelectArgs *a, bool write_back)
{
    static const int want[3] = {HOST_SOCK_READ, HOST_SOCK_WRITE, HOST_SOCK_FAILED};
    int total = 0;
    for (int k = 0; k < 3; k++) {
        uint32_t set = a->sets[k];
        if (!set)
            continue;
        uint32_t n = RD(set), kept = 0;
        for (uint32_t i = 0; i < n && i < 64; i++) {
            uint32_t s = RD(set + 4 + 4 * i);
            GSock *g = sock_of(s);
            if (!g)
                return -1;
            int st = sock_state(g);
            /* a connection that failed shows in the exception set, not as writable */
            bool hit = k == 2 ? (st & HOST_SOCK_FAILED) != 0 : (st & want[k]) != 0;
            if (hit) {
                total++;
                if (write_back)
                    WD(set + 4 + 4 * kept, s);
                kept++;
            }
        }
        if (write_back)
            WD(set, kept);
    }
    return total;
}

static bool select_ready(void *ctx) { return select_scan(ctx, false) != 0; }

static void ws_select(void)
{
    SelectArgs a = {{ARG(1), ARG(2), ARG(3)}};
    uint32_t timeout = ARG(4);
    int n = select_scan(&a, false);
    if (n < 0) {
        RET_STD(5, SOCKET_ERROR);
        return;
    }
    if (!n && (!timeout || RD(timeout) || RD(timeout + 4))) {
        uint64_t deadline = timeout ? host_time_us() + (uint64_t)RD(timeout) * 1000000 + RD(timeout + 4) : 0;
        for (;;) {
            uint64_t now = host_time_us();
            if (deadline && now >= deadline)
                break;
            uint64_t step = now + 5000;
            if (thread_wait(deadline && deadline < step ? deadline : step, select_ready, &a))
                break;
        }
    }
    RET_STD(5, (uint32_t)select_scan(&a, true));
}

static void ws_gethostname(void)
{
    uint32_t buf = ARG(0), len = ARG(1);
    char name[256];
    if (opt.lan_test)
        snprintf(name, sizeof name, "s4lan%d", opt.lan_test);
    else if (!host_net_hostname(name, sizeof name)) {
        wsa_fail((uint32_t)host_net_error());
        RET_STD(2, SOCKET_ERROR);
        return;
    }
    if (strlen(name) >= len) {
        wsa_fail(WSAEFAULT);
        RET_STD(2, SOCKET_ERROR);
        return;
    }
    gstrcpy(buf, name);
    RET_STD(2, 0);
}

static bool parse_dotted(const char *s, uint32_t *out)
{
    unsigned part[4], n = 0;
    while (n < 4) {
        char *end;
        unsigned long v = strtoul(s, &end, 0);
        if (end == s || v > 0xffffffffu)
            return false;
        part[n++] = (unsigned)v;
        if (*end != '.') {
            s = end;
            break;
        }
        s = end + 1;
    }
    if (*s)
        return false;
    uint32_t a;
    switch (n) {
    case 1: a = part[0]; break;
    case 2: if (part[0] > 255 || part[1] > 0xffffff) return false; a = part[0] << 24 | part[1]; break;
    case 3: if (part[0] > 255 || part[1] > 255 || part[2] > 0xffff) return false;
        a = part[0] << 24 | part[1] << 16 | part[2]; break;
    default:
        if (part[0] > 255 || part[1] > 255 || part[2] > 255 || part[3] > 255)
            return false;
        a = part[0] << 24 | part[1] << 16 | part[2] << 8 | part[3];
    }
    *out = bswap32(a);
    return true;
}

static void ws_inet_addr(void)
{
    uint32_t a;
    RET_STD(1, ARG(0) && parse_dotted(gstr(ARG(0)), &a) ? a : 0xffffffffu);
}

static void ws_inet_ntoa(void)
{
    uint32_t a = ARG(0);
    char s[16];
    snprintf(s, sizeof s, "%u.%u.%u.%u", a & 0xff, a >> 8 & 0xff, a >> 16 & 0xff, a >> 24);
    gstrcpy(ntoa_buf, s);
    RET_STD(1, ntoa_buf);
}

/* hostent: h_name, h_aliases, h_addrtype and h_length, h_addr_list, then the lists */
static void ws_gethostbyname(void)
{
    const char *name = ARG(0) ? gstr(ARG(0)) : "";
    char me[256] = "";
    uint32_t addrs[MAX_IFACES];
    int n = 0;
    if (opt.lan_test)
        snprintf(me, sizeof me, "s4lan%d", opt.lan_test);
    else
        host_net_hostname(me, sizeof me);
    if (!*name || !strcasecmp(name, me)) {
        refresh_ifaces();
        for (int i = 0; i < nifaces; i++)
            addrs[n++] = ifaces[i].addr;
        if (!n)
            addrs[n++] = LAN_LOOPBACK;
    } else if (!strcasecmp(name, "localhost"))
        addrs[n++] = LAN_LOOPBACK;
    else if (parse_dotted(name, &addrs[0]))
        n = 1;
    else {
        /* other names stay unresolved, so nothing asks a name server (PRIVACY.md) */
        rt_log("ws2_32: gethostbyname(%s): not looked up", name);
        wsa_fail(WSAHOST_NOT_FOUND);
        RET_STD(1, 0);
        return;
    }
    uint32_t h = hostent_buf, aliases = h + 16, list = h + 20, data = list + 4 * (MAX_IFACES + 1);
    uint32_t hname = data + 4 * MAX_IFACES;
    WD(h, hname);
    WD(h + 4, aliases);
    WW(h + 8, 2);
    WW(h + 10, 4);
    WD(h + 12, list);
    WD(aliases, 0);
    for (int i = 0; i < n; i++) {
        memcpy(MEM_PTR(data + 4 * i), &addrs[i], 4);
        WD(list + 4 * i, data + 4 * i);
    }
    WD(list + 4 * n, 0);
    char nm[256];
    snprintf(nm, sizeof nm, "%s", *name ? name : me);
    gstrcpy(hname, nm);
    RET_STD(1, h);
}

static void ws_htons(void) { RET_STD(1, bswap16((uint16_t)ARG(0))); }
static void ws_htonl(void) { RET_STD(1, bswap32(ARG(0))); }

const NativeExport ws2_32_exports[] = {
    {"ws2_32", "WSAStartup", ws_WSAStartup},
    {"ws2_32", "WSACleanup", ws_WSACleanup},
    {"ws2_32", "WSAGetLastError", ws_WSAGetLastError},
    {"ws2_32", "WSASetLastError", ws_WSASetLastError},
    {"ws2_32", "socket", ws_socket},
    {"ws2_32", "bind", ws_bind},
    {"ws2_32", "closesocket", ws_closesocket},
    {"ws2_32", "shutdown", ws_shutdown},
    {"ws2_32", "setsockopt", ws_setsockopt},
    {"ws2_32", "getsockopt", ws_getsockopt},
    {"ws2_32", "ioctlsocket", ws_ioctlsocket},
    {"ws2_32", "getsockname", ws_getsockname},
    {"ws2_32", "getpeername", ws_getpeername},
    {"ws2_32", "sendto", ws_sendto},
    {"ws2_32", "recvfrom", ws_recvfrom},
    {"ws2_32", "connect", ws_connect},
    {"ws2_32", "listen", ws_listen},
    {"ws2_32", "accept", ws_accept},
    {"ws2_32", "send", ws_send},
    {"ws2_32", "recv", ws_recv},
    {"ws2_32", "select", ws_select},
    {"ws2_32", "gethostname", ws_gethostname},
    {"ws2_32", "gethostbyname", ws_gethostbyname},
    {"ws2_32", "inet_addr", ws_inet_addr},
    {"ws2_32", "inet_ntoa", ws_inet_ntoa},
    {"ws2_32", "htons", ws_htons},
    {"ws2_32", "ntohs", ws_htons},
    {"ws2_32", "htonl", ws_htonl},
    {"ws2_32", "ntohl", ws_htonl},
    {NULL, NULL, NULL},
};
