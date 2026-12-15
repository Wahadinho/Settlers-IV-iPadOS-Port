/* The program's revision (build/version.h from git), shown by the launcher and named in
 * gen/source.txt, so a new program translates the game again. */
#include <stdio.h>

#include <SDL3/SDL.h>

#include "rt.h"
#include "version.h"

const char rt_revision[] = S4R_REVISION;
const char rt_version[] = S4R_SHOWN;
const long long rt_revision_time = S4R_REVISION_TIME;
const long long rt_build_time = S4R_BUILD_TIME;

#if defined(__x86_64__)
#define ARCH "x86_64"
#elif defined(__aarch64__)
#define ARCH "arm64"
#elif defined(__arm__)
#define ARCH "arm32"
#else
#define ARCH "x86_32"
#endif

void rt_date_text(long long seconds, char separator, bool utc, char *out, size_t n)
{
    SDL_DateTime d;
    if (!SDL_TimeToDateTime((SDL_Time)seconds * SDL_NS_PER_SECOND, &d, !utc))
        snprintf(out, n, "?");
    else if (separator)
        snprintf(out, n, "%02d%c%02d%c%04d %02d:%02d", d.day, separator, d.month, separator, d.year, d.hour,
                 d.minute);
    else
        snprintf(out, n, "%04d-%02d-%02d %02d:%02d", d.year, d.month, d.day, d.hour, d.minute);
}

const char *rt_build_line(char separator)
{
    static char line[128];
    char date[40];
    rt_date_text(rt_build_time, separator, true, date, sizeof date);
    snprintf(line, sizeof line, "ReSettlered IV - %s %s - Build: %s - %s UTC", SDL_GetPlatform(), ARCH, rt_version,
             date);
    return line;
}
