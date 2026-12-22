/* bossfinal.c: the boss of vehicle kind 13, which flies like a hovercraft with an engine's glow.
 */
#include "boss.h"

#define ANIM_FLY 0
#define ANIM_HURT 1

extern u16 gBossFinalSounds[];                /* this boss's voices, by twos */
extern s8 gBossFinalStage;
extern s8 gBossFinalStarted;

/* bossFinalUpdate
   WHAT IT DOES: moves the boss for a tick
   HOW: drives like a hovercraft; one animation but for hits; its glow burns once the race is set up
   entry: ticks twice, the boss, the buttons and the start timer; exit: the boss
   bug: a hit's new speed comes from the fourth powers of the old one */
void bossFinalUpdate(s32 updateRate, f32 updateRateF, Object *obj, Racer *racer, s32 *held, s32 *pressed,
                     s32 *startTimer) {
    s16 animation;
    s16 frame;
    s16 head;
    f32 span;                   /* the speed squared in x; later the animation's length */
    f32 dz;
    s32 timer;
    ModelInstance *instance;
    ObjectModel *model;
    Object *player;
    Object *glow;
    BoostEffect *effect;

    bossSetSounds(gBossFinalSounds);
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
        gBossFinalStage = 0;
    }
    racer->airZipperHit = 0;
    if (racer->playerIndex == -1 && *startTimer != TIMER_OFF) {
        *startTimer -= 30;
        if (*startTimer < 0) {
            if (gBossFinalStarted == 0) {
                bossPlaySound(0);
            }
            gBossFinalStarted = 1;
            *startTimer = 0;
            *held |= BUTTON_A;
        } else {
            gBossFinalStarted = 0;
        }
    }
    racer->vehicle = 10;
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
    racer->animationPlace += updateRateF * 2.0;
    instance = obj->models[0];
    model = instance->model;
    span = model->animations[obj->animationId].frames * 16 - 17;
    while (racer->animationPlace >= span) {
        racer->animationPlace -= span;
        instance->animationId = -1;
    }
    while (racer->animationPlace <= 0.0f) {
        racer->animationPlace += span;
        instance->animationId = -1;
    }
    if (obj->animationId == ANIM_HURT && instance->animationId == -1) {
        obj->animationId = ANIM_FLY;
        racer->animationPlace = 0.0f;
    }
    obj->animFrame = racer->animationPlace;
    obj->particleFlags = 0;
    emittersUpdateRacer(obj, updateRate);
    bossFadeInFront(obj, racer, 40);
    if (*startTimer != TIMER_OFF) {
        glow = boostObject(-1);
        if (glow != NULL) {
            effect = glow->data.any;
            glow->prop0.obj = NULL;     /* whose it is */
            if (effect != NULL) {
                effect->phase += updateRate;
                effect->state = 2;
                effect->size = 1.0f;
                boostShow(obj, -1, 2, 1, 1);
            }
        }
    }
    player = racerGet(0);
    racer = player->data.racer;
    if (obj == player->interaction->obj && (player->interaction->flags & 8) && obj->animationId == ANIM_HURT) {
        racer->hitKind = 4;
    }
    if (racer->finished != 0 && gBossFinalStage == 0) {
        gBossFinalStage = 1;
        bossRaceEnd(racer, &gBossFinalStage);
    }
}
