/* dscar.c: how a car of the Nintendo DS game drives: its engine, its brakes, how it turns and drifts. After
 * ../src/ds/racing/car.cpp and carsetup.cpp. */
#include "dsdrive.h"

#define BODY_MOST (750 * 2 << 4)         /* a frame's turn of the body against the car, at most: carUpdate */

void dsCarTurnAround(DsRacer *self, s32 frames, s32 toRight) {
    dsRacerSlowDown(self, frames);
    dsRacerThrowAside(self, toRight ? 0x1000 : -0x1000);
}

/* the car's movement: steering, drift, engine, brakes, drag and what they make of the velocity */
void dsCarDrive(DsRacer *self) {
    DsVec velocity, sideways, braking, push, drag, side, forward, backward, dir, up;
    DsMtx m, world;
    DsVec flat, flatDir, turn;
    fx32 s, c, dragPower, height;
    fx32 sideGrip, turnGrip, slowness, power;
    s32 backwards;
    fx32 atTop, best;
    DsVec *nose;
    s32 burnout, offLimit;
    fx32 speed, steer, with;
    s32 fast, squashed;
    fx32 angle, forwardSpeed, grip, slide, top, a, b;
    s32 slow, inAir, reversing, shakes;
    s32 i;

    up.x = self->up.x;
    up.y = self->up.y;
    up.z = self->up.z;
    if (self->noFriction) {
        up.x = 0;
        up.y = FX_ONE;
        up.z = 0;
    }
    steer = 0;
    sideGrip = 0x400;
    forwardSpeed = 0;
    turnGrip = 0x180;
    backwards = FALSE;
    dsVecZero(&push);
    dsVecZero(&braking);
    dsVecZero(&sideways);
    dsVecZero(&velocity);
    dsVecZero(&drag);
    dsVecZero(&dir);
    turn.x = 0;
    turn.y = -self->heading;
    turn.z = 0;
    dsMtxFromAngles(&world, &turn);
    c = dsSinCos(-self->steerAngle, &s);
    dsMtxTurnAxis(&m, &up, s, c);
    dsMtxApply(&self->forward, &m, &forward);
    speed = dsVecToUnit(&self->velocity, &dir);
    if (speed) {
        forwardSpeed = dsMul(speed, dsVecDot(&forward, &dir));
    }

    if (self->driver == DS_COMPUTER) {
        DsVec v1 = self->velocity;
        v1.y = 0;
        if (dsVecToUnit(&v1, &v1) < 0x100) {
            self->reversing = TRUE;
        }
    } else if (self->buttons.brakePressed) {
        DsVec v2 = self->velocity;
        v2.y = 0;
        if (dsVecToUnit(&v2, &v2) < 0x100) {
            self->reversing = TRUE;
        }
    } else if (!self->buttons.brake || self->buttons.accel) {
        self->reversing = forwardSpeed < 0;
    }
    if (self->wheelsOnGround) {
        self->airTime = 0;
    } else {
        self->airTime++;
    }

    with = self->driftDir * self->buttons.steers;
    burnout = FALSE;
    if (self->buttons.accel && self->buttons.brake && !self->boost && self->squashTime < 0) {
        burnout = TRUE;
    }
    fast = speed >= self->stats->driftSpeed;
    slow = speed < FX_ONE;
    offLimit = TRUE;
    if (forwardSpeed <= self->topSpeed && !self->boost) {
        offLimit = FALSE;
    }
    reversing = !self->buttons.accel && self->buttons.brake && forwardSpeed < 0;
    inAir = TRUE;
    if (!reversing && !self->noFriction && self->squashTime < 0 && self->airTime <= 16) {
        inAir = FALSE;
    }
    squashed = self->squashTime >= 0;
    if (self->thrown != 0 && self->thrown < FX_ONE) {
        self->buttons.left = FALSE;
        self->buttons.right = FALSE;
        self->buttons.accel = FALSE;
        self->buttons.brake = FALSE;
        self->buttons.drift = FALSE;
        self->buttons.steers = 0;
    }

    if (with == -FX_ONE && self->driftTime && !inAir) {
        self->driftTime--;
        if (self->driftTime == 0) {
            dsCarTurnAround(self, 60, self->driftDir == 1);
        }
    } else {
        self->driftTime = 60;
    }
    if (self->buttons.drift && ((self->driftDir == 0 && fast) || (self->driftDir != 0 && !slow)) && !inAir) {
        if (self->driftDir == 0) {
            self->driftTime = 60;
            self->driftDir = self->buttons.left ? -1 : self->buttons.right;
        }
    } else if (self->driftDir) {
        self->driftDir = 0;
    }
    self->notDrifting = self->driftDir == 0;
    self->straight = self->driftDir == 0;
    if (self->slowTime) {
        a = dsLerp(0x333, 4, dsDivideWhole(self->slowTime, self->slowTotal));
        turnGrip = dsMul(a, turnGrip);
        sideGrip = dsMul(a, 0x400);
    }

    slowness = dsClamp(dsDiv(0x9000 - forwardSpeed, 0x9000), 0, 0x7FFFFFFF);
    if (!self->inChute && (self->driftDir || self->buttons.steers)) {
        fx32 atRest, factor;
        if (self->driftDir) {
            sideGrip = 0;
        }
        dsMtxTurnAxis(&m, &up, FX_ONE, 0);
        dsMtxApply(&forward, &m, &side);
        s = dsVecDot(&side, &dir);
        atRest = self->steerSlow;
        atTop = self->steerFast;
        factor = burnout || (self->buttons.brake && !self->buttons.accel) ? 0x2666 : 0x1000;
        atRest = dsMul(atRest, factor);
        atTop = dsMul(atTop, factor);
        if (self->driftDir) {
            /* more with the stick to the side it drifts to, none with it all the way to the other */
            factor = with > 0 ? FX_ONE + dsMul(with, 0x4CD) : FX_ONE + with;
            atRest = dsMul(atRest, factor);
            atTop = dsMul(atTop, factor);
            turnGrip = dsMul(turnGrip, with > 0 ? FX_ONE : FX_ONE + with);
        } else {
            turnGrip = dsMul(turnGrip, burnout ? 0x3000 : 0x1000);
        }
        if (offLimit && atTop) {
            atTop = 0x4800;
        }
        steer = atTop + dsMul(atRest - atTop, slowness);
        steer = dsMul(steer, FX_ONE - dsAbs(s));
        steer = dsMul(steer, self->driftDir ? self->driftDir * FX_ONE : self->buttons.steers);
    }
    self->steerAngle = dsApproach(self->steerAngle, steer, FOLLOW_SIDE);
    c = dsSinCos(-self->steerAngle, &s);
    dsMtxTurnAxis(&m, &up, s, c);
    dsMtxApply(&self->forward, &m, &forward);
    c = dsSinCos(self->steerAngle + 0x80000, &s);
    dsMtxTurnAxis(&m, &up, s, c);
    dsMtxApply(&self->forward, &m, &backward);

    if (!self->bubbleTime) {
        if (self->wheelsOnGround || self->noFriction) {
            DsVec slope, limit;
            a = dsSqrt(up.x * up.x + up.z * up.z) >> 6;
            a = dsAtan2(up.y, a);
            grip = dsAbs(dsSin(a));
            grip = grip * grip >> 12;
            slide = dsCos(a) * 0x400 >> 12;
            if (self->inChute) {
                slide = 0;
                grip = FX_ONE;
            }
            if (!self->noFriction && self->moved && !self->still) {
                dsVecScale(dsMul(slide, up.y), &up, &slope);
                slope.y -= slide;
                if (dsAbs(slope.x) < 0x10) {
                    slope.x = 0;
                }
                if (dsAbs(slope.y) < 0x10) {
                    slope.y = 0;
                }
                if (dsAbs(slope.z) < 0x10) {
                    slope.z = 0;
                }
            } else if (!self->wheelsOnGround && !self->wheelsOnWater) {
                slope.x = 0;
                slope.y = -0x400;
                slope.z = 0;
            } else {
                slope.x = 0;
                slope.y = 0;
                slope.z = 0;
            }
            if (dir.x || dir.z) {
                fx32 along, limitDot;
                dsMtxTurnAxis(&m, &up, FX_ONE, 0);
                dsMtxApply(&forward, &m, &side);
                s = dsVecDot(&side, &dir);
                along = dsVecDot(&forward, &dir);
                if (self->driftDir) {
                    angle = dsMul(burnout ? 0x2400 : 0x1800, with < 0 ? FX_ONE + with : FX_ONE);
                    if (s >= 0) {
                        angle = -angle;
                    }
                } else if (self->boost) {
                    dsMtxApply(&forward, &m, &side);
                    s = dsVecDot(&side, &dir);
                    angle = s < 0 ? 0x3000 : -0x3000;
                } else {
                    fx32 back;
                    best = 0;
                    nose = NULL;
                    along = dsVecDot(&forward, &dir);
                    back = dsVecDot(&backward, &dir);
                    if (along < 0 && back < 0) {
                        angle = 0;
                    } else if (along >= 0 && back >= 0) {
                        if (along >= back) {
                            best = along;
                            nose = &forward;
                        } else {
                            best = back;
                            backwards = TRUE;
                            nose = &backward;
                        }
                    } else if (along >= 0) {
                        best = along;
                        nose = &forward;
                    } else if (back >= 0) {
                        best = back;
                        nose = &backward;
                        backwards = TRUE;
                    }
                    if (nose) {
                        angle = dsAbs(turnGrip * best) >> 8;
                        dsMtxApply(nose, &m, &side);
                        s = dsVecDot(&side, &dir);
                        if (s >= 0) {
                            angle = -angle;
                        }
                        /* the product is thrown away: backwards the car turns as it does forward */
                        dsMul(angle, backwards ? -FX_ONE : FX_ONE);
                    }
                }
                a = angle * grip >> 12;
                limitDot = dsCos(a);
                if (along == limitDot
                    || ((along ^ limitDot) >= 0
                        && ((along > 0 && limitDot < along) || (along < 0 && limitDot > along)))) {
                    dsVecScale(speed, &forward, &velocity);
                } else {
                    c = dsSinCos(a, &s);
                    dsMtxTurnAxis(&m, &up, s, c);
                    dsMtxApply(&self->velocity, &m, &velocity);
                }
            }
            dsVecToUnit(&velocity, &dir);
            top = self->topSpeed + self->topSpeedBonus;
            if (self->driftDir) {
                top = self->topSpeed + 0x250;
            }
            a = burnout ? 0xB33 : 0x1000;
            a = dsMul(a, squashed ? 0x900 : 0x1000);
            top = dsMul(top, a);
            power = self->power + self->powerBonus;
            if (self->boost) {
                dsVecScale(self->boostSpeed, &forward, &push);
            } else if (burnout) {
                fx32 half = dsMul(power, 0x800);
                if (forwardSpeed < 0) {
                    a = dsMul(half, grip);
                } else if (forwardSpeed < top) {
                    a = dsMul(dsMul(half, dsCos(dsMul(dsDiv(forwardSpeed, top), 0x40000))), grip);
                } else {
                    a = dsSpeedDrag(forwardSpeed, top, FX_ONE, 0x140, grip);
                }
                dsVecScale(a, &forward, &push);
            } else if (!self->buttons.accel && self->buttons.brake) {
                if (self->reversing) {
                    if (forwardSpeed > -0x2000) {
                        a = dsCos(dsDiv(forwardSpeed << 6, -0x2000)) * 0x200 >> 12;
                        dsVecScale(a * grip >> 12, &backward, &push);
                    } else {
                        dsVecScale(dsSpeedDrag(forwardSpeed, self->reversing ? -0x2000 : 0, FX_ONE, 0x100, grip),
                                   &forward, &push);
                    }
                } else if (speed) {
                    a = dsCos(dsDiv(speed << 6, top)) * 0x400 >> 12;
                    if (a < 0x200) {
                        a = 0x200;
                    }
                    dsVecScale(-(a * grip >> 12), &dir, &braking);
                }
            } else if (self->buttons.accel && !self->buttons.brake) {
                if (forwardSpeed < 0) {
                    a = dsDiv(dsAbs(forwardSpeed), top);
                    a = dsMulShort(a, power);
                    a += power;
                    a = dsMulShort(a, grip);
                } else if (self->speed < top) {
                    a = dsCos(dsDiv(self->speed << 6, top));
                    a = dsMulShort(dsMulShort(a, power), grip);
                } else {
                    a = dsSpeedDrag(self->speed, top, FX_ONE, 0x140, grip);
                }
                dsVecScale(a, &forward, &push);
            } else if (!self->buttons.accel && !self->buttons.brake) {
                a = dsClamp(dsDiv(dsAbs(forwardSpeed), FX_ONE), 0x20, 0x1000);
                a = dsClamp(dsMul(dsMul(0x190, a), grip), 0x15, 0x7FFFFFFF);
                dsVecScale(-a, &dir, &braking);
            }

            dsVecAdd(&push, &velocity, &velocity);
            dsVecAdd(&slope, &velocity, &velocity);
            a = dsVecToUnit(&velocity, &dir);
            dragPower = 0;
            if (dsRacerDrag(self, &dragPower, dsDiv(a, self->topSpeed))) {
                dragPower = grip * dragPower >> 12;
                dsVecScale(-dragPower, &dir, &drag);
            }
            if (dir.x || dir.z) {
                dsVecScale(dsMulShort(dsVecDot(&self->forward, &dir), a), &self->forward, &limit);
                c = dsSinCos(0x40000 - (self->steerAngle >> 1), &s);
                dsMtxTurnAxis(&m, &up, s, c);
                dsMtxApply(&self->forward, &m, &side);
                s = dsVecDot(&side, &dir);
                b = -(grip * sideGrip >> 12);
                s = s >= 0 ? FX_ONE : -FX_ONE;
                dsMtxTurnAxis(&m, &up, s, 0);
                dsMtxApply(&self->forward, &m, &sideways);
                dsVecScale(b, &sideways, &sideways);
                if (!self->driftDir && !self->noFriction) {
                    a = sideways.x;
                    a += velocity.x;
                    velocity.x = a;
                    if (sideways.x >= 0) {
                        if (velocity.x > limit.x) {
                            velocity.x = limit.x;
                        }
                    } else {
                        if (velocity.x < limit.x) {
                            velocity.x = limit.x;
                        }
                    }
                    a = sideways.y;
                    a += velocity.y;
                    velocity.y = a;
                    a = sideways.z;
                    a += velocity.z;
                    velocity.z = a;
                    if (sideways.z >= 0) {
                        if (velocity.z > limit.z) {
                            velocity.z = limit.z;
                        }
                    } else {
                        if (velocity.z < limit.z) {
                            velocity.z = limit.z;
                        }
                    }
                }
            }
            self->velocity.x = braking.x + (velocity.x + drag.x);
            if ((velocity.x ^ self->velocity.x) < 0) {
                self->velocity.x = 0;
            }
            self->velocity.y = braking.y + (velocity.y + drag.y);
            if ((velocity.y ^ self->velocity.y) < 0) {
                self->velocity.y = 0;
            }
            self->velocity.z = braking.z + (velocity.z + drag.z);
            if ((velocity.z ^ self->velocity.z) < 0) {
                self->velocity.z = 0;
            }
        } else {
            if (self->wheelsOnWater != 4 && !self->bubbleTime) {
                self->velocity.y -= 0x400;
            }
            if (!self->spinFall && !self->bubbleTime && self->velocity.y && self->wheelsOnWater == 4) {
                for (i = 0; i < 4; i++) {
                    self->wheelFall[i] += self->velocity.y;
                }
                self->velocity.y = 0;
            }
            if (self->wheelsOnWater) {
                flat.x = self->velocity.x;
                flat.y = self->velocity.y;
                flat.z = self->velocity.z;
                flat.y = 0;
                dsVecScale(dsVecToUnit(&flat, &flatDir) * 0xF00 >> 12, &flatDir, &flat);
                flat.y = self->velocity.y;
                self->velocity.x = flat.x;
                self->velocity.y = flat.y;
                self->velocity.z = flat.z;
                a = dsMulDown(self->steerAngle, 0x180);
                if (self->buttons.brake || self->buttons.accel) {
                    if (self->buttons.brake && !self->buttons.accel) {
                        a = -a;
                    }
                    self->heading = self->heading + a & DS_ANGLE_MASK;
                    top = self->boost ? dsMul(0x3200, 0x1800) : 0x3200;
                    if (forwardSpeed < top) {
                        a = dsMul(0x200, dsCos(dsDiv(forwardSpeed, top) << 6));
                        dsVecSet(&push, 0, 0, dsMul(a, self->buttons.accel ? -FX_ONE : FX_ONE));
                        c = dsSinCos(-self->heading, &s);
                        dsMtxTurnY(&m, s, c);
                        dsMtxApply(&push, &m, &push);
                    }
                    dsVecAdd(&push, &self->velocity, &self->velocity);
                }
            }
        }
    }

    a = dsVecLength(&self->velocity);
    if (a > 0x9000) {
        dsVecNormalize(&self->velocity, &dir);
        dsVecScale(0x9000, &dir, &self->velocity);
    }
    if (dsRacerCeiling(self, &height)) {
        b = height - self->pos.y;
        /* a whole division, so the speed upward is kept in full or lost */
        if (b < 0x1800 && self->velocity.y > 0) {
            b = dsClamp(b, 0, 0x1800) / 0x1800;
            self->velocity.y = dsMul(b, self->velocity.y);
        }
    }
    if ((self->wheelsOnGround || self->noFriction) && !self->bubbleTime) {
        b = dsMul(self->steerAngle, a) >> 4;
        if (backwards) {
            b = -b;
        }
        self->heading = self->heading + b & DS_ANGLE_MASK;
    }
    /* the body turns farther into the bend than the car, and follows as it does in the N64 game: never at once (carUpdate) */
    angle = 0;
    if (!self->inChute) {
        a = dsClamp(a, 0, self->topSpeed);
        angle = dsDiv(a, self->topSpeed) * 0x3000 >> 12;
        angle = self->steerAngle * angle >> 12;
    }
    angle = dsApproach(self->leanSteer, angle, FOLLOW_SIDE);
    self->leanSteer += dsClamp(angle - self->leanSteer, -BODY_MOST, BODY_MOST);
    shakes = TRUE;
    b = dsAbs(forwardSpeed);
    if (b <= 0x3000 && !self->driftDir) {
        shakes = FALSE;
    }
    if (shakes && !self->inChute) {
        self->bumpAngle += 0x10000;
        a = self->sideSpeed;
        self->leanBump = dsSin(self->bumpAngle);
        self->leanBump = self->leanBump * a >> 12;
        self->leanBump = dsMulDown(self->leanBump, 0x8000);
        self->leanBump = dsDiv(b, self->topSpeed - 0x3000) * self->leanBump >> 12;
    } else {
        self->bumpAngle = 0;
        self->leanBump = 0;
    }
}

/* the angles the car is drawn with, and how far the front wheels are turned */
void dsCarLean(DsRacer *self) {
    fx32 lean, to, with;

    dsRacerMove(self);
    self->rot.x = self->pitch + self->spinFall;
    self->rot.y = -(self->leanBump + (self->heading + self->leanSteer) & DS_ANGLE_MASK);
    self->rot.z = self->roll;
    if (self->driftDir && self->control != 1) {
        lean = 0x16000;
        if (self->sideSpeed > 0) {
            lean = -0x16000;
        }
        self->driftLean = dsApproach(self->driftLean, lean, 0x19A);
    } else {
        self->driftLean = dsApproach(self->driftLean, 0, 0x19A);
    }
    if (self->looksAway) {
        self->frontWheelTurn = 0x800;
    } else {
        /* 0 all the way to the right, 1 to the left; in a drift to its side, and most of the way back against it */
        with = self->driftDir * self->buttons.steers;
        if (self->control == 1) {
            to = 0x800;
        } else if (self->driftDir) {
            to = with < 0 ? dsMul(-with, 0xCCD) : 0;
            to = self->driftDir > 0 ? to : FX_ONE - to;
        } else {
            to = 0x800 - (self->buttons.steers >> 1);
        }
        self->frontWheelTurn = dsApproach(self->frontWheelTurn, to, 0x148);
    }
    self->rot.y += self->driftLean;
    self->rot.y += self->spin;
}

/* from the second or the first set of the driver's numbers */
void dsCarSetSteering(DsRacer *self) {
    const DsStats *stats;

    stats = self->isComputer || self->driver == DS_COMPUTER ? self->machineStats : self->stats;
    self->steerSlow = stats->steerSlow;
    self->steerFast = stats->steerFast;
}

void dsCarSetHandling(DsRacer *self, fx32 share) {
    const DsStats *stats;

    stats = self->isComputer ? self->machineStats : self->stats;
    self->topSpeed = dsMul(stats->topSpeed, share);
    self->power = stats->power;
    dsCarSetSteering(self);
}
