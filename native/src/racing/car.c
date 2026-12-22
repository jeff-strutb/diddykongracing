/* car.c: vehicle kind 0, the car: its drive on the ground and in the air, skids, spins and hits, the
 * driver's animations, the wheels, and the simpler car of a racer the computer drives.
 * A car moves along its own axes: forwardSpeed is the speed backwards (forward is negative), sideSpeed
 * the speed sideways, throttle the throttle and brake the brake, both 0 to 1.
 */
#include "assets.h"
#include "level.h"
#include "gamestate.h"
#include "racercar.h"
#include "racerinput.h"
#include "racertick.h"

extern f32 gSurfaceDrag[19];
extern f32 gSurfaceGrip[19];
extern s32 gSurfaceSlide[19];
extern s32 gSurfaceSounds[19];
extern u16 gSurfaceLandSounds[20];
extern s32 gSurfaceSkidParticles[19];
extern s32 gSurfaceDriveParticles[19];
extern s8 gSurfaceShake[32];
extern Vec3f gRacerWaterNormal;
extern s8 gRacerInWater;
extern s8 gRacerSurface;

/* WHAT IT DOES: the speed upwards of a car that is thrown out of the water
   HOW: the console moved it by that speed for two ticks before it began to fall. The second tick's
   weight and drag (carFly) are put on top here
   WAITS: no
   entry: the speed; exit: that for the step the game runs at */
static f32 carThrowSpeed(f32 speed) {
    return gTickRate == 2 ? speed : (speed + 0.45f) / (1.0f - 0.025f);
}

/* WHAT IT DOES: what the thrust leaves of a speed's way to its end value in a frame
   HOW: the thrust grows with the speed by rise for each unit; ahead that takes the speed on, away
   from where it was
   WAITS: no
   entry: the racer, the thrust's rise at full throttle; exit: the factor */
static f32 carThrustKeep(Racer *racer, f32 rise) {
    rise *= racer->throttle;
    return racer->forwardSpeed <= 0.0f ? 1.0f + rise : 1.0f - rise;
}

/* carFollowMove
   WHAT IT DOES: brings a car's speeds to within half a unit of those it was found to have moved with
   HOW: those are turned by the car's pitch and roll, so on a slope a part of the speed is lost in every
        step. At 60 ticks half of that part goes, what a wall takes goes whole
   entry: the racer, its move in the world, and turned into its own directions; exit: its speeds */
static void carFollowMove(Racer *racer, f32 dx, f32 dz, f32 sideways, f32 ahead) {
    f32 up;
    f32 levelSideways;
    f32 levelAhead;
    MtxF mtx;

    levelSideways = sideways;
    levelAhead = ahead;
    if (gTickRate != 2) {
        gRacerTransform.pitch = 0;
        gRacerTransform.roll = 0;
        mtxFromInverse(mtx, &gRacerTransform);
        guMtxXFMF(mtx, dx, 0.0f, dz, &levelSideways, &up, &levelAhead);
    }
    racer->forwardSpeed = racerFollow(racer->forwardSpeed, ahead, levelAhead);
    racer->sideSpeed = racerFollow(racer->sideSpeed, sideways, levelSideways);
}

/* @implements 0x8004F7F4 us carUpdate
   WHAT IT DOES: a player's car for one tick: skid, drive or fly, geyser of water, move, collide,
                 and the speeds that came out of it
   HOW: turns the speeds along the car's axes into the world's, moves, collides by the four
        wheels, then turns what was really covered back and takes the lost part off the speeds
   WAITS: no
   entry: ticks, ticks as a float, object, racer; exit: object and racer */
void carUpdate(s32 updateRate, f32 updateRateF, Object *obj, Racer *racer) {
    f32 temp;
    f32 dx;
    f32 dz;
    f32 dy;
    f32 sideways;
    f32 prevX;
    f32 prevY;
    f32 prevZ;
    MtxF mtx;
    s32 angle;
    LevelHeader *level;
    const BoostEffect *boost;
    s8 finished;
    f32 fall;                   /* what a tick falls on top of its speed */

    finished = FALSE;
    if (racer->bounceTime != 0) {
        gRacerButtons &= ~PAD_A;
    }
    if (gRacerPlayer == COMPUTER || racer->finished != 0) {
        carUpdateComputer(obj, racer, updateRate, updateRateF);
        return;
    }
    if (racer->trickState != 0) {
        gRacerButtonsPressed &= ~(PAD_Z | PAD_R);
        if (gTickWhole) {
            if (racer->trickState > 0) {
                racer->trickState -= 4;
            } else {
                racer->trickState += 4;
            }
        }
    }
    if ((gRacerButtons & PAD_B) && racer->slideSide != 0) {
        angle = racer->slideSide * 3640;
    } else {
        angle = 0;
    }
    if (racer->boxEffect == 0) {
        obj->particleFlags |= 0x400;
    }
    racerEaseAngles(racer, updateRate, 0, 0, angle);
    carUpdateWheels(obj, racer, updateRateF);
    racerUpdateGaze(obj, racer, updateRate);
    gRacerSurfaceSound = 0;
    gRacerTurnYaw = 0;
    gRacerTurnRoll = 0;
    prevX = obj->trans.x;
    prevY = obj->trans.y;
    prevZ = obj->trans.z;
    if (racer->slideSide != 0) {
        if (racer->slideSide < 0 && gRacerStickX > 25) {
            racer->counterSteerTime += updateRate;
            if (racer->counterSteerTime < 0) {
                racer->counterSteerTime = 0;
            }
        } else if (racer->slideSide > 0 && gRacerStickX < -25) {
            racer->counterSteerTime -= updateRate;
            if (racer->counterSteerTime > 0) {
                racer->counterSteerTime = 0;
            }
        } else {
            racer->counterSteerTime = 0;
        }
        dx = racer->counterSteerTime;
        if (dx < 0.0f) {
            dx = -dx;
        }
        if (dx > 80.0f) {
            racerPlaySound(obj, 28);
            racer->spins = -racer->slideSide;
            racer->slideSide = 0;
        }
        if (gRacerStickX > 50) {
            gRacerStickX = 50;
        }
        if (gRacerStickX < -50) {
            gRacerStickX = -50;
        }
        if ((gRacerStickX > 0 && racer->slideSide > 0) || (gRacerStickX < 0 && racer->slideSide < 0)) {
            gRacerStickX >>= 2;
        }
        gRacerStickX += racer->slideSide * 60;
    } else {
        racer->counterSteerTime = 0;
    }
    racerFollowStick(racer, 0, updateRateF);
    racerSetAxes(obj, racer);
    racerUpdateGravity(obj, racer);
    racerUpdatePedals(racer);
    racerUseItem(obj, racer, updateRate);
    carTakeHit(obj, racer, updateRate);
    fall = obj->velY;
    if (racer->spins != 0) {
        carSpin(obj, racer, updateRate, updateRateF);
    } else if (racer->wheelsDown > 0) {
        carDrive(obj, racer, updateRate, updateRateF);
    } else {
        carFly(obj, racer, updateRate, updateRateF);
    }
    if (racer->waterDepth != 0.0f) {
        fall = 0.0f;
    } else if (racer->wheelsDown == 0) {
        fall = racerFall(&obj->velY, fall, updateRateF);
    } else {
        fall = racerPress(obj->velY - fall, racer->wheelBits);
    }
    if (racer->unusedCarSound != NULL) {
        soundStop(racer->unusedCarSound);
        racer->unusedCarSound = NULL;
    }
    if (racer->waterDepth != 0.0f && racer->vehicleBefore != 11) {
        dx = racer->waterDepth - 10.0;
        obj->velY += dx * 0.065 * updateRateF;
    }
    level = levelGetHeader();
    if ((racer->waterDepth != 0.0 && level->waterThrowsCars != 0) || gRacerSurface == 10) {
        if (racer->thrownBack != 0) {
            racer->wayLeft -= 0.3;
        } else {
            racer->wayLeft -= 0.1;
        }
        racerPathPoint(obj, racer, &dx, &dy, &dz);
        if (racer->thrownBack != 0) {
            racer->wayLeft += 0.3;
        } else {
            racer->wayLeft += 0.1;
        }
        dx -= obj->trans.x;
        dz -= obj->trans.z;
        dy = sqrtf(dx * dx + dz * dz);
        dx /= dy;
        dz /= dy;
        obj->velX = dx * 4.0f;
        obj->velZ = dz * 4.0f;
        obj->velY = carThrowSpeed(9.5f);
        fall = 0.0f;
        racer->thrownBack = 1;
    } else if (racer->wheelsDown >= 3) {
        racer->thrownBack = 0;
    }
    if (racer->holder == NULL) {
        carUpdateAnimation(obj, racer, updateRate);
    }
    angle = gRacerTurnYaw - (racer->bodyYaw & 0xFFFF);
    WRAP_ANGLE(angle)
    angle = racerReach(angle, 2);
    if (angle > 750) {
        angle = 750;
    }
    if (angle < -750) {
        angle = -750;
    }
    racer->bodyYaw += angle * updateRate;
    obj->trans.yaw = racer->heading + racer->bodyYaw;
    racer->lean += racerEase(gRacerTurnRoll - racer->lean, updateRate, 4);
    obj->trans.roll = racer->groundRoll + racer->lean;
    if (gRacerSurfaceSound) {
        if (gRacerPlayer != COMPUTER && gRacerSurfaceSound != 268) {
            soundPlayAt(gRacerSurfaceSound, obj->trans.x, obj->trans.y, obj->trans.z, &racer->landSound);
            soundSetVolumeOf(gRacerSurfaceSound, racer->landSound, gRacerSurfaceVolume);
        }
        racer->stretchWanted = 1.0 - (f32) (gRacerSurfaceVolume - 40) * 0.004;
        racer->airState = 0;
    }
    if (racer->thrownBack == 0) {
        gRacerTransform.yaw = racer->heading + racer->slideYaw;
        gRacerTransform.pitch = 0;
        gRacerTransform.roll = 0;
        gRacerTransform.x = 0.0f;
        gRacerTransform.y = 0.0f;
        gRacerTransform.z = 0.0f;
        gRacerTransform.scale = 1.0f;
        mtxFromInverse(mtx, &gRacerTransform);
        guMtxXFMF(mtx, racer->sideSpeed, 0.0f, racer->forwardSpeed, &obj->velX, &temp, &obj->velZ);
    }
    if (racer->magnetTime != 0) {
        obj->velX = gMagnetVelX;
        obj->velZ = gMagnetVelZ;
    }
    if (racer->holder == NULL) {
        dx = obj->velX;
        dz = obj->velZ;
        if (racer->bounceTime != 0) {
            dx += racer->bouncePushX;
            dz += racer->bouncePushZ;
        }
        if (gRacersBrake != 0) {
            dx *= racerKeep(0.65);
            dz *= racerKeep(0.65);
            if (racer->forwardSpeed < -0.5 || racer->forwardSpeed > 0.5) {
                racer->forwardSpeed *= racerKeep(0.65);
            } else {
                racer->forwardSpeed = 0.0f;
            }
            if (racer->sideSpeed < -0.5 || racer->sideSpeed > 0.5) {
                racer->sideSpeed *= racerKeep(0.65);
            } else {
                racer->sideSpeed = 0.0f;
            }
        } else {
            dx += racer->boxPushX;
            dz += racer->boxPushZ;
        }
        if (objectMove(obj, dx * updateRateF, (obj->velY + fall) * updateRateF, dz * updateRateF) && gRacerPlayer != COMPUTER) {
            finished = TRUE;
        }
    } else {
        fall = 0.0f;
        racerFollowObject(obj, racer, updateRateF);
    }
    if (gRacerPlayer == COMPUTER) {
        racerCollidePoint(obj, racer, updateRate);
    } else {
        racerCollideWheels(obj, racer, updateRate);
    }
    temp = 1.0f / updateRateF;
    dx = ((obj->trans.x - prevX) - gRacerPushX) * temp - racer->boxPushX;
    obj->velY = (obj->trans.y - prevY) * temp;
    if (racer->wheelsDown == 0) {
        obj->velY -= fall;
    }
    dz = ((obj->trans.z - prevZ) - gRacerPushZ) * temp - racer->boxPushZ;
    gRacerTransform.yaw = -(racer->heading + racer->slideYaw);
    gRacerTransform.pitch = -obj->trans.pitch;
    gRacerTransform.roll = -obj->trans.roll;
    gRacerTransform.x = 0.0f;
    gRacerTransform.y = 0.0f;
    gRacerTransform.z = 0.0f;
    gRacerTransform.scale = 1.0f;
    mtxFromInverse(mtx, &gRacerTransform);
    guMtxXFMF(mtx, dx, 0.0f, dz, &sideways, &temp, &dy);
    if (racer->bounceTime != 0) {
        racer->bounceTime -= updateRate;
        if (racer->bounceTime < 0) {
            racer->bounceTime = 0;
        }
    } else {
        carFollowMove(racer, dx, dz, sideways, dy);
    }
    if (racer->boostTime == 0 && gRacerViews < 2) {
        boost = assetOwn(ASSET_BOOSTS);
        boost = &boost[racer->racerIndex];
        angle = ((racer->boostKind & 4) >> 2) + 16;
        if (angle > 16) {
            if (boost->state > 0 || boost->size > 0.0) {
                obj->particleFlags |= 1 << angle;
            }
        } else if (boost->state == 2 && boost->size < 0.5) {
            obj->particleFlags |= 1 << angle;
        } else if (boost->state < 2 && boost->size > 0.0f) {
            obj->particleFlags |= 1 << angle;
        }
    }
    if (gRacerPlayer != COMPUTER && gRacerViews < 2) {
        if (racer->waterDepth > 14.0f) {
            if (randomRange(0, 1)) {
                obj->particleFlags |= 0x300000;
            }
        } else if (racer->waterDepth < 6.0f && racer->forwardSpeed > -3.0 && racer->forwardSpeed < 0.5) {
            if (randomRange(0, 1)) {
                obj->particleFlags |= 0xC0000;
            }
        }
    }
    if (racer->vehicle < 5) {
        emittersUpdateRacer(obj, updateRate);
    }
    racerSetCameraMode(obj, racer, 0, updateRateF);
    if (gRacerViews == 1 && racer->forwardSpeed > -3.0 && gameStateGet()->level != 37) {
        trackSetBatchFlags(1);
    }
    if (finished) {
        racerPutAtLastCheckpoint(obj, racer);
        cameraMarkCut(cameraGetActive());
    }
}

/* @implements 0x80050754 us racerFollowObject
   WHAT IT DOES: puts a racer on the object that holds it (holder) with that object's angles
   HOW: moves it there; its own speeds end
   WAITS: no
   entry: object, racer, ticks; exit: object and racer */
void racerFollowObject(Object *obj, Racer *racer, f32 updateRateF) {
    f32 dx;
    f32 dy;
    f32 dz;

    obj->animationId = 0;
    obj->animFrame = 40;
    dx = racer->holder->trans.x - obj->trans.x;
    dy = racer->holder->trans.y - obj->trans.y;
    dz = racer->holder->trans.z - obj->trans.z;
    objectMove(obj, dx, dy, dz);
    obj->trans.yaw = racer->holder->trans.yaw;
    obj->trans.pitch = racer->holder->trans.pitch;
    obj->trans.roll = racer->holder->trans.roll;
    racer->groundRoll = obj->trans.roll;
    racer->heading = obj->trans.yaw;
    obj->velX = dx / updateRateF;
    obj->velY = dy / updateRateF;
    obj->velZ = dz / updateRateF;
    racer->forwardSpeed = 0.0f;
    racer->sideSpeed = 0.0f;
    racer->animationState = 0;
}

/* @implements 0x80050850 us racerEaseAngles
   WHAT IT DOES: turns the three angles drawYaw, 162 and 164 towards the ones given
   HOW: the shorter way, at most 0x600 for each tick; not while tumbling is set
   WAITS: no
   entry: racer, ticks, the three angles; exit: the racer */
void racerEaseAngles(Racer *racer, s32 updateRate, s16 yaw, s16 pitch, s16 roll) {
    s32 delta;
    s32 limit;

    if (racer->tumbling == 0) {
        racer->drawPitchWanted = pitch;
        delta = yaw - (racer->drawYaw & 0xFFFF);
        WRAP_ANGLE(delta)
        if (delta > 0) {
            limit = updateRate * 0x600;
            if (delta > limit) {
                delta = limit;
            }
            racer->drawYaw += delta;
        } else if (delta < 0) {
            limit = -(updateRate * 0x600);
            if (delta < limit) {
                delta = limit;
            }
            racer->drawYaw += delta;
        }
        delta = pitch - (racer->drawPitch & 0xFFFF);
        WRAP_ANGLE(delta)
        if (delta > 0) {
            limit = updateRate * 0x600;
            if (delta > limit) {
                delta = limit;
            }
            racer->drawPitch += delta;
        } else if (delta < 0) {
            limit = -(updateRate * 0x600);
            if (delta < limit) {
                delta = limit;
            }
            racer->drawPitch += delta;
        }
        delta = roll - (racer->drawRoll & 0xFFFF);
        WRAP_ANGLE(delta)
        if (delta > 0) {
            limit = updateRate * 0x600;
            if (delta > limit) {
                delta = limit;
            }
            racer->drawRoll += delta;
        } else if (delta < 0) {
            limit = -(updateRate * 0x600);
            if (delta < limit) {
                delta = limit;
            }
            racer->drawRoll += delta;
        }
    }
}

/* @implements 0x80050A28 us carDrive
   WHAT IT DOES: a player's car with a wheel on the ground: steering, slides, turns on the spot,
                 grip and drag of what is under the wheels, throttle, brake, sounds and dust
   HOW: the drag and grip are the means of the wheels' surfaces; the top speed comes from a table
        by speed with the character's numbers
   WAITS: no
   BUG: the test for surface 4 at the start reads the variable after the surface's sound was put
        in it, so it never holds
   entry: object, racer, ticks, ticks as a float; exit: object and racer */
void carDrive(Object *obj, Racer *racer, s32 updateRate, f32 updateRateF) {
    s32 temp;
    s32 i;
    s32 stick;
    s32 slides;
    s32 surface;
    s32 skidding;
    Object *wheel;
    s32 smoke;
    s8 stuckWheels;
    f32 dragSpeed;
    f32 scale;
    f32 count;                  /* the wheels on something, later sizes */
    f32 drag;
    f32 grip;
    f32 brake;
    f32 gravity;
    f32 drive;
    f32 speed;
    const f32 *table;
    f32 push;                   /* what the steering adds to the sideways speed */
    f32 keep;                   /* what a frame leaves of a speed's way to its end value */
    f32 before;

    smoke = FALSE;
    dragSpeed = racer->forwardSpeed * racer->forwardSpeed;
    if (racer->forwardSpeed < 0.0f) {
        dragSpeed = -dragSpeed;
    }
    racer->boxPushX = 0.0f;
    racer->boxPushZ = 0.0f;
    if (gCameraFlight == 0) {
        scale = (f32) gSurfaceShake[racer->frameCount & 0x1F] * 0.024999999999999998;
        racer->drawX = -racer->downX * scale;
        racer->drawY = -racer->downY * scale;
        racer->drawZ = -racer->downZ * scale;
        if (obj->attach != NULL) {
            for (i = 0; i < obj->attach->count; i++) {
                scale = 1.0f / obj->trans.scale;
                wheel = obj->attach->objects[i];
                wheel->trans.x = -racer->drawX * scale;
                wheel->trans.y = -racer->drawY * scale;
                wheel->trans.z = -racer->drawZ * scale;
            }
        }
    } else {
        racer->drawX = 0.0f;
        racer->drawY = 0.0f;
        racer->drawZ = 0.0f;
    }
    if (racer->forwardSpeed > -0.5) {
        if (gRacerButtons & PAD_A) {
            racer->hopPause = 60;
        } else {
            racer->hopPause = 0;
        }
    } else if (!(gRacerButtons & PAD_A)) {
        racer->hopPause = 0;
    }
    if (racer->hopPause > 0) {
        racer->hopPause -= updateRate;
    } else {
        racer->hopPause = 0;
    }
    skidding = FALSE;
    if (racer->brake > 0.4) {
        if (racer->forwardSpeed < -2.0 && racer->finished == 0) {
            rumbleStart(racer->playerIndex, 1);
        }
        skidding = TRUE;
        if (gRacerPlayer >= 0) {
            if (gRacerViews < 3) {
                if (racer->slideSide > 0) {
                    obj->particleFlags |= 0x1400;
                } else if (racer->slideSide < 0) {
                    obj->particleFlags |= 0x2800;
                } else {
                    obj->particleFlags |= 0x3000;
                }
            } else {
                smoke = TRUE;
            }
        }
        if ((racer->frameCount & 7) < 2 && gTickWhole) {
            racer->stickShake = randomRange(-25, 25);
        }
        gRacerStickX += racer->stickShake;
    }
    if (racer->turnRoundSide == 0 && racer->forwardSpeed > 2.0 && (gRacerButtons & PAD_R) && (gRacerStickX > 50 || gRacerStickX < -50)) {
        if (gRacerStickX > 0) {
            racer->turnRoundSide = 1;
        } else {
            racer->turnRoundSide = -1;
        }
    }
    if (racer->turnRoundSide != 0) {
        gRacerButtons &= ~PAD_A;
        gRacerButtons |= PAD_B;
        gRacerStickY = -70;
        skidding = TRUE;
        if (gRacerViews < 3) {
            obj->particleFlags |= 0x3C00;
        } else {
            smoke = TRUE;
        }
        i = racer->bodyYaw;
        racer->bodyYaw += updateRate * 0x600 * racer->turnRoundSide;
        if (racer->turnRoundSide > 0) {
            if (racer->bodyYaw < 0 && i >= 0) {
                racer->turnRoundSide = 0;
                racer->bodyYaw = 0x7FFF;
            }
        } else {
            if (racer->bodyYaw > 0 && i <= 0) {
                racer->turnRoundSide = 0;
                racer->bodyYaw = -0x8000;
            }
        }
        if (racer->turnRoundSide == 0) {
            racer->cameraYawLag = racer->bodyYaw;
            racer->heading += racer->bodyYaw;
            racer->bodyYaw = 0;
            racer->forwardSpeed = -racer->forwardSpeed;
        }
    }
    if (racer->slideSide != 0 && gRacerPlayer >= 0) {
        if (gRacerViews < 3) {
            if (racer->slideSide > 0) {
                obj->particleFlags |= 0x1400;
            } else {
                obj->particleFlags |= 0x2800;
            }
        } else {
            smoke = TRUE;
        }
    }
    if (racer->slideSide == 0 && (gRacerButtons & PAD_R) && racer->forwardSpeed < -3.0 && (gRacerStickX > 15 || gRacerStickX < -15)) {
        if (gRacerStickX < 0) {
            racer->slideSide = -1;
        }
        if (gRacerStickX > 0) {
            racer->slideSide = 1;
        }
    }
    if (racer->forwardSpeed > -2.0) {
        racer->slideSide = 0;
    }
    drive = racerStartBoost(obj, racer);
    if ((gRacerButtons & PAD_R) && racer->slideSide != 0) {
        drive *= 1.1;
        temp = (gRacerStickX >> 1) + racer->slideSide * 30;
        if (temp > 75) {
            temp = 75;
        }
        if (temp < -75) {
            temp = -75;
        }
    } else {
        racer->slideSide = 0;
    }
    racer->slideYaw -= racerEase(racer->slideYaw - (racer->slideSide << 13), updateRate, 4);
    if (racer->bodyYaw > 0x1800 || racer->bodyYaw < -0x1800 || racer->slideSide != 0 || racer->turnRoundSide != 0 || racer->hopPause != 0) {
        skidding = TRUE;
        if (racer->hopPause != 0 && racer->finished == 0) {
            rumbleStart(racer->playerIndex, 0);
        }
        if (racer->bodyYaw < 0) {
            obj->particleFlags |= 0x1400;
        } else {
            obj->particleFlags |= 0x2800;
        }
        if (racer->slideSide != 0 || racer->turnRoundSide != 0 || racer->hopPause != 0) {
            if (racer->skidSound == NULL) {
                soundPlayAt(1, obj->trans.x, obj->trans.y, obj->trans.z, &racer->skidSound);
            } else {
                soundSetReverbAt(racer->skidSound, obj->trans.x, obj->trans.y, obj->trans.z);
            }
            if (racer->unusedSkidSound != NULL) {
                soundStop(racer->unusedSkidSound);
            }
        } else if (racer->skidSound != NULL) {
            soundStop(racer->skidSound);
        }
    } else {
        if (racer->skidSound != NULL) {
            soundStop(racer->skidSound);
        }
        if (racer->unusedSkidSound != NULL) {
            soundStop(racer->unusedSkidSound);
        }
    }
    stick = racer->steering;
    i = 6;
    if (gRacerButtons & PAD_B) {
        i = 12;
    }
    if ((gRacerButtons & PAD_B) && racer->slideSide != 0) {
        i = 18;
    }
    temp = 0;
    if (racer->forwardSpeed < -0.3) {
        temp = stick * i;
    }
    if (racer->forwardSpeed > 0.3) {
        temp = -stick * i;
    }
    temp = temp * gRacerHandling;
    racer->heading -= tickSplit(temp) & 0xFFFF;
    carTurnBody(racer);
    if (racer->forwardSpeed < -4.0) {
        if (gRacerTurnYaw > 0x1400 || (racer->slideSide != 0 && gRacerTurnYaw > 0)) {
            i = racer->frameCount & 7;
            if (i >= 4) {
                i = 7 - i;
            }
            gRacerTurnYaw += i * 400;
        } else if (gRacerTurnYaw < -0x1400 || (racer->slideSide != 0 && gRacerTurnYaw < 0)) {
            i = racer->frameCount & 7;
            if (i >= 4) {
                i = 7 - i;
            }
            gRacerTurnYaw -= i * 400;
        }
    }
    drag = 0.0f;
    surface = 0;
    grip = 0.0f;
    count = 0.0f;
    slides = 0;
    stuckWheels = 0;
    for (i = 0; i < 4; i++) {
        if (racer->wheelSurfaces[i] != NO_SURFACE) {
            if (menuActiveCodes() & 0x800000) {
                drag += gSurfaceDrag[0];
            } else {
                drag += gSurfaceDrag[racer->wheelSurfaces[i]];
            }
            grip += gSurfaceGrip[racer->wheelSurfaces[i]];
            slides += gSurfaceSlide[racer->wheelSurfaces[i]];
            if (surface < racer->wheelSurfaces[i]) {
                surface = racer->wheelSurfaces[i];
            }
            if (racer->wheelSurfaces[i] == 4) {
                stuckWheels++;
            }
            count += 1.0f;
        }
    }
    if (count > 1.0f) {
        drag /= count;
        grip /= count;
    }
    if (racer->playerIndex == 0 && racer->wheelsDown != 0 && surface == 12 && (gRacerButtonsPressed & PAD_Z)) {
        gRacerTalkState = 2;
    }
    if (racer->waterDepth != 0.0) {
        drag = 0.02f;
        grip = 0.0f;
    }
    if (surface == 2 && racer->forwardSpeed < -2.0 && racer->finished == 0) {
        rumbleStart(racer->playerIndex, 0);
    }
    table = assetGet(ASSET_BACKING_TURN);
    push = 0.0f;
    keep = 1.0f;
    if (gRacerPlayer != COMPUTER && !(racer->forwardSpeed > -2.0) && racer->slideSide == 0 && racer->finished == 0) {
        push = racer->forwardSpeed * gRacerStickX / table[racer->characterId];
        if (racer->playerIndex == COMPUTER) {
            keep = 0.9f;
        }
    }
    if (racer->forwardSpeed > -3.0) {
        scale = -(racer->forwardSpeed + 2.0);
        if (scale < 0.0) {
            scale = 0.0f;
        }
        gRacerTurnYaw *= scale;
        grip = (1.0 - scale) * 0.7 + grip * scale;
    }
    scale = mathCosf(racer->groundRoll);
    count = scale;
    if (scale < 0.0f) {
        count = -scale;
    }
    if (gTickRate == 2) {
        racer->sideSpeed += push;
        if (keep != 1.0f) {
            racer->sideSpeed *= 0.9;
        }
        racer->sideSpeed *= grip;
        racer->sideSpeed *= count;
    } else {
        racer->sideSpeed = racerPushed(racer->sideSpeed, push, keep * grip * count);
    }
    gRacerSurface = surface;
    if (stuckWheels != 0) {
        table = assetGet(ASSET_STUCK_WHEELS);
        drive *= table[stuckWheels];
        racer->magnetTime = 0;
        racer->sideSpeed = 0.0f;
    } else if (surface == 10) {
        racer->eventFlags |= 4;
        racerPlaySound(obj, 312);
    }
    if (racer->boostTime == 0 && surface == 3) {
        racer->boostTime = racerTicks(45);
        racer->boostKind = 2;
        racerPlaySound(obj, 263);
        racerPlayVoice(obj, 354, 8, 130);
        if (racer->finished == 0) {
            rumbleStart(racer->playerIndex, 8);
        }
    }

    /* The speed ahead. From here to the slope's pull it is worked out for a whole frame of the
     * console's; then a tick takes its part of what that changed */
    before = racer->forwardSpeed;
    if (dragSpeed < 1.0f && !(gRacerButtons & PAD_A)) {
        racer->forwardSpeed -= racer->forwardSpeed * drag * 8.0f;
        keep = 1.0f - drag * 8.0f;
    } else {
        racer->forwardSpeed -= dragSpeed * drag;
        keep = 1.0f - 2.0f * drag * fabsf(before);
    }
    if (skidding) {
        if (racer->skidFrames < 16) {
            racer->skidFrames += gTickWhole;
        }
    } else {
        racer->skidFrames = 0;
    }
    if (cameraGetLayout() < 2) {
        if ((skidding && racer->forwardSpeed < -2.0) || smoke || racer->hopPause != 0) {
            if (racer->wheelSurfaces[2] < NO_SURFACE) {
                obj->particleFlags |= gSurfaceSkidParticles[racer->wheelSurfaces[2]];
            }
            if (racer->wheelSurfaces[3] < NO_SURFACE) {
                obj->particleFlags |= gSurfaceSkidParticles[racer->wheelSurfaces[3]] << 1;
            }
        }
        if (racer->forwardSpeed < -2.0) {
            if (racer->wheelSurfaces[2] < NO_SURFACE) {
                obj->particleFlags |= gSurfaceDriveParticles[racer->wheelSurfaces[2]];
            }
            if (racer->wheelSurfaces[3] < NO_SURFACE) {
                obj->particleFlags |= gSurfaceDriveParticles[racer->wheelSurfaces[3]] << 1;
            }
        }
    }
    surface = gSurfaceSounds[surface];
    if (racer->surfaceSound == NULL && surface != 0 && racer->forwardSpeed < -2.0) {
        soundPlay(surface, &racer->surfaceSound);
    }
    if (racer->surfaceSound != NULL && (surface == 0 || racer->forwardSpeed > -2.0)) {
        soundStop(racer->surfaceSound);
    }
    if (racer->forwardSpeed < -2.0 && slides >= 4) {
        scale = (f32) (racer->frameCount & 1) * 0.5;
        racer->drawX -= racer->downX * scale;
        racer->drawY -= racer->downY * scale;
        racer->drawZ -= racer->downZ * scale;
    }
    speed = racer->forwardSpeed;
    if (speed < 0.0f) {
        speed = -speed;
    }
    if (speed > 12.0f) {
        speed = 12.0f;
    }
    i = speed;
    scale = speed - i;
    speed = gRacerStats[i + 1] * scale + gRacerStats[i] * (1.0 - scale);
    speed *= 1.7;
    speed *= drive;
    if (racer->boostTime <= 0 && i < 12) {
        keep *= carThrustKeep(racer, (gRacerStats[i + 1] - gRacerStats[i]) * 1.7f * drive);
    }
    if (racer->boostTime > 0) {
        if (gRacerCountdown == 0) {
            racer->throttle = 1.0f;
            if (speed != 0.0) {
                speed = 2.0f;
            }
            racer->boostTime -= updateRate;
        }
    } else {
        racer->boostTime = 0;
    }
    if (racer->forwardSpeed > -2.0 && racer->forwardSpeed < 3.0 && (racer->playerIndex != COMPUTER || racer->backOutTime != 0)) {
        scale = (3.0 - racer->forwardSpeed) * 0.15;
        if (surface == 4) {
            scale *= 0.25;
        }
        if (gRacerStickY < -25 && !(gRacerButtons & PAD_A) && (gRacerButtons & PAD_B)) {
            if (racer->vehicleBefore >= 5) {
                scale *= 0.3;
            }
            racer->forwardSpeed += scale;
            keep *= 1.0f - scale / (3.0f - before);
            racer->brake = 0.0f;
        }
    }
    brake = racer->brake * speed * 0.32;
    racer->forwardSpeed -= speed * racer->throttle;
    if (racer->forwardSpeed > -0.04 && racer->forwardSpeed < 0.04) {
        racer->forwardSpeed = 0.0f;
    }
    if (racer->forwardSpeed < 0.0f) {
        racer->forwardSpeed += brake;
        if (racer->forwardSpeed > 0.0f) {
            racer->forwardSpeed = 0.0f;
        }
    } else {
        racer->forwardSpeed -= brake;
        if (racer->forwardSpeed < 0.0f) {
            racer->forwardSpeed = 0.0f;
        }
    }
    gravity = gRacerGravity;
    obj->velY -= gravity * updateRateF;
    if (gCameraFlight != 0) {
        gravity = 0.0f;
    }
    if (racer->brake < 0.9 && racer->vehicleBefore < 5 && gRacerCountdown == 0) {
        count = racer->downZ;
        if (count < 0.0) {
            count = -count;
            count -= 0.3;
            if (count < 0.0) {
                count = 0.0f;
            }
            if (count > 0.1) {
                count = 0.1f;
            }
            count *= 35.0f;
        } else {
            count = 0.0f;
        }
        racer->forwardSpeed += gravity * (racer->downZ / (4.0f - count)) * 2.0f;
    }
    racer->forwardSpeed = racerSpeed(before, racer->forwardSpeed, keep);
    racer->cameraSpeedZoom -= (racer->cameraSpeedZoom + racer->forwardSpeed * 0.05) * racerShare(0.125);
    racer->steeringY = racer->steering;
    racer->lastTurnYaw = gRacerTurnYaw;
    if (racer->airState != 0 && gRacerPlayer != COMPUTER && racer->wheelSurfaces[0] != NO_SURFACE) {
        gRacerSurfaceSound = gSurfaceLandSounds[racer->wheelSurfaces[0]];
        gRacerSurfaceVolume = racer->airState;
        racer->airState = 0;
    }
}

/* @implements 0x80052188 us wardenIsCalled
   WHAT IT DOES: says once that Z was pressed on surface 12
   HOW: carDrive sets gRacerTalkState to 2; this puts it back to 1
   WAITS: no
   entry: gRacerTalkState; exit: 1 the first time, else 0 */
s32 wardenIsCalled(void) {
    if (gRacerTalkState == 2) {
        gRacerTalkState = 1;
        return 1;
    }
    return 0;
}

/* @implements 0x800521B8 us wardenCallSet
   WHAT IT DOES: sets gRacerTalkState
   HOW: while it is not 0 racerInit leaves the camera and the opacity alone
   WAITS: no
   entry: the value; exit: gRacerTalkState */
void wardenCallSet(s32 value) {
    gRacerTalkState = value;
}

/* @implements 0x800521C4 us racerUpdateGaze
   WHAT IT DOES: chooses where the driver looks
   HOW: at another racer that is near, else now and then somewhere at random, less at speed
   WAITS: no
   entry: object, racer, ticks; exit: headYawWanted */
void racerUpdateGaze(Object *obj, Racer *racer, s32 updateRate) {
    Object *other;
    s8 found;
    f32 distance;
    s32 range;

    found = FALSE;
    if (bossRaceGet()) {
        other = racerGet(1);
        found = racerLookAt(obj, racer, other, 160000.0f);
    }
    if (!found) {
        other = racerAhead(racer, 1, &distance);
        if (other != NULL && gRacerCountdown == 0) {
            found = racerLookAt(obj, racer, other, 160000.0f);
        }
    }
    if (!found) {
        other = racerAhead(racer, -1, &distance);
        if (other != NULL && gRacerCountdown == 0) {
            found = racerLookAt(obj, racer, other, 30000.0f);
        }
    }
    if (!found && (racer->frameCount & 0x1F) < 2 && gTickWhole) {
        range = racer->forwardSpeed * 1280.0f;
        if (range < 0) {
            range = -range;
        }
        if (range > 0x2800) {
            range = 0x2800;
        }
        range = 0x2800 - range;
        racer->headYawWanted = randomRange(-range, range);
    }
}

/* @implements 0x8005234C us racerRelaxGaze
   WHAT IT DOES: lets the driver's look go back to the front
   HOW: an eighth each frame of two ticks, then to 0
   WAITS: no
   entry: racer; exit: headYawWanted */
void racerRelaxGaze(Racer *racer) {
    racer->headYawWanted -= racerEase(racer->headYawWanted, 2, 4);
    if (racer->headYawWanted > -10 && racer->headYawWanted < 10) {
        racer->headYawWanted = 0;
    }
}

/* @implements 0x80052388 us racerLookAt
   WHAT IT DOES: when two racers are near, makes each look at the other
   HOW: at most 0x3000 to a side; each looks ahead again for part of the time
   WAITS: no
   entry: object, racer, the other's object, the square of the range; exit: 1 when near, else 0 */
s32 racerLookAt(Object *obj, Racer *racer, Object *target, f32 range) {
    s32 angle;
    f32 dx;
    f32 dz;

    dx = target->trans.x - obj->trans.x;
    dz = target->trans.z - obj->trans.z;
    angle = 0;
    if (dx * dx + dz * dz < range) {
        angle = mathAtan2f(dx, dz) - (obj->trans.yaw & 0xFFFF);
        angle += 0x8000;
        WRAP_ANGLE(angle)
        if (angle > 0x3000) {
            angle = 0x3000;
        }
        if (angle < -0x3000) {
            angle = -0x3000;
        }
        racer->headYawWanted = angle;
        if ((racer->frameCount & 0x3F) < 31) {
            racer->headYawWanted = 0;
        }
        racer = target->data.racer;
        angle = mathAtan2f(dx, dz) - (obj->trans.yaw & 0xFFFF);
        WRAP_ANGLE(angle)
        if (angle > 0x3000) {
            angle = 0x3000;
        }
        if (angle < -0x3000) {
            angle = -0x3000;
        }
        racer->headYawWanted = angle;
        if ((racer->frameCount & 0x1F) < 10) {
            racer->headYawWanted = 0;
        }
        angle = 1;
    }
    return angle;
}

/* @implements 0x8005250C us carUpdateAnimation
   WHAT IT DOES: chooses and runs the driver's animation
   HOW: animationState is the animation's state; 0 is steering, whose frame follows the turn
   WAITS: no
   entry: object, racer, ticks; exit: object, animationState and animationFlags */
void carUpdateAnimation(Object *obj, Racer *racer, s32 updateRate) {
    s32 frame;
    s32 delta;
    s32 flags;
    const s8 *table;

    frame = 0;
    if (racer->balloonUses > 0) {
        table = assetGet(ASSET_BALLOON_WEAPONS);
        frame = table[racer->balloonKind * 10 + racer->balloonLevel * 2];
    }
    if ((gRacerButtonsPressed & PAD_Z) && frame != 4 && frame != 8) {
        racer->animationState = 5;
    }
    if (racer->boostTime != 0) {
        racer->animationFlags |= 4;
    }
    if (racer->animationFlags & 8) {
        if (gRacerViews < 3) {
            if (gRacerPlayer >= 0) {
                obj->particleFlags |= 0x100000;
            } else {
                obj->particleFlags |= 0x80000;
            }
        }
        racer->animationState = 4;
    }
    if (gRacerCountdown != 0) {
        racer->animationFlags = 0;
        racer->animationState = 0;
    }
    if (racer->finished == 1) {
        racer->animationState = 0;
        racer->animationFlags = 0;
    }
    switch (racer->animationState) {
        case 0:
            frame = (f32) (-racer->bodyYaw >> 8) / gRacerHandling;
            frame = 40 - frame;
            if (frame < 0) {
                frame = 0;
            }
            if (frame > 73) {
                frame = 73;
            }
            delta = frame - obj->animFrame;
            frame = 0;
            if (delta > 0) {
                frame = updateRate * 3;
                if (frame > delta) {
                    frame = delta;
                }
            }
            if (delta < 0) {
                frame = updateRate * -3;
                if (frame < delta) {
                    frame = delta;
                }
            }
            obj->animFrame += frame;
            obj->animationId = 0;
            if (racer->animationFlags & 4) {
                racer->animationState = 3;
                racer->animationFlags &= 0xFFFB;
            }
            if (racer->forwardSpeed > 0.0 && (gRacerButtons & PAD_B)) {
                racer->animationState = 6;
            }
            break;
        case 3:
            flags = 2;
            if (racer->animationFlags & 4) {
                flags = 6;
            }
            carPlayAnimation(obj, racer, 2, 0, 32, 4, flags, updateRate);
            racer->animationFlags &= 0xFFFB;
            break;
        case 4:
            carPlayAnimation(obj, racer, 3, 0, 32, 2, 0, updateRate);
            racer->animationFlags &= 0xFFF7;
            break;
        case 5:
            flags = 2;
            if (gRacerButtons & PAD_Z) {
                flags = 6;
            }
            carPlayAnimation(obj, racer, 4, 0, 48, 4, flags, updateRate);
            break;
        case 6:
            flags = 3;
            if (racer->forwardSpeed > 0.0 && (gRacerButtons & PAD_B)) {
                flags = 7;
            }
            carPlayAnimation(obj, racer, 1, 0, 80, 3, flags, updateRate);
            break;
        case 7:
            carPlayAnimation(obj, racer, 5, 0, 96, 4, 0, updateRate);
            if (racer->animationState == 0) {
                carPlayAnimation(obj, racer, 5, 0, 96, 4, 0, updateRate);
            }
            break;
    }
}

/* @implements 0x80052988 us carPlayAnimation
   WHAT IT DOES: starts an animation of the driver or runs it on; at its end he steers again
   HOW: flags: 1 the steering first goes back to its middle, 2 runs back after the end, 4 waits
        at the end. A computer's racer has only the first two animations
   WAITS: no
   entry: object, racer, animation, first frame, length, frames a tick, flags, ticks;
   exit: object, animationState and animationFlags */
void carPlayAnimation(Object *obj, Racer *racer, s32 animation, s32 start, s32 length, s32 step, s32 flags, s32 updateRate) {
    step *= updateRate;
    if (gRacerPlayer == COMPUTER && animation > 2) {
        obj->animationId = 0;
        racer->animationState = 0;
        return;
    }
    if (obj->animationId == 0) {
        if (flags & 1) {
            if (obj->animFrame > 40) {
                obj->animFrame -= updateRate * 4;
                if (obj->animFrame <= 40) {
                    obj->animationId = animation;
                    obj->animFrame = start;
                }
            } else {
                obj->animFrame += updateRate * 4;
                if (obj->animFrame >= 40) {
                    obj->animationId = animation;
                    obj->animFrame = start;
                }
            }
        } else {
            obj->animationId = animation;
            obj->animFrame = start;
            racer->animationFlags &= 0xFF7F;
        }
    } else if (animation == obj->animationId) {
        if (flags & 2) {
            if (racer->animationFlags & 0x80) {
                obj->animFrame -= step;
                if (obj->animFrame <= 0) {
                    obj->animationId = 0;
                    racer->animationState = 0;
                    obj->animFrame = 40;
                    racer->animationFlags = 0;
                }
            } else {
                obj->animFrame += step;
                if (obj->animFrame >= length) {
                    obj->animFrame = length - 1;
                    if (!(flags & 4)) {
                        racer->animationFlags |= 0x80;
                    }
                }
            }
        } else {
            obj->animFrame += step;
            if (obj->animFrame >= length) {
                obj->animationId = 0;
                racer->animationState = 0;
                obj->animFrame = 40;
                racer->animationFlags = 0;
            }
        }
    } else {
        obj->animFrame = start;
        obj->animationId = animation;
    }
}

/* @implements 0x80052B64 us carSpin
   WHAT IT DOES: spins a car round as often as spins says, to the side of its sign
   HOW: 0x500 a tick; each full turn counts one off, and steering hard against it ends the last
   WAITS: no
   entry: object, racer, ticks, ticks as a float; exit: object and racer */
void carSpin(Object *obj, Racer *racer, s32 updateRate, f32 updateRateF) {
    s32 angle;

    racer->forwardSpeed *= racerKeep(0.97);
    racer->sideSpeed = 0.0f;
    if (racer->finished == 0) {
        rumbleStart(racer->playerIndex, 0);
    }
    angle = racer->bodyYaw;
    if (gRacerPlayer >= 0) {
        if (gRacerViews < 3) {
            obj->particleFlags |= 0x4FC00;
        } else {
            if (racer->wheelSurfaces[2] < NO_SURFACE) {
                obj->particleFlags |= 1 << (racer->wheelSurfaces[2] * 2 & 31);
            }
            if (racer->wheelSurfaces[3] < NO_SURFACE) {
                obj->particleFlags |= 2 << (racer->wheelSurfaces[3] * 2 & 31);
            }
        }
    }
    if (racer->spins > 0) {
        racer->bodyYaw += updateRate * 0x500;
        if (racer->bodyYaw > 0 && angle < 0) {
            racer->spins--;
            if (gRacerStickX > 50 && racer->spins == 1) {
                racer->spins = 0;
            }
        }
    } else if (racer->spins < 0) {
        racer->bodyYaw -= updateRate * 0x500;
        if (racer->bodyYaw < 0 && angle > 0) {
            racer->spins++;
            if (gRacerStickX < -50 && racer->spins == -1) {
                racer->spins = 0;
            }
        }
    }
    gRacerTurnYaw = racer->bodyYaw;
    obj->velY -= gRacerGravity * updateRateF;
    gRacerStickX = 0;
    racer->steering = 0;
}

/* @implements 0x80052D7C us carFly
   WHAT IT DOES: a car with no wheel on the ground: turns a little, falls, tips by the stick; in
                 water it paddles
   HOW: pull back to fall slower, push to fall faster; airState keeps the fall's speed for the
        landing
   WAITS: no
   entry: object, racer, ticks, ticks as a float; exit: object and racer */
void carFly(Object *obj, Racer *racer, s32 updateRate, f32 updateRateF) {
    s32 delta;
    s32 stick;
    s32 turn;
    s8 floating;
    f32 gravity;
    f32 before;                 /* the speed ahead; what follows changes it by a whole frame's amounts */
    f32 keep;                   /* what a frame leaves of its way to its end value */

    floating = FALSE;
    before = racer->forwardSpeed;
    keep = 1.0f;
    if (racer->boxEffect == 1 && racer->playerIndex == COMPUTER) {
        gRacerStickY = 60;
    }
    if (racer->thrownBack != 0) {
        if (racer->playerIndex != COMPUTER) {
            stick = racer->steering;
        } else {
            stick = gRacerStickX;
        }
        racer->heading -= (u16) ((stick * 6 * updateRate) >> 1);
        delta = -(racer->groundRoll & 0xFFFF);
        WRAP_ANGLE(delta)
        racer->groundRoll += racerEase(delta, 2, 4);
    }
    if (racer->surfaceSound != NULL) {
        soundStop(racer->surfaceSound);
    }
    if (racer->skidSound != NULL) {
        soundStop(racer->skidSound);
    }
    if (racer->unusedSkidSound != NULL) {
        soundStop(racer->unusedSkidSound);
    }
    if (racer->boxEffect == 1 || racer->boxEffect == 3) {
        racer->steeringY = racer->steering;
    }
    if (racer->waterDepth != 0.0) {
        if (obj->velY > 2.0) {
            obj->velY = 2.0f;
        }
        if (obj->velY < -2.0) {
            obj->velY = -2.0f;
        }
        racer->steeringY = racer->steering;
        if (gRacerButtons & PAD_A) {
            racer->forwardSpeed -= 0.5;
        }
        if ((gRacerButtons & PAD_B) && gRacerStickY < -25) {
            racer->forwardSpeed += 0.5;
        }
        floating = TRUE;
        racer->sideSpeed *= racerKeep(0.87);
        racer->forwardSpeed *= 0.87;
        keep = 0.87f;
        obj->velY *= racerKeep(0.9);
        hoverFloat(obj, racer, &gRacerWaterNormal, gRacerInWater, updateRate, gRacerStickX, 6.0f);
    }
    if (racer->playerIndex == COMPUTER) {
        racer->steeringY = racer->steering;
    }
    if (racer->boostTime > 0) {
        racer->boostTime -= updateRate;
    } else {
        racer->boostTime = 0;
    }
    turn = racer->steeringY * 6;
    if (racer->forwardSpeed > 0.3) {
        turn = -racer->steering * 6;
    }
    racer->heading -= (u16) tickSplit(turn);
    gRacerTurnYaw = racer->lastTurnYaw;
    if (racer->boostTime != 0 && racer->forwardSpeed > -20.0) {
        racer->forwardSpeed -= 1.6;
    }
    stick = gRacerStickY;
    if (stick < 50 && stick > -50) {
        stick = 0;
    }
    obj->velY -= obj->velY * 0.025 * updateRateF;
    gravity = gRacerGravity;
    if (racer->tumbling != 0 || racer->thrownBack != 0) {
        gravity = 0.45f;
        racer->drawYaw += updateRate * 0x500;
        racer->drawPitch += updateRate * 0x600;
    }
    if (racer->boxEffect == 1 || racer->boxEffect == 3) {
        racer->sideSpeed *= racerKeep(0.97);
        racer->forwardSpeed *= 0.97;
        keep *= 0.97f;
        floating = TRUE;
        if (stick > 50) {
            racer->forwardSpeed -= 0.2;
        }
        if (stick < -50) {
            racer->forwardSpeed += 0.2;
        }
    }
    racer->forwardSpeed = racerSpeed(before, racer->forwardSpeed, keep);
    if (floating) {
        obj->particleFlags = 0;
        racer->slideSide = 0;
        racer->slideYaw -= racerEase(racer->slideYaw, updateRate, 4);
        gRacerTurnYaw = 0;
        carTurnBody(racer);
    } else {
        if (stick > 50) {
            gravity *= 1.33;
        }
        if (stick < -50) {
            gravity *= 0.53;
        }
    }
    stick = -stick;
    if (racer->boostTime != 0) {
        gravity *= 0.5;
    }
    stick = (stick << 6) & 0xFFFF;
    delta = stick - (obj->trans.pitch & 0xFFFF);
    WRAP_ANGLE(delta)
    obj->trans.pitch += racerEase(delta, 2, 4);
    obj->velY -= gravity * updateRateF;
    if (racer->waterDepth == 0.0) {
        stick = -obj->velY * 20.0;
        if (stick < 50) {
            stick = 50;
        }
        if (stick > 127) {
            stick = 127;
        }
        racer->airState = stick;
    }
    obj->particleFlags = 0;
}

/* @implements 0x80053478 us carTurnBody
   WHAT IT DOES: turns the car's body out by the stick
   HOW: more with speed up to 1.8, and more in a slide; the other way when reversing
   WAITS: no
   entry: racer; exit: gRacerTurnYaw */
void carTurnBody(Racer *racer) {
    f32 speed;
    s32 turn;

    speed = racer->forwardSpeed;
    if (speed < 0.0) {
        speed = -speed;
    }
    if (speed > 1.8) {
        speed = 1.8f;
    }
    speed -= 0.2;
    if (speed < 0.0) {
        speed = 0.0f;
    }
    if (racer->slideSide != 0) {
        turn = speed * 68.0f;
    } else {
        turn = speed * 58.0f;
    }
    gRacerTurnYaw -= racer->steering * turn;
    if (racer->forwardSpeed > 0.0f) {
        gRacerTurnYaw = -gRacerTurnYaw;
    }
}

/* @implements 0x800535C4 us racerUpdateGravity
   WHAT IT DOES: finds which way down is along the racer's own axes
   HOW: turns (0, -1, 0) by the racer's angles backwards
   WAITS: no
   entry: object, racer; exit: downX, downY and downZ */
void racerUpdateGravity(Object *obj, Racer *racer) {
    MtxF mtx;

    gRacerTransform.yaw = -racer->heading;
    gRacerTransform.pitch = -obj->trans.pitch;
    gRacerTransform.roll = -racer->groundRoll;
    gRacerTransform.x = 0.0f;
    gRacerTransform.y = 0.0f;
    gRacerTransform.z = 0.0f;
    gRacerTransform.scale = 1.0f;
    mtxFromInverse(mtx, &gRacerTransform);
    guMtxXFMF(mtx, 0.0f, -1.0f, 0.0f, &racer->downX, &racer->downY, &racer->downZ);
}

/* @implements 0x80053664 us racerUpdatePedals
   WHAT IT DOES: moves throttle and brake with A and B
   HOW: A gives full throttle at once, which then fades by 0.1 each frame of two ticks; the brake
        grows by 0.2
   WAITS: no
   entry: racer; exit: throttle and brake */
void racerUpdatePedals(Racer *racer) {
    if (racer->throttle > 0.0) {
        racer->throttle -= racerStep(0.1);
    }
    if (gRacerButtons & PAD_A) {
        racer->throttle = 1.0f;
    }
    if (gRacerButtons & PAD_B) {
        if (racer->brake < 1.0) {
            racer->brake += racerStep(0.2);
        }
    } else if (racer->brake > racerStep(0.05)) {
        racer->brake -= racerStep(0.1);
    }
}

/* @implements 0x80053750 us carUpdateWheels
   WHAT IT DOES: turns, steers and drops the attached wheels
   HOW: a wheel turns by changing its model, one step for each 5 of way; wheels off the ground
        hang down, and grow in water; the front ones turn with the stick
   WAITS: no
   entry: object, racer, ticks; exit: the attached objects */
void carUpdateWheels(Object *obj, Racer *racer, f32 updateRateF) {
    s32 i;
    s32 count;
    s32 allTurn;
    s32 bit;
    f32 speed;
    Object *wheel;

    if (obj->attach == NULL) {
        return;
    }
    count = obj->attach->count;
    if (count == 2) {
        wheel = obj->attach->objects[0];
        wheel->trans.yaw = 0x4000;
        wheel = obj->attach->objects[1];
        wheel->trans.yaw = 0x4000;
    }
    if (count >= 4) {
        speed = racer->forwardSpeed;
        if (speed > 5.0) {
            speed = 5.0f;
        }
        if (speed < -5.0) {
            speed = -5.0f;
        }
        allTurn = TRUE;
        if (racer->brake > 0.4) {
            allTurn = FALSE;
            if (racer->throttle < 0.4) {
                speed = 0.0f;
            }
        }
        racer->wheelTurn -= speed * updateRateF * 0.5;
        while (racer->wheelTurn > 5.0) {
            racer->wheelTurn -= 5.0;
            for (i = 0; i < 4; i++) {
                if (i < 2 || allTurn) {
                    wheel = obj->attach->objects[i];
                    if ((racer->hopPause != 0 && i > 2) || racer->hopPause == 0) {
                        if (wheel->prop0.i != 0) {
                            wheel->modelIndex--;
                            if (wheel->modelIndex < 0) {
                                wheel->modelIndex = wheel->header->numberOfModelIds - 1;
                            }
                        } else {
                            wheel->modelIndex++;
                            if (wheel->modelIndex == wheel->header->numberOfModelIds) {
                                wheel->modelIndex = 0;
                            }
                        }
                    }
                }
            }
        }
        while (racer->wheelTurn < 0.0f) {
            racer->wheelTurn += 5.0;
            for (i = 0; i < 4; i++) {
                if (i < 2 || allTurn) {
                    wheel = obj->attach->objects[i];
                    if ((racer->hopPause != 0 && i > 2) || racer->hopPause == 0) {
                        if (wheel->prop0.i == 0) {
                            wheel->modelIndex--;
                            if (wheel->modelIndex < 0) {
                                wheel->modelIndex = wheel->header->numberOfModelIds - 1;
                            }
                        } else {
                            wheel->modelIndex++;
                            if (wheel->modelIndex == wheel->header->numberOfModelIds) {
                                wheel->modelIndex = 0;
                            }
                        }
                    }
                }
            }
        }
        bit = 1;
        if (racer->hopPause != 0 && gTickWhole) {
            for (i = 0; i < 2; i++) {
                wheel = obj->attach->objects[i];
                if (wheel->prop0.i != 0) {
                    wheel->modelIndex--;
                    if (wheel->modelIndex < 0) {
                        wheel->modelIndex = wheel->header->numberOfModelIds - 1;
                    }
                } else {
                    wheel->modelIndex++;
                    if (wheel->modelIndex == wheel->header->numberOfModelIds) {
                        wheel->modelIndex = 0;
                    }
                }
            }
        }
        if (racer->hopPause != 0) {
            obj->particleFlags |= 0xC00;
        }
        for (i = 0; i < 4; i++) {
            wheel = obj->attach->objects[i];
            if (!(racer->wheelBits & bit)) {
                wheel->trans.y += (-10.0f - wheel->trans.y) * racerShare(0.125);
                if (racer->floatTime) {
                    wheel->trans.scale += (wheel->header->scale * 1.4 - wheel->trans.scale) * racerShare(0.1);
                }
            } else {
                wheel->trans.y -= wheel->trans.y * racerShare(0.125);
                wheel->trans.scale += (wheel->header->scale - wheel->trans.scale) * racerShare(0.1);
            }
            bit <<= 1;
        }
        wheel = obj->attach->objects[2];
        wheel->trans.yaw = gRacerStickX * 100;
        wheel = obj->attach->objects[3];
        wheel->trans.yaw = gRacerStickX * 100;
    }
}

/* @implements 0x80053E9C us carTakeHit
   WHAT IT DOES: what a hit does to a car: thrown up, spun round, squashed or slowed, and it loses
                 two of what it carries
   HOW: by the kind of hit in hitKind, which is taken away; nothing while shieldTime runs.
        squashTime is how long it stays squashed
   WAITS: no
   entry: object, racer, ticks; exit: object and racer */
void carTakeHit(Object *obj, Racer *racer, s32 updateRate) {
    s8 carried;

    if (racer->playerIndex == COMPUTER) {
        carried = 0;
    } else {
        carried = racer->bananas;
    }
    if (racer->squashTime > 0) {
        racer->squashTime -= updateRate;
        racer->throttle = 0.0f;
        racer->stretchWanted = 0.1f;
        if (racer->squashTime <= 0 && racer->playerIndex >= 0) {
            racerPlaySound(obj, 320);
        }
    } else {
        racer->squashTime = 0;
    }
    if (racer->hitKind == 0 || racer->shieldTime > 0) {
        racer->hitKind = 0;
        return;
    }
    if (racer->squashTime != 0 && racer->hitKind == 4) {
        return;
    }
    if (racer->hitKind != 2 && racer->hitKind != 4) {
        racerDropBananas(obj, racer, 2);
    }
    racer->hitTime = 360;
    if (racer->aiWant == 8) {
        racer->aiWant = 0;
    }
    if (racer->vehicle < 5) {
        racerPlayVoice(obj, 450, 8, 129);
        switch (racer->hitKind) {
            case 1:
                racer->tumbling = 1;
                if (carried == 0) {
                    racer->forwardSpeed = 0.0f;
                    obj->velY += 10.5;
                } else {
                    racer->forwardSpeed /= 4;
                    obj->velY += 8.5;
                }
                break;
            case 2:
                racer->spins = 2;
                racer->bodyYaw = 0x1002;
                racerPlaySound(obj, 315);
                break;
            case 3:
                break;
            case 4:
                racer->squashTime = 60;
                break;
            case 6:
                racer->forwardSpeed *= 0.5;
                racer->slowTime = 120;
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
}

/* @implements 0x80054110 us carUpdateComputer
   WHAT IT DOES: carUpdate for a car the computer drives, with fewer sounds and particles
   HOW: the same steps; far from a player it collides by one point instead of four wheels
   WAITS: no
   entry: object, racer, ticks, ticks as a float; exit: object and racer */
void carUpdateComputer(Object *obj, Racer *racer, s32 updateRate, f32 updateRateF) {
    f32 temp;
    f32 dx;
    f32 dz;
    f32 dy;
    f32 sideways;
    f32 prevX;
    f32 prevY;
    f32 prevZ;
    MtxF mtx;
    s32 angle;
    LevelHeader *level;
    f32 fall;                   /* as in carUpdate */

    prevX = obj->trans.x;
    prevY = obj->trans.y;
    prevZ = obj->trans.z;
    gRacerTurnYaw = 0;
    gRacerTurnRoll = 0;
    racerFollowStick(racer, 0, updateRateF);
    racerUpdatePedals(racer);
    racerSetAxes(obj, racer);
    racerUseItem(obj, racer, updateRate);
    carTakeHit(obj, racer, updateRate);
    fall = obj->velY;
    if (racer->spins != 0) {
        carSpin(obj, racer, updateRate, updateRateF);
    } else if (racer->wheelsDown > 0) {
        carDriveComputer(obj, racer, updateRate, updateRateF);
    } else {
        carFly(obj, racer, updateRate, updateRateF);
    }
    if (racer->waterDepth != 0.0f) {
        fall = 0.0f;
    } else if (racer->wheelsDown == 0) {
        fall = racerFall(&obj->velY, fall, updateRateF);
    } else {
        fall = racerPress(obj->velY - fall, racer->wheelBits);
    }
    racerEaseAngles(racer, updateRate, 0, 0, 0);
    level = levelGetHeader();
    if ((racer->waterDepth != 0.0 && level->waterThrowsCars != 0) || gRacerSurface == 10) {
        if (racer->thrownBack != 0) {
            racer->wayLeft -= 0.3;
        } else {
            racer->wayLeft -= 0.1;
        }
        racerPathPoint(obj, racer, &dx, &dy, &dz);
        if (racer->thrownBack != 0) {
            racer->wayLeft += 0.3;
        } else {
            racer->wayLeft += 0.1;
        }
        dx -= obj->trans.x;
        dz -= obj->trans.z;
        dy = sqrtf(dx * dx + dz * dz);
        dx /= dy;
        dz /= dy;
        obj->velX = dx * 4.0f;
        obj->velZ = dz * 4.0f;
        obj->velY = carThrowSpeed(9.5f);
        fall = 0.0f;
        racer->thrownBack = 1;
    } else if (racer->wheelsDown >= 3) {
        racer->thrownBack = 0;
    }
    obj->animationId = 0;
    angle = (f32) (-racer->bodyYaw >> 8) / gRacerHandling;
    angle = 40 - angle;
    if (angle < 0) {
        angle = 0;
    }
    if (angle > 73) {
        angle = 73;
    }
    obj->animFrame = angle;
    racerRelaxGaze(racer);
    angle = gRacerTurnYaw - (racer->bodyYaw & 0xFFFF);
    WRAP_ANGLE(angle)
    angle = racerReach(angle, 2);
    if (angle > 750) {
        angle = 750;
    }
    if (angle < -750) {
        angle = -750;
    }
    racer->bodyYaw += angle * updateRate;
    obj->trans.yaw = racer->heading + racer->bodyYaw;
    racer->lean += racerEase(gRacerTurnRoll - racer->lean, updateRate, 4);
    obj->trans.roll = racer->groundRoll + racer->lean;
    if (racer->thrownBack == 0) {
        gRacerTransform.yaw = racer->heading + racer->slideYaw;
        gRacerTransform.pitch = 0;
        gRacerTransform.roll = 0;
        gRacerTransform.x = 0.0f;
        gRacerTransform.y = 0.0f;
        gRacerTransform.z = 0.0f;
        gRacerTransform.scale = 1.0f;
        mtxFromInverse(mtx, &gRacerTransform);
        guMtxXFMF(mtx, racer->sideSpeed, 0.0f, racer->forwardSpeed, &obj->velX, &temp, &obj->velZ);
    }
    if (racer->magnetTime != 0) {
        obj->velX = gMagnetVelX;
        obj->velZ = gMagnetVelZ;
    }
    if (racer->holder == NULL) {
        dx = obj->velX;
        dz = obj->velZ;
        if (racer->bounceTime != 0) {
            dx += racer->bouncePushX;
            dz += racer->bouncePushZ;
        }
        dx += racer->boxPushX;
        dz += racer->boxPushZ;
        objectMove(obj, dx * updateRateF, (obj->velY + fall) * updateRateF, dz * updateRateF);
    } else {
        fall = 0.0f;
        racerFollowObject(obj, racer, updateRateF);
    }
    if (gRacerPlayer == COMPUTER && !bossRaceGet()) {
        racerCollidePoint(obj, racer, updateRate);
    } else {
        racerCollideWheels(obj, racer, updateRate);
    }
    if (racer->fullUpdateTime == 0) {
        obj->particleFlags = 0;
    } else if (racer->vehicle < 5) {
        emittersUpdateRacer(obj, updateRate);
    }
    carUpdateWheels(obj, racer, updateRateF);
    temp = 1.0f / updateRateF;
    dx = ((obj->trans.x - prevX) - gRacerPushX) * temp - racer->boxPushX;
    obj->velY = (obj->trans.y - prevY) * temp;
    if (racer->wheelsDown == 0) {
        obj->velY -= fall;
    }
    dz = ((obj->trans.z - prevZ) - gRacerPushZ) * temp - racer->boxPushZ;
    gRacerTransform.yaw = -(racer->heading + racer->slideYaw);
    gRacerTransform.pitch = -obj->trans.pitch;
    gRacerTransform.roll = -obj->trans.roll;
    gRacerTransform.x = 0.0f;
    gRacerTransform.y = 0.0f;
    gRacerTransform.z = 0.0f;
    gRacerTransform.scale = 1.0f;
    mtxFromInverse(mtx, &gRacerTransform);
    guMtxXFMF(mtx, dx, 0.0f, dz, &sideways, &temp, &dy);
    if (racer->bounceTime != 0) {
        racer->bounceTime -= updateRate;
        if (racer->bounceTime < 0) {
            racer->bounceTime = 0;
        }
    } else {
        carFollowMove(racer, dx, dz, sideways, dy);
    }
}

/* @implements 0x8005492C us carDriveComputer
   WHAT IT DOES: carDrive for a car the computer drives: no slides, one surface for all wheels
   HOW: as carDrive, with the front left wheel's surface
   WAITS: no
   entry: object, racer, ticks, ticks as a float; exit: object and racer */
void carDriveComputer(Object *obj, Racer *racer, s32 updateRate, f32 updateRateF) {
    s32 temp;
    s32 amount;
    s32 stick;
    s32 skidding;
    f32 speed;
    f32 dragSpeed;
    f32 brake;
    f32 drag;
    f32 scale;
    f32 gravity;
    s32 surface;
    f32 drive;
    f32 keep;                   /* as in carDrive */
    f32 before;

    racer->boxPushX = 0.0f;
    racer->boxPushZ = 0.0f;
    dragSpeed = racer->forwardSpeed * racer->forwardSpeed;
    if (racer->forwardSpeed < 0.0f) {
        dragSpeed = -dragSpeed;
    }
    skidding = FALSE;
    drive = racerStartBoost(obj, racer);
    if (racer->bodyYaw > 0x1C00 || racer->bodyYaw < -0x1C00) {
        skidding = TRUE;
    }
    stick = gRacerStickX;
    amount = 6;
    if (gRacerButtons & PAD_B) {
        amount = 12;
    }
    if ((gRacerButtons & PAD_B) && racer->slideSide != 0) {
        amount = 18;
    }
    temp = 0;
    if (racer->forwardSpeed < -0.3) {
        temp = stick * amount;
    }
    if (racer->forwardSpeed > 0.3) {
        temp = -stick * amount;
    }
    temp = temp * gRacerHandling;
    racer->heading -= tickSplit(temp) & 0xFFFF;
    carTurnBody(racer);
    racer->sideSpeed *= racerKeep(0.9);
    drag = 0.0f;
    surface = 0;
    if (racer->wheelSurfaces[0] != NO_SURFACE) {
        drag += gSurfaceDrag[racer->wheelSurfaces[0]];
        if (surface < racer->wheelSurfaces[0]) {
            surface = racer->wheelSurfaces[0];
        }
    }
    if (racer->waterDepth != 0.0) {
        drag = 0.02f;
    }
    gRacerSurface = surface;
    racer->slideSide = 0;
    racer->slideYaw = 0;
    if (surface == 4) {
        drive = 0.25f;
        racer->sideSpeed = 0.0f;
    }
    if (racer->boostTime == 0 && surface == 3) {
        racer->boostTime = racerTicks(45);
        racer->boostKind = 3;
    }
    before = racer->forwardSpeed;       /* as in carDrive, a whole frame's change follows */
    racer->forwardSpeed -= dragSpeed * drag;
    keep = 1.0f - 2.0f * drag * fabsf(before);
    if (skidding) {
        if (racer->skidFrames < 16) {
            racer->skidFrames += gTickWhole;
        }
    } else {
        racer->skidFrames = 0;
    }
    if (cameraGetLayout() < 2 && skidding && racer->forwardSpeed < -2.0) {
        if (racer->wheelSurfaces[2] < NO_SURFACE) {
            obj->particleFlags |= 1 << (racer->wheelSurfaces[2] * 2 & 31);
        }
        if (racer->wheelSurfaces[3] < NO_SURFACE) {
            obj->particleFlags |= 2 << (racer->wheelSurfaces[3] * 2 & 31);
        }
    }
    speed = racer->forwardSpeed;
    if (speed < 0.0f) {
        speed = -speed;
    }
    if (speed > 12.0f) {
        speed = 12.0f;
    }
    temp = speed;
    scale = speed - temp;
    speed = gRacerStats[temp + 1] * scale + gRacerStats[temp] * (1.0 - scale);
    speed *= 1.7;
    speed *= drive;
    if (racer->boostTime <= 0 && temp < 12) {
        keep *= carThrustKeep(racer, (gRacerStats[temp + 1] - gRacerStats[temp]) * 1.7f * drive);
    }
    if (racer->boostTime > 0) {
        if (gRacerCountdown == 0) {
            racer->throttle = 1.0f;
            if (speed != 0.0) {
                speed = 2.0f;
            }
            racer->boostTime -= updateRate;
        }
    } else {
        racer->boostTime = 0;
    }
    if (racer->forwardSpeed > -2.0 && racer->forwardSpeed < 3.0) {
        brake = (3.0 - racer->forwardSpeed) * 0.15;
        if (gRacerStickY < -25 && !(gRacerButtons & PAD_A) && (gRacerButtons & PAD_B)) {
            racer->forwardSpeed += brake;
            keep *= 0.85f;
            racer->brake = 0.0f;
        }
    }
    brake = racer->brake * speed * 0.32;
    racer->forwardSpeed -= speed * racer->throttle;
    if (racer->forwardSpeed > -0.04 && racer->forwardSpeed < 0.04) {
        racer->forwardSpeed = 0.0f;
    }
    if (racer->forwardSpeed < 0.0f) {
        racer->forwardSpeed += brake;
        if (racer->forwardSpeed > 0.0f) {
            racer->forwardSpeed = 0.0f;
        }
    } else {
        racer->forwardSpeed -= brake;
        if (racer->forwardSpeed < 0.0f) {
            racer->forwardSpeed = 0.0f;
        }
    }
    gravity = gRacerGravity;
    if (racer->waterDepth != 0.0) {
        gravity *= 0.5;
    }
    if (racer->brake < 0.9 && gRacerCountdown == 0) {
        racer->forwardSpeed += gravity * (racer->downZ / 4) * 2.0f;
    }
    racer->forwardSpeed = racerSpeed(before, racer->forwardSpeed, keep);
    obj->velY -= gravity * updateRateF;
}
