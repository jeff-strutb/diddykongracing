/* resultsscreen.cpp: the screen after a race. One object shows several boards after another: resultsBuild puts up the
   things of the present kind, resultsBringRows lets the racers or the lap times come in one by one, and resultsControl
   waits for a button, agrees with the other consoles on it, and goes on to the next board or leaves. */
#include "ds.h"
#include "nitro.h"
#include "resultsscreen.h"

#pragma optimize_for_size on

extern "C" {

enum { MODEL_CAR = 0x13C, MODEL_HOVERCRAFT = 0x13D, MODEL_PLANE = 0x13E, MODEL_TROPHY = 0x142 };

/* how resultsSort puts the racers in order */
enum { SORT_POINTS = 1, SORT_PLACES = 2, SORT_WINS = 3 };

/* a track as the list of tracks has it: TrackListItem of tracklist.h */
typedef struct {
    s32 x, y;
    s16 frame;                      /* 8 */
    s16 picture;                    /* A */
    s16 palette;                    /* C */
    s16 fE;
    s16 title;                      /* 10 */
    s16 f12;
    s32 raceScreen;                 /* 14 */
    u8 pad18[0x14];
} CourseItem;
#define COURSE_COUNT 28

typedef struct { u8 parts[0x14]; } VehicleLook;

extern const ResultsStates resultsStates;        /* all of them; the first goes to the choice of a track */

extern CourseItem courseItems[COURSE_COUNT];
extern u8 gCoinRace;                           /* the race was for the silver coins */
extern u8 gSavingSign[];
extern VehicleLook gameSentCars[8], gameSentHovercraft[8], gameSentPlanes[8];         /* of all who play: car, hovercraft, plane */
extern VehicleLook gameOwnCar, gameOwnHovercraft, gameOwnPlane;                  /* of one player alone */
extern u8 gRecords[];                         /* the records */
extern u8 gSilverCoins;                           /* silver coins that were found */
extern s32 gNetMode;
extern s32 gNetLeft;
extern u8 gMirroredTracks;                           /* the track is run the other way */
extern u8 gChooseTrackAgain, gTrophyRace, gChooseRacerAgain;
extern u8 gHasStrangers;

s32 recordsGetTotal(void *records, s32 track, s32 vehicle, s32 mirrored);         /* the best race */
s32 recordsGetLap(void *records, s32 track, s32 vehicle, s32 mirrored);         /* the best lap */
void gameClearPoints(void);
BOOL progressHasTimeBeaten(void *progress, s32 level, s32 vehicle);                     /* T.T. was beaten there before */
void savingSignUpdate(void *a, s32 b);
void savingSignSetPos(void *a, s32 b, s32 c);
void menuPageClose(MenuPage *self);
void menuPageSetScene(MenuPage *self, void *scene);
s32 fxSin(fx32 angle);
void netMessagesPost(void *connection, u8 *message, s32 size, s32 to);
void netBarrierSet(void *connection, s32 step);
void netBarrierArrive(void *connection);
BOOL netBarrierPass(void *connection, s32 a);
void showItemSetText(ResultsModel *self, s32 a);
void resultsTrophySetModel(ResultsModel *self, s32 file);
void resultsTrophyScale(ResultsModel *self, fx32 scale);

/* @draft ov2:020E7064 ds resultsBuild
   puts up the title, the buttons and the pictures of the present kind of board, and says which one follows */
void resultsBuild(ResultsScreen *self)
{
    u16 text[40];
    char time[16];
    LinedText cup;
    LinedText next;
    ResultsButton *button;
    bool times = false;
    bool lapTimes = false;
    s32 down;
    bool vehicle = false;
    bool course = false;
    bool coins = false;
    s32 title;
    bool jingle;

    self->timed = FALSE;
    self->models[0] = NULL;
    self->models[1] = NULL;
    self->bestRace = NULL;
    self->bestLap = NULL;
    self->bestRaceFace = NULL;
    self->bestLapFace = NULL;
    self->selected = NULL;
    self->ghostText = NULL;
    self->boardPlaceShown = -1;
    jingle = false;
    down = 0;
    switch (self->kind) {
    case RESULTS_TRACK:
        times = true;
        title = 0xE9E;
        resultsAddButton(self, &self->buttons, RESULTS_CONTINUE, -1);
        resultsSort(self, SORT_PLACES);
        self->nextKind = RESULTS_TRACK_MENU;
        jingle = true;
        if (gCoinRace)
            coins = true;
        break;
    case RESULTS_TRACK_MENU:
        title = 0xE9E;
        resultsAddButton(self, &self->buttons, RESULTS_AGAIN, -1);
        resultsAddButton(self, &self->buttons, RESULTS_OTHER_TRACK, -1);
        resultsAddButton(self, &self->buttons, RESULTS_OTHER_RACER, -1);
        resultsAddButton(self, &self->buttons, RESULTS_QUIT, -1);
        resultsSort(self, SORT_PLACES);
        vehicle = true;
        break;
    case RESULTS_RACE:
        times = true;
        title = 0xE9E;
        resultsAddButton(self, &self->buttons, RESULTS_CONTINUE, -1);
        resultsSort(self, SORT_PLACES);
        self->nextKind = RESULTS_LEAVE;
        jingle = true;
        break;
    case RESULTS_TRIAL_MENU:
        lapTimes = true;
        down = -0x66;
        title = 0x10F6;
        resultsAddButton(self, &self->buttons, RESULTS_AGAIN, -1);
        resultsAddButton(self, &self->buttons, RESULTS_OTHER_TRACK, -1);
        resultsAddButton(self, &self->buttons, RESULTS_OTHER_RACER, -1);
        resultsAddButton(self, &self->buttons, RESULTS_QUIT, -1);
        self->nextKind = RESULTS_LEAVE;
        jingle = true;
        break;
    case RESULTS_TRIAL:
        lapTimes = true;
        down = -0x26;
        vehicle = true;
        title = 0x10F6;
        resultsAddButton(self, &self->buttons, RESULTS_CONTINUE, -1);
        self->nextKind = RESULTS_LEAVE;
        jingle = true;
        break;
    case RESULTS_OWN_TRACK:
        vehicle = true;
        title = 0xE9E;
        resultsAddButton(self, &self->buttons, RESULTS_CONTINUE, -1);
        button = resultsAddButton(self, &self->buttons, RESULTS_SAVE_TRACK, -1);
        if (gTrackIsSaved) {
            resultsButtonDisable(button);
            resultsButtonSetText(button, 0x1432);
        }
        resultsAddButton(self, &self->buttons, RESULTS_QUIT, -1);
        resultsSort(self, SORT_PLACES);
        self->nextKind = RESULTS_LEAVE;
        jingle = true;
        break;
    case RESULTS_CUP:
        times = true;
        title = 0xE9E;
        resultsAddButton(self, &self->buttons, RESULTS_CONTINUE, -1);
        resultsSort(self, SORT_PLACES);
        self->nextKind = RESULTS_CUP_BOARD;
        jingle = true;
        break;
    case RESULTS_NET_CUP:
        times = true;
        title = 0xE9E;
        resultsAddButton(self, &self->buttons, RESULTS_CONTINUE, -1);
        resultsSort(self, SORT_PLACES);
        self->nextKind = RESULTS_NET_CUP_BOARD;
        jingle = true;
        self->timed = TRUE;
        break;
    case RESULTS_NET_RACE:
        title = 0xE9E;
        if (gNetGameKind != 3)
            times = true;
        resultsAddButton(self, &self->buttons, RESULTS_CONTINUE, -1);
        resultsSort(self, SORT_PLACES);
        self->nextKind = RESULTS_NET_BOARD;
        jingle = true;
        self->timed = TRUE;
        break;
    case RESULTS_BATTLE:
        title = 0xE9F;
        resultsAddButton(self, &self->buttons, RESULTS_CONTINUE, -1);
        resultsSort(self, SORT_PLACES);
        self->nextKind = RESULTS_NET_BOARD;
        jingle = true;
        self->timed = TRUE;
        break;
    case RESULTS_TUSSLE:
        title = 0xF49;
        resultsAddButton(self, &self->buttons, RESULTS_CONTINUE, -1);
        resultsSort(self, SORT_PLACES);
        self->nextKind = RESULTS_NET_BOARD;
        jingle = true;
        self->timed = TRUE;
        break;
    case RESULTS_CUP_BOARD:
        course = true;
        title = 0xEA0;
        resultsAddButton(self, &self->buttons, RESULTS_CONTINUE, -1);
        self->nextKind = RESULTS_LEAVE;
        if (!trophyIsOver()) {
            resultsAddButton(self, &self->buttons, RESULTS_QUIT, -1);
            self->buttonsX = 0xB8;
        } else {
            vehicle = true;
            if (self->trophyWon)
                self->nextKind = RESULTS_TROPHY;
        }
        resultsSort(self, SORT_POINTS);
        break;
    case RESULTS_NET_CUP_BOARD:
        course = true;
        title = 0xEA0;
        resultsAddButton(self, &self->buttons, RESULTS_CONTINUE, -1);
        if (playersAreMany())
            netBarrierSet(gNet, 6);
        if (!trophyIsOver()) {
            self->nextKind = RESULTS_LEAVE;
            resultsAddButton(self, &self->buttons, RESULTS_QUIT, -1);
            self->buttonsX = 0xB8;
        } else {
            vehicle = true;
            if (self->trophyWon)
                self->nextKind = RESULTS_TROPHY;
            else
                self->nextKind = RESULTS_NET_BOARD;
        }
        resultsSort(self, SORT_POINTS);
        self->timed = TRUE;
        break;
    case RESULTS_NET_BOARD: {
        s32 other;
        vehicle = true;
        title = 0xF5B;
        resultsSort(self, SORT_WINS);
        if (playersAreMany())
            netBarrierSet(gNet, 5);
        netSessionIsHosting();
        other = gNetGameKind == 2 ? RESULTS_OTHER_CUP : RESULTS_OTHER_TRACK;
        if (netSessionIsHosting() && gNetGameKind != 3 && !gHasStrangers) {
            resultsAddButton(self, &self->buttons, RESULTS_AGAIN, -1);
            resultsAddButton(self, &self->buttons, other, -1);
            resultsAddButton(self, &self->buttons, RESULTS_OTHER_RACER, -1);
        } else {
            if (gNetGameKind == 3 || gHasStrangers == TRUE)
                self->agreed = RESULTS_OTHER_TRACK;
            resultsAddButton(self, &self->buttons, RESULTS_CONTINUE, -1);
            if (gNetGameKind == 3 && !gIsDownloaded) {
                ResultsButton *keep = resultsAddButton(self, &self->buttons, RESULTS_SAVE_TRACK, -1);
                if (gTrackIsSaved) {
                    resultsButtonDisable(keep);
                    resultsButtonSetText(keep, 0x1432);
                }
            }
        }
        resultsAddButton(self, &self->buttons, RESULTS_QUIT, -1);
        self->nextKind = RESULTS_LEAVE;
        self->timed = TRUE;
        break;
    }
    case RESULTS_TROPHY:
        title = 0xF0E;
        resultsAddButton(self, &self->buttons, RESULTS_CONTINUE, -1);
        resultsSort(self, SORT_POINTS);
        if (playersAreMany()) {
            self->timed = TRUE;
            self->nextKind = RESULTS_NET_BOARD;
        } else {
            self->nextKind = RESULTS_LEAVE;
        }
        jingle = true;
        break;
    default:
        return;
    }

    if (self->buttons.head)
        resultsSelect(self, self->buttons.head);
    if (jingle) {
        if (self->jingle)
            soundStop(self->jingle);
        self->jingle = soundPlaySimple(0xCD, 0x800, 3, 1);
    }
    if (title != -1)
        textSpriteCentreAt(spriteListAddTextAt(self->sprites, textGet(title, NULL), 4, 0x14, 0x14, 1), 0x80, 0x16);

    if (coins) {
        s32 frame, palette;
        self->coinBottom = spriteListAddAt(self->sprites, 0x1416, 0x1417, 0x14, 0xA0, 0);
        if (gSilverCoins) {
            self->coinTop = spriteListAddAt(self->sprites, 0x1415, 0x1417, 0x14, 0xA0 - (gSilverCoins - 1) * 7, 0);
            if (gSilverCoins >= 1) {
                for (s32 i = 2; i <= gSilverCoins; i++)
                    self->coins[i] = spriteListAddAt(self->sprites, 0x1433, 0x1417, 0x14, 0xA0 - (i - 2) * 7, 0);
            }
        }
        frame = 0x1437;
        palette = 0x1438;
        if (gSilverCoins == 8) {
            frame = 0x1436;
            palette = 0x143D;
        }
        self->coinFrame = spriteListAddAt(self->sprites, frame, palette, 0x30, 0xB0, 0);
    }

    if (times || lapTimes) {
        spriteListAddTextAt(self->sprites, textGet(0x98F, NULL), 2, 0x34, down + 0x80, 0);
        spriteListAddTextAt(self->sprites, textGet(0x990, NULL), 2, 0x34, down + 0x90, 0);
        timeToAscii(recordsGetTotal(gRecords, self->track, self->vehicle, gMirroredTracks), time);
        self->bestRace = spriteListAddAsciiAt(self->sprites, time, 2, 0x96, down + 0x80, 0);
        if (assetFind(0x1223)) {
            self->bestRaceFace = spriteListAddAt(self->sprites, 0x1223, 0x61E, 0xDE, down + 0x85, 0);
            spriteSetSize(self->bestRaceFace, 0x666, 0x666, 0);
        }
        timeToAscii(recordsGetLap(gRecords, self->track, self->vehicle, gMirroredTracks), time);
        self->bestLap = spriteListAddAsciiAt(self->sprites, time, 2, 0x96, down + 0x90, 0);
        if (assetFind(0x1224)) {
            self->bestLapFace = spriteListAddAt(self->sprites, 0x1224, 0x61E, 0xDE, down + 0x95, 0);
            spriteSetSize(self->bestLapFace, 0x666, 0x666, 0);
        }
    }

    if (self->kind == RESULTS_TROPHY) {
        s32 place;
        s32 told;
        fx32 y;
        fx32 scale;
        LinedText *lines;
        Sprite *name;
        ResultsModel *trophy;
        ResultsModel *base;
        s32 cupName;

        place = self->boardPlace[playersGetLocal()];
        resultsPutPlace(self, place + 1, 0x6E, 0x4B, NULL, NULL, 1);
        y = 0;
        switch (self->colours[playersGetLocal()]) {
        case METAL_GOLD:
            told = 0xF13;
            scale = 0x1000;
            break;
        case METAL_SILVER:
            told = 0xF14;
            scale = 0xB33;
            y = -0xA000;
            break;
        case METAL_BRONZE:
            told = 0xF15;
            scale = 0x800;
            y = -0x14000;
            break;
        default:
            told = 0xF16;
            scale = 0x59A;
            y = -0x1E000;
            break;
        }
        lines = (LinedText *) objectNew(sizeof(LinedText));
        if (lines)
            lines = gameTextInit(lines, textGet(told, NULL));
        gameTextWrap(lines, 0xD8, 2);
        textSpriteCentreAt(spriteListAddText(self->sprites, lines->chars, 0x202, 1), 0x80, 0x94);
        if (lines) {
            gameTextDestroy(lines);
            objectFree(lines);
        }
        switch (trophyGetCup()) {
        case 0: cupName = 0xEF3; break;
        case 1: cupName = 0xEF4; break;
        case 2: cupName = 0xEF5; break;
        case 3: cupName = 0xEF6; break;
        case 4: cupName = 0xEF7; break;
        case 5: cupName = 0x1043; break;
        default: cupName = 0xEF3; break;
        }
        gameTextInit(&cup, textGet(cupName, NULL));
        gameTextWrap(&cup, 0xEC, 3);
        name = spriteListAddText(self->sprites, cup.chars, 0x203, 0);
        if (name->height > 0x19)
            textSpriteCentreAt(name, 0x80, 0x1A);
        else
            textSpriteCentreAt(name, 0x80, 0x18);
        trophy = (ResultsModel *) objectListMakeOwn(gObjects, MODEL_TROPHY, 4, 0x80000, y + 0x76000, -0x1000);
        resultsTrophySetModel(trophy, self->trophyModel);
        resultsTrophyScale(trophy, scale);
        self->models[0] = trophy;
        base = (ResultsModel *) objectListMakeOwn(gObjects, MODEL_TROPHY, 4, 0x80000, y + 0x76000, -0x1000);
        resultsTrophySetModel(base, self->cupModel);
        self->models[1] = base;
        gameTextDestroy(&cup);
    }

    if (course) {
        if (!trophyIsOver()) {
            s32 i;
            const u16 *words, *name;
            resultsShowCourse(self);
            for (i = 0; i < COURSE_COUNT; i++) {
                if (gSceneAfter == courseItems[i].raceScreen)
                    break;
            }
            words = textGet(0xF6F, NULL);
            name = textGet(courseItems[i].title, NULL);
            textCopy(words, text);
            textAppend((const u16 *) L"\n", text, sizeof(text));
            textAppend(name, text, sizeof(text));
            gameTextInit(&next, text);
            gameTextWrap(&next, 0xEC, 2);
            textSpriteCentreAt(spriteListAddTextAt(self->sprites, next.chars, 0x202, 10, 10, 0), 0x80, 0x1B);
            gameTextDestroy(&next);
        } else {
            textSpriteCentreAt(spriteListAddText(self->sprites, textGet(0xF70, NULL), 2, 0), 0x80, 0x12);
        }
    }

    if (vehicle) {
        s32 kind;
        fx32 y;
        fx32 scale;
        ResultsModel *model;
        switch (self->vehicle) {
        case 0: kind = MODEL_CAR; break;
        case 1: kind = MODEL_HOVERCRAFT; break;
        case 2: kind = MODEL_PLANE; break;
        default: kind = MODEL_CAR; break;
        }
        y = 0x7A000;
        scale = 0xD9A;
        switch (self->buttons.count) {
        case 2:
            y = 0x69000;
            scale = 0xCCD;
            break;
        case 3:
            y = 0x49000;
            scale = 0xA3D;
            break;
        case 4:
            y = 0x36000;
            scale = 0x8A4;
            break;
        }
        if (self->kind == RESULTS_TRIAL || self->kind == RESULTS_TRIAL_MENU) {
            y = 0x49000;
            scale = 0xA3D;
        }
        model = (ResultsModel *) objectListMakeOwn(self->objects, kind, 4, 0x80000, y, -0x1000);
        model->targetX = 0x80000;
        showItemSetText(model, 0);
        model->light = 1;
        placedSetRot(model, 0xA000, 0x80000, 0);
        placedSetScale(model, scale, scale, scale);
        model->setDriver(0);
        if (playersAreMany()) {
            switch (self->vehicle) {
            case 2:
                model->setLook(&gameSentPlanes[playersGetLocal()]);
                break;
            case 1:
                model->setLook(&gameSentHovercraft[playersGetLocal()]);
                break;
            default:
                model->setLook(&gameSentCars[playersGetLocal()]);
                break;
            }
        } else {
            switch (self->vehicle) {
            case 2:
                model->setLook(&gameOwnPlane);
                break;
            case 1:
                model->setLook(&gameOwnHovercraft);
                break;
            default:
                model->setLook(&gameOwnCar);
                break;
            }
        }
        self->models[0] = model;
    }
}

/* @implements ov2:020E7C64 ds resultsShowCourse
   the picture and the name of the course that comes next */
void resultsShowCourse(ResultsScreen *self)
{
    s32 i;
    for (i = 0; i < COURSE_COUNT; i++) {
        if (gSceneAfter == courseItems[i].raceScreen)
            break;
    }
    self->coursePicture = spriteListAddAt(self->sprites, courseItems[i].frame, courseItems[i].palette, 0x40, 0x70, 0);
    self->courseName = spriteListAddAt(self->sprites, courseItems[i].picture, courseItems[i].palette, 0x40, 0x70, 0);
    spriteListSetOrder(self->sprites, self->coursePicture, 0x96, objGetPriority());
    spriteListSetOrder(self->sprites, self->courseName, 0x96, objGetPriority());
}

/* @implements ov2:020E7D10 ds resultsClear
   takes everything of this board away */
void resultsClear(ResultsScreen *self)
{
    resultsRelease(&self->markPictures[0]);
    resultsRelease(&self->markPictures[1]);
    resultsRelease(&self->arrows[0]);
    resultsRelease(&self->arrows[1]);
    resultsDropButtons(self, &self->buttons);
    resultsDropButtons(self, &self->answers);
    spriteListRemoveAll(self->sprites, 1);
    objectListEmpty(gObjects);
    resultsDropMarks(self);
    self->signal = NULL;
    for (s32 i = 0; i < 3; i++) {
        self->laps[i] = NULL;
        self->newLap[i] = FALSE;
    }
    self->raceTime = NULL;
    self->bestLap = NULL;
    self->bestRace = NULL;
    self->bestRaceFace = NULL;
    self->bestLapFace = NULL;
    self->newRace = FALSE;
    self->lapRecord = FALSE;
    self->raceRecord = FALSE;
    self->selected = NULL;
    self->coursePicture = NULL;
    self->courseName = NULL;
    self->models[0] = NULL;
    self->models[1] = NULL;
}

/* @implements ov2:020E7E1C ds resultsReadRecords
   finds out who made new records; one for a lap has to be saved */
void resultsReadRecords(ResultsScreen *self)
{
    for (s32 i = 0; i < 3; i++)
        self->newLap[i] = FALSE;
    self->newRace = FALSE;
    self->lapRecord = FALSE;
    self->raceRecord = FALSE;
    if (gameData != -1) {
        self->raceRecord = TRUE;
        if (gameData == playersGetLocal())
            self->newRace = TRUE;
    }
    if (newRecordLapBy != -1) {
        self->lapRecord = TRUE;
        if (newRecordLapBy == playersGetLocal())
            self->newLap[newRecordLap] = TRUE;
        self->save = TRUE;
    }
}

/* @implements ov2:020E7EB0 ds resultsDrawMarks */
void resultsDrawMarks(ResultsScreen *self)
{
    for (ResultsMark *mark = self->marks.head; mark; mark = mark->next) {
        if (mark->screen == 0)
            spriteDrawAt(self->markPictures[0], mark->x, mark->y, 0);
        else
            spriteDrawAt(self->markPictures[1], mark->x, mark->y, 0);
    }
}

/* @implements ov2:020E7EEC ds resultsDropMarks */
void resultsDropMarks(ResultsScreen *self)
{
    ResultsMark *mark = self->marks.head;
    while (mark) {
        ResultsMark *gone = mark;
        mark = mark->next;
        resultsMarksRemove(&self->marks, gone);
        objectFree(gone);
    }
}

/* @implements ov2:020E7F14 ds resultsBlinkRecords */
void resultsBlinkRecords(ResultsScreen *self)
{
    if (self->raceRecord && self->bestRace) {
        spriteBlink(self->bestRace, 3, 2);
        if (self->bestRaceFace)
            spriteBlink(self->bestRaceFace, 3, 2);
    }
    if (self->lapRecord && self->bestLap) {
        spriteBlink(self->bestLap, 3, 2);
        if (self->bestLapFace)
            spriteBlink(self->bestLapFace, 3, 2);
    }
    if (self->newRace && self->raceTime)
        spriteBlink(self->raceTime, 3, 2);
    if (self->laps[0]) {
        for (s32 i = 0; i < 3; i++) {
            if (self->newLap[i]) {
                if (self->laps[i])
                    spriteBlink(self->laps[i], 3, 2);
                break;
            }
        }
    }
    if (self->ghostText && gTimeTrialNews)
        spriteBlink(self->ghostText, 3, 2);
}

/* @draft ov2:020E7FEC ds resultsSort
   the racers by their places, or by points or wins from the most to the least; equal numbers share a place */
void resultsSort(ResultsScreen *self, s32 how)
{
    s32 n = 0;
    self->count = 0;
    if (how == SORT_PLACES) {
        for (s32 i = 0; i < 8; i++) {
            if (gRaceTimes[i].place != -1) {
                self->order[gRaceTimes[i].place] = i;
                self->count++;
            }
        }
    } else {
        u8 done[8];
        u32 last;
        s32 place;
        s32 best;
        for (s32 i = 0; i < 8; i++) {
            if (gRaceTimes[i].place == -1 || (how == SORT_WINS && playersAreMany() && !netSessionIsConnected(i)))
                done[i] = TRUE;
            else
                done[i] = FALSE;
        }
        const s32 *scores = how == SORT_POINTS ? gameGetPoints : gameGetWins;
        place = -1;
        last = -1;
        do {
            best = -1;
            for (s32 i = 0; i < 8; i++) {
                if (!done[i] && (best == -1 || scores[i] > scores[best]))
                    best = i;
            }
            if (best >= 0) {
                done[best] = TRUE;
                self->order[n] = best;
                self->count++;
                if ((u32) scores[best] < last) {
                    place++;
                    last = scores[best];
                }
                self->boardPlace[best] = place;
                n++;
            }
        } while (best >= 0);
    }
}

/* @implements ov2:020E80F8 ds resultsSetScreens
   shares out the video memory; the model is drawn on one screen, text and two pictures on both */
void resultsSetScreens(ResultsScreen *self)
{
    resultsSwapScreens(FALSE);
    vramInit();
    vramSetBanks(0, 1);
    vramMakeHeap(0, 10);
    vramSetBanks(1, 0x10);
    vramMakeHeap(1, 10);
    vramSetBanks(2, 4);
    vramMakeHeap(2, 0xE);
    vramSetBanks(4, 2);
    vramMakeHeap(4, 4);
    vramSetBanks(3, 0x80);
    vramMakeHeap(3, 0xE);
    vramSetBanks(5, 8);
    vramMakeHeap(5, 7);
    vramSetBanks(7, 0x20);
    vramMakeHeap(7, 9);
    objListsInit(0);
    objSetPriority(1);
    GX_DispOn();
    GX_SetGraphicsMode(1, 0, 1);
    reg_GX_DISPCNT = (reg_GX_DISPCNT & ~0x1F00) | 0x1300;
    reg_G2_BG0CNT = (reg_G2_BG0CNT & ~3) | 1;
    reg_G3X_DISP3DCNT = (reg_G3X_DISP3DCNT & ~0x3000) | 8;
    reg_G3X_DISP3DCNT = (reg_G3X_DISP3DCNT & ~0x3000) | 0x10;
    reg_G3X_DISP3DCNT &= ~0x3002;
    G3X_SetClearColor(0x7E10, 0, 0x7FFF, 0x3F, TRUE);
    G3_SwapBuffers(0, 1);
    G3_ViewPort(0, 0, 255, 191);
    G2_SetBlendAlpha(0, 2, 10, 7);
    reg_GXS_DB_DISPCNT |= 0x10000;
    GXS_SetGraphicsMode(0);
    reg_GXS_DB_DISPCNT = (reg_GXS_DB_DISPCNT & ~0x1F00) | 0x1200;
    G2S_SetBlendAlpha(0, 2, 10, 7);
    menuPageSetScene(self, self->particleScene);
}

/* @implements ov2:020E825C ds resultsSwapScreens */
void resultsSwapScreens(s32 swapped)
{
    reg_GX_POWCNT = (reg_GX_POWCNT & ~0x8000) | (swapped << 15);
}

#pragma dont_inline on
/* @implements ov2:020E8274 ds resultsClose */
void resultsClose(ResultsScreen *self)
{
    menuPageClose(self);
    bgSetClear(&self->pictures[0]);
    bgSetClear(&self->pictures[1]);
    resultsSwapScreens(TRUE);
}

#pragma dont_inline off

/* @implements ov2:020E8298 ds resultsBringRows
   brings a line every four frames, a racer or a lap time, then goes on to resultsControl */
void resultsBringRows(ResultsScreen *self)
{
    u16 text[6];
    char time[16];
    u16 number[2];
    s32 x, y;
    bool racers = false;
    bool firstTwo = false;
    bool tellGhost = false;
    BOOL grown;
    bool firstThree = false;
    bool laps = false;

    if (self->entered) {
        self->frames = 0;
        self->lastRowFrame = 100000;
        self->lastRow = -1;
        if (self->timed)
            resultsStartCountdown(self, 15);
        resultsClearRows(self);
    }
    self->frames++;
    switch (self->kind) {
    case RESULTS_TRACK:
    case RESULTS_RACE:
    case RESULTS_CUP:
    case RESULTS_NET_CUP:
    case RESULTS_NET_RACE:
    case RESULTS_TUSSLE:
        racers = true;
        firstThree = true;
        break;
    case RESULTS_OWN_TRACK:
    case RESULTS_BATTLE:
        racers = true;
        firstTwo = true;
        break;
    case RESULTS_TRIAL:
    case RESULTS_TRIAL_MENU:
        laps = true;
        if (gGhostBeaten || !progressHasTimeBeaten(gameProgress, gLastTrack, gVehicle))
            tellGhost = true;
        break;
    case RESULTS_TRACK_MENU:
    case RESULTS_CUP_BOARD:
    case RESULTS_NET_CUP_BOARD:
    case RESULTS_NET_BOARD:
        racers = true;
        firstThree = false;
        break;
    case RESULTS_TROPHY:
        break;
    default:
        return;
    }
    resultsDrawMarks(self);
    grown = FALSE;
    if (racers) {
        if (self->lastRow < self->count - 1 && (self->frames == 1 || self->frames == self->lastRowFrame + 4)) {
            s32 racer;
            self->lastRowFrame = self->frames;
            self->lastRow++;
            racer = self->order[self->lastRow];
            if (firstThree) {
                if (self->lastRow < 3)
                    resultsPutRow(self, racer, TRUE, 10, self->lastRow * 0x30 + 0x32, 1);
                else
                    resultsPutRow(self, racer, FALSE, 5, (self->lastRow - 3) * 0x18 + 5, 0);
            } else if (firstTwo) {
                if (self->lastRow < 2)
                    resultsPutRow(self, racer, TRUE, 10, self->lastRow * 0x3C + 0x46, 1);
                else
                    resultsPutRow(self, racer, TRUE, 10, (self->lastRow - 2) * 0x3C + 0x28, 0);
            } else {
                resultsPutRow(self, racer, FALSE, 5, self->lastRow * 0x12 + 0x24, 1);
            }
            soundPlaySimple(0x11D, 0x1000, 3, 0);
        }
        grown = resultsGrowFaces(self);
    }
    if (laps) {
        if (self->lastRow < 3 && (self->frames == 1 || self->frames == self->lastRowFrame + 4)) {
            self->lastRowFrame = self->frames;
            self->lastRow++;
            if (self->lastRow < 3) {
                textCopy(textGet(0xFBF, NULL), text);
                textAppend((const u16 *) L" ", text, sizeof(text));
                textFromNumber(self->lastRow + 1, number);
                textAppend(number, text, sizeof(text));
                textSpriteCentreAt(spriteListAddText(self->sprites, text, 2, 1), 0x46, self->lastRow * 0x18 + 0x41);
            } else {
                textSpriteCentreAt(spriteListAddText(self->sprites, textGet(0x10F9, NULL), 2, 1), 0x46, 0x90);
            }
            if (self->lastRow < 3) {
                timeToAscii(gRaceTimes[playersGetLocal()].laps[self->lastRow], time);
                self->laps[self->lastRow] = spriteListAddAscii(self->sprites, time, 2, 1);
                textSpriteCentreAt(self->laps[self->lastRow], 0xB8, self->lastRow * 0x18 + 0x41);
            } else {
                timeToAscii(gRaceTimes[playersGetLocal()].time, time);
                self->raceTime = spriteListAddAscii(self->sprites, time, 2, 1);
                textSpriteCentreAt(self->raceTime, 0xB8, 0x90);
            }
        }
    }
    resultsFadeJingle(self);
    menuPageGetTouch(self, &x, &y);
    resultsSlideButtons(self);
    resultsPressButtons(self, &self->buttons, x, y);
    if ((!racers && !laps) || (racers && grown && self->lastRow == self->count - 1) || (laps && self->lastRow == 3)) {
        if (tellGhost) {
            s32 half;
            s32 told = 0x144A;
            if (gGhostBeaten)
                told = 0x1449;
            self->ghostText = spriteListAddText(self->sprites, textGet(told, NULL), 0x202, 1);
            textSpriteCentreAt(self->ghostText, 0x80, 0xAD);
            half = self->ghostText->width >> 1;
            if (gTimeTrialNews) {
                spriteListAddAt(self->sprites, 0x9E8, 0x995, half + 0x8F, 0xAA, 1);
                spriteListAddAt(self->sprites, 0x9E8, 0x995, 0x71 - half, 0xAA, 1);
            }
        }
        G2_SetBlendAlpha(0, 2, 10, 7);
        G2S_SetBlendAlpha(0, 2, 10, 7);
        self->frames = 0;
        menuPageSetState(self, resultsShownControl);
    }
}

/* @implements ov2:020E86B8 ds resultsControl
   the buttons of the board; with others it sends the choice and waits until all have it, then opens what comes next */
void resultsControl(ResultsScreen *self)
{
    s32 x, y;
    u8 message[2];

    if (playersAreMany()) {
        netSessionUpdate();
        resultsShowSignal(self);
    }
    if (self->entered)
        self->waiting = FALSE;
    self->frames++;
    resultsFadeJingle(self);
    resultsDrawMarks(self);
    resultsBlinkRecords(self);
    s32 me = playersGetLocal();
    if (self->rows[me].face) {
        fx32 angle = FX_MulFunc(0x80000, FX_Div(gFrame, 6));
        fx32 more = FX_MulFunc(self->rows[me].faceScale, FX_MulFunc(fxSin(angle), 0x19A));
        fx32 scale = self->rows[me].faceScale;
        spriteSetSize(self->rows[me].face, scale + more, scale + more, 0);
    }
    menuPageGetTouch(self, &x, &y);
    resultsSlideButtons(self);
    resultsPressButtons(self, &self->buttons, x, y);
    if (self->pressed && self->pressed != RESULTS_NO)
        soundMenuChoose();

    if (playersAreMany() && !netSessionIsJoined() && !netSessionIsHosting()) {
        self->agreed = RESULTS_QUIT;
        if (gIsDownloaded) {
            self->question = TELL_POWER_OFF;
            self->end = 2;
        } else {
            self->question = TELL_HOST_LOST;
            self->end = 1;
        }
        self->onlyOk = TRUE;
        self->mayCancel = FALSE;
        menuPageSetState(self, resultsLostAsk);
        return;
    }
    if (playersAreMany() && netSessionIsHosting() && !netSessionCountOthers()) {
        self->agreed = RESULTS_QUIT;
        self->question = TELL_ALL_LEFT;
        self->end = 1;
        self->onlyOk = TRUE;
        self->mayCancel = FALSE;
        menuPageSetState(self, resultsAloneAsk);
        return;
    }

    if (self->timed)
        resultsCountDown(self);
    if (self->timed && !self->timeLeft && !self->waiting) {
        self->timed = FALSE;
        self->pressed = self->selected->what;
        if (self->pressed == RESULTS_QUIT || self->pressed == RESULTS_SAVE_TRACK) {
            if (self->kind == RESULTS_NET_BOARD) {
                if (netSessionIsHosting() && gNetGameKind != 3)
                    self->pressed = gNetGameKind == 2 ? RESULTS_OTHER_CUP : RESULTS_OTHER_TRACK;
                else
                    self->pressed = RESULTS_CONTINUE;
            } else {
                self->pressed = RESULTS_CONTINUE;
            }
        }
    }

    switch (self->pressed) {
    case RESULTS_AGAIN:
        if (playersAreMany()) {
            self->agreed = self->pressed;
            break;
        }
        self->next = gLastScene;
        menuPageSetState(self, resultsAgainFade);
        return;
    case RESULTS_SAVE_TRACK:
        resultsSaveTrack(self);
        resultsButtonDisable(self->selected);
        resultsButtonSetText(self->selected, 0x1432);
        self->pressed = 0;
        break;
    case RESULTS_OTHER_TRACK:
    case RESULTS_OTHER_CUP:
        if (playersAreMany()) {
            self->agreed = self->pressed;
            break;
        }
        self->next = 0x12;
        menuPageSetState(self, resultsStates.state[0]);
        return;
    case RESULTS_OTHER_RACER:
        if (playersAreMany()) {
            self->agreed = self->pressed;
            break;
        }
        self->next = 0xE;
        menuPageSetState(self, resultsRacerFade);
        return;
    case RESULTS_QUIT:
        switch (self->kind) {
        case RESULTS_TRACK_MENU:
        case RESULTS_TRIAL_MENU:
        case RESULTS_OWN_TRACK:
            self->question = ASK_QUIT;
            self->mayCancel = TRUE;
            menuPageSetState(self, resultsQuitAsk);
            return;
        case RESULTS_CUP_BOARD:
            self->question = ASK_QUIT_CUP;
            self->mayCancel = TRUE;
            menuPageSetState(self, resultsQuitCupAsk);
            return;
        case RESULTS_NET_CUP_BOARD:
            if (gIsDownloaded) {
                self->mayCancel = TRUE;
                self->end = 2;
                self->question = ASK_QUIT_CUP_POWER_OFF;
            } else {
                self->mayCancel = TRUE;
                self->end = 1;
                self->question = ASK_QUIT_CUP;
            }
            menuPageSetState(self, resultsQuitNetCupAsk);
            return;
        case RESULTS_NET_BOARD:
            if (gIsDownloaded) {
                self->mayCancel = TRUE;
                self->end = 2;
                self->question = ASK_POWER_OFF;
            } else {
                self->mayCancel = TRUE;
                self->end = 1;
                self->question = ASK_QUIT;
            }
            menuPageSetState(self, resultsQuitNetAsk);
            return;
        }
        break;
    case RESULTS_CONTINUE:
        if (self->kind == RESULTS_NET_BOARD)
            break;
        if (self->kind == RESULTS_NET_CUP_BOARD) {
            if (netSessionIsHosting())
                self->agreed = RESULTS_CONTINUE;
        } else if (self->kind == RESULTS_CUP_BOARD) {
            if (!trophyIsOver()) {
                gVehicle = trophyGetVehicle();
            } else if (!playersAreMany()) {
                gVehicle = 0;
                if (gSceneAfter == 0x7A)
                    gVehicle = 1;
            }
        }
        break;
    }

    if (self->agreed && netSessionIsHosting() && gTime - self->sentAt > 15) {
        s32 agreed = self->agreed;
        message[0] = 8;
        message[0] |= 0x40;
        message[1] = agreed;
        netMessagesPost(gNet, message, sizeof(message), 0xFFFF);
        self->sentAt = gTime;
    }

    if (self->pressed || self->waiting) {
        BOOL ready = FALSE;
        resultsRelease(&self->arrows[0]);
        resultsRelease(&self->arrows[1]);
        if (self->agreed && !gNet[0x452C])
            netBarrierArrive(gNet);
        if (!playersAreMany() || (self->kind != RESULTS_NET_BOARD && self->kind != RESULTS_NET_CUP_BOARD)
                || (self->agreed && netBarrierPass(gNet, 1)))
            ready = TRUE;
        if (!ready && !self->waiting) {
            Sprite *wait;
            resultsDropButtons(self, &self->buttons);
            wait = spriteListAddText(self->sprites, textGet(0x767, NULL), 2, 0);
            wait->moveTo((0x80 - (wait->width >> 1)) << 12, (0xAF - (wait->height >> 1)) << 12);
            ready = FALSE;
        }
        if (playersAreMany() && ready) {
            switch (self->agreed) {
            case RESULTS_AGAIN:
                if (gTrophyRace) {
                    gameClearPoints();
                    gSceneAfter = trophyBegin(trophyGetPlace());
                    gVehicle = trophyGetVehicle();
                } else {
                    gSceneAfter = gNetMode;
                }
                break;
            case RESULTS_CONTINUE:
                self->agreed = 0;
                if (gTrophyRace && self->kind == RESULTS_NET_CUP_BOARD && !trophyIsOver()) {
                    gVehicle = trophyGetVehicle();
                    gNetLeft = self->players & ~netSessionGetConnected();
                }
                break;
            case RESULTS_OTHER_TRACK:
            case RESULTS_OTHER_CUP:
                if (gNetGameKind == 3) {
                    gSceneAfter = 0x8A;
                } else {
                    gSceneAfter = 0x14;
                    gChooseTrackAgain = TRUE;
                }
                break;
            case RESULTS_OTHER_RACER:
                gSceneAfter = 10;
                gChooseRacerAgain = TRUE;
                break;
            }
        }
        if (self->nextKind == RESULTS_LEAVE && ready) {
            if (!playersAreMany() && self->nextLevel != gSceneAfter)
                self->next = self->nextLevel;
            else
                self->next = gSceneAfter;
            menuPageSetState(self, resultsLeaveFade);
        } else if (self->nextKind && ready) {
            resultsClear(self);
            self->kind = self->nextKind;
            menuPageSetState(self, resultsNextBoardBuild);
        }
        if (!ready)
            self->waiting = TRUE;
    }
    savingSignSetPos(gSavingSign, 0x55, 10);
    savingSignUpdate(gSavingSign, 0);
}

}
