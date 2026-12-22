/* racercamera.c: the camera of a racer. Each mode places it afresh every frame; the camera's 0x24,
 * 0x28 and 0x2C (velY, velZ and glideZ in the shared header) are the way it still has to go in
 * x, y and z after a change of mode, or on its flight in at the start.
 */
#include "game.h"
#include "racepath.h"

#define CAMERA_CHASE 0
#define CAMERA_PLANE 1
#define CAMERA_FIXED 3
#define CAMERA_4 4
#define CAMERA_FINISH 5
#define CAMERA_6 6
#define CAMERA_TRACKSIDE 7

#define FLIGHT_LENGTH 10240

extern Camera *gRacerCamera;              /* the camera of the racer that is updated */
extern s32 gRacerButtons;                  /* buttons held */
extern s32 gRacerButtonsPressed;                  /* buttons pressed this frame */
extern s32 gRacerCountdown;                  /* frames until the race starts */
extern s32 gRacerPlayer;                  /* the player whose racer is updated, -1: the computer's */
extern s8 gRacerTalkState;                   /* 1: a change of mode does not glide */
extern s8 gCameraFliesOut;                   /* 1: the flight in runs backwards */
extern s16 gCameraFlight;                  /* how far the flight in has to go, 10240 to 0 */

void soundPlay(u16 soundId, void **handle);
s32 ticksForTv(s32 frames);
Object *kind10Nearest(Object *obj, s32 *index);
s32 bossRaceGet(void);
s32 blockAt(f32 x, f32 y, f32 z);
f32 talkerHeight(void);
void hoverUpdateCamera(f32 updateRateF, Object *obj, Racer *racer);
void planeUpdateCamera(f32 updateRateF, Object *obj, Racer *racer);
void racerUpdateLoopCamera(f32 updateRateF, Object *obj, Racer *racer);
void cameraSetZoom(s32 player, s32 zoom);
s32 cameraGetLayout(void);
s32 mathAtan2(s32 x, s32 z);
f32 mathSinf(s16 angle);
f32 mathCosf(s16 angle);
s32 hudIsInPlace(void);
f32 sqrtf(f32 x);

void cameraUpdateChase(f32 updateRateF, Object *obj, Racer *racer);
void cameraUpdateFinish(f32 updateRateF, Object *obj, Racer *racer);
void cameraUpdateTrackside(f32 updateRateF, Object *obj, Racer *racer);
void cameraUpdateFixed(f32 updateRateF, Object *obj, Racer *racer);

/* @implements 0x80057A40 us racerUpdateCamera
   WHAT IT DOES: moves a racer's camera for this frame
   HOW: C up goes through the four zooms; the mode places it, then the flight in at the start pulls it
   toward a place before the racer, and shaking moves it up and down ever less
   WAITS: no
   entry: the racer, frames; exit: the camera, the flight's rest */
void racerUpdateCamera(Object *obj, Racer *racer, f32 updateRateF) {
    f32 flight;
    s32 speed;
    s32 ticks;

    if ((gRacerButtonsPressed & BUTTON_C_UP) && hudIsInPlace()) {
        gRacerCamera->zoom++;
        if (gRacerCamera->zoom >= 4) {
            gRacerCamera->zoom = 0;
        }
        if (racer->playerIndex != -1) {
            cameraSetZoom(racer->playerIndex, gRacerCamera->zoom);
        }
        switch (gRacerCamera->zoom) {
        case 0:
            soundPlay(104, NULL);
            break;
        case 1:
            soundPlay(105, NULL);
            break;
        default:
            soundPlay(106, NULL);
            break;
        }
    }
    if (racer->finished == 1 && gRacerCamera->mode != CAMERA_FINISH) {
        gRacerCamera->mode = CAMERA_TRACKSIDE;
    }
    if (racer->door != 0) {
        gRacerCamera->mode = CAMERA_FIXED;
    }
    switch (gRacerCamera->mode) {
    case CAMERA_CHASE:
        cameraUpdateChase(updateRateF, obj, racer);
        break;
    case CAMERA_PLANE:
        planeUpdateCamera(updateRateF, obj, racer);
        break;
    case CAMERA_FIXED:
        cameraUpdateFixed(updateRateF, obj, racer);
        break;
    case CAMERA_4:
        hoverUpdateCamera(updateRateF, obj, racer);
        break;
    case CAMERA_FINISH:
        cameraUpdateFinish(updateRateF, obj, racer);
        break;
    case CAMERA_6:
        racerUpdateLoopCamera(updateRateF, obj, racer);
        break;
    case CAMERA_TRACKSIDE:
        cameraUpdateTrackside(updateRateF, obj, racer);
        break;
    default:
        break;
    }
    flight = gCameraFlight / 10240.0f;
    gRacerCamera->glideX = (obj->trans.x + 91.75 * racer->backX + 90.0 * racer->sideX - gRacerCamera->trans.x) * flight;
    gRacerCamera->glideZ = (obj->trans.z + 91.75 * racer->backZ + 90.0 * racer->sideZ - gRacerCamera->trans.z) * flight;
    gRacerCamera->glideY = (talkerHeight() + 48.5 - gRacerCamera->trans.y) * flight;
    gRacerCamera->pitch = -gRacerCamera->trans.pitch * flight;
    gRacerCamera->trans.x += gRacerCamera->glideX;
    gRacerCamera->trans.y += gRacerCamera->glideY + gRacerCamera->shake;
    gRacerCamera->trans.z += gRacerCamera->glideZ;
    if (gRacerCountdown == 0 && gCameraFlight == 0) {
        gRacerCamera->glideX *= 0.95;
        gRacerCamera->glideY *= 0.95;
        gRacerCamera->glideZ *= 0.95;
    }
    ticks = updateRateF;
    speed = gCameraFlight;
    if (gCameraFlight > FLIGHT_LENGTH / 2) {
        speed = FLIGHT_LENGTH - gCameraFlight;
    }
    if (speed > 1536) {
        speed = 1536;
    }
    speed = (speed >> 4) + 4;
    if (gCameraFliesOut != 0) {
        gCameraFlight += ticks * speed;
        if (gCameraFlight > FLIGHT_LENGTH) {
            gCameraFlight = FLIGHT_LENGTH;
        }
    } else {
        gCameraFlight -= ticks * speed;
        if (gCameraFlight < 0) {
            gCameraFlight = 0;
        }
    }
    gRacerCamera->trans.yaw -= gCameraFlight;
    gRacerCamera->shakeTime -= ticks;
    while (gRacerCamera->shakeTime < 0) {
        gRacerCamera->shakeTime += 5;
        gRacerCamera->shake = -gRacerCamera->shake * 0.75;
    }
}

/* @implements 0x800580B4 us racerSetCameraMode
   WHAT IT DOES: changes the mode of a player's camera without a jump
   HOW: places it by the old mode and by the new one, and keeps the difference to be taken off slowly
   WAITS: no
   entry: the racer, the mode, frames; exit: the camera */
void racerSetCameraMode(Object *obj, Racer *racer, s32 mode, f32 updateRateF) {
    f32 x;
    f32 y;
    f32 z;

    if (gRacerPlayer != -1 && racer->finished != 1 && mode != gRacerCamera->mode) {
        racerUpdateCamera(obj, racer, updateRateF);
        x = gRacerCamera->trans.x;
        y = gRacerCamera->trans.y;
        z = gRacerCamera->trans.z;
        gRacerCamera->mode = mode;
        racerUpdateCamera(obj, racer, updateRateF);
        if (gRacerCountdown == 0 && gRacerTalkState == 0) {
            gRacerCamera->glideX = x - gRacerCamera->trans.x;
            gRacerCamera->glideY = y - (gRacerCamera->trans.y + gRacerCamera->shake);
            gRacerCamera->glideZ = z - gRacerCamera->trans.z;
        }
    }
}

/* @implements 0x800581E8 us cameraUpdateChase
   WHAT IT DOES: keeps the camera behind and above a car or a hovercraft
   HOW: distance and height by the number of players, the zoom, the speed and the boost, each reached
   by eighths; it swings out in curves, leans with the racer and follows slowly in height
   WAITS: no
   entry: frames, the racer; exit: the camera */
void cameraUpdateChase(f32 updateRateF, Object *obj, Racer *racer) {
    s32 view;
    s32 step;
    s32 frames;
    f32 speedZoom;
    f32 distance;
    f32 height;
    f32 brake;
    f32 xOffset;
    f32 zOffset;
    f32 offset;                 /* how far back, then how far to the side */
    f32 spare;
    f32 sine;
    f32 cosine;
    f32 x;
    f32 y;
    f32 z;
    f32 lag;
    f32 wantedY;
    s32 pitch;

    pitch = 1024;
    distance = 120.0f;
    height = 50.0f;
    view = cameraGetLayout();
    if (view == 1) {
        distance = 192.0f;
        pitch = 512;
    } else if (view > 2) {
        distance = 100.0f;
        height = 40.0f;
    }
    view = bossRaceGet();
    if (view == 1 || view == 4) {
        distance = 144.0f;
        height = 110.0f;
        if (gRacerCamera->zoom == 3) {
            distance += 30.0f;
        }
        pitch = 3328;
    }
    racer->cameraYaw = -racer->heading - racer->cameraYawLag + 0x8000;
    step = racer->cameraYawLag >> 3;
    if (step > 1024) {
        step = 1024;
    }
    if (step < -1024) {
        step = -1024;
    }
    frames = updateRateF;
    step *= frames;
    if (step > 0 && step < racer->cameraYawLag) {
        racer->cameraYawLag -= step;
    }
    if (step < 0 && racer->cameraYawLag < step) {
        racer->cameraYawLag -= step;
    }
    brake = racer->brake;
    speedZoom = racer->cameraSpeedZoom;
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
        brake = 0.0f;
        height -= 5.0f;
        speedZoom = speedZoom * 0.25;
        break;
    }
    if (racer->wheelsDown >= 3 || racer->floatTime != 0) {
        view = obj->trans.pitch;
        if (view > 0) {
            view -= 1820;
            if (view < 0) {
                view = 0;
            }
            view >>= 1;
        } else {
            view += 1820;
            if (view > 0) {
                view = 0;
            }
        }
        view = pitch - view;
        step = view - (u16) gRacerCamera->trans.pitch;
        WRAP_ANGLE(step)
        gRacerCamera->trans.pitch += (step * frames) >> 4;
    }
    if (racer->forwardSpeed < 0.0) {
        offset = 6.0f;
        if (racer->slideSide != 0) {
            offset = 3.0f;
        }
        offset = -(racer->forwardSpeed * brake) * offset;
        if (offset > 65.0) {
            offset = 65.0f;
        }
        distance -= offset;
    }
    if (racer->slideSide == 0) {
        distance += speedZoom * 60.0f;
    } else {
        distance += speedZoom * 30.0f;
    }
    if (gRacerCountdown == 0) {
        if (ticksForTv(36) < racer->boostTime) {
            distance = -30.0f;
        } else if (racer->boostTime > 0) {
            distance = 180.0f;
        }
    }
    if (gRacerCountdown > 80) {
        gRacerCamera->distance = distance;
        gRacerCamera->height = height;
    }
    gRacerCamera->distance += (distance - gRacerCamera->distance) * 0.125;
    gRacerCamera->height += (height - gRacerCamera->height) * 0.125;
    sine = mathSinf(gRacerCamera->trans.pitch - pitch);
    cosine = mathCosf(gRacerCamera->trans.pitch - pitch);
    offset = gRacerCamera->distance * cosine - gRacerCamera->height * sine;
    height = gRacerCamera->distance * sine + gRacerCamera->height * cosine;
    xOffset = mathSinf(0x8000 - racer->cameraYaw) * offset;
    zOffset = mathCosf(0x8000 - racer->cameraYaw) * offset;
    lag = 0.0f;
    if (gRacerButtons & BUTTON_A) {
        lag = racer->sideSpeed * 1.3;
        if (lag > 0.0f) {
            lag = lag - 1.5;
            if (lag < 0.0f) {
                lag = 0.0f;
            }
        } else {
            lag = lag + 1.5;
            if (lag > 0.0f) {
                lag = 0.0f;
            }
        }
    }
    if (racer->slideSide != 0) {
        lag = -(f32) racer->slideSide * 12.0f;
    }
    racer->cameraSwing += (lag - racer->cameraSwing) * 0.125;
    if (racer->spins != 0) {
        racer->cameraAhead -= racer->cameraAhead * 0.25;
    } else {
        racer->cameraAhead += (10.0 - racer->cameraAhead) * 0.25;
    }
    x = obj->trans.x - racer->backX * racer->cameraAhead;
    y = obj->trans.y - racer->backY * racer->cameraAhead;
    z = obj->trans.z - racer->backZ * racer->cameraAhead;
    offset = mathSinf(racer->cameraYaw + 0x4000) * racer->cameraSwing;
    gRacerCamera->trans.x = x + xOffset + offset;
    wantedY = y + height;
    distance = (gRacerCamera->trans.y - wantedY) * 0.25;
    if (distance < -2.0) {
        gRacerCamera->trans.y = gRacerCamera->trans.y - (distance + 2.0);
    }
    gRacerCamera->trans.y = gRacerCamera->trans.y - distance * 0.25;
    if (distance > 0.0f || gRacerCountdown != 0) {
        gRacerCamera->trans.y = wantedY;
    }
    offset = -mathCosf(racer->cameraYaw + 0x4000) * racer->cameraSwing;
    gRacerCamera->trans.z = z + zOffset + offset;
    gRacerCamera->trans.yaw = racer->cameraYaw;
    view = obj->trans.roll;
    if ((racer->slideSide != 0 && racer->brake > 0.0) || gCameraFlight != 0) {
        view = 0;
    }
    gRacerCamera->trans.roll = gRacerCamera->trans.roll - ((gRacerCamera->trans.roll + view) >> 4);
    if (gRacerCamera->trans.roll > 8192) {
        gRacerCamera->trans.roll = 8192;
    }
    if (gRacerCamera->trans.roll < -8192) {
        gRacerCamera->trans.roll = -8192;
    }
    gRacerCamera->trans.y -= racer->cameraSwing * mathSinf(gRacerCamera->trans.roll);
    view = blockAt(gRacerCamera->trans.x, gRacerCamera->trans.y, gRacerCamera->trans.z);
    if (view != -1) {
        gRacerCamera->cell = view;
    }
    racer->cameraYaw = gRacerCamera->trans.yaw;
}

/* @implements 0x80058B84 us cameraUpdateFinish
   WHAT IT DOES: circles the camera round a racer that has finished
   HOW: 512 of angle a frame, 150 away, 45 above, the height followed by quarters
   WAITS: no
   entry: frames (unused), the racer; exit: the camera */
void cameraUpdateFinish(f32 updateRateF, Object *obj, Racer *racer) {
    s32 cell;
    f32 y;
    f32 lag;
    f32 xOffset;
    f32 zOffset;

    gRacerCamera->trans.yaw += 512;
    gRacerCamera->trans.pitch = 1024;
    gRacerCamera->trans.roll = 0;
    gRacerCamera->distance = 150.0f;
    xOffset = mathSinf(0x8000 - gRacerCamera->trans.yaw) * gRacerCamera->distance;
    zOffset = mathCosf(0x8000 - gRacerCamera->trans.yaw) * gRacerCamera->distance;
    gRacerCamera->trans.x = obj->trans.x + xOffset;
    y = 45.0f;
    lag = (gRacerCamera->trans.y - (obj->trans.y + y)) * 0.25;
    if (lag < -2.0) {
        gRacerCamera->trans.y = gRacerCamera->trans.y - (lag + 2.0);
    }
    if (lag > 0.0f) {
        gRacerCamera->trans.y = obj->trans.y + y;
    }
    gRacerCamera->trans.z = obj->trans.z + zOffset;
    cell = blockAt(gRacerCamera->trans.x, gRacerCamera->trans.y, gRacerCamera->trans.z);
    if (cell != -1) {
        gRacerCamera->cell = cell;
    }
    racer->cameraYaw = gRacerCamera->trans.yaw;
}

/* @implements 0x80058D5C us cameraUpdateTrackside
   WHAT IT DOES: films a racer from the camera points beside the track
   HOW: the nearest point, turned to the racer; without points it circles the racer instead
   WAITS: no
   entry: frames (unused), the racer; exit: the camera, the point's number in the racer
   bug: asks for the level block with a direction where the height belongs */
void cameraUpdateTrackside(f32 updateRateF, Object *obj, Racer *racer) {
    s32 index;
    Object *point;
    f32 dx;
    f32 dy;
    f32 dz;
    f32 distance;

    index = racer->cameraPoint;
    point = kind10Nearest(obj, &index);
    if (point == NULL) {
        gRacerCamera->mode = CAMERA_FINISH;
        return;
    }
    racer->cameraPoint = index;
    gRacerCamera->trans.x = point->trans.x;
    gRacerCamera->trans.y = point->trans.y;
    gRacerCamera->trans.z = point->trans.z;
    dx = gRacerCamera->trans.x - obj->trans.x;
    dy = gRacerCamera->trans.y - obj->trans.y;
    dz = gRacerCamera->trans.z - obj->trans.z;
    distance = sqrtf(dx * dx + dz * dz);
    gRacerCamera->trans.yaw = 0x8000 - mathAtan2(dx, dz);
    gRacerCamera->trans.pitch = mathAtan2(dy, distance);
    gRacerCamera->trans.roll = 0;
    gRacerCamera->cell = blockAt(gRacerCamera->trans.x, racer->backY, gRacerCamera->trans.z);
}

/* @implements 0x80058F44 us cameraUpdateFixed
   WHAT IT DOES: turns a camera that stays where it is toward the racer
   HOW: a sixteenth of the way for each frame, and levels it as fast
   WAITS: no
   entry: frames, the racer; exit: the camera
   bug: asks for the level block with a direction where the height belongs */
void cameraUpdateFixed(f32 updateRateF, Object *obj, Racer *racer) {
    s32 frames;
    s32 angle;
    f32 dx;
    f32 dz;

    frames = updateRateF;
    dx = gRacerCamera->trans.x - obj->trans.x;
    dz = gRacerCamera->trans.z - obj->trans.z;
    angle = mathAtan2(dx, dz);
    gRacerCamera->trans.yaw += ((-angle - gRacerCamera->trans.yaw + 0x8000) * frames) >> 4;
    gRacerCamera->trans.roll -= (gRacerCamera->trans.roll * frames) >> 4;
    gRacerCamera->cell = blockAt(gRacerCamera->trans.x, racer->backY, gRacerCamera->trans.z);
}
