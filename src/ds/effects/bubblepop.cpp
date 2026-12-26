/* bubblepop.cpp: the spray of drops when a bubble bursts, with a hiss that dies away. */
#include "ds.h"

extern "C" {
#include "nitro.h"
#include "worldobject.h"

struct BubblePop : Emitter {
    s32 frames;                                 /* C8: since it began */
    s32 sound;                                  /* CC */
    fx32 loudness;                              /* D0 */
};

/* @implements main:02028C80 ds bubblePopStart */
void bubblePopStart(BubblePop *self)
{
    s32 count;

    self->loudness = 0x1000;
    self->sound = soundPlaySimple(0x39, 0x1000, 3, 0);
    soundSetVolume(self->sound, 0);
    count = FX_MulFunc(30, drawBudgetPayObject(&gCameras->detail, &self->pos, self->id, 0x7FFFFFFF));
    if (count == 0) {
        objectKill(self);
        return;
    }
    particlesCreate(self, EMIT_OFFSET | EMIT_SPEED | EMIT_DEAD, count);
    particlesSetScale(self, 0x333);
    particlesSetTexture(self, assetGet(0xFEB));
    solidObjectSetBox(self, &self->pos, 0x2000, 0x2000, 0x2000);
    self->frames = 0;
    self->plain = 1;
}

/* @implements main:02028D24 ds bubblePopUpdate */
void bubblePopUpdate(BubblePop *self)
{
    soundSetVolume(self->sound, FX_MulFunc(self->loudness, soundGetVolumeFrom(0xC00, &self->pos, gCameras->camera)));
    self->loudness -= 0x66;
    self->frames++;
    self->moveAll();
    if (self->frames <= 30)
        particlesEmit(self, 8);
    if (self->frames > 40) {
        soundStop(self->sound);
        objectKill(self);
    }
}

/* @implements main:02028DD8 ds bubblePopDestroy */
BubblePop *bubblePopDestroy(BubblePop *self)
{
    particlesDestroyBase(self);
    return self;
}

/* @implements main:02028DE4 ds bubblePopDelete */
BubblePop *bubblePopDelete(BubblePop *self)
{
    particlesDestroyBase(self);
    objectFree(self);
    return self;
}

}
