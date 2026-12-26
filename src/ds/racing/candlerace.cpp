/* candlerace.cpp: the challenge to put out the eight candles of the island within a minute. An arrow shows the nearest one
   that still burns. */
#include "ds.h"
#include "nitro.h"
#include "hubobjects.h"
#include "hubrace.h"

#define CANDLES 8
#define CANDLE_TIME 0x708                       /* frames, 30 to a second */

struct CandleRace : Challenge {
    s32 time;                                   /* B0: frames gone by */
    u8 halted;                                  /* B4: while Taj talks */
    Thing *candles[CANDLES];                    /* B8 */
    fx32 outroLight;                            /* D8 */
    Thing *arrow;                               /* DC */
    Thing *nearest;                             /* E0 */
    u8 arrowMade;                               /* E4 */
};

extern "C" {
extern u8 vtCandleRace[];
extern ThinkWords challengeStatesBlock[];        /* the states of all the challenges, by the address of the first */
extern const Think challengeCandleOut;          /* what a candle does that is out */

static inline BOOL candleBurns(Thing *candle) { return thingThinkDiffers(candle, challengeStatesBlock, &challengeCandleOut); }

void candleRaceRelight(CandleRace *self);

/* @implements ov1:020EED60 ds candleRaceDestroy */
CandleRace *candleRaceDestroy(CandleRace *self)
{
    *(void **) self = vtCandleRace;
    if (self->arrow) {
        objectKill(self->arrow);
        self->arrow = NULL;
    }
    challengeEnd(self);
    return self;
}

/* @implements ov1:020EED8C ds candleRaceDelete */
CandleRace *candleRaceDelete(CandleRace *self)
{
    *(void **) self = vtCandleRace;
    if (self->arrow) {
        objectKill(self->arrow);
        self->arrow = NULL;
    }
    challengeEnd(self);
    objectFree(self);
    return self;
}

/* @implements ov1:020EEDC0 ds candleRaceStart */
void candleRaceStart(CandleRace *self, s32 which)
{
    challengeStart(self);
    self->time = 0;
    Thing *candle = objectListFindKind(gObjects, 0x5B);
    for (s32 i = 0; i < CANDLES; i++) {
        candleRelight(candle, TRUE);
        candleStartEffects(candle);
        self->candles[i] = candle;
        candle = objectListFindNext(gObjects);
    }
}

/* @implements ov1:020EEE0C ds candleRaceMakeHud */
void candleRaceMakeHud(CandleRace *self)
{
    hudAddUsual(0xA, 0x64, 0xA, 0, 1);
    hudSend(0xA, 0, CANDLE_TIME * 2);
}

/* @implements ov1:020EEE2C ds candleRaceShowHud */
void candleRaceShowHud(CandleRace *self)
{
    hudSend(0xA, 3, 0);
}

/* @implements ov1:020EEE3C ds candleRaceHideHud */
void candleRaceHideHud(CandleRace *self)
{
    hudSend(0xA, 4, 0);
    if (self->arrow) {
        guideArrowEnd(self->arrow);
        self->arrow = NULL;
    }
}

/* @implements ov1:020EEE60 ds candleRaceRemoveHud */
void candleRaceRemoveHud(CandleRace *self)
{
    hudDrop(0xA, -1);
    if (self->arrow) {
        guideArrowEnd(self->arrow);
        self->arrow = NULL;
    }
}

/* @implements ov1:020EEE84 ds candleRaceRun
   the music gets faster by a fifth until the time is over */
void candleRaceRun(CandleRace *self)
{
    if (self->halted)
        return;
    if (!self->arrowMade) {
        self->arrow = objectListMakeOwn(gObjects, 0x111, 4, 0, 0, 0);
        self->arrowMade = 1;
    }
    self->time++;
    s32 left = CANDLE_TIME - self->time;
    if (left < 0)
        left = 0;
    hudSend(0xA, 0, left * 2);
    if ((self->time & 7) == 0)
        musicSetTempo(fxLerp(FX_ONE, 0x1333, FX_Div(self->time, CANDLE_TIME)));

    BOOL allOut = TRUE;
    fx32 least = 0x7FFFFFFF;
    Thing *nearest = NULL;
    for (s32 i = 0; i < CANDLES; i++) {
        if (candleBurns(self->candles[i])) {
            allOut = FALSE;
            fx32 distance = vecDistanceSquared(&gRacers->pos, &self->candles[i]->pos);
            if (distance < least) {
                least = distance;
                nearest = self->candles[i];
            }
        }
    }
    if (nearest && nearest != self->nearest) {
        self->nearest = nearest;
        guideArrowPointAt(self->arrow, nearest);
    }
    if (allOut)
        objectSetState(self, challengeThinkWon2);
    if (self->time > CANDLE_TIME || self->givenUp) {
        candleRaceRelight(self);
        objectSetState(self, challengeThinkLost3);
    }
}

/* @implements ov1:020EF004 ds candleRaceWon */
void candleRaceWon(CandleRace *self)
{
    progressSet(gameProgress, 1);
}

/* @implements ov1:020EF014 ds candleRaceOutro
   stars round the player, he is gone, dark; at the start of the island it gets light again and Taj is there */
BOOL candleRaceOutro(CandleRace *self, BOOL first)
{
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
        candleRaceRelight(self);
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
    return FALSE;
}

/* @implements ov1:020EF240 ds candleRaceRelight */
void candleRaceRelight(CandleRace *self)
{
    for (s32 i = 0; i < CANDLES; i++) {
        candleRelight(self->candles[i], FALSE);
        candleStopEffects(self->candles[i]);
    }
}
}
