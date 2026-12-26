/* racerDriver.cpp: the driver and the wheels. The head looks around by itself on a straight; one driver has a tail and
   one has ears that swing in the wind. Then the way the wheels fall and lift the body, the messages that tell the other
   players how a racer drives, how it slides off a wall, and what the driver does, from steering to cheering. */
#include "racerbase.h"

extern "C" {

typedef void (*BoneTurn)(s32 bone, Mtx33 *m, Racer *self);
enum { TAIL_BONE = 13, EAR_BONE = 14 };
enum { DRIVER_WITH_EARS = 4, DRIVER_WITH_TAIL = 7 };

/* what the others are told of a racer */
typedef struct {
    u8 accel, brake, left, right, up, down, hop;        /* 00 */
    u8 pad07[5];
    u8 jumped;                                  /* 0C */
    u8 still;                                   /* 0D */
} ToldButtons;
typedef struct {
    Vec pos;                                    /* 00 */
    Vec velocity;                               /* 0C: four bits finer */
    fx32 pitch, heading, roll;                  /* 18 */
    s32 boost;                                  /* 24 */
    ToldButtons buttons;                        /* 28 */
} RacerTold;                                    /* 38 */
/* the buttons by their place in it: that keeps the whole of it in memory, as the ROM does */
#define TOLD_BUTTONS(told) ((ToldButtons *) ((u8 *) (told) + 0x28))
typedef struct { u8 head; u8 bits[0xF]; } WholeMessage;         /* 9 */
typedef struct { u8 head; u8 bits[0xF]; } MoveMessage;          /* 0xA */
typedef struct { u8 head; u8 bits[3]; } WayMessage;             /* 0xB */

void animPlayerAddBone(void *anim, s32 bone);
void animPlayerSetData(void *anim, BoneTurn turn, Racer *self);
void *animPlayerGetLast(void *anim);
void animStateSetPos(void *a, s32 frame);
void animPlayerUpdate(void *anim, s32 mode, fx32 speed);
s32 animPlayerGetLoops(void *anim);
void animPlayerClearLoops(void *anim);
void animPlayerStart(void *anim, void *file, s32 blend, s32 a, s32 b, s32 c);
void *assetGet(s32 id);
s16 (*driverFiles(void))[8];
void textCopy(const u16 *from, u16 *to);

void racerTurnHead(s32 bone, Mtx33 *m, Racer *self);
void racerTurnTail(s32 bone, Mtx33 *m, Racer *self);
void racerTurnEars(s32 bone, Mtx33 *m, Racer *self);

static inline void toldSetPos(RacerTold *t, const Vec *pos) {
    t->pos.x = pos->x;
    t->pos.y = pos->y;
    t->pos.z = pos->z;
}

static inline void toldSetButtons(ToldButtons *t, Racer *self) {
    t->accel = self->buttons.accel;
    t->brake = self->buttons.brake;
    t->up = self->buttons.up;
    t->down = self->buttons.down;
    t->left = self->buttons.left;
    t->right = self->buttons.right;
    t->hop = self->buttons.hop;
    t->still = self->speed < 4 && !t->accel && !t->brake;
}

static inline u32 toldGetButtons(const ToldButtons *t) {
    u32 bits = 0;
    bits |= t->accel ? 1 : 0;
    bits |= t->brake ? 2 : 0;
    bits |= t->left ? 4 : 0;
    bits |= t->right ? 8 : 0;
    bits |= t->up ? 0x10 : 0;
    bits |= t->down ? 0x20 : 0;
    bits |= t->hop ? 0x40 : 0;
    bits |= t->still ? 0x80 : 0;
    return bits;
}

static inline u32 toldGetAll(const ToldButtons *t) {
    u32 bits = toldGetButtons(t);
    bits |= t->jumped ? 0x100 : 0;
    return bits;
}

static inline void messageHead(u8 *head, s32 kind) {
    *head = kind;
    *head |= 0x80;
}

static inline void wholeMessageSet(WholeMessage *m, s32 player, const RacerTold *t) {
    BitStream s;
    messageHead(&m->head, 9);
    bitStreamInit(&s, m->bits);
    bitStreamWrite(&s, player, 3);
    bitStreamWriteFx(&s, t->pos.x, 9, 20);
    bitStreamWriteFx(&s, t->pos.z, 9, 20);
    bitStreamWriteFx(&s, t->pos.y, 8, 19);
    bitStreamWrite(&s, t->heading >> 10, 10);
    bitStreamWrite(&s, t->pitch >> 10, 10);
    bitStreamWrite(&s, t->roll >> 10, 10);
    bitStreamWrite(&s, t->boost, 4);
    bitStreamWrite(&s, toldGetAll(&t->buttons), 9);
}

static inline void moveMessageSet(MoveMessage *m, s32 player, const RacerTold *t) {
    BitStream s;
    messageHead(&m->head, 0xA);
    bitStreamInit(&s, m->bits);
    bitStreamWrite(&s, player, 3);
    bitStreamWriteFx(&s, t->pos.x, 9, 20);
    bitStreamWriteFx(&s, t->pos.z, 9, 20);
    bitStreamWriteFx(&s, t->pos.y, 8, 19);
    bitStreamWriteFx(&s, t->velocity.x, 2, 13);
    bitStreamWriteFx(&s, t->velocity.y, 2, 13);
    bitStreamWriteFx(&s, t->velocity.z, 2, 13);
    bitStreamWrite(&s, t->boost, 4);
    bitStreamWrite(&s, toldGetAll(&t->buttons), 9);
}

static inline void wayMessageSet(WayMessage *m, s32 player, const RacerTold *t) {
    BitStream s;
    messageHead(&m->head, 0xB);
    bitStreamInit(&s, m->bits);
    bitStreamWrite(&s, player, 3);
    bitStreamWrite(&s, t->heading >> 10, 10);
    bitStreamWrite(&s, toldGetButtons(&t->buttons), 8);
}

/* @implements main:0203AE50 ds racerSetUpDriver
   the bone of the head for each driver, in the plane and the car, then the hovercraft; and who turns the bones */
void racerSetUpDriver(Racer *self) {
    if (gVehicle == VEHICLE_CAR || gVehicle == VEHICLE_PLANE) {
        switch (self->setup->character) {
        case 0:
            break;
        case 1:
            self->headBone = 3;
            break;
        case 2:
            self->headBone = 4;
            break;
        case 3:
            self->headBone = 4;
            break;
        case 4:
            self->headBone = 4;
            break;
        case 5:
            self->headBone = 4;
            break;
        case 6:
            self->headBone = 4;
            break;
        case 7:
            self->headBone = 4;
            break;
        case 8:
            self->headBone = 4;
            break;
        case 9:
            self->headBone = 5;
            break;
        case 10:
            self->headBone = -1;
            break;
        case 11:
            self->headBone = 4;
            break;
        case 12:
            self->headBone = 4;
            break;
        }
    } else if (gVehicle == VEHICLE_HOVER) {
        switch (self->setup->character) {
        case 0:
            break;
        case 1:
            self->headBone = 3;
            break;
        case 2:
            self->headBone = 4;
            break;
        case 3:
            self->headBone = 4;
            break;
        case 4:
            self->headBone = 4;
            break;
        case 5:
            self->headBone = 4;
            break;
        case 6:
            self->headBone = 4;
            break;
        case 7:
            self->headBone = 4;
            break;
        case 8:
            self->headBone = 4;
            break;
        case 9:
            self->headBone = 5;
            break;
        case 10:
            self->headBone = -1;
            break;
        case 11:
            self->headBone = 4;
            break;
        case 12:
            self->headBone = 4;
            break;
        }
    }
    if (self->headBone != -1) {
        BoneTurn turn = racerTurnHead;
        if (self->setup->character == DRIVER_WITH_TAIL) {
            if (gVehicle != VEHICLE_HOVER) {
                turn = racerTurnTail;
                animPlayerAddBone(self->anim, TAIL_BONE);
                animPlayerAddBone(self->anim, TAIL_BONE + 1);
                animPlayerAddBone(self->anim, TAIL_BONE + 2);
            }
        } else if (self->setup->character == DRIVER_WITH_EARS) {
            turn = racerTurnEars;
            animPlayerAddBone(self->anim, EAR_BONE);
            animPlayerAddBone(self->anim, EAR_BONE + 2);
            animPlayerAddBone(self->anim, EAR_BONE + 1);
            animPlayerAddBone(self->anim, EAR_BONE + 3);
        }
        animPlayerAddBone(self->anim, self->headBone);
        animPlayerSetData(self->anim, turn, self);
    }
}

/* what a bone of the tail or an ear gains in speed on its way to where it wants to be */
static inline fx32 boneGain(fx32 speed, fx32 way) {
    return (way - speed) * 0x300 >> 12;
}

/* @draft main:0203B060 ds racerTurnTail
   it swings out against the way it drives, and flutters more the faster it goes */
void racerTurnTail(s32 bone, Mtx33 *m, Racer *self) {
    s32 i;
    fx32 base;
    BOOL paused;
    fx32 wind, sin, cos, out, range;
    racerTurnHead(bone, m, self);
    if (bone == TAIL_BONE || bone == TAIL_BONE + 1 || bone == TAIL_BONE + 2) {
        paused = freezeIsOn();
        if (!paused && bone == TAIL_BONE) {
            fx32 back = fxAtan2(-self->velocity.x, -self->velocity.z);
            fx32 want = -(self->heading + (back & 0xFFFFF)) << 12 >> 12;
            if (want > 0x40000 || want < -0x40000) {
                if (want > 0x40000)
                    want = -want;
                want = want * 0xE0 >> 8;
            }
            if (self->speed < 0x800)
                want = 0;
            want = (want - self->swing.tail.tilt - self->swing.tail.tiltSpeed) * 0x180 >> 12;
            self->swing.tail.tiltSpeed += want;
            self->swing.tail.tilt += self->swing.tail.tiltSpeed;
        }
        out = self->swing.tail.tilt;
        wind = FX_MulFunc(self->speed, 0x2AB);
        if (wind > 0x1000)
            wind = 0x1000;
        else if (wind < 0x80)
            wind = 0x80;
        cos = fxSinCos(wind << 6, &sin);
        switch (bone) {
        case TAIL_BONE:
            i = 0;
            base = 0;
            out = out * 0x80 >> 8;
            range = sin * 0x10000 >> 12;
            base += cos * 0x4000 >> 12;
            base += self->velocity.y * 0x2000 >> 12;
            break;
        case TAIL_BONE + 1:
            i = 1;
            base = self->swing.tail.want[0];
            out = out * 0xDD >> 8;
            range = sin * 0x18000 >> 12;
            base += cos * 0x20000 >> 12;
            base += self->velocity.y * 0x8800 >> 12;
            break;
        case TAIL_BONE + 2:
            i = 2;
            base = self->swing.tail.want[1];
            range = sin * 0x20000 >> 12;
            base += cos * 0x37000 >> 12;
            base += self->velocity.y * 0xC000 >> 12;
            break;
        }
        out -= self->headY * cos >> 12;
        if (!paused) {
            if (self->swing.tail.time[i] == 0) {
                self->swing.tail.time[i] = 2 + randomBelow(&gRandom, 5);
                self->swing.tail.want[i] = base + randomBelow(&gRandom, range) - (range >> 1);
            }
            fx32 *now = &self->swing.tail.now[i];
            self->swing.tail.speed[i] += boneGain(self->swing.tail.speed[i], self->swing.tail.want[i] - *now);
            *now += self->swing.tail.speed[i];
            self->swing.tail.time[i]--;
        }
        {
            Vec angle;
            angle.x = self->swing.tail.now[i];
            angle.y = -out;
            angle.z = 0;
            mtx33FromAngles(m, &angle);
        }
    }
}

/* @draft main:0203B2D0 ds racerTurnEars
   two of two bones each; they stay behind when the head turns */
void racerTurnEars(s32 bone, Mtx33 *m, Racer *self) {
    racerTurnHead(bone, m, self);
    if (bone == EAR_BONE || bone == EAR_BONE + 1 || bone == EAR_BONE + 2 || bone == EAR_BONE + 3) {
        BOOL paused = freezeIsOn();
        Vec axis;
        Mtx33 turn;
        s32 side;
        s32 i;
        fx32 range, base, cos, sin, s, c, wind;
        switch (bone) {
        case EAR_BONE:
        case EAR_BONE + 2:
            side = 1;
            break;
        case EAR_BONE + 1:
        case EAR_BONE + 3:
            side = 0;
            break;
        }
        wind = FX_MulFunc(self->speed, 0x2AB);
        if (wind > 0x1000)
            wind = 0x1000;
        else if (wind < 0x80)
            wind = 0x80;
        cos = fxSinCos(wind << 6, &sin);
        switch (bone) {
        case EAR_BONE:
        case EAR_BONE + 1:
            i = 0;
            base = 0;
            range = sin * 0x4000 >> 12;
            base -= sin * 0x4000 >> 12;
            base += cos * 0x4000 >> 12;
            break;
        case EAR_BONE + 2:
        case EAR_BONE + 3:
            i = 1;
            base = self->swing.ears.want[side][0];
            range = sin * 0x10000 >> 12;
            base -= sin * 0xF000 >> 12;
            base += cos * 0x8000 >> 12;
            break;
        }
        if (!paused) {
            if (self->swing.ears.time[side][i] == 0) {
                self->swing.ears.time[side][i] = 2 + randomBelow(&gRandom, 5);
                self->swing.ears.want[side][i] = base + randomBelow(&gRandom, range) - (range >> 1);
            }
            self->swing.ears.speed[side][i] +=
                boneGain(self->swing.ears.speed[side][i], self->swing.ears.want[side][i] - self->swing.ears.now[side][i]);
            self->swing.ears.now[side][i] += self->swing.ears.speed[side][i];
            self->swing.ears.time[side][i]--;
        }
        c = fxSinCos(self->headY * cos >> 12, &s);
        MTX_RotY33_(&turn, s, c);
        vecScaleRounded(0x1000, &turn, &axis);
        c = fxSinCos(self->swing.ears.now[side][i], &s);
        MTX_RotAxis33(&turn, &axis, s, c);
        mtx33Mul(m, &turn, m);
    }
}

/* @implements main:0203B4DC ds racerTurnHead
   ahead while the driver has something to do; on a straight it looks somewhere for a while, the less the faster it goes */
void racerTurnHead(s32 bone, Mtx33 *m, Racer *self) {
    if (bone == self->headBone) {
        Mtx33 turn;
        Vec angle;
        BOOL paused = freezeIsOn();
        if (self->state != 0) {
            self->headWantX = 0;
            self->headWantY = 0;
            self->headPart = 0x300;
            self->headTime = 150;
        } else if (!paused) {
            if (self->headTime == 0 && self->straight) {
                fx32 fast = FX_MulFunc(self->speed, 0x2AB);
                if (fast > 0x1000)
                    fast = 0x1000;
                self->headTime = 5 + randomBelow(&gRandom, 60 - (fast * 30 >> 12));
                self->headWantX = ((0x1000 - fast) * -0x5000 >> 12)
                    + randomBelow(&gRandom, 0x20000 - (fast * 0x10000 >> 12) - ((0x1000 - fast) * -0x5000 >> 12));
                self->headWantY = randomBelow(&gRandom, 0x60000) - 0x30000;
                self->headWantY = self->headWantY * (0x1000 - (fast * 0x500 >> 12)) >> 12;
                self->headPart = randomBetween(&gRandom, 0x20, 0x260) + 0x20;
                self->headPart += fast * 0x390 >> 12;
            } else
                self->headTime--;
        }
        if (!paused) {
            fx32 step = self->headWantX - self->headX;
            step = step * self->headPart >> 12;
            self->headX += step;
            step = self->headWantY - self->headY;
            step = step * self->headPart >> 12;
            self->headY += step;
        }
        angle.x = self->headX;
        angle.y = self->headY;
        angle.z = 0;
        mtx33FromAngles(&turn, &angle);
        mtx33Mul(&turn, m, m);
    }
}

/* @implements main:0203B6D0 ds racerGetWheelWays
   along the wheels and across them, both sides added */
void racerGetWheelWays(Racer *self, Vec *wheels, Vec *ahead, Vec *aside) {
    Vec a;
    Vec b;
    VEC_Subtract(&wheels[1], &wheels[0], &a);
    VEC_Subtract(&wheels[2], &wheels[3], &b);
    VEC_Add(&a, &b, ahead);
    VEC_Subtract(&wheels[1], &wheels[2], &a);
    VEC_Subtract(&wheels[0], &wheels[3], &b);
    VEC_Add(&a, &b, aside);
}

/* @implements main:0203B724 ds racerGetSlopeWays */
void racerGetSlopeWays(Racer *self, Vec *wheels, Vec *ahead, Vec *aside) {
    Vec a;
    Vec b;
    VEC_Subtract(&wheels[1], &wheels[0], &a);
    VEC_Subtract(&wheels[2], &wheels[3], &b);
    VEC_Add(&a, &b, ahead);
    VEC_Subtract(&wheels[1], &wheels[2], &a);
    VEC_Subtract(&wheels[0], &wheels[3], &b);
    VEC_Add(&a, &b, aside);
}

/* @implements main:0203B778 ds racerUpdateWheel
   water lifts it, without water it falls */
BOOL racerUpdateWheel(Racer *self, Vec *wheels, fx32 *fall, s32 wheel) {
    fx32 deep = gVehicle == VEHICLE_HOVER ? 0x28F : 0x23D;
    fx32 rate = gVehicle == VEHICLE_HOVER ? 0x6400 : 0x7249;
    fx32 want = -0x23D;
    fx32 was = fall[wheel];
    fx32 water, part;
    water = self->wheelWater[wheel];
    if (water != NO_WATER)
        want = water - deep - wheels[wheel].y;
    want = fxClamp(FX_MulFunc(want, rate), -0x1000, 0x1000);
    part = FX_MulFunc(0x548, racerAbs(want));
    fall[wheel] = fxApproach(was, FX_MulFunc(want, 0x1800), part);
    return TRUE;
}

/* @implements main:0203B81C ds racerUpdateWheels
   those that touch nothing fall by more, less on a slope; the others rest. The game's mistake: on water && stands for &,
   so with one wheel on the ground all rest */
void racerUpdateWheels(Racer *self, Vec *wheels, fx32 *fall, fx32 more, fx32 rest) {
    u8 on;
    s32 count, i;
    fx32 less, lean;
    on = self->groundWheels;
    on |= self->waterWheels;
    count = 0;
    for (i = 0; i < 4; i++)
        if (on & (1 << i))
            count++;
    lean = self->roll << 12 >> 12;
    if (lean < 0) {
        lean = fxCos(FX_MulFunc(-lean, 0x40) << 6);
        less = lean * more >> 12;
    } else if (lean >= 0) {
        lean = fxCos(FX_MulFunc(lean, 0x40) << 6);
        less = lean * more >> 12;
    }
    if (self->bubbleTime != 0 || self->hopping) {
        for (i = 0; i < 4; i++)
            fall[i] = 0;
    } else if (self->wheelsOnWater != 0) {
        for (i = 0; i < 4; i++) {
            if (self->groundWheels && (1 << i))
                fall[i] = fxApproach(fall[i], 0, 0x400);
            else
                self->updateWheel(wheels, fall, i);
        }
    } else if (count == 0) {
        if (self->noFriction) {
            for (i = 0; i < 4; i++)
                fall[i] = 0;
        } else {
            for (i = 0; i < 4; i++) {
                if (self->control != 1)
                    fall[i] -= fall[i] * 0x100 >> 12;
                else
                    fall[i] += more;
            }
        }
    } else if (count == 1) {
        for (i = 0; i < 4; i++) {
            if (!(on & (1 << i)))
                fall[i] += more;
            else
                fall[i] = rest;
        }
    } else if (count == 2) {
        if ((on & 3) == 3) {
            fall[3] += more;
            fall[2] += more;
            fall[0] = rest;
            fall[1] = rest;
        } else if ((on & 6) == 6) {
            fall[0] += less;
            fall[3] += less;
            fall[1] = rest;
            fall[2] = rest;
        } else if ((on & 0xC) == 0xC) {
            fall[1] += more;
            fall[0] += more;
            fall[2] = rest;
            fall[3] = rest;
        } else if ((on & 9) == 9) {
            fall[2] += less;
            fall[1] += less;
            fall[3] = rest;
            fall[0] = rest;
        } else {
            for (i = 0; i < 4; i++)
                fall[i] = rest;
        }
    } else if (count == 3) {
        for (i = 0; i < 4; i++) {
            if (!(on & (1 << i)))
                fall[i] = 0;
            else
                fall[i] = rest;
        }
    } else if (count == 4) {
        for (i = 0; i < 4; i++)
            fall[i] = rest;
    }
}

/* @implements main:0203BA34 ds racerGetObjectKind
   the number of the object for a vehicle; control 3, over the network, has its own */
s32 racerGetObjectKind(s32 vehicle, s32 control) {
    switch (vehicle) {
    case VEHICLE_CAR:
        if (control == CONTROL_NETWORK)
            return 0xFA;
        return 0xF7;
    case VEHICLE_HOVER:
        if (control == CONTROL_NETWORK)
            return 0xFB;
        return 0xF8;
    case VEHICLE_PLANE:
        if (control == CONTROL_NETWORK)
            return 0xFC;
        return 0xF9;
    }
    return 0;
}

/* @implements main:0203BA6C ds racerShowGhostName
   the ghost's own name goes into the table of names, to be shown with that number */
void racerShowGhostName(Racer *self, s32 number) {
    if (self->ghost)
        textCopy(self->ghost->name, gameNames[number]);
}

/* @draft main:0203BA8C ds racerSendState
   by turns where it points and how fast it goes; the bit of the receiver in sendWhole says which */
void racerSendState(Racer *self, s32 to, BOOL all) {
    RacerTold told;
    WholeMessage whole;
    MoveMessage move;
    void *message;
    s32 bit, size;
    toldSetPos(&told, &self->pos);
    toldSetButtons(TOLD_BUTTONS(&told), self);
    if (self->jumped)
        self->sendWhole |= 1 << to;
    told.boost = self->boostTold;
    self->boostTold = 0;
    told.buttons.jumped = self->jumped;
    self->jumped = FALSE;
    bit = 1 << to;
    if (self->sendWhole & bit) {
        told.heading = self->heading;
        told.pitch = self->pitch;
        told.roll = self->roll;
        wholeMessageSet(&whole, self->player, &told);
        message = &whole;
        size = 15;
    } else {
        vecShiftRight(&self->velocity, &told.velocity, 4);
        moveMessageSet(&move, self->player, &told);
        message = &move;
        size = 16;
    }
    self->sendWhole ^= bit;
    if (!all)
        netMessagesPost(gNet, message, size, bit);
    else
        netMessagesPost(gNet, message, size, 0xFFFF);
    self->sentTime[to] = gFrame;
}

/* @implements main:0203BDDC ds racerSendWay
   the short one: its buttons and where it points */
void racerSendWay(Racer *self, s32 to, BOOL all) {
    RacerTold told;
    WayMessage m;
    toldSetButtons(TOLD_BUTTONS(&told), self);
    told.heading = self->heading;
    wayMessageSet(&m, self->player, &told);
    if (!all)
        netMessagesPost(gNet, &m, 4, 1 << to);
    else
        netMessagesPost(gNet, &m, 4, 0xFFFF);
}

/* @implements main:0203BF30 ds racerSlideOff
   what is left of a move after it met a wall goes along the wall; the racer is turned a little to the side it goes */
void racerSlideOff(Racer *self, const Vec *normal, const Vec *move, const Vec *at, Vec *velocity, Vec *out, const Vec *was, s64 part) {
    Vec left;
    left.x = FX_Mul32x64c(move->x, part);
    left.y = FX_Mul32x64c(move->y, part);
    left.z = FX_Mul32x64c(move->z, part);
    VEC_MultAdd(-VEC_DotProduct(&left, normal), normal, &left, &left);
    if (!self->inChute && !self->noFriction) {
        VEC_MultAdd(-VEC_DotProduct(velocity, normal), normal, velocity, velocity);
        if (!vecIsZero(was)) {
            fx32 before = fxAtan2(-was->x, -was->z);
            fx32 after = fxAtan2(-velocity->x, -velocity->z);
            if (-angleWay(before, after) >= 0)
                self->slideAngle = 0x8000;
            else
                self->slideAngle = -0x8000;
            if (gVehicle == VEHICLE_HOVER)
                self->slideAngle = FX_MulFunc(self->slideAngle, 0x1800);
        }
    }
    VEC_Add(at, &left, out);
}

/* @implements main:0203C010 ds racerIsPlayer */
BOOL racerIsPlayer(Racer *self) {
    return !self->setup->isComputer;
}

/* @implements main:0203C024 ds racerIsComputer */
BOOL racerIsComputer(Racer *self) {
    return self->setup->isComputer;
}

/* @implements main:0203C02C ds racerIsMine */
BOOL racerIsMine(Racer *self) {
    return racerIsLocal(self);
}

/* @implements main:0203C040 ds racerSetSoundOn */
void racerSetSoundOn(Racer *self, u8 on) {
    self->soundOn = on;
}

/* @implements main:0203C04C ds racerGetSoundOn */
u8 racerGetSoundOn(Racer *self) {
    return self->soundOn;
}

/* @implements main:0203C058 ds racerUpdateFlame */
void racerUpdateFlame(Racer *self) {
    racerPlaceFlame(self);
}

/* @implements main:0203C060 ds racerDoNothing3 */
void racerDoNothing3(Racer *self) {
}

/* @implements main:0203C064 ds racerCanBeHit */
BOOL racerCanBeHit(Racer *self) {
    if (!racerHasShieldInline(self)) {
        BOOL safe = self->hurtWait > 0 || self->inChute;
        if (!safe && self->auras[self->shieldAura].kind != 4 && !racerIsHelpless(self))
            return TRUE;
    }
    return FALSE;
}

/* @implements main:0203C0BC ds racerIsHelpless
   spun, caught in a bubble, thrown aside or flattened */
BOOL racerIsHelpless(Racer *self) {
    if (self->spinFall != 0 || self->bubbleTime != 0 || self->thrown != 0 || self->squashTime >= 0)
        return TRUE;
    return FALSE;
}

/* @implements main:0203C0EC ds racerHasShield */
BOOL racerHasShield(Racer *self) {
    return racerHasShieldInline(self);
}

/* @implements main:0203C110 ds racerUpdateState
   the driver steers (0), or an animation runs and leads back to that; in the fourth lap the driver cheers (5) */
void racerUpdateState(Racer *self) {
    BOOL again;
    do {
        again = FALSE;
        switch (self->state) {
        case 0: {
            void *steer = animPlayerGetLast(self->anim);
            if (self->lap == 4) {
                self->setState(5);
                again = TRUE;
            } else if (steer)
                animStateSetPos(steer, self->getSteerFrame(steer));
            break;
        }
        case 1:
            animPlayerUpdate(self->anim, 2, 0x200);
            break;
        case 8:
            animPlayerUpdate(self->anim, 2, -0x200);
            if (animPlayerGetLoops(self->anim)) {
                self->setState(0);
                again = TRUE;
            }
            break;
        case 2:
            animPlayerUpdate(self->anim, 2, 0x200);
            if (animPlayerGetLoops(self->anim)) {
                self->setState(0);
                again = TRUE;
            }
            break;
        case 3:
            animPlayerUpdate(self->anim, 2, 0x1000);
            if (animPlayerGetLoops(self->anim)) {
                self->setState(0);
                again = TRUE;
            }
            break;
        case 4:
            animPlayerUpdate(self->anim, 4, self->cheerSpeed * 0x600 >> 12);
            self->cheerSpeed = self->cheerSpeed * 0x800 >> 12;
            if (self->cheerSpeed < 0xC00)
                self->cheerSpeed = 0xC00;
            if (animPlayerGetLoops(self->anim) >> 1 == 1) {
                self->setState(0);
                again = TRUE;
            }
            break;
        case 5:
            animPlayerUpdate(self->anim, 3, self->cheerSpeed);
            self->cheerSpeed += self->cheerWay * 0x20;
            if (self->cheerWay > 0) {
                if (self->cheerSpeed > 0x1600)
                    self->cheerWay = -1;
            } else if (self->cheerSpeed < 0x1300)
                self->cheerWay = 1;
            break;
        case 6:
        case 7:
            break;
        }
    } while (again);
}

/* @implements main:0203C2A8 ds racerSetState
   each driver has a row of animations, the second for state 0; 7 and 8 go on with the one there is */
void racerSetState(Racer *self, s32 state) {
    s32 file = -1;
    s32 blend = 0;
    s16 (*rows)[8] = driverFiles();
    switch (state) {
    case 0:
        blend = 6;
        file = rows[self->setup->character][1];
        break;
    case 1:
        blend = 5;
        file = rows[self->setup->character][2];
        break;
    case 2:
        blend = 4;
        file = rows[self->setup->character][3];
        break;
    case 3:
        if (self->state != 6) {
            blend = 2;
            file = rows[self->setup->character][4];
        }
        break;
    case 4:
        file = rows[self->setup->character][5];
        break;
    case 5:
        blend = 20;
        file = rows[self->setup->character][6];
        self->cheerSpeed = 0x1300;
        self->cheerWay = 1;
        break;
    case 6:
        blend = 7;
        file = rows[self->setup->character][7];
        break;
    case 7:
        animPlayerClearLoops(self->anim);
        break;
    case 8:
        animPlayerClearLoops(self->anim);
        break;
    }
    self->state = state;
    if (file != -1)
        animPlayerStart(self->anim, assetGet(file), blend, 0, 3, 0);
}

}
