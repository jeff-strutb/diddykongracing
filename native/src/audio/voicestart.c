/* voicestart.c: the sound output's pan rule and the synthesizer call that starts a voice with all its
 * parameters at once.
 */
#include "game.h"
#include "alibrary.h"

#define OUTPUT_STEREO 0
#define OUTPUT_MONO 1
#define OUTPUT_HEADPHONES 2

extern s16 gSoundOutput;

/* @implements 0x80065BD0 us bootSetSoundOutput
   WHAT IT DOES: says what the sound goes to
   HOW: stores it: 0 stereo, 1 mono, 2 headphones
   WAITS: no
   entry: the output; exit: gSoundOutput */
void bootSetSoundOutput(s32 output) {
    gSoundOutput = output;
}

/* @implements 0x80065BEC us bootPan
   WHAT IT DOES: a pan as the sound output wants it
   HOW: headphones get half the width, mono always the centre
   WAITS: no
   entry: pan 0 to 127; exit: the pan to use */
s32 bootPan(s32 pan) {
    switch (gSoundOutput) {
        case OUTPUT_STEREO:
            return pan;
        case OUTPUT_HEADPHONES:
            pan -= AL_PAN_CENTER;
            pan >>= 1;
            return pan + AL_PAN_CENTER;
        case OUTPUT_MONO:
        default:
            return AL_PAN_CENTER;
    }
}

/* @implements 0x80065C38 us bootStartVoice
   WHAT IT DOES: starts a synthesizer voice with all its parameters
   HOW: with no time to reach its volume it has it at once
   WAITS: no
   entry: voice, wave, pitch, volume, pan, effect mix, microseconds to reach the volume; exit: the
   voice plays */
void bootStartVoice(ALVoice *voice, const ALWaveTable *wave, f32 pitch, s16 volume, u8 pan, u8 fxMix,
                    s32 microseconds) {
    MachineSoundLock();
    voice->volume = volume;
    voice->pan = MIN(bootPan(pan), AL_VOL_FULL);
    voice->done = 0;
    voice->length = synthTimeToSamples(microseconds);
    if (voice->length != 0) {
        voice->level[0] = 1;
        voice->level[1] = 1;
    } else {
        voice->level[0] = (volume * gSynthTables->power[voice->pan]) >> 15;
        voice->level[1] = (volume * gSynthTables->power[AL_VOL_FULL - voice->pan]) >> 15;
    }
    synthSetMix(voice, fxMix);
    alSynSetPitch(voice, pitch);
    alSynStartVoice(voice, wave);
    MachineSoundUnlock();
}
