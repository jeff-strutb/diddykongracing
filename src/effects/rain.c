/* rain.c: rain and thunder. Two sheets of texture slide over the whole screen, turned with the
 * camera; splashes stand on the ground about the first racer; and when it rains hard, thunder.
 */
#include "weather.h"

#define RAIN_LAYERS 2
#define RAIN_SPLASHES 8
#define RAIN_VERTICES 16
#define SPLASH_FRAMES 256
#define SPLASH_SPRITE_FLAGS 0x10E
#define SOUND_LIGHTNING 39
#define SOUND_RAIN 574
#define SOUND_THUNDER 575
#define THUNDER_INTENSITY 48000         /* no thunder in lighter rain */

/* A sheet of rain: 24 bytes */
typedef struct {
    s16 u, v;                   /* 0x00  where its texture is now */
    s16 repeatU, repeatV;       /* 0x04  8.8 fixed */
    s16 speedU, speedV;         /* 0x08  a tick */
    Texture *texture;           /* 0x0C */
    u8 r, g, b;                 /* 0x10 */
    u8 envR, envG, envB;        /* 0x13 */
    u8 opacity;                 /* 0x16 */
    u8 pad;
} RainLayer;

typedef struct {
    Transform trans;            /* 0x00  flags: 1 while it is seen */
    s16 frame;                  /* 0x18  8.8 fixed */
    s16 opacity;                /* 0x1A */
} RainSplash;

extern f32 gRainCorners[4][2];
extern Vertex gRainVertices[RAIN_VERTICES];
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
extern s32 D_800E2C88;                  /* only cleared */
extern Sprite *gRainSplashSprite;
extern s32 gRainVertex;
extern void *gRainSound;
extern u8 gLightningTransition[];
extern s32 osTvType;                  /* the console's television: 0 is PAL */

Texture *textureLoad(s32 id);
void textureFree(Texture *texture);
Sprite *spriteLoad(s32 id, s32 flags);
void spriteFree(Sprite *sprite);
void soundPointStop(void *sound);
void soundPointMove(void *sound, f32 x, f32 y, f32 z);
void soundPointPlay(u16 soundId, f32 x, f32 y, f32 z, u8 flags, void **sound);
void soundPlay(u16 soundId, void **sound);
void fogSet(s32 view, s16 nearest, s16 farthest, u8 r, u8 g, u8 b);
s32 cameraGetLayout(void);
void cameraDrawFlat(Gfx **dList, Mtx **mtx);
void cameraDrawFullScreen(Gfx **dList);
void spriteDraw(Gfx **dList, Mtx **mtx, Vertex **vtx, void *place, void *sprite, s32 flags);
void drawReset(Gfx **dList);
void drawColoured(Gfx **dList, s32 mode, u32 primitive, u32 environment);
Object *racerGetByPlayer(s32 player);
s32 randomRange(s32 low, s32 high);
f32 mathSinf(s16 angle);           /* sine */
f32 mathCosf(s16 angle);           /* cosine */
s32 blockAt(f32 x, f32 y, f32 z);
s32 surfaceHeightsAt(s32 cell, f32 x, f32 z, SurfaceHeight ***heights);
s32 transitionActive(void);
s32 transitionBegin(void *transition);
s32 ticksForTv(s32 ticks);

void rainDrawLayer(RainLayer *layer, s32 updateRate);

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
    gRainVertex = 0;
    gRainLayers[0].texture = textureLoad(gWeatherAssets[1]);
    gRainLayers[1].texture = textureLoad(gWeatherAssets[1]);
    gRainSplashSprite = spriteLoad(gWeatherAssets[3], 0);
    gRainOn = TRUE;
}

/* @implements 0x800AD220 us rainFree
   WHAT IT DOES: ends the rain
   HOW: frees the pictures and the sound; it clears another word in place of the two textures
   WAITS: no
   entry: nothing; exit: gRainOn cleared */
void rainFree(void) {
    if (gRainLayers[0].texture != NULL) {
        textureFree(gRainLayers[0].texture);
        D_800E2C88 = 0;
    }
    if (gRainLayers[1].texture != NULL) {
        textureFree(gRainLayers[1].texture);
        D_800E2C88 = 0;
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
   HOW: turns the seconds into ticks, 50 or 60 by the television, and works out the steps
   WAITS: no
   entry: the intensity, the opacity, the seconds; exit: the targets, steps and timer set */
void rainChange(s32 intensity, s32 opacity, f32 seconds) {
    if (osTvType == 0) {
        gRainTimer = seconds * 50.0;
    } else {
        gRainTimer = seconds * 60.0;
    }
    gRainIntensityTarget = intensity;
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
                rainDrawLayer(&gRainLayers[i], updateRate);
            }
            gDPSetPrimColor(gWeatherDL++, 0, 0, 255, 255, 255, 255);
            gDPSetEnvColor(gWeatherDL++, 255, 255, 255, 0);
            drawReset(&gWeatherDL);
            cameraDrawFullScreen(&gWeatherDL);
        }
    }
}

/* @draft 0x800AD658 us rainSplashes
   WHAT IT DOES: makes splashes on the ground about the first racer and draws them
   HOW: only in hard rain. A place 50 to 500 off, half a turn from the way he faces give or take an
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
            if (gRainSplashTimer <= 0 && racer != NULL) {
                for (i = 0, index = -1; i < RAIN_SPLASHES && index < 0; i++) {
                    if (gRainSplashes[i].trans.flags == 0) {
                        index = i;
                    }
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
                                i--;
                                if (above < 0.0f) {
                                    above = -above;
                                }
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
                    spriteDraw(&gWeatherDL, &gWeatherMtx, &gWeatherVtx, &gRainSplashes[i], gRainSplashSprite, SPLASH_SPRITE_FLAGS);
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

/* @draft 0x800ADCBC us rainDrawLayer
   WHAT IT DOES: moves one sheet of rain on and draws it
   HOW: slides its texture, and sideways again by the camera's yaw; a square larger than the screen
        is turned by the camera's roll. Four of the sixteen vertices are used in turn
   WAITS: no
   entry: the sheet, the ticks; exit: the sheet, gWeatherDL and gWeatherTri moved on */
void rainDrawLayer(RainLayer *layer, s32 updateRate) {
    s32 u0;
    s32 v0;
    s32 u1;
    s32 v1;
    s32 maskU;
    s32 maskV;
    s32 opacity;
    f32 cosine;
    f32 sine;
    f32 x0;
    f32 y0;
    f32 x1;
    f32 y1;
    Gfx *gfx;
    Triangle *tri;
    f32 x2;
    f32 y2;
    f32 x3;
    f32 y3;
    Texture *texture;
    Vertex *vertex;

    texture = layer->texture;
    if (texture != NULL) {
        u1 = texture->width;
        v1 = texture->height;
        u1 <<= 5;
        v1 <<= 5;
        maskU = (u1 << 1) - 1;
        maskV = (v1 << 1) - 1;
        layer->u = (ticksForTv(layer->speedU * updateRate) + layer->u) & maskU;
        layer->v = (ticksForTv(layer->speedV * updateRate) + layer->v) & maskV;
        u1 = (layer->repeatU * u1) >> 8;
        v1 = (layer->repeatV * v1) >> 8;
        opacity = ((gRainOpacity >> 2) * gRainIntensity) >> 14;
        opacity = (layer->opacity * opacity) >> 16;
        if (opacity > 0) {
            u0 = (layer->u + ((u1 * 6 * gWeatherCamera->trans.yaw) >> 16)) & maskU;
            v0 = layer->v;
            u1 += u0;
            v1 += v0;
            sine = mathSinf(gWeatherCamera->trans.roll);
            cosine = mathCosf(gWeatherCamera->trans.roll);
            x0 = gRainCorners[0][0];
            y0 = gRainCorners[0][1];
            x1 = gRainCorners[1][0];
            y1 = gRainCorners[1][1];
            x2 = gRainCorners[2][0];
            y2 = gRainCorners[2][1];
            x3 = gRainCorners[3][0];
            y3 = gRainCorners[3][1];
            vertex = &gRainVertices[gRainVertex];
            vertex[0].x = x0 * cosine - y0 * sine;
            vertex[0].y = x0 * sine + y0 * cosine;
            vertex[1].x = x1 * cosine - y1 * sine;
            vertex[1].y = x1 * sine + y1 * cosine;
            vertex[2].x = x2 * cosine - y2 * sine;
            vertex[2].y = x2 * sine + y2 * cosine;
            vertex[3].x = x3 * cosine - y3 * sine;
            vertex[3].y = x3 * sine + y3 * cosine;
            gfx = gWeatherDL;
            tri = gWeatherTri;
            tri->vi.word = 0x40000102;
            tri->u0 = u0;
            tri->v0 = v0;
            tri->u1 = u1;
            tri->v1 = v0;
            tri->u2 = u1;
            tri->v2 = v1;
            tri++;
            tri->vi.word = 0x40020300;
            tri->u0 = u1;
            tri->v0 = v1;
            tri->u1 = u0;
            tri->v1 = v1;
            tri->u2 = u0;
            tri->v2 = v0;
            tri++;
            drawColoured(&gfx, 0, (layer->r << 24) | (layer->g << 16) | (layer->b << 8) | opacity,
                          (layer->envR << 24) | (layer->envG << 16) | (layer->envB << 8));
            gSPShortDisplayList(gfx++, OS_K0_TO_PHYSICAL(texture->cmd), texture->cmdCount);
            gSPVertices(gfx++, OS_K0_TO_PHYSICAL(&gRainVertices[gRainVertex]), 4);
            gSPTriangles(gfx++, OS_K0_TO_PHYSICAL(gWeatherTri), 2, 1);
            gDPPipeSync(gfx++);
            gRainVertex = (gRainVertex + 4) & 0xF;
            gWeatherDL = gfx;
            gWeatherTri = tri;
        }
    }
}
