/* camera.cpp: the cameras, all but the common part of those that chase a racer. A CameraControl holds the camera in use; when it
   is given another one, eye and target are led over in one of five ways. A camera has an eye and either a place it looks at or
   three angles; everything counts in units of 0x1000, angles 0x100000 to a turn. */
#include "ds.h"
#include "nitro.h"
#include "surface.h"
#include "racerbase.h"
#include "camera.h"

extern "C" {

/* the ways a camera makes its matrix and is led over to the next, one constant for each place that names one; the compiler
   lays them out from the last to the first */
extern const CameraView cameraSetTurned, cameraSetLooking, cameraStartLooking, cameraIsLooking;
extern const CameraBlend cameraToApproachFaster, cameraToApproach, cameraToRound, cameraToSine, cameraToLinear;
const CameraBlend cameraToLinear = &CameraControl::cameraBlendLinear;
const CameraBlend cameraToSine = &CameraControl::cameraBlendSine;
const CameraBlend cameraToRound = &CameraControl::cameraBlendRound;
const CameraBlend cameraToApproach = &CameraControl::cameraBlendApproach;
const CameraBlend cameraToApproachFaster = &CameraControl::cameraBlendApproachFaster;
const CameraView cameraStartLooking = &Camera::cameraViewLookingAt;
const CameraView cameraSetLooking = &Camera::cameraViewLookingAt;
const CameraView cameraSetTurned = &Camera::cameraViewTurned;
const CameraView cameraIsLooking = &Camera::cameraViewLookingAt;
extern const CameraBlend __ptmf_null;            /* none */

extern u8 vtCamera[], vtCarCamera[], vtOrbitCamera[], vtPathAheadCamera[], vtPathCamera[], vtPathFixedCamera[], vtPathObjectCamera[];
extern u8 vtPathPathCamera[], vtFixedCamera[], vtPointCamera[], vtPointObjectCamera[], vtObjectCamera[], vtHoverCamera[];

fx32 fxLerp(fx32 a, fx32 b, fx32 t);
fx32 fxApproach(fx32 a, fx32 b, fx32 part);
fx32 angleLerp(fx32 a, fx32 b, fx32 t);
void vecLerp(const Vec *a, const Vec *b, Vec *out, fx32 t);
BOOL vecEqual(const Vec *a, const Vec *b);
BOOL vecIsZero(const Vec *v);
void mtx43FromAnglesAt(Mtx43 *m, const Vec *angle, Vec *pos, s32 order);
void placedGetPos(Placed *self, fx32 *x, fx32 *y, fx32 *z);
s32 areaTreeHitBallLine(void *track, Vec *from, Vec *to, fx32 radius, SurfaceHits *hits);
void surfaceHitsInit(SurfaceHits *hits, s16 max, SurfaceTest wanted);
BOOL surfaceTestCamera(u32 flags);
CameraPoint *spawnerFindFirst(void *list, s32 kind);
CameraPoint *spawnerFindNext(void *list);
fx32 fxClamp(fx32 x, fx32 min, fx32 max);
s32 angleWay(s32 a, s32 b);
void splineInit(CameraPath *path);
void splineDestroy(CameraPath *path);
void splineFree(CameraPath *path);
void splineStartAtId(CameraPath *path, s32 id, void *objects, s32 points);
void splineGetPos(CameraPath *path, fx32 *at, Vec *out);
void splineGetMatrix(CameraPath *path, fx32 *at, Vec *out, Vec *scale, Mtx33 *matrix);
void objectFree(void *p);
void chaseCameraInit(ChaseCamera *self);
void chaseCameraDestroy2(ChaseCamera *self);

void cameraControlDrop(CameraControl *self);
void cameraControlDropCamera(CameraControl *self, Camera *camera);
void cameraControlKeepPlace(CameraControl *self, Camera *next);
CameraBlend cameraControlGetBlend(CameraControl *self, s32 how);
Camera *cameraInit(Camera *self);
void cameraSetKind(Camera *self, s32 kind);
void cameraMakeView(Camera *self, Vec *eye, Vec *target);
void cameraGetAngles(Camera *self, Vec *out);
PathCamera *pathCameraDestroy2(PathCamera *self);

#define TURN 0xFFFFF
#define RADIANS_TO_TURN 0x28BE60C000LL          /* 0x100000 / 2 pi */

static inline s32 cameraAbs(s32 x) { s32 s = x >> 31; return (x ^ s) - s; }
static inline BOOL cameraIsTurned(Camera *self) { return self->view != cameraIsLooking; }
static inline BOOL cameraIsBlending(CameraControl *self) { return self->blend != 0; }

/* @implements main:020077CC ds cameraControlInit */
CameraControl *cameraControlInit(CameraControl *self) {
    self->blend = __ptmf_null;
    self->camera = NULL;
    self->locked = FALSE;
    return self;
}

/* @implements main:020077E8 ds cameraControlDestroy */
CameraControl *cameraControlDestroy(CameraControl *self) {
    cameraControlDrop(self);
    return self;
}

/* @implements main:020077F4 ds cameraControlGetOwner
   the racer the camera belongs to */
void *cameraControlGetOwner(CameraControl *self) {
    if (self->camera)
        return self->camera->getOwner();
    return NULL;
}

/* @implements main:02007808 ds cameraGetOwner */
void *cameraGetOwner(Camera *self) {
    return NULL;
}

/* @implements main:0200780C ds cameraControlDrop */
void cameraControlDrop(CameraControl *self) {
    if (!self->locked)
        cameraControlDropCamera(self, self->camera);
}

/* @implements main:02007820 ds cameraControlDropCamera
   deletes a camera, the one in use or another */
void cameraControlDropCamera(CameraControl *self, Camera *camera) {
    if (!self->locked) {
        if (self->camera == camera)
            self->camera = NULL;
        if (camera)
            camera->del();
    }
}

/* @implements main:02007844 ds cameraDelete */
Camera *cameraDelete(Camera *self) {
    objectFree(self);
    return self;
}

/* @implements main:02007850 ds cameraControlChange
   another camera from now on; `how` is one of BLEND_ */
void cameraControlChange(CameraControl *self, Camera *next, s32 how, fx32 step, u32 flags) {
    if (self->locked) {
        if (next)
            next->del();
        return;
    }
    self->flags = flags;
    if (self->camera) {
        if (how)
            cameraControlKeepPlace(self, next);
        self->step = step;
        self->blend = cameraControlGetBlend(self, how);
        if (how == BLEND_APPROACH || how == BLEND_APPROACH_FASTER) {
            self->eyeWay.now = self->fromEye;
            self->targetWay.now = self->fromTarget;
        } else if (how == BLEND_ROUND) {
            if (!cameraIsTurned(self->camera)) {
                Vec way;
                VEC_Subtract(&self->camera->target, &self->camera->eye, &way);
                way.y = 0;
                self->eyeWay.distance.from = VEC_Mag(&way);
                way.x = self->camera->eye.x - self->camera->target.x;
                way.z = self->camera->eye.z - self->camera->target.z;
                self->targetWay.angle.from = 0;
                if (cameraAbs(way.x) > 4)
                    self->targetWay.angle.from = 0x40000 - fxAtan2(way.z, way.x);
            } else {
                self->eyeWay.distance.from = FX_ONE;
                self->targetWay.angle.from = self->camera->target.y;
            }
        }
        if (!(flags & CAMERA_KEEP_OLD) && self->camera)
            self->camera->del();
    } else {
        self->blend = __ptmf_null;
    }
    self->camera = next;
    self->part = 0;
}

/* @implements main:02007984 ds cameraControlUpdate
   moves the camera; gives the place of its eye and its matrix */
void cameraControlUpdate(CameraControl *self, fx32 *x, fx32 *y, fx32 *z, Mtx43 *matrix) {
    if (self->camera) {
        Vec *eye = NULL;
        Vec *target = NULL;
        self->camera->moved = self->camera->eye;
        self->camera->update();
        VEC_Subtract(&self->camera->moved, &self->camera->eye, &self->camera->moved);
        if (self->blend) {
            (self->*self->blend)();
            eye = &self->eye;
            target = &self->target;
        } else {
            self->eye = self->camera->eye;
            self->target = self->camera->target;
        }
        cameraMakeView(self->camera, eye, target);
        *matrix = self->camera->matrix;
        if (eye == NULL) {
            *x = self->camera->eye.x;
            *y = self->camera->eye.y;
            *z = self->camera->eye.z;
        } else {
            *x = eye->x;
            *y = eye->y;
            *z = eye->z;
        }
    }
}

/* @implements main:02007A5C ds cameraControlUpdateOther */
void cameraControlUpdateOther(CameraControl *self, Camera *camera) {
    camera->update();
    cameraMakeView(camera, NULL, NULL);
}

/* @implements main:02007A74 ds cameraControlKeepPlace
   where the way to the next camera begins; the target is changed from a place into angles, or the other way round, as the next
   camera has it */
void cameraControlKeepPlace(CameraControl *self, Camera *next) {
    if (cameraIsBlending(self)) {
        self->fromEye = self->eye;
        self->fromTarget = self->target;
    } else {
        self->fromEye = self->camera->eye;
        self->fromTarget = self->camera->target;
    }
    if (cameraIsTurned(self->camera) && !cameraIsTurned(next)) {
        self->fromTarget.x = -self->camera->matrix.m[0][2];
        self->fromTarget.y = -self->camera->matrix.m[1][2];
        self->fromTarget.z = -self->camera->matrix.m[2][2];
        VEC_Add(&self->fromTarget, &self->fromEye, &self->fromTarget);
    } else if (!cameraIsTurned(self->camera) && cameraIsTurned(next)) {
        cameraGetAngles(self->camera, &self->fromTarget);
    }
    if (self->flags & CAMERA_TARGET_FROM_EYE) {
        if (next->view == cameraIsLooking)
            VEC_Subtract(&self->fromTarget, &self->fromEye, &self->fromTarget);
    }
}

/* @implements main:02007BF0 ds cameraControlGetBlend */
CameraBlend cameraControlGetBlend(CameraControl *self, s32 how) {
    switch (how) {
    case BLEND_NONE:
        return __ptmf_null;
    case BLEND_LINEAR:
        return (CameraBlend) cameraToLinear;
    case BLEND_SINE:
        return (CameraBlend) cameraToSine;
    case BLEND_ROUND:
        return (CameraBlend) cameraToRound;
    case BLEND_APPROACH:
        return (CameraBlend) cameraToApproach;
    case BLEND_APPROACH_FASTER:
        return (CameraBlend) cameraToApproachFaster;
    default:
        return __ptmf_null;
    }
}

/* @implements main:02007C68 ds cameraBlendLinear */
void cameraBlendLinear(CameraControl *self) {
    if (self->flags & CAMERA_EYE_AT_ONCE)
        self->eye = self->camera->eye;
    else
        vecLerp(&self->fromEye, &self->camera->eye, &self->eye, self->part);
    if (self->flags & CAMERA_TARGET_AT_ONCE) {
        self->target = self->camera->target;
    } else if (!cameraIsTurned(self->camera)) {
        if (self->flags & CAMERA_TARGET_FROM_EYE)
            VEC_Add(&self->fromTarget, &self->eye, &self->fromTarget);
        vecLerp(&self->fromTarget, &self->camera->target, &self->target, self->part);
        if (self->flags & CAMERA_TARGET_FROM_EYE)
            VEC_Subtract(&self->fromTarget, &self->eye, &self->fromTarget);
    } else {
        self->target.x = angleLerp(self->fromTarget.x, self->camera->target.x, self->part);
        self->target.y = angleLerp(self->fromTarget.y, self->camera->target.y, self->part);
        self->target.z = angleLerp(self->fromTarget.z, self->camera->target.z, self->part);
    }
    self->part += self->step;
    if (self->part > FX_ONE)
        self->blend = __ptmf_null;
}

/* @implements main:02007D74 ds cameraBlendSine
   slower towards the end */
void cameraBlendSine(CameraControl *self) {
    fx32 part = FX_SinIdx(self->part << 2);
    if (self->flags & CAMERA_EYE_AT_ONCE)
        self->eye = self->camera->eye;
    else
        vecLerp(&self->fromEye, &self->camera->eye, &self->eye, part);
    if (self->flags & CAMERA_TARGET_AT_ONCE) {
        self->target = self->camera->target;
    } else if (!cameraIsTurned(self->camera)) {
        if (self->flags & CAMERA_TARGET_FROM_EYE)
            VEC_Add(&self->fromTarget, &self->eye, &self->fromTarget);
        vecLerp(&self->fromTarget, &self->camera->target, &self->target, part);
        if (self->flags & CAMERA_TARGET_FROM_EYE)
            VEC_Subtract(&self->fromTarget, &self->eye, &self->fromTarget);
    } else {
        self->target.x = angleLerp(self->fromTarget.x, self->camera->target.x, part);
        self->target.y = angleLerp(self->fromTarget.y, self->camera->target.y, part);
        self->target.z = angleLerp(self->fromTarget.z, self->camera->target.z, part);
    }
    self->part += self->step;
    if (self->part >= FX_ONE)
        self->blend = __ptmf_null;
}

/* @implements main:02007E94 ds cameraBlendRound
   the eye goes round the target, its distance and its angle being led over */
void cameraBlendRound(CameraControl *self) {
    fx32 part = FX_SinIdx(self->part << 2);
    if (self->flags & CAMERA_EYE_AT_ONCE) {
        self->eye = self->camera->eye;
    } else {
        if (!cameraIsTurned(self->camera)) {
            Vec way;
            VEC_Subtract(&self->camera->target, &self->camera->eye, &way);
            way.y = 0;
            self->eyeWay.distance.to = VEC_Mag(&way);
            way.x = self->camera->eye.x - self->camera->target.x;
            way.z = self->camera->eye.z - self->camera->target.z;
            self->targetWay.angle.to = 0;
            if (cameraAbs(way.x) > 4)
                self->targetWay.angle.to = 0x40000 - fxAtan2(way.z, way.x);
        }
        self->eye.y = fxLerp(self->fromEye.y, self->camera->eye.y, part);
        s32 angle = angleLerp(self->targetWay.angle.from, self->targetWay.angle.to, part);
        fx32 distance = fxLerp(self->eyeWay.distance.from, self->eyeWay.distance.to, part);
        fx32 x = -FX_MulFunc(FX_SinIdx((angle >> 4) + 0x8000), distance);
        fx32 z = -FX_MulFunc(FX_CosIdx((angle >> 4) + 0x8000), distance);
        self->eye.x = x;
        self->eye.z = z;
    }
    if (self->flags & CAMERA_TARGET_AT_ONCE) {
        self->target = self->camera->target;
    } else if (!cameraIsTurned(self->camera)) {
        if (self->flags & CAMERA_TARGET_FROM_EYE)
            VEC_Add(&self->fromTarget, &self->eye, &self->fromTarget);
        vecLerp(&self->fromTarget, &self->camera->target, &self->target, part);
        if (self->flags & CAMERA_TARGET_FROM_EYE)
            VEC_Subtract(&self->fromTarget, &self->eye, &self->fromTarget);
        self->eye.x += self->target.x;
        self->eye.z += self->target.z;
    } else {
        self->target.x = angleLerp(self->fromTarget.x, self->camera->target.x, part);
        self->target.y = angleLerp(self->fromTarget.y, self->camera->target.y, part);
        self->target.z = angleLerp(self->fromTarget.z, self->camera->target.z, part);
    }
    self->part += self->step;
    if (self->part >= FX_ONE)
        self->blend = __ptmf_null;
}

/* @implements main:0200808C ds cameraBlendApproach
   by a part of the rest in every frame, until it is there */
void cameraBlendApproach(CameraControl *self) {
    if (self->flags & CAMERA_EYE_AT_ONCE) {
        self->eye = self->camera->eye;
    } else {
        self->eyeWay.now.x = fxApproach(self->eyeWay.now.x, self->camera->eye.x, self->step);
        self->eyeWay.now.y = fxApproach(self->eyeWay.now.y, self->camera->eye.y, self->step);
        self->eyeWay.now.z = fxApproach(self->eyeWay.now.z, self->camera->eye.z, self->step);
        self->eye = self->eyeWay.now;
    }
    if (self->flags & CAMERA_TARGET_AT_ONCE) {
        self->target = self->camera->target;
    } else {
        if (self->flags & CAMERA_TARGET_FROM_EYE)
            VEC_Add(&self->targetWay.now, &self->eye, &self->targetWay.now);
        self->targetWay.now.x = fxApproach(self->targetWay.now.x, self->camera->target.x, self->step);
        self->targetWay.now.y = fxApproach(self->targetWay.now.y, self->camera->target.y, self->step);
        self->targetWay.now.z = fxApproach(self->targetWay.now.z, self->camera->target.z, self->step);
        self->target = self->targetWay.now;
        if (self->flags & CAMERA_TARGET_FROM_EYE)
            VEC_Subtract(&self->targetWay.now, &self->eye, &self->targetWay.now);
    }
    if (vecEqual(&self->eyeWay.now, &self->camera->eye) && !(self->flags & CAMERA_EYE_AT_ONCE)
        && vecEqual(&self->targetWay.now, &self->camera->target) && !(self->flags & CAMERA_TARGET_AT_ONCE))
        self->blend = __ptmf_null;
}

/* @implements main:0200819C ds cameraBlendApproachFaster
   the part grows up to a half */
void cameraBlendApproachFaster(CameraControl *self) {
    self->part += self->step;
    if (self->part > FX_ONE / 2) {
        self->part = FX_ONE / 2;
        self->blend = __ptmf_null;
    }
    if (self->flags & CAMERA_EYE_AT_ONCE) {
        self->eye = self->camera->eye;
    } else {
        self->eyeWay.now.x = fxApproach(self->eyeWay.now.x, self->camera->eye.x, self->part);
        self->eyeWay.now.y = fxApproach(self->eyeWay.now.y, self->camera->eye.y, self->part);
        self->eyeWay.now.z = fxApproach(self->eyeWay.now.z, self->camera->eye.z, self->part);
        self->eye = self->eyeWay.now;
    }
    if (self->flags & CAMERA_TARGET_AT_ONCE) {
        self->target = self->camera->target;
    } else {
        if (self->flags & CAMERA_TARGET_FROM_EYE)
            VEC_Add(&self->targetWay.now, &self->eye, &self->targetWay.now);
        self->targetWay.now.x = fxApproach(self->targetWay.now.x, self->camera->target.x, self->part);
        self->targetWay.now.y = fxApproach(self->targetWay.now.y, self->camera->target.y, self->part);
        self->targetWay.now.z = fxApproach(self->targetWay.now.z, self->camera->target.z, self->part);
        self->target = self->targetWay.now;
        if (self->flags & CAMERA_TARGET_FROM_EYE)
            VEC_Subtract(&self->targetWay.now, &self->eye, &self->targetWay.now);
    }
}

/* @implements main:02008290 ds cameraInit */
Camera *cameraInit(Camera *self) {
    *(void **) self = vtCamera;
    self->eye.x = 0;
    self->eye.y = 0;
    self->eye.z = 0;
    self->target.x = 0;
    self->target.y = 0;
    self->target.z = FX_ONE;
    self->up.x = 0;
    self->up.y = FX_ONE;
    self->up.z = 0;
    self->top.x = 0;
    self->top.y = FX_ONE;
    self->top.z = 0;
    self->moved.x = 0;
    self->moved.y = 0;
    self->moved.z = 0;
    self->view = (CameraView) cameraStartLooking;
    return self;
}

/* @implements main:020082DC ds cameraSetKind */
void cameraSetKind(Camera *self, s32 kind) {
    if (kind == CAMERA_LOOKS_AT)
        self->view = (CameraView) cameraSetLooking;
    else if (kind == CAMERA_TURNS)
        self->view = (CameraView) cameraSetTurned;
}

/* @implements main:0200830C ds cameraMakeView */
void cameraMakeView(Camera *self, Vec *eye, Vec *target) {
    (self->*self->view)(eye, target);
}

/* @implements main:0200832C ds cameraGetMatrix */
void cameraGetMatrix(Camera *self, Mtx43 *out) {
    cameraMakeView(self, NULL, NULL);
    *out = self->matrix;
}

/* @implements main:02008348 ds cameraViewLookingAt
   NULL stands for the camera's own eye and target */
void cameraViewLookingAt(Camera *self, Vec *eye, Vec *target) {
    Vec back;
    if (eye == NULL)
        eye = &self->eye;
    if (target == NULL)
        target = &self->target;
    back.x = eye->x - target->x;
    back.y = eye->y - target->y;
    back.z = eye->z - target->z;
    if (!vecIsZero(&back))
        self->back = back;
    VEC_Normalize(&self->back, &self->back);
    if (vecEqual(&self->up, &self->back)
        || (self->up.x == 0 && self->up.z == 0 && self->back.x == 0 && self->back.z == 0 && self->up.y == -self->back.y))
        VEC_CrossProduct(&self->top, &self->back, &self->right);
    else
        VEC_CrossProduct(&self->up, &self->back, &self->right);
    VEC_Normalize(&self->right, &self->right);
    VEC_CrossProduct(&self->back, &self->right, &self->top);
    self->matrix.m[0][0] = self->right.x;
    self->matrix.m[0][1] = self->top.x;
    self->matrix.m[0][2] = self->back.x;
    self->matrix.m[1][0] = self->right.y;
    self->matrix.m[1][1] = self->top.y;
    self->matrix.m[1][2] = self->back.y;
    self->matrix.m[2][0] = self->right.z;
    self->matrix.m[2][1] = self->top.z;
    self->matrix.m[2][2] = self->back.z;
    self->matrix.m[3][0] = -VEC_DotProduct(eye, &self->right);
    self->matrix.m[3][1] = -VEC_DotProduct(eye, &self->top);
    self->matrix.m[3][2] = -VEC_DotProduct(eye, &self->back);
}

/* @implements main:02008460 ds cameraViewTurned */
void cameraViewTurned(Camera *self, Vec *eye, Vec *angles) {
    Vec turn;
    Vec move;
    if (eye == NULL)
        eye = &self->eye;
    if (angles == NULL)
        angles = &self->target;
    turn.x = -angles->x;
    turn.y = -angles->y;
    turn.z = -angles->z;
    move.x = -eye->x;
    move.y = -eye->y;
    move.z = -eye->z;
    mtx43FromAnglesAt(&self->matrix, &turn, &move, 2);
}

/* @implements main:020084A8 ds cameraGetPlaces
   the eye and a place that it looks at */
void cameraGetPlaces(Camera *self, Vec *eye, Vec *target) {
    *eye = self->eye;
    if (!cameraIsTurned(self)) {
        *target = self->target;
    } else {
        target->x = -self->matrix.m[0][2];
        target->y = -self->matrix.m[1][2];
        target->z = -self->matrix.m[2][2];
        VEC_Add(target, &self->eye, target);
    }
}

/* @implements main:0200851C ds cameraGetAngles
   from the matrix when it looks at a place; almost straight up or down there is no roll */
void cameraGetAngles(Camera *self, Vec *out) {
    if (cameraIsTurned(self)) {
        *out = self->target;
    } else {
        fx32 x;
        fx32 y;
        fx32 z;
        if (self->matrix.m[1][0] > 0xFF8) {
            y = FX_Mul32x64c(FX_Atan2(self->matrix.m[0][2], self->matrix.m[2][2]), RADIANS_TO_TURN);
            z = 0x921FB544;
            x = 0;
        } else if (self->matrix.m[1][0] < -0xFF8) {
            y = FX_Mul32x64c(FX_Atan2(self->matrix.m[0][2], self->matrix.m[2][2]), RADIANS_TO_TURN);
            z = 0x6DE04ABC;
            x = 0;
        } else {
            y = FX_Mul32x64c(FX_Atan2(-self->matrix.m[2][0], self->matrix.m[0][0]), RADIANS_TO_TURN);
            x = FX_Mul32x64c(FX_Atan2(-self->matrix.m[1][2], self->matrix.m[1][1]), RADIANS_TO_TURN);
            z = 0;
        }
        out->x = x;
        out->y = y;
        out->z = z;
    }
}

/* @implements main:020085E8 ds cameraDestroy */
void cameraDestroy(Camera *self) {
}

/* ---- behind a racer on land ---- */

static inline u32 racerGetFlags(Racer *racer) { return racer->surfaceBelow; }

/* @implements main:0200871C ds carCameraInit */
ChaseCamera *carCameraInit(ChaseCamera *self, Racer *racer) {
    chaseCameraInit(self);
    *(void **) self = vtCarCamera;
    cameraSetKind(self, CAMERA_TURNS);
    self->racer = racer;
    self->distanceUsual = 0x2666;
    self->distance = self->distanceUsual;
    self->racer = racer;
    self->lean = 0;
    self->offset.x = 0;
    self->offset.y = 0xD9A;
    self->offset.z = 0;
    self->update();
    return self;
}

/* @implements main:02008780 ds carCameraAim
   steering turns it a little further, the more the faster the car is */
void carCameraAim(ChaseCamera *self) {
    if (self->racer) {
        self->lean = -FX_MulFunc(self->racer->steerAngle, FX_ONE / 8);
        fx32 speed = self->racer->speed;
        fx32 part = 0;
        s32 fast = speed > FX_ONE / 2 ? 1 : 0;
        if (cameraAbs(fast)) {
            part = FX_Div(cameraAbs(speed) - FX_ONE / 2, self->racer->stats->topSpeed);
            if (part > FX_ONE)
                part = FX_ONE;
        }
        self->lean = FX_MulFunc(self->lean, part);
        self->yaw = angleLerp(self->yaw, (self->racer->turnedBy + (self->racer->spin - self->racer->heading)) & TURN, FX_ONE / 4);
        if (self->racer->spinning) {
            self->pitch = angleLerp(self->pitch, 0, 0x59A);
        } else if (self->racer->inChute) {
            self->pitch = angleLerp(self->pitch, self->racer->pitch, 0x548);
        } else if (racerGetFlags(self->racer) & 0x800000) {
            fx32 pitch = self->racer->pitch;
            if (cameraAbs(pitch - self->pitch) >= FX_ONE)
                self->pitch = angleLerp(self->pitch, pitch, 0x19A);
        } else {
            self->pitch = angleLerp(self->pitch, FX_MulFunc(self->racer->pitch, 0x99A), 0xA4);
        }
        self->roll = fxApproach(fxClamp(self->roll, -0xE000, 0xE000), FX_MulFunc(self->racer->roll, FX_ONE / 2), 0x19A);
        self->distanceWant = 0x2666;
        self->target.x = self->pitch;
        self->target.y = (self->yaw + self->lean) & TURN;
        self->target.z = self->roll;
    }
}

/* @implements main:02008944 ds carCameraGetOwner */
Racer *carCameraGetOwner(ChaseCamera *self) {
    return self->racer;
}

/* @implements main:0200894C ds carCameraSetAngles
   carCameraAim has done it */
void carCameraSetAngles(ChaseCamera *self) {
}

/* @implements main:02008950 ds carCameraDestroy */
ChaseCamera *carCameraDestroy(ChaseCamera *self) {
    chaseCameraDestroy2(self);
    return self;
}

/* @implements main:0200895C ds carCameraDelete */
ChaseCamera *carCameraDelete(ChaseCamera *self) {
    chaseCameraDestroy2(self);
    objectFree(self);
    return self;
}

/* ---- round an object ---- */

/* @implements main:02008970 ds orbitCameraInit
   `tilt` counts from straight above */
OrbitCamera *orbitCameraInit(OrbitCamera *self, Placed *object, fx32 distance, s32 angle, s32 tilt, s16 speed, void *track) {
    cameraInit(self);
    *(void **) self = vtOrbitCamera;
    placedGetPos(object, &self->target.x, &self->target.y, &self->target.z);
    self->object = object;
    self->distance = distance;
    self->speed = speed;
    self->angle = angle;
    self->sine = FX_SinIdx(tilt >> 4);
    self->cosine = FX_CosIdx(tilt >> 4);
    self->track = track;
    return self;
}

/* @implements main:020089E8 ds orbitCameraUpdate
   comes nearer where a wall is in between */
void orbitCameraUpdate(OrbitCamera *self) {
    SurfaceHits hits;
    placedGetPos(self->object, &self->target.x, &self->target.y, &self->target.z);
    self->angle += self->speed;
    self->way.x = FX_MulFunc(self->sine, FX_CosIdx(self->angle >> 4));
    self->way.z = FX_MulFunc(self->sine, FX_SinIdx(self->angle >> 4));
    self->eye.x = self->target.x + FX_MulFunc(self->way.x, self->distance);
    self->eye.y = self->target.y + FX_MulFunc(self->cosine, self->distance);
    self->eye.z = self->target.z + FX_MulFunc(self->way.z, self->distance);
    surfaceHitsInit(&hits, 1, surfaceTestCamera);
    if (areaTreeHitBallLine(self->track, &self->target, &self->eye, 0x333, &hits) > 0) {
        fx32 distance = fxClamp(FX_MulFunc((fx32) (hits.hit[0].when >> 20), self->distance), 0x333, 0x7FFFFFFF);
        self->eye.x = self->target.x + FX_MulFunc(self->way.x, distance);
        self->eye.y = self->target.y + FX_MulFunc(self->cosine, distance);
        self->eye.z = self->target.z + FX_MulFunc(self->way.z, distance);
    }
}

/* @implements main:02008B2C ds orbitCameraDestroy */
void orbitCameraDestroy(OrbitCamera *self) {
}

/* @implements main:02008B30 ds orbitCameraDelete */
OrbitCamera *orbitCameraDelete(OrbitCamera *self) {
    objectFree(self);
    return self;
}

/* ---- along a path ---- */

PathCamera *pathCameraInit(PathCamera *self, s32 id, s32 points, fx32 speed, void *objects);

/* @implements main:02008B3C ds pathAheadCameraInit
   looks the way the path runs */
PathTurnCamera *pathAheadCameraInit(PathTurnCamera *self, s32 id, s32 points, fx32 speed, void *objects) {
    pathCameraInit(self, id, points, speed, objects);
    *(void **) self = vtPathAheadCamera;
    return self;
}

/* @implements main:02008B54 ds pathAheadCameraUpdate */
void pathAheadCameraUpdate(PathTurnCamera *self) {
    splineGetMatrix(&self->path, &self->at, &self->eye, NULL, &self->matrixThere);
    self->target.x = self->eye.x - self->matrixThere.m[2][0];
    self->target.y = self->eye.y - self->matrixThere.m[2][1];
    self->target.z = self->eye.z - self->matrixThere.m[2][2];
    self->at += self->speed;
}

/* @implements main:02008BAC ds pathAheadCameraDestroy */
PathTurnCamera *pathAheadCameraDestroy(PathTurnCamera *self) {
    pathCameraDestroy2(self);
    return self;
}

/* @implements main:02008BB8 ds pathAheadCameraDelete */
PathTurnCamera *pathAheadCameraDelete(PathTurnCamera *self) {
    pathCameraDestroy2(self);
    objectFree(self);
    return self;
}

/* @implements main:02008BCC ds pathCameraInit */
PathCamera *pathCameraInit(PathCamera *self, s32 id, s32 points, fx32 speed, void *objects) {
    cameraInit(self);
    *(void **) self = vtPathCamera;
    splineInit(&self->path);
    self->at = 0;
    self->speed = speed;
    splineStartAtId(&self->path, id, objects, points);
    return self;
}

/* @implements main:02008C0C ds pathCameraDestroy */
PathCamera *pathCameraDestroy(PathCamera *self) {
    *(void **) self = vtPathCamera;
    splineFree(&self->path);
    splineDestroy(&self->path);
    return self;
}

/* @implements main:02008C2C ds pathCameraDelete */
PathCamera *pathCameraDelete(PathCamera *self) {
    *(void **) self = vtPathCamera;
    splineFree(&self->path);
    splineDestroy(&self->path);
    objectFree(self);
    return self;
}

/* @implements main:02008C54 ds pathCameraDestroy2 */
PathCamera *pathCameraDestroy2(PathCamera *self) {
    *(void **) self = vtPathCamera;
    splineFree(&self->path);
    splineDestroy(&self->path);
    return self;
}

/* @implements main:02008C74 ds pathCameraGetPart
   how much of the way it has done */
fx32 pathCameraGetPart(PathCamera *self) {
    fx32 length = self->path.starts[self->path.count - 2];
    if (self->at >= length)
        return FX_ONE;
    return FX_Div(self->at, length);
}

/* @implements main:02008C9C ds pathCameraSetPart */
void pathCameraSetPart(PathCamera *self, fx32 part) {
    self->at = FX_MulFunc(self->path.starts[self->path.count - 2], part);
}

/* @implements main:02008CBC ds pathFixedCameraInit
   its angles stay as they are set */
PathTurnCamera *pathFixedCameraInit(PathTurnCamera *self, s32 id, s32 points, fx32 speed, void *objects) {
    pathCameraInit(self, id, points, speed, objects);
    *(void **) self = vtPathFixedCamera;
    cameraSetKind(self, CAMERA_TURNS);
    self->target.z = 0;
    self->target.y = 0;
    self->target.x = 0;
    return self;
}

/* @implements main:02008CE4 ds cameraSetTarget */
void cameraSetTarget(Camera *self, fx32 x, fx32 y, fx32 z) {
    self->target.x = x;
    self->target.y = y;
    self->target.z = z;
}

/* @implements main:02008CEC ds pathFixedCameraUpdate */
void pathFixedCameraUpdate(PathTurnCamera *self) {
    splineGetMatrix(&self->path, &self->at, &self->eye, NULL, &self->matrixThere);
    self->at += self->speed;
}

/* @implements main:02008D20 ds pathFixedCameraDestroy */
PathTurnCamera *pathFixedCameraDestroy(PathTurnCamera *self) {
    pathCameraDestroy2(self);
    return self;
}

/* @implements main:02008D2C ds pathFixedCameraDelete */
PathTurnCamera *pathFixedCameraDelete(PathTurnCamera *self) {
    pathCameraDestroy2(self);
    objectFree(self);
    return self;
}

/* @implements main:02008D40 ds pathObjectCameraInit */
PathObjectCamera *pathObjectCameraInit(PathObjectCamera *self, s32 id, s32 points, fx32 speed, void *objects, Placed *object) {
    pathCameraInit(self, id, points, speed, objects);
    *(void **) self = vtPathObjectCamera;
    self->object = object;
    return self;
}

/* @implements main:02008D60 ds pathObjectCameraUpdate */
void pathObjectCameraUpdate(PathObjectCamera *self) {
    splineGetPos(&self->path, &self->at, &self->eye);
    self->at += self->speed;
    placedGetPos(self->object, &self->target.x, &self->target.y, &self->target.z);
}

/* @implements main:02008DA0 ds pathObjectCameraDestroy */
PathObjectCamera *pathObjectCameraDestroy(PathObjectCamera *self) {
    pathCameraDestroy2(self);
    return self;
}

/* @implements main:02008DAC ds pathObjectCameraDelete */
PathObjectCamera *pathObjectCameraDelete(PathObjectCamera *self) {
    pathCameraDestroy2(self);
    objectFree(self);
    return self;
}

/* @implements main:02008DC0 ds pathPathCameraInit */
PathPathCamera *pathPathCameraInit(PathPathCamera *self, s32 id, s32 points, fx32 speed, s32 id2, s32 points2, fx32 speed2, void *objects) {
    pathCameraInit(self, id, points, speed, objects);
    *(void **) self = vtPathPathCamera;
    splineInit(&self->path2);
    self->at2 = 0;
    self->speed2 = speed2;
    splineStartAtId(&self->path2, id2, objects, points2);
    splineGetPos(&self->path, &self->at, &self->eye);
    splineGetPos(&self->path2, &self->at2, &self->target);
    return self;
}

/* @implements main:02008E20 ds pathPathCameraUpdate */
void pathPathCameraUpdate(PathPathCamera *self) {
    splineGetPos(&self->path, &self->at, &self->eye);
    self->at += self->speed;
    splineGetPos(&self->path2, &self->at2, &self->target);
    self->at2 += self->speed2;
}

/* @implements main:02008E68 ds pathPathCameraDestroy */
PathPathCamera *pathPathCameraDestroy(PathPathCamera *self) {
    splineDestroy(&self->path2);
    pathCameraDestroy2(self);
    return self;
}

/* @implements main:02008E7C ds pathPathCameraDelete */
PathPathCamera *pathPathCameraDelete(PathPathCamera *self) {
    splineDestroy(&self->path2);
    pathCameraDestroy2(self);
    objectFree(self);
    return self;
}

/* ---- those that stand still ---- */

/* @implements main:02008E98 ds fixedCameraInit */
Camera *fixedCameraInit(Camera *self, fx32 x, fx32 y, fx32 z, fx32 toX, fx32 toY, fx32 toZ) {
    cameraInit(self);
    *(void **) self = vtFixedCamera;
    self->eye.x = x;
    self->eye.y = y;
    self->eye.z = z;
    self->target.x = toX;
    self->target.y = toY;
    self->target.z = toZ;
    return self;
}

/* @implements main:02008EC4 ds fixedCameraUpdate */
void fixedCameraUpdate(Camera *self) {
}

/* @implements main:02008EC8 ds fixedCameraDestroy */
void fixedCameraDestroy(Camera *self) {
}

/* @implements main:02008ECC ds fixedCameraDelete */
Camera *fixedCameraDelete(Camera *self) {
    objectFree(self);
    return self;
}

/* @implements main:02008ED8 ds pointCameraInit
   at the point of the course with this number, turned as it is */
Camera *pointCameraInit(Camera *self, s32 id, void *objects) {
    cameraInit(self);
    *(void **) self = vtPointCamera;
    CameraPoint *point;
    for (point = spawnerFindFirst(objects, 0x24); point; point = spawnerFindNext(objects)) {
        if (point->id == id)
            break;
    }
    self->eye = point->pos;
    self->target = point->rot;
    cameraSetKind(self, CAMERA_TURNS);
    return self;
}

/* @implements main:02008F2C ds pointCameraUpdate */
void pointCameraUpdate(Camera *self) {
}

/* @implements main:02008F30 ds pointCameraDestroy */
void pointCameraDestroy(Camera *self) {
}

/* @implements main:02008F34 ds pointCameraDelete */
Camera *pointCameraDelete(Camera *self) {
    objectFree(self);
    return self;
}

/* @implements main:02008F40 ds pointObjectCameraInit
   from a point of the course at an object */
ObjectCamera *pointObjectCameraInit(ObjectCamera *self, s32 id, void *objects, Placed *object) {
    cameraInit(self);
    *(void **) self = vtPointObjectCamera;
    CameraPoint *point;
    for (point = spawnerFindFirst(objects, 0x24); point; point = spawnerFindNext(objects)) {
        if (point->id == id)
            break;
    }
    self->eye = point->pos;
    placedGetPos(object, &self->target.x, &self->target.y, &self->target.z);
    self->object = object;
    return self;
}

/* @implements main:02008F9C ds pointObjectCameraUpdate */
void pointObjectCameraUpdate(ObjectCamera *self) {
    placedGetPos(self->object, &self->target.x, &self->target.y, &self->target.z);
}

/* @implements main:02008FB4 ds pointObjectCameraDestroy */
void pointObjectCameraDestroy(ObjectCamera *self) {
}

/* @implements main:02008FB8 ds pointObjectCameraDelete */
ObjectCamera *pointObjectCameraDelete(ObjectCamera *self) {
    objectFree(self);
    return self;
}

/* @implements main:02008FC4 ds objectCameraInit
   from a place at an object */
ObjectCamera *objectCameraInit(ObjectCamera *self, Placed *object, fx32 x, fx32 y, fx32 z) {
    cameraInit(self);
    *(void **) self = vtObjectCamera;
    self->eye.x = x;
    self->eye.y = y;
    self->eye.z = z;
    placedGetPos(object, &self->target.x, &self->target.y, &self->target.z);
    self->object = object;
    return self;
}

/* @implements main:02009000 ds objectCameraUpdate */
void objectCameraUpdate(ObjectCamera *self) {
    placedGetPos(self->object, &self->target.x, &self->target.y, &self->target.z);
}

/* @implements main:02009018 ds objectCameraDestroy */
void objectCameraDestroy(ObjectCamera *self) {
}

/* @implements main:0200901C ds objectCameraDelete */
ObjectCamera *objectCameraDelete(ObjectCamera *self) {
    objectFree(self);
    return self;
}

/* ---- behind a hovercraft ---- */

/* @implements main:02009028 ds hoverCameraInit */
ChaseCamera *hoverCameraInit(ChaseCamera *self, Racer *racer) {
    chaseCameraInit(self);
    *(void **) self = vtHoverCamera;
    cameraSetKind(self, CAMERA_TURNS);
    self->racer = racer;
    self->distanceUsual = 0x2400;
    self->distance = self->distanceUsual;
    self->lean = 0;
    self->offset.x = 0;
    self->offset.y = 0xD9A;
    self->offset.z = 0;
    return self;
}

/* @implements main:02009080 ds hoverCameraAim
   half way between where it is turned and where it drifts to, as long as the two are not far from each other */
void hoverCameraAim(ChaseCamera *self) {
    if (self->racer) {
        if (self->racer->inChute) {
            self->yaw = angleLerp(self->yaw, (self->racer->turnedBy - self->racer->heading) & TURN, 0x19A);
        } else {
            Vec way = self->racer->velocity;
            way.y = 0;
            fx32 speed = vecToUnit(&way, &way);
            s32 heading = (self->racer->turnedBy + self->racer->rot.y) & TURN;
            if (speed > 0x600 && !self->racer->noFriction && !self->racer->inChute) {
                way.x &= ~0xFF;
                way.z &= ~0xFF;
                self->lean = fxAtan2(-way.x, -way.z) & TURN;
                s32 turned = (self->racer->turnedBy + self->racer->rot.y) & TURN;
                s32 apart = cameraAbs(angleWay(turned, self->lean));
                BOOL near = apart <= 0x32000 ? TRUE : FALSE;
                if (near)
                    heading = angleLerp(turned, self->lean, FX_MulFunc(FX_Div(0x32000 - apart, 0x32000), FX_ONE / 2)) & TURN;
            }
            self->yaw = angleLerp(self->yaw, heading, 0x19A) & TURN;
        }
        self->roll = fxApproach(fxClamp(self->roll, -0xE000, 0xE000), FX_MulFunc(self->racer->roll, FX_ONE / 2), 0x19A);
        if (self->racer->spinning) {
            self->pitch = angleLerp(self->pitch, 0, 0x59A);
        } else if (self->racer->inChute) {
            self->pitch = angleLerp(self->pitch, self->racer->pitch, 0x548);
        } else if (racerGetFlags(self->racer) & 0x800000) {
            fx32 pitch = self->racer->pitch;
            if (cameraAbs(pitch - self->pitch) >= FX_ONE)
                self->pitch = angleLerp(self->pitch, pitch, 0x19A);
        } else {
            self->pitch = angleLerp(self->pitch, FX_MulFunc(self->racer->pitch, 0x99A), 0xA4);
        }
        self->distanceWant = 0x2400;
    }
}

/* @implements main:02009294 ds hoverCameraSetAngles */
void hoverCameraSetAngles(ChaseCamera *self) {
    Vec way;
    VEC_Subtract(&self->focus, &self->eye, &way);
    self->target.x = self->pitch;
    if (self->racer->inChute)
        self->target.y = self->yaw;
    else
        self->target.y = fxAtan2(-way.x, -way.z);
    self->target.z = self->roll;
}

/* @implements main:020092E0 ds hoverCameraGetOwner */
Racer *hoverCameraGetOwner(ChaseCamera *self) {
    return self->racer;
}

/* @implements main:020092E8 ds hoverCameraDestroy */
ChaseCamera *hoverCameraDestroy(ChaseCamera *self) {
    chaseCameraDestroy2(self);
    return self;
}

/* @implements main:020092F4 ds hoverCameraDelete */
ChaseCamera *hoverCameraDelete(ChaseCamera *self) {
    chaseCameraDestroy2(self);
    objectFree(self);
    return self;
}

}
