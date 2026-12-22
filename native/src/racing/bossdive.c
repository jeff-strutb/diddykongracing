/* bossdive.c: the boss of vehicle kind 12, which drives like a hovercraft and changes to another way
 * of moving between checkpoints of kind 1.
 */
#include "boss.h"

#define ANIM_IDLE 0
#define ANIM_RISE 1
#define ANIM_WALK 2
#define ANIM_CROUCH 3
#define ANIM_DIVE 4
#define ANIM_HURT 5

extern u16 gBossDiveSounds[];                /* this boss's voices, by twos */
extern s8 gBossDiveStage;
extern s8 gBossDiveStarted;

/* bossDiveUpdate
   WHAT IT DOES: moves the boss for a tick
   HOW: drives like a hovercraft; one animation ends before the next starts, by its speed and the kind
   of its next checkpoint; in a second race it drops obstacles
   entry: ticks twice, the boss, the buttons and the start timer; exit: the boss
   bug: a hit's new speed comes from the fourth powers of the old one */
void bossDiveUpdate(s32 updateRate, f32 updateRateF, Object *obj, Racer *racer, s32 *held, s32 *pressed,
                    s32 *startTimer) {
    s16 animation;
    s16 frame;
    s16 head;
    s16 dives;
    f32 span;                   /* the speed squared in x; later the animation's length */
    f32 dz;
    f32 step;                   /* the animation's */
    f32 slowest;
    s32 timer;
    Checkpoint *point;
    ModelInstance *instance;
    ObjectModel *model;
    Object *player;

    bossSetSounds(gBossDiveSounds);
    racer->trickWanted = 0;
    animation = obj->animationId;
    frame = obj->animFrame;
    head = racer->headYaw;
    if (racer->forwardSpeed < 0.3 && racer->forwardSpeed > -0.3) {
        *pressed = 0;
    }
    if (racer->finished == 1 && bossRaceGet() != 0) {
        actorStartTrack(130);
        racer->finished++;
    }
    timer = *startTimer;
    if (timer == TIMER_OFF) {
        gBossDiveStage = 0;
    }
    racer->airZipperHit = 0;
    if (racer->playerIndex == -1 && *startTimer != TIMER_OFF) {
        *startTimer -= 30;
        if (*startTimer < 0) {
            if (gBossDiveStarted == 0) {
                bossPlaySound(0);
                racer->boostTime = 10;
            }
            gBossDiveStarted = 1;
            *startTimer = 0;
            *held |= BUTTON_A;
        } else {
            gBossDiveStarted = 0;
        }
    }
    racer->vehicle = 12;
    planeUpdate(updateRate, updateRateF, obj, racer);
    racer->vehicle = racer->vehicleBefore;
    *startTimer = timer;
    obj->particleFlags = 0;
    racer->headYaw = head;
    obj->animationId = animation;
    obj->animFrame = frame;
    if (racer->hitKind != 0 && obj->animationId != ANIM_HURT) {
        bossPlaySound(1);
        soundPlay(17, NULL);
        cameraShakeAll(12.0f);
        obj->velX *= 0.4;
        obj->velZ *= 0.4;
        obj->animationId = ANIM_HURT;
        racer->animationPlace = 0.0f;
        obj->velY += 4.0;
    }
    racer->hitKind = 0;
    if (racer->holder != NULL) {
        span = obj->velX * obj->velX;
        dz = obj->velZ * obj->velZ;
        racer->forwardSpeed = -sqrtf(span * span + dz * dz);
        if (racer->forwardSpeed > -0.5) {
            racer->forwardSpeed = 0.0f;
            obj->velX = 0.0f;
            obj->velY = 0.0f;
            obj->velZ = 0.0f;
        }
    }
    dives = FALSE;
    point = checkpointGet(racer->nextCheckpoint, racer->onBranch);
    if (point->kind[racer->pathIndex] == 1) {
        dives = TRUE;
    }
    racer->drawPitch = -obj->trans.pitch;
    instance = obj->models[0];
    model = instance->model;
    span = model->animations[obj->animationId].frames * 16 - 17;
    step = racer->forwardSpeed * updateRateF * 0.45;
    slowest = tickStep(2.0f, updateRate);
    if (step <= 0.0) {
        if (step > -slowest) {
            step = -slowest;
        }
    } else if (step < slowest) {
        step = slowest;
    }
    switch (obj->animationId) {
    case ANIM_IDLE:
        racer->animationPlace += updateRateF * 1.0;
        racer->aiState = ANIM_IDLE;
        break;
    case ANIM_RISE:
        if (racer->aiState == ANIM_WALK) {
            racer->animationPlace += step;
        } else {
            racer->animationPlace -= step;
        }
        break;
    case ANIM_WALK:
        racer->animationPlace -= step;
        racer->aiState = ANIM_WALK;
        break;
    case ANIM_CROUCH:
        if (racer->aiState == ANIM_DIVE) {
            racer->animationPlace -= updateRateF * 2.0;
        } else {
            racer->animationPlace += updateRateF * 2.0;
        }
        break;
    case ANIM_DIVE:
        racer->animationPlace += updateRateF * 2.0;
        racer->aiState = ANIM_DIVE;
        break;
    case ANIM_HURT:
        racer->animationPlace += updateRateF * 2.0;
        break;
    default:
        break;
    }
    while (racer->animationPlace >= span) {
        racer->animationPlace -= span;
        instance->animationId = -1;
    }
    while (racer->animationPlace <= 0.0f) {
        racer->animationPlace += span;
        instance->animationId = -1;
    }
    if (obj->animationId == ANIM_WALK && dives) {
        obj->animationId = ANIM_CROUCH;
        racer->animationPlace = 0.0f;
    }
    if (instance->animationId == -1 || obj->animationId == ANIM_IDLE) {
        if (obj->animationId == ANIM_HURT) {
            obj->animationId = racer->aiState;
            racer->animationPlace = 0.0f;
        } else if (obj->animationId == ANIM_RISE) {
            if (racer->aiState == ANIM_IDLE) {
                obj->animationId = ANIM_WALK;
            } else {
                obj->animationId = ANIM_IDLE;
            }
        } else if (obj->animationId == ANIM_CROUCH) {
            if (racer->aiState == ANIM_DIVE) {
                obj->animationId = ANIM_WALK;
            } else {
                obj->animationId = ANIM_DIVE;
            }
        } else if (racer->forwardSpeed > -0.1 && racer->forwardSpeed < 0.1) {
            if (obj->animationId == ANIM_WALK) {
                obj->animationId = ANIM_RISE;
                racer->animationPlace = model->animations[obj->animationId].frames * 16 - 17;
            } else {
                obj->animationId = ANIM_IDLE;
            }
        } else {
            if (obj->animationId == ANIM_IDLE) {
                obj->animationId = ANIM_RISE;
                racer->animationPlace = 0.0f;
            }
            if (obj->animationId == ANIM_DIVE && !dives) {
                obj->animationId = ANIM_CROUCH;
                racer->animationPlace = model->animations[obj->animationId].frames * 16 - 17;
            }
        }
    }
    frame = obj->animFrame;
    obj->animFrame = racer->animationPlace;
    obj->particleFlags = 0;
    if (obj->animationId == ANIM_WALK) {
        objectStepNoise(obj, 2, frame, 172, 173);
    }
    if (racer->playerIndex == -1 && bossRaceGet() != 0) {
        bossDropObstacles(obj, racer, 100.0f, 137, 165);
    }
    emittersUpdate(obj, updateRate);
    bossFadeInFront(obj, racer, 40);
    player = racerGet(0);
    racer = player->data.racer;
    if (obj == player->interaction->obj && (player->interaction->flags & 8) && obj->animationId == ANIM_RISE) {
        racer->hitKind = 4;
    }
    if (racer->finished != 0 && gBossDiveStage == 0) {
        gBossDiveStage = 1;
        bossRaceEnd(racer, &gBossDiveStage);
    }
}
