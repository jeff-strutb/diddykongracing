/* trackdraw.c: sets a level up and draws a frame of it, one viewport after another. */
#include "level.h"

#define CULL_FRONT 0x1000
#define POOL_COLOUR 0xFFFF00FF
#define SHADOW_BUFFERS 4

extern s32 osTvType;                  /* the console's television: 0 is PAL */
extern s32 gFadeLevelIn[];                /* two screen transitions */
extern s32 gIrisLevelIn[];
extern Gfx *gTrackDL;
extern Mtx *gTrackMtx;
extern Vertex *gTrackVtx;
extern Triangle *gTrackTri;
extern s32 gTrackView;
extern s32 gBlockIsNear;
extern s32 D_8011B0C0;
extern s32 gShadowsOff;
extern s32 gTrackBuffer;
extern s32 gSkyObjectOn;
extern s8 gTrackDrawsBlocks;
extern u8 gVoidR;
extern u8 gVoidG;
extern u8 gVoidB;
extern s32 gBlockEdgePlanesOff;
extern s32 gTrackBatchFlags;
extern s32 gTTCamRacer;
extern s32 gTTCamNode;
extern s32 gTTCamTurnTime;
extern s32 D_8011B10C;
extern s32 gSkyFrame;
extern s32 gSkyFrameFlags;
extern void *gShadowTriangleBuffers[SHADOW_BUFFERS];
extern void *gShadowVertexBuffers[SHADOW_BUFFERS];
extern void *gShadowBatchBuffers[SHADOW_BUFFERS];
extern s32 gViewportLayout;
extern s32 gWaveBlockCount;

LevelHeader *levelGetHeader(void);
s32 levelGetType(void);
s32 menuIsTwoPlayerAdventure(void);
void wavesInit(LevelModel *model, LevelHeader *header, s32 viewports);
s32 cameraSetLayout(s32 layout);
void objectsSetNew(void);
void objectMapLoad(s32 mapId, s32 list);
void racersSpawn(s32 vehicle, s32 entrance, s32 players);
void boostsInit(s32 shadows, s32 waterEffects);
s32 transitionBegin(void *transition);
void *memAllocSafe(s32 size, u32 colour);
void shadowsUpdate(s32 kind, s32 mask, s32 updateRate);
s32 gameIsPaused(void);
void wavesUpdate(s32 updateRate);
void colourCycleUpdate(ColourCycle *cycle, s32 updateRate);
void lightCycleUpdate(LightCycle *cycle, s32 updateRate);
void textureAnimate(Texture *texture, s32 *flags, s32 *frame, s32 updateRate);
u32 menuActiveCodes(void);
void drawReset(Gfx **dList);
void rainFog(void);
void fogUpdate(s32 viewports, s32 updateRate);
void emittersScrollTextures(s32 updateRate);
s32 sharedTurnShowsSecond(void);
void fogDraw(s32 viewport);
void cameraSetActive(s32 viewport);
void cameraDrawView(Gfx **dList, Mtx **mtx);
void matrixDrawWorld(Gfx **dList, Mtx **mtx);
void cameraDrawFixed(Gfx **dList, Mtx **mtx);
void cameraLoadMatrices(Gfx **dList, Mtx **mtx);
void weatherSetDepth(s32 a, s32 b);
void weatherUpdate(Gfx **dList, Mtx **mtx, Vertex **vtx, Triangle **tri, s32 updateRate);
Camera *cameraGet(void);
void flareCheckBlockers(Camera *camera);
void flareDraw(Gfx **dList, Mtx **mtx, Vertex **vtx, Camera *camera);
Object *racerGetByPlayer(s32 player);
void hudDrawView(Gfx **dList, Mtx **mtx, Vertex **vtx, Object *racer, s32 updateRate);
s32 hudGetMapMode(void);
void cameraEndCutscene(void);
void fontSelect(s32 font);
void fontDrawAt(Gfx **dList, s32 x, s32 y, char *text, s32 alignment);
void cameraDrawFullScreen(Gfx **dList);

void voidAlloc(s32 viewports);
void ttCamUpdate(s32 updateRate);
void trackAnimateTextures(s32 updateRate);
void skyCreate(s32 objectId);
void skyDrawPlane(void);
void skyDrawColours(void);
void skyDrawObject(void);
void trackDrawView(s32 updateRate);
void viewPlanesUpdate(void);
void trackLoadLevel(s32 modelId);

/* @implements 0x800249E0 us trackSetViewportLayout
   WHAT IT DOES: sets for how many players the screen is cut
   HOW: one store
   WAITS: no
   entry: 0 to 3; exit: 0 */
s32 trackSetViewportLayout(s32 layout) {
    gViewportLayout = layout;
    return 0;
}

/* @implements 0x800249F0 us trackInit
   WHAT IT DOES: loads a level: its model, waves, sky, objects, and the buffers its drawing needs
   HOW: waves move only for one player; the void's walls are made when the header asks for them
   WAITS: no
   entry: the model, the sky's object, players, vehicle, entrance, two object maps; exit: nothing */
void trackInit(s32 modelId, s32 skyId, s32 layout, s32 vehicle, s32 entrance, s32 mapId, s32 secondMapId) {
    s32 i;

    gTrackHeader = levelGetHeader();
    gBlockEdgePlanesOff = 0;
    gTTCamRacer = 0;
    gTTCamNode = 0;
    gTTCamTurnTime = 0;
    D_8011B10C = 0;
    if (gTrackHeader->raceType == 6 || gTrackHeader->raceType == 7) {
        gBlockEdgePlanesOff = 1;
    }
    trackLoadLevel(modelId);
    gWaveBlockCount = 0;
    if (layout < 2) {
        for (i = 0; i < gLevelModel->blockCount; i++) {
            if (gLevelModel->blocks[i].hasWaves) {
                gWaveBlockCount++;
                gLevelModel->blocks[i].hasWaves = 1;
            }
        }
    }
    if (menuIsTwoPlayerAdventure() && (gTrackHeader->raceType == 0 || (gTrackHeader->raceType & 0x40))) {
        i = 2;
    } else {
        i = layout + 1;
    }
    if (gWaveBlockCount) {
        wavesInit(gLevelModel, gTrackHeader, i);
    }
    cameraSetLayout(layout);
    skyCreate(skyId);
    gSkyFrame = 0;
    gSkyFrameFlags = 0x10000;
    objectsSetNew();
    objectMapLoad(secondMapId, 0);
    objectMapLoad(mapId, 1);
    gViewportLayout = layout;
    racersSpawn(vehicle, entrance, layout);
    boostsInit(72, 64);
    if (modelId == 0 && entrance == 0) {
        transitionBegin(gIrisLevelIn);
    } else {
        transitionBegin(gFadeLevelIn);
    }
    cameraSetLayout(gViewportLayout);
    layout = gViewportLayout;
    gTrackBatchFlags = 0;
    for (i = 0; i < SHADOW_BUFFERS; i++) {
        gShadowBatchBuffers[i] = memAllocSafe(3200, POOL_COLOUR);
        gShadowTriangleBuffers[i] = memAllocSafe(12800, POOL_COLOUR);
        gShadowVertexBuffers[i] = memAllocSafe(20000, POOL_COLOUR);
    }
    gTrackBuffer = 0;
    shadowsUpdate(1, 1, 0);
    shadowsUpdate(2, 2, 0);
    gTrackBuffer = 1;
    shadowsUpdate(1, 1, 0);
    shadowsUpdate(2, 2, 0);
    gTrackBuffer = 0;
    if (gTrackHeader->hasVoid) {
        gVoidR = gTrackHeader->voidR;
        gVoidG = gTrackHeader->voidG;
        gVoidB = gTrackHeader->voidB;
        voidAlloc(layout + 1);
    }
}

/* @draft 0x80024D54 us trackDraw
   WHAT IT DOES: draws a frame of the level: sky, blocks, objects, weather and the race's display
   HOW: once for each viewport; with three players the fourth is the camera beside the track
   WAITS: no
   entry: where to write commands, matrices, vertices and triangles, frames passed; exit: moved on */
void trackDraw(Gfx **dList, Mtx **mtx, Vertex **vtx, Triangle **tri, s32 updateRate) {
    s32 i;
    s32 viewports;
    s32 tickRate;
    s8 cullFront;
    s32 x;
    s32 y;
    s32 mask;

    gTrackDL = *dList;
    gTrackMtx = *mtx;
    gTrackVtx = *vtx;
    gTrackTri = *tri;
    gSkyObjectOn = 1;
    gShadowsOff = 0;
    D_8011B0C0 = 0;
    gBlockIsNear = 0;
    viewports = cameraSetLayout(gViewportLayout);
    if (gameIsPaused()) {
        tickRate = 0;
    } else {
        tickRate = updateRate;
    }
    if (gWaveBlockCount) {
        wavesUpdate(tickRate);
    }
    shadowsUpdate(2, 2, updateRate);
    i = 0;
    do {
        if ((s32) gTrackHeader->colourCycles[i] != -1) {
            colourCycleUpdate(gTrackHeader->colourCycles[i], tickRate);
        }
        i++;
    } while (i < 7);
    if ((s32) gTrackHeader->lightCycle != -1) {
        lightCycleUpdate(gTrackHeader->lightCycle, tickRate);
    }
    gTrackDrawsBlocks = 1;
    if (gTrackHeader->raceType == 7) {
        gTrackDrawsBlocks = 0;
        gTrackBatchFlags = 1;
    }
    if (gTrackHeader->raceType == 6 || gTrackHeader->smoothEdges) {
        gTrackBatchFlags = 1;
    }
    if (gTrackHeader->skyDome == -1) {
        mask = (gTrackHeader->skyTexture->width << 9) - 1;
        gTrackHeader->skyU = (gTrackHeader->skyU + gTrackHeader->skyScrollU * tickRate) & mask;
        mask = (gTrackHeader->skyTexture->height << 9) - 1;
        gTrackHeader->skyV = (gTrackHeader->skyV + gTrackHeader->skyScrollV * tickRate) & mask;
        textureAnimate(gTrackHeader->skyTexture, &gSkyFrameFlags, &gSkyFrame, tickRate);
    }
    cullFront = 0;
    if (menuActiveCodes() & 4) {
        cullFront = 1;
    }
    if (*(u32 *) 0xA0000200 != 0xAC290000) {
        cullFront = 1;
    }
    drawReset(&gTrackDL);
    gMoveWd(gTrackDL++, G_MW_BILLBOARD, 0, 0);
    gSPClearGeometryMode(gTrackDL++, CULL_FRONT);
    gDPSetBlendColor(gTrackDL++, 0, 0, 0, 100);
    gDPSetPrimColor(gTrackDL++, 0, 0, 255, 255, 255, 255);
    gDPSetEnvColor(gTrackDL++, 255, 255, 255, 0);
    rainFog();
    fogUpdate(viewports, tickRate);
    emittersScrollTextures(tickRate);
    if (gLevelModel->animatedTextureCount > 0) {
        trackAnimateTextures(tickRate);
    }
    for (gTrackView = 0; gTrackView < viewports; gTrackView++) {
        if (gTrackView == 0 && sharedTurnShowsSecond() && viewports == 1) {
            gTrackView = 1;
        }
        if (cullFront) {
            gSPSetGeometryMode(gTrackDL++, CULL_FRONT);
        }
        fogDraw(gTrackView);
        gDPPipeSync(gTrackDL++);
        cameraSetActive(gTrackView);
        cameraDrawView(&gTrackDL, &gTrackMtx);
        viewPlanesUpdate();
        if (viewports < 2) {
            matrixDrawWorld(&gTrackDL, &gTrackMtx);
            if (gTrackHeader->skyDome == -1) {
                skyDrawPlane();
            } else {
                skyDrawObject();
            }
        } else {
            cameraDrawFixed(&gTrackDL, &gTrackMtx);
            skyDrawColours();
            cameraLoadMatrices(&gTrackDL, &gTrackMtx);
            matrixDrawWorld(&gTrackDL, &gTrackMtx);
        }
        gDPPipeSync(gTrackDL++);
        trackDrawView(updateRate);
        weatherSetDepth(-1, -512);
        if (gTrackHeader->weatherOn > 0 && viewports < 2) {
            weatherUpdate(&gTrackDL, &gTrackMtx, &gTrackVtx, &gTrackTri, tickRate);
        }
        flareCheckBlockers(cameraGet());
        flareDraw(&gTrackDL, &gTrackMtx, &gTrackVtx, cameraGet());
        hudDrawView(&gTrackDL, &gTrackMtx, &gTrackVtx, racerGetByPlayer(gTrackView), updateRate);
    }
    if (viewports == 3 && levelGetType() != 66 && levelGetType() != 64 && levelGetType() != 65) {
        if (hudGetMapMode() == 0) {
            if (cullFront) {
                gSPSetGeometryMode(gTrackDL++, CULL_FRONT);
            }
            fogDraw(3);
            gDPPipeSync(gTrackDL++);
            cameraSetActive(3);
            cameraEndCutscene();
            ttCamUpdate(updateRate);
            cameraDrawView(&gTrackDL, &gTrackMtx);
            viewPlanesUpdate();
            cameraDrawFixed(&gTrackDL, &gTrackMtx);
            skyDrawColours();
            cameraLoadMatrices(&gTrackDL, &gTrackMtx);
            matrixDrawWorld(&gTrackDL, &gTrackMtx);
            gDPPipeSync(gTrackDL++);
            trackDrawView(updateRate);
            weatherSetDepth(-1, -512);
            flareCheckBlockers(cameraGet());
            flareDraw(&gTrackDL, &gTrackMtx, &gTrackVtx, cameraGet());
            fontSelect(0);
            if (osTvType == 0) {
                x = 166;
                y = 138;
            } else {
                x = 170;
                y = 125;
            }
            fontDrawAt(&gTrackDL, x, y, "TT CAM", 0);
        } else {
            cameraSetActive(3);
            ttCamUpdate(updateRate);
        }
    }
    cameraDrawFullScreen(&gTrackDL);
    gDPPipeSync(gTrackDL++);
    gMoveWd(gTrackDL++, G_MW_BILLBOARD, 0, 0);
    gTrackBuffer = 1 - gTrackBuffer;
    *dList = gTrackDL;
    *mtx = gTrackMtx;
    *vtx = gTrackVtx;
    *tri = gTrackTri;
}
