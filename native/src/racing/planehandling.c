/* planehandling.c: parts of the plane: the frame its model leans with, what a hit does to it, and
 * the camera that follows it.
 */
#include "bigracer.h"
#include "game.h"
#include "racercar.h"
#include "racerinput.h"
#include "racertick.h"

/* @implements 0x8004C0A0 us planeUpdateLean
   WHAT IT DOES: moves the plane's model towards the frame that fits the stick
   HOW: 40 is upright; at most three frames for each tick
   WAITS: no
   entry: ticks, object, racer; exit: the object's animFrame */
void planeUpdateLean(s32 updateRate, Object *obj, Racer *racer) {
    s32 frame;
    s32 delta;

    if (racer->vehicleBefore != 10) {
        racer->animationState = 0;
        frame = racer->steering;
        frame = 40 - (frame >> 1);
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
    }
}

/* @implements 0x8004C140 us planeTakeHit
   WHAT IT DOES: what a hit does to a plane: it rolls or slows down, and loses two of what it carries
   HOW: by the kind of hit in hitKind, which is taken away; nothing while shieldTime runs
   WAITS: no
   entry: object, racer; exit: the racer */
void planeTakeHit(Object *obj, Racer *racer) {
    s8 carried;

    if (racer->playerIndex == COMPUTER) {
        carried = 0;
    } else {
        carried = racer->bananas;
    }
    if (racer->hitKind == 0 || racer->shieldTime > 0) {
        racer->hitKind = 0;
        return;
    }
    if (racer->hitKind != 4) {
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
            case 2:
                if (carried) {
                    racer->spins = 40;
                } else {
                    racer->spins = 60;
                }
                break;
            case 3:
                if (carried) {
                    racer->spins = 40;
                } else {
                    racer->spins = 60;
                }
                break;
            case 6:
                racer->slowTime = 120;
                obj->velX *= 0.7;
                obj->velZ *= 0.7;
                break;
        }
        racer->hitKind = 0;
    }
}

/* @implements 0x8004C2B0 us planeUpdateCamera
   WHAT IT DOES: moves the camera that follows a plane
   HOW: turns it towards the racer's back, eases its distance and height, then puts it
        there; nearer for more players, by the zoom, when braking and near the greatest height
   WAITS: no
   entry: ticks, object, racer; exit: gRacerCamera, the racer's camera yaw cameraYaw */
void planeUpdateCamera(f32 updateRateF, Object *obj, Racer *racer) {
    s32 players;
    s32 angle;
    s32 step;
    f32 speed;
    f32 brake;
    f32 deltaY;
    f32 distance;
    f32 height;
    f32 cosine;
    f32 offsetX;
    f32 offsetZ;
    f32 offset;
    f32 sine;
    f32 share;

    distance = 120.0f;
    height = 45.0f;
    offset = gRacerMaxHeight - obj->trans.y;
    offset = 200.0f - offset;
    if (offset < 0.0f) {
        offset = 0.0f;
    }
    if (offset > 200.0f) {
        offset = 200.0f;
    }
    players = cameraGetLayout();
    if (players == 1) {
        distance = 180.0f;
        height = 50.0f;
    } else if (players > 1) {
        distance = 110.0f;
        height = 42.0f;
    }
    if ((!(gRacerButtons & PAD_R) || racer->wheelsDown < 3) && racer->airZipperHit == 0) {
        angle = -racer->heading - (racer->cameraYaw & 0xFFFF) + 0x8000;
        WRAP_ANGLE(angle)
        if (racer->cameraAhead < 0.4) {
            racer->cameraAhead += racerStep(0.005555555555555556);
        } else {
            racer->cameraAhead = 0.4f;
        }
        if (gTickRate == 2) {
            step = angle * racer->cameraAhead;
        } else {
            step = angle * racerShare(2.0f * racer->cameraAhead);
        }
        if (step > 512) {
            step = 512;
        }
        if (step < -512) {
            step = -512;
        }
        step *= (s32) updateRateF;
        if (angle < 0 && step < angle) {
            step = angle;
        }
        if (angle > 0 && step > angle) {
            step = angle;
        }
        racer->cameraYaw += step;
    } else {
        racer->cameraAhead = 0.0f;
    }
    if (gCameraFlight != 0) {
        racer->cameraYaw = 0x8000 - racer->heading;
    }
    if (racer->airState == 2 || racer->airState == -2) {
        angle = 0;
    } else {
        angle = obj->trans.pitch;
        if (angle > 0x3000) {
            angle = 0x3000;
        }
        if (angle < -0x3000) {
            angle = -0x3000;
        }
    }
    angle -= (s32) (offset * 10.0f);
    angle = -angle;
    step = angle - (gRacerCamera->trans.pitch & 0xFFFF);
    WRAP_ANGLE(step)
    gRacerCamera->trans.pitch += racerEase(step, updateRateF, 4);
    brake = racer->brake;
    speed = racer->cameraSpeedZoom;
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
            speed *= 0.25;
            brake = 0.0f;
            break;
    }
    if (players < 2) {
        distance += speed * 60.0f;
    } else {
        distance += speed * 30.0f;
    }
    if (racer->forwardSpeed < 0.0 && racer->wheelsDown == 0) {
        offset = -(racer->forwardSpeed * brake) * 6.0f;
        if (offset > 65.0) {
            offset = 65.0f;
        }
        distance -= offset;
    }
    if (gRacerCountdown == 0) {
        if (racer->boostTime > 36) {
            distance = -30.0f;
        } else if (racer->boostTime > 0) {
            distance = 180.0f;
        }
    }
    bigRacerCamera(obj, &distance, &height);
    if (gRacerCountdown > 80) {
        gRacerCamera->distance = distance;
        gRacerCamera->height = height;
    }
    gRacerCamera->distance += (distance - gRacerCamera->distance) * racerShare(0.125);
    gRacerCamera->height += (height - gRacerCamera->height) * racerShare(0.125);
    sine = mathSinf(gRacerCamera->trans.pitch - 0x400);
    cosine = mathCosf(gRacerCamera->trans.pitch - 0x400);
    offset = gRacerCamera->distance * cosine - gRacerCamera->height * sine;
    height = gRacerCamera->distance * sine + gRacerCamera->height * cosine;
    offsetX = mathSinf(0x8000 - racer->cameraYaw) * offset;
    offsetZ = mathCosf(0x8000 - racer->cameraYaw) * offset;
    offset = mathSinf(racer->cameraYaw + 0x4000) * 3.0f * racer->sideSpeed;
    gRacerCamera->trans.x = obj->trans.x + offsetX + offset;
    deltaY = gRacerCamera->trans.y - (obj->trans.y + height);
    offset = deltaY;
    if (racer->airState == 1 || racer->airState == -1) {
        racer->cameraHeightLag = 8.0f;
    }
    if (racer->airState == 2 || racer->airState == -2) {
        racer->cameraHeightLag = 8.0f;
    }
    if (racer->cameraHeightLag > 2.0) {
        racer->cameraHeightLag -= racerStep(0.2);
    } else {
        racer->cameraHeightLag = 2.0f;
    }
    if (gTickRate == 2) {
        deltaY = deltaY * updateRateF / racer->cameraHeightLag;
    } else {
        share = 2.0f * updateRateF / racer->cameraHeightLag;    /* of the way, in a frame of two ticks */
        if (share > 1.0f) {
            share = 1.0f;
        }
        deltaY *= racerShare(share);
    }
    if (deltaY > 0.0f && offset < deltaY) {
        deltaY = offset;
    }
    if (deltaY < 0.0f && deltaY < offset) {
        deltaY = offset;
    }
    gRacerCamera->trans.y -= deltaY;
    offset = -mathCosf(racer->cameraYaw + 0x4000) * 3.0f * racer->sideSpeed;
    gRacerCamera->trans.z = obj->trans.z + offsetZ + offset;
    gRacerCamera->trans.yaw = racer->cameraYaw;
    if (racer->airState != 0 || gCameraFlight != 0) {
        step = -(gRacerCamera->trans.roll & 0xFFFF);
        WRAP_ANGLE(step)
        gRacerCamera->trans.roll += racerEase(step, 2, 3);
    } else {
        angle = racer->groundRoll >> 4;
        step = angle - (gRacerCamera->trans.roll & 0xFFFF);
        WRAP_ANGLE(step)
        gRacerCamera->trans.roll += racerEase(step, 2, 4);
    }
    angle = blockAt(gRacerCamera->trans.x, gRacerCamera->trans.y, gRacerCamera->trans.z);
    if (angle != -1) {
        gRacerCamera->cell = angle;
    }
    racer->cameraYaw = gRacerCamera->trans.yaw;
}
