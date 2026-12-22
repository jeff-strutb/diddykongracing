/* racercollide.c: a racer against the level after it has moved: by its four wheels, or by one point
 * for a racer the computer drives. Sets which wheels stand, on what, and the angles that follow.
 */
#include "game.h"
#include "racercar.h"

#define WHEELS 4
#define HIT_MOVED 0x80                  /* an object pushed the racer aside */
#define ROLL_LIMIT 0x3400

extern f32 gRacerMaxHeight;
extern Camera *gRacerCamera;
extern Transform gRacerTransform;
extern f32 gRacerPushX;
extern f32 gRacerPushZ;
extern s32 gRacerPlayer;
extern WheelPoint *gRacerWheels;

void soundPlay(u16 sound, void **handle);
s32 objectHitModels(Object *obj, s32 count, s32 *hits, f32 *from, f32 *to, f32 *radii, s8 *surfaces);
void *assetGet(s32 index);
void hitSetMode(s32 mode);
s32 hitGetNormal(f32 *x, f32 *y, f32 *z);
void hitListGather(s32 count, f32 *from, f32 *to, s32 vehicle);
s32 hitListMovePoints(f32 *from, f32 *to, f32 *radii, s8 *surfaces, s32 count, s32 *hits);
void racerPlaySound(Object *obj, s32 sound);
void racerPlayVoice(Object *obj, s32 sound, s32 range, s32 flags);
void guMtxXFMF(MtxF m, f32 x, f32 y, f32 z, f32 *ox, f32 *oy, f32 *oz);
void mtxFromTransform(MtxF *m, Transform *trans);
void mtxFromInverse(MtxF *m, Transform *trans);
s32 mathAtan2f(f32 x, f32 z);
f32 mathSinf(s16 angle);
f32 mathCosf(s16 angle);
void rumbleStartScaled(s16 player, u8 effect, f32 strength);

/* @implements 0x80054FD0 us racerCollideWheels
   WHAT IT DOES: collides a racer by its four wheels
   HOW: puts the wheels where the racer's angles say, moves them from their old places against
        objects and then the level, takes their middle as the racer's place and works its three
        angles out from them. A hard wall pushes it back for 7 ticks
   WAITS: no
   entry: object, racer, ticks; exit: object, racer, gRacerPushX and gRacerPushZ */
void racerCollideWheels(Object *obj, Racer *racer, s32 updateRate) {
    s32 i;
    s32 temp;
    s32 bit;
    s32 hits;
    s32 flags;
    s32 yaw;
    s32 wall;
    f32 x;
    f32 z;
    f32 speed;
    f32 rearX;
    f32 rearZ;
    f32 wheels[15];
    s16 angle;
    s16 pushed;
    f32 localX[5];
    f32 localY[5];
    f32 localZ[5];
    f32 radii[5];
    MtxF mtx;
    MtxF inverse;
    s8 under;
    s8 surfaces[5];

    if (obj->trans.y > gRacerMaxHeight) {
        obj->trans.y = gRacerMaxHeight;
        hitSetMode(1);
    }
    pushed = FALSE;
    gRacerTransform.yaw = obj->trans.yaw;
    gRacerTransform.pitch = obj->trans.pitch;
    gRacerTransform.roll = obj->trans.roll;
    gRacerTransform.scale = 1.0f;
    gRacerTransform.x = obj->trans.x;
    gRacerTransform.y = obj->trans.y;
    gRacerTransform.z = obj->trans.z;
    mtxFromTransform(&mtx, &gRacerTransform);
    for (i = 0; i < WHEELS; i++) {
        guMtxXFMF(mtx, gRacerWheels[i].x, gRacerWheels[i].y, gRacerWheels[i].z, &wheels[i * 3], &wheels[i * 3 + 1], &wheels[i * 3 + 2]);
        radii[i] = gRacerWheels[i].radius;
        surfaces[i] = -1;
    }
    hits = 0;
    gRacerPushX = 0.0f;
    gRacerPushZ = 0.0f;
    flags = 0;
    if (racer->playerIndex != COMPUTER || racer->vehicleBefore < 5) {
        flags = objectHitModels(obj, WHEELS, &hits, &racer->wheelPlaces, wheels, radii, surfaces);
    }
    if (flags & HIT_MOVED) {
        for (i = 0; i < WHEELS; i++) {
            gRacerPushX = wheels[i * 3] + gRacerPushX;
            gRacerPushZ = wheels[i * 3 + 2] + gRacerPushZ;
        }
        gRacerPushX /= 4;
        gRacerPushZ /= 4;
        gRacerPushX -= obj->trans.x;
        gRacerPushZ -= obj->trans.z;
        pushed = TRUE;
        flags &= ~HIT_MOVED;
    }
    under = FALSE;
    if (flags != 0) {
        speed = 0.0f;
        for (i = 0; i < WHEELS; i++) {
            speed += wheels[i * 3 + 1];
        }
        speed *= 0.25;
        if (speed < obj->trans.y - 4.0) {
            under = TRUE;
        }
    }
    hitListGather(WHEELS, &racer->wheelPlaces, wheels, racer->vehicle);
    hits = 0;
    racer->wheelBits = (s8) hitListMovePoints(&racer->wheelPlaces, wheels, radii, surfaces, WHEELS, &hits);
    wall = hitGetNormal(&x, &speed, &z);
    if (wall) {
        angle = (s16) mathAtan2f(x * 255.0f, z * 255.0f) - obj->trans.yaw;
        if ((angle < 0x2000 && angle > -0x2000) || racer->vehicle == 1) {
            speed = racer->forwardSpeed * 1.075;
            if (speed < 0.0f) {
                speed = -speed;
            }
            if (speed > 1.0) {
                rumbleStartScaled(racer->playerIndex, 18, speed * 0.125);
            }
            if (speed > 4.0) {
                racer->animationFlags |= 8;
                if (gRacerPlayer != COMPUTER) {
                    gRacerCamera->shake = 3.0f;
                }
                racer->bounceTime = 7;
                if (racer->playerIndex != COMPUTER) {
                    racerPlayVoice(obj, 450, 8, 130);
                    racerPlaySound(obj, 12);
                }
                racer->eventFlags |= 4;
                if (racer->vehicle == 1) {
                    speed *= 0.5;
                }
                racer->bouncePushX = x * speed;
                racer->bouncePushZ = z * speed;
                racer->forwardSpeed *= 0.15;
                racer->sideSpeed = 0.0f;
            }
        }
    }
    if (under && hits > 2) {
        if (racer->playerIndex != COMPUTER && racer->squashSound == NULL && racer->shieldTime <= 0) {
            soundPlay(319, &racer->squashSound);
        }
        if (racer->squashTime == 0) {
            racer->hitKind = 4;
        } else {
            racer->squashTime = 60;
        }
    }
    racer->objectWheelBits = flags;
    racer->wheelBits |= flags;
    racer->wheelsDown = 0;
    flags = 1;
    for (temp = 0; temp < WHEELS; temp++) {
        if (racer->wheelBits & flags) {
            racer->wheelsDown++;
        }
        flags <<= 1;
    }
    for (i = 0; i < WHEELS * 3; i++) {
        (&racer->wheelPlaces)[i] = wheels[i];
    }
    for (i = 0; i < WHEELS; i++) {
        (&racer->wheelSurfaces)[i] = surfaces[i];
    }
    obj->trans.x = 0.0f;
    obj->trans.y = 0.0f;
    obj->trans.z = 0.0f;
    for (i = 0; i < WHEELS * 3; i += 3) {
        obj->trans.x = (&racer->wheelPlaces)[i] + obj->trans.x;
        obj->trans.y = (&racer->wheelPlaces)[i + 1] + obj->trans.y;
        obj->trans.z = (&racer->wheelPlaces)[i + 2] + obj->trans.z;
    }
    obj->trans.x /= 4;
    obj->trans.y /= 4;
    obj->trans.z /= 4;
    gRacerTransform.yaw = -obj->trans.yaw;
    gRacerTransform.pitch = -obj->trans.pitch;
    gRacerTransform.roll = -obj->trans.roll;
    gRacerTransform.scale = 1.0f;
    gRacerTransform.x = -obj->trans.x;
    gRacerTransform.y = -obj->trans.y;
    gRacerTransform.z = -obj->trans.z;
    mtxFromInverse(&inverse, &gRacerTransform);
    for (i = 0; i < WHEELS; i++) {
        guMtxXFMF(inverse, (&racer->wheelPlaces)[i * 3], (&racer->wheelPlaces)[i * 3 + 1], (&racer->wheelPlaces)[i * 3 + 2], &localX[i], &localY[i], &localZ[i]);
    }
    if (racer->vehicle != 4) {
        x = localX[0] + localX[1];
        z = localZ[0] + localZ[1];
        rearX = localX[2] + localX[3];
        rearZ = localZ[2] + localZ[3];
        yaw = mathAtan2f(x - rearX, z - rearZ);
        angle = (yaw + 0x8000) & 0xFFFF;
        if (racer->bounceTime == 7) {
            if (angle > 0) {
                racer->bounceTurn = 0x800;
            }
            if (angle < 0) {
                racer->bounceTurn = -0x800;
            }
        }
        if (racer->bounceTime != 0) {
            angle = racer->bounceTurn;
        }
        if (angle > 500 || angle < -500) {
            racer->slideSide = 0;
            racer->slideYaw = (racer->slideYaw * 7) >> 3;
            racer->bodyYaw = (racer->bodyYaw * 7) >> 3;
        }
        if (pushed) {
            angle <<= 2;
        }
        obj->trans.yaw += angle >> 2;
        racer->heading = obj->trans.yaw - racer->bodyYaw;
    }
    x = localZ[2] - localZ[0];
    z = localY[2] - localY[0];
    yaw = mathAtan2f(x, z);
    if (!wall) {
        obj->trans.pitch += (u16) (yaw - 0x4000);
    }
    x = localX[1] - localX[0];
    z = localY[1] - localY[0];
    yaw = mathAtan2f(x, z);
    if (!wall) {
        racer->groundRoll += (u16) (0x4000 - yaw);
    }
    if (racer->vehicle != 4 && racer->vehicle != 2 && racer->vehicle != 10 && racer->vehicle != 7) {
        if (racer->groundRoll > ROLL_LIMIT) {
            racer->groundRoll = ROLL_LIMIT;
        }
        if (racer->groundRoll < -ROLL_LIMIT) {
            racer->groundRoll = -ROLL_LIMIT;
        }
        if (obj->trans.pitch > ROLL_LIMIT) {
            obj->trans.pitch = ROLL_LIMIT;
        }
        if (obj->trans.pitch < -ROLL_LIMIT) {
            obj->trans.pitch = -ROLL_LIMIT;
        }
    }
}

/* @implements 0x80055A84 us racerCollidePoint
   WHAT IT DOES: collides a racer by one point: cheaper, for racers the computer drives
   HOW: on the ground all four wheels count as standing, and roll and pitch come from the ground's
        normal turned into the racer's yaw
   WAITS: no
   entry: object, racer, ticks; exit: object, racer, gRacerPushX and gRacerPushZ */
void racerCollidePoint(Object *obj, Racer *racer, s32 updateRate) {
    s32 i;
    s32 spare;
    s32 hits;
    s32 flags;
    s32 angle;
    f32 normalX;
    f32 normalY;
    f32 normalZ;
    f32 across;
    f32 sine;
    f32 cosine;
    f32 place[3];
    f32 *radii;
    f32 radius;
    s8 surface;
    s8 under;

    if (obj->trans.y > gRacerMaxHeight) {
        obj->trans.y = gRacerMaxHeight;
    }
    radii = assetGet(56);
    surface = -1;
    radius = radii[racer->vehicleBefore];
    place[0] = obj->trans.x;
    place[1] = obj->trans.y;
    place[2] = obj->trans.z;
    hits = 0;
    gRacerPushX = 0.0f;
    gRacerPushZ = 0.0f;
    flags = 0;
    if (racer->playerIndex != COMPUTER || racer->vehicleBefore < 5) {
        flags = objectHitModels(obj, 1, &hits, &racer->wheelPlaces, place, &radius, &surface);
    }
    if (flags & HIT_MOVED) {
        gRacerPushX = place[0] - obj->trans.x;
        gRacerPushZ = place[2] - obj->trans.z;
        flags &= ~HIT_MOVED;
    }
    under = FALSE;
    if (flags != 0 && place[1] < obj->trans.y - 4.0) {
        under = TRUE;
    }
    hitListGather(1, &racer->wheelPlaces, place, racer->vehicle);
    hits = 0;
    racer->wheelBits = hitListMovePoints(&racer->wheelPlaces, place, &radius, &surface, 1, &hits);
    racer->objectWheelBits = flags;
    racer->wheelBits |= flags;
    racer->wheelsDown = 0;
    if (racer->wheelBits != 0) {
        racer->wheelBits = 15;
        racer->wheelsDown = 4;
    }
    if (under && hits != 0) {
        if (racer->squashTime == 0) {
            racer->hitKind = 4;
        } else {
            racer->squashTime = 60;
        }
    }
    for (i = 0; i < 3; i++) {
        (&racer->wheelPlaces)[i] = place[i];
    }
    racer->wheelSurfaces = surface;
    racer->wheelSurface1 = surface;
    racer->wheelSurface2 = surface;
    racer->wheelSurface3 = surface;
    obj->trans.x = racer->wheelPlaces;
    obj->trans.y = racer->wheelY0;
    obj->trans.z = racer->wheelZ0;
    if (racer->wheelsDown != 0) {
        hitGetNormal(&normalX, &normalY, &normalZ);
        sine = mathSinf(-obj->trans.yaw);
        cosine = mathCosf(-obj->trans.yaw);
        across = normalX * cosine + normalZ * sine;
        normalZ = normalX * sine - normalZ * cosine;
        i = -(s16) mathAtan2f(across, normalY);
        if (i < 0x2000 && i > -0x2000) {
            racer->groundRoll = i;
        }
        i = -(s16) mathAtan2f(normalZ, normalY);
        if (i < 0x2000 && i > -0x2000) {
            obj->trans.pitch = i;
        }
        if (racer->vehicle == 4) {
            angle = i - (obj->trans.pitch & 0xFFFF);
            WRAP_ANGLE(angle)
            obj->trans.pitch += angle >> 2;
        }
    }
    if (racer->vehicle != 4 && racer->vehicle != 2 && racer->vehicle != 10 && racer->vehicle != 7) {
        if (racer->groundRoll > ROLL_LIMIT) {
            racer->groundRoll = ROLL_LIMIT;
        }
        if (racer->groundRoll < -ROLL_LIMIT) {
            racer->groundRoll = -ROLL_LIMIT;
        }
        if (obj->trans.pitch > ROLL_LIMIT) {
            obj->trans.pitch = ROLL_LIMIT;
        }
        if (obj->trans.pitch < -ROLL_LIMIT) {
            obj->trans.pitch = -ROLL_LIMIT;
        }
    }
}
