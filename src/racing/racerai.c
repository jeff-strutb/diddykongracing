/* racerai.c: the racers the computer drives. A near one is driven like a player's, by made-up
 * buttons; one far from every player only slides along the track's middle line. Also the drive into
 * a door to another level.
 */
#include "game.h"
#include "racepath.h"
#include "level.h"

#define PATH_POINTS 5
#define RACE_FAR_DISTANCE 160000.0      /* 400 squared */

extern s32 gCodeCheckSize;                  /* the bytes of goldenBalloonUpdate */
extern s16 gCodeCheckHeadTurn;                  /* not 0: that code was changed, and racers turn their heads */
extern f32 gSurfaceDrag;
extern s32 gCodeCheckSum;                  /* the sum of its bytes */
extern u8 gDoorFade[];                 /* the fade when a racer drives into a door */
extern Camera *gRacerCamera;              /* the camera of the racer that is updated */
extern s32 gRacerButtons;                  /* buttons held */
extern s32 gRacerButtonsPressed;                  /* buttons pressed this frame */
extern s32 gRacerButtonsReleased;                  /* buttons let go this frame */
extern s32 gRacerStickX;                  /* the stick across */
extern s32 gRacerStickY;                  /* the stick up */
extern s32 gRacerCountdown;                  /* frames until the race starts */
extern f32 gRaceOpeningTime;
extern s32 gRacerPlayer;                  /* the player whose racer is updated, -1: the computer's */
extern f32 *gRacerStats;                 /* the table last asked for */
extern f32 *gRacerWheels;
extern f32 gRacerGravity;                  /* the character's three values */
extern f32 gRacerHandling;
extern f32 gRacerUnusedStat;
extern s8 gCameraFliesOut;
extern s8 gRacersBrake;
extern s8 gRacerSurfaceCount;                   /* how many heights of water */
extern s32 gRacerSurfaces;                  /* and where they are */

void soundStop(void *sound);
void vehicleSoundUpdate(Object *obj, s32 pressed, s32 held, s32 updateRate);
void soundPointPlay(u16 soundId, f32 x, f32 y, f32 z, u8 kind, void **handle);
void soundPointMove(void *sound, f32 x, f32 y, f32 z);
void soundPointStop(void *sound);
s32 objectMove(Object *obj, f32 dx, f32 dy, f32 dz);
s32 checkpointPassed(s32 checkpoint, Object *obj, f32 x, f32 y, f32 z, f32 *distance, u8 *otherWay);
void musicZonesUpdate(Object *obj, f32 x, f32 y, f32 z, s32 updateRate);
Checkpoint *checkpointGet(s32 index, s32 otherWay);
s32 checkpointCount(void);
Object **racersGet(s32 *count);
void *assetGet(s32 table);
f32 curveAtWithSlope(f32 *points, s32 index, f32 t, f32 *slope);
s32 challengeGet(void);
s32 bossRaceGet(void);
void hitSetMode(s32 on);
s32 surfaceHeightsAt(s32 cell, f32 x, f32 z, s32 *heights);
void goldenBalloonUpdate(void);
void racerAiPlan(Object *obj, Racer *racer, s32 updateRate);
void racerAiUpdate(Object *obj, Racer *racer, s32 updateRate);
void hoverUpdate(s32 updateRate, f32 updateRateF, Object *obj, Racer *racer);
void planeUpdate(s32 updateRate, f32 updateRateF, Object *obj, Racer *racer);
void racerUpdateLoop(s32 updateRate, f32 updateRateF, Object *obj, Racer *racer);
void racerUpdateAsPlane(s32 updateRate, f32 updateRateF, Object *obj, Racer *racer);
void racerUpdateBrakeCount(Racer *racer);
void carUpdate(s32 updateRate, f32 updateRateF, Object *obj, Racer *racer);
void racerUseItem(Object *obj, Racer *racer, s32 updateRate);
void racerUpdateMagnet(Object *obj, Racer *racer, s32 updateRate);
void racerDropBananas(Object *obj, Racer *racer, s32 number);
void bossClimbUpdate(s32 updateRate, f32 updateRateF, Object *obj, Racer *racer, s32 *held, s32 *pressed, s32 *startTimer);
void bossWallUpdate(s32 updateRate, f32 updateRateF, Object *obj, Racer *racer, s32 *held, s32 *pressed, s32 *startTimer);
void bossHoverUpdate(s32 updateRate, f32 updateRateF, Object *obj, Racer *racer, s32 *held, s32 *stick, s32 *startTimer);
void bossDropUpdate(s32 updateRate, f32 updateRateF, Object *obj, Racer *racer, s32 *held, s32 *pressed, s32 *startTimer);
void bossDiveUpdate(s32 updateRate, f32 updateRateF, Object *obj, Racer *racer, s32 *held, s32 *pressed, s32 *startTimer);
void bossFinalUpdate(s32 updateRate, f32 updateRateF, Object *obj, Racer *racer, s32 *held, s32 *pressed, s32 *startTimer);
s32 cameraInCutscene(void);
LevelHeader *levelGetHeader(void);
void raceTakeExit(ObjectEntry *entry);
s32 gameGetMode(void);
void gameHoldPause(s32 on);
s32 randomRange(s32 low, s32 high);
s32 mathAtan2f(f32 x, f32 z);
f32 mathSinf(s16 angle);
f32 mathCosf(s16 angle);
void emittersUpdateRacer(Object *obj, s32 updateRate);
s32 transitionBegin(void *fade);
f32 sqrtf(f32 x);

void racerSlideAlong(Object *obj, Racer *racer, s32 updateRate, f32 updateRateF);
void racerStepBack(Racer *racer);

/* @implements 0x8005A3B0 us racersHold
   WHAT IT DOES: sets a mark the racers' update reads
   HOW: to 1; the update takes it away again
   WAITS: no
   entry: nothing; exit: the mark */
void racersHold(void) {
    gRacersBrake = 1;
}

/* @implements 0x8005A3C0 us cameraFlyOut
   WHAT IT DOES: makes the cameras' flight run backwards
   HOW: by the mark racerUpdateCamera reads
   WAITS: no
   entry: nothing; exit: the mark */
void cameraFlyOut(void) {
    gCameraFliesOut = 1;
}

/* @implements 0x8005A3D0 us racerCheckCode
   WHAT IT DOES: finds out whether a function of the game was changed
   HOW: adds up its bytes; another sum makes every computer racer's head turn
   WAITS: no
   entry: the code; exit: the mark */
void racerCheckCode(void) {
    s32 i;
    s32 sum;
    u8 *code;

    sum = 0;
    code = (u8 *) &goldenBalloonUpdate;
    for (i = 0; i < gCodeCheckSize; i++) {
        sum += code[i];
    }
    if (sum != gCodeCheckSum) {
        gCodeCheckHeadTurn = 0x800;
    }
}

/* @implements 0x8005A424 us racerDriveIntoDoor
   WHAT IT DOES: drives a player's racer through a door and changes the level
   HOW: steers along the door's direction at a slow speed, the camera beside it; once it is straight
   the screen fades, and when the time has run down the door's level is asked for
   WAITS: no
   entry: the racer with its door, frames; exit: the made-up buttons, the camera */
void racerDriveIntoDoor(Racer *racer, s32 updateRate) {
    f32 *direction;
    s32 angle;

    direction = ((Object *) racer->door)->data.any;
    racer->playerIndex = -1;
    angle = (u16) mathAtan2f(direction[0], direction[2]) - (racer->heading & 0xFFFF);
    WRAP_ANGLE(angle)
    angle = -angle;
    gRacerStickX = angle >> 5;
    gRacerButtonsPressed = 0;
    gRacerButtonsReleased = 0;
    gRacerButtons = 0;
    gRacerStickY = 0;
    if (racer->forwardSpeed > -4.0) {
        gRacerButtons |= BUTTON_A;
    } else if (racer->forwardSpeed < -5.0) {
        gRacerButtons |= BUTTON_B;
    }
    gRacerCamera->trans.x += direction[0] * updateRate * 1.5;
    gRacerCamera->trans.z += direction[2] * updateRate * 1.5;
    if (gRacerStickX > 75) {
        gRacerStickX = 75; gRacerButtons |= BUTTON_A | BUTTON_B;
    }
    if (gRacerStickX < -75) {
        gRacerStickX = -75;
        gRacerButtons |= BUTTON_A | BUTTON_B;
    }
    if (racer->doorTime < -1) {
        racer->doorTime += updateRate;
        if (racer->doorTime >= 0) {
            racer->doorTime = -1;
        }
    }
    if ((racer->doorTime < -1 && gRacerStickX < 10 && gRacerStickX > -10) || racer->doorTime == -1) {
        if (cameraInCutscene() == 0) {
            transitionBegin(gDoorFade);
        }
        racer->doorTime = 60 - updateRate;
    }
    gameHoldPause(1);
    if (racer->doorTime > 0) {
        racer->doorTime -= updateRate;
        if (racer->doorTime <= 0) {
            raceTakeExit(((Object *) racer->door)->entry);
            racer->doorTime = 0;
        }
    }
}

/* @implements 0x8005A6F0 us racerUpdateComputer
   WHAT IT DOES: everything a computer racer does in a frame
   HOW: with a player near, or for 30 frames after, its driver makes buttons and its vehicle's own
   update drives it; else it slides along the line; then its checkpoint and lap, bananas, shield,
   voice, head and the mark over it
   WAITS: no
   entry: the racer, frames twice; exit: the racer */
void racerUpdateComputer(Object *obj, Racer *racer, s32 updateRate, f32 updateRateF) {
    s32 n;                      /* a counter, how the checkpoint was passed, the head's turn */
    Racer *other;
    s32 paused;
    s32 count;
    f32 oldX;
    f32 oldY;
    f32 oldZ;
    f32 oldDistance;
    f32 step;
    f32 nearest;
    f32 dz;
    LevelHeader *level;
    Object *playerOne;
    Object *playerTwo;
    s32 checkpoints;
    Object **racers;
    Checkpoint *point;
    s8 *heights;                /* of the mark, by the character */

    gRacerPlayer = -1;
    paused = gameGetMode();
    level = levelGetHeader();
    if (racer->bumpPause > 0) {
        racer->bumpPause -= updateRate;
    } else {
        racer->bumpPause = 0;
    }
    if (gRacerCountdown != 0) {
        racer->aiTime = randomRange(-60, 60) + 120;
    }
    if (racer->hitTime > 0) {
        racer->hitTime -= updateRate;
    } else {
        racer->hitTime = 0;
    }
    gRacerStats = assetGet(9);
    gRacerGravity = gRacerStats[racer->characterId] * 0.45;
    if (racer->slowTime > 0) {
        gRacerGravity = -0.02f;
    }
    gRacerStats = assetGet(10);
    gRacerHandling = gRacerStats[racer->characterId];
    gRacerStats = assetGet(11);
    gRacerUnusedStat = gRacerStats[racer->characterId];
    oldX = obj->trans.x;
    oldY = obj->trans.y;
    oldZ = obj->trans.z;
    if (racer->placeChangeTime > 0) {
        racer->placeChangeTime -= updateRate;
        if (racer->placeChangeTime < 0) {
            racer->placeChangeTime = 0;
        }
    }
    racer->frameCount++;
    if (challengeGet() != 0 || bossRaceGet() != 0 || racer->vehicle == 4 || gRaceOpeningTime > 120.0f
        || gRacerCountdown != 0 || (level->raceType & 0x40)) {
        racer->fullUpdateTime = 30;
    }
    nearest = 1000000.0f;
    if (racer->fullUpdateTime == 0) {
        racers = racersGet(&count);
        playerTwo = NULL;
        playerOne = NULL;
        for (n = 0; n < count; n++) {
            other = racers[n]->data.racer;
            if (other->playerIndex == 0) {
                playerOne = racers[n];
            }
            if (other->playerIndex == 1) {
                playerTwo = racers[n];
            }
        }
        if (playerOne != NULL) {
            nearest = playerOne->trans.x - obj->trans.x;
            dz = playerOne->trans.z - obj->trans.z;
            nearest = nearest * nearest + dz * dz;
        }
        if (playerTwo != NULL && nearest >= RACE_FAR_DISTANCE) {
            nearest = playerTwo->trans.x - obj->trans.x;
            dz = playerTwo->trans.z - obj->trans.z;
            nearest = nearest * nearest + dz * dz;
        }
    }
    if (racer->slowTime > 0) {
        racer->slowTime -= updateRate;
        racer->forwardSpeed *= 0.8f;
    }
    if (racer->darkTime > 0) {
        racer->stickShakeTime = racer->darkTime;
        racer->darkTime -= updateRate;
    }
    if (racer->fullUpdateTime == 0 && nearest < RACE_FAR_DISTANCE) {
        racer->fullUpdateTime = 30;
    }
    if (racer->fullUpdateTime != 0) {
        racerAiUpdate(obj, racer, updateRate);
        if (!(gRacerButtons & BUTTON_A)) {
            racer->aNotHeld = 1;
        }
        if (racer->boxEffect == 3) {
            gRacerGravity *= (f32) (u32) racer->boxStrength / 256;
        }
        if (racer->boxEffect == 1) {
            gRacerGravity -= gRacerGravity * (u32) racer->boxStrength / 128;
            if (racer->slowTime > 0) {
                gRacerGravity = -gRacerGravity;
            }
            gRacerStickY = 60;
        }
        if (racer->boxEffect == 2) {
            racer->boxPushX += (mathSinf(racer->boxStrength << 8) * 4.0f - racer->boxPushX) * 0.0625 * updateRateF;
            racer->boxPushZ += (mathCosf(racer->boxStrength << 8) * 4.0f - racer->boxPushZ) * 0.0625 * updateRateF;
        } else {
            racer->boxPushX -= racer->boxPushX * 0.0625 * updateRateF;
            racer->boxPushZ -= racer->boxPushZ * 0.0625 * updateRateF;
        }
        gRacerHandling = 1.0f;
        gRacerStats = assetGet(33);
        gRacerWheels = assetGet((u8) obj->header->wheelPoints);
        if (obj->velY < 4.0 && (racer->wheelsDown >= 3 || racer->waterDepth != 0.0)) {
            racer->tumbling = 0;
        }
        if (racer->magnetTime != 0) {
            racerUpdateMagnet(obj, racer, updateRate);
        }
        if (racer->vehicle != 1) {
            racer->floatTime = 0;
            racer->waterDepth = 0.0f;
            gRacerSurfaceCount = 0;
        } else {
            gRacerSurfaceCount = surfaceHeightsAt(obj->cell, obj->trans.x, obj->trans.z, &gRacerSurfaces);
        }
        hitSetMode(0);
        if (racer->holder != NULL || gRacerCountdown != 0 || racer->slowTime > 0) {
            gRacerStickX = 0;
            gRacerStickY = 0;
            gRacerButtons = 0;
            gRacerButtonsReleased = 0;
            gRacerButtonsPressed = 0;
        }
        switch (racer->vehicle) {
        case 0:
            carUpdate(updateRate, updateRateF, obj, racer); break;
        case 4:
            racerUpdateLoop(updateRate, updateRateF, obj, racer); break;
        case 1:
            hoverUpdate(updateRate, updateRateF, obj, racer); break;
        case 2:
            planeUpdate(updateRate, updateRateF, obj, racer); break;
        case 3:
        case 10:
            racerUpdateAsPlane(updateRate, updateRateF, obj, racer); break;
        case 5:
            bossClimbUpdate(updateRate, updateRateF, obj, racer, &gRacerButtons, &gRacerButtonsPressed, &gRacerCountdown); break;
        case 6:
            bossWallUpdate(updateRate, updateRateF, obj, racer, &gRacerButtons, &gRacerButtonsPressed, &gRacerCountdown); break;
        case 7:
        case 8:
            bossHoverUpdate(updateRate, updateRateF, obj, racer, &gRacerButtons, &gRacerStickX, &gRacerCountdown); break;
        case 11:
            bossDropUpdate(updateRate, updateRateF, obj, racer, &gRacerButtons, &gRacerButtonsPressed, &gRacerCountdown); break;
        case 12:
            bossDiveUpdate(updateRate, updateRateF, obj, racer, &gRacerButtons, &gRacerButtonsPressed, &gRacerCountdown); break;
        case 13:
            bossFinalUpdate(updateRate, updateRateF, obj, racer, &gRacerButtons, &gRacerButtonsPressed, &gRacerCountdown); break;
        }
        if (paused != 1) {
            vehicleSoundUpdate(obj, gRacerButtonsPressed, gRacerButtons, updateRate);
        }
        oldDistance = racer->wayLeft;
        count = racer->nextCheckpoint;
        n = checkpointPassed(racer->nextCheckpoint, obj, oldX, oldY, oldZ, &racer->wayLeft, &racer->onBranch);
        if (n == -100) {
            racerStepBack(racer);
        }
        point = checkpointGet(racer->nextCheckpoint, racer->onBranch);
        if (point->kind[racer->pathIndex] == 5) {
            racer->fullUpdateTime = 30;
            if (racer->floatTime != 0) {
                racer->onBranch = 1;
            }
        }
        if (point->kind[racer->pathIndex] == 6) {
            racer->lap = level->laps + 1;
        }
        if (point->kind[racer->pathIndex] == 4 && racer->forwardSpeed < -4.0) {
            racer->forwardSpeed *= 0.9;
        }
        if (n == 0) {
            if (point->kind[racer->pathIndex] == 2) {
                racer->onBranch = 1;
            }
            checkpoints = checkpointCount();
            racer->nextCheckpoint++;
            if (racer->nextCheckpoint >= checkpoints) {
                racer->nextCheckpoint = 0;
                if (racer->checkpointsPassed > 0) {
                    if (racer->lap < 120) {
                        racer->lap++;
                    }
                }
            }
            if (racer->checkpointsPassed < (level->laps + 3) * checkpoints) {
                racer->checkpointsPassed++;
            }
            racer->checkpointDistance = 10000;
        } else {
            if (racer->playerIndex == -1 && oldDistance < racer->wayLeft) {
                racer->wayLeft = oldDistance;
            }
            racer->checkpointDistance = n;
        }
        racer->pathX = obj->trans.x;
        racer->pathY = obj->trans.y;
        racer->pathZ = obj->trans.z;
    } else {
        racerSlideAlong(obj, racer, updateRate, updateRateF);
        if (paused != 1) {
            vehicleSoundUpdate(obj, gRacerButtonsPressed, gRacerButtons, updateRate);
        }
    }
    if (racer->magnetTime == 0 && racer->magnetSound != NULL) {
        soundStop(racer->magnetSound);
        racer->magnetSound = NULL;
    }
    musicZonesUpdate(obj, oldX, oldY, oldZ, updateRate);
    if (racer->bananasToDrop > 0) {
        racerDropBananas(obj, racer, racer->bananasToDrop);
    }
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
    racer->stretch += ((racer->stretchWanted - racer->stretch) * 0.125 + step) * updateRateF;
    if ((step < 0.0f && racer->stretch <= racer->stretchWanted) || (step > 0.0f && racer->stretch >= racer->stretchWanted)) {
        racer->stretch = racer->stretchWanted;
        racer->stretchWanted = 1.0f;
    }
    n = ((racer->headYawWanted - racer->headYaw) * updateRate) >> 3;
    if (n > 2048) {
        n = 2048;
    }
    if (n < -2048) {
        n = -2048;
    }
    if (gCodeCheckHeadTurn != 0) {
        racer->headYaw += gCodeCheckHeadTurn;
    } else {
        racer->headYaw += n;
    }
    if (racer->shieldTime > 0) {
        if (racer->shieldTime > 60) {
            if (racer->shieldSound != NULL) {
                soundPointMove(racer->shieldSound, obj->trans.x, obj->trans.y, obj->trans.z);
            } else if (racer->vehicleSound != NULL) {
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
    if (racer->voiceSound != NULL) {
        soundPointMove(racer->voiceSound, obj->trans.x, obj->trans.y, obj->trans.z);
    }
    gRacersBrake = 0;
    if (racer->positionArrow != NULL && gRacerCountdown == 0) {
        racer->positionArrow->trans.x = obj->trans.x;
        heights = (s8 *) assetGet(0);
        racer->positionArrow->trans.y = heights[racer->characterId] + obj->trans.y;
        racer->positionArrow->trans.z = obj->trans.z;
        racer->positionArrow->trans.scale = obj->cameraDistance / 265.0f;
        if (obj->cameraDistance < 1500.0) {
            racer->positionArrow->trans.flags |= 0x4000;
        }
        if (racer->positionArrow->trans.scale < 1.0) {
            racer->positionArrow->trans.scale = 1.0f;
        }
        racer->positionArrow = NULL;
    }
    racer->boxEffect = 0xFF;
    racerUpdateBrakeCount(racer);
}

/* @implements 0x8005B818 us racerSlideAlong
   WHAT IT DOES: moves a computer racer that no player is near to
   HOW: its speed comes from its bananas and boost, a plane's less in curves; it goes along a curve
   through five checkpoints at its own offset, turned the way the curve goes
   WAITS: no
   entry: the racer, frames twice; exit: its place, speed, checkpoint, lap and angles */
void racerSlideAlong(Object *obj, Racer *racer, s32 updateRate, f32 updateRateF) {
    s32 i;                      /* a counter; before that the angle turned */
    s32 index;
    s32 count;
    s32 second;
    s32 pass;                   /* the first or second step along the curve */
    f32 x[PATH_POINTS];
    f32 y[PATH_POINTS];
    f32 z[PATH_POINTS];
    f32 dx;
    f32 dy;
    f32 dz;
    f32 offsetX[PATH_POINTS];
    f32 offsetY[PATH_POINTS];
    f32 length;                 /* what brings a direction to its wanted length */
    f32 dirX;
    f32 dirY;
    f32 dirZ;
    f32 step;
    f32 wanted;                 /* the speed it should have, then the speed it has */
    f32 t;
    Checkpoint *point;
    LevelHeader *level;

    gRacerStats = assetGet(33);
    level = levelGetHeader();
    count = checkpointCount();
    if (count == 0) {
        return;
    }
    racer->aiWant = 0;
    racer->airZipperHit = 0;
    racer->hitKind = 0;
    racer->sideSpeed = 0.0f;
    dirZ = 20.0f;
    if (racer->aiSpeed < -20.0f) {
        racer->aiSpeed = -dirZ;
    }
    if (racer->aiSpeed > dirZ) {
        racer->aiSpeed = dirZ;
    }
    wanted = sqrtf((racer->aiSpeed * 0.025 + 0.595) / 0.004);
    if (racer->boostTime != 0) {
        wanted = wanted * 1.3;
    }
    if (racer->vehicle == 1) {
        i = (racer->pathYaw & 0xFFFF) - (racer->pathYawBefore & 0xFFFF);
        WRAP_ANGLE(i)
        if (i < 0) {
            i = -i;
        }
        i -= 200;
        if (i < 0) {
            i = 0;
        }
        dirZ = (f32) i / 150.0;
        wanted -= dirZ;
        if (wanted < 2.0) {
            wanted = 2.0f;
        }
        if (racer->forwardSpeed < -wanted) {
            racer->forwardSpeed = -wanted;
        } else {
            racer->forwardSpeed += (-wanted - racer->forwardSpeed) * 0.125;
        }
    } else {
        racer->forwardSpeed += (-wanted - racer->forwardSpeed) * 0.25;
    }
    index = racer->nextCheckpoint - 2;
    if (index < 0) {
        index += count;
    }
    if (index >= count) {
        index -= count;
    }
    for (i = 0; i < PATH_POINTS; i++) {
        point = checkpointGet(index, racer->onBranch);
        x[i] = point->x;
        y[i] = point->y;
        z[i] = point->z;
        offsetX[i] = point->offsetX[racer->pathIndex];
        offsetY[i] = point->offsetY[racer->pathIndex];
        x[i] += point->scale * point->dirZ * point->offsetX[racer->pathIndex];
        y[i] += point->scale * point->offsetY[racer->pathIndex];
        z[i] += point->scale * -point->dirX * point->offsetX[racer->pathIndex];
        index++;
        if (index == count) {
            index = 0;
        }
    }
    wanted = racer->forwardSpeed;
    if (wanted < 0.0f) {
        wanted = -wanted;
    }
    second = 0;
    if (racer->pathStep == 0.0) {
        racer->pathStep = 0.01f;
    }
    pass = 0;
    do {
        t = 1.0 - racer->wayLeft + racer->pathStep * updateRateF;
        if (t >= 1.0) {
            second = 1;
            t = t - 1.0;
        }
        dx = curveAtWithSlope(x, second, t, &dirX);
        dy = curveAtWithSlope(y, second, t, &dirY);
        dz = curveAtWithSlope(z, second, t, &dirZ);
        dx -= racer->pathX;
        dy -= racer->pathY;
        dz -= racer->pathZ;
        if (pass == 0) {
            second = 0;
            step = sqrtf(dx * dx + dy * dy + dz * dz) / updateRateF;
            if (step != 0.0f) {
                racer->pathStep *= wanted / step;
            } else {
                racer->pathStep += 0.01;
                pass = -1;
            }
        }
        pass++;
    } while (pass < 2);
    racer->pathX += dx;
    racer->pathY += dy;
    racer->pathZ += dz;
    dx = racer->pathX - obj->trans.x;
    dy = racer->pathY - obj->trans.y;
    dz = racer->pathZ - obj->trans.z;
    step = sqrtf(dx * dx + dz * dz) / updateRateF;
    if (step > 35.0) {
        length = 35.0 / step;
        dx *= length;
        dz *= length;
    }
    racer->wayLeft = 1.0 - t;
    if (second != 0) {
        /* a test that left no code */
    }
    if (second != 0) {
        racer->nextCheckpoint++;
        if (racer->nextCheckpoint >= count) {
            racer->nextCheckpoint = 0;
            if (racer->checkpointsPassed > 0) {
                if (racer->lap < 120) {
                    racer->lap++;
                }
            }
        }
        if (racer->checkpointsPassed < (level->laps + 3) * count) {
            racer->checkpointsPassed++;
        }
        racer->checkpointDistance = 10000;
    } else {
        racer->checkpointDistance = racer->wayLeft * 100.0f;
    }
    if (racer->boostTime > 0) {
        racer->boostTime -= updateRate;
    } else {
        racer->boostTime = 0;
    }
    racer->pathSide = offsetX[1] + (offsetX[2] - offsetX[1]) * t;
    racer->pathHeight = offsetY[1] + (offsetY[2] - offsetY[1]) * t;
    length = sqrtf(dirX * dirX + dirZ * dirZ);
    if (length != 0.0f) {
        dirX /= length;
        dirY /= length;
        dirZ /= length;
        racer->heading = mathAtan2f(dirX, dirZ) - 0x8000;
        obj->trans.yaw = racer->heading;
        obj->trans.pitch = mathAtan2f(dirY, 1.0f);
    }
    racer->pathYawBefore = racer->pathYaw;
    racer->pathPitchBefore = racer->pathPitch;
    racer->pathYaw = racer->heading;
    racer->pathPitch = obj->trans.pitch;
    if (objectMove(obj, dx, dy, dz) != 0) {
        obj->trans.x += dx;
        obj->trans.y += dy;
        obj->trans.z += dz;
    }
    if (step < 20.0) {
        obj->velX = dx / updateRateF;
        obj->velY = -1.0f;
        obj->velZ = dz / updateRateF;
    }
    racerAiPlan(obj, racer, updateRate);
    racerUseItem(obj, racer, updateRate);
    racer->floatTime = 0;
    obj->interaction->x = obj->trans.x;
    obj->interaction->y = obj->trans.y;
    obj->interaction->z = obj->trans.z;
    racer->slideSide = 0;
    racer->bodyYaw = 0;
    racer->lean = 0;
    racer->bounceTime = 0;
    racer->drawX = 0.0f;
    racer->drawY = 0.0f;
    racer->drawZ = 0.0f;
    obj->velY = 0.0f;
    for (i = 0; i < 4; i++) {
        ((Vec3f *) &racer->wheelPlaces)[i].x = obj->trans.x;
        ((Vec3f *) &racer->wheelPlaces)[i].y = obj->trans.y;
        ((Vec3f *) &racer->wheelPlaces)[i].z = obj->trans.z;
    }
    obj->particleFlags = 0;
    emittersUpdateRacer(obj, updateRate);
}

/* @implements 0x8005C25C us surfaceDragSpoil
   WHAT IT DOES: sets a value the racers' code reads
   HOW: to 0.05
   WAITS: no
   entry: nothing; exit: the value */
void surfaceDragSpoil(void) {
    gSurfaceDrag = 0.05f;
}

/* @implements 0x8005C270 us racerStepBack
   WHAT IT DOES: takes a racer back by one checkpoint
   HOW: before the first one comes the last of the lap before
   WAITS: no
   entry: the racer; exit: its checkpoint, lap and count of checkpoints */
void racerStepBack(Racer *racer) {
    s32 count;

    count = checkpointCount();
    racer->nextCheckpoint--;
    if (racer->nextCheckpoint < 0) {
        racer->nextCheckpoint += count;
        if (racer->lap > 0) {
            racer->lap--;
        }
    }
    if (racer->checkpointsPassed > -32000) {
        racer->checkpointsPassed--;
    }
}
