/* hovercraft.c: vehicle kind 1, the hovercraft: its drive over ground and water, what a hit does to
 * it, the camera that follows it, and how it lies on water and slopes.
 * Like the car it moves along its own axes: forwardSpeed is the speed backwards (forward is negative),
 * sideSpeed the speed sideways. backX, upX and sideX are the directions back, up and side.
 */
#include "assets.h"
#include "racerinput.h"
#include "racertick.h"

#define SURFACE_BOOST 3
#define SURFACE_SLOW 4
#define SURFACE_TALK 12
#define NO_SURFACE 255

/* WHAT IT DOES: lets the water carry a hovercraft for a tick at 60 ticks a second
   HOW: a frame of the console's moved the craft by its speed for two ticks, took the part buoyancy of its
   depth away and measured the speed anew. Between the height above where it floats and the speed that is
   a turn and a shrinking by two fixed numbers; this is the step that does the same when made twice, about
   the same place of rest (weight is what pulls it down there)
   WAITS: no
   entry: the racer's object in the water, its height and weight at the tick's start, the tick's length;
   exit: its new height, returns what its speed is more than the way it went */
static f32 hoverRide(Object *obj, Racer *racer, f32 prevY, f32 weight, f32 updateRateF) {
    f32 rest;
    f32 above;
    f32 speed;
    f32 left;                   /* the part of the depth one tick leaves */
    f32 turn;
    f32 way;
    f32 sum;

    left = sqrtf(1.0f - racer->buoyancy);
    turn = sqrtf(2.0f * left * (1.0f + left));
    way = left * left * 2.0f * updateRateF / turn;
    sum = 1.0f + turn + left;
    rest = obj->trans.y + racer->waterDepth;
    above = prevY - rest - 2.0f * way * weight / sum;
    speed = obj->velY + (1.0f - left) * weight / sum;
    obj->trans.y = rest + 0.5f * turn * above + way * speed;
    speed = 0.5f * turn * speed - racer->buoyancy * above / (2.0f * updateRateF * turn);
    return speed - (obj->trans.y - prevY) / updateRateF;
}

/* hoverCameraAfterWay: turns the camera's way toward the way the craft moves
   Entry: the craft, its speed over the ground, more than 0.25; exit: moveYaw, cameraYaw */
static void hoverCameraAfterWay(Object *obj, Racer *racer, f32 speed) {
    s32 angle;
    f32 part;

    racer->moveYaw = mathAtan2f(obj->velX, obj->velZ) + 0x8000;
    angle = ((0x8000 - racer->moveYaw) & 0xFFFF) - (racer->cameraYaw & 0xFFFF);
    WRAP_ANGLE(angle);
    part = speed - 0.25;
    if (part > 8.0) {
        part = 8.0f;
    }
    part *= 0.125;
    angle = angle * part * 0.75;
    racer->cameraYaw += tickSplit(angle * 2 >> 4);
}

/* hoverCameraAfterHeading: and toward where the craft points */
static void hoverCameraAfterHeading(Racer *racer) {
    s32 angle;

    angle = (0x8000 - racer->heading) - (racer->cameraYaw & 0xFFFF);
    WRAP_ANGLE(angle);
    angle = (f32) angle * 1.75;
    racer->cameraYaw += tickSplit(angle * 2 >> 6);
}

/* hoverTurnCamera: both, for a craft that drives as in the Nintendo DS game (racing/ds/dsdriver.c): the camera is this
   game's there too */
void hoverTurnCamera(Object *obj, Racer *racer) {
    f32 speed;

    speed = sqrtf(obj->velZ * obj->velZ + obj->velX * obj->velX);
    if (speed > 0.25) {
        hoverCameraAfterWay(obj, racer, speed);
    }
    hoverCameraAfterHeading(racer);
}

/* @implements 0x80046524 us hoverUpdate
   WHAT IT DOES: moves a racer in a hovercraft for one tick
   HOW: works the pedals, the turn, the drag and the slide out into a velocity, moves by that, keeps
        the craft on top of water, lets it hit the level and other objects, and takes the true
        velocity from where it ended up. The lengths a boost and a hop take are counted here
   WAITS: no
   entry: the ticks gone by, the racer; exit: the racer moved, its particles and camera set */
void hoverUpdate(s32 updateRate, f32 updateRateF, Object *obj, Racer *racer) {
    s32 angle;
    s32 i;
    f32 height;
    f32 speed;
    f32 prevX;
    f32 prevY;
    f32 prevZ;
    f32 accel;
    f32 across;
    f32 drag;
    f32 slide;
    f32 throttle;
    f32 brake;
    f32 part;
    f32 offX;
    f32 offZ;
    Vec3f normal;
    f32 amount;
    f32 grip;
    f32 lean;
    s32 steer;                  /* also a counter, and an angle as it was before */
    const BoostEffect *flame;
    Object *fan;
    s8 topSurface;
    s8 water;
    s8 slowWheels;
    MtxF mtx;
    s8 bumped;
    f32 weight;                 /* what the tick's weight takes off its speed up */
    f32 fall;                   /* what it falls in the tick on top of its speed */
    f32 rise;                   /* how the thrust grows with the speed, as a part of it */
    f32 ahead;                  /* the tick's part of a frame's change of the speed ahead */

    if (racersAreMixed()) {
        updateRateF *= 1.15;
    }
    bumped = FALSE;
    if (racer->playerIndex >= 0) {
        obj->particleFlags |= 0x100;
    }
    gRacerSurfaceSound = 0;
    gRacerTurnYaw = 0;
    gRacerTurnRoll = 0;
    prevX = obj->trans.x;
    prevY = obj->trans.y;
    prevZ = obj->trans.z;
    lean = 1.0 - gCameraFlight / 10240.0f;
    offX = -racer->backX * 10.0f * lean;
    offZ = -racer->backZ * 10.0f * lean;

    /* The steering follows the stick, slower for the computer */
    amount = 8.0f;
    if (gRacerPlayer == -1 || racer->finished != 0) {
        amount = 32.0f;
    }
    angle = gRacerStickX - racer->steering;
    racer->steering += racerSteer(angle, updateRateF, amount);
    racerUseItem(obj, racer, updateRate);
    racerUpdateGravity(obj, racer);
    hoverTakeHit(obj, racer);
    if (gRacerPlayer != -1) {
        racerUpdateGaze(obj, racer, updateRate);
    } else {
        racerRelaxGaze(racer);
    }

    /* The pedals */
    if (gRacerButtons & BUTTON_A) {
        racer->throttle += updateRateF * 0.016;
        if (racer->throttle > 1.0) {
            racer->throttle = 1.0f;
        }
    } else {
        racer->throttle -= updateRateF * 0.016;
        if (racer->throttle < 0.0f) {
            racer->throttle = 0.0f;
        }
    }
    part = racer->throttle;
    if (racer->forwardSpeed > 0.0f && (gRacerButtons & BUTTON_A)) {
        part = 1.0f;
    }
    part *= 3.0f;
    throttle = part * part / 9.0f;
    if (racer->door != NULL) {
        racer->throttle = 0.5f;
    }
    if (racer->forwardSpeed > 0.0) {
        throttle *= 1.2;
    }
    if ((gRacerButtons & BUTTON_B) && (gRacerStickY < -40 || racer->forwardSpeed < 0.0f)) {
        racer->brake += updateRateF * 0.046;
        if (racer->brake > 1.2) {
            racer->brake = 1.2f;
        }
        if (racer->forwardSpeed < -2.0) {
            rumbleStart(racer->playerIndex, 5);
        }
    } else {
        racer->brake -= updateRateF * 0.046;
        if (racer->brake < 0.0f) {
            racer->brake = 0.0f;
        }
    }
    part = racer->brake * 3.0f;
    brake = part * part / 9.0f;
    if (racer->forwardSpeed > 0.0) {
        brake *= 0.3;
    }

    /* A booster turns the racer its own way before it fires it off */
    if (racer->airZipperHit != 0) {
        gRacerStickX = 0;
        racer->magnetTime = 0;
        racer->steering = 0;
        racer->spins = 0;
        racer->airState = 0;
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
            racer->airZipperHit = 0;
            rumbleStart(racer->playerIndex, 8);
        } else {
            obj->velX *= racerKeep(.75);
            obj->velY *= racerKeep(.75);
            obj->velZ *= racerKeep(.75);
        }
    }

    /* The body: dips when braking, turns over in a somersault */
    amount = -racer->forwardSpeed;
    if (amount < 0.0f) {
        amount = 0.0f;
    }
    if (amount > 14.0) {
        amount = 14.0f;
    }
    amount /= 14.0f;
    if (racer->trickState != 0 || racer->trickRest != 0) {
        racerEaseAngles(racer, updateRate, racer->drawYaw, 0, 0);
    } else {
        racerEaseAngles(racer, updateRate, 0, brake * 4096.0f * amount, 0);
    }
    if (racer->trickRest != 0) {
        racer->drawYaw -= racerEase(racer->drawYaw, 2, 4);
        if (racer->drawYaw < 16 && racer->drawYaw > -16) {
            racer->trickRest = 0;
        }
        gRacerStickX = 0;
    }
    if (racer->spins > 0) {
        racer->trickState += updateRate;
        if (racer->trickState > 10) {
            racer->trickState = 10;
        }
    } else if (racer->spins < 0) {
        racer->trickState -= updateRate;
        if (racer->trickState < -10) {
            racer->trickState = -10;
        }
    } else if (racer->trickState < 0) {
        racer->trickState += updateRate;
        if (racer->trickState > 0) {
            racer->trickState = 0;
            racer->trickRest = 1;
        }
    } else if (racer->trickState > 0) {
        racer->trickState -= updateRate;
        if (racer->trickState < 0) {
            racer->trickState = 0;
            racer->trickRest = 1;
        }
    }
    if (racer->wheelsDown != 0 && racer->wheelsDown < 3) {
        obj->trans.pitch -= racerEase(obj->trans.pitch, updateRate, 6);
        racer->groundRoll -= racerEase(racer->groundRoll, updateRate, 6);
    }
    if (racer->trickState != 0) {
        steer = racer->drawYaw;
        racer->trickRest = 0;
        if (racer->trickState > 0) {
            racer->drawYaw += racer->trickState * 179 * updateRate;
            if (steer < -0x1000 && racer->drawYaw >= -0x1000) {
                racer->spins--;
            }
        }
        if (racer->trickState < 0) {
            racer->drawYaw -= racer->trickState * 179 * updateRate;
            if (steer > 0x1000 && racer->drawYaw <= 0x1000) {
                racer->spins++;
            }
        }
        gRacerButtons &= ~(BUTTON_A | BUTTON_B);
        gRacerStickX = 0;
        racer->steering = 0;
        gRacerStickY = 0;
    }
    if (racer->tumbling != 0) {
        racer->drawYaw += updateRate * 0x500;
        racer->drawPitch += updateRate * 0x600;
    }

    /* The craft's own directions */
    gRacerTransform.yaw = obj->trans.yaw;
    gRacerTransform.pitch = obj->trans.pitch;
    gRacerTransform.roll = 0;
    gRacerTransform.x = 0.0f;
    gRacerTransform.y = 0.0f;
    gRacerTransform.z = 0.0f;
    gRacerTransform.scale = 1.0f;
    mtxFromTransform(mtx, &gRacerTransform);
    guMtxXFMF(mtx, 0.0f, 0.0f, 1.0f, &racer->backX, &racer->backY, &racer->backZ);
    guMtxXFMF(mtx, 0.0f, 1.0f, 0.0f, &racer->upX, &racer->upY, &racer->upZ);
    guMtxXFMF(mtx, 1.0f, 0.0f, 0.0f, &racer->sideX, &racer->sideY, &racer->sideZ);
    if (racer->holder == NULL) {
        obj->animationId = 0;
        i = racer->steering;
        i >>= 1;
        i = 40 - i;
        if (i < 0) {
            i = 0;
        }
        if (i > 73) {
            i = 73;
        }
        obj->animFrame = i;
    }

    /* How well it accelerates at this speed: a table with one value for each unit */
    accel = racer->forwardSpeed;
    if (accel < 0.0f) {
        accel = -accel;
    }
    if (accel > 12.0f) {
        accel = 12.0f;
    }
    i = accel;
    part = accel - i;
    accel = gRacerStats[i + 1] * part + gRacerStats[i] * (1.0 - part);
    rise = i < 12 ? (gRacerStats[i + 1] - gRacerStats[i]) / accel : 0.0f;
    gRacerGravity *= 0.75;
    fall = obj->velY;
    weight = gRacerGravity * updateRateF;
    if (racer->wheelsDown >= 3) {
        weight = gRacerGravity * 0.5 * updateRateF;
        obj->velY -= gRacerGravity * 0.5 * updateRateF;
    } else {
        obj->velY -= gRacerGravity * updateRateF;
    }
    if (gRacerPlayer != -1 && racer->finished == 0) {
        steer = racer->steering;
    } else {
        steer = gRacerStickX;
    }
    drag = 0.004f;
    obj->velY -= obj->velY * 0.025 * updateRateF;
    if (racer->waterDepth == 0.0f && (racer->wheelsDown == 0 || racer->hopPause != 0)) {
        if (gTickRate != 2) {
            /* here the drag comes after the weight, and takes twice as much of it in a frame */
            obj->velY += weight * 0.025f * updateRateF;
        }
        fall = racerFall(&obj->velY, fall, updateRateF);
    } else if (racer->waterDepth == 0.0f) {
        fall = racerPress(obj->velY - fall, racer->wheelBits);
    } else {
        fall = 0.0f;
    }
    if ((gRacerButtons & BUTTON_B) && gRacerStickY >= -40 && racer->forwardSpeed >= -0.5) {
        drag *= 16.0f;
    }
    amount = (steer << 3) * 2;    /* for a frame of two ticks */
    speed = amount;
    if (gRacerStickY < 0) {
        slide = -gRacerStickY;
        speed = amount * (1.0 + slide / 112.0);
        accel *= 1.0 - slide / 300.0;
    }
    speed *= gRacerHandling;
    racer->heading -= tickSplit((s16) speed);
    if (racer->wheelsDown == 0 && racer->waterDepth == 0.0) {
        if (obj->velY < 0.0f) {
            racer->airState += updateRate;
        }
        if (racer->airState > 25) {
            racer->airState = 25;
        }
    }

    /* What the wheels stand on */
    topSurface = 0;
    slowWheels = 0;
    for (steer = 0; steer < 4; steer++) {
        if (racer->wheelSurfaces[steer] != NO_SURFACE) {
            if (topSurface < racer->wheelSurfaces[steer]) {
                topSurface = racer->wheelSurfaces[steer];
            }
            if (racer->wheelSurfaces[steer] == SURFACE_SLOW) {
                slowWheels++;
            }
        }
    }
    if (racer->playerIndex == 0 && racer->wheelsDown != 0 && topSurface == SURFACE_TALK
        && (gRacerButtonsPressed & BUTTON_Z)) {
        gRacerTalkState = 2;
    }
    if (racer->wheelsDown != 0 || racer->waterDepth > 0.0f) {
        if (racer->airState != 0) {
            if (racer->wheelsDown != 0) {
                if (gRacerCountdown != 100 && racer->playerIndex != -1 && racer->airState >= 6) {
                    soundPlay(174, &racer->landSound);
                    soundSetVolumeOf(174, racer->landSound, (racer->airState << 1) + 50);
                }
            } else if (racer->holder == NULL) {
                racerPlaySound(obj, 175);
                obj->particleFlags |= 0x30;
            }
            amount = racer->airState;
            amount -= 5.0f;
            if (amount > 0.0f && racer->holder == NULL) {
                racer->stretchWanted = 1.0 - amount * 0.02;
            }
            racer->airState = 0;
        }
    }
    accel *= racerStartBoost(obj, racer) * 1.7;
    if (racer->boostTime > 0) {
        if (gRacerCountdown == 0) {
            throttle = 1.0f;
            brake = 0.0f;
            if (accel != 0.0) {
                accel = 2;
                rise = 0.0f;
            }
            racer->boostTime -= updateRate;
        }
    } else {
        racer->boostTime = 0;
    }
    if (gRacerCountdown != 0) {
        accel = 0.0f;
    }
    if (slowWheels != 0) {
        part = ((const f32 *) assetGet(ASSET_STUCK_WHEELS))[slowWheels];
        accel *= part;
        drag /= part;
        racer->magnetTime = 0;
        racer->sideSpeed = 0.0f;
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

    /* The camera's way turns after the way the craft moves, and the craft after that */
    amount = sqrtf(obj->velZ * obj->velZ + obj->velX * obj->velX);
    if (amount > 0.25) {
        hoverCameraAfterWay(obj, racer, amount);
        angle = (0x8000 - racer->cameraYaw) - (racer->heading & 0xFFFF);
        WRAP_ANGLE(angle);
        if (amount > 10.0) {
            amount = 10.0f;
        }
        amount /= 10.0;
        angle *= amount;
        if ((gRacerButtons & BUTTON_A) || (gRacerButtons & BUTTON_R)) {
            angle <<= 1;
        }
        racer->heading += tickSplit(angle * 2 >> 7);
    }
    grip = 1.0f;
    hoverCameraAfterHeading(racer);

    /* The velocity */
    if (racer->airZipperHit == 0) {
        /* The amounts are a frame's. Of those along its way the tick takes the part that brings the
         * speed to the same end on the same curve, of the others half */
        across = racer->forwardSpeed * racer->forwardSpeed;
        if (racer->forwardSpeed < 0.0f) {
            across = -across;
            rise = -rise;
        }
        if (across < 1.0f && !(gRacerButtons & BUTTON_A)) {
            ahead = 1.0f - drag * 8.0f;
        } else {
            ahead = 1.0f - 2.0f * drag * fabsf(racer->forwardSpeed);
        }
        ahead = racerPart(ahead * (1.0f - throttle * accel * rise));
        if (gRacerPlayer == -1 && racer->finished == 0) {
            slide = racer->sideSpeed * 0.25;
            part = slide * 0.35;
            across = part;
            if (part < 0.0) {
                across = -part;
            }
            if (across > 0.2) {
                gRacerButtons |= BUTTON_R;
            }
            across *= ahead;
            obj->velX += racer->backX * across;
            obj->velY += racer->backY * across;
            obj->velZ += racer->backZ * across;
        } else {
            slide = racer->sideSpeed * 0.07;
            if (gRacerButtons & BUTTON_R) {
                slide *= 2;
                if (gRacerStickX > -40 && gRacerStickX < 40) {
                    throttle *= 0.8;
                } else if (racer->sideSpeed > 2.5 || racer->sideSpeed < -2.5) {
                    throttle *= 1.5;
                }
                if (gRacerButtons & BUTTON_B) {
                    slide *= 2;
                }
            }
        }
        slide = tickStep(slide, updateRate);
        obj->velX -= racer->sideX * slide;
        obj->velY -= racer->sideY * slide;
        obj->velZ -= racer->sideZ * slide;
        throttle *= accel;
        throttle *= ahead;
        obj->velX -= racer->backX * throttle;
        obj->velY -= racer->backY * throttle;
        obj->velZ -= racer->backZ * throttle;
        brake *= accel / 2;
        brake *= ahead;
        obj->velX += racer->backX * brake;
        obj->velY += racer->backY * brake;
        obj->velZ += racer->backZ * brake;
        if (racer->wheelsDown != 0 && gRacersBrake == 0 && gRacerCountdown == 0) {
            amount = gRacerGravity * updateRateF * 0.25;
            part = racer->downZ * amount;
            if (gTickRate != 2) {
                part *= 2.0f * ahead;
            }
            amount *= racer->downX;
            obj->velX += racer->backX * part + racer->sideX * amount;
            obj->velY += racer->backY * part + racer->sideY * amount;
            obj->velZ += racer->backZ * part + racer->sideZ * amount;
        }
        across = racer->forwardSpeed * racer->forwardSpeed;
        if (racer->forwardSpeed < 0.0f) {
            across = -across;
        }
        if (across < 1.0f && !(gRacerButtons & BUTTON_A)) {
            slide = racer->forwardSpeed * drag * 8.0f;
        } else {
            slide = across * drag;
        }
        slide *= ahead;
        obj->velX -= racer->backX * slide;
        obj->velY -= racer->backY * slide;
        obj->velZ -= racer->backZ * slide;
        if (racer->magnetTime != 0) {
            obj->velX = gMagnetVelX;
            obj->velZ = gMagnetVelZ;
        }
    }
    racer->slideYaw = 0;
    racer->bodyYaw += racerEase(gRacerTurnYaw - racer->bodyYaw, 2, 4);
    obj->trans.yaw = racer->heading + racer->bodyYaw;
    racer->lean += racerEase(gRacerTurnRoll - racer->lean, 2, 4);
    obj->trans.roll = racer->groundRoll + racer->lean;
    if (racer->bounceTime > 0) {
        racer->bounceTime -= updateRate;
        if (gTickRate != 2 && racer->bounceTime == 0) {
            racer->bounceTime = -1;
        }
    } else if (gTickRate != 2 && racer->bounceTime == -1) {
        racer->bounceTime = -2;     /* an odd time ran a whole frame past 0: two ticks */
    } else {
        racer->bounceTime = 0;
    }

    /* The move: it turns about a point behind its middle */
    offX += racer->backX * 10.0f * lean;
    offZ += racer->backZ * 10.0f * lean;
    if (racer->holder == NULL) {
        slide = obj->velX;
        across = obj->velZ;
        if (racer->bounceTime != 0) {
            slide += tickStep(racer->bouncePushX, updateRate);
            across += tickStep(racer->bouncePushZ, updateRate);
        }
        if (gRacersBrake != 0) {
            if (slide > 0.5 || slide < -0.5) {
                slide *= racerKeep(0.65);
            } else {
                slide = 0.0f;
            }
            if (across > 0.5 || across < -0.5) {
                across *= racerKeep(0.65);
            } else {
                across = 0.0f;
            }
        } else {
            offX += racer->boxPushX * updateRateF;
            offZ += racer->boxPushZ * updateRateF;
        }
        if (objectMove(obj, slide * updateRateF + offX, (obj->velY + fall) * updateRateF, across * updateRateF + offZ)
            && gRacerPlayer != -1) {
            bumped = TRUE;
        }
    } else {
        offX = 0.0f;
        offZ = 0.0f;
        fall = 0.0f;
        racerFollowObject(obj, racer, updateRateF);
    }
    racer->drawLift -= racer->drawLift * 0.125 * updateRateF;
    racer->hoverFall = -obj->velY * 7.0;
    if (racer->hoverFall > 35.0) {
        racer->hoverFall = 35.0f;
    }
    if (racer->hoverFall < 0.0) {
        racer->hoverFall = 0.0f;
    }

    /* Water carries it: waterDepth is how deep it is in */
    speed = 5.0f;
    height = -10000.0f;
    if ((water = surfaceFindWater(obj->trans.y, &height, &normal.x)) != 0) {
        speed = racer->forwardSpeed;
        if (speed < 0.0f) {
            speed = -speed;
        }
        if (speed > 4.0) {
            speed = 4.0f;
        }
        speed *= 0.8;
        amount = obj->trans.y - speed;
        if (amount < height) {
            racer->waterDepth = height - amount;
            racer->floatTime = 5;
        } else {
            racer->waterDepth = 0.0f;
        }
    }
    if (racer->floatTime > 0) {
        racer->floatTime -= gTickWhole;
    } else {
        racer->waterDepth = 0.0f;
    }
    if (racer->floatTime > 0 && obj->trans.y < height + speed) {
        obj->interaction->flags |= 0x10;
    } else {
        obj->interaction->flags &= 0xFFEF;
    }
    height = obj->trans.y - (height + speed);
    if (racer->waterDepth > 0.0) {
        steer = 0;
        if (gRacerButtons & BUTTON_R) {
            steer = gRacerStickX << 1;
        }
        hoverFloat(obj, racer, &normal, water, updateRate, steer, 1.0f);
    }
    if (racer->waterDepth > 0.0) {
        if (gTickRate == 2) {
            obj->trans.y += racer->waterDepth * racer->buoyancy;
        } else {
            fall = -hoverRide(obj, racer, prevY, weight, updateRateF);
        }
        racer->buoyancy += (0.75 - racer->buoyancy) * racerShare(0.125);
    }

    /* The level; then the velocity is what it really moved by */
    steer = racer->bounceTime;
    if (gRacerPlayer == -1 && !bossRaceGet()) {
        racerCollidePoint(obj, racer, updateRate);
    } else {
        racerCollideWheels(obj, racer, updateRate);
    }
    if (steer == 0 && racer->bounceTime != 0) {
        steer = 1;
    }
    racer->bounceTime = steer;
    amount = 1.0f / updateRateF;
    slide = ((obj->trans.x - (prevX + offX)) - gRacerPushX) * amount;
    across = ((obj->trans.z - (prevZ + offZ)) - gRacerPushZ) * amount;
    obj->velX = slide;
    obj->velZ = across;
    obj->velY = (obj->trans.y - prevY) * amount;
    if (racer->wheelsDown == 0) {
        obj->velY -= fall;          /* its speed is without what it fell, or rode up, besides */
    }
    racer->cameraSpeedZoom -= (racer->cameraSpeedZoom + racer->forwardSpeed * 0.05) * racerShare(0.125);
    if (racer->waterDepth > 0.0 && racer->hopPause == 0 && obj->velY > 4.0) {
        obj->velY = 4.0f;
    }

    /* Spray and flames */
    if (obj->header->particleCount >= 9) {
        if ((gRacerButtons & (BUTTON_A | BUTTON_R)) == (BUTTON_A | BUTTON_R)
            && (gRacerStickX < -30 || gRacerStickX > 30)) {
            emitterRaiseOpacity(obj, 8, updateRate << 10, 128);
        } else {
            emitterLowerOpacity(obj, 8, updateRate << 9, 32);
        }
    }
    if (gRacerPlayer >= 0 && racer->waterDepth > 0.0) {
        amount = obj->velX * obj->velX + obj->velY * obj->velY + obj->velZ * obj->velZ;
        if (amount > 16.0f) {
            if (amount < 80.0f) {
                obj->particleFlags |= 0xC;
            }
            if (amount > 28.0f) {
                obj->particleFlags |= 3;
            }
            obj->particleFlags |= 0x40;
        }
    }
    if (gRacerPlayer != -1 && racer->boostTime == 0) {
        flame = assetOwn(ASSET_BOOSTS);
        flame = &flame[racer->racerIndex];
        steer = ((racer->boostKind & 4) >> 2) + 10;
        if (steer > 10) {
            if (flame->state > 0 || flame->size > 0.0) {
                obj->particleFlags |= 1 << steer;
            }
        } else if (flame->state == 2 && flame->size < 0.5) {
            obj->particleFlags |= 1 << steer;
        } else if (flame->state < 2 && flame->size > 0.0f) {
            obj->particleFlags |= 1 << steer;
        }
    }
    if (racer->fullUpdateTime == 0) {
        obj->particleFlags = 0;
    } else {
        obj->velY += 2 * gRacerGravity;
        emittersUpdateRacer(obj, updateRate);
        obj->velY -= 2 * gRacerGravity;
    }

    /* The velocity along its own directions */
    gRacerTransform.yaw = -obj->trans.yaw;
    gRacerTransform.pitch = -obj->trans.pitch;
    gRacerTransform.roll = -obj->trans.roll;
    gRacerTransform.scale = 1.0f;
    gRacerTransform.x = 0.0f;
    gRacerTransform.y = 0.0f;
    gRacerTransform.z = 0.0f;
    mtxFromInverse(mtx, &gRacerTransform);
    guMtxXFMF(mtx, obj->velX, obj->velY, obj->velZ, &racer->sideSpeed, &racer->upSpeed, &racer->forwardSpeed);
    if (racer->wheelsDown == 0 && racer->floatTime == 0) {
        steer = -gRacerStickY;
        angle = ((steer << 6) & 0xFFFF) - (obj->trans.pitch & 0xFFFF);
        WRAP_ANGLE(angle);
        obj->trans.pitch += racerEase(angle, 2, 3);
        i = -(racer->groundRoll & 0xFFFF);
        WRAP_ANGLE(i);
        racer->groundRoll += racerEase(i, updateRate, 4);
    }

    /* The hop. hopPause: the time until the next */
    if (gRacerCountdown != 0) {
        gRacerButtonsPressed &= ~BUTTON_R;
    }
    if (racer->waterDepth != 0.0f || racer->wheelsDown == 4) {
        racer->hopPause = 0;
    }
    if ((gRacerButtonsPressed & BUTTON_R) && (racer->waterDepth > 0.0f || racer->wheelsDown >= 2) && racer->hopPause == 0) {
        if (racer->waterDepth != 0.0f) {
            obj->velY += 4.5;
            if (obj->velY > 5.5) {
                obj->velY = 5.5f;
            }
        } else {
            obj->velY += 3.5;
        }
        amount = obj->velY * 2.0 / gRacerGravity;
        racer->hopPause = (s32) amount + 1;
        if (gTickRate != 2 && racer->waterDepth == 0.0f && racer->wheelsDown >= 3) {
            /* on the ground it weighs half: the console's first frame of a hop was all such, here
             * only its first tick is */
            obj->velY += gRacerGravity * 0.5f * updateRateF;
        }
    }
    if (racer->hopPause > 0) {
        racer->hopPause -= updateRate;
    } else {
        racer->hopPause = 0;
    }
    if (height > 40.0f) {
        racer->buoyancy = 0.11f;
    }
    if (obj->attach != NULL && obj->attach->count == 1) {
        fan = obj->attach->objects[0];
        fan->trans.yaw = gRacerStickX * 20 + 0x4000;
        fan->modelIndex += gTickWhole;
        fan->modelIndex &= 1;
    }
    racerSetCameraMode(obj, racer, 4, updateRateF);
    if (bumped) {
        racerPutAtLastCheckpoint(obj, racer);
        cameraMarkCut(cameraGetActive());
    }
}

/* @implements 0x80048C7C us hoverTakeHit
   WHAT IT DOES: does to a hovercraft what the thing that hit it does: throws it up, stops or slows it
   HOW: by hitKind, the kind of hit, which is then cleared. A racer with bananas is thrown less and
        loses two
   WAITS: no
   entry: the racer; exit: its velocity and the time the effect lasts */
void hoverTakeHit(Object *obj, Racer *racer) {
    s8 bananas;

    if (racer->playerIndex == -1) {
        bananas = 0;
    } else {
        bananas = racer->bananas;
    }
    if (racer->hitKind == 0 || racer->shieldTime > 0) {
        racer->hitKind = 0;
        return;
    }
    if (racer->hitKind != 4) {
        racerDropBananas(obj, racer, 2);
    }
    racerPlayVoice(obj, 450, 8, 129);
    switch (racer->hitKind) {
        case 1:
        case 2:
            racer->tumbling = 1;
            if (bananas == 0) {
                obj->velX = 0.0f;
                obj->velZ = 0.0f;
                obj->velY = 8.0f;
            } else {
                obj->velX *= 0.5;
                obj->velZ *= 0.5;
                obj->velY = 6.0f;
            }
            break;
        case 4:
            racer->squashTime = 60;
            break;
        case 6:
            racer->slowTime = 120;
            obj->velX *= 0.7;
            if (obj->velY > 2.0f) {
                obj->velY = 2.0f;
            }
            obj->velZ *= 0.7;
            break;
        case 5:
            racer->tumbling = 1;
            racer->forwardSpeed = 0.0f;
            obj->velY += 20.5;
            racerPlaySound(obj, 313);
            break;
    }
    racer->hitKind = 0;
}

/* @implements 0x80048E64 us hoverUpdateCamera
   WHAT IT DOES: puts the camera behind a hovercraft
   HOW: a distance and a height by the number of screens and the camera's zoom, more when it speeds
        up and less when it brakes, both followed by an eighth a frame of two ticks; shifted sideways by the slide
   WAITS: no
   entry: the ticks gone by, the racer; exit: the camera's place, angles and block of the level */
void hoverUpdateCamera(f32 updateRateF, Object *obj, Racer *racer) {
    s32 angle;
    s32 value;
    s32 cell;
    s32 views;
    f32 away;
    f32 distance;
    f32 height;
    f32 x;
    f32 z;
    f32 amount;
    f32 sine;
    f32 part;                   /* of the way up it goes each frame */
    f32 brake;
    f32 boost;
    s32 basePitch;

    basePitch = 0x400;
    distance = 165.0f;
    height = 65.0f;
    views = cameraGetLayout();
    if (views == 1) {
        distance = 200.0f;
        height = 51.0f;
        basePitch = 0x280;
    } else if (views > 1) {
        distance = 130.0f;
        height = 50.0f;
    }
    brake = racer->brake;
    boost = racer->cameraSpeedZoom;
    switch (gRacerCamera->zoom) {
        case 1:
            distance += 35.0f;
            break;
        case 2:
            distance -= 35.0f;
            height -= 10.0f;
            break;
        case 3:
            distance -= 53.0f;
            height -= 5.0f;
            boost *= 0.25;
            brake = 0.0f;
            break;
    }
    if (racer->objectWheelBits == 0) {
        value = obj->trans.pitch;
        if (value > 0) {
            value -= 1564;
            if (value < 0) {
                value = 0;
            }
            value >>= 1;
        } else {
            value += 1564;
            if (value > 0) {
                value = 0;
            }
        }
        value = basePitch - value;
        angle = value - (gRacerCamera->trans.pitch & 0xFFFF);
        WRAP_ANGLE(angle);
        gRacerCamera->trans.pitch += racerEase(angle, updateRateF, 4);
    }
    if (racer->forwardSpeed < 0.0) {
        amount = -(racer->forwardSpeed * brake) * 6.0f;
        if (amount > 65.0) {
            amount = 65.0f;
        }
        distance -= amount;
    }
    distance += boost * 30.0f;
    if (gRacerCountdown == 0) {
        if (racer->boostTime > 36) {
            distance = -30.0f;
        } else if (racer->boostTime > 0) {
            distance = 180.0f;
        }
    }
    if (gRacerCountdown > 80) {
        gRacerCamera->distance = distance;
        gRacerCamera->height = height;
    }
    gRacerCamera->distance += (distance - gRacerCamera->distance) * racerShare(0.125);
    gRacerCamera->height += (height - gRacerCamera->height) * racerShare(0.125);
    sine = mathSinf(gRacerCamera->trans.pitch - basePitch);
    away = mathCosf(gRacerCamera->trans.pitch - basePitch);
    height = gRacerCamera->distance * sine + gRacerCamera->height * away;
    x = mathSinf(0x8000 - racer->cameraYaw) * gRacerCamera->distance;
    z = mathCosf(0x8000 - racer->cameraYaw) * gRacerCamera->distance;
    amount = 1.0 - gCameraFlight / 10240.0f;
    x -= racer->backX * 10.0f * amount;
    z -= racer->backZ * 10.0f * amount;
    amount = racer->sideSpeed * 2;
    racer->cameraSwing -= (racer->cameraSwing - amount) * racerShare(0.25);
    amount = mathSinf(racer->cameraYaw + 0x4000) * racer->cameraSwing;
    gRacerCamera->trans.x = obj->trans.x + x + amount;
    amount = gRacerCamera->trans.y - (obj->trans.y + height);
    if (amount > 0.0f) {
        amount *= racerShare(0.5);
    } else {
        part = 0.25f;
        if (gHoverCameraRisesFast == 1) {
            part = 0.5f;
        }
        if (racer->boostTime != 0) {
            part *= 2.0f;
        }
        amount *= racerShare(part);
    }
    gRacerCamera->trans.y -= amount;
    gRacerCamera->trans.roll = 0;
    if (gRacerCountdown != 0) {
        gRacerCamera->trans.y = obj->trans.y + height;
    }
    gRacerCamera->trans.z = obj->trans.z + z;
    gRacerCamera->trans.yaw = racer->cameraYaw;
    cell = blockAt(gRacerCamera->trans.x, gRacerCamera->trans.y, gRacerCamera->trans.z);
    if (cell != -1) {
        gRacerCamera->cell = cell;
    }
}

/* @draft 0x800494E0 us hoverFloat
   WHAT IT DOES: lets a craft lie on water: turns its roll and pitch to the surface, slides it down
   HOW: turns the surface's direction into the craft's own; a sixteenth of the way a tick. Surface 14
        does not slide it and tips it less the faster it goes
   WAITS: no
   entry: the racer, the surface's direction and kind, the ticks gone by, how much it leans into a
          turn, how strongly it slides; exit: its place, pitch and groundRoll; the direction turned; returns
   how much of the tilt it takes over, 0 to 1 */
f32 hoverFloat(Object *obj, Racer *racer, Vec3f *normal, s8 surface, s32 updateRate, s32 steer, f32 slide) {
    MtxF mtx;
    f32 tip;
    f32 rate;
    s32 pitch;
    s32 angle;

    rate = updateRate;
    if (surface == SURFACE_WATER_BLOCK) {
        tip = racer->forwardSpeed;
        if (tip < 0.0f) {
            tip = -tip;
        }
        tip = 1.0 - tip * 0.16666666666666666;
        if (tip < 0.0f) {
            tip = 0.0f;
        }
    } else {
        obj->trans.x += normal->x * rate * slide;
        obj->trans.z += normal->z * rate * slide;
        tip = 1.0f;
    }
    gRacerTransform.yaw = -obj->trans.yaw;
    gRacerTransform.pitch = 0;
    gRacerTransform.roll = 0;
    gRacerTransform.x = 0.0f;
    gRacerTransform.y = 0.0f;
    gRacerTransform.z = 0.0f;
    gRacerTransform.scale = 1.0f;
    mtxFromInverse(mtx, &gRacerTransform);
    guMtxXFMF(mtx, normal->x, normal->y, normal->z, &normal->x, &normal->y, &normal->z);
    angle = (((s32) ((f32) -(s16) mathAtan2f(normal->x, normal->y) * tip) - (steer << 6)) & 0xFFFF)
            - (racer->groundRoll & 0xFFFF);
    WRAP_ANGLE(angle);
    racer->groundRoll += racerEase(angle, updateRate, 4);
    pitch = (s32) ((f32) (s16) mathAtan2f(normal->z, normal->y) * tip) + (-gRacerStickY << 5) + 960;
    angle = (pitch & 0xFFFF) - (obj->trans.pitch & 0xFFFF);
    WRAP_ANGLE(angle);
    obj->trans.pitch += racerEase(angle, updateRate, 4);
    return tip;
}
