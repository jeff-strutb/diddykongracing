/* greyPuff.cpp: a puff of six grey flakes that fly apart, grow and slow down for half a second. */
#include "ds.h"

extern "C" {
#include "nitro.h"
#include "random.h"
#include "worldobject.h"

#define PUFF_FLAKES 6
#define PUFF_SIZE 0x4000
#define PUFF_MOST 0x2000
#define GREY(x) ((x) << 10 | ((x) << 5 | (x)))

struct GreyPuff : Emitter {
    u8 begun;                                   /* C8 */
    u8 padC9[3];
    Vec push;                                   /* CC: added to the place of each new flake */
};

void vecZero(Vec *v);
void particlesGrow(void *self, u16 i, fx32 by);
void particlesFade(void *self, u16 i);

/* @implements main:020428C8 ds greyPuffStart */
void greyPuffStart(GreyPuff *self) {
    particlesCreate(self, 0x1B6, PUFF_FLAKES);
    particlesSetScale(self, 0x4000);
    particlesSetTexture(self, assetGet(0x9EE));
    solidObjectSetBox(self, &self->pos, PUFF_SIZE, PUFF_SIZE, PUFF_SIZE);
    self->begun = FALSE;
}

/* @implements main:02042914 ds greyPuffUpdate */
void greyPuffUpdate(GreyPuff *self) {
    self->moveAll();
    solidObjectSetBox(self, &self->pos, PUFF_SIZE, PUFF_SIZE, PUFF_SIZE);
    if (self->count == 0 && self->begun)
        objectKill(self);
}

/* @implements main:02042950 ds greyPuffBegin */
void greyPuffBegin(GreyPuff *self, const Vec *push) {
    particlesEmit(self, PUFF_FLAKES);
    if (!push) {
        vecZero(&self->push);
    } else {
        self->push.x = push->x;
        self->push.y = push->y;
        self->push.z = push->z;
    }
    self->begun = TRUE;
}

/* @implements main:0204298C ds greyPuffSpawn */
void greyPuffSpawn(GreyPuff *self, u16 i) {
    u8 grey;

    particlesSetOffsetIn(self, i, 0x99A);
    particlesSetVelocityIn(self, i, 0x52);
    self->offset[i].x += self->push.x;
    self->offset[i].y += self->push.y;
    self->offset[i].z += self->push.z;
    self->life[i] = 31;
    self->sizes[i] = 0xCCD;
    grey = randomBelow(&gRandom, 10) + 20;
    self->colour[i] = GREY(grey);
}

/* @implements main:02042A40 ds greyPuffMove */
void greyPuffMove(GreyPuff *self, u16 i) {
    Vec16 *speed;

    particlesMoveOffset(self, i);
    particlesGrow(self, i, 0x10CD);
    if (self->sizes[i] > PUFF_MOST)
        self->sizes[i] = PUFF_MOST;
    speed = &self->speed[i];
    speed->x = FX_MulFunc(speed->x, 0xFD7);
    speed->z = FX_MulFunc(speed->z, 0xFD7);
    particlesFade(self, i);
    if (self->life[i] == 1)
        particlesKill(self, i);
}

/* @implements main:02042AB4 ds greyPuffDestroy */
GreyPuff *greyPuffDestroy(GreyPuff *self) {
    particlesDestroyBase(self);
    return self;
}

/* @implements main:02042AC0 ds greyPuffDelete */
GreyPuff *greyPuffDelete(GreyPuff *self) {
    particlesDestroyBase(self);
    objectFree(self);
    return self;
}

}
