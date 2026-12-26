/* shockgate.cpp: a gate of force that hums the louder the nearer one is. The plane steered here that flies into it is
   thrown round, smokes, and the screen turns white and comes back slowly. */
#include "ds.h"
extern "C" {
#include "nitro.h"
}
#include "racerbase.h"
#include "gamescene.h"

extern "C" {

#define KIND_PLANE 2
#define SOUND_HUM 0x46
#define SHAKE 0x19A

/* the model with its walls */
typedef struct {
    u8 pad000[0x13E];
    u8 wasHit;                                  /* 13E */
    u8 pad13F;
    u8 lastHit[0x38];                           /* 140 */
    Racer *rider;                               /* 178: who hit it last */
    s32 riders[3];
} GateMesh;                                     /* 188 */

typedef struct { u8 pad00[0x14]; fx32 heading; fx32 scale; s32 isLoud; } GateSetup;

struct ShockGate {
    const void *vt;                             /* 000 */
    u8 pad004[0x10];
    GateSetup *setup;                           /* 014 */
    u8 pad018[8];
    Vec pos;                                    /* 020 */
    Vec scale;                                  /* 02C */
    Vec rot;                                    /* 038 */
    u8 flags, range;                            /* 044 */
    u8 order;                                   /* 046: place in the list of objects */
    u8 pad047;
    const void *vtDrawable;                     /* 048 */
    u8 pad04C[0x108];
    Mtx43 matrix;                               /* 154 */
    GateMesh mesh;                              /* 184 */
    s32 sound;                                  /* 30C: 0 none */
    s32 wait;                                   /* 310: frames since the last shock */
    u8 isLoud;                                  /* 314: also heard at once after a shock */
};

extern u8 vtShockGate[], vtShockGatePart[];
extern s32 gVehicle;                          /* what is driven in this race */
extern Racer *gRacers[8];

s32 playersGetLocal(void);
void placedSetScale(void *self, fx32 x, fx32 y, fx32 z);
void placedGetMtx(void *self, Mtx43 *matrix);
void solidObjectDestroy2(void *self);
void solidObjectSetBox(void *self, Vec *middle, fx32 x, fx32 y, fx32 z);
void hitMeshLoad(GateMesh *self, s32 model);
void hitMeshDestroy(GateMesh *self);
void hitMeshPlace(GateMesh *self, Vec *scale, Vec *rot, Vec *pos);
void objectFree(void *p);
void hoverTurnAround(Racer *self);
void gameSceneFadeInMain(GameScene *self, BOOL white);

static inline void *gateLastHit(GateMesh *self) { return self->wasHit ? self->lastHit : NULL; }

/* @implements main:0205E010 ds shockGateDestroy */
ShockGate *shockGateDestroy(ShockGate *self)
{
    self->vt = vtShockGate;
    self->vtDrawable = vtShockGatePart;
    hitMeshDestroy(&self->mesh);
    solidObjectDestroy2(self);
    return self;
}

/* @implements main:0205E038 ds shockGateDelete */
ShockGate *shockGateDelete(ShockGate *self)
{
    self->vt = vtShockGate;
    self->vtDrawable = vtShockGatePart;
    hitMeshDestroy(&self->mesh);
    solidObjectDestroy2(self);
    objectFree(self);
    return self;
}

/* @implements main:0205E068 ds shockGateStart */
void shockGateStart(ShockGate *self)
{
    self->order = 3;
    hitMeshLoad(&self->mesh, 0x1418);
    self->rot.y = self->setup->heading;
    placedSetScale(self, self->setup->scale, self->setup->scale, self->setup->scale);
    self->isLoud = self->setup->isLoud ? TRUE : FALSE;
    self->sound = 0;
    self->wait = 15;
    Vec middle = self->pos;
    solidObjectSetBox(self, &middle, 0x4000, 0x3000, 0x4000);
    placedGetMtx(self, &self->matrix);
}

/* @implements main:0205E0EC ds shockGateTestHit */
void shockGateTestHit(ShockGate *self)
{
    if (gateLastHit(&self->mesh) != NULL && self->wait > 10) {
        Racer *rider = self->mesh.rider;
        Racer *own = gRacers[playersGetLocal()];
        GameScene *scene;

        if (rider != NULL && rider == own && rider->hurtWait <= 0 && !rider->inChute && gVehicle == KIND_PLANE) {
            rider->hits |= HIT_SPIN_KEEP;
            hoverTurnAround(rider);
            rumbleStartHard(SHAKE, 1);
            scene = (GameScene *) gScene;
            scene->fadeStep = 270;
            gameSceneFadeInMain(scene, TRUE);
            self->wait = 0;
        }
    }
}

/* @implements main:0205E18C ds shockGateHum
   for 15 frames after a shock the hum is as loud as can be, unless it is a loud one, which goes by the distance even
   then; an ordinary one is silent afterwards */
void shockGateHum(ShockGate *self)
{
    fx32 volume = 0;
    fx32 most;

    self->wait++;
    if (self->wait < 15)
        most = FX_ONE;
    else
        most = self->isLoud ? 0x666 : 0;
    if (self->wait < 15 || self->isLoud)
        volume = soundGetVolumeAt(most, &self->pos, &gCameras->view->ear, 0xE1000, 18);
    if (volume > 0x143) {
        if (self->sound == 0)
            self->sound = soundPlaySimple(SOUND_HUM, volume, 2, 0);
        else
            soundSetVolume(self->sound, volume);
    } else if (soundIsPlaying(self->sound)) {
        soundStop(self->sound);
        self->sound = 0;
    }
}

/* @implements main:0205E23C ds shockGateUpdate */
void shockGateUpdate(ShockGate *self)
{
    shockGateHum(self);
    shockGateTestHit(self);
    hitMeshPlace(&self->mesh, &self->scale, &self->rot, &self->pos);
    self->mesh.wasHit = FALSE;
}

/* @implements main:0205E26C ds shockGateDraw
   it is not to be seen */
void shockGateDraw(ShockGate *self, void *view)
{
}

/* @implements main:0205E270 ds shockGatePartDraw
   the same, called through the drawable part, 0x48 bytes into the object */
asm void shockGatePartDraw(void)
{
    push {r2}
    ldr r2, =0xFFFFFFB8
    add r0, r2, r0
    pop {r2}
    mov r12, r2
    ldr r2, =shockGateDraw
    push {r2}
    mov r2, r12
    pop {pc}
}

}
