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

extern WeatherKind gWeatherKinds[WEATHER_KINDS];
extern SnowFlake *gSnowFlakes;
extern Object *gFlareObject;
extern s32 gFlareHidden;
extern s32 gFlareBlockerCount;
extern s32 gSnowCount;
extern s32 gSnowActive;
extern Weather gWeather;
extern WeatherDepth gWeatherDepth;

static const WeatherKind *sSnow;        /* the kind that falls */
static SnowSway *sSway;                 /* sSnow->swayCount steps */
static Texture *sFlakeTexture;
static Triangle sFlakeTriangles[FLAKE_TRIANGLES];
static Vertex *sSeenVertices;           /* four for each flake that is seen */
static SnowSeen *sSeen;
static s32 sSeenCount;
static s32 sSeenRoom;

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

/* seenFree: frees the room for the flakes that are seen
   Entry: nothing; exit: the pointers cleared */
static void seenFree(void) {
    if (sSeenVertices != NULL) {
        memFree(sSeenVertices);
        sSeenVertices = NULL;
    }
    if (sSeen != NULL) {
        memFree(sSeen);
        sSeen = NULL;
    }
    sSeenRoom = 0;
    sSeenCount = 0;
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

/* weatherStart: starts a level's weather
   Rain goes to rainInit; for snow it allocates the flakes and gives each a random place and step
   Entry: the kind, how many flakes, the wind, the intensity and opacity; exit: the weather runs */
void weatherStart(s32 kind, s32 count, s32 velX, s32 velY, s32 velZ, s32 intensity, s32 opacity) {
    s32 i;
    s32 j;
    s16 maxU;
    s16 maxV;

    weatherFree();
    gWeather.velX.now = velX;
    gWeather.velX.step = 0;
    gWeather.velX.target = velX;
    gWeather.velY.now = velY;
    gWeather.velY.step = 0;
    gWeather.velY.target = velY;
    gWeather.velZ.now = velZ;
    gWeather.velZ.step = 0;
    gWeather.velZ.target = velZ;
    gWeather.intensity.now = intensity;
    gWeather.intensity.step = 0;
    gWeather.intensity.target = intensity;
    gWeather.opacity.now = opacity;
    gWeather.opacity.step = 0;
    gWeather.opacity.target = opacity;
    gWeather.timer = 0;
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
    gSnowFlakes = memAllocOutside(count * sizeof(SnowFlake), COLOUR_WEATHER);
    for (i = 0; i < gSnowCount; i++) {
        gSnowFlakes[i].x = randomRange(0, sSnow->maskX);
        gSnowFlakes[i].y = randomRange(0, sSnow->maskY);
        gSnowFlakes[i].z = randomRange(0, sSnow->maskZ);
        for (j = 0; j < 3; j++) {
            randomRange(0, 32);         /* three numbers nothing uses; what is random after them hangs on them */
        }
        gSnowFlakes[i].phase = randomRange(0, sSnow->swayCount - 1);
    }
    if (sFlakeTexture != NULL) {
        maxU = (sFlakeTexture->width << 5) - 1;
        maxV = (sFlakeTexture->height << 5) - 1;
        flakeTriangle(&sFlakeTriangles[0], 3, 1, 0, maxU, maxV);
        flakeTriangle(&sFlakeTriangles[1], 3, 2, 1, maxU, maxV);
    }
}

/* weatherChange: lets the weather change to other values in a given time
   Works out each value's step for a tick; the rain takes only the last two
   Entry: the wind, the intensity and opacity, the ticks; exit: the steps, targets and timer set */
void weatherChange(s32 velX, s32 velY, s32 velZ, s32 intensity, s32 opacity, s32 time) {
    if (time > 0) {
        if (velX != gWeather.velX.target || velY != gWeather.velY.target || velZ != gWeather.velZ.target ||
            intensity != gWeather.intensity.now || opacity != gWeather.opacity.now) {
            gWeather.velX.target = velX;
            gWeather.velX.step = (velX - gWeather.velX.now) / time;
            gWeather.velY.target = velY;
            gWeather.velY.step = (velY - gWeather.velY.now) / time;
            gWeather.velZ.target = velZ;
            gWeather.velZ.step = (velZ - gWeather.velZ.now) / time;
            if (gRainOn == FALSE) {
                gWeather.intensity.step = (intensity - gWeather.intensity.now) / time;
                gWeather.intensity.target = intensity;
                gWeather.opacity.target = opacity;
                gWeather.opacity.step = (opacity - gWeather.opacity.now) / time;
                gWeather.timer = time;
            } else {
                gWeather.intensity.now = intensity;
                gWeather.opacity.now = opacity;
                gWeather.timer = 0;
                rainChange(intensity + 1, opacity + 1, time / 60.0f);
            }
        }
    }
}

/* snowMove: moves every flake by its sway and the wind
   The masks keep it in the box. Its step in the sway goes on by one when one of the console's frames is
   over, so that both ticks of a frame move it by half of the same step
   Entry: the ticks; exit: gSnowFlakes moved */
static void snowMove(s32 updateRate) {
    s32 i;
    s32 x;
    s32 y;
    s32 z;
    s32 frameOver;
    const SnowSway *sway;
    SnowFlake *flake;

    frameOver = gTickRate == 2 || !gTickWhole;
    for (i = 0; i < gSnowCount; i++) {
        flake = &gSnowFlakes[i];
        sway = &sSway[flake->phase];
        x = flake->x + (((sway->x + (gWeather.velX.now << 1)) * updateRate) >> 1);
        y = flake->y + (((sway->y + (gWeather.velY.now << 1)) * updateRate) >> 1);
        z = flake->z + (((sway->z + (gWeather.velZ.now << 1)) * updateRate) >> 1);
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
   Entry: nothing; exit: its record; its vertices are at the same place, times four, in sSeenVertices */
static SnowSeen *seenAdd(void) {
    Vertex *vertices;
    SnowSeen *seen;
    s32 room;

    if (sSeenCount == sSeenRoom) {
        room = sSeenRoom == 0 ? 1024 : sSeenRoom * 2;
        vertices = memAllocOutside(room * FLAKE_VERTICES * sizeof(Vertex), COLOUR_WEATHER);
        seen = memAllocOutside(room * sizeof(SnowSeen), COLOUR_WEATHER);
        if (sSeenCount != 0) {
            memcpy(vertices, sSeenVertices, sSeenCount * FLAKE_VERTICES * sizeof(Vertex));
            memcpy(seen, sSeen, sSeenCount * sizeof(SnowSeen));
            memFree(sSeenVertices);
            memFree(sSeen);
        }
        sSeenVertices = vertices;
        sSeen = seen;
        sSeenRoom = room;
    }
    return &sSeen[sSeenCount++];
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
   Entry: gWeatherCamera and its matrix; exit: sSeen, sSeenVertices; how many steps a unit of the
   vertices has */
static s32 snowBuild(void) {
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

    sSeenCount = 0;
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
                for (i = 0; i < gSnowActive; i++) {
                    flake = &gSnowFlakes[i];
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
                    seen = seenAdd();
                    seen->flake = flake;
                    seen->serial = (u32) (u16) ((s32) (((s64) cameraX + fromX - flake->x) / ((s64) sSnow->maskX + 1)) +
                                                box[0] - flake->aroundX) << 16 |
                                   (u16) ((s32) (((s64) cameraZ + fromZ - flake->z) / ((s64) sSnow->maskZ + 1)) +
                                          box[2] - flake->aroundZ);
                    seen->part = (u16) ((s32) (((s64) cameraY + fromY - flake->y) / ((s64) sSnow->maskY + 1)) + box[1] -
                                        flake->aroundY);
                    vertex = &sSeenVertices[(sSeenCount - 1) * FLAKE_VERTICES];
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
   Entry: sSeen and sSeenVertices, how many steps a unit of the vertices has; exit: gWeatherDL and
   gWeatherMtx moved on */
static void snowDraw(s32 fineness) {
    MtxF view;
    Mtx *kept;
    s32 i;
    s32 j;

    if (sFlakeTexture == NULL || sSeenCount == 0) {
        return;
    }
    memcpy(view, *cameraGetPerspective(), sizeof(MtxF));
    for (i = 0; i < 3; i++) {
        for (j = 0; j < 4; j++) {
            view[i][j] /= fineness;
        }
    }
    kept = gWeatherMtx++;
    mtxToRsp(view, kept);
    gSPMatrix(gWeatherDL++, kept, 0);
    gSelectMatrix(gWeatherDL++, 0);
    textureSet(&gWeatherDL, sFlakeTexture, 2);
    for (i = 0; i < sSeenCount; i++) {
        gxKey(gWeatherDL++, sSeen[i].flake, sSeen[i].serial, sSeen[i].part);
        gSPVertices(gWeatherDL++, &sSeenVertices[i * FLAKE_VERTICES], FLAKE_VERTICES);
        gSPTriangles(gWeatherDL++, sFlakeTriangles, FLAKE_TRIANGLES, 1);
    }
}

/* weatherUpdate: moves the weather on and draws it for one view
   Brings the values nearer to their targets, moves the flakes, builds the vertices of those in view and
   draws them; the rain does all that itself. Only a level with one view has weather, so it comes once a
   tick
   Entry: the lists to draw to, the ticks; exit: the lists moved on */
void weatherUpdate(Gfx **dList, Mtx **mtx, Vertex **vtx, Triangle **tri, s32 updateRate) {
    gWeatherDL = *dList;
    gWeatherMtx = *mtx;
    gWeatherVtx = *vtx;
    gWeatherTri = *tri;
    gWeatherCamera = cameraGet();
    gWeatherView = cameraGetViewMatrix();
    if (gRainOn) {
        rainUpdate(updateRate);
    } else if (gSnowCount > 0) {
        if (gWeather.timer > 0) {
            if (updateRate < gWeather.timer) {
                gWeather.intensity.now += gWeather.intensity.step * updateRate;
                gWeather.velX.now += gWeather.velX.step * updateRate;
                gWeather.velY.now += gWeather.velY.step * updateRate;
                gWeather.velZ.now += gWeather.velZ.step * updateRate;
                gWeather.opacity.now += gWeather.opacity.step * updateRate;
                gWeather.timer -= updateRate;
            } else {
                gWeather.intensity.now = gWeather.intensity.target;
                gWeather.velX.now = gWeather.velX.target;
                gWeather.velY.now = gWeather.velY.target;
                gWeather.velZ.now = gWeather.velZ.target;
                gWeather.opacity.now = gWeather.opacity.target;
                gWeather.timer = 0;
            }
        }
        gSnowActive = (gSnowCount * gWeather.intensity.now) >> 16;
        gWeatherDepth.limit = (gWeatherDepth.nearest + (gWeatherDepth.farthest - gWeatherDepth.nearest) * gWeather.opacity.now) >> 16;
        snowMove(updateRate);
        if (gSnowActive > 0 && gWeatherDepth.limit < gWeatherDepth.nearest) {
            snowDraw(snowBuild());
        }
    }
    *dList = gWeatherDL;
    *mtx = gWeatherMtx;
    *vtx = gWeatherVtx;
    *tri = gWeatherTri;
}
