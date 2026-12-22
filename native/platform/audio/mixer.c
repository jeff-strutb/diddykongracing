/* mixer.c: the mixer's thread, between the game's synthesizer and the output.
 *
 * The game makes its sound when it is asked to (SoundMix, src/audio/synthdriver.c), at a
 * rate of its own (SOUND_RATE), and moves its music on by that count of samples. This
 * thread asks, every few milliseconds, for as much as the clock says has passed, and
 * hands it to the output (out.c). The clock stands still while the window is in the
 * background, and the music with it. */
#include <stdint.h>
#include "host.h"
#include "plat.h"
#include "game.h"
#include "audio.h"

#define TICK_US   5000              /* how often it wakes */
#define MIX_CHUNK 256               /* frames asked for at a time: the game waits no longer than
                                       these take when it wants the sound's state itself */
#define MIX_MAX   8192              /* the most made at one waking: a stall is not caught up */

static uint64_t s_from;             /* the clock when the sound set out */

static void mixer_main(void *arg)
{
    static float lr[2 * MIX_CHUNK];
    uint64_t last = s_from, owed = 0;       /* owed: ticks * SOUND_RATE not yet made a whole frame */
    (void)arg;
    for (;;) {
        uint64_t now, frames;
        dkr_audio_wait();
        now = dkr_count();
        if (now <= last)
            continue;
        owed += (now - last) * SOUND_RATE;
        last = now;
        frames = owed / DKR_TICKS_HZ;
        owed %= DKR_TICKS_HZ;
        if (frames > MIX_MAX)
            frames = MIX_MAX;
        while (frames > 0) {
            int n = frames < MIX_CHUNK ? (int)frames : MIX_CHUNK;
            SoundMix(lr, n);
            dkr_audio_buffer(lr, n, SOUND_RATE);
            frames -= (uint64_t)n;
        }
    }
}

/* The game's sound is set up (musicInit): the thread sets out, once. It counts from now, not
 * from when the system lets it go, which in a run without a window may be a retrace later */
void MachineSoundStart(void)
{
    static int started;
    if (started)
        return;
    started = 1;
    s_from = dkr_count();
    dkr_audio_tick(TICK_US);
    dkr_audio_start(mixer_main);
}
