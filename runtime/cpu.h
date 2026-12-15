/* Guest CPU state and memory for the translated code: guest addresses are offsets
 * into one 4 GiB reservation (MEM), flat, with bases only in fs and gs. */
#ifndef S4R_CPU_H
#define S4R_CPU_H

#include <stdint.h>
#include <string.h>

/* TinyCC on Windows (make tcc) and the hot module reach the program's own variables
 * only through dllimport; gcc links them directly into the program. */
#if defined(_WIN32) && (defined(__TINYC__) || defined(S4R_HOT_MODULE))
#define RT_DATA __declspec(dllimport)
#else
#define RT_DATA
#endif

#if __SIZEOF_POINTER__ == 4
/* A 32-bit host has no room for the guest's 4 GiB: where it keeps each 64 KiB of them (mem.c) */
extern uint8_t *rt_mem_pages[0x10000];
static inline uint8_t *MEM_PTR(uint32_t a) { return rt_mem_pages[a >> 16] + (a & 0xffff); }
#else

/* Where the guest's 4 GiB live in the host's address space, free on x86-64 and ARM64
 * hosts alike: 4 TiB up on Windows, which has only 8 TiB before 8.1, else 16 TiB. */
#if defined(__ANDROID__) && defined(__aarch64__)
/* Some arm64 phones have a 39-bit user address space. */
#define MEMBASE 0x1000000000ULL
#elif defined(_WIN32)
#define MEMBASE 0x40000000000ULL
#else
#define MEMBASE 0x100000000000ULL
#endif
#ifdef __TINYC__
/* TinyCC folds MEM plus a constant into one address, then addresses it with a 32-bit displacement */
static uint8_t *const rt_mem_tcc = (uint8_t *)MEMBASE;
#define MEM rt_mem_tcc
#else
#define MEM ((uint8_t *)MEMBASE)
#endif
/* The host address of a guest address */
#define MEM_PTR(a) (MEM + (uint32_t)(a))
#endif // __SIZEOF_POINTER__

typedef union {
    uint32_t d;
    uint16_t w;
    struct { uint8_t l, h; } b;
} Reg32;

enum { SEG_ES, SEG_CS, SEG_SS, SEG_DS, SEG_FS, SEG_GS };

/* x87 registers as double on every host (owner, 2026-12-07): the game runs the FPU at
 * 24-bit precision itself, and Windows and Linux then compute alike */
typedef double fpreg;

typedef struct CPU {
    Reg32 r[8];                 /* eax ecx edx ebx esp ebp esi edi */
    uint32_t cf, pf, af, zf, sf, of, df, ifl;
    /* AC and ID as written by popfd: code probes for a 486 and for cpuid
     * by toggling them and checking that the change sticks */
    uint32_t sysflags;
    uint16_t sreg[6];
    uint32_t sbase[6];
    uint32_t last_ret;          /* return address popped by the last RET */
    /* x87 */
    fpreg st[8];
    uint32_t ftop;
    uint16_t fcw, fsw, ftw;
    uint64_t mm[8];             /* MMX, not aliased with st[] (see mmx.h) */
} CPU;

extern RT_DATA CPU cpu;

#define EAX cpu.r[0].d
#define ECX cpu.r[1].d
#define EDX cpu.r[2].d
#define EBX cpu.r[3].d
#define ESP cpu.r[4].d
#define EBP cpu.r[5].d
#define ESI cpu.r[6].d
#define EDI cpu.r[7].d
#define AX cpu.r[0].w
#define CX cpu.r[1].w
#define DX cpu.r[2].w
#define BX cpu.r[3].w
#define SP cpu.r[4].w
#define BP cpu.r[5].w
#define SI cpu.r[6].w
#define DI cpu.r[7].w
#define AL cpu.r[0].b.l
#define CL cpu.r[1].b.l
#define DL cpu.r[2].b.l
#define BL cpu.r[3].b.l
#define AH cpu.r[0].b.h
#define CH cpu.r[1].b.h
#define DH cpu.r[2].b.h
#define BH cpu.r[3].b.h

typedef uint16_t u16u __attribute__((aligned(1), may_alias));
typedef uint32_t u32u __attribute__((aligned(1), may_alias));
typedef uint64_t u64u __attribute__((aligned(1), may_alias));
typedef float f32u __attribute__((aligned(1), may_alias));
typedef double f64u __attribute__((aligned(1), may_alias));

#ifdef __TINYC__
/* TinyCC never inlines, and these run for nearly every guest instruction */
#define RB(a) ((uint8_t)*MEM_PTR(a))
#define RW(a) ((uint16_t)*(u16u *)MEM_PTR(a))
#define RD(a) ((uint32_t)*(u32u *)MEM_PTR(a))
#define RQ(a) ((uint64_t)*(u64u *)MEM_PTR(a))
#define WB(a, v) ((void)(*MEM_PTR(a) = (uint8_t)(v)))
#define WW(a, v) ((void)(*(u16u *)MEM_PTR(a) = (uint16_t)(v)))
#define WD(a, v) ((void)(*(u32u *)MEM_PTR(a) = (uint32_t)(v)))
#define WQ(a, v) ((void)(*(u64u *)MEM_PTR(a) = (uint64_t)(v)))

#define PUSH32(v) do { uint32_t _push = (v); ESP -= 4; WD(ESP, _push); } while (0)
#define PUSH16(v) do { uint16_t _push = (v); ESP -= 2; WW(ESP, _push); } while (0)
#define POP32() ({ uint32_t _pop = RD(ESP); ESP += 4; _pop; })
#define POP16() ({ uint16_t _pop = RW(ESP); ESP += 2; _pop; })
#else
static inline uint8_t RB(uint32_t a) { return *MEM_PTR(a); }
static inline uint16_t RW(uint32_t a) { return *(u16u *)MEM_PTR(a); }
static inline uint32_t RD(uint32_t a) { return *(u32u *)MEM_PTR(a); }
static inline uint64_t RQ(uint32_t a) { return *(u64u *)MEM_PTR(a); }
static inline void WB(uint32_t a, uint8_t v) { *MEM_PTR(a) = v; }
static inline void WW(uint32_t a, uint16_t v) { *(u16u *)MEM_PTR(a) = v; }
static inline void WD(uint32_t a, uint32_t v) { *(u32u *)MEM_PTR(a) = v; }
static inline void WQ(uint32_t a, uint64_t v) { *(u64u *)MEM_PTR(a) = v; }

static inline void PUSH32(uint32_t v) { ESP -= 4; WD(ESP, v); }
static inline void PUSH16(uint16_t v) { ESP -= 2; WW(ESP, v); }
static inline uint32_t POP32(void) { uint32_t v = RD(ESP); ESP += 4; return v; }
static inline uint16_t POP16(void) { uint16_t v = RW(ESP); ESP += 2; return v; }
#endif

#ifdef __TINYC__
static inline uint32_t BSWAP32(uint32_t v)
{
    return v >> 24 | (v >> 8 & 0xff00) | (v << 8 & 0xff0000) | v << 24;
}
#else
#define BSWAP32(v) __builtin_bswap32(v)
#endif

#ifdef __TINYC__
/* TinyCC has no __builtin_parity */
static inline uint32_t PARITY(uint32_t v)
{
    v &= 0xFF;
    v ^= v >> 4;
    v ^= v >> 2;
    v ^= v >> 1;
    return !(v & 1);
}
#else
static inline uint32_t PARITY(uint32_t v) { return !__builtin_parity(v & 0xFF); }
#endif

/* runtime services called from generated code */
typedef void (*GuestFn)(void);

void rt_call(uint32_t target);              /* indirect call (ret addr already pushed) */
void rt_jump(uint32_t target, uint32_t site);   /* indirect tail jump */
void rt_bad_ret(uint32_t expected, uint32_t site);
void rt_bad_jump(uint32_t site, uint32_t target);
void rt_unimpl(uint32_t site, const char *text);
/* a patch hook (runtime/mod.h): 0 to go on, else where to continue */
uint32_t mod_hook(uint32_t site);
_Noreturn void rt_bad_hook(uint32_t site, uint32_t target);
void rt_fallthrough(uint32_t site);
void rt_noreturn(uint32_t site);
void rt_int(uint32_t n, uint32_t site);
void rt_div0(uint32_t site);
void rt_load_seg(int seg, uint16_t sel);
void rt_hlt(void);
void rt_cli(void);
void rt_sti(void);
uint8_t rt_in8(uint16_t port);
uint16_t rt_in16(uint16_t port);
uint32_t rt_in32(uint16_t port);
void rt_out8(uint16_t port, uint8_t v);
void rt_out16(uint16_t port, uint16_t v);
void rt_out32(uint16_t port, uint32_t v);
uint32_t rt_special(uint32_t site, const char *what, uint32_t arg);

/* Set when another guest thread wants to run; checked at loop back-edges. */
extern RT_DATA volatile int rt_yield_pending;
void rt_yield(void);
#define YIELD_CHECK() do { if (__builtin_expect(rt_yield_pending, 0)) rt_yield(); } while (0)

/* Call protocol: return addresses go on the guest stack and a shadow stack; a RET to
 * another address runs it as a continuation or makes the caller return (rt_ret_mismatch). */
/* the running guest thread's shadow stack (thread.c swaps it) */
extern RT_DATA uint32_t *rt_shadow;
extern RT_DATA uint32_t rt_shadow_top;
#define SHADOW_MAX (1u << 20)
int rt_ret_mismatch(uint32_t expected, uint32_t site);
#ifdef __TINYC__
#define SHADOW_PUSH(r) do { if (__builtin_expect(rt_shadow_top >= SHADOW_MAX, 0)) rt_bad_ret((r), 0); \
    rt_shadow[rt_shadow_top++] = (r); } while (0)
#else
static inline void SHADOW_PUSH(uint32_t r) {
    if (__builtin_expect(rt_shadow_top >= SHADOW_MAX, 0)) rt_bad_ret(r, 0);
    rt_shadow[rt_shadow_top++] = r;
}
#endif
#define CALL(fn, ret, site) do { PUSH32(ret); SHADOW_PUSH(ret); fn(); rt_shadow_top--; \
    if (__builtin_expect(cpu.last_ret != (uint32_t)(ret), 0) && rt_ret_mismatch(ret, site)) return; } while (0)
#define CALLI(target, ret, site) do { uint32_t _t = (target); PUSH32(ret); SHADOW_PUSH(ret); rt_call(_t); \
    rt_shadow_top--; \
    if (__builtin_expect(cpu.last_ret != (uint32_t)(ret), 0) && rt_ret_mismatch(ret, site)) return; } while (0)
#define RET(n) do { cpu.last_ret = RD(ESP); ESP += 4 + (n); return; } while (0)

/* flags <-> eflags */
static inline uint32_t GET_EFLAGS(void) {
    return cpu.cf | 2 | (cpu.pf << 2) | (cpu.af << 4) | (cpu.zf << 6) | (cpu.sf << 7) |
           (cpu.ifl << 9) | (cpu.df << 10) | (cpu.of << 11) | cpu.sysflags;
}
static inline void SET_EFLAGS(uint32_t f) {
    cpu.cf = f & 1; cpu.pf = (f >> 2) & 1; cpu.af = (f >> 4) & 1; cpu.zf = (f >> 6) & 1;
    cpu.sf = (f >> 7) & 1; cpu.ifl = (f >> 9) & 1; cpu.df = (f >> 10) & 1; cpu.of = (f >> 11) & 1;
    cpu.sysflags = f & 0x240000;
}

/* string instructions */
#define STR_STEP(sz) (cpu.df ? -(int32_t)(sz) : (int32_t)(sz))

#define DEF_MOVS(SFX, T, RD_, WR_, SZ) \
static inline void movs##SFX(uint32_t sb) { WR_(EDI, RD_(ESI + sb)); \
    ESI += STR_STEP(SZ); EDI += STR_STEP(SZ); } \
static inline void rep_movs##SFX(uint32_t sb) { \
    uint32_t n = ECX; if (!n) return; \
    uint32_t d = EDI, s = ESI + sb; \
    if (!cpu.df && (d >= s + n * (SZ) || d + n * (SZ) <= s)) { \
        memcpy(MEM_PTR(d), MEM_PTR(s), (size_t)n * (SZ)); ESI += n * (SZ); EDI += n * (SZ); ECX = 0; return; } \
    while (ECX) { movs##SFX(sb); ECX--; } }
DEF_MOVS(b, uint8_t, RB, WB, 1)
DEF_MOVS(w, uint16_t, RW, WW, 2)
DEF_MOVS(d, uint32_t, RD, WD, 4)

static inline void stosb(void) { WB(EDI, AL); EDI += STR_STEP(1); }
static inline void stosw(void) { WW(EDI, AX); EDI += STR_STEP(2); }
static inline void stosd(void) { WD(EDI, EAX); EDI += STR_STEP(4); }
static inline void rep_stosb(void) {
    uint32_t n = ECX; if (!n) return;
    if (!cpu.df) { memset(MEM_PTR(EDI), AL, n); EDI += n; ECX = 0; return; }
    while (ECX) { stosb(); ECX--; }
}
static inline void rep_stosw(void) { while (ECX) { stosw(); ECX--; } }
static inline void rep_stosd(void) {
    uint32_t n = ECX; if (!n) return;
    if (!cpu.df) { uint32_t d = EDI, v = EAX;
        for (uint32_t i = 0; i < n; i++) WD(d + 4 * i, v);
        EDI += 4 * n; ECX = 0; return; }
    while (ECX) { stosd(); ECX--; }
}
static inline void lodsb(uint32_t sb) { AL = RB(ESI + sb); ESI += STR_STEP(1); }
static inline void lodsw(uint32_t sb) { AX = RW(ESI + sb); ESI += STR_STEP(2); }
static inline void lodsd(uint32_t sb) { EAX = RD(ESI + sb); ESI += STR_STEP(4); }
static inline void rep_lodsb(uint32_t sb) { while (ECX) { lodsb(sb); ECX--; } }
static inline void rep_lodsw(uint32_t sb) { while (ECX) { lodsw(sb); ECX--; } }
static inline void rep_lodsd(uint32_t sb) { while (ECX) { lodsd(sb); ECX--; } }

/* compare a - b and set all flags (size in bits) */
static inline void FLAGS_SUB(uint32_t a, uint32_t b, int bits) {
    uint32_t mask = bits == 32 ? 0xFFFFFFFFu : ((1u << bits) - 1);
    uint32_t r = (a - b) & mask;
    cpu.cf = (a & mask) < (b & mask);
    cpu.zf = r == 0;
    cpu.sf = (r >> (bits - 1)) & 1;
    cpu.of = (((a ^ b) & (a ^ r)) >> (bits - 1)) & 1;
    cpu.pf = PARITY(r);
    cpu.af = ((a ^ b ^ r) >> 4) & 1;
}

#define DEF_SCAS(SFX, RD_, REG, SZ, BITS) \
static inline void scas##SFX(void) { FLAGS_SUB(REG, RD_(EDI), BITS); EDI += STR_STEP(SZ); } \
static inline void repe_scas##SFX(void) { while (ECX) { scas##SFX(); ECX--; if (!cpu.zf) break; } } \
static inline void repne_scas##SFX(void) { while (ECX) { scas##SFX(); ECX--; if (cpu.zf) break; } }
DEF_SCAS(b, RB, AL, 1, 8)
DEF_SCAS(w, RW, AX, 2, 16)
DEF_SCAS(d, RD, EAX, 4, 32)

#define DEF_CMPS(SFX, RD_, SZ, BITS) \
static inline void cmps##SFX(uint32_t sb) { FLAGS_SUB(RD_(ESI + sb), RD_(EDI), BITS); \
    ESI += STR_STEP(SZ); EDI += STR_STEP(SZ); } \
static inline void repe_cmps##SFX(uint32_t sb) { while (ECX) { cmps##SFX(sb); ECX--; if (!cpu.zf) break; } } \
static inline void repne_cmps##SFX(uint32_t sb) { while (ECX) { cmps##SFX(sb); ECX--; if (cpu.zf) break; } }
DEF_CMPS(b, RB, 1, 8)
DEF_CMPS(w, RW, 2, 16)
DEF_CMPS(d, RD, 4, 32)

/* rotate through carry (rare, so kept simple) */
static inline uint32_t RCL(uint32_t v, uint32_t cnt, int bits) {
    cnt &= 31;
    if (bits == 8) cnt %= 9; else if (bits == 16) cnt %= 17;
    uint32_t mask = bits == 32 ? 0xFFFFFFFFu : ((1u << bits) - 1);
    for (uint32_t i = 0; i < cnt; i++) {
        uint32_t c = (v >> (bits - 1)) & 1;
        v = ((v << 1) | cpu.cf) & mask;
        cpu.cf = c;
    }
    if (cnt) cpu.of = ((v >> (bits - 1)) & 1) ^ cpu.cf;
    return v;
}
static inline uint32_t RCR(uint32_t v, uint32_t cnt, int bits) {
    cnt &= 31;
    if (bits == 8) cnt %= 9; else if (bits == 16) cnt %= 17;
    uint32_t mask = bits == 32 ? 0xFFFFFFFFu : ((1u << bits) - 1);
    if (cnt) cpu.of = ((v >> (bits - 1)) & 1) ^ cpu.cf;
    for (uint32_t i = 0; i < cnt; i++) {
        uint32_t c = v & 1;
        v = ((v >> 1) | (cpu.cf << (bits - 1))) & mask;
        cpu.cf = c;
    }
    return v;
}

#include "fpu.h"
#include "mmx.h"

#endif
