/* computerdriver.c: how the computer drives. For each racer it steers it sets the same buttons and
 * stick a player's pad would: along the course's checkpoints in a race, between the nodes of the
 * arena in the challenges.
 */
#include "racerinput.h"

#define NODE_NONE 255
#define CHALLENGE_BIT 0x40
#define CHALLENGE_BATTLE 64
#define CHALLENGE_BANANAS 65
#define CHALLENGE_EGGS 66
#define ARENA_RACERS 4

/* What a racer wants, aiWant, in a race */
#define WANT_NOTHING 0
#define WANT_HIT_AHEAD 4
#define WANT_HIT_BEHIND 5

/* The parts of a level's header the computer reads */
typedef struct {
    u8 pad_0[12];
    u8 skill[10];               /* 0x0C  by the character */
    u8 skillAdventure[10];      /* 0x16  by the character */
    u8 pad_20[10];
    s8 chances[7];              /* 0x2A  of each choice in a challenge, in percent */
    u8 pad_31[27];
    s8 raceType;                /* 0x4C */
} AiLevelHeader;

/* How well the computer drives this level. The pairs are the chances for the last and for the
   first of the computer's racers; each is followed by what is added to it as the race goes on. */
typedef struct {
    f32 speedLast;              /* 0x00 */
    f32 speedFirst;             /* 0x04 */
    s8 trick[2];                /* 0x08 */
    s8 trickStep[2];            /* 0x0A */
    s8 balloon[2];              /* 0x0C */
    s8 balloonStep[2];          /* 0x0E */
    s8 weapon[2];               /* 0x10 */
    s8 weaponStep[2];           /* 0x12 */
    s8 other[2];                /* 0x14 */
    s8 otherStep[2];            /* 0x16 */
} AiTuning;

/* A checkpoint of the course: 60 bytes */
typedef struct {
    f32 sideZ;                  /* 0x00  the direction across the course */
    f32 cp_4;                   /* 0x04 */
    f32 sideX;                  /* 0x08 */
    f32 cp_C;                   /* 0x0C */
    f32 x;                      /* 0x10 */
    f32 y;                      /* 0x14 */
    f32 z;                      /* 0x18 */
    f32 scale;                  /* 0x1C */
    u8 cp_20[14];
    s8 laneX[4];                /* 0x2E  how far across each of the four lanes is */
    s8 laneY[4];                /* 0x32 */
    u8 cp_36[6];
} AiCheckpoint;

/* A node of an arena, as its map places it */
typedef struct {
    ObjectEntry common;
    u8 node_8;
    u8 id;                      /* 0x09 */
    u8 node_A[4];
    s8 floor;                   /* 0x0E */
} NodeEntry;

/* What an egg keeps */
typedef struct {
    u8 egg_0[10];
    s8 nest;                    /* 0x0A  the racer whose nest it lies in */
    s8 state;                   /* 0x0B  0: free, 3: hatching in a nest */
} EggData;

/* A place of the egg challenge, as its map places it */
typedef struct {
    ObjectEntry common;
    s8 kind;                    /* 0x08  0: where the eggs appear, 2: a nest */
    s8 owner;                   /* 0x09 */
} EggPlaceEntry;

#define OBJ_RACER 1
#define OBJ_WEAPON_BALLOON 17
#define OBJ_EGG 45
#define OBJ_EGG_PLACE 92

extern s8 gAiWeaponKinds[];             /* the kind of each weapon */
extern s8 gAiStartLanes[];             /* the lane, by place */
extern s8 gAiLanes[];             /* the lane, by the computer racers ahead */
extern s8 gEggProgress[ARENA_RACERS]; /* each racer's eggs, 0x40: one hatches, 0x80: it carries one */
extern s8 gBattleHunters[ARENA_RACERS]; /* who hunts each racer: his number + 1 */
extern s8 gBattleFloors[ARENA_RACERS]; /* the floor each player is on */
extern s16 gBossRushTime;              /* the time until a boss runs faster */

Object **objectList(s32 *first, s32 *count);
s32 finishGetTimer(void);
Object *racerAhead(Racer *racer, s32 places, f32 *distance);
AiCheckpoint *checkpointGet(s32 checkpoint, s32 alternative);
s32 checkpointCount(void);
Object **racersGet(s32 *count);
Object **racersGetByPlace(s32 *count);
Object *racerGet(s32 racerIndex);
s32 nodeZoneAt(f32 y);
s32 nodeNearest(f32 x, f32 y, f32 z, s32 kind);
s32 nodeNext(s32 node, s32 from, s32 direction);
s32 nodeFindWay(s32 node, s32 goal, s32 from, s32 direction);
Object *nodeGet(s32 node);
void *assetGet(s32 table);
f32 curveAtWithSlope(f32 *points, s32 first, f32 at, f32 *direction);
f32 curveSlope(f32 *points, s32 first, f32 at);
s32 challengeGet(void);
s32 bossRaceGet(void);
void racerPlayVoice(Object *obj, s32 sound, s32 range, s32 flags);
void bossPlaySoundAt(f32 x, f32 y, f32 z, s32 kind);
s32 cameraGetLayout(void);
u8 levelGetType(void);
AiLevelHeader *levelGetHeader(void);
AiTuning *levelGetAi(void);
s32 randomRange(s32 low, s32 high);
s32 mathAtan2f(f32 x, f32 z);
s32 trophyRaceWorld(void);
f32 sqrtf(f32 x);

void racerAiPlan(Object *obj, Racer *racer, s32 updateRate);
void racerAiBattle(Object *obj, Racer *racer, s32 updateRate);
void racerAiEggs(Object *obj, Racer *racer, s32 updateRate);
void racerAiRace(Object *obj, Racer *racer, s32 updateRate);
s32 racerAiChance(s32 percent);

/* @implements 0x80042D20 us racerAiPlan
   WHAT IT DOES: decides what a computer's racer wants: its lane, its speed, when to use balloons
   HOW: from its place, who is ahead and behind, and the level's chances, which run from the last
        of the computer's racers to the first
   WAITS: no
   entry: the racer; exit: its lane, plan and speed, and the buttons */
void racerAiPlan(Object *obj, Racer *racer, s32 updateRate) {
    f32 gapAhead;
    f32 gapBehind;
    f32 speed;
    s8 *weapons;
    f32 *speeds;
    f32 speedFirst;
    f32 speedLast;
    s16 i;                      /* a place, a wait at the start, the number of the speed */
    s16 leading;
    s16 computers;
    s16 before;
    s16 rank;
    s16 boss;
    s16 oldLane;
    s32 count;
    s32 total;                  /* the places from the last of the computer's racers to the first */
    Object **racers;
    Racer *ahead;
    Racer *back;
    AiTuning *tuning;
    AiLevelHeader *header;
    Object *other;
    s8 weapon;
    s8 *aggression;
    s8 *hates;
    s8 otherCharacter;
    s8 character;
    s16 otherChance;
    s16 trickChance;
    s16 balloonChance;
    s16 weaponChance;
    s16 firstPlayer;

    oldLane = racer->pathIndex;
    hates = (s8 *) assetGet(1);
    aggression = (s8 *) assetGet(2);
    header = levelGetHeader();
    racers = racersGetByPlace(&count);
    tuning = levelGetAi();
    if (racer->aiTime > 0) {
        racer->aiTime -= updateRate;
    } else {
        racer->aiTime = 0;
    }
    if (finishGetTimer()) {
        gRacerButtons |= BUTTON_A;
        return;
    }
    for (i = 0, leading = 0, computers = 0, firstPlayer = -1, before = TRUE; i < count; i++) {
        ahead = racers[i]->data.racer;
        if (ahead == racer) {
            before = FALSE;
            rank = i;
        }
        if (ahead->playerIndex == -1) {
            computers++;
            if (before) {
                leading++;
            }
        } else if (firstPlayer == -1) {
            firstPlayer = i;
        }
    }
    if (firstPlayer == -1) {
        firstPlayer = 0;
    }
    if (computers == 0) {
        return;
    }
    boss = bossRaceGet();
    if (gRacerCountdown == 0 && racer->vehicle != 4) {
        if (racer->aiLastPlace < rank) {
            i = rank - 1;
            if (i >= 0 && i < count) {
                ahead = racers[i]->data.racer;
                if (ahead->playerIndex != -1) {
                    if (boss == 0) {
                        racerPlayVoice(obj, 450, 8, 3);
                    } else {
                        bossPlaySoundAt(obj->trans.x, obj->trans.y, obj->trans.z, 5);
                    }
                    racerPlayVoice(racers[i], 354, 8, 2);
                }
            }
        }
        if (rank < racer->aiLastPlace) {
            i = rank + 1;
            if (i >= 0 && i < count) {
                ahead = racers[i]->data.racer;
                if (ahead->playerIndex != -1) {
                    racerPlayVoice(racers[rank + 1], 450, 8, 2);
                    if (boss == 0) {
                        racerPlayVoice(obj, 354, 8, 3);
                    } else {
                        bossPlaySoundAt(obj->trans.x, obj->trans.y, obj->trans.z, 3);
                    }
                }
            }
        }
    }
    racer->aiLastPlace = rank;
    gapAhead = 0.0f;
    gapBehind = 0.0f;
    ahead = NULL;
    other = racerAhead(racer, 1, &gapAhead);
    if (other != NULL) {
        ahead = other->data.racer;
    }
    back = NULL;
    other = racerAhead(racer, -1, &gapBehind);
    if (other != NULL) {
        back = other->data.racer;
    }
    character = racer->characterId;
    if (ahead != NULL) {
        otherCharacter = ahead->characterId;
    }
    if (computers < 7 && !trophyRaceWorld() && !bossRaceGet() && !challengeGet()) {
        if (gRacerCountdown == 100) {
            racer->aiSkill = randomRange(0, 2);
        }
    } else if (trophyRaceWorld()) {
        racer->aiSkill = header->skillAdventure[character];
    } else {
        racer->aiSkill = header->skill[character];
    }
    if (gRaceOpeningTime != 0.0f) {
        racer->pathIndex = gAiStartLanes[racer->place];
    }
    i = racer->aiSkill - 2;
    i <<= 2;
    if (i <= 300.0f - gRaceOpeningTime) {
        gRacerButtons |= BUTTON_A;
    }
    weapons = (s8 *) assetGet(12);
    if (racer->balloonLevel < 3) {
        weapon = weapons[racer->balloonKind * 3 + racer->balloonLevel];
    } else {
        weapon = racer->balloonKind;
    }
    total = 7;
    balloonChance = tuning->balloon[0] + (tuning->balloon[1] - tuning->balloon[0]) * (total - leading) / total;
    weaponChance = tuning->weapon[0] + (tuning->weapon[1] - tuning->weapon[0]) * (total - leading) / total;
    trickChance = tuning->trick[0] + (tuning->trick[1] - tuning->trick[0]) * (total - leading) / total;
    otherChance = tuning->other[0] + (tuning->other[1] - tuning->other[0]) * (total - leading) / total;
    if (racer->aiFlags & 1) {
        if (racer->fullUpdateTime == 0) {
            if (racer->balloonLevel == 0 && racerAiChance(balloonChance)) {
                racer->balloonLevel++;
            }
            if (firstPlayer == 0 && leading < 3 && racerAiChance(otherChance)) {
                racer->balloonKind = 0;
            }
        }
        if (racer->boostTime == 0 && gAiWeaponKinds[weapon] == 4 && racerAiChance(otherChance)) {
            gRacerButtonsReleased |= BUTTON_Z;
        }
        if (racer->balloonUses != 0) {
            if (gAiWeaponKinds[weapon] == 1) {
                if (ahead != NULL && ahead->playerIndex == -1) {
                    if (firstPlayer < 4) {
                        racer->aiTime = aggression[character] * 60;
                        racer->aiWant = WANT_HIT_AHEAD;
                    }
                } else if (racerAiChance(weaponChance) && firstPlayer < 2) {
                    racer->aiTime = aggression[character] * 60;
                    racer->aiWant = WANT_HIT_AHEAD;
                }
            }
            if (gAiWeaponKinds[weapon] == 2) {
                if (back != NULL && back->playerIndex == -1) {
                    if (firstPlayer < 4) {
                        racer->aiTime = aggression[character] * 60;
                        racer->aiWant = WANT_HIT_BEHIND;
                    }
                } else if (racerAiChance(weaponChance) && firstPlayer < 2) {
                    racer->aiTime = aggression[character] * 60;
                    racer->aiWant = WANT_HIT_BEHIND;
                }
            }
        }
        racer->aiFlags &= 0xFFFE;
    }
    if (racer->boostTime != 0) {
        if (!(racer->aiFlags & 2)) {
            if (racerAiChance(trickChance)) {
                racer->aiFlags |= 4;
            }
            racer->aiFlags |= 2;
        }
        if (racer->aiFlags & 4) {
            gRacerButtons &= ~BUTTON_A;
        }
    } else {
        racer->aiFlags &= ~2;
        if (racer->forwardSpeed > -12.0) {
            racer->aiFlags &= ~4;
        }
    }
    if (racer->aiFlags & 4) {
        gRacerButtons &= ~BUTTON_A;
    }
    if (racer->aiTime == 0) {
        if (racer->aiWant == WANT_HIT_AHEAD || racer->aiWant == WANT_HIT_BEHIND) {
            gRacerButtonsReleased |= BUTTON_Z;
        }
        racer->aiWant = WANT_NOTHING;
        if (back != NULL && back->playerIndex != -1 && gapBehind < 200.0f && leading != 0 && firstPlayer < 3
            && hates[character * 10 + otherCharacter] < 5) {
            racer->aiWant = WANT_HIT_BEHIND;
        }
        if (gRaceOpeningTime == 0.0f) {
            racer->pathIndex = gAiLanes[leading];
            if (racerAiChance(otherChance)) {
                racer->pathIndex--;
            }
        }
        racer->aiTime = 300;
    }
    /* 7U and not 7 or total: the ROM loads this 7 for itself and does not share the one in total */
    if (total - leading == 7U && back != NULL && gapBehind < -2500.0) {
        racer->aiFlags &= 0xFFFB;
        racer->pathIndex = 1;
    }
    if (gRacerCountdown == 0) {
        speedFirst = tuning->speedFirst;
        speedFirst = sqrtf((speedFirst * 0.025 + 0.561) / 0.004);
        speed = tuning->speedLast;
        speedLast = sqrtf((speed * 0.025 + 0.561) / 0.004);
        speed = speedLast;
        speed += (speedFirst - speedLast) / total * (total - leading);
        if (racer->pathIndex >= 2) {
            speed += (f32) (racer->pathIndex - 1) * 0.2;
        }
        speed = (speed * speed * 0.004 - 0.595) / 0.025;
        racer->aiSpeed = speed;
        if (ahead != NULL);     /* a test that left no code */
    }
    if (ahead != NULL && racer->pathIndex == 3 && gapAhead > 500.0) {
        racer->pathIndex = 2;
    }
    switch (racer->aiWant) {
        case WANT_NOTHING:
            if (ahead != NULL && ahead->playerIndex == -1 && ahead->aiWant == WANT_NOTHING
                && ahead->pathIndex == racer->pathIndex && gapAhead < 100.0) {
                racer->pathIndex++;
                if (racer->pathIndex > 3) {
                    racer->pathIndex = 3;
                }
            }
            break;
        case WANT_HIT_AHEAD:
            if (ahead != NULL) {
                racer->pathSide = ahead->pathSide;
            }
            break;
        case WANT_HIT_BEHIND:
            if (back != NULL) {
                racer->pathSide = back->pathSide;
            }
            break;
    }
    if ((i = challengeGet()) != 0 || boss != 0) {
        racer->pathIndex = 0;
        racer->aiWant = WANT_NOTHING;
        if (boss != 0) {
            speeds = (f32 *) assetGet(18);
            i = boss;
        } else {
            speeds = (f32 *) assetGet(17);
        }
        racer->aiSpeed = speeds[i - 1];
    }
    if (boss != 0) {
        if (gRacerCountdown != 0) {
            gBossRushTime = 900;
        } else {
            gBossRushTime -= updateRate;
            if (gBossRushTime < 0) {
                gBossRushTime = 0;
                if (rank == 1 && gapAhead > 650.0) {
                    racer->aiSpeed += 2.0;
                }
            } else {
                speedFirst = racer->aiSpeed;
                if (gBossRushTime > 720) {
                    speedFirst += 5.0;
                } else if (rank == 1 || gapBehind < 200.0) {
                    speedFirst += 10.0;
                }
                if (racer->aiSpeed < speedFirst) {
                    racer->aiSpeed = speedFirst;
                }
            }
        }
        if (racer->finished != 0) {
            racer->boostTime = 0;
            racer->stuckTime = 0;
            gRacerButtons &= ~BUTTON_A;
            gRacerButtons |= BUTTON_B;
            if (racer->forwardSpeed > -0.3) {
                gRacerButtons |= BUTTON_A;
                gRacerStickX = 0;
            }
        }
    }
    if (racer->backOutTime != 0) {
        racer->pathIndex = oldLane;
    }
    if (racer->pathSide > 64) {
        racer->pathSide = 64;
    }
    if (racer->pathHeight > 40) {
        racer->pathHeight = 40;
    }
    if (racer->pathSide < -64) {
        racer->pathSide = -64;
    }
    if (racer->pathHeight < -40) {
        racer->pathHeight = -40;
    }
}

/* @implements 0x80043ECC us racerAiLearn
   WHAT IT DOES: makes the computer's racers better as a player shows what he can do
   HOW: a boost, a boost driven without the A button, a balloon collected and a weapon used each
        raise their pair of chances by its step; all stay from 0 to 100
   WAITS: no
   entry: 0 to start anew; the player's racer; exit: the level's chances */
void racerAiLearn(s32 running, Racer *racer, s32 updateRate) {
    /* how long a boost was driven without the A button */
    static s8 gAiLearnCoastTime; /* at 0x8011D5BA */
    static s8 gAiLearnBoostSeen; /* at 0x8011D5BB */
    static s8 gAiLearnBalloonLevel; /* at 0x8011D5BC */
    AiTuning *tuning;
    s8 *weapons;
    s8 weapon;
    s32 i;

    if (running == 0) {
        gAiLearnCoastTime = 0;
        gAiLearnBoostSeen = 0;
        gAiLearnBalloonLevel = 0;
        return;
    }
    tuning = levelGetAi();
    if (racer->boostTime != 0) {
        if (gAiLearnBoostSeen == 0) {
            tuning->other[0] += tuning->otherStep[0];
            tuning->other[1] += tuning->otherStep[1];
            gAiLearnBoostSeen = 1;
        }
        if (!(gRacerButtons & BUTTON_A)) {
            gAiLearnCoastTime += updateRate;
        }
    } else {
        gAiLearnBoostSeen = 0;
        if (gAiLearnCoastTime > 20) {
            tuning->trick[0] += tuning->trickStep[0];
            tuning->trick[1] += tuning->trickStep[1];
        }
        gAiLearnCoastTime = 0;
    }
    if (racer->balloonUses != 0) {
        if (gAiLearnBalloonLevel < racer->balloonLevel) {
            tuning->balloon[0] += tuning->balloonStep[0];
            tuning->balloon[1] += tuning->balloonStep[1];
        }
        gAiLearnBalloonLevel = racer->balloonLevel;
    } else {
        gAiLearnBalloonLevel = 0;
    }
    weapons = (s8 *) assetGet(12);
    if ((gRacerButtonsReleased & BUTTON_Z) && racer->balloonUses != 0) {
        if (racer->balloonLevel < 3) {
            weapon = weapons[racer->balloonKind * 3 + racer->balloonLevel];
        } else {
            weapon = racer->balloonKind;
        }
        if (gAiWeaponKinds[weapon] == 1) {
            tuning->weapon[0] += tuning->weaponStep[0];
            tuning->weapon[1] += tuning->weaponStep[1];
        }
    }
    for (i = 0; i < 2; i++) {
        if (tuning->balloon[i] > 100 || tuning->balloon[i] < 0) {
            tuning->balloon[i] = 100;
        }
        if (tuning->trick[i] > 100 || tuning->trick[i] < 0) {
            tuning->trick[i] = 100;
        }
        if (tuning->other[i] > 100 || tuning->other[i] < 0) {
            tuning->other[i] = 100;
        }
        if (tuning->weapon[i] > 100 || tuning->weapon[i] < 0) {
            tuning->weapon[i] = 100;
        }
    }
}

/* @implements 0x80044170 us racerAiUpdate
   WHAT IT DOES: sets the buttons and the stick for a racer the computer drives
   HOW: by the kind of race; a racer that stood still for 60 frames backs out for 60 frames
   WAITS: no
   entry: the racer; exit: the buttons and the stick, at most 75 either way */
void racerAiUpdate(Object *obj, Racer *racer, s32 updateRate) {
    s32 raceType;

    raceType = levelGetType();
    switch (raceType) {
        case CHALLENGE_BATTLE:
        case CHALLENGE_BANANAS:
            racerAiBattle(obj, racer, updateRate);
            break;
        case CHALLENGE_EGGS:
            racerAiEggs(obj, racer, updateRate);
            break;
        default:
            racerAiRace(obj, racer, updateRate);
            break;
    }
    if (racer->backOutTime == 0 && racer->forwardSpeed < -0.5) {
        racer->backOutPause -= updateRate;
        if (racer->backOutPause < 0) {
            racer->backOutPause = 0;
        }
    }
    if (racer->forwardSpeed > -1.0 && racer->backOutTime == 0 && gRacerCountdown == 0 && gRaceOpeningTime == 0.0f
        && racer->wheelsDown != 0 && racer->backOutPause == 0) {
        racer->stuckTime += updateRate;
        if (racer->stuckTime > 60) {
            racer->stuckTime = 0;
            racer->backOutTime = 60;
            racer->backOutPause = 120;
            if (!(raceType & CHALLENGE_BIT)) {
                racer->pathIndex = (racer->pathIndex + 1) & 3;
            } else if (raceType == CHALLENGE_BATTLE || raceType == CHALLENGE_BANANAS) {
                if (racer->aiLastNode != NODE_NONE) {
                    racer->carrier = nodeGet(racer->aiLastNode);
                }
            }
        }
    } else {
        racer->backOutTime -= updateRate;
        racer->stuckTime = 0;
        if (racer->backOutTime < 0) {
            racer->backOutTime = 0;
        }
    }
    if (racer->backOutTime != 0) {
        gRacerStickX = -gRacerStickX;
        gRacerButtons &= ~BUTTON_A;
        gRacerStickY = -50;
        gRacerButtons |= BUTTON_B;
    }
    if (gRacerStickX > 75) {
        gRacerStickX = 75;
    }
    if (gRacerStickX < -75) {
        gRacerStickX = -75;
    }
    if (gRacerStickY > 75) {
        gRacerStickY = 75;
    }
    if (gRacerStickY < -75) {
        gRacerStickY = -75;
    }
}

/* @implements 0x80044450 us racerAiChance
   WHAT IT DOES: true in so many of a hundred cases
   HOW: a random number from 0 to 99
   WAITS: no
   entry: the percentage; exit: 1 or 0 */
s32 racerAiChance(s32 percent) {
    return randomRange(0, 99) < percent;
}

/* What a racer does in a battle, aiState */
#define BATTLE_START 0
#define BATTLE_CHOOSE 1
#define BATTLE_WANDER 2
#define BATTLE_COLLECT 3
#define BATTLE_HUNT 4
#define BATTLE_FLEE 5
#define BATTLE_LOST 6
#define BATTLE_HOME 7

/* @implements 0x8004447C us racerAiBattle
   WHAT IT DOES: drives a computer's racer in the battle and the banana challenge
   HOW: from node to node: carrier is the node it goes to, loopNode the one after it, chosen
        when it is near by what it does now: wander, collect, hunt a racer, flee or go home.
        Shoots when a racer on the same floor is ahead of it
   WAITS: no
   entry: the racer; exit: the buttons and the stick. The angle to the other racer is not wrapped
   but set to the end of the range (a bug of the game) */
void racerAiBattle(Object *obj, Racer *racer, s32 updateRate) {
    Object *node;
    s32 angle;
    NodeEntry *entry;
    NodeEntry *nextEntry;
    f32 dx;
    f32 dz;
    f32 distance;
    s32 value;
    Racer *otherRacer;
    s16 i;
    s16 target;
    s16 floor;                  /* the floor it is on; later how exactly it must aim to shoot */
    s16 backwards;
    s16 best;
    s16 bestHealth;
    s16 flag;                   /* it hunts the weakest; later: it is off its way's floors */
    AiLevelHeader *header;
    s8 raceType;
    s8 *chances;
    Object *other;

    gRacerButtonsPressed = 0;
    gRacerButtonsReleased = 0;
    gRacerButtons = 0;
    gRacerStickX = 0;
    gRacerStickY = 0;
    racersGet(&value);
    if (value != ARENA_RACERS) {
        return;
    }
    header = levelGetHeader();
    raceType = header->raceType;
    chances = header->chances;
    if (racer->aiState == BATTLE_START) {
        value = nodeNearest(obj->trans.x, obj->trans.y, obj->trans.z, 0);
        if (value != NODE_NONE) {
            racer->carrier = nodeGet(value);
            racer->aiState = BATTLE_CHOOSE;
            racer->aiLastNode = NODE_NONE;
        }
    }
    node = racer->carrier;
    if (node != NULL) {
        entry = (NodeEntry *) node->entry;
        dx = node->trans.x - obj->trans.x;
        dz = node->trans.z - obj->trans.z;
        distance = sqrtf(dx * dx + dz * dz);
        if (distance > 0.0) {
            value = (mathAtan2f(dx, dz) - 0x8000) & 0xFFFF;
            angle = value - (racer->heading & 0xFFFF);
            WRAP_ANGLE(angle);
            gRacerStickX = -angle >> 4;
        }
    }
    if (gRacerCountdown != 0) {
        racer->aiTime = 0;
    }
    if (racer->aiState == BATTLE_WANDER || racer->aiState == BATTLE_HUNT || racer->aiState == BATTLE_FLEE) {
        if (racer->aiTime > 0) {
            racer->aiTime -= updateRate;
        } else {
            racer->aiTime = 0;
        }
    }
    racer->arenaFloor = nodeZoneAt(obj->trans.y);
    switch (racer->aiState) {
        case BATTLE_CHOOSE:
            randomRange(0, 9);
            if (racer->balloonUses == 0) {
                if (racerAiChance(chances[3])) {
                    racer->aiState = BATTLE_COLLECT;
                } else if (racerAiChance(chances[6]) && raceType == CHALLENGE_BANANAS && racer->bananas >= 2) {
                    racer->aiState = BATTLE_HOME;
                } else if (racerAiChance(chances[5]) && gBattleHunters[racer->racerIndex] != 0) {
                    racer->aiTime = 1200;
                    racer->eggsInNest = gBattleHunters[racer->racerIndex] - 1;
                    racer->aiState = BATTLE_FLEE;
                } else {
                    racer->aiState = BATTLE_WANDER;
                    racer->aiTime = 300;
                }
            } else if (racerAiChance(chances[6]) && raceType == CHALLENGE_BANANAS && racer->bananas >= 2) {
                racer->aiState = BATTLE_HOME;
            } else if (racerAiChance(chances[0])) {
                if (racerAiChance(50)) {
                    backwards = TRUE;
                } else {
                    backwards = FALSE;
                }
                if (racerAiChance(chances[1])) {
                    flag = FALSE;
                } else {
                    flag = TRUE;
                }
                bestHealth = flag;
                bestHealth <<= 4;
                best = -1;
                for (i = 0; i < ARENA_RACERS; i++) {
                    if (backwards) {
                        target = 3 - i;
                    } else {
                        target = i;
                    }
                    if (gBattleHunters[target] == 0 && target != racer->racerIndex) {
                        otherRacer = racerGet(target)->data.racer;
                        if (!flag) {
                            if (bestHealth < otherRacer->bananas) {
                                bestHealth = otherRacer->bananas;
                                best = target;
                            }
                        } else if (otherRacer->bananas > 0 && otherRacer->bananas < bestHealth) {
                            bestHealth = otherRacer->bananas;
                            best = target;
                        }
                    }
                }
                if (racerAiChance(chances[2]) && cameraGetLayout() == 0) {
                    otherRacer = racerGet(target)->data.racer;
                    if (otherRacer->bananas > 0) {
                        best = 0;
                    }
                }
                if (best >= 0) {
                    racer->eggsInNest = best;
                    gBattleHunters[best] = racer->racerIndex + 1;
                    racer->aiState = BATTLE_HUNT;
                    racer->aiTime = 1200;
                } else {
                    racer->aiState = BATTLE_WANDER;
                    racer->aiTime = 1200;
                }
            } else {
                racer->aiState = BATTLE_WANDER;
                racer->aiTime = 300;
            }
            break;
        case BATTLE_WANDER:
        case BATTLE_COLLECT:
        case BATTLE_HUNT:
        case BATTLE_FLEE:
        case BATTLE_HOME:
            switch (racer->aiState) {
                case BATTLE_WANDER:
                    if (racer->aiTime == 0) {
                        racer->aiState = BATTLE_CHOOSE;
                    }
                    break;
                case BATTLE_COLLECT:
                    if (racer->balloonKind != 0) {
                        racer->aiState = BATTLE_WANDER;
                        racer->aiTime = 180;
                    }
                    break;
                case BATTLE_HUNT:
                    if (racer->balloonUses == 0 || racer->aiTime == 0) {
                        racer->aiState = BATTLE_CHOOSE;
                        gBattleHunters[racer->eggsInNest] = 0;
                    }
                    break;
                case BATTLE_FLEE:
                    if (gBattleHunters[racer->racerIndex] == 0 || racer->aiTime == 0) {
                        racer->aiState = BATTLE_CHOOSE;
                    }
                    break;
                case BATTLE_HOME:
                    if (racer->bananas == 0) {
                        racer->aiState = BATTLE_CHOOSE;
                    }
                    break;
            }
            if (racer->aiLastNode != NODE_NONE) {
                floor = racer->arenaFloor;
                nextEntry = (NodeEntry *) nodeGet(racer->aiLastNode)->entry;
                flag = FALSE;
                if (entry->floor < nextEntry->floor) {
                    if (nextEntry->floor < floor || floor < entry->floor) {
                        flag = TRUE;
                    }
                } else if (entry->floor < floor || floor < nextEntry->floor) {
                    flag = TRUE;
                }
                if (flag) {
                    if (racer->aiState == BATTLE_HUNT) {
                        gBattleHunters[racer->eggsInNest] = 0;
                    }
                    racer->aiState = BATTLE_LOST;
                }
            }
            if (gRacerStickX >= -29 && gRacerStickX < 30) {
                if (racer->forwardSpeed > -10.0) {
                    gRacerButtons = BUTTON_A;
                }
            } else {
                if (racer->forwardSpeed > -4.0) {
                    gRacerButtons = BUTTON_A | BUTTON_B;
                } else {
                    gRacerButtons = BUTTON_B;
                }
                if (racer->forwardSpeed > -1.0) {
                    gRacerButtons = BUTTON_A;
                }
            }
            other = racer->loopNode;
            if (other != NULL) {
                dx = other->trans.x - node->trans.x;
                dz = other->trans.z - node->trans.z;
                if (sqrtf(dx * dx + dz * dz) > 0.0) {
                    value = (mathAtan2f(dx, dz) - 0x8000) & 0xFFFF;
                    angle = value - (racer->heading & 0xFFFF);
                    WRAP_ANGLE(angle);
                    if (angle > 0x1500 || angle < -0x1500) {
                        if (racer->forwardSpeed > -4.0) {
                            gRacerButtons = BUTTON_A | BUTTON_B;
                        } else {
                            gRacerButtons = BUTTON_B;
                        }
                    }
                }
            }
            if (distance < 300.0 && racer->loopNode == NULL) {
                switch (racer->aiState) {
                    case BATTLE_COLLECT:
                        value = nodeFindWay(entry->id, 1, racer->aiLastNode, racer->racerIndex);
                        break;
                    case BATTLE_HUNT:
                        other = racerGet(racer->eggsInNest);
                        otherRacer = other->data.racer;
                        if (otherRacer->playerIndex == -1) {
                            other = otherRacer->carrier;
                            nextEntry = (NodeEntry *) other->entry;
                            value = nodeFindWay(entry->id, nextEntry->id | 0x100, racer->aiLastNode,
                                                  racer->racerIndex);
                        } else {
                            value = nodeNearest(other->trans.x, other->trans.y, other->trans.z, 0);
                            value = nodeFindWay(entry->id, value | 0x100, racer->aiLastNode, racer->racerIndex);
                        }
                        break;
                    case BATTLE_FLEE:
                        value = nodeFindWay(entry->id, 1, racer->aiLastNode, racer->racerIndex);
                        break;
                    case BATTLE_HOME:
                        value = nodeFindWay(entry->id, racer->racerIndex + 4, racer->aiLastNode,
                                              racer->racerIndex);
                        break;
                    default:
                        value = nodeNext(entry->id, racer->aiLastNode, racer->racerIndex);
                        break;
                }
                if (value != NODE_NONE) {
                    racer->loopNode = nodeGet(value);
                } else if (racer->aiLastNode != NODE_NONE) {
                    racer->loopNode = nodeGet(racer->aiLastNode);
                } else {
                    racer->loopNode = NULL;
                }
            }
            if (distance < 50.0 || (distance > 320.0 && racer->loopNode != NULL)) {
                racer->aiLastNode = entry->id;
                racer->carrier = racer->loopNode;
                if (racer->carrier == NULL) {
                    racer->aiState = BATTLE_START;
                }
                racer->loopNode = NULL;
            }
            break;
        case BATTLE_LOST:
            value = nodeNearest(obj->trans.x, obj->trans.y, obj->trans.z, 2);
            if (value != NODE_NONE) {
                racer->carrier = nodeGet(value);
                racer->aiState = BATTLE_CHOOSE;
                racer->aiLastNode = NODE_NONE;
            }
            racer->aiWant = 1;
            break;
    }
    for (i = 0; i < ARENA_RACERS; i++) {
        if (i != racer->racerIndex) {
            other = racerGet(i);
            otherRacer = other->data.racer;
            if (otherRacer->playerIndex != -1) {
                gBattleFloors[i] = otherRacer->arenaFloor;
            }
            if (gBattleFloors[racer->racerIndex] == gBattleFloors[i]) {
                dx = obj->trans.x - other->trans.x;
                dz = obj->trans.z - other->trans.z;
                if (sqrtf(dx * dx + dz * dz) < 800.0) {
                    value = mathAtan2f(dx, dz);
                    value -= obj->trans.yaw & 0xFFFF;
                    if (value > 0x8000) {
                        value = -0xFFFF;
                    }
                    if (value < -0x8000) {
                        value = 0xFFFF;
                    }
                    if (racer->balloonLevel == 1) {
                        floor = 0x1000;
                    } else {
                        floor = 0x800;
                    }
                    if (-floor < value && value < floor) {
                        gRacerButtonsReleased |= BUTTON_Z;
                    }
                }
            }
        }
    }
}

/* @implements 0x80045128 us racerAiCountEggs
   WHAT IT DOES: notes for each of the four racers of the egg challenge how far it is
   HOW: the eggs it has hatched, 0x40 when one lies in its nest, 0x80 when it carries one
   WAITS: no
   entry: the four racers; exit: gEggProgress */
void racerAiCountEggs(Object **racers) {
    Racer *racer;
    s32 i;

    for (i = 0; i < ARENA_RACERS; i++) {
        racer = racers[i]->data.racer;
        gEggProgress[i] = racer->lap;
        if (racer->eggsInNest != 0) {
            gEggProgress[i] |= 0x40;
        }
        if (racer->heldObject != NULL) {
            gEggProgress[i] |= 0x80;
        }
    }
}

/* What a racer does in the egg challenge, aiState */
#define EGGS_CHOOSE 0
#define EGGS_TAKE 1
#define EGGS_CARRY 2
#define EGGS_NEST 3
#define EGGS_OWN_NEST 4
#define EGGS_BALLOON 5
#define EGGS_ATTACK 6
#define EGGS_ROB 7
#define EGGS_STEAL 8

/* @implements 0x800452A0 us racerAiEggs
   WHAT IT DOES: flies a computer's racer in the egg challenge
   HOW: chooses what to do, finds the nearest object for it and steers straight to that; when it
        has turned hard for 110 frames it flies straight and up for 40
   WAITS: no
   entry: the racer; exit: the buttons and the stick */
void racerAiEggs(Object *obj, Racer *racer, s32 updateRate) {
    f32 dx;
    f32 dy;
    f32 dz;
    f32 distance;
    f32 nearest;
    s32 angle;
    s32 value;
    s32 i;
    s32 first;
    s32 count;
    s8 leader;
    s8 kind;                    /* the best score, later which of an object's kinds is wanted */
    s8 victim;
    s8 score;                   /* of one racer, later whether an object will do */
    s8 unusedA;                 /* the frame has room for this */
    Object *other;
    Object *target;
    Object **objects;
    s32 behavior;
    s8 *chances;
    EggData *egg;
    EggPlaceEntry *place;

    gRacerButtonsPressed = 0;
    gRacerButtonsReleased = 0;
    gRacerButtons = BUTTON_A;
    gRacerStickX = 0;
    gRacerStickY = 0;
    racersGet(&value);
    if (value != ARENA_RACERS) {
        return;
    }
    chances = levelGetHeader()->chances;
    if (racer->wheelsDown != 0) {
        racer->aiTime += updateRate;
        if (racer->aiTime > 60) {
            racer->aiTime = 0;
            racer->aiState = EGGS_CHOOSE;
            racer->aiLastNode = EGGS_NEST;
        }
    } else {
        racer->aiTime = 0;
    }
    while (!racer->aiState) {
        victim = -1;
        leader = 0;
        kind = 0;
        for (i = ARENA_RACERS - 1; i >= 0; i--) {
            score = (gEggProgress[i] & 0xF) * 3;
            if (gEggProgress[i] & 0x40) {
                score += 2;
            } else if (gEggProgress[i] & 0x80) {
                score += 1;
            }
            if (kind < score) {
                kind = score;
                leader = i;
            }
        }
        if (racer->aiLastNode & 0x40) {
            victim = racer->aiLastNode & 0xF;
            racer->aiState = EGGS_STEAL;
            racer->aiLastNode = 0;
        }
        if (racer->aiLastNode & 0x80) {
            if (racerAiChance(chances[6])) {
                kind = 2;
            } else {
                kind = 1;
                if (racerAiChance(chances[2]) && cameraGetLayout() == 0) {
                    leader = 0;
                }
            }
            if (kind == 2) {
                for (i = 0; i < ARENA_RACERS; i++) {
                    if (racer->racerIndex == i) {
                        continue;
                    }
                    if (gEggProgress[i] & 0x40) {
                        victim = i;
                    }
                }
                if (victim == -1) {
                    kind = 1;
                } else {
                    racer->aiState = EGGS_ROB;
                }
            }
            if (kind == 1) {
                if (racer->balloonUses != 0) {
                    racer->aiState = EGGS_ATTACK;
                    if (leader != racer->racerIndex) {
                        victim = leader;
                    } else {
                        victim = (racer->racerIndex + 1) & 3;
                    }
                } else {
                    racer->aiState = EGGS_BALLOON;
                }
            }
            racer->aiLastNode = 0;
        }
        if (racer->heldObject != NULL) {
            racer->aiState = EGGS_CARRY;
        }
        if (racer->aiLastNode != 0) {
            racer->aiState = racer->aiLastNode;
        }
        racer->aiLastNode = 0;
        if (racer->aiState == EGGS_CHOOSE) {
            switch (obj->interaction->weight) {
                /* whatever the weight, the same; kind was set here too, but is cleared below before it is read:
                   that it was set shows in the ROM's registers, to what does not */
                case 1:
                    racer->aiState = EGGS_TAKE;
                    kind = 1;
                    break;
                case 2:
                    racer->aiState = EGGS_TAKE;
                    kind = 2;
                    break;
                case 3:
                    racer->aiState = EGGS_TAKE;
                    kind = 3;
                    break;
            }
        }
        if (racer->finished != 0) {
            racer->aiState = EGGS_NEST;
        }
        behavior = 0;
        kind = 0;
        switch (racer->aiState) {
            case EGGS_TAKE:
                behavior = OBJ_EGG;
                break;
            case EGGS_CARRY:
                behavior = OBJ_EGG_PLACE;
                break;
            case EGGS_NEST:
            case EGGS_ROB:
                behavior = OBJ_EGG_PLACE;
                kind = 2;
                break;
            case EGGS_OWN_NEST:
                victim = racer->racerIndex;
                behavior = OBJ_EGG_PLACE;
                kind = 2;
                break;
            case EGGS_BALLOON:
                behavior = OBJ_WEAPON_BALLOON;
                break;
            case EGGS_ATTACK:
                behavior = OBJ_RACER;
                break;
            case EGGS_STEAL:
                behavior = OBJ_EGG;
                kind = 1;
                break;
        }
        if (behavior != 0 && behavior != OBJ_RACER) {
            nearest = 1000000.0f;
            objects = objectList(&first, &count);
            target = NULL;
            for (first = 0; first < count; first++) {
                other = objects[first];
                score = FALSE;
                if (!(other->trans.flags & 0x8000) && behavior == other->behaviorId) {
                    switch (behavior) {
                        default:
                            score = TRUE;
                            break;
                        case OBJ_EGG_PLACE:
                            place = (EggPlaceEntry *) other->entry;
                            if (kind == place->kind && (victim == -1 || victim == place->owner)) {
                                score = TRUE;
                            }
                            break;
                        case OBJ_EGG:
                            egg = (EggData *) other->data.any;
                            if (kind == 0) {
                                if (egg->state == 0) {
                                    score = TRUE;
                                }
                            } else if (egg->state == 3 && victim == egg->nest) {
                                score = TRUE;
                            }
                    }
                }
                if (score) {
                    dx = other->trans.x - obj->trans.x;
                    dy = other->trans.y - obj->trans.y;
                    dz = other->trans.z - obj->trans.z;
                    distance = sqrtf(dx * dx + dy * dy + dz * dz);
                    if (distance < nearest) {
                        nearest = distance;
                        target = other;
                    }
                }
            }
        }
        if (behavior == OBJ_RACER && victim != -1) {
            target = racerGet(victim);
        }
        racer->carrier = target;
        if (target == NULL) {
            racer->aiLastNode = 0x80;
            racer->aiState = EGGS_CHOOSE;
        }
    }
    other = racer->carrier;
    distance = 0.0f;
    if (other != NULL) {
        if (other->behaviorId == OBJ_EGG) {
            egg = (EggData *) other->data.any;
            if (racer->aiState == EGGS_TAKE && egg->state != 0) {
                racer->carrier = NULL;
            }
            if (racer->aiState == EGGS_STEAL && egg->state != 3) {
                racer->carrier = NULL;
            }
        }
        dx = other->trans.x - obj->trans.x;
        dy = other->trans.y - obj->trans.y;
        dz = other->trans.z - obj->trans.z;
        distance = sqrtf(dx * dx + dy * dy + dz * dz);
        if (distance > 0.0) {
            value = (mathAtan2f(dx, dz) - 0x8000) & 0xFFFF;
            angle = value - (racer->heading & 0xFFFF);
            WRAP_ANGLE(angle);
            gRacerStickX = -angle >> 5;
            angle = mathAtan2f(dy, sqrtf(dx * dx + dz * dz)) & 0xFFFF;
            WRAP_ANGLE(angle);
            gRacerStickY = -angle >> 7;
        }
        if (racer->aiSkill < 0) {
            gRacerStickX = 0;
            gRacerStickY = -35;
            racer->aiSkill++;
        } else if (gRacerStickX > 60 || gRacerStickX < -60) {
            racer->aiSkill++;
            if (racer->aiSkill > 110) {
                racer->aiSkill = -40;
            }
        } else {
            racer->aiSkill = 0;
        }
    } else {
        racer->aiState = EGGS_CHOOSE;
    }
    switch (racer->aiState) {
        case EGGS_TAKE:
        case EGGS_STEAL:
            if (racer->heldObject != NULL) {
                racer->aiState = EGGS_CHOOSE;
                racer->aiLastNode = EGGS_OWN_NEST;
            }
            break;
        case EGGS_CARRY:
            if (distance < 100.0) {
                racer->aiState = EGGS_CHOOSE;
                gRacerButtonsPressed |= BUTTON_Z;
            }
            break;
        case EGGS_NEST:
        case EGGS_OWN_NEST:
            if (distance < 200.0) {
                racer->aiState = EGGS_CHOOSE;
            }
            break;
        case EGGS_BALLOON:
            if (racer->balloonUses != 0) {
                racer->aiState = EGGS_CHOOSE;
            }
            break;
        case EGGS_ATTACK:
            if (racer->balloonUses == 0) {
                racer->aiState = EGGS_CHOOSE;
            }
            if (distance < 500.0) {
                gRacerButtonsReleased |= BUTTON_Z;
                racer->aiState = EGGS_CHOOSE;
            }
            break;
        case EGGS_ROB:
            if (distance < 200.0 && other != NULL) {
                racer->aiState = EGGS_CHOOSE;
                place = (EggPlaceEntry *) other->entry;
                racer->aiLastNode = (place->owner & 3) | 0x40;
            }
            break;
    }
}

/* @implements 0x80045C48 us racerAiRace
   WHAT IT DOES: steers a computer's racer along the course
   HOW: a curve through four checkpoints, each moved across to the racer's lane; the stick follows
        how much the curve bends, corrected by where the racer is off it
   WAITS: no
   entry: the racer; exit: the stick; then the plan sets the rest */
void racerAiRace(Object *obj, Racer *racer, s32 updateRate) {
    s32 i;
    s32 count;
    s32 index;
    s32 angle;
    s32 yaw;
    s32 pitch;
    AiCheckpoint *checkpoint;
    s32 shift;
    s32 sharp;
    s32 vehicle;
    f32 pointsX[4];
    f32 pointsY[4];
    f32 pointsZ[4];
    f32 x;
    f32 y;
    f32 z;
    f32 lanesX[4];
    f32 lanesY[4];
    f32 at;                     /* the place between two checkpoints; the factor for a length */
    f32 dx;
    f32 dy;
    f32 dz;
    f32 length;
    s32 pitchAngle;

    gRacerButtons = 0;
    gRacerButtonsPressed = 0;
    gRacerButtonsReleased = 0;
    gRacerStickX = 0;
    sharp = FALSE;
    gRacerStickY = 0;
    count = checkpointCount();
    if (count == 0) {
        gRacerStickX = 25;
        return;
    }
    at = 1.0 - racer->wayLeft;
    index = racer->nextCheckpoint - 2;
    if (at < 0.0) {
        at = 0.0f;
    }
    if (at > 1.0) {
        at = 1.0f;
    }
    if (index < 0) {
        index += count;
    }
    if (index >= count) {
        index -= count;
    }
    for (i = 0; i < 4; i++) {
        checkpoint = checkpointGet(index, racer->onBranch);
        pointsX[i] = checkpoint->x;
        pointsY[i] = checkpoint->y;
        pointsZ[i] = checkpoint->z;
        if (racer->aiWant == WANT_NOTHING) {
            lanesX[i] = checkpoint->laneX[racer->pathIndex];
            lanesY[i] = checkpoint->laneY[racer->pathIndex];
            pointsX[i] += checkpoint->scale * checkpoint->sideX * checkpoint->laneX[racer->pathIndex];
            pointsY[i] += checkpoint->scale * checkpoint->laneY[racer->pathIndex];
            pointsZ[i] += checkpoint->scale * -checkpoint->sideZ * checkpoint->laneX[racer->pathIndex];
        }
        index++;
        if (index == count) {
            index = 0;
        }
    }
    if (racer->aiWant == WANT_NOTHING) {
        racer->pathSide = lanesX[1] + (lanesX[2] - lanesX[1]) * at;
        racer->pathHeight = lanesY[1] + (lanesY[2] - lanesY[1]) * at;
    }
    dx = curveSlope(pointsX, 0, at);
    dy = curveSlope(pointsY, 0, at);
    dz = curveSlope(pointsZ, 0, at);
    at = sqrtf(dx * dx + dy * dy + dz * dz);
    if (at != 0.0f) {
        at = 100.0f / at;
        dx *= at;
        dy *= at;
        dz *= at;
    }
    yaw = (mathAtan2f(dx, dz) - 0x8000) & 0xFFFF;
    pitch = mathAtan2f(dy, 100.0f) & 0xFFFF;
    racer->pathYawBefore = racer->pathYaw;
    racer->pathPitchBefore = racer->pathPitch;
    racer->pathYaw = yaw;
    racer->pathPitch = pitch;
    angle = yaw - (racer->pathYawBefore & 0xFFFF);
    WRAP_ANGLE(angle);
    pitchAngle = pitch - (racer->pathPitchBefore & 0xFFFF);
    WRAP_ANGLE(pitchAngle);
    gRacerStickX = -(angle >> 3);
    gRacerStickY = -(pitchAngle >> 3);
    angle = yaw - (racer->heading & 0xFFFF);
    WRAP_ANGLE(angle);
    if (angle > 0x3000 || angle < -0x3000) {
        sharp = TRUE;
    }
    at = 1.0 - racer->wayLeft;
    index = racer->nextCheckpoint - 2;
    if (at < 0.0) {
        at = 0.0f;
    }
    if (at > 1.0) {
        at = 1.0f;
    }
    if (sharp) {
        at = 1.0f;
    }
    if (racer->aiWant != WANT_NOTHING) {
        if (index < 0) {
            index += count;
        }
        if (index >= count) {
            index -= count;
        }
        for (i = 0; i < 4; i++) {
            checkpoint = checkpointGet(index, racer->onBranch);
            pointsX[i] = checkpoint->x + checkpoint->scale * checkpoint->sideX * racer->pathSide;
            pointsY[i] = checkpoint->y + checkpoint->scale * racer->pathHeight;
            pointsZ[i] = checkpoint->z + checkpoint->scale * -checkpoint->sideZ * racer->pathSide;
            index++;
            if (index == count) {
                index = 0;
            }
            if (index >= count);    /* a test that left no code */
        }
    }
    x = curveAtWithSlope(pointsX, 0, at, &dx);
    y = curveAtWithSlope(pointsY, 0, at, &dy);
    z = curveAtWithSlope(pointsZ, 0, at, &dz);
    at = sqrtf(dx * dx + dy * dy + dz * dz);
    if (at != 0.0f) {
        at = 500.0f / at;
        dx *= at;
        dy *= at;
        dz *= at;
    }
    dx = x + dx - obj->trans.x;
    dy = y + dy - obj->trans.y;
    dz = z + dz - obj->trans.z;
    yaw = (mathAtan2f(dx, dz) - 0x8000) & 0xFFFF;
    pitch = mathAtan2f(dy, 500.0f) & 0xFFFF;
    angle = yaw - (racer->heading & 0xFFFF);
    WRAP_ANGLE(angle);
    pitchAngle = pitch - (obj->trans.pitch & 0xFFFF);
    WRAP_ANGLE(pitchAngle);
    angle = -angle;
    pitchAngle = -pitchAngle;
    shift = 5;
    if (racer->vehicle == 2) {
        shift = 6;
    }
    if (racer->vehicle == 1 && racer->trickState == 0) {
        racer->heading -= angle >> 1;
    }
    vehicle = racer->vehicle;
    switch (vehicle) {
        default:
            gRacerStickX += angle >> shift;
            gRacerStickY += pitchAngle >> shift;
            break;
        case 4:
            gRacerStickY = 0;
            break;
        case 1:
            gRacerStickY = 0;
            gRacerStickX += angle >> shift;
            break;
        case 5:
            gRacerStickX += angle >> (shift - 1);
            gRacerStickY = 0;
            break;
        case 7:
            shift--;
            gRacerStickX += angle >> shift;
            gRacerStickY += pitchAngle >> shift;
            break;
    }
    if (vehicle < 0 || vehicle > 7);    /* a test that left no code */
    racerAiPlan(obj, racer, updateRate);
}
