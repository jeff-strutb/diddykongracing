/* dsmotion.c: one frame of a racer of the Nintendo DS game: what a hit, a boost, a bubble and something heavy do to it,
 * then the drive of its vehicle and its step. After ../src/ds/racing/racerUpdate.cpp, racerHits.cpp and
 * racerWorld.cpp. */
#include "dsdrive.h"

#define SCALE 0xD9A                     /* how large that game draws a racer */
#define SQUASHED 0x19A
#define HURT_WAIT 150                   /* frames after a hit in which nothing else hits it */
#define BUBBLE_TIME 120
#define BUBBLE_TIME_BOSS 60
#define SLIP_WAIT 120                   /* frames behind another before it helps again */
#define MOST_SPEED 0x9000

/* how far it is to the ground below: first along a line, then from the height of the water; FX_MOST when there is
 * none */
fx32 dsRacerHeight(DsRacer *self, fx32 down, fx32 up) {
    DsHits hits;
    DsVec from;
    DsVec to;
    DsVec at;
    DsVec way;
    fx32 water;

    from = self->pos;
    to = self->pos;
    from.y += up;
    to.y -= down;
    dsHitsInit(&hits, 1, dsWantWheel);
    dsGroundHitLine(&from, &to, &hits);
    if (hits.count != 0) {
        dsVecSub(&to, &from, &way);
        dsVecMulAddPart(hits.hit[0].when, &way, &from, &at);
        return dsVecDistance(&self->pos, &at);
    }
    water = dsGroundWater(from.x, from.z, DS_NO_WATER, FX_MOST);
    if (water != DS_NO_WATER && self->pos.y - water > 0) {
        return self->pos.y - water;
    }
    return FX_MOST;
}

/* the drag of one kind of ground at a speed; 0 to 0x1000, times 0x1000 */
static s32 DragOf(s32 kind, fx32 speed) {
    const DsSurfaceKind *surface;

    surface = &gDsTables->surfaces[kind];
    return (surface->low << 12) + speed * (surface->high - surface->low);
}

/* the mean of all the grounds it stands on; FALSE on the road */
s32 dsRacerDrag(DsRacer *self, fx32 *drag, fx32 speed) {
    s32 count;
    u32 surface;

    count = 0;
    *drag = 0;
    surface = self->surface & DS_GROUND_KINDS;
    if (surface & DS_GROUND_ROAD) {
        return FALSE;
    }
    if (surface & DS_GROUND_GRASS) {
        *drag += DragOf(2, speed);
        count++;
    }
    if (surface & DS_GROUND_SAND) {
        *drag += DragOf(3, speed);
        count++;
    }
    if (surface & DS_GROUND_SNOW) {
        *drag += DragOf(4, speed);
        count++;
    }
    *drag >>= 12;
    if (count == 0) {
        return FALSE;
    }
    *drag = dsDivideSmall(*drag, count);
    return TRUE;
}

/* ---- boosts ------------------------------------------------------------------------------- */

/* the first two kinds, a zipper's, keep the direction it was given before */
void dsRacerStartBoost(DsRacer *self, s32 kind) {
    if (self->boost == 0) {
        self->boostSpeed = 0;
    }
    self->boostKind = kind;
    self->boost = gDsTables->boosts[kind].time;
    if (kind != DS_BOOST_ZIPPER && kind != DS_BOOST_ZIPPER_IDLE) {
        dsVecZero(&self->boostWay);
        self->boostAside = FALSE;
    }
}

/* one of a zipper that points another way waits until the racer has turned there; it lasts longer with the foot down */
static void UpdateBoost(DsRacer *self) {
    const DsBoost *kind;

    if (self->boost == 0) {
        return;
    }
    if (self->boostAside && dsAbs(dsAngleWay(self->heading, -self->boostWay.y)) > 0x8000) {
        return;
    }
    self->boostAside = FALSE;
    kind = &gDsTables->boosts[self->boostKind];
    self->boost -= self->buttons.accel ? kind->use : kind->idleUse;
    if (self->boost <= 0) {
        self->boost = 0;
    } else {
        self->boostSpeed = dsApproach(self->boostSpeed, self->buttons.accel ? kind->speed : kind->idleSpeed, kind->part);
    }
}

/* behind another racer it gets faster */
static void UpdateSlipstream(DsRacer *self) {
    self->topSpeedBonus = 0;
    self->powerBonus = 0;
    if (self->slipRacer >= 0) {
        if (self->slipWait != 0) {
            self->slipWait--;
            return;
        }
        self->topSpeedBonus = self->slip * 0x1000 >> 12;
        self->powerBonus = self->slip * 0x200 >> 12;
    } else if (self->slipWait < SLIP_WAIT) {
        self->slipWait++;
    }
}

/* ---- hits --------------------------------------------------------------------------------- */

void dsRacerSlowDown(DsRacer *self, s32 frames) {
    self->slowTotal = frames;
    self->slowTime = frames;
}

/* a blow turns it by this much, to be steered out of */
void dsRacerThrowAside(DsRacer *self, fx32 by) {
    if (self->thrown != 0 || by == 0) {
        return;
    }
    self->thrown = by > 0 ? 1 : -1;
    self->thrownBy = by;
    self->thrownRate = dsDiv(FX_ONE, by);
}

void dsRacerUpdateThrown(DsRacer *self) {
    fx32 turn;

    if (self->thrown != 0 && self->thrown < FX_ONE) {
        turn = self->turnedBy;
        self->thrown = dsClamp(self->thrown + dsMul(0x52, self->thrownRate), -FX_ONE, FX_ONE);
        self->turnedBy = dsEaseOut(0, self->thrownBy << 8, dsAbs(self->thrown));
        self->heading += self->turnedBy - turn;
        dsVecScale(0xF33, &self->velocity, &self->velocity);
        if (self->thrown == FX_ONE || self->thrown == -FX_ONE) {
            self->thrown = FX_ONE;
            self->thrownBy = dsWrap(self->turnedBy, -DS_ANGLE_HALF, DS_ANGLE_HALF);
        }
    }
    if (self->thrown >= FX_ONE) {
        self->thrown += 0xCD;
        if (self->thrown > 2 * FX_ONE) {
            self->thrown = 0;
            self->turnedBy = 0;
        } else {
            self->turnedBy = dsEaseOut(self->thrownBy, 0, self->thrown - FX_ONE);
        }
    }
}

/* thrown into the air and a little to either side. The game's mistake: the way of one that stands still is a number
 * below 256, where a full turn is 1 << 20 */
static void SpinOut(DsRacer *self, fx32 amount) {
    fx32 way;
    fx32 side;

    if (self->velocity.x == 0 && self->velocity.z == 0) {
        way = dsRandomBelow(&self->random, 0x100);
    } else {
        way = dsArc(self->velocity.z, self->velocity.x);
    }
    side = (s32) dsRandomBelow(&self->common, 0x3340) - 0x19A0;
    self->velocity.x = dsMul(side, dsSin(way));
    self->velocity.z = dsMul(side, dsCos(way));
    self->velocity.y = 0x7330;
    self->spinFall = 0x1000;
    self->spinTime = 20;
    self->spinning = TRUE;
    if (!self->isComputer) {
        dsRacerThrowAside(self, dsRandomBetween(&self->random, -amount, amount));
    }
}

static void UpdateSpin(DsRacer *self) {
    if (self->spinFall == 0) {
        return;
    }
    self->spinTime = 20;
    self->spinFall -= 0x8000;
    self->velocity.x = dsMul(self->velocity.x, 0xF5C);
    self->velocity.z = dsMul(self->velocity.z, 0xF5C);
    if (dsAbs(self->spinFall) >= DS_ANGLE_FULL) {
        self->spinFall = 0;
        self->spinTime = 0;
        self->spinning = FALSE;
    }
}

/* it is lifted when it stands on water or on ground, or close above them */
static void CatchInBubble(DsRacer *self, s32 frames) {
    s32 wet;
    s32 dry;

    self->bubbleTime = frames;
    self->bubbleTop = self->pos.y + 0x2800;
    wet = self->wheelsOnWater != 0
          || dsAbs(dsGroundWater(self->pos.x, self->pos.z, DS_NO_WATER, FX_MOST) - self->pos.y) < 0x1000;
    dry = self->wheelsOnGround != 0 || dsRacerHeight(self, 0x1000, 0x4CD) < 0x1000;
    self->bubbleLifts = wet || dry;
    if (self->boost != 0) {
        self->boost = 1;
    }
}

/* the bubble slows it down and lifts it, but not into a ceiling */
static void UpdateBubble(DsRacer *self) {
    DsHits hits;
    DsVec to;
    DsVec at;
    DsVec way;
    fx32 room;

    if (self->bubbleTime == 0) {
        return;
    }
    if (self->bubbleLifts) {
        to = self->pos;
        to.y += 0x4000;
        room = FX_MOST;
        dsHitsInit(&hits, 1, dsWantCar);
        if (dsGroundHitLine(&self->pos, &to, &hits) != 0) {
            dsVecSub(&to, &self->pos, &way);
            dsVecMulAddPart(hits.nearest, &way, &self->pos, &at);
            room = dsVecDistance(&self->pos, &at);
        }
        self->wheelsOnGround = 0;
        self->wheelsOnWater = 0;
        self->groundWheels = 0;
        self->waterWheels = 0;
        if (room - 0x1800 > 0 && self->bubbleTop - self->pos.y > 0) {
            if (self->velocity.y < 0x1200) {
                self->velocity.y += 0x70;
            }
        } else {
            self->velocity.y = dsMul(self->velocity.y, 0xD9A);
        }
    }
    self->velocity.x = dsMul(self->velocity.x, 0xD9A);
    self->velocity.z = dsMul(self->velocity.z, 0xD9A);
    self->bubbleTime--;
}

/* something heavy came down on it */
static void Squash(DsRacer *self) {
    if (self->squashTime == -1) {
        self->squashTime = 0;
    } else if (self->squashTime > 5 && self->squashTime < 60) {
        self->squashTime = 5;
    } else if (self->squashTime >= 60) {
        self->squashTime = 2;
    }
}

/* five frames down, a second flat, ten to spring back */
static void UpdateSquash(DsRacer *self) {
    s32 time;

    time = self->squashTime;
    if (time < 0) {
        return;
    }
    if (time < DS_SQUASH_DOWN) {
        self->scale.y = gDsTables->squashDown[time];
    } else if (time < 60) {
        self->scale.y = SQUASHED;
    } else if (time < 60 + DS_SQUASH_BACK) {
        self->scale.y = gDsTables->squashBackHeights[time - 60];
        self->scale.x = gDsTables->squashBackWidths[time - 60];
        self->scale.z = self->scale.x;
    } else {
        self->squashTime = -2;
        dsVecSet(&self->scale, SCALE, SCALE, SCALE);
    }
    self->squashTime++;
}

/* what hit it does to it; FALSE: it was hit just before, and nothing happens */
s32 dsRacerHit(DsRacer *self, s32 hit) {
    if (hit == DS_HIT_SQUASH) {
        Squash(self);
        return TRUE;
    }
    if (self->hurtWait > 0 || self->inChute) {
        return FALSE;
    }
    switch (hit) {
    case DS_HIT_SPIN:
    case DS_HIT_SPIN_LONG:
        if (self->vehicle == DS_PLANE) {
            dsPlaneSpinOut(self);
        } else {
            SpinOut(self, hit == DS_HIT_SPIN_LONG ? 0x4CD : 0);
        }
        break;
    case DS_HIT_ROLL:
        if (self->vehicle == DS_PLANE) {
            dsRacerSlowDown(self, 180);
            dsPlaneSpinOut(self);
        } else if (self->vehicle == DS_HOVER) {
            dsHoverTurnAround(self, 180, TRUE);
        } else {
            dsCarTurnAround(self, 180, TRUE);
        }
        break;
    case DS_HIT_BUBBLE:
        CatchInBubble(self, self->inBossRace ? BUBBLE_TIME_BOSS : BUBBLE_TIME);
        break;
    }
    self->hurtWait = HURT_WAIT;
    return TRUE;
}

/* ---- what it measures of itself ----------------------------------------------------------- */

/* above its top speed it pushes harder */
static void UpdateWeight(DsRacer *self) {
    fx32 weight;
    fx32 over;
    s32 top;

    weight = self->stats->weight;
    top = self->stats->topSpeed;
    over = self->speed - top;
    if (over > 0) {
        weight += (MOST_SPEED - weight) * dsDiv(over, MOST_SPEED - top) >> 12;
    }
    self->weight = weight;
}

/* the speed, and its share along the way the front wheels point and across it */
static void UpdateSpeeds(DsRacer *self) {
    DsVec side;
    DsVec way;
    DsVec ahead;
    DsMtx m;
    fx32 sin;
    fx32 cos;

    cos = dsSinCos(-self->steerAngle, &sin);
    dsMtxTurnAxis(&m, &self->up, sin, cos);
    dsMtxApply(&self->forward, &m, &ahead);
    self->speed = dsVecToUnit(&self->velocity, &way);
    self->forwardSpeed = dsMul(self->speed, dsVecDot(&ahead, &way));
    cos = dsSinCos(0x40000 - (self->steerAngle >> 1), &sin);
    dsMtxTurnAxis(&m, &self->up, sin, cos);
    dsMtxApply(&self->forward, &m, &side);
    self->sideSpeed = dsVecDot(&side, &way);
}

/* ---- a frame ------------------------------------------------------------------------------ */

void dsRacerFrame(DsRacer *self) {
    self->touchesWall = FALSE;
    self->blow = 0;
    self->rubs = 0;
    if (self->vehicle == DS_PLANE) {
        dsPlaneUpdateSpin(self);
    }
    if (self->slowTime > 0) {
        self->slowTime--;
    }
    if (self->spinTime > 0) {
        self->spinTime--;
    }
    if (self->hit != 0) {
        dsRacerHit(self, self->hit);
        self->hit = 0;
    }
    if (self->zipped && self->bubbleTime == 0) {
        dsRacerStartBoost(self, self->buttons.accel ? DS_BOOST_ZIPPER : DS_BOOST_ZIPPER_IDLE);
    }
    self->zipped = FALSE;
    if (self->hurtWait > 0) {
        self->hurtWait--;
    }
    UpdateSquash(self);
    if (self->vehicle == DS_PLANE) {
        dsPlaneUpdateKnock(self);
    } else {
        UpdateSpin(self);
    }
    UpdateBubble(self);
    UpdateBoost(self);
    UpdateSlipstream(self);
    if (self->control != 1) {
        if (!self->moved && self->speed > 0x1000) {
            self->moved = TRUE;
        }
        switch (self->vehicle) {
        case DS_CAR:
            dsCarDrive(self);
            break;
        case DS_HOVER:
            dsHoverDrive(self);
            break;
        default:
            dsPlaneDrive(self);
            break;
        }
    } else {
        self->buttons = (DsButtons) { 0 };
    }
    if (self->vehicle == DS_CAR) {
        dsCarLean(self);
    } else {
        dsRacerMove(self);
    }
    switch (self->vehicle) {
    case DS_CAR:
        UpdateSpeeds(self);
        UpdateWeight(self);
        break;
    case DS_HOVER:
        dsHoverUpdateSpeed(self);
        dsHoverUpdateWeight(self);
        break;
    default:
        UpdateSpeeds(self);
        dsPlaneUpdateWeight(self);
        break;
    }
}

/* ---- one that is new, or set down somewhere ----------------------------------------------- */

/* sets it down there, standing still */
void dsRacerPlace(DsRacer *self, fx32 x, fx32 y, fx32 z, fx32 heading) {
    s32 i;

    dsVecSet(&self->pos, x, y, z);
    self->lastPos = self->pos;
    self->lastPos2 = self->pos;
    self->roll = 0;
    self->pitch = 0;
    self->heading = heading;
    dsVecSet(&self->rot, 0, -(heading & DS_ANGLE_MASK), 0);
    dsVecZero(&self->velocity);
    self->push = 0;
    self->driftLean = 0;
    self->leanSteer = 0;
    for (i = 0; i < DS_WHEELS; i++) {
        self->wheelFall[i] = 0;
    }
    for (i = 0; i < DS_KEPT_HITS; i++) {
        self->wheelHitCount[i] = 0;
    }
}

/* share: of the top speed, for the computer's racers there */
void dsRacerInit(DsRacer *self, s32 racer, s32 vehicle, s32 isComputer, s32 inBossRace, fx32 share) {
    s32 i;

    *self = (DsRacer) { 0 };
    self->vehicle = vehicle;
    self->isComputer = isComputer;
    self->driver = isComputer ? DS_COMPUTER : DS_PLAYER;
    self->control = 1;
    self->inBossRace = inBossRace;
    self->stats = inBossRace ? &gDsTables->bossStats : &gDsTables->stats[racer];
    self->machineStats = &gDsTables->machineStats;
    self->weight = self->stats->weight;
    dsVecSet(&self->scale, SCALE, SCALE, SCALE);
    dsVecSet(&self->up, 0, FX_ONE, 0);
    dsVecSet(&self->forward, 0, 0, -FX_ONE);
    self->squashTime = -1;
    self->slipRacer = -1;
    self->notDrifting = TRUE;
    self->straight = TRUE;
    self->random = (DsRandom) { 0x03F1A78B2F45D307ULL, 0x5D588B656C078965ULL, 0x269EC3 };
    self->common = self->random;
    for (i = 0; i < DS_WHEELS; i++) {
        self->wheelWater[i] = DS_NO_WATER;
        self->wheelTexture[i] = DS_NO_TEXTURE;
        self->wheelAt[i] = gDsTables->wheels[vehicle][i];
    }
    switch (vehicle) {
    case DS_CAR:
        self->frontWheelTurn = 0x800;
        dsCarSetHandling(self, share);
        break;
    case DS_HOVER:
        self->hopReleased = TRUE;
        dsHoverSetHandling(self);
        break;
    default:
        self->isSliding = TRUE;
        self->swayRate = 0xB000;
        self->bobSize = 0x4000;
        self->shakePitch = 0xF000;
        dsPlaneSetHandling(self, share);
        break;
    }
}
