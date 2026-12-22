/* flarerain.c: the lens flare, the rain and the thunder: one file, as their variables lie one behind the other.
 * The flare is pictures along a line through the screen's middle when the camera looks toward the light. A level
 * places one object for it, and others that hide it near them. Rain is two sheets of texture that slide over the
 * whole screen, turned with the camera; splashes stand on the ground about the first racer; and when it rains
 * hard, thunder.
 */
#include "weather.h"
#include "testprint.h"

#define MAX_BLOCKERS 16
#define FLARE_SPRITE_FLAGS 0x104
#define FLARE_DISTANCE 256.0f
#define COMBINE_PRIMITIVE_0 0xFFFFFF    /* the colour is the primitive's */
#define COMBINE_PRIMITIVE_1 0xFFFDF6FB

/* A picture of the flare: 16 bytes; a list ends with model 0 */
typedef struct {
    s32 model;                  /* 0x00  which of the object's models */
    u8 r, g, b, a;              /* 0x04 */
    f32 scale;                  /* 0x08 */
    f32 distance;               /* 0x0C  along the line */
} FlarePicture;

typedef struct {
    ObjectEntry common;         /* 0x00 */
    s16 pitch;                  /* 0x08 */
    s16 yaw;                    /* 0x0A */
    u8 nearSet;                 /* 0x0C  1 to 3, else none */
    u8 farSet;                  /* 0x0D */
    u8 middle;                  /* 0x0E */
    u8 fla_F;                   /* 0x0F */
    u8 r, g, b, a;              /* 0x10  what the whole screen is lit with */
} FlareEntry;

typedef struct {
    ObjectEntry common;         /* 0x00 */
    s16 radius;                 /* 0x08 */
} FlareBlockerEntry;

extern Gfx gFlareSetupDL[];
extern FlarePicture gFlareCore[];
extern FlarePicture gFlareSetA[];
extern FlarePicture gFlareSetB[];
extern FlarePicture gFlareSetC[];
Object *gFlareObject = NULL;
s32 gFlareHidden = TRUE;
s32 gFlareBlockerCount = 0;
extern FlarePicture *gFlareNear;
extern FlarePicture *gFlareFar;
extern FlarePicture *gFlareMiddle;
extern Vec3f gFlareDirection;
extern Object *gFlareBlockers[MAX_BLOCKERS];

s32 cameraGetLayout(void);
MtxF *cameraGetMatrix(void);
void mtxRotateVec(MtxF mtx, Vec3f *in, Vec3f *out);
void vecRotateForward(Vec3s *angle, Vec3f *point);
void cameraDrawView(Gfx **dList, Mtx **mtx);
void matrixDrawWorld(Gfx **dList, Mtx **mtx);
s32 videoGetSize(void);
void drawReset(Gfx **dList);
f32 sqrtf(f32 x);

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

f32 gRainCorners[8] = { -200.0f, 200.0f, 200.0f, 200.0f, 200.0f, -200.0f, -200.0f, -200.0f };     /* x and y of four */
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
extern s32 gRainUnread;                  /* only cleared */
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
void cameraDrawFlat(Gfx **dList, Mtx **mtx);
void cameraDrawFullScreen(Gfx **dList);
void spriteDraw(Gfx **dList, Mtx **mtx, Vertex **vtx, void *place, void *sprite, s32 flags);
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

/* @implements 0x800AC850 us flareHide
   WHAT IT DOES: hides the lens flare (unreached)
   HOW: sets the flag
   WAITS: no
   entry: nothing; exit: gFlareHidden set */
void flareHide(void) {
    gFlareHidden = TRUE;
}

/* @implements 0x800AC860 us flareShow
   WHAT IT DOES: shows the lens flare again, when there is one (unreached)
   HOW: clears the flag
   WAITS: no
   entry: nothing; exit: gFlareHidden cleared */
void flareShow(void) {
    if (gFlareObject != NULL) {
        gFlareHidden = FALSE;
    }
}

/* @implements 0x800AC880 us flareRemove
   WHAT IT DOES: takes the lens flare away when its object goes
   HOW: only if it is that object's
   WAITS: no
   entry: the object; exit: no flare */
void flareRemove(Object *obj) {
    if (obj == gFlareObject) {
        gFlareObject = NULL;
        gFlareHidden = TRUE;
    }
}

/* @implements 0x800AC8A8 us flareSet
   WHAT IT DOES: makes an object the source of the lens flare
   HOW: its entry chooses the lists of pictures and gives the angle the light comes from
   WAITS: no
   entry: the object; exit: the lists and the direction set */
void flareSet(Object *obj) {
    FlareEntry *entry;
    Vec3s angle;

    gFlareObject = obj;
    gFlareHidden = FALSE;
    entry = (FlareEntry *) gFlareObject->entry;
    switch (entry->nearSet) {
    default:
        gFlareNear = NULL;
        break;
    case 1:
        gFlareNear = gFlareSetA;
        break;
    case 2:
        gFlareNear = gFlareSetB;
        break;
    case 3:
        gFlareNear = gFlareSetC;
        break;
    }
    switch (entry->farSet) {
    default:
        gFlareFar = NULL;
        break;
    case 1:
        gFlareFar = gFlareSetA;
        break;
    case 2:
        gFlareFar = gFlareSetB;
        break;
    case 3:
        gFlareFar = gFlareSetC;
        break;
    }
    if (entry->middle == 1) {
        gFlareMiddle = gFlareCore;
    } else {
        gFlareMiddle = NULL;
    }
    angle.x = entry->yaw;
    angle.y = entry->pitch;
    angle.z = 0;
    gFlareDirection.x = 0.0f;
    gFlareDirection.y = 0.0f;
    gFlareDirection.z = -1.0f;
    vecRotateForward(&angle, &gFlareDirection);
    gFlareDirection.x = -gFlareDirection.x;
    gFlareDirection.y = -gFlareDirection.y;
    gFlareDirection.z = -gFlareDirection.z;
}

/* @implements 0x800ACA20 us flareDraw
   WHAT IT DOES: draws the lens flare and lights the whole screen with its colour
   HOW: by how straight the camera looks at the light. The pictures lie along two lines from the
        light: the light's direction mirrored in the camera's, then that mirrored back
   WAITS: no
   entry: the lists to draw to, the camera; exit: the lists moved on */
void flareDraw(Gfx **dList, Mtx **mtx, Vertex **vtx, Camera *camera) {
    Gfx *gfx;
    s32 i;
    FlarePicture *picture;
    Vec3f line;
    f32 light[3];
    f32 facing;
    f32 facing2;
    f32 facing4;
    SpritePlace place;
    f32 along;
    s32 height;
    FlareEntry *entry;
    s32 width;

    if (gFlareObject != NULL && gFlareHidden == FALSE && cameraGetLayout() == 0) {
        entry = (FlareEntry *) gFlareObject->entry;
        line.x = 0.0f;
        line.y = 0.0f;
        line.z = -1.0f;
        mtxRotateVec(*cameraGetMatrix(), &line, &line);
        facing = line.z * gFlareDirection.z + (gFlareDirection.x * line.x + gFlareDirection.y * line.y);
        if (facing > 0.0f) {
            cameraDrawView(dList, mtx);
            matrixDrawWorld(dList, mtx);
            light[0] = gFlareDirection.x * FLARE_DISTANCE + camera->trans.x;
            light[1] = gFlareDirection.y * FLARE_DISTANCE + camera->trans.y;
            light[2] = gFlareDirection.z * FLARE_DISTANCE + camera->trans.z;
            facing2 = facing * facing;
            facing4 = facing2 * facing2;
            along = 2 * facing;
            line.x = along * line.x - gFlareDirection.x;
            line.y = along * line.y - gFlareDirection.y;
            line.z = along * line.z - gFlareDirection.z;
            place.trans.yaw = 0;
            place.trans.pitch = 0;
            place.trans.roll = 0;
            for (i = 0; i < 3; i++) {
                if (i == 0) {
                    picture = gFlareMiddle;
                } else if (i == 1) {
                    picture = gFlareNear;
                } else {
                    picture = gFlareFar;
                }
                if (picture != NULL) {
                    while (picture->model > 0) {
                        place.trans.x = light[0];
                        place.trans.y = light[1];
                        place.trans.z = light[2];
                        if (i != 0) {
                            place.trans.x += picture->distance * line.x;
                            place.trans.y += picture->distance * line.y;
                            place.trans.z += picture->distance * line.z;
                        }
                        place.trans.scale = picture->scale * facing2;
                        gDPSetPrimColor((*dList)++, 0, 0, picture->r, picture->g, picture->b, (s32) (picture->a * facing4));
                        spriteDraw(dList, mtx, vtx, &place, gFlareObject->models[picture->model], FLARE_SPRITE_FLAGS);
                        picture++;
                    }
                }
                if (i == 1) {
                    along = 2 * (gFlareDirection.z * line.z + (line.x * gFlareDirection.x + line.y * gFlareDirection.y));
                    line.x = along * gFlareDirection.x - line.x;
                    line.y = along * gFlareDirection.y - line.y;
                    line.z = along * gFlareDirection.z - line.z;
                }
            }
            width = videoGetSize();
            height = (width >> 16) & 0xFFFF;
            width &= 0xFFFF;
            gfx = *dList;
            gSPDisplayList(gfx++, gFlareSetupDL);
            gDPSetPrimColor(gfx++, 0, 0, entry->r, entry->g, entry->b, (s32) (entry->a * facing4));
            gDPSetCombine(gfx++, COMBINE_PRIMITIVE_0, COMBINE_PRIMITIVE_1);
            gDPFillRectangle(gfx++, 0, 0, width, height);
            gDPPipeSync(gfx++);
            *dList = gfx;
            drawReset(dList);
        }
    }
}

/* @implements 0x800ACF60 us flareAddBlocker
   WHAT IT DOES: notes an object that hides the flare from a camera near it
   HOW: at the end of the list, up to 16
   WAITS: no
   entry: the object; exit: it is in gFlareBlockers */
void flareAddBlocker(Object *obj) {
    if (gFlareBlockerCount < MAX_BLOCKERS) {
        gFlareBlockers[gFlareBlockerCount] = obj;
        gFlareBlockerCount++;
    } else {
        testPrint("\nMaximum limit of %d lens flare switches, per level, has been exceeded.", MAX_BLOCKERS);
    }
}

/* @implements 0x800ACF98 us flareRemoveBlocker
   WHAT IT DOES: takes an object out of that list
   HOW: finds it and moves the later ones down
   WAITS: no
   entry: the object; exit: it is not in gFlareBlockers */
void flareRemoveBlocker(Object *obj) {
    s32 i;
    s32 found;

    found = FALSE;
    i = 0;
    while (i < gFlareBlockerCount && !found) {
        if (obj == gFlareBlockers[i]) {
            found = TRUE;
        }
        i++;
    }
    if (found) {
        gFlareBlockerCount--;
        for (i--; i < gFlareBlockerCount; i++) {
            gFlareBlockers[i] = gFlareBlockers[i + 1];
        }
    }
}

/* @implements 0x800AD030 us flareCheckBlockers
   WHAT IT DOES: hides the flare while the camera is near one of the objects that hide it
   HOW: compares the distance to each with the radius in its entry
   WAITS: no
   entry: the camera; exit: gFlareHidden */
void flareCheckBlockers(Camera *camera) {
    s32 i;
    f32 x;
    f32 y;
    f32 z;
    FlareBlockerEntry *entry;
    Object *obj;

    gFlareHidden = FALSE;
    if (gFlareBlockerCount > 0 && gFlareObject != NULL) {
        for (i = 0; i < gFlareBlockerCount; i++) {
            obj = gFlareBlockers[i];
            entry = (FlareBlockerEntry *) obj->entry;
            x = camera->trans.x - obj->trans.x;
            y = camera->trans.y - obj->trans.y;
            z = camera->trans.z - obj->trans.z;
            if (sqrtf(x * x + y * y + z * z) < entry->radius) {
                gFlareHidden = TRUE;
            }
        }
    }
}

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
        gRainUnread = 0;
    }
    if (gRainLayers[1].texture != NULL) {
        textureFree(gRainLayers[1].texture);
        gRainUnread = 0;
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

/* @implements 0x800AD658 us rainSplashes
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

/* @implements 0x800ADCBC us rainDrawLayer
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
    s32 i;
    Texture *texture;
    s32 unused[2];
    Gfx *gfx;
    Triangle *tri;

    if (layer->texture != NULL) {
        texture = layer->texture;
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
            for (i = 0; i < 4; i++) {
                gRainVertices[gRainVertex + i].x = gRainCorners[i * 2] * cosine - gRainCorners[i * 2 + 1] * sine;
                gRainVertices[gRainVertex + i].y = gRainCorners[i * 2 + 1] * cosine + gRainCorners[i * 2] * sine;
            }
            gfx = gWeatherDL;
            tri = gWeatherTri;
            tri[0].vi.word = 0x40000102;
            tri[0].u0 = u0;
            tri[0].v0 = v0;
            tri[0].u1 = u1;
            tri[0].v1 = v0;
            tri[0].u2 = u1;
            tri[0].v2 = v1;
            tri[1].vi.word = 0x40020300;
            tri[1].u0 = u1;
            tri[1].v0 = v1;
            tri[1].u1 = u0;
            tri[1].v1 = v1;
            tri[1].u2 = u0;
            tri[1].v2 = v0;
            tri += 2;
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
