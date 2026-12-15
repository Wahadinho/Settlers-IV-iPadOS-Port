/* Loads the player's copies of the translated modules into guest memory,
 * at the bases the recompiler chose, and connects their imports. */
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../recomp/recomp.h"
#include "pe.h"
#include "rt.h"
#include "sha256.h"

LoadedModule loaded[32];
size_t nloaded;

/* game_dir/rel with each part of rel matched case-insensitively, as the
 * game's files come from a case-insensitive file system; NULL if missing */
static char *find_path(const char *dir, const char *rel)
{
    char *cur = strdup(dir);
    char *parts = strdup(rel), *save = NULL;
    for (char *part = strtok_r(parts, "/\\", &save); part; part = strtok_r(NULL, "/\\", &save)) {
        DIR *d = opendir(cur);
        char *found = NULL;
        if (d) {
            for (struct dirent *e; (e = readdir(d));)
                if (!strcasecmp(e->d_name, part)) {
                    size_t n = strlen(cur) + strlen(e->d_name) + 2;
                    found = malloc(n);
                    snprintf(found, n, "%s/%s", cur, e->d_name);
                    break;
                }
            closedir(d);
        }
        free(cur);
        cur = found;
        if (!cur)
            break;
    }
    free(parts);
    return cur;
}

static const char *base_name(const char *p)
{
    for (const char *s = p; *s; s++)
        if (*s == '/' || *s == '\\')
            p = s + 1;
    return p;
}

/* "msvcrt.dll", "MSVCRT", "Exe/MSVCRT.DLL" and "C:\...\Exe\msvcrt.dll"
 * all name the same module */
static bool same_module(const char *a, const char *b)
{
    a = base_name(a);
    b = base_name(b);
    size_t la = strcspn(a, "."), lb = strcspn(b, ".");
    return la == lb && !strncasecmp(a, b, la);
}

uint32_t module_by_name(const char *name)
{
    for (size_t i = 0; i < nloaded; i++)
        if (same_module(loaded[i].info->name, name))
            return loaded[i].info->base;
    return 0;
}

static const LoadedModule *module_at(uint32_t addr)
{
    for (size_t i = 0; i < nloaded; i++)
        if (addr - loaded[i].info->base < loaded[i].info->size)
            return &loaded[i];
    return NULL;
}

const char *module_name_at(uint32_t addr)
{
    static char buf[2][300];
    static int which;
    char *b = buf[which ^= 1];
    const LoadedModule *m = module_at(addr);
    if (m)
        snprintf(b, sizeof buf[0], "%s+0x%x", m->info->name, addr - m->info->base);
    else if (is_native(addr))
        snprintf(b, sizeof buf[0], "native %s", native_name(addr));
    else
        snprintf(b, sizeof buf[0], "no module");
    return b;
}

uint32_t module_export(uint32_t hmodule, const char *name, uint16_t ordinal)
{
    for (size_t i = 0; i < nloaded; i++) {
        if (loaded[i].info->base != hmodule)
            continue;
        const PEFile *pe = loaded[i].pe;
        const PEExport *e = name ? pe_export_by_name(pe, name) : pe_export_by_ordinal(pe, ordinal);
        if (!e)
            return 0;
        if (e->forward) {
            /* "NTDLL.RtlUnwind" or "DLL.#12" */
            char dll[64];
            const char *dot = strchr(e->forward, '.');
            if (!dot || (size_t)(dot - e->forward) >= sizeof dll)
                fatal("bad export forwarder %s in %s", e->forward, loaded[i].info->name);
            memcpy(dll, e->forward, (size_t)(dot - e->forward));
            dll[dot - e->forward] = 0;
            if (dot[1] == '#')
                return resolve_import(dll, NULL, (uint16_t)atoi(dot + 2));
            return resolve_import(dll, dot + 1, 0);
        }
        return hmodule + e->rva;
    }
    return 0;
}

/* Does the resource directory entry e name what id stands for? Names are
 * UTF-16 and compared without case, as FindResource does. */
static bool resource_entry_is(uint32_t dir, uint32_t e, uint32_t id)
{
    uint32_t key = RD(e);
    if (id < 0x10000)
        return !(key & 0x80000000u) && key == id;
    if (!(key & 0x80000000u))
        return false;
    uint32_t s = dir + (key & 0x7fffffffu);
    uint16_t n = RW(s);
    const char *want = gstr(id);
    if (strlen(want) != n)
        return false;
    for (uint16_t i = 0; i < n; i++) {
        uint16_t c = RW(s + 2 + 2 * i);
        if (c > 0x7f || tolower(c) != tolower((unsigned char)want[i]))
            return false;
    }
    return true;
}

uint32_t module_resource(uint32_t hmodule, uint32_t type, uint32_t name, uint32_t *size)
{
    if (!module_at(hmodule) || module_at(hmodule)->info->base != hmodule)
        return 0;
    uint32_t nt = hmodule + RD(hmodule + 0x3c);
    uint32_t rsrc = RD(nt + 0x78 + 8 * 2);
    if (!rsrc)
        return 0;
    uint32_t dir = hmodule + rsrc, level = dir;
    /* type, name (0: the first), then the first language */
    uint32_t want[3] = {type, name, 0};
    for (int depth = 0; depth < 3; depth++) {
        uint16_t count = (uint16_t)(RW(level + 12) + RW(level + 14));
        uint32_t found = 0;
        for (uint32_t i = 0, e = level + 16; i < count; i++, e += 8)
            if (depth == 2 || !want[depth] || resource_entry_is(dir, e, want[depth])) {
                found = RD(e + 4);
                break;
            }
        if (!found)
            return 0;
        if (depth < 2) {
            if (!(found & 0x80000000u))
                return 0;
            level = dir + (found & 0x7fffffffu);
        } else {
            uint32_t data = dir + found;
            if (size)
                *size = RD(data + 4);
            return hmodule + RD(data);
        }
    }
    return 0;
}

uint32_t resolve_import(const char *dll, const char *name, uint16_t ordinal)
{
    uint32_t h = module_by_name(dll);
    if (h) {
        uint32_t a = module_export(h, name, ordinal);
        if (!a) {
            if (name)
                fatal("%s has no export %s", dll, name);
            fatal("%s has no export #%u", dll, ordinal);
        }
        return a;
    }
    return native_address(dll, name, ordinal);
}

static void map_module(const ModuleInfo *info)
{
    char *path = find_path(opt.game_dir, info->file);
    if (!path)
        fatal("%s not found in the game folder %s", info->file, opt.game_dir);
    LoadedModule *m = &loaded[nloaded];
    m->info = info;
    if (!read_file(path, &m->raw, &m->raw_size))
        fatal("cannot read %s", path);
    char hash[65];
    sha256_hex(m->raw, m->raw_size, hash);
    if (strcmp(hash, info->sha256))
        fatal("%s is not the file this build was translated from\n  sha256 %s\n  expected %s\n"
              "Translate this copy with make GAME=...",
              path, hash, info->sha256);
    PEFile *pe = calloc(1, sizeof *pe);
    char err[256];
    if (!pe_parse(pe, m->raw, m->raw_size, err, sizeof err))
        fatal("%s: %s", path, err);
    if (pe->size_of_image != info->size)
        fatal("%s: image size 0x%x, the translation expects 0x%x", path, pe->size_of_image, info->size);
    mem_commit(info->base, info->size);
    if (!pe_map(pe, MEM_PTR(info->base), info->base, err, sizeof err))
        fatal("%s: %s", path, err);
    m->pe = pe;
    nloaded++;
    TRACE("loaded %s at 0x%08x", path, info->base);
    free(path);
}

static void bind_imports(const LoadedModule *m)
{
    const PEFile *pe = m->pe;
    for (size_t i = 0; i < pe->nimp; i++) {
        const PEImport *im = &pe->imp[i];
        WD(m->info->base + im->iat_rva, resolve_import(im->dll, im->name, im->ordinal));
    }
}

/* the TEB fs points at and the PEB it links to, for the CRT start-up and SEH, in
 * committed memory */
void teb_init(uint32_t teb, uint32_t stack_lo, uint32_t stack_hi, uint32_t thread_id)
{
    WD(teb + 0x00, 0xffffffffu);                /* end of the SEH chain */
    WD(teb + 0x04, stack_hi);
    WD(teb + 0x08, stack_lo);
    WD(teb + 0x18, teb);
    WD(teb + 0x20, 1);                          /* process id */
    WD(teb + 0x24, thread_id);
    WD(teb + 0x30, PEB_ADDR);
}

static void make_teb(void)
{
    mem_commit(TEB_ADDR, 0x2000);
    teb_init(TEB_ADDR, STACK_TOP - STACK_SIZE, STACK_TOP, 1);
    WD(PEB_ADDR + 0x08, gen_modules[0].base);   /* ImageBaseAddress */
    cpu.sbase[SEG_FS] = TEB_ADDR;
    threads_init(TEB_ADDR);
}

void load_modules(void)
{
    if (gen_nmodules > sizeof loaded / sizeof *loaded)
        fatal("too many modules");
    for (size_t i = 0; i < gen_nmodules; i++)
        map_module(&gen_modules[i]);
    rt_log("game folder %s: the %zu modules are the files the code was translated from (%s sha256 %.16s...)",
           opt.game_dir, gen_nmodules, gen_modules[0].name, gen_modules[0].sha256);
    for (size_t i = 0; i < nloaded; i++)
        bind_imports(&loaded[i]);
    mem_commit(STACK_TOP - STACK_SIZE, STACK_SIZE);
    ESP = STACK_TOP - 16;
    make_teb();
    kernel32_init();
}

/* 0: DllMain not run yet, 1: run or running */
static uint8_t init_state[sizeof loaded / sizeof *loaded];

/* DllMain of module i after those of the translated modules it imports
 * from, as the Windows loader does */
static void init_module(size_t i, uint8_t *state)
{
    if (state[i])
        return;
    state[i] = 1;
    const PEFile *pe = loaded[i].pe;
    for (size_t k = 0; k < pe->nimp; k++)
        for (size_t j = 0; j < nloaded; j++)
            if (j != i && same_module(loaded[j].info->name, pe->imp[k].dll))
                init_module(j, state);
    const ModuleInfo *info = loaded[i].info;
    if (!info->is_dll || !info->entry)
        return;
    TRACE("DllMain of %s", info->name);
    PUSH32(0);                  /* lpReserved */
    PUSH32(1);                  /* DLL_PROCESS_ATTACH */
    PUSH32(info->base);
    if (!guest_call(info->entry))
        fatal("DllMain of %s left through an exception (to 0x%08x)", info->name, cpu.last_ret);
    if (!EAX)
        fatal("DllMain of %s failed", info->name);
}

void run_dll_mains(void)
{
    for (size_t i = 0; i < nloaded; i++)
        if (!loaded[i].info->on_demand)
            init_module(i, init_state);
}

/* LoadLibraryA of a translated module: all are mapped from the start, so loading runs
 * its DllMain the first time; the Miles plugins need theirs after mss32's. */
uint32_t module_load_library(const char *name)
{
    for (size_t i = 0; i < nloaded; i++)
        if (same_module(loaded[i].info->name, name)) {
            init_module(i, init_state);
            return loaded[i].info->base;
        }
    return 0;
}

/* GetModuleHandleA: a module waiting for LoadLibraryA is not there yet */
bool module_is_loaded(uint32_t base)
{
    for (size_t i = 0; i < nloaded; i++)
        if (loaded[i].info->base == base)
            return !loaded[i].info->on_demand || init_state[i];
    return false;
}

_Noreturn void run_entry(void)
{
    const ModuleInfo *exe = &gen_modules[0];
    rt_log("starting %s at 0x%08x", exe->name, exe->entry);
    if (!guest_call(exe->entry))
        fatal("the entry point of %s left through an exception (to 0x%08x)", exe->name, cpu.last_ret);
    fatal("the entry point of %s returned 0x%x", exe->name, EAX);
}
