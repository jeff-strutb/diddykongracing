/* racerupdate.c: a racer from its start to each frame: how its object is set up, the update every
 * racer goes through before and after its vehicle's own, and the vehicle that carries another object.
 */
#include "bigracer.h"
#include "game.h"
#include "level.h"
#include "racercar.h"
#include "racerinput.h"
#include "assets.h"
#include "netrace.h"
#include "dsdrive.h"

#define LONGEST_LAP 36000               /* ten minutes, in sixtieths */
#define CHEAT_MIRROR_STICK 0x4
#define CHEAT_SHOW_PLACE 0x200
#define NO_RESULT -100
#define DS_UNIT 64.0f                   /* to one of this game */
#define DRIVES_AS_DS 100                /* in the place of a vehicle: dsdriver.c */

extern Vec3f gRacerWaterNormal;
extern s8 gRacerInWater;
extern s16 gStartBoostMark;
extern const WheelPoint *gRacerWheels;
extern f32 gRacerUnusedStat;
extern u8 gRacerLastLapMusic;
extern s8 gRacerSurface;
extern s8 gCameraFliesOut;
extern s8 gPlayerStartBoost;
s8 gBattleHunters[4];
extern s8 gRacerSurfaceCount;
extern s32 gCheckpointCount;
extern SurfaceHeight **gRacerSurfaces;

/* @implements 0x8004D95C us racerUpdateAsPlane
   WHAT IT DOES: moves a racer of kind 3 or 10 as a plane, and with it the object that carries it
   HOW: calls the plane's update as kind 10; the carrier (carrier) gets the racer's place and
        angles, and the racer's own frame runs on
   WAITS: no
   entry: ticks, ticks as a float, object, racer; exit: object, racer and carrier */
void racerUpdateAsPlane(s32 updateRate, f32 updateRateF, Object *obj, Racer *racer) {
    s16 frame;

    if (racer->vehicleSound != NULL) {
        vehicleSoundFree(obj);
    }
    if (challengeGet() && racer->vehicle == 10) {
        obj->interaction->flags = 0;
    }
    frame = obj->animFrame;
    racer->vehicle = 10;
    planeUpdate(updateRate, updateRateF, obj, racer);
    racer->vehicle = racer->vehicleBefore;
    obj->animationId = 0;
    if (racer->vehicle == 10) {
        if (racer->carrier != NULL) {
            racer->carrier->trans.x = obj->trans.x;
            racer->carrier->trans.y = obj->trans.y;
            racer->carrier->trans.z = obj->trans.z;
            racer->carrier->cell = obj->cell;
            racer->carrier->trans.yaw = obj->trans.yaw;
            racer->carrier->trans.pitch = obj->trans.pitch;
            racer->carrier->trans.roll = obj->trans.roll;
            obj->animationId = 0;
            obj->animFrame = frame + updateRate;
            objectFixAnimation(obj);
        }
    }
}

/* @implements 0x8004DAB0 us racerInit
   WHAT IT DOES: sets up a racer's object from its place in the level's map
   HOW: angles and player from the entry, the four wheels 30 above the start; a player's camera is
        put behind it at once
   WAITS: no
   entry: object, map entry; exit: object, racer and the racers' globals */
void racerInit(Object *obj, RacerEntry *entry) {
    Racer *racer;
    s32 player;
    s32 j;

    gHoverCameraRisesFast = 0;
    racer = obj->data.racer;
    obj->trans.yaw = entry->yaw;
    obj->trans.pitch = entry->pitch;
    obj->trans.roll = entry->roll;
    player = entry->player;
    racer->lapShown = 0;
    racer->stretch = 1.0f;
    racer->stretchWanted = 1.0f;
    if (player >= 0 && player < 4) {
        if (sharedTurn()) {
            player = 1 - player;
        }
        racer->playerIndex = player;
    } else {
        racer->playerIndex = COMPUTER;
    }
    racer->heading = obj->trans.yaw;
    racer->groundRoll = obj->trans.roll;
    racer->buoyancy = 0.5f;
    racer->cameraYaw = racer->heading;
    for (j = 0; j < 4; j++) {
        racer->wheelPlaces[j * 3] = obj->trans.x;
        racer->wheelPlaces[j * 3 + 1] = obj->trans.y + 30.0f;
        racer->wheelPlaces[j * 3 + 2] = obj->trans.z;
    }
    racer->prevX = obj->trans.x;
    racer->prevY = obj->trans.y;
    racer->prevZ = obj->trans.z;
    obj->interaction->x = obj->trans.x;
    obj->interaction->y = obj->trans.y;
    obj->interaction->z = obj->trans.z;
    racer->wheelsDown = 3;
    racer->racePlace = 1;
    racer->place = 1;
    racer->frameCount = racer->playerIndex * 5;
    racer->wayLeft = 1.0f;
    racer->ttCamNode = 0;
    racer->magnetSound = NULL;
    racer->shieldSound = NULL;
    racer->bananaSound = NULL;
    racer->itemSound = NULL;
    racer->bumpSound = NULL;
    racer->landSound = NULL;
    if (racer->playerIndex != COMPUTER && gRacerTalkState == 0) {
        cameraSetActive(player);
        gRacerCamera = cameraGetPlayer();
        gRacerCamera->trans.roll = 0;
        gRacerCamera->trans.pitch = 0x400;
        gRacerCamera->trans.yaw = racer->cameraYaw;
        gRacerCamera->mode = 0;
        gRacerCamera->cam_3C = 255;
        gRacerCamera->cam_3D = 255;
        gRacerCamera->cam_3E = 255;
        gRacerCamera->cam_3F = 255;
        gRacerCamera->cam_18 = 0.0f;
        gRacerCamera->clearX = 0.0f;
        gRacerCamera->clearY = 0.0f;
        gRacerCamera->clearZ = 0.0f;
        racerUpdateCamera(obj, racer, 1.0f);
    }
    if (gRacerTalkState == 0) {
        gCameraFliesOut = 0;
        gCameraFlight = 0;
        gRacersBrake = 0;
    }
    obj->interaction->flags = 5;
    obj->interaction->type = 0;
    obj->interaction->hitboxRadius = 15;
    obj->interaction->weight = 20;
    racer->skidFrames = 0;
    if (gRacerTalkState == 0) {
        racer->opacity = 255;
    }
    gStartBoostMark = 0;
    gRaceOpeningTime = 300.0f;
    racer->aiWant = 6;
    racer->aiTime = 100;
    gRacerLastLapMusic = 0;
    for (j = 0; j < 4; j++) {
        gBattleHunters[j] = 0;
    }
    racerAiLearn(0, NULL, 0);
    gCameraFliesOut = 4;
    gPlayerStartBoost = 0;
    racer->lamps = 0;
}

/* racerPutBack: a racer that has fallen under a track with a shape of the DS cartridge is put back on the last
   checkpoint it passed: some of those have no ground beside the road. A shape of this game has ground everywhere.
   Not before the race: a boss's race keeps its planes in the air beside the track until the countdown, and they fall
   Entry: object, racer; exit: both, standing over the road */
#define LOWEST_FALL 320.0f              /* under the lowest place of the track */
#define PUT_ABOVE 30.0f

static void racerPutBack(Object *obj, Racer *racer) {
    Checkpoint *point;
    s32 lane;
    s32 j;

    if (!levelGetHeader()->hasPits || gRacerCountdown != 0 || gCheckpointCount == 0
            || obj->trans.y >= trackGetLevelModel()->yMin - LOWEST_FALL) {
        return;
    }
    point = checkpointGet((racer->nextCheckpoint + gCheckpointCount - 1) % gCheckpointCount, racer->onBranch);
    lane = racer->pathIndex & 3;
    obj->trans.x = point->x + point->scale * point->dirZ * point->offsetX[lane];
    obj->trans.y = point->y + point->scale * point->offsetY[lane] + PUT_ABOVE;
    obj->trans.z = point->z - point->scale * point->dirX * point->offsetX[lane];
    obj->trans.yaw = point->obj->trans.yaw;
    obj->trans.pitch = 0;
    obj->trans.roll = 0;
    obj->velX = 0.0f;
    obj->velY = 0.0f;
    obj->velZ = 0.0f;
    obj->cell = blockAt(obj->trans.x, obj->trans.y, obj->trans.z);
    obj->interaction->x = obj->trans.x;
    obj->interaction->y = obj->trans.y;
    obj->interaction->z = obj->trans.z;
    racer->heading = obj->trans.yaw;
    racer->cameraYaw = obj->trans.yaw;
    racer->forwardSpeed = 0.0f;
    racer->sideSpeed = 0.0f;
    racer->tumbling = 0;
    racer->prevX = obj->trans.x;
    racer->prevY = obj->trans.y;
    racer->prevZ = obj->trans.z;
    for (j = 0; j < 4; j++) {
        racer->wheelPlaces[j * 3] = obj->trans.x;
        racer->wheelPlaces[j * 3 + 1] = obj->trans.y + 30.0f;
        racer->wheelPlaces[j * 3 + 2] = obj->trans.z;
    }
}

/* @implements 0x8004DE38 us racerUpdate
   WHAT IT DOES: a racer's frame: limits, timers, the pad, water, its vehicle, the checkpoints,
                 laps, sounds and the camera
   HOW: a racer without a player goes to racerUpdateComputer instead; one that has finished keeps its
        player for the camera but is driven by the computer
   WAITS: no
   entry: object, ticks; exit: object, racer and the racers' globals */
void racerUpdate(Object *obj, s32 updateRate) {
    s32 temp;
    s32 checkpoints;
    s32 mode;
    s32 i;
    f32 updateRateF;
    f32 waterHeight;
    s32 held;
    f32 prevX;
    f32 prevY;
    f32 prevZ;
    f32 across;
    f32 step;
    LevelHeader *level;
    Checkpoint *checkpoint;
    f32 limit;
    Racer *racer;
    const s8 *heights;
    ObjectEntry marker;
    DsVec place;
    fx32 height;

    gRacerViews = cameraGetLayout() + 1;
    gRacerSurface = 0;
    gRacerCountdown = raceCountdown();
    updateRateF = updateRate;
    racer = obj->data.racer;
    racerPutBack(obj, racer);
    if (obj->velX > 50.0) {
        obj->velX = 50.0f;
    }
    if (obj->velY > 50.0) {
        obj->velY = 50.0f;
    }
    if (obj->velZ > 50.0) {
        obj->velZ = 50.0f;
    }
    if (obj->velX < -50.0) {
        obj->velX = -50.0f;
    }
    if (obj->velY < -50.0) {
        obj->velY = -50.0f;
    }
    if (obj->velZ < -50.0) {
        obj->velZ = -50.0f;
    }
    if (racer->forwardSpeed > 50.0) {
        racer->forwardSpeed = 50.0f;
    }
    if (racer->sideSpeed > 50.0) {
        racer->sideSpeed = 50.0f;
    }
    if (racer->forwardSpeed < -50.0) {
        racer->forwardSpeed = -50.0f;
    }
    if (racer->sideSpeed < -50.0) {
        racer->sideSpeed = -50.0f;
    }
    if (racer->wayLeft < -1.0) {
        racer->wayLeft = -1.0f;
    }
    if (racer->wayLeft > 2.0) {
        racer->wayLeft = 2.0f;
    }
    if (racer->boxEffect == 1) {
        racer->tumbling = 0;
    }
    racer->bumpPause -= updateRate;
    if (racer->bumpPause < 0) {
        racer->bumpPause = 0;
    }
    obj->particleFlags = 0;
    if (racer->fullUpdateTime > 0) {
        racer->fullUpdateTime -= updateRate;
    } else {
        racer->fullUpdateTime = 0;
    }
    level = levelGetHeader();
    gRacerMaxHeight = level->maxHeight;
    if (gDsGround != NULL && gDsGround->lidCount != 0) {
        dsVecSet(&place, obj->trans.x * DS_UNIT, obj->trans.y * DS_UNIT, obj->trans.z * DS_UNIT);
        if (dsLidHeight(&place, &height)) {
            gRacerMaxHeight = height / DS_UNIT;
        }
    }
    racer->aNotHeld = 0;
    if (racer->playerIndex == COMPUTER) {
        racerUpdateComputer(obj, racer, updateRate, updateRateF);
        return;
    }
    if (gRacerCountdown == 0 && racer->playerIndex == 0) {
        if (menuActiveCodes() & CHEAT_SHOW_PLACE) {
            printText("%.1f,%.1f,%.1f\n", obj->trans.x, obj->trans.y, obj->trans.z);
        }
    }
    printSetBackground(0, 0, 0, 128);
    if (challengeGet()) {
        gCameraFlight = 0;
    }
    mode = gameGetMode();
    if (gRacerCountdown == 0) {
        if (gRaceOpeningTime > 0.0) {
            gRaceOpeningTime -= updateRateF;
        } else {
            gRaceOpeningTime = 0.0f;
        }
    } else {
        racer->aiTime = randomRange(-60, 60) + 120;
    }
    if (racer->hitTime > 0) {
        racer->hitTime -= updateRate;
    } else {
        racer->hitTime = 0;
    }
    gRacerStats = assetGet(9);
    gRacerGravity = gRacerStats[characterLike(racer->characterId)] * 0.45;
    if (racer->slowTime > 0) {
        gRacerGravity = -0.02f;
    }
    gRacerStats = assetGet(10);
    gRacerHandling = gRacerStats[characterLike(racer->characterId)];
    gRacerStats = assetGet(11);
    gRacerUnusedStat = gRacerStats[characterLike(racer->characterId)];
    if (racer->boxEffect == 3) {
        gRacerGravity *= (f32) racer->boxStrength / 256;
    }
    if (racer->boxEffect == 1) {
        gRacerGravity -= gRacerGravity * racer->boxStrength / 128;
        if (racer->slowTime > 0) {
            gRacerGravity = -gRacerGravity;
        }
    }
    step = tickShare(0.125f, updateRate);
    if (racer->boxEffect == 2) {
        racer->boxPushX += (mathSinf(racer->boxStrength << 8) * 4.0f - racer->boxPushX) * step;
        racer->boxPushZ += (mathCosf(racer->boxStrength << 8) * 4.0f - racer->boxPushZ) * step;
    } else {
        racer->boxPushX -= racer->boxPushX * step;
        racer->boxPushZ -= racer->boxPushZ * step;
    }
    gRacerStats = assetGet(obj->header->stepLists);
    gRacerWheels = assetGet(obj->header->wheelPoints);
    if (obj->velY < 4.0 && (racer->wheelsDown >= 3 || racer->waterDepth != 0.0)) {
        racer->tumbling = 0;
    }
    prevX = obj->trans.x;
    prevY = obj->trans.y;
    prevZ = obj->trans.z;
    if (racer->placeChangeTime > 0) {
        racer->placeChangeTime -= updateRate;
        if (racer->placeChangeTime < 0) {
            racer->placeChangeTime = 0;
        }
    }
    cameraSetActive(racer->playerIndex);
    gRacerCamera = cameraGetPlayer();
    racer->frameCount += gTickWhole;
    gRacerPlayer = racer->playerIndex;
    if (racer->finished == 1 || mode == 1) {
        racer->pathIndex = 1;
        racer->playerIndex = COMPUTER;
        racer->aiWant = 0;
        if (racer->shieldTime > 5) {
            racer->shieldTime = 5;
        }
    }
    if (racer->playerIndex != COMPUTER) {
        if (racer->door == 0) {
            temp = racer->playerIndex;
            if (sharedTurn()) {
                temp = 1 - temp;
            }
            gRacerStickX = joypadStickX(temp);
            if (menuActiveCodes() & CHEAT_MIRROR_STICK) {
                gRacerStickX = -gRacerStickX;
            }
            gRacerStickY = joypadStickY(temp);
            gRacerButtons = joypadHeld(temp);
            gRacerButtonsPressed = joypadNew(temp);
            gRacerButtonsReleased = joypadLetGo(temp);
        } else {
            racerDriveIntoDoor(racer, updateRate);
        }
    } else {
        racerAiUpdate(obj, racer, updateRate);
    }
    if (!(gRacerButtons & PAD_A)) {
        racer->aNotHeld = 1;
    }
    if (cameraInCutscene() || gRacerCountdown == 100 || racer->tumbling != 0 || gRacersBrake != 0 || racer->holder != NULL || (racer->slowTime > 0 && !dsDrives(racer))) {
        gRacerStickX = 0;
        gRacerStickY = 0;
        gRacerButtons = 0;
        gRacerButtonsPressed = 0;
        gRacerButtonsReleased = 0;
        racer->steering = 0;
    }
    if (racer->slowTime > 0 && !dsDrives(racer)) {
        racer->slowTime -= updateRate;
        racer->forwardSpeed *= tickKeep(0.9f, updateRate);
        obj->velX *= tickKeep(0.87f, updateRate);
        if (obj->velY > 2.0f) {
            obj->velY = 2.0f;
        }
        obj->velZ *= tickKeep(0.87f, updateRate);
    }
    if (racer->darkTime > 0) {
        racer->stickShakeTime = racer->darkTime;
        racer->darkTime -= updateRate;
    }
    if (racer->stickShakeTime > 0) {
        temp = racer->stickShakeTime & 0xF;
        racer->stickShakeTime -= updateRate;
        if (temp < (racer->stickShakeTime & 0xF)) {
            racer->stickShake = randomRange(-80, 80);
        }
        gRacerStickX += racer->stickShake;
    } else {
        racer->stickShakeTime = 0;
    }
    if (racer->magnetTime != 0) {
        racerUpdateMagnet(obj, racer, updateRate);
    }
    if (gRacerCountdown != 0) {
        if (level->raceType == 0 || level->raceType == 3 || level->raceType == 8) {
            gRacerStickX = 0;
            gRacerStickY = 0;
            gRacerButtons = 0;
        }
    }
    if (gRacerCountdown == 0 && racer->lapShown < level->laps) {
        if (racer->lapTimes[racer->lapShown] < LONGEST_LAP - updateRate) {
            racer->lapTimes[racer->lapShown] += updateRate;
        } else {
            racer->lapTimes[racer->lapShown] = LONGEST_LAP;
        }
    }
    if (gRacerPlayer != COMPUTER) {
        gRacerCamera = cameraGetPlayer();
    }
    gRacerSurfaceCount = surfaceHeightsAt(obj->cell, obj->trans.x, obj->trans.z, &gRacerSurfaces);
    if (gRacerSurfaceCount != 0) {
        for (i = 0; i < gRacerSurfaceCount; i++) {
            if (gRacerSurfaces[i]->surface == SURFACE_15 && gRacerSurfaces[i]->y < gRacerMaxHeight) {
                gRacerMaxHeight = gRacerSurfaces[i]->y;
            }
        }
    }
    if (racer->vehicle != 1) {
        waterHeight = -10000.0f;
        gRacerInWater = surfaceFindWater(obj->trans.y, &waterHeight, &gRacerWaterNormal.x);
        if (gRacerInWater != 0) {
            if (obj->trans.y - 5.0f < waterHeight) {
                racer->floatTime = 5;
                racer->waterDepth = waterHeight - (obj->trans.y - 5.0f);
            } else {
                racer->waterDepth = 0.0f;
            }
        } else if (racer->floatTime > 0) {
            racer->floatTime -= gTickWhole;
        } else {
            racer->waterDepth = 0.0f;
        }
        if (racer->floatTime > 0 && obj->trans.y < waterHeight + 5.0f) {
            obj->interaction->flags |= 0x10;
        } else {
            obj->interaction->flags &= 0xFFEF;
        }
    }
    hitSetMode(0);
    switch (dsDriverTakes(racer) ? DRIVES_AS_DS : racer->vehicle) {
        case DRIVES_AS_DS:
            dsDriverUpdate(updateRate, updateRateF, obj, racer);
            break;
        case 0:
            carUpdate(updateRate, updateRateF, obj, racer);
            break;
        case 4:
            racerUpdateLoop(updateRate, updateRateF, obj, racer);
            break;
        case 1:
            hoverUpdate(updateRate, updateRateF, obj, racer);
            break;
        case 2:
            planeUpdate(updateRate, updateRateF, obj, racer);
            break;
        case 3:
        case 10:
            racerUpdateAsPlane(updateRate, updateRateF, obj, racer);
            break;
        case 5:
            bossClimbUpdate(updateRate, updateRateF, obj, racer, &gRacerButtons, &gRacerButtonsPressed, &gRacerCountdown);
            break;
        case 6:
            bossWallUpdate(updateRate, updateRateF, obj, racer, &gRacerButtons, &gRacerButtonsPressed, &gRacerCountdown);
            break;
        case 7:
        case 8:
            bossHoverUpdate(updateRate, updateRateF, obj, racer, &gRacerButtons, &gRacerStickX, &gRacerCountdown);
            break;
        case 11:
            bossDropUpdate(updateRate, updateRateF, obj, racer, &gRacerButtons, &gRacerButtonsPressed, &gRacerCountdown);
            break;
        case 12:
            bossDiveUpdate(updateRate, updateRateF, obj, racer, &gRacerButtons, &gRacerButtonsPressed, &gRacerCountdown);
            break;
        case 13:
            bossFinalUpdate(updateRate, updateRateF, obj, racer, &gRacerButtons, &gRacerButtonsPressed, &gRacerCountdown);
            break;
    }
    if (racer->magnetTime == 0 && racer->magnetSound != NULL) {
        soundStop(racer->magnetSound);
        racer->magnetSound = NULL;
    }
    if (level->speedLimit != 0) {
        limit = level->speedLimit;
        if (racer->forwardSpeed > limit) {
            racer->forwardSpeed = limit;
        }
        if (racer->forwardSpeed < -limit) {
            racer->forwardSpeed = -limit;
        }
    }
    if (mode != 1 || raceIsScene()) {
        vehicleSoundUpdate(obj, gRacerButtonsPressed, gRacerButtons, updateRate);
    }
    across = racer->wayLeft;
    temp = checkpointPassed(racer->nextCheckpoint, obj, prevX, prevY, prevZ, &racer->wayLeft, &racer->onBranch);
    if (temp == NO_RESULT) {
        racerStepBack(racer);
    }
    checkpoint = checkpointGet(racer->nextCheckpoint, racer->onBranch);
    if (racer->playerIndex == COMPUTER && checkpoint->kind[racer->pathIndex] == 5 && racer->floatTime != 0) {
        racer->onBranch = 1;
    }
    if (checkpoint->kind[racer->pathIndex] == 6) {
        racer->lap = level->laps + 1;
    }
    if (temp == 0) {
        if (racer->playerIndex == COMPUTER && checkpoint->kind[racer->pathIndex] == 2) {
            racer->onBranch = 1;
        }
        checkpoints = checkpointCount();
        racer->nextCheckpoint++;
        if (racer->nextCheckpoint >= checkpoints) {
            racer->nextCheckpoint = 0;
            if (racer->checkpointsPassed > 0 && racer->lap < 120) {
                racer->lap++;
            }
            if (racer->playerIndex != COMPUTER && racer->lap + 1 == level->laps && gRacerLastLapMusic == 0 && levelGetType() == 0) {
                if (!netRaceIsOn() || racer->playerIndex == netRaceLocal()) {
                    musicScaleTempo(1.12f);
                }
                gRacerLastLapMusic = 1;
            }
        }
        if (challengeGet() && gRacerPlayer != COMPUTER) {
            checkpoint = checkpointGet(racer->nextCheckpoint, racer->onBranch);
            if (racer->markerOrLoopNode == NULL) {
                marker.x = 0;
                marker.y = 0;
                marker.z = 0;
                marker.objectId = 134;
                marker.size = 8;
                racer->markerOrLoopNode = objectSpawn(&marker, 1);
                if (racer->markerOrLoopNode != NULL) {
                    racer->markerOrLoopNode->entry = NULL;
                    racer->markerOrLoopNode->opacity = 128;
                }
            }
            if (racer->markerOrLoopNode != NULL) {
                racer->markerOrLoopNode->trans.x = checkpoint->obj->trans.x;
                racer->markerOrLoopNode->trans.y = checkpoint->obj->trans.y;
                if (racer->vehicle == 0) {
                    racer->markerOrLoopNode->trans.y -= 30.0;
                }
                racer->markerOrLoopNode->trans.z = checkpoint->obj->trans.z;
                racer->markerOrLoopNode->trans.yaw = checkpoint->obj->trans.yaw;
                racer->markerOrLoopNode->trans.pitch = checkpoint->obj->trans.pitch;
                racer->markerOrLoopNode->cell = checkpoint->obj->cell;
                objectNewSerial(racer->markerOrLoopNode);
            }
        }
        if (racer->checkpointsPassed < (level->laps + 3) * checkpoints) {
            racer->checkpointsPassed++;
        }
        racer->checkpointDistance = 10000;
    } else {
        if (racer->playerIndex == COMPUTER && across < racer->wayLeft) {
            racer->wayLeft = across;
        }
        racer->checkpointDistance = temp;
    }
    if (challengeGet()) {
        if (racer->markerOrLoopNode != NULL) {
            racer->markerOrLoopNode->animFrame += updateRate * 8;
        }
        if (racer->pathSide > 400 || racer->pathSide < -400) {
            challengeEnd(2);
        }
    }
    musicZonesUpdate(obj, prevX, prevY, prevZ, updateRate);
    racerFollowPath(obj, racer, updateRate);
    if (racer->finished == 1 && racer->finishedTime < 60) {
        racer->finishedTime += updateRate;
    }
    if (racer->bananasToDrop > 0) {
        racerDropBananas(obj, racer, racer->bananasToDrop);
    }
    racer->playerIndex = gRacerPlayer;
    racerUpdateCamera(obj, racer, updateRateF);
    gCameraFliesOut = 0;
    if (racer->holder != NULL) {
        racer->holder = NULL;
        racer->forwardSpeed = 0.0f;
        racer->sideSpeed = 0.0f;
    }
    if (racer->stretch <= racer->stretchWanted) {
        step = 0.02f;
    } else {
        step = -0.02f;
    }
    racer->stretch += ((racer->stretchWanted - racer->stretch) * 0.125 + step) * (tickShare(0.25f, updateRate) * 8.0f);
    if ((step < 0.0f && racer->stretch <= racer->stretchWanted) || (step > 0.0f && racer->stretch >= racer->stretchWanted)) {
        racer->stretch = racer->stretchWanted;
        racer->stretchWanted = 1.0f;
    }
    temp = (racer->headYawWanted - racer->headYaw) >> 2;
    if (temp > 0x800) {
        temp = 0x800;
    }
    if (temp < -0x800) {
        temp = -0x800;
    }
    racer->headYaw += tickSplit(temp);
    held = gRacerButtonsPressed & PAD_R;
    if (held && racer->doubleTapTime != 0) {
        racer->trickWanted = 1;
        racer->doubleTapTime = 0;
    } else if (held) {
        racer->doubleTapTime = 22;
    }
    if (racer->doubleTapTime > 0) {
        racer->doubleTapTime -= updateRate;
    } else {
        racer->doubleTapTime = 0;
    }
    if (racer->shieldTime > 0) {
        if (racer->shieldTime > 60) {
            if (racer->shieldSound != NULL) {
                soundPointMove(racer->shieldSound, obj->trans.x, obj->trans.y, obj->trans.z);
            } else if (racer->vehicleSound != NULL || objectIsBigRacer(obj)) {
                soundPointPlay(159, obj->trans.x, obj->trans.y, obj->trans.z, 1, &racer->shieldSound);
            }
        } else if (racer->shieldSound != NULL) {
            soundPointStop(racer->shieldSound);
            racer->shieldSound = NULL;
        }
        racer->shieldTime -= updateRate;
        if (racer->shieldTime <= 0) {
            racer->shieldKind = 0;
        }
    }
    if (racer->bananaSound != NULL) {
        soundPointMove(racer->bananaSound, obj->trans.x, obj->trans.y, obj->trans.z);
    }
    if (raceIsTimeTrial() && racer->playerIndex == 0 && gRacerCountdown == 0) {
        ghostRecord(obj, updateRate);
    }
    if (racer->voiceSound != NULL) {
        soundPointMove(racer->voiceSound, obj->trans.x, obj->trans.y, obj->trans.z);
    }
    gRacersBrake = 0;
    if (racer->positionArrow != NULL && gRacerCountdown == 0) {
        racer->positionArrow->trans.x = obj->trans.x;
        heights = assetGet(ASSET_ARROW_HEIGHTS);
        racer->positionArrow->trans.y = heights[characterLike(racer->characterId)] + obj->trans.y;
        racer->positionArrow->trans.z = obj->trans.z;
        racer->positionArrow->trans.scale = obj->cameraDistance / ARROW_DEPTH;
        if ((cameraGetLayout() == 0 && obj->cameraDistance < ARROW_NEAREST) || (menuActiveCodes() & CHEAT_MIRROR_STICK)) {
            racer->positionArrow->trans.flags |= 0x4000;
        }
        if (racer->positionArrow->trans.scale < 1.0) {
            racer->positionArrow->trans.scale = 1.0f;
        }
        racer->positionArrow = NULL;
    }
    racer->boxEffect = 255;
    racerUpdateBrakeCount(racer);
    if (racer->nextSound != 0) {
        if (updateRate < racer->nextSoundDelay) {
            racer->nextSoundDelay -= updateRate;
        } else {
            racer->nextSoundDelay = 0;
            if (racer->playerIndex == COMPUTER) {
                soundPointPlay(racer->nextSound, obj->trans.x, obj->trans.y, obj->trans.z, 4, NULL);
            } else {
                soundPlayAt(racer->nextSound, obj->trans.x, obj->trans.y, obj->trans.z, NULL);
            }
            racer->nextSound = 0;
        }
    }
    if ((level->raceType & 0x40) && level->raceType != 66) {
        racer->arenaFloor = nodeZoneAt(obj->trans.y);
    } else {
        racer->arenaFloor = 0;
    }
    if (racer->lapShown < racer->lap) {
        racer->lapShown = racer->lap;
    }
}

/* @implements 0x8004F77C us racerUpdateBrakeCount
   WHAT IT DOES: notes whether B is held and counts up to 2 while it is, down to 0 when not
   HOW: all in lamps: the count in the low 4 bits, B in bit 7. It goes by one each thirtieth of a second
   WAITS: no
   entry: racer; exit: lamps */
void racerUpdateBrakeCount(Racer *racer) {
    s32 count;

    racer->lamps &= ~0x80;
    if (gRacerButtons & PAD_B) {
        racer->lamps |= 0x80;
    }
    count = racer->lamps & 0xF;
    if (!gTickWhole) {
        return;
    }
    if (racer->lamps & 0xC0) {
        count++;
        if (count > 2) {
            count = 2;
        }
    } else {
        count--;
        if (count < 0) {
            count = 0;
        }
    }
    racer->lamps = (racer->lamps & 0xFFF0) | count;
}
