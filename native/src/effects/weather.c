/* weather.c: what falls from the sky. Snow is flakes in a box that repeats about the camera, each
 * swaying on its own; rain (rain.c) is sheets of texture across the screen. The rest of the game
 * sees only the functions named weather.
 */
#include "weather.h"
#include "files.h"
#include "tick.h"

#define COLOUR_WEATHER 0xFFAA55FF       /* who asked for the memory */
#define WEATHER_KINDS 2
#define WEATHER_SNOW 0
#define WEATHER_RAIN 1
#define FLAKE_VERTICES 4
#define FLAKE_TRIANGLES 2
#define FIXED (1.0f / 65536.0f)
#define FINEST 16                       /* steps to a unit of a flake's place in the view */
#define VERTEX_ROOM 32000.0f            /* what a vertex' 16 bits hold, with some to spare */

/* How far a flake moves in a frame of the console at each step of its sway: 16.16 fixed */
typedef struct SnowSway {
    s32 x, y, z;
} SnowSway;

/* A flake */
typedef struct SnowFlake {
    s32 x, y, z;                /* 16.16 fixed, inside the box */
    s32 aroundX, aroundY, aroundZ; /* how often it has left the box on one side to come in on the other */
    u8 phase;                   /* its step in the sway */
} SnowFlake;

/* A flake that is seen, in one of the boxes about the camera */
typedef struct SnowSeen {
    const SnowFlake *flake;
    u32 serial;                 /* which box, counted from the world's middle and from where the flake began: */
    u32 part;                   /* the same as long as it is the same flake falling */
} SnowSeen;

/* A kind of weather, a record of the cartridge */
typedef struct WeatherKind {
    SnowSway *sway;             /* 0x00  not used in the table */
    s32 swayCount;              /* 0x04 */
    s32 type;                   /* 0x08 */
    s32 startX, startY, startZ; /* 0x0C  the box's near corner from the camera */
    s32 maskX, maskY, maskZ;    /* 0x18  the box's size less 1 */
    s16 halfWidth, halfHeight;  /* 0x24  of a flake */
    s16 width, height;          /* 0x28 */
} WeatherKind;

typedef struct WeatherValue {
    s32 now, step, target;
} WeatherValue;

typedef struct Weather {
    WeatherValue intensity;     /* 0x10000 is full */
    WeatherValue velX;
    WeatherValue velY;
    WeatherValue velZ;
    WeatherValue opacity;
    s32 timer;                  /* ticks left of the change */
} Weather;

typedef struct WeatherDepth {
    s16 nearest;
    s16 farthest;
    s32 limit;                  /* drawn to here, by the opacity */
} WeatherDepth;

/* What one view has of the snow. The list is read at the tick's end, so its vertices are its own too */
typedef struct SnowView {
    SnowFlake *flakes;          /* gSnowCount, for all views in one piece of memory */
    Vertex *vertices;           /* four for each flake that is seen */
    SnowSeen *seen;
    s32 seenCount;
    s32 seenRoom;
} SnowView;

extern WeatherKind gWeatherKinds[WEATHER_KINDS];
extern SnowFlake *gSnowFlakes;          /* the first view's, then the other ones' */
extern Object *gFlareObject;
extern s32 gFlareHidden;
extern s32 gFlareBlockerCount;
extern s32 gSnowCount;
extern s32 gSnowActive;
extern Weather gWeather[WEATHER_VIEWS];
extern WeatherDepth gWeatherDepth;

static const WeatherKind *sSnow;        /* the kind that falls */
static SnowSway *sSway;                 /* sSnow->swayCount steps */
static Texture *sFlakeTexture;
static Triangle sFlakeTriangles[FLAKE_TRIANGLES];
static SnowView sViews[WEATHER_VIEWS];

/* weatherInit: sets the weather and the lens flare to nothing and finds the list of pictures
   Entry: nothing; exit: the state cleared, gWeatherAssets set */
void weatherInit(void) {
    gSnowFlakes = NULL;
    gSnowCount = 0;
    gWeatherDepth.nearest = -1;
    gWeatherDepth.farthest = -512;
    gFlareObject = NULL;
    gFlareHidden = TRUE;
    gFlareBlockerCount = 0;
    gWeatherAssets = packFile(PACK_WEATHER, 0);
}

/* weatherSetDepth: sets the depths between which flakes are drawn
   The two old values, not the two new ones, decide which argument goes where
   Entry: two depths; exit: gWeatherDepth set */
void weatherSetDepth(s16 a, s16 b) {
    if (gWeatherDepth.farthest < gWeatherDepth.nearest) {
        gWeatherDepth.nearest = a;
        gWeatherDepth.farthest = b;
    } else {
        gWeatherDepth.nearest = b;
        gWeatherDepth.farthest = a;
    }
}

/* weatherView: whose weather belongs to the view that is being drawn
   Entry: nothing; exit: its number; with one view 0, whoever's it is */
s32 weatherView(void) {
    return cameraGetLayout() == 0 ? 0 : cameraGetActive();
}

/* seenFree: frees the room for the flakes that are seen
   Entry: nothing; exit: the pointers cleared */
static void seenFree(void) {
    s32 i;

    for (i = 0; i < WEATHER_VIEWS; i++) {
        if (sViews[i].vertices != NULL) {
            memFree(sViews[i].vertices);
            sViews[i].vertices = NULL;
        }
        if (sViews[i].seen != NULL) {
            memFree(sViews[i].seen);
            sViews[i].seen = NULL;
        }
        sViews[i].seenRoom = 0;
        sViews[i].seenCount = 0;
    }
}

/* weatherFree: frees all the weather has allocated and forgets the lens flare
   Entry: nothing; exit: the pointers cleared */
void weatherFree(void) {
    seenFree();
    if (gSnowFlakes != NULL) {
        memFree(gSnowFlakes);
        gSnowFlakes = NULL;
    }
    gSnowCount = 0;
    if (sSway != NULL) {
        memFree(sSway);
        sSway = NULL;
    }
    if (sFlakeTexture != NULL) {
        textureFree(sFlakeTexture);
        sFlakeTexture = NULL;
    }
    gFlareBlockerCount = 0;
    gFlareObject = NULL;
    gFlareHidden = TRUE;
    if (gRainOn) {
        rainFree();
    }
}

/* snowMakeSway: makes the table of the flakes' sway
   A full turn cut into sSnow->swayCount steps, wide in x and narrow in z, falling evenly
   Entry: sSnow; exit: sSway */
static void snowMakeSway(void) {
    s32 i;
    s32 step;
    s16 angle;

    sSway = memAllocOutside(sSnow->swayCount * sizeof(SnowSway), COLOUR_WEATHER);
    step = 0x10000 / sSnow->swayCount;
    for (i = 0; i < sSnow->swayCount; i++) {
        angle = i * step;
        sSway[i].x = mathCos(angle) << 3;
        sSway[i].y = -0x40000;
        sSway[i].z = mathSin(angle) << 1;
    }
}

/* flakeTriangle: one of the two triangles all flakes are drawn with
   Entry: the triangle, its corners, of which 0 to 3 go round the flake from its upper left, the
   texture's far edges; exit: the triangle */
static void flakeTriangle(Triangle *triangle, s32 a, s32 b, s32 c, s16 maxU, s16 maxV) {
    triangle->vi.s.flags = 0;
    triangle->vi.s.vi0 = a;
    triangle->vi.s.vi1 = b;
    triangle->vi.s.vi2 = c;
    triangle->u0 = a == 1 || a == 2 ? maxU : 0;
    triangle->v0 = a >= 2 ? maxV : 0;
    triangle->u1 = b == 1 || b == 2 ? maxU : 0;
    triangle->v1 = b >= 2 ? maxV : 0;
    triangle->u2 = c == 1 || c == 2 ? maxU : 0;
    triangle->v2 = c >= 2 ? maxV : 0;
}

/* valueSet: sets a value that does not change for now
   Entry: the value, the number; exit: the value */
static void valueSet(WeatherValue *value, s32 now) {
    value->now = now;
    value->step = 0;
    value->target = now;
}

/* weatherStart: starts a level's weather
   Rain goes to rainInit; for snow it allocates the flakes and gives each a random place and step,
   the same in every view
   Entry: the kind, how many flakes, the wind, the intensity and opacity; exit: the weather runs */
void weatherStart(s32 kind, s32 count, s32 velX, s32 velY, s32 velZ, s32 intensity, s32 opacity) {
    s32 i;
    s32 j;
    s16 maxU;
    s16 maxV;
    Weather *weather;

    weatherFree();
    for (i = 0; i < WEATHER_VIEWS; i++) {
        weather = &gWeather[i];
        valueSet(&weather->velX, velX);
        valueSet(&weather->velY, velY);
        valueSet(&weather->velZ, velZ);
        valueSet(&weather->intensity, intensity);
        valueSet(&weather->opacity, opacity);
        weather->timer = 0;
    }
    if (kind >= WEATHER_KINDS) {
        kind = WEATHER_KINDS - 1;
    }
    if (gWeatherKinds[kind].type == WEATHER_RAIN) {
        rainInit(intensity + 1, opacity + 1);
        return;
    }
    sSnow = &gWeatherKinds[kind];
    snowMakeSway();
    sFlakeTexture = textureLoad(gWeatherAssets[0]);
    gSnowCount = count;
    gSnowFlakes = memAllocOutside(WEATHER_VIEWS * count * sizeof(SnowFlake), COLOUR_WEATHER);
    for (i = 0; i < gSnowCount; i++) {
        gSnowFlakes[i].x = randomRange(0, sSnow->maskX);
        gSnowFlakes[i].y = randomRange(0, sSnow->maskY);
        gSnowFlakes[i].z = randomRange(0, sSnow->maskZ);
        for (j = 0; j < 3; j++) {
            randomRange(0, 32);         /* three numbers nothing uses; what is random after them hangs on them */
        }
        gSnowFlakes[i].phase = randomRange(0, sSnow->swayCount - 1);
    }
    for (i = 0; i < WEATHER_VIEWS; i++) {
        sViews[i].flakes = gSnowFlakes + i * gSnowCount;
        if (i != 0) {
            memcpy(sViews[i].flakes, gSnowFlakes, gSnowCount * sizeof(SnowFlake));
        }
    }
    if (sFlakeTexture != NULL) {
        maxU = (sFlakeTexture->width << 5) - 1;
        maxV = (sFlakeTexture->height << 5) - 1;
        flakeTriangle(&sFlakeTriangles[0], 3, 1, 0, maxU, maxV);
        flakeTriangle(&sFlakeTriangles[1], 3, 2, 1, maxU, maxV);
    }
}

/* weatherChange: lets a view's weather change to other values in a given time
   Works out each value's step for a tick; the rain takes only the last two
   Entry: the view, the wind, the intensity and opacity, the ticks; exit: the steps, targets and timer set */
void weatherChange(s32 view, s32 velX, s32 velY, s32 velZ, s32 intensity, s32 opacity, s32 time) {
    Weather *weather;

    weather = &gWeather[view];
    if (time > 0) {
        if (velX != weather->velX.target || velY != weather->velY.target || velZ != weather->velZ.target ||
            intensity != weather->intensity.now || opacity != weather->opacity.now) {
            weather->velX.target = velX;
            weather->velX.step = (velX - weather->velX.now) / time;
            weather->velY.target = velY;
            weather->velY.step = (velY - weather->velY.now) / time;
            weather->velZ.target = velZ;
            weather->velZ.step = (velZ - weather->velZ.now) / time;
            if (gRainOn == FALSE) {
                weather->intensity.step = (intensity - weather->intensity.now) / time;
                weather->intensity.target = intensity;
                weather->opacity.target = opacity;
                weather->opacity.step = (opacity - weather->opacity.now) / time;
                weather->timer = time;
            } else {
                weather->intensity.now = intensity;
                weather->opacity.now = opacity;
                weather->timer = 0;
                rainChange(view, intensity + 1, opacity + 1, time / 60.0f);
            }
        }
    }
}

/* snowMove: moves every flake of a view by its sway and the wind
   The masks keep it in the box. Its step in the sway goes on by one when one of the console's frames is
   over, so that both ticks of a frame move it by half of the same step
   Entry: the view, its weather, the ticks; exit: its flakes moved */
static void snowMove(SnowView *view, const Weather *weather, s32 updateRate) {
    s32 i;
    s32 x;
    s32 y;
    s32 z;
    s32 frameOver;
    const SnowSway *sway;
    SnowFlake *flake;

    frameOver = gTickRate == 2 || !gTickWhole;
    for (i = 0; i < gSnowCount; i++) {
        flake = &view->flakes[i];
        sway = &sSway[flake->phase];
        x = flake->x + (((sway->x + (weather->velX.now << 1)) * updateRate) >> 1);
        y = flake->y + (((sway->y + (weather->velY.now << 1)) * updateRate) >> 1);
        z = flake->z + (((sway->z + (weather->velZ.now << 1)) * updateRate) >> 1);
        flake->x = x & sSnow->maskX;
        flake->y = y & sSnow->maskY;
        flake->z = z & sSnow->maskZ;
        flake->aroundX += (x - flake->x) / (sSnow->maskX + 1);
        flake->aroundY += (y - flake->y) / (sSnow->maskY + 1);
        flake->aroundZ += (z - flake->z) / (sSnow->maskZ + 1);
        if (frameOver) {
            flake->phase++;
            if (flake->phase >= sSnow->swayCount) {
                flake->phase -= sSnow->swayCount;
            }
        }
    }
}

/* seenAdd: makes room for one more flake that is seen
   Entry: the view; exit: its record; its vertices are at the same place, times four, in the view's */
static SnowSeen *seenAdd(SnowView *view) {
    Vertex *vertices;
    SnowSeen *seen;
    s32 room;

    if (view->seenCount == view->seenRoom) {
        room = view->seenRoom == 0 ? 1024 : view->seenRoom * 2;
        vertices = memAllocOutside(room * FLAKE_VERTICES * sizeof(Vertex), COLOUR_WEATHER);
        seen = memAllocOutside(room * sizeof(SnowSeen), COLOUR_WEATHER);
        if (view->seenCount != 0) {
            memcpy(vertices, view->vertices, view->seenCount * FLAKE_VERTICES * sizeof(Vertex));
            memcpy(seen, view->seen, view->seenCount * sizeof(SnowSeen));
            memFree(view->vertices);
            memFree(view->seen);
        }
        view->vertices = vertices;
        view->seen = seen;
        view->seenRoom = room;
    }
    return &view->seen[view->seenCount++];
}

/* flakeCorner: one vertex of a flake
   Entry: the vertex, its place in the view, how many steps a unit has; exit: the vertex, white */
static void flakeCorner(Vertex *vertex, f32 x, f32 y, f32 z, s32 fineness) {
    vertex->x = (s16) (s32) (x * fineness);
    vertex->y = (s16) (s32) (y * fineness);
    vertex->z = (s16) (s32) (z * fineness);
    vertex->r = 255;
    vertex->g = 255;
    vertex->b = 255;
    vertex->a = 255;
}

/* snowBuild: makes four vertices for each flake in view
   The box is as large as what the console's picture shows. It repeats without end, so whatever the
   window shows is filled: all boxes that what is seen reaches into are gone through. A flake's place is
   turned into the view, where its square is laid out flat
   Entry: the view, how many of its flakes there are now, gWeatherCamera and its matrix; exit: what is
   seen in the view; how many steps a unit of the vertices has */
static s32 snowBuild(SnowView *view, s32 active) {
    f32 wide;
    f32 tall;
    f32 depth;
    f32 radius;
    f32 sizes[3];
    f32 starts[3];
    f32 lows[3];
    f32 highs[3];
    f32 corner[3];
    s32 firsts[3];
    s32 lasts[3];
    s32 box[3];
    s32 cameraX;
    s32 cameraY;
    s32 cameraZ;
    s32 fromX;
    s32 fromY;
    s32 fromZ;
    s32 fineness;
    s32 i;
    s32 j;
    Vec3f place;
    const SnowFlake *flake;
    SnowSeen *seen;
    Vertex *vertex;
    f32 halfWidth;
    f32 halfHeight;

    view->seenCount = 0;
    halfWidth = sSnow->halfWidth;
    halfHeight = sSnow->halfHeight;
    cameraViewShape(&wide, &tall);
    depth = -gWeatherDepth.limit;
    fineness = FINEST;
    while (fineness > 1 && (depth * MAX(MAX(wide, tall), 1.0f) + halfWidth + halfHeight) * fineness > VERTEX_ROOM) {
        fineness /= 2;
    }
    sizes[0] = (sSnow->maskX + 1) * FIXED;
    sizes[1] = (sSnow->maskY + 1) * FIXED;
    sizes[2] = (sSnow->maskZ + 1) * FIXED;
    starts[0] = sSnow->startX * FIXED;
    starts[1] = sSnow->startY * FIXED;
    starts[2] = sSnow->startZ * FIXED;
    radius = 0.5f * sqrtf(sizes[0] * sizes[0] + sizes[1] * sizes[1] + sizes[2] * sizes[2]);
    /* how far what is seen reaches from the camera along the world's axes: its tip and four far corners */
    for (j = 0; j < 3; j++) {
        lows[j] = 0.0f;
        highs[j] = 0.0f;
    }
    for (i = 0; i < 4; i++) {
        place.x = (i & 1 ? wide : -wide) * depth;
        place.y = (i & 2 ? tall : -tall) * depth;
        place.z = -depth;
        mtxRotateVec(*cameraGetMatrix(), &place, &place);
        corner[0] = place.x;
        corner[1] = place.y;
        corner[2] = place.z;
        for (j = 0; j < 3; j++) {
            lows[j] = MIN(lows[j], corner[j]);
            highs[j] = MAX(highs[j], corner[j]);
        }
    }
    for (j = 0; j < 3; j++) {
        firsts[j] = (s32) floorf((lows[j] - halfWidth - halfHeight - starts[j]) / sizes[j]);
        lasts[j] = (s32) floorf((highs[j] + halfWidth + halfHeight - starts[j]) / sizes[j]);
    }
    cameraX = (s32) (s64) (gWeatherCamera->trans.x * 65536.0f);
    cameraY = (s32) (s64) (gWeatherCamera->trans.y * 65536.0f);
    cameraZ = (s32) (s64) (gWeatherCamera->trans.z * 65536.0f);
    for (box[0] = firsts[0]; box[0] <= lasts[0]; box[0]++) {
        for (box[1] = firsts[1]; box[1] <= lasts[1]; box[1]++) {
            for (box[2] = firsts[2]; box[2] <= lasts[2]; box[2]++) {
                place.x = starts[0] + (box[0] + 0.5f) * sizes[0];
                place.y = starts[1] + (box[1] + 0.5f) * sizes[1];
                place.z = starts[2] + (box[2] + 0.5f) * sizes[2];
                mtxRotateVec(*gWeatherView, &place, &place);
                if (place.z - radius > 0.0f || place.z + radius < -depth ||
                    fabsf(place.x) + place.z * wide > (radius + halfWidth) * sqrtf(1.0f + wide * wide) ||
                    fabsf(place.y) + place.z * tall > (radius + halfHeight) * sqrtf(1.0f + tall * tall)) {
                    continue;
                }
                for (i = 0; i < active; i++) {
                    flake = &view->flakes[i];
                    fromX = (flake->x - cameraX) & sSnow->maskX;
                    fromY = (flake->y - cameraY) & sSnow->maskY;
                    fromZ = (flake->z - cameraZ) & sSnow->maskZ;
                    place.x = (fromX + sSnow->startX) * FIXED + box[0] * sizes[0];
                    place.y = (fromY + sSnow->startY) * FIXED + box[1] * sizes[1];
                    place.z = (fromZ + sSnow->startZ) * FIXED + box[2] * sizes[2];
                    mtxRotateVec(*gWeatherView, &place, &place);
                    if ((s32) place.z >= gWeatherDepth.nearest || (s32) place.z <= gWeatherDepth.limit ||
                        fabsf(place.x) - halfWidth > -place.z * wide || fabsf(place.y) - halfHeight > -place.z * tall ||
                        fabsf(place.x) + halfWidth > VERTEX_ROOM || fabsf(place.y) + halfHeight > VERTEX_ROOM) {
                        continue;
                    }
                    seen = seenAdd(view);
                    seen->flake = flake;
                    seen->serial = (u32) (u16) ((s32) (((s64) cameraX + fromX - flake->x) / ((s64) sSnow->maskX + 1)) +
                                                box[0] - flake->aroundX) << 16 |
                                   (u16) ((s32) (((s64) cameraZ + fromZ - flake->z) / ((s64) sSnow->maskZ + 1)) +
                                          box[2] - flake->aroundZ);
                    seen->part = (u16) ((s32) (((s64) cameraY + fromY - flake->y) / ((s64) sSnow->maskY + 1)) + box[1] -
                                        flake->aroundY);
                    vertex = &view->vertices[(view->seenCount - 1) * FLAKE_VERTICES];
                    flakeCorner(&vertex[0], place.x - halfWidth, place.y + halfHeight, place.z, fineness);
                    flakeCorner(&vertex[1], place.x + halfWidth, place.y + halfHeight, place.z, fineness);
                    flakeCorner(&vertex[2], place.x + halfWidth, place.y - halfHeight, place.z, fineness);
                    flakeCorner(&vertex[3], place.x - halfWidth, place.y - halfHeight, place.z, fineness);
                }
            }
        }
    }
    return fineness;
}

/* snowDraw: draws the flakes that are in view
   They are already turned, so with the perspective alone. Each has a key of its own, by which it goes
   on from where it was the tick before
   Entry: the view with what is seen in it, how many steps a unit of the vertices has; exit: gWeatherDL
   and gWeatherMtx moved on */
static void snowDraw(SnowView *view, s32 fineness) {
    MtxF matrix;
    Mtx *kept;
    s32 i;
    s32 j;

    if (sFlakeTexture == NULL || view->seenCount == 0) {
        return;
    }
    memcpy(matrix, *cameraGetPerspective(), sizeof(MtxF));
    for (i = 0; i < 3; i++) {
        for (j = 0; j < 4; j++) {
            matrix[i][j] /= fineness;
        }
    }
    kept = gWeatherMtx++;
    mtxToRsp(matrix, kept);
    gSPMatrix(gWeatherDL++, kept, 0);
    gSelectMatrix(gWeatherDL++, 0);
    textureSet(&gWeatherDL, sFlakeTexture, 2);
    for (i = 0; i < view->seenCount; i++) {
        gxKey(gWeatherDL++, view->seen[i].flake, view->seen[i].serial, view->seen[i].part);
        gSPVertices(gWeatherDL++, &view->vertices[i * FLAKE_VERTICES], FLAKE_VERTICES);
        gSPTriangles(gWeatherDL++, sFlakeTriangles, FLAKE_TRIANGLES, 1);
    }
}

/* weatherUpdate: moves a view's weather on and draws it
   Brings the values nearer to their targets, moves the flakes, builds the vertices of those in view and
   draws them; the rain does all that itself. It comes once a tick for each view
   Entry: the lists to draw to, the ticks; exit: the lists moved on */
void weatherUpdate(Gfx **dList, Mtx **mtx, Vertex **vtx, Triangle **tri, s32 updateRate) {
    s32 index;
    SnowView *view;
    Weather *weather;

    gWeatherDL = *dList;
    gWeatherMtx = *mtx;
    gWeatherVtx = *vtx;
    gWeatherTri = *tri;
    gWeatherCamera = cameraGet();
    gWeatherView = cameraGetViewMatrix();
    index = weatherView();
    view = &sViews[index];
    weather = &gWeather[index];
    if (gRainOn) {
        rainUpdate(index, updateRate);
    } else if (gSnowCount > 0) {
        if (weather->timer > 0) {
            if (updateRate < weather->timer) {
                weather->intensity.now += weather->intensity.step * updateRate;
                weather->velX.now += weather->velX.step * updateRate;
                weather->velY.now += weather->velY.step * updateRate;
                weather->velZ.now += weather->velZ.step * updateRate;
                weather->opacity.now += weather->opacity.step * updateRate;
                weather->timer -= updateRate;
            } else {
                weather->intensity.now = weather->intensity.target;
                weather->velX.now = weather->velX.target;
                weather->velY.now = weather->velY.target;
                weather->velZ.now = weather->velZ.target;
                weather->opacity.now = weather->opacity.target;
                weather->timer = 0;
            }
        }
        gSnowActive = (gSnowCount * weather->intensity.now) >> 16;
        gWeatherDepth.limit = (gWeatherDepth.nearest + (gWeatherDepth.farthest - gWeatherDepth.nearest) * weather->opacity.now) >> 16;
        snowMove(view, weather, updateRate);
        if (gSnowActive > 0 && gWeatherDepth.limit < gWeatherDepth.nearest) {
            snowDraw(view, snowBuild(view, gSnowActive));
        }
    }
    *dList = gWeatherDL;
    *mtx = gWeatherMtx;
    *vtx = gWeatherVtx;
    *tri = gWeatherTri;
}
