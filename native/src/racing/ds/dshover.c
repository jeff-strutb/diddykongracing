/* dshover.c: how a hovercraft of the Nintendo DS game drives. The fan pushes it where its nose points, on land and on
 * water with different power; the drag grows with the speed and the slope and has no direction, so it slides
 * through the bends. After ../src/ds/racing/hovercraftdrive.cpp and hovercraftsetup.cpp. */
#include "dsdrive.h"

/* on the ground only the part along it, the less the steeper; none on water, in a bubble or while it hops */
static void Gravity(DsRacer *self, DsVec *out) {
    if (self->wheelsOnGround && self->moved) {
        fx32 slope = dsSqrt(self->up.x * self->up.x + self->up.z * self->up.z) >> 6;
        fx32 pull = dsMul(dsMul(0x548, dsCos(dsAtan2(self->up.y, slope))), 0x99A);
        fx32 dot;

        out->x = 0;
        out->y = -pull;
        out->z = 0;
        dot = dsVecDot(out, &self->up);
        out->x = (fx32) (((s64) (out->x << 12) - (s64) self->up.x * dot) >> 12);
        out->y = (fx32) (((s64) (out->y << 12) - (s64) self->up.y * dot) >> 12);
        out->z = (fx32) (((s64) (out->z << 12) - (s64) self->up.z * dot) >> 12);
    } else if (self->waterWheels) {
        out->x = 0;
        out->y = 0;
        out->z = 0;
    } else if (!self->bubbleTime && !self->hopTime) {
        out->x = 0;
        out->y = -0x548;
        out->z = 0;
    } else {
        dsVecZero(out);
    }
}

static void Forward(DsRacer *self, DsVec *out, fx32 turn) {
    fx32 s, c;

    out->x = 0;
    out->y = 0;
    out->z = -0x1000;
    if (self->wheelsOnGround) {
        c = dsSinCos(self->pitch, &s);
        dsVecTurnX(out, out, s, c);
    }
    c = dsSinCos(-(self->heading + turn), &s);
    dsVecTurnY(out, out, s, c);
}

/* the square of a sine: one on level ground, none on a wall */
static void Slope(DsRacer *self, fx32 *out) {
    fx32 slope = dsSqrt(self->up.x * self->up.x + self->up.z * self->up.z) >> 6;

    slope = dsAbs(dsSin(dsAtan2(self->up.y, slope)));
    *out = slope * slope >> 12;
}

/* the way it goes, and how fast over the ground. The first value for that is written over at once */
static void Measure(DsRacer *self, DsVec *way, fx32 *flat, fx32 *side) {
    *flat = 0;
    dsVecZero(way);
    if (!dsVecIsZero(&self->velocity)) {
        DsMtx turn;
        DsVec ahead;
        fx32 s, c;

        self->speed = dsVecToUnit(&self->velocity, way);
        c = dsSinCos(dsArc(self->velocity.z, self->velocity.x), &s);
        dsMtxTurnAxis(&turn, &self->up, s, c);
        dsMtxApply(&self->forward, &turn, &ahead);
        *flat = self->speed * dsVecDot(&ahead, way) >> 12;

        DsVec level = self->velocity;

        level.y = 0;
        *flat = dsVecLength(&level);
    }
    *side = 0x1000;
}

/* higher from water. The button must be let go of between two */
static void Hop(DsRacer *self) {
    s32 stands = self->groundWheels | self->waterWheels;

    if (self->hopTime == 0 && stands && !self->inChute) {
        if (self->buttons.drift && self->hopReleased) {
            fx32 rise = 0x900;

            self->hopTime = 5;
            if (self->wheelsOnWater) {
                rise = dsMul(rise, 0x199A);
            }
            if (self->velocity.y > 0) {
                self->velocity.y += rise;
            } else {
                self->velocity.y = rise;
            }
            self->wheelsOnGround = 0;
            self->wheelsOnWater = 0;
            self->groundWheels = 0;
            self->waterWheels = 0;
            self->hopReleased = 0;
            self->hopping = 1;
        } else if (!self->hopReleased && !self->buttons.drift) {
            self->hopReleased = 1;
        }
    }
}

/* the computer's also turns its speed along with the nose, and everyone's does while it hops */
static void Steer(DsRacer *self) {
    fx32 most;

    Hop(self);
    most = self->turnMost;
    if (self->buttons.dives < 0) {              /* the stick held back turns it further (hoverUpdate) */
        most = dsMul(most, FX_ONE - dsMul(self->buttons.dives, 0xA00));
    }
    self->rudder = dsStep(self->rudder, dsMul(self->turnMost, self->buttons.steers), 0x666);
    self->turnSpeed = dsApproach(self->turnSpeed, self->bubbleTime ? 0 : dsMul(most, self->buttons.steers), FOLLOW_SIDE);
    if (self->turnSpeed != 0) {
        if (self->buttons.drift || self->hopping || self->wheelsOnGround || self->wheelsOnWater || self->noFriction) {
            self->heading = self->heading + self->turnSpeed & 0xFFFFF;
        }
        if (self->isComputer || (self->inBossRace)) {
            DsMtx turn;
            DsVec up;
            fx32 s, c;

            up.x = 0;
            up.y = 0x1000;
            up.z = 0;
            c = dsSinCos(dsMul(-self->turnSpeed, 0xB33), &s);
            dsMtxTurnAxis(&turn, &up, s, c);
            dsMtxApply(&self->velocity, &turn, &self->velocity);
        }
        if (self->hopping) {
            DsMtx turn;
            DsVec up;
            fx32 s, c;

            up.x = 0;
            up.y = 0x1000;
            up.z = 0;
            c = dsSinCos(dsMul(-self->turnSpeed, 0x99A), &s);
            dsMtxTurnAxis(&turn, &up, s, c);
            dsMtxApply(&self->velocity, &turn, &self->velocity);
        }
        if (self->isComputer) {
            fx32 part = dsDiv(dsAbs(self->turnSpeed), self->turnMost);
            fx32 most = dsMul(part, 0x1E000);
            fx32 turnSpeed = self->turnSpeed;

            self->shakeHeading = dsStep(self->shakeHeading, dsMul(most, turnSpeed < 0 ? -FX_ONE : FX_ONE), 0xCCD);
            most = dsMul(part, 0x2D000);
            turnSpeed = self->turnSpeed;
            self->fanTurn = dsStep(self->fanTurn, dsMul(most, turnSpeed < 0 ? -FX_ONE : FX_ONE), 0x5000);
        }
    } else {
        self->fanTurn = dsApproach(self->fanTurn, 0, 0x333);
    }
}

static void Drag(DsRacer *self, fx32 slope, DsVec *way, DsVec *out) {
    if (self->groundWheels | self->waterWheels) {
        fx32 part = dsClamp(dsDiv(self->speed, 0x1000), 0x20, 0x1000);

        dsVecScale(dsMul(-dsMul(0x150, part), slope), way, out);
    } else if (self->bubbleTime) {
        dsVecZero(out);
    }
}

static void LimitSpeed(DsRacer *self, DsVec *way) {
    self->speed = dsVecLength(&self->velocity);
    if (self->speed > 0x9000) {
        dsVecNormalize(&self->velocity, way);
        dsVecScale(0x9000, way, &self->velocity);
        self->speed = 0x9000;
    }
}

/* what pushes it, and what slows it, are summed up apart: slowing alone never turns a speed around. A boost drives by
 * itself, engine and brake do nothing then */
void dsHoverDrive(DsRacer *self) {
    DsVec push, braking, drag, velocity, forward, way, gravity;
    fx32 slope, water;
    s32 stands = (self->groundWheels | self->waterWheels) != 0;
    s32 i;

    dsVecZero(&push);
    dsVecZero(&braking);
    dsVecZero(&velocity);
    dsVecZero(&drag);
    dsVecZero(&way);
    if (self->hopTime) {
        self->hopTime--;
        self->hopTime = dsClamp(self->hopTime, 0, 5);
    } else if (stands) {
        self->hopping = 0;
    }
    Forward(self, &forward, 0);
    Slope(self, &slope);
    Measure(self, &way, &self->flatSpeed, &self->sideSpeed);
    Steer(self);
    if (stands || self->noFriction) {
        if (self->boost) {
            dsVecScale(self->boostSpeed, &forward, &push);
        } else {
            if (self->buttons.accel && !self->bubbleTime && self->flatSpeed < self->topSpeed) {
                fx32 power = self->wheelsOnWater ? self->waterPower : self->power;

                if (self->buttons.dives < 0) {  /* and has the fan push less */
                    power = dsMul(power, FX_ONE + dsMul(self->buttons.dives, 0x3BC));
                }
                dsVecScale(power, &forward, &push);
            }
            if (self->buttons.brake && stands) {
                dsVecScale(self->isComputer ? -0x148 : -0xA4, &self->velocity, &braking);
            }
        }
    }
    if (self->velocity.y && self->wheelsOnWater == 4 && !self->bubbleTime && !self->hopping) {
        for (i = 0; i < 4; i++) {
            self->wheelFall[i] += self->velocity.y;
        }
        self->velocity.y = 0;
    }
    Gravity(self, &gravity);
    velocity = self->velocity;
    dsVecAdd(&push, &gravity, &push);
    dsVecAdd(&push, &velocity, &velocity);
    Drag(self, slope, &way, &drag);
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
    LimitSpeed(self, &way);
    if (dsRacerCeiling(self, &water)) {
        fx32 below = water - self->pos.y;

        if (below < 0x1800 && self->velocity.y > 0) {
            s32 part = dsClamp(below, 0, 0x1800) / 0x1800;

            self->velocity.y = dsMul(part, self->velocity.y);
        }
    }
}

void dsHoverUpdateSpeed(DsRacer *self) {
    self->speed = 0;
    if (dsVecLengthSquared(&self->velocity)) {
        self->speed = dsVecLength(&self->velocity);
    }
}

void dsHoverSlideOff(DsRacer *self, const DsVec *normal, const DsVec *move, const DsVec *at, DsVec *velocity,
                     DsVec *out, const DsVec *was, s64 part) {
    self->hitWall = 1;
    dsSlideOff(self, normal, move, at, velocity, out, was, part);
}

void dsHoverTurnAround(DsRacer *self, s32 frames, s32 toRight) {
    dsRacerSlowDown(self, frames);
    dsRacerThrowAside(self, dsRandomBetween(&self->random, -0x4CD, 0x4CD) + 0x1000);
}

/* up to one more by the speed */
void dsHoverUpdateWeight(DsRacer *self) {
    if (self->speed) {
        self->weight = self->stats->weight + dsClamp(dsDiv(self->speed, self->topSpeed), 0, 0x1000);
    } else {
        self->weight = self->stats->weight;
    }
}

/* the top speed is set twice; the second time without the share for the track */
void dsHoverSetHandling(DsRacer *self) {
    self->topSpeed = self->stats->hoverTopSpeed;
    self->power = self->stats->hoverPower;
    self->waterPower = self->machineStats->hoverPower;
    self->turnMost = self->stats->hoverTurnMost;
}
