/* arenaRank.cpp: which of two racers is behind the other, by the rule of each game. Who has gone is behind; when all is equal,
   the one with the higher number. */
#include "ds.h"
#include "nitro.h"
#include "arena.h"

extern "C" {

/* the parts of an egg that decide who was first */
struct RankEgg : PictureThing {
    u8 padA4[0x48];
    s32 player;                         /* 0EC */
    u8 padF0[0x2C];
    u32 laidTime;                       /* 11C */

    void arenaEggHatched();
    void arenaEggInNest();
};

/* the states of the scene, only to be named in the table below */
struct ArenaScene {
    void arenaIntroState();
    void arenaRaceState();
    void arenaFinishState();
    void arenaWaitFadeState();
    void arenaLeaveState();
};

/* The table of states of the arena. arena.cpp uses it too; it stands here because the compiler reads the first word of a constant
   through the start of the table, and here the order of the instructions hangs on that. */
typedef void (RankEgg::*RankEggState)();
typedef void (ArenaScene::*ArenaSceneState)();
ArenaSceneState arenaIntro11 = &ArenaScene::arenaIntroState;
ArenaSceneState arenaLeave10 = &ArenaScene::arenaLeaveState;
ArenaSceneState arenaWaitFade9 = &ArenaScene::arenaWaitFadeState;
ArenaSceneState arenaLeave8 = &ArenaScene::arenaLeaveState;
ArenaSceneState arenaWaitFade7 = &ArenaScene::arenaWaitFadeState;
ArenaSceneState arenaLeave6 = &ArenaScene::arenaLeaveState;
ArenaSceneState arenaWaitFade5 = &ArenaScene::arenaWaitFadeState;
ArenaSceneState arenaRace4 = &ArenaScene::arenaRaceState;
ArenaSceneState arenaFinish3 = &ArenaScene::arenaFinishState;
ArenaSceneState arenaWaitFade2 = &ArenaScene::arenaWaitFadeState;
ArenaSceneState arenaLeave1 = &ArenaScene::arenaLeaveState;
RankEggState arenaEggHatched0B = &RankEgg::arenaEggHatched;
RankEggState arenaEggInNest12 = &RankEgg::arenaEggInNest;
static inline RankEggState rankEggState(RankEgg *egg) { return (RankEggState) egg->state; }
static inline bool rankEggIs(RankEgg *egg, RankEggState &state) { return rankEggState(egg) == state; }

BOOL arenaIsBehindEggs(s32 a, s32 b);
BOOL arenaIsBehindTreasure(s32 a, s32 b);
BOOL arenaIsBehindBalloons(s32 a, s32 b);
BOOL arenaIsBehindCoins(s32 a, s32 b);

/* @implements ov0:020EF430 ds arenaIsBehind */
BOOL arenaIsBehind(s32 a, s32 b)
{
    if (gRacers[a] == NULL) {
        return TRUE;
    }
    if (gRacers[b] == NULL) {
        return FALSE;
    }
    switch (gLevel) {
    case LEVEL_EGGS:
        return arenaIsBehindEggs(a, b);
    case LEVEL_TREASURE:
        return arenaIsBehindTreasure(a, b);
    case LEVEL_BALLOONS:
    case LEVEL_BALLOONS2:
        return arenaIsBehindBalloons(a, b);
    default:
        return arenaIsBehindCoins(a, b);
    }
}

/* @implements ov0:020EF48C ds arenaIsBehindEggs
   eggs hatched, then the oldest egg in the nest, the first one hatched, and who has taken one last */
BOOL arenaIsBehindEggs(s32 a, s32 b)
{
    u32 nestA, nestB, hatchedA, hatchedB;

    if (!gRacers[a]->inGame && !gRacers[b]->inGame) {
        return TRUE;
    }
    if (!gRacers[b]->inGame) {
        return FALSE;
    }
    if (!gRacers[a]->inGame) {
        return TRUE;
    }
    if (gRacers[b]->score > gRacers[a]->score) {
        return TRUE;
    }
    if (gRacers[a]->score > gRacers[b]->score) {
        return FALSE;
    }
    nestA = 0xFFFFFFFF;
    nestB = 0xFFFFFFFF;
    hatchedA = 0xFFFFFFFF;
    hatchedB = 0xFFFFFFFF;
    for (RankEgg *egg = (RankEgg *) objectListFindKind(gObjects, 0x74); egg != NULL; egg = (RankEgg *) objectListFindNext(gObjects)) {
        if (a == egg->player) {
            if (rankEggIs(egg, arenaEggInNest12) && egg->laidTime < nestA) {
                nestA = egg->laidTime;
            } else if (rankEggIs(egg, arenaEggHatched0B) && egg->laidTime < hatchedA) {
                hatchedA = egg->laidTime;
            }
        } else if (b == egg->player) {
            if (rankEggIs(egg, arenaEggInNest12) && egg->laidTime < nestB) {
                nestB = egg->laidTime;
            } else if (rankEggIs(egg, arenaEggHatched0B) && egg->laidTime < hatchedB) {
                hatchedB = egg->laidTime;
            }
        }
    }
    if (nestB < nestA) {
        return TRUE;
    }
    if (nestA < nestB) {
        return FALSE;
    }
    if (hatchedB < hatchedA) {
        return TRUE;
    }
    if (hatchedA < hatchedB) {
        return FALSE;
    }
    if (gRacers[b]->gotTime > gRacers[a]->gotTime) {
        return TRUE;
    }
    if (gRacers[a]->gotTime > gRacers[b]->gotTime) {
        return FALSE;
    }
    if (a > b) {
        return TRUE;
    }
    return FALSE;
}

/* @implements ov0:020EF6D0 ds arenaIsBehindTreasure
   coins at home, who brought them first, coins on the way, and who has taken one last */
BOOL arenaIsBehindTreasure(s32 a, s32 b)
{
    if (!gRacers[a]->inGame && !gRacers[b]->inGame) {
        return TRUE;
    }
    if (!gRacers[b]->inGame) {
        return FALSE;
    }
    if (!gRacers[a]->inGame) {
        return TRUE;
    }
    if (gRacers[b]->score > gRacers[a]->score) {
        return TRUE;
    }
    if (gRacers[a]->score > gRacers[b]->score) {
        return FALSE;
    }
    if (gRacers[b]->bankTime < gRacers[a]->bankTime) {
        return TRUE;
    }
    if (gRacers[a]->bankTime < gRacers[b]->bankTime) {
        return FALSE;
    }
    if (gRacers[b]->coins > gRacers[a]->coins) {
        return TRUE;
    }
    if (gRacers[a]->coins > gRacers[b]->coins) {
        return FALSE;
    }
    if (gRacers[b]->gotTime > gRacers[a]->gotTime) {
        return TRUE;
    }
    if (gRacers[a]->gotTime > gRacers[b]->gotTime) {
        return FALSE;
    }
    if (a > b) {
        return TRUE;
    }
    return FALSE;
}

/* @implements ov0:020EF7AC ds arenaIsBehindBalloons
   balloons left; of two that are out, who was out first */
BOOL arenaIsBehindBalloons(s32 a, s32 b)
{
    if (gRacers[b]->score > gRacers[a]->score) {
        return TRUE;
    }
    if (gRacers[a]->score > gRacers[b]->score) {
        return FALSE;
    }
    if (gRacers[a]->score == 0 && gRacers[b]->score == 0) {
        if (gRacers[a]->outTime < gRacers[b]->outTime) {
            return TRUE;
        }
        if (gRacers[b]->outTime < gRacers[a]->outTime) {
            return FALSE;
        }
    }
    if (a > b) {
        return TRUE;
    }
    return FALSE;
}

/* @implements ov0:020EF80C ds arenaIsBehindCoins
   coins, then who had them first; without any, who has lost its last one later */
BOOL arenaIsBehindCoins(s32 a, s32 b)
{
    if (!gRacers[a]->inGame && !gRacers[b]->inGame) {
        return TRUE;
    }
    if (!gRacers[b]->inGame) {
        return FALSE;
    }
    if (!gRacers[a]->inGame) {
        return TRUE;
    }
    if (gRacers[b]->coins > gRacers[a]->coins) {
        return TRUE;
    }
    if (gRacers[a]->coins > gRacers[b]->coins) {
        return FALSE;
    }
    if (gRacers[a]->coins != 0) {
        if (gRacers[b]->gotTime < gRacers[a]->gotTime) {
            return TRUE;
        }
        if (gRacers[a]->gotTime < gRacers[b]->gotTime) {
            return FALSE;
        }
    } else {
        if (gRacers[b]->bankTime > gRacers[a]->bankTime) {
            return TRUE;
        }
        if (gRacers[a]->bankTime > gRacers[b]->bankTime) {
            return FALSE;
        }
    }
    if (a > b) {
        return TRUE;
    }
    return FALSE;
}

}
