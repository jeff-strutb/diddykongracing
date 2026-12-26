/* resultsrows.cpp: the parts of the results screen: the question before leaving, the end of the connection, the countdown,
   and the lines of the racers with place, face, name and what was reached. resultsscreen.cpp runs them. */
#include "ds.h"
#include "nitro.h"
#include "resultsscreen.h"

#pragma optimize_for_size on

extern "C" {

/* the sprite of a number has one more function, which puts it in front */
struct NumberSprite : Sprite {
    virtual void v14();                     /* +14 */
    virtual void v18();                     /* +18 */
    virtual void toFront();                 /* +1C */
};

/* the small face of a driver */
typedef struct { s16 frame, palette; } FacePicture;

/* what the race knew of each racer */
typedef struct { u8 pad00[0x1C]; u8 computer; u8 pad1D[0x2B]; } RacerPlan;            /* 48: RacerSetup of race.h */

/* states that only this file names */
extern const MenuState resultsNoControl, resultsYesMenuFade, resultsYesCupFade, resultsYesDisconnect, resultsYesFade;
extern const MenuState resultsOkDisconnect, resultsNextSlideIn, resultsWfcFade, resultsClosedFade;
extern const s16 resultsQuestionTexts[];              /* the texts of the questions */
extern s32 resultsPlaceShift[];              /* what to add to x for the width of a place's number */
extern const FacePicture characterFaces[];
extern RacerPlan gameChoices[8];
extern u16 gameNames[8][11];                   /* names */
extern s32 gameKind;                          /* the kind of game alone */

s32 fxSin(fx32 angle);
s32 divideS32(s32 a, s32 b);
s32 racerPictureFile(s32 racer);                   /* the file with the player's own drawing */
void characterGetPicture(s32 driver, s32 *frame, s32 *palette);
BOOL sceneIsWorld(s32 level);
void progressSetWorld(void *progress, u32 trophies);
u32 progressGetWorlds(void *progress);              /* the trophies that were won */
void progressSetLastWorld(void *progress, s32 kind, s32 cup);

/* @implements ov2:020E8D8C ds resultsAsk
   lets the buttons go, asks the question, and does what is answered; when the time runs out it is no */
void resultsAsk(ResultsScreen *self)
{
    s32 x, y;

    if (playersAreMany()) {
        netSessionUpdate();
        resultsShowSignal(self);
    }
    resultsBlinkRecords(self);
    if (self->entered) {
        self->asked = FALSE;
        resultsRelease(&self->arrows[0]);
        resultsRelease(&self->arrows[1]);
        self->buttonsGo = TRUE;
    }
    if (self->buttonsX == BUTTONS_OUT && !self->asked) {
        LinedText *lines;
        ResultsButton *first;
        resultsHideBoard(self);
        lines = (LinedText *) objectNew(sizeof(LinedText));
        if (lines)
            lines = gameTextInit(lines, textGet(resultsQuestionTexts[self->question], NULL));
        gameTextWrap(lines, 0xD8, 2);
        self->questionText = spriteListAddText(self->sprites, lines->chars, 0x202, 0);
        textSpriteCentreAt(self->questionText, 0x80, 0x50);
        if (lines) {
            gameTextDestroy(lines);
            objectFree(lines);
        }
        if (self->mayCancel) {
            self->no = resultsAddButton(self, &self->answers, RESULTS_NO, -1);
            self->no->still = TRUE;
        } else {
            self->no = NULL;
        }
        if (self->onlyOk) {
            self->yes = resultsAddButton(self, &self->answers, RESULTS_OK, -1);
            self->yes->still = TRUE;
        } else {
            self->yes = resultsAddButton(self, &self->answers, RESULTS_YES, -1);
            self->yes->still = TRUE;
        }
        first = self->no;
        if (first)
            resultsSelect(self, first);
        else
            resultsSelect(self, self->yes);
        self->asked = TRUE;
    }
    menuPageGetTouch(self, &x, &y);
    resultsSlideButtons(self);
    resultsPressButtons(self, &self->buttons, -1, -1);
    resultsPressButtons(self, &self->answers, x, y);
    if (self->mayCancel && (self->pad.pressed & MENU_KEY_B))
        self->pressed = RESULTS_NO;
    if (self->pressed && self->pressed != RESULTS_NO)
        soundMenuChoose();
    if (self->timed && self->mayCancel)
        resultsCountDown(self);
    else if (self->timed && !self->mayCancel && self->seconds) {
        self->seconds->release();
        self->seconds = NULL;
    }
    if (self->timed && !self->timeLeft && self->mayCancel)
        self->pressed = RESULTS_NO;

    if (self->pressed == RESULTS_NO) {
        ResultsButton *first;
        resultsDropButtons(self, &self->answers);
        self->yes = NULL;
        self->no = NULL;
        resultsRelease(&self->questionText);
        resultsUnhideBoard(self);
        first = self->buttons.head;
        resultsMakeArrows(self);
        resultsSelect(self, first);
        self->buttonsGo = FALSE;
        soundMenuBack();
        menuPageSetState(self, resultsNoControl);
    } else if (self->pressed == RESULTS_YES) {
        switch (self->kind) {
        case RESULTS_TRACK_MENU:
        case RESULTS_TRIAL_MENU:
        case RESULTS_OWN_TRACK:
            self->next = 9;
            menuPageSetState(self, resultsYesMenuFade);
            break;
        case RESULTS_CUP_BOARD:
            self->next = trophyGetPlace();
            menuPageSetState(self, resultsYesCupFade);
            break;
        case RESULTS_NET_CUP_BOARD:
        case RESULTS_NET_BOARD:
            menuPageSetState(self, resultsYesDisconnect);
            break;
        default:
            self->next = 9;
            menuPageSetState(self, resultsYesFade);
            break;
        }
    } else if (self->pressed == RESULTS_OK) {
        if (self->agreed == RESULTS_QUIT)
            menuPageSetState(self, resultsOkDisconnect);
    }
}

/* @implements ov2:020E90EC ds resultsNextBoard */
void resultsNextBoard(ResultsScreen *self)
{
    resultsBuild(self);
    menuPageSetState(self, resultsNextSlideIn);
}

/* @implements ov2:020E9104 ds resultsDisconnect
   ends the connection, then goes back to a menu or turns the console off */
void resultsDisconnect(ResultsScreen *self)
{
    if (playersAreMany())
        netSessionUpdate();
    if (self->entered) {
        if (playersAreMany())
            netSessionReset();
        self->closeStep = 0;
    }
    if (self->closeStep == 0 && (netSessionIsIdle() || !playersAreMany())) {
        if (gOverInternet) {
            gameLeaveNet();
            self->next = 13;
            menuPageSetState(self, resultsWfcFade);
        } else {
            netSessionClose();
            self->closeStep = 1;
        }
    }
    if (self->closeStep == 1 && !playersAreMany()) {
        if (self->end == 1) {
            gameLeaveNet();
            self->next = 9;
            menuPageSetState(self, resultsClosedFade);
        } else if (self->end == 2) {
            PM_ForceToPowerOff();
        }
    }
}

/* @implements ov2:020E91C0 ds resultsFadeJingle */
void resultsFadeJingle(ResultsScreen *self)
{
    if (self->jingle && self->jingleVolume > 0) {
        soundSetVolume(self->jingle, self->jingleVolume);
        self->jingleVolume -= 0x21;
    } else if (self->jingle && self->jingleVolume <= 0) {
        soundStop(self->jingle);
        self->jingle = 0;
    }
}

/* @implements ov2:020E9204 ds resultsShowSignal */
void resultsShowSignal(ResultsScreen *self)
{
    if (playersAreMany()) {
        if (!self->signal) {
            if (gOverInternet)
                self->signal = spriteListAdd(gSprites, 0xD5A, 0xD5D, 1);
            else
                self->signal = spriteListAdd(gSprites, 0x832, 0x830, 1);
            self->signal->moveTo(0xF6000, 0xB6000);
        }
        if (self->signal)
            spriteSetFrame(self->signal, 3 - netSessionGetStrength());
    }
}

/* @implements ov2:020E9284 ds resultsStartCountdown */
void resultsStartCountdown(ResultsScreen *self, s32 seconds)
{
    self->timeLeft = seconds * 30;
    self->secondsShown = -1;
    self->seconds = NULL;
}

/* @implements ov2:020E92A0 ds resultsCountDown
   the seconds that are left, blinking for the last six. secondsShown never changes, so the number is made anew each frame */
void resultsCountDown(ResultsScreen *self)
{
    s32 seconds;
    if (self->timeLeft)
        self->timeLeft--;
    seconds = divideS32(self->timeLeft, 30);
    if (seconds != self->secondsShown && self->seconds) {
        self->seconds->release();
        self->seconds = NULL;
    }
    if (!self->seconds) {
        self->seconds = spriteListAddNumber(gSprites, seconds, 2, 0);
        self->seconds->moveTo(0xEF000 - ((self->seconds->width << 12) >> 1), 0xB2000 - ((self->seconds->height << 12) >> 1));
        ((NumberSprite *) self->seconds)->toFront();
    }
    if ((self->timeLeft & 4) && self->timeLeft < 180)
        spriteSetFlags(self->seconds, 0x40);
    else
        spriteClearFlags(self->seconds, 0x40);
}

/* @implements ov2:020E9354 ds resultsHideBoard
   makes room for the question on the lower screen */
void resultsHideBoard(ResultsScreen *self)
{
    if (self->models[0])
        sceneItemHide(self->models[0]->part, TRUE);
    if (self->models[1])
        sceneItemHide(self->models[1]->part, TRUE);
    spriteListHideScreen(self->sprites, 0);
}

/* @implements ov2:020E938C ds resultsUnhideBoard */
void resultsUnhideBoard(ResultsScreen *self)
{
    if (self->models[0])
        sceneItemHide(self->models[0]->part, FALSE);
    if (self->models[1])
        sceneItemHide(self->models[1]->part, FALSE);
    spriteListShowScreen(self->sprites, 0);
}

/* @implements ov2:020E93C4 ds resultsGrowFaces
   a new face swells for ten frames; true when all have done so */
BOOL resultsGrowFaces(ResultsScreen *self)
{
    BOOL done = TRUE;
    for (s32 i = 0; i < 8; i++) {
        if (self->rows[i].age != -1) {
            self->rows[i].age++;
            if (self->rows[i].age < 10) {
                if (self->rows[i].face) {
                    fx32 more = FX_MulFunc(self->rows[i].faceScale,
                                           FX_MulFunc(fxSin(FX_MulFunc(0x80000, FX_Div(self->rows[i].age, 10))), 0xB33));
                    fx32 scale = self->rows[i].faceScale;
                    spriteSetSize(self->rows[i].face, scale + more, scale + more, 0);
                }
                done = FALSE;
            } else if (self->rows[i].age == 10) {
                spriteSetSize(self->rows[i].face, self->rows[i].faceScale, self->rows[i].faceScale, 0);
            }
        }
    }
    return done;
}

/* @implements ov2:020E9464 ds resultsClearRows */
void resultsClearRows(ResultsScreen *self)
{
    for (s32 i = 0; i < 8; i++) {
        self->rows[i].age = -1;
        self->rows[i].place = NULL;
        self->rows[i].suffix = NULL;
        self->rows[i].face = NULL;
        self->rows[i].name = NULL;
        self->rows[i].time = NULL;
        self->rows[i].points = NULL;
    }
}

/* @implements ov2:020E94A4 ds resultsPutPlace
   a big 1st, 2nd and so on; who does not need the sprites gives NULL for both */
void resultsPutPlace(ResultsScreen *self, s32 place, s32 x, s32 y, Sprite **number, Sprite **suffix, s32 screen)
{
    Sprite *a;
    Sprite *b;
    s32 frame, palette;
    if (!number) {
        number = &a;
        suffix = &b;
    }
    *number = spriteListAddNumberAt(self->sprites, place, 4, resultsPlaceShift[place - 1] + x, y, screen);
    switch (place) {
    case 1:
        frame = 0x8F8;
        palette = 0x903;
        break;
    case 2:
        frame = 0x8F9;
        palette = 0x904;
        break;
    case 3:
        frame = 0x8FA;
        palette = 0x905;
        break;
    default:
        frame = 0x8FB;
        palette = 0x906;
        break;
    }
    *suffix = spriteListAddAt(self->sprites, frame, palette, x + 0x20, y + 8, screen);
}

/* @implements ov2:020E9540 ds resultsPutRow
   the line of one racer; what it holds goes by the kind of board. Who has left, or is run by the console, is dimmed */
void resultsPutRow(ResultsScreen *self, s32 racer, bool big, s32 x, s32 y, s32 screen)
{
    char time[16];
    s32 frame, palette;
    bool smallFaces, points, times, wins, marks, shared;
    s32 faceX, faceY, nameX, nameY;
    s32 pointsX, pointsY, timeX, timeY, marksX, marksY;
    BOOL computer;
    BOOL left;
    s32 place;

    shared = marks = wins = times = points = smallFaces = FALSE;
    switch (self->kind) {
    case RESULTS_TRACK:
    case RESULTS_RACE:
    case RESULTS_OWN_TRACK:
    case RESULTS_CUP:
    case RESULTS_NET_CUP:
    case RESULTS_NET_RACE:
        times = TRUE;
        break;
    case RESULTS_BATTLE:
    case RESULTS_TUSSLE:
        if (gLastScene != 0x82 && gLastScene != 0x81)
            marks = TRUE;
        break;
    case RESULTS_TRACK_MENU:
        smallFaces = TRUE;
        break;
    case RESULTS_CUP_BOARD:
    case RESULTS_NET_CUP_BOARD:
        shared = points = smallFaces = TRUE;
        break;
    case RESULTS_NET_BOARD:
        shared = wins = smallFaces = TRUE;
        break;
    case RESULTS_TROPHY:
        break;
    default:
        return;
    }

    computer = FALSE;
    pointsX = 0;
    pointsY = 0;
    left = FALSE;
    if (playersAreMany()) {
        if (gameChoices[racer].computer)
            computer = TRUE;
        if (playersAreMany() && !netSessionIsConnected(racer) && !computer)
            left = TRUE;
    }
    self->rows[racer].age = 0;
    if (shared) {
        place = self->boardPlace[racer] + 1;
        if (self->boardPlaceShown != place)
            self->boardPlaceShown = place;
        else
            place = -1;
    } else {
        place = gRaceTimes[racer].place + 1;
    }

    if (big) {
        if (place != -1) {
            resultsPutPlace(self, place, x + 3, y, &self->rows[racer].place, &self->rows[racer].suffix, screen);
        } else {
            self->rows[racer].place = NULL;
            self->rows[racer].suffix = NULL;
        }
        faceX = 0x50;
        faceY = 0xC;
        nameX = 0x6A;
        nameY = 6;
        if (times || marks)
            nameY -= 8;
        timeX = 0x6A;
        timeY = 0xE;
        marksX = 0x6A;
        marksY = 0x11;
    } else {
        if (place != -1)
            self->rows[racer].place = spriteListAddNumberAt(self->sprites, place, 2, x + 4, y + 6, screen);
        else
            self->rows[racer].place = spriteListAddAsciiAt(self->sprites, "-", 2, x + 4, y + 6, screen);
        faceX = 0x24;
        faceY = 0xC;
        nameX = 0x3A;
        nameY = 6;
        pointsX = 0xBE;
        pointsY = 6;
        timeX = 0xB0;
        timeY = 6;
        marksX = 0xA0;
        marksY = 0xC;
    }

    frame = racerPictureFile(racer);
    palette = 0x61E;
    if ((playersAreMany() && ((gameSlots[racer] == -1 && racer != playersGetLocal()) || !netSessionIsConnected(racer)))
            || (!playersAreMany() && racer != playersGetLocal()) || !assetFind(frame))
        self->rows[racer].ownFace = FALSE;
    else
        self->rows[racer].ownFace = TRUE;
    if (!smallFaces) {
        if (!self->rows[racer].ownFace)
            characterGetPicture(gRaceTimes[racer].driver, &frame, &palette);
        self->rows[racer].face = spriteListAddAt(self->sprites, frame, palette, faceX + x, faceY + y, screen);
        if (self->rows[racer].ownFace) {
            self->rows[racer].faceScale = 0x980;
            spriteSetSize(self->rows[racer].face, 0x980, 0x980, 0);
        } else {
            self->rows[racer].faceScale = FX_ONE;
        }
    } else {
        if (!self->rows[racer].ownFace) {
            frame = characterFaces[gRaceTimes[racer].driver].frame;
            palette = characterFaces[gRaceTimes[racer].driver].palette;
        }
        if (frame != -1 && palette != -1) {
            self->rows[racer].face = spriteListAddAt(gSprites, frame, palette, faceX + x, faceY + y, screen);
            if (self->rows[racer].ownFace) {
                self->rows[racer].faceScale = 0x800;
                spriteSetSize(self->rows[racer].face, 0x800, 0x800, 0);
            } else {
                self->rows[racer].faceScale = FX_ONE;
            }
        } else {
            self->rows[racer].face = NULL;
        }
    }

    self->rows[racer].name = spriteListAddTextAt(self->sprites, gameNames[racer], 2, nameX + x, nameY + y, screen);
    if (left || computer) {
        if (self->rows[racer].name)
            spriteSetFlags(self->rows[racer].name, 4);
        if (self->rows[racer].face)
            spriteSetFlags(self->rows[racer].face, 4);
        if (self->rows[racer].place)
            spriteSetFlags(self->rows[racer].place, 4);
        if (self->rows[racer].suffix)
            spriteSetFlags(self->rows[racer].suffix, 4);
    }

    if (times && !left) {
        if (playersAreMany() && (!gRaceTimes[racer].time || gRaceTimes[racer].time == -1)) {
            self->rows[racer].time = spriteListAddTextAt(self->sprites, textGet(0xBE6, NULL), 2, timeX + x, timeY + y, screen);
        } else {
            timeToAscii(gRaceTimes[racer].time, time);
            self->rows[racer].time = spriteListAddAsciiAt(self->sprites, time, 2, timeX + x, timeY + y, screen);
        }
        if (gameData == racer)
            self->raceTime = self->rows[racer].time;
    } else {
        self->rows[racer].time = NULL;
    }

    if (marks && !left) {
        for (s32 i = 0; i < gRaceTimes[racer].marks; i++) {
            ResultsMark *mark = (ResultsMark *) objectNew(sizeof(ResultsMark));
            if (mark) {
                mark->next = NULL;
                mark->prev = NULL;
            }
            mark->x = marksX + x + (gRaceTimes[racer].marks - i) * 5;
            mark->y = marksY + y;
            mark->screen = screen;
            if (self->marks.tail) {
                mark->prev = self->marks.tail;
                self->marks.tail->next = mark;
            } else {
                self->marks.head = mark;
            }
            self->marks.tail = mark;
            self->marks.count++;
        }
    }

    if ((points || wins) && !left)
        self->rows[racer].points = spriteListAddNumberAt(self->sprites, points ? gameGetPoints[racer] : gameGetWins[racer], 2,
                                                 pointsX + x, pointsY + y, screen);
    else
        self->rows[racer].points = NULL;
}

/* @implements ov2:020E9B6C ds resultsGiveTrophy
   at the end of a trophy race: alone, a better trophy than before goes into the saved game. Chooses the models for the
   board with the trophy, and the level that opens when all of a kind are won */
void resultsGiveTrophy(ResultsScreen *self, BOOL net)
{
    s32 cup;
    s32 digit;
    u32 metal;

    self->trophies = 0;
    cup = trophyGetCup();
    if (cup == 5)
        digit = -1;
    else
        digit = trophyCupMask(cup);
    self->trophyWon = FALSE;
    metal = self->colours[playersGetLocal()];
    if (net) {
        if (metal != METAL_NONE)
            self->trophyWon = TRUE;
    } else {
        u32 had, won;
        digit = trophyCupMask(trophyGetCup());
        had = progressGetWorlds(gameProgress) & digit;
        won = metal & digit;
        if (won > had) {
            progressSetWorld(gameProgress, won);
            progressSetLastWorld(gameProgress, gameKind, trophyGetPlace());
            if (won & METAL_GOLD)
                self->trophies = MATH_CountPopulation(progressGetWorlds(gameProgress) & METAL_GOLD);
            self->save = TRUE;
            self->trophyWon = TRUE;
        }
    }
    if (self->trophyWon) {
        switch (metal) {
        case METAL_GOLD: self->cupModel = 0x685; break;
        case METAL_SILVER: self->cupModel = 0x686; break;
        case METAL_BRONZE: self->cupModel = 0x684; break;
        default: self->cupModel = 0x687; break;
        }
        switch (digit) {
        case -1: self->trophyModel = 0x135B; break;
        case 0xF: self->trophyModel = 0x681; break;
        case 0xF00: self->trophyModel = 0x67F; break;
        case 0xF0: self->trophyModel = 0x682; break;
        case 0xF000: self->trophyModel = 0x680; break;
        case 0xF0000: self->trophyModel = 0x683; break;
        default: self->trophyModel = 0x681; break;
        }
    }
    if (sceneIsWorld(gSceneAfter)) {
        switch (self->trophies) {
        case 1: self->nextLevel = 0xBC; break;
        case 2: self->nextLevel = 0xBD; break;
        case 3: self->nextLevel = 0xBE; break;
        case 4: self->nextLevel = 0xBF; break;
        default: self->nextLevel = gSceneAfter; break;
        }
    }
}

}
