/* dsstep.c: a racer's step through the world. After ../src/ds/racing/racerMove.cpp. */
#include "dsdrive.h"

#define LEAN_MOST 0x38000                       /* 79 degrees */
#define WHOLE_STEP 0x100000000LL
#define MOST_BOUNCES 8
#define PLANE_LIFT 0x614
#define SEARCH_UP 0x1800                        /* how far above and below a wheel the ground is searched */
#define SEARCH_DOWN 0x4CD
#define SEARCH_DOWN_CHUTE 0x99A
#define SINK_MOST 0x800                         /* a wheel this deep in the ground needs a second look */
#define HARD_SPEED 0x2000                       /* racerHitWall: a blow that hurts */
#define HARD_WAY -0xB50

/* an angle from minus half a turn to half a turn */
static fx32 AngleSigned(fx32 angle) {
    return (fx32) ((u32) angle << 12) >> 12;
}

/* the ball round a vehicle's middle (getRadius), and what it runs into */
static const fx32 sRadii[DS_VEHICLES] = { 0x785, 0x852, 0x800 };
static const DsSurfaceTest sTests[DS_VEHICLES] = { dsWantCar, dsWantHover, dsWantPlane };

/* along the wheels and across them, both sides added */
static void WheelWays(DsRacer *self, DsVec *wheels, DsVec *ahead, DsVec *aside) {
    DsVec a;
    DsVec b;
    dsVecSub(&wheels[1], &wheels[0], &a);
    dsVecSub(&wheels[2], &wheels[3], &b);
    dsVecAdd(&a, &b, ahead);
    dsVecSub(&wheels[1], &wheels[2], &a);
    dsVecSub(&wheels[0], &wheels[3], &b);
    dsVecAdd(&a, &b, aside);
}

/* water lifts it, without water it falls */
s32 dsWheelUpdate(DsRacer *self, DsVec *wheels, fx32 *fall, s32 wheel) {
    fx32 deep = self->vehicle == DS_HOVER ? 0x28F : 0x23D;
    fx32 rate = self->vehicle == DS_HOVER ? 0x6400 : 0x7249;
    fx32 want = -0x23D;
    fx32 was = fall[wheel];
    fx32 water, part;
    water = self->wheelWater[wheel];
    if (water != DS_NO_WATER) {
        want = water - deep - wheels[wheel].y;
    }
    want = dsClamp(dsMul(want, rate), -0x1000, 0x1000);
    part = dsMul(0x548, dsAbs(want));
    fall[wheel] = dsApproach(was, dsMul(want, 0x1800), part);
    return TRUE;
}

/* those that touch nothing fall by more, less on a slope; the others rest. The game's mistake: on water && stands for
 * &, so with one wheel on the ground all rest */
static void WheelsFall(DsRacer *self, DsVec *wheels, fx32 *fall, fx32 more, fx32 rest) {
    u8 on;
    s32 count, i;
    fx32 less, lean;
    on = self->groundWheels;
    on |= self->waterWheels;
    count = 0;
    for (i = 0; i < 4; i++) {
        if (on & (1 << i)) {
            count++;
        }
    }
    less = 0;
    lean = AngleSigned(self->roll);
    if (lean < 0) {
        lean = dsCos(dsMul(-lean, 0x40) << 6);
        less = lean * more >> 12;
    } else if (lean >= 0) {
        lean = dsCos(dsMul(lean, 0x40) << 6);
        less = lean * more >> 12;
    }
    if (self->bubbleTime != 0 || self->hopping) {
        for (i = 0; i < 4; i++) {
            fall[i] = 0;
        }
    } else if (self->wheelsOnWater != 0) {
        for (i = 0; i < 4; i++) {
            if (self->groundWheels != 0) {
                fall[i] = dsApproach(fall[i], 0, 0x400);
            } else {
                dsWheelUpdate(self, wheels, fall, i);
            }
        }
    } else if (count == 0) {
        if (self->noFriction) {
            for (i = 0; i < 4; i++) {
                fall[i] = 0;
            }
        } else {
            for (i = 0; i < 4; i++) {
                if (self->control != 1) {
                    fall[i] -= fall[i] * 0x100 >> 12;
                } else {
                    fall[i] += more;
                }
            }
        }
    } else if (count == 1) {
        for (i = 0; i < 4; i++) {
            if (!(on & (1 << i))) {
                fall[i] += more;
            } else {
                fall[i] = rest;
            }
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
            for (i = 0; i < 4; i++) {
                fall[i] = rest;
            }
        }
    } else if (count == 3) {
        for (i = 0; i < 4; i++) {
            if (!(on & (1 << i))) {
                fall[i] = 0;
            } else {
                fall[i] = rest;
            }
        }
    } else if (count == 4) {
        for (i = 0; i < 4; i++) {
            fall[i] = rest;
        }
    }
}

/* what is left of a move after it met a wall goes along the wall; the racer is turned a little to the side it goes */
void dsSlideOff(DsRacer *self, const DsVec *normal, const DsVec *move, const DsVec *at, DsVec *velocity, DsVec *out,
                const DsVec *was, s64 part) {
    DsVec left;
    left.x = dsMulPart(move->x, part);
    left.y = dsMulPart(move->y, part);
    left.z = dsMulPart(move->z, part);
    dsVecMulAdd(-dsVecDot(&left, normal), normal, &left, &left);
    if (!self->inChute && !self->noFriction) {
        dsVecMulAdd(-dsVecDot(velocity, normal), normal, velocity, velocity);
        if (!dsVecIsZero(was)) {
            fx32 before = dsAtan2(-was->x, -was->z);
            fx32 after = dsAtan2(-velocity->x, -velocity->z);
            if (-dsAngleWay(before, after) >= 0) {
                self->turnLeft = 0x8000;
            } else {
                self->turnLeft = -0x8000;
            }
            if (self->vehicle == DS_HOVER) {
                self->turnLeft = dsMul(self->turnLeft, 0x1800);
            }
        }
    }
    dsVecAdd(at, &left, out);
}

/* on the way back along that line: nothing hangs lower than that height */
static s32 HasRoomAbove(DsRacer *self, const DsRay *line, fx32 height) {
    DsHits above;
    DsVec at;
    DsRay back;
    dsHitsInit(&above, 2, dsWantCeiling);
    back.from.x = line->to.x;
    back.from.y = line->to.y;
    back.from.z = line->to.z;
    back.to.x = line->from.x;
    back.to.y = line->from.y;
    back.to.z = line->from.z;
    dsVecSub(&back.to, &back.from, &back.way);
    dsGroundHitRay(&back, &above);
    if (above.count != 0) {
        dsVecMulAddPart(above.hit[0].when, &back.way, &back.from, &at);
        if (at.y - 0x50 >= height) {
            return TRUE;
        }
        return FALSE;
    }
    return TRUE;
}

/* a fifth of the turning a blow has left goes into the heading and the pitch each frame, and it dies away */
static void TurnFromBlow(DsRacer *self) {
    if (self->turnLeft != 0 || self->pitchLeft != 0) {
        if (self->speed > 0x300) {
            fx32 by = dsMul(self->turnLeft, 0x333);
            self->turnLeft = dsMul(self->turnLeft, 0xCCD);
            self->heading += by;
            by = dsMul(self->pitchLeft, 0x333);
            self->pitchLeft = dsMul(self->pitchLeft, 0xCCD);
            self->pitch += by;
        } else {
            self->turnLeft = 0;
            self->pitchLeft = 0;
        }
    }
}

/* how it lies on ground with that upward way when it points there */
static void Tilt(DsRacer *self, const DsVec *up, fx32 heading, fx32 *pitch, fx32 *roll) {
    DsVec v;
    fx32 sin, cos;
    cos = dsSinCos(heading, &sin);
    dsVecTurnY(up, &v, sin, cos);
    *pitch = dsAtan2(v.z, v.y);
    cos = dsSinCos(-*pitch, &sin);
    dsVecTurnX(&v, &v, sin, cos);
    *roll = -dsAtan2(v.x, v.y);
}

/* a hard blow against a wall: a cry, and what the driver does then. Not again before that is over */
static void HitWall(DsRacer *self, const DsHit *wall, const DsVec *way, fx32 speed) {
    DsVec normal;

    dsVecSet(&normal, wall->normal.x, wall->normal.y, wall->normal.z);
    if (speed > HARD_SPEED && dsVecDot(way, &normal) < HARD_WAY) {
        self->blow = MAX(self->blow, speed);
        self->blowNormal = normal;
    }
}

/* along a wall: sparks and scraping, unless it is over the racer or soft */
static void RubWall(DsRacer *self, const DsHit *wall) {
    DsVec normal;

    dsVecSet(&normal, wall->normal.x, wall->normal.y, wall->normal.z);
    if (!(dsVecLongestAxis(&normal) == 1 && normal.y < 0) && !(wall->flags & DS_SURFACE_SOFT)) {
        self->rubs = dsVecLength(&self->velocity);
        self->rubNormal = normal;
    }
}

/* A step. A ball in the middle of its four wheels runs along the velocity and bounces off the walls it meets; then a
 * line is let down at each wheel to find the ground and the water, the wheels are set on what is there, and from
 * their places come the racer's place, its up and forward and how it leans */
void dsRacerMove(DsRacer *self) {
    DsHits body;
    DsRay ray[DS_WHEELS];
    DsHits hits[DS_WHEELS * 2]; /* ground, then water */
    DsMtx m;
    DsVec angle;
    DsVec from, to; /* the way of the ball */
    DsVec velocity;
    DsVec at;
    DsVec ground[DS_WHEELS], offset[DS_WHEELS], wheel[DS_WHEELS];
    DsVec middle;
    DsVec lean;
    DsVec along, across;
    DsVec moved;
    DsVec lift;
    DsVec line;
    DsVec start, way;
    DsVec normal, rest;
    DsVec diff;
    DsHit *hit;
    s32 bounces;
    fx32 speed;
    fx32 radius;
    u32 surface;
    s32 j;
    fx32 oldX, oldY, oldZ;
    const DsHit *water;
    s32 used;
    s32 left;
    s32 count;
    s32 sum;
    fx32 mean;
    fx32 part;
    fx32 height;
    s32 i;

    /* the ball's way of this step */
    oldX = self->lastPos.x;
    oldY = self->lastPos.y;
    oldZ = self->lastPos.z;
    dsVecFromFine(&self->velocity, &velocity);
    dsVecAdd(&self->pos, &velocity, &to);
    angle.x = self->pitch;
    angle.y = -self->heading;
    angle.z = self->roll;
    dsMtxFromAngles(&m, &angle);
    dsVecZero(&middle);
    for (i = 0; i < DS_WHEELS; i++) {
        dsMtxApply(&self->wheelAt[i], &m, &offset[i]);
        dsVecAdd(&offset[i], &middle, &middle);
    }
    dsVecShiftRight(&middle, &middle, 2);
    if (self->vehicle == DS_PLANE) {
        lift.x = 0;
        lift.y = PLANE_LIFT;
        lift.z = 0;
        dsMtxApply(&lift, &m, &lift);
    } else {
        dsVecZero(&lift);
    }
    from = self->lastPos;
    if (dsVecEqual(&self->lastPos, &self->pos)) {
        dsVecAdd(&middle, &from, &from);
        dsVecAdd(&lift, &from, &from);
    }
    dsVecAdd(&middle, &to, &to);
    dsVecAdd(&lift, &to, &to);

    /* along it, from wall to wall */
    radius = sRadii[self->vehicle];
    dsHitsInit(&body, 5, sTests[self->vehicle]);
    bounces = 0;
    speed = 0;
    start = self->velocity;
    velocity = start;
    hit = &body.hit[0];
    dsVecZero(&way);
    while (dsGroundHitBall(&from, &to, radius, &body) != 0) {
        dsVecSet(&normal, hit->normal.x, hit->normal.y, hit->normal.z);
        dsVecSub(&to, &from, &rest);
        dsVecSub(&hit->line[1], &hit->line[0], &line);
        dsVecMulAddPart(hit->when, &line, &hit->line[0], &to);
        dsVecMulAdd(50, &normal, &to, &to);
        if (bounces == 0) {
            speed = dsVecToUnit(&start, &way);
        }
        bounces++;
        HitWall(self, hit, &way, speed);
        from = to;
        if (self->vehicle == DS_PLANE) {
            dsPlaneHitWall(self, &normal, &rest, &to, &velocity, &to, &way, WHOLE_STEP - hit->when);
        } else if (self->vehicle == DS_HOVER) {
            dsHoverSlideOff(self, &normal, &rest, &to, &velocity, &to, &way, WHOLE_STEP - hit->when);
        } else {
            dsSlideOff(self, &normal, &rest, &to, &velocity, &to, &way, WHOLE_STEP - hit->when);
        }
        if (bounces > MOST_BOUNCES) {
            to.x = oldX;
            to.y = oldY;
            to.z = oldZ;
            dsVecZero(&velocity);
            break;
        }
    }
    if (bounces != 0) {
        self->touchesWall = TRUE;
        RubWall(self, &body.hit[0]);
        if (!self->inChute && !self->noFriction && velocity.y > 0) {
            velocity.y = 0;
        }
    }
    self->velocity = velocity;
    TurnFromBlow(self);
    self->lastPos = to;
    dsVecSub(&self->lastPos, &middle, &self->pos);
    dsVecSub(&self->pos, &lift, &self->pos);
    self->lastPos2 = self->pos;

    /* the wheels over it, and a line down at each */
    at = self->pos;
    for (i = 0; i < DS_WHEELS; i++) {
        dsVecAdd(&offset[i], &at, &wheel[i]);
    }
    if (self->vehicle == DS_PLANE) {
        dsPlaneWheelsFall(self, wheel, self->wheelFall, -0x400, -0x200);
    } else {
        WheelsFall(self, wheel, self->wheelFall, -0x400, -0x200);
    }
    surface = 0;
    self->lastGroundWheels = self->groundWheels;
    self->lastWaterWheels = self->waterWheels;
    self->wheelsOnGround = 0;
    self->wheelsOnWater = 0;
    self->groundWheels = 0;
    self->waterWheels = 0;
    self->surfaceBelow = 0;
    for (i = 0; i < DS_WHEELS; i++) {
        wheel[i].y += self->wheelFall[i] >> 4;
        self->wheelNormal[i].x = 0;
        self->wheelNormal[i].y = 0;
        self->wheelNormal[i].z = 0;
        if (self->inChute) {
            dsMtxMoveUp(SEARCH_UP, &m, &wheel[i], &ray[i].from);
            dsMtxMoveUp(-SEARCH_DOWN_CHUTE, &m, &wheel[i], &ray[i].to);
        } else {
            ray[i].from = wheel[i];
            ray[i].to = ray[i].from;
            ray[i].from.y += SEARCH_UP;
            ray[i].to.y -= SEARCH_DOWN;
        }
        dsVecSub(&ray[i].to, &ray[i].from, &ray[i].way);
    }
    used = 0;
    for (i = 0; i < DS_WHEELS * 2; i++) {
        dsHitsInit(&hits[i], 3, i >= DS_WHEELS ? dsWantWater : dsWantWheel);
        count = self->wheelHitCount[i];
        for (j = 0; j < count; j++) {
            hits[i].hit[j] = self->wheelHits[used + j];
        }
        hits[i].count = count;
        used += count;
    }
    used = 0;
    for (i = 0; i < DS_WHEELS; i++) {
        dsGroundHitRayOf(&ray[i], &hits[i + DS_WHEELS], DS_SURFACE_WATER);
        dsGroundHitRayOf(&ray[i], &hits[i], DS_SURFACE_DRIVE);
    }
    for (i = 0; i < DS_WHEELS * 2; i++) {
        left = DS_KEPT_HITS - used;
        count = MIN(hits[i].count, left);
        for (j = 0; j < count; j++) {
            self->wheelHits[used + j] = hits[i].hit[j];
        }
        used += count;
        self->wheelHitCount[i] = count;
    }

    /* the height of the water */
    for (i = 0; i < DS_WHEELS; i++) {
        self->wheelWater[i] = dsGroundWater(wheel[i].x, wheel[i].z, DS_NO_WATER, self->pos.y + SEARCH_UP);
    }
    if (self->lastWaterWheels && !self->lastGroundWheels) {
        /* at speed the waves are felt less */
        sum = 0;
        count = 0;
        for (i = 0; i < DS_WHEELS; i++) {
            if (self->wheelWater[i] != DS_NO_WATER) {
                sum += self->wheelWater[i];
                count++;
            }
        }
        if (count != 0) {
            mean = dsDivideWhole(sum, count);
            for (i = 0; i < DS_WHEELS; i++) {
                if (self->wheelWater[i] == DS_NO_WATER) {
                    continue;
                }
                if (self->vehicle == DS_PLANE) {
                    part = FX_ONE;
                } else {
                    part = dsDiv(self->speed, dsMul(self->stats->topSpeed, FX_ONE));
                }
                part = FX_ONE - dsClamp(part, 0, FX_ONE);
                self->wheelWater[i] = mean + dsMul(part, self->wheelWater[i] - mean);
            }
        }
    }

    /* each wheel on the ground or the water it has found */
    for (i = 0; i < DS_WHEELS; i++) {
        self->wheelTexture[i] = DS_NO_TEXTURE;
        if (hits[i].count != 0) {
            s32 stands = FALSE;
            for (j = 0; j < hits[i].count; j++) {
                hit = &hits[i].hit[j];
                dsVecMulAddPart(hit->when, &ray[i].way, &ray[i].from, &ground[i]);
                if (self->inChute) {
                    wheel[i] = ground[i];
                }
                self->surfaceBelow |= hit->flags;
                height = ground[i].y - wheel[i].y;
                if (height >= 0) {
                    if (height < SINK_MOST || self->inChute) {
                        stands = TRUE;
                    } else {
                        stands = HasRoomAbove(self, &ray[i], ground[i].y);
                    }
                }
                if (stands) {
                    break;
                }
            }
            if (stands) {
                surface |= dsHitsFlags(&hits[i]);
                surface |= dsHitsTextureFlags(&hits[i]);
                wheel[i].y = ground[i].y;
                self->groundWheels |= 1 << i;
                self->wheelNormal[i] = hit->normal;
                self->wheelTexture[i] = hit->area != NULL ? hit->triangle->texture >> 1 : DS_NO_TEXTURE;
            } else {
                ground[i] = wheel[i];
            }
        } else {
            ground[i] = wheel[i];
        }
        if (hits[i + DS_WHEELS].count != 0) {
            water = &hits[i + DS_WHEELS].hit[0];
            if (water->flags & DS_SURFACE_WATER) {
                self->wheelWater[i] = ray[i].from.y + (fx32) ((water->when * ray[i].way.y + 0x80000000LL) >> 32);
            }
        }
        if (wheel[i].y > self->wheelWater[i]) {
            self->wheelWater[i] = DS_NO_WATER;
        } else {
            self->waterWheels |= 1 << i;
            if (self->groundWheels & 1 << i) {
                self->groundWheels &= ~(1 << i);
            }
        }
        if (self->groundWheels & 1 << i) {
            self->wheelsOnGround++;
        }
        if (self->waterWheels & 1 << i) {
            self->wheelsOnWater++;
        }
    }
    self->surface = surface;

    /* the racer between its wheels */
    dsVecZero(&self->wheelMiddle);
    dsVecZero(&moved);
    for (i = 0; i < DS_WHEELS; i++) {
        dsVecAdd(&self->wheelMiddle, &wheel[i], &self->wheelMiddle);
        dsVecSub(&wheel[i], &offset[i], &diff);
        dsVecAdd(&diff, &moved, &moved);
    }
    dsVecShiftRight(&moved, &moved, 2);
    dsVecShiftRight(&self->wheelMiddle, &self->wheelMiddle, 2);
    if (self->vehicle == DS_PLANE) {
        dsPlaneWheelWays(self, ground, &along, &across);
    } else {
        WheelWays(self, ground, &along, &across);
    }
    dsVecCross(&along, &across, &self->up);
    dsVecNormalize(&self->up, &self->up);
    dsVecNormalize(&across, &across);
    self->forward.x = -across.x;
    self->forward.y = -across.y;
    self->forward.z = -across.z;
    if (self->vehicle == DS_PLANE) {
        dsPlaneWheelWays(self, wheel, &along, &across);
    } else {
        WheelWays(self, wheel, &along, &across);
    }
    dsVecCross(&along, &across, &lean);
    dsVecNormalize(&lean, &lean);
    if (self->vehicle == DS_PLANE) {
        dsPlaneTilt(self, &lean, self->heading, &self->pitch, &self->roll);
    } else {
        Tilt(self, &lean, self->heading, &self->pitch, &self->roll);
    }
    dsRacerUpdateThrown(self);
    if (self->vehicle != DS_PLANE) {
        fx32 pitch = AngleSigned(self->pitch);
        fx32 roll = dsClamp(AngleSigned(self->roll), -LEAN_MOST, LEAN_MOST);
        if (!self->inChute) {
            pitch = dsClamp(pitch, -LEAN_MOST, LEAN_MOST);
        }
        self->pitch = pitch;
        self->roll = roll;
    }
    self->rot.x = (self->spinFall + (self->pitch + self->shakePitch)) & DS_ANGLE_MASK;
    self->rot.y = -((self->spin + (self->heading + self->shakeHeading)) & DS_ANGLE_MASK);
    self->rot.z = self->roll + self->shakeRoll;
    self->pos = moved;

    /* on the ground nothing pushes into it or away from it */
    if (self->control == 1 || !self->moved || !self->wheelsOnGround) {
        return;
    }
    if ((self->vehicle == DS_HOVER && self->wheelsOnWater != 0) || self->bubbleTime) {
        return;
    }
    dsVecMulAdd(-dsVecDot(&self->velocity, &self->up), &self->up, &self->velocity, &self->velocity);
}
