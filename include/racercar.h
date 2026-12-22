/* racercar.h: what the racer sources of cars, loops and the racers' update share: the pad's bits,
 * angle arithmetic and small views of the data they read.
 */
#ifndef RACERCAR_H
#define RACERCAR_H

#include "game.h"

#define PAD_A 0x8000
#define PAD_B 0x4000
#define PAD_Z 0x2000
#define PAD_R 0x0010

#define COMPUTER -1                     /* Racer.playerIndex of a racer no pad drives */
#define NO_SURFACE 255

/* brings the difference of two angles back between -0x8000 and 0x8000 */
#define WRAP_ANGLE(a)       \
    if ((a) > 0x8000) {     \
        (a) -= 0xFFFF;      \
    }                       \
    if ((a) < -0x8000) {    \
        (a) += 0xFFFF;      \
    }

/* A racer as the level's map places it */
typedef struct RacerEntry {
    ObjectEntry common;
    s16 roll;                   /* 0x08 */
    s16 pitch;                  /* 0x0A */
    s16 yaw;                    /* 0x0C */
    s16 player;                 /* 0x0E  0 to 3, anything else: the computer */
} RacerEntry;

/* Where a wheel sits on the vehicle and how far it reaches */
typedef struct WheelPoint {
    f32 x, y, z;
    f32 radius;
} WheelPoint;

/* A checkpoint of the course: 0x3C bytes */
typedef struct Checkpoint {
    u8 chk_0[0x28];             /* 0x00 */
    Object *obj;                /* 0x28 */
    u8 chk_2C[0xA];             /* 0x2C */
    s8 kind[4];               /* 0x36  by the path a racer takes */
    s8 chk_3A[2];               /* 0x3A */
} Checkpoint;

/* A racer's row of the misc table 20: 0x80 bytes */
typedef struct BoostRow {
    u8 bst_0[0x70];             /* 0x00 */
    u8 state;                   /* 0x70 */
    u8 bst_71[3];               /* 0x71 */
    f32 strength;               /* 0x74 */
    u8 bst_78[8];               /* 0x78 */
} BoostRow;

#endif
