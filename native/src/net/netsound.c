/* netsound.c: the sounds of a race over the network. A tick may be run several times, and what it does
 * must not depend on what the mixer has got to, so a tick plays nothing: it notes in the race's state what
 * sounds, for how long, and who keeps a pointer to it. When the tick is shown, the sounds that are heard
 * are brought in line with those notes: what is new is started, what is gone is stopped, and what
 * was there before goes on, also when it now began a few ticks earlier or later than was foreseen.
 */
#include "netplay.h"
#include "alibrary.h"

#define VOICES 96
#define REALS 128
#define ENDLESS -1
#define NOT_SET -1
#define SHIFT 12                        /* ticks a sound's start may move by and stay the same sound */
#define NEAR_RANGE 1500.0f              /* how far a sound is heard that has no range of its own */
#define OWN_RANGE 60.0f                 /* so close to the camera's racer it is his own */
#define FULL 127

/* One sound of the race */
typedef struct Voice {
    s32 used;
    s32 born;                           /* the tick it began in */
    s32 left;                           /* ticks until it ends; ENDLESS */
    s32 length;                         /* all of them */
    u16 id;                             /* of the table, or of the bank */
    u8 raw;                             /* of the bank */
    u8 placed;
    s8 owner;                           /* the racer whose it is, -1: nobody's */
    s32 volume;                         /* NOT_SET, or as SOUND_EVT_VOLUME takes it */
    s32 pitchSet;
    f32 pitch;
    f32 x;
    f32 y;
    f32 z;
    SoundState **handle;                /* the owner's pointer, NULL: none */
} Voice;

/* A sound that is heard for one of them */
typedef struct Real {
    s32 used;
    s32 seen;                           /* its voice is there in the tick that is shown */
    s32 born;
    s32 length;
    u16 id;
    u8 raw;
    SoundState **key;
    s32 volume;
    f32 pitch;
    SoundState *state;                  /* the mixer sets it to NULL when the sound has ended */
} Real;

/* and for one of the race's sounds with a place (audiolines.c) */
typedef struct RealPoint {
    s32 used;
    s32 seen;
    s32 born;
    s32 length;
    u32 serial;
    u16 id;
    SoundPoint **owner;
    SoundPointReal real;
} RealPoint;

typedef struct Buttons {
    u32 pressed;
    u32 held;
    s32 on;
} Buttons;

IN_RACE static Voice sVoices[VOICES] = { { 0 } };
IN_RACE static s32 sOwner = -1;
IN_RACE static Buttons sButtons[MAX_RACERS] = { { 0 } };
static Real sReals[REALS];
static RealPoint sPoints[REALS];
extern const SoundDef *gSoundDefs;
extern Object **gRacers;
extern s32 gRacerCount;

/* Whose the sounds are that follow
   entry: the racer's number, -1: nobody's */
void netSoundOwner(s32 racer) {
    sOwner = racer;
}

/* netSoundLength
   WHAT IT DOES: how long a sound of the bank and its chain last
   HOW: from the bank: the same on every machine
   entry: the bank's sound, from 1, its pitch; exit: ticks; ENDLESS: until it is stopped */
s32 netSoundLength(u16 soundId, f32 pitch) {
    const ALBank *bank;
    const ALSound *sound;
    s32 start;
    s32 end;
    s32 last;
    s32 i;

    bank = packFile(PACK_SOUND, PACK_SOUND_BANK);
    start = 0;
    last = 1;
    if (pitch < 0.05f) {
        pitch = 0.05f;
    }
    for (i = 0; i < 16 && soundId != 0 && soundId <= bank->instArray[0]->soundCount; i++) {
        sound = bank->instArray[0]->soundArray[soundId - 1];
        if (sound->envelope->decayTime == -1 || (sound->keyMap->keyMax & SOUND_CHAINED)) {
            return ENDLESS;
        }
        start += sound->keyMap->velocityMax * 2;
        end = (sound->envelope->attackTime / 1000 + sound->envelope->decayTime / 1000) * 60 / 1000;
        end = start + (s32) (end / (pitch * alCents2Ratio(sound->keyMap->keyBase * 100 - 6000))) + 2;
        if (last < end) {
            last = end;
        }
        soundId = sound->keyMap->velocityMin + ((sound->keyMap->keyMin & 0xC0) << 2);
    }
    return last;
}

/* the voice behind a pointer the race holds, NULL when it is none */
static Voice *voiceOf(SoundState *state) {
    u8 *at;

    at = (u8 *) state;
    if (at < (u8 *) sVoices || at >= (u8 *) (sVoices + VOICES)) {
        return NULL;
    }
    return (Voice *) at;
}

static void voiceEnd(Voice *voice) {
    if (voice->handle != NULL && *voice->handle == (SoundState *) voice) {
        *voice->handle = NULL;
    }
    voice->used = FALSE;
    voice->handle = NULL;
}

/* netSoundPlay
   WHAT IT DOES: a sound of a tick
   HOW: a voice; when all are taken the one that began first and that nobody holds ends
   entry: as soundPlay and soundPlayRaw have it, and its place; exit: the owner's pointer */
void netSoundPlay(u16 id, s32 raw, s32 placed, f32 x, f32 y, f32 z, SoundState **handle) {
    Voice *voice;
    s32 soundId;
    f32 pitch;
    s32 i;

    soundId = id;
    pitch = 1.0f;
    if (!raw) {
        soundId = gSoundDefs[id].soundId;
        pitch = gSoundDefs[id].pitch / 100.0f;
    }
    if (soundId == 0) {
        if (handle != NULL) {
            *handle = NULL;
        }
        return;
    }
    voice = NULL;
    for (i = 0; i < VOICES; i++) {
        if (!sVoices[i].used) {
            voice = &sVoices[i];
            break;
        }
        if (sVoices[i].handle == NULL && (voice == NULL || sVoices[i].born < voice->born)) {
            voice = &sVoices[i];
        }
    }
    if (voice == NULL) {
        if (handle != NULL) {
            *handle = NULL;
        }
        return;
    }
    memset(voice, 0, sizeof(*voice));
    voice->used = TRUE;
    voice->born = netRaceTick();
    voice->length = netSoundLength(soundId, pitch);
    voice->left = voice->length;
    voice->id = id;
    voice->raw = raw != 0;
    voice->placed = placed != 0;
    voice->owner = sOwner;
    voice->volume = NOT_SET;
    voice->x = x;
    voice->y = y;
    voice->z = z;
    voice->handle = handle;
    if (handle != NULL) {
        *handle = (SoundState *) voice;
    }
}

void netSoundStop(SoundState *state) {
    Voice *voice;

    voice = voiceOf(state);
    if (voice != NULL && voice->used) {
        voiceEnd(voice);
    }
}

void netSoundStopLooped(void) {
    s32 i;

    for (i = 0; i < VOICES; i++) {
        if (sVoices[i].used && sVoices[i].length == ENDLESS) {
            voiceEnd(&sVoices[i]);
        }
    }
}

void netSoundSend(SoundState *state, s16 type, u32 value) {
    Voice *voice;

    voice = voiceOf(state);
    if (voice == NULL || !voice->used) {
        return;
    }
    if (type == SOUND_EVT_VOLUME) {
        voice->volume = value;
    } else if (type == SOUND_EVT_PITCH) {
        voice->pitchSet = TRUE;
        memcpy(&voice->pitch, &value, sizeof(voice->pitch));
    }
}

/* Memory of the race's is given back: no voice has its owner there any more. What sounds until it is
   stopped ends, for nobody could stop it
   entry: the memory, its size */
void netSoundForget(const void *memory, size_t size) {
    const u8 *from;
    const u8 *owner;
    s32 i;

    from = memory;
    for (i = 0; i < VOICES; i++) {
        owner = (const u8 *) sVoices[i].handle;
        if (sVoices[i].used && owner >= from && owner < from + size) {
            if (sVoices[i].length == ENDLESS) {
                voiceEnd(&sVoices[i]);
            } else {
                sVoices[i].handle = NULL;
            }
        }
    }
}

/* A racer's buttons, for the noise of his engine when the tick is shown
   entry: the racer's object, buttons pressed and held */
void netVehicleNote(Object *obj, u32 pressed, u32 held) {
    Racer *racer;

    racer = obj->data.racer;
    if (racer->racerIndex < 0 || racer->racerIndex >= MAX_RACERS) {
        return;
    }
    if (raceCountdown() != 0 && racer->playerIndex != -1) {
        held = joypadHeld(racer->playerIndex);
        pressed = joypadNew(racer->playerIndex);
    }
    sButtons[racer->racerIndex].pressed = pressed;
    sButtons[racer->racerIndex].held = held;
    sButtons[racer->racerIndex].on = TRUE;
}

/* netSoundsTick
   WHAT IT DOES: a tick of the race's sounds passes
   entry: nothing; exit: those that are over are gone, and their owners' pointers NULL */
void netSoundsTick(void) {
    s32 i;

    sOwner = -1;
    for (i = 0; i < VOICES; i++) {
        if (sVoices[i].used && sVoices[i].left != ENDLESS && --sVoices[i].left <= 0) {
            voiceEnd(&sVoices[i]);
        }
    }
}

/* ---- what is heard ---- */

/* how much of a voice reaches the player here: all of his own and of what belongs to nobody; what
   another player hears as his own comes from where that player is */
static f32 voiceGain(const Voice *voice) {
    const Camera *camera;
    Object *obj;
    f32 x;
    f32 y;
    f32 z;
    f32 range;
    f32 distance;
    s32 i;

    if (voice->owner == netRaceLocal() || (voice->owner < 0 && !voice->placed)) {
        return 1.0f;
    }
    x = voice->x;
    y = voice->y;
    z = voice->z;
    for (i = 0; i < gRacerCount && !voice->placed; i++) {
        obj = gRacers[i];
        if (obj->data.racer->racerIndex == voice->owner) {
            x = obj->trans.x;
            y = obj->trans.y;
            z = obj->trans.z;
        }
    }
    range = NEAR_RANGE;
    if (!voice->raw && gSoundDefs[voice->id].range > 0 && gSoundDefs[voice->id].range < 15000) {
        range = gSoundDefs[voice->id].range;
    }
    camera = cameraGetAll();
    x -= camera->trans.x;
    y -= camera->trans.y;
    z -= camera->trans.z;
    distance = sqrtf(x * x + y * y + z * z) - OWN_RANGE;
    if (distance <= 0.0f) {
        return 1.0f;
    }
    if (distance >= range) {
        return 0.0f;
    }
    return (1.0f - distance / range) * (1.0f - distance / range);
}

/* the sound that is heard for a voice, started now when there is none */
static Real *realOf(const Voice *voice, s32 tick) {
    Real *real;
    Real *best;
    s32 apart;
    s32 least;
    s32 i;

    best = NULL;
    least = SHIFT + 1;
    for (i = 0; i < REALS; i++) {
        real = &sReals[i];
        if (real->used && !real->seen && real->id == voice->id && real->raw == voice->raw && real->key == voice->handle) {
            apart = real->born - voice->born;
            if (apart < 0) {
                apart = -apart;
            }
            if (apart < least) {
                least = apart;
                best = real;
            }
        }
    }
    if (best != NULL) {
        best->born = voice->born;
        return best;
    }
    if (voice->length != ENDLESS && tick - voice->born > SHIFT) {
        return NULL;                    /* its time to be started is past */
    }
    for (i = 0; i < REALS && sReals[i].used; i++) {}
    if (i == REALS) {
        return NULL;
    }
    best = &sReals[i];
    memset(best, 0, sizeof(*best));
    best->used = TRUE;
    best->born = voice->born;
    best->length = voice->length;
    best->id = voice->id;
    best->raw = voice->raw;
    best->key = voice->handle;
    best->volume = NOT_SET;
    if (voice->raw) {
        soundPlayRaw(voice->id, &best->state);
    } else {
        soundPlay(voice->id, &best->state);
    }
    if (best->state != NULL && voice->placed) {
        soundSetReverbAt(best->state, voice->x, voice->y, voice->z);
    }
    return best;
}

/* whether a sound that has no voice any more was stopped, and did not just come to its end */
static s32 realWasStopped(s32 born, s32 length, s32 tick) {
    return length == ENDLESS || tick - born < length - SHIFT;
}

/* netSoundPoint
   WHAT IT DOES: the sound that is heard for a point of the race's
   HOW: by the point's own number, else the same sound of the same owner that began about then
   entry: the point; exit: what audiolines.c keeps of what the mixer does; the last one when all are taken */
SoundPointReal *netSoundPoint(SoundPoint *point) {
    RealPoint *real;
    s32 apart;
    s32 i;

    for (i = 0; i < REALS; i++) {
        real = &sPoints[i];
        if (real->used && real->serial == point->serial && real->id == point->soundId && real->born == point->born) {
            real->seen = TRUE;
            return &real->real;
        }
    }
    for (i = 0; i < REALS; i++) {
        real = &sPoints[i];
        apart = real->born - point->born;
        if (real->used && !real->seen && real->id == point->soundId && real->owner == point->owner && apart <= SHIFT &&
            apart >= -SHIFT) {
            real->seen = TRUE;
            real->born = point->born;
            real->serial = point->serial;
            return &real->real;
        }
    }
    for (i = 0; i < REALS - 1 && sPoints[i].used; i++) {}
    real = &sPoints[i];
    if (real->used && real->real.handle != NULL) {
        return &real->real;
    }
    memset(real, 0, sizeof(*real));
    real->used = TRUE;
    real->seen = TRUE;
    real->serial = point->serial;
    real->born = point->born;
    real->id = point->soundId;
    real->owner = point->owner;
    real->length = point->length;
    if ((point->flags & 4) && point->length != ENDLESS && netRaceTick() - point->born > SHIFT) {
        real->real.played = TRUE;       /* its time to be started is past */
    }
    return &real->real;
}

/* netSoundsShow
   WHAT IT DOES: the sounds of the tick that is shown
   HOW: those of the race's voices, the engines, then the ones with a place (audioLinesUpdate, whose points
   ask netSoundPoint)
   entry: the race as the player here sees it; exit: the mixer */
void netSoundsShow(void) {
    Racer *racer;
    Voice *voice;
    Real *real;
    s32 count;
    s32 tick;
    s32 volume;
    s32 i;

    tick = netRaceTick();
    for (i = 0; i < REALS; i++) {
        sReals[i].seen = FALSE;
        sPoints[i].seen = FALSE;
    }
    for (i = 0; i < VOICES; i++) {
        voice = &sVoices[i];
        if (!voice->used) {
            continue;
        }
        real = realOf(voice, tick);
        if (real == NULL) {
            continue;
        }
        real->seen = TRUE;
        if (real->state == NULL) {
            continue;
        }
        volume = voice->volume;
        if (volume == NOT_SET) {
            volume = (voice->raw ? FULL : gSoundDefs[voice->id].volume) << 8;
        }
        volume = (s32) (volume * voiceGain(voice)) & ~0xFF;
        if (volume != real->volume) {
            real->volume = volume;
            soundSend(real->state, SOUND_EVT_VOLUME, volume);
        }
        if (voice->pitchSet && voice->pitch != real->pitch) {
            real->pitch = voice->pitch;
            soundSetPitch(real->state, real->pitch);
        }
    }
    for (i = 0; i < REALS; i++) {
        real = &sReals[i];
        if (real->used && !real->seen) {
            if (real->state == NULL) {
                real->used = FALSE;
            } else if (realWasStopped(real->born, real->length, tick)) {
                soundStop(real->state);
                real->length = 0;       /* (once) */
            }
        }
    }
    for (i = 0; i < gRacerCount; i++) {
        racer = gRacers[i]->data.racer;
        if (racer->racerIndex >= 0 && racer->racerIndex < MAX_RACERS && sButtons[racer->racerIndex].on &&
            racer->vehicleSound != NULL) {
            vehicleSoundUpdate(gRacers[i], sButtons[racer->racerIndex].pressed, sButtons[racer->racerIndex].held, 1);
        }
    }
    audioLinesUpdate(racersGetByPlayer(&count), gRacerCount, 1);
    for (i = 0; i < REALS; i++) {
        if (sPoints[i].used && !sPoints[i].seen) {
            if (sPoints[i].real.handle == NULL) {
                sPoints[i].used = FALSE;
            } else if (realWasStopped(sPoints[i].born, sPoints[i].length, tick)) {
                soundStop(sPoints[i].real.handle);
                sPoints[i].length = 0;
            }
        }
    }
}

/* netSoundsStop
   WHAT IT DOES: ends all sounds of a race
   entry: nothing; exit: none is heard for it, and none points here any more */
void netSoundsStop(void) {
    s32 i;

    for (i = 0; i < REALS; i++) {
        if (sReals[i].used && sReals[i].state != NULL) {
            soundStop(sReals[i].state);
        }
        if (sPoints[i].used && sPoints[i].real.handle != NULL) {
            soundStop(sPoints[i].real.handle);
        }
    }
    soundForget(sReals, sizeof(sReals));
    soundForget(sPoints, sizeof(sPoints));
    memset(sReals, 0, sizeof(sReals));
    memset(sPoints, 0, sizeof(sPoints));
}
