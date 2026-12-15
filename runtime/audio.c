/* Sound output: one SDL stream (AUDIO_RATE, stereo, float) that dsound.c mixes into.
 * Headless runs use SDL's dummy driver, which consumes at the real rate; --wav keeps a copy. */
#include <SDL3/SDL.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "rt.h"

static SDL_AudioStream *stream;
static void (*mixer)(float *out, int frames);
static FILE *wav;
static uint32_t wav_bytes;

static void put32(uint8_t *p, uint32_t v)
{
    for (int i = 0; i < 4; i++)
        p[i] = (uint8_t)(v >> 8 * i);
}

/* the RIFF header, written first with sizes of 0 and again at exit */
static void wav_header(void)
{
    uint8_t h[44] = {0};
    memcpy(h, "RIFF", 4);
    put32(h + 4, 36 + wav_bytes);
    memcpy(h + 8, "WAVEfmt ", 8);
    put32(h + 16, 16);                  /* fmt chunk size */
    put32(h + 20, 1 | 2u << 16);        /* PCM, 2 channels */
    put32(h + 24, AUDIO_RATE);
    put32(h + 28, AUDIO_RATE * 4);
    put32(h + 32, 4 | 16u << 16);       /* block align, bits */
    memcpy(h + 36, "data", 4);
    put32(h + 40, wav_bytes);
    fseek(wav, 0, SEEK_SET);
    fwrite(h, 1, sizeof h, wav);
    fseek(wav, 0, SEEK_END);
}

static void wav_close(void)
{
    if (!stream || !wav)
        return;
    SDL_LockAudioStream(stream);
    wav_header();
    fclose(wav);
    wav = NULL;
    SDL_UnlockAudioStream(stream);
}

static void wav_write(const float *buf, int frames)
{
    int16_t s[2 * 1024];
    for (int i = 0; i < 2 * frames; i++) {
        float v = buf[i] < -1.0f ? -1.0f : buf[i] > 1.0f ? 1.0f : buf[i];
        s[i] = (int16_t)(v * 32767.0f);
    }
    wav_bytes += (uint32_t)fwrite(s, 4, (size_t)frames, wav) * 4;
}

static void SDLCALL feed(void *unused, SDL_AudioStream *s, int additional, int total)
{
    (void)unused;
    (void)total;
    float buf[2 * 1024];
    int frames = additional / (int)(2 * sizeof(float));
    while (frames > 0) {
        int n = frames < 1024 ? frames : 1024;
        mixer(buf, n);
        if (wav)
            wav_write(buf, n);
        SDL_PutAudioStreamData(s, buf, n * (int)(2 * sizeof(float)));
        frames -= n;
    }
}

bool audio_open(void (*mix)(float *out, int frames))
{
    if (stream)
        return true;
    if (opt.headless)
        SDL_SetHint(SDL_HINT_AUDIO_DRIVER, "dummy");
    /* small device chunks, so the play cursor the game polls moves in
     * steps of about 10 ms rather than SDL's default 20 to 40 */
    SDL_SetHint(SDL_HINT_AUDIO_DEVICE_SAMPLE_FRAMES, "512");
    if (!SDL_InitSubSystem(SDL_INIT_AUDIO)) {
        rt_log("no sound: %s", SDL_GetError());
        return false;
    }
    mixer = mix;
    SDL_AudioSpec spec = {SDL_AUDIO_F32, 2, AUDIO_RATE};
    stream = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &spec, feed, NULL);
    if (!stream) {
        rt_log("no sound: %s", SDL_GetError());
        return false;
    }
    if (opt.wav) {
        if (!(wav = fopen(opt.wav, "wb")))
            fatal("--wav: cannot write %s", opt.wav);
        wav_header();
        atexit(wav_close);
    }
    SDL_ResumeAudioStreamDevice(stream);
    const char *device = SDL_GetAudioDeviceName(SDL_GetAudioStreamDevice(stream));
    rt_log("sound: %s, %s, %d Hz", SDL_GetCurrentAudioDriver(), device ? device : "default device", AUDIO_RATE);
    return true;
}

void audio_lock(void)
{
    if (stream)
        SDL_LockAudioStream(stream);
}

void audio_unlock(void)
{
    if (stream)
        SDL_UnlockAudioStream(stream);
}
