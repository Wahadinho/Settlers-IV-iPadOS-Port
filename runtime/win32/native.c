/* Every import the translated modules lack gets a magic address NATIVE_LO + 4 * slot,
 * so loading never fails; calling one without an implementation stops with its name. */
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "rt.h"

typedef struct {
    char *dll, *name;           /* dll without extension, lower case */
    NativeFn fn;
} Slot;

static Slot slots[NATIVE_MAX];
static uint32_t nslots;

static const NativeExport *const tables[] = {kernel32_exports, winmm_exports, version_exports, advapi32_exports,
                                             seh_exports, user32_exports, window_exports, ddraw_exports, d3d_exports, gdi32_exports, dsound_exports, oleaut32_exports,
                                             dbghelp_exports, shell32_exports, ws2_32_exports};

static char *dll_key(const char *dll)
{
    char *k = strdup(dll);
    char *dot = strrchr(k, '.');
    if (dot)
        *dot = 0;
    for (char *p = k; *p; p++)
        *p = (char)tolower((unsigned char)*p);
    return k;
}

static NativeFn lookup(const char *dll, const char *name)
{
    if (!strcmp(dll, "wsock32"))
        dll = "ws2_32";         /* Winsock 1.1's functions are the same */
    for (size_t t = 0; t < sizeof tables / sizeof *tables; t++)
        for (const NativeExport *e = tables[t]; e->name; e++)
            if (!strcmp(e->dll, dll) && !strcmp(e->name, name))
                return e->fn;
    return NULL;
}

/* Imports by ordinal get the name Windows exports there, so they are implemented and
 * reported by name; only the ordinals the game's modules use. */
static const struct {
    const char *dll;
    uint16_t ordinal;
    const char *name;
} ordinal_names[] = {
    {"oleaut32", 2, "SysAllocString"},   {"oleaut32", 6, "SysFreeString"},
    {"oleaut32", 7, "SysStringLen"},     {"oleaut32", 8, "VariantInit"},
    {"oleaut32", 9, "VariantClear"},     {"oleaut32", 12, "VariantChangeType"},
    {"oleaut32", 200, "GetErrorInfo"},   {"oleaut32", 201, "SetErrorInfo"},
    {"oleaut32", 202, "CreateErrorInfo"}, {"dsound", 1, "DirectSoundCreate"},
    {"dsound", 2, "DirectSoundEnumerateA"}, {"dsound", 3, "DirectSoundEnumerateW"},
    {"ws2_32", 1, "accept"},             {"ws2_32", 2, "bind"},
    {"ws2_32", 3, "closesocket"},        {"ws2_32", 4, "connect"},
    {"ws2_32", 5, "getpeername"},        {"ws2_32", 6, "getsockname"},
    {"ws2_32", 7, "getsockopt"},         {"ws2_32", 8, "htonl"},
    {"ws2_32", 9, "htons"},              {"ws2_32", 10, "ioctlsocket"},
    {"ws2_32", 11, "inet_addr"},         {"ws2_32", 12, "inet_ntoa"},
    {"ws2_32", 13, "listen"},            {"ws2_32", 14, "ntohl"},
    {"ws2_32", 15, "ntohs"},             {"ws2_32", 16, "recv"},
    {"ws2_32", 17, "recvfrom"},          {"ws2_32", 18, "select"},
    {"ws2_32", 19, "send"},              {"ws2_32", 20, "sendto"},
    {"ws2_32", 21, "setsockopt"},        {"ws2_32", 22, "shutdown"},
    {"ws2_32", 23, "socket"},            {"ws2_32", 52, "gethostbyname"},
    {"ws2_32", 57, "gethostname"},       {"ws2_32", 111, "WSAGetLastError"},
    {"ws2_32", 112, "WSASetLastError"},  {"ws2_32", 115, "WSAStartup"},
    {"ws2_32", 116, "WSACleanup"},
};

uint32_t native_address(const char *dll, const char *name, uint16_t ordinal)
{
    char *key = dll_key(dll), ordname[16];
    for (size_t i = 0; !name && i < sizeof ordinal_names / sizeof *ordinal_names; i++)
        if (!strcmp(ordinal_names[i].dll, key) && ordinal_names[i].ordinal == ordinal)
            name = ordinal_names[i].name;
    if (!name) {
        snprintf(ordname, sizeof ordname, "#%u", ordinal);
        name = ordname;
    }
    for (uint32_t i = 0; i < nslots; i++)
        if (!strcmp(slots[i].dll, key) && !strcmp(slots[i].name, name)) {
            free(key);
            return NATIVE_LO + i * NATIVE_SLOT;
        }
    if (nslots == NATIVE_MAX)
        fatal("more than %u native imports", NATIVE_MAX);
    Slot *s = &slots[nslots];
    s->dll = key;
    s->name = strdup(name);
    s->fn = lookup(key, name);
    return NATIVE_LO + nslots++ * NATIVE_SLOT;
}

bool is_native(uint32_t addr)
{
    return addr >= NATIVE_LO && (addr - NATIVE_LO) / NATIVE_SLOT < nslots;
}

const char *native_name(uint32_t addr)
{
    static char buf[256];
    if (!is_native(addr))
        return "?";
    const Slot *s = &slots[(addr - NATIVE_LO) / NATIVE_SLOT];
    snprintf(buf, sizeof buf, "%s!%s", s->dll, s->name);
    return buf;
}

void native_call(uint32_t addr)
{
    if (!is_native(addr) || (addr - NATIVE_LO) % NATIVE_SLOT)
        fatal("call to 0x%08x in the native range, which no import uses (return address 0x%08x)", addr, RD(ESP));
    const Slot *s = &slots[(addr - NATIVE_LO) / NATIVE_SLOT];
    if (!s->fn)
        fatal("missing import %s!%s, called from 0x%08x (%s)", s->dll, s->name, RD(ESP) , module_name_at(RD(ESP)));
    TRACE("%s!%s from 0x%08x", s->dll, s->name, RD(ESP));
    s->fn();
}
