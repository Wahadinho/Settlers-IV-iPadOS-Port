/* What the runtime needs from the operating system: host_posix.c for Linux and
 * macOS, host_win32.c for Windows. */
#ifndef S4R_HOST_H
#define S4R_HOST_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* Reserve 4 GiB + 64 KiB of address space at MEMBASE, inaccessible. */
bool host_reserve(void *base, uint64_t size);
/* Reserve inaccessible address space at an address chosen by the host. */
void *host_reserve_any(uint64_t size);
/* Make [p, p+size) readable and writable. */
bool host_commit(void *p, uint64_t size);
/* Run fn on a new thread with the given stack size. */
bool host_thread(void *(*fn)(void *), uint64_t stack_size);
/* Report faults inside the guest range with the guest address, and the code at pc. */
void host_fault_handler(void (*report)(uint64_t host_addr, uint64_t pc, int sig));
/* the module (and on Linux and macOS the symbol) code at pc belongs to, or "" */
void host_code_name(uint64_t pc, char *out, size_t n);
/* the host's own call stack to stderr, for a fatal stop */
void host_backtrace(void);
uint64_t host_time_us(void);
/* the system and its version, for the log: "Linux 6.12.4", "Windows 10.0 build 26100" */
void host_os_name(char *out, size_t n);
void host_sleep_us(uint64_t us);
/* Sleep until an absolute host_time_us() deadline. */
void host_sleep_until_us(uint64_t deadline);
/* One copy of the program per data folder: an exclusive lock on path, held until the
 * process exits. Retries for a few seconds, for a restart that starts before the old
 * process is gone. False while another copy holds it. */
bool host_lock_instance(const char *path);

/* Coroutines on the calling host thread, one per guest thread, each on its own stack;
 * host_coro_new's fn starts at the first switch and must never return. */
typedef struct HostCoro HostCoro;
HostCoro *host_coro_main(void);
HostCoro *host_coro_new(void (*fn)(void *), void *arg, uint64_t stack_size);
void host_coro_switch(HostCoro *to);
/* Free a finished coroutine and its stack; never the main one. */
void host_coro_free(HostCoro *c);

/* IPv4 sockets for the guest's Winsock (win32/ws2_32.c). Addresses and ports are in
 * network byte order, sockets never block, and errors are Winsock's codes. */
typedef intptr_t HostSock;
#define HOST_SOCK_NONE ((HostSock)-1)
typedef struct {
    uint32_t addr, mask;
} HostIface;
/* false without a network stack (Windows 95 without Winsock 2) */
bool host_net_init(void);
int host_net_error(void);
/* the interfaces that are up, loopback left out */
int host_net_ifaces(HostIface *out, int max);
bool host_net_hostname(char *out, size_t n);
/* Windows hands a socket bound to one address that address's broadcasts too; Linux and
 * macOS hand them only to a socket bound to the wildcard address */
extern const bool host_bound_gets_broadcasts;
HostSock host_sock_open(bool stream);
void host_sock_close(HostSock s);
/* reuse: SO_REUSEADDR, and on macOS SO_REUSEPORT too */
bool host_sock_bind(HostSock s, uint32_t addr, uint16_t port, bool reuse);
bool host_sock_broadcast(HostSock s, bool on);
/* SO_RCVBUF, SO_SNDBUF, SO_KEEPALIVE, TCP_NODELAY as Winsock numbers them */
bool host_sock_option(HostSock s, int level, int name, int value);
bool host_sock_name(HostSock s, bool peer, uint32_t *addr, uint16_t *port);
int host_sock_sendto(HostSock s, const void *buf, int len, uint32_t addr, uint16_t port);
/* a datagram larger than len is cut to len */
int host_sock_recvfrom(HostSock s, void *buf, int len, uint32_t *addr, uint16_t *port);
/* false with WSAEWOULDBLOCK while the connection is being made */
bool host_sock_connect(HostSock s, uint32_t addr, uint16_t port);
bool host_sock_listen(HostSock s, int backlog);
HostSock host_sock_accept(HostSock s, uint32_t *addr, uint16_t *port);
int host_sock_send(HostSock s, const void *buf, int len);
int host_sock_recv(HostSock s, void *buf, int len, bool peek);
bool host_sock_shutdown(HostSock s, int how);
#define HOST_SOCK_READ 1
#define HOST_SOCK_WRITE 2
#define HOST_SOCK_FAILED 4
/* which of the HOST_SOCK_ states hold now */
int host_sock_poll(HostSock s);
/* bytes waiting to be read; SO_ERROR as a Winsock code */
int host_sock_pending(HostSock s);
int host_sock_error(HostSock s);

#ifdef _WIN32
/* Runs a console program to its end without a console window, dir_first (or NULL) ahead of
 * PATH; standard output and error together in *out (free()), false with the error in *code. */
bool host_run_hidden(const char *const *args, const char *dir_first, char **out, size_t *n, int *code);
#endif

#endif
