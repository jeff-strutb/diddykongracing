/* trackselect.c: the choice of a track. The tracks lie on a grid of windows, a row for each world,
 * and the screen scrolls from one to the next; the level under the cursor runs inside its window.
 * What follows once a track is taken is in tracksetup.c.
 */
#include "menuselect.h"
#include "assets.h"
#include <stdlib.h>
#include "dkr_touch.h"

#define GEOMETRY_CULL_FRONT 0x1000

#define PANELS (TRACK_ROWS * WORLD_TRACKS)
#define COLUMN_WIDTH 320

#define SHOWN_NOT 0
#define SHOWN_OPEN 1
#define SHOWN_WON 2                     /* with the other frame */

#define ARROW_UP 1
#define ARROW_RIGHT 2
#define ARROW_DOWN 4
#define ARROW_LEFT 8
#define THING_ARROWS 100                /* to dkr_touch.h: the arrows; a window is its key */

#define BACK_QUADS 1024                 /* four vertices and two triangles each */
#define BACK_VERTICES (BACK_QUADS * 4)
#define BACK_TRIANGLES (BACK_QUADS * 2)
#define BACK_DEPTH -1024
#define BACK_ROWS 42
#define BACK_PATTERN 4                  /* rows after which the first and last strips come again */
#define BACK_ROW_HEIGHT (gScreenHeight >> 3)
#define TRIANGLE_BOTH_SIDES 0x40
#define TRANSPARENT 0x8000100

#define VIEW_STEPS 20                   /* in which the level's window grows to the whole screen */

#define KEY_PANELS MENU_KEY_OWN         /* one for each window of the grid */
#define KEY_TITLES (MENU_KEY_OWN + 0x40)        /* one for each row */
#define KEY_LOCKS (MENU_KEY_OWN + 0x80)         /* one for each window */
#define KEY_BACK (MENU_KEY_OWN + 0x1000)

#define SOUND_NOT_OPEN 106

/* what is written over a track of the DS cartridge that is not open, from the window's middle */
#define LOCK_WIDTH 73
#define LOCK_HEIGHT 53
#define LOCK_ROW 16
#define LOCK_SHADE 150                  /* how dark the picture is behind it, of 255 */
#define LOCK_FONT 1
#define LOCK_SIZE 1.25f

/* One window of the grid */
typedef struct TrackPanel {
    char *title;                /* the world */
    char *name;
    s16 x, y;                   /* from the middle of the screen, y up */
    u8 shown;
    u8 opacity;                 /* of its picture, 255: over the level that runs */
    u8 chosen;                  /* the level that runs is this one */
    u8 arrows;
    u8 sprite;
} TrackPanel;

TrackPanel gTrackPanels[PANELS];        /* by row and column */
s16 gTrackBonus[WORLD_TRACKS];
f32 gTrackModelStretch = 1.0f;
extern f32 gTrackScrollX;               /* where the screen is on the grid, in pixels */
extern f32 gTrackScrollY;
extern f32 gTrackScrollToX;
extern f32 gTrackScrollToY;
extern char *gTrackTitleDrawn;          /* a title is drawn once in a frame */
extern s32 gTrackBackBuffer;                /* 0 or 1: which buffers the background is built in */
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
extern s16 gTrackSelectTextures[];                /* the textures and sprites of the grid */
extern s16 gTrackSelectSprites[];
extern s16 gTrackSetUpTextures[];                /* and of the set-up */
extern s16 gTrackSetUpSprites[];

/* ---- the rows: the first four are always there, the fifth once its first track is open, and below them the
 * one with the DS cartridge's tracks, when the game was built with any */

static s32 trackRowIsOpen(s32 row) {
    if (row == ROW_BONUS) {
        return gTrackBonus[0] != -1;
    }
    return row < 4 || gTrackGrid[row][0] != -1;
}

/* how many rows are above it */
static s32 trackRowPlace(s32 row) {
    return row == ROW_BONUS && !trackRowIsOpen(ROW_BONUS - 1) ? ROW_BONUS - 1 : row;
}

/* the open row after or before one, -1: none. step: 1 or -1 */
static s32 trackRowNext(s32 row, s32 step) {
    for (row += step; row >= 0 && row < TRACK_ROWS; row += step) {
        if (trackRowIsOpen(row)) {
            return row;
        }
    }
    return -1;
}

static s32 trackLastColumn(s32 row) {
    s32 column;

    if (row == ROW_BONUS) {
        column = 0;
        while (column < COLUMN_TROPHY - 1 && gTrackBonus[column + 1] != -1) {
            column++;
        }
        return column;
    }
    return row == 4 ? COLUMN_TROPHY : COLUMN_CHALLENGE;     /* the fifth has no challenge */
}

static s32 trackLevelAt(s32 row, s32 column) {
    return row == ROW_BONUS ? gTrackBonus[column] : gTrackGrid[row][column];
}

static char *trackRowTitle(s32 row) {
    static char *const titles[] = { "DS TRACKS", "DS-STRECKEN", "PISTES DS", "DS TRACKS" };

    return row == ROW_BONUS ? titles[menuLanguage()] : (char *) levelGetName(levelGetHub(row + 1));
}

/* trackIsLocked: whether a window shows a track that cannot be taken yet: one of the DS cartridge whose world is not
   complete. It runs in its window as the others do */
static s32 trackIsLocked(s32 row, s32 column) {
    return row == ROW_BONUS && gTrackBonus[column] != -1 && !bonusTrackIsOpen(column);
}

static void trackBonusFind(s32 levels) {
    s32 i;
    s32 level;

    level = levelCountOwn();
    for (i = 0; i < WORLD_TRACKS; i++, level++) {
        gTrackBonus[i] = i < COLUMN_TROPHY && level < levels ? level : -1;
    }
}

/* trackViewSet: puts the level's view round a middle, in the 20 steps between its window (0) and the
   whole screen (20), and gives the frame's models the size that goes with it. On its way the view is
   stretched towards the edges of the machine's window, and the frame with it (screenGetStretch) */
void trackViewSet(s32 x, s32 y, s32 step) {
    s32 halfHeight;
    f32 scale;
    f32 wide;
    f32 tall;

    halfHeight = (step + VIEW_STEPS) * gScreenHalfHeight / (2 * VIEW_STEPS);
    screenSetBox(0, x - step * 4 - 80, y - halfHeight, step * 4 + x + 80, halfHeight + y);
    screenGetStretch(0, &wide, &tall);
    scale = 1.0f;
    scale += step / 20.0f;
    scale *= wide;
    gMenuSprites[SPRITE_TRACK].trans.scale = gMenuSpritesStart[SPRITE_TRACK].trans.scale * scale;
    gMenuSprites[SPRITE_TROPHY].trans.scale = gMenuSpritesStart[SPRITE_TROPHY].trans.scale * scale;
    gMenuSprites[SPRITE_CHALLENGE].trans.scale = gMenuSpritesStart[SPRITE_CHALLENGE].trans.scale * scale;
    gTrackModelStretch = tall / wide;
}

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
   WAITS: no
   entry: the cursor's old place; exit: the grid, the level that runs in the first window */
void trackSelectInit(void) {
    s32 levels;
    s32 worlds;
    s32 count;
    s32 i;                      /* first the size of a frame's triangles */
    s32 j;                      /* and of its vertices */
    s32 x;                      /* also a column, then the bits of a world's two bosses */
    const s8 *list;
    GameState *state;

    fontLoad(2);
    state = gameStateGet();
    levelGetCounts(&levels, &worlds);
    list = assetGet(ASSET_TROPHY_LEVELS);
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
    for (i = 0; i < 2; i++) {
        for (j = 0; j < BACK_VERTICES; j++) {
            gTrackBackVertices[i][j].z = BACK_DEPTH;
            gTrackBackVertices[i][j].r = 255;
            gTrackBackVertices[i][j].g = 255;
            gTrackBackVertices[i][j].b = 255;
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
            if (netGameIsOpen()) {      /* all of them, for not all who play have them; there is no trophy race */
                gTrackGrid[i][j] = j == COLUMN_TROPHY ? -1 : list[i * WORLD_TRACKS + j];
            }
        }
    }
    trackBonusFind(levels);
    gTrackScrollY = -(trackRowPlace(gTrackRow) * gScreenHeight);
    gTrackScrollToY = gTrackScrollY;
    gTrackLevel = trackLevelAt(gTrackRow, gTrackColumn);
    gTrackModelStretch = 1.0f;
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
    musicPlay(TUNE_TRACKS);
    musicSetVolume(gTitleVolume);
    musicLock();
    gIsSecondAdventure = gTrackSecondAdventure;
    gTrackRacesBefore = gTrackRaces;
}

/* @implements 0x8008F00C us trackSetScreen
   WHAT IT DOES: goes to another part of the track select
   HOW: frees what the set-up had loaded; loads its textures and gives everybody the level's own
   vehicle when it is entered
   WAITS: no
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
   WHAT IT DOES: runs the track select for one tick
   HOW: the grid or the set-up by gTrackScreen; the music comes in by two steps a tick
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
        if (netGameIsOpen()) {
            menuChangeScene(LEVEL_GAME_SELECT, -1, 0);
            menuOpen(MENU_NETWORK);
            return 0;
        }
        if (gMenuControllers == 1 || (gMenuControllers == 2 && (gCodesOn & CODE_TWO_PLAYER_ADVENTURE))) {
            ghostForget();
        }
        selectOpen(1);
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
    musicStop();
}

/* trackSelectLeave: closes it from any of its parts at once (menuCloseOpen), with its background and the
   small view of the track */
void trackSelectLeave(void) {
    trackSetScreen(TRACKS_NONE);
    trackSelectFree();
    gTrackDrawnBehind = FALSE;
    backgroundSetDraw(NULL);
    screenSetViewport(0, 0x8000, 0x8000, 0x8000, 0x8000);
}

/* @draft 0x8008F618 us trackBackgroundDraw
   WHAT IT DOES: draws the scenery behind the windows, which changes from world to world
   HOW: strips an eighth of the screen high, from the table, for the rows that are visible; two
   strips on the same row lie over each other, faded by their vertices' opacity. A strip is made of
   pieces 320 wide that stand still on the grid, as many as the window shows; above the first row and
   below the last, which only a tall window shows, the pattern goes on
   WAITS: no
   entry: the lists; exit: the lists moved on, the level's view on */
void trackBackgroundDraw(Gfx **dlist, void *matrices) {
    Mtx **mtx = matrices;
    s32 x;
    s32 y;
    s32 u;
    s32 v;
    s32 row;
    s32 lastRow;
    s32 stripRow;               /* the row of the table it looks like */
    s32 piece;
    s32 firstPiece;
    s32 lastPiece;
    s32 layer;
    s32 i;
    s32 top;
    s32 left;
    s32 opacity;
    s32 count = 0;
    f32 wide;
    f32 tall;
    u8 *strip;
    Texture *texture;
    Vertex *vertices;
    Triangle *triangles;

    MachineView(&wide, &tall);
    menuKey((*dlist)++, MENU_KEY_REST);
    screenTurnOff(0, 1);
    cameraDrawStill(dlist, mtx);
    cameraDrawFlat(dlist, mtx);
    drawReset(dlist);
    gDPPipeSync((*dlist)++);
    x = (s32) gTrackScrollX;
    y = (s32) -gTrackScrollY;
    /* what is seen reaches half the picture's size, times the window's, up and down and to the sides */
    row = floorf((y - gScreenHalfHeight * (tall - 1.0f)) / BACK_ROW_HEIGHT);
    lastRow = floorf((y + gScreenHalfHeight * (tall + 1.0f)) / BACK_ROW_HEIGHT);
    firstPiece = floorf((x - gScreenHalfWidth * (wide - 1.0f)) / COLUMN_WIDTH);
    lastPiece = floorf((x + gScreenHalfWidth * (wide + 1.0f)) / COLUMN_WIDTH);
    gDPSetPrimColor((*dlist)++, 0, 0, 255, 255, 255, 255);
    gDPSetEnvColor((*dlist)++, 255, 255, 255, 0);
    vertices = gTrackBackVertices[gTrackBackBuffer];
    triangles = gTrackBackTriangles[gTrackBackBuffer];
    for (; row <= lastRow; row++) {
        top = gScreenHalfHeight + y - row * BACK_ROW_HEIGHT;
        stripRow = row;
        while (stripRow < 0) {
            stripRow += BACK_PATTERN;
        }
        while (stripRow >= BACK_ROWS) {
            stripRow -= BACK_PATTERN;
        }
        layer = 0;
        for (i = 0; gTrackBackStrips[i] < BACK_ROWS; i += 5) {
            if (gTrackBackStrips[i] != stripRow) {
                continue;
            }
            strip = &gTrackBackStrips[i];
            texture = gTrackBackLoaded[strip[1]];
            if (strip[2] + strip[3] == 2 * 255) {
                opacity = 0;
            } else {
                opacity = TRANSPARENT;
            }
            menuKey((*dlist)++, MENU_KEY_REST);
            textureSetFrame(dlist, texture, opacity, 0);
            for (piece = firstPiece; piece <= lastPiece && count < BACK_QUADS; piece++) {
                left = piece * COLUMN_WIDTH - x - gScreenHalfWidth;
                vertices[0].x = left;
                vertices[0].y = top;
                vertices[0].a = strip[2];
                vertices[1].x = left + COLUMN_WIDTH;
                vertices[1].y = top;
                vertices[1].a = strip[2];
                vertices[2].x = left;
                vertices[2].y = top - BACK_ROW_HEIGHT;
                vertices[2].a = strip[3];
                vertices[3].x = left + COLUMN_WIDTH;
                vertices[3].y = top - BACK_ROW_HEIGHT;
                vertices[3].a = strip[3];
                u = 0;
                v = 0;
                if (texture != NULL) {
                    u = (texture->width - 1) & (piece * COLUMN_WIDTH);
                    u <<= 5;
                    u += strip[4] << 5;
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
                menuKey((*dlist)++, KEY_BACK + (((row + 64) * 2 + layer) << 8) + piece + 128);
                gSPVertices((*dlist)++, vertices, 4);
                gSPTriangles((*dlist)++, triangles, 2, texture != NULL);
                vertices += 4;
                triangles += 2;
                count++;
            }
            layer++;
        }
    }
    menuKey((*dlist)++, MENU_KEY_REST);
    screenTurnOn(0, 1);
}

/* trackNameHidden: whether the view that grows lies where a name is written. In a window of 4:3 it hides
   them with its frame, and what comes through is as good as gone; in a taller one it grows over them sooner
   entry: the name's middle, down the screen; exit: TRUE when it is not to be drawn */
static s32 trackNameHidden(s32 y) {
    s32 left;
    s32 top;
    s32 right;
    s32 bottom;
    f32 wide;
    f32 tall;

    MachineView(&wide, &tall);
    if (gMenuDelay <= 0 || tall <= 1.0f) {
        return FALSE;
    }
    screenGetBox(0, &left, &top, &right, &bottom);
    return y > top && y < bottom;
}

/* trackArrowThen: the step of the stick an arrow stands for */
static s32 trackArrowThen(s32 arrow) {
    switch (arrow) {
        case ARROW_UP:
            return DKR_THEN_UP;
        case ARROW_DOWN:
            return DKR_THEN_DOWN;
        case ARROW_LEFT:
            return DKR_THEN_LEFT;
    }
    return DKR_THEN_RIGHT;
}

/* @implements 0x8008FA54 us trackPanelDraw
   WHAT IT DOES: draws one window of the grid with its names, frame, picture and arrows
   HOW: the frame twice, once with flag 4096; the chosen window's frame has the size of the level's
   view, which grows when it is taken
   WAITS: no
   entry: its middle from the screen's; the names; a sprite's number; the frame's textures; ARROW_
   bits; the number of its key; exit: gMenuDlist */
void trackPanelDraw(s32 x, s32 y, char *title, char *name, s32 opacity, s32 sprite, s32 chosen, MenuTexture *border, s32 arrows, s32 key) {
    s32 i;
    s32 textOpacity;
    s32 screenX;
    s32 screenY;
    s32 left;
    s32 top;
    s32 right;
    s32 bottom;
    f32 scaleX;
    f32 scaleY;
    f32 modelScale;
    f32 wide;
    f32 tall;
    s16 *places;
    char *lastWorld;

    MachineView(&wide, &tall);
    screenX = x + 160;
    screenY = gScreenHalfHeight - y;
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
    if (title != gTrackTitleDrawn && !trackNameHidden(screenY - 88)) {
        menuKey(gMenuDlist++, KEY_TITLES + key / WORLD_TRACKS);
        lastWorld = (char *) levelGetName(levelGetHub(3));
        if (title == lastWorld) {
            fontSetTight(TRUE);
        }
        fontSetColour(0, 0, 0, 255, textOpacity / 2);
        fontDrawAt(&gMenuDlist, 161, screenY - 85, title, ALIGN_CENTRE);
        fontSetColour(255, 255, 255, 0, textOpacity);
        fontDrawAt(&gMenuDlist, 160, screenY - 88, title, ALIGN_CENTRE);
        gTrackTitleDrawn = title;
        fontSetTight(FALSE);
    }
    menuKey(gMenuDlist++, KEY_PANELS + key);
    fontSetColour(255, 255, 255, 0, textOpacity);
    if (!trackNameHidden(screenY + 88)) {
        fontDrawAt(&gMenuDlist, screenX, screenY + 88, name, ALIGN_CENTRE);
    }
    /* a window beside the one that grows is only seen when the machine's shows more than 320 by 240: it goes */
    if (!chosen && gMenuDelay > 0 && (wide > 1.0f || tall > 1.0f)) {
        opacity = opacity * textOpacity / 255;
        gMenuSpriteOpacity = textOpacity;
    }
    if (opacity > 0 && screenY - (gScreenHeight >> 2) < gScreenHalfHeight * (tall + 1.0f) && (gScreenHeight >> 2) + screenY > -gScreenHalfHeight * (tall - 1.0f)) {
        scaleX = 1.25f;
        scaleY = 1.25f;
        if (chosen) {
            screenGetBox(0, &left, &top, &right, &bottom);
            scaleX = (right - left) / 128.0f;
            scaleY = (bottom - top) / 96.0f;
        } else {
            left = screenX - 80;
            right = screenX + 80;
        }
        if (left < gScreenHalfWidth * (wide + 1.0f) && screenX > -gScreenHalfWidth * (wide - 1.0f)) {
            texturesDrawScaled(&gMenuDlist, border, screenX, screenY, scaleX, scaleY, (opacity & 0xFF) | ~0xFF, 4096);
        }
        if (screenX < gScreenHalfWidth * (wide + 1.0f) && right > -gScreenHalfWidth * (wide - 1.0f)) {
            texturesDrawScaled(&gMenuDlist, border, screenX, screenY, scaleX, scaleY, (opacity & 0xFF) | ~0xFF, 0);
        }
        drawReset(&gMenuDlist);
    }
    gMenuSprites[sprite].trans.x = x;
    gMenuSprites[sprite].trans.y = y;
    places = gTrackArrowPlaces;
    modelScale = gMenuSprites[sprite].trans.scale;
    if (chosen) {
        gMenuModelStretch = gTrackModelStretch;
    } else if (wide > 1.0f || tall > 1.0f) {
        gMenuSprites[sprite].trans.scale = gMenuSpritesStart[sprite].trans.scale;
    }
    if (gMenuSpriteOpacity > 0) {
        menuSpriteDraw(sprite);
    }
    gMenuSprites[sprite].trans.scale = modelScale;
    gMenuModelStretch = 1.0f;
    gMenuSpriteOpacity = 255;
    for (i = 0; i != 4; i++) {
        if (arrows & (1 << i)) {
            texturesDraw(&gMenuDlist, gArrows[i], places[i << 1] + screenX + 1, places[(i << 1) + 1] + screenY + 1, 0, 0, 0, 128);
            texturesDraw(&gMenuDlist, gArrows[i], places[i << 1] + screenX - 1, places[(i << 1) + 1] + screenY - 1, 255, 255, 255, 255);
        }
    }
    drawReset(&gMenuDlist);
    if (gMenuDelay == 0) {
        dkr_touch_pick_box(screenX - 80, screenY - 60, screenX + 80, screenY + 60, key, DKR_THEN_A);
        for (i = 0; i != 4; i++) {
            if ((arrows & (1 << i)) && key == gTrackRow * WORLD_TRACKS + gTrackColumn) {
                dkr_touch_box(places[i << 1] + screenX - 14, places[(i << 1) + 1] + screenY - 14, places[i << 1] + screenX + 14,
                              places[(i << 1) + 1] + screenY + 14, THING_ARROWS + i, 0, 0, trackArrowThen(1 << i));
            }
        }
    }
}

/* trackLockDraw: writes over a locked track's window what opens it, on the picture made darker
   entry: the window's middle from the screen's, its column, its number; exit: gMenuDlist */
static void trackLockDraw(s32 x, s32 y, s32 column, s32 key) {
    static const char *const words[][2] = {
        { "Complete", "to Unlock" },
        { "Schliesse", "zum Freischalten ab" },
        { "Terminez", "pour debloquer" },
        { "Complete", "to Unlock" },
    };
    const char *rows[3];
    s32 opacity;
    s32 i;

    opacity = gMenuDelay > 0 ? MAX(255 - gMenuDelay * 16, 0) : 255;
    x += 160;
    y = gScreenHalfHeight - y;
    rows[0] = words[menuLanguage()][0];
    rows[1] = bonusTrackWorld(column);
    rows[2] = words[menuLanguage()][1];
    menuKey(gMenuDlist++, KEY_LOCKS + key);
    textShade(&gMenuDlist, x - LOCK_WIDTH, y - LOCK_HEIGHT, x + LOCK_WIDTH, y + LOCK_HEIGHT, LOCK_SHADE * opacity / 255);
    fontSelect(LOCK_FONT);
    fontSetSize(LOCK_SIZE);
    fontSetBackColour(0, 0, 0, 0);
    for (i = 0; i < 3; i++) {
        fontSetColour(0, 0, 0, 255, opacity);
        fontDrawAt(&gMenuDlist, x + 1, y + (i - 1) * LOCK_ROW + 1, rows[i], ALIGN_CENTRE);
        if (i == 1) {
            fontSetColour(255, 224, 64, 255, opacity);
        } else {
            fontSetColour(255, 255, 255, 255, opacity);
        }
        fontDrawAt(&gMenuDlist, x, y + (i - 1) * LOCK_ROW, rows[i], ALIGN_CENTRE);
    }
    fontSetSize(1.0f);
    drawReset(&gMenuDlist);
}

/* @implements 0x8008FF1C us trackPanelsDraw
   WHAT IT DOES: draws the windows of the grid that are on the screen
   HOW: fills an entry for each, then draws those the window shows some of; a track that is not open
   shows gTrackUnknownName
   WAITS: no
   entry: frames passed; exit: gMenuDlist, the background's other buffer */
void trackPanelsDraw(s32 updateRate) {
    s32 j;
    s32 row;
    s32 column;
    s32 k;                      /* the entry in gTrackPanels */
    s32 level;
    s32 next;
    s32 x;
    s32 y;
    f32 wide;
    f32 tall;
    const s8 *list;
    GameState *state;

    state = gameStateGet();
    list = assetGet(ASSET_TROPHY_LEVELS);
    if (gMenuDelay > -23 && gMenuDelay < 23) {
        MachineView(&wide, &tall);
        for (row = 0, k = 0; row < TRACK_ROWS; row++) {
            for (column = 0; column < WORLD_TRACKS; column++) {
                x = (s32) ((f32) (column * COLUMN_WIDTH) - gTrackScrollX);
                y = (s32) ((f32) (-trackRowPlace(row) * gScreenHeight) - gTrackScrollY);
                /* a window with its names is a column wide and a row high */
                if (!trackRowIsOpen(row) || column > trackLastColumn(row) ||
                    abs(x) >= gScreenHalfWidth * wide + COLUMN_WIDTH / 2 || abs(y) >= gScreenHalfHeight * (tall + 1.0f)) {
                    gTrackPanels[k].shown = SHOWN_NOT;
                } else {
                    gTrackPanels[k].shown = SHOWN_OPEN;
                    gTrackPanels[k].title = trackRowTitle(row);
                    if (trackLevelAt(row, column) != -1) {
                        level = row == ROW_BONUS ? gTrackBonus[column] : list[row * WORLD_TRACKS + column];
                        gTrackPanels[k].name = (char *) levelGetName(level);
                        if (column == COLUMN_TROPHY) {
                            if (((state->trophies >> (row * 2)) & 3) == 3) {
                                gTrackPanels[k].shown = SHOWN_WON;
                            }
                        } else if ((state->courseFlags[level] & COURSE_WON) && row != ROW_BONUS) {
                            gTrackPanels[k].shown = SHOWN_WON;
                        }
                    } else {
                        gTrackPanels[k].name = gTrackUnknownName;
                    }
                    gTrackPanels[k].x = x;
                    gTrackPanels[k].y = y;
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
                        if (column < trackLastColumn(row)) {
                            gTrackPanels[k].arrows |= ARROW_RIGHT;
                        }
                        next = trackRowNext(row, 1);
                        if (next >= 0 && (next == ROW_BONUS || column <= trackLastColumn(next))) {
                            gTrackPanels[k].arrows |= ARROW_DOWN;
                        }
                        if (column > 0) {
                            gTrackPanels[k].arrows |= ARROW_LEFT;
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
        gTrackTitleDrawn = NULL;
        for (j = 0; j < PANELS; j++) {
            if (gTrackPanels[j].shown) {
                trackPanelDraw(gTrackPanels[j].x, gTrackPanels[j].y, gTrackPanels[j].title, gTrackPanels[j].name,
                               gTrackPanels[j].opacity, gTrackPanels[j].sprite, gTrackPanels[j].chosen,
                               (gTrackPanels[j].shown == SHOWN_OPEN) ? gTrackFrame : gTrackFrameWon, gTrackPanels[j].arrows, j);
                if (trackIsLocked(j / WORLD_TRACKS, j % WORLD_TRACKS)) {
                    trackLockDraw(gTrackPanels[j].x, gTrackPanels[j].y, j % WORLD_TRACKS, j);
                }
            }
        }
        menuKey(gMenuDlist++, MENU_KEY_REST);
        gTrackBackBuffer = 1 - gTrackBackBuffer;
    }
}

/* @implements 0x800904E8 us trackSelectScroll
   WHAT IT DOES: moves the grid towards the chosen track and starts its level in the window
   HOW: a tenth of the way each tick; the level is asked for once the last picture covers the window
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
    top = (s32) ((f32) gScreenHalfHeight - ((f32) (trackRowPlace(gTrackShownRow) * -gScreenHeight) - gTrackScrollY) - (f32) (gScreenHeight >> 2));
    right = left + 160;
    bottom = top + gScreenHalfHeight;
    screenSetBox(0, left, top, right, bottom);
    screenTurnOn(0, 0);
}

/* trackCursorMoved: the cursor is on another track: its level, and where the grid scrolls to */
static void trackCursorMoved(void) {
    gTrackLevel = trackLevelAt(gTrackRow, gTrackColumn);
    gTrackWorld = gTrackRow + 1;
    gTrackScrollToX = (f32) (gTrackColumn * COLUMN_WIDTH);
    gTrackScrollToY = (f32) -(trackRowPlace(gTrackRow) * gScreenHeight);
}

/* @implements 0x80090918 us trackSelectInput
   WHAT IT DOES: moves the cursor over the grid and takes a track
   HOW: gMenuDelay runs up once a track is taken, but not before the scrolling is done; the view then
   grows to the whole screen in 20 ticks
   WAITS: no
   entry: frames passed; exit: the cursor, gTrackLevel, gMenuDelay, the next part of the screen */
void trackSelectInput(s32 updateRate) {
    s32 x;
    s32 y;
    s32 step;
    s32 next;
    s32 oldColumn;
    s32 oldRow;
    s32 delay;
    s32 i;                      /* the window that was tapped */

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
        trackViewSet(x, y, step);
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
            if (gMenuStage == 0) {
                trackSetUpVehicles();
            }
        } else if (gMenuDelay < -30) {
            transitionsEnable();
            screenTurnOff(0, 0);
            trackSetScreen(TRACKS_NONE);
        }
    }
    if (delay == 0) {
        i = dkr_touch_picked();
        if (i >= 0 && i < PANELS) {
            gTrackRow = i / WORLD_TRACKS;
            gTrackColumn = i % WORLD_TRACKS;
            trackCursorMoved();
        }
        if (gMenuButtons[ALL_PLAYERS] & BUTTONS_ACCEPT) {
            if (trackIsLocked(gTrackRow, gTrackColumn)) {
                soundPlay(SOUND_NOT_OPEN, NULL);
            } else if (gTrackLevel != -1 && netGameIsOpen()) {
                netGameSetLevel(gTrackLevel);
                soundPlay(SOUND_SELECT, NULL);
                transitionsEnable();
                transitionBegin(gFadeMenuOut);
                transitionsDisable();
                gMenuDelay = -1;
            } else if (gTrackLevel != -1) {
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
            if (gMenuStickNewX[ALL_PLAYERS] > 0 && gTrackColumn < trackLastColumn(gTrackRow)) {
                gTrackColumn++;
            }
            if (gMenuStickNewX[ALL_PLAYERS] == 0) {
                next = -1;
                if (gMenuStickNewY[ALL_PLAYERS] < 0) {
                    next = trackRowNext(gTrackRow, 1);
                }
                if (gMenuStickNewY[ALL_PLAYERS] > 0) {
                    next = trackRowNext(gTrackRow, -1);
                }
                if (next == ROW_BONUS) {
                    gTrackRow = next;       /* the only row too short to be under all of the one above */
                    gTrackColumn = MIN(gTrackColumn, trackLastColumn(next));
                } else if (next >= 0 && gTrackColumn <= trackLastColumn(next)) {
                    gTrackRow = next;
                }
            }
            if (oldColumn != gTrackColumn || oldRow != gTrackRow) {
                soundPlay(SOUND_MOVE, NULL);
                trackCursorMoved();
            }
        }
    }
}
