/* weather.h: snow, rain and the lens flare (src/effects). */
#ifndef WEATHER_H
#define WEATHER_H

#include "objectparts.h"

/* where the weather is drawn to, kept by weatherUpdate for the functions it calls */
extern Gfx *gWeatherDL;                 /* 0x80127C0C */
extern Mtx *gWeatherMtx;
extern Vertex *gWeatherVtx;
extern Triangle *gWeatherTri;
extern Camera *gWeatherCamera;
extern MtxF *gWeatherView;
extern s32 *gWeatherAssets;             /* 0x800E291C  texture and sprite numbers */
extern s32 gRainOn;                     /* 0x800E2C5C */

/* src/effects/weather.c */
void weatherInit(void);
void weatherSetDepth(s16 a, s16 b);
void weatherFree(void);
void weatherStart(s32 kind, s32 count, s32 velX, s32 velY, s32 velZ, s32 intensity, s32 opacity);
void snowMakeSway(void);
void weatherChange(s32 velX, s32 velY, s32 velZ, s32 intensity, s32 opacity, s32 time);
void weatherUpdate(Gfx **dList, Mtx **mtx, Vertex **vtx, Triangle **tri, s32 updateRate);
void snowMove(s32 updateRate);
void snowBuildVertices(void);
void snowDraw(void);

/* src/effects/flarerain.c: the lens flare */
void flareHide(void);
void flareShow(void);
void flareRemove(Object *obj);
void flareSet(Object *obj);
void flareDraw(Gfx **dList, Mtx **mtx, Vertex **vtx, Camera *camera);
void flareAddBlocker(Object *obj);
void flareRemoveBlocker(Object *obj);
void flareCheckBlockers(Camera *camera);

/* src/effects/flarerain.c: the rain */
void rainInit(s32 intensity, s32 opacity);
void rainFree(void);
void rainChange(s32 intensity, s32 opacity, f32 seconds);
void rainFog(void);
void rainSetOpacity(s32 opacity);
void rainUpdate(s32 updateRate);
void rainSplashes(s32 updateRate);
void rainThunder(s32 updateRate);
void rainPlaySound(s32 updateRate);

#endif
