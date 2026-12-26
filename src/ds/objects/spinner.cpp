/* spinner.cpp: the things on the island that turn to and fro. A racer who runs into one makes it swing, and so does the
   stylus when it rubs it; most of them give a coin for ten strokes, after which they need a while. */
#include "ds.h"
#include "courseobject.h"

typedef struct Spinner Spinner;
struct Spinner : CourseObject {
    virtual void v34();
    virtual void draw(Camera *cam);             /* +38 */
    virtual void v3C(); virtual void v40();
    virtual void tapped();                      /* +44 */
    virtual void allowTap(BOOL allow);          /* +48 */
    virtual void swing();                       /* +4C */
    u8 pad078[0x178];
    fx32 tapRange;                              /* 1F0 */
    u8 pad1F4[0x1C];
    fx32 iconHeight;                            /* 210 */
    u8 pad214[0x20];
    u32 drawFlags;                              /* 234: how the picture is drawn */
    u8 pad238[0x14];
    fx32 sin, cos;                              /* 24C: of the angle it stands at */
    u8 pad254[8];
    void *material;                             /* 25C: of the shadow */
    Collider collider;                          /* 260 */
    u8 pad2A4[4];
    u16 phase;                                  /* 2A8: of the swing, 65536 to and fro once */
    u16 swingSize;                              /* 2AA */
    s32 stylusX, stylusY;                       /* 2AC: where the rubbing began */
    fx32 lastAngle;                             /* 2B4 */
    u16 strokes;                                /* 2B8 */
    u16 coinWait;                               /* 2BA: frames until it can give a coin again */
    s32 sound;                                  /* 2BC */
    u16 soundWait;                              /* 2C0 */
    u8 isRubbed;                                /* 2C2 */

    void spinnerStepStand();
    void spinnerStepRub();
};

typedef struct { u8 pad000[0x69D]; u8 somethingIsRubbed; } Race;

/* The steps it is put into or compared with, one constant for each place that names one. To swing is a virtual function. */
typedef void (Spinner::*SpinnerStep)();
static inline SpinnerStep spinnerGetStep(Spinner *self) { return (SpinnerStep) self->step; }
extern const SpinnerStep spinnerRubbedStand, spinnerSwungStand, spinnerBlastSwing, spinnerHitSwing, spinnerIsRubbing,
    spinnerTappedRub, spinnerStartStand;
const SpinnerStep spinnerTappedRub = &Spinner::spinnerStepRub;
const SpinnerStep spinnerIsRubbing = &Spinner::spinnerStepRub;
const SpinnerStep spinnerHitSwing = &Spinner::swing;
const SpinnerStep spinnerBlastSwing = &Spinner::swing;
const SpinnerStep spinnerSwungStand = &Spinner::spinnerStepStand;
const SpinnerStep spinnerRubbedStand = &Spinner::spinnerStepStand;
const SpinnerStep spinnerStartStand = &Spinner::spinnerStepStand;

extern "C" {

extern Race *gScene;

void touchObjectStart(Spinner *self);
BOOL touchObjectCheck(Spinner *self, BOOL hide);
void *touchPictureDestroy2(Spinner *self);
void touchPictureUpdate(Spinner *self);
void touchPictureDraw(Spinner *self, Camera *cam);
void touchPictureSetAsset(Spinner *self, s32 model, s32 x);
void objectSetBody2(void *self, Collider *c, s32 kind, fx32 radius, fx32 height);
BOOL touchIsDown(void);                       /* the stylus is down */
BOOL touchIsPressed(void);                       /* it has just come down */
void touchGetPlace(s32 *x, s32 *y);
void thrownCoinSetSpeed(CourseObject *coin, fx32 x, fx32 z);
BOOL sceneIsWorld(s32 track);
BOOL gameGetEar(Vec *racer);
BOOL freezeIsOn(void);

void spinnerThrowBits(Spinner *self);
BOOL spinnerHasCoin(Spinner *self);
void spinnerSetAngle(Spinner *self, fx32 angle);

/* @implements main:020332D8 ds spinnerStart */
void spinnerStart(Spinner *self) {
    fx32 radius = 0x19A;
    s16 anim = -1;
    s16 texture = -1;
    fx32 height = 0x3000;
    s32 model = -1;
    Vec from;
    switch (self->kind) {
    case 0x8D:
        model = 0x385;
        anim = 0x7BF;
        texture = 0xB9D;
        break;
    case 0x8C:
        model = 0x38B;
        anim = 0x7BD;
        texture = 0xB9D;
        break;
    case 0x87:
        model = 0x605;
        anim = 0x815;
        texture = 0xB9D;
        break;
    case 0xA8:
        model = 0x38D;
        anim = 0x7BE;
        texture = 0xB9D;
        break;
    case 0x8F:
        model = 0x38A;
        anim = 0x7C0;
        texture = 0x79E;
        break;
    case 0xA9:
        model = 0x38C;
        anim = 0x802;
        texture = 0xB9D;
        break;
    case 0xAA:
        model = 0x38F;
        anim = 0x803;
        texture = 0xB9D;
        break;
    case 0xAB:
        model = 0x390;
        anim = 0x804;
        texture = 0xB9D;
        break;
    case 0xAC:
        model = 0x391;
        anim = 0x805;
        texture = 0x79E;
        break;
    case 0x91:
        model = 0x44C;
        anim = 0x811;
        texture = 0x79E;
        break;
    case 0xB5:
        model = 0x476;
        anim = 0x813;
        texture = 0x814;
        break;
    case 0x90:
        model = 0x392;
        anim = 0x806;
        texture = 0x79E;
        break;
    case 0xB0:
        model = 0x603;
        anim = 0x805;
        texture = 0x79E;
        break;
    case 0x3F:
        model = 0x604;
        break;
    case 0x86:
        model = 0x61A;
        anim = 0x808;
        texture = 0x80F;
        radius = 0x1000;
        height = 0x4000;
        break;
    case 0xB1:
        model = 0xFC9;
        anim = 0x7BF;
        texture = 0xB9D;
        break;
    }
    touchPictureSetAsset(self, model, 8);
    if (sceneIsWorld(gLevel)) {
        touchObjectStart(self);
        self->iconHeight = 0x800;
        self->tapRange = 0x64000;
    } else {
        self->allowTap(FALSE);
    }
    self->drawFlags = 24;
    if (anim != -1 && texture != -1)
        mapAdd(self, anim, texture, 0, 0);
    vecSet(&from, self->pos.x, self->pos.y, self->pos.z);
    from.y += 0x333;
    if (areaTreeFindGround(gGround->ground, &from, &from, NULL, NULL, NULL))
        self->pos.y = from.y;
    if (self->kind == 0xB5)
        self->pos.y -= 0x1EC;
    Vec centre = self->pos;
    centre.y += 0x7800;
    solidObjectSetBox(self, &centre, 0x5000, 0xF000, 0x5000);
    objectSetBody2(self, &self->collider, 11, radius, height);
    colliderSetKind(&self->collider, 7);
    colliderSetKind(&self->collider, 0x15);
    self->collider.flags &= ~COLLIDER_ON;
    self->collider.weight = 0x3000;
    colliderPlace(&self->collider, &self->pos);
    colliderListAdd(gColliders, &self->collider);
    self->material = textureUse(0x3DF99785, 0);
    objectSetState(self, (ObjectStep) spinnerStartStand);
}

/* @implements main:020335B0 ds spinnerTapped
   the rubbing begins, unless another thing is being rubbed */
void spinnerTapped(Spinner *self) {
    if (!freezeIsOn() && sceneIsWorld(gLevel) && touchIsPressed() && !gScene->somethingIsRubbed) {
        gScene->somethingIsRubbed = TRUE;
        self->allowTap(FALSE);
        self->isRubbed = TRUE;
        objectSetState(self, (ObjectStep) spinnerTappedRub);
    }
}

/* @implements main:02033610 ds spinnerUpdate */
void spinnerUpdate(Spinner *self) {
    touchPictureUpdate(self);
    if (self->isRubbed && spinnerGetStep(self) != spinnerIsRubbing) {
        self->allowTap(TRUE);
        gScene->somethingIsRubbed = FALSE;
    }
    if (self->coinWait)
        self->coinWait--;
    if (self->soundWait)
        self->soundWait--;
}

/* @implements main:020336AC ds spinnerDestroy */
void *spinnerDestroy(Spinner *self) {
    touchPictureDestroy2(self);
    return self;
}

/* @implements main:020336B8 ds spinnerDelete */
void *spinnerDelete(Spinner *self) {
    touchPictureDestroy2(self);
    objectFree(self);
    return self;
}

/* @implements main:020336CC ds spinnerDestroy2 */
void *spinnerDestroy2(Spinner *self) {
    touchPictureDestroy2(self);
    return self;
}

/* @implements main:020336D8 ds spinnerDraw
   the shadow is worked out once and kept as a display list */
void spinnerDraw(Spinner *self, Camera *cam) {
    touchPictureDraw(self, cam);
    if (self->list == -1) {
        GroundHits8 hits;
        GXDLInfo l;
        MaterialState state;
        keptListBegin(shadowListSize(8), &self->list, &l);
        textureGetState(self->material, &state);
        hits.max = 8;
        shadowDraw(gGround->ground, &hits, 0, &self->pos, 0x1800, &state, &l, 0, 0);
        keptListEnd(self->list, &l);
    }
    keptListDraw(self->list);
}

/* @implements main:02033750 ds spinnerLetThrough */
void spinnerLetThrough(Spinner *self) {
    self->collider.flags |= COLLIDER_OFF;
}

/* @implements main:02033760 ds spinnerHit
   7 is a racer, who makes it swing by his speed, 0x15 an explosion */
void spinnerHit(Spinner *self, ObjectContact *contact) {
    switch (contact->other->kind) {
    case 7: {
        fx32 speed;
        if (gLevel == 0x84)
            spinnerLetThrough(self);
        speed = VEC_Mag(&contact->speed);
        if (speed > 0x100) {
            self->swingSize = FX_Div(speed, 0x580) * 0x380 >> 12;
            objectSetState(self, (ObjectStep) spinnerHitSwing);
        }
        break;
    }
    case 0x15:
        objectSetState(self, (ObjectStep) spinnerBlastSwing);
        self->swingSize = 0x380;
        break;
    }
}

/* @implements main:020337D4 ds spinnerThrowBits
   leaves, snow or whatever falls off it */
void spinnerThrowBits(Spinner *self) {
    switch (self->kind) {
    case 0x3F:
    case 0x8D:
        objectListMakeOwn(gObjects, 0x3E, 4, self->pos.x, self->pos.y, self->pos.z);
        break;
    case 0x40:
    case 0xA8:
    case 0xA9:
    case 0xAA:
    case 0xAB:
        objectListMakeOwn(gObjects, 0x3B, 4, self->pos.x, self->pos.y, self->pos.z);
        break;
    case 0x8F:
    case 0x90:
    case 0xAC:
    case 0xB0:
        objectListMakeOwn(gObjects, 0x3C, 4, self->pos.x, self->pos.y, self->pos.z);
        break;
    case 0x87:
        break;
    }
}

/* @implements main:02033888 ds spinnerHasCoin */
BOOL spinnerHasCoin(Spinner *self) {
    switch (self->kind) {
    case 0x86:
    case 0x8C:
    case 0x90:
    case 0x91:
        return FALSE;
    default:
        return TRUE;
    }
}

/* @implements main:020338AC ds spinnerSetAngle */
void spinnerSetAngle(Spinner *self, fx32 angle) {
    self->sin = fxSin(angle);
    self->cos = fxCos(angle);
}

/* @implements main:020338CC ds spinnerStepStand */
void spinnerStepStand(Spinner *self) {
    if (sceneIsWorld(gLevel)) {
        if (gScene->somethingIsRubbed) {
            self->allowTap(FALSE);
        } else {
            self->allowTap(TRUE);
            touchObjectCheck(self, FALSE);
        }
    }
}

/* @implements main:02033914 ds spinnerStepSwing
   quarter of a swing in a frame, each smaller than the last */
void spinnerStepSwing(Spinner *self) {
    if (objectIsNewState(self)) {
        Vec racer;
        if (!self->soundWait && gameGetEar(&racer) && vecDistanceSquared(&racer, &self->pos) < 0x24000) {
            soundPlaySimple(0x24, soundGetVolumeFrom(FX_ONE, &self->pos, gCameras->listener), 3, 0);
            self->soundWait = 15;
        }
        self->phase = 0;
        if (self->swingSize > 0x1C0)
            spinnerThrowBits(self);
    }
    if (self->swingSize < 0x30) {
        self->swingSize = 0;
        self->phase = 0;
        objectSetState(self, (ObjectStep) spinnerSwungStand);
    } else {
        self->swingSize -= 0x30;
        self->phase += 0x4000;
    }
    spinnerSetAngle(self, self->swingSize * FX_SinIdx(self->phase) >> 8);
}

/* @implements main:020339E4 ds spinnerStepRub
   it follows the stylus sideways. Five strokes shake something off it, ten bring the coin */
void spinnerStepRub(Spinner *self) {
    BOOL isNear;
    if (objectIsNewState(self)) {
        touchGetPlace(&self->stylusX, &self->stylusY);
        self->strokes = 0;
        self->lastAngle = 0xFFFF;
        self->swingSize = 0x380;
        self->sound = 0;
    }
    isNear = TRUE;
    if (vecDistanceSquared(&self->pos, &gCameras->player) > self->tapRange)
        isNear = FALSE;
    if (touchIsDown() && isNear) {
        s32 x;
        fx32 angle;
        touchGetPlace(&x, NULL);
        angle = (self->stylusX - x) * 0x70;
        spinnerSetAngle(self, angle);
        if (ABS(angle - self->lastAngle) > 0x15E0) {
            if (!self->sound || !soundIsPlaying(self->sound))
                self->sound = soundPlaySimple(0x1C, FX_ONE, 3, 0);
            self->lastAngle = angle;
            self->strokes++;
            if (self->strokes == 5)
                spinnerThrowBits(self);
            if (self->strokes == 10 && spinnerHasCoin(self) && !self->coinWait) {
                CourseObject *coin;
                fx32 wayX, wayZ;
                self->coinWait = 1000;
                soundPlaySimple(0x1A, FX_ONE, 3, 0);
                coin = objectListMakeOwn(gObjects, 0x10A, 4, self->pos.x, self->pos.y + 0x5000, self->pos.z);
                wayX = RANDOM(0x19A) - 0xCD;
                wayZ = RANDOM(0x19A) - 0xCD;
                thrownCoinSetSpeed(coin, wayX, wayZ);
            }
        }
    } else {
        if (!self->sound || !soundIsPlaying(self->sound))
            soundStop(self->sound);
        spinnerSetAngle(self, 0);
        self->allowTap(TRUE);
        gScene->somethingIsRubbed = FALSE;
        self->isRubbed = FALSE;
        objectSetState(self, (ObjectStep) spinnerRubbedStand);
    }
}

/* @implements main:02033BE8 ds spinnerDrawThunk
   called with the second table's part of the object */
asm void spinnerDrawThunk(void) {
    push {r2}
    ldr r2, =0xFFFFFFB8
    add r0, r2, r0
    pop {r2}
    mov r12, r2
    ldr r2, =spinnerDraw
    push {r2}
    mov r2, r12
    pop {pc}
}

}
