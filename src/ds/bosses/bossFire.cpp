/* bossFire.cpp: the fire a boss leaves on the course. It slides out from under him, grows until it lies still, burns for
   500 frames and shrinks away. */
#include "ds.h"
#include "racecontrol.h"

extern "C" {
#include "nitro.h"
#include "worldobject.h"
#include "tapobject.h"

typedef struct { const void *filter; s16 max, count; fx64c nearest; u8 hit[0x38]; } FireHits;           /* 48 */
typedef struct { u8 pad00[0x20]; ObjectBody *other; } FireContact;

struct BossFire : VisibleObject {
    u8 pad78[8];
    void *material;                             /* 80 */
    fx32 width, height;                         /* 84 */
    u8 pad8C[0x18];
    u8 burns;                                   /* A4 */
    s32 size;                                   /* A8: 0 to 1; while it lies, the frames */
    Vec velocity;                               /* AC */
    FireHits ground;                            /* B8 */
    ObjectBody body;                            /* 100 */
    TapFlip flip;                               /* 144 */
    u16 frame;                                  /* 150 */
};

#define FIRE_SMALL 0x19A

enum { FIRE_GONE, FIRE_SHRINK, FIRE_LIE, FIRE_SLIDE, FIRE_GONE_HIT, FIRE_NEW };

extern const void *vtBossFire[], *vtBossFirePart[];
extern const ObjectState gBossFireStates[6];
extern Racer *gRacers[8];

extern void *spriteObjectDestroy2(void *self);
extern void spriteObjectSetAsset(void *self, s32 asset);               /* its picture */
extern s32 texFlipFrames(TapFlip *flip);                        /* how many pictures */
extern void rumbleStartHard(fx32 strength, s32 a);                /* the picture shakes */
extern BOOL freezeIsOn(void);                                /* the game stands still */
extern u32 surfaceForArenaCoin(u32 surface);
extern u32 surfaceForMissile(u32 surface);
extern void surfaceHitsInit(void *hits, s16 max, void *filter);
extern BOOL areaTreeHitBallLine(void *ground, const Vec *from, const Vec *to, fx32 radius, void *hits);
extern void vecZero(Vec *v);                              /* zero */
extern void vecScale(fx32 by, const Vec *v, Vec *out);
extern void vecMultAdd64(fx64c t, const Vec *way, const Vec *from, Vec *out);
extern void penPlaneStun(Racer *racer);                    /* penPlaneStun */

void bossFireStartBody(BossFire *self);

/* @implements ov3:020EE554 ds bossFireDestroy */
BossFire *bossFireDestroy(BossFire *self)
{
    *(const void **) self = vtBossFire;
    self->vtDrawable = vtBossFirePart;
    texFlipDestroy(&self->flip);
    spriteObjectDestroy2(self);
    return self;
}

/* @implements ov3:020EE57C ds bossFireDelete */
BossFire *bossFireDelete(BossFire *self)
{
    *(const void **) self = vtBossFire;
    self->vtDrawable = vtBossFirePart;
    texFlipDestroy(&self->flip);
    spriteObjectDestroy2(self);
    objectFree(self);
    return self;
}

/* @implements ov3:020EE5AC ds bossFireStart */
void bossFireStart(BossFire *self)
{
    texFlipInit(&self->flip, assetGet(0x11A2), 0);
    vecSet(&self->scale, FIRE_SMALL, FIRE_SMALL, FIRE_SMALL);
    soundSetPitch(soundPlaySimple(0x25, soundGetVolumeFrom(0x1000, &self->pos, gCameras->camera), 3, 0), -0x800);
    surfaceHitsInit(&self->ground, 1, (void *) surfaceForArenaCoin);
    bossFireStartBody(self);
    spriteObjectSetAsset(self, 0x1199);
    self->frame = 0;
    objectSetState(self, gBossFireStates[FIRE_NEW]);
}

/* @implements ov3:020EE63C ds bossFireStartBody */
void bossFireStartBody(BossFire *self)
{
    objectSetBody(self, &self->body, 0x1A, 0x4CD);
    bodyStandAt(&self->body, &self->pos, -0x333);
    colliderSetKind(&self->body, 4);
    colliderSetKind(&self->body, 7);
    colliderSetKind(&self->body, 0xB);
    BODY_FLAGS(&self->body) |= 2;
    self->burns = 1;
    colliderListAdd(gColliders, &self->body);
}

/* @implements ov3:020EE6CC ds bossFireUpdate */
void bossFireUpdate(BossFire *self)
{
    (self->*self->state)();
}

/* @implements ov3:020EE6EC ds bossFireHit
   the player's racer is burnt; an airplane loses its way as well */
void bossFireHit(BossFire *self, FireContact *contact)
{
    s32 player = contact->other->id;

    if (player == playersGetLocal()) {
        gRacers[0]->hits |= 0x40;
        if (gRacers[playersGetLocal()]->kind == KIND_PEN_PLANE) {
            penPlaneStun(gRacers[playersGetLocal()]);
            rumbleStartHard(0x19A, 1);
        }
        BODY_FLAGS(&self->body) |= 1;
        soundPlaySimple(0x25, 0x1000, 3, 0);
        objectSetState(self, gBossFireStates[FIRE_GONE_HIT]);
    }
}

/* @implements ov3:020EE764 ds bossFireThrow
   away from where its boss looks */
void bossFireThrow(BossFire *self, const Vec *way)
{
    vecScale(-0x8A4, way, &self->velocity);
    objectSetState(self, gBossFireStates[FIRE_SLIDE]);
}

/* @implements ov3:020EE788 ds bossFireStateNew */
void bossFireStateNew(BossFire *self)
{
}

/* @implements ov3:020EE78C ds bossFireStateSlide
   What it runs into stops it. The line's hits are gathered in self->ground, but the place is reckoned with the distance
   in the local ones, which stays the one they begin with. */
void bossFireStateSlide(BossFire *self)
{
    FireHits hits;
    Vec from, to, way;

    if (objectIsNewState(self))
        self->size = FIRE_SMALL;
    objectCopyVec(&self->body.from, &self->pos);
    vecSet(&from, self->pos.x, self->pos.y, self->pos.z);
    self->size += 0x333;
    if (self->size > 0x1000)
        self->size = 0x1000;
    vecSet(&self->scale, self->size, self->size, self->size);
    self->body.radius = FX_MulFunc(self->size, 0xB33);
    VEC_Add(&self->pos, &self->velocity, &to);
    surfaceHitsInit(&hits, 1, (void *) surfaceForMissile);
    if (areaTreeHitBallLine(gGround->ground, &from, &to, 0x333, &self->ground)) {
        VEC_Subtract(&to, &from, &way);
        vecMultAdd64(hits.nearest, &way, &from, &self->pos);
        vecZero(&self->velocity);
    } else {
        vecSet(&self->pos, to.x, to.y, to.z);
    }
    vecScale(0xE66, &self->velocity, &self->velocity);
    solidObjectSetBox(self, &self->pos, self->width, self->width, self->width);
    objectCopyVec(&self->body.to, &self->pos);
    if (self->velocity.x < 5 && self->velocity.y < 5 && self->velocity.z < 5 && self->size == 0x1000)
        objectSetState(self, gBossFireStates[FIRE_LIE]);
}

/* @implements ov3:020EE8F4 ds bossFireStateLie */
void bossFireStateLie(BossFire *self)
{
    if (objectIsNewState(self))
        self->size = 0;
    self->size++;
    if (self->size > 500)
        objectSetState(self, gBossFireStates[FIRE_SHRINK]);
}

/* @implements ov3:020EE934 ds bossFireStateShrink
   below half its size it burns nobody */
void bossFireStateShrink(BossFire *self)
{
    if (objectIsNewState(self))
        self->size = 0x1000;
    self->size -= 0x29;
    if (self->burns && self->size < 0x800) {
        self->burns = 0;
        BODY_FLAGS(&self->body) |= 1;
    }
    if (self->size < FIRE_SMALL) {
        self->size = FIRE_SMALL;
        objectSetState(self, gBossFireStates[FIRE_GONE]);
    }
    vecSet(&self->scale, self->size, self->size, self->size);
    self->body.radius = FX_MulFunc(self->size, 0xB33);
}

/* @implements ov3:020EE9CC ds bossFireStateGone */
void bossFireStateGone(BossFire *self)
{
    colliderListTake(gColliders, &self->body);
    objectKill(self);
}

/* @implements ov3:020EE9EC ds bossFireDraw */
void bossFireDraw(BossFire *self, u8 *view)
{
    GXDLInfo list;
    ObjectLight picture;
    fx32 width, height;
    BOOL scaled = FALSE;

    drawListBegin(&list);
    if (self->scale.x != 0x1000 || self->scale.y != 0x1000) {
        width = self->width;
        height = self->height;
        self->width = self->width * self->scale.x >> 12;
        self->height = self->height * self->scale.y >> 12;
        scaled = TRUE;
    }
    if (!freezeIsOn()) {
        u32 count = texFlipFrames(&self->flip);

        self->frame++;
        if (self->frame > count - 1)
            self->frame = 0;
    }
    texFlipSetFrame(&self->flip, &picture, self->frame);
    billboardDraw(view + 0xC, &list, &self->pos, self->width, self->height, 0, &picture);
    if (scaled) {
        self->width = width;
        self->height = height;
    }
    drawListEnd(&list);
}

/* @implements ov3:020EEAAC ds bossFireDrawPart
   the drawing through its second table: self is 0x48 further there */
asm void bossFireDrawPart(void)
{
    push {r2}
    ldr r2, =0xFFFFFFB8
    add r0, r2, r0
    pop {r2}
    mov r12, r2
    ldr r2, =bossFireDraw
    push {r2}
    mov r2, r12
    pop {pc}
}

}
