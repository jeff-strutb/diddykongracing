/* shield.cpp: the shell round a racer: four shields and three magnets. It grows to its full size, stays while it is
   placed anew in every frame, and shrinks when it is told to end. */
#include "ds.h"
#include "courseobject.h"

enum { SHIELD_STAYS, SHIELD_GROWS, SHIELD_SHRINKS };

typedef struct Shield Shield;
struct Shield : CourseObject {
    Model model;                                /* 78 */
    Mtx43 mtx;                                  /* 9C */
    fx32 spin;                                  /* CC */
    fx32 rate;                                  /* D0: what it grows or shrinks by in a frame */
    fx32 size;                                  /* D4: the full one */
    fx32 share;                                 /* D8: of the full size */
    s32 sound;                                  /* DC */
    _Bool isAlive;                              /* E0 */
    s32 state;                                  /* E4 */
};

extern "C" {

extern const void *const vtShield[];
extern const void *const vtShieldPart[];
extern const ObjectStep gShieldSteps[3];        /* stays, shrinks, grows */
extern s32 gVehicle;                          /* the vehicle: 2 is the plane */

void *solidObjectInit(void *self);
void modelSetAlpha(Model *m, fx32 alpha);
fx32 fxSinCos(fx32 angle, fx32 *sin);      /* the cosine */
void mtxMoveAlongY(fx32 by, const Mtx43 *m, const Vec *from, Vec *out);

/* @implements main:02032CB0 ds shieldInit */
void *shieldInit(Shield *self) {
    solidObjectInit(self);
    *(const void *const **) self = vtShield;
    self->vtDrawable = vtShieldPart;
    self->spin = 0;
    self->sound = 0;
    self->rate = 0x333;
    self->isAlive = TRUE;
    self->state = SHIELD_GROWS;
    self->share = 0;
    self->size = 0x1CCD;
    return self;
}

/* @implements main:02032D08 ds shieldDestroy */
void *shieldDestroy(Shield *self) {
    *(const void *const **) self = vtShield;
    self->vtDrawable = vtShieldPart;
    soundStop(self->sound);
    modelDestroy(&self->model);
    solidObjectDestroy2(self);
    return self;
}

/* @implements main:02032D38 ds shieldDelete */
void *shieldDelete(Shield *self) {
    *(const void *const **) self = vtShield;
    self->vtDrawable = vtShieldPart;
    soundStop(self->sound);
    modelDestroy(&self->model);
    solidObjectDestroy2(self);
    objectFree(self);
    return self;
}

/* @implements main:02032D70 ds shieldStart */
void shieldStart(Shield *self) {
    objectSetState(self, gShieldSteps[2]);
}

/* @implements main:02032D80 ds shieldUpdate */
void shieldUpdate(Shield *self) {
    (self->*self->step)();
    if (soundIsPlaying(self->sound))
        soundSetVolume(self->sound, FX_MulFunc(soundGetVolumeFrom(FX_ONE, &self->pos, gCameras->listener), self->share));
}

/* @implements main:02032DDC ds shieldShow
   1 to 4 are shields, the last of them fainter on other racers; 5 to 7 are magnets */
void shieldShow(Shield *self, s32 kind, BOOL isLocal) {
    s32 file = -1;
    s32 sound = 0x36;
    fx32 alpha = FX_ONE;
    switch (kind) {
    case 0:
        break;
    case 1:
        file = 0x696;
        break;
    case 2:
        file = 0x697;
        break;
    case 3:
        file = 0x698;
        break;
    case 4:
        file = 0x698;
        sound = 0x37;
        self->rate = 0xCD;
        if (!isLocal)
            alpha = 0x333;
        break;
    case 5:
        file = 0xCAD;
        sound = 0xCC;
        self->rate = 0x333;
        break;
    case 6:
        file = 0xCAE;
        sound = 0xCC;
        self->rate = 0x333;
        break;
    case 7:
        file = 0xCAF;
        sound = 0xCC;
        self->rate = 0x333;
        break;
    }
    modelLoad(&self->model, file);
    modelSetAlpha(&self->model, alpha);
    self->scale.x = 0;
    self->sound = soundPlaySimple(sound, soundGetVolumeFrom(FX_ONE, &self->pos, gCameras->listener), 3, 0);
}

/* @implements main:02032EB0 ds shieldPlace
   round the racer at pos, lying as he does and turning all the time */
void shieldPlace(Shield *self, const Vec *pos, const Vec *rot) {
    Mtx43 turned, lying;
    fx32 sin, cos, scale;
    self->pos.x = pos->x;
    self->pos.y = pos->y;
    self->pos.z = pos->z;
    self->rot.x = rot->x;
    self->rot.y = rot->y;
    self->rot.z = rot->z;
    solidObjectSetBox(self, &self->pos, 0x2800, 0x2800, 0x2800);
    self->spin += 0xA000;
    cos = fxSinCos(self->spin, &sin);
    MTX_RotY43_(&turned, sin, cos);
    mtx43FromAngles(&lying, &self->rot, 3);
    MTX_Concat43(&turned, &lying, &self->mtx);
    scale = self->scale.x;
    if (scale != FX_ONE) {
        self->mtx.m[0][0] = FX_MulFunc(self->mtx.m[0][0], scale);
        self->mtx.m[0][1] = FX_MulFunc(self->mtx.m[0][1], scale);
        self->mtx.m[0][2] = FX_MulFunc(self->mtx.m[0][2], scale);
        self->mtx.m[2][0] = FX_MulFunc(self->mtx.m[2][0], scale);
        self->mtx.m[2][1] = FX_MulFunc(self->mtx.m[2][1], scale);
        self->mtx.m[2][2] = FX_MulFunc(self->mtx.m[2][2], scale);
    }
    mtxMoveAlongY(gVehicle == 2 ? 0x333 : 0x4CD, &self->mtx, &self->pos, (Vec *) self->mtx.m[3]);
}

/* @implements main:02032FC4 ds shieldEnd */
void shieldEnd(Shield *self) {
    self->state = SHIELD_SHRINKS;
    objectSetState(self, gShieldSteps[1]);
}

/* @implements main:02032FDC ds shieldIsAlive */
u8 shieldIsAlive(Shield *self) {
    return self->isAlive;
}

/* @implements main:02032FE4 ds shieldShrinks */
BOOL shieldShrinks(Shield *self) {
    return self->state == SHIELD_SHRINKS;
}

/* @implements main:02032FF4 ds shieldGrows */
BOOL shieldGrows(Shield *self) {
    return self->state == SHIELD_GROWS;
}

/* @implements main:02033004 ds shieldDraw */
void shieldDraw(Shield *self, Camera *cam) {
    GXDLInfo l;
    drawListBegin(&l);
    modelBegin(&self->model, &cam->pos, &self->mtx, &l);
    drawListEnd(&l);
    if (self->list == -1) {
        keptListBegin(self->model.listSize, &self->list, &l);
        modelFinish(&self->model, &l);
        keptListEnd(self->list, &l);
    }
    keptListDraw(self->list);
}

/* @implements main:02033064 ds shieldStepGrow */
void shieldStepGrow(Shield *self) {
    self->share = fxStep(self->share, FX_ONE, self->rate);
    self->scale.x = FX_MulFunc(self->size, self->share);
    if (self->share == FX_ONE) {
        objectSetState(self, gShieldSteps[0]);
        self->state = SHIELD_STAYS;
    }
}

/* @implements main:020330B8 ds shieldStepShrink */
void shieldStepShrink(Shield *self) {
    self->share = fxStep(self->share, 0, self->rate);
    self->scale.x = FX_MulFunc(self->size, self->share);
    if (self->share == 0) {
        self->isAlive = FALSE;
        soundStop(self->sound);
    }
}

/* @implements main:02033100 ds shieldStepStay */
void shieldStepStay(Shield *self) {
}

/* @implements main:02033104 ds shieldDrawThunk
   called with the second table's part of the object */
asm void shieldDrawThunk(void) {
    push {r2}
    ldr r2, =0xFFFFFFB8
    add r0, r2, r0
    pop {r2}
    mov r12, r2
    ldr r2, =shieldDraw
    push {r2}
    mov r2, r12
    pop {pc}
}

}
