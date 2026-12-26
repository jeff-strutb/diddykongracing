/* pausemenu.cpp: the pause menu of races, challenges and the adventure's hub. START opens it: both screens fade, the
   items come up as texts under a bar with two marks at its ends, and at the end the race goes on or the player leaves
   for the screen he came from. In the hub the panel with what he has won stands on the other screen, and one more page
   has the statistics. A match with friends has the question whether to quit and nothing else. */
#include "ds.h"
#include "nitro.h"
#include "menuparts.h"
#include "statuspanel.h"

enum {
    PAUSE_RACE, PAUSE_QUIT, PAUSE_RESTART, PAUSE_HUB, PAUSE_HUB_CHALLENGE, PAUSE_STATS, PAUSE_HUB_QUIT,
    PAUSE_END_CHALLENGE
};
#define STATS 10
#define LINE_HEIGHT 15
#define TRACK_GOLDEN 0x85

struct PauseRacer {
    virtual void v00(); virtual void v04(); virtual void v08(); virtual void v0C(); virtual void v10();
    virtual void v14(); virtual void v18(); virtual void v1C(); virtual void v20(); virtual void v24();
    virtual void v28(); virtual void v2C(); virtual void v30(); virtual void v34(); virtual void v38();
    virtual void v3C(); virtual void v40(); virtual void stop();       /* +44 */
};

/* made by one of three objects with the numbers 10E, 10F and 110 */
typedef struct { u8 pad00[0xAC]; u8 ended; } PauseChallenge;

struct PauseMenu : Actor {
    KeyListener keys;                           /* 048 */
    u8 pad58[4];
    KeyRepeat up, down;                         /* 05C */
    SpriteGroup sprites;                        /* 07C */
    Sprite *title;                              /* 088 */
    u8 inHub;                                   /* 08C */
    u8 pad8D[3];
    s32 panelScreen;                            /* 090: the menu itself is on the other */
    Sprite *items[4];                           /* 094 */
    Sprite *bar;                                /* 0A4 */
    Sprite *leftMark, *rightMark;               /* 0A8 */
    Sprite *message;                            /* 0B0 */
    u8 itemCount;                               /* 0B4 */
    u8 selected;                                /* 0B5 */
    u8 page;                                    /* 0B6 */
    u8 nextPage;                                /* 0B7 */
    u8 quit;                                    /* 0B8: the race does not go on */
    u8 restart;                                 /* 0B9: it begins again */
    u8 inChallenge;                             /* 0BA */
    u8 padBB;
    s16 brightness[2];                          /* 0BC: of the screens before the pause */
    s16 wanted[2];                              /* 0C0: and what they were on the way to */
    s16 fadeSpeed;                              /* 0C4 */
    u8 padC6[2];
    Sprite *statNames[STATS];                   /* 0C8 */
    Sprite *statValues[STATS];                  /* 0F0 */
    StatusPanel *panel;                         /* 118 */

    void pauseMenuClose();
    void pauseMenuControl();
    void pauseMenuFadeOut();
    void pauseMenuLeave();
    void pauseMenuLeaveMatch();
    void pauseMenuPutUp();
    void pauseMenuStayOff();
    void pauseMenuWait();
};

typedef struct { s32 f0; PauseMenu *menu; } PauseInstance;

extern "C" {

extern u8 vtPauseMenu[];
extern PauseInstance gPauseInstance;

/* The states the menu is compared with or put into, one constant for each place that names one. */
typedef void (PauseMenu::*PauseMenuState)();
PauseMenuState pauseStateWaitStart = &PauseMenu::pauseMenuWait;
PauseMenuState pauseStateWaitDraw = &PauseMenu::pauseMenuWait;
PauseMenuState pauseStateWaitAfter = &PauseMenu::pauseMenuWait;
PauseMenuState pauseStateOn = &PauseMenu::pauseMenuWait;
PauseMenuState pauseStateOff = &PauseMenu::pauseMenuStayOff;
PauseMenuState pauseStateCloseRace = &PauseMenu::pauseMenuClose;
PauseMenuState pauseStateCloseHub = &PauseMenu::pauseMenuClose;
PauseMenuState pauseStateCloseHubChallenge = &PauseMenu::pauseMenuClose;
PauseMenuState pauseStateCloseRestart = &PauseMenu::pauseMenuClose;
PauseMenuState pauseStateCloseNoBack = &PauseMenu::pauseMenuClose;
PauseMenuState pauseStateCloseNo = &PauseMenu::pauseMenuClose;
PauseMenuState pauseStateCloseHubQuit = &PauseMenu::pauseMenuClose;
PauseMenuState pauseStateCloseChallenge = &PauseMenu::pauseMenuClose;
PauseMenuState pauseStateOffOpen = &PauseMenu::pauseMenuStayOff;
PauseMenuState pauseStateOffDraw = &PauseMenu::pauseMenuStayOff;
PauseMenuState pauseStateControl = &PauseMenu::pauseMenuControl;
PauseMenuState pauseStateCloseStart = &PauseMenu::pauseMenuClose;
PauseMenuState pauseStateCloseQuit = &PauseMenu::pauseMenuClose;
PauseMenuState pauseStateCloseBack = &PauseMenu::pauseMenuClose;
PauseMenuState pauseStateLeave = &PauseMenu::pauseMenuLeave;
PauseMenuState pauseStateFadeOut = &PauseMenu::pauseMenuFadeOut;
PauseMenuState pauseStateNetwork = &PauseMenu::pauseMenuLeaveMatch;
PauseMenuState pauseStateOpen = &PauseMenu::pauseMenuPutUp;
PauseMenuState pauseStateWaitNetwork = &PauseMenu::pauseMenuWait;

extern const s16 pauseStatNames[STATS];
extern const u16 pauseTextDash[];               /* the text "-" */
extern u8 gPlayTime[];                         /* the clock of the adventure */
extern u8 gameProgress[];                         /* the progress in the adventure */
extern s32 gRaceKind;                          /* the kind of game */
extern s32 gameKind;
extern u8 gameState;
extern u8 gNetPlayersLeft;
extern s32 gLevel;                          /* the track */
extern u8 gTrophyRace;                           /* a trophy race */
extern u8 gIsDownloaded;                           /* the console goes off at the end of a match */
extern u8 gOverInternet;                           /* a match over the internet */
extern PauseRacer *gRacers[];

BOOL sceneIsRace(s32 track);
BOOL sceneIsTajRace(s32 track);
void netSessionClose(void);
void netSessionReset(void);
BOOL netSessionIsIdle(void);
void wirelessShowErrors(s32 a);
void *objectListFindKind(void *actors, s32 kind);    /* the first of the kind */
void *objectListFindNext(void *actors);              /* the next */
void objSetPriority(s32 depth);
s32 objGetPriority(void);
void objRedrawAll(void);
void textFromNumber(s32 number, u16 *to);
void longTimeToAscii(u32 time, char *to);
void musicPause(s32 paused);
void soundLeaveGroup(s32 sound, s32 a);
void soundPauseGroup(s32 a);
void soundResumeGroup(s32 a);
void *objectNewTagged(u32 size, s32 tag);
s32 itemGetNameText(s32 weapon);
void racerSetControl(PauseRacer *racer, s32 a);
void racerGiveToComputer(PauseRacer *racer, s32 a);
s32 characterGetName(s32 driver);
BOOL sceneIsWorld(s32 track);
BOOL sceneIsBoss(s32 track);
BOOL sceneIsArena(s32 track);
BOOL sceneIsCoinRace(s32 track);
BOOL sceneIsSilverCoins(s32 track);
void gameLeaveNet(void);
void freezeAdd(s32 screens, s32 a);
s32 freezeIsOn(void);
s32 freezeHas(s32 a);
u32 progressGetPlayed0(void *progress);
u32 progressGetPlayed1(void *progress);
u32 progressGetPlayed2(void *progress);
u32 progressGetPlayed3(void *progress);
u32 progressGetPlayed4(void *progress);
u32 progressGetPlayed5(void *progress);
s32 progressGetFavourite(void *progress);
s32 progressGetFavouriteItem(void *progress);
s32 progressGetRaces(void *progress);
s32 progressGetWins(void *progress);
s32 trackOfScene(s32 track);
s32 trackGetWorld(s32 a);
void playTimeKeep(void *clock);
void gameSceneFadeTo(struct GameMode *mode, s32 screen, s32 to, s32 how);
void gameSceneStopFade(struct GameMode *mode, s32 screen);
void gameSceneSetFade(struct GameMode *mode, s32 screen, s32 brightness, s32 how);
s32 gameSceneGetFade(struct GameMode *mode, s32 screen);
s32 gameSceneGetFadeTo(struct GameMode *mode, s32 screen);
s32 gameSceneGetFadeStep(struct GameMode *mode);
void gameSceneSetFadeStep(struct GameMode *mode, s32 speed);
s32 trophyGetPlace(void);
void nameTagsHide(void);
void nameTagsShow(void);
void textBoxHide(void *object);
void textBoxShow(void *object);
void raceEnd(struct GameMode *mode);
void raceSetNext(struct GameMode *mode, s32 next);
void raceSaveResult(struct GameMode *mode, s32 a);
void arenaSetNextScene(struct GameMode *mode, s32 next);
void arenaLeave(struct GameMode *mode);
void touchRaceSetNextLevel(struct GameMode *mode, s32 next);
void touchRaceLeave(struct GameMode *mode);
void hubLeaveTo(struct GameMode *mode, s32 next, s32 a);
void bossRaceLeave(struct GameMode *mode);
void bossRaceSetNextLevel(struct GameMode *mode, s32 next);
s32 playersGetLocal(void);
BOOL playersAreMany(void);

void pauseMenuClear(PauseMenu *self);
s32 pauseMenuGetItemY(PauseMenu *self, s32 item);
void pauseMenuPlaceMarks(PauseMenu *self);
void pauseMenuSelect(PauseMenu *self, s32 item);
void pauseMenuShowPage(PauseMenu *self, s32 page);
void pauseMenuSetPage(PauseMenu *self, s32 page);
void pauseMenuSetMessage(PauseMenu *self, s32 text);
void pauseEndChallenge(void);
void pauseMenuShowStats(PauseMenu *self);
void pauseMenuOpen(PauseMenu *self);
void pauseMenuSetEnabled(PauseMenu *self, s32 on);

static inline PauseMenuState pauseMenuGetState(PauseMenu *self) { return (PauseMenuState) self->state; }

/* @implements main:0204F0DC ds pauseMenuInit
   the game's mistake: 10 bytes are cleared where the two lists have 10 pointers */
PauseMenu *pauseMenuInit(PauseMenu *self)
{
    objectInit(self);
    *(void **) self = vtPauseMenu;
    self->keys.prev = NULL;
    self->keys.next = NULL;
    self->keys.pressed = 0;
    self->keys.held = 0;
    self->keys.mask = KEYS_ALL;
    keyRepeatInit(&self->up);
    keyRepeatInit(&self->down);
    spriteListInit(&self->sprites);
    self->itemCount = 0;
    self->selected = 0;
    self->leftMark = NULL;
    self->rightMark = NULL;
    self->bar = NULL;
    self->quit = FALSE;
    self->restart = FALSE;
    self->message = NULL;
    MI_CpuFill8(self->statNames, 0, STATS);
    MI_CpuFill8(self->statValues, 0, STATS);
    gPauseInstance.menu = self;
    return self;
}

/* @implements main:0204F178 ds pauseMenuDestroy */
PauseMenu *pauseMenuDestroy(PauseMenu *self)
{
    *(void **) self = vtPauseMenu;
    spriteListRemoveAll(&self->sprites, 1);
    padRemoveUser(&gPad, &self->keys);
    gPauseInstance.menu = NULL;
    spriteListDestroy(&self->sprites);
    objectDestroy2(self);
    return self;
}

/* @implements main:0204F1B8 ds pauseMenuDelete */
PauseMenu *pauseMenuDelete(PauseMenu *self)
{
    *(void **) self = vtPauseMenu;
    spriteListRemoveAll(&self->sprites, 1);
    padRemoveUser(&gPad, &self->keys);
    gPauseInstance.menu = NULL;
    spriteListDestroy(&self->sprites);
    objectDestroy2(self);
    objectFree(self);
    return self;
}

/* @implements main:0204F200 ds pauseMenuStart */
void pauseMenuStart(PauseMenu *self)
{
    padAddUser(&gPad, &self->keys, 5);
    self->keys.mask = KEY_START;
    self->inHub = sceneIsWorld(gLevel);
    if (self->inHub) {
        self->page = self->inChallenge ? PAUSE_HUB_CHALLENGE : PAUSE_HUB;
        self->panelScreen = 1;
    } else if (sceneIsSilverCoins(gLevel) || (gRaceKind == 3 && gLevel == TRACK_GOLDEN)) {
        self->page = PAUSE_RACE;
        self->panelScreen = 1;
    } else {
        self->page = PAUSE_RACE;
        self->panelScreen = 0;
    }
    self->nextPage = self->page;
    objectSetState(self, (ActorState) pauseStateWaitStart);
}

/* @implements main:0204F2B4 ds pauseMenuUpdate */
void pauseMenuUpdate(PauseMenu *self)
{
    padReadUser(&gPad, &self->keys);
    if (self->nextPage != self->page) {
        pauseMenuShowPage(self, self->nextPage);
        self->page = self->nextPage;
    }
    if (!freezeHas(4)) {
        (self->*self->state)();
        if (pauseStateWaitDraw != pauseMenuGetState(self) && pauseStateOffDraw != pauseMenuGetState(self)) {
            freezeAdd((playersAreMany() ? 2 : 0) | 1, 0);
            spriteListDraw(&self->sprites);
        }
    }
}

/* @implements main:0204F39C ds pauseMenuSetEnabled */
void pauseMenuSetEnabled(PauseMenu *self, s32 on)
{
    if (on) {
        self->keys.mask = KEY_START;
        objectSetState(self, (ActorState) pauseStateOn);
    } else {
        self->keys.mask = 0;
        objectSetState(self, (ActorState) pauseStateOff);
    }
}

/* @implements main:0204F3D0 ds pauseMenuAddItem */
void pauseMenuAddItem(PauseMenu *self, s32 text)
{
    Sprite *sprite = spriteListAddText(&self->sprites, textGet(text, 0), 2, 1 - self->panelScreen);

    spriteSetPriority(sprite, 0);
    self->items[self->itemCount] = sprite;
    self->itemCount++;
    for (s32 i = 0; i < self->itemCount; i++) {
        textSpriteCentreAt(self->items[i], 0x80, pauseMenuGetItemY(self, i) + 2);
    }
}

/* @implements main:0204F450 ds pauseMenuClear */
void pauseMenuClear(PauseMenu *self)
{
    for (s32 i = 0; i < self->itemCount; i++) {
        SPRITE_DROP(self->items[i])
    }
    self->itemCount = 0;
    SPRITE_DROP(self->rightMark)
    SPRITE_DROP(self->leftMark)
    for (s32 i = 0; i < STATS; i++) {
        SPRITE_DROP(self->statNames[i])
        SPRITE_DROP(self->statValues[i])
    }
}

/* @implements main:0204F4FC ds pauseMenuGetItemY */
s32 pauseMenuGetItemY(PauseMenu *self, s32 item)
{
    s32 y;

    if (self->page == PAUSE_STATS) {
        return 0xAD;
    }
    y = (item - (self->itemCount >> 1)) * 32;
    if (!(self->itemCount & 1)) {
        y += 16;
    }
    if (self->message != NULL) {
        y += 32;
    }
    return y + 0x60;
}

/* @implements main:0204F530 ds pauseMenuDrawBars */
void pauseMenuDrawBars(PauseMenu *self)
{
    if (self->bar == NULL) {
        self->bar = spriteListAddAt(&self->sprites, 0xD0B, 0xD09, 0x10E, 0xDC, 1 - self->panelScreen);
    }
    for (s32 i = 0; i < self->itemCount; i++) {
        spriteDrawAt(self->bar, 0x80, pauseMenuGetItemY(self, i), 0);
    }
}

/* @implements main:0204F5A0 ds pauseMenuChoose */
void pauseMenuChoose(PauseMenu *self, s32 item)
{
    switch (self->page) {
    case PAUSE_RACE:
        switch (item) {
        case 0:
            objectSetState(self, (ActorState) pauseStateCloseRace);
            break;
        case 1:
            pauseMenuSetPage(self, PAUSE_RESTART);
            break;
        case 2:
            pauseMenuSetPage(self, PAUSE_QUIT);
            break;
        }
        break;
    case PAUSE_HUB:
        switch (item) {
        case 0:
            objectSetState(self, (ActorState) pauseStateCloseHub);
            break;
        case 1:
            pauseMenuSetPage(self, PAUSE_STATS);
            break;
        case 2:
            pauseMenuSetPage(self, PAUSE_HUB_QUIT);
            break;
        }
        break;
    case PAUSE_HUB_CHALLENGE:
        switch (item) {
        case 0:
            objectSetState(self, (ActorState) pauseStateCloseHubChallenge);
            break;
        case 1:
            pauseMenuSetPage(self, PAUSE_END_CHALLENGE);
            break;
        case 2:
            pauseMenuSetPage(self, PAUSE_STATS);
            break;
        case 3:
            pauseMenuSetPage(self, PAUSE_HUB_QUIT);
            break;
        }
        break;
    case PAUSE_STATS:
        if (self->inChallenge) {
            pauseMenuSetPage(self, PAUSE_HUB_CHALLENGE);
        } else {
            pauseMenuSetPage(self, PAUSE_HUB);
        }
        break;
    case PAUSE_RESTART:
        switch (item) {
        case 0:
            self->restart = TRUE;
            self->quit = TRUE;
            objectSetState(self, (ActorState) pauseStateCloseRestart);
            break;
        case 1:
            pauseMenuSetPage(self, PAUSE_RACE);
            break;
        }
        break;
    case PAUSE_QUIT:
        switch (item) {
        case 0:
            self->quit = TRUE;
            objectSetState(self, (ActorState) pauseStateCloseQuit);
            break;
        case 1:
            if (playersAreMany()) {
                objectSetState(self, (ActorState) pauseStateCloseNo);
            } else {
                pauseMenuSetPage(self, PAUSE_RACE);
            }
            break;
        }
        break;
    case PAUSE_HUB_QUIT:
        switch (item) {
        case 0:
            self->quit = TRUE;
            objectSetState(self, (ActorState) pauseStateCloseHubQuit);
            break;
        case 1:
            if (self->inChallenge) {
                pauseMenuSetPage(self, PAUSE_HUB_CHALLENGE);
            } else {
                pauseMenuSetPage(self, PAUSE_HUB);
            }
            break;
        }
        break;
    case PAUSE_END_CHALLENGE:
        switch (item) {
        case 0:
            pauseEndChallenge();
            objectSetState(self, (ActorState) pauseStateCloseChallenge);
            break;
        case 1:
            if (self->inChallenge) {
                pauseMenuSetPage(self, PAUSE_HUB_CHALLENGE);
            } else {
                pauseMenuSetPage(self, PAUSE_HUB);
            }
            break;
        }
        break;
    }
}

/* @implements main:0204F754 ds pauseMenuPlaceMarks */
void pauseMenuPlaceMarks(PauseMenu *self)
{
    spritePlace(self->leftMark, 0x28, pauseMenuGetItemY(self, self->selected));
    spritePlace(self->rightMark, 0xD8, pauseMenuGetItemY(self, self->selected));
}

/* @implements main:0204F798 ds pauseMenuSelect */
void pauseMenuSelect(PauseMenu *self, s32 item)
{
    self->selected = item;
    if (self->leftMark == NULL) {
        self->leftMark = spriteListAdd(&self->sprites, 0xD0C, 0xD0A, 1 - self->panelScreen);
        self->rightMark = spriteListAdd(&self->sprites, 0xD0C, 0xD0A, 1 - self->panelScreen);
        spriteSetFlags(self->leftMark, 1);
    }
    pauseMenuPlaceMarks(self);
}

/* @implements main:0204F7FC ds pauseMenuShowPage */
void pauseMenuShowPage(PauseMenu *self, s32 page)
{
    self->page = page;
    switch (page) {
    case PAUSE_RACE:
        pauseMenuAddItem(self, 0xCE5);
        if (!playersAreMany() && !gTrophyRace) {
            pauseMenuAddItem(self, 0x12EA);
        }
        pauseMenuAddItem(self, 0xCE7);
        pauseMenuSelect(self, 0);
        break;
    case PAUSE_HUB:
    case PAUSE_HUB_CHALLENGE:
        pauseMenuAddItem(self, 0xCE5);
        if (self->inChallenge) {
            pauseMenuAddItem(self, 0x14CB);
        }
        pauseMenuAddItem(self, 0xCE6);
        pauseMenuAddItem(self, 0xCE7);
        pauseMenuSelect(self, 0);
        break;
    case PAUSE_STATS:
        pauseMenuAddItem(self, 0xCE5);
        pauseMenuShowStats(self);
        pauseMenuSelect(self, 0);
        break;
    case PAUSE_QUIT:
    case PAUSE_RESTART:
    case PAUSE_HUB_QUIT:
    case PAUSE_END_CHALLENGE:
        if (gTrophyRace) {
            pauseMenuSetMessage(self, 0xF86);
        } else if (self->page == PAUSE_END_CHALLENGE) {
            pauseMenuSetMessage(self, 0x14EF);
        } else if (self->page == PAUSE_RESTART) {
            pauseMenuSetMessage(self, 0x1484);
        } else if (gIsDownloaded) {
            pauseMenuSetMessage(self, 0xF83);
        } else {
            pauseMenuSetMessage(self, 0xF85);
        }
        pauseMenuAddItem(self, 0xCE8);
        pauseMenuAddItem(self, 0xCE9);
        pauseMenuSelect(self, 1);
        break;
    }
}

/* @implements main:0204F934 ds pauseMenuSetPage
   the new page comes up in the next frame */
void pauseMenuSetPage(PauseMenu *self, s32 page)
{
    self->nextPage = page;
    SPRITE_DROP(self->message)
    pauseMenuClear(self);
}

/* @implements main:0204F95C ds pauseMenuSetMessage */
void pauseMenuSetMessage(PauseMenu *self, s32 text)
{
    Message *message = (Message *) objectNew(sizeof(Message));

    if (message != NULL) {
        message = gameTextInit(message, textGet(text, 0));
    }
    gameTextWrap(message, 0xD8, 2);
    self->message = spriteListAddText(&self->sprites, message->chars, 0x202, 1 - self->panelScreen);
    textSpriteCentreAt(self->message, 0x80, 0x32);
    if (message != NULL) {
        gameTextDestroy(message);
        objectFree(message);
    }
}

/* @implements main:0204F9C8 ds pauseEndChallenge */
void pauseEndChallenge(void)
{
    PauseChallenge *challenge = (PauseChallenge *) objectListFindKind(gObjects, 0x10E);

    if (challenge == NULL) {
        challenge = (PauseChallenge *) objectListFindKind(gObjects, 0x110);
    }
    if (challenge == NULL) {
        challenge = (PauseChallenge *) objectListFindKind(gObjects, 0x10F);
    }
    if (challenge != NULL) {
        challenge->ended = TRUE;
    }
}

/* @implements main:0204FA0C ds pauseMenuShowStats */
void pauseMenuShowStats(PauseMenu *self)
{
    u16 number[9];
    char time[10];
    s32 weapon;

    playTimeKeep(gPlayTime);
    for (s32 i = 0; i < STATS; i++) {
        self->statNames[i] = spriteListAddTextAt(&self->sprites, textGet(pauseStatNames[i], 0), 2, 10,
                                           6 + i * LINE_HEIGHT, 1 - self->panelScreen);
    }
    longTimeToAscii(progressGetPlayed0(gameProgress), time);
    self->statValues[0] = spriteListAddAsciiAt(&self->sprites, (const u16 *) time, 2, 0xAA, 6, 1 - self->panelScreen);
    longTimeToAscii(progressGetPlayed1(gameProgress), time);
    self->statValues[1] = spriteListAddAsciiAt(&self->sprites, (const u16 *) time, 2, 0xAA, 0x15, 1 - self->panelScreen);
    longTimeToAscii(progressGetPlayed2(gameProgress), time);
    self->statValues[2] = spriteListAddAsciiAt(&self->sprites, (const u16 *) time, 2, 0xAA, 0x24, 1 - self->panelScreen);
    longTimeToAscii(progressGetPlayed3(gameProgress), time);
    self->statValues[3] = spriteListAddAsciiAt(&self->sprites, (const u16 *) time, 2, 0xAA, 0x33, 1 - self->panelScreen);
    longTimeToAscii(progressGetPlayed4(gameProgress), time);
    self->statValues[4] = spriteListAddAsciiAt(&self->sprites, (const u16 *) time, 2, 0xAA, 0x42, 1 - self->panelScreen);
    longTimeToAscii(progressGetPlayed5(gameProgress), time);
    self->statValues[5] = spriteListAddAsciiAt(&self->sprites, (const u16 *) time, 2, 0xAA, 0x51, 1 - self->panelScreen);
    textFromNumber(progressGetRaces(gameProgress), number);
    self->statValues[6] = spriteListAddTextAt(&self->sprites, number, 2, 0xAA, 0x60, 1 - self->panelScreen);
    textFromNumber(progressGetWins(gameProgress), number);
    self->statValues[7] = spriteListAddTextAt(&self->sprites, number, 2, 0xAA, 0x6F, 1 - self->panelScreen);
    self->statValues[8] = spriteListAddTextAt(&self->sprites, textGet(characterGetName(progressGetFavourite(gameProgress)), 0), 2,
                                        0xAA, 0x7E, 1 - self->panelScreen);
    weapon = progressGetFavouriteItem(gameProgress);
    self->statValues[9] = spriteListAddTextAt(&self->sprites,
                                        weapon == 0 ? pauseTextDash : textGet(itemGetNameText(weapon), 0), 2, 0xAA,
                                        0x8D, 1 - self->panelScreen);
}

/* @implements main:0204FC70 ds pauseMenuSetFade
   the fade that goes on when the pause ends */
void pauseMenuSetFade(PauseMenu *self, s32 to, s32 speed, s32 screen)
{
    self->wanted[screen] = to;
    self->fadeSpeed = speed;
}

/* @implements main:0204FC80 ds pauseMenuStayOff */
void pauseMenuStayOff(PauseMenu *self)
{
}

/* @implements main:0204FC84 ds pauseMenuWait */
void pauseMenuWait(PauseMenu *self)
{
    if (self->keys.pressed & KEY_START) {
        pauseMenuOpen(self);
    }
}

/* @implements main:0204FC98 ds pauseMenuOpen */
void pauseMenuOpen(PauseMenu *self)
{
    s32 can = !freezeIsOn() && pauseMenuGetState(self) != pauseStateOffOpen;

    if (can) {
        s32 sound;

        self->keys.mask = KEYS_ALL;
        objectSetState(self, (ActorState) pauseStateFadeOut);
        sound = soundPlaySimple(0x11E, FX_ONE, 4, 0);
        if (sound != 0) {
            soundLeaveGroup(sound, 1);
        }
    }
}

/* @implements main:0204FD28 ds pauseMenuPutUp */
void pauseMenuPutUp(PauseMenu *self)
{
    if (objectIsNewState(self)) {
        gameSceneSetFade(gScene, 0, gameSceneGetFade(gScene, 0), 0);
        gameSceneSetFade(gScene, 1, gameSceneGetFade(gScene, 1), 0);
        if (self->inHub) {
            StatusPanel *panel = (StatusPanel *) objectNewTagged(sizeof(StatusPanel), 0x35);

            if (panel != NULL) {
                panel = statusPanelInit(panel, &self->sprites, self->panelScreen);
            }
            self->panel = panel;
            if (self->inChallenge) {
                pauseMenuShowPage(self, PAUSE_HUB_CHALLENGE);
            } else {
                pauseMenuShowPage(self, PAUSE_HUB);
            }
        } else {
            s32 depth = objGetPriority();

            objSetPriority(0);
            if (playersAreMany()) {
                self->title = spriteListAddText(&self->sprites, textGet(0x983, 0), 4, self->panelScreen);
                textSpriteCentreAt(self->title, 0x80, 0x60);
                pauseMenuShowPage(self, PAUSE_QUIT);
            } else {
                self->title = spriteListAddText(&self->sprites, textGet(0xCEC, 0), 4, self->panelScreen);
                textSpriteCentreAt(self->title, 0x80, 0x60);
                pauseMenuShowPage(self, PAUSE_RACE);
            }
            objSetPriority(depth);
        }
        self->nextPage = self->page;
    }
    objectSetState(self, (ActorState) pauseStateControl);
    pauseMenuDrawBars(self);
}

/* @implements main:0204FE64 ds pauseMenuControl */
void pauseMenuControl(PauseMenu *self)
{
    s32 x;
    s32 y;

    if (self->keys.pressed & KEY_START) {
        soundMenuBack();
        objectSetState(self, (ActorState) pauseStateCloseStart);
    } else if (self->keys.pressed & KEY_B) {
        soundMenuBack();
        switch (self->page) {
        case PAUSE_RACE:
        case PAUSE_HUB:
        case PAUSE_HUB_CHALLENGE:
            objectSetState(self, (ActorState) pauseStateCloseBack);
            break;
        case PAUSE_QUIT:
        case PAUSE_RESTART:
            if (playersAreMany()) {
                objectSetState(self, (ActorState) pauseStateCloseNoBack);
            } else {
                pauseMenuSetPage(self, PAUSE_RACE);
            }
            break;
        case PAUSE_STATS:
        case PAUSE_HUB_QUIT:
            if (self->inChallenge) {
                pauseMenuSetPage(self, PAUSE_HUB_CHALLENGE);
            } else {
                pauseMenuSetPage(self, PAUSE_HUB);
            }
            break;
        }
    } else if (keyRepeatUpdate(&self->up, (self->keys.held & KEY_UP) ? TRUE : FALSE, 2)) {
        if (self->selected != 0) {
            soundMenuMove();
            pauseMenuSelect(self, self->selected - 1);
        }
    } else if (keyRepeatUpdate(&self->down, (self->keys.held & KEY_DOWN) ? TRUE : FALSE, 2)) {
        if (self->selected < self->itemCount - 1) {
            soundMenuMove();
            pauseMenuSelect(self, self->selected + 1);
        }
    } else if (self->keys.pressed & KEY_A) {
        soundMenuChoose();
        pauseMenuChoose(self, self->selected);
    } else if (touchIsPressed()) {
        touchGetPlace(&x, &y);
        for (s32 i = 0; i < self->itemCount; i++) {
            if (isNearMiddle(x, y, 0x80, pauseMenuGetItemY(self, i), 0x48, 12)) {
                if (self->selected == i) {
                    soundMenuChoose();
                    pauseMenuChoose(self, i);
                } else {
                    soundMenuMove();
                    pauseMenuSelect(self, i);
                }
            }
        }
    }
    pauseMenuDrawBars(self);
}

/* @implements main:02050020 ds pauseMenuClose */
void pauseMenuClose(PauseMenu *self)
{
    if (objectIsNewState(self)) {
        musicPause(0);
        soundResumeGroup(1);
    }
    SPRITE_DROP(self->title)
    SPRITE_DROP(self->bar)
    pauseMenuClear(self);
    SPRITE_DROP(self->message)
    spriteListClean(&self->sprites);

    StatusPanel *panel = self->panel;
    if (panel != NULL) {
        if (panel != NULL) {
            statusPanelDestroy(panel);
            objectFree(panel);
        }
        self->panel = NULL;
    }
    objectSetState(self, (ActorState) pauseStateLeave);
}

/* @implements main:020500C0 ds pauseMenuFadeOut
   the screens go half dark; the fade that was under way is kept for the end of the pause */
void pauseMenuFadeOut(PauseMenu *self)
{
    if (objectIsNewState(self)) {
        self->fadeSpeed = gameSceneGetFadeStep(gScene);
        self->brightness[0] = gameSceneGetFade(gScene, 0);
        self->wanted[0] = gameSceneGetFadeTo(gScene, 0);
        self->brightness[1] = gameSceneGetFade(gScene, 1);
        self->wanted[1] = gameSceneGetFadeTo(gScene, 1);
        nameTagsHide();
        musicPause(1);
        soundPauseGroup(1);
    }
    gameSceneSetFadeStep(gScene, 0x333);
    if (self->brightness[0] > -10) {
        gameSceneFadeTo(gScene, 0, -10, 0);
    } else {
        gameSceneStopFade(gScene, 0);
    }
    if (self->brightness[1] > -10) {
        gameSceneFadeTo(gScene, 1, -10, 0);
    } else {
        gameSceneStopFade(gScene, 1);
    }
    if (!gameSceneIsFading(gScene)) {
        for (void *object = objectListFindKind(gObjects, 0xEE); object != NULL; object = objectListFindNext(gObjects)) {
            textBoxHide(object);
        }
        objectSetState(self, (ActorState) pauseStateOpen);
    }
}

/* the screen that follows, for each kind of place the game can be paused in */
static inline void pauseNextFromRace(struct GameMode *mode, s32 next)
{
    raceSetNext(mode, next);
    raceEnd(mode);
}

static inline void pauseNextFromBoss(struct GameMode *mode, s32 next)
{
    touchRaceSetNextLevel(mode, next);
    touchRaceLeave(mode);
}

static inline void pauseNextFromArena(struct GameMode *mode, s32 next)
{
    arenaSetNextScene(mode, next);
    arenaLeave(mode);
}

static inline void pauseNextFromTouch(struct GameMode *mode, s32 next)
{
    bossRaceSetNextLevel(mode, next);
    bossRaceLeave(mode);
}

/* @implements main:020501C8 ds pauseMenuLeave
   the race goes on, or the player leaves it for a place that hangs on the track and the kind of game */
void pauseMenuLeave(PauseMenu *self)
{
    if (objectIsNewState(self)) {
        gameSceneFadeTo(gScene, 0, self->brightness[0], 0);
        gameSceneFadeTo(gScene, 1, self->brightness[1], 0);
    }
    if (gameSceneIsFading(gScene)) {
        return;
    }
    self->keys.mask = KEY_START;
    nameTagsShow();
    if (!self->quit) {
        gameSceneSetFadeStep(gScene, self->fadeSpeed);
        gameSceneFadeTo(gScene, 0, self->wanted[0], 1);
        gameSceneFadeTo(gScene, 1, self->wanted[1], 1);
    } else {
        if (!sceneIsSilverCoins(gLevel)) {
            gRacers[playersGetLocal()]->stop();
            racerGiveToComputer(gRacers[playersGetLocal()], 0);
            racerSetControl(gRacers[playersGetLocal()], 1);
        }
        if (playersAreMany()) {
            objectSetState(self, (ActorState) pauseStateNetwork);
            return;
        }
        if (self->inHub) {
            playTimeKeep(gPlayTime);
            gameState = TRUE;
            hubLeaveTo(gScene, 9, 0);
        } else {
            s32 next = 0;

            if (sceneIsTajRace(gLevel)) {
                if (self->restart) {
                    next = gLevel;
                } else if (gameKind == 3) {
                    next = 9;
                } else {
                    switch (gLevel) {
                    case 0x8B: next = 0x79; break;
                    case 0x8C: next = 0x7A; break;
                    case 0x8D: next = 0x7B; break;
                    case 0x8E: next = 0x7C; break;
                    }
                }
                pauseNextFromRace(gScene, next);
            } else if (sceneIsRace(gLevel)) {
                raceSaveResult(gScene, next);
                if (gTrophyRace) {
                    next = trophyGetPlace();
                } else if (self->restart) {
                    next = gLevel;
                } else if (gameKind == 0 || gameKind == 2) {
                    next = trackGetWorld(trackOfScene(gLevel));
                } else {
                    next = 0x12;
                }
                pauseNextFromRace(gScene, next);
            } else if (sceneIsSilverCoins(gLevel)) {
                if (self->restart) {
                    next = gLevel;
                } else {
                    next = trackGetWorld(trackOfScene(gLevel));
                }
                pauseNextFromBoss(gScene, next);
            } else if (sceneIsArena(gLevel) || sceneIsCoinRace(gLevel)) {
                if (self->restart) {
                    next = gLevel;
                } else {
                    next = 0x12;
                }
                pauseNextFromArena(gScene, next);
            } else if (sceneIsBoss(gLevel)) {
                if (self->restart) {
                    next = gLevel;
                } else {
                    switch (gLevel) {
                    case 0x84: next = 0x79; break;
                    case 0x85: next = 0x7B; break;
                    case 0x86: next = 0x7A; break;
                    case 0x87: next = 0x7C; break;
                    case 0x88: next = 0x7E; break;
                    case 0x89: next = 0x7D; break;
                    }
                }
                pauseNextFromTouch(gScene, next);
            }
        }
    }
    objRedrawAll();
    for (void *object = objectListFindKind(gObjects, 0xEE); object != NULL; object = objectListFindNext(gObjects)) {
        textBoxShow(object);
    }
    if (sceneIsRace(gLevel)) {
        G2S_SetBlendAlpha(0, 4, 9, 7);
    } else if (sceneIsArena(gLevel) || sceneIsCoinRace(gLevel)) {
        G2S_SetBlendAlpha(2, 0x1D, 9, 7);
    }
    objectSetState(self, (ActorState) pauseStateWaitAfter);
}

/* @implements main:02050510 ds pauseMenuLeaveMatch
   says goodbye to the others first */
void pauseMenuLeaveMatch(PauseMenu *self)
{
    BOOL ready;

    if (objectIsNewState(self)) {
        wirelessShowErrors(0);
        netSessionReset();
        gNetPlayersLeft = 0;
    }
    if (netSessionIsIdle() && !gOverInternet) {
        netSessionClose();
    }
    if (gOverInternet) {
        ready = netSessionIsIdle();
    } else {
        ready = !playersAreMany() ? TRUE : FALSE;
    }
    if (ready) {
        if (sceneIsRace(gLevel) || sceneIsTajRace(gLevel)) {
            struct GameMode *mode = gScene;

            pauseNextFromRace(mode, gOverInternet ? 13 : 9);
        } else if (sceneIsArena(gLevel) || sceneIsCoinRace(gLevel)) {
            struct GameMode *mode = gScene;

            pauseNextFromArena(mode, gOverInternet ? 13 : 9);
        }
        if (gIsDownloaded) {
            PM_ForceToPowerOff();
        } else {
            objectSetState(self, (ActorState) pauseStateWaitNetwork);
        }
        gameLeaveNet();
    }
}

/* @implements main:02050604 ds pauseSetEnabled */
void pauseSetEnabled(s32 on)
{
    if (gPauseInstance.menu != NULL) {
        pauseMenuSetEnabled(gPauseInstance.menu, on);
    }
}

/* @implements main:0205061C ds pauseGetMenu */
PauseMenu *pauseGetMenu(void)
{
    return gPauseInstance.menu;
}

}
