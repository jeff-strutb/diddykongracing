/* bossdrop.c: the boss of vehicle kind 11, which drives like a car and drops obstacles all the way.
 */
#include "boss.h"
#include "racertick.h"

#define ANIM_RUN 1
#define ANIM_HURT 2

extern u16 gBossDropSounds[];                /* this boss's voices, by twos */
extern s8 gBossDropStage;
extern s8 gBossDropStarted;

/* bossDropUpdate
   WHAT IT DOES: moves the boss for a tick
   HOW: drives like a car, always in its running animation; what it drops depends on the kind of race;
   near the player it turns its head to him
   entry: ticks twice, the boss, the buttons and the start timer; exit: the boss
   bug: a hit's animation is replaced at once, so its end is never seen; a hit's new speed comes from
   the fourth powers of the old one */
void bossDropUpdate(s32 updateRate, f32 updateRateF, Object *obj, Racer *racer, s32 *held, s32 *pressed,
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
    s32 objectId;

    bossSetSounds(gBossDropSounds);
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
    if (turn == TIMER_OFF) {
        gBossDropStage = 0;
    }
    if (racer->playerIndex == -1 && *startTimer != TIMER_OFF) {
        *startTimer -= 30;
        if (*startTimer < 0) {
            if (gBossDropStarted == 0) {
                bossPlaySound(0);
                racer->boostTime = racerTicks(5);
            }
            gBossDropStarted = 1;
            *startTimer = 0;
            *held |= BUTTON_A;
        } else {
            gBossDropStarted = 0;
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
    obj->animationId = ANIM_RUN;
    racer->animationPlace += updateRateF * 2.0;
    while (racer->animationPlace < 0.0f) {
        racer->animationPlace += span;
        instance->animationId = -1;
    }
    while (racer->animationPlace > span) {
        racer->animationPlace -= span;
        instance->animationId = -1;
    }
    if (instance->animationId == -1 && obj->animationId == ANIM_HURT) {
        obj->animationId = ANIM_RUN;
        racer->animationPlace = 0.0f;
    }
    obj->animFrame = racer->animationPlace;
    if (racer->playerIndex == -1) {
        turn = bossRaceGet();
        if (turn != 0) {
            objectId = 272;
            if (turn == 6) {
                objectId = 298;
            }
            bossDropObstacles(obj, racer, 0.0f, objectId, 581);
        }
    }
    obj->particleFlags = 0;
    emittersUpdate(obj, updateRate);
    bossFadeInFront(obj, racer, 40);
    switch (obj->animationId) {
    case 1:
        limit = 9472;
        break;
    case 2:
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
    if (obj == player->interaction->obj && (player->interaction->flags & 8) && obj->animationId == ANIM_RUN) {
        racer->hitKind = 4;
    }
    if (racer->finished != 0 && gBossDropStage == 0) {
        gBossDropStage = 1;
        bossRaceEnd(racer, &gBossDropStage);
    }
}
