/* bosswall.c: the boss of vehicle kind 6. It drives like a car and has an animation of its own for
 * the stretches between checkpoints of kind 1.
 */
#include "boss.h"
#include "racertick.h"

#define ANIM_RUN 0
#define ANIM_WALK 1
#define ANIM_IDLE 2
#define ANIM_LEAN 3
#define ANIM_HURT 4

extern u16 gBossWallSounds[];                /* this boss's voices, by twos */
extern s8 gBossWallStage;
extern s8 gBossWallStarted;

/* bossWallUpdate
   WHAT IT DOES: moves the boss for a tick
   HOW: drives like a car; the animation follows the speed, or its steering before a checkpoint of
   kind 1; near the player it turns its head to him
   entry: ticks twice, the boss, the buttons and the start timer; exit: the boss
   bug: a hit's new speed comes from the fourth powers of the old one */
void bossWallUpdate(s32 updateRate, f32 updateRateF, Object *obj, Racer *racer, s32 *held, s32 *pressed,
                    s32 *startTimer) {
    s16 animation;
    s16 frame;
    s16 head;
    f32 span;                   /* the animation's length; later the way to the player in x */
    f32 dz;
    s32 lean;
    s32 turn;                   /* the start timer while the car is driven; later the angle to the player */
    s32 isNear;
    ModelInstance *instance;
    Checkpoint *point;
    s32 leans;
    ObjectModel *model;
    Object *player;

    bossSetSounds(gBossWallSounds);
    *pressed &= ~BUTTON_R;
    *held &= ~BUTTON_R;
    animation = obj->animationId;
    frame = obj->animFrame;
    head = racer->headYaw;
    if (racer->finished == 1 && bossRaceGet() != 0) {
        actorStartTrack(130);
        racer->finished++;
    }
    turn = *startTimer;
    if (turn == TIMER_OFF) {
        gBossWallStage = 0;
    }
    if (racer->playerIndex == -1 && *startTimer != TIMER_OFF) {
        *startTimer -= 15;
        if (*startTimer < 0) {
            if (gBossWallStarted == 0) {
                bossPlaySound(0);
                racer->boostTime = racerTicks(3);
            }
            gBossWallStarted = 1;
            *startTimer = 0;
            *held |= BUTTON_A;
        } else {
            gBossWallStarted = 0;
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
        racer->animationPlace = 0.0f;
        bossPlaySound(1);
        soundPlay(17, NULL);
        cameraShakeAll(12.0f);
        racer->hitKind = 0;
        racer->forwardSpeed *= 0.3;
        obj->velY += 7.5;
    }
    if (racer->holder != NULL) {
        span = obj->velX * obj->velX;
        dz = obj->velZ * obj->velZ;
        racer->forwardSpeed = -sqrtf(span * span + dz * dz);
    }
    leans = FALSE;
    point = checkpointGet(racer->nextCheckpoint, racer->onBranch);
    if (point->kind[racer->pathIndex] == 1) {
        leans = TRUE;
    }
    if (obj->animationId != ANIM_HURT) {
        if (racer->forwardSpeed < -2.0) {
            if (leans) {
                if (racer->aiState != ANIM_LEAN) {
                    racer->animationPlace = 40.0f;
                }
                obj->animationId = ANIM_LEAN;
                lean = racer->steering;
                lean *= 2;
                lean = 40 - lean;
                if (lean < 0) {
                    lean = 0;
                }
                if (lean > 73) {
                    lean = 73;
                }
                racer->animationPlace += (lean - racer->animationPlace) * tickShare(0.25f, updateRate);
                racer->aiState = ANIM_LEAN;
            } else {
                racer->aiState = ANIM_RUN;
                obj->animationId = ANIM_RUN;
                racer->animationPlace -= racer->forwardSpeed * updateRateF * 0.5;
            }
        } else if (racer->forwardSpeed < -0.1 || racer->forwardSpeed > 0.1) {
            racer->aiState = ANIM_WALK;
            obj->animationId = ANIM_WALK;
            racer->animationPlace -= racer->forwardSpeed * updateRateF * 2;
        } else {
            racer->aiState = ANIM_IDLE;
            obj->animationId = ANIM_IDLE;
            racer->animationPlace += updateRateF * 1.0;
        }
    } else {
        racer->animationPlace += updateRateF * 1.0;
    }
    instance = obj->models[0];
    model = instance->model;
    span = model->animations[obj->animationId].frames * 16 - 17;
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
    bossFadeInFront(obj, racer, 40);
    player = racerGet(0);
    span = player->trans.x - obj->trans.x;
    dz = player->trans.z - obj->trans.z;
    isNear = sqrtf(span * span + dz * dz) < 700.0;
    if (isNear) {
        turn = mathAtan2f(span, dz) - (obj->trans.yaw & 0xFFFF) + 0x8000;
        WRAP_ANGLE(turn)
        if (turn > 3072) {
            turn = 3072;
        }
        if (turn < -3072) {
            turn = -3072;
        }
        racer->headYawWanted = turn;
    }
    if (obj->animationId == ANIM_WALK && (racer->frameCount & 0x1F) < 10
        && (isNear || gTickWhole)) {        /* not set anew it is halved again and again */
        racer->headYawWanted >>= 1;
    }
    if (obj->animationId == ANIM_LEAN) {
        racer->headYawWanted = 0;
    }
    racer = player->data.racer;
    if (obj == player->interaction->obj && (player->interaction->flags & 8) && obj->animationId == ANIM_WALK) {
        racer->hitKind = 4;
    }
    if (racer->finished != 0 && gBossWallStage == 0) {
        gBossWallStage = 1;
        bossRaceEnd(racer, &gBossWallStage);
    }
}
