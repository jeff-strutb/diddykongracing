/* editorsteps.cpp: the steps of the menu in which a track is drawn (TrackEditor). Each is run once in a frame, with
   stepIsNew set the first time: whose turn it is, waiting for the pen, drawing, the choice of the start, the questions,
   the saved tracks, the way to the race and the way out. The pointers to them stand in the data, one for each place that
   sets a step. */
#include "ds.h"
#include "nitro.h"
#include "trackeditor.h"

extern "C" {

extern const EditorStep stepOutOfInkA, stepOutOfInkB, stepChooseStartA, stepDrawC, stepDoneC, stepIdleC;
extern const EditorStep stepIdleD, stepDrawD, stepDrawE, stepNoRoomB;
extern u8 gOverInternet;                                   /* the game goes over the Nintendo WFC */
extern s32 gameKind;                                  /* the kind of game; 3 battle for one player */
extern s32 gLastScene;                                  /* the mode of the game that was before */
extern u8 gameProgress[];                                 /* the saved game */
extern s32 gVehicle;
extern u8 gTrackIsSaved;                                   /* the track need not be offered for saving after the race */
extern u32 gTime;                                  /* counts the time */
extern struct { u8 pad00[0x1C]; u8 computer; u8 pad1D[7]; s32 character; u8 pad28[0x20]; } gameChoices[8];

typedef struct { u16 title; u8 flags, most; } ChooserTab;       /* title: text, FFFF none */

/* what the list of saved files needs to know: ItemGridSetup of itemgridopen.cpp */
typedef struct {
    s32 left, right, top, bottom;               /* 00: the edges, the second and the last from the screen's own */
    s32 kind;                                   /* 10: the files, 5 tracks */
    const ChooserTab *tabs;                     /* 14 */
    Sprite *(*makePicture)(TrackEditor *self, void *file);      /* 18 */
    void *makeEmpty;                            /* 1C: what stands in a cell without a file */
    s32 unread;                                 /* 20: copied into the list, where nothing reads it */
    void *getChosen;                            /* 24 */
    void (*chosen)(TrackEditor *self, s32 file);        /* 28 */
    void *getTab;                               /* 2C */
    TrackEditor *owner;                         /* 30 */
    s16 rows, columns;                          /* 34 */
    s16 cellWidth, cellHeight;                  /* 38 */
    s16 page, tab;                              /* 3C: the ones to show first */
    s16 tabCount;                               /* 40 */
    s16 cursorGap;                              /* 42 */
    u8 open;                                    /* 44: it comes in at once */
} ChooserSetup;                                 /* 48 */

FileChooser *itemGridInit(FileChooser *self, const ChooserSetup *setup);
void itemGridDestroy(FileChooser *self);
BOOL itemGridGetTotal(FileChooser *self);                  /* there is something to choose */
void itemGridClose(FileChooser *self);                  /* it is to close */
BOOL itemGridIsClosed(FileChooser *self);                  /* and has closed */
u8 *saveFileRead(s32 kind, s32 index, s32 a);          /* loads a saved file */
void *saveDataGetFile(void *file);
s32 saveBeginFile(s32 kind, const void *data, u32 size, s32 index, s32 a);      /* saves one */
BOOL hexUnpackCells(const u8 *track, GridPoint *points);
BOOL hexUnpackPieces(const u8 *track, s32 *pieces);
void netBarrierSet(struct NetSession *net, s32 state);
void netBarrierArrive(struct NetSession *net);
BOOL netBarrierPass(struct NetSession *net, s32 a);
void netSessionClose(void);
void netSessionReset(void);
s32 hexSceneNext(void);
s32 progressGetLastWorld(void *game, s32 kind);                /* the world it was last in, which chooses the arena */
void gameSceneSetFade(Frontend *self, s32 screen, s32 from, s32 a);
void gameSceneFadeTo(Frontend *self, s32 screen, s32 to, s32 a);
void gameSceneSetFadeStep(Frontend *self, s32 planes);
void gameSceneShow(Frontend *self);
void *trackMakeThumbnail(const u8 *track, void **picture, u16 *palette);

/* @implements ov2:020F4778 ds editorStepIdle
   an empty canvas; the pen begins the line */
void editorStepIdle(TrackEditor *self)
{
    if (self->stepIsNew) {
        self->strokeBegins = 1;
        if (playersAreMany()) {
            self->myTurn = hexOwnerIs(playersGetLocal());
            if (self->myTurn) {
                editorQueue(self, 0, 0xFF);
                editorQueue(self, 0, 0xFE);
                editorHint(self, 0x11F8, FALSE);
            } else {
                editorHint(self, 0x11F9, FALSE);
            }
        } else {
            self->myTurn = 1;
            if (self->isLesson) {
                if (!touchHasArea(&self->exitBox)) {
                    self->exitBox.set(0xDC, 0, 0x100, 0x1E);
                    touchAddArea(&self->exitBox);
                }
            } else if (self->isChallenge) {
                editorHint(self, 0x1082, FALSE);
            } else {
                editorHint(self, 0xF9E, FALSE);
            }
        }
        editorClearTrack(self);
        editorSetSize(self, FX_ONE / 2);
        self->stepIsNew = 0;
    }
    if (!self->isLesson) {
        editorShowButtons(self);
    }
    if (!self->hasRoom && !self->toldFull && self->myTurn && !self->isLesson && !self->isChallenge) {
        editorSetStep(self, stepNoRoomB);
        self->toldFull = 1;
        return;
    }
    if (!self->myTurn) {
        editorSetStep(self, stepDrawE);
        return;
    }
    if (self->touching && touchIsPressed() && editorIsOnCanvas(self, self->touch.x, self->touch.y)) {
        self->stroke = self->touch;
        self->lastStroke = self->stroke;
        editorSetStep(self, stepDrawD);
    }
}

/* @implements ov2:020F4934 ds editorStepTakeTurns
   the console that keeps the game together says who draws: the next player after the last one */
void editorStepTakeTurns(TrackEditor *self)
{
    if (self->stepIsNew) {
        netBarrierSet(gNet, 0xB);
        editorClearTrack(self);
        if (!netSessionIsHosting()) {
            hexOwnerSet(-1);
        } else if (hexOwnerGet() == -1) {
            hexOwnerSet(netSessionGetFirst());
        } else {
            do {
                hexOwnerSet(fxWrap(hexOwnerGet() + 1, 0, 7));
            } while (!netSessionIsConnected(hexOwnerGet()));
        }
        netBarrierArrive(gNet);
        self->stepIsNew = 0;
        self->time = 0;
    }
    if (netSessionIsHosting()) {
        if (netBarrierPass(gNet, 1)) {
            TurnMessage message;
            s32 player = hexOwnerGet();

            message.kind = MSG_TURN;
            message.kind |= 0x40;
            message.player = player;
            netMessagesPost(gNet, &message, sizeof(message), ALL_PLAYERS);
            editorSetStep(self, stepIdleD);
        }
    } else if (hexOwnerGet() != -1 && netBarrierPass(gNet, 1)) {
        editorSetStep(self, stepIdleC);
    }
    self->time++;
    if (self->time == 30) {
        editorHint(self, 0x767, FALSE);
    }
}

Sprite *editorMakeFilePicture(TrackEditor *self, void *file);
s32 editorNoFileText(void);
void editorFileChosen(TrackEditor *self, s32 file);

/* @implements ov2:020F4A50 ds editorStepLoad
   the list of the saved tracks */
void editorStepLoad(TrackEditor *self)
{
    BOOL closed = FALSE;

    if (self->stepIsNew) {
        ChooserTab all;
        ChooserSetup setup;
        FileChooser *chooser;

        all.title = 0xFFFF;
        all.flags = 0;
        setup.left = 0x29;
        setup.right = 0x27;
        setup.top = 0x40;
        setup.bottom = 0x40;
        setup.rows = 1;
        setup.columns = 2;
        setup.cellWidth = 0x40;
        setup.cellHeight = 0x40;
        setup.kind = 5;
        setup.tabCount = 1;
        setup.tabs = &all;
        setup.cursorGap = 0x10;
        setup.open = 1;
        setup.tab = 0;
        setup.page = 0;
        setup.makePicture = editorMakeFilePicture;
        setup.makeEmpty = (void *) editorNoFileText;
        setup.owner = self;
        setup.unread = 0;
        setup.getChosen = NULL;
        setup.chosen = editorFileChosen;
        setup.getTab = NULL;
        chooser = (FileChooser *) objectNew(sizeof(FileChooser));
        if (chooser != NULL) {
            chooser = itemGridInit(chooser, &setup);
        }
        self->chooser = chooser;
        if (!itemGridGetTotal(self->chooser)) {
            closed = TRUE;
            self->cancelled = 1;
        } else {
            editorDimSub(self, FALSE);
            editorHint(self, 0x124A, FALSE);
            self->stepIsNew = 0;
            self->time = 0;
        }
        padSetUserOrder(&gPad, &self->keys, 7);
        self->cancelled = 0;
    }
    if (!closed) {
        BOOL back = menuPageIsBack(self, self->touch.x, self->touch.y) ? TRUE : FALSE;

        if ((!self->chooser->update(self->touch.x, self->touch.y) || back) && self->time == 0) {
            self->time = 1;
            itemGridClose(self->chooser);
            if (back) {
                self->cancelled = 1;
            }
        }
        if (self->time == 1 && itemGridIsClosed(self->chooser)) {
            closed = TRUE;
            editorDimSub(self, TRUE);
        }
    }
    if (closed) {
        FileChooser *chooser = self->chooser;

        if (chooser != NULL) {
            itemGridDestroy(chooser);
            objectFree(chooser);
        }
        self->chooser = NULL;
        if (self->cancelled) {
            editorSetStep(self, self->lastStep);
            soundMenuDenied();
        } else {
            editorSetStep(self, stepDoneC);
            soundMenuOpen();
        }
        padSetUserOrder(&gPad, &self->keys, 3);
    }
}

/* @implements ov2:020F4C04 ds editorStepLeave
   both screens go dark; a game with others is closed first */
void editorStepLeave(TrackEditor *self)
{
    BOOL wait;

    if (self->stepIsNew) {
        editorDropHint(self);
        self->fadePlanes = 0xCD;
        gameSceneFadeOutSub(self, 0);
        self->fadePlanes = 0xCD;
        gameSceneFadeOutMain(self, 0);
        self->stepIsNew = 0;
        self->time = 0;
        self->wasHost = 0;
        if (self->leaving && playersAreMany()) {
            if (netSessionIsHosting()) {
                self->wasHost = 1;
            }
            netSessionReset();
            self->networkClosing = 1;
        }
        musicStop(0x1E);
    }
    wait = FALSE;
    if (self->leaving && self->networkClosing) {
        if (self->time == 0 && netSessionIsIdle()) {
            self->time = 1;
            if (!gOverInternet) {
                netSessionClose();
            }
        } else if (!playersAreMany() || (gOverInternet && netSessionIsIdle())) {
            self->time = 2;
        }
        wait = self->time != 2 ? TRUE : FALSE;
    }
    if (!gameSceneIsFading(self) && !wait && self->leaving) {
        if (gameKind == 3) {
            gameSetNextScene(9);
        } else if (self->networkClosing) {
            gameSetNextScene(gOverInternet ? 0xD : 0xA);
        } else {
            gameSetNextScene(gLastScene);
        }
    }
}

static inline void editorSendHalf(const u8 *track, s32 part, s32 begin)
{
    TrackMessage message;

    message.kind = MSG_TRACK_HALF;
    message.kind |= 0x40;
    message.kind |= 0x80;
    message.part = part;
    message.begin = begin;
    MI_CpuCopy8(track + part * TRACK_HALF, message.data, part == 0 ? TRACK_HALF : TRACK_BYTES - TRACK_HALF);
    netMessagesPost(gNet, &message, sizeof(message), ALL_PLAYERS);
}

/* the track to the others, in two halves */
#define editorSendTrack(track, begin) (editorSendHalf(track, 0, begin), editorSendHalf(track, 1, begin))

/* @implements ov2:020F4D38 ds editorStepBegin
   the track goes to the others, and the race begins in one of the four landscapes, a new one each time in a battle for
   one player */
void editorStepBegin(TrackEditor *self)
{
    if (self->stepIsNew) {
        s32 light;

        editorDropHint(self);
        light = 0;
        if (self->dimmed) {
            light = -12;
        }
        gameSceneSetFadeStep(self, 0xCD);
        gameSceneSetFade(self, 1, light, 1);
        gameSceneFadeTo(self, 1, -0x10, 1);
        gameSceneSetFade(self, 0, 0, 1);
        gameSceneFadeTo(self, 0, -0x10, 1);
        self->stepIsNew = 0;
        self->time = 0;
        musicStop(0x1E);
    }
    self->time++;
    if (!gameSceneIsFading(self) || self->time > 30) {
        gVehicle = 0;
        gameChoices[0].computer = 0;
        if (playersAreMany() && self->myTurn) {
            editorSendTrack(gDrawnTrack, 1);
        }
        if (!playersAreMany()) {
            gameChoices[1].character = 10;
            gameChoices[1].computer = 1;
            for (u32 i = 2; i < 8; i++) {
                gameChoices[i].character = 0;
            }
        }
        if (playersAreMany()) {
            gameSetNextScene(hexSceneNext());
        } else if (gameKind == 3) {
            editorArenaAndSteps.arena++;
            editorArenaAndSteps.arena = fxWrap(editorArenaAndSteps.arena, 0, 3);
            switch (editorArenaAndSteps.arena) {
            case 1:
                gameSetNextScene(0x8C);
                break;
            case 2:
                gameSetNextScene(0x8D);
                break;
            case 3:
                gameSetNextScene(0x8E);
                break;
            default:
                gameSetNextScene(0x8B);
                break;
            }
        } else {
            switch (progressGetLastWorld(gameProgress, gameKind)) {
            case 0x7A:
                gameSetNextScene(0x8C);
                break;
            case 0x7B:
                gameSetNextScene(0x8D);
                break;
            case 0x7C:
                gameSetNextScene(0x8E);
                break;
            default:
                gameSetNextScene(0x8B);
                break;
            }
        }
        gTrackIsSaved = self->loaded || !self->hasRoom ? 1 : 0;
    }
}

/* @implements ov2:020F4F7C ds editorMakeFilePicture
   for the list of the saved tracks: a small drawing of one */
Sprite *editorMakeFilePicture(TrackEditor *self, void *file)
{
    u16 palette[0x10];
    void *picture;
    Sprite *sprite;

    trackMakeThumbnail((const u8 *) file, &picture, palette);
    sprite = spriteListAddFile(gSprites, picture, 0x10EF, 0, 0, 1);
    spriteSetFlags(sprite, 0x400000);
    heapFree(file);
    return sprite;
}

/* @implements ov2:020F4FC0 ds editorNoFileText */
s32 editorNoFileText(void)
{
    return 0;
}

/* @implements ov2:020F4FC4 ds editorTakeTrack
   a saved or received track becomes the drawn one */
void editorTakeTrack(TrackEditor *self, const u8 *track)
{
    s32 pieces[TRACK_FULL];

    self->redrawAll = 1;
    hexUnpackCells(track, self->points);
    hexUnpackPieces(track, pieces);
    self->count = track[0];
    self->points[self->count++] = self->points[0];
    for (s32 i = 0; i < self->count; i++) {
        self->drawn[i] = 0xFFF;
    }
    editorShowStart(self, self->points, pieces[0]);
    editorSetSize(self, fxClamp(track[1] << 4, 0, 0xFFF));
    if (self->myTurn) {
        self->loaded = 1;
    }
}

/* @implements ov2:020F5068 ds editorFileChosen */
void editorFileChosen(TrackEditor *self, s32 file)
{
    u8 *track = saveFileRead(5, file, 0);

    editorTakeTrack(self, track);
    if (playersAreMany() && self->myTurn) {
        editorSendTrack(track, 0);
    }
    heapFree(saveDataGetFile(track));
}

/* an answer: a text on a plate that is as wide as it needs */
static inline void editorNewAnswer(Widget **slot, s32 text, fx32 x)
{
    *slot = objectListMakeOwn(gObjects, 0x12A, 4, x, 0x82000, 0);
    menuLabelSetText(*slot, textGet(text, 0), 2, 1);
    menuPlateSetPicture(*slot, plateFrameForWidth(menuLabelGetWidth(*slot) + 5, 0), 0x9C7, 1);
}

static inline void editorNewQuestion(TrackEditor *self, Message *message, s32 text)
{
    gameTextInit(message, textGet(text, 0));
    gameTextWrap(message, 0xEC, 2);
    self->question = objectListMakeOwn(gObjects, 0x129, 4, 0x80000, 0x3C000, 0);
    menuLabelSetText(self->question, message->chars, 2, 1);
}

static inline BOOL editorTouchesAnswer(TrackEditor *self, Widget *answer)
{
    return isNearMiddle(self->touch.x, self->touch.y, answer->pos.x >> 12, answer->pos.y >> 12, 0x14, 0xC);
}

static inline void widgetDrop(Widget **slot)
{
    if (*slot != NULL) {
        objectKill(*slot);
        *slot = NULL;
    }
}

/* @implements ov2:020F5130 ds editorStepAskSave
   whether the track is to be saved before the race; the race waits for the card. With no room left it can only say so */
void editorStepAskSave(TrackEditor *self)
{
    BOOL back;
    BOOL yes;
    BOOL no;
    BOOL touched;

    if (self->stepIsNew) {
        editorDimSub(self, FALSE);
        if (self->hasRoom) {
            Message message;

            editorNewQuestion(self, &message, 0x124D);
            editorNewAnswer(&self->yes, 0x124E, 0x55000);
            editorNewAnswer(&self->no, 0x124F, 0xAA000);
            gameTextDestroy(&message);
        } else {
            Message message;

            editorNewQuestion(self, &message, 0x14E2);
            editorNewAnswer(&self->yes, 0xB76, 0x55000);
            editorNewAnswer(&self->no, 0x14E3, 0xAA000);
            gameTextDestroy(&message);
        }
        self->time = 0;
    }
    back = FALSE;
    touched = menuPageIsBack(self, self->touch.x, self->touch.y) ? TRUE : FALSE;
    if ((self->keys.pressed & KEY_B) || touched) {
        soundMenuBack();
        back = TRUE;
    }
    yes = FALSE;
    no = FALSE;
    if (!self->stepIsNew && !back) {
        if (self->time == 0 && self->touching && touchIsPressed()) {
            if (editorTouchesAnswer(self, self->yes)) {
                yes = TRUE;
                soundMenuChoose();
            }
            if (editorTouchesAnswer(self, self->no)) {
                if (self->hasRoom) {
                    no = TRUE;
                    soundMenuChoose();
                } else {
                    back = TRUE;
                }
            }
        }
        if (self->keys.pressed & KEY_A) {
            yes = TRUE;
            soundMenuChoose();
        }
        if (yes) {
            self->time = 1;
        }
        if (yes && !back) {
            editorPackTrack(self, gDrawnTrack);
            self->saveBuffer = heapAlloc(TRACK_BYTES, 0x29);
            MI_CpuCopy8(gDrawnTrack, self->saveBuffer, TRACK_BYTES);
            self->saveHandle = saveBeginFile(5, self->saveBuffer, TRACK_BYTES, 0xFFFF, 0);
            self->loaded = 1;
        }
    }
    if (no || (self->time == 1 && !saveIsBusy()) || back) {
        widgetDrop(&self->question);
        widgetDrop(&self->yes);
        widgetDrop(&self->no);
        if (back) {
            editorDimSub(self, TRUE);
            editorSetStep(self, self->lastStep);
        } else {
            editorGoRace(self);
        }
    }
    self->stepIsNew = 0;
}

/* @implements ov2:020F5530 ds editorStepAskExit */
void editorStepAskExit(TrackEditor *self)
{
    BOOL back;
    BOOL yes;
    BOOL touched;

    if (self->stepIsNew) {
        Message message;

        editorDimSub(self, FALSE);
        editorNewQuestion(self, &message, 0x14EC);
        editorNewAnswer(&self->yes, 0x124E, 0x55000);
        editorNewAnswer(&self->no, 0x124F, 0xAA000);
        self->stepIsNew = 0;
        self->time = 0;
        gameTextDestroy(&message);
        return;
    }
    back = FALSE;
    touched = menuPageIsBack(self, self->touch.x, self->touch.y) ? TRUE : FALSE;
    if ((self->keys.pressed & KEY_B) || touched) {
        back = TRUE;
        soundMenuBack();
    }
    yes = FALSE;
    if (!back) {
        if (self->time == 0 && self->touching && touchIsPressed()) {
            if (editorTouchesAnswer(self, self->yes)) {
                yes = TRUE;
                soundMenuChoose();
            }
            if (editorTouchesAnswer(self, self->no)) {
                back = TRUE;
                soundMenuBack();
            }
            if (yes) {
                self->time = 1;
            }
        }
        if (self->keys.pressed & KEY_A) {
            yes = TRUE;
            soundMenuChoose();
        }
        if (yes && !back) {
            editorLeave(self);
        }
    }
    if (yes || back) {
        widgetDrop(&self->question);
        widgetDrop(&self->yes);
        widgetDrop(&self->no);
        if (back) {
            editorDimSub(self, TRUE);
            editorSetStep(self, self->lastStep);
        }
    }
}

/* @implements ov2:020F57A8 ds editorStepNoRoom
   says once that no more tracks can be saved */
void editorStepNoRoom(TrackEditor *self)
{
    BOOL back;
    BOOL touched;

    if (self->stepIsNew) {
        Message message;

        gameSceneShow(self);
        editorDimSub(self, FALSE);
        editorNewQuestion(self, &message, 0x14E2);
        editorNewAnswer(&self->yes, 0xB76, 0x80000);
        self->stepIsNew = 0;
        self->time = 0;
        gameTextDestroy(&message);
    }
    back = FALSE;
    touched = menuPageIsBack(self, self->touch.x, self->touch.y) ? TRUE : FALSE;
    if ((self->keys.pressed & KEY_B) || touched) {
        back = TRUE;
    }
    if (self->time == 0 && self->touching && touchIsPressed() && editorTouchesAnswer(self, self->yes)) {
        back = TRUE;
    }
    if (back) {
        widgetDrop(&self->question);
        widgetDrop(&self->yes);
        soundMenuChoose();
        editorDimSub(self, TRUE);
        editorSetStep(self, self->lastStep);
    }
}

/* @implements ov2:020F5944 ds editorStroke
   the pen is at a dot of the screen: the hexagon there comes to the line, if it is a new one */
void editorStroke(TrackEditor *self, s32 x, s32 y)
{
    if (STEP_IS(self, editorStepsB, 2, stepDrawC)) {
        GridPoint point;

        hexCellAt(x - 0x18 - self->left, y - 0x18, TRUE, &self->lastPoint, &point);
        if (!vec2Equal(&self->lastPoint, &point)) {
            if (editorAddPoint(self, &point)) {
                if (!editorTrackIsClosed(self)) {
                    editorJoinEnds(self);
                }
                if (editorTrackIsClosed(self)) {
                    editorSetStep(self, stepChooseStartA);
                } else if (self->count == TRACK_FULL) {
                    editorSetStep(self, stepOutOfInkB);
                } else if (self->soundWait == 0) {
                    soundPlaySimple(4, 0x400, 0, 0);
                    self->soundWait = 5;
                }
            } else {
                editorSetStep(self, stepOutOfInkA);
            }
            self->lastPoint = point;
        }
    }
}

/* @implements ov2:020F5A40 ds editorStrokeDot */
void editorStrokeDot(s32 x, s32 y, TrackEditor *self)
{
    editorStroke(self, x, y);
}

/* @implements ov2:020F5A54 ds editorStepDraw
   the line follows the pen; the others get its points, ten at a time or after a quarter of a second */
void editorStepDraw(TrackEditor *self)
{
    if (self->stepIsNew) {
        self->stepIsNew = 0;
        if (playersAreMany()) {
            if (self->myTurn) {
                editorHint(self, 0x11F8, FALSE);
            }
        } else if (self->isChallenge) {
            editorHint(self, 0x1082, FALSE);
        } else if (!self->isLesson) {
            editorHint(self, 0xF9E, FALSE);
        }
    }
    if (self->myTurn && self->touching && editorIsOnCanvas(self, self->touch.x, self->touch.y) && !self->isLesson) {
        self->lastStroke = self->stroke;
        self->stroke = self->touch;
        lineWalk(self->lastStroke.x, self->lastStroke.y, self->stroke.x, self->stroke.y, editorStrokeDot, self);
        self->strokeTime = gTime;
        if (playersAreMany()) {
            if (self->strokeBegins) {
                editorQueue(self, self->lastStroke.x, self->lastStroke.y);
                self->strokeBegins = 0;
            }
            editorQueue(self, self->touch.x, self->touch.y);
        }
    }
    if (playersAreMany() && gTime - self->strokeTime > 15 && self->queued != 0) {
        editorQueue(self, 0, 0xFE);
    }
}

/* @implements ov2:020F5BB4 ds editorStepOutOfInk
   the line is too long or cannot go on: only clear helps */
void editorStepOutOfInk(TrackEditor *self)
{
    if (self->stepIsNew) {
        if (!self->isLesson) {
            editorHint(self, 0xFA0, FALSE);
            soundMenuDenied();
        }
        self->stepIsNew = 0;
    }
}

/* @implements ov2:020F5BE8 ds editorStepChooseStart
   the line is closed; the pen, once it has been up for eight frames, shows where the race begins */
void editorStepChooseStart(TrackEditor *self)
{
    if (self->stepIsNew) {
        if (playersAreMany()) {
            editorQueue(self, 0, 0xFE);
        }
        if (!self->isLesson) {
            if (!playersAreMany() || hexOwnerIs(playersGetLocal())) {
                editorHint(self, 0x1063, FALSE);
            } else {
                editorHint(self, 0x11FA, FALSE);
            }
        }
        self->stepIsNew = 0;
        self->time = 0;
    }
    if (self->time < 8) {
        if (!self->touching) {
            self->time++;
        } else {
            self->time = 0;
        }
    } else if (self->myTurn && self->touching && editorIsOnCanvas(self, self->touch.x, self->touch.y)) {
        editorTouchStart(self, self->touch.x, self->touch.y);
        editorQueue(self, 0, 0xFE);
        editorQueue(self, 0, 0xFD);
        editorQueue(self, self->touch.x, self->touch.y);
        editorQueue(self, 0, 0xFE);
    }
}

/* @implements ov2:020F5CE0 ds editorStepDone
   nothing is left to do but to press check */
void editorStepDone(TrackEditor *self)
{
    if (self->stepIsNew) {
        if (!self->isLesson) {
            if (!playersAreMany() || hexOwnerIs(playersGetLocal())) {
                editorHint(self, 0xF9F, FALSE);
            } else {
                editorHint(self, 0x11FB, FALSE);
            }
        }
        self->stepIsNew = 0;
    }
}

}
