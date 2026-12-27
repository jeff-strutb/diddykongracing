/* tuneplayer.c: plays the tunes of the DS cartridge (Tune, audio.h) into the game's sound: 16 tracks of
 * events, whose notes follow the rules of that console's own sound program. The console had 16 voices for
 * all to share and played the sample next to a place; here every note has its own voice, and the wave is
 * read between its samples. music.c starts them as it does the game's own.
 */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "game.h"
#include "alibrary.h"

#define TRACKS 16
#define CALLS 3
#define NO_TRACK -1
#define VOICES 32               /* room is made for so many at a time */

/* the player runs each time the console's clock had counted so many of its ticks */
#define CLOCK 33513982
#define CLOCK_A_RUN (2728 * 64)
#define BEATS_A_RUN 240         /* the tempo is added at each run; at so much the events go on by one */
#define EVENTS_A_BEAT 48

#define SILENCE (-723)          /* tenths of a decibel */
#define KEY 64                  /* parts of a semitone */
#define OCTAVE (12.0f * KEY)
#define FULL 32767.0f
#define TUNE_LEVEL 1.5f         /* as loud as the game's own tunes */
#define KNEE 0.6f               /* louder than this it is held back, so that it is never cut off */

/* how a wave is read between its samples: a sinc under a window */
#define REACH 8                 /* waves of it on each side */
#define STEPS 256               /* places of the table in one */
#define PASS 0.92f              /* of what the coarser of the two rates can hold */

enum { NOTE_ATTACK, NOTE_DECAY, NOTE_SUSTAIN, NOTE_RELEASE };

typedef struct TuneTrack {
    u8 on;
    u8 holds;                   /* a note's length is waited for */
    u8 waitsForNotes;           /* one that has none */
    u8 depth;
    u8 loops[CALLS];
    u8 volume;
    u8 expression;
    u8 bendRange;
    s8 bend;
    s8 pan;
    s32 program;
    s32 wait;
    s32 at;
    s32 calls[CALLS];
} TuneTrack;

typedef struct TuneVoice {
    const TuneSound *sound;
    s32 track;                  /* NO_TRACK: it is let go, or its track has ended */
    s32 length;                 /* -1: until the wave ends */
    s32 state;
    s32 loudness;               /* of the envelope, in parts of TUNE_LOUDNESS */
    s32 struck;                 /* tenths of a decibel */
    s32 trackLoudness;
    s32 bend;
    s32 key;
    s32 pan;
    f64 at;                     /* samples of its wave */
    f64 step;
    f32 gain[2];
    f32 target[2];
    u8 begun;
} TuneVoice;

static const Tune *gTune;
static TuneTrack gTracks[TRACKS];
static TuneVoice *gTuneVoices;
static s32 gTuneVoiceCount;
static s32 gTuneVoiceRoom;
static s32 gTuneBeat;
static s32 gTuneTempo;          /* beats a minute, as the tune has it */
static f32 gTuneSpeed;          /* times that */
static s64 gTuneClock;          /* of the console, times SOUND_RATE, until the player runs */
static f32 gTuneGain;           /* the music's volume */
static f32 gTuneGainNow;        /* with the tune's own */
static u8 gTuneStopping;
static f32 gTuneWindow[REACH * STEPS + 2];

/* how many tunes of that cartridge there are */
s32 tuneCount(void) {
    return packCount(PACK_TUNE);
}

/* tenths of a decibel for a volume of 0 to 127, by its square */
static s32 tuneLoudnessOf(s32 volume) {
    s32 loudness;

    if (volume <= 0) {
        return SILENCE * 8;
    }
    loudness = (s32) floorf(400.0f * log10f(volume / 127.0f) + 0.5f);
    return MAX(loudness, SILENCE + 1);
}

static s32 tuneByte(TuneTrack *track) {
    if (track->at < 0 || track->at >= gTune->size) {
        track->on = FALSE;
        return 0;
    }
    return gTune->events[track->at++];
}

/* a number of seven bits to a byte, the high ones first */
static s32 tuneNumber(TuneTrack *track) {
    s32 number;
    s32 byte;

    number = 0;
    do {
        byte = tuneByte(track);
        number = number << 7 | (byte & 0x7F);
    } while (byte & 0x80);
    return number;
}

static s32 tunePlace(TuneTrack *track) {
    s32 place;

    place = tuneByte(track);
    place |= tuneByte(track) << 8;
    return place | tuneByte(track) << 16;
}

static void tuneTrackStart(s32 number, s32 at) {
    TuneTrack *track;

    track = &gTracks[number];
    memset(track, 0, sizeof(TuneTrack));
    track->on = TRUE;
    track->holds = TRUE;
    track->volume = 127;
    track->expression = 127;
    track->bendRange = 2;
    track->at = at;
}

static void tuneNoteStart(s32 number, s32 key, s32 velocity, s32 length) {
    const TuneProgram *program;
    TuneVoice *voice;
    s32 i;

    if (gTracks[number].program >= TUNE_PROGRAMS) {
        return;
    }
    program = &gTune->programs[gTracks[number].program];
    for (i = 0; i < program->count && (key < program->sounds[i].keyMin || key > program->sounds[i].keyMax); i++) {
    }
    if (i == program->count) {
        return;
    }
    if (gTuneVoiceCount == gTuneVoiceRoom) {
        gTuneVoiceRoom += VOICES;
        gTuneVoices = realloc(gTuneVoices, gTuneVoiceRoom * sizeof(TuneVoice));
        if (gTuneVoices == NULL) {
            fprintf(stderr, "dkr: no memory for a tune's notes\n");
            abort();
        }
    }
    voice = &gTuneVoices[gTuneVoiceCount++];
    memset(voice, 0, sizeof(TuneVoice));
    voice->sound = &program->sounds[i];
    voice->track = number;
    voice->length = length > 0 ? length : -1;
    voice->loudness = SILENCE * TUNE_LOUDNESS;
    voice->struck = tuneLoudnessOf(velocity);
    voice->key = key;
}

/* one event of a track */
static void tuneEvent(s32 number) {
    TuneTrack *track;
    s32 event;
    s32 value;
    s32 place;

    track = &gTracks[number];
    event = tuneByte(track);
    if (!track->on) {
        return;
    }
    if (event < 0x80) {
        value = tuneByte(track);
        place = tuneNumber(track);
        tuneNoteStart(number, event, value, place);
        if (track->holds) {
            track->wait = place;
            track->waitsForNotes = place == 0;
        }
        return;
    }
    switch (event) {
        case 0x80:
            track->wait = tuneNumber(track);
            break;
        case 0x81:
            track->program = tuneNumber(track);
            break;
        case 0x93:
            value = tuneByte(track);
            place = tunePlace(track);
            if (value < TRACKS && value != number) {
                tuneTrackStart(value, place);
            }
            break;
        case 0x94:
            track->at = tunePlace(track);
            break;
        case 0x95:
            place = tunePlace(track);
            if (track->depth < CALLS) {
                track->calls[track->depth++] = track->at;
                track->at = place;
            }
            break;
        case 0xC0:
            track->pan = (s8) (tuneByte(track) - 64);
            break;
        case 0xC1:
            track->volume = tuneByte(track);
            break;
        case 0xC4:
            track->bend = (s8) tuneByte(track);
            break;
        case 0xC5:
            track->bendRange = tuneByte(track);
            break;
        case 0xC7:
            track->holds = tuneByte(track) & 1;
            break;
        case 0xD4:
            value = tuneByte(track);
            if (track->depth < CALLS) {
                track->loops[track->depth] = value;
                track->calls[track->depth++] = track->at;
            }
            break;
        case 0xD5:
            track->expression = tuneByte(track);
            break;
        case 0xE1:
            gTuneTempo = tuneByte(track);
            gTuneTempo |= tuneByte(track) << 8;
            break;
        case 0xFC:                      /* a loop's end; 0 turns: for ever */
            if (track->depth > 0) {
                value = track->loops[track->depth - 1];
                if (value != 0 && --value == 0) {
                    track->depth--;
                } else {
                    track->loops[track->depth - 1] = value;
                    track->at = track->calls[track->depth - 1];
                }
            }
            break;
        case 0xFD:
            if (track->depth > 0) {
                track->at = track->calls[--track->depth];
            }
            break;
        case 0xFE:                      /* which tracks there are */
            tuneByte(track);
            tuneByte(track);
            break;
        default:                        /* 0xFF, the end; the converter let no other pass */
            track->on = FALSE;
            break;
    }
}

/* every track goes on by the shortest time there is */
static void tuneTracksStep(void) {
    TuneTrack *track;
    s32 notes;
    s32 i;
    s32 j;

    for (i = 0; i < TRACKS; i++) {
        track = &gTracks[i];
        if (!track->on) {
            continue;
        }
        notes = 0;
        for (j = 0; j < gTuneVoiceCount; j++) {
            if (gTuneVoices[j].track == i) {
                notes++;
                if (gTuneVoices[j].length > 0) {
                    gTuneVoices[j].length--;
                }
            }
        }
        if (track->waitsForNotes) {
            if (notes != 0) {
                continue;
            }
            track->waitsForNotes = FALSE;
        }
        if (track->wait > 0) {
            track->wait--;
        }
        while (track->on && track->wait == 0 && !track->waitsForNotes) {
            tuneEvent(i);
        }
        if (!track->on) {
            for (j = 0; j < gTuneVoiceCount; j++) {
                if (gTuneVoices[j].track == i) {
                    gTuneVoices[j].track = NO_TRACK;
                    gTuneVoices[j].state = NOTE_RELEASE;
                }
            }
        }
    }
}

/* a voice for the time until the player runs again; FALSE: it is over */
static s32 tuneVoiceStep(TuneVoice *voice) {
    const TuneSound *sound;
    const TuneTrack *track;
    f32 power;
    s32 loudness;
    s32 pan;

    sound = voice->sound;
    if (voice->track != NO_TRACK) {
        track = &gTracks[voice->track];
        voice->trackLoudness = tuneLoudnessOf(track->volume) + tuneLoudnessOf(track->expression);
        voice->bend = track->bend * (track->bendRange * KEY) >> 7;
        voice->pan = track->pan;
        if (voice->length == 0) {
            voice->track = NO_TRACK;
            voice->state = NOTE_RELEASE;
        }
    }
    switch (voice->state) {
        case NOTE_ATTACK:
            voice->loudness = -(-voice->loudness * sound->attack >> 8);
            if (voice->loudness == 0) {
                voice->state = NOTE_DECAY;
            }
            break;
        case NOTE_DECAY:
            voice->loudness -= sound->decay;
            if (voice->loudness <= sound->sustain) {
                voice->loudness = sound->sustain;
                voice->state = NOTE_SUSTAIN;
            }
            break;
        case NOTE_RELEASE:
            voice->loudness -= sound->release;
            break;
    }
    loudness = voice->struck + voice->trackLoudness + (voice->loudness >> 7);
    if (voice->state == NOTE_RELEASE && loudness <= SILENCE) {
        return FALSE;
    }
    power = loudness <= SILENCE ? 0.0f : powf(10.0f, MIN(loudness, 0) / 200.0f);
    pan = AL_PAN_CENTER + sound->pan + voice->pan;
    pan = bootPan(MIN(MAX(pan, 0), 127));
    voice->target[0] = power * (128 - pan) / 128.0f;
    voice->target[1] = power * pan / 128.0f;
    voice->step = (f64) TUNE_RATE / sound->period / SOUND_RATE
                * exp2f(((voice->key - sound->keyBase) * KEY + voice->bend) / OCTAVE);
    if (!voice->begun) {
        voice->begun = TRUE;
        voice->gain[0] = voice->target[0];
        voice->gain[1] = voice->target[1];
    }
    return TRUE;
}

/* the player runs once */
static void tuneRun(void) {
    s32 i;

    while (gTuneBeat >= BEATS_A_RUN) {
        gTuneBeat -= BEATS_A_RUN;
        tuneTracksStep();
    }
    gTuneBeat += (s32) (gTuneTempo * gTuneSpeed);
    for (i = 0; i < gTuneVoiceCount; i++) {
        if (!tuneVoiceStep(&gTuneVoices[i])) {
            gTuneVoices[i--] = gTuneVoices[--gTuneVoiceCount];
        }
    }
}

/* what the whole tune is multiplied by */
static f32 tuneGain(void) {
    if (gTune == NULL || gTuneStopping) {
        return 0.0f;
    }
    return gTuneGain * TUNE_LEVEL * gTune->volume / 127.0f;
}

/* Starts a tune from its beginning; the old one must have ended (tuneIsBusy)
   entry: its number, less than tuneCount; exit: its tempo is known */
void tunePlay(s32 number) {
    s32 i;

    MachineSoundLock();
    if (gTuneWindow[0] == 0.0f) {
        for (i = 0; i <= REACH * STEPS; i++) {
            f64 x = (f64) i / STEPS;
            f64 turn = M_PI * x / REACH;

            gTuneWindow[i] = (f32) ((i == 0 ? 1.0 : sin(M_PI * x) / (M_PI * x))
                                    * (0.42 + 0.5 * cos(turn) + 0.08 * cos(2.0 * turn)));
        }
    }
    gTune = packFile(PACK_TUNE, number);
    memset(gTracks, 0, sizeof(gTracks));
    gTuneVoiceCount = 0;
    gTuneStopping = FALSE;
    gTuneClock = (s64) CLOCK_A_RUN * SOUND_RATE;
    if (gTune != NULL) {
        tuneTrackStart(0, 0);
        gTuneTempo = 120;
        gTuneSpeed = 1.0f;
        gTuneBeat = BEATS_A_RUN;
        tuneRun();
    }
    gTuneGainNow = tuneGain();
    MachineSoundUnlock();
}

/* Ends the tune; it is quiet a block later */
void tuneStop(void) {
    MachineSoundLock();
    if (gTune != NULL) {
        gTuneStopping = TRUE;
    }
    MachineSoundUnlock();
}

/* whether one sounds, or has yet to become quiet */
s32 tuneIsBusy(void) {
    return gTune != NULL;
}

/* whether one plays that was not stopped */
s32 tuneIsPlaying(void) {
    return gTune != NULL && !gTuneStopping;
}

/* entry: 0 to 32767, as for the game's own player */
void tuneSetVolume(s32 volume) {
    MachineSoundLock();
    gTuneGain = volume / FULL;
    MachineSoundUnlock();
}

/* beats a minute, 0 when none plays */
s32 tuneGetTempo(void) {
    return tuneIsPlaying() ? (s32) (gTuneTempo * gTuneSpeed) : 0;
}

/* entry: beats a minute; what the tune changes later changes by as much */
void tuneSetTempo(s32 tempo) {
    MachineSoundLock();
    if (tuneIsPlaying() && gTuneTempo > 0) {
        gTuneSpeed = (f32) tempo / gTuneTempo;
    }
    MachineSoundUnlock();
}

/* a sample of a wave, whose loop goes on behind its end */
static f32 tuneSample(const TuneSound *sound, s32 at) {
    if (at < 0) {
        return 0.0f;
    }
    if (at >= sound->count) {
        if (sound->loopStart < 0) {
            return 0.0f;
        }
        at = sound->loopStart + (at - sound->loopStart) % (sound->count - sound->loopStart);
    }
    return sound->samples[at];
}

/* adds the next samples of a voice; FALSE: its wave has ended
   entry: how many of the time that is left until its gains are where they go to */
static s32 tuneVoiceMix(TuneVoice *voice, f32 *left, f32 *right, s32 count, s32 time) {
    const TuneSound *sound;
    f32 cut;
    f32 reach;
    f32 value;
    f32 place;
    f32 change[2];
    s32 from;
    s32 to;
    s32 inside;
    s32 i;
    s32 j;
    s32 k;

    sound = voice->sound;
    cut = PASS / MAX((f32) voice->step, 1.0f);
    reach = REACH / cut;
    change[0] = (voice->target[0] - voice->gain[0]) / time;
    change[1] = (voice->target[1] - voice->gain[1]) / time;
    for (i = 0; i < count; i++) {
        from = (s32) ceil(voice->at - reach);
        to = (s32) floor(voice->at + reach);
        if (from >= sound->count) {
            if (sound->loopStart < 0) {
                return FALSE;
            }
            voice->at -= sound->count - sound->loopStart;
            from -= sound->count - sound->loopStart;
            to -= sound->count - sound->loopStart;
        }
        inside = from >= 0 && to < sound->count;
        value = 0.0f;
        for (j = from; j <= to; j++) {
            place = fabsf((f32) (j - voice->at)) * cut * STEPS;
            k = MIN((s32) place, REACH * STEPS);
            value += (inside ? sound->samples[j] : tuneSample(sound, j))
                   * (gTuneWindow[k] + (gTuneWindow[k + 1] - gTuneWindow[k]) * (place - k));
        }
        value *= cut / 32768.0f;
        left[i] += value * voice->gain[0];
        right[i] += value * voice->gain[1];
        voice->gain[0] += change[0];
        voice->gain[1] += change[1];
        voice->at += voice->step;
    }
    return TRUE;
}

/* a sample whose loudest part is bent, below 1 however loud it was */
static f32 tuneBend(f32 sample) {
    f32 size;

    size = fabsf(sample);
    if (size <= KNEE) {
        return sample;
    }
    size = KNEE + (1.0f - KNEE) * (1.0f - expf(-(size - KNEE) / (1.0f - KNEE)));
    return sample < 0.0f ? -size : size;
}

/* The tune's next samples, silence when there is none
   entry: where they go, left and right, and how many */
void tuneMix(f32 *left, f32 *right, s32 count) {
    f32 gain;
    f32 change;
    s32 time;
    s32 done;
    s32 now;
    s32 i;

    memset(left, 0, count * sizeof(f32));
    memset(right, 0, count * sizeof(f32));
    if (gTune == NULL) {
        return;
    }
    for (done = 0; done < count; done += now) {
        if (gTuneClock <= 0) {
            gTuneClock += (s64) CLOCK_A_RUN * SOUND_RATE;
            tuneRun();
        }
        time = (s32) ((gTuneClock + CLOCK - 1) / CLOCK);
        now = MIN(time, count - done);
        for (i = 0; i < gTuneVoiceCount; i++) {
            if (!tuneVoiceMix(&gTuneVoices[i], left + done, right + done, now, time)) {
                gTuneVoices[i--] = gTuneVoices[--gTuneVoiceCount];
            }
        }
        gTuneClock -= (s64) now * CLOCK;
    }
    gain = tuneGain();
    change = (gain - gTuneGainNow) / count;
    for (i = 0; i < count; i++) {
        gTuneGainNow += change;
        left[i] = tuneBend(left[i] * gTuneGainNow);
        right[i] = tuneBend(right[i] * gTuneGainNow);
    }
    gTuneGainNow = gain;
    for (i = 0; i < TRACKS && !gTracks[i].on; i++) {
    }
    if (gTuneStopping || (i == TRACKS && gTuneVoiceCount == 0)) {
        gTune = NULL;
        gTuneVoiceCount = 0;
        gTuneStopping = FALSE;
    }
}
