/* Patch registration, checking that every replacement names a function start and won over
 * the weak alias, and every hook a place the configs prepared (a typo would never run). */
#include <string.h>

#include "mod.h"
#include "module.h"
#include "patchlist.h"

static Mod *mods;

typedef struct {
    uint32_t addr;
    GuestFn fn;
    const char *file;
    int line;
} Replace;

#define MAX_REPLACES 256
static Replace replaces[MAX_REPLACES];
static int nreplaces;

typedef struct {
    uint32_t addr;
    HookFn fn;
    const char *file;
    int line;
} Hook;

#define MAX_HOOKS 64
static Hook hooks[MAX_HOOKS];
static int nhooks;

void mod_note_hook(uint32_t addr, HookFn fn, const char *file, int line)
{
    if (nhooks == MAX_HOOKS)
        fatal("more than %d patch hooks", MAX_HOOKS);
    hooks[nhooks++] = (Hook){addr, fn, file, line};
}

/* the generated code at a hook site: hooks are few, so a scan will do */
uint32_t mod_hook(uint32_t site)
{
    for (int i = 0; i < nhooks; i++)
        if (hooks[i].addr == site) {
            uint32_t t = hooks[i].fn();
            if (t)
                return t;
        }
    return 0;
}

_Noreturn void rt_bad_hook(uint32_t site, uint32_t target)
{
    fatal("the patch hook at 0x%08x sent the game to 0x%08x, which its config does not list", site, target);
}

void mod_register(Mod *m)
{
    m->next = mods;
    mods = m;
}

void mod_note_replace(uint32_t addr, GuestFn fn, const char *file, int line)
{
    if (nreplaces == MAX_REPLACES)
        fatal("more than %d replaced game functions", MAX_REPLACES);
    replaces[nreplaces++] = (Replace){addr, fn, file, line};
}

bool mod_replaced(uint32_t addr)
{
    for (int i = 0; i < nreplaces; i++)
        if (replaces[i].addr == addr)
            return true;
    return false;
}

void mods_init(void)
{
    for (int i = 0; i < nreplaces; i++) {
        const Replace *r = &replaces[i];
        GuestFn f = find_function(r->addr);
        if (!f)
            fatal("%s:%d replaces 0x%08x, which is no function start", r->file, r->line, r->addr);
        if (f != r->fn)
            fatal("%s:%d replaces 0x%08x, but the game still calls the original (not linked in?)", r->file, r->line,
                  r->addr);
    }
    for (int i = 0; i < nhooks; i++) {
        size_t k = 0;
        while (k < gen_nhooks && gen_hooks[k] != hooks[i].addr)
            k++;
        if (k == gen_nhooks)
            fatal("%s:%d hooks 0x%08x, which no config lists under \"hooks\"", hooks[i].file, hooks[i].line,
                  hooks[i].addr);
    }
    /* the switches first, then the patches without one, with their settings */
    for (int i = 0; i < P_COUNT; i++)
        rt_log("patch %s: %s", patch_defs[i].key, patch_on((PatchId)i) ? "on" : "off");
    for (Mod *m = mods; m; m = m->next) {
        bool switched = false;
        for (int i = 0; i < P_COUNT; i++)
            switched = switched || !strcmp(m->name, patch_defs[i].key);
        int language = settings_get(SET_GAME_LANGUAGE, -1);
        if (!strcmp(m->name, SET_UI_SCALE))
            rt_log("patch %s: %d %%", m->name, settings_get(SET_UI_SCALE, DEFAULT_UI_SCALE));
        else if (!strcmp(m->name, SET_GAME_LANGUAGE) && language >= 0)
            rt_log("patch %s: Txt/S4_Texts.dat%d", m->name, language);
        else if (!strcmp(m->name, SET_GAME_LANGUAGE))
            rt_log("patch %s: the copy's own", m->name);
        else if (!strcmp(m->name, "sync_log"))
            rt_log("patch %s: %s", m->name, opt.sync_log ? opt.sync_log : "off");
        else if (!switched)
            rt_log("patch %s: always on", m->name);
        if (m->init)
            m->init();
    }
}
