/* fountain.cpp: a fountain: a hundred drops that shoot up out of one point, fall, and begin again when they are below it. */
#include "ds.h"

extern "C" {
#include "nitro.h"
#include "worldobject.h"

#define FOUNTAIN_DROPS 100
#define DROP_FALLS -0x21

struct Fountain : Emitter {
    s32 cleared;                                    /* C8: nothing reads it */
};

extern void particlesUpdate(Fountain *self);
extern void particlesDraw(void);

/* @implements ov0:020E8934 ds fountainStart */
void fountainStart(Fountain *self)
{
    particlesCreate(self, EMIT_OFFSET | EMIT_SPEED | EMIT_DEAD, FOUNTAIN_DROPS);
    particlesSetScale(self, 0x666);
    particlesSetTexture(self, assetGet(0x8DA));
    solidObjectSetBox(self, &self->pos, 0x3000, 0x5000, 0x3000);
    self->cleared = 0;
}

/* @implements ov0:020E8980 ds fountainUpdate */
void fountainUpdate(Fountain *self)
{
    particlesUpdate(self);
}

/* @implements ov0:020E8988 ds fountainSpawn */
void fountainSpawn(Fountain *self, u16 i)
{
    particlesSetOffset(self, i, 0, 0, 0);
    particlesSetSpread(self, i, 0x1EC, 0xCD, 0x29);
}

/* @implements ov0:020E89AC ds fountainMove */
void fountainMove(Fountain *self, u16 i)
{
    particlesAddRise(self, i, DROP_FALLS);
    particlesMoveOffset(self, i);
    if (self->offset[i].y < 0)
        self->spawn(i);
}

/* @implements ov0:020E89E4 ds fountainDestroy */
Fountain *fountainDestroy(Fountain *self)
{
    particlesDestroyBase(self);
    return self;
}

/* @implements ov0:020E89F0 ds fountainDelete */
Fountain *fountainDelete(Fountain *self)
{
    particlesDestroyBase(self);
    objectFree(self);
    return self;
}

/* @implements ov0:020E8A04 ds fountainPartDraw
   from the part at 0x48 to the whole: the compiler's step */
asm void fountainPartDraw(void)
{
    push {r2}
    ldr r2, =0xFFFFFFB8
    add r0, r2, r0
    pop {r2}
    mov r12, r2
    ldr r2, =particlesDraw
    push {r2}
    mov r2, r12
    pop {pc}
}

}
