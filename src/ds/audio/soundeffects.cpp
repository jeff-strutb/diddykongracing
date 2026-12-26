/* soundeffects.cpp: the sound effects as the game asks for them. A sound is known by a number that says where it plays;
   it can stay at a place of the world, then its volume, side and pitch follow from the listener every frame. Up to six
   recordings can take the place of effects. A sound belongs to groups that can be paused.

   The number of a sound: bits 0-1 the kind (0 a sequence, 1 a wave), 2-3 whether it has a place, 4-7 the player,
   8-15 a count, 16-31 the groups. */
#include "ds.h"
#include "nitro.h"
#include "sound.h"

extern "C" {

static inline s32 absolute(s32 x)
{
    s32 sign = x >> 31;

    return (x ^ sign) - sign;
}

#define SOUND_KIND(id) ((id) & 3)
#define SOUND_PLACE(id) (((id) & 0xC) >> 2)
#define SOUND_PLAYER(id) (((id) & 0xF0) >> 4)
#define SOUND_GROUPS(id) ((u16) (((id) & 0xFFFF0000) >> 16))
#define SOUND_MAKE_ID(kind, player, count) \
    (((kind) & 3) | (((player) << 4) & 0xF0) | (((count) << 8) & 0xFF00) | 0x10000)

#define EMITTER_NO_RECORDING 0x01
#define EMITTER_PAN 0x02
#define EMITTER_DOPPLER 0x04
#define EMITTER_STAYS 0x08                              /* also where it is not heard */
#define EMITTER_LOOPS 0x10
#define EMITTER_PAUSED 0x20
#define EMITTER_ALWAYS 0x40                             /* at least very low */

#define PLACE_COUNT 20
#define SAMPLE_COUNT 6

/* A recording that plays instead of an effect. */
typedef struct {
    SoundRecording *data;           /* 0 */
    s16 sound;                      /* 4 */
    u8 used : 1;                    /* 6 */
    u8 own : 1;
} SoundSample;

typedef struct {
    u8 count;                       /* 00: of the sounds so far */
    u8 volumeChanged;               /* 01 */
    u16 muted;                      /* 02: groups */
    u16 paused;                     /* 04: groups */
    SoundSample samples[SAMPLE_COUNT];          /* 08: gSoundSamples */
    Vec lastListener;               /* 38 */
    Vec listener;                   /* 44 */
    Vec forward;                    /* 50 */
    Vec listenerSpeed;              /* 5C */
    fx32 range;                     /* 68 */
    fx32 rangeInverse;              /* 6C */
    fx32 rangeSquare;               /* 70 */
} SoundEffects;

typedef struct { u32 id; fx32 volume; } SoundSlot;

typedef struct {
    Vec last;                       /* 00 */
    Vec pos;                        /* 0C */
    u32 id;                         /* 18: 0 free */
    u32 playing;                    /* 1C: the sound that plays for it, 0 none */
    fx32 volume;                    /* 20 */
    s32 pitch;                      /* 24 */
    fx32 tempo;                     /* 28 */
    s16 sound;                      /* 2C */
    u8 priority;                    /* 2E */
    u8 flags;                       /* 2F */
} SoundEmitter;

typedef struct {
    fx32 doppler;                   /* 00: how strong, 0 for none */
    fx32 rangeInverse;              /* 04: one through rangeSquare */
    fx32 soundSpeed;                /* 08 */
    fx32 dopplerPitch;              /* 0C */
    fx32 rangeSquare;               /* 10 */
    fx32 volume;                    /* 14: of all effects */
    fx32 wantedVolume;              /* 18 */
    fx32 volumeStep;                /* 1C */
} SoundTuning;

typedef struct { u8 pad00[0x10]; Vec pos; } SoundCamera;

/* A sound at a place that is to begin in this frame. */
typedef struct { s32 pan; s32 pitch; u16 emitter; u16 volume; } SoundStart;

extern SoundEffects gSoundEffects;
extern SoundSample gSoundSamples[SAMPLE_COUNT];
extern SoundSlot gSoundSlots[2][16];
extern SoundEmitter gSoundEmitters[PLACE_COUNT];
extern SoundTuning gSoundTuning;

/* what a sequence and a wave are asked with */
typedef struct { BOOL (*of[2])(s32 player); } SoundIsUsed;
extern const struct { void (*setVolume[2])(s32 player, s32 volume); SoundIsUsed isUsed; } soundEffectSteps;

s32 fxClamp(s32 x, s32 min, s32 max);
fx32 vecDistanceSquared(const Vec *a, const Vec *b);         /* the distance, squared */
BOOL vecIsZero(const Vec *v);
fx32 fxStep(fx32 a, fx32 b, fx32 step);

s32 soundSeqPlay(s32 index, s32 volume, s32 priority, BOOL loops);
void soundSeqSetVolume(s32 player, s32 volume);
void soundSeqSetTempo(s32 player, s32 tempo);
void soundSeqStopAll(void);
void soundSeqSetPan(s32 player, s32 pan);
void soundSeqSetPitch(s32 player, s32 pitch);
BOOL soundSeqIsUsed(s32 player);
void soundSeqPause(s32 player, BOOL pause);
void soundWaveSetVolume(s32 player, s32 volume);
void soundWaveStopAll(void);
void soundWaveSetPan(s32 player, s32 pan);
void soundWaveSetSpeed(s32 player, s32 speed);
BOOL soundWaveIsUsed(s32 player);
s32 soundRecordingPlay(SoundRecording *self, s32 volume, s32 speed, s32 pan, u8 loop);
s32 soundRecordingGetSize(SoundRecording *self);

u32 soundPlay(s16 sound, fx32 volume, s32 priority, s32 pitch, u16 pan, fx32 tempo, _Bool loops, u8 flags);
u32 soundPlayRecordingAt(SoundRecording *recording, fx32 volume, s32 priority, s32 pitch, u16 pan, u8 loops);
u32 soundPlayAtFull(s16 sound, fx32 volume, s32 priority, s32 pitch, fx32 tempo, u8 loops, const Vec *at, u8 flags);
void soundSetVolume(u32 id, fx32 volume);
void soundStopAll(void);
BOOL soundIsInGroup(u32 id, s32 group);
void soundFreeSamples(void);
fx32 soundGetVolumeAt(fx32 volume, const Vec *pos, const Vec *ear, fx32 rangeSquare, fx32 inverse);

/* @implements main:0201D2C4 ds soundIsPaused */
BOOL soundIsPaused(u32 id)
{
    return (SOUND_GROUPS(id) & gSoundEffects.paused) ? TRUE : FALSE;
}

/* @implements main:0201D2E8 ds soundIsPausedOrMuted */
BOOL soundIsPausedOrMuted(u32 id)
{
    return ((gSoundEffects.paused | gSoundEffects.muted) & SOUND_GROUPS(id)) ? TRUE : FALSE;
}

/* @implements main:0201D310 ds soundGetPlayerVolume
   0 to 1 into the player's 0 to 127, with the volume of all effects */
u16 soundGetPlayerVolume(fx32 volume)
{
    return FX_MulFunc(FX_MulFunc(fxClamp(volume, 0, FX_ONE), gSoundTuning.volume), 0x7F * FX_ONE) >> 12;
}

/* @implements main:0201D338 ds soundFindFreeSample */
SoundSample *soundFindFreeSample(void)
{
    for (s32 i = 0; i < SAMPLE_COUNT; i++) {
        if (!gSoundSamples[i].used) {
            return &gSoundSamples[i];
        }
    }
    return NULL;
}

/* @implements main:0201D35C ds soundFindSample */
SoundSample *soundFindSample(s32 sound)
{
    for (s32 i = 0; i < SAMPLE_COUNT; i++) {
        if (sound == gSoundSamples[i].sound) {
            return &gSoundSamples[i];
        }
    }
    return NULL;
}

/* @implements main:0201D388 ds soundFindFreeEmitter */
s32 soundFindFreeEmitter(void)
{
    for (s32 i = 0; i < PLACE_COUNT; i++) {
        if (gSoundEmitters[i].id == 0) {
            return i;
        }
    }
    return -1;
}

/* @implements main:0201D3A4 ds soundFindEmitter */
SoundEmitter *soundFindEmitter(u32 id)
{
    for (s32 i = 0; i < PLACE_COUNT; i++) {
        if (id == gSoundEmitters[i].id) {
            return &gSoundEmitters[i];
        }
    }
    return NULL;
}

/* @implements main:0201D3C8 ds soundFindEmitterOf
   the one a sound plays for */
SoundEmitter *soundFindEmitterOf(u32 playing)
{
    for (s32 i = 0; i < PLACE_COUNT; i++) {
        if (playing == gSoundEmitters[i].playing) {
            return &gSoundEmitters[i];
        }
    }
    return NULL;
}

/* @implements main:0201D3EC ds soundClearSlots */
void soundClearSlots(void)
{
    for (s32 kind = 0; kind < 2; kind++) {
        for (s32 i = 0; i < 16; i++) {
            gSoundSlots[kind][i].id = 0;
        }
    }
}

/* @implements main:0201D414 ds soundClearEmitters */
void soundClearEmitters(void)
{
    for (s32 i = 0; i < PLACE_COUNT; i++) {
        gSoundEmitters[i].id = 0;
        gSoundEmitters[i].playing = 0;
    }
}

/* @implements main:0201D42C ds soundEmitterClear */
void soundEmitterClear(SoundEmitter *self)
{
    self->id = 0;
    self->playing = 0;
}

/* @implements main:0201D434 ds soundTakeCount */
u8 soundTakeCount(void)
{
    gSoundEffects.count++;
    return gSoundEffects.count;
}

/* @implements main:0201D444 ds soundGetDoppler
   the share by which a pitch rises or falls */
fx32 soundGetDoppler(const Vec *ear, const Vec *earSpeed, const Vec *at, const Vec *atSpeed, s32 scale, fx32 soundSpeed)
{
    Vec way;
    fx32 limit;
    fx32 away;
    fx32 toward;

    VEC_Subtract(ear, at, &way);
    if (vecIsZero(&way)) {
        return 0;
    }
    VEC_Normalize(&way, &way);
    toward = VEC_DotProduct(&way, earSpeed);
    away = VEC_DotProduct(&way, atSpeed);
    if (scale == FX_ONE) {
        if (toward > soundSpeed) {
            toward = soundSpeed;
        }
        if (away > soundSpeed) {
            away = soundSpeed;
        }
        return FX_Div(soundSpeed - toward, soundSpeed - away);
    }
    limit = FX_Div(soundSpeed, scale);
    if (toward > limit) {
        toward = limit;
    }
    if (away <= limit) {
        limit = away;
    }
    toward = FX_MulFunc(scale, toward);
    away = FX_MulFunc(scale, limit);
    return FX_Div(soundSpeed - toward, soundSpeed - away);
}

/* @implements main:0201D4DC ds soundEmitterGetDoppler
   its own pitch is in it already; the caller adds that once more, a mistake of the game */
s32 soundEmitterGetDoppler(SoundEmitter *self)
{
    Vec speed;
    s32 pitch = 0;

    if (gSoundTuning.doppler > 0) {
        VEC_Subtract(&self->pos, &self->last, &speed);
        if (vecDistanceSquared(&speed, &gSoundEffects.listenerSpeed) > 0) {
            fx32 doppler = soundGetDoppler(&gSoundEffects.listener, &gSoundEffects.listenerSpeed, &self->pos, &speed,
                gSoundTuning.doppler, gSoundTuning.soundSpeed);

            pitch = fxClamp(self->pitch + FX_MulFunc(doppler, gSoundTuning.dopplerPitch), -0x8000, 0x7FFF);
        }
    }
    return pitch;
}

/* @implements main:0201D548 ds soundEmitterStart */
BOOL soundEmitterStart(SoundEmitter *self)
{
    u8 flags = self->flags;
    _Bool loops = (flags & EMITTER_LOOPS) != 0;
    u32 id = soundPlay(self->sound, self->volume, self->priority, self->pitch, 0x40, self->tempo, loops, flags);

    if (id != 0) {
        id |= 1 << 2;
        self->playing = id;
        gSoundSlots[SOUND_KIND(id)][SOUND_PLAYER(id)].id = id;
        return TRUE;
    }
    return FALSE;
}

/* @implements main:0201D5A8 ds soundEmitterStop */
void soundEmitterStop(SoundEmitter *self)
{
    if (self->playing != 0) {
        s32 kind = SOUND_KIND(self->playing);
        s32 player = SOUND_PLAYER(self->playing);

        switch (kind) {
        case 0:
            soundSeqStop(player);
            break;
        case 1:
            soundWaveStop(player);
            break;
        }
        self->playing = 0;
        gSoundSlots[kind][player].id = 0;
    }
}

/* @implements main:0201D5EC ds soundEmitterSet */
void soundEmitterSet(SoundEmitter *self, s32 volume, s32 pitch, s32 pan)
{
    s32 player = SOUND_PLAYER(self->playing);

    switch (SOUND_KIND(self->playing)) {
    case 0:
        soundSeqSetVolume(player, volume);
        soundSeqSetPan(player, pan);
        soundSeqSetPitch(player, pitch >> 2);
        break;
    case 1:
        soundWaveSetVolume(player, volume);
        soundWaveSetPan(player, pan);
        soundWaveSetSpeed(player, pitch);
        break;
    }
}

/* @implements main:0201D638 ds soundEmitterHear
   what the listener hears of it */
void soundEmitterHear(SoundEmitter *self, const Vec *right, u16 *outVolume, s32 *outPitch, s32 *outPan)
{
    Vec way;
    fx32 distance;

    self->last.x = self->pos.x;
    self->last.y = self->pos.y;
    self->last.z = self->pos.z;
    distance = vecDistanceSquared(&self->pos, &gSoundEffects.listener);
    u16 volume = 0;
    s32 pan = 0;
    s32 pitch = self->pitch;
    if (!(self->flags & EMITTER_PAUSED) && distance < gSoundEffects.rangeSquare) {
        fx32 share;

        FX_SqrtAsync(distance);
        VEC_Subtract(&self->pos, &gSoundEffects.listener, &way);
        share = FX_ONE - FX_MulFunc(FX_GetSqrtResult(), gSoundEffects.rangeInverse);
        volume = soundGetPlayerVolume(FX_MulFunc(self->volume, share));
        if (self->flags & EMITTER_PAN) {
            way.y = 0;
            if (!vecIsZero(&way)) {
                VEC_Normalize(&way, &way);
                pan = FX_MulFunc(VEC_DotProduct(right, &way), 64 * FX_ONE) >> 12;
            }
        }
        if (self->flags & EMITTER_DOPPLER) {
            pitch += soundEmitterGetDoppler(self);
        }
    }
    *outVolume = volume;
    *outPitch = pitch;
    *outPan = pan;
}

/* @implements main:0201D704 ds soundUpdateVolume */
void soundUpdateVolume(void)
{
    if (gSoundTuning.wantedVolume != gSoundTuning.volume) {
        gSoundEffects.volumeChanged = TRUE;
        gSoundTuning.volume = fxStep(gSoundTuning.volume, gSoundTuning.wantedVolume, gSoundTuning.volumeStep);
    }
}

/* @implements main:0201D72C ds soundEffectsInit */
void soundEffectsInit(void)
{
    soundStopAll();
    soundFreeSamples();
    soundClearSlots();
    soundClearEmitters();
    gSoundEffects.paused = 0;
    gSoundEffects.muted = 0;
    gSoundEffects.lastListener.x = 0;
    gSoundEffects.lastListener.y = 0;
    gSoundEffects.lastListener.z = 0;
    gSoundEffects.listener.x = 0;
    gSoundEffects.listener.y = 0;
    gSoundEffects.listener.z = 0;
    gSoundEffects.forward.x = 0;
    gSoundEffects.forward.y = 0;
    gSoundEffects.forward.z = 0;
    gSoundEffects.listenerSpeed.x = 0;
    gSoundEffects.listenerSpeed.y = 0;
    gSoundEffects.listenerSpeed.z = 0;
    gSoundEffects.range = 25 * FX_ONE;
    gSoundEffects.rangeSquare = 625 * FX_ONE;
    gSoundEffects.rangeInverse = 0xA4;
}

/* @implements main:0201D778 ds soundEffectsUpdate
   lets go of what has ended, follows the places, and begins what has come near, the lowest priority first. Only the
   first 20 bytes of the list are cleared, a mistake of the game without effect */
void soundEffectsUpdate(void)
{
    SoundStart starts[PLACE_COUNT];
    Vec right;
    u16 order[PLACE_COUNT];

    soundUpdateVolume();
    VEC_Subtract(&gSoundEffects.listener, &gSoundEffects.lastListener, &gSoundEffects.listenerSpeed);
    gSoundEffects.lastListener.x = gSoundEffects.listener.x;
    gSoundEffects.lastListener.y = gSoundEffects.listener.y;
    gSoundEffects.lastListener.z = gSoundEffects.listener.z;
    right.x = gSoundEffects.forward.z;
    right.y = 0;
    right.z = -gSoundEffects.forward.x;

    SoundIsUsed isUsed = soundEffectSteps.isUsed;
    for (s32 kind = 0; kind < 2; kind++) {
        for (s32 i = 0; i < 16; i++) {
            if (gSoundSlots[kind][i].id != 0) {
                if (isUsed.of[kind](i)) {
                    if (gSoundEffects.volumeChanged) {
                        soundSetVolume(gSoundSlots[kind][i].id, gSoundSlots[kind][i].volume);
                    }
                } else {
                    if (SOUND_PLACE(gSoundSlots[kind][i].id) == 1) {
                        soundEmitterClear(soundFindEmitterOf(gSoundSlots[kind][i].id));
                    }
                    gSoundSlots[kind][i].id = 0;
                }
            }
        }
    }

    MI_CpuFill8(starts, 0, PLACE_COUNT);
    u16 count = 0;
    for (s32 i = 0; i < PLACE_COUNT; i++) {
        SoundEmitter *emitter = &gSoundEmitters[i];
        s32 pan;
        s32 pitch;
        u16 volume;

        if (emitter->id != 0) {
            soundEmitterHear(emitter, &right, &volume, &pitch, &pan);
            if (emitter->flags & EMITTER_STAYS) {
                if (!(emitter->flags & EMITTER_PAUSED) && volume != 0) {
                    if (emitter->playing != 0) {
                        soundEmitterSet(emitter, volume, pitch, pan);
                    } else {
                        starts[count].emitter = i;
                        starts[count].volume = volume;
                        starts[count].pan = pan;
                        starts[count].pitch = pitch;
                        order[count] = count;
                        count++;
                    }
                } else {
                    soundEmitterStop(emitter);
                }
            } else {
                soundEmitterSet(emitter, volume, pitch, pan);
            }
        }
    }

    for (u16 i = 0; i < count - 1; i++) {
        for (u16 k = 0; k < count - 1 - i; k++) {
            u16 a = order[k];
            u16 b = order[k + 1];

            if (gSoundEmitters[starts[b].emitter].priority < gSoundEmitters[starts[a].emitter].priority) {
                order[k] = b;
                order[k + 1] = a;
            }
        }
    }
    for (s32 i = 0; i < count; i++) {
        SoundStart *start = &starts[order[i]];

        if (soundEmitterStart(&gSoundEmitters[start->emitter]) == TRUE) {
            soundEmitterSet(&gSoundEmitters[start->emitter], start->volume, start->pitch, start->pan);
        }
    }
    gSoundEffects.volumeChanged = FALSE;
}

/* @implements main:0201D988 ds soundPlaySimple */
u32 soundPlaySimple(s16 sound, fx32 volume, s32 priority, u8 flags)
{
    return soundPlay(sound, volume, priority, 0, 0x40, FX_ONE, FALSE, flags);
}

/* @implements main:0201D9A4 ds soundPlayRecording */
u32 soundPlayRecording(SoundRecording *recording, fx32 volume, s32 priority)
{
    return soundPlayRecordingAt(recording, volume, priority, 0, 0x40, FALSE);
}

/* @implements main:0201D9B8 ds soundPlayAt */
u32 soundPlayAt(s16 sound, fx32 volume, s32 priority, const Vec *at, u8 flags)
{
    return soundPlayAtFull(sound, volume, priority, 0, FX_ONE, FALSE, at, flags);
}

static inline BOOL soundIsMuted(void)
{
    return (gSoundEffects.muted & 1) ? TRUE : FALSE;
}

/* @implements main:0201D9D8 ds soundPlay
   the sound's number, 0 when it does not play */
u32 soundPlay(s16 sound, fx32 volume, s32 priority, s32 pitch, u16 pan, fx32 tempo, _Bool loops, u8 flags)
{
    u32 playerVolume;
    s32 kind;
    s32 player;
    SoundSample *sample;

    if (soundIsUsable(sound)) {
        playerVolume = 0;
        if (!soundIsMuted()) {
            playerVolume = soundGetPlayerVolume(volume);
            if (playerVolume < 5) {
                if (flags & EMITTER_ALWAYS) {
                    playerVolume = 5;
                } else {
                    return 0;
                }
            }
        }
        sample = NULL;
        if (!(flags & EMITTER_NO_RECORDING)) {
            sample = soundFindSample(sound);
        }
        if (sample == NULL) {
            kind = 0;
            player = soundSeqPlay(sound, playerVolume, priority, loops);
            if (player != -1) {
                soundSeqSetPan(player, pan - 0x40);
                soundSeqSetPitch(player, pitch >> 2);
                soundSeqSetTempo(player, tempo >> 4);
            }
        } else {
            kind = 1;
            player = soundRecordingPlay(sample->data, playerVolume, pitch, pan, loops);
        }
        if (player == -1) {
            return 0;
        }
        gSoundSlots[kind][player].id = SOUND_MAKE_ID(kind, player, soundTakeCount());
        gSoundSlots[kind][player].volume = volume;
        return gSoundSlots[kind][player].id;
    }
    return 0;
}

/* @implements main:0201DADC ds soundPlayRecordingAt */
u32 soundPlayRecordingAt(SoundRecording *recording, fx32 volume, s32 priority, s32 pitch, u16 pan, u8 loops)
{
    s32 player = soundRecordingPlay(recording, soundGetPlayerVolume(volume), pitch, pan, loops);

    if (player == -1) {
        return 0;
    }
    gSoundSlots[1][player].id = SOUND_MAKE_ID(1, player, soundTakeCount());
    return gSoundSlots[1][player].id;
}

static inline u32 soundPlaceId(s32 emitter)
{
    u32 id = 1 << 2 | ((emitter << 8) & 0xFF00);

    id |= 1 << 16;
    return id;
}

static inline void soundEmitterPlace(SoundEmitter *self)
{
    Vec right;
    s32 pitch;
    s32 pan;
    u16 volume;

    right.x = gSoundEffects.forward.z;
    right.y = 0;
    right.z = -gSoundEffects.forward.x;
    soundEmitterHear(self, &right, &volume, &pitch, &pan);
    soundEmitterSet(self, volume, pitch, pan);
}

/* @implements main:0201DB3C ds soundPlayAtFull */
u32 soundPlayAtFull(s16 sound, fx32 volume, s32 priority, s32 pitch, fx32 tempo, u8 loops, const Vec *at, u8 flags)
{
    s32 index;
    SoundEmitter *emitter;
    fx32 distance;

    if (soundIsUsable(sound)) {
        index = soundFindFreeEmitter();
        if (index == -1) {
            return 0;
        }
        emitter = &gSoundEmitters[index];
        emitter->id = soundPlaceId(index);
        emitter->playing = 0;
        emitter->priority = priority;
        emitter->sound = sound;
        emitter->volume = volume;
        emitter->pitch = pitch;
        emitter->tempo = tempo;
        emitter->pos.x = at->x;
        emitter->pos.y = at->y;
        emitter->pos.z = at->z;
        emitter->last.x = at->x;
        emitter->last.y = at->y;
        emitter->last.z = at->z;
        emitter->flags = flags;
        if (loops) {
            emitter->flags |= EMITTER_LOOPS;
        } else {
            emitter->flags &= ~EMITTER_LOOPS;
        }
        if (gSoundEffects.muted & 1) {
            emitter->flags |= EMITTER_PAUSED;
        } else {
            emitter->flags &= ~EMITTER_PAUSED;
        }
        distance = vecDistanceSquared(&emitter->pos, &gSoundEffects.listener);
        if (emitter->flags & EMITTER_STAYS) {
            if (distance < gSoundEffects.rangeSquare && soundEmitterStart(emitter)) {
                soundEmitterPlace(emitter);
            }
        } else {
            BOOL started = FALSE;

            if (!(emitter->flags & EMITTER_PAUSED) && distance < gSoundEffects.rangeSquare) {
                started = soundEmitterStart(emitter);
                if (started) {
                    soundEmitterPlace(emitter);
                }
            }
            if (!started) {
                soundEmitterClear(emitter);
            }
        }
        return emitter->id;
    }
    return 0;
}

/* @implements main:0201DCC8 ds soundIsPlaying */
BOOL soundIsPlaying(u32 id)
{
    s32 kind;
    s32 player;

    if (id == 0) {
        return FALSE;
    }
    if (SOUND_PLACE(id) == 1) {
        SoundEmitter *emitter = soundFindEmitter(id);

        if (emitter == NULL) {
            return FALSE;
        }
        id = emitter->playing;
    }
    kind = SOUND_KIND(id);
    player = SOUND_PLAYER(id);
    if (id == gSoundSlots[kind][player].id) {
        switch (kind) {
        case 0:
            return soundSeqIsUsed(player);
        case 1:
            return soundWaveIsUsed(player);
        }
    }
    return FALSE;
}

/* @implements main:0201DD28 ds soundStop */
void soundStop(u32 id)
{
    if (id == 0) {
        return;
    }
    if (SOUND_PLACE(id) == 1) {
        SoundEmitter *emitter = soundFindEmitter(id);

        if (emitter != NULL) {
            id = emitter->playing;
            soundEmitterClear(emitter);
        } else {
            id = 0;
        }
    }
    if (id != 0) {
        s32 kind = SOUND_KIND(id);
        s32 player = SOUND_PLAYER(id);

        if (id == gSoundSlots[kind][player].id) {
            switch (kind) {
            case 0:
                soundSeqStop(player);
                break;
            case 1:
                soundWaveStop(player);
                break;
            }
            gSoundSlots[kind][player].id = 0;
        }
    }
}

/* @implements main:0201DD88 ds soundStopAll */
void soundStopAll(void)
{
    soundSeqStopAll();
    soundWaveStopAll();
    soundClearEmitters();
    soundClearSlots();
}

/* @implements main:0201DD9C ds soundSetVolume */
void soundSetVolume(u32 id, fx32 volume)
{
    s32 kind;
    s32 player;

    if (id == 0) {
        return;
    }
    if (SOUND_PLACE(id) != 0) {
        SoundEmitter *emitter = soundFindEmitter(id);

        if (emitter != NULL) {
            emitter->volume = volume;
        }
        return;
    }
    player = SOUND_PLAYER(id);
    kind = SOUND_KIND(id);
    if (!soundIsMuted()) {
        s32 playerVolume = soundGetPlayerVolume(volume);

        if (id == gSoundSlots[kind][player].id) {
            switch (kind) {
            case 0:
                soundSeqSetVolume(player, playerVolume);
                break;
            case 1:
                soundWaveSetVolume(player, playerVolume);
                break;
            }
        }
    }
    gSoundSlots[kind][player].volume = volume;
}

/* @implements main:0201DE20 ds soundSetPan
   0 to 127, 64 the middle; not for one that has a place */
void soundSetPan(u32 id, s32 pan)
{
    if (id != 0 && SOUND_PLACE(id) == 0) {
        u16 clamped = fxClamp(pan, 0, 0x7F);
        s32 player = SOUND_PLAYER(id);
        s32 kind = SOUND_KIND(id);

        if (id == gSoundSlots[kind][player].id) {
            switch (kind) {
            case 0:
                soundSeqSetPan(player, clamped - 0x40);
                break;
            case 1:
                soundWaveSetPan(player, clamped);
                break;
            }
        }
    }
}

/* @implements main:0201DE70 ds soundSetPitch */
void soundSetPitch(u32 id, s32 pitch)
{
    s32 kind;
    s32 player;

    if (id == 0) {
        return;
    }
    if (SOUND_PLACE(id) != 0) {
        soundFindEmitter(id)->pitch = pitch;
        return;
    }
    player = SOUND_PLAYER(id);
    kind = SOUND_KIND(id);
    if (id == gSoundSlots[kind][player].id) {
        switch (kind) {
        case 0:
            soundSeqSetPitch(player, pitch >> 2);
            break;
        case 1:
            soundWaveSetSpeed(player, pitch);
            break;
        }
    }
}

/* @implements main:0201DEC4 ds soundSetTempo
   for a sound with a place the player is taken from the wrong number, a mistake of the game */
void soundSetTempo(u32 id, fx32 tempo)
{
    if (id != 0) {
        u32 playing = id;
        s32 player;
        s32 kind;

        if (SOUND_PLACE(id) == 1) {
            playing = soundFindEmitter(id)->playing;
        }
        player = SOUND_PLAYER(id);
        kind = SOUND_KIND(id);
        if (playing == gSoundSlots[kind][player].id) {
            switch (kind) {
            case 0:
                soundSeqSetTempo(player, tempo >> 4);
                break;
            case 1:
                break;
            }
        }
    }
}

/* @implements main:0201DF0C ds soundSetEffectsVolume */
void soundSetEffectsVolume(fx32 volume, s32 frames)
{
    gSoundTuning.wantedVolume = fxClamp(volume, 0, FX_ONE);
    if (frames != 0) {
        s32 change = absolute(gSoundTuning.wantedVolume - gSoundTuning.volume);

        if (change != 0) {
            gSoundTuning.volumeStep = FX_Div(change, frames << 12);
        } else {
            gSoundTuning.volume = gSoundTuning.wantedVolume;
        }
    } else {
        gSoundEffects.volumeChanged = TRUE;
        gSoundTuning.volume = gSoundTuning.wantedVolume;
    }
}

/* @implements main:0201DF54 ds soundGetEffectsVolume */
fx32 soundGetEffectsVolume(void)
{
    return gSoundTuning.volume;
}

/* @implements main:0201DF60 ds soundSetListener
   jumped: it did not go there, so nothing changes its pitch */
void soundSetListener(const Vec *pos, const Vec *forward, BOOL jumped)
{
    gSoundEffects.listener.x = pos->x;
    gSoundEffects.listener.y = pos->y;
    gSoundEffects.listener.z = pos->z;
    gSoundEffects.forward.x = forward->x;
    gSoundEffects.forward.y = 0;
    gSoundEffects.forward.z = forward->z;
    if (!vecIsZero(&gSoundEffects.forward)) {
        VEC_Normalize(&gSoundEffects.forward, &gSoundEffects.forward);
    }
    if (jumped) {
        gSoundEffects.lastListener.x = gSoundEffects.listener.x;
        gSoundEffects.lastListener.y = gSoundEffects.listener.y;
        gSoundEffects.lastListener.z = gSoundEffects.listener.z;
    }
}

/* @implements main:0201DFAC ds soundSetRange */
void soundSetRange(fx32 range)
{
    gSoundEffects.range = range;
    gSoundEffects.rangeSquare = FX_MUL(range, range);
    gSoundEffects.rangeInverse = FX_Div(FX_ONE, range);
}

/* @implements main:0201DFE4 ds soundGetListener */
void soundGetListener(Vec *pos, Vec *forward)
{
    pos->x = gSoundEffects.listener.x;
    pos->y = gSoundEffects.listener.y;
    pos->z = gSoundEffects.listener.z;
    forward->x = gSoundEffects.forward.x;
    forward->y = gSoundEffects.forward.y;
    forward->z = gSoundEffects.forward.z;
}

/* @implements main:0201E004 ds soundSetPos */
void soundSetPos(u32 id, const Vec *pos)
{
    if (id != 0) {
        SoundEmitter *emitter = soundFindEmitter(id);

        if (emitter != NULL) {
            emitter->pos.x = pos->x;
            emitter->pos.y = pos->y;
            emitter->pos.z = pos->z;
        }
    }
}

static inline u32 soundIdSetGroups(u32 id, u16 groups)
{
    return (u16) id | (groups << 16 & 0xFFFF0000);
}

/* @implements main:0201E024 ds soundLeaveGroup
   returns its new number */
u32 soundLeaveGroup(u32 id, s32 group)
{
    if (id != 0) {
        u16 kind = SOUND_KIND(id);
        u16 player = SOUND_PLAYER(id);

        if (id == gSoundSlots[kind][player].id) {
            u16 groups = SOUND_GROUPS(id);

            groups &= ~(1 << (group - 1));
            id = soundIdSetGroups(id, groups);
            gSoundSlots[kind][player].id = id;
            return id;
        }
    }
    return 0;
}

/* @implements main:0201E080 ds soundIsInGroup */
BOOL soundIsInGroup(u32 id, s32 group)
{
    if (id != 0) {
        u16 groups = SOUND_GROUPS(id);

        if (groups & (1 << (group - 1))) {
            return TRUE;
        }
    }
    return FALSE;
}

/* @implements main:0201E0A4 ds soundPauseGroup
   waves cannot be paused, they are ended */
void soundPauseGroup(s32 group)
{
    u32 id;

    gSoundEffects.paused |= 1 << (group - 1);
    for (s32 i = 0; i < 16; i++) {
        id = gSoundSlots[0][i].id;

        if (id != 0 && soundIsInGroup(id, group)) {
            soundSeqPause(SOUND_PLAYER(id), TRUE);
        }
    }
    for (s32 i = 0; i < 16; i++) {
        id = gSoundSlots[1][i].id;

        if (id != 0 && soundIsInGroup(id, group)) {
            soundWaveStop(SOUND_PLAYER(id));
            gSoundSlots[1][i].id = 0;
        }
    }
    for (s32 i = 0; i < PLACE_COUNT; i++) {
        if (gSoundEmitters[i].id != 0 && soundIsInGroup(gSoundEmitters[i].id, group)) {
            gSoundEmitters[i].flags |= EMITTER_PAUSED;
        }
    }
}

/* @implements main:0201E154 ds soundResumeGroup */
void soundResumeGroup(s32 group)
{
    gSoundEffects.paused &= ~(1 << (group - 1));
    for (s32 i = 0; i < 16; i++) {
        u32 id = gSoundSlots[0][i].id;

        if (id != 0 && !soundIsPaused(id)) {
            soundSeqPause(SOUND_PLAYER(id), FALSE);
        }
    }
    for (s32 i = 0; i < PLACE_COUNT; i++) {
        if (gSoundEmitters[i].id != 0 && !soundIsPausedOrMuted(gSoundEmitters[i].id)) {
            gSoundEmitters[i].flags &= ~EMITTER_PAUSED;
        }
    }
}

/* @implements main:0201E1C8 ds soundSetSample
   a recording for one effect, copied if wanted. There is no check for a free place */
void soundSetSample(SoundRecording *recording, s32 sound, BOOL copy)
{
    SoundSample *sample;

    if (recording == NULL) {
        return;
    }
    sample = soundFindFreeSample();
    sample->used = TRUE;
    sample->own = FALSE;
    sample->sound = sound;
    if (copy) {
        sample->own = TRUE;
        sample->data = (SoundRecording *) heapAlloc(soundRecordingGetSize(recording), 0x11);
        MIi_CpuCopyFast(recording, sample->data, soundRecordingGetSize(recording));
    } else {
        sample->data = recording;
    }
    DC_StoreRange(sample->data, soundRecordingGetSize(sample->data));
    DC_WaitWriteBufferEmpty();
}

/* @implements main:0201E234 ds soundFreeSamples */
void soundFreeSamples(void)
{
    for (s32 i = 0; i < SAMPLE_COUNT; i++) {
        if (gSoundSamples[i].used == TRUE && gSoundSamples[i].own) {
            heapFree(gSoundSamples[i].data);
        }
        gSoundSamples[i].data = NULL;
        gSoundSamples[i].used = FALSE;
        gSoundSamples[i].own = FALSE;
        gSoundSamples[i].sound = -1;
    }
}

/* @implements main:0201E278 ds soundGetVolumeAt
   falls with the square of the distance; inverse is one through the range's square */
fx32 soundGetVolumeAt(fx32 volume, const Vec *pos, const Vec *ear, fx32 rangeSquare, fx32 inverse)
{
    fx32 clamped = fxClamp(volume, 0, FX_ONE);
    fx32 distance = vecDistanceSquared(pos, ear);
    fx32 share;

    if (distance > rangeSquare) {
        return 0;
    }
    share = FX_ONE - FX_MulFunc(distance, inverse);
    return FX_MulFunc(clamped, share);
}

/* @implements main:0201E2B0 ds soundGetVolumeFrom */
fx32 soundGetVolumeFrom(fx32 volume, const Vec *pos, const SoundCamera *camera)
{
    return soundGetVolumeAt(volume, pos, &camera->pos, gSoundTuning.rangeSquare, gSoundTuning.rangeInverse);
}

}
