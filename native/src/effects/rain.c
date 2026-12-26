/* rain.c: rain and thunder. Two sheets of texture slide over each view, turned with its camera;
 * splashes stand on the ground about each player's racer; and when it rains hard, thunder.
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
#define RAIN_SEEN 256                   /* no sheets in lighter rain */
#define SPLASH_DENSITY 0x4000           /* no splashes in thinner rain */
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

/* How hard it rains in a view */
typedef struct RainView {
    s32 intensity;              /* 0x10000 is full */
    s32 intensityStep;
    s32 intensityTarget;
    s32 opacity;
    s32 opacityStep;
    s32 opacityTarget;
    s32 timer;                  /* ticks left of the change */
    s32 splashTimer;            /* till the next splash about its player's racer */
    RainPlace places[RAIN_LAYERS];
    RainSplash *splashes;       /* RAIN_SPLASHES, seen in every view */
    u32 serials[RAIN_SPLASHES];
} RainView;

extern f32 gRainCorners[8];             /* x and y of four: a square a sheet of rain is made of */
extern RainSplash gRainSplashes[RAIN_SPLASHES]; /* the first player's; what the others' begin as */
extern RainLayer gRainLayers[RAIN_LAYERS];
extern s32 gThunderTimer;
extern s32 gLightningTimer;
extern Sprite *gRainSplashSprite;
extern SoundPoint *gRainSound;
extern Transition gLightningTransition[1];

static RainView sViews[WEATHER_VIEWS];
static RainSplash sMoreSplashes[WEATHER_VIEWS - 1][RAIN_SPLASHES];
static u32 gRainSplashSerial;           /* one more for each splash */

/* @implements 0x800AD144 us rainInit
   WHAT IT DOES: starts the rain
   HOW: sets every view's values, loads the one texture twice, once for each sheet, and the splash
   WAITS: for the pictures
   entry: the intensity and the opacity; exit: gRainOn set */
void rainInit(s32 intensity, s32 opacity) {
    s32 i;
    RainView *view;

    for (i = 0; i < WEATHER_VIEWS; i++) {
        view = &sViews[i];
        view->intensity = intensity;
        view->intensityStep = 0;
        view->intensityTarget = intensity;
        view->opacity = opacity;
        view->opacityStep = 0;
        view->opacityTarget = opacity;
        view->timer = 0;
        view->splashTimer = 0;
        view->splashes = gRainSplashes;
        if (i != 0) {
            view->splashes = sMoreSplashes[i - 1];
            memcpy(view->splashes, gRainSplashes, sizeof(gRainSplashes));
        }
    }
    gThunderTimer = 0;
    gLightningTimer = 0;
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
   WHAT IT DOES: lets a view's rain change to another strength in a given time
   HOW: turns the seconds into ticks and works out the steps; in no time at all it changes at once
   WAITS: no
   entry: the view, the intensity, the opacity, the seconds; exit: the targets, steps and timer set */
void rainChange(s32 index, s32 intensity, s32 opacity, f32 seconds) {
    RainView *view;

    view = &sViews[index];
    view->timer = seconds * 60.0;
    view->intensityTarget = intensity;
    if (view->timer <= 0) {
        view->timer = 0;
        view->intensity = intensity;
        view->opacity = opacity;
        view->opacityTarget = opacity;
        return;
    }
    view->intensityStep = (view->intensityTarget - view->intensity) / view->timer;
    view->opacityTarget = opacity;
    view->opacityStep = (view->opacityTarget - view->opacity) / view->timer;
}

/* rainViews: how many views have rain that is moved on
   Entry: nothing; exit: the players' and the camera's beside the track, or 1 */
static s32 rainViews(void) {
    return cameraGetLayout() == 0 ? 1 : WEATHER_VIEWS;
}

/* @implements 0x800AD40C us rainFog
   WHAT IT DOES: sets the fog for the rain
   HOW: the harder it rains the nearer it comes
   WAITS: no
   entry: nothing; exit: each view's fog set */
void rainFog(void) {
    s32 i;
    s32 nearest;
    s32 farthest;

    if (gRainOn) {
        for (i = 0; i < rainViews(); i++) {
            nearest = ((sViews[i].intensity * -38) >> 16) + 1018;
            farthest = ((sViews[i].intensity * -20) >> 16) + 1023;
            fogSet(i, nearest, farthest, 28, 15, 36);
        }
    }
}

/* @implements 0x800AD4AC us rainSetOpacity
   WHAT IT DOES: sets the rain's opacity (unreached)
   HOW: stores it for every view
   WAITS: no
   entry: the opacity; exit: the views' opacity set */
void rainSetOpacity(s32 opacity) {
    s32 i;

    for (i = 0; i < WEATHER_VIEWS; i++) {
        sViews[i].opacity = opacity;
    }
}

/* rainDensity: how dense a view's rain is, by its opacity and its intensity
   Entry: the view; exit: 0x10000 at most */
static s32 rainDensity(const RainView *view) {
    return ((view->opacity >> 2) * view->intensity) >> 14;
}

/* rainMove: moves on what all the views' rain has in common, and their values
   Sound and thunder go by where it rains the hardest
   Entry: the ticks; exit: the views, the splashes, the sheets' textures */
static void rainMove(s32 updateRate) {
    s32 i;
    s32 intensity;
    s32 opacity;
    RainView *view;

    intensity = 0;
    opacity = 0;
    for (i = 0; i < rainViews(); i++) {
        view = &sViews[i];
        if (view->timer > 0) {
            if (updateRate < view->timer) {
                view->timer -= updateRate;
                view->intensity += view->intensityStep * updateRate;
                view->opacity += view->opacityStep * updateRate;
            } else {
                view->timer = 0;
                view->intensity = view->intensityTarget;
                view->opacity = view->opacityTarget;
            }
        }
        intensity = MAX(intensity, view->intensity);
        opacity = MAX(opacity, view->opacity);
    }
    rainPlaySound(intensity);
    for (i = 0; i < rainViews(); i++) {
        rainSplashes(i, updateRate);
    }
    rainThunder(intensity, opacity, updateRate);
    if (intensity >= RAIN_SEEN) {
        for (i = 0; i < RAIN_LAYERS; i++) {
            rainMoveLayer(&gRainLayers[i], updateRate);
        }
    }
}

/* @implements 0x800AD4B8 us rainUpdate
   WHAT IT DOES: moves the rain on and draws it in a view
   HOW: with the tick's first view the values go nearer to their targets, then sound, splashes and
   thunder; each view draws the splashes and the two sheets
   WAITS: no
   entry: the view, the ticks; exit: gWeatherDL and the others moved on */
void rainUpdate(s32 index, s32 updateRate) {
    s32 i;
    f32 wide;
    f32 tall;
    RainView *view;

    view = &sViews[index];
    if (index == 0) {
        rainMove(updateRate);
    }
    rainDrawSplashes(index);
    if (view->intensity >= RAIN_SEEN) {
        cameraDrawFlatView(&gWeatherDL, &gWeatherMtx, &wide, &tall);
        for (i = 0; i < RAIN_LAYERS; i++) {
            rainDrawLayer(&gRainLayers[i], &view->places[i], rainDensity(view), wide, tall);
        }
        gDPSetPrimColor(gWeatherDL++, 0, 0, 255, 255, 255, 255);
        gDPSetEnvColor(gWeatherDL++, 255, 255, 255, 0);
        drawReset(&gWeatherDL);
        if (cameraGetLayout() == 0) {
            cameraDrawFullScreen(&gWeatherDL);
        } else {
            cameraDrawView(&gWeatherDL, NULL);
        }
    }
}

/* @implements 0x800AD658 us rainSplashes
   WHAT IT DOES: makes splashes on the ground about a player's racer and moves them on
   HOW: only in hard rain, one at most every second tick. A place 50 to 500 off, half a turn from the way he faces give or take an
        eighth; of the ground heights there the nearest to his own, if less than 200 from it
   WAITS: no
   entry: the player's view, the ticks; exit: its splashes moved on */
void rainSplashes(s32 player, s32 updateRate) {
    s32 density;
    s32 i;
    s32 index;
    s32 count;
    s32 angle;
    f32 below;
    f32 above;
    f32 distance;
    f32 x;
    f32 z;
    Object *racer;
    RainView *view;
    SurfaceHeight **heights;

    view = &sViews[player];
    if (gRainSplashSprite != NULL) {
        density = rainDensity(view);
        if (density > SPLASH_DENSITY) {
            racer = racerGetByPlayer(player);
            view->splashTimer -= updateRate;
            if (gTickWhole && view->splashTimer <= 0 && racer != NULL) {
                i = 0;
                index = -1;
                while (i < RAIN_SPLASHES && index < 0) {
                    if (view->splashes[i].trans.flags == 0) {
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
                            view->splashes[index].trans.x = x;
                            view->splashes[index].trans.y = heights[i]->y;
                            view->splashes[index].trans.z = z;
                            view->splashes[index].frame = 0;
                            view->splashes[index].trans.flags = 1;
                            view->serials[index] = ++gRainSplashSerial;
                            view->splashes[index].opacity = randomRange(128, (density >> 10) + 191);
                            view->splashTimer = view->splashTimer - (density >> 10) + 64;
                            if (view->splashTimer < 0) {
                                view->splashTimer = 0;
                            }
                        }
                    }
                }
            }
        }
        for (i = 0; i < RAIN_SPLASHES; i++) {
            if (view->splashes[i].trans.flags != 0) {
                view->splashes[i].frame += updateRate * 16;
                if (view->splashes[i].frame >= SPLASH_FRAMES) {
                    view->splashes[i].trans.flags = 0;
                }
            }
        }
    }
}

/* rainDrawSplashes: draws the splashes about all the players' racers in one view
   Entry: the view; exit: gWeatherDL and the others moved on */
void rainDrawSplashes(s32 index) {
    s32 i;
    s32 j;
    s32 drawn;
    s32 environmentIsSet;
    RainSplash *splash;

    if (gRainSplashSprite == NULL) {
        return;
    }
    drawn = FALSE;
    environmentIsSet = FALSE;
    for (i = 0; i < rainViews(); i++) {
        if (rainDensity(&sViews[i]) <= SPLASH_DENSITY) {
            continue;
        }
        drawn = TRUE;
        for (j = 0; j < RAIN_SPLASHES; j++) {
            splash = &sViews[i].splashes[j];
            if (splash->trans.flags != 0) {
                if (!environmentIsSet) {
                    gDPSetEnvColor(gWeatherDL++, 255, 255, 255, 0);
                    environmentIsSet = TRUE;
                }
                gDPSetPrimColor(gWeatherDL++, 0, 0, 192, 192, 255, splash->opacity);
                gxKey(gWeatherDL++, splash, sViews[i].serials[j], index);
                spriteDraw(&gWeatherDL, &gWeatherMtx, &gWeatherVtx, &splash->trans, splash->frame, gRainSplashSprite,
                           SPLASH_SPRITE_FLAGS);
            }
        }
    }
    if (drawn) {
        gDPSetPrimColor(gWeatherDL++, 0, 0, 255, 255, 255, 255);
    }
}

/* @implements 0x800ADAB8 us rainThunder
   WHAT IT DOES: plays the thunder and the lightning
   HOW: in hard rain a sound every 15 to 19 seconds, sooner the harder it rains; ten seconds or
        less after it the flash, a screen transition, if the rain is dense and none is running
   WAITS: no
   entry: how hard and how dense it rains, the ticks; exit: the two timers moved on */
void rainThunder(s32 intensity, s32 opacity, s32 updateRate) {
    if (gLightningTimer > 0) {
        gLightningTimer -= updateRate;
        if (gLightningTimer <= 0) {
            if (opacity > 0x8000) {
                if (transitionActive() == 0) {
                    transitionBegin(gLightningTransition);
                }
            }
            soundPlay(SOUND_LIGHTNING, NULL);
            gLightningTimer = 0;
        }
    } else if (intensity >= THUNDER_INTENSITY) {
        if (gThunderTimer > 0) {
            gThunderTimer -= updateRate;
        } else {
            soundPlay(SOUND_THUNDER, NULL);
            gLightningTimer = 600 - ((intensity - THUNDER_INTENSITY) >> 5);
            gThunderTimer = randomRange(900, 1140) - ((intensity - THUNDER_INTENSITY) >> 5);
        }
    }
}

/* @implements 0x800ADBC8 us rainPlaySound
   WHAT IT DOES: keeps the sound of the rain by the camera
   HOW: behind it to one side, 1152 off and nearer the harder it rains; starts it the first time
   WAITS: no
   entry: how hard it rains; exit: gRainSound set and moved */
void rainPlaySound(s32 intensity) {
    f32 x;
    f32 y;
    f32 z;
    f32 distance;
    f32 across;
    f32 along;

    distance = 1152.0f - (intensity >> 6);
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

/* rainMoveLayer: slides the texture of one sheet of rain
   Entry: the sheet, the ticks; exit: its place, within the texture's period */
void rainMoveLayer(RainLayer *layer, s32 updateRate) {
    if (layer->texture != NULL) {
        layer->u = (layer->speedU * updateRate + layer->u) & ((layer->texture->width << 6) - 1);
        layer->v = (layer->speedV * updateRate + layer->v) & ((layer->texture->height << 6) - 1);
    }
}

/* @implements 0x800ADCBC us rainDrawLayer
   WHAT IT DOES: draws one sheet of rain in a view
   HOW: its texture has been slid, and goes sideways again by the camera's yaw; a square larger than the 4:3 picture
        is turned by the camera's roll. The texture fits into the square a whole number of times, so in
        a view of another shape more of the same squares lie around it, as many as are seen
   WAITS: no
   entry: the sheet, where the view drew it last, how dense it rains, how many times 160 to each side and
   120 up and down are seen; exit: gWeatherDL and the others moved on */
void rainDrawLayer(RainLayer *layer, struct RainPlace *place, s32 density, f32 wide, f32 tall) {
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
        u1 = (layer->repeatU * u1) >> 8;
        v1 = (layer->repeatV * v1) >> 8;
        opacity = (layer->opacity * density) >> 16;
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
            sine = mathSinf(gWeatherCamera->trans.roll);
            cosine = mathCosf(gWeatherCamera->trans.roll);
            side = gRainCorners[2] - gRainCorners[0];
            /* from its middle to a corner: how far a square is seen, and the view */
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
