/* trackselect.c: the choice of a track. The tracks lie on a grid of windows, a row for each world,
 * and the screen scrolls from one to the next; the level under the cursor runs inside its window.
 * What follows once a track is taken is in tracksetup.c.
 */
#include "menuselect.h"

void menuSpritesLoad(s16 *sprites);

#define GEOMETRY_CULL_FRONT 0x1000

#define PANELS 9                        /* the windows round the cursor: three rows of three */
#define COLUMN_WIDTH 320

#define SHOWN_NOT 0
#define SHOWN_OPEN 1
#define SHOWN_WON 2                     /* with the other frame */

#define ARROW_UP 1
#define ARROW_RIGHT 2
#define ARROW_DOWN 4
#define ARROW_LEFT 8

#define BACK_VERTICES 80
#define BACK_TRIANGLES 40
#define BACK_DEPTH -1024
#define BACK_ROWS 42
#define BACK_ROW_HEIGHT (gScreenHeight >> 3)
#define TRIANGLE_BOTH_SIDES 0x40
#define TRANSPARENT 0x8000100

#define SOUND_NOT_OPEN 106

/* One window of the grid: 16 bytes */
typedef struct TrackPanel {
    char *title;                /* 0x00  the world */
    char *name;                 /* 0x04 */
    s16 x, y;                   /* 0x08  from the middle of the screen, y up */
    u8 shown;                   /* 0x0C */
    u8 opacity;                 /* 0x0D  of its picture, 255: over the level that runs */
    u32 chosen : 1;             /* 0x0E  the level that runs is this one */
    u32 arrows : 7;
    u8 sprite;                  /* 0x0F */
} TrackPanel;

extern TrackPanel gTrackPanels[PANELS];
extern f32 gTrackScrollX;               /* where the screen is on the grid, in pixels */
extern f32 gTrackScrollY;
extern f32 gTrackScrollToX;
extern f32 gTrackScrollToY;
extern char *gTrackTitleDrawn;          /* a title is drawn once in a frame */
extern s32 gTrackBackBuffer;                /* 0 or 1: which buffers the background is built in */
extern s32 gTrackUnusedWidth;
extern s32 gTrackUnusedHeight;
extern s32 gTrackRacesBefore;
extern s32 gTrackChosen;                /* a track was just taken: its sound is due */

Vertex *gTrackBackVertices[2];
Triangle *gTrackBackTriangles[2]; /* the first is the start of the one allocation */
extern s16 gTrackBackTextures[TRACK_WORLDS][3]; /* two for each world, -1: none */
extern Texture *gTrackBackLoaded[];   /* the same, two after two */
extern u8 gTrackBackStrips[];           /* row, texture, opacity above and below, shift */
extern char *gTrackUnknownName;         /* of a track that is not open */
extern s32 gTrackSelectStartOver;                  /* start again at the first track */
extern MenuTexture gTrackFrame[];        /* a window's frame */
extern MenuTexture gTrackFrameWon[];        /* of a track that was won */
extern MenuTexture *gArrows[4];      /* the arrows */
extern s16 gTrackArrowPlaces[];                /* their places, an x and a y each */
extern s16 gTrackArrowPlacesPal[];                /* on PAL */
extern s16 gTrackSelectTextures[];                /* the textures and sprites of the grid */
extern s16 gTrackSelectSprites[];
extern s16 gTrackSetUpTextures[];                /* and of the set-up */
extern s16 gTrackSetUpSprites[];

void trackSelectFree(void);
s32 trackBackgroundDraw(Gfx **dlist, Mtx **mtx);
void trackPanelDraw(s32 x, s32 y, char *title, char *name, s32 opacity, s32 sprite, s32 chosen, MenuTexture *border, s32 arrows);
void trackPanelsDraw(s32 updateRate);
void trackSelectScroll(s32 updateRate);
void trackSelectInput(s32 updateRate);

/* @implements 0x8008E790 us trackBackgroundOn
   WHAT IT DOES: says whether the track select draws its background behind the level
   HOW: the flag
   WAITS: no
   entry: nothing; exit: 1 or 0. Nothing calls it */
s32 trackBackgroundOn(void) {
    return gTrackDrawnBehind;
}

/* @implements 0x8008E7A0 us trackSelectInit
   WHAT IT DOES: opens the track select
   HOW: loads the textures, builds the fixed parts of the background's mesh and fills the grid with
   the levels that are open: a world's first track always, the others once visited, the trophy race
   when its four tracks and its boss are beaten, the challenge with its key
   WAITS: for the textures from the ROM
   entry: the cursor's old place; exit: the grid, the level that runs in the first window */
void trackSelectInit(void) {
    s32 levels;
    s32 worlds;
    s32 count;
    s32 i;                      /* first the size of a frame's triangles */
    s32 j;                      /* and of its vertices */
    s32 x;                      /* also a column, then the bits of a world's two bosses */
    s8 *list;
    GameState *state;

    fontLoad(2);
    state = gameStateGet();
    levelGetCounts(&levels, &worlds);
    list = assetGet(TROPHY_TABLE);
    if (gTrackSelectStartOver) {
        gTrackColumn = 0;
        gTrackRow = 0;
        gTrackTimeTrial = 0;
        gTrackSecondAdventure = 0;
        gTrackSelectStartOver = 0;
    }
    gScreenWidth = videoGetSize();
    gScreenHeight = (gScreenWidth >> 16) & 0xFFFF;
    gScreenWidth &= 0xFFFF;
    gScreenHalfWidth = gScreenWidth >> 1;
    gScreenHalfHeight = gScreenHeight >> 1;
    gTrackScrollX = (f32) gTrackColumn * 320.0f;
    gTrackScrollY = (f32) gTrackRow * (f32) -gScreenHeight;
    gTrackShownColumn = -1;
    gTrackShownRow = -1;
    gTrackShownLevel = -1;
    gMenuCounter = 32;
    gMenuBlink = 0;
    gTrackScreen = TRACKS_NONE;
    trackSetScreen(TRACKS_CHOOSE);
    transitionBegin(gFadeMenuIn);
    transitionsDisable();
    backgroundSetFill(50, 105, 223);
    for (count = 0; count != TRACK_WORLDS; count++) {
        if (gTrackBackTextures[count][0] != -1) {
            menuTextureLoad(gTrackBackTextures[count][0]);
            gTrackBackLoaded[count << 1] = gMenuTextures[gTrackBackTextures[count][0]];
        } else {
            gTrackBackLoaded[count << 1] = NULL;
        }
        if (gTrackBackTextures[count][1] != -1) {
            menuTextureLoad(gTrackBackTextures[count][1]);
            gTrackBackLoaded[(count << 1) + 1] = gMenuTextures[gTrackBackTextures[count][1]];
        } else {
            gTrackBackLoaded[(count << 1) + 1] = NULL;
        }
    }
    i = BACK_TRIANGLES * sizeof(Triangle);
    j = BACK_VERTICES * sizeof(Vertex);
    gTrackBackTriangles[0] = memAllocSafe(2 * (j + i), 0xFFFF00FF);
    gTrackBackTriangles[1] = (Triangle *) ((u8 *) gTrackBackTriangles[0] + i);
    gTrackBackVertices[0] = (Vertex *) ((u8 *) gTrackBackTriangles[1] + i);
    gTrackBackVertices[1] = (Vertex *) ((u8 *) gTrackBackVertices[0] + j);
    x = -COLUMN_WIDTH / 2;
    for (i = 0; i < 2; i++) {
        for (j = 0; j < BACK_VERTICES; j++) {
            gTrackBackVertices[i][j].x = x;
            gTrackBackVertices[i][j].z = BACK_DEPTH;
            gTrackBackVertices[i][j].r = 255;
            gTrackBackVertices[i][j].g = 255;
            gTrackBackVertices[i][j].b = 255;
            x = -x;
        }
    }
    for (i = 0; i < 2; i++) {
        for (j = 0; j < BACK_TRIANGLES;) {
            gTrackBackTriangles[i][j].vi.s.flags = TRIANGLE_BOTH_SIDES;
            gTrackBackTriangles[i][j].vi.s.vi0 = 0;
            gTrackBackTriangles[i][j].vi.s.vi1 = 2;
            gTrackBackTriangles[i][j].vi.s.vi2 = 1;
            j++;
            gTrackBackTriangles[i][j].vi.s.flags = TRIANGLE_BOTH_SIDES;
            gTrackBackTriangles[i][j].vi.s.vi0 = 1;
            gTrackBackTriangles[i][j].vi.s.vi1 = 2;
            gTrackBackTriangles[i][j].vi.s.vi2 = 3;
            j++;
        }
    }
    gTrackBackBuffer = 0;
    backgroundSetDraw(trackBackgroundDraw);
    screenSetBox(0, 80, gScreenHalfHeight - (gScreenHalfHeight >> 1), 240, (gScreenHalfHeight >> 1) + gScreenHalfHeight);
    screensUpdate();
    screenTurnOn(0, 0);
    gTrackDrawnBehind = TRUE;
    menuTexturesLoad(gTrackSelectTextures);
    menuSpritesLoad(gTrackSelectSprites);
    menuSetArrowTextures();
    gTrackFrame[0].texture = gMenuTextures[8];
    gTrackFrame[1].texture = gMenuTextures[9];
    gTrackFrame[2].texture = gMenuTextures[10];
    gTrackFrameWon[0].texture = gMenuTextures[11];
    gTrackFrameWon[1].texture = gMenuTextures[12];
    gTrackFrameWon[2].texture = gMenuTextures[13];
    for (i = 0; i != TRACK_WORLDS; i++) {
        for (j = 0; j != WORLD_TRACKS; j++) {
            gTrackGrid[i][j] = -1;
            if (j == 0 && i < 4) {
                gTrackGrid[i][j] = list[i * WORLD_TRACKS + j];
            } else if (j < COLUMN_TROPHY) {
                if (list[i * WORLD_TRACKS + j] != -1 && (state->courseFlags[list[i * WORLD_TRACKS + j]] & COURSE_VISITED)) {
                    gTrackGrid[i][j] = list[i * WORLD_TRACKS + j];
                }
            } else if (j == COLUMN_TROPHY) {
                for (x = 0, count = 0; x < 4; x++) {
                    if (list[i * WORLD_TRACKS + x] != -1 && (state->courseFlags[list[i * WORLD_TRACKS + x]] & (COURSE_WON | COURSE_SILVER_COINS)) == (COURSE_WON | COURSE_SILVER_COINS)) {
                        count++;
                    }
                }
                if (count == 4 && i != 4) {
                    x = 0x82 << i;
                    if (x != (state->bosses & x)) {
                        count = 0;
                    }
                }
                if (count == 4) {
                    gTrackGrid[i][j] = list[i * WORLD_TRACKS + j];
                }
            } else if (j == COLUMN_CHALLENGE) {
                if (state->keys & (1 << (i + 1))) {
                    gTrackGrid[i][j] = list[i * WORLD_TRACKS + j];
                }
            }
            if (menuSettingBit0()) {
                gTrackGrid[i][j] = list[i * WORLD_TRACKS + j];
            }
        }
    }
    gTrackLevel = gTrackGrid[gTrackRow][gTrackColumn];
    gTrackWorld = gTrackRow + 1;
    if (gTrackLevel == -1) {
        gTrackShownLevel = gTrackGrid[0][0];
        menuChangeScene(gTrackShownLevel, -1, 1);
        gTrackWorld = 1;
        gTrackShownColumn = 0;
        gTrackShownRow = 0;
    }
    textWindowClear(WINDOW_MENU);
    menuPanelsAlloc(2);
    gTrackRaceVoice = NULL;
    gTrackTimeTrialVoice = NULL;
    gTitleVolume = 0;
    musicSetVoiceLimit(24);
    musicLockVoiceLimit();
    musicPlay(TUNE_TRACKS);
    musicSetVolume(gTitleVolume);
    musicLock();
    interruptsSetGuard(TRUE);
    gIsSecondAdventure = gTrackSecondAdventure;
    gTrackRacesBefore = gTrackRaces;
}

/* @implements 0x8008F00C us trackSetScreen
   WHAT IT DOES: goes to another part of the track select
   HOW: frees what the set-up had loaded; loads its textures and gives everybody the level's own
   vehicle when it is entered
   WAITS: for the textures from the ROM
   entry: a TRACKS_ number; exit: gTrackScreen, gMenuDelay 0 */
void trackSetScreen(s32 screen) {
    s32 i;
    s32 vehicle;

    switch (gTrackScreen) {
        case TRACKS_NONE:
        case TRACKS_CHOOSE:
            break;
        case TRACKS_SET_UP:
            menuTexturesFree(gTrackSetUpTextures);
            break;
    }
    gTrackScreen = screen;
    if (gTrackScreen >= 0 && gTrackScreen < 2) {
        switch (gTrackScreen) {
            case TRACKS_CHOOSE:
                gTrackScrollToX = gTrackScrollX;
                gTrackScrollToY = gTrackScrollY;
                break;
            case TRACKS_SET_UP:
                vehicle = levelGetVehicle(gTrackLevel);
                for (i = 0; i < gMenuControllers; i++) {
                    gTrackReady[i] = FALSE;
                    gTrackVehicles[i] = vehicle;
                }
                gPlayersReady = 0;
                gTrackVoiceTimer = 1;
                menuTexturesLoad(gTrackSetUpTextures);
                menuSpritesLoad(gTrackSetUpSprites);
                menuSetPairTextures();
                gTimeTrialOnPicture[0].texture = gMenuTextures[36];
                gTimeTrialOnPicture[1].texture = gMenuTextures[37];
                gTimeTrialOffPicture[0].texture = gMenuTextures[38];
                gTimeTrialOffPicture[1].texture = gMenuTextures[39];
                gCarSignChosen[0].texture = gMenuTextures[31];
                gCarSign[0].texture = gMenuTextures[30];
                gHovercraftSignChosen[0].texture = gMenuTextures[33];
                gHovercraftSign[0].texture = gMenuTextures[32];
                gPlaneSignChosen[0].texture = gMenuTextures[35];
                gPlaneSign[0].texture = gMenuTextures[34];
                gTimeTrialOnSignChosen[0].texture = gMenuTextures[40];
                gTimeTrialOffSignChosen[0].texture = gMenuTextures[42];
                gTimeTrialOnSign[0].texture = gMenuTextures[41];
                gTimeTrialOffSign[0].texture = gMenuTextures[43];
                gPlayerSign1[0].texture = gMenuTextures[44];
                gPlayerSign2[0].texture = gMenuTextures[45];
                gPlayerSign3[0].texture = gMenuTextures[46];
                gPlayerSign4[0].texture = gMenuTextures[47];
                gVehicleSign[0].texture = gMenuTextures[48];
                gTimeTrialSign[0].texture = gMenuTextures[49];
                gStaffTimeSign[0].texture = gMenuTextures[94];
                break;
        }
    }
    gMenuDelay = 0;
}

/* @implements 0x8008F234 us trackSelectLoop
   WHAT IT DOES: runs the track select for one frame
   HOW: the grid or the set-up by gTrackScreen; the music comes in by two steps a frame
   WAITS: no
   entry: frames passed; exit: how many players when a race starts, 0 otherwise */
s32 trackSelectLoop(s32 updateRate) {
    s32 i;                      /* first the cutscene, then a racer */
    GameState *state;

    state = gameStateGet();
    gMenuBlink = (gMenuBlink + updateRate) & 0x3F;
    if (!sceneLoadPending() && gMenuDelay != 0) {
        if (gMenuDelay < 0) {
            gMenuDelay -= updateRate;
        } else {
            gMenuDelay += updateRate;
        }
    }
    menuReadControllers();
    gSPClearGeometryMode(gMenuDlist++, GEOMETRY_CULL_FRONT);
    switch (gTrackScreen) {
        case TRACKS_CHOOSE:
            trackPanelsDraw(updateRate);
            trackSelectScroll(updateRate);
            trackSelectInput(updateRate);
            break;
        case TRACKS_SET_UP:
            trackSetUpVoice(updateRate);
            trackSetUpDraw(updateRate);
            trackSetUpInput(updateRate);
            break;
    }
    if (gTitleVolume < 0) {
        musicSetVolume(0);
    } else {
        gTitleVolume += updateRate * 2;
        if (gTitleVolume > 80) {
            gTitleVolume = 80;
        }
        musicSetVolume(gTitleVolume);
    }
    if (gTrackScreen < 0) {
        trackSelectFree();
        gMenuNextLevelSet = 0;
        if (gMenuControllers > 2 || (gMenuControllers == 2 && !(gCodesOn & CODE_TWO_PLAYER_ADVENTURE))) {
            i = 0;
            if (menuCodeBit1()) {
                i = 1;
            }
            if (menuCodeBit0()) {
                i ^= 3;
            }
            menuChangeScene(LEVEL_CHARACTER_SELECT, -1, i);
            gameSetKind(0, NULL);
            menuOpen(MENU_CHARACTER_SELECT);
            return 0;
        }
        menuChangeScene(LEVEL_GAME_SELECT, -1, 0);
        menuOpen(MENU_GAME_SELECT);
        return 0;
    }
    if (gTrackScreen >= TRACKS_DONE) {
        trackSelectFree();
        if (gTrackRacesBefore != gTrackRaces) {
            for (i = 0; i < MAX_RACERS; i++) {
                state->racers[i].startPosition = i;
            }
        }
        if (gTrackColumn != COLUMN_TROPHY) {
            gMenuNextLevelSet = 1;
            return gMenuControllers;
        }
        gTrophyWorld = gTrackRow + 1;
        gTrophyFromLobby = 0;
        gTrophyRound = 0;
        menuOpen(MENU_TROPHY_ROUND);
        return 0;
    }
    gMenuIgnoreInput = FALSE;
    return 0;
}

/* @implements 0x8008F534 us trackSelectFree
   WHAT IT DOES: closes the track select
   HOW: frees the background's mesh at once, the textures and the font
   WAITS: no
   entry: nothing; exit: nothing */
void trackSelectFree(void) {
    s32 i;

    screenTurnOff(0, 0);
    menuTexturesFree(gTrackSelectTextures);
    memSetFreeDelay(0);
    memFree(gTrackBackTriangles[0]);
    memSetFreeDelay(2);
    for (i = 0; i < TRACK_WORLDS; i++) {
        if (gTrackBackTextures[i][0] != -1) {
            menuTextureFree(gTrackBackTextures[i][0]);
        }
        if (gTrackBackTextures[i][1] != -1) {
            menuTextureFree(gTrackBackTextures[i][1]);
        }
    }
    fontFree(2);
    menuPanelsFree();
    musicUnlock();
    musicUnlockVoiceLimit();
    musicStop();
    interruptsSetGuard(FALSE);
}

/* @implements 0x8008F618 us trackBackgroundDraw
   WHAT IT DOES: draws the scenery behind the windows, which changes from world to world
   HOW: strips an eighth of the screen high, from the table, for the rows that are visible; two
   strips on the same row lie over each other, faded by their vertices' opacity. A first strip
   without a texture would leave its coordinates unset, as in the ROM
   WAITS: no
   entry: the lists; exit: 1 when it is past the last row and nothing is drawn */
s32 trackBackgroundDraw(Gfx **dlist, Mtx **mtx) {
    s32 x;
    s32 y;
    s32 u;
    s32 v;
    s32 row;
    s32 i;                      /* place in the table: row, texture, opacity above and below, shift */
    s32 top;
    s32 textured;
    s32 opacity;
    s32 count = 0;
    u8 *strip;                  /* not used: the frame has its word */
    Texture *texture;
    Vertex *firstVertex;
    Vertex *vertices;
    Triangle *firstTriangle;
    Triangle *triangles;

    screenTurnOff(0, 1);
    cameraDrawStill(dlist, mtx);
    cameraDrawFlat(dlist, mtx);
    drawReset(dlist);
    gDPPipeSync((*dlist)++);
    x = (s32) gTrackScrollX;
    y = (s32) -gTrackScrollY;
    row = y / BACK_ROW_HEIGHT;
    if (row >= BACK_ROWS) {
        return 1;
    }
    y -= row * BACK_ROW_HEIGHT;
    top = gScreenHalfHeight + y;
    gDPSetPrimColor((*dlist)++, 0, 0, 255, 255, 255, 255);
    gDPSetEnvColor((*dlist)++, 255, 255, 255, 0);
    vertices = gTrackBackVertices[gTrackBackBuffer];
    triangles = gTrackBackTriangles[gTrackBackBuffer];
    i = 0;
    while (gTrackBackStrips[i] < row) {
        i += 5;
    }
    while (top >= -gScreenHalfHeight && gTrackBackStrips[i] < BACK_ROWS && count < 64) {
        row = gTrackBackStrips[i];
        texture = gTrackBackLoaded[gTrackBackStrips[i + 1]];
        firstVertex = vertices;
        firstTriangle = triangles;
        vertices->y = top;
        vertices->a = gTrackBackStrips[i + 2];
        vertices++;
        vertices->y = top;
        vertices->a = gTrackBackStrips[i + 2];
        vertices++;
        opacity = gTrackBackStrips[i + 2];
        vertices->y = top - BACK_ROW_HEIGHT;
        vertices->a = gTrackBackStrips[i + 3];
        vertices++;
        vertices->y = top - BACK_ROW_HEIGHT;
        vertices->a = gTrackBackStrips[i + 3];
        vertices++;
        opacity += gTrackBackStrips[i + 3];
        i += 4;
        if (texture != NULL) {
            u = (texture->width - 1) & x;
            u <<= 5;
            u += gTrackBackStrips[i] << 5;
            i++;
            v = texture->height << 5;
        }
        triangles[0].u0 = u;
        triangles[0].v0 = 0;
        triangles[0].u1 = u;
        triangles[0].v1 = v;
        triangles[0].u2 = u + (COLUMN_WIDTH << 5);
        triangles[0].v2 = 0;
        triangles[1].u0 = u + (COLUMN_WIDTH << 5);
        triangles[1].v0 = 0;
        triangles[1].u1 = u;
        triangles[1].v1 = v;
        triangles[1].u2 = u + (COLUMN_WIDTH << 5);
        triangles[1].v2 = v;
        triangles += 2;
        if (texture != NULL) {
            textured = TRUE;
        } else {
            textured = FALSE;
        }
        if (opacity == 2 * 255) {
            opacity = 0;
        } else {
            opacity = TRANSPARENT;
        }
        textureSetFrame(dlist, texture, opacity, 0);
        gSPVertices((*dlist)++, OS_K0_TO_PHYSICAL(firstVertex), 4);
        gSPTriangles((*dlist)++, OS_K0_TO_PHYSICAL(firstTriangle), 2, textured);
        if (row != gTrackBackStrips[i]) {
            top -= BACK_ROW_HEIGHT;
        }
        count += 4;
    }
    screenTurnOn(0, 1);
    return 0;
}

/* @implements 0x8008FA54 us trackPanelDraw
   WHAT IT DOES: draws one window of the grid with its names, frame, picture and arrows
   HOW: the frame twice, once with flag 4096; the chosen window's frame has the size of the level's
   view, which grows when it is taken
   WAITS: no
   entry: its middle from the screen's; the names; a sprite's number; the frame's textures; ARROW_
   bits; exit: gMenuDlist */
void trackPanelDraw(s32 x, s32 y, char *title, char *name, s32 opacity, s32 sprite, s32 chosen, MenuTexture *border, s32 arrows) {
    s32 i;
    s32 textOpacity;
    s32 screenX;
    s32 screenY;
    s32 textY;
    s32 left;
    s32 top;
    s32 right;
    s32 bottom;
    f32 scaleX;
    f32 scaleY;
    s16 *places;
    char *lastWorld;

    textY = 0;
    screenX = x + 160;
    screenY = gScreenHalfHeight - y;
    if (osTvType == OS_TV_PAL) {
        textY = 12;
    }
    fontSelect(2);
    fontSetBackColour(0, 0, 0, 0);
    if (gMenuDelay > 0) {
        textOpacity = 255 - gMenuDelay * 16;
        if (textOpacity < 0) {
            textOpacity = 0;
        }
    } else {
        textOpacity = 255;
    }
    if (title != gTrackTitleDrawn) {
        lastWorld = levelGetName(levelGetHub(3));
        if (title == lastWorld) {
            fontSetTight(TRUE);
        }
        fontSetColour(0, 0, 0, 255, textOpacity / 2);
        fontDrawAt(&gMenuDlist, 161, screenY - textY - 85, title, ALIGN_CENTRE);
        fontSetColour(255, 255, 255, 0, textOpacity);
        fontDrawAt(&gMenuDlist, 160, screenY - textY - 88, title, ALIGN_CENTRE);
        gTrackTitleDrawn = title;
        fontSetTight(FALSE);
    }
    fontSetColour(255, 255, 255, 0, textOpacity);
    fontDrawAt(&gMenuDlist, screenX, textY + screenY + 88, name, ALIGN_CENTRE);
    if (opacity > 0 && screenY - (gScreenHeight >> 2) < gScreenHeight && (gScreenHeight >> 2) + screenY > 0) {
        scaleX = 1.25f;
        scaleY = 1.25f;
        if (osTvType == OS_TV_PAL) {
            scaleY = scaleX * 1.1;
        }
        if (chosen) {
            screenGetBox(0, &left, &top, &right, &bottom);
            scaleX = (right - left) / 128.0f;
            scaleY = (bottom - top) / 96.0f;
        } else {
            left = screenX - 80;
            right = screenX + 80;
        }
        if (left < COLUMN_WIDTH && screenX > 0) {
            texturesDrawScaled(&gMenuDlist, border, screenX, screenY, scaleX, scaleY, (opacity & 0xFF) | ~0xFF, 4096);
        }
        if (screenX < COLUMN_WIDTH && right > 0) {
            texturesDrawScaled(&gMenuDlist, border, screenX, screenY, scaleX, scaleY, (opacity & 0xFF) | ~0xFF, 0);
        }
        drawReset(&gMenuDlist);
    }
    gMenuSprites[sprite].trans.x = x;
    gMenuSprites[sprite].trans.y = y;
    if (osTvType == OS_TV_PAL) {
        gMenuModelStretch = 1.2f;
        places = gTrackArrowPlacesPal;
    } else {
        places = gTrackArrowPlaces;
    }
    menuSpriteDraw(sprite);
    gMenuModelStretch = 1.0f;
    for (i = 0; i != 4; i++) {
        if (arrows & (1 << i)) {
            texturesDraw(&gMenuDlist, gArrows[i], places[i << 1] + screenX + 1, places[(i << 1) + 1] + screenY + 1, 0, 0, 0, 128);
            texturesDraw(&gMenuDlist, gArrows[i], places[i << 1] + screenX - 1, places[(i << 1) + 1] + screenY - 1, 255, 255, 255, 255);
        }
    }
    drawReset(&gMenuDlist);
}

/* @implements 0x8008FF1C us trackPanelsDraw
   WHAT IT DOES: draws the windows round the one the screen is on
   HOW: fills an entry for each of nine, then draws those inside the grid; a track that is not open
   shows gTrackUnknownName. The fifth row exists once its trophy race column does
   WAITS: no
   entry: frames passed; exit: gMenuDlist, the background's other buffer */
void trackPanelsDraw(s32 updateRate) {
    s32 j;
    s32 i;
    s32 row;
    s32 column;
    s32 firstColumn;
    s32 firstRow;
    s32 k;                      /* the entry in gTrackPanels */
    s32 rows;
    s8 *list;
    GameState *state;

    state = gameStateGet();
    list = assetGet(TROPHY_TABLE);
    if (gMenuDelay > -23 && gMenuDelay < 23) {
        if (gTrackGrid[4][0] == -1) {
            rows = 3;
        } else {
            rows = 4;
        }
        firstColumn = (s32) (gTrackScrollX / 320.0f);
        firstRow = (s32) (gTrackScrollY / (f32) -gScreenHeight);
        for (j = -1, k = 0; j < 2; j++) {
            row = firstRow + j;
            for (i = -1; i != 2; i++) {
                column = firstColumn + i;
                if (row < 0 || row > rows || column < 0 || column >= WORLD_TRACKS) {
                    gTrackPanels[k].shown = SHOWN_NOT;
                } else {
                    gTrackPanels[k].shown = SHOWN_OPEN;
                    gTrackPanels[k].title = levelGetName(levelGetHub(row + 1));
                    if (gTrackGrid[row][column] != -1) {
                        gTrackPanels[k].name = levelGetName(list[row * WORLD_TRACKS + column]);
                        if (column == COLUMN_TROPHY) {
                            if (((state->trophies >> (row * 2)) & 3) == 3) {
                                gTrackPanels[k].shown = SHOWN_WON;
                            }
                        } else if (state->courseFlags[list[row * WORLD_TRACKS + column]] & COURSE_WON) {
                            gTrackPanels[k].shown = SHOWN_WON;
                        }
                    } else {
                        gTrackPanels[k].name = gTrackUnknownName;
                    }
                    gTrackPanels[k].x = (s32) ((f32) (column * COLUMN_WIDTH) - gTrackScrollX);
                    gTrackPanels[k].y = (s32) ((f32) (-row * gScreenHeight) - gTrackScrollY);
                    gTrackPanels[k].opacity = 255;
                    if (column == gTrackShownColumn && row == gTrackShownRow) {
                        gTrackPanels[k].chosen = TRUE;
                        if (gMenuCounter < 32) {
                            gTrackPanels[k].opacity = gMenuCounter * 8;
                        }
                    } else {
                        gTrackPanels[k].chosen = FALSE;
                    }
                    gTrackPanels[k].arrows = 0;
                    if (gMenuDelay == 0) {
                        if (row > 0) {
                            gTrackPanels[k].arrows |= ARROW_UP;
                        }
                        if (column < COLUMN_CHALLENGE) {
                            gTrackPanels[k].arrows |= ARROW_RIGHT;
                        }
                        if (row < rows) {
                            gTrackPanels[k].arrows |= ARROW_DOWN;
                        }
                        if (column > 0) {
                            gTrackPanels[k].arrows |= ARROW_LEFT;
                        }
                        if (column == COLUMN_TROPHY && row == 4) {
                            gTrackPanels[k].arrows &= ~ARROW_RIGHT;
                        }
                        if (column == COLUMN_CHALLENGE && row == 3) {
                            gTrackPanels[k].arrows &= ~ARROW_DOWN;
                        }
                    }
                    if (column == COLUMN_TROPHY) {
                        gTrackPanels[k].sprite = SPRITE_TROPHY;
                    } else if (column == COLUMN_CHALLENGE) {
                        gTrackPanels[k].sprite = SPRITE_CHALLENGE;
                    } else {
                        gTrackPanels[k].sprite = SPRITE_TRACK;
                    }
                }
                k++;
            }
        }
        screenTurnOff(0, 1);
        menuSetCamera();
        cameraDrawFlat(&gMenuDlist, &gMenuMtx);
        drawReset(&gMenuDlist);
        gDPPipeSync(gMenuDlist++);
        gTrackUnusedWidth = 64;
        gTrackUnusedHeight = 32;
        gTrackTitleDrawn = NULL;
        for (j = 0; j < PANELS; j++) {
            if (gTrackPanels[j].shown) {
                trackPanelDraw(gTrackPanels[j].x, gTrackPanels[j].y, gTrackPanels[j].title, gTrackPanels[j].name,
                               gTrackPanels[j].opacity, gTrackPanels[j].sprite, gTrackPanels[j].chosen,
                               (gTrackPanels[j].shown == SHOWN_OPEN) ? gTrackFrame : gTrackFrameWon, gTrackPanels[j].arrows);
            }
        }
        gTrackBackBuffer = 1 - gTrackBackBuffer;
    }
}

/* @implements 0x800904E8 us trackSelectScroll
   WHAT IT DOES: moves the grid towards the chosen track and starts its level in the window
   HOW: a tenth of the way each frame; the level is asked for once the last picture covers the window
   WAITS: no
   entry: frames passed; exit: the scroll, the level's view placed over its window */
void trackSelectScroll(s32 updateRate) {
    s32 left;
    s32 top;
    s32 right;
    s32 bottom;
    s32 i;

    sceneLoadTick();
    for (i = 0; i < updateRate; i++) {
        gTrackScrollX += (gTrackScrollToX - gTrackScrollX) * 0.1;
        gTrackScrollY += (gTrackScrollToY - gTrackScrollY) * 0.1;
    }
    if (gMenuCounter == 32 && !sceneLoadPending()) {
        if (gTrackLevel == gTrackShownLevel) {
            gTrackShownColumn = gTrackColumn;
            gTrackShownRow = gTrackRow;
        } else if (gTrackLevel != gTrackShownLevel && gTrackLevel != -1) {
            if (sceneLoadStart(gTrackLevel, 1)) {
                gTrackShownLevel = gTrackLevel;
                gTrackShownColumn = gTrackColumn;
                gTrackShownRow = gTrackRow;
                gameSetVehicle(levelGetVehicle(gTrackLevel));
            }
        }
    }
    left = (s32) ((f32) (gTrackShownColumn * COLUMN_WIDTH) - gTrackScrollX + 160.0f - 80.0f);
    top = (s32) ((f32) gScreenHalfHeight - ((f32) (gTrackShownRow * -gScreenHeight) - gTrackScrollY) - (f32) (gScreenHeight >> 2));
    right = left + 160;
    bottom = top + gScreenHalfHeight;
    screenSetBox(0, left, top, right, bottom);
    screenGetScissor(0, &left, &top, &right, &bottom);
    screenTurnOn(0, 0);
}

/* @implements 0x80090918 us trackSelectInput
   WHAT IT DOES: moves the cursor over the grid and takes a track
   HOW: gMenuDelay runs up once a track is taken, but not before the scrolling is done; the view then
   grows to the whole screen in 20 frames
   WAITS: no
   entry: frames passed; exit: the cursor, gTrackLevel, gMenuDelay, the next part of the screen */
void trackSelectInput(s32 updateRate) {
    s32 x;
    s32 y;
    s32 step;
    s32 top;
    s32 bottom;
    s32 rows;
    s32 oldColumn;
    s32 oldRow;
    s32 delay;
    f32 scale;

    delay = gMenuDelay;
    if (gMenuDelay > 0) {
        if (gTrackScrollToX - gTrackScrollX > 4.0f || gTrackScrollToX - gTrackScrollX < -4.0f ||
            gTrackScrollToY - gTrackScrollY > 4.0f || gTrackScrollToY - gTrackScrollY < -4.0f) {
            gMenuDelay = 1;
        } else if (gTrackChosen) {
            soundPlay(SOUND_SELECT, NULL);
            gTrackChosen = FALSE;
        }
        step = gMenuDelay - 1;
        if (step > 20) {
            step = 20;
        }
        x = 160;
        y = gScreenHalfHeight;
        if (step < 20) {
            x = (s32) ((f32) x + (gTrackScrollToX - gTrackScrollX));
            y = (s32) ((f32) y - (gTrackScrollToY - gTrackScrollY));
        }
        top = y - (step + 20) * gScreenHalfHeight / 40;
        bottom = (step + 20) * gScreenHalfHeight / 40 + y;
        screenSetBox(0, x - step * 4 - 80, top, step * 4 + x + 80, bottom);
        scale = 1.0f;
        scale += step / 20.0f;
        gMenuSprites[SPRITE_TRACK].trans.scale = gMenuSpritesStart[SPRITE_TRACK].trans.scale * scale;
        gMenuSprites[SPRITE_TROPHY].trans.scale = gMenuSpritesStart[SPRITE_TROPHY].trans.scale * scale;
        gMenuSprites[SPRITE_CHALLENGE].trans.scale = gMenuSpritesStart[SPRITE_CHALLENGE].trans.scale * scale;
    }
    screenTurnOn(0, 0);
    if (!sceneLoadPending()) {
        if (gMenuDelay < 0) {
            gTitleVolume -= updateRate * 4;
        }
        if (gTrackShownColumn == gTrackColumn && gTrackShownRow == gTrackRow) {
            gMenuCounter -= updateRate;
            if (gMenuCounter < 0) {
                gMenuCounter = 0;
            }
        } else {
            gMenuCounter += updateRate;
            if (gMenuCounter > 32) {
                gMenuCounter = 32;
            }
        }
        if (gMenuDelay < -22) {
            backgroundSetDraw(NULL);
            gTrackDrawnBehind = FALSE;
        }
        if (gMenuDelay > 30) {
            if (menuSettingBit0() && gTrackColumn != COLUMN_CHALLENGE) {
                gMenuStage = -1;
            } else {
                gMenuStage = 0;
            }
            trackSetScreen(TRACKS_SET_UP);
        } else if (gMenuDelay < -30) {
            transitionsEnable();
            screenTurnOff(0, 0);
            trackSetScreen(TRACKS_NONE);
        }
    }
    if (delay == 0) {
        if (gTrackGrid[4][0] == -1) {
            rows = 3;
        } else {
            rows = 4;
        }
        if (gMenuButtons[ALL_PLAYERS] & BUTTONS_ACCEPT) {
            if (gTrackLevel != -1) {
                gMenuDelay = 1;
                gMenuNextLevel = gTrackLevel;
                gTrackChosen = TRUE;
            } else {
                soundPlay(SOUND_NOT_OPEN, NULL);
            }
        } else if (gMenuButtons[ALL_PLAYERS] & CONT_B) {
            transitionsEnable();
            transitionBegin(gFadeMenuOut);
            transitionsDisable();
            gMenuDelay = -1;
        } else {
            oldColumn = gTrackColumn;
            oldRow = gTrackRow;
            if (gMenuStickNewX[ALL_PLAYERS] < 0 && gTrackColumn > 0) {
                gTrackColumn--;
            }
            if (gMenuStickNewX[ALL_PLAYERS] > 0 && gTrackColumn < COLUMN_CHALLENGE) {
                gTrackColumn++;
            }
            if (gTrackRow == 4 && gTrackColumn == COLUMN_CHALLENGE) {
                gTrackColumn = COLUMN_TROPHY;
            }
            if (gMenuStickNewX[ALL_PLAYERS] == 0) {
                if (gMenuStickNewY[ALL_PLAYERS] < 0 && gTrackRow < rows) {
                    gTrackRow++;
                }
                if (gMenuStickNewY[ALL_PLAYERS] > 0 && gTrackRow > 0) {
                    gTrackRow--;
                }
                if (gTrackColumn == COLUMN_CHALLENGE && gTrackRow == 4) {
                    gTrackRow = 3;
                }
            }
            if (oldColumn != gTrackColumn || oldRow != gTrackRow) {
                soundPlay(SOUND_MOVE, NULL);
                gTrackLevel = gTrackGrid[gTrackRow][gTrackColumn];
                gTrackWorld = gTrackRow + 1;
                gTrackScrollToX = (f32) (gTrackColumn * COLUMN_WIDTH);
                gTrackScrollToY = (f32) -(gTrackRow * gScreenHeight);
            }
        }
    }
}
