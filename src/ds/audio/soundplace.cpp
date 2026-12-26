/* soundplace.cpp: a place of the course that makes a sound: again and again by chance, or without end.
   Its record in the level's file names the sound, how far it is heard, how rarely it comes and how much its pitch varies. */
#include "ds.h"

extern "C" {
#include "nitro.h"
#include "random.h"
#include "worldobject.h"

typedef struct {
    u8 pad00[0x14];
    s32 sound;                                  /* 14 */
    fx32 range;                                 /* 18 */
    s32 rareness;                               /* 1C: one in so many frames */
    s32 pitchSpread;                            /* 20 */
    s32 endless;                                /* 24 */
} SoundPlaceSetup;

struct SoundPlace : WorldObject {
    s32 unread;                                 /* 48: put to 0 */
    s32 playing;                                /* 4C: 0 none */
    fx32 range2;                                /* 50: the range times itself */
    fx32 part;                                  /* 54: one through it */
    s16 sound;                                  /* 58 */
    u16 pitchSpread;                            /* 5A */
    u16 rareness;                               /* 5C */
    _Bool endless;                              /* 5E */
};

extern u8 vtSoundPlace[];

/* @implements main:02026384 ds soundPlaceStart */
void soundPlaceStart(SoundPlace *self)
{
    SoundPlaceSetup *setup = (SoundPlaceSetup *) self->setup;

    self->sound = setup->sound;
    self->range2 = FX_MUL(setup->range, setup->range);
    self->part = FX_Div(0x1000, self->range2);
    self->pitchSpread = setup->pitchSpread;
    self->rareness = setup->rareness;
    self->endless = setup->endless != 0;
    self->unread = 0;
    self->playing = 0;
}

/* @implements main:020263E0 ds soundPlaceDestroy */
SoundPlace *soundPlaceDestroy(SoundPlace *self)
{
    *(void **) self = vtSoundPlace;
    if (self->playing)
        soundStop(self->playing);
    objectDestroy2(self);
    return self;
}

/* @implements main:02026400 ds soundPlaceDelete */
SoundPlace *soundPlaceDelete(SoundPlace *self)
{
    *(void **) self = vtSoundPlace;
    if (self->playing)
        soundStop(self->playing);
    objectDestroy2(self);
    objectFree(self);
    return self;
}

/* @implements main:02026428 ds soundPlaceUpdate */
void soundPlaceUpdate(SoundPlace *self)
{
    if (!soundIsPlaying(self->playing))
        self->playing = 0;
    if (!self->playing && (self->endless || randomBelow(&gRandom, self->rareness) == 0)) {
        s32 volume = soundGetVolumeAt(0x1000, &self->pos, &gCameras->camera->pos, self->range2, self->part);

        if (volume > 0x143) {
            s32 pitch = 0;

            if (self->pitchSpread)
                pitch = randomBelow(&gRandom, self->pitchSpread * 2) - self->pitchSpread;
            self->playing = soundPlay(self->sound, volume, 2, pitch, 0, 0x1000, self->endless, 0);
        }
    }
    if (self->playing && self->endless == 1) {
        s32 volume = soundGetVolumeAt(0x1000, &self->pos, &gCameras->camera->pos, self->range2, self->part);

        if (volume < 0x143) {
            soundStop(self->playing);
            self->playing = 0;
        } else {
            soundSetVolume(self->playing, volume);
        }
    }
}

}
