/* floatprop.cpp: a flat picture that keeps to the ground or the water below it: every twelve frames it looks how high
   that is and then goes there slowly. The rest it has from the flat things of flatprop.cpp. */
#include "actor.h"

#define FLOAT_LOOKS 12                          /* frames from one look to the next */

struct FloatProp : Solid {
    Billboard picture;                          /* 78 */
    u8 hasFrames;                               /* 90 */
    TextureAnim frames;                         /* 94 */
    s16 frame;                                  /* A0 */
    s16 age;                                    /* A2 */
    fx32 height;                                /* A4: where it goes to */
};

extern "C" {

extern void *gTrack;                        /* the ground */

fx32 trackPartsGetWater(void *ground, fx32 x, fx32 z, fx32 none, fx32 below);
void flatPropStart(FloatProp *self);
void *flatPropDestroyBase(FloatProp *self);
void flatPropDraw(FloatProp *self, void *view);
void solidObjectGetAreas(void);

/* @implements ov0:020E77A4 ds floatPropStart
   they do not all look in the same frame */
void floatPropStart(FloatProp *self)
{
    flatPropStart(self);
    self->age = remainderS32(self->id, FLOAT_LOOKS);
}

/* @implements ov0:020E77BC ds floatPropUpdate */
void floatPropUpdate(FloatProp *self)
{
    self->age++;
    if (self->age >= FLOAT_LOOKS) {
        self->age -= FLOAT_LOOKS;
        fx32 below = FX_MUL(self->picture.height, 0x59A);
        self->height = trackPartsGetWater(gTrack, self->pos.x, self->pos.z, 0, 0x7FFFFFFF) - below;
    }
    self->pos.y = fxStep(self->pos.y, self->height, 0x21);
}

/* @implements ov0:020E7830 ds floatPropDestroy */
FloatProp *floatPropDestroy(FloatProp *self)
{
    flatPropDestroyBase(self);
    return self;
}

/* @implements ov0:020E783C ds floatPropDelete */
FloatProp *floatPropDelete(FloatProp *self)
{
    flatPropDestroyBase(self);
    objectFree(self);
    return self;
}

/* @implements ov0:020E7850 ds drawnPartGetAreas
   from the part at 0x48 to the whole: the compiler's step, the same one for all drawn things of the races */
asm void drawnPartGetAreas(void)
{
    push {r2}
    ldr r2, =0xFFFFFFB8
    add r0, r2, r0
    pop {r2}
    mov r12, r2
    ldr r2, =solidObjectGetAreas
    push {r2}
    mov r2, r12
    pop {pc}
}

/* @implements ov0:020E786C ds floatPropPartDraw */
asm void floatPropPartDraw(void)
{
    push {r2}
    ldr r2, =0xFFFFFFB8
    add r0, r2, r0
    pop {r2}
    mov r12, r2
    ldr r2, =flatPropDraw
    push {r2}
    mov r2, r12
    pop {pc}
}

}
