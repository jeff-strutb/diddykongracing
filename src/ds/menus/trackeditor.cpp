/* trackeditor.cpp: the menu in which a player draws a track: its beginning and end, the buttons beside the drawing (check,
   clear, load, the slider for the size, the way out), the ink that is left, and the box with advice. The steps it goes
   through are in editorsteps.cpp, the drawn line and the lesson in editortrack.cpp. */
#include "ds.h"
#include "nitro.h"
#include "trackeditor.h"

extern "C" {

extern u8 vtEditor[];                            /* TrackEditor */
extern const u8 editorDefaultTrack[TRACK_BYTES];        /* the track for who draws none in time */
extern Random gRandom;
extern u8 gIsDownloaded, gOverInternet;                       /* the game goes over the network; it is the Nintendo WFC */
extern s32 gameKind;                                  /* the kind of game; 3 battle for one player */
extern s32 gNetError;                                  /* what broke the game with others off */
extern u8 gameProgress[];                                 /* the saved game */
extern u8 gSavingSign[];                                 /* the pen on the screen */

/* The steps the menu is put into or compared with, one for each place in the three sources of the editor that names one.
   The compiler lays them out from the last to the first, but for the very last and two pairs that change places. */
EditorStep stepNoRoomD = &TrackEditor::editorStepNoRoom;
EditorStep stepLeaveC = &TrackEditor::editorStepLeave;
EditorStep stepLoadD = &TrackEditor::editorStepLoad;
EditorStep stepAskSaveE = &TrackEditor::editorStepAskSave;
EditorStep stepLeaveB = &TrackEditor::editorStepLeave;
EditorStep stepAskExitC = &TrackEditor::editorStepAskExit;
EditorStep stepAskSaveD = &TrackEditor::editorStepAskSave;
EditorStep stepIdleG = &TrackEditor::editorStepIdle;
EditorStep stepLoadC = &TrackEditor::editorStepLoad;
EditorStep stepDoneE = &TrackEditor::editorStepDone;
EditorStep stepIdleF = &TrackEditor::editorStepIdle;
EditorStep stepLoadB = &TrackEditor::editorStepLoad;
EditorStep stepAskSaveC = &TrackEditor::editorStepAskSave;
EditorStep stepNoRoomC = &TrackEditor::editorStepNoRoom;
EditorStep stepDoneA = &TrackEditor::editorStepDone;
EditorStep stepAskSaveB = &TrackEditor::editorStepAskSave;
EditorStep stepAskSaveA = &TrackEditor::editorStepAskSave;
EditorStep stepIdleE = &TrackEditor::editorStepIdle;
EditorStep stepDoneD = &TrackEditor::editorStepDone;
EditorStep stepNoRoomB = &TrackEditor::editorStepNoRoom;
EditorStep stepDrawE = &TrackEditor::editorStepDraw;
EditorStep stepDrawD = &TrackEditor::editorStepDraw;
EditorStep stepIdleD = &TrackEditor::editorStepIdle;
EditorStep stepIdleC = &TrackEditor::editorStepIdle;
EditorStep stepDoneC = &TrackEditor::editorStepDone;
EditorStep stepDrawC = &TrackEditor::editorStepDraw;
EditorStep stepChooseStartA = &TrackEditor::editorStepChooseStart;
EditorStep stepOutOfInkB = &TrackEditor::editorStepOutOfInk;
EditorStep stepOutOfInkA = &TrackEditor::editorStepOutOfInk;
EditorStep stepTakeTurnsA = &TrackEditor::editorStepTakeTurns;
EditorStep stepBeginA = &TrackEditor::editorStepBegin;
EditorStep stepNoRoomA = &TrackEditor::editorStepNoRoom;
EditorStep stepAskExitA = &TrackEditor::editorStepAskExit;
EditorStep stepIdleB = &TrackEditor::editorStepIdle;
EditorStep stepIdleA = &TrackEditor::editorStepIdle;
EditorStep stepDoneB = &TrackEditor::editorStepDone;
EditorStep stepBeginB = &TrackEditor::editorStepBegin;
EditorStep stepDrawA = &TrackEditor::editorStepDraw;
EditorStep stepDrawB = &TrackEditor::editorStepDraw;
Method editorUpdateMethod = { (void *) 0x30, 1 };      /* the menu's own update: virtual, +30 of the table */
EditorStep stepNothingA = &TrackEditor::editorStepNothing;
EditorStep stepLoadA = &TrackEditor::editorStepLoad;
EditorStep stepAskExitB = &TrackEditor::editorStepAskExit;
EditorStep stepLeaveA = &TrackEditor::editorStepLeave;
s32 editorArena = -1;
EditorStep stepAskExitD = &TrackEditor::editorStepAskExit;

typedef struct { u8 pad00[8]; u32 count; } SaveList;

s32 hexDirection(const GridPoint *from, const GridPoint *to);  /* the direction, 0 to 5 */
s32 hexPiece(s32 out, s32 in);                             /* the piece of road between two directions */
void touchBoxInit(TouchBox *self);
TouchBox *touchFirstPressed(void);                          /* the boxes under the pen */
TouchBox *touchNextPressed(void);
BOOL touchGetPlace(s32 *x, s32 *y);                     /* the pen is down */
void itemGridDestroy(FileChooser *self);
void netMessagesListen(struct NetSession *net, s32 kind, void *handler, void *arg);
void netMessagesUnlisten(struct NetSession *net, s32 kind, void *handler);
s32 progressCountTtAmulet(void *game);                          /* how far the lessons are done */
TrackCanvas *hexCanvasInit(TrackCanvas *self, u16 *pixels, s32 width, s32 height, s32 w, s32 h, s32 left, s32 top);
SaveList *savesGetDir(s32 kind);
void saveDirFree(SaveList *list);
void netSessionUpdate(void);
BOOL netSessionCountOthers(void);
s32 netSessionGetStrength(void);
BOOL hexSceneCount(void);
void savingSignSetPos(void *self, s32 a, s32 b);
void savingSignUpdate(void *self, s32 a);
void glideStep(fx32 *glide);
s32 fxSnapToEnds(s32 value, s32 step, s32 low, s32 high);
fx32 fxCos(fx32 angle);                         /* sine */
void textBoxOpen(HintBox *self, s32 text);
void textBoxSetRect(HintBox *self, s32 left, s32 top, s32 right, s32 bottom);
void textBoxLockKeys(HintBox *self);
void textBoxUnlockKeys(HintBox *self);
BOOL textBoxIsWritten(HintBox *self);

void editorUpdateSignal(TrackEditor *self);
void editorSetTimer(TrackEditor *self, s32 frames);
void editorUpdateTimer(TrackEditor *self);
void editorUpdatePen(TrackEditor *self);
void editorHandleButtons(TrackEditor *self);
void editorPulseSigns(TrackEditor *self);
void editorUpdateInk(TrackEditor *self);
void editorPressCheck(TrackEditor *self);
void editorPressClear(TrackEditor *self);
void editorPressLoad(TrackEditor *self);

#define PLOT_PIXELS ((u16 *) 0x06848000)                /* bank C, as the processor sees it */

/* @implements ov2:020F2D00 ds editorPieceBetween
   the piece of road on a point of the line, from its neighbours */
s32 editorPieceBetween(const GridPoint *from, const GridPoint *point, const GridPoint *to)
{
    s32 out = hexDirection(point, to);

    return hexPiece(out, hexDirection(point, from));
}

/* @implements ov2:020F2D24 ds editorInit */
TrackEditor *editorInit(TrackEditor *self)
{
    menuPageInit(self);
    *(void **) self = vtEditor;
    self->keys.prev = NULL;
    self->keys.next = NULL;
    self->keys.pressed = 0;
    self->keys.held = 0;
    self->keys.mask = KEYS_ALL;
    bgSetInit(&self->mainBack);
    bgSetInit(&self->subBack);
    mainSceneInit(self->ground);
    touchBoxInit(&self->clearBox);
    touchBoxInit(&self->checkBox);
    touchBoxInit(&self->sizeBox);
    touchBoxInit(&self->exitBox);
    touchBoxInit(&self->loadBox);
    self->lastDot = -1;
    self->hintText = 0;
    self->toldFull = 0;
    return self;
}

/* @implements ov2:020F2DC4 ds editorSetScreens
   gives the video memory out; the lower screen, a picture of single dots, is the one that is drawn on */
void editorSetScreens(TrackEditor *self)
{
    reg_GX_POWCNT |= 0x8000;
    vramInit();
    vramSetBanks(0, 1);
    vramMakeHeap(0, 0xA);
    vramSetBanks(1, 0x40);
    vramMakeHeap(1, 0xA);
    vramSetBanks(2, 2);
    vramMakeHeap(2, 0xE);
    vramSetBanks(4, 0x10);
    vramMakeHeap(4, 4);
    vramSetBanks(3, 4);
    vramMakeHeap(3, 0xE);
    vramSetBanks(5, 8);
    vramMakeHeap(5, 4);
    vramSetBanks(8, 0x100);
    vramMakeHeap(8, 9);
    GX_SetGraphicsMode(1, 0, 1);
    GX_SetVisiblePlane(0x17);
    G2_SetBlendAlpha(2, 5, 8, 8);
    G3X_AlphaBlend(TRUE);
    G3X_AntiAlias(TRUE);
    G3X_SetShading(0);
    G3X_SetClearColor(0x7E10, 0, 0x7FFF, 0x3F, TRUE);
    G3_SwapBuffers(0, 1);
    G3_ViewPort(0, 0, 0xFF, 0xBF);
    G2_SetBGPriority(reg_G2_BG3CNT, 0);
    G2_SetBGPriority(reg_G2_BG0CNT, 1);
    G2_SetBGPriority(reg_G2_BG2CNT, 2);
    GXS_SetGraphicsMode(5);
    reg_G2S_DB_BG2CNT = (u16) ((reg_G2S_DB_BG2CNT & 0x43) | 0x4284);
    GXS_SetVisiblePlane(0x15);
    G2_SetBGPriority(reg_G2S_DB_BG0CNT, 1);
    G2_SetBGPriority(reg_G2S_DB_BG2CNT, 0);
    objListsInit(0);
    objSetPriority(0);
}

static inline void editorDestroyInline(TrackEditor *self)
{
    FileChooser *chooser;

    *(void **) self = vtEditor;
    if (playersAreMany()) {
        netMessagesUnlisten(gNet, MSG_TRACK_HALF, (void *) editorHearTrack);
        netMessagesUnlisten(gNet, MSG_TURN, (void *) editorHearTurn);
        netMessagesUnlisten(gNet, MSG_STROKE, (void *) editorHearStroke);
    }
    chooser = self->chooser;
    if (chooser != NULL) {
        if (chooser != NULL) {
            itemGridDestroy(chooser);
            objectFree(chooser);
        }
    }
    if (self->canvas != NULL) {
        objectFree(self->canvas);
    }
    padRemoveUser(&gPad, &self->keys);
    mainSceneDestroy(self->ground);
    bgSetDestroy(&self->subBack);
    bgSetDestroy(&self->mainBack);
    menuPageDestroyBase(self);
}

/* @implements ov2:020F2F40 ds editorDestroy */
TrackEditor *editorDestroy(TrackEditor *self)
{
    editorDestroyInline(self);
    return self;
}

/* @implements ov2:020F2FEC ds editorDelete */
TrackEditor *editorDelete(TrackEditor *self)
{
    editorDestroyInline(self);
    objectFree(self);
    return self;
}

static inline u32 randomBelow(u32 n)
{
    gRandom.x = gRandom.mul * gRandom.x + gRandom.add;
    return (u32) (((u64) (u32) (gRandom.x >> 32) * n) >> 32);
}

/* @implements ov2:020F309C ds editorStart
   who has not done the lessons yet gets one of them; when they are just done the drawing is a challenge */
void editorStart(TrackEditor *self)
{
    s32 lessonsDone;

    menuPageStart(self);
    self->fadePlanes = 0xCD;
    gameSceneFadeInSub(self, 0);
    self->fadePlanes = 0xCD;
    gameSceneFadeInMain(self, 0);
    padAddUser(&gPad, &self->keys, 3);
    self->left = 0;
    self->isLesson = 0;
    self->isChallenge = 0;
    if (!playersAreMany()) {
        lessonsDone = progressCountTtAmulet(gameProgress);
        if (gameKind != 3) {
            if (lessonsDone < 3) {
                self->isLesson = 1;
                self->left = 0x20;
            } else if (lessonsDone == 3) {
                self->isChallenge = 1;
            }
        }
    } else {
        lessonsDone = -1;
    }
    bgSetLoadNumber(&self->mainBack, 0x4E, 0);
    bgSetScroll(&self->mainBack, 0, 0);
    bgSetFlush(&self->mainBack);
    boxLoadChars(&self->mainBack, 0xFF);
    bgSetLoadNumber(&self->subBack, 0x4D, 1);
    bgSetScroll(&self->subBack, -self->left, 0);
    bgSetFlush(&self->subBack);
    G2_SetBGPriority(reg_G2_BG3CNT, 0);
    G2_SetBGPriority(reg_G2_BG0CNT, 1);
    G2_SetBGPriority(reg_G2_BG2CNT, 2);
    G2_SetBGPriority(reg_G2S_DB_BG0CNT, 1);
    G2_SetBGPriority(reg_G2S_DB_BG2CNT, 0);
    menuPageSetScene(self, self->ground);
    objectListMakeOwn(gObjects, 0x13A, 4, 0, 0, 0);
    self->myTurn = 0;
    editorSetSize(self, FX_ONE / 2);
    if (!playersAreMany() && self->isLesson) {
        switch (lessonsDone) {
        case 1:
            self->shape = 2;
            break;
        case 2:
            self->shape = 3;
            break;
        default:
            self->shape = 0;
            break;
        }
        self->lesson = LESSON_BEGIN;
        self->lastLesson = LESSON_NONE;
    }
    self->clearSign = NULL;
    self->checkSign = NULL;
    self->loadSign = NULL;
    self->clearScale = FX_ONE;
    self->checkScale = FX_ONE;
    self->loadScale = FX_ONE;
    {
        TrackCanvas *canvas = (TrackCanvas *) objectNewTagged(sizeof(TrackCanvas), 0x29);

        if (canvas != NULL) {
            canvas = hexCanvasInit(canvas, PLOT_PIXELS, 0x100, 0xB1, 0x88, 0x88, self->left + 0x18, 0x18);
        }
        self->canvas = canvas;
    }
    if (playersAreMany()) {
        netMessagesListen(gNet, MSG_TRACK_HALF, (void *) editorHearTrack, self);
        netMessagesListen(gNet, MSG_TURN, (void *) editorHearTurn, self);
        netMessagesListen(gNet, MSG_STROKE, (void *) editorHearStroke, self);
    }
    if (playersAreMany()) {
        editorSetTimer(self, 0x546);                    /* 45 seconds */
        editorSetStep(self, stepTakeTurnsA);
    } else {
        editorSetStep(self, stepIdleB);
    }
    editorSetSecondStep(self, stepNothingA);
    menuPageSetState(self, editorUpdateMethod);                /* the menu's own update, +30 */
    if (editorArena == -1) {
        editorArena = randomBelow(4);
    }
    if (!playersAreMany() || (playersAreMany() && !gIsDownloaded)) {
        SaveList *list = savesGetDir(5);

        self->hasSaves = list->count != 0 ? 1 : 0;
        saveDirFree(list);
        self->hasRoom = list->count < 30 ? 1 : 0;
    } else {
        self->hasSaves = 0;
        self->hasRoom = 0;
        self->toldFull = 1;
    }
    self->out = 0x80000;
    self->outWanted = 0;
    menuPageAddBack(self, TRUE);
}

/* @implements ov2:020F3404 ds editorShowButtons
   who draws has check and clear, load when the tracks may be loaded, and the slider; the others only see the slider */
void editorShowButtons(TrackEditor *self)
{
    bool canDraw = false;
    bool canLoad = false;
    bool canSlide = false;
    bool hasSlider = false;

    if (!self->isLesson) {
        if (self->myTurn) {
            canDraw = true;
        }
        if (self->myTurn && !self->isChallenge && !gIsDownloaded) {
            canLoad = true;
        }
        hasSlider = true;
        if (self->myTurn) {
            canSlide = true;
        }
    }
    if (canDraw) {
        if (self->clearSign == NULL) {
            self->clearSign = spriteListAdd(gSprites, 0xFA9, 0xFAC, 1);
            spriteListSetOrder(gSprites, self->clearSign, 0x97, 0);
            self->clearSign->moveTo(0xC6000, 0x76000);
            spriteSetFlags(self->clearSign, SPRITE_F4);
            self->clearBox.set(0xB3, 0x63, 0xD9, 0x89);
            touchAddArea(&self->clearBox);
        }
    } else {
        if (self->clearSign != NULL) {
            self->clearSign->release();
            self->clearSign = NULL;
        }
        if (touchHasArea(&self->clearBox)) {
            touchRemoveArea(&self->clearBox);
        }
    }
    if (canDraw) {
        if (self->checkSign == NULL) {
            self->checkSign = spriteListAdd(gSprites, 0xFA8, 0xFAB, 1);
            spriteListSetOrder(gSprites, self->checkSign, 0x97, 0);
            self->checkSign->moveTo(0xC6000, 0x3A000);
            spriteSetFlags(self->checkSign, SPRITE_F4);
            self->checkBox.set(0xB3, 0x27, 0xD9, 0x4D);
            touchAddArea(&self->checkBox);
        }
    } else {
        if (touchHasArea(&self->checkBox)) {
            touchRemoveArea(&self->checkBox);
        }
        if (self->checkSign != NULL) {
            self->checkSign->release();
            self->checkSign = NULL;
        }
    }
    if (canLoad) {
        if (self->loadSign == NULL) {
            self->loadSign = spriteListAdd(gSprites, 0x1252, 0x1253, 1);
            spriteListSetOrder(gSprites, self->loadSign, 0x97, 0);
            self->loadSign->moveTo(0xD6000, 0xA4000);
            spriteSetFlags(self->loadSign, SPRITE_F4);
            self->loadBox.set(0xC0, 0x9A, 0xEC, 0xAE);
            touchAddArea(&self->loadBox);
        }
    } else {
        if (touchHasArea(&self->loadBox)) {
            touchRemoveArea(&self->loadBox);
        }
        if (self->loadSign != NULL) {
            self->loadSign->release();
            self->loadSign = NULL;
        }
    }
    if (hasSlider) {
        if (self->sizeSlider == NULL) {
            self->sizeSlider = spriteListAdd(gSprites, 0x1251, 0x1254, 1);
            spriteListSetOrder(gSprites, self->sizeSlider, 0x98, 0);
            self->sizeSlider->moveTo(0xEE000, 0x58000);
            spriteSetFlags(self->sizeSlider, SPRITE_F4);
            self->sizeKnob = spriteListAdd(gSprites, 0xF9C, 0xF9D, 1);
            spriteListSetOrder(gSprites, self->sizeKnob, 0x97, 0);
            spriteSetFlags(self->sizeKnob, SPRITE_F4);
            editorSetSize(self, self->size);
        }
        if (canSlide) {
            if (!touchHasArea(&self->sizeBox)) {
                self->sizeBox.set(0xE4, 0x30, 0xF8, 0x80);
                touchAddArea(&self->sizeBox);
            }
        } else if (touchHasArea(&self->sizeBox)) {
            touchRemoveArea(&self->sizeBox);
        }
    }
    if (!touchHasArea(&self->exitBox)) {
        self->exitBox.set(0xDC, 0, 0x100, 0x1E);
        touchAddArea(&self->exitBox);
    }
}

/* @implements ov2:020F373C ds editorUpdate
   one frame: the lesson, the buttons, the network, then the step that runs */
void editorUpdate(TrackEditor *self)
{
    if (self->step != stepBeginA && self->step != stepLeaveA && self->hintBox != NULL) {
        G2_SetBlendAlpha(2, 5, 10, 7);
    }
    if (self->isLesson || (self->step == stepDrawB && !self->myTurn)) {
        G2S_SetBlendAlpha(0, 5, 8, 7);
    }
    padReadUser(&gPad, &self->keys);
    self->touching = touchRead(&self->touch.x, &self->touch.y);
    if (self->isLesson) {
        editorUpdateLesson(self);
    }
    if (self->step != stepLoadA && self->step != stepAskSaveA && self->step != stepAskExitD && self->step != stepNoRoomD
        && self->step != stepLeaveC) {
        editorHandleButtons(self);
    }
    if (self->myTurn) {
        editorPulseSigns(self);
    }
    editorUpdateInk(self);
    editorUpdatePen(self);
    editorUpdateHint(self);
    if (playersAreMany()) {
        netSessionUpdate();
        editorUpdateSignal(self);
        if (!self->leaving) {
            BOOL lost = netSessionIsIdle();

            if (lost) {
                gNetError = 3;
            } else {
                lost = netSessionIsHosting() && !netSessionCountOthers();
                if (!lost && hexOwnerGet() != -1) {
                    lost = !netSessionIsConnected(hexOwnerGet());
                }
                if (lost) {
                    if (netSessionIsHosting()) {
                        gNetError = 4;
                    } else {
                        gNetError = 3;
                    }
                }
            }
            if (lost) {
                editorLeave(self);
            }
            if (!lost && self->partsHeard == 3) {
                editorGoRace(self);
            }
            editorUpdateTimer(self);
        }
    }
    (self->*self->secondStep)();
    (self->*self->step)();
    {
        s32 wait = self->soundWait - 1;

        if (wait <= 0) {
            wait = 0;
        }
        self->soundWait = wait;
    }
    bgSetScroll(&self->mainBack, 0, 0);
    bgSetScroll(&self->subBack, -self->left, 0);
    glideStep(&self->out);
}

/* @implements ov2:020F3AAC ds editorUpdateSignal
   the sign for the strength of the network, on the upper screen */
void editorUpdateSignal(TrackEditor *self)
{
    if (playersAreMany()) {
        if (self->signal == NULL) {
            if (gOverInternet) {
                self->signal = spriteListAdd(gSprites, 0xD5A, 0xD5D, 0);
            } else {
                self->signal = spriteListAdd(gSprites, 0x832, 0x830, 0);
            }
            self->signal->moveTo(0xF6000, 0xB6000);
        }
        if (self->signal != NULL) {
            spriteSetFrame(self->signal, 3 - netSessionGetStrength());
        }
    }
}

/* @implements ov2:020F3B2C ds editorSetTimer */
void editorSetTimer(TrackEditor *self, s32 frames)
{
    self->timer = frames;
}

/* @implements ov2:020F3B38 ds editorUpdateTimer
   the time to draw, in a game with others; when it is over the race begins, with a fixed track if there is none. The
   seconds blink in the last ten */
void editorUpdateTimer(TrackEditor *self)
{
    s32 last;
    s32 seconds;

    if (playersAreMany() && !self->racing) {
        last = divideS32(self->timer, 30);
        if (self->timer != 0) {
            self->timer--;
            if (self->timer == 0 && self->myTurn) {
                if (!hexSceneCount()) {
                    MI_CpuCopy8(editorDefaultTrack, gDrawnTrack, TRACK_BYTES);
                }
                editorGoRace(self);
            }
        }
        seconds = divideS32(self->timer, 30);
        if (seconds != last && self->timerSprite != NULL) {
            self->timerSprite->release();
            self->timerSprite = NULL;
        }
        if (self->timerSprite == NULL) {
            self->timerSprite = spriteListAddNumber(gSprites, seconds, 2, 1);
            self->timerSprite->moveTo(0x12000 - (self->timerSprite->width << 12) / 2,
                                      0x12000 - (self->timerSprite->height << 12) / 2);
            self->timerSprite->finish();
        }
        if ((self->timer & 4) && self->timer <= 0x12C) {
            spriteSetFlags(self->timerSprite, SPRITE_HIDDEN);
        } else {
            spriteClearFlags(self->timerSprite, SPRITE_HIDDEN);
        }
    }
}

/* @implements ov2:020F3C38 ds editorDimSub
   the drawing stands back while a question is asked; "off" ends that */
void editorDimSub(TrackEditor *self, BOOL off)
{
    if (off) {
        G2S_SetBlendBrightness(5, 0);
        self->dimmed = 0;
    } else {
        G2x_SetBlendBrightnessExt_(0x04001050, 5, 5, 4, 0, -12);
        self->dimmed = 1;
    }
}

/* @implements ov2:020F3C7C ds editorUpdatePen */
void editorUpdatePen(TrackEditor *self)
{
    savingSignSetPos(gSavingSign, 0x55, 0x10);
    savingSignUpdate(gSavingSign, 1);
}

/* @implements ov2:020F3C98 ds editorLeave */
void editorLeave(TrackEditor *self)
{
    if (!self->leaving) {
        self->leaving = 1;
        editorSetStep(self, stepLeaveB);
    }
}

/* @implements ov2:020F3CB8 ds editorHandleButtons */
void editorHandleButtons(TrackEditor *self)
{
    BOOL exit = FALSE;
    s32 x, y;

    if (touchGetPlace(&x, &y)) {
        TouchBox *box;

        for (box = touchFirstPressed(); box != NULL; box = touchNextPressed()) {
            if (touchIsPressed()) {
                if (box == &self->exitBox) {
                    exit = TRUE;
                } else if (box == &self->loadBox) {
                    editorPressLoad(self);
                } else if (box == &self->clearBox) {
                    editorPressClear(self);
                } else if (box == &self->checkBox) {
                    editorPressCheck(self);
                }
            } else if (!self->isLesson && box == &self->sizeBox) {
                fx32 size = FX_ONE - FX_Div(fxSnapToEnds(y, 6, 0x30, 0x80) - 0x30, 0x50);

                editorSetSize(self, size);
                if (absS32(self->lastSize - size) > 0x148) {
                    soundMenuMove();
                    self->lastSize = size;
                }
                editorQueue(self, self->size >> 5, 0xFC);
                editorQueue(self, 0, 0xFE);
            }
        }
    }
    if (!self->isLesson) {
        if (self->keys.pressed & KEY_A) {
            editorPressCheck(self);
        } else if (self->keys.pressed & KEY_X) {
            editorPressClear(self);
        }
    }
    if (self->keys.pressed & KEY_B) {
        exit = TRUE;
    }
    if (exit && !saveIsBusy() && !self->racing) {
        if (self->isLesson || self->isChallenge) {
            editorLeave(self);
        } else {
            editorSetStep(self, stepAskExitC);
        }
        soundMenuBack();
    }
}

/* what the button check waits for: the line is closed, it is one's own turn, and no race on its way */
static inline bool editorCanCheck(TrackEditor *self)
{
    return !saveIsBusy() && self->step == stepDoneE && self->myTurn && !self->racing;
}

/* and the button clear: a line has been begun and no question or list is open */
static inline bool editorCanClear(TrackEditor *self)
{
    return !saveIsBusy() && self->step != stepIdleF && self->step != stepLoadB && self->step != stepAskSaveC
        && self->step != stepNoRoomC && self->step != stepAskExitB && self->myTurn && !self->racing;
}

/* @implements ov2:020F3E38 ds editorPulseSigns
   the buttons that can be pressed swell and shrink, the others come to rest */
void editorPulseSigns(TrackEditor *self)
{
    if (!self->isLesson) {
        fx32 scale = FX_MulFunc(fxCos(self->pulse), 0xF6) + FX_ONE;

        self->pulse += 0xA000;
        if (editorCanCheck(self)) {
            self->checkScale = scale;
        } else {
            self->checkScale = fxStep(self->checkScale, FX_ONE, 0x7B);
        }
        if (editorCanClear(self)) {
            self->clearScale = scale;
        } else {
            self->clearScale = fxStep(self->clearScale, FX_ONE, 0x7B);
        }
        if (editorCanLoad(self)) {
            self->loadScale = scale;
        } else {
            self->loadScale = fxStep(self->loadScale, FX_ONE, 0x7B);
        }
        if (self->checkSign != NULL) {
            spriteSetSize(self->checkSign, self->checkScale, self->checkScale, 0);
        }
        if (self->clearSign != NULL) {
            spriteSetSize(self->clearSign, self->clearScale, self->clearScale, 0);
        }
        if (self->loadSign != NULL) {
            spriteSetSize(self->loadSign, self->loadScale, self->loadScale, 0);
        }
    }
}

/* @implements ov2:020F40B8 ds editorUpdateInk
   the length of the bar that shows how much of the line is left, two dots in a frame */
void editorUpdateInk(TrackEditor *self)
{
    self->inkWanted = fxLerp(0, 0x92, FX_Div(TRACK_FULL - self->count, TRACK_FULL));
    self->inkWanted = fxClamp(self->inkWanted, 0, 0x92);
    self->inkWanted <<= 12;
    self->ink = fxStep(self->ink, self->inkWanted, 0x2000);
}

static inline s32 minS32(s32 a, s32 b) { return a < b ? a : b; }
static inline s32 maxS32(s32 a, s32 b) { return a > b ? a : b; }

/* @implements ov2:020F410C ds editorDrawInk
   draws only what has changed, four dots high */
void editorDrawInk(TrackEditor *self)
{
    u16 *pixel;
    fx32 ink = self->ink;
    fx32 drawn = self->inkDrawn;
    s32 from = minS32(drawn, ink);
    s32 to = maxS32(drawn, ink);

    from >>= 12;
    to >>= 12;
    if (from != to) {
        from += self->left + 0x11;
        to += self->left + 0x11;
        pixel = PLOT_PIXELS;
        pixel += from + 0xB1 * 0x100;
        to -= from;                             /* from here on how many */
        if (drawn > ink) {
            while (to--) {
                pixel[0] = 0;
                pixel[0x100] = 0;
                pixel[0x200] = 0;
                pixel[0x300] = 0;
                pixel++;
            }
        } else {
            u16 *source = self->canvas->gauge + from;

            while (to--) {
                u16 colour = *source++ | 0x8000;

                pixel[0] = colour;
                pixel[0x100] = colour;
                pixel[0x200] = colour;
                pixel[0x300] = colour;
                pixel++;
            }
        }
    }
    self->inkDrawn = self->ink;
}

/* @implements ov2:020F41CC ds editorPressCheck
   to the race, after the question whether the track is to be saved */
void editorPressCheck(TrackEditor *self)
{
    if (editorCanCheck(self)) {
        editorPackTrack(self, gDrawnTrack);
        soundPlaySimple(0x1A, FX_ONE, 0, 0);
        self->checkScale = FX_ONE / 2;
        if (!self->loaded && !gIsDownloaded && self->hasRoom) {
            editorSetStep(self, stepAskSaveD);
        } else {
            editorGoRace(self);
        }
    } else {
        soundMenuDenied();
    }
}

/* @implements ov2:020F42A0 ds editorPressClear */
void editorPressClear(TrackEditor *self)
{
    if (editorCanClear(self)) {
        editorSetStep(self, stepIdleG);
        soundMenuDenied();
        self->clearScale = FX_ONE / 2;
    } else {
        soundMenuDenied();
    }
}

/* @implements ov2:020F4414 ds editorPressLoad */
void editorPressLoad(TrackEditor *self)
{
    if (editorCanLoad(self)) {
        soundMenuChoose();
        editorSetStep(self, stepLoadC);
    } else {
        soundMenuDenied();
        if (!self->hasSaves) {
            editorHint(self, 0x149D, FALSE);
        }
    }
}

/* @implements ov2:020F4450 ds editorCanLoad */
BOOL editorCanLoad(TrackEditor *self)
{
    if (gIsDownloaded) {
        return FALSE;
    }
    if (saveIsBusy()) {
        return FALSE;
    }
    /* a finished line stands in the way unless it came from the list */
    return self->myTurn && !self->isChallenge && self->step != stepAskSaveB && self->step != stepNoRoomA
        && self->step != stepAskExitA && (self->step != stepDoneD || self->loaded) && self->hasSaves;
}

/* @implements ov2:020F4584 ds editorSetStep */
void editorSetStep(TrackEditor *self, EditorStep next)
{
    self->lastStep = self->step;
    self->step = next;
    self->stepIsNew = 1;
}

/* @implements ov2:020F45B4 ds editorSetSecondStep */
void editorSetSecondStep(TrackEditor *self, EditorStep next)
{
    self->secondStep = next;
    self->secondStepIsNew = 1;
}

/* @implements ov2:020F45D0 ds editorStepNothing */
void editorStepNothing(TrackEditor *self)
{
}

/* @implements ov2:020F45D4 ds editorSetSize
   0 to 1; the knob follows */
void editorSetSize(TrackEditor *self, fx32 size)
{
    self->size = fxClamp(size, 0, FX_ONE);
    if (self->sizeKnob != NULL) {
        self->sizeKnob->moveTo(0xEE000, fxLerp(0x76, 0x3C, self->size) << 12);
    }
}

/* @implements ov2:020F4618 ds editorHint */
void editorHint(TrackEditor *self, s32 text, BOOL waits)
{
    self->hintText = text;
    self->hintWaits = waits;
}

/* @implements ov2:020F4628 ds editorUpdateHint
   the box with advice, on the upper screen; none while the screens fade */
void editorUpdateHint(TrackEditor *self)
{
    if (self->hintText <= 0 || gameSceneIsFading(self)) {
        if (self->hintBox != NULL) {
            objectKill(self->hintBox);
            self->hintBox = NULL;
        }
    } else if (self->hintBox == NULL) {
        if (!gameSceneIsFading(self)) {
            self->hintBox = (HintBox *) objectListMakeOwn(gObjects, 0xEE, 1, 0, 0, 0);
            self->hintBox->back = &self->mainBack;
            textBoxSetRect(self->hintBox, 0x64, 8, 0xF8, 0xB8);
            self->hintBox->screen = 0;
            self->hintBox->style = 0;
            textBoxOpen(self->hintBox, self->hintText);
            self->hintBox->stays = 1;
            if (!self->hintWaits) {
                textBoxLockKeys(self->hintBox);
            }
        }
    } else if (self->hintText != self->hintBox->text) {
        textBoxOpen(self->hintBox, self->hintText);
        if (self->hintWaits) {
            textBoxUnlockKeys(self->hintBox);
        } else {
            textBoxLockKeys(self->hintBox);
        }
    }
}

/* @implements ov2:020F4710 ds editorHintIsRead */
BOOL editorHintIsRead(TrackEditor *self)
{
    if (self->hintBox != NULL) {
        return textBoxIsWritten(self->hintBox);
    }
    return FALSE;
}

/* @implements ov2:020F4728 ds editorDropHint */
void editorDropHint(TrackEditor *self)
{
    self->hintText = -1;
    if (self->hintBox != NULL) {
        objectKill(self->hintBox);
        self->hintBox = NULL;
    }
}

/* @implements ov2:020F4750 ds editorIsOnCanvas */
BOOL editorIsOnCanvas(TrackEditor *self, s32 x, s32 y)
{
    s32 left = self->left;

    if (x >= left + 0x1E && x < left + 0x9A && y >= 0x1E && y < 0x9A) {
        return TRUE;
    }
    return FALSE;
}

}
