/* trackdraw.c: sets a level up and draws a tick of it, one viewport after another. */
#include "level.h"
#include "netrace.h"

#define CULL_FRONT 0x1000
#define TT_VIEW 3                       /* the camera beside the track, with three players */
#define VOID_VIEWS 4                    /* the three players' and that one */

/* what trackDraw draws itself, by its keys: the owner is gLevelModel's place, the view times 256 is added */
#define KEY_VIEW 1                      /* the fog's colour, the view's part of the screen, its matrix */
#define KEY_SKY 2
#define KEY_WORLD 3
#define KEY_NAME 4                      /* the text on the fourth view */
#define KEY_WEATHER 5                   /* for what has no key of its own of these three */
#define KEY_FLARE 6
#define KEY_DISPLAY 7
#define KEY_SCREEN 8                    /* the whole window again */

extern Transition gFadeLevelIn;         /* two screen transitions */
extern Transition gIrisLevelIn;
extern Gfx *gTrackDL;
extern Mtx *gTrackMtx;
extern Vertex *gTrackVtx;
extern Triangle *gTrackTri;
extern s32 gTrackView;
extern s32 gBlockIsNear;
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
extern s32 gSkyFrame;
extern u32 gSkyFrameFlags;
extern s32 gViewportLayout;
extern s32 gWaveBlockCount;

/* trackSetViewportLayout
   WHAT IT DOES: sets for how many players the screen is cut
   HOW: one store
   entry: 0 to 3; exit: 0 */
s32 trackSetViewportLayout(s32 layout) {
    gViewportLayout = layout;
    return 0;
}

/* trackInit
   WHAT IT DOES: loads a level: its model, waves, sky, objects, and the buffers its drawing needs
   HOW: waves move only for one player; the void's walls are made when the header asks for them
   entry: the model, the sky's object, players, vehicle, entrance, two object maps; exit: nothing */
void trackInit(s32 modelId, s32 skyId, s32 layout, s32 vehicle, s32 entrance, s32 mapId, s32 secondMapId) {
    s32 i;
    s32 views;

    views = netRaceViews(layout);
    gTrackHeader = levelGetHeader();
    gBlockEdgePlanesOff = 0;
    gTTCamRacer = 0;
    gTTCamNode = 0;
    gTTCamTurnTime = 0;
    if (gTrackHeader->raceType == 6 || gTrackHeader->raceType == 7) {
        gBlockEdgePlanesOff = 1;
    }
    trackLoadLevel(modelId);
    gWaveBlockCount = 0;
    if (views < 2) {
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
        i = views + 1;
    }
    if (gWaveBlockCount) {
        wavesInit(gLevelModel, gTrackHeader, i);
    }
    cameraSetLayout(views);
    skyCreate(skyId);
    gSkyFrame = 0;
    gSkyFrameFlags = 0x10000;
    objectsSetNew();
    objectMapLoad(secondMapId, 0);
    objectMapLoad(mapId, 1);
    gViewportLayout = views;
    racersSpawn(vehicle, entrance, layout);
    boostsInit();
    if (modelId == 0 && entrance == 0) {
        transitionBegin(&gIrisLevelIn);
    } else {
        transitionBegin(&gFadeLevelIn);
    }
    cameraSetLayout(gViewportLayout);
    cameraMarkCut(-1);
    gTrackBatchFlags = 0;
    shadowsAlloc();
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
        voidAlloc(VOID_VIEWS);
    }
}

/* trackKey
   WHAT IT DOES: says that what follows belongs to one part of the drawing in this view
   HOW: a key; what has one of its own (blocks, water, objects) writes it itself
   entry: the part, a KEY_ number; exit: gTrackDL moved on */
static void trackKey(s32 part) {
    gxKey(gTrackDL++, &gLevelModel, 0, gTrackView << 8 | part);
}

/* trackAdvance
   WHAT IT DOES: moves on what goes by itself in a level: water, colours, sky, fog, textures
   HOW: a race over the network calls it with each tick, which may be run more often than it is drawn;
   else trackDraw does
   entry: the viewports, retraces passed; exit: nothing */
void trackAdvance(s32 viewports, s32 tickRate) {
    s32 i;

    if (gWaveBlockCount) {
        wavesUpdate(tickRate);
    }
    for (i = 0; i < 7; i++) {
        if (gTrackHeader->colourCycles[i] != NULL) {
            colourCycleUpdate(gTrackHeader->colourCycles[i], tickRate);
        }
    }
    if (gTrackHeader->lightCycle != NULL) {
        lightCycleUpdate(gTrackHeader->lightCycle, tickRate);
    }
    if (gTrackHeader->skyDome == -1) {
        i = (gTrackHeader->skyTexture->width << 9) - 1;
        gTrackHeader->skyU = (gTrackHeader->skyU + gTrackHeader->skyScrollU * tickRate) & i;
        i = (gTrackHeader->skyTexture->height << 9) - 1;
        gTrackHeader->skyV = (gTrackHeader->skyV + gTrackHeader->skyScrollV * tickRate) & i;
        textureAnimate(gTrackHeader->skyTexture, &gSkyFrameFlags, &gSkyFrame, tickRate);
    }
    rainFog();
    fogUpdate(viewports, tickRate);
    emittersScrollTextures(tickRate);
    if (gLevelModel->animatedTextureCount > 0) {
        trackAnimateTextures(tickRate);
    }
}

/* trackDraw
   WHAT IT DOES: draws a tick of the level: sky, blocks, objects, weather and the race's display
   HOW: once for each viewport; with three players the fourth is the camera beside the track. A view
        whose camera jumped is not blended with the tick before: cameraDrawView sees to that
   entry: where to write commands, matrices, vertices and triangles, retraces passed; exit: moved on */
void trackDraw(Gfx **dList, Mtx **mtx, Vertex **vtx, Triangle **tri, s32 updateRate) {
    s32 i;
    s32 viewports;
    s32 tickRate;
    s8 cullFront;

    gTrackDL = *dList;
    gTrackMtx = *mtx;
    gTrackVtx = *vtx;
    gTrackTri = *tri;
    gSkyObjectOn = 1;
    gShadowsOff = 0;
    gBlockIsNear = 0;
    viewports = cameraSetLayout(gViewportLayout);
    if (gameIsPaused()) {
        tickRate = 0;
    } else {
        tickRate = updateRate;
    }
    if (!netRaceIsShowing()) {
        trackAdvance(viewports, tickRate);
    }
    shadowsUpdate(2, 2, updateRate);
    gTrackDrawsBlocks = 1;
    if (gTrackHeader->raceType == 7) {
        gTrackDrawsBlocks = 0;
        gTrackBatchFlags = 1;
    }
    if (gTrackHeader->raceType == 6 || gTrackHeader->smoothEdges) {
        gTrackBatchFlags = 1;
    }
    cullFront = 0;
    if (menuActiveCodes() & 4) {
        cullFront = 1;
    }
    drawReset(&gTrackDL);
    gSPBillboard(gTrackDL++, 0);
    gSPClearGeometryMode(gTrackDL++, CULL_FRONT);
    gDPSetBlendColor(gTrackDL++, 0, 0, 0, 100);
    gDPSetPrimColor(gTrackDL++, 0, 0, 255, 255, 255, 255);
    gDPSetEnvColor(gTrackDL++, 255, 255, 255, 0);
    if (netRaceIsShowing()) {
        rainFog();
    }
    for (gTrackView = 0; gTrackView < viewports; gTrackView++) {
        if (gTrackView == 0 && sharedTurnShowsSecond() && viewports == 1) {
            gTrackView = 1;
        }
        if (cullFront) {
            gSPSetGeometryMode(gTrackDL++, CULL_FRONT);
        }
        trackKey(KEY_VIEW);
        fogDraw(gTrackView);
        cameraSetActive(gTrackView);
        cameraDrawView(&gTrackDL, &gTrackMtx);
        viewPlanesUpdate();
        trackKey(KEY_SKY);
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
            trackKey(KEY_WORLD);
            matrixDrawWorld(&gTrackDL, &gTrackMtx);
        }
        trackDrawView(updateRate);
        weatherSetDepth(-1, -512);
        trackKey(KEY_WEATHER);
        if (gTrackHeader->weatherOn > 0 && viewports < 2) {
            weatherUpdate(&gTrackDL, &gTrackMtx, &gTrackVtx, &gTrackTri, tickRate);
        }
        flareCheckBlockers(cameraGet());
        trackKey(KEY_FLARE);
        flareDraw(&gTrackDL, &gTrackMtx, &gTrackVtx, cameraGet());
        trackKey(KEY_DISPLAY);
        hudDrawView(&gTrackDL, &gTrackMtx, &gTrackVtx, racerGetByPlayer(gTrackView), updateRate);
    }
    if (viewports == 3 && levelGetType() != 66 && levelGetType() != 64 && levelGetType() != 65) {
        if (hudGetMapMode() == 0) {
            if (cullFront) {
                gSPSetGeometryMode(gTrackDL++, CULL_FRONT);
            }
            trackKey(KEY_VIEW);
            fogDraw(TT_VIEW);
            cameraSetActive(TT_VIEW);
            cameraEndCutscene();
            if (ttCamUpdate(updateRate)) {
                cameraMarkCut(TT_VIEW);
            }
            cameraDrawView(&gTrackDL, &gTrackMtx);
            viewPlanesUpdate();
            trackKey(KEY_SKY);
            cameraDrawFixed(&gTrackDL, &gTrackMtx);
            skyDrawColours();
            cameraLoadMatrices(&gTrackDL, &gTrackMtx);
            trackKey(KEY_WORLD);
            matrixDrawWorld(&gTrackDL, &gTrackMtx);
            trackDrawView(updateRate);
            weatherSetDepth(-1, -512);
            flareCheckBlockers(cameraGet());
            trackKey(KEY_FLARE);
            flareDraw(&gTrackDL, &gTrackMtx, &gTrackVtx, cameraGet());
            fontSelect(0);
            trackKey(KEY_NAME);
            fontDrawAt(&gTrackDL, 170, 125, "TT CAM", 0);
        } else {
            cameraSetActive(TT_VIEW);
            if (ttCamUpdate(updateRate)) {
                cameraMarkCut(TT_VIEW);
            }
        }
    }
    gTrackView = 0;
    trackKey(KEY_SCREEN);
    cameraDrawFullScreen(&gTrackDL);
    gSPBillboard(gTrackDL++, 0);
    gTrackBuffer = 1 - gTrackBuffer;
    *dList = gTrackDL;
    *mtx = gTrackMtx;
    *vtx = gTrackVtx;
    *tri = gTrackTri;
}
