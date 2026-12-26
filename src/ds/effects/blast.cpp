/* blast.cpp: an explosion: a picture with four frames that grows, and three waves of pieces that all fly the same few
   ways out of its middle. */
#include "particles.h"

struct Blast : Particles {
    Billboard picture;                          /* C8 */
    TextureAnim frames;                         /* E0 */
    s32 ticks;                                  /* EC */
    s32 frame;                                  /* F0: -1 the picture is over */
    s32 wayCount;                               /* F4: fewer from far away */
    Vec way[7];                                 /* F8 */
};

extern u8 vtBlast[], vtBlastPart[];

extern "C" {

/* @implements main:02022ADC ds blastStart */
void blastStart(Blast *self)
{
    Texture texture;
    s32 i;

    billboardLoad(&self->picture, assetGet(0x117C), 4);
    texFlipInit(&self->frames, assetGet(0x117D), 0);
    texFlipSetFrame(&self->frames, &texture, 0);
    self->scale.x = 0x74CD;
    self->wayCount = fxClamp(FX_MulFunc(7, drawBudgetPayObject(&gCameras->detail, &self->pos, self->id, 0x7FFFFFFF) + 0x333),
                                   1, 7);
    particlesCreate(self, PARTICLE_POS | PARTICLE_VELOCITY | PARTICLE_SIZE | PARTICLE_DEAD | PARTICLE_LIFE,
                    self->wayCount * 3);
    for (i = 0; i < self->wayCount; i++) {
        self->way[i].x = actorRand(0x666) - 0x333;
        self->way[i].y = actorRand(0x1000);
        self->way[i].z = actorRand(0x666) - 0x333;
    }
    particlesSetTexture(self, assetGet(0x9EE));
    particlesSetColour(self, 0x7FFF);
    solidObjectSetBox(self, &self->pos, 0x5000, 0x5000, 0x5000);
    self->ticks = 0;
    self->frame = 0;
}

/* @implements main:02022C6C ds blastUpdate
   a new frame and new pieces in every fourth frame of the game; it is gone when no piece is left */
void blastUpdate(Blast *self)
{
    self->stepAll();
    self->ticks++;
    if ((self->ticks & 3) == 3 && self->frame != -1) {
        self->frame++;
        if (self->frame >= 4)
            self->frame = -1;
    }
    self->scale.x = FX_MulFunc(0x112F, self->scale.x);
    if (self->ticks > 0) {
        if (self->ticks < 12) {
            if ((self->ticks & 3) == 3)
                particlesEmit(self, self->wayCount);
        } else if (self->count == 0) {
            objectKill(self);
        }
    }
}

/* @implements main:02022D04 ds blastDestroy */
Blast *blastDestroy(Blast *self)
{
    *(void **) self = vtBlast;
    self->vtDrawn = vtBlastPart;
    texFlipDestroy(&self->frames);
    particlesDestroyBase(self);
    return self;
}

/* @implements main:02022D2C ds blastDelete */
Blast *blastDelete(Blast *self)
{
    *(void **) self = vtBlast;
    self->vtDrawn = vtBlastPart;
    texFlipDestroy(&self->frames);
    particlesDestroyBase(self);
    objectFree(self);
    return self;
}

/* @implements main:02022D58 ds blastDraw */
void blastDraw(Blast *self, u8 *view)
{
    particlesDraw(self, view);
    if (self->frame != -1) {
        GXDLInfo list;
        Texture texture;
        fx32 width, height;

        drawListBegin(&list);
        texFlipSetFrame(&self->frames, &texture, self->frame);
        width = FX_MulFunc(self->scale.x, self->picture.width);
        height = FX_MulFunc(self->scale.x, self->picture.height);
        billboardDraw(view + 0xC, &list, &self->pos, width, height, self->picture.colour, &texture);
        drawListEnd(&list);
    }
}

/* @implements main:02022DCC ds blastSpawn */
void blastSpawn(Blast *self, u16 i)
{
    Vec *way;

    particlesSetPos(self, i, self->pos.x, self->pos.y, self->pos.z);
    way = &self->way[remainderS32(i, self->wayCount)];
    particlesSetVelocity(self, i, way->x, way->y, way->z);
    self->life[i] = 31;
    self->size[i] = 0xBD7;
}

/* @implements main:02022E30 ds blastStep */
void blastStep(Blast *self, u16 i)
{
    s32 life;

    particlesAddRise(self, i, -0x52);
    particlesMove(self, i);
    particlesGrow(self, i, 0x119A);
    life = self->life[i] - 1;
    if (life <= 1)
        particlesKill(self, i);
    else
        self->life[i] = life;
    particlesFade(self, i);
}

/* @implements main:02022E78 ds blastDrawFromList
   from the drawn part to the whole */
asm void blastDrawFromList(void)
{
    push {r2}
    ldr r2, =0xFFFFFFB8
    add r0, r2, r0
    pop {r2}
    mov r12, r2
    ldr r2, =blastDraw
    push {r2}
    mov r2, r12
    pop {pc}
}

}
