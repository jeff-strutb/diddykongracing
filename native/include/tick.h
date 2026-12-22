/* tick.h: the game's step. It runs 60 ticks a second, each updateRate = 1 (one retrace), where
 * the console ran a frame every two retraces, updateRate = 2, or three when it was late. DKR_TICK=30
 * gives the console's step back, a tick every second retrace with updateRate = 2, for comparing.
 *
 * What the game already multiplies by updateRate is right as it stands. What it did once a frame,
 * whatever the frame's length, goes through these. Each gives exactly the game's own value at
 * updateRate = 2, and at 1 such a share that two ticks make one of the console's frames:
 *   tickStep(x, rate)    an amount added every frame
 *   tickKeep(k, rate)    a factor applied every frame (a decay: v *= 0.9f)
 *   tickShare(k, rate)   the part of the way gone every frame (a smoothing: v += (to - v) * 0.1f)
 *   tickSplit(n)         a whole number added every frame, or one that shifting or dividing cut
 *                        (angle * updateRate >> 4 is tickSplit(angle * 2 >> 4)): the two ticks'
 *                        halves add up to it
 *   tickEase(way, s)     an angle or number that goes way >> s nearer to its aim every frame, way being
 *                        what is left: the second tick finds the first one's half gone and allows for it
 *   tickCount(n)         a count of frames, as ticks (a timer that goes down by 1 each frame)
 *   gTickWhole           1 on the ticks that begin one of the console's frames: for what must not
 *                        come twice as often (a random chance, a thing made each frame, a sample
 *                        taken each frame, a toggle)
 */
#ifndef TICK_H
#define TICK_H
#include <math.h>
#include "types.h"

extern s32 gTickRate;           /* retraces to a tick: 1, or 2 with DKR_TICK=30 (system/game.c) */
extern s32 gTickWhole;

static inline f32 tickStep(f32 x, s32 rate) { return rate == 2 ? x : x * rate * 0.5f; }
static inline f32 tickKeep(f32 k, s32 rate) { return rate == 2 ? k : rate == 1 ? sqrtf(k) : powf(k, rate * 0.5f); }
static inline f32 tickShare(f32 k, s32 rate) { return rate == 2 ? k : 1.0f - tickKeep(1.0f - k, rate); }
static inline s32 tickSplit(s32 n) { return gTickRate == 2 ? n : gTickWhole ? n - n / 2 : n / 2; }
static inline s32 tickEase(s32 way, s32 s) {
    s32 n = way * 2, d = (2 << s) - 1;

    if (gTickRate == 2 || gTickWhole) {
        return tickSplit(way >> s);
    }
    return tickSplit(n >= 0 ? n / d : -((d - 1 - n) / d));
}
static inline s32 tickCount(s32 n) { return gTickRate == 2 ? n : n * 2; }
#endif
