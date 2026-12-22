/* light.h: the lights of a level and the lights that hang on objects (src/objects/lights.c). */
#ifndef LIGHT_H
#define LIGHT_H

#include "game.h"
#include "level.h"

/* Light.kind */
#define LIGHT_BOX 0                     /* the same everywhere in a box */
#define LIGHT_BALL 1
#define LIGHT_PILLAR 2                  /* the height does not count for the distance */

/* Light.shape */
#define LIGHT_ONE_WAY 2                 /* shines only to one side */

/* Light.falloff: how it gets weaker with the distance */
#define FALLOFF_LINEAR 1
#define FALLOFF_ROOT 2
#define FALLOFF_COSINE 3
#define FALLOFF_COSINE_SQUARE 4
#define FALLOFF_SQUARE 5

#define LIGHT_FOREVER 0xFFFF            /* a time that does not run out */

typedef struct LightStep {
    u8 r, g, b, a;
    s32 time;
} LightStep;

/* A light: 0x88 bytes. Colours and brightness are 16.16. */
typedef struct Light {
    u8 kind;                    /* 0x00 */
    u8 shape;                   /* 0x01 */
    u8 mask;                    /* 0x02  what it shines on: 2 models, 4 sprites */
    u8 falloff;                 /* 0x03 */
    u8 on;                      /* 0x04 */
    u8 changed;                 /* 0x05  its box and direction are to be worked out again */
    s16 homeX, homeY, homeZ;    /* 0x06  from the object it hangs on */
    Object *obj;                /* 0x0C */
    f32 x, y, z;                /* 0x10 */
    s32 r, g, b, brightness;    /* 0x1C */
    s32 rStep, gStep, bStep, brightnessStep; /* 0x2C */
    u16 rTime, gTime, bTime, brightnessTime; /* 0x3C */
    LightStep *steps;           /* 0x44  colours it runs through, NULL: none */
    u16 stepCount;              /* 0x48 */
    u16 stepIndex;              /* 0x4A */
    u16 stepTime;               /* 0x4C */
    u16 stepsLength;            /* 0x4E */
    s16 x1, y1, z1;             /* 0x50  the box around it */
    s16 x2, y2, z2;             /* 0x56 */
    f32 radius;                 /* 0x5C */
    f32 radiusY;                /* 0x60 */
    f32 radiusZ;                /* 0x64 */
    f32 radiusSquare;           /* 0x68 */
    f32 radiusInverse;          /* 0x6C */
    s16 yaw, pitch;             /* 0x70 */
    s16 yawStep, pitchStep;     /* 0x74 */
    u16 yawTime, pitchTime;     /* 0x78 */
    f32 dirX, dirY, dirZ;       /* 0x7C */
} Light;

/* A light as the level's map places it */
typedef struct LightMapEntry {
    ObjectEntry common;         /* 0x00 */
    u8 kindFalloff;             /* 0x08  the kind in the high 4 bits */
    u8 shapeMask;               /* 0x09  the shape in the high 3 bits */
    u8 r, g, b, brightness;     /* 0x0A */
    s16 radius;                 /* 0x0E */
    s16 radiusY;                /* 0x10 */
    s16 radiusZ;                /* 0x12 */
    s16 yaw;                    /* 0x14 */
    s16 pitch;                  /* 0x16 */
    s16 yawStep;                /* 0x18 */
    s16 pitchStep;              /* 0x1A */
    u8 colourCycle;             /* 0x1C  of the level's header, 7 and above: none */
} LightMapEntry;

/* A light on an object, as its header has it: 24 bytes */
typedef struct ObjectLight {
    u8 yaw;                     /* 0x00 */
    u8 pitch;                   /* 0x01 */
    u8 r, g, b, brightness;     /* 0x02 */
    u16 colourCycle;            /* 0x06  an asset's number, 0xFFFF: none */
    u32 kind : 4;               /* 0x08 */
    u32 on : 4;
    u32 shape : 8;              /* 0x09 */
    u32 falloff : 8;            /* 0x0A */
    u32 mask : 8;               /* 0x0B */
    s16 x, y, z;                /* 0x0C */
    u16 radius;                 /* 0x12 */
    u16 radiusY;                /* 0x14 */
    u16 radiusZ;                /* 0x16 */
} ObjectLight;

/* A light that reaches the object in hand: 20 bytes */
typedef struct LightOnObject {
    Light *light;               /* 0x00 */
    s32 r, g, b;                /* 0x04 */
    s32 brightness;             /* 0x10 */
} LightOnObject;

#endif
