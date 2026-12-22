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

/* A light. Colours and brightness are 16.16. */
typedef struct Light {
    u8 kind;
    u8 shape;
    u8 mask;                    /* what it shines on: 2 models, 4 sprites */
    u8 falloff;
    u8 on;
    u8 changed;                 /* its box and direction are to be worked out again */
    s16 homeX, homeY, homeZ;    /* from the object it hangs on */
    Object *obj;
    f32 x, y, z;
    s32 r, g, b, brightness;
    s32 rStep, gStep, bStep, brightnessStep;
    u16 rTime, gTime, bTime, brightnessTime;
    const LightStep *steps;         /* colours it runs through, NULL: none */
    u16 stepCount;
    u16 stepIndex;
    u16 stepTime;
    u16 stepsLength;
    s16 x1, y1, z1;             /* the box around it */
    s16 x2, y2, z2;
    f32 radius;
    f32 radiusY;
    f32 radiusZ;
    f32 radiusSquare;
    f32 radiusInverse;
    s16 yaw, pitch;
    s16 yawStep, pitchStep;
    u16 yawTime, pitchTime;
    f32 dirX, dirY, dirZ;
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

/* A light on an object, as its header has it. No header of the cartridge has any */
typedef struct ObjectLight {
    u8 yaw;
    u8 pitch;
    u8 r, g, b, brightness;
    u16 colourCycle;            /* an asset's number, 0xFFFF: none */
    u8 kind;
    u8 on;
    u8 shape;
    u8 falloff;
    u8 mask;
    s16 x, y, z;
    u16 radius;
    u16 radiusY;
    u16 radiusZ;
} ObjectLight;

/* A light that reaches the object in hand */
typedef struct LightOnObject {
    Light *light;
    s32 r, g, b;
    s32 brightness;
} LightOnObject;

#endif
