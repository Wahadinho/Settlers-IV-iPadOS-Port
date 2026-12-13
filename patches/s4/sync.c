/* --sync-log FILE: after every tick of the simulation, the tick, the random generator, the
 * update check's CRC and what the game's own sync trace rings gained during the tick, so
 * two players' logs (tools/synccmp.py) show the first tick and step where they part. */
#include <stdio.h>
#include <string.h>

#include "addr.h"
#include "mod.h"

static FILE *out;
static uint32_t ring_seen[2];

/* only number conversions: a game format with %s or %n is written as raw values */
static int format_ok(const char *f)
{
    for (; *f; f++) {
        if (*f != '%')
            continue;
        f++;
        while (*f == '-' || *f == '0' || *f == '#' || *f == ' ' || *f == '+' || (*f >= '1' && *f <= '9'))
            f++;
        if (!*f || !strchr("diuxXc%", *f))
            return 0;
    }
    return 1;
}

static void drain(int which, uint32_t ring_ptr)
{
    uint32_t ring = RD(ring_ptr);
    int32_t now = (int32_t)RD(ring);
    if (now < 0)
        return;
    char line[512];
    for (uint32_t i = ring_seen[which]; i != (uint32_t)now; i = (i + 1) % SYNC_RING_SIZE) {
        uint32_t e = ring + 8 + i * SYNC_RING_ENTRY;
        uint32_t a[5];
        for (int k = 0; k < 5; k++)
            a[k] = RD(e + 4 + 4 * k);
        const char *fmt = RD(e) ? gstr(RD(e)) : "";
        int n;
        if (format_ok(fmt)) {
            n = snprintf(line, sizeof line - 1, fmt, a[0], a[1], a[2], a[3], a[4]);
            if (n < 0 || n > (int)sizeof line - 2)
                n = (int)sizeof line - 2;
        } else
            n = snprintf(line, sizeof line, "%08x %08x %08x %08x %08x %08x", RD(e), a[0], a[1], a[2], a[3], a[4]);
        /* the trace's lines start with "==> " and some end in a newline */
        while (n > 0 && (line[n - 1] == '\n' || line[n - 1] == '\r'))
            n--;
        fwrite(which ? "  b " : "  a ", 1, 4, out);
        fwrite(line, 1, (size_t)n, out);
        fwrite("\n", 1, 1, out);
    }
    ring_seen[which] = (uint32_t)now;
}

MOD_REPLACE(FN_GAME_RUN)
{
    if (!opt.sync_log) {
        MOD_ORIGINAL(FN_GAME_RUN);
        return;
    }
    if (!out) {
        out = fopen(opt.sync_log, "wb");
        if (!out)
            fatal("--sync-log: cannot write %s", opt.sync_log);
        for (int w = 0; w < 2; w++) {
            int32_t i = (int32_t)RD(RD(w ? SYNC_RING_B_PTR : SYNC_RING_A_PTR));
            ring_seen[w] = i < 0 ? 0 : (uint32_t)i;
        }
    }
    uint32_t state = RD(GAME_STATE_PTR);
    uint32_t tick = RD(state + GAME_TICK);
    MOD_ORIGINAL(FN_GAME_RUN);
    char line[160];
    int n = snprintf(line, sizeof line, "tick %u seed %08x count %u crc %08x\n", tick, RD(state + GAME_SEED),
                     RD(state + GAME_SEED_COUNT), RD(UPDATE_CRC));
    fwrite(line, 1, (size_t)n, out);
    drain(0, SYNC_RING_A_PTR);
    drain(1, SYNC_RING_B_PTR);
    fflush(out);
}

MOD("sync_log", 0);
