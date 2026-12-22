/* planeupdate.c: vehicle kind 2, the plane: its drive through the air and on the ground, its rolls
 * and loops. Like the other vehicles it moves along its own axes: forwardSpeed is the speed backwards
 * (forward is negative), sideSpeed the speed sideways, upSpeed the speed up.
 */
#include "assets.h"
#include "level.h"
#include "racerinput.h"
#include "racertick.h"

#define SURFACE_BOOST 3
#define SURFACE_SLOW 4
#define SURFACE_TALK 12
#define NO_SURFACE 255

#define VEHICLE_10 10
#define VEHICLE_12 12
#define VEHICLE_13 13

/* What a plane does in the air, airState */
#define TRICK_NONE 0
#define TRICK_ROLL_LEFT 1
#define TRICK_ROLL_RIGHT -1
#define TRICK_LOOP 2
#define TRICK_DIVE -2

extern s8 gRacerSurfaceCount;               /* how many heights of water are over or under the racer */
extern SurfaceHeight **gRacerSurfaces;  /* the heights, the lowest last */

/* @draft 0x80049794 us planeUpdate
   WHAT IT DOES: moves a racer in a plane for one tick
   HOW: works the pedals, the stick, the lift and the drag along each axis out into a velocity, moves
        by that, lets it hit the level and other objects, and takes the true velocity from where it
        ended up. It rolls and loops when asked by trickWanted, and tumbles while spins runs
   WAITS: no
   entry: the ticks gone by, the racer; exit: the racer moved, its particles and camera set.
   Bug of the game: while bounceTime runs the velocity is what the move left in two variables. The R button
   was given back at the end by a flag that was not set while it rolls, loops or tumbles; then R was never
   taken away, and it is as if the flag were off */
void planeUpdate(s32 updateRate, f32 updateRateF, Object *obj, Racer *racer) {
    s32 angle;
    s32 i;
    f32 across;
    f32 prevX;
    f32 prevY;
    f32 prevZ;
    f32 accel;
    f32 dragBack;
    f32 dragSide;
    f32 dragUp;
    f32 part;
    f32 throttle;
    f32 brake;
    f32 amount;
    f32 lift;
    s32 steer;                  /* also a counter, and an angle as it was before */
    const BoostEffect *flame;
    Object *attached;
    s32 topSurface;
    f32 speed;
    s8 tooHigh;
    s8 landing;
    s8 heldR;
    MtxF mtx;
    s8 bumped;
    f32 rise;                   /* how the thrust grows with the speed, as a part of it */
    f32 ahead;                  /* the tick's part of a frame's change of the speed ahead */
    f32 aloft;                  /* and of the speed up */
    f32 weight;                 /* what a tick adds to its speed downwards */
    f32 prevVelY;
    f32 fall;                   /* what it moves up in the tick on top of its speed */
    s16 turned;                 /* an angle after a whole frame's changes */

    if (racersAreMixed()) {
        updateRateF *= 1.09;
    }
    bumped = FALSE;
    heldR = FALSE;
    across = 0.0f;
    if (racer->wheelsDown > 0) {
        racer->boxPushX = 0.0f;
        racer->boxPushZ = 0.0f;
    }
    if (racer->boxEffect == 4 && racer->spins == 0) {
        soundPlay(576, NULL);
        racer->spins = 20;
    }

    /* Low over water: slow it lands, fast it is held up */
    landing = FALSE;
    if (gRacerPlayer != -1 && racer->vehicleBefore != VEHICLE_12 && gRacerSurfaceCount != 0) {
        i = gRacerSurfaceCount - 1;
        while (i >= 0 && gRacerSurfaces[i]->y < obj->trans.y + 5.0f) {
            i--;
        }
        if (i == gRacerSurfaceCount - 1) {
            i--;
        }
        amount = gRacerSurfaces[i + 1]->y;
        amount = obj->trans.y - amount - 10.0f;
        if (amount > 100.0f) {
            racer->slideSide = 0;
        }
        part = -racer->forwardSpeed;
        if (part < 0.0f) {
            part = 0.0f;
        }
        if (amount < 35.0f && part < 8.0) {
            landing = TRUE;
        }
        if (racer->slideSide == 0 && amount < 38.0f && part >= 8.0) {
            racer->slideSide = 1;
        }
        if (racer->airState == TRICK_ROLL_LEFT || racer->airState == TRICK_ROLL_RIGHT
            || gRacerSurfaces[i + 1]->normalY < 0.4) {
            racer->slideSide = 0;
            landing = FALSE;
        }
        if (racer->slideSide != 0) {
            if (part < 8.0 || gRacerStickY < -10) {
                racer->slideSide = 0;
            }
            part -= 8;
            if (part > 4.0) {
                part = 4.0f;
            }
            part /= 4;
            obj->trans.y += (38.0f - amount) * updateRateF * part / 8;
            if (gRacerStickY > 0) {
                gRacerStickY >>= 1;
            }
        }
    }
    gRacerSurfaceSound = 0;
    gRacerTurnYaw = 0;
    gRacerTurnRoll = 0;
    prevX = obj->trans.x;
    prevY = obj->trans.y;
    prevZ = obj->trans.z;
    prevVelY = obj->velY;

    /* The steering follows the stick */
    if (racer->airState != TRICK_NONE) {
        amount = 4.0f;
    } else {
        amount = 8;
    }
    angle = gRacerStickX - racer->steering;
    racer->steering += racerSteer(angle, updateRateF, amount);
    angle = gRacerStickY - racer->steeringY;
    racer->steeringY += racerSteer(angle, updateRateF, 16.0f);
    racerUseItem(obj, racer, updateRate);
    racerUpdateGravity(obj, racer);
    planeTakeHit(obj, racer);
    if (gRacerPlayer != -1) {
        racerUpdateGaze(obj, racer, updateRate);
    } else {
        racerRelaxGaze(racer);
    }

    /* The pedals */
    if (gRacerButtons & BUTTON_A) {
        racer->throttle += updateRateF * 0.01;
        if (racer->throttle > 1.0) {
            racer->throttle = 1.0f;
        }
    } else {
        racer->throttle -= updateRateF * 0.01;
        if (racer->throttle < 0.0f) {
            racer->throttle = 0.0f;
        }
    }
    if (racer->door != NULL) {
        racer->throttle = 0.5f;
    }
    throttle = racer->throttle;
    if ((gRacerButtons & BUTTON_B) && (gRacerStickY < -40 || racer->forwardSpeed < 0.0f)) {
        racer->brake += updateRateF * 0.016;
        if (racer->brake > 1.2) {
            racer->brake = 1.2f;
        }
        if (racer->forwardSpeed < -2.0 && racer->wheelsDown >= 2) {
            rumbleStart(racer->playerIndex, 3);
        }
    } else {
        racer->brake -= updateRateF * 0.016;
        if (racer->brake < 0.0f) {
            racer->brake = 0.0f;
        }
    }
    brake = racer->brake;

    /* The plane's own directions */
    gRacerTransform.yaw = obj->trans.yaw;
    gRacerTransform.pitch = obj->trans.pitch;
    gRacerTransform.roll = 0;
    gRacerTransform.x = 0.0f;
    gRacerTransform.y = 0.0f;
    gRacerTransform.z = 0.0f;
    gRacerTransform.scale = 1.0f;
    mtxFromTransform(mtx, &gRacerTransform);
    guMtxXFMF(mtx, 0.0f, 0.0f, 1.0f, &racer->backX, &racer->backY, &racer->backZ);
    guMtxXFMF(mtx, 1.0f, 0.0f, 0.0f, &racer->sideX, &racer->sideY, &racer->sideZ);
    guMtxXFMF(mtx, 0.0f, 1.0f, 0.0f, &racer->upX, &racer->upY, &racer->upZ);
    if (racer->holder == NULL) {
        planeUpdateLean(updateRate, obj, racer);
    }
    angle = racer->playerIndex;
    if (angle == -1 && gRacerPlayer != -1) {
        gRacerHandling = 1.4f;
    }

    /* How much it sinks: less the faster it flies, more above the level's ceiling */
    lift = obj->velX * obj->velX + obj->velZ * obj->velZ + obj->velY * obj->velY;
    part = sqrtf(lift);
    amount = part - 2.0;
    lift = amount;
    if (racer->vehicle >= 5) {
        lift = (amount - 2.0) * 0.5;
    }
    if (lift < 0.0f) {
        lift = 0.0f;
    }
    if (lift > 4.0) {
        lift = 4.0f;
    }
    tooHigh = FALSE;
    lift = 1.0 - lift * 0.25;
    amount = gRacerMaxHeight - 50.0 - obj->trans.y;
    if (racer->airState < 2 && racer->airState >= -1 && amount < 0.0f) {
        lift += -amount / 25.0;
        if (gRacerStickY < -20) {
            gRacerStickY = -20;
        }
        if (lift > 2.5) {
            lift = 2.5f;
        }
        tooHigh = TRUE;
    }

    /* How well it accelerates at this speed: a table with one value for each unit */
    accel = racer->forwardSpeed;
    if (accel < 0) {
        accel = -accel;
    }
    speed = racer->forwardSpeed;
    if (speed < 0.0f) {
        speed = -speed;
    }
    if (speed + 4.0f < accel) {
        accel = speed + 3.0f;
    }
    if (accel > 12.0f) {
        accel = 12.0f;
    }
    i = accel;
    part = accel - i;
    accel = gRacerStats[i + 1] * part + gRacerStats[i] * (1.0 - part);
    rise = i < 12 ? (gRacerStats[i + 1] - gRacerStats[i]) / accel : 0.0f;
    dragSide = 0.01f;
    dragUp = 0.02f;
    dragBack = 0.004f;

    /* On the ground */
    if (racer->wheelsDown != 0) {
        dragSide = 0.02f;
        dragUp = 0.01f;
        topSurface = 0;
        for (steer = 0; steer < 4; steer++) {
            if (racer->wheelSurfaces[steer] != NO_SURFACE && topSurface < racer->wheelSurfaces[steer]) {
                topSurface = racer->wheelSurfaces[steer];
            }
        }
        if (topSurface == SURFACE_SLOW) {
            racer->magnetTime = 0;
        }
        if (racer->playerIndex == 0 && topSurface == SURFACE_TALK && (gRacerButtonsPressed & BUTTON_Z)) {
            gRacerTalkState = 2;
        }
        if ((gRacerButtons & BUTTON_B) && gRacerStickY >= -40 && racer->forwardSpeed >= -0.5) {
            dragBack *= 8.0f;
        }
        if (racer->boostTime == 0 && topSurface == SURFACE_BOOST) {
            racer->boostTime = racerTicks(45);
            racer->boostKind = 2;
            if (racer->aNotHeld != 0) {
                racer->boostKind |= 4;
            }
            racerPlaySound(obj, 263);
            racerPlayVoice(obj, 354, 8, 130);
            rumbleStart(racer->playerIndex, 8);
        }
        if (racer->vehicle >= 5 && racer->forwardSpeed > -6.0) {
            throttle *= 0.6;
            brake *= 0.3;
        }
        racer->airState = TRICK_NONE;
        if ((gRacerButtons & BUTTON_B) && gRacerViews < 3) {
            obj->particleFlags = 3;
        }
        gRacerStickY = (f32) gRacerStickY * (1.0 - lift);
        if (gRacerStickY > 0) {
            gRacerStickY = 0;
        }
    }
    steer = 0;
    if (!tooHigh) {
        steer = lift * 4608.0f;
    }
    if (racer->vehicle >= 6) {
        steer = 0;
    }
    if (racer->vehicle == VEHICLE_10) {
        lift = 0;
        steer = 0;
    }
    racerEaseAngles(racer, updateRate, 0, steer, 0);
    if (racer->boxEffect == 0) {
        lift = 5.5f;
        obj->particleFlags |= 0x100;
    }
    if (racer->boxEffect == 1) {
        lift = 2.0f;
    }
    if (racer->waterDepth != 0.0) {
        gRacerStickY = -60;
        lift = -1.0f;
        amount = racer->waterDepth - 20.0f;
        if (amount < 0.0) {
            amount = 0;
        }
        lift -= amount / 10.0f;
        if (lift < -4.0) {
            lift = -4.0f;
        }
    }
    if (gRacerCountdown != 0) {
        lift = 1.0f;
    }
    if (racer->vehicleBefore == VEHICLE_12) {
        if (obj->animationId < 3) {
            lift = 4.0f;
        } else {
            lift = 0;
        }
    }
    lift *= gRacerGravity;
    /* Its weight and the drag against going up or down belong together, as the thrust and the drag
     * ahead do further on */
    aloft = racerPart(1.0f - dragUp * (4.0f + 2.0f * fabsf(racer->upSpeed)));
    weight = lift * aloft;
    obj->velY -= weight;

    /* A booster turns the racer its own way before it fires it off */
    if (racer->airZipperHit != 0 && racer->spins == 0) {
        racer->magnetTime = 0;
        racer->spins = 0;
        racer->airState = TRICK_NONE;
        angle = racer->airZipper->trans.yaw - (racer->heading & 0xFFFF);
        WRAP_ANGLE(angle);
        racer->heading += racerEase(angle, updateRate, 3);
        if ((angle < 0x400 && angle > -0x400) || racer->playerIndex == -1) {
            if (racer->playerIndex != -1) {
                soundPlayAt(263, obj->trans.x, obj->trans.y, obj->trans.z, NULL);
                racerPlayVoice(obj, 354, 8, 130);
            }
            racer->boostTime = racerTicks(45);
            racer->boostKind = 2;
            if (racer->aNotHeld != 0) {
                racer->boostKind |= 4;
            }
            rumbleStart(racer->playerIndex, 8);
            racer->airZipperHit = 0;
        } else {
            obj->velX *= racerKeep(0.75);
            obj->velY *= racerKeep(0.75);
            obj->velZ *= racerKeep(0.75);
        }
    }

    if (racer->spins != 0) {
        /* Hit: it tumbles nose down, and rolls over the ground */
        i = racer->drawPitch;
        if (racer->tumbling == 0) {
            racer->tumbling = 1;
        }
        if (racer->wheelsDown != 0 || racer->tumbling == 2) {
            racer->tumbling = 2;
            angle = updateRate << 11;
            racer->drawPitch -= angle;
            steer = racer->drawRoll;
            if (angle + steer > 0 && steer <= 0) {
                racer->drawRoll = 0;
            } else {
                racer->drawRoll += angle;
            }
            if (racer->forwardSpeed > -2.0 && racer->wheelsDown >= 3) {
                racer->spins = 0;
            }
        } else {
            racer->drawRoll += updateRate << 11;
        }
        if (racer->wheelsDown != 0
            && ((i > 0x6000 && racer->drawPitch <= 0x6000) || (i > -0x6000 && racer->drawPitch <= -0x6000)
                || (i > 0 && racer->drawPitch <= 0))) {
            racerPlaySound(obj, 12);
            if (racer->playerIndex != -1) {
                gRacerCamera->shake = 6.0f;
            }
        }
        gRacerButtons &= ~(BUTTON_A | BUTTON_Z);
        racer->spins -= updateRate;
        racer->boostTime = 0;
        racer->brake = 1.0f;
        if (racer->spins <= 0) {
            racer->spins = 0;
            racer->tumbling = 0;
        }
        angle = 0xD800 - (obj->trans.pitch & 0xFFFF);
        WRAP_ANGLE(angle);
        obj->trans.pitch += racerEase(angle, updateRate, 4);
    } else if (racer->airState == TRICK_ROLL_LEFT || racer->airState == TRICK_ROLL_RIGHT) {
        /* A roll, until it is level again. trickState: it has been past the top */
        steer = racer->groundRoll;
        racer->groundRoll += racer->airState * 1536 * updateRate;
        throttle = 1.2f;
        if (racer->airState == TRICK_ROLL_LEFT) {
            if (steer > 0) {
                racer->trickState = 1;
            }
            if (steer < 0 && racer->groundRoll >= 0 && racer->trickState != 0) {
                racer->airState = TRICK_NONE;
                racer->groundRoll = 0;
            }
        } else {
            if (steer < 0) {
                racer->trickState = 1;
            }
            if (steer > 0 && racer->groundRoll <= 0 && racer->trickState != 0) {
                racer->airState = TRICK_NONE;
                racer->groundRoll = 0;
            }
        }
    } else if (racer->airState == TRICK_LOOP || racer->airState == TRICK_DIVE) {
        /* A loop, up or down, with a short boost at its end; R holds it on its back for a while */
        steer = obj->trans.pitch;
        if (racer->trickRest == 0) {
            obj->trans.pitch += racer->airState * 384 * updateRate;
        }
        if (!(gRacerButtons & BUTTON_R)) {
            racer->trickRest = 0;
        }
        if (racer->trickRest > 0) {
            racer->trickRest -= updateRate;
        } else {
            racer->trickRest = 0;
        }
        racer->groundRoll -= racerEase(racer->groundRoll, updateRate, 4);
        obj->velX = racer->forwardSpeed * racer->backX;
        obj->velY = racer->forwardSpeed * racer->backY;
        obj->velZ = racer->forwardSpeed * racer->backZ;
        if (racer->airState == TRICK_LOOP) {
            if (steer > 0) {
                racer->trickState = 1;
            }
            if (steer < 0 && obj->trans.pitch >= 0 && racer->trickState != 0) {
                racer->airState = TRICK_NONE;
                obj->trans.pitch = 0;
                racer->boostTime = 10;
                racer->boostKind = 0;
                if (racer->aNotHeld != 0) {
                    racer->boostKind |= 4;
                }
            }
            if (steer > 0x4000 && obj->trans.pitch < -0x4000 && (gRacerButtons & BUTTON_R)) {
                racer->trickRest = 60;
            }
        } else {
            if (steer < 0) {
                racer->trickState = 1;
            }
            if (steer > 0 && obj->trans.pitch <= 0 && racer->trickState != 0) {
                racer->airState = TRICK_NONE;
                obj->trans.pitch = 0;
                racer->boostTime = 10;
                racer->boostKind = 0;
                if (racer->aNotHeld != 0) {
                    racer->boostKind |= 4;
                }
            }
            if (steer < -0x4000 && obj->trans.pitch > 0x4000 && (gRacerButtons & BUTTON_R)) {
                racer->trickRest = 60;
            }
        }
    } else {
        /* It flies or drives by the stick */
        i = racer->steering;
        if (racer->wheelsDown != 0) {
            if (gRacerButtons & BUTTON_R) {
                heldR = TRUE;
            }
            gRacerButtons &= ~BUTTON_R;
        }
        if (racer->wheelsDown < 2) {
            steer = i;
            i = 0;
            if (obj->trans.pitch > 0x3000) {
                i = obj->trans.pitch - 0x3000;
                if (i > 0x1000) {
                    i = 0x1000;
                }
            } else if (obj->trans.pitch < -0x3000) {
                i = obj->trans.pitch + 0x3000;
                if (i < -0x1000) {
                    i = -0x1000;
                }
                i = -i;
            }
            part = 1.0 - (f32) i / 4096;
            steer = steer * part;
            turned = racer->groundRoll;
            if (gRacerButtons & BUTTON_R) {
                obj->particleFlags |= 0xC0;
                turned -= steer << 4;
            }
            turned -= steer * 20;
            turned -= turned >> 3;
            racer->groundRoll += tickSplit((s16) (turned - racer->groundRoll));
            if (racer->airZipperHit == 0) {
                if (gRacerPlayer != -1 && racer->finished == 0) {
                    steer = -racer->groundRoll >> 6;
                    if ((gRacerButtons & BUTTON_R) && (gRacerButtons & BUTTON_B)) {
                        steer <<= 1;
                    }
                    steer *= gRacerHandling;
                    racer->heading -= (steer * updateRate) & 0xFFFF;
                } else {
                    steer = gRacerStickX << 2;
                    racer->heading -= (steer * updateRate) & 0xFFFF;
                }
            }
        } else {
            angle = -(racer->groundRoll & 0xFFFF);
            WRAP_ANGLE(angle);
            racer->groundRoll += racerEase(angle, updateRate, 4);
            if (gRacerButtons & BUTTON_R) {
                steer = i * 6;
            } else {
                steer = i << 2;
            }
            racer->heading -= (steer * updateRate) & 0xFFFF;
        }
        if (!(gRacerButtons & BUTTON_R) || racer->wheelsDown == 0 || racer->airZipperHit != 0) {
            lift = tickStep(racer->forwardSpeed * steer * 0.00015, updateRate);
            obj->velX -= racer->sideX * lift;
            obj->velY -= racer->sideY * lift;
            obj->velZ -= racer->sideZ * lift;
        }
        steer = gRacerStickY;
        if (gRacerPlayer != -1 && racer->finished == 0) {
            steer = racer->steeringY;
        }
        amount = -racer->forwardSpeed;
        if (amount < 4.0) {
            amount = 4.0f;
        }
        if (amount > 14.0) {
            amount = 14.0f;
        }
        amount /= 7.0;
        steer *= amount;
        steer >>= 1;
        turned = obj->trans.pitch;
        turned -= turned >> 3;
        if (!(gRacerButtons & BUTTON_R)) {
            turned -= steer * 19;
        } else {
            turned -= steer * 30;
        }
        obj->trans.pitch += tickSplit((s16) (turned - obj->trans.pitch));
        if (racer->trickWanted != 0) {
            racer->trickWanted = 0;
            if (racer->wheelsDown == 0 && racer->forwardSpeed < -6.5 && racer->floatTime == 0) {
                if (gRacerStickX > 40) {
                    racer->airState = TRICK_ROLL_RIGHT;
                }
                if (gRacerStickX < -40) {
                    racer->airState = TRICK_ROLL_LEFT;
                }
                if (gRacerStickY > 40) {
                    racer->airState = TRICK_DIVE;
                } else if (racer->airState == TRICK_NONE) {
                    racer->airState = TRICK_LOOP;
                }
                racer->trickState = 0;
                racer->trickRest = 0;
            }
        }
    }

    /* The velocity */
    if (gRacerPlayer != -1 && racer->forwardSpeed < -4.0f && (obj->particleFlags & 0xC0) != 0xC0) {
        obj->particleFlags |= 0xC;
    }
    accel *= racerStartBoost(obj, racer);
    accel *= 1.8;
    if (racer->boostTime > 0) {
        if (gRacerCountdown == 0) {
            racer->throttle = 1.0f;
            racer->boostTime -= updateRate;
            obj->particleFlags |= 0xC0;
            accel = 2.0f;
            rise = 0.0f;
        }
    } else {
        racer->boostTime = 0;
    }
    if (racer->airZipperHit == 0 && gRacerCountdown == 0) {
        if (racer->wheelsDown == 0 && throttle < 0.4 && racer->vehicle != VEHICLE_10) {
            throttle = 0.4f;
        }
        /* The amounts are a frame's. Of those along its way the tick takes the part that brings the
         * speed to the same end on the same curve, of the others half */
        across = racer->forwardSpeed * racer->forwardSpeed;
        if (racer->forwardSpeed < 0) {
            across = -across;
            rise = -rise;
        }
        if (across < 1.0f && !(gRacerButtons & BUTTON_A)) {
            ahead = 1.0f - dragBack * 8.0f;
        } else {
            ahead = 1.0f - 2.0f * dragBack * fabsf(racer->forwardSpeed);
        }
        ahead = racerPart(ahead * (1.0f - throttle * accel * rise));
        throttle *= accel;
        throttle *= ahead;
        obj->velX -= racer->backX * throttle;
        obj->velY -= racer->backY * throttle;
        obj->velZ -= racer->backZ * throttle;
        if (racer->wheelsDown >= 3 || racer->forwardSpeed < 1.0 || racer->vehicle == VEHICLE_10) {
            if (racer->wheelsDown == 0) {
                brake /= 2;
            }
            brake *= accel / 2;
            brake *= ahead;
            obj->velX += racer->backX * brake;
            obj->velY += racer->backY * brake;
            obj->velZ += racer->backZ * brake;
        }
        across = racer->forwardSpeed * racer->forwardSpeed;
        if (racer->forwardSpeed < 0) {
            across = -across;
        }
        if (across < 1.0f && !(gRacerButtons & BUTTON_A)) {
            lift = racer->forwardSpeed * dragBack * 8;
        } else {
            lift = across * dragBack;
        }
        lift *= ahead;
        obj->velX -= racer->backX * lift;
        obj->velY -= racer->backY * lift;
        obj->velZ -= racer->backZ * lift;
        lift = racer->sideSpeed * racer->sideSpeed * dragSide;
        if (racer->sideSpeed < 0.0f) {
            lift = -lift;
        }
        lift += racer->sideSpeed * dragSide * 4.0f;
        lift = tickStep(lift, updateRate);
        obj->velX -= racer->sideX * lift;
        obj->velY -= racer->sideY * lift;
        obj->velZ -= racer->sideZ * lift;
        if (racer->airState == TRICK_ROLL_LEFT || racer->airState == TRICK_ROLL_RIGHT) {
            /* a roll carries it to the side */
            across = racer->forwardSpeed * (1.0 / 17.0) * 1.5;
            lift = mathCosf(racer->groundRoll) * across * racer->airState;
            if (racer->groundRoll > 0x4000 || racer->groundRoll < -0x4000) {
                lift *= 2;
            }
            lift = tickStep(lift, updateRate);
            obj->velX -= racer->sideX * lift;
            obj->velY -= racer->sideY * lift;
            obj->velZ -= racer->sideZ * lift;
            lift = mathSinf(racer->groundRoll) * across * racer->airState * 1.5;
            lift *= aloft;
            obj->velX -= racer->upX * lift;
            obj->velY -= racer->upY * lift;
            obj->velZ -= racer->upZ * lift;
        }
        lift = racer->upSpeed * racer->upSpeed * dragUp;
        if (racer->upSpeed < 0) {
            lift = -lift;
        }
        lift += racer->upSpeed * dragUp * 4.0f;
        lift *= aloft;
        obj->velX -= racer->upX * lift;
        obj->velY -= racer->upY * lift;
        obj->velZ -= racer->upZ * lift;
        racer->cameraSpeedZoom -= (racer->cameraSpeedZoom + racer->forwardSpeed * 0.05) * racerShare(0.125);
    }
    racer->slideYaw = 0;
    racer->bodyYaw += racerEase(gRacerTurnYaw - racer->bodyYaw, 2, 4);
    obj->trans.yaw = racer->heading + racer->bodyYaw;
    racer->lean += racerEase(gRacerTurnRoll - racer->lean, 2, 4);
    obj->trans.roll = racer->groundRoll + racer->lean;
    if (racer->magnetTime != 0) {
        obj->velX = gMagnetVelX;
        obj->velZ = gMagnetVelZ;
    }

    /* The move, the level, then what it really moved by. In the air it moves by half of what the tick
     * changed its speed up by more, which gives the way of the console's frame (racerFall) */
    fall = 0.0f;
    if (gTickRate != 2 && racer->wheelsDown == 0 && racer->bounceTime == 0) {
        fall = (obj->velY - prevVelY) * 0.5f;
    } else if (racer->waterDepth == 0.0f) {
        fall = racerPress(-weight, racer->wheelBits);
    }
    if (racer->holder == NULL) {
        lift = obj->velX;
        across = obj->velZ;
        if (racer->bounceTime != 0) {
            lift += tickStep(racer->bouncePushX, updateRate) * 0.5;
            across += tickStep(racer->bouncePushZ, updateRate) * 0.5;
        }
        if (gRacersBrake != 0) {
            if (lift > 0.5 || lift < -0.5) {
                lift *= racerKeep(0.65);
            } else {
                lift = 0;
            }
            if (across > 0.5 || across < -0.5) {
                across *= racerKeep(0.65);
            } else {
                across = 0;
            }
        } else {
            /* it stays in the speed: each frame adds it anew */
            lift += tickStep(racer->boxPushX, updateRate);
            across += tickStep(racer->boxPushZ, updateRate);
        }
        if (objectMove(obj, lift * updateRateF, (obj->velY + fall) * updateRateF, across * updateRateF)
            && gRacerPlayer != -1) {
            bumped = TRUE;
        }
    } else {
        fall = 0.0f;
        racerFollowObject(obj, racer, updateRateF);
    }
    steer = racer->wheelsDown;
    if (gRacerPlayer == -1) {
        if (racer->vehicleBefore != VEHICLE_13 || gRacerCountdown != 0) {
            racerCollidePoint(obj, racer, updateRate);
        } else {
            racer->wheelsDown = 0;
            racer->wheelBits = 0;
        }
    } else {
        racerCollideWheels(obj, racer, updateRate);
    }
    if (steer == 0 && racer->wheelsDown != 0 && racer->spins != 0) {
        racerPlaySound(obj, 12);
        if (racer->playerIndex != -1) {
            gRacerCamera->shake = 6.0f;
        }
    }
    if (racer->bounceTime != 0) {
        racer->bounceTime -= updateRate;
        if (racer->bounceTime < 0) {
            racer->bounceTime = 0;
        }
    } else {
        part = 1.0f / updateRateF;
        lift = ((obj->trans.x - prevX) - gRacerPushX) * part;
        obj->velY = (obj->trans.y - prevY) * part;
        if (racer->wheelsDown == 0) {
            obj->velY -= fall;
        }
        across = ((obj->trans.z - prevZ) - gRacerPushZ) * part;
    }
    if (gRacerCountdown == 100) {
        obj->velY = -5.0f;
    }
    obj->velX = lift;
    obj->velZ = across;

    /* The velocity along its own directions */
    gRacerTransform.yaw = -obj->trans.yaw;
    gRacerTransform.pitch = -obj->trans.pitch;
    gRacerTransform.roll = 0;
    gRacerTransform.x = 0.0f;
    gRacerTransform.y = 0.0f;
    gRacerTransform.z = 0.0f;
    gRacerTransform.scale = 1.0f;
    mtxFromInverse(mtx, &gRacerTransform);
    guMtxXFMF(mtx, obj->velX, obj->velY, obj->velZ, &racer->sideSpeed, &racer->upSpeed, &racer->forwardSpeed);

    /* The propeller, and the two wheels, which come out near the ground */
    if (obj->attach != NULL && obj->attach->count >= 3) {
        attached = obj->attach->objects[2];
        attached->trans.yaw = 0x4000;
        attached->modelIndex += gTickWhole;
        if (attached->modelIndex == attached->header->numberOfModelIds) {
            attached->modelIndex = 0;
        }
    }
    if (obj->attach != NULL && obj->attach->count >= 3) {
        if (racer->wheelsDown != 0 || landing) {
            attached = obj->attach->objects[0];
            if (attached->trans.y > 0.0f) {
                attached->trans.y -= racerStep(2.0);
            } else {
                attached->trans.y = 0.0f;
            }
            attached->trans.flags &= ~0x4000;
            attached = obj->attach->objects[1];
            if (attached->trans.y > 0.0f) {
                attached->trans.y -= racerStep(2.0);
            } else {
                attached->trans.y = 0.0f;
            }
            attached->trans.flags &= ~0x4000;
        } else {
            attached = obj->attach->objects[0];
            if (attached->trans.y < 20.0f) {
                attached->trans.y += tickStep(1.0f, updateRate);
            } else {
                attached->trans.flags |= 0x4000;
            }
            attached = obj->attach->objects[1];
            if (attached->trans.y < 20.0f) {
                attached->trans.y += tickStep(1.0f, updateRate);
            } else {
                attached->trans.flags |= 0x4000;
            }
        }
    }

    /* Flames */
    if (gRacerPlayer != -1 && racer->boostTime == 0 && gRacerViews < 2) {
        flame = assetOwn(ASSET_BOOSTS);
        flame = &flame[racer->racerIndex];
        steer = ((racer->boostKind & 4) >> 2) + 9;
        if (steer > 9) {
            if (flame->state > 0 || flame->size > 0.0) {
                obj->particleFlags |= 1 << steer;
            }
        } else if (flame->state == 2 && flame->size < 0.5) {
            obj->particleFlags |= 1 << steer;
        } else if (flame->state < 2 && flame->size > 0.0f) {
            obj->particleFlags |= 1 << steer;
        }
    }
    if (gRacerPlayer == -1) {
        obj->particleFlags = 0;
    }
    if (racer->fullUpdateTime == 0) {
        obj->particleFlags = 0;
    }
    if (racer->vehicleBefore < 5) {
        emittersUpdateRacer(obj, updateRate);
    }
    if (heldR) {
        gRacerButtons |= BUTTON_R;
    }
    racerSetCameraMode(obj, racer, 1, updateRateF);
    if (bumped) {
        racerPutAtLastCheckpoint(obj, racer);
        cameraMarkCut(cameraGetActive());
    }
}
