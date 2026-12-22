/* weather.c: what falls from the sky. Snow is flakes in a box that repeats about the camera, each
 * swaying on its own; rain (flarerain.c) is sheets of texture across the screen. The rest of the game
 * sees only the functions named weather.
 */
#include "weather.h"

/* taken from a byte address, which is how the ROM adds it up */

#define COLOUR_WEATHER 0xFFAA55FF       /* who asked for the memory */
#define FILE_WEATHER 19
#define WEATHER_SNOW 0
#define WEATHER_RAIN 1
#define SNOW_BUFFERS 2

/* How far a flake moves in a tick at each step of its sway: 16.16 fixed */
typedef struct {
    s32 x, y, z;
} SnowSway;

/* A flake: 16 bytes */
typedef struct {
    s32 x, y, z;                /* 0x00  16.16 fixed, inside the box */
    u8 randomBitA;              /* 0x0C  a random bit, never read */
    u8 randomBitB;              /* 0x0D  a random bit, never read */
    u8 randomBitC;              /* 0x0E  a random bit, never read */
    u8 phase;                   /* 0x0F  its step in the sway */
} SnowFlake;

/* A kind of weather: 0x2C bytes */
typedef struct {
    SnowSway *sway;             /* 0x00 */
    s32 swayCount;              /* 0x04 */
    union {
        s32 type;               /* in the table */
        Texture *texture;       /* in use */
    } u;                        /* 0x08 */
    s32 startX, startY, startZ; /* 0x0C  the box's near corner from the camera */
    s32 maskX, maskY, maskZ;    /* 0x18  the box's size less 1 */
    s16 halfWidth, halfHeight;  /* 0x24  of a flake on the screen */
    s16 width, height;          /* 0x28 */
} WeatherKind;

typedef struct {
    s32 now, step, target;
} WeatherValue;

typedef struct {
    WeatherValue intensity;     /* 0x00  0x10000 is full */
    WeatherValue velX;          /* 0x0C */
    WeatherValue velY;          /* 0x18 */
    WeatherValue velZ;          /* 0x24 */
    WeatherValue opacity;       /* 0x30 */
    s32 timer;                  /* 0x3C  ticks left of the change */
} Weather;

typedef struct {
    s16 nearest;                /* 0x00 */
    s16 farthest;               /* 0x02 */
    s32 limit;                  /* 0x04  drawn to here, by the opacity */
} WeatherDepth;

extern WeatherKind gWeatherKinds[];
extern SnowFlake *gSnowFlakes;
extern WeatherKind gSnow;
extern Vertex *gSnowVertex;
extern s32 gSnowVertexCount;
extern Triangle *gSnowTriangles;
extern s16 *gSnowVisible;
extern Vertex *gSnowVertices[SNOW_BUFFERS];
extern s32 gWeatherAssetCount;
extern Object *gFlareObject;
extern s32 gFlareHidden;
extern s32 gFlareBlockerCount;
extern s32 gSnowCount;
extern s32 gSnowActive;
extern Weather gWeather;
extern WeatherDepth gWeatherDepth;
extern s32 gSnowBatchVertices;
extern s32 gSnowBatchTriangles;
extern s32 gSnowBuffer;

void *romLoadFile(s32 file);
void memFree(void *data);
void *memAllocSafe(s32 size, u32 colour);
Texture *textureLoad(s32 id);
void textureFree(Texture *texture);
void textureSet(Gfx **dList, Texture *texture, s32 flags);
s32 randomRange(s32 low, s32 high);
s32 mathCos(s16 angle);           /* cosine, 0x10000 is 1 */
s32 mathSin(s16 angle);           /* sine */
Camera *cameraGet(void);
MtxF *cameraGetViewMatrix(void);
Mtx *cameraGetPerspective(void);
void mtxRotateVec(MtxF mtx, Vec3f *in, Vec3f *out);

/* @implements 0x800AB1F0 us weatherInit
   WHAT IT DOES: sets the weather and the lens flare to nothing and loads the list of pictures
   HOW: file 19 is loaded once and counted up to its -1
   WAITS: for the file, the first time
   entry: nothing; exit: the state cleared, gWeatherAssets set */
void weatherInit(void) {
    gSnow.sway = NULL;
    gSnow.swayCount = 0;
    gSnowFlakes = NULL;
    gSnowCount = 0;
    gSnowBatchVertices = 6;
    gSnowBatchVertices <<= 2;
    gSnowBatchTriangles = gSnowBatchVertices >> 1;
    gSnowVertices[0] = NULL;
    gSnowVertices[1] = NULL;
    gSnowTriangles = NULL;
    gWeatherDepth.nearest = -1;
    gWeatherDepth.farthest = -512;
    gFlareObject = NULL;
    gFlareHidden = TRUE;
    gFlareBlockerCount = 0;
    if (gWeatherAssets == NULL) {
        gWeatherAssets = romLoadFile(FILE_WEATHER);
        gWeatherAssetCount = 0;
        while (gWeatherAssets[gWeatherAssetCount] != -1) {
            gWeatherAssetCount++;
        }
    }
    gSnowBuffer = 0;
}

/* @implements 0x800AB308 us weatherSetDepth
   WHAT IT DOES: sets the depths between which flakes are drawn
   HOW: the two old values, not the two new ones, decide which argument goes where
   WAITS: no
   entry: two depths; exit: gWeatherDepth set */
void weatherSetDepth(s16 a, s16 b) {
    if (gWeatherDepth.farthest < gWeatherDepth.nearest) {
        gWeatherDepth.nearest = a;
        gWeatherDepth.farthest = b;
    } else {
        gWeatherDepth.nearest = b;
        gWeatherDepth.farthest = a;
    }
}

/* @implements 0x800AB35C us weatherFree
   WHAT IT DOES: frees all the weather has allocated and forgets the lens flare
   HOW: each pointer that is set
   WAITS: no
   entry: nothing; exit: the pointers cleared */
void weatherFree(void) {
    if (gSnowTriangles != NULL) {
        memFree(gSnowTriangles);
        gSnowTriangles = NULL;
    }
    if (gSnowVertices[0] != NULL) {
        memFree(gSnowVertices[0]);
        gSnowVertices[0] = NULL;
    }
    if (gSnowVertices[1] != NULL) {
        memFree(gSnowVertices[1]);
        gSnowVertices[1] = NULL;
    }
    if (gSnowFlakes != NULL) {
        memFree(gSnowFlakes);
        gSnowFlakes = NULL;
    }
    if (gSnow.sway != NULL) {
        memFree(gSnow.sway);
        gSnow.sway = NULL;
    }
    if (gSnow.u.texture != NULL) {
        textureFree(gSnow.u.texture);
        gSnow.u.texture = NULL;
    }
    if (gSnowVisible != NULL) {
        memFree(gSnowVisible);
        gSnowVisible = NULL;
    }
    gFlareBlockerCount = 0;
    gFlareObject = NULL;
    gFlareHidden = TRUE;
    if (gRainOn) {
        rainFree();
    }
}

/* @implements 0x800AB4A8 us weatherStart
   WHAT IT DOES: starts a level's weather
   HOW: rain goes to rainInit; for snow it allocates the flakes, gives each a random place and step,
        and makes the colours and triangles, which never change
   WAITS: for the texture
   entry: the kind, how many flakes, the wind, the intensity and opacity; exit: the weather runs */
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
    if (kind >= 2) {
        kind = 1;
    }
    if (gWeatherKinds[kind].u.type == WEATHER_RAIN) {
        rainInit(intensity + 1, opacity + 1);
    } else {
        gSnow.sway = memAllocSafe(gWeatherKinds[kind].swayCount * sizeof(SnowSway), COLOUR_WEATHER);
        gSnow.swayCount = gWeatherKinds[kind].swayCount;
        gSnow.startX = gWeatherKinds[kind].startX;
        gSnow.startY = gWeatherKinds[kind].startY;
        gSnow.startZ = gWeatherKinds[kind].startZ;
        gSnow.maskX = gWeatherKinds[kind].maskX;
        gSnow.maskY = gWeatherKinds[kind].maskY;
        gSnow.maskZ = gWeatherKinds[kind].maskZ;
        gSnow.halfWidth = gWeatherKinds[kind].halfWidth;
        gSnow.halfHeight = gWeatherKinds[kind].halfHeight;
        gSnow.width = gSnow.halfWidth << 1;
        gSnow.height = gSnow.halfHeight << 1;
        if (gWeatherKinds[kind].u.type == WEATHER_SNOW) {
            snowMakeSway();
        }
        gSnowCount = count;
        gSnowVisible = memAllocSafe(count * sizeof(s16), COLOUR_WEATHER);
        gSnowFlakes = memAllocSafe(count * sizeof(SnowFlake), COLOUR_WEATHER);
        for (i = 0; i < gSnowCount; i++) {
            gSnowFlakes[i].x = randomRange(0, gSnow.maskX);
            gSnowFlakes[i].y = randomRange(0, gSnow.maskY);
            gSnowFlakes[i].z = randomRange(0, gSnow.maskZ);
            gSnowFlakes[i].randomBitA = 1 << (randomRange(0, 32) + 5);
            gSnowFlakes[i].randomBitB = 1 << (randomRange(0, 32) + 5);
            gSnowFlakes[i].randomBitC = 1 << (randomRange(0, 32) + 5);
            gSnowFlakes[i].phase = randomRange(0, gSnow.swayCount - 1);
        }
        gSnowVertices[0] = memAllocSafe(count * 4 * sizeof(Vertex), COLOUR_WEATHER);
        gSnowVertices[1] = memAllocSafe(count * 4 * sizeof(Vertex), COLOUR_WEATHER);
        for (j = 0; j < SNOW_BUFFERS; j++) {
            gSnowVertex = gSnowVertices[j];
            for (i = 0; i < count * 4; i++) {
                gSnowVertex[i].r = 255;
                gSnowVertex[i].g = 255;
                gSnowVertex[i].b = 255;
                gSnowVertex[i].a = 255;
            }
        }
        maxU = (gSnow.u.texture->width << 5) - 1;
        maxV = (gSnow.u.texture->height << 5) - 1;
        gSnowTriangles = memAllocSafe(gSnowBatchTriangles * sizeof(Triangle), COLOUR_WEATHER);
        for (i = 0; i < gSnowBatchTriangles; i += 2) {
            gSnowTriangles[i].vi.s.flags = 0;
            gSnowTriangles[i].vi.s.vi0 = (i << 1) + 3;
            gSnowTriangles[i].u0 = 0;
            gSnowTriangles[i].v0 = maxV;
            gSnowTriangles[i].vi.s.vi1 = (i << 1) + 1;
            gSnowTriangles[i].u1 = maxU;
            gSnowTriangles[i].v1 = 0;
            gSnowTriangles[i].vi.s.vi2 = i << 1;
            gSnowTriangles[i].u2 = 0;
            gSnowTriangles[i].v2 = 0;
            gSnowTriangles[i + 1].vi.s.flags = 0;
            gSnowTriangles[i + 1].vi.s.vi0 = (i << 1) + 3;
            gSnowTriangles[i + 1].u0 = 0;
            gSnowTriangles[i + 1].v0 = maxV;
            gSnowTriangles[i + 1].vi.s.vi1 = (i << 1) + 2;
            gSnowTriangles[i + 1].u1 = maxU;
            gSnowTriangles[i + 1].v1 = maxV;
            gSnowTriangles[i + 1].vi.s.vi2 = (i << 1) + 1;
            gSnowTriangles[i + 1].u2 = maxU;
            gSnowTriangles[i + 1].v2 = 0;
        }
        gSnowBuffer = 0;
    }
}

/* @implements 0x800ABB34 us snowMakeSway
   WHAT IT DOES: makes the table of the flakes' sway and loads their picture
   HOW: a full turn cut into gSnow.swayCount steps, wide in x and narrow in z, falling evenly
   WAITS: for the texture
   entry: gSnow with its table allocated; exit: the table and the texture set */
void snowMakeSway(void) {
    s32 i;
    s32 turn;
    s32 step;
    s16 angle;

    step = 0x10000 / gSnow.swayCount;
    turn = 0;
    for (i = 0; i < gSnow.swayCount; i++) {
        angle = turn & 0xFFFF;
        gSnow.sway[i].x = mathCos(angle) << 3;
        gSnow.sway[i].y = -0x40000;
        gSnow.sway[i].z = mathSin(angle) << 1;
        turn += step;
    }
    gSnow.u.texture = textureLoad(gWeatherAssets[0]);
}

/* @implements 0x800ABC5C us weatherChange
   WHAT IT DOES: lets the weather change to other values in a given time
   HOW: works out each value's step for a tick; the rain takes only the last two
   WAITS: no
   entry: the wind, the intensity and opacity, the ticks; exit: the steps, targets and timer set */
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

/* @implements 0x800ABE68 us weatherUpdate
   WHAT IT DOES: moves the weather on and draws it for one view
   HOW: brings the values nearer to their targets, moves the flakes, builds the vertices of those in
        view and draws them; the rain does all that itself
   WAITS: no
   entry: the lists to draw to, the ticks; exit: the lists moved on */
void weatherUpdate(Gfx **dList, Mtx **mtx, Vertex **vtx, Triangle **tri, s32 updateRate) {
    gWeatherDL = *dList;
    gWeatherMtx = *mtx;
    gWeatherVtx = *vtx;
    gWeatherTri = *tri;
    gWeatherCamera = cameraGet();
    gWeatherView = cameraGetViewMatrix();
    if (gRainOn) {
        rainUpdate(updateRate);
    } else {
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
            gSnowVertex = gSnowVertices[gSnowBuffer];
            snowBuildVertices();
            snowDraw();
            gSnowBuffer = 1 - gSnowBuffer;
        }
    }
    *dList = gWeatherDL;
    *mtx = gWeatherMtx;
    *vtx = gWeatherVtx;
    *tri = gWeatherTri;
}

/* @implements 0x800AC0C8 us snowMove
   WHAT IT DOES: moves every flake by its sway and the wind
   HOW: the masks keep it in the box; its step in the sway goes on by one a frame
   WAITS: no
   entry: the ticks; exit: gSnowFlakes moved */
void snowMove(s32 updateRate) {
    s32 i;
    SnowSway *sway;

    for (i = 0; i < gSnowCount; i++) {
        sway = &gSnow.sway[gSnowFlakes[i].phase];
        gSnowFlakes[i].x = (gSnowFlakes[i].x + (((sway->x + (gWeather.velX.now << 1)) * updateRate) >> 1)) & gSnow.maskX;
        gSnowFlakes[i].y = (gSnowFlakes[i].y + (((sway->y + (gWeather.velY.now << 1)) * updateRate) >> 1)) & gSnow.maskY;
        gSnowFlakes[i].z = (gSnowFlakes[i].z + (((sway->z + (gWeather.velZ.now << 1)) * updateRate) >> 1)) & gSnow.maskZ;
        gSnowFlakes[i].phase++;
        if (gSnowFlakes[i].phase >= gSnow.swayCount) {
            gSnowFlakes[i].phase -= gSnow.swayCount;
        }
    }
}

/* @implements 0x800AC21C us snowBuildVertices
   WHAT IT DOES: makes four vertices for each flake in view
   HOW: the box repeats about the camera; the flake's place is turned into the view, where its
        square is laid out flat. The number noted in gSnowVisible goes one place too far
   WAITS: no
   entry: gSnowVertex, the camera and its matrix; exit: the vertices and gSnowVertexCount */
void snowBuildVertices(void) {
    s16 middle[3];
    Vec3f place;
    s32 i;
    Vertex *vertex;
    s32 cameraX;
    s32 cameraY;
    s32 cameraZ;

    cameraX = gWeatherCamera->trans.x * 65536.0f;
    cameraY = gWeatherCamera->trans.y * 65536.0f;
    cameraZ = gWeatherCamera->trans.z * 65536.0f;
    gSnowVertexCount = 0;
    vertex = gSnowVertex;
    for (i = 0; i < gSnowActive; i++) {
        place.x = (((gSnowFlakes[i].x - cameraX) & gSnow.maskX) + gSnow.startX) * (1.0f / 65536.0f);
        place.y = (((gSnowFlakes[i].y - cameraY) & gSnow.maskY) + gSnow.startY) * (1.0f / 65536.0f);
        place.z = (((gSnowFlakes[i].z - cameraZ) & gSnow.maskZ) + gSnow.startZ) * (1.0f / 65536.0f);
        mtxRotateVec(*gWeatherView, &place, &place);
        middle[2] = place.z;
        if (middle[2] < gWeatherDepth.nearest && middle[2] > gWeatherDepth.limit) {
            middle[0] = place.x;
            middle[1] = place.y;
            vertex->x = middle[0] - gSnow.halfWidth;
            vertex->y = middle[1] + gSnow.halfHeight;
            vertex->z = middle[2];
            vertex++;
            vertex->x = middle[0] + gSnow.halfWidth;
            vertex->y = middle[1] + gSnow.halfHeight;
            vertex->z = middle[2];
            vertex++;
            vertex->x = middle[0] + gSnow.halfWidth;
            vertex->y = middle[1] - gSnow.halfHeight;
            vertex->z = middle[2];
            vertex++;
            vertex->x = middle[0] - gSnow.halfWidth;
            vertex->y = middle[1] - gSnow.halfHeight;
            vertex->z = middle[2];
            vertex++;
            gSnowVertexCount += 4;
            gSnowVisible[gSnowVertexCount >> 2] = i;
        }
    }
}

/* @implements 0x800AC5A4 us snowDraw
   WHAT IT DOES: draws the flakes that are in view
   HOW: they are already turned, so with the matrix of the view alone, four vertices at a time
   WAITS: no
   entry: gSnowVertex and gSnowVertexCount; exit: gWeatherDL moved on */
void snowDraw(void) {
    s32 done;
    s32 count;
    s32 triangles;
    Mtx *view;
    Vertex *vertices;

    if (gSnow.u.texture != NULL) {
        gSnowBatchVertices = 4;
        gSnowBatchTriangles = 2;
        if (gSnowVertexCount >= 4) {
            done = 0;
            view = cameraGetPerspective();
            gSPMatrix(gWeatherDL++, OS_K0_TO_PHYSICAL(view), 0);
            gSelectMatrix(gWeatherDL++, 0);
            textureSet(&gWeatherDL, gSnow.u.texture, 2);
            while (done + gSnowBatchVertices < gSnowVertexCount) {
                vertices = &gSnowVertex[done];
                gSPVertices(gWeatherDL++, OS_K0_TO_PHYSICAL(vertices), gSnowBatchVertices);
                gSPTriangles(gWeatherDL++, OS_K0_TO_PHYSICAL(gSnowTriangles), gSnowBatchTriangles, 1);
                done += gSnowBatchVertices;
            }
            vertices = &gSnowVertex[done];
            gSPVertices(gWeatherDL++, OS_K0_TO_PHYSICAL(vertices), gSnowVertexCount - done);
            gSPTriangles(gWeatherDL++, OS_K0_TO_PHYSICAL(gSnowTriangles), (gSnowVertexCount - done) >> 1, 1);
        }
    }
}
