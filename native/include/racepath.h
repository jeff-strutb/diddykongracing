/* racepath.h: what the racer code reads from its neighbours: the checkpoints of the track,
 * the entry a racer is made from, its wheels, its boost and the lengths of a
 * model's animations.
 */
#ifndef RACEPATH_H
#define RACEPATH_H

#include "game.h"

/* A checkpoint of the track. The sideways way across it is (dirZ, 0, -dirX). */
typedef struct Checkpoint {
    f32 dirX;
    f32 dirY;
    f32 dirZ;
    f32 planeOffset;
    f32 x;
    f32 y;
    f32 z;
    f32 scale;
    f32 distance;               /* to the next one */
    f32 branchDistance;         /* to the next one's branch */
    Object *obj;
    s16 radius;                 /* its number until all are sorted */
    s8 offsetX[4];              /* where each of the four paths crosses it */
    s8 offsetY[4];
    s8 kind[4];                 /* what a computer racer does here */
    s8 branch;                  /* the checkpoint of the other way, -1: none */
    u8 turnSign;
} Checkpoint;

/* One of a model's animations (ObjectModel.animations) */
typedef struct ModelAnimation {
    void *data;
    s32 frames;
} ModelAnimation;

/* The entry a racer is made from */
typedef struct RacerEntry {
    ObjectEntry common;
    s16 roll;
    s16 pitch;
    s16 yaw;
    s16 player;                 /* 0 to 3, anything else (NO_PLAYER): the computer */
} RacerEntry;

/* One of a racer's wheels before the racer's turn: assets 51 to 55 hold four each */
typedef struct WheelPoint {
    f32 x, y, z;
    f32 radius;
} WheelPoint;

/* A flame at one of a vehicle's exhausts, moving between two sizes */
typedef struct BoostShape {
    f32 x, y, z;
    f32 spriteScale;
    f32 spriteWave;
    f32 radius;
    f32 radiusWave;
    f32 length;
    f32 lengthWave;
} BoostShape;

/* A racer's boost: asset 20 has ten. A vehicle's shape and a racer's state and pictures are read
 * from the same table. The racer's update (car, hovercraft, plane) lights it: state and size */
typedef struct BoostEffect {
    BoostShape shapes[3];       /* by the vehicle */
    s16 spriteId;
    s16 textureId;
    u8 state;                   /* 0: off or starting, 1: shrinking from full, 2: burning */
    u8 bst_71;
    u8 phase;
    s8 hold;                    /* ticks it burns on */
    f32 size;
    Sprite *sprite;
    Texture *texture;
} BoostEffect;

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
