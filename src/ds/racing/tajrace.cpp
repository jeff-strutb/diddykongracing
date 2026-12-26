/* tajrace.cpp: a race against Taj in the open world, three laps through a ring of gates. The gates are followed one by one,
   forwards and backwards, so that the lap, the place and the wrong way are known. */
#include "ds.h"
#include "nitro.h"
#include "hubobjects.h"
#include "hubrace.h"

#define LAPS 3
#define CLOSE_BY 0x148                          /* this part of a lap apart, the places are told by who is in front */

struct Gate : Drawn {
    u8 pad78[0x30];
    u8 lit;                                     /* A8 */
    u8 finish;                                  /* A9 */
    u8 padAA[0xA];
    fx32 near;                                  /* B4: squared, within it the gate is passed */
    fx32 far;                                   /* B8: squared, beyond it the player has left the way */
    Gate *prevGate, *nextGate;                  /* BC */
};

struct TajRace : Challenge {
    ObjectList gates;                           /* B0 */
    Gate *previous;                             /* E8 */
    Gate *current;                              /* EC */
    Gate *following;                            /* F0 */
    u16 wrongWay;                               /* F4: frames its sign still stands */
    u16 gateCount;                              /* F6 */
    u16 lapShown;                               /* F8 */
    u16 placeShown;                             /* FA */
    s32 passed;                                 /* FC: gates since the start */
    fx32 outroLight;                            /* 100 */
};

extern "C" {
extern u8 vtTajRace[];
s32 divideS32(s32 a, s32 b);
BOOL vecIsZero(const Vec *v);
void *spawnerGetFirst(void *places);
Placement *pathNodeGetNext(Placement *place, s32 i, void *places);        /* the i-th of those it leads to */
Thing *objectListGetFirst(ObjectList *list);
void *textGet(s32 text, s32 a);
void hudWidgetSetPriority(HudPart *part, s32 a);
void hudNumberSet(HudPart *part, s32 a);
void hudTextSet(HudPart *part, void *text);
void routeMarkSetNumber(Gate *gate, s32 which);
BOOL routeMarkIsReady(Gate *gate);

/* @implements ov1:020EE2D4 ds tajRaceUpdate */
void tajRaceUpdate(TajRace *self)
{
    challengeUpdate(self);
    objectListUpdate(&self->gates, 0);
}

/* @implements ov1:020EE2E8 ds tajRaceStart
   makes the gates: from the first of this vehicle each place leads to the next, until one starts a ring again */
void tajRaceStart(TajRace *self, s32 which)
{
    self->which = which;
    challengeStart(self);
    self->wrongWay = 0;
    s32 id = 0;
    switch (which) {
    case CHALLENGE_CAR:
        id = 0x32;
        break;
    case CHALLENGE_HOVER:
        id = 0x33;
        break;
    case CHALLENGE_PLANE:
        id = 0x34;
        break;
    }
    Placement *place = spawnerFindFirst(gSetups, 0xC3);
    for (; place; place = spawnerFindNext(gSetups)) {
        if (place->gate.route == id)
            break;
    }
    u16 count = 0;
    Gate *first = NULL;
    Gate *last = NULL;
    void *places = spawnerGetFirst(gSetups);
    while (place) {
        Gate *gate = (Gate *) objectListMakeOwn(&self->gates, 0xC3, 4, place->pos.x, place->pos.y, place->pos.z);
        gate->near = FX_MUL(place->gate.near, place->gate.near);
        gate->far = FX_MUL(place->gate.far, place->gate.far);
        routeMarkSetNumber(gate, which);
        count++;
        if (first == NULL) {
            first = gate;
            gate->finish = 1;
        } else {
            gate->prevGate = last;
            last->nextGate = gate;
        }
        last = gate;
        place = pathNodeGetNext(place, 0, places);
        if (place->gate.route > 0) {
            first->prevGate = gate;
            gate->nextGate = first;
            break;
        }
    }
    self->current = first;
    self->previous = first->prevGate;
    self->following = first->nextGate;
    self->passed = 0;
    self->gateCount = count;
    self->lapShown = 0xFFFF;
    self->placeShown = 0xFFFF;
}

/* @implements ov1:020EE44C ds tajRaceMakeHud */
void tajRaceMakeHud(TajRace *self)
{
    hudAddUsual(0xC, 0x80, 0x60, 0, 3);
    hudAdd(0x11, 0x80, 0x60, 0, 1, 3, 0x14, 0xCD);
    hudAdd(0x14, 0x80, 0x60, 0, 1, 3, 0x14, 0xCD);
    HudPart *part = hudAddUsual(0x17, 0x37, 0x12, 0, 1);
    hudWidgetSetPriority(part, 1);
    part->size = 0xC00;
    part = hudAddUsual(8, 0x2A, 0xA, 0, 1);
    hudWidgetSetPriority(part, 0);
    part->tell(0, LAPS);
    hudNumberSet(part, 1);
    part = hudAddUsual(9, 0xC, 0xA, 0, 1);
    hudTextSet(part, textGet(0xFBF, 0));
    hudAddUsual(0xD, 0x6E, 0xE, 0, 1);
}

/* @implements ov1:020EE51C ds tajRaceShowHud */
void tajRaceShowHud(TajRace *self)
{
    hudSend(8, 3, 0);
    hudSend(0xD, 3, 0);
    hudSend(9, 3, 0);
}

/* @implements ov1:020EE540 ds tajRaceHideHud */
void tajRaceHideHud(TajRace *self)
{
    hudSend(8, 4, 0);
    hudSend(0xD, 4, 0);
    hudSend(9, 4, 0);
    hudSend(0x17, 4, 0);
}

/* @implements ov1:020EE56C ds tajRaceRemoveHud */
void tajRaceRemoveHud(TajRace *self)
{
    hudDrop(0xC, -1);
    hudDrop(0x11, -1);
    hudDrop(0x14, -1);
    hudDrop(0x17, -1);
    hudDrop(8, -1);
    hudDrop(9, -1);
    hudDrop(0xD, -1);
}

/* @implements ov1:020EE5B8 ds tajRaceRun */
void tajRaceRun(TajRace *self)
{
    BOOL reached = FALSE;
    if (!self->following->finish) {
        if (vecDistanceSquared(&self->player->pos, &self->following->pos) < self->following->near)
            reached = TRUE;
    } else if (challengeLineIsCrossed(self)) {
        reached = TRUE;
    }
    if (reached) {
        self->current->lit = 0;
        self->following->lit = 1;
        self->previous = self->current;
        self->current = self->following;
        self->following = self->current->nextGate;
        self->passed++;
        if (self->wrongWay) {
            self->wrongWay = 0;
            hudSend(0xC, 4, 0);
        }
        if (!self->current->finish) {
            if (routeMarkIsReady(self->current))
                soundPlaySimple(0xCE, FX_ONE, 3, 0);
        } else if (self->passed == self->gateCount) {
            soundPlaySimple(0x59, FX_ONE, 3, 0);
            hudSend(0x14, 3, 0);
        } else if (self->passed == self->gateCount * 2) {
            soundPlaySimple(0x69, FX_ONE, 3, 0);
            hudSend(0x11, 3, 0);
            hudSend(0x17, 3, 0);
        }
    } else {
        BOOL back = FALSE;
        if (!self->previous->finish) {
            if (vecDistanceSquared(&self->player->pos, &self->previous->pos) < self->previous->near
                && vecDistanceSquared(&self->player->pos, &self->current->pos) > self->current->near)
                back = TRUE;
        } else if (challengeLineIsCrossed(self)) {
            back = TRUE;
        }
        if (back) {
            self->following->lit = 0;
            self->current->lit = 0;
            self->following = self->current;
            self->current = self->previous;
            self->previous = self->current->prevGate;
            self->passed--;
            if (self->wrongWay == 0) {
                if (gFrame & 1)
                    soundPlaySimple(0x58, FX_ONE, 3, 0);
                else
                    soundPlaySimple(0x57, FX_ONE, 3, 0);
            }
            self->wrongWay = 0x3C;
            hudSend(0xC, 3, 0);
        }
    }
    if (self->wrongWay) {
        self->wrongWay--;
        if (self->wrongWay == 0)
            hudSend(0xC, 4, 0);
    }
    if (vecDistanceSquared(&self->player->pos, &self->current->pos) > self->current->far
        && vecDistanceSquared(&self->player->pos, &self->following->pos) > self->following->far
        && vecDistanceSquared(&self->player->pos, &self->previous->pos) > self->previous->far) {
        self->rival->racing = 0;
        objectSetState(self, challengeThinkLost);
    }

    s32 lap = divideS32(self->passed, self->gateCount);
    if (lap != self->lapShown) {
        hudSend(8, 0, lap + 1);
        self->lapShown = lap;
        if (lap == LAPS - 1)
            musicSetTempo(0x1333);
    }
    BOOL leads = FALSE;
    if (lap > self->rival->lap) {
        leads = TRUE;
    } else if (lap == self->rival->lap) {
        fx32 ours = FX_Div((self->passed - lap * self->gateCount) << 12, self->gateCount << 12);
        fx32 ahead = ours - FX_Div(self->rival->along, self->rival->lengths[self->rival->points - 2]);
        if (ahead > CLOSE_BY)
            leads = TRUE;
        if (absS32(ahead) <= CLOSE_BY) {
            Vec way = self->rival->velocity;
            Vec apart;
            if (vecIsZero(&way)) {
                way = self->line->normal;
            } else {
                VEC_Normalize(&way, &way);
            }
            VEC_Subtract(&self->player->pos, &self->rival->pos, &apart);
            if (VEC_DotProduct(&apart, &way) > 0)
                leads = TRUE;
        }
    }
    if (leads && self->placeShown != 1) {
        hudSend(0xD, 0, 1);
        self->placeShown = 1;
    } else if (!leads && self->placeShown != 2) {
        hudSend(0xD, 0, 2);
        self->placeShown = 2;
    }

    BOOL over = FALSE;
    if (self->passed >= self->gateCount * LAPS) {
        self->rival->speed = 0;
        self->rival->racing = 0;
        objectSetState(self, challengeThinkWon);
        over = TRUE;
    } else if (self->rival->lap >= LAPS || self->givenUp) {
        if (self->givenUp || crossLineIsCrossed(self->line, &self->rival->pos, &self->rival->velocity, FX_ONE)) {
            self->rival->racing = 0;
            objectSetState(self, challengeThinkLost2);
            over = TRUE;
        }
    }
    if (over) {
        for (Gate *gate = (Gate *) objectListGetFirst(&self->gates); gate; gate = (Gate *) gate->next)
            gate->lit = 1;
    }
}

/* @implements ov1:020EEA44 ds tajRaceWon */
void tajRaceWon(TajRace *self)
{
    switch (self->which) {
    case CHALLENGE_CAR:
        progressSet(gameProgress, 4);
        break;
    case CHALLENGE_HOVER:
        progressSet(gameProgress, 8);
        break;
    case CHALLENGE_PLANE:
        progressSet(gameProgress, 0x10);
        break;
    case CHALLENGE_CANDLES:
    case CHALLENGE_TOKENS:
        break;
    }
}

/* @implements ov1:020EEA84 ds tajRaceOutro
   Taj walks up to the player. After the hovercraft the player goes back to the island first: stars, dark, and light again */
BOOL tajRaceOutro(TajRace *self, BOOL first)
{
    if (self->which != CHALLENGE_HOVER) {
        if (self->frames == 0x50) {
            Thing *taj = objectListFindKind(gObjects, 0x73);
            placedSetPos(taj, self->player->pos.x - 0x4000, self->player->pos.y, self->player->pos.z - 0x1000);
            tajBodyToPlace(taj);
            tajEndChallenge(taj, TRUE);
            objectListMakeOwn(gObjects, 0x5C, 4, self->rival->pos.x, self->rival->pos.y, self->rival->pos.z);
            objectKill(self->rival);
            self->rival = NULL;
            self->removeHud();
            return TRUE;
        }
    } else {
        if (self->frames > 0x3C && self->frames < 0x46) {
            fx32 aside = randomBelow(&gRandom, 0x4CD);
            fx32 ahead = randomBelow(&gRandom, 0x4CD);
            Player *player = self->player;
            objectListMakeOwn(gObjects, 0x119, 4, player->pos.x + aside - 0x266, player->pos.y + 0xCCD,
                          player->pos.z + ahead - 0x266);
        }
        if (self->frames == 0x46) {
            sceneItemHide(&self->player->vt2, TRUE);
            soundPlaySimple(0xD1, FX_ONE, 3, 0);
        } else if (self->frames == 0x64) {
            self->outroLight = 0;
            G2x_SetBlendBrightness_(BLEND_MAIN, 0x1F, 0);
            G2x_SetBlendBrightness_(BLEND_SUB, 0x1F, 0);
        } else if (self->frames > 0x64 && self->frames < 0x3E8 && self->outroLight > -0x10000) {
            self->outroLight -= 0xB33;
            G2x_ChangeBlendBrightness_(BLEND_MAIN, self->outroLight >> 12);
            G2x_ChangeBlendBrightness_(BLEND_SUB, self->outroLight >> 12);
        } else if (self->frames < 0x3E8 && self->outroLight <= -0x10000) {
            self->frames = 0x3E8;
            self->removeHud();
            Placement *start = hubFindStart(gScene, 0x64);
            Player *player = self->player;
            racerPlace(player, start->pos.x, start->pos.y, start->pos.z, -(start->start.angle & 0xFFFFF));
            sceneItemHide(&player->vt2, FALSE);
            Thing *taj = objectListFindKind(gObjects, 0x73);
            objectListMakeOwn(gObjects, 0x5C, 4, taj->pos.x, taj->pos.y, taj->pos.z);
            placedSetPos(taj, self->player->pos.x - 0x4000, self->player->pos.y, self->player->pos.z - 0x1000);
            tajBodyToPlace(taj);
            tajEndChallenge(taj, TRUE);
            objectKill(self->rival);
            self->rival = NULL;
        } else if (self->frames > 0x3E8) {
            self->outroLight += 0xB33;
            G2x_ChangeBlendBrightness_(BLEND_MAIN, self->outroLight >> 12);
            G2x_ChangeBlendBrightness_(BLEND_SUB, self->outroLight >> 12);
            if (self->outroLight >= 0) {
                G2x_ChangeBlendBrightness_(BLEND_MAIN, 0);
                G2x_ChangeBlendBrightness_(BLEND_SUB, 0);
                return TRUE;
            }
        }
    }
    return FALSE;
}

/* @implements ov1:020EED0C ds tajRaceDestroy */
TajRace *tajRaceDestroy(TajRace *self)
{
    *(void **) self = vtTajRace;
    objectListEmpty(&self->gates);
    objectListDestroy(&self->gates);
    challengeEnd(self);
    return self;
}

/* @implements ov1:020EED34 ds tajRaceDelete */
TajRace *tajRaceDelete(TajRace *self)
{
    *(void **) self = vtTajRace;
    objectListEmpty(&self->gates);
    objectListDestroy(&self->gates);
    challengeEnd(self);
    objectFree(self);
    return self;
}
}
