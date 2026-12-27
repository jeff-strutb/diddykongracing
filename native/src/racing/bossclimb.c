/* bossclimb.c: the boss of the race up a mountain (vehicle kind 5), and what all bosses use: their
 * voices, what comes after their race, and how they let the player see past them.
 */
#include "boss.h"
#include "gamestate.h"
#include "assets.h"
#include "racertick.h"

#define ANIM_IDLE 0
#define ANIM_RUN 1
#define ANIM_WALK 2
#define ANIM_HURT 3

#define WORLD_HUB 0
#define WORLD_SPACE 5
#define LEVEL_WON 2

extern u16 gBossClimbSounds[];                /* this boss's voices, by twos */
extern u16 *gBossSounds;
extern f32 gBossClimbTop;               /* the highest place the player has been */
extern s8 gBossClimbStage;
extern s8 gBossClimbStarted;

/* bossClimbInit
   WHAT IT DOES: sets up the climbing boss
   HOW: a hit box of 30, its height as the player's highest place, the engine sound off
   entry: its object and racer; exit: both */
void bossClimbInit(Object *obj, Racer *racer) {
    obj->interaction->flags = 5;
    obj->interaction->type = 0;
    obj->interaction->hitboxRadius = 30;
    obj->interaction->weight = 0;
    racer->animationPlace = 0.0f;
    gBossClimbTop = obj->trans.y;
    if (racer->vehicleSound != NULL) {
        vehicleSoundFree(obj);
    }
    gBossClimbStage = 0;
}

/* bossClimbUpdate
   WHAT IT DOES: moves the climbing boss for a tick
   HOW: drives like a car; the animation follows the speed; near the player it turns its head to him;
   the race is lost when the player falls 400 below his highest place
   entry: ticks twice, the boss, the buttons and the start timer; exit: the boss
   bug: a hit's new speed comes from the fourth powers of the old one */
void bossClimbUpdate(s32 updateRate, f32 updateRateF, Object *obj, Racer *racer, s32 *held, s32 *pressed,
                     s32 *startTimer) {
    s16 animation;
    s16 frame;
    s16 head;
    f32 span;                   /* the animation's length; later the way to the player in x */
    f32 dz;
    s32 turn;                   /* the start timer while the car is driven; later the angle to the player */
    s32 isNear;
    ModelInstance *instance;
    s32 limit;
    ObjectModel *model;
    Object *player;

    bossSetSounds(gBossClimbSounds);
    *pressed &= ~BUTTON_R;
    *held &= ~BUTTON_R;
    animation = obj->animationId;
    frame = obj->animFrame;
    head = racer->headYaw;
    if (racer->finished == 1) {
        actorStartTrack(130);
        racer->finished++;
    }
    turn = *startTimer;
    if (racer->playerIndex == -1 && *startTimer != TIMER_OFF) {
        *startTimer -= 15;
        if (*startTimer < 0) {
            if (gBossClimbStarted == 0) {
                bossPlaySound(0);
                racer->boostTime = racerTicks(5);
            }
            gBossClimbStarted = 1;
            *startTimer = 0;
            *held |= BUTTON_A;
        } else {
            gBossClimbStarted = 0;
        }
    }
    carUpdate(updateRate, updateRateF, obj, racer);
    *startTimer = turn;
    racer->sideSpeed = 0.0f;
    racer->headYaw = head;
    obj->animationId = animation;
    obj->animFrame = frame;
    if (racer->hitKind != 0 && obj->animationId != ANIM_HURT) {
        racer->aiState = obj->animationId;
        obj->animationId = ANIM_HURT;
        obj->velY += 7.5;
        bossPlaySound(1);
        soundPlay(17, NULL);
        cameraShakeAll(12.0f);
        racer->forwardSpeed *= 0.3;
        racer->animationPlace = 0.0f;
    }
    racer->hitKind = 0;
    if (racer->holder != NULL) {
        span = obj->velX * obj->velX;
        dz = obj->velZ * obj->velZ;
        racer->forwardSpeed = -sqrtf(span * span + dz * dz);
    }
    instance = obj->models[0];
    model = instance->model;
    span = model->animations[obj->animationId].frames * 16 - 17;
    if (obj->animationId != ANIM_HURT) {
        if (racer->forwardSpeed < -2.0) {
            obj->animationId = ANIM_RUN;
            racer->animationPlace -= racer->forwardSpeed * updateRateF * 0.5;
        } else if (racer->forwardSpeed < -0.1 || racer->forwardSpeed > 0.1) {
            obj->animationId = ANIM_WALK;
            racer->animationPlace -= racer->forwardSpeed * updateRateF * 2;
        } else {
            obj->animationId = ANIM_IDLE;
            racer->animationPlace += updateRateF * 1.0;
        }
    } else {
        racer->animationPlace += updateRateF * 2.0;
    }
    while (racer->animationPlace < 0.0f) {
        racer->animationPlace += span;
        instance->animationId = -1;
    }
    while (racer->animationPlace > span) {
        racer->animationPlace -= span;
        instance->animationId = -1;
    }
    if (instance->animationId == -1 && obj->animationId == ANIM_HURT) {
        obj->animationId = racer->aiState;
    }
    frame = obj->animFrame;
    obj->animFrame = racer->animationPlace;
    obj->particleFlags = 0;
    if (obj->animationId == ANIM_RUN) {
        objectStepNoise(obj, 2, frame, 172, 173);
        obj->particleFlags |= 3;
    }
    emittersUpdate(obj, updateRate);
    bossFadeInFront(obj, racer, 120);
    switch (obj->animationId) {
    case ANIM_RUN:
        limit = 9472;
        break;
    case ANIM_WALK:
        limit = 256;
        break;
    default:
        limit = 5376;
        break;
    }
    player = racerGet(0);
    span = player->trans.x - obj->trans.x;
    dz = player->trans.z - obj->trans.z;
    isNear = sqrtf(span * span + dz * dz) < 700.0;
    if (isNear) {
        turn = mathAtan2f(span, dz) - (obj->trans.yaw & 0xFFFF) + 0x8000;
        WRAP_ANGLE(turn)
        if (turn > limit) {
            turn = limit;
        }
        if (turn < -limit) {
            turn = -limit;
        }
        racer->headYawWanted = turn;
    }
    if (obj->animationId == ANIM_RUN && (racer->frameCount & 0x1F) < 10
        && (isNear || gTickWhole)) {        /* not set anew it is halved again and again */
        racer->headYawWanted >>= 1;
    }
    racer = player->data.racer;
    if (gBossClimbTop < player->trans.y) {
        gBossClimbTop = player->trans.y;
    }
    if (player->trans.y + 400.0 < gBossClimbTop) {
        if (transitionActive() == 0 && menuIsTwoPlayerAdventure() != 0) {
            racersSwap();
        }
        exitStart(1);
    }
    if (obj == player->interaction->obj && (player->interaction->flags & 8) && obj->animationId == ANIM_RUN) {
        racer->hitKind = 4;
    }
    if (racer->finished != 0 && gBossClimbStage == 0) {
        gBossClimbStage = 1;
        bossRaceEnd(racer, &gBossClimbStage);
    }
}

/* bossSetSounds
   WHAT IT DOES: says which boss's voices are used
   HOW: keeps the list
   entry: the list; exit: gBossSounds */
void bossSetSounds(u16 *sounds) {
    gBossSounds = sounds;
}

/* bossPlaySoundAt
   WHAT IT DOES: lets the boss say something from where it is
   HOW: one of the two sounds of a kind, for kind 0 always the first
   entry: the place, the kind; exit: nothing */
void bossPlaySoundAt(f32 x, f32 y, f32 z, s32 kind) {
    s8 choice;

    choice = randomRange(0, 1);
    if (kind == 0) {
        choice = 0;
    }
    kind += choice;
    soundPointPlay(gBossSounds[kind], x, y, z, 4, NULL);
}

/* bossPlaySound
   WHAT IT DOES: lets the boss say something that is heard everywhere
   HOW: one of the two sounds of a kind, for kind 0 always the first
   entry: the kind; exit: nothing */
void bossPlaySound(s32 kind) {
    s8 choice;

    choice = randomRange(0, 1);
    if (kind == 0) {
        choice = 0;
    }
    kind += choice;
    soundPlay(gBossSounds[kind], NULL);
}

/* bossRaceEnd
   WHAT IT DOES: decides what is shown after a boss race, keeps the victory and saves
   HOW: puts the levels and cutscenes on the list of what comes next; the first victory in a world
   gives its first mark, the next its second and a piece of the amulet
   entry: the player's racer, the stage; exit: the stage one further, the game's state */
void bossRaceEnd(Racer *racer, s8 *stage) {
    GameState *state;
    s8 now;
    s32 marks;
    s32 bit;                    /* the world's; later how many pieces of the amulet there are */
    s32 place;
    s32 level;
    s32 levelA;
    s32 levelB;
    s32 levelC;
    const s8 *table;

    now = *stage;
    state = gameStateGet();
    bit = 1 << state->world;
    table = assetGet(ASSET_HUB_CUTSCENES);
    levelA = table[5];
    levelB = table[6];
    levelC = table[7];
    table = assetGet(ASSET_BOSS_LEVELS);
    level = 0;
    while (state->level != table[level]) {
        level += 2;
    }
    level = table[level + 1];
    place = racer->finishPlace;
    if (now == 1) {
        if (place == 1) {
            musicPlay(61);
        } else {
            musicPlay(62);
        }
        if (state->world == WORLD_HUB || state->world == WORLD_SPACE) {
            if (place == 1) {
                state->bosses |= bit;
                state->courseFlags[state->level] |= LEVEL_WON;
            }
            if (state->world == WORLD_HUB) {
                if (place == 1) {
                    levelPush(-2, 0, 0, 0);
                    levelPush(levelA, 0, -1, 0);
                    levelPush(level, 0, -1, 1);
                } else {
                    levelPush(-10, 0, 0, 0);
                    levelPush(level, 0, -1, 2);
                }
            } else {
                if (place == 1) {
                    rosterAdventureWon();
                    levelPush(-2, 0, 0, 0);
                    levelPush(levelC, 0, -1, 0);
                    levelPush(levelB, 0, -1, 0);
                    levelPush(level, 0, -1, 1);
                } else {
                    levelPush(-10, 0, 0, 0);
                    levelPush(level, 0, -1, 2);
                }
            }
            if (place == 1) {
                exitStart(4);
            } else {
                exitStart(3);
            }
            now++;
            *stage = now;
            return;
        }
        if (state->courseFlags[state->level] & LEVEL_WON) {
            if (place == 1) {
                exitStart(4);
                raceStartTurnedRound();
            } else {
                exitStart(3);
                if (menuIsTwoPlayerAdventure() != 0) {
                    racersSwap();
                }
            }
            now++;
            *stage = now;
            return;
        }
        if (place == 1) {
            state->courseFlags[state->level] |= LEVEL_WON;
            if (!(state->bosses & bit)) {
                state->bosses |= bit;
                levelPush(-1, 0, 0, 0);
                levelPush(level, 4, -1, 4);
            } else {
                bit <<= 6;
                if (!(state->bosses & bit)) {
                    state->bosses |= bit;
                    bit = 0;
                    if (state->world > 0 && state->world < 5) {
                        bit = state->bossAmuletPieces;
                        bit++;
                        if (bit > 4) {
                            bit = 4;
                        }
                        state->bossAmuletPieces = bit;
                    }
                    if (bit != 0) {
                        levelPush(-1, 0, 0, 0);
                        levelPush(43, 0, -1, state->bossAmuletPieces - 1);
                        levelPush(level, 6, -1, 6);
                    } else {
                        levelPush(-1, 0, 0, 0);
                        levelPush(level, 4, -1, 4);
                    }
                } else {
                    levelPush(-1, 0, 0, 0);
                    levelPush(level, 4, -1, 4);
                }
            }
            exitStart(4);
            raceStartTurnedRound();
        } else {
            levelPush(-10, 0, 0, 0);
            levelPush(level, 5, -1, 5);
            exitStart(3);
        }
        now++;
        saveRequestGameWrite(menuSaveSlot());
    }
    *stage = now;
}

/* bossFadeInFront
   WHAT IT DOES: makes a boss a quarter visible when it is between the camera and the player
   HOW: by the two distances to the camera; not during a cutscene
   entry: the boss, how much nearer it must be; exit: its opacity */
void bossFadeInFront(Object *obj, Racer *racer, s32 margin) {
    Object *player;

    player = racerGet(0);
    racer->opacity = 0xFF;
    if (raceCountdown() == 0) {
        if (obj->cameraDistance + margin < player->cameraDistance) {
            racer->opacity = 0x40;
        }
    }
}
