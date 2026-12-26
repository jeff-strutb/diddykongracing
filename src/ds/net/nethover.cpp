/* nethover.cpp: a hovercraft that another machine drives: what it does is told by messages, and between them
   the last known place, speed and buttons are carried on, so that it moves smoothly. The same text stands for all
   three vehicles. */
#include "racerbase.h"

extern "C" {

/* what the messages say of it */
typedef struct {
    Vec pos;                                    /* 00 */
    Vec velocity;                               /* 0C */
    fx32 pitch, heading, roll;                  /* 18 */
    s32 boost;                                  /* 24 */
    _Bool accel, brake, left, right, up, down;  /* 28 */
    _Bool hop;                                  /* 2E */
    _Bool brakePressed;                         /* 2F */
    s32 f30;
    _Bool jumped;                               /* 34: it was put somewhere else */
    _Bool still;                                /* 35 */
    Vec smoothPos;                              /* 38: where it would be now */
    Vec smoothRot;                              /* 44 */
    u8 pad50[0xC];
    u32 time;                                   /* 5C: when the last message came */
    u8 kind;                                    /* 60: NET_, what it held */
    _Bool turned;                               /* 61: only the heading and the buttons */
} NetState;
enum { NET_NONE, NET_ANGLES, NET_VELOCITY };

struct NetHover : Racer {
    u8 pad8AC[0x58];
    NetState net;                               /* 904 */
};                                              /* 968 */

typedef struct { u8 pad00[0x30]; s32 kind; } NetHitThing;
typedef struct { u8 pad00[0x20]; NetHitThing *thing; } NetHit;

#define MESSAGE_ANGLES 9
#define MESSAGE_VELOCITY 0xA
#define MESSAGE_TURN 0xB
#define SILENCE 20                              /* frames without a message until it is driven by the computer */

void hovercraftDraw(Racer *self, void *camera);
void *hovercraftDestroyBase(Racer *self);
void hovercraftMove(Racer *self);                /* carries on by itself */
void hovercraftHandleHit(Racer *self, void *hit);
void MI_CpuFill8(void *to, u8 value, u32 size);
void VEC_Add(const Vec *a, const Vec *b, Vec *sum);
fx32 angleLerp(fx32 a, fx32 b, fx32 t);
void mtx43FromParts(Mtx43 *m, const Vec *scale, const Vec *rot, const Vec *pos, s32 a);
void vecShiftLeft(const Vec *v, Vec *out, s32 shift);
Racer *cameraControlGetOwner(Views *views);             /* the racer that is looked at */
void racerVecFromFine(const Vec *velocity, Vec *step);
void racerStart(Racer *self);
void racerUpdateShield(Racer *self);
void racerReceive(Racer *self, u8 *message);
void racerUpdateMagnet(Racer *self);
void racerUpdateBubble(Racer *self);
void racerUpdateSlide(Racer *self);
void racerUpdateChute(Racer *self);
void racerUpdateBoost(Racer *self);
void racerUpdateHits(Racer *self);
void racerUpdateSquash(Racer *self);
void racerPlaceSpheres(Racer *self);
void racerPlace(Racer *self, fx32 x, fx32 y, fx32 z, fx32 heading);
void racerResetView(Racer *self);

static inline void hitSphereSetKind(HitSphere *sphere, s32 kind) { sphere->kind = kind; }

/* @implements ov0:020F3DF4 ds netHoverStart */
void netHoverStart(NetHover *self) {
    racerStart(self);
    hitSphereSetKind(&self->frontSphere, 5);
    hitSphereSetKind(&self->backSphere, 5);
    self->net.smoothPos.x = self->pos.x;
    self->net.smoothPos.y = self->pos.y;
    self->net.smoothPos.z = self->pos.z;
    self->net.smoothRot.x = self->rot.x;
    self->net.smoothRot.y = self->rot.y;
    self->net.smoothRot.z = self->rot.z;
    self->net.kind = NET_NONE;
    self->net.turned = FALSE;
}

/* @implements ov0:020F3E48 ds netHoverPlace
   to where the message says, at once */
void netHoverPlace(NetHover *self, NetState *to, BOOL jumped) {
    if (jumped) {
        racerPlace(self, to->pos.x, to->pos.y, to->pos.z, to->heading);
    } else {
        self->pos.x = to->pos.x;
        self->pos.y = to->pos.y;
        self->pos.z = to->pos.z;
        racerPlaceSpheres(self);
        if (cameraControlGetOwner(gCameras) == self)
            racerResetView(self);
    }
    self->heading = to->heading;
    self->pitch = to->pitch;
    self->roll = to->roll;
    self->net.smoothPos.x = self->pos.x;
    self->net.smoothPos.y = self->pos.y;
    self->net.smoothPos.z = self->pos.z;
    self->net.smoothRot.x = to->pitch;
    self->net.smoothRot.y = -to->heading;
    self->net.smoothRot.z = to->roll;
}

/* @implements ov0:020F3ED0 ds netHoverUpdate
   takes over the last message, drives on with its buttons, and comes a fifth nearer to the smoothed place */
void netHoverUpdate(NetHover *self) {
    Vec step;

    if (self->setup->control == CONTROL_COMPUTER) {
        self->still = FALSE;
        hovercraftMove(self);
        return;
    }
    if (gFrame - self->net.time > SILENCE) {
        self->still = FALSE;
        hovercraftMove(self);
        return;
    }
    if (self->net.kind != NET_NONE) {
        if (self->net.boost != 0)
            racerStartBoost(self, self->net.boost);
        self->net.smoothPos.x = self->net.pos.x;
        self->net.smoothPos.y = self->net.pos.y;
        self->net.smoothPos.z = self->net.pos.z;
        if (self->net.kind == NET_ANGLES) {
            self->heading = self->net.heading;
            self->pitch = self->net.pitch;
            self->roll = self->net.roll;
        } else {
            vecShiftLeft(&self->net.velocity, &self->velocity, 4);
        }
        if (self->net.jumped || vecDistanceSquared(&self->net.smoothPos, &self->pos) > 0x4000) {
            netHoverPlace(self, &self->net, self->net.jumped);
        }
    } else if (self->net.turned) {
        self->heading = self->net.heading;
    }
    self->net.turned = FALSE;
    self->net.kind = NET_NONE;
    self->buttons.accel = self->net.accel;
    self->buttons.brake = self->net.brake;
    self->buttons.left = self->net.left;
    self->buttons.right = self->net.right;
    self->buttons.hop = self->net.hop;
    self->buttons.brakePressed = self->net.brakePressed;
    self->still = self->net.still;
    if (self->slowTime != 0) {
        self->slowTime--;
        if (self->slowTime < 0)
            self->slowTime = 0;
    }
    if (self->spinTime != 0) {
        self->spinTime--;
        if (self->spinTime < 0)
            self->spinTime = 0;
    }
    racerUpdateChute(self);
    racerUpdateSlide(self);
    racerUpdateHits(self);
    if (self->hurtWait > 0)
        self->hurtWait--;
    racerUpdateSquash(self);
    racerUpdateMagnet(self);
    self->updateSpin();
    racerUpdateBubble(self);
    racerUpdateBoost(self);
    if (self->control != 1) {
        if (!self->moved && self->speed > 0x1000)
            self->moved = TRUE;
        self->drive();
    } else {
        MI_CpuFill8(&self->buttons, 0, sizeof(self->buttons));
    }
    self->updateLean();
    racerVecFromFine(&self->velocity, &step);
    VEC_Add(&self->net.smoothPos, &step, &self->net.smoothPos);
    self->pos.x = fxApproach(self->pos.x, self->net.smoothPos.x, 0x333);
    self->pos.y = fxApproach(self->pos.y, self->net.smoothPos.y, 0x333);
    self->pos.z = fxApproach(self->pos.z, self->net.smoothPos.z, 0x333);
    self->net.smoothRot.x = angleLerp(self->net.smoothRot.x, self->rot.x, 0x333);
    self->net.smoothRot.y = angleLerp(self->net.smoothRot.y, self->rot.y, 0x333);
    self->net.smoothRot.z = angleLerp(self->net.smoothRot.z, self->rot.z, 0x333);
    mtx43FromParts(&self->bones, &self->scale, &self->net.smoothRot, &self->pos, 3);
    racerUpdateShield(self);
    self->updateFlame();
    self->lastPlace = self->place;
}

/* @implements ov0:020F41A4 ds netHoverHandleHit
   only for some kinds of spheres; the rest is told by the other machine */
void netHoverHandleHit(NetHover *self, NetHit *hit) {
    switch (hit->thing->kind) {
    case 0xB:
    case 0xD:
        hovercraftHandleHit(self, hit);
        break;
    case 7:
        hovercraftHandleHit(self, hit);
        break;
    }
}

static inline void netHoverTakeButtons(NetHover *self, u32 bits) {
    BOOL wasBraking = self->net.brake;

    self->net.accel = (bits & 1) != 0;
    self->net.brake = (bits & 2) != 0;
    self->net.left = (bits & 4) != 0;
    self->net.right = (bits & 8) != 0;
    self->net.up = (bits & 0x10) != 0;
    self->net.down = (bits & 0x20) != 0;
    self->net.hop = (bits & 0x40) != 0;
    self->net.still = (bits & 0x80) != 0;
    self->net.brakePressed = self->net.brake && !wasBraking;
}

/* @implements ov0:020F41C4 ds netHoverReceive
   three messages are its own: place and angles, place and velocity, heading alone; each with the buttons */
void netHoverReceive(NetHover *self, u8 *message) {
    s32 kind;

    if (self->setup->control == CONTROL_COMPUTER)
        return;
    kind = *message & 0x3F;
    if (kind == MESSAGE_ANGLES) {
        BitStream s;
        u32 bits;

        bitStreamInit(&s, message + 1);
        bitStreamSeek(&s, 3);
        self->net.pos.x = bitStreamReadFx(&s, 9, 20);
        self->net.pos.z = bitStreamReadFx(&s, 9, 20);
        self->net.pos.y = bitStreamReadFx(&s, 8, 19);
        self->net.heading = bitStreamRead(&s, 10, TRUE) << 10;
        self->net.pitch = bitStreamRead(&s, 10, TRUE) << 10;
        self->net.roll = bitStreamRead(&s, 10, TRUE) << 10;
        self->net.boost = bitStreamRead(&s, 4, FALSE);
        bits = bitStreamRead(&s, 9, FALSE);
        netHoverTakeButtons(self, bits);
        self->net.jumped = (bits & 0x100) != 0;
        self->net.kind = NET_ANGLES;
        self->net.time = gFrame;
    } else if (kind == MESSAGE_VELOCITY) {
        BitStream s;
        u32 bits;

        bitStreamInit(&s, message + 1);
        bitStreamSeek(&s, 3);
        self->net.pos.x = bitStreamReadFx(&s, 9, 20);
        self->net.pos.z = bitStreamReadFx(&s, 9, 20);
        self->net.pos.y = bitStreamReadFx(&s, 8, 19);
        self->net.velocity.x = bitStreamReadFx(&s, 2, 13);
        self->net.velocity.y = bitStreamReadFx(&s, 2, 13);
        self->net.velocity.z = bitStreamReadFx(&s, 2, 13);
        self->net.boost = bitStreamRead(&s, 4, FALSE);
        bits = bitStreamRead(&s, 9, FALSE);
        netHoverTakeButtons(self, bits);
        self->net.jumped = (bits & 0x100) != 0;
        self->net.kind = NET_VELOCITY;
        self->net.time = gFrame;
    } else if (kind == MESSAGE_TURN) {
        BitStream s;

        bitStreamInit(&s, message + 1);
        bitStreamSeek(&s, 3);
        self->net.heading = bitStreamRead(&s, 10, TRUE) << 10;
        netHoverTakeButtons(self, bitStreamRead(&s, 8, FALSE));
        self->net.turned = TRUE;
    } else {
        racerReceive(self, message);
    }
}

/* @implements ov0:020F45A0 ds netHoverGetWallRadius */
fx32 netHoverGetWallRadius(NetHover *self) {
    return 0x852;
}

/* @implements ov0:020F45A8 ds netHoverGetBackRadius
   of the sphere that others run into */
fx32 netHoverGetBackRadius(NetHover *self) {
    return 0x666;
}

/* @implements ov0:020F45B0 ds netHoverGetFrontRadius */
fx32 netHoverGetFrontRadius(NetHover *self) {
    return 0x4CD;
}

/* @implements ov0:020F45B8 ds netHoverGetBodyRadius */
fx32 netHoverGetBodyRadius(NetHover *self) {
    return 0x666;
}


/* @implements ov0:020F45C0 ds netHoverDestroy */
NetHover *netHoverDestroy(NetHover *self) {
    hovercraftDestroyBase(self);
    return self;
}

/* @implements ov0:020F45CC ds netHoverDelete */
NetHover *netHoverDelete(NetHover *self) {
    hovercraftDestroyBase(self);
    objectFree(self);
    return self;
}

/* @implements ov0:020F45E0 ds netHoverDrawFromDrawable
   made by the compiler: the drawable part of the racer is asked to draw, hovercraftDraw gets the whole */
asm void netHoverDrawFromDrawable(void *drawable, void *camera) {
    push {r2}
    ldr r2, =0xFFFFFFB8
    add r0, r2, r0
    pop {r2}
    mov r12, r2
    ldr r2, =hovercraftDraw
    push {r2}
    mov r2, r12
    pop {pc}
}

}
