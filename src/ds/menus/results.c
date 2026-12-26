/* results.c: the results screen: its beginning and its end. At the beginning the points of the places are added, the
   winner's count goes up and the kind of screen that follows is chosen from the kind of game. */
#include "ds.h"
#include "nitro.h"
#include "results.h"

#pragma optimize_for_size on

extern const void *const vtResults[];
extern const s32 resultsPlacePoints[];                      /* points of a place: 9 7 5 3 1 0 0 0 */
extern void *gNet;                                /* the connection to the others */
extern u8 gInNetGame;
extern u8 gTrophyRace;                                   /* a tournament */
extern u8 gTajRace;                                   /* a cup of races */
extern u8 gIsDownloaded;
extern u8 gOverInternet;                                   /* over the internet */
extern s32 gVehicle;                                  /* the vehicle */
extern s32 gameData, newRecordLapBy, newRecordLap;
extern u8 gTimeTrialNews, gGhostBeaten;
extern s32 gSceneAfter;
extern s32 gNetGameKind;                                  /* the kind of game */
extern s32 gLastScene;                                  /* the level just raced */
extern s32 gameKind;
extern s32 gameGetWins[8];                               /* wins of each racer */
extern s32 gameSlots[8];                               /* who each racer is among the rivals, or -1 */
extern s32 gameGetPoints[8];                               /* points of each racer */
extern u8 gPlayTime[];
extern RaceResult gRaceTimes[8];
extern RivalRecords gameFriends;

BOOL playersAreMany(void);
s32 playersGetLocalSlot(void);
BOOL trophyIsOver(void);
BOOL netSessionIsConnected(s32 racer);
s32 netSessionGetConnected(void);
s32 trackOfScene(s32 level);
BOOL sceneIsArena(s32 level);
BOOL sceneIsCoinRace(s32 level);
void saveGame(void);
void saveCommon(void);
void playTimeKeep(void *self);
void wirelessShowErrors(s32 on);
void netMessagesListen(void *link, s32 kind, void *fn, void *arg);
void netMessagesUnlisten(void *link, s32 kind, void *fn);
void *spriteListAddAt(void *sprites, s32 frame, s32 palette, s32 x, s32 y, s32 screen);
void bgSetDestroy(Backdrop *self);
void bgSetLoadNumber(Backdrop *self, s32 file, s32 screen);
void bgSetScroll(Backdrop *self, s32 x, s32 y);
void bgSetFlush(Backdrop *self);
void mainSceneDestroy(void *self);
void objectFree(void *self);
void menuPageDestroyBase(void *self);
void menuPageStart(void *self);
void menuPageFadeIn(void *self);
void resultsBuild(Results *self);
void resultsClear(Results *self);
void resultsReadRecords(Results *self);
void resultsSort(Results *self, s32 how);
void resultsClearRows(Results *self);
void resultsGiveTrophy(Results *self, s32 how);
void resultsHear(void);
void resultsButtonsRemove(ResultsList *self, void *node);
void resultsMarksRemove(ResultsList *self, void *node);

ResultsList *resultsListDestroy(ResultsList *self);
ResultsList *resultsRowsDestroy(ResultsList *self);

/* @implements ov2:020E6934 ds resultsDestroy */
Results *resultsDestroy(Results *self)
{
    self->vt = vtResults;
    resultsClear(self);
    if (gNet != NULL) {
        netMessagesUnlisten(gNet, 8, resultsHear);
    }
    if (!gOverInternet) {
        wirelessShowErrors(1);
    }
    gameData = -1;
    newRecordLapBy = -1;
    newRecordLap = -1;
    gGhostBeaten = 0;
    gTimeTrialNews = 0;
    resultsListDestroy(&self->answers);
    resultsListDestroy(&self->buttons);
    resultsRowsDestroy(&self->marks);
    mainSceneDestroy(self->particleScene);
    bgSetDestroy(&self->backdropB);
    bgSetDestroy(&self->backdropA);
    menuPageDestroyBase(self);
    return self;
}

/* @implements ov2:020E69E8 ds resultsDelete */
Results *resultsDelete(Results *self)
{
    self->vt = vtResults;
    resultsClear(self);
    if (gNet != NULL) {
        netMessagesUnlisten(gNet, 8, resultsHear);
    }
    if (!gOverInternet) {
        wirelessShowErrors(1);
    }
    gameData = -1;
    newRecordLapBy = -1;
    newRecordLap = -1;
    gGhostBeaten = 0;
    gTimeTrialNews = 0;
    resultsListDestroy(&self->answers);
    resultsListDestroy(&self->buttons);
    resultsRowsDestroy(&self->marks);
    mainSceneDestroy(self->particleScene);
    bgSetDestroy(&self->backdropB);
    bgSetDestroy(&self->backdropA);
    menuPageDestroyBase(self);
    objectFree(self);
    return self;
}

/* @implements ov2:020E6AA0 ds resultsListDestroy */
ResultsList *resultsListDestroy(ResultsList *self)
{
    while (self->head != NULL) {
        resultsButtonsRemove(self, self->head);
    }
    return self;
}

/* @implements ov2:020E6AB8 ds resultsRowsDestroy */
ResultsList *resultsRowsDestroy(ResultsList *self)
{
    while (self->head != NULL) {
        resultsMarksRemove(self, self->head);
    }
    return self;
}

/* @implements ov2:020E6AD0 ds resultsStart
   gives the points and the wins, keeps the record against each rival, and chooses what the screen offers next */
void resultsStart(Results *self)
{
    s32 frame, palette;

    menuPageStart(self);
    self->saveAfter = 0;
    self->nextLevel = gSceneAfter;
    self->lastPlace = 0;
    for (s32 i = 0; i < 8; i++) {
        s32 place = gRaceTimes[i].place;

        if (place != -1) {
            if (gTrophyRace && gRaceTimes[i].time != -1) {
                gameGetPoints[i] += resultsPlacePoints[place];
            }
            if (place + 1 > self->lastPlace) {
                self->lastPlace = place + 1;
            }
        }
    }
    if (playersAreMany() || gTrophyRace) {
        s32 how = 2;

        if (gTrophyRace) {
            how = 1;
        }
        if (!gTrophyRace || trophyIsOver()) {
            resultsSort(self, how);
            if (!gTrophyRace) {
                s32 racer = self->order[0];

                if (!playersAreMany() || netSessionIsConnected(racer)) {
                    gameGetWins[racer]++;
                }
            } else {
                s32 wins = 3;
                s32 points = gameGetPoints[self->order[0]];

                for (s32 i = 0; i < self->count; i++) {
                    s32 racer = self->order[i];

                    if (!playersAreMany() || netSessionIsConnected(racer)) {
                        gameGetWins[racer] += wins;
                        switch (wins) {
                        case 3:
                            self->colours[racer] = 0x88888;
                            break;
                        case 2:
                            self->colours[racer] = 0x44444;
                            break;
                        case 1:
                            self->colours[racer] = 0x22222;
                            break;
                        default:
                            self->colours[racer] = 0x11111;
                            break;
                        }
                    } else {
                        self->colours[racer] = 0;
                    }
                    if (i == 7) {
                        break;
                    }
                    {
                        s32 next = gameGetPoints[self->order[i + 1]];

                        if (next != points) {
                            if (next < points) {
                                points = next;
                                wins--;
                            } else {
                                wins = 0;
                            }
                        }
                    }
                    if (wins == 0) {
                        break;
                    }
                }
            }
        }
    }
    self->track = trackOfScene(gLastScene);
    resultsReadRecords(self);
    resultsClearRows(self);
    self->smoothFade = 0;
    palette = frame = -1;
    self->kind = 1;
    self->nextKind = 0;
    if ((gameKind == 0 || gameKind == 2) && !gTrophyRace && !playersAreMany()) {
        if (gTajRace) {
            self->kind = 4;
        } else {
            self->kind = 3;
        }
    } else if (gameKind == 1 && gTajRace && !playersAreMany()) {
        self->kind = 5;
    } else if (gameKind == 3) {
        self->kind = 6;
    } else if (gTrophyRace && !playersAreMany()) {
        self->kind = 7;
        if (trophyIsOver()) {
            resultsGiveTrophy(self, 0);
        }
    } else if (sceneIsArena(gLastScene)) {
        self->kind = 10;
        if (gLastScene == 0x80) {
            frame = 0x87D;
            palette = 0x87E;
        } else if (gLastScene == 0x83) {
            frame = 0xE91;
            palette = 0xE92;
        }
    } else if (sceneIsCoinRace(gLastScene)) {
        self->kind = 11;
        frame = 0xE91;
        palette = 0xE92;
    } else if (playersAreMany()) {
        if (gTrophyRace) {
            self->kind = 8;
            if (trophyIsOver()) {
                resultsGiveTrophy(self, 1);
            }
        } else {
            self->kind = 9;
        }
    }
    if (frame != -1 && palette != -1) {
        self->markPictures[0] = spriteListAddAt(self->sprites, frame, palette, -0x32, -0x32, 0);
        self->markPictures[1] = spriteListAddAt(self->sprites, frame, palette, -0x32, -0x32, 1);
    }
    self->pressed = 0;
    self->question = 0;
    self->buttonsGo = 0;
    self->buttonsX = 0x80;
    self->arrows[0] = NULL;
    self->arrows[1] = NULL;
    self->selected = NULL;
    self->trackCopy = NULL;
    self->trackSaved = 0;
    if (gNet != NULL) {
        netMessagesListen(gNet, 8, resultsHear, self);
    }
    if (!gOverInternet && playersAreMany()) {
        wirelessShowErrors(0);
    }
    if (playersAreMany()) {
        self->players = netSessionGetConnected();
    }
    self->agreed = 0;
    self->sentAt = 0;
    self->end = 0;
    self->jingle = 0;
    self->jingleVolume = 0x800;
    if (playersAreMany() && !gIsDownloaded && !gInNetGame && (!gTrophyRace || trophyIsOver())) {
        s32 me = playersGetLocalSlot();

        for (s32 i = 0; i < 8; i++) {
            if (gameSlots[i] != -1) {
                if (gTrophyRace ? gameGetPoints[me] > gameGetPoints[i] : gRaceTimes[me].place < gRaceTimes[i].place) {
                    gameFriends.rivals[gameSlots[i]].won[gNetGameKind]++;
                } else if (gTrophyRace ? gameGetPoints[me] < gameGetPoints[i] : gRaceTimes[me].place > gRaceTimes[i].place) {
                    gameFriends.rivals[gameSlots[i]].lost[gNetGameKind]++;
                }
            }
        }
        saveCommon();
    }
    if (self->saveAfter && !gIsDownloaded) {
        playTimeKeep(gPlayTime);
        saveGame();
    }
    self->backdropsShown = 0;
    self->vehicle = gVehicle;
    resultsBuild(self);
}

/* @implements ov2:020E6FF0 ds resultsShowBackdrops
   puts up the two pictures behind the results once the screen is ready for them */
void resultsShowBackdrops(Results *self)
{
    menuPageFadeIn(self);
    if (self->entered != 0 && !self->backdropsShown) {
        bgSetLoadNumber(&self->backdropA, 0x54, 0);
        bgSetScroll(&self->backdropA, 0, 0);
        bgSetFlush(&self->backdropA);
        bgSetLoadNumber(&self->backdropB, 0x54, 1);
        bgSetScroll(&self->backdropB, 0, 0x100);
        bgSetFlush(&self->backdropB);
        self->backdropsShown = 1;
    }
}
