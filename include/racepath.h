/* racepath.h: what the racer code reads from its neighbours: the checkpoints of the track, a shot or
 * dropped weapon's own data and the lengths of a model's animations.
 */
#ifndef RACEPATH_H
#define RACEPATH_H

#include "game.h"

/* A checkpoint of the track: 60 bytes. The sideways way across it is (dirZ, 0, -dirX). */
typedef struct Checkpoint {
    f32 dirX;                   /* 0x00 */
    f32 dirY;                  /* 0x04 */
    f32 dirZ;                   /* 0x08 */
    f32 planeOffset;                  /* 0x0C */
    f32 x;                      /* 0x10 */
    f32 y;                      /* 0x14 */
    f32 z;                      /* 0x18 */
    f32 scale;                  /* 0x1C */
    f32 distance;               /* 0x20  to the next one */
    f32 branchDistance;         /* 0x24  to the next one's branch */
    Object *obj;                /* 0x28 */
    s16 radius;                 /* 0x2C  its number until all are sorted */
    s8 offsetX[4];              /* 0x2E  where each of the four paths crosses it */
    s8 offsetY[4];              /* 0x32 */
    s8 kind[4];                 /* 0x36  what a computer racer does here */
    s8 branch;                  /* 0x3A  the checkpoint of the other way, -1: none */
    u8 turnSign;                  /* 0x3B */
} Checkpoint;

/* What a weapon object keeps (Object.data.any) */
typedef struct WeaponData {
    Object *target;             /* 0x00 */
    Object *owner;              /* 0x04 */
    s8 wpn_8;                   /* 0x08 */
    s8 vehicle;                   /* 0x09 */
    s8 wpn_A;                   /* 0x0A */
    s8 state;                   /* 0x0B */
    f32 wpn_C;                  /* 0x0C */
    f32 speed;                  /* 0x10 */
    s32 wpn_14;                 /* 0x14 */
    s8 weaponId;                /* 0x18 */
    s8 checkpoint;              /* 0x19 */
} WeaponData;

/* One of a model's animations (ObjectModel.animations) */
typedef struct ModelAnimation {
    void *data;                 /* 0x00 */
    s32 frames;                 /* 0x04 */
} ModelAnimation;

/* the pad's buttons as the game keeps them */
#define BUTTON_A 0x8000
#define BUTTON_B 0x4000
#define BUTTON_Z 0x2000
#define BUTTON_R 0x0010
#define BUTTON_C_UP 0x0008

/* An angle's difference brought back into -0x8000 to 0x8000 */
#define WRAP_ANGLE(a)     \
    if ((a) > 0x8000) {   \
        (a) -= 0xFFFF;    \
    }                     \
    if ((a) < -0x8000) {  \
        (a) += 0xFFFF;    \
    }

#endif
