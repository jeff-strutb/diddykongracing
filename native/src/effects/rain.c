/* rain.c: rain and thunder. Two sheets of texture slide over the whole screen, turned with the
 * camera; splashes stand on the ground about the first racer; and when it rains hard, thunder.
 */
#include "weather.h"
#include "audio.h"
#include "tick.h"

#define RAIN_LAYERS 2
#define RAIN_SPLASHES 8
#define SPLASH_FRAMES 256
#define SPLASH_SPRITE_FLAGS 0x10E
#define SOUND_LIGHTNING 39
#define SOUND_RAIN 574
#define SOUND_THUNDER 575
#define THUNDER_INTENSITY 48000         /* no thunder in lighter rain */
#define COORDINATE_ROOM 32000           /* a texture coordinate has 16 bits */

/* A sheet of rain */
typedef struct RainLayer {
    s16 u, v;                   /* 0x00  where its texture is now */
    s16 repeatU, repeatV;       /* 0x04  8.8 fixed */
    s16 speedU, speedV;         /* 0x08  a tick */
    Texture *texture;           /* 0x0C */
    u8 r, g, b;                 /* 0x10 */
    u8 envR, envG, envB;        /* 0x13 */
    u8 opacity;                 /* 0x16 */
    u8 pad;
} RainLayer;

typedef struct RainSplash {
    Transform trans;            /* 0x00  flags: 1 while it is seen */
    s16 frame;                  /* 0x18  8.8 fixed */
    s16 opacity;                /* 0x1A */
} RainSplash;

/* Where a sheet's texture was drawn in the tick before: the same place as RainLayer's, but going on past
 * the texture's edge, so that the picture between two ticks lies between the two places */
typedef struct RainPlace {
    s32 u, v;
    u32 serial;                 /* another when it had to go back */
} RainPlace;

extern f32 gRainCorners[8];             /* x and y of four: a square a sheet of rain is made of */
extern RainSplash gRainSplashes[RAIN_SPLASHES];
extern RainLayer gRainLayers[RAIN_LAYERS];
extern s32 gRainIntensity;              /* 0x10000 is full */
extern s32 gRainIntensityStep;
extern s32 gRainIntensityTarget;
extern s32 gRainOpacity;
extern s32 gRainOpacityStep;
extern s32 gRainOpacityTarget;
extern s32 gRainTimer;
extern s32 gThunderTimer;
extern s32 gLightningTimer;
extern s32 gRainSplashTimer;
extern Sprite *gRainSplashSprite;
extern SoundPoint *gRainSound;
extern Transition gLightningTransition[1];

static RainPlace gRainPlaces[RAIN_LAYERS];
static u32 gRainSplashSerials[RAIN_SPLASHES];
static u32 gRainSplashSerial;           /* one more for each splash */

/* @implements 0x800AD144 us rainInit
   WHAT IT DOES: starts the rain
   HOW: sets the values, loads the one texture twice, once for each sheet, and the splash
   WAITS: for the pictures
   entry: the intensity and the opacity; exit: gRainOn set */
void rainInit(s32 intensity, s32 opacity) {
    gRainIntensity = intensity;
    gRainIntensityStep = 0;
    gRainIntensityTarget = gRainIntensity;
    gRainOpacity = opacity;
    gRainOpacityStep = 0;
    gRainOpacityTarget = gRainOpacity;
    gRainTimer = 0;
    gThunderTimer = 0;
    gLightningTimer = 0;
    gRainSplashTimer = 0;
    gRainLayers[0].texture = textureLoad(gWeatherAssets[1]);
    gRainLayers[1].texture = textureLoad(gWeatherAssets[1]);
    gRainSplashSprite = spriteLoad(gWeatherAssets[3], 0);
    gRainOn = TRUE;
}

/* @implements 0x800AD220 us rainFree
   WHAT IT DOES: ends the rain
   HOW: frees the pictures and the sound
   WAITS: no
   entry: nothing; exit: gRainOn cleared */
void rainFree(void) {
    if (gRainLayers[0].texture != NULL) {
        textureFree(gRainLayers[0].texture);
        gRainLayers[0].texture = NULL;
    }
    if (gRainLayers[1].texture != NULL) {
        textureFree(gRainLayers[1].texture);
        gRainLayers[1].texture = NULL;
    }
    if (gRainSplashSprite != NULL) {
        spriteFree(gRainSplashSprite);
        gRainSplashSprite = NULL;
    }
    if (gRainSound != NULL) {
        soundPointStop(gRainSound);
        gRainSound = NULL;
    }
    gRainOn = FALSE;
}

/* @implements 0x800AD2C4 us rainChange
   WHAT IT DOES: lets the rain change to another strength in a given time
   HOW: turns the seconds into ticks and works out the steps; in no time at all it changes at once
   WAITS: no
   entry: the intensity, the opacity, the seconds; exit: the targets, steps and timer set */
void rainChange(s32 intensity, s32 opacity, f32 seconds) {
    gRainTimer = seconds * 60.0;
    gRainIntensityTarget = intensity;
    if (gRainTimer <= 0) {
        gRainTimer = 0;
        gRainIntensity = intensity;
        gRainOpacity = opacity;
        gRainOpacityTarget = opacity;
        return;
    }
    gRainIntensityStep = (gRainIntensityTarget - gRainIntensity) / gRainTimer;
    gRainOpacityTarget = opacity;
    gRainOpacityStep = (gRainOpacityTarget - gRainOpacity) / gRainTimer;
}

/* @implements 0x800AD40C us rainFog
   WHAT IT DOES: sets the fog for the rain
   HOW: the harder it rains the nearer it comes
   WAITS: no
   entry: nothing; exit: the first view's fog set */
void rainFog(void) {
    s32 nearest;
    s32 farthest;

    if (gRainOn && cameraGetLayout() == 0) {
        nearest = ((gRainIntensity * -38) >> 16) + 1018;
        farthest = ((gRainIntensity * -20) >> 16) + 1023;
        fogSet(0, nearest, farthest, 28, 15, 36);
    }
}

/* @implements 0x800AD4AC us rainSetOpacity
   WHAT IT DOES: sets the rain's opacity (unreached)
   HOW: stores it
   WAITS: no
   entry: the opacity; exit: gRainOpacity set */
void rainSetOpacity(s32 opacity) {
    gRainOpacity = opacity;
}

/* @implements 0x800AD4B8 us rainUpdate
   WHAT IT DOES: moves the rain on and draws it
   HOW: brings the values nearer to their targets, then sound, splashes, thunder and the two sheets
   WAITS: no
   entry: the ticks; exit: gWeatherDL and the others moved on */
void rainUpdate(s32 updateRate) {
    s32 i;

    if (cameraGetLayout() == 0 && gRainOn) {
        if (gRainTimer > 0) {
            if (updateRate < gRainTimer) {
                gRainTimer -= updateRate;
                gRainIntensity += gRainIntensityStep * updateRate;
                gRainOpacity += gRainOpacityStep * updateRate;
            } else {
                gRainTimer = 0;
                gRainIntensity = gRainIntensityTarget;
                gRainOpacity = gRainOpacityTarget;
            }
        }
        rainPlaySound(updateRate);
        rainSplashes(updateRate);
        rainThunder(updateRate);
        if (gRainIntensity >= 256) {
            cameraDrawFlat(&gWeatherDL, &gWeatherMtx);
            for (i = 0; i < RAIN_LAYERS; i++) {
                rainDrawLayer(&gRainLayers[i], &gRainPlaces[i], updateRate);
            }
            gDPSetPrimColor(gWeatherDL++, 0, 0, 255, 255, 255, 255);
            gDPSetEnvColor(gWeatherDL++, 255, 255, 255, 0);
            drawReset(&gWeatherDL);
            cameraDrawFullScreen(&gWeatherDL);
        }
    }
}

/* @implements 0x800AD658 us rainSplashes
   WHAT IT DOES: makes splashes on the ground about the first racer and draws them
   HOW: only in hard rain, one at most every second tick. A place 50 to 500 off, half a turn from the way he faces give or take an
        eighth; of the ground heights there the nearest to his own, if less than 200 from it
   WAITS: no
   entry: the ticks; exit: gRainSplashes moved on and drawn */
void rainSplashes(s32 updateRate) {
    s32 density;
    s32 i;
    s32 index;
    s32 count;
    s32 angle;
    s32 noEnvironment;
    f32 below;
    f32 above;
    f32 distance;
    f32 x;
    f32 z;
    Object *racer;
    SurfaceHeight **heights;

    noEnvironment = TRUE;
    if (gRainSplashSprite != NULL) {
        density = ((gRainOpacity >> 2) * gRainIntensity) >> 14;
        if (density > 0x4000) {
            racer = racerGetByPlayer(0);
            gRainSplashTimer -= updateRate;
            if (gTickWhole && gRainSplashTimer <= 0 && racer != NULL) {
                i = 0;
                index = -1;
                while (i < RAIN_SPLASHES && index < 0) {
                    if (gRainSplashes[i].trans.flags == 0) {
                        index = i;
                    }
                    i++;
                }
                if (index >= 0) {
                    angle = randomRange(-0x2000, 0x2000) + racer->trans.yaw + 0x8000;
                    distance = randomRange(50, 500);
                    x = mathSinf(angle) * distance + racer->trans.x;
                    z = mathCosf(angle) * distance + racer->trans.z;
                    count = surfaceHeightsAt(blockAt(x, racer->trans.y, z), x, z, &heights);
                    if (count != 0) {
                        above = 1000.0f;
                        i = 0;
                        if (count >= 2) {
                            while (i < count - 1 && racer->trans.y < heights[i]->y) {
                                i++;
                            }
                            if (i > 0) {
                                above = racer->trans.y - heights[i]->y;
                                if (above < 0.0f) {
                                    above = -above;
                                }
                                i--;
                            }
                        }
                        below = racer->trans.y - heights[i]->y;
                        if (below < 0.0f) {
                            below = -below;
                        }
                        if (below < above) {
                            if (below > 200.0f) {
                                index = -1;
                            }
                        } else {
                            i++;
                            if (above > 200.0f) {
                                index = -1;
                            }
                        }
                        if (index >= 0) {
                            gRainSplashes[index].trans.x = x;
                            gRainSplashes[index].trans.y = heights[i]->y;
                            gRainSplashes[index].trans.z = z;
                            gRainSplashes[index].frame = 0;
                            gRainSplashes[index].trans.flags = 1;
                            gRainSplashSerials[index] = ++gRainSplashSerial;
                            gRainSplashes[index].opacity = randomRange(128, (density >> 10) + 191);
                            gRainSplashTimer = gRainSplashTimer - (density >> 10) + 64;
                            if (gRainSplashTimer < 0) {
                                gRainSplashTimer = 0;
                            }
                        }
                    }
                }
            }
        }
        for (i = 0; i < RAIN_SPLASHES; i++) {
            if (gRainSplashes[i].trans.flags != 0) {
                gRainSplashes[i].frame += updateRate * 16;
                if (gRainSplashes[i].frame >= SPLASH_FRAMES) {
                    gRainSplashes[i].trans.flags = 0;
                } else {
                    if (noEnvironment) {
                        gDPSetEnvColor(gWeatherDL++, 255, 255, 255, 0);
                        noEnvironment = FALSE;
                    }
                    gDPSetPrimColor(gWeatherDL++, 0, 0, 192, 192, 255, gRainSplashes[i].opacity);
                    gxKey(gWeatherDL++, &gRainSplashes[i], gRainSplashSerials[i], 0);
                    spriteDraw(&gWeatherDL, &gWeatherMtx, &gWeatherVtx, &gRainSplashes[i].trans, gRainSplashes[i].frame,
                               gRainSplashSprite, SPLASH_SPRITE_FLAGS);
                }
            }
        }
        gDPSetPrimColor(gWeatherDL++, 0, 0, 255, 255, 255, 255);
    }
}

/* @implements 0x800ADAB8 us rainThunder
   WHAT IT DOES: plays the thunder and the lightning
   HOW: in hard rain a sound every 15 to 19 seconds, sooner the harder it rains; ten seconds or
        less after it the flash, a screen transition, if the rain is dense and none is running
   WAITS: no
   entry: the ticks; exit: the two timers moved on */
void rainThunder(s32 updateRate) {
    if (gLightningTimer > 0) {
        gLightningTimer -= updateRate;
        if (gLightningTimer <= 0) {
            if (gRainOpacity > 0x8000) {
                if (transitionActive() == 0) {
                    transitionBegin(gLightningTransition);
                }
            }
            soundPlay(SOUND_LIGHTNING, NULL);
            gLightningTimer = 0;
        }
    } else if (gRainIntensity >= THUNDER_INTENSITY) {
        if (gThunderTimer > 0) {
            gThunderTimer -= updateRate;
        } else {
            soundPlay(SOUND_THUNDER, NULL);
            gLightningTimer = 600 - ((gRainIntensity - THUNDER_INTENSITY) >> 5);
            gThunderTimer = randomRange(900, 1140) - ((gRainIntensity - THUNDER_INTENSITY) >> 5);
        }
    }
}

/* @implements 0x800ADBC8 us rainPlaySound
   WHAT IT DOES: keeps the sound of the rain by the camera
   HOW: behind it to one side, 1152 off and nearer the harder it rains; starts it the first time
   WAITS: no
   entry: the ticks (not used); exit: gRainSound set and moved */
void rainPlaySound(s32 updateRate) {
    f32 x;
    f32 y;
    f32 z;
    f32 distance;
    f32 across;
    f32 along;

    distance = 1152.0f - (gRainIntensity >> 6);
    across = mathSinf(gWeatherCamera->trans.yaw) * distance;
    along = mathCosf(gWeatherCamera->trans.yaw) * distance;
    x = gWeatherCamera->trans.x + (along - across);
    y = gWeatherCamera->trans.y;
    z = gWeatherCamera->trans.z + (-along - across);
    if (gRainSound != NULL) {
        soundPointMove(gRainSound, x, y, z);
    } else {
        soundPointPlay(SOUND_RAIN, x, y, z, 1, &gRainSound);
    }
}

/* WHAT IT DOES: brings a coordinate of the sheet's texture to its new place the short way
   HOW: the texture is the same again after its period; when the way has led too far the place goes back by
        whole periods, and that tick is not blended with the one before
   WAITS: no
   entry: the place of the tick before, the new one within the period, the period (a power of 2), how much
   further the sheet's texture reaches, the serial; exit: the place, perhaps the serial */
static s32 rainPlaceNext(s32 before, s32 now, s32 period, s32 reach, u32 *serial) {
    s32 place;

    place = before + ((now - before + period / 2) & (period - 1)) - period / 2;
    if (place < -COORDINATE_ROOM || place + reach > COORDINATE_ROOM) {
        place = now;
        (*serial)++;
    }
    return place;
}

/* @implements 0x800ADCBC us rainDrawLayer
   WHAT IT DOES: moves one sheet of rain on and draws it
   HOW: slides its texture, and sideways again by the camera's yaw; a square larger than the 4:3 picture
        is turned by the camera's roll. The texture fits into the square a whole number of times, so in
        a window of another shape more of the same squares lie around it, as many as are seen
   WAITS: no
   entry: the sheet, where it was drawn last, the ticks; exit: the sheet, gWeatherDL and the others moved on */
void rainDrawLayer(RainLayer *layer, struct RainPlace *place, s32 updateRate) {
    s32 u0;
    s32 v0;
    s32 u1;
    s32 v1;
    s32 maskU;
    s32 maskV;
    s32 opacity;
    s32 number;
    s32 squares;
    s32 column;
    s32 row;
    s32 i;
    f32 cosine;
    f32 sine;
    f32 wide;
    f32 tall;
    f32 side;
    f32 reach;
    f32 x;
    f32 y;
    Texture *texture;
    Triangle *tri;
    Vertex *vertex;

    if (layer->texture != NULL) {
        texture = layer->texture;
        u1 = texture->width;
        v1 = texture->height;
        u1 <<= 5;
        v1 <<= 5;
        maskU = (u1 << 1) - 1;
        maskV = (v1 << 1) - 1;
        layer->u = (layer->speedU * updateRate + layer->u) & maskU;
        layer->v = (layer->speedV * updateRate + layer->v) & maskV;
        u1 = (layer->repeatU * u1) >> 8;
        v1 = (layer->repeatV * v1) >> 8;
        opacity = ((gRainOpacity >> 2) * gRainIntensity) >> 14;
        opacity = (layer->opacity * opacity) >> 16;
        if (opacity > 0) {
            u0 = (layer->u + ((u1 * 6 * gWeatherCamera->trans.yaw) >> 16)) & maskU;
            v0 = layer->v;
            u0 = place->u = rainPlaceNext(place->u, u0, maskU + 1, u1, &place->serial);
            v0 = place->v = rainPlaceNext(place->v, v0, maskV + 1, v1, &place->serial);
            u1 += u0;
            v1 += v0;
            tri = gWeatherTri;
            tri[0].vi.s.flags = 0x40;
            tri[0].vi.s.vi0 = 0;
            tri[0].vi.s.vi1 = 1;
            tri[0].vi.s.vi2 = 2;
            tri[0].u0 = u0;
            tri[0].v0 = v0;
            tri[0].u1 = u1;
            tri[0].v1 = v0;
            tri[0].u2 = u1;
            tri[0].v2 = v1;
            tri[1].vi.s.flags = 0x40;
            tri[1].vi.s.vi0 = 2;
            tri[1].vi.s.vi1 = 3;
            tri[1].vi.s.vi2 = 0;
            tri[1].u0 = u1;
            tri[1].v0 = v1;
            tri[1].u1 = u0;
            tri[1].v1 = v1;
            tri[1].u2 = u0;
            tri[1].v2 = v0;
            gWeatherTri += 2;
            drawColoured(&gWeatherDL, 0, (layer->r << 24) | (layer->g << 16) | (layer->b << 8) | opacity,
                          (layer->envR << 24) | (layer->envG << 16) | (layer->envB << 8));
            gSPShortDisplayList(gWeatherDL++, texture->cmd, texture->cmdCount);
            MachineView(&wide, &tall);
            sine = mathSinf(gWeatherCamera->trans.roll);
            cosine = mathCosf(gWeatherCamera->trans.roll);
            side = gRainCorners[2] - gRainCorners[0];
            /* from its middle to a corner: how far a square is seen, and the window */
            reach = side * 0.5f * sqrtf(2.0f);
            squares = ceilf((sqrtf(wide * wide * 160.0f * 160.0f + tall * tall * 120.0f * 120.0f) / side) - 0.5f);
            for (row = -squares; row <= squares; row++) {
                for (column = -squares; column <= squares; column++) {
                    x = column * side;
                    y = row * side;
                    if (fabsf(x * cosine - y * sine) > 160.0f * wide + reach
                        || fabsf(y * cosine + x * sine) > 120.0f * tall + reach) {
                        continue;
                    }
                    vertex = gWeatherVtx;
                    for (i = 0; i < 4; i++) {
                        vertex[i].x = (x + gRainCorners[i * 2]) * cosine - (y + gRainCorners[i * 2 + 1]) * sine;
                        vertex[i].y = (y + gRainCorners[i * 2 + 1]) * cosine + (x + gRainCorners[i * 2]) * sine;
                        vertex[i].z = 0;
                        vertex[i].r = 255;
                        vertex[i].g = 255;
                        vertex[i].b = 255;
                        vertex[i].a = 255;
                    }
                    number = (row + squares) * (2 * squares + 1) + column + squares;
                    gxKey(gWeatherDL++, place, place->serial, number);
                    gSPVertices(gWeatherDL++, vertex, 4);
                    gxTrianglesTurning(gWeatherDL++, tri, 2, 1);
                    gWeatherVtx += 4;
                }
            }
            gDPPipeSync(gWeatherDL++);
        }
    }
}
