/* weather.h: snow, rain and the lens flare (src/effects). */
#ifndef WEATHER_H
#define WEATHER_H

#include "objectparts.h"

/* each view has a weather of its own: a player who drives through a zone changes his alone */
#define WEATHER_VIEWS 4                 /* with three players the last is the camera beside the track */

/* where the weather is drawn to, kept by weatherUpdate for the functions it calls */
extern Gfx *gWeatherDL;                 /* 0x80127C0C */
extern Mtx *gWeatherMtx;
extern Vertex *gWeatherVtx;
extern Triangle *gWeatherTri;
extern Camera *gWeatherCamera;
extern MtxF *gWeatherView;
extern const s32 *gWeatherAssets;       /* texture and sprite numbers, then -1: the pack's PACK_WEATHER 0 */
extern s32 gRainOn;                     /* 0x800E2C5C */

/* src/effects/weather.c */

/* src/effects/lensflare.c */

/* src/effects/rain.c */

#endif
