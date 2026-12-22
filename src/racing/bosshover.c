/* bosshover.c: the boss of vehicle kinds 7 and 8, which drives like a hovercraft, and the obstacles
 * bosses drop at marked places.
 */
#include "boss.h"

#define ANIM_IDLE 0
#define ANIM_RISE 1
#define ANIM_WALK 2
#define ANIM_CROUCH 3
#define ANIM_SWIM 4
#define ANIM_HURT 5

#define VEHICLE_BOSS_HOVER 7
#define BEHAVIOUR_DROP_POINT 107

/* A place where a boss drops something, as the map file has it */
typedef struct DropPointEntry {
    ObjectEntry common;         /* 0x00 */
    s8 lap;                     /* 0x08  from 1, 0: every lap */
    s8 radius;                  /* 0x09  in fours */
    s8 seconds;                 /* 0x0A  how long the dropped thing stays */
} DropPointEntry;

extern u16 gBossHoverSounds[];                /* this boss's voices, by twos */
extern s8 gBossHoverStage;
extern s8 gBossHoverStarted;

Object **objectList(s32 *first, s32 *count);
Object *objectSpawn(ObjectEntry *entry, s32 flags);
s32 randomRange(s32 low, s32 high);

/* @implements 0x8005D820 us bossHoverUpdate
   WHAT IT DOES: moves the boss for a frame
   HOW: drives like a hovercraft; one animation ends before the next starts, by its speed and whether
   it is on the ground; steps are heard; in a second race it drops obstacles
   WAITS: no
   entry: frames twice, the boss, the buttons held, the stick and the start timer; exit: the boss
   bug: a hit's new speed comes from the fourth powers of the old one */
void bossHoverUpdate(s32 updateRate, f32 updateRateF, Object *obj, Racer *racer, s32 *held, s32 *stick,
                     s32 *startTimer) {
    s16 animation;
    s16 frame;
    s16 head;
    f32 span;                   /* the animation's length; later the way to the player in x */
    f32 dz;
    s32 step;                   /* which of the animation's steps is heard */
    f32 speed;
    s32 turn;                   /* the start timer while the car is driven; later the angle to the player */
    ModelInstance *instance;
    s32 limit;                  /* unused */
    ObjectModel *model;
    Object *player;

    bossSetSounds(gBossHoverSounds);
    animation = obj->animationId;
    frame = obj->animFrame;
    head = racer->headYaw;
    if (racer->forwardSpeed < 0.3 && racer->forwardSpeed > -0.3) {
        *stick = 0;
    }
    if (racer->finished == 1 && bossRaceGet() != 0) {
        actorStartTrack(130);
        racer->finished++;
    }
    turn = *startTimer;
    if (turn == TIMER_OFF) {
        gBossHoverStage = 0;
    }
    if (racer->playerIndex == -1 && *startTimer != TIMER_OFF) {
        *startTimer -= 60;
        if (*startTimer < 0) {
            if (gBossHoverStarted == 0) {
                bossPlaySound(0);
                racer->boostTime = 10;
            }
            gBossHoverStarted = 1;
            *startTimer = 0;
            *held |= BUTTON_A;
        } else {
            gBossHoverStarted = 0;
        }
    }
    racer->vehicle = VEHICLE_BOSS_HOVER;
    planeUpdate(updateRate, updateRateF, obj, racer);
    racer->vehicle = racer->vehicleBefore;
    *startTimer = turn;
    obj->particleFlags = 0;
    racer->headYaw = head;
    obj->animationId = animation;
    obj->animFrame = frame;
    if (racer->hitKind != 0 && obj->animationId != ANIM_HURT) {
        bossPlaySound(1);
        soundPlay(17, NULL);
        cameraShakeAll(12.0f);
        obj->velX *= 0.27;
        obj->velZ *= 0.27;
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
    instance = obj->models[0];
    model = instance->model;
    span = ((ModelAnimation *) model->animations)[obj->animationId].frames * 16 - 17;
    speed = racer->forwardSpeed * updateRateF * 0.45;
    if (speed <= 0.0) {
        if (speed > -2.0) {
            speed = -2.0f;
        }
    } else if (speed < 2.0) {
        speed = 2.0f;
    }
    switch (obj->animationId) {
    case ANIM_IDLE:
        racer->animationPlace += updateRateF * 1.0;
        racer->aiState = ANIM_IDLE;
        break;
    case ANIM_RISE:
        if (racer->aiState == ANIM_WALK) {
            racer->animationPlace += speed;
        } else {
            racer->animationPlace -= speed;
        }
        break;
    case ANIM_WALK:
        racer->animationPlace -= speed;
        racer->aiState = ANIM_WALK;
        break;
    case ANIM_CROUCH:
        if (racer->aiState == ANIM_SWIM) {
            racer->animationPlace -= updateRateF * 2.0;
        } else {
            racer->animationPlace += updateRateF * 2.0;
        }
        break;
    case ANIM_SWIM:
        racer->animationPlace += updateRateF * 2.0;
        racer->aiState = ANIM_SWIM;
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
    if (obj->animationId == ANIM_WALK && racer->wheelsDown == 0 && racer->forwardSpeed < -6.5) {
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
            if (racer->aiState == ANIM_SWIM) {
                obj->animationId = ANIM_WALK;
            } else {
                obj->animationId = ANIM_SWIM;
            }
        } else if (racer->forwardSpeed > -0.1 && racer->forwardSpeed < 0.1) {
            if (obj->animationId == ANIM_WALK) {
                obj->animationId = ANIM_RISE;
                racer->animationPlace = ((ModelAnimation *) model->animations)[obj->animationId].frames * 16 - 17;
            } else {
                obj->animationId = ANIM_IDLE;
            }
        } else {
            if (obj->animationId == ANIM_IDLE) {
                obj->animationId = ANIM_RISE;
                racer->animationPlace = 0.0f;
            }
            if (obj->animationId == ANIM_SWIM && racer->wheelsDown != 0 && racer->forwardSpeed > -6.0) {
                obj->animationId = ANIM_CROUCH;
                racer->animationPlace = ((ModelAnimation *) model->animations)[obj->animationId].frames * 16 - 17;
            }
        }
    }
    frame = obj->animFrame;
    obj->animFrame = racer->animationPlace;
    obj->particleFlags = 0;
    if (obj->animationId != ANIM_RISE && obj->animationId != ANIM_WALK) {
        frame >>= 4;
        step = 1;
        if (obj->animationId == ANIM_IDLE) {
            step = 3;
        }
        if (frame == step && obj->animFrame >> 4 == step + 1) {
            soundPointPlay(547, obj->trans.x, obj->trans.y, obj->trans.z, 4, NULL);
        }
    }
    if (racer->vehicleBefore == VEHICLE_BOSS_HOVER && racer->playerIndex == -1 && bossRaceGet() != 0) {
        bossDropObstacles(obj, racer, 100.0f, 137, 165);
    }
    emittersUpdate(obj, updateRate);
    bossFadeInFront(obj, racer, 40);
    player = racerGet(0);
    span = player->trans.x - obj->trans.x;
    dz = player->trans.z - obj->trans.z;
    if (sqrtf(span * span + dz * dz) < 700.0) {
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
    if (obj->animationId >= ANIM_WALK && (racer->frameCount & 0x1F) < 10) {
        racer->headYawWanted >>= 1;
    }
    racer = player->data.racer;
    if (obj == player->interaction->obj && (player->interaction->flags & 8) && obj->animationId == ANIM_RISE) {
        racer->hitKind = 4;
    }
    if (racer->finished != 0 && gBossHoverStage == 0) {
        gBossHoverStage = 1;
        bossRaceEnd(racer, &gBossHoverStage);
    }
}

/* @implements 0x8005E204 us bossDropObstacles
   WHAT IT DOES: drops an obstacle when a boss comes to a place marked for this lap
   HOW: once for each time it comes within the place's radius
   WAITS: no
   entry: the boss, how far behind it, the object and its sound; exit: the obstacle */
void bossDropObstacles(Object *obj, Racer *racer, f32 behind, s32 objectId, s32 soundId) {
    s32 i;
    s32 first;
    s32 count;
    Object **objects;
    f32 dx;
    f32 dy;
    f32 dz;
    ObjectEntry entry;
    DropPointEntry *place;
    Object *point;
    Object *dropped;

    objects = objectList(&first, &count);
    entry.objectId = objectId & 0xFF;
    entry.size = sizeof(ObjectEntry) | ((objectId & 0x100) >> 1);
    entry.x = obj->trans.x - racer->backX * behind;
    entry.y = obj->trans.y - racer->backY * behind;
    entry.z = obj->trans.z - racer->backZ * behind;
    for (i = 0; i < count; i++) {
        point = objects[i];
        if (point->behaviorId == BEHAVIOUR_DROP_POINT) {
            place = (DropPointEntry *) point->entry;
            if (place->lap == racer->lap + 1 || place->lap == 0) {
                dx = point->trans.x - obj->trans.x;
                dy = point->trans.y - obj->trans.y;
                dz = point->trans.z - obj->trans.z;
                if (sqrtf(dx * dx + dy * dy + dz * dz) < (f32) (place->radius & 0xFF) * 4.0) {
                    if (point->prop0.i == 0) {
                        point->prop0.i = 1;
                        dropped = objectSpawn(&entry, 1);
                        if (dropped != NULL) {
                            dropped->entry = NULL;
                            dropped->velX = obj->velX;
                            dropped->velY = obj->velY;
                            dropped->velZ = obj->velZ;
                            dropped->prop0.p = point;
                            dropped->prop1.i = place->seconds * 60;
                            dropped->animFrame = randomRange(0, 255);
                            soundPointPlay(soundId, dropped->trans.x, dropped->trans.y, dropped->trans.z, 4, NULL);
                        }
                    }
                } else {
                    point->prop0.i = 0;
                }
            }
        }
    }
}
