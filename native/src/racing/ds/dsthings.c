/* dsthings.c: what stands on the tracks of the Nintendo DS cartridge does what it does there: how large it is, how
 * near a racer must come, when it can be taken again, how it swings, turns and floats. After ../src/ds/objects:
 * noisyProp.cpp, itemBalloon.cpp, pickup.cpp, spinner.cpp, turntable.cpp, flatprop.cpp and floatprop.cpp. */
#include <math.h>
#include "dsdrive.h"
#include "kinds.h"
#include "level.h"

#define UNIT 64.0f                      /* to one of this game */
#define FRAME_SPEED 128.0f              /* a speed there, by a frame, to one of a tick here */
#define SHADOW_HALF 10.0f               /* half as wide is a shadow of scale 1 (tracks/shadows.c) */
#define KIND_SCENERY 2
#define KIND_BALLOON 17
#define KIND_TORCH 28
#define KIND_BUOY 36
#define KIND_AIR_ZIPPER 57
#define KIND_LOG 67
#define KIND_GROUND_ZIPPER 82
#define KIND_WATER_ZIPPER 93
#define KIND_SILVER_COIN 88
#define KIND_SILVER_COIN_2 110
#define SPHERE_BEHIND (0x1EC / UNIT)    /* racerInitWheels: where a racer's spheres are */
#define SPHERE_ABOVE (0x800 / UNIT)
#define FAR_MOVE 200.0f                 /* in one tick: it has been set down there */
#define UPRIGHT 0x3000                  /* how high a plant's cylinder is */
#define FULL_SWING 0x380                /* spinnerHit */
#define SWING_SPEED 0x580
#define LEAST_SWING_SPEED 0x100
#define SWING_LESS 0x30
#define SWING_THROWS 0x1C0
#define SWING_SOUND_WAIT 15
#define SOUND_BUMP 316                  /* as this game's own scenery */
#define LOG_LOW 0x19A                   /* turntable.cpp: who is higher than this over its middle stands on it */
#define FLOAT_LOOKS 12
#define FLOAT_DEPTH 0x59A               /* so much of a buoy is under the water, of 0x1000 */
#define FLOAT_STEP 0x21

/* the spheres of each vehicle: at its front, at its back, and what it is pushed at (get...Radius) */
static const fx32 sFront[] = { 0x4CD, 0xA66, 0x666 };
static const fx32 sBack[] = { 0x666, 0x666, 0x666 };
static const fx32 sBody[] = { 0x666, 0x800, 0x4CD };

/* what a map of a track of that cartridge says of a thing, NULL: it is none */
const DsThingEntry *dsThingOf(const Object *obj) {
    switch (obj->behaviorId) {
        case KIND_SCENERY:
        case KIND_BALLOON:
        case KIND_TORCH:
        case KIND_BUOY:
        case KIND_AIR_ZIPPER:
        case KIND_LOG:
        case KIND_GROUND_ZIPPER:
        case KIND_WATER_ZIPPER:
        case KIND_SILVER_COIN:
        case KIND_SILVER_COIN_2:
            break;
        default:
            return NULL;
    }
    if (obj->entry == NULL || (obj->entry->size & 0x3F) != sizeof(DsThingEntry)) {
        return NULL;
    }
    return (const DsThingEntry *) obj->entry;
}

/* after its kind has set it up */
void dsThingInit(Object *obj) {
    const DsThingEntry *thing;

    thing = dsThingOf(obj);
    if (thing == NULL) {
        return;
    }
    obj->trans.scale = obj->header->scale * thing->scale / FX_ONE;
    if (obj->shadow != NULL) {
        obj->shadow->scale = thing->shadow / UNIT / SHADOW_HALF;
    }
    switch (obj->behaviorId) {
        case KIND_BALLOON:
            ((WeaponBalloonState *) obj->data.any)->scale = obj->trans.scale;
            break;
        case KIND_BUOY:                 /* a flat picture: nothing runs into it */
            obj->data.any = NULL;
            obj->interaction->flags = 0;
            obj->prop0.i = obj->trans.y * UNIT;
            obj->prop1.i = thing->own[2];
            break;
        case KIND_LOG:
            obj->data.any = NULL;
            obj->prop0.i = 0;
            obj->prop1.i = randomRange(0, 0x1FFF) - 0x1000;
            break;
        case KIND_SCENERY:
            if (obj->interaction != NULL && thing->reach != 0) {
                obj->interaction->flags = HIT_PUSHED;
                obj->interaction->type = HIT_CYLINDER;
                obj->interaction->weight = 0;
            }
            break;
    }
}

static s32 VehicleOf(const Racer *racer) {
    return racer->vehicle >= 0 && racer->vehicle < 3 ? racer->vehicle : 0;
}

/* the least distance of a place from a way */
static f32 WayDistance(const Vec3f *from, const Vec3f *to, const Vec3f *at) {
    Vec3f way;
    Vec3f off;
    f32 length;
    f32 share;

    way = (Vec3f) { to->x - from->x, to->y - from->y, to->z - from->z };
    off = (Vec3f) { at->x - from->x, at->y - from->y, at->z - from->z };
    length = way.x * way.x + way.y * way.y + way.z * way.z;
    share = 0.0f;
    if (length > 0.0f) {
        share = (off.x * way.x + off.y * way.y + off.z * way.z) / length;
        share = share < 0.0f ? 0.0f : share > 1.0f ? 1.0f : share;
    }
    off.x -= way.x * share;
    off.y -= way.y * share;
    off.z -= way.z * share;
    return sqrtf(off.x * off.x + off.y * off.y + off.z * off.z);
}

/* whether one of a racer's two spheres met the thing's in this tick */
s32 dsThingMeets(const Object *obj, const DsThingEntry *thing, const Object *racerObj) {
    const Racer *racer;
    Vec3f at;
    Vec3f sphere;
    Vec3f from;
    Vec3f to;
    Vec3f was;
    fx32 radius;
    s32 i;

    racer = racerObj->data.racer;
    at = (Vec3f) { obj->entry->x, obj->entry->y + thing->above / UNIT, obj->entry->z };
    was = (Vec3f) { racerObj->interaction->x, racerObj->interaction->y, racerObj->interaction->z };
    to = (Vec3f) { racerObj->trans.x, racerObj->trans.y, racerObj->trans.z };
    if (fabsf(to.x - was.x) + fabsf(to.y - was.y) + fabsf(to.z - was.z) > FAR_MOVE) {
        was = to;
    }
    for (i = 0; i < 2; i++) {
        sphere = (Vec3f) { 0.0f, i == 0 ? SPHERE_ABOVE : 0.0f, -SPHERE_BEHIND };
        vecRotate(&racerObj->trans, &sphere);
        from = (Vec3f) { was.x + sphere.x, was.y + sphere.y, was.z + sphere.z };
        to = (Vec3f) { racerObj->trans.x + sphere.x, racerObj->trans.y + sphere.y, racerObj->trans.z + sphere.z };
        radius = (i == 0 ? sFront : sBack)[VehicleOf(racer)] + thing->reach;
        if (WayDistance(&from, &to, &at) <= radius / UNIT) {
            return TRUE;
        }
    }
    return FALSE;
}

/* the racer that met it, the nearest of them; NULL: none */
Object *dsThingTaker(const Object *obj, const DsThingEntry *thing) {
    Object **racers;
    Object *taker;
    f32 distance;
    f32 best;
    f32 x;
    f32 z;
    s32 count;
    s32 i;

    taker = NULL;
    best = 0.0f;
    racers = racersGet(&count);
    for (i = 0; i < count; i++) {
        if (!dsThingMeets(obj, thing, racers[i])) {
            continue;
        }
        x = racers[i]->trans.x - obj->trans.x;
        z = racers[i]->trans.z - obj->trans.z;
        distance = x * x + z * z;
        if (taker == NULL || distance < best) {
            taker = racers[i];
            best = distance;
        }
    }
    return taker;
}

/* the zippers in the air are there when planes race */
s32 dsPlanesRace(void) {
    Object **racers;
    s32 count;
    s32 i;

    racers = racersGet(&count);
    for (i = 0; i < count; i++) {
        if (racers[i]->data.racer->vehicle == 2) {
            return TRUE;
        }
    }
    return FALSE;
}

/* how large a balloon is so many ticks after it was taken, and whether it can be taken then: five frames there is none,
 * from the sixth on it grows by a sixty-fourth of its size, and at four fifths it can be taken */
f32 dsBalloonGrown(s32 ticks, s32 *isThere) {
    s32 steps;

    steps = ticks - 12;                 /* half frames: steps of 0x20 */
    steps = steps < 0 ? 0 : steps > 128 ? 128 : steps;
    *isThere = steps * 0x20 >= 0xD00 + 0x40;
    return steps / 128.0f;
}

/* ---- the plants ----------------------------------------------------------------------------- */

/* where the sphere is from a racer's place with which it runs into a plant, and how near that lets it come */
f32 dsPlantRoom(const Object *plant, const Object *racerObj, Vec3f *sphere) {
    const DsThingEntry *thing;

    *sphere = (Vec3f) { 0.0f, 0.0f, -SPHERE_BEHIND };
    vecRotate(&racerObj->trans, sphere);
    thing = dsThingOf(plant);
    return (thing->reach + sBody[VehicleOf(racerObj->data.racer)]) / UNIT;
}

/* it is a plant of that cartridge that a racer can run into */
s32 dsIsPlant(const Object *obj) {
    const DsThingEntry *thing;

    if (obj->behaviorId != KIND_SCENERY) {
        return FALSE;
    }
    thing = dsThingOf(obj);
    return thing != NULL && thing->reach != 0;
}

/* a racer so high over the plant's foot is over the plant */
s32 dsPlantIsUnder(f32 above, f32 room) {
    return above > UPRIGHT / UNIT + room;
}

/* a racer has run into it */
void dsPlantHit(Object *obj, const Vec3f *speed) {
    fx32 way;

    way = sqrtf(speed->x * speed->x + speed->y * speed->y + speed->z * speed->z) * FRAME_SPEED;
    if (way <= LEAST_SWING_SPEED) {
        return;
    }
    obj->prop1.h[0] = way * FULL_SWING / SWING_SPEED;
    obj->prop1.h[1] = 0;
    if (obj->prop0.i == 0) {
        soundPointPlay(SOUND_BUMP, obj->trans.x, obj->trans.y, obj->trans.z, 4, NULL);
        obj->prop0.i = SWING_SOUND_WAIT;
    }
    if (obj->prop1.h[0] > SWING_THROWS && menuViewerCount() < 2 && obj->header->particleCount > 0) {
        obj->particleFlags = 1 << (obj->header->particleCount == 1 ? 0 : randomRange(0, obj->header->particleCount - 1));
        emittersUpdate(obj, 2);
    }
}

/* it swings, a quarter of the way to and fro in a frame, each time less */
void dsPlantUpdate(Object *obj) {
    static const s8 sSine[] = { 0, 1, 0, -1 };

    if (!gTickWhole) {
        return;
    }
    if (obj->prop0.i > 0) {
        obj->prop0.i--;
    }
    if (obj->prop1.h[0] < SWING_LESS) {
        obj->prop1.h[0] = 0;
        obj->prop1.h[1] = 0;
    } else {
        obj->prop1.h[0] -= SWING_LESS;
        obj->prop1.h[1] = (obj->prop1.h[1] + 1) & 3;
    }
    obj->trans.roll = obj->prop1.h[0] * sSine[obj->prop1.h[1]];
}

/* ---- on the water --------------------------------------------------------------------------- */

/* every twelfth frame it looks how high the water is, and goes there by small steps */
void dsBuoyUpdate(Object *obj) {
    const DsThingEntry *thing;
    fx32 height;
    fx32 y;

    if (!gTickWhole) {
        return;
    }
    thing = dsThingOf(obj);
    if (++obj->prop1.i >= FLOAT_LOOKS) {
        obj->prop1.i -= FLOAT_LOOKS;
        gDsBlock = obj->cell;
        height = dsGroundWater(obj->entry->x * 64, obj->entry->z * 64, 0, FX_MOST) - dsMul(thing->reach, FLOAT_DEPTH);
        obj->prop0.i = height + thing->above;
    }
    y = obj->trans.y * UNIT;
    if (y < obj->prop0.i) {
        y = MIN(y + FLOAT_STEP, obj->prop0.i);
    } else {
        y = MAX(y - FLOAT_STEP, obj->prop0.i);
    }
    obj->trans.y = y / UNIT;
}

/* who hits a log below its middle is thrown back, and it gets a part of his speed: how far he is from the middle counts
 * for both. normal: of the face he met, 0x1000 long */
static void LogPush(Object *obj, Object *racerObj, const DsVec *normal) {
    DsVec at;
    DsVec racerAt;
    DsVec axis;
    DsVec v;
    DsVec push;
    DsVec side;
    DsVec off;
    DsVec rest;
    DsVec speed;
    fx32 distance;
    fx32 by;
    fx32 dot;
    fx32 k;

    dsVecSet(&at, obj->trans.x * UNIT, obj->trans.y * UNIT, obj->trans.z * UNIT);
    dsVecSet(&racerAt, racerObj->trans.x * UNIT, racerObj->trans.y * UNIT, racerObj->trans.z * UNIT);
    if (racerAt.y >= at.y + LOG_LOW) {
        return;
    }
    axis.x = dsSin((u16) obj->trans.yaw << 4);
    axis.y = 0;
    axis.z = dsCos((u16) obj->trans.yaw << 4);
    v = *normal;
    dsVecScale(dsVecDot(&v, &axis), &axis, &v);
    distance = dsVecDistance(&racerAt, &at);
    by = dsMul(dsMul(obj->prop0.i << 1, 0x3244), distance) >> 8;
    by = dsMul(by, dsMul(distance, 0x266));
    dsVecScale(by, &axis, &push);
    side.x = axis.z;
    side.z = -axis.x;
    side.y = 0;
    dsVecSub(&at, &racerAt, &off);
    dot = dsVecDot(&side, &off);
    if (dot < 0) {
        push.x = -push.x;
        push.z = -push.z;
    }
    dsVecSub(&v, &push, &rest);
    k = dsVecDot(&axis, &rest);
    if (dot < 0) {
        k = -k;
    }
    obj->prop0.i = dsClamp(obj->prop0.i + dsMul(dsMul(k, distance), 0x8000), -0x3800, 0x3800);
    obj->prop1.i = dsClamp(obj->prop1.i + ((randomRange(0, 0x3FF) - 0x1000) >> 1), -0x1000, 0x1000);
    dsVecReflect(&axis, &rest, 0x99A);
    dsVecSet(&speed, racerObj->velX * FRAME_SPEED, racerObj->velY * FRAME_SPEED, racerObj->velZ * FRAME_SPEED);
    dsVecAdd(&rest, &speed, &rest);
    dsVecAdd(&rest, &push, &v);
    racerObj->velX = v.x / FRAME_SPEED;
    racerObj->velY = v.y / FRAME_SPEED;
    racerObj->velZ = v.z / FRAME_SPEED;
    racerBump(racerObj, racerObj->data.racer);
}

/* a racer that drives as in that game has run into a thing with faces */
void dsLogHit(Object *obj, Object *racerObj, const DsVec *normal) {
    if (obj->behaviorId == KIND_LOG && dsThingOf(obj) != NULL) {
        LogPush(obj, racerObj, normal);
    }
}

/* it turns and rocks; one of this cartridge's racers meets it from the side of the log it is at */
void dsLogUpdate(Object *obj, s32 updateRate) {
    Object *racerObj;
    DsVec normal;
    Vec3f way;
    f32 length;

    racerObj = obj->collision->obj;
    obj->collision->obj = NULL;
    if (racerObj != NULL && racerObj->behaviorId == KIND_RACER && !dsDrives(racerObj->data.racer) && gTickWhole) {
        way = (Vec3f) { racerObj->trans.x - obj->trans.x, racerObj->trans.y - obj->trans.y,
                        racerObj->trans.z - obj->trans.z };
        length = way.x * mathCosf(obj->trans.yaw) - way.z * mathSinf(obj->trans.yaw);
        way.x -= length * mathCosf(obj->trans.yaw);
        way.z += length * mathSinf(obj->trans.yaw);
        length = sqrtf(way.x * way.x + way.y * way.y + way.z * way.z);
        if (length > 0.0f) {
            dsVecSet(&normal, way.x / length * FX_ONE, way.y / length * FX_ONE, way.z / length * FX_ONE);
            LogPush(obj, racerObj, &normal);
        }
    }
    obj->trans.pitch += obj->prop1.i * updateRate / 32;
    obj->trans.yaw += obj->prop0.i * updateRate / 32;
    if (netRaceIsOn() || menuViewerCount() > 1) {   /* with several players it turns evenly */
        obj->prop1.i = 0x99A;
        obj->prop0.i = 0x1333;
    } else if (gTickWhole) {
        obj->prop0.i = dsMul(obj->prop0.i, 0xFD7);
        if (dsAbs(obj->prop1.i) > 0x19A) {
            obj->prop1.i = dsMul(obj->prop1.i, 0xFAE);
        }
    }
}
