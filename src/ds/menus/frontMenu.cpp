/* frontMenu.cpp: the front menu's sheets of icons: saved games, kinds of play, options. The icons stand in a ring; the
   chosen one has its name and a help below it. A choice fades the icons out and the next sheet's in, or opens a page
   or another mode of the game. What has not been won yet stands there as a padlock. */
#include "ds.h"
#include "nitro.h"
#define DS_FRONT_PAGES
#include "frontmenu.h"
#include "frontpages.h"

extern "C" {
#define NO_CURSOR -1
#define ICON_FRAMES 0x11A5                      /* the first picture of the icons, */
#define ICON_PALETTE 0x11A6                     /* and their colours */
#define SPRITE_HIDDEN 0x40

/* What can be won, as bits of the progress of the game. */
enum {
    WON_COINS = 1, WON_MIRROR = 2, WON_TOKENS = 4, WON_ARENA_1 = 8, WON_ARENA_2 = 0x10, WON_ARENA_3 = 0x20,
    WON_ARENA_4 = 0x40, WON_WISH_RACE = 0x800, WON_WISH_BATTLE = 0x1000
};
#define HAS_WON(what) progressIsUnlocked(gameProgress, what)

extern u8 vtFrontMenu[];
/* The functions of the pages. What takes a page down is found through the first of the table. */
extern const MenuState frontRaceOptionsRunFirst[14];
extern const MenuState frontRaceOptionsRun, frontFilesRun, frontManageRun, frontShareRun, frontOptionsRun, frontSheetsRun;
extern const MenuState frontPageOut, frontSheetsOut;    /* both slideOut of the table */
extern const fx32 *const iconRingAngles[SHEET_ICONS + 1];       /* the angles of a ring of so many */
extern u8 gGameExists;                       /* the chosen saved game exists */

extern u8 gCoinRace;                           /* coins have to be found */
extern s32 gameSlot;                          /* the saved game that is played, -1 none yet */
extern s32 gLastLevel;
extern s32 gFrontSheet;                          /* the sheet that was open last, */
extern s32 gSlotIcon;                          /* and its icon */
extern s32 gameKind;                          /* the way to play */
extern s32 gNetError;
extern u8 gSavingSign[];                         /* the sign that the card is being written */
extern s32 gPlayTime[];                        /* the clocks of the saved game */
extern struct { u8 music, effects; } gameOptions;                /* volumes, 0 to 127 */
extern struct { u8 pad00[0x10]; u8 character; } gOwnChoice;
extern u8 gameProgress[];                         /* the progress of the game */
extern s32 gNetGameKind;                          /* the kind of game of several players */
extern u8 gMirroredTracks;                           /* adventure 2 or a mirrored race */
extern u8 gHostsDownload;                           /* the others have no card */
extern u8 gHostsGame;                           /* this console makes the game */
extern u8 gSharing, gTrophyRace, gTajRace, gOverInternet;
extern void *gCameras;                        /* the cameras */
extern void *gSprites;                        /* the sprites */
extern void *gObjects;                        /* the maker of objects */
extern s32 gLevel;                          /* this screen */
extern s32 gVehicle;                          /* the vehicle */

fx32 fxSin(s32 angle);                  /* sine */
fx32 fxCos(s32 angle);                  /* cosine */
fx32 fxStep(fx32 now, fx32 to, fx32 step);
s32 fxWrap(s32 value, s32 low, s32 high);        /* round and round between */
void saveDirFree(void *files);
void cameraControlChange(void *cameras, void *camera, s32 how, s32 frames, s32 a);
void cameraControlUpdate(void *cameras, fx32 *x, fx32 *y, fx32 *z, Mtx43 *view);
void *pointCameraInit(void *self, s32 which, void *places);
void *assetGet(s32 file);
void spawnerSetFile(void *self, void *file);
void spawnerWakeNear(void *self, void *maker);
void spawnerSleepFar(void *self);
void *objectListFindKind(void *objects, s32 kind);
void spriteListSetOrder(void *sprites, Sprite *sprite, s32 order, s32 priority);
void objPaletteRotate(s32 palette, s32 a, s32 colour, s32 count, s32 screen);
s32 objGetPriority(void);
void textCopy(const u16 *text, u16 *to);
s32 textLength(const u16 *text);
void textFromAscii(const char *text, u16 *to);
void touchRead(s32 *x, s32 *y);
void tallSceneInit(void *view);
void tallSceneDestroy(void *view);
void tallSceneSetCentre(void *view, s32 x, s32 y);
void *heapAlloc(u32 size, s32 tag);
void *arrayNewTagged(u32 size, s32 tag);
void gameInitOptions(void);
void gameClearModes(void);
void gameTakeCharacters(void);
void gameSwapCharacter(s32 character);
void progressClear(void *progress);
s32 progressGetWizpigAmulet(void *progress);              /* races won, balloons and the like */
BOOL progressMayChoose(void *progress);             /* adventure 2 is open */
BOOL progressIsUnlocked(void *progress, u32 what);
u32 progressGetPlayed0(void *progress);              /* frames played */
BOOL progressIsComplete(void *progress);             /* adventure 2 was begun */
s32 progressGetLastWorld(void *progress, s32 game);    /* the screen it goes on in, */
s32 progressGetLastVehicle(void *progress, s32 game);    /* and the vehicle */
void saveLoadGame(s32 game);
BOOL saveIsBusy(void);                       /* the card is being written */
s32 saveGame(void);                        /* save */
void saveCommon(void);
BOOL saveHasGame(s32 game);                   /* does this saved game exist */
u8 saveGetGames(void);                         /* a bit for each that does */
void saveCountVoices(void);
void saveReadName(s32 game, u16 *name, s32 size);
void savingSignUpdate(void *sign, s32 screen);
void savingSignSetPos(void *sign, s32 x, s32 y);
void playTimeStart(void *clocks, s32 which);    /* starts */
void playTimeStop(void *clocks, s32 which);    /* stops */
void tuningInit(SaveRecord *self);
void sceneMakerDestroy(void *maker);
void menuPageSetScene(void *self, void *view);
void menuPageFrame(void *self);
void menuPagesInit(void *self);
void menuPagesSetPage(void *self, MenuState control, MenuState leave);
void menuPagesStart(void *self);
struct FileList { u8 pad00[8]; u32 count; void *entries; };
FileList *savesGetDir(s32 kind);

void optionsEnter(FrontPages *self);
void manageEnter(FrontPages *self);
void shareEnter(FrontPages *self);
void filesEnter(FrontPages *self);
void raceOptionsStart(FrontPages *self);
void menuSignCome(void *glass);            /* away */
void menuSignGo(void *glass);            /* there */
void screenFigureShow(void *figure, BOOL arrives);
void screenFigureTold(void *figure, s32 icons);
BOOL screenFigureHasArrived(void *figure);           /* has it arrived */

void frontMenuIconPos(FrontPages *self, s32 i, fx32 *x, fx32 *y);
void iconRingPos(FrontPages *self, s32 i, fx32 *x, fx32 *y, s32 centreX, s32 centreY, s32 radius, s32 count);
void frontMenuMakeIcon(FrontPages *self, s32 i, s32 icon);
void frontMenuShowTexts(FrontPages *self);
void frontMenuMakeSheetIcon(FrontPages *self, s32 i);
void frontMenuControl(FrontPages *self);
void frontMenuGoTo(FrontPages *self, s32 sheet);
void frontMenuApply(FrontPages *self);
void frontMenuViewPage(FrontPages *self);
void frontMenuViewSheets(FrontPages *self);
void frontMenuStepLight(FrontPages *self);
void frontMenuStopSound(FrontPages *self);
void frontMenuMakeHelp(FrontPages *self);

/* the picture a sprite shows */
static inline s32 spriteFrame(Sprite *sprite) {
    return *(s16 *) sprite->pad2C;
}

/* in front of the others of its order */
static inline void frontSortSprite(Sprite *sprite, s32 order) {
    spriteListSetOrder(gSprites, sprite, order, objGetPriority());
}

static inline void saveRecordsInit(SaveRecord *record, SaveRecord *end) {
    do {
        tuningInit(record);
        record++;
    } while (record < end);
}

static inline void frontSetCamera(FrontPages *self, s32 which, s32 how, s32 frames) {
    void *camera = objectNew(0x90);
    if (camera)
        camera = pointCameraInit(camera, which, self->particles);
    cameraControlChange(gCameras, camera, how, frames, 0);
}

/* @implements ov2:020FC5E4 ds frontMenuIconPos */
void frontMenuIconPos(FrontPages *self, s32 i, fx32 *x, fx32 *y) {
    iconRingPos(self, i, x, y, 0x7A, 0x56, 0x32, self->iconCount);
}

/* a place on a circle, from its middle and radius in dots */
static inline void circlePos(fx32 *x, fx32 *y, s32 centreX, s32 centreY, s32 angle, u32 radius) {
    fx32 atX = (centreX << 12) + radius * fxCos(angle);
    fx32 atY = (centreY << 12) + radius * fxSin(angle);
    *x = atX;
    *y = atY;
}

/* @implements ov2:020FC604 ds iconRingPos */
void iconRingPos(FrontPages *self, s32 i, fx32 *x, fx32 *y, s32 centreX, s32 centreY, s32 radius, s32 count) {
    circlePos(x, y, centreX, centreY, iconRingAngles[count][i], radius);
}

/* @implements ov2:020FC640 ds frontMenuMakeIcon
   the numbers of the icons in the table of sheets are not in the order of their pictures */
void frontMenuMakeIcon(FrontPages *self, s32 i, s32 icon) {
    fx32 x, y;
    frontMenuIconPos(self, i, &x, &y);
    s32 frame = ICON_FRAMES;
    switch (icon) {
    case 0: frame = ICON_FRAMES; break;
    case 1: frame += 0x21; break;
    case 2: frame += 0x22; break;
    case 18: frame += 9; break;
    case 19: frame += 0x4A; break;
    case 20: frame += 0x35; break;
    case 21: frame += 0x2C; break;
    case 14: frame += 0x2D; break;
    case 15: frame += 0x2E; break;
    case 5: frame += 0x26; break;
    case 6: frame += 3; break;
    case 7: frame += 4; break;
    case 8: frame += 5; break;
    case 10: frame += 6; break;
    case 13: frame += 7; break;
    case 17: frame += 8; break;
    case 24: frame += 0xA; break;
    case 3: frame += 0x33; break;
    case 4: frame += 0x34; break;
    case 9: frame += 0x25; break;
    case 12: frame += 0x33; break;
    case 16: frame += 0x2B; break;
    case 22: frame += 0x30; break;
    case 23: frame += 0x31; break;
    case 25: frame += 0x32; break;
    case 26: frame += 0x23; break;
    case 27: frame += 0x24; break;
    case 28: frame += 0x60; break;
    case 29: frame += 0x61; break;
    case 30: frame += 0x62; break;
    case 31: frame += 0x63; break;
    case 32: frame += 0x2A; break;
    case 33: frame += 0x74; break;              /* from here on padlocks */
    case 34: frame += 0x75; break;
    case 35: frame += 0x76; break;
    case 36: frame += 0x77; break;
    case 37: frame += 0x9A; break;
    case 38: frame += 0x9B; break;
    case 39: frame += 0x9C; break;
    case 40: frame += 0x9D; break;
    case 41: frame += 0x9E; break;
    }
    MenuIcon *made = (MenuIcon *) objectListMakeOwn(gObjects, MENU_ICON, 4, x, y, 0);
    menuIconSetPicture(made, frame, ICON_PALETTE, 1);
    spriteSetFlags(made->sprite, 4);
    frontSortSprite(made->sprite, 0x50);
    self->icons[i] = made;
}

/* @implements ov2:020FC7C4 ds frontMenuSelect
   puts the cursor on an icon */
void frontMenuSelect(FrontPages *self, s32 i) {
    if (i >= self->iconCount)
        i = 0;
    self->at = i;
    if (self->iconCount && i != NO_CURSOR) {
        fx32 x, y;
        frontMenuIconPos(self, i, &x, &y);
        placedSetPos(self->ring, x, y, 0);
        spriteClearFlags(self->ring->sprite, SPRITE_HIDDEN);
    } else {
        spriteSetFlags(self->ring->sprite, SPRITE_HIDDEN);
    }
    frontMenuShowTexts(self);
}

/* @implements ov2:020FC830 ds frontMenuCycleRing
   the ring's colours run round */
void frontMenuCycleRing(FrontPages *self) {
    MenuIcon *ring = self->ring;
    if (ring)
        objPaletteRotate(ring->sprite->palette, 1, 0xF, 1, 1);
}

/* @implements ov2:020FC854 ds frontMenuIconAt
   the icon under a place of the screen, 32 dots round its middle; -1 none */
s32 frontMenuIconAt(FrontPages *self, s32 x, s32 y) {
    for (s32 i = 0; i < self->iconCount; i++) {
        fx32 iconX, iconY;
        frontMenuIconPos(self, i, &iconX, &iconY);
        fx32 dy = (y << 12) - iconY;
        fx32 dx = (x << 12) - iconX;
        if (FX_MUL(dx, dx) + FX_MUL(dy, dy) < 0x400000)
            return i;
    }
    return NO_CURSOR;
}

/* @implements ov2:020FC8F0 ds frontMenuStartIcon
   where the cursor stands on a new sheet: coming back, on the icon that led away */
s32 frontMenuStartIcon(FrontPages *self, s32 sheet, s32 from) {
    if (sheet == SHEET_GAMES)
        return gameSlot == -1 ? 0 : gameSlot;
    if (sheet == frontSheets[from].back) {
        for (u32 i = 0; i < SHEET_ICONS; i++) {
            if (from == frontSheets[sheet].next[i])
                return i;
        }
    }
    if (sheet == from)
        return gSlotIcon;
    return frontSheets[sheet].first;
}

/* @implements ov2:020FC95C ds frontMenuInit */
FrontPages *frontMenuInit(FrontPages *self) {
    menuPagesInit(self);
    *(void **) self = vtFrontMenu;
    tallSceneInit(self->view);
    FrontSave *save = self->saves;
    do {
        saveRecordsInit(save->records[0], save->records[1]);
        saveRecordsInit(save->records[1], save->records[2]);
        saveRecordsInit(save->records[2], save->records[3]);
        save++;
    } while (save < self->saves + 3);
    spawnerSetFile(self->particles, assetGet(0x5FD));
    menuPageSetScene(self, self->view);
    tallSceneSetCentre(self->view, 0x80, 0x11A);
    G2_SetBlendBrightness(1, 0);
    self->at = gSlotIcon;
    self->sound = 0;
    self->unused538 = 0;
    self->page = PAGE_SHEETS;
    self->nextPage = self->page;
    self->leaving = FALSE;
    self->wasLeaving = FALSE;
    self->sheet = SHEET_NONE;
    self->nextSheet = SHEET_NONE;
    self->cursor = STEP_MAKE;
    self->title = NULL;
    self->figure = NULL;
    gNetError = 0;
    gMirroredTracks = FALSE;
    return self;
}

/* @implements ov2:020FCA70 ds frontMenuStart
   coming from the title screen the figure arrives and the camera goes up to it */
void frontMenuStart(FrontPages *self) {
    menuPagesStart(self);
    gameClearModes();
    spawnerWakeNear(self->particles, gObjects);
    spawnerSleepFar(self->particles);
    self->figure = objectListFindKind(self->objects, 0xC0);
    self->glass = objectListMakeOwn(gObjects, 0x12C, 4, 0, 0, 0);
    menuPageAddBack(self, 1);
    self->sheet = gFrontSheet;
    self->nextSheet = self->sheet;
    BOOL arrives = self->sheet == SHEET_GAMES ? TRUE : FALSE;
    screenFigureShow(self->figure, arrives);
    self->chosen = -1;
    self->iconCount = frontSheets[self->sheet].count;
    screenFigureTold(self->figure, self->iconCount);
    self->ring = (MenuIcon *) objectListMakeOwn(gObjects, MENU_ICON, 4, 0, 0, 0);
    menuIconSetPicture(self->ring, 0x11BA, 0x11BB, 1);
    spriteSetFlags(self->ring->sprite, SPRITE_HIDDEN | 4);
    frontSortSprite(self->ring->sprite, 0x51);
    self->cursor = STEP_MAKE;
    if (arrives) {
        Mtx43 view;
        fx32 x, y, z;
        frontSetCamera(self, 1, 0, 0);
        cameraControlUpdate(gCameras, &x, &y, &z, &view);
        frontSetCamera(self, 0, 1, 96);
    } else {
        frontSetCamera(self, 0, 0, 0);
    }
    if (!arrives)
        spriteClearFlags(self->back->sprite, SPRITE_HIDDEN);
    else
        spriteSetFlags(self->back->sprite, SPRITE_HIDDEN);
}

/* @implements ov2:020FCC4C ds frontMenuUpdate */
void frontMenuUpdate(FrontPages *self) {
    spawnerWakeNear(self->particles, gObjects);
    spawnerSleepFar(self->particles);
    frontMenuStepLight(self);
    menuPageFrame(self);
    if (self->leaving)
        frontMenuApply(self);
    self->wasLeaving = self->leaving;
    savingSignSetPos(gSavingSign, 0x55, 10);
    savingSignUpdate(gSavingSign, 1);
}

/* @implements ov2:020FCCAC ds frontMenuSetAlpha
   the icons are the only sprites that are blended */
void frontMenuSetAlpha(FrontPages *self, fx32 alpha) {
    s32 part = FX_MulFunc(16, alpha);
    G2_SetBlendAlpha(0, 0xF, part, 16 - part);
}

/* @implements ov2:020FCCCC ds frontMenuRemoveIcons */
void frontMenuRemoveIcons(FrontPages *self) {
    for (u32 i = 0; i < SHEET_ICONS; i++) {
        menuIconPointerRelease(&self->icons[i]);
        self->icons[i] = NULL;
    }
    spriteSetFlags(self->ring->sprite, SPRITE_HIDDEN);
    self->chosen = -1;
}

/* @implements ov2:020FCD14 ds frontMenuIsPage
   the pages that open without a change of screen */
BOOL frontMenuIsPage(FrontPages *self, s32 page) {
    if (page == PAGE_SETTINGS || page == 2 || page == PAGE_RACE_OPTIONS || page == PAGE_MANAGE || page == PAGE_FILES
        || page == PAGE_SHARE)
        return TRUE;
    return FALSE;
}

/* @implements ov2:020FCD30 ds frontMenuRunSheets
   what the front page does in each frame: two icons made at a time, faded in, chosen from, faded out */
void frontMenuRunSheets(FrontPages *self) {
    switch (self->cursor) {
    case STEP_MAKE:
        if (self->cursorMoved) {
            frontMenuRemoveIcons(self);
            self->iconCount = frontSheets[self->sheet].count;
            frontMenuSetAlpha(self, 0);
            self->iconsMade = 0;
            self->iconWait = 0;
            if (self->sheet == SHEET_GAMES) {
                spriteSetFlags(self->back->sprite, SPRITE_HIDDEN);
                if (gPlayTime[0] != -1)
                    playTimeStop(gPlayTime, 0);
            } else {
                spriteClearFlags(self->back->sprite, SPRITE_HIDDEN);
            }
        }
        if (!saveIsBusy()) {
            if (self->iconsMade == self->iconCount) {
                if (screenFigureHasArrived(self->figure))
                    self->cursor = STEP_FADE_IN;
            } else if (self->iconWait == 0) {
                frontMenuMakeSheetIcon(self, self->iconsMade);
                self->iconsMade++;
                if (self->iconsMade < self->iconCount) {
                    frontMenuMakeSheetIcon(self, self->iconsMade);
                    self->iconsMade++;
                }
                self->iconWait = 1;
            } else {
                self->iconWait--;
            }
        }
        break;
    case STEP_FADE_IN:
        if (self->cursorMoved) {
            self->alpha = 0;
            frontMenuSelect(self, frontMenuStartIcon(self, self->sheet, gFrontSheet));
        }
        self->alpha = fxStep(self->alpha, 0x1000, 0x333);
        if (self->alpha == 0x1000)
            self->cursor = STEP_CHOOSE;
        frontMenuSetAlpha(self, self->alpha);
        break;
    case STEP_CHOOSE:
        if (!self->leaving && self->nextSheet == self->sheet)
            frontMenuControl(self);
        if (!self->leaving && self->nextSheet != self->sheet) {
            frontMenuStopSound(self);
            if (self->next != gLevel || self->nextPage != self->page) {
                menuPageSetState(self, frontSheetsOut);
                self->nextSheet = self->sheet;
                self->sheet = SHEET_NONE;
                if (self->nextPage != self->page)
                    frontMenuRemoveIcons(self);
            } else {
                self->sheet = self->nextSheet;
                if (frontMenuIsPage(self, self->lastPage)) {
                    menuPageAddBack(self, 1);
                    if (gameSlot == -1) {
                        self->sheet = SHEET_GAMES;
                        self->nextSheet = SHEET_GAMES;
                        self->wasLeaving = FALSE;
                        self->leaving = FALSE;
                    }
                    frontMenuShowTexts(self);
                    self->cursor = STEP_MAKE;
                } else {
                    self->cursor = STEP_FADE_OUT;
                }
                self->lastPage = self->page;
            }
        }
        break;
    case STEP_FADE_OUT:
        if (self->cursorMoved)
            self->alpha = 0x1000;
        self->alpha = fxStep(self->alpha, 0, 0x333);
        if (self->alpha == 0)
            self->cursor = STEP_MAKE;
        frontMenuSetAlpha(self, self->alpha);
        break;
    }
    frontMenuCycleRing(self);
}

/* @implements ov2:020FCFD8 ds frontMenuLeaveSheets */
void frontMenuLeaveSheets(FrontPages *self) {
    menuLabelPointerRelease(&self->title);
    spriteRemoveIn(&self->badge);
}

/* @implements ov2:020FCFF4 ds frontMenuShowTexts
   the name and the help of the icon the cursor is on; a question mark for what is locked */
void frontMenuShowTexts(FrontPages *self) {
    u16 locked[4];
    menuLabelPointerRelease(&self->title);
    self->title = (MenuLabel *) objectListMakeOwn(self->objects, MENU_LABEL, 4, 0x7B000, 0xB0000, 0);
    frontMenuMakeHelp(self);
    switch (self->sheet) {
    case SHEET_RACE:
        if ((self->at == 3 && !HAS_WON(WON_MIRROR))
            || (self->at == 2 && !progressMayChoose(gameProgress))
            || (self->at == 1 && !HAS_WON(WON_COINS))) {
            textFromAscii("?", locked);
            menuLabelSetText(self->title, locked, 5, 1);
            menuLabelSetText(self->help, textGet(0x14AF, 0), 5, 0);
            spriteRemoveIn(&self->badge);
            return;
        }
        break;
    case SHEET_CREATE:
    case SHEET_DOWNLOAD:
        if ((self->at == 4 && !HAS_WON(WON_WISH_BATTLE))
            || (self->at == 3 && !HAS_WON(WON_TOKENS))
            || (self->at == 2 && !HAS_WON(WON_ARENA_1) && !HAS_WON(WON_ARENA_2) && !HAS_WON(WON_ARENA_3)
                && !HAS_WON(WON_ARENA_4))) {
            textFromAscii("?", locked);
            menuLabelSetText(self->title, locked, 5, 1);
            menuLabelSetText(self->help, textGet(0x14AF, 0), 5, 0);
            spriteRemoveIn(&self->badge);
            return;
        }
        break;
    case SHEET_SINGLE: {
        const u16 *title;
        const u16 *help;
        if (self->at == 0) {
            if (progressGetWizpigAmulet(gameProgress) >= 1) {
                title = textGet(0x627, 0);
                help = textGet(0x145E, 0);
            } else {
                help = textGet(0x1466, 0);
                title = textGet(0x1099, 0);
            }
            menuLabelSetText(self->help, help, 5, 0);
        } else if (self->at == self->iconCount - 2) {
            if (!progressMayChoose(gameProgress)) {
                textFromAscii("?", locked);
                title = locked;
                menuLabelSetText(self->help, textGet(0x14AF, 0), 5, 0);
                spriteRemoveIn(&self->badge);
            } else {
                const u16 *name;
                if (progressIsComplete(gameProgress)) {
                    name = textGet(0x627, 0);
                    help = textGet(0x1464, 0);
                } else {
                    name = textGet(0x1099, 0);
                    help = textGet(0x1467, 0);
                }
                s32 length = textLength(name);
                u16 *second = (u16 *) arrayNewTagged((length + 3) * sizeof(u16), 0x2E);
                textCopy(name, second);
                second[length] = ' ';
                second[length + 1] = '2';
                second[length + 2] = 0;
                menuLabelSetText(self->title, second, 5, 1);
                objectFree(second);
                title = NULL;
                menuLabelSetText(self->help, help, 5, 0);
            }
        } else if (self->at == 3) {
            if (!HAS_WON(WON_WISH_RACE)) {
                textFromAscii("?", locked);
                title = locked;
                menuLabelSetText(self->help, textGet(0x14AF, 0), 5, 0);
                spriteRemoveIn(&self->badge);
            } else {
                title = textGet(frontSheets[self->sheet].titles[self->at], 0);
                menuLabelSetText(self->help, textGet(frontSheets[self->sheet].helps[self->at], 0), 5, 0);
            }
        } else {
            title = textGet(frontSheets[self->sheet].titles[self->at], 0);
            menuLabelSetText(self->help, textGet(frontSheets[self->sheet].helps[self->at], 0), 5, 0);
        }
        if (title)
            menuLabelSetText(self->title, title, 5, 1);
        return;
    }
    case SHEET_GAMES: {
        s32 game = self->at;
        BOOL used = saveHasGame(game);
        const u16 *empty = textGet(0xC6C, 0);
        const u16 *help;
        s32 length;
        if (textLength(empty) < 10)
            length = 10;
        else
            length = textLength(empty);
        u16 *name = (u16 *) heapAlloc((length + 4) * sizeof(u16), 0x12);
        if (used) {
            saveReadName(game, name, length + 1);
            help = textGet(0x145A, 0);
        } else {
            textCopy(textGet(0xC6C, 0), name);
            help = textGet(0x1459, 0);
        }
        menuLabelSetText(self->title, name, 5, 1);
        menuLabelSetText(self->help, help, 5, 0);
        heapFree(name);
        return;
    }
    }
    menuLabelSetText(self->title, textGet(frontSheets[self->sheet].titles[self->at], 0), 5, 1);
    menuLabelSetText(self->help, textGet(frontSheets[self->sheet].helps[self->at], 0), 5, 0);
    spriteRemoveIn(&self->badge);
    s32 x = (menuLabelGetWidth(self->title) >> 1) + 0x8B;
    if (frontSheets[self->sheet].badges[self->at] == 1)
        self->badge = spriteListAddAt(gSprites, 0xEFF, 0xEFD, x, 0xAE, 1);
    else if (frontSheets[self->sheet].badges[self->at] == 2)
        self->badge = spriteListAddAt(gSprites, 0xF00, 0xEFE, x, 0xAE, 1);
}

/* @implements ov2:020FD524 ds frontMenuMakeSheetIcon
   what was not won yet gets a padlock */
void frontMenuMakeSheetIcon(FrontPages *self, s32 i) {
    if (self->sheet == SHEET_GAMES) {
        s32 games = saveGetGames();
        if (i < 3) {
            if (games & (1 << i))
                frontMenuMakeIcon(self, i, 5);
            else
                frontMenuMakeIcon(self, i, 6);
        }
        return;
    }
    if (i < self->iconCount) {
        s32 icon = frontSheets[self->sheet].icons[i];
        if (icon == 1 && !progressMayChoose(gameProgress))
            icon = 2;
        else if (icon == 14 && !HAS_WON(WON_COINS))
            icon = 33;
        else if (icon == 35 && !progressMayChoose(gameProgress))
            icon = 36;
        else if (icon == 15 && !HAS_WON(WON_MIRROR))
            icon = 34;
        else if (icon == 41 && !HAS_WON(WON_WISH_RACE))
            icon = 40;
        else if (icon == 4 && !HAS_WON(WON_ARENA_1) && !HAS_WON(WON_ARENA_2) && !HAS_WON(WON_ARENA_3)
                 && !HAS_WON(WON_ARENA_4))
            icon = 37;
        else if (icon == 22 && !HAS_WON(WON_TOKENS))
            icon = 38;
        else if (icon == 25 && !HAS_WON(WON_WISH_BATTLE))
            icon = 39;
        frontMenuMakeIcon(self, i, icon);
    }
}

/* @implements ov2:020FD64C ds frontMenuControl
   pad and pen: the first touch of an icon moves the cursor there, the second chooses it */
void frontMenuControl(FrontPages *self) {
    s32 x, y;
    s32 hit = NO_CURSOR;
    touchRead(&x, &y);
    if (self->iconCount > 1u) {
        u16 pressed = self->pad.pressed;
        s32 step = 0;
        if (pressed & (MENU_KEY_LEFT | MENU_KEY_DOWN))
            step = -1;
        else if (pressed & (MENU_KEY_RIGHT | MENU_KEY_UP))
            step = 1;
        if (step) {
            frontMenuSelect(self, fxWrap(self->at + step, 0, self->iconCount - 1));
            soundMenuMove();
        }
    }
    if ((touchIsPressed() && menuPageIsBack(self, x, y)) || (self->pad.pressed & MENU_KEY_B)) {
        if (self->sheet != SHEET_GAMES) {
            if (frontSheets[self->sheet].back == SHEET_GAMES) {
                u32 before = progressGetPlayed0(gameProgress);
                if (gPlayTime[0] != -1)
                    playTimeStop(gPlayTime, 0);
                if (progressGetPlayed0(gameProgress) - before > 120)
                    saveGame();
            }
            frontMenuGoTo(self, frontSheets[self->sheet].back);
            soundMenuBack();
        }
        return;
    }
    if (touchIsPressed())
        hit = frontMenuIconAt(self, x, y);
    if (hit != NO_CURSOR && hit != self->at) {
        frontMenuSelect(self, hit);
        soundMenuMove();
        return;
    }
    if (self->pad.pressed & MENU_KEY_A)
        hit = self->at;
    if (hit != NO_CURSOR) {
        BOOL open = TRUE;
        s32 frame = spriteFrame(self->icons[self->at]->sprite);
        if (frame == ICON_FRAMES + 0x22 || frame == ICON_FRAMES + 0x74 || frame == ICON_FRAMES + 0x75
            || frame == ICON_FRAMES + 0x77 || frame == ICON_FRAMES + 0x9A || frame == ICON_FRAMES + 0x9B
            || frame == ICON_FRAMES + 0x9C || frame == ICON_FRAMES + 0x9D)
            open = FALSE;
        if (hit == self->at) {
            if (open) {
                soundMenuChoose();
                self->chosen = self->at;
                frontMenuGoTo(self, frontSheets[self->sheet].next[self->chosen]);
            } else {
                soundMenuDenied();
            }
        } else {
            frontMenuSelect(self, hit);
            soundMenuMove();
        }
    }
}

/* @implements ov2:020FD820 ds frontMenuGoTo */
void frontMenuGoTo(FrontPages *self, s32 sheet) {
    self->leaving = TRUE;
    self->nextSheet = sheet;
    gFrontSheet = self->sheet;
    gSlotIcon = self->at;
}

/* @implements ov2:020FD84C ds frontMenuLeavePage
   from one of the pages back to the sheets */
void frontMenuLeavePage(FrontPages *self) {
    if (self->page != PAGE_SHEETS) {
        self->nextPage = PAGE_SHEETS;
        menuPageSetState(self, frontPageOut);
    }
}

/* the vehicle for the world an adventure goes on in */
static inline void frontSetVehicle(s32 screen, s32 game) {
    switch (screen) {
    case SCREEN_HUB:
        gVehicle = progressGetLastVehicle(gameProgress, game);
        break;
    case SCREEN_WORLD_FIRST:
    case SCREEN_WORLD_3:
    case SCREEN_WORLD_4:
        gVehicle = 0;
        break;
    case SCREEN_WORLD_SEA:
        gVehicle = 1;
        break;
    }
}

/* @implements ov2:020FD86C ds frontMenuApply
   carries out the choice of the sheet that is being left: the settings of the game, and the screen that opens. The
   first sheet loads a saved game, or makes a new one and waits until it is on the card */
void frontMenuApply(FrontPages *self) {
    s32 busy = FALSE;
    switch (self->sheet) {
    case SHEET_GAMES:
        if (!self->wasLeaving) {
            gameSlot = self->chosen;
            gGameExists = saveHasGame(gameSlot);
        }
        if (!gGameExists) {
            if (!self->wasLeaving) {
                FileList *files = savesGetDir(8);
                busy = files->count == 1 ? TRUE : FALSE;
                saveDirFree(files);
                if (!busy) {
                    saveCommon();
                    busy = TRUE;
                    break;
                }
            }
            busy = FALSE;
            if (!saveIsBusy()) {
                gameInitOptions();
                progressClear(gameProgress);
                busy = saveGame();
                playTimeStart(gPlayTime, 0);
                musicSetVolume(gameOptions.music, 0);
                soundSetEffectsVolume(FX_Div(gameOptions.effects, 0x7F), 0);
            }
            if (!busy)
                busy = TRUE;
            else
                busy = FALSE;
        } else {
            saveLoadGame(gameSlot);
            saveCountVoices();
            playTimeStart(gPlayTime, 0);
            busy = FALSE;
        }
        break;
    case SHEET_SINGLE:
        if ((gameKind = self->chosen) == 2)
            gMirroredTracks = TRUE;
        else
            gMirroredTracks = FALSE;
        switch (self->chosen) {
        case 1:
            if (!HAS_WON(WON_COINS) && !HAS_WON(WON_MIRROR) && !progressMayChoose(gameProgress)) {
                gameClearModes();
                gLastLevel = 0;
                self->nextSheet = SHEET_NONE;
                self->next = SCREEN_CHARACTERS;
            }
            break;
        case 0:
            gameClearModes();
            gLastLevel = 0;
            gTajRace = FALSE;
            if (!progressGetWizpigAmulet(gameProgress)) {
                self->next = SCREEN_CHARACTERS;
            } else {
                gameTakeCharacters();
                self->next = progressGetLastWorld(gameProgress, 0);
                frontSetVehicle(self->next, 0);
            }
            self->nextSheet = SHEET_NONE;
            break;
        case 2:
            gTajRace = FALSE;
            if (progressIsComplete(gameProgress)) {
                saveLoadGame(gameSlot);
                gameTakeCharacters();
                gameClearModes();
                gMirroredTracks = TRUE;
                gLastLevel = 0;
                gameSwapCharacter(gOwnChoice.character);
                self->next = progressGetLastWorld(gameProgress, 2);
                frontSetVehicle(self->next, 2);
                self->nextSheet = SHEET_NONE;
            } else if (progressMayChoose(gameProgress)) {
                gameTakeCharacters();
                gameClearModes();
                gMirroredTracks = TRUE;
                gLastLevel = 0;
                self->next = SCREEN_CHARACTERS;
                self->nextSheet = SHEET_NONE;
            }
            break;
        case 3:
            if (HAS_WON(WON_WISH_RACE)) {
                gameClearModes();
                self->nextSheet = SHEET_NONE;
                self->next = SCREEN_CHARACTERS;
            }
            break;
        }
        break;
    case SHEET_RACE:
        switch (self->chosen) {
        case 0:
            self->next = SCREEN_CHARACTERS;
            gTrophyRace = FALSE;
            gCoinRace = FALSE;
            gMirroredTracks = FALSE;
            gTajRace = FALSE;
            break;
        case 2:
            if (progressMayChoose(gameProgress)) {
                self->next = SCREEN_CHARACTERS;
                gTrophyRace = FALSE;
                gCoinRace = FALSE;
                gTajRace = FALSE;
                gMirroredTracks = TRUE;
                self->nextSheet = SHEET_NONE;
            }
            break;
        case 1:
            if (HAS_WON(WON_COINS)) {
                self->next = SCREEN_CHARACTERS;
                gTrophyRace = FALSE;
                gCoinRace = TRUE;
                gTajRace = FALSE;
                gMirroredTracks = FALSE;
                self->nextSheet = SHEET_NONE;
            }
            break;
        case 3:
            if (HAS_WON(WON_MIRROR)) {
                self->next = SCREEN_CHARACTERS;
                gTrophyRace = FALSE;
                gCoinRace = TRUE;
                gMirroredTracks = TRUE;
                gTajRace = FALSE;
                self->nextSheet = SHEET_NONE;
            }
            break;
        }
        break;
    case SHEET_MULTI:
        if (self->chosen == 2) {
            gOverInternet = TRUE;
            self->next = SCREEN_WFC;
        }
        break;
    case SHEET_JOIN:
        switch (self->chosen) {
        case 0:
            gHostsGame = FALSE;
            gHostsDownload = FALSE;
            gTajRace = FALSE;
            gTrophyRace = FALSE;
            self->next = SCREEN_WIRELESS;
            break;
        case 1:
            break;
        }
        break;
    case SHEET_CREATE:
        switch (self->chosen) {
        case 0:
            gHostsGame = TRUE;
            gHostsDownload = FALSE;
            self->next = SCREEN_WIRELESS;
            gNetGameKind = 0;
            gTrophyRace = FALSE;
            gTajRace = FALSE;
            break;
        case 1:
            gHostsGame = TRUE;
            gHostsDownload = FALSE;
            self->next = SCREEN_WIRELESS;
            gNetGameKind = 2;
            gTrophyRace = TRUE;
            gTajRace = FALSE;
            break;
        case 2:
            if (HAS_WON(WON_ARENA_1) || HAS_WON(WON_ARENA_2) || HAS_WON(WON_ARENA_3) || HAS_WON(WON_ARENA_4)) {
                gHostsGame = TRUE;
                gHostsDownload = FALSE;
                self->next = SCREEN_WIRELESS;
                self->nextSheet = SHEET_NONE;
                gNetGameKind = 1;
                gTrophyRace = FALSE;
                gTajRace = FALSE;
            }
            break;
        case 3:
            if (HAS_WON(WON_TOKENS)) {
                gHostsGame = TRUE;
                gHostsDownload = FALSE;
                self->next = SCREEN_WIRELESS;
                self->nextSheet = SHEET_NONE;
                gNetGameKind = 4;
                gTrophyRace = FALSE;
                gTajRace = FALSE;
            }
            break;
        case 4:
            if (HAS_WON(WON_WISH_BATTLE)) {
                gHostsGame = TRUE;
                gHostsDownload = FALSE;
                self->next = SCREEN_WIRELESS;
                self->nextSheet = SHEET_NONE;
                gNetGameKind = 3;
                gTrophyRace = FALSE;
                gTajRace = FALSE;
            }
            break;
        }
        break;
    case SHEET_DOWNLOAD:
        switch (self->chosen) {
        case 0:
            gHostsGame = FALSE;
            gHostsDownload = TRUE;
            gNetGameKind = 0;
            gTrophyRace = FALSE;
            gTajRace = FALSE;
            self->next = SCREEN_DOWNLOAD;
            break;
        case 1:
            gHostsGame = FALSE;
            gHostsDownload = TRUE;
            gNetGameKind = 2;
            self->next = SCREEN_DOWNLOAD;
            gTrophyRace = TRUE;
            gTajRace = FALSE;
            break;
        case 2:
            if (HAS_WON(WON_ARENA_1) || HAS_WON(WON_ARENA_2) || HAS_WON(WON_ARENA_3) || HAS_WON(WON_ARENA_4)) {
                gHostsGame = FALSE;
                gHostsDownload = TRUE;
                self->next = SCREEN_DOWNLOAD;
                gNetGameKind = 1;
                gTrophyRace = FALSE;
                gTajRace = FALSE;
                self->nextSheet = SHEET_NONE;
            }
            break;
        case 3:
            if (HAS_WON(WON_TOKENS)) {
                gHostsGame = FALSE;
                gHostsDownload = TRUE;
                self->next = SCREEN_DOWNLOAD;
                gNetGameKind = 4;
                gTrophyRace = FALSE;
                gTajRace = FALSE;
                self->nextSheet = SHEET_NONE;
            }
            break;
        case 4:
            if (HAS_WON(WON_WISH_BATTLE)) {
                gHostsGame = FALSE;
                gHostsDownload = TRUE;
                self->next = SCREEN_DOWNLOAD;
                gNetGameKind = 3;
                gTrophyRace = FALSE;
                gTajRace = FALSE;
                self->nextSheet = SHEET_NONE;
            }
            break;
        }
        break;
    case SHEET_OPTIONS:
        switch (self->chosen) {
        case 0:
            break;
        case 1:
            self->nextPage = PAGE_SETTINGS;
            break;
        case 2:
            self->nextPage = PAGE_RACE_OPTIONS;
            break;
        }
        break;
    case SHEET_CARD:
        switch (self->chosen) {
        case 0:
            self->nextPage = PAGE_MANAGE;
            break;
        case 1:
            self->nextPage = PAGE_FILES;
            break;
        case 2:
            self->nextPage = PAGE_SHARE;
            gSharing = TRUE;
            break;
        }
        break;
    }
    self->wasLeaving = self->leaving;
    self->leaving = busy;
}

/* @implements ov2:020FDF40 ds frontMenuBuild
   puts up the present page */
void frontMenuBuild(FrontPages *self) {
    switch (self->page) {
    case PAGE_SHEETS:
        menuPagesSetPage(self, frontSheetsRun, frontRaceOptionsRunFirst[12]);
        break;
    case PAGE_SETTINGS:
        optionsEnter(self);
        menuPagesSetPage(self, frontOptionsRun, frontRaceOptionsRunFirst[10]);
        break;
    case PAGE_RACE_OPTIONS:
        raceOptionsStart(self);
        menuPagesSetPage(self, frontRaceOptionsRun, frontRaceOptionsRunFirst[2]);
        break;
    case PAGE_MANAGE:
        manageEnter(self);
        menuPagesSetPage(self, frontManageRun, frontRaceOptionsRunFirst[7]);
        break;
    case PAGE_FILES:
        filesEnter(self);
        menuPagesSetPage(self, frontFilesRun, frontRaceOptionsRunFirst[4]);
        break;
    case PAGE_SHARE:
        shareEnter(self);
        menuPagesSetPage(self, frontShareRun, frontRaceOptionsRunFirst[9]);
        break;
    }
    if (self->page == PAGE_SHEETS)
        frontMenuViewSheets(self);
    else
        frontMenuViewPage(self);
}

/* @implements ov2:020FE060 ds frontMenuViewPage
   the scene goes dark and the camera away from the figure */
void frontMenuViewPage(FrontPages *self) {
    self->lightWanted = 0x4CD;
    frontSetCamera(self, 1, 1, 0x100);
}

/* @implements ov2:020FE0A4 ds frontMenuViewSheets */
void frontMenuViewSheets(FrontPages *self) {
    self->lightWanted = 0x1000;
    frontSetCamera(self, 0, 1, 0x100);
}

/* @implements ov2:020FE0E8 ds frontMenuStepLight */
void frontMenuStepLight(FrontPages *self) {
    fx32 before = self->light;
    self->light = fxStep(before, self->lightWanted, 0xCD);
    if (before != self->light) {
        s32 brightness = -FX_MulFunc(0x1000 - self->light, 16);
        G2_SetBlendBrightness(1, brightness);
        if (self->light == 0x1000)
            menuSignCome(self->glass);
        else
            menuSignGo(self->glass);
    }
}

/* @implements ov2:020FE144 ds frontMenuStopSound */
void frontMenuStopSound(FrontPages *self) {
    if (self->sound && soundIsPlaying(self->sound))
        soundStop(self->sound);
    self->sound = 0;
}

/* @implements ov2:020FE16C ds frontMenuMakeHelp
   an empty line for the help, shared by all pages */
void frontMenuMakeHelp(FrontPages *self) {
    menuLabelPointerRelease(&self->help);
    self->help = (MenuLabel *) objectListMakeOwn(self->objects, MENU_LABEL, 4, 0x80000, 0xA0000, 0);
}

/* @implements ov2:020FE1A4 ds frontMenuDestroy */
FrontPages *frontMenuDestroy(FrontPages *self) {
    tallSceneDestroy(self->view);
    menuPageDestroyBase(self);
    return self;
}

/* @implements ov2:020FE1BC ds frontMenuDelete */
FrontPages *frontMenuDelete(FrontPages *self) {
    tallSceneDestroy(self->view);
    menuPageDestroyBase(self);
    objectFree(self);
    return self;
}

/* @implements ov2:020FE1DC ds frontMenuMakerDestroy */
void *frontMenuMakerDestroy(void *self) {
    sceneMakerDestroy(self);
    return self;
}

/* @implements ov2:020FE1E8 ds frontMenuMake */
FrontPages *frontMenuMake(void) {
    FrontPages *self = (FrontPages *) objectNew(sizeof(FrontPages));
    if (self)
        self = frontMenuInit(self);
    return self;
}
}
