/* racerloop.c: a racer inside a loop of the course: vehicle kind 4, held to the road by its own
 * up axis instead of gravity, and the camera that turns with it.
 */
#include "bigracer.h"
#include "game.h"
#include "racercar.h"
#include "racerinput.h"
#include "kinds.h"

/* A racer's steering goes an eighth of the way to the stick in a thirtieth of a second, at least by one */
static s32 loopSteering(s32 steering, s32 stick) {
    s32 step;

    step = (stick - steering) >> 3;
    if (step == 0 && stick > steering) {
        step = 1;
    }
    return steering + tickSplit(step);
}

/* @implements 0x8004CC20 us racerUpdateLoop
   WHAT IT DOES: moves a racer through a loop; after 600 ticks, or 60 without the road, it gets its
                 own vehicle back
   HOW: drives as if A was held, pulls it to the road along its own up axis, holds it on the line
        (a player by the stick, the computer by the next of the linked objects) and slows it
   WAITS: no
   entry: ticks, ticks as a float, object, racer; exit: object and racer */
void racerUpdateLoop(s32 updateRate, f32 updateRateF, Object *obj, Racer *racer) {
    s32 i;
    f32 force;
    f32 dx;
    f32 dy;
    f32 dz;
    f32 prevX;
    f32 prevY;
    f32 prevZ;
    f32 pull;
    f32 plane;
    s32 frame;
    s32 angle;
    s32 sideways;
    MtxF mtx;
    Object *node;
    NodeData *links;
    s8 finished;

    finished = FALSE;
    racer->shieldTime = 0;
    racer->shieldKind = 0;
    if (racer->shieldSound != NULL) {
        soundPointStop(racer->shieldSound);
        racer->shieldSound = NULL;
    }
    if (racer->boostTime == 0) {
        racer->boostTime = 8;
        racerPlaySound(obj, 263);
    }
    if (racer->boostTime < 4) {
        racer->boostTime = 4;
    }
    racer->boostKind = 0;
    hitSetMode(2);
    gRacerSurfaceSound = 0;
    gRacerTurnYaw = 0;
    gRacerTurnRoll = 0;
    prevX = obj->trans.x;
    prevY = obj->trans.y;
    prevZ = obj->trans.z;
    racer->steering = loopSteering(racer->steering, gRacerStickX);
    racer->steeringY = loopSteering(racer->steeringY, gRacerStickY);
    racer->drawYaw = 0;
    racer->drawPitch = 0;
    racer->drawRoll = 0;
    racerSetAxes(obj, racer);
    gRacerTransform.yaw = obj->trans.yaw;
    gRacerTransform.pitch = obj->trans.pitch;
    gRacerTransform.roll = obj->trans.roll;
    gRacerTransform.x = 0.0f;
    gRacerTransform.y = 0.0f;
    gRacerTransform.z = 0.0f;
    gRacerTransform.scale = 1.0f;
    mtxFromTransform(mtx, &gRacerTransform);
    guMtxXFMF(mtx, 0.0f, 1.0f, 0.0f, &racer->upX, &racer->upY, &racer->upZ);
    gRacerButtons = PAD_A;
    racerUpdateGravity(obj, racer);
    racerUpdatePedals(racer);
    carUpdateWheels(obj, racer, updateRateF);
    obj->animationId = 0;
    frame = racer->steering;
    frame >>= 1;
    frame = 40 - frame;
    if (frame < 0) {
        frame = 0;
    }
    if (frame > 73) {
        frame = 73;
    }
    obj->animFrame = frame;
    sideways = 10;
    if (racer->playerIndex != COMPUTER) {
        sideways = racer->steering;
    } else {
        node = racer->loopNode;
        if (node != NULL) {
            dx = node->trans.x - obj->trans.x;
            dy = node->trans.y - obj->trans.y;
            dz = node->trans.z - obj->trans.z;
            if (sqrtf(dx * dx + dy * dy + dz * dz) < 200.0) {
                links = node->data.any;
                racer->loopNode = NULL;
                for (i = 0; i < 4; i++) {
                    if (links->next[i] != NULL && racer->markerOrLoopNode != links->next[i]) {
                        racer->markerOrLoopNode = node;
                        racer->loopNode = links->next[i];
                        break;
                    }
                }
            } else {
                plane = -(racer->sideX * obj->trans.x + racer->sideZ * obj->trans.z);
                dx = node->trans.x * racer->sideX + node->trans.z * racer->sideZ + plane;
                sideways = (s32) dx / 5;
            }
        }
    }
    force = tickStep(sideways * racer->forwardSpeed / 360.0f, updateRate);
    racer->hitKind = 0;
    racer->spins = 0;
    obj->velX -= racer->sideX * force;
    obj->velY -= racer->sideY * force;
    obj->velZ -= racer->sideZ * force;
    pull = 1.0f;
    if (gRacerPlayer == COMPUTER) {
        pull = 1.3f;
    }
    racer->loopTime += updateRate;
    if (racer->loopTime > 600) {
        racer->vehicle = racer->vehicleBefore;
        obj->trans.pitch = 0;
        racer->airState = 0;
        if (racer->playerIndex >= 0) {
            finished = TRUE;
        }
    }
    if (racer->wheelsDown == 0) {
        pull = 0.1f;
        racer->airState += updateRate;
        if (racer->airState > 60) {
            racer->vehicle = racer->vehicleBefore;
            obj->trans.pitch = 0;
            racer->airState = 0;
        }
    } else {
        racer->airState = 0;
    }
    angle = racer->gateYaw - (racer->heading & 0xFFFF);
    WRAP_ANGLE(angle)
    if (angle > 0x1000 || angle < -0x1000) {
        pull = 0.0f;
    }
    pull = tickStep(pull, updateRate);
    racer->heading += tickEase(angle, 3);
    racer->groundRoll = 0;
    obj->velX -= racer->backX * pull;
    obj->velY -= racer->backY * pull;
    obj->velZ -= racer->backZ * pull;
    pull = tickStep(1.5f, updateRate);
    obj->velX -= racer->upX * (f64) pull;
    obj->velY -= racer->upY * (f64) pull;
    obj->velZ -= racer->upZ * (f64) pull;
    force = tickStep(racer->forwardSpeed * racer->forwardSpeed * 0.002f, updateRate);
    if (racer->forwardSpeed < 0.0f) {
        force = -force;
    }
    obj->velX -= racer->backX * force;
    obj->velY -= racer->backY * force;
    obj->velZ -= racer->backZ * force;
    force = tickStep(racer->sideSpeed * racer->sideSpeed * 0.01f, updateRate);
    if (racer->sideSpeed < 0.0f) {
        force = -force;
    }
    obj->velX -= racer->sideX * force;
    obj->velY -= racer->sideY * force;
    obj->velZ -= racer->sideZ * force;
    force = tickStep(racer->upSpeed * racer->upSpeed * 0.01f, updateRate);
    if (racer->upSpeed < 0.0f) {
        force = -force;
    }
    obj->velX -= racer->upX * force;
    obj->velY -= racer->upY * force;
    obj->velZ -= racer->upZ * force;
    racer->slideYaw = 0;
    racer->bodyYaw += tickEase(gRacerTurnYaw - racer->bodyYaw, 3);
    obj->trans.yaw = racer->heading + racer->bodyYaw;
    racer->lean += tickEase(gRacerTurnRoll - racer->lean, 3);
    obj->trans.roll = racer->groundRoll + racer->lean;
    dx = obj->velX;
    plane = obj->velZ;
    racer->bounceTime = 0;
    if (objectMove(obj, dx * updateRateF, obj->velY * updateRateF, plane * updateRateF) && gRacerPlayer != COMPUTER) {
        finished = TRUE;
    }
    if (gRacerPlayer == COMPUTER) {
        racerCollidePoint(obj, racer, updateRate);
    } else {
        racerCollideWheels(obj, racer, updateRate);
    }
    pull = 1.0f / updateRateF;
    dx = (obj->trans.x - prevX) * pull;
    obj->velY = (obj->trans.y - prevY) * pull;
    plane = (obj->trans.z - prevZ) * pull;
    obj->velX = dx;
    obj->velZ = plane;
    gRacerTransform.yaw = -obj->trans.yaw;
    gRacerTransform.pitch = -obj->trans.pitch;
    gRacerTransform.roll = 0;
    gRacerTransform.x = 0.0f;
    gRacerTransform.y = 0.0f;
    gRacerTransform.z = 0.0f;
    gRacerTransform.scale = 1.0f;
    mtxFromInverse(mtx, &gRacerTransform);
    guMtxXFMF(mtx, obj->velX, obj->velY, obj->velZ, &racer->sideSpeed, &racer->upSpeed, &racer->forwardSpeed);
    racerSetCameraMode(obj, racer, 6, updateRateF);
    if (obj->attach != NULL && racer->vehicleBefore == 0 && obj->attach->count >= 4) {
        node = obj->attach->objects[2];
        node->trans.yaw = 0;
        node = obj->attach->objects[3];
        node->trans.yaw = 0;
    }
    if (finished) {
        racer->vehicle = racer->vehicleBefore;
        racerPutAtLastCheckpoint(obj, racer);
        cameraMarkCut(cameraGetActive());
    }
}

/* @implements 0x8004D590 us racerUpdateLoopCamera
   WHAT IT DOES: moves the camera that follows a racer through a loop
   HOW: sits behind the racer along the camera's own axes, turning with its pitch and roll
   WAITS: no
   (the zoom changes nothing here)
   entry: ticks, object, racer; exit: gRacerCamera, the racer's camera yaw cameraYaw */
void racerUpdateLoopCamera(f32 updateRateF, Object *obj, Racer *racer) {
    s32 cell;
    s32 angle;
    s32 delta;
    s32 updateRate;
    f32 distance;
    f32 height;
    f32 x;
    f32 y;
    f32 z;
    MtxF mtx;

    distance = 120.0f;
    updateRate = updateRateF;
    if (gRacerCountdown > 60) {
        distance += (f32) (gRacerCountdown - 60) * 4.0f;
    }
    racer->cameraYaw = 0x8000 - racer->heading;
    if (cameraGetLayout() == 1) {
        distance = 160.0f;
    }
    height = 0.0f;
    bigRacerCamera(obj, &distance, &height);
    gRacerCamera->distance += (distance - gRacerCamera->distance) * tickShare(0.125f, updateRate);
    gRacerTransform.yaw = 0x8000 - gRacerCamera->trans.yaw;
    gRacerTransform.pitch = -gRacerCamera->trans.pitch;
    gRacerTransform.roll = 0;
    gRacerTransform.x = 0.0f;
    gRacerTransform.y = 0.0f;
    gRacerTransform.z = 0.0f;
    gRacerTransform.scale = 1.0f;
    mtxFromTransform(mtx, &gRacerTransform);
    guMtxXFMF(mtx, 0.0f, 0.0f, gRacerCamera->distance, &x, &y, &z);
    gRacerCamera->trans.x = obj->trans.x + x;
    gRacerCamera->trans.y = obj->trans.y + y;
    gRacerCamera->trans.z = obj->trans.z + z;
    guMtxXFMF(mtx, 0.0f, mathSinf(0x800) * gRacerCamera->distance, 0.0f, &x, &y, &z);
    gRacerCamera->trans.x += x;
    gRacerCamera->trans.y += y;
    gRacerCamera->trans.z += z;
    angle = -obj->trans.roll;
    delta = (angle & 0xFFFF) - (gRacerCamera->trans.roll & 0xFFFF);
    WRAP_ANGLE(delta)
    gRacerCamera->trans.roll += tickEase(delta, 3);
    angle = -obj->trans.pitch;
    delta = angle - (gRacerCamera->trans.pitch & 0xFFFF);
    WRAP_ANGLE(delta)
    gRacerCamera->trans.pitch += tickEase(delta, 3);
    gRacerCamera->trans.yaw = racer->cameraYaw;
    cell = blockAt(gRacerCamera->trans.x, gRacerCamera->trans.y, gRacerCamera->trans.z);
    if (cell != -1) {
        gRacerCamera->cell = cell;
    }
    racer->cameraYaw = gRacerCamera->trans.yaw;
    gRacerCamera->trans.x += gRacerCamera->glideX;
    gRacerCamera->trans.y += gRacerCamera->glideY;
    gRacerCamera->trans.z += gRacerCamera->glideZ;
}
