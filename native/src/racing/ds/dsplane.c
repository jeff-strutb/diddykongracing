/* dsplane.c: how a plane of the Nintendo DS game flies. After ../src/ds/racing/hovercraft.cpp, which is named
 * for what its vehicle was taken for. */
#include "dsdrive.h"

#define STEEP 0x1E000                    /* 0x14000 and half as much */

static s32 IsOnGround(DsRacer *self) {
    s32 isOn = FALSE;
    if (self->groundWheels || self->waterWheels) {
        isOn = TRUE;
    }
    return isOn;
}

/* while nothing touches it, it goes up and down and sways, by an amount that changes at random */
static void Bob(DsRacer *self) {
    if (!self->groundWheels && !self->waterWheels && (self->isBobbing || self->bobPhase == 0)) {
        self->isBobbing = TRUE;
        self->bobPhase += self->bobRate;
        if (self->bobPhase >= 0x100000) {
            self->bobPhase = 0;
        }
        if (!(gDsFrame & 0x1F)) {
            if (self->buttons.left || self->buttons.right) {
                self->bobSizeTo = dsRandomBelow(&self->common, 0x2400) + 0x800;
            } else {
                self->bobSizeTo = dsRandomBelow(&self->common, 0x1400) + 0x400;
            }
        }
        if (!(gDsFrame & 0x3F)) {
            self->bobRate = dsRandomBelow(&self->common, 0x5000) + 0x8000;
        }
        self->bobSize = dsApproach(self->bobSize, self->bobSizeTo, 0x333);
        self->shakeRoll = dsMul(dsSin(self->bobPhase), self->bobSize);
    } else {
        self->isBobbing = FALSE;
        self->shakeRoll = dsApproach(self->shakeRoll, 0, 0x4CD);
        self->bobPhase = self->shakeRoll;
    }
    if (!self->groundWheels && !self->waterWheels && (self->isSwaying || self->sway == 0)) {
        fx32 part, sign;
        self->isSwaying = TRUE;
        self->swayPhase += self->swayRate;
        if (self->swayPhase >= 0x100000) {
            self->swayPhase = 0;
        }
        if (!(gDsFrame & 0x1F)) {
            self->swaySizeTo = 0x52;
        }
        if (!(gDsFrame & 0x3F)) {
            self->swayRate = dsRandomBelow(&self->common, 0xA000) + 0x4000;
        }
        part = self->rollPart;
        sign = part >> 31;
        self->swaySize = dsApproach(self->swaySize, self->swaySizeTo, 0x4CD);
        self->sway = dsMul(dsSin(self->swayPhase), dsMul(self->swaySize, FX_ONE - ((part ^ sign) - sign)));
    } else {
        self->isSwaying = FALSE;
        self->sway = dsApproach(self->sway, 0, 0x4CD);
    }
}

/* one frame: where it turns and leans, what the engine gives, and the velocity that comes of it */
void dsPlaneDrive(DsRacer *self) {
    DsVec sum, drag, brake, gravity, dir, lift, flat;
    fx32 sin, sin2, ceiling;
    fx32 pull = 0;
    s32 isPlayer;
    u32 isOnGround, mask;
    s32 isFast, isNear, isHigh;
    fx32 flatSpeed, share, slide, turn, along, speed, step, limit, c;

    if (self->isComputer) {
        isPlayer = TRUE;
    } else {
        isPlayer = FALSE;
    }
    dsVecZero(&gravity);
    dsVecZero(&brake);
    dsVecZero(&dir);
    dsVecZero(&sum);
    dsVecZero(&drag);
    dsVecZero(&lift);
    flat = self->velocity;
    flat.y = 0;
    flatSpeed = dsVecLength(&flat);
    if (self->spinShare || self->bubbleTime) {
        self->buttons.accel = FALSE;
        self->buttons.brake = FALSE;
        self->buttons.drift = FALSE;
        self->buttons.left = FALSE;
        self->buttons.right = FALSE;
        self->buttons.noseDown = FALSE;
        self->buttons.noseUp = FALSE;
        self->buttons.steers = 0;
        self->buttons.dives = 0;
    }
    if (self->brakeTime > 0) {
        self->brakeTime--;
        self->buttons.brake = TRUE;
    }
    Bob(self);
    if (self->isUnderCeiling) {
        self->buttons.noseUp = FALSE;
        self->buttons.dives = MAX(self->buttons.dives, 0);
    }
    self->travel = dsVecToUnit(&self->velocity, &dir);
    isOnGround = self->groundWheels | self->waterWheels;
    self->height = dsRacerHeight(self, 0x1000, 0x4CD);
    isFast = self->travel >= dsMul(self->topSpeed, 0x800);
    isNear = TRUE;
    if (!self->waterWheels && self->height >= 0x99A) {
        isNear = FALSE;
    }
    if (isFast && isNear && isOnGround && !self->spinShare && !self->knockTime
        && (self->buttons.accel || self->boost)) {
        self->isHopping = TRUE;
    }
    if (self->isHopping) {
        if (isOnGround) {
            self->hopPitch = self->pitch;
        }
        lift.x = 0;
        lift.y = 0x2C0;
        lift.z = 0;
        if ((!isOnGround && !isNear) || !isFast) {
            self->isHopping = FALSE;
        }
    }
    share = self->boost ? 0x99A : 0x1000;
    mask = self->groundWheels | self->waterWheels;
    slide = self->buttons.drift ? 0x2000 : 0x1000;
    /* after a blow it hardly follows the stick */
    self->stickSide = dsApproach(self->stickSide, self->buttons.steers, self->knockTime ? dsMul(FOLLOW_SIDE, 0xCD) : FOLLOW_SIDE);
    self->stickDown = dsApproach(self->stickDown, self->buttons.brake ? MAX(self->buttons.dives, 0) : self->buttons.dives,
                                 FOLLOW_DOWN);
    turn = dsMul(share, dsMul(self->turnRate, slide));
    if (!self->spinShare) {
        fx32 lean;
        if (!self->boostAside) {
            turn = dsMul(turn, self->stickSide);
            if (self->push < 0 && mask) {
                turn = -turn;
            }
            self->turn = dsApproach(self->turn, turn, mask ? FX_ONE : FOLLOW_LEAN);
            if (self->turn != 0) {
                DsMtx m;
                DsVec axis;

                self->heading = (self->heading + self->turn) & DS_ANGLE_MASK;
                axis.x = 0;
                axis.y = FX_ONE;
                axis.z = 0;
                c = dsSinCos(-self->turn, &sin);
                dsMtxTurnAxis(&m, &axis, sin, c);
                dsMtxApply(&self->velocity, &m, &self->velocity);
            }
        } else {
            self->heading = dsAngleLerp(self->heading, -self->boostWay.y, 0x1EC);
        }
        if (!mask) {
            lean = dsMul(self->buttons.drift ? ROLL_GREATEST : 0x20000, -self->stickSide);
            if (self->boostAside && self->boost) {
                lean = 0;
            }
            self->roll = dsApproach(self->roll, lean, FOLLOW_LEAN);
        }
    }

    if (!self->waterWheels && !self->groundWheels) {
        fx32 steep = self->buttons.drift ? STEEP : 0x14000;
        s32 isLed = TRUE;                       /* by something else than the stick */
        fx32 to;

        to = dsMul(share, steep);
        if (self->boostAside && self->boost) {
            to = self->boostWay.x;
        } else if (self->isUnderCeiling) {
            to = dsMul(-STEEP, 0xA66);
        } else if (self->knockTime) {
            to = -to;
        } else {
            isLed = FALSE;
            to = dsMul(to, -self->stickDown);
            if (self->stickDown == 0 && self->isHopping) {
                to = self->hopPitch;
            }
        }
        if (to != self->pitchTo || self->pitchShare == 0) {
            self->pitchTo = to;
            self->pitchFrom = self->pitch;
            self->pitchShare = 0;
        }
        if (!isLed) {
            self->pitchShare = 0;
            if (!self->isHopping || to != 0) {
                self->pitch = dsApproach(self->pitch, to, FOLLOW_LEAN);
            }
        } else if (!self->isHopping || self->pitchTo != 0) {
            fx32 slow;
            self->pitch = dsEaseOut(self->pitchFrom, self->pitchTo, self->pitchShare);
            slow = isPlayer ? 0xA4 : 0x25;
            if (self->inBossRace) {
                step = dsMul(0x148, FX_ONE);
            } else {
                step = 0x7B;
            }
            if (self->pitchTo == 0 && !self->hitBelow) {
                step = slow;
            }
            self->pitchShare = dsClamp(self->pitchShare + step, 0, FX_ONE);
        }
    } else {
        self->pitchShare = 0;
    }

    self->shakePitch = dsStep(self->shakePitch, flatSpeed < (isOnGround ? 0x400 : 0x1800) ? 0xF000 : 0, 0xC00);
    self->lastNose = self->nose;
    if (self->spinShare) {
        if (flatSpeed) {
            dsVecScale(dsDiv(FX_ONE, flatSpeed), &flat, &flat);
        }
        self->nose = flat;
    } else {
        fx32 slope, flatUp;
        s32 isLevel, dives;
        self->nose.x = 0;
        self->nose.y = 0;
        self->nose.z = -0x1000;
        dives = FALSE;
        isLevel = TRUE;
        if (self->pitch < 0 && self->isHopping) {
            dives = TRUE;
        }
        if (!dives && !self->waterWheels) {
            isLevel = FALSE;
        }
        c = dsSinCos(isLevel ? 0 : self->pitch, &sin2);
        dsVecTurnX(&self->nose, &self->nose, sin2, c);
        c = dsSinCos(-self->heading, &sin2);
        dsVecTurnY(&self->nose, &self->nose, sin2, c);
        flatUp = dsSqrt(self->up.x * self->up.x + self->up.z * self->up.z) >> 6;
        slope = dsAtan2(self->up.y, flatUp);
        c = dsCos(slope);
        dsSin(slope);
        pull = c * 0xEF >> 12;
    }

    self->engineOff--;
    if (self->engineOff < 0) {
        self->engineOff = 0;
    }
    along = dsClamp(dsVecDot(&self->lastNose, &dir), -0x1000, 0x1000);
    step = isOnGround ? 0x280 : 0x140;
    isHigh = FALSE;
    if (self->height > 0x800 && !isOnGround) {
        isHigh = TRUE;
    }
    {
        s32 stalls = FALSE;
        s32 climbs = FALSE;
        if (self->buttons.noseUp && isHigh) {
            climbs = TRUE;
        }
        if (climbs && self->pitch >= 0) {
            stalls = TRUE;
        }
        if (self->bubbleTime) {
            self->push = 0;
        } else if (self->buttons.accel && !self->engineOff && !self->buttons.brake && !stalls) {
            self->push = dsStep(self->push, self->topSpeed + self->boostTop, step);
        } else if (self->buttons.brake) {
            self->push = dsStep(self->push, isOnGround && self->buttons.brake ? -0x1300 : 0, dsMul(0x50, 0x2CCD));
        } else {
            if (self->buttons.noseUp) {
                if (along >= 0xB33) {
                    self->push = dsStep(self->push, 0, 0x50);
                } else {
                    self->push = dsStep(self->push, 0, dsMul(0x50, 0x1666));
                }
            }
            self->push = dsStep(self->push, 0, dsMul(dsMul(0x50, self->buttons.drift ? 0x800 : 0x4CD), dsAbs(self->buttons.steers)));
            self->push = dsStep(self->push, 0, dsMul(0x50, 0xCCD));
        }
    }
    if (self->boost) {
        self->push += dsMul(self->boostSpeed, 0x1CCD);
        self->boostTop += 0x1800;
    } else {
        self->boostTop -= 0x150;
    }
    self->boostTop = dsClamp(self->boostTop, 0, 0x4500);
    if (self->push >= 0) {
        self->push = dsClamp(self->push, 0, dsClamp(self->topSpeed + self->boostTop, 0, 0x9000));
    } else {
        self->push = dsClamp(self->push, -dsMul(self->topSpeed, 0x666), self->topSpeed + self->boostTop);
    }

    {
        DsVec old = self->velocity;
        DsVec *velocity;
        fx32 back;
        along = dsClamp(dsVecDot(&self->lastNose, &dir), -0x1000, 0x1000);
        speed = self->push;
        self->isFloating = speed < 0x3700 || speed < 0 || along < 0 || self->isUnderCeiling;
        if (self->isFloating && !self->waterWheels && !self->bubbleTime) {
            if (!self->moved) {
                gravity.x = 0;
                gravity.y = isOnGround ? 0 : -0xEF;
                gravity.z = 0;
            } else if (isOnGround && self->travel < dsMul(self->topSpeed, 0x333)) {
                fx32 dot;
                gravity.x = 0;
                gravity.y = -pull;
                gravity.z = 0;
                dot = dsVecDot(&gravity, &self->up);
                gravity.x = (fx32) (((s64) (gravity.x << 12) - (s64) self->up.x * dot) >> 12);
                gravity.y = (fx32) (((s64) (gravity.y << 12) - (s64) self->up.y * dot) >> 12);
                gravity.z = (fx32) (((s64) (gravity.z << 12) - (s64) self->up.z * dot) >> 12);
            } else if (!isOnGround) {
                gravity.x = 0;
                gravity.y = -0xEF;
                gravity.z = 0;
            }
        } else if (self->waterWheels && self->wheelsOnWater != 4) {
            gravity.x = 0;
            gravity.y = -0xEF;
            gravity.z = 0;
        }
        back = dsMul(speed, 0xC00);
        if (along > 0x800) {
            dsVecScale(-back, &self->lastNose, &brake);
        }
        if (along <= 0 && speed < 0 && self->speed > 0x1300) {
            speed = 0;
        }
        if (self->engineOff) {
            speed = 0;
        }
        dsVecScale(speed, &self->nose, &sum);
        dsVecScale(0x20, &dir, &drag);
        if (!self->wheelsOnGround) {
            drag.y = 0;
        }
        dsVecAdd(&sum, &gravity, &sum);
        dsVecAdd(&sum, &lift, &sum);
        dsVecAdd(&sum, &old, &old);
        velocity = &self->velocity;
        velocity->x = drag.x + (old.x + brake.x);
        if ((old.x ^ velocity->x) < 0) {
            velocity->x = 0;
        }
        velocity->y = drag.y + (old.y + brake.y);
        velocity->z = drag.z + (old.z + brake.z);
        if ((old.z ^ velocity->z) < 0) {
            velocity->z = 0;
        }
    }
    if (self->boostAside) {
        self->velocity.x = 0;
        self->velocity.y = 0;
        self->velocity.z = 0;
    }
    self->travel = dsVecLength(&self->velocity);
    self->isUnderCeiling = FALSE;
    if (dsRacerCeiling(self, &ceiling)) {
        fx32 gap = ceiling - self->pos.y;
        if (gap < 0) {
            self->isUnderCeiling = TRUE;
        } else if (gap < 0x1800 && self->velocity.y > 0) {
            fx32 part = dsClamp(gap, 0, 0x1800) / 0x1800;     /* 0 below the whole: it stops at once */
            self->velocity.y = dsMul(part, self->velocity.y);
        }
    }
    limit = dsAbs(self->push);
    if (self->isSliding && !self->bubbleTime) {
        if (self->travel > limit && (isOnGround || along > 0xB33)) {
            if ((self->velocity.y <= 0 && self->isFloating) || (self->isHopping && self->waterWheels)) {
                DsVec a = self->velocity;
                fx32 y = a.y;
                a.y = 0;
                if (!dsVecIsZero(&a)) {
                    dsVecNormalize(&a, &a);
                    dsVecScale(limit, &a, &a);
                }
                a.y = y;
                self->velocity = a;
                self->velocity.y = dsClamp(self->velocity.y, -0x2500, FX_MOST);
            } else {
                dsVecNormalize(&self->velocity, &dir);
                dsVecScale(limit, &dir, &self->velocity);
                self->travel = limit;
            }
        }
    } else if (along > 0xB33 || isOnGround) {
        DsVec b = self->velocity;
        b.y = 0;
        self->push = dsVecLength(&b);
        self->isSliding = TRUE;
    }
    if (self->waterWheels && !self->lastWaterWheels) {
        for (s32 i = 0; i < 4; i++) {
            self->wheelFall[i] += self->velocity.y;
        }
        self->velocity.y = 0;
    }
    self->speed = self->travel;
    self->sideSpeed = dsVecDot(&self->nose, &dir);
    self->rollPart = dsClamp(dsDiv(self->roll, ROLL_GREATEST), -0x1000, 0x1000);
}

/* the spin takes 25 frames; the engine comes back when it is over and the push is gone */
void dsPlaneUpdateSpin(DsRacer *self) {
    if (self->spinShare) {
        if (self->spinShare != FX_ONE) {
            fx32 old = self->spinAngle;
            self->spinShare += 0xA4;
            if (self->spinShare >= FX_ONE) {
                self->spinAngle = 0x100000;
                self->spinShare = FX_ONE;
            }
            self->spinAngle = dsEaseOut(0, 0x100000, self->spinShare);
            old = self->spinAngle - old;
            self->heading -= old;
        }
        self->push = dsStep(self->push, 0, 0x160);
        if (self->spinShare == FX_ONE && self->push == 0) {
            self->spinAngle = 0;
            self->spinShare = 0;
        }
    }
}

/* thrown up by a hit it dives, and spins as soon as it touches something */
void dsPlaneUpdateKnock(DsRacer *self) {
    if (self->knockTime) {
        self->knockTime--;
        if (self->waterWheels | self->groundWheels) {
            self->knockTime = 0;
            if (!self->spinShare) {
                self->spinShare = 1;
            }
        }
    }
}

void dsPlaneSpinOut(DsRacer *self) {
    self->knockTime = 30;
}

void dsPlaneWheelWays(DsRacer *self, const DsVec *wheels, DsVec *front, DsVec *back) {
    dsVecSub(&wheels[1], &wheels[0], front);
    dsVecSub(&wheels[2], &wheels[3], back);
}

/* how fast each corner falls, by the corners that touch: the far ones go on falling, so that it tips over. With three
 * of them the second takes its value by the fourth. */
void dsPlaneWheelsFall(DsRacer *self, DsVec *wheels, fx32 *fall, fx32 rise, fx32 drop) {
    u32 mask = self->groundWheels | self->waterWheels;
    u32 count = 0;
    u32 front, back;
    back = mask & 0xC;
    front = mask & 3;
    for (s32 i = 0; i < 4; i++) {
        if (mask & 1 << i) {
            count++;
        }
    }
    if (IsOnGround(self)) {
        if (self->isHopping) {
            rise = dsMul(rise, 0x548);
            drop = dsMul(drop, 0x548);
        }
        if (!self->wheelsOnWater) {
            switch (count) {
            case 0:
                break;
            case 1:
                if (back) {
                    if (mask & 4) {
                        fall[3] += rise;
                        fall[2] = drop;
                    } else {
                        fall[2] += rise;
                        fall[3] = drop;
                    }
                    fall[0] += rise;
                    fall[1] += rise;
                } else {
                    fall[2] += rise;
                    fall[3] += rise;
                    if (mask & 1) {
                        fall[1] += rise;
                        fall[0] = drop;
                    } else {
                        fall[0] += rise;
                        fall[1] = drop;
                    }
                }
                break;
            case 2:
                if (back == 0xC || front == 3) {
                    fall[2] = drop;
                    fall[3] = drop;
                    fall[0] = drop;
                    fall[1] = drop;
                } else {
                    if (mask & 4) {
                        fall[2] = drop;
                        fall[3] += rise;
                    } else {
                        fall[2] += rise;
                        fall[3] = drop;
                    }
                    if (mask & 1) {
                        fall[1] += rise;
                        fall[0] = drop;
                    } else {
                        fall[0] += rise;
                        fall[1] = drop;
                    }
                }
                break;
            case 3:
                if (back == 0xC) {
                    fall[2] = drop;
                    fall[3] = drop;
                    fall[0] = drop;
                    fall[1] = drop;
                } else {
                    if (mask & 4) {
                        fall[2] = drop;
                    } else {
                        fall[2] = rise;
                    }
                    if (mask & 8) {
                        fall[3] = drop;
                    } else {
                        fall[3] = rise;
                    }
                    if (mask & 1) {
                        fall[0] = drop;
                    } else {
                        fall[0] = rise;
                    }
                    if (mask & 8) {
                        fall[1] = drop;
                    } else {
                        fall[1] = rise;
                    }
                }
                break;
            case 4:
                for (s32 i = 0; i < 4; i++) {
                    fall[i] = drop;
                }
                break;
            }
        } else {
            s32 bits[4] = { 1, 2, 4, 8 };
            for (s32 i = 0; i < 4; i++) {
                if (!(self->groundWheels & bits[i])) {
                    dsWheelUpdate(self, wheels, fall, i);
                } else {
                    fall[i] = dsApproach(fall[i], 0, 0x400);
                }
            }
        }
    } else {
        for (s32 i = 0; i < 4; i++) {
            fall[i] = dsApproach(fall[i], 0, 0x400);
        }
    }
}

/* what is left of a step that ends at a wall: with the nose into it the hovercraft is thrown back and its engine
 * stands still for a while, otherwise it slides along */
void dsPlaneHitWall(DsRacer *self, const DsVec *normal, const DsVec *step, const DsVec *from, DsVec *velocity,
                    DsVec *to, const DsVec *dir, s64 share) {
    DsVec rest, unit, back;
    dsVecToUnit(velocity, &unit);
    dsVecDot(dir, normal);
    self->hitBelow = dsVecLongestAxis(normal) == 1 && normal->y < 0;
    rest.x = dsMulPart(step->x, share);
    rest.y = dsMulPart(step->y, share);
    rest.z = dsMulPart(step->z, share);
    dsVecMulAdd((fx32) (0LL - dsVecDot(&rest, normal)), normal, &rest, &rest);
    dsVecShiftRight(&rest, &rest, 4);
    if (!self->inChute) {
        if (dsVecDot(dir, normal) < -0x800 && !self->hitBelow) {
            self->isSliding = FALSE;
            self->engineOff = 20;
            self->push = 0;
            velocity->x = step->x;
            velocity->y = step->y;
            velocity->z = step->z;
            dsVecReflect(normal, velocity, 0x8CD);
            if (dsVecToUnit(velocity, &back) < 0x1200) {
                dsVecScale(0x1200, &back, velocity);
            }
        } else {
            dsVecMulAdd((fx32) (0LL - dsVecDot(velocity, normal)), normal, velocity, velocity);
            if (!self->hitBelow) {
                dsVecScale(0xD1F, velocity, velocity);
            }
        }
        if (!dsVecIsZero(dir)) {
            if (!self->hitBelow) {
                fx32 angle = dsAtan2(-dir->x, -dir->z);
                if (-dsAngleWay(angle, dsAtan2(-velocity->x, -velocity->z)) >= 0) {
                    self->turnLeft = 0xC000;
                } else {
                    self->turnLeft = -0xC000;
                }
            }
            if (!self->wheelsOnGround && !self->wheelsOnWater) {
                fx32 flat = dsSqrt(dsMul(dir->x, dir->x) + dsMul(dir->z, dir->z));
                fx32 newFlat = dsSqrt(dsMul(velocity->x, velocity->x) + dsMul(velocity->z, velocity->z));
                fx32 angle = dsAtan2(dir->y, flat);
                if (dsAngleWay(angle, dsAtan2(velocity->y, newFlat)) >= 0) {
                    self->pitchLeft = 0x1A000;
                } else {
                    self->pitchLeft = -0x1A000;
                }
            }
        }
    }
    dsVecAdd(from, &rest, to);
}

/* how it lies on ground with this normal, seen in the direction it goes */
void dsPlaneTilt(DsRacer *self, const DsVec *normal, fx32 heading, fx32 *pitch, fx32 *roll) {
    DsVec v;
    fx32 sin;
    fx32 c = dsSinCos(heading, &sin);
    dsVecTurnY(normal, &v, sin, c);
    if (self->waterWheels | self->groundWheels) {
        *pitch = dsAtan2(v.z, v.y);
        c = dsSinCos(-*pitch, &sin);
        dsVecTurnX(&v, &v, sin, c);
        *roll = -dsAtan2(v.x, v.y);
    }
}

/* it pushes others the harder the faster it is */
void dsPlaneUpdateWeight(DsRacer *self) {
    if (self->speed) {
        fx32 share = dsClamp(dsDiv(self->speed, self->topSpeed), 0, FX_ONE);
        self->weight = self->stats->weight + share;
    } else {
        self->weight = self->stats->weight;
    }
}

void dsPlaneSetHandling(DsRacer *self, fx32 share) {
    self->topSpeed = dsMul(self->stats->planeTopSpeed, share);
    self->lowerSpeed = self->stats->planeLowerSpeed;
    self->turnRate = self->stats->planeTurnRate;
}
