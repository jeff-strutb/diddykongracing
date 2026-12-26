/* trap.cpp: what a racer drops for the others, built on the pickup: how it comes down to the ground or the water, and the
   list of the sixteen that may lie on a course. When there is no room the oldest goes. */
#include "ds.h"
#include "pickup.h"

extern "C" {

#define NO_WATER ((fx32) 0x90000000)
enum { GROUND_NONE, GROUND_LAND, GROUND_WATER };

typedef struct { Pickup *trap; u32 age; } PlacedTrap;

extern PlacedTrap gTraps[16];
extern u8 vtShot[], vtCannonball[], vtShotPart[], vtTrap[], vtTrapPart[], vtTrapPart2[];
extern u8 vtPickupPart[], vtPickup[], vtPickupPart2[], vtPickupPart3[];
extern void *gTrack;                        /* the water */
extern u8 surfaceForDrop[];                      /* which walls count */

extern void *spriteObjectInit(void *self);
extern void colliderInit(Collider *self);
extern void racerRefClear(CourseObject **owner);                /* nobody */
extern fx32 trackDrawGetLowest(void *ground);      /* the lowest place of the course */
extern fx32 trackPartsGetWater(void *water, fx32 x, fx32 z, fx32 none, fx32 top);
extern void pickupMoveCollider(Pickup *self, Vec *to);
extern void pickupUpdate(Pickup *self);
extern void pickupTake(Pickup *self, u16 player);

s32 groundFind(const Vec *at, fx32 *height);

static inline fx32 trapAbs(fx32 x)
{
    fx32 sign = x >> 31;

    return (x ^ sign) - sign;
}

/* @implements main:0202BBD4 ds trapInit */
Pickup *trapInit(Pickup *self)
{
    spriteObjectInit(self);
    self->part.vt = vtPickupPart;
    colliderInit(&self->part.collider);
    *(void **) &self->part.collider = vtShot;
    self->part.collider.one = 1;
    *(void **) &self->part.collider = vtCannonball;
    *(void **) &self->part.collider = vtShotPart;
    *(void **) self = vtPickup;
    self->vtDrawable = vtPickupPart2;
    self->part.vt = vtPickupPart3;
    racerRefClear(&self->owner);
    *(void **) self = vtTrap;
    self->vtDrawable = vtTrapPart;
    self->part.vt = vtTrapPart2;
    self->hasLanded = FALSE;
    self->floats = FALSE;
    return self;
}

/* @implements main:0202BC6C ds trapFindGround
   FALSE where there is none and height is left as it is */
BOOL trapFindGround(Pickup *self, fx32 *height)
{
    s32 ground = groundFind(&self->pos, height);

    self->onWater = ground == GROUND_WATER;
    if (ground)
        return TRUE;
    return FALSE;
}

/* @implements main:0202BC94 ds trapFall
   a step down, until it stands on something */
void trapFall(Pickup *self)
{
    if (!self->hasLanded && !self->floats) {
        fx32 half = FX_MulFunc(self->height, self->scale.y) >> 1;
        fx32 top = self->pos.y + half;
        fx32 ground = trackDrawGetLowest(gGround->ground) - 0xA000;
        BOOL found = trapFindGround(self, &ground);
        fx32 far = trapAbs(top - ground);
        fx32 rest = ground + half;

        if ((top < ground || far < 0x800) && found) {
            self->hasLanded = TRUE;
            self->pos.y = rest;
        } else {
            self->pos.y = fxStep(self->pos.y, rest, 0x333);
        }
    }
}

/* @implements main:0202BD1C ds trapIsLost
   five units below the course */
BOOL trapIsLost(Pickup *self)
{
    if (self->pos.y < trackDrawGetLowest(gGround->ground) - 0x5000)
        return TRUE;
    return FALSE;
}

/* @implements main:0202BD44 ds trapPutDown
   lets it lie at once if the ground is no farther below than that */
void trapPutDown(Pickup *self, fx32 near)
{
    fx32 half = FX_MulFunc(FX_MulFunc(self->height, self->scale.y), 0x800);
    fx32 ground = self->pos.y;

    trapFindGround(self, &ground);
    if (self->pos.y - half - ground < near) {
        self->pos.y = ground + half;
        self->hasLanded = TRUE;
    }
    pickupMoveCollider(self, &self->pos);
}

/* @implements main:0202BD94 ds trapWayIsFree
   no wall for a ball between two places */
BOOL trapWayIsFree(const Vec *from, const Vec *to, fx32 radius)
{
    GroundHits hits;

    surfaceHitsInit(&hits, 1, surfaceForDrop);
    if (!areaTreeHitBallLine(gGround->ground, from, to, radius, &hits))
        return TRUE;
    return FALSE;
}

/* @implements main:0202BDD4 ds groundFind
   the height of land or water under a place, whichever is higher */
s32 groundFind(const Vec *at, fx32 *height)
{
    fx32 water = trackPartsGetWater(gTrack, at->x, at->z, NO_WATER, FX32_MAX);
    Vec from;
    s32 ground;

    from.x = at->x;
    from.y = at->y + 0x1000;
    from.z = at->z;
    if (areaTreeFindGround(gGround->ground, &from, &from, NULL, NULL, NULL)) {
        if (water != NO_WATER) {
            if (water > from.y) {
                ground = GROUND_WATER;
                *height = water;
            } else {
                ground = GROUND_LAND;
                *height = from.y;
            }
        } else {
            ground = GROUND_LAND;
            *height = from.y;
        }
    } else {
        if (water != NO_WATER)
            *height = water;
        ground = GROUND_NONE;
    }
    return ground;
}

/* @implements main:0202BE60 ds trapsClear */
void trapsClear(void)
{
    MI_CpuFill8(gTraps, 0, sizeof(gTraps));
}

/* @implements main:0202BE74 ds trapsUpdate */
void trapsUpdate(void)
{
    for (s32 i = 0; i < 16; i++) {
        if (gTraps[i].trap)
            gTraps[i].age++;
    }
}

/* @implements main:0202BE94 ds trapsAdd */
void trapsAdd(Pickup *trap)
{
    s32 oldest = -1;
    u32 age = 0;

    for (s32 i = 0; i < 16; i++) {
        if (gTraps[i].age > age) {
            age = gTraps[i].age;
            oldest = i;
        }
        if (!gTraps[i].trap) {
            gTraps[i].trap = trap;
            gTraps[i].age = 0;
            return;
        }
    }
    gTraps[oldest].trap->vanish();
    gTraps[oldest].trap = trap;
    gTraps[oldest].age = 0;
}

/* @implements main:0202BEE8 ds trapsRemove */
void trapsRemove(Pickup *trap)
{
    for (s32 i = 0; i < 16; i++) {
        if (gTraps[i].trap == trap) {
            gTraps[i].trap = NULL;
            gTraps[i].age = 0;
        }
    }
}

/* @implements main:0202BF0C ds trapDestroy */
void *trapDestroy(Pickup *self)
{
    pickupPartDestroy(&self->part);
    spriteObjectDestroy2(self);
    return self;
}

/* @implements main:0202BF20 ds trapDelete */
void *trapDelete(Pickup *self)
{
    pickupPartDestroy(&self->part);
    spriteObjectDestroy2(self);
    objectFree(self);
    return self;
}

/* @implements main:0202BF3C ds pickupUpdateFromPart
   the same, called through the pickup part, 0xA4 bytes into the object */
asm void pickupUpdateFromPart(void)
{
    push {r2}
    ldr r2, =0xFFFFFF5C
    add r0, r2, r0
    pop {r2}
    mov r12, r2
    ldr r2, =pickupUpdate
    push {r2}
    mov r2, r12
    pop {pc}
}

/* @implements main:0202BF58 ds pickupStartFromPart
   the same, called through the pickup part, 0xA4 bytes into the object */
asm void pickupStartFromPart(void)
{
    push {r2}
    ldr r2, =0xFFFFFF5C
    add r0, r2, r0
    pop {r2}
    mov r12, r2
    ldr r2, =pickupStart
    push {r2}
    mov r2, r12
    pop {pc}
}

/* @implements main:0202BF74 ds pickupTakeFromPart
   the same, called through the pickup part, 0xA4 bytes into the object */
asm void pickupTakeFromPart(void)
{
    push {r2}
    ldr r2, =0xFFFFFF5C
    add r0, r2, r0
    pop {r2}
    mov r12, r2
    ldr r2, =pickupTake
    push {r2}
    mov r2, r12
    pop {pc}
}

}
