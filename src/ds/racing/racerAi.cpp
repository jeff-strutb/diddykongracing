/* racerAi.cpp: how the computer drives a racer: which point of the course it makes for next, which of several ways it
   takes, and when it uses its item. For the item it waits a number of frames, looks whether another racer stands
   right for it, and if none does, still uses it by chance, the likelier the oftener it has waited in vain. */
#include "racerbase.h"

extern "C" {

extern u8 bridgeIsDown;

PathPlace *coursePathGetNodes(void *path);
s32 coursePathGetCount(void *path);
s32 coursePathNext(void *path, s32 place);
PathNode *coursePathFindItem(void *path, s32 place, u32 way);
PathNode *racerChooseWay(Racer *self, s32 place, u32 first, u32 last);
BOOL gameGetEar(Vec *at);

void racerThinkItem(Racer *self);
void racerThinkMissile(Racer *self);
void racerThinkBoost(Racer *self);
void racerThinkTrap(Racer *self);
void racerThinkShield(Racer *self);
void racerThinkMagnet(Racer *self);
s32 racerWaitForItem(Racer *self, s32 slow, s32 fast, s32 slowMore, s32 fastMore);

static inline s64 aiSquare(fx32 x) {
    return (s64) x * x;
}

static inline fx32 aiRoot(s64 x) {
    reg_CP_SQRTCNT = 1;
    reg_CP_SQRT_PARAM = x;
    while (reg_CP_SQRTCNT & 0x8000)
        ;
    return reg_CP_SQRT_RESULT;
}

/* @implements main:0203756C ds racerTakesOneWay */
BOOL racerTakesOneWay(s32 choice) {
    switch (choice) {
    case 2:
    case 3:
    case 4:
    case 5:
        return TRUE;
    case 0:
    case 1:
        break;
    }
    return FALSE;
}

/* @implements main:02037590 ds racerFindWayBack
   the same way at that place, or else the nearest point of the ways it may take */
PathNode *racerFindWayBack(Racer *self, s32 place, u32 first, u32 last) {
    PathNode *found[8];
    PathNode *node, *n;
    s32 count, best, i;
    fx32 least;
    node = coursePathFindItem(gCoursePath, place, self->pathNode->way);
    if (node)
        return node;
    n = coursePathGetNodes(gCoursePath)[place].nodes;
    for (count = 0; n; n = n->next)
        if (n->way >= first && n->way <= last) {
            found[count] = n;
            count++;
        }
    least = 0x7FFFFFFF;
    best = -1;
    for (i = 0; i < count; i++) {
        fx32 x = found[i]->pos.x - self->pos.x;
        fx32 z = found[i]->pos.z - self->pos.z;
        fx32 far = FX_Sqrt(x * x + z * z) >> 6;
        if (far < least) {
            least = far;
            best = i;
        }
    }
    return found[best];
}

/* @implements main:02037634 ds racerPickWay
   its next point at that place: the same way on, but where the ways part one of them by chance. On track 14 a gate
   at place 18 is open or closed */
PathNode *racerPickWay(Racer *self, s32 place, u32 first, u32 last, u8 any) {
    BOOL start = FALSE;
    u32 way;
    PathNode *node;
    if ((u32) place <= 2 && self->lap == 0)
        start = TRUE;
    way = self->pathNode->way;
    if (racerTakesOneWay(self->pathNode->choice))
        node = coursePathFindItem(gCoursePath, place, first + (self->pathNode->choice - 2));
    else
        node = coursePathFindItem(gCoursePath, place, way);
    if (node) {
        if (node->choice == 1) {
            PathNode *found[8];
            BOOL gate = FALSE;
            s32 count;
            PathNode *n;
            if (gRaceTrack == 14 && place == 18)
                gate = TRUE;
            n = coursePathGetNodes(gCoursePath)[place].nodes;
            for (count = 0; n; n = n->next) {
                if (n->choice == 1 && n->way >= first && n->way <= last) {
                    BOOL open = TRUE;
                    if (gate) {
                        if (bridgeIsDown) {
                            if (n->way == 0)
                                open = FALSE;
                        } else if (n->way != 0)
                            open = FALSE;
                    }
                    if (open) {
                        found[count] = n;
                        count++;
                    }
                }
            }
            if (start)
                return racerChooseWay(self, place, first, last);
            return found[randomBelow(&gRandom, count)];
        }
        if (any || start)
            return racerChooseWay(self, place, first, last);
    }
    return node;
}

/* @implements main:02037784 ds racerThink
   presses the buttons for the computer: 3 in the race, 4 straight on, 5 round and round, 6 to one point */
void racerThink(Racer *self) {
    Vec to;
    MI_CpuFill8(&self->buttons, 0, sizeof(self->buttons));
    switch (self->control) {
    case 3: {
        s32 ahead;
        if (!sceneIsRace(gLevel))
            break;
        ahead = self->place - self->lastPlace;
        if ((ahead < 0 && self->place == 0 && self->lastPlace == coursePathGetCount(gCoursePath) - 1)
                || (ahead > 0 && self->place == coursePathGetCount(gCoursePath) - 1 && self->lastPlace == 0))
            ahead = -ahead;
        if (ahead > 0) {
            s32 next = coursePathNext(gCoursePath, self->place);
            u32 first = self->firstWay();
            u32 last = self->lastWay();
            self->pathNode = racerPickWay(self, next, first, last, FALSE);
            if (self->nextPlace != next) {
                self->stuckTime = 0;
                self->wayTime = 0;
            }
            self->nextPlace = next;
        } else if (ahead < 0) {
            s32 next = coursePathNext(gCoursePath, self->place);
            u32 first = self->firstWay();
            u32 last = self->lastWay();
            self->pathNode = racerFindWayBack(self, next, first, last);
        }
        if (self->pathNode && gRaceTrack == 14 && self->place == 18 && self->pathNode->way == 0 && self->pos.y < -0x800) {
            PathPlace *places = coursePathGetNodes(gCoursePath);
            PathNode *n;
            for (n = places[coursePathNext(gCoursePath, self->place)].nodes; n; n = n->next) {
                if (n->way == 1 || n->way == 2) {
                    self->pathNode = n;
                    break;
                }
            }
        }
        self->stuckTime++;
        self->wayTime++;
        if (self->pathNode && self->wayTime > 550 && !(self->flags & 3)) {
            Vec eye;
            if (gameGetEar(&eye)) {
                Vec at;
                vecSet(&at, self->pathNode->pos.x, self->pathNode->pos.y, self->pathNode->pos.z);
                if (vecDistanceSquared(&eye, &at) > 0x100000) {
                    racerPutBack(self, 0);
                    self->stuckTime = 0;
                    self->wayTime = 0;
                    self->reverseTime = 0;
                }
            }
        }
        if (self->pathNode) {
            vecSet(&to, self->pathNode->pos.x, 0, self->pathNode->pos.z);
            self->steerTo(&to);
        }
        racerThinkItem(self);
        break;
    }
    case 5:
        self->buttons.brake = TRUE;
        self->buttons.right = TRUE;
        self->leaving++;
        if (self->leaving > 40)
            self->control = 4;
        break;
    case 4:
        self->buttons.left = TRUE;
        self->buttons.accel = TRUE;
        break;
    case 6:
        vecSet(&to, self->pathNode->pos.x, 0, self->pathNode->pos.z);
        self->steerTo(&to);
        break;
    case 0:
    case 1:
    case 2:
        break;
    }
}

/* @implements main:02037A14 ds racerThinkItem
   not once it or the player is through the finish */
void racerThinkItem(Racer *self) {
    if (self->setup->isComputer && !self->finished && !gRacers[playersGetLocal()]->finished && self->item != ITEM_NONE) {
        switch (self->item) {
        case ITEM_MISSILE:
            racerThinkMissile(self);
            break;
        case ITEM_BOOST:
            racerThinkBoost(self);
            break;
        case ITEM_TRAP:
            racerThinkTrap(self);
            break;
        case ITEM_SHIELD:
            racerThinkShield(self);
            break;
        case ITEM_MAGNET:
            racerThinkMagnet(self);
            break;
        case ITEM_NONE:
            break;
        }
    }
}

/* @implements main:02037A94 ds racerThinkMissile
   when another racer is near and ahead */
void racerThinkMissile(Racer *self) {
    if (self->itemWait == -1) {
        self->itemWait = racerRandom(self, 15, 40);
        return;
    }
    self->itemWait--;
    if (self->itemWait == 0) {
        Vec way;
        Mtx33 m;
        Vec front;
        fx32 s;
        s64 rangeSquare;
        fx32 range;
        s32 i;
        fx32 skill;
        way.y = 0;
        skill = self->skill;
        range = (fx32) ((s64) skill * -0x2000 >> 12);
        rangeSquare = (s64) (range + 0x10000) * (range + 0x10000);
        for (i = 0; i < RACERS; i++) {
            Racer *other = gRacers[i];
            if (other != self && other) {
                s64 far;
                way.x = other->pos.x - self->pos.x;
                way.z = other->pos.z - self->pos.z;
                far = aiSquare(way.x) + aiSquare(way.z);
                if (far < rangeSquare) {
                    fx32 near;
                    fx32 edge = 0x1000 - ((skill * 0x1D0 >> 12) + 0xD50);
                    s = fxSin(FX_Div(aiRoot(far), range + 0x10000) << 6);
                    near = 0x1000 - s;
                    {
                        fx32 c = fxSinCos(self->rot.y, &s);
                        MTX_RotY33_(&m, s, c);
                    }
                    mtxScaledZ(-0x1000, &m, &front);
                    if (way.x != 0 || way.y != 0 || way.z != 0)
                        VEC_Normalize(&way, &way);
                    if (VEC_DotProduct(&front, &way) > 0x1000 - (edge * near >> 12)) {
                        self->buttons.useItem = TRUE;
                        break;
                    }
                }
            }
        }
        if (!self->buttons.useItem) {
            s32 chance, more;
            self->itemWait = racerWaitForItem(self, 20, 10, 30, 10);
            self->itemTries++;
            more = self->skill * 200 >> 12;
            chance = randomBelow(&self->random, more + 600);
            if (self->rank == 0)
                chance >>= 3;
            if (chance < self->itemTries) {
                if (randomBelow(&self->random, 2) == 0)
                    self->buttons.dropItem = TRUE;
                else
                    self->buttons.useItem = TRUE;
            }
        }
        if (self->buttons.useItem)
            self->itemWait = racerWaitForItem(self, 12, 3, 16, 5);
    }
}

/* @implements main:02037D58 ds racerThinkBoost
   when it points at its next point */
void racerThinkBoost(Racer *self) {
    if (self->itemWait == -1) {
        self->itemWait = racerRandom(self, 15, 40);
        return;
    }
    self->itemWait--;
    if (self->itemWait == 0) {
        s32 chance;
        switch (self->itemLevel) {
        case 0:
            chance = 500;
            break;
        case 1:
            chance = 500;
            break;
        case 2:
            chance = 800;
            break;
        case 3:
            chance = 900;
            break;
        }
        if ((s32) randomBelow(&gRandom, 1000) < chance && self->magnetState == 0 && self->boost == 0) {
            Mtx33 m;
            Vec angle;
            Vec front;
            Vec way;
            angle.x = 0;
            angle.y = -self->heading;
            angle.z = 0;
            mtx33FromAngles(&m, &angle);
            mtxScaledZ(-0x1000, &m, &front);
            way.x = self->pathNode->pos.x - self->pos.x;
            way.y = 0;
            way.z = self->pathNode->pos.z - self->pos.z;
            if (way.x != 0 || way.z != 0)
                VEC_Normalize(&way, &way);
            if (VEC_DotProduct(&front, &way) >= (self->skill * 0x130 >> 12) + 0xE00)
                self->buttons.useItem = TRUE;
        }
        self->itemWait = racerWaitForItem(self, 15, 8, 30, 12);
    }
}

/* @implements main:02037ED8 ds racerWaitForItem
   frames to wait: from slowest to fastest by its skill, and as many more by chance */
s32 racerWaitForItem(Racer *self, s32 slow, s32 fast, s32 slowMore, s32 fastMore) {
    s32 wait;
    s32 more = (fastMore - slowMore) * self->skill >> 12;
    more += slowMore;
    if (more != 0)
        more = randomBelow(&self->random, more);
    wait = (fast - slow) * self->skill >> 12;
    wait += slow;
    return wait + more;
}

/* @implements main:02037F58 ds racerThinkTrap
   when another racer comes up behind it on the same way */
void racerThinkTrap(Racer *self) {
    Vec way;
    way.y = 0;
    if (self->itemWait == -1) {
        self->itemWait = racerRandom(self, 15, 40);
        return;
    }
    self->itemWait--;
    if (self->itemWait == 0) {
        Mtx33 m;
        Vec front;
        Vec otherFront;
        fx32 s;
        fx32 skill = self->skill;
        s64 rangeSquare;
        fx32 range;
        s32 i;
        range = (fx32) ((s64) skill * -0x12000 >> 12);
        rangeSquare = (s64) (range + 0x20000) * (range + 0x20000);
        for (i = 0; i < RACERS; i++) {
            Racer *other = gRacers[i];
            if (other && other != self) {
                s64 far;
                way.x = self->pos.x - other->pos.x;
                way.z = self->pos.z - other->pos.z;
                far = aiSquare(way.x) + aiSquare(way.z);
                if (far < rangeSquare) {
                    fx32 near, c;
                    fx32 sameEdge = 0x1000 - ((skill * 0xE0 >> 12) + 0xE00);
                    fx32 edge = 0x1000 - ((skill * 0x1D0 >> 12) + 0xD50);
                    s = fxSin(FX_Div(aiRoot(far), range + 0x20000) << 6);
                    near = 0x1000 - s;
                    c = fxSinCos(-self->heading, &s);
                    MTX_RotY33_(&m, s, c);
                    mtxScaledZ(-0x1000, &m, &front);
                    c = fxSinCos(-other->heading, &s);
                    MTX_RotY33_(&m, s, c);
                    mtxScaledZ(-0x1000, &m, &otherFront);
                    if (VEC_DotProduct(&front, &otherFront) > 0x1000 - (sameEdge * near >> 12)) {
                        if (way.x != 0 || way.y != 0 || way.z != 0)
                            VEC_Normalize(&way, &way);
                        if (VEC_DotProduct(&front, &way) > 0x1000 - (edge * near >> 12)) {
                            self->buttons.useItem = TRUE;
                            break;
                        }
                    }
                }
            }
        }
        self->itemWait = racerWaitForItem(self, 20, 10, 30, 10);
        if (!self->buttons.useItem) {
            s32 more;
            self->itemTries++;
            more = self->skill * 100 >> 12;
            if ((s32) randomBelow(&self->random, more + 400) < self->itemTries)
                self->buttons.useItem = TRUE;
        }
    }
}

/* @implements main:02038204 ds racerThinkShield
   now and then while another racer is near */
void racerThinkShield(Racer *self) {
    if (self->itemWait == -1) {
        self->itemWait = racerRandom(self, 15, 40);
        return;
    }
    self->itemWait--;
    if (self->itemWait == 0) {
        s32 i;
        s64 rangeSquare;
        fx32 range;
        range = (fx32) ((s64) self->skill * 0x12000 >> 12);
        rangeSquare = (s64) (range + 0x6000) * (range + 0x6000);
        for (i = 0; i < RACERS; i++) {
            Racer *other = gRacers[i];
            if (other && other != self) {
                fx32 z = other->pos.z - self->pos.z;
                fx32 x = other->pos.x - self->pos.x;
                s64 far = aiSquare(x) + aiSquare(z);
                if (far < rangeSquare) {
                    fx32 near = 0x1000 - fxCos((0x1000 - FX_Div(aiRoot(far), range + 0x6000)) << 6);
                    if ((s32) randomBelow(&self->random, 1000) < near * 200 >> 12) {
                        self->buttons.useItem = TRUE;
                        break;
                    }
                }
            }
        }
        self->itemWait = racerWaitForItem(self, 15, 8, 30, 12);
        if (!self->buttons.useItem) {
            s32 more;
            self->itemTries++;
            more = self->skill * 10 >> 12;
            if ((s32) randomBelow(&self->random, more + 120) < self->itemTries) {
                if (randomBelow(&self->random, 2) == 0)
                    self->buttons.dropItem = TRUE;
                else
                    self->buttons.useItem = TRUE;
            }
        }
    }
}

/* @implements main:02038488 ds racerThinkMagnet
   when another racer is ahead within the magnet's reach */
void racerThinkMagnet(Racer *self) {
    Vec way;
    way.y = 0;
    if (self->itemWait == -1) {
        self->itemWait = racerRandom(self, 15, 40);
        return;
    }
    self->itemWait--;
    if (self->itemWait == 0) {
        Mtx33 m;
        Vec front;
        fx32 s;
        s64 rangeSquare;
        fx32 range, skill;
        s32 i;
        switch (self->itemLevel) {
        case 0:
            range = 0xF000;
            break;
        case 1:
            range = 0x14000;
            break;
        case 2:
        case 3:
            range = 0x1E000;
            break;
        }
        skill = self->skill;
        range += ((0x1000 - skill) * 0x40 >> 12) * range >> 8;
        rangeSquare = (s64) range * range;
        for (i = 0; i < RACERS; i++) {
            Racer *other = gRacers[i];
            if (other && other != self) {
                s64 far;
                way.x = other->pos.x - self->pos.x;
                way.z = other->pos.z - self->pos.z;
                far = aiSquare(way.x) + aiSquare(way.z);
                if (far < rangeSquare) {
                    fx32 near, c;
                    fx32 edge = 0x1000 - ((skill * 0x10 >> 12) + 0xCD0);
                    s = fxSin(FX_Div(aiRoot(far), range) << 6);
                    near = 0x1000 - s;
                    c = fxSinCos(self->rot.y, &s);
                    MTX_RotY33_(&m, s, c);
                    mtxScaledZ(-0x1000, &m, &front);
                    if (way.x != 0 || way.y != 0 || way.z != 0)
                        VEC_Normalize(&way, &way);
                    if (VEC_DotProduct(&front, &way) > 0x1000 - (edge * near >> 12)) {
                        self->buttons.useItem = TRUE;
                        break;
                    }
                }
            }
        }
        self->itemWait = racerWaitForItem(self, 20, 10, 30, 10);
        if (!self->buttons.useItem) {
            s32 more;
            self->itemTries++;
            more = self->skill * 70 >> 12;
            if ((s32) randomBelow(&self->random, more + 250) < self->itemTries) {
                if (randomBelow(&self->random, 2) == 0)
                    self->buttons.dropItem = TRUE;
                else
                    self->buttons.useItem = TRUE;
            }
        }
    }
}

}
