/* out.c: the mixer's output to the host.
 *
 * The mixer (mixer.c) hands over what it has made, stereo floats at the game's
 * own rate.  It goes into a ring the host's audio callback drains, resampled to
 * the device's rate.  The game never waits on this ring, so audio cannot
 * change what the game does.
 *
 * The resampling is band-limited, as the N64's own output was (its DAC and
 * the analog filter after it): each output sample is the ring's signal
 * between two of its samples, read through a 32-tap windowed sinc cut at
 * 0.45 of the game's rate.  Taking the nearest sample instead (the game's
 * 22 kHz onto 44 or 48 kHz) repeats samples two or three times unevenly, which
 * folds distortion back into the audible band, heard as a scratchy sound.
 *
 * The same sinc can cut lower (dkr_audio_lowpass, DKR_AUDIO_LOWPASS=Hz), as a
 * television's loudspeaker did: cut at 7 kHz it is flat to 6 kHz, -25 dB at
 * 8 kHz and -77 dB at 9 kHz. */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "host.h"
#include "plat.h"
#include "audio.h"

#define RING (1 << 16)              /* stereo frames */
#define LEAD_MS 60                  /* the host's cushion against the wall clock's jitter */
static float s_ring[RING][2];
static volatile uint32_t s_w, s_r;
static double s_pos, s_step = 1.0;
static int s_open, s_devrate = 48000;   /* what the device is opened at */
static host_mutex *s_m;

#define TAPS 32                     /* the sinc's taps: samples r - 15 .. r + 16 about position r + frac */
#define PHASES 256                  /* the fractions it is tabulated at; between two it is read on the line */
static float s_sinc[PHASES + 1][TAPS];
static volatile int s_lowpass;      /* the cut asked for, Hz (0: 0.45 of the game's rate) */
static int s_sinc_hz = -1, s_sinc_rate;   /* what the table was made for */

void dkr_audio_lowpass(int hz) { s_lowpass = hz > 0 ? hz : 0; }

/* the table for the game's rate and the cut asked for (made again when either changes) */
static void sinc_init(int rate)
{
    const double pi = 3.14159265358979323846;
    double cut = 0.45;
    int p, j;
    if (s_lowpass == s_sinc_hz && rate == s_sinc_rate)
        return;
    s_sinc_hz = s_lowpass;
    s_sinc_rate = rate;
    if (s_lowpass > 0 && rate > 0 && (double)s_lowpass / rate < cut)
        cut = (double)s_lowpass / rate;
    for (p = 0; p <= PHASES; p++) {
        double sum = 0, h[TAPS];
        for (j = 0; j < TAPS; j++) {
            double d = (j - (TAPS / 2 - 1)) - (double)p / PHASES, x = 2 * cut * d;
            double w = 0.42 + 0.5 * cos(pi * d / (TAPS / 2)) + 0.08 * cos(2 * pi * d / (TAPS / 2));   /* Blackman */
            h[j] = 2 * cut * (x == 0 ? 1 : sin(pi * x) / (pi * x)) * w;
            sum += h[j];
        }
        for (j = 0; j < TAPS; j++)
            s_sinc[p][j] = (float)(h[j] / sum);                  /* unity gain at every phase */
    }
}

/* the device's clock is not the game's: over a long session the buffered
 * audio would creep.  Its average over a few seconds is held at what it
 * settled to once the game started, by playing up to 0.2% faster or slower
 * (inaudible), so the latency stays the N64's own plus LEAD_MS. */
static double s_avg = -1, s_target = -1, s_trim = 1.0;
static uint64_t s_played;

static void trim(void)
{
    double have = (double)(s_w - s_r), err;
    s_avg = s_avg < 0 ? have : s_avg + (have - s_avg) * 0.002;
    if (s_target < 0) {
        if (s_played > (uint64_t)s_devrate * 5)       /* settled: the game has been queueing for 5 s */
            s_target = s_avg;
        return;
    }
    err = (s_avg - s_target) / (s_target > 1 ? s_target : 1);
    s_trim = 1.0 + (err > 1 ? 1 : err < -1 ? -1 : err) * 0.002;
}

static void cb(float *lr, int frames, void *user)
{
    int i;
    (void)user;
    host_mutex_lock(s_m);
    if (s_w != 0) {                         /* nothing to go by before the game's first sound */
        s_played += (uint64_t)frames;
        sinc_init((int)(s_step * s_devrate + 0.5));
        trim();
    }
    for (i = 0; i < frames; i++) {
        uint32_t have = s_w - s_r;
        if (have < TAPS / 2 + 1) {          /* the sinc reaches 16 samples ahead */
            lr[2 * i] = lr[2 * i + 1] = 0.0f;
            continue;
        }
        {
            float at = (float)(s_pos * PHASES);
            int ph = at < PHASES - 1 ? (int)at : PHASES - 1;
            const float *h = s_sinc[ph], *next = s_sinc[ph + 1];
            uint32_t k = s_r - (TAPS / 2 - 1);
            float l = 0, r = 0;
            int j;
            for (j = 0; j < TAPS; j++, k++) {
                float tap = h[j] + (next[j] - h[j]) * (at - ph);
                l += tap * s_ring[k & (RING - 1)][0];
                r += tap * s_ring[k & (RING - 1)][1];
            }
            lr[2 * i] = l;
            lr[2 * i + 1] = r;
        }
        s_pos += s_step * s_trim;
        while (s_pos >= 1.0 && s_w != s_r) {
            s_pos -= 1.0;
            s_r++;
        }
    }
    host_mutex_unlock(s_m);
}

/* how much the host has yet to play, in milliseconds (DKR_STATS) */
int dkr_audio_buffered_ms(void)
{
    return s_open ? (int)((uint64_t)(s_w - s_r) * 1000 / (uint32_t)(s_devrate * (s_step > 0 ? s_step : 1))) : -1;
}

/* DKR_WAV=FILE: all the mixer makes, as a WAV of 16-bit stereo at its rate, for tools. It goes
 * by the run's own time: a headless run makes the same file each time */
static FILE *s_wav;
static uint32_t s_wav_bytes;

static void put(unsigned char *p, uint32_t v, int bytes)
{
    for (; bytes > 0; bytes--, v >>= 8)
        *p++ = (unsigned char)v;
}

static void wav_head(void)
{
    unsigned char h[44] = "RIFF....WAVEfmt ....................data....";
    put(h + 4, 36 + s_wav_bytes, 4);
    put(h + 16, 16, 4);
    put(h + 20, 1, 2);                  /* whole numbers, */
    put(h + 22, 2, 2);                  /* of two channels */
    put(h + 24, SOUND_RATE, 4);
    put(h + 28, SOUND_RATE * 4, 4);
    put(h + 32, 4, 2);
    put(h + 34, 16, 2);
    put(h + 40, s_wav_bytes, 4);
    fseek(s_wav, 0, SEEK_SET);
    fwrite(h, 1, sizeof h, s_wav);
}

static void wav_add(const float *lr, int frames)
{
    int i;
    host_mutex_lock(s_m);
    for (i = 0; s_wav && i < 2 * frames; i++) {
        float s = lr[i] * 32768.0f;
        unsigned char b[2];
        put(b, (uint32_t)(s > 32767.0f ? 32767 : s > -32768.0f ? (int)s : -32768), 2);
        s_wav_bytes += (uint32_t)fwrite(b, 1, 2, s_wav);
    }
    host_mutex_unlock(s_m);
}

/* the run ends: the file is made whole */
void dkr_audio_end(void)
{
    host_mutex_lock(s_m);
    if (s_wav) {
        wav_head();
        fclose(s_wav);
        s_wav = NULL;
    }
    host_mutex_unlock(s_m);
}

void dkr_audio_init(void)
{
    s_m = host_mutex_new();
    if (getenv("DKR_AUDIO_LOWPASS"))
        dkr_audio_lowpass(atoi(getenv("DKR_AUDIO_LOWPASS")));
    sinc_init(SOUND_RATE);
    if (getenv("DKR_WAV") && (s_wav = fopen(getenv("DKR_WAV"), "wb")) != NULL)
        wav_head();
    if (dkr_config.headless || (getenv("DKR_MUTE") && atoi(getenv("DKR_MUTE"))))
        return;                         /* no sound is asked of the host; the mixer runs all the same */
    s_open = host_audio_open(s_devrate, cb, NULL) != 0;
}

void dkr_audio_buffer(const float *lr, int frames, int rate)
{
    int i;
    wav_add(lr, frames);
    if (!s_open || rate <= 0)
        return;
    host_mutex_lock(s_m);
    s_step = (double)rate / s_devrate;
    if (s_w - s_r < TAPS) {             /* starting, or the game was paused: lead with silence */
        uint32_t lead = (uint32_t)rate * LEAD_MS / 1000;
        for (i = 0; i < (int)lead; i++, s_w++)
            s_ring[s_w & (RING - 1)][0] = s_ring[s_w & (RING - 1)][1] = 0.0f;
    }
    for (i = 0; i < frames; i++) {
        uint32_t k;
        if (s_w - s_r >= RING - TAPS)    /* (the sinc reads 15 samples behind the read point) */
            break;
        k = s_w & (RING - 1);
        s_ring[k][0] = lr[2 * i];
        s_ring[k][1] = lr[2 * i + 1];
        s_w++;
    }
    host_mutex_unlock(s_m);
}
