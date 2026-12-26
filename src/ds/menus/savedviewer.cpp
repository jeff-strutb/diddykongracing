/* savedviewer.cpp: shows the things a player has saved, one at a time: player icons, billboards, wish tracks, recorded
   sounds and ghosts. The arrows left and right change the kind, up and down the thing. It is used in three ways: to
   erase things and choose the one in use, to send them to a friend, and to take what a friend sends. Sending goes by a
   question and an answer: SHARE_ASK carries the kind, SHARE_ANSWER says whether there is room; then the data goes. */
#include "ds.h"
#include "nitro.h"
#include "menupage.h"

#pragma optimize_for_size on

enum {
    SAVED_ICON = 1, SAVED_SOUND = 2, SAVED_GHOST = 3, SAVED_FRIEND_GHOST = 4, SAVED_TRACK = 5, SAVED_BILLBOARD = 6,
    SAVED_KINDS = 6
};
enum { VIEWER_MANAGE = 1, VIEWER_SEND = 2, VIEWER_RECEIVE = 3 };
enum {
    VIEWER_READY = 1, VIEWER_PLAYING = 2, VIEWER_ERASE = 3, VIEWER_SAVE_CHOICE = 4, VIEWER_SAVE_SOUNDS = 5,
    VIEWER_SEND_ALL = 6, VIEWER_TRANSFER = 7, VIEWER_STORE = 8
};
enum { ARROW_LEFT, ARROW_RIGHT, ARROW_UP, ARROW_DOWN };
/* what the text for the one who takes says */
enum { RECEIVE_WAIT, RECEIVE_OK, RECEIVE_NO_ROOM, RECEIVE_HAS_IT, RECEIVE_NOT_BETTER };

#define SHARE_ASK 0x29
#define SHARE_ANSWER 0x2A
#define SHARE_CHANNEL 9
#define SPRITE_HIDDEN 0x40
#define SPRITE_BITMAP 0x400000
#define PAD_A 0x01
#define PAD_RIGHT 0x10
#define PAD_LEFT 0x20
#define PAD_UP 0x40
#define PAD_DOWN 0x80
#define NO_TEXT_SHOWN (-0x78)                   /* a text stands still for two seconds, then it blinks */

typedef struct {
    s32 file;                                   /* 0: which of the saved things */
    s16 title;                                  /* 4 */
    u8 canChoose;                               /* 6: one of them can be in use */
    u8 canSendAll;                              /* 7 */
    u8 canSend;                                 /* 8 */
    u8 pad9[3];
} SavedKind;                                    /* C */

typedef struct { u8 pad0[8]; u16 id; } SavedHead;
typedef struct { u32 address; SavedHead *head; u8 pad8[0x18]; } SavedEntry;
typedef struct { u8 pad0[8]; u32 count; SavedEntry *entries; } SavedList;
typedef struct { s32 track, driver, speed, padC, time; } SavedGhost;
typedef struct { u8 pad0[0x32]; u16 billboard, icon; } PlayerSettings;
typedef struct { s32 kind, size; void *data; } ReceivedThing;

typedef struct { u8 kind; u8 pad1[3]; s32 file; } ShareAsk;
typedef struct { u8 kind; u8 pad1[3]; s32 accepted, busy; } ShareAnswer;

typedef struct {
    s32 state;                                  /* 00 */
    void *playData;                             /* 04 */
    s32 sound;                                  /* 08 */
    Glide ownOut;                               /* 0C */
    fx32 *out;                                  /* 14: how far the page is out */
    MenuButton *spareButtons[2];                /* 18: taken away at the end, but never made */
    MenuLabel *chooseText;                      /* 20: when sending, the text for all */
    MenuLabel *eraseText;                       /* 24: when sending, the text to send */
    fx32 chooseScale, eraseScale;               /* 28 */
    MenuIcon *chosenMark;                       /* 30 */
    MenuIcon *plate, *frame;                    /* 34 */
    MenuIcon *arrows[4];                        /* 3C */
    MenuLabel *question;                        /* 4C */
    MenuLabel *playText;                        /* 50 */
    MenuLabel *yesText;                         /* 54 */
    MenuLabel *noText;                          /* 58 */
    u8 asking;                                  /* 5C */
    u8 pad5D[3];
    MenuLabel *friendName;                      /* 60 */
    MenuLabel *friendTitle;                     /* 64 */
    MenuLabel *erasedText;                      /* 68 */
    s32 erasedTime;                             /* 6C */
    MenuLabel *sendingText;                     /* 70 */
    MenuLabel *countText;                       /* 74 */
    MenuLabel *title;                           /* 78 */
    s32 kind;                                   /* 7C: place in savedKinds */
    u8 oneKind;                                 /* 80 */
    u8 pad81[3];
    SavedList *list;                            /* 84 */
    s32 eraseJob;                               /* 88 */
    s32 index;                                  /* 8C */
    void *trackPicture, *trackInfo;             /* 90 */
    u8 pad98[0x1C];
    Sprite *picture;                            /* B4 */
    MenuLabel *driverText;                      /* B8 */
    MenuLabel *trackText;                       /* BC */
    MenuLabel *speedText;                       /* C0 */
    MenuLabel *spareText;                       /* C4: the same */
    MenuLabel *timeText;                        /* C8 */
    MenuLabel *eventText;                       /* CC */
    u8 canErase;                                /* D0 */
    u8 canChoose;                               /* D1 */
    u8 canSend;                                 /* D2 */
    u8 canSendAll;                              /* D3 */
    s32 lastState;                              /* D4 */
    s32 mode;                                   /* D8 */
    MenuPad pad;                                /* DC */
    u8 padF0[4];
    void *data;                                 /* F4 */
    s32 size;                                   /* F8 */
    MenuLabel *message;                         /* FC */
    s32 blink;                                  /* 100: negative while the message stands still */
    s32 receivedId;                             /* 104 */
    u8 sendingAll;                              /* 108 */
    u8 pad109[3];
    s32 askAgain;                               /* 10C: frames until the next question */
    s32 sent;                                   /* 110 */
    u8 waiting;                                 /* 114: for the answer */
    u8 pad115[3];
} SavedViewer;                                  /* 118 */

extern "C" {

extern const SavedKind savedKinds[SAVED_KINDS];
extern PlayerSettings gPictures;
extern u8 gameOptions;                           /* the volume of the music */
extern ReceivedThing gReceivedThing;
extern void *gSprites;                        /* the sprites */
extern void *gObjects;                        /* the objects */
extern void *gNet;                        /* the link to the others */
extern u8 gPad[];                         /* the pad */

s32 saveChipGetState(void);
void *saveDataGetFile(void *data);
void saveDirFree(SavedList *list);
void *saveFileReadIndex(s32 file, s32 index, s32 *size);
s32 saveKindIsNew(s32 file, void *data, s32 size);
void netSessionClose(void);
s32 netSessionIsJoined(void);
s32 netSessionGetFirst(void);
void netSessionGetName(s32 slot, u16 *name);
s32 netSessionIsConnected(s32 slot);
void netTransferOpen(void);
s32 netTransferCountFinished(void);
void netTransferClearFinished(void);
void netTransferSend(void *data, s32 size, s32 channel);
void netTransferSetReceived(s32 channel, s32 a);
void netTransferSetAllocate(s32 channel, void *(*getRoom)(s32 a, s32 size));
void netMessagesPost(void *link, void *event, s32 size, s32 to);
void netMessagesListen(void *link, s32 kind, void *function, void *arg);
void netMessagesUnlisten(void *link, s32 kind, void *function);
void objectKill(void *object);
void *objectListMakeOwn(void *objects, s32 kind, s32 flags, fx32 x, fx32 y, fx32 z);
s32 fxWrap(s32 value, s32 low, s32 high);
s32 isNearMiddle(s32 x, s32 y, s32 centreX, s32 centreY, s32 halfWidth, s32 halfHeight);
void spriteSetFlags(Sprite *sprite, s32 flags);
void spriteClearFlags(Sprite *sprite, s32 flags);
void spriteSetSize(Sprite *sprite, fx32 scaleX, fx32 scaleY, s32 angle);
void spriteListSetOrder(void *sprites, Sprite *sprite, s32 order, s32 a);
Sprite *spriteListAddFile(void *sprites, void *data, s32 palette, s32 x, s32 y, s32 screen);
Sprite *spriteListAddAt(void *sprites, s32 cell, s32 palette, s32 x, s32 y, s32 screen);
s32 objGetPriority(void);
void textCopy(const u16 *text, u16 *to);
s32 textLength(const u16 *text);
void textFromAscii(const char *text, u16 *to);
void textFromNumber(s32 number, u16 *to);
const u16 *textGet(s32 text, s32 a);
void timeToAscii(s32 time, char *to);
s32 touchIsPressed(void);
void padAddUser(void *pads, MenuPad *pad, s32 order);
void padRemoveUser(void *pads, MenuPad *pad);
void padReadUser(void *pads, MenuPad *pad);
void imageMakeTiles(void *data, s32 width, s32 height, void **picture);
void *soundRecordingUnpack(void *data);
void musicSetVolume(s32 volume, s32 frames);
s32 soundPlayRecording(void *data, fx32 volume, s32 a);
s32 soundIsPlaying(s32 sound);
void *heapAlloc(u32 size, s32 tag);
void heapFree(void *p);
void *arrayNewTagged(u32 size, s32 tag);
void objectFree(void *p);
s32 characterGetName(s32 driver);
s32 saveIsBusy(void);
void saveGame(void);
void saveCommon(void);
s32 saveBeginFile(s32 file, void *data, s32 size, s32 id, s32 *time);
s32 saveCountVoices(void);
s32 trackGetName(s32 track);
void soundMenuMove(void);
void soundMenuDenied(void);
void soundMenuOpen(void);
void menuButtonSetProgress(void *object, fx32 *out);
void menuIconSetPicture(MenuIcon *icon, s32 cell, s32 palette, s32 screen);
void menuLabelSetText(MenuLabel *label, const u16 *text, s32 font, s32 screen);
void menuLabelSetAscii(MenuLabel *label, const char *text, s32 font, s32 screen);
s32 menuLabelGetWidth(MenuLabel *label);
s32 menuLabelGetHeight(MenuLabel *label);
void slideSet(Slide *slide, s32 direction, fx32 start, s32 speed);
void glideInit(Glide *glide);
void glideDestroy(Glide *glide);
void keyListenerInit(MenuPad *pad);
void driveChooseKey(s32 track, s32 speed, s32 time, u16 *id);
s32 driveIsToBeKept(SavedGhost *ghost);
s32 saveKindHasRoom(s32 file);
void savesAreOpen(void);
s32 savesDelete(SavedEntry *entry);
s32 savesStepDelete(s32 *job);
SavedList *savesGetDir(s32 file);
void *savesReadFile(SavedList *list, s32 index, s32 *size);
void trackMakeThumbnail(void *data, void **picture, void **info);
s32 playersGetLocalSlot(void);

void savedViewerClearPicture(SavedViewer *self);
void shareEventInit(void *event, s32 kind, s32 reliable);
void savedViewerControl(SavedViewer *self, s32 x, s32 y);
void savedViewerSend(SavedViewer *self);
void savedViewerSendAll(SavedViewer *self);
void savedViewerAskErase(SavedViewer *self);
void savedViewerChoose(SavedViewer *self);
void savedViewerShowButtons(SavedViewer *self);
void savedViewerSelectFile(SavedViewer *self, s32 file);
void savedViewerChangeKind(SavedViewer *self, s32 by);
void savedViewerMove(SavedViewer *self, s32 by);
void savedViewerSetCount(SavedViewer *self);
void savedViewerSelectId(SavedViewer *self, s32 id);
void savedViewerPlay(SavedViewer *self);
void savedViewerErase(SavedViewer *self);
void savedViewerStoreChoice(SavedViewer *self);
s32 savedViewerIsChosen(SavedViewer *self);
void savedViewerSetChosen(SavedViewer *self, s32 file, s32 id);
void savedViewerShowMark(SavedViewer *self);
void savedViewerSetReceiveText(SavedViewer *self, s32 text);
void savedViewerSetSendText(SavedViewer *self, s32 text);
void savedViewerBlinkReceive(SavedViewer *self);
void savedViewerBlinkSend(SavedViewer *self);
void savedViewerOnAsk(SavedViewer *self, ShareAsk *ask);
void savedViewerOnAnswer(SavedViewer *self, ShareAnswer *answer);
void *savedViewerGetRoom(s32 a, s32 size);

#define ACTOR_DROP(actor)                                                                                              \
    if ((actor) != NULL) {                                                                                             \
        objectKill(actor);                                                                                          \
        (actor) = NULL;                                                                                                \
    }

static inline void *menuPut(s32 kind, s32 x, s32 y)
{
    return objectListMakeOwn(gObjects, kind, 4, x << 12, y << 12, 0);
}

static inline s32 touchedAt(s32 x, s32 y, MenuButton *button, s32 halfWidth, s32 halfHeight)
{
    return isNearMiddle(x, y, button->pos.x >> 12, button->pos.y >> 12, halfWidth, halfHeight);
}

static inline BOOL soundsAreSaving(void)
{
    if (saveCountVoices() != 5) {
        return TRUE;
    }
    return FALSE;
}

static inline void spriteSetOrder(Sprite *sprite, s32 order)
{
    spriteListSetOrder(gSprites, sprite, order, objGetPriority());
}

/* @implements main:0204ACB4 ds savedViewerInit
   onlyFile: 0 for all kinds; out: how far the page is out, NULL when it does not slide */
SavedViewer *savedViewerInit(SavedViewer *self, s32 mode, s32 onlyFile, fx32 *out)
{
    u16 name[12];

    glideInit(&self->ownOut);
    keyListenerInit(&self->pad);
    self->mode = mode;
    savesAreOpen();
    if (self->mode == VIEWER_SEND) {
        netMessagesListen(gNet, SHARE_ANSWER, (void *) savedViewerOnAnswer, self);
    }
    if (self->mode == VIEWER_RECEIVE) {
        netMessagesListen(gNet, SHARE_ASK, (void *) savedViewerOnAsk, self);
    }
    if (out != NULL) {
        self->out = out;
    } else {
        self->out = &self->ownOut.value;
    }
    if (self->mode != VIEWER_RECEIVE) {
        MenuIcon *icon = (MenuIcon *) menuPut(0x127, 0x1E, 0x59);
        menuButtonSetProgress(icon, self->out);
        slideSet(&icon->slide, 4, 0, 0x1000);
        menuIconSetPicture(icon, 0x1226, 0x11F5, 1);
        self->arrows[ARROW_LEFT] = icon;

        icon = (MenuIcon *) menuPut(0x127, 0xE2, 0x59);
        menuButtonSetProgress(icon, self->out);
        slideSet(&icon->slide, 3, 0, 0x1000);
        menuIconSetPicture(icon, 0x144B, 0x11F5, 1);
        self->arrows[ARROW_RIGHT] = icon;

        icon = (MenuIcon *) menuPut(0x127, 0x80, 0x20);
        menuButtonSetProgress(icon, self->out);
        slideSet(&icon->slide, 2, 0, 0x1000);
        menuIconSetPicture(icon, 0x144C, 0x11F5, 1);
        self->arrows[ARROW_UP] = icon;

        icon = (MenuIcon *) menuPut(0x127, 0x80, 0x93);
        menuButtonSetProgress(icon, self->out);
        slideSet(&icon->slide, 1, 0, 0x1000);
        menuIconSetPicture(icon, 0x144D, 0x11F5, 1);
        self->arrows[ARROW_DOWN] = icon;

        icon = (MenuIcon *) menuPut(0x127, 0x58, 0x31);
        menuButtonSetProgress(icon, self->out);
        slideSet(&icon->slide, 0, 0, 0);
        menuIconSetPicture(icon, 0x10F1, 0x10F4, 1);
        spriteSetFlags(icon->sprite, SPRITE_HIDDEN);
        spriteSetOrder(icon->sprite, 0x50);
        self->chosenMark = icon;
    }
    if (self->mode == VIEWER_MANAGE) {
        MenuLabel *label;

        self->eraseText = (MenuLabel *) menuPut(0x129, 0xBE, 0xAA);
        menuButtonSetProgress(self->eraseText, self->out);
        slideSet(&self->eraseText->slide, 1, 0, 0x800);
        menuLabelSetText(self->eraseText, textGet(0x11EB, 0), 5, 1);
        self->chooseText = (MenuLabel *) menuPut(0x129, 0x46, 0xAA);
        menuButtonSetProgress(self->chooseText, self->out);
        slideSet(&self->chooseText->slide, 1, 0, 0x800);
        menuLabelSetText(self->chooseText, textGet(0x11EC, 0), 5, 1);

        label = (MenuLabel *) menuPut(0x129, 0x80, 0x94);
        menuButtonSetProgress(label, self->out);
        slideSet(&label->slide, 0, 0, 0x1000);
        menuLabelSetText(label, textGet(0x81E, 0), 5, 1);
        spriteSetFlags(label->text, SPRITE_HIDDEN);
        self->question = label;

        label = (MenuLabel *) menuPut(0x129, 0x28, 0xAA);
        menuButtonSetProgress(label, self->out);
        slideSet(&label->slide, 0, 0, 0x1000);
        menuLabelSetText(label, textGet(0x81F, 0), 5, 1);
        label->align = 0;
        self->yesText = label;

        label = (MenuLabel *) menuPut(0x129, 0xD8, 0xAA);
        menuButtonSetProgress(label, self->out);
        slideSet(&label->slide, 0, 0, 0x1000);
        menuLabelSetText(label, textGet(0x820, 0), 5, 1);
        label->align = 0;
        self->noText = label;

        label = (MenuLabel *) menuPut(0x129, 0x46, 0xAA);
        menuButtonSetProgress(label, self->out);
        slideSet(&label->slide, 1, 0, 0x1000);
        menuLabelSetText(label, textGet(0x1452, 0), 5, 1);
        spriteSetFlags(label->text, SPRITE_HIDDEN);
        self->playText = label;
    } else if (self->mode == VIEWER_SEND) {
        self->eraseText = (MenuLabel *) menuPut(0x129, 0xBE, 0xAA);
        menuButtonSetProgress(self->eraseText, self->out);
        slideSet(&self->eraseText->slide, 1, 0, 0x800);
        menuLabelSetText(self->eraseText, textGet(0x11E9, 0), 5, 1);
        self->chooseText = (MenuLabel *) menuPut(0x129, 0x46, 0xAA);
        menuButtonSetProgress(self->chooseText, self->out);
        slideSet(&self->chooseText->slide, 1, 0, 0x800);
        menuLabelSetText(self->chooseText, textGet(0x11EA, 0), 5, 1);
        self->sendingText = (MenuLabel *) menuPut(0x129, 0x80, 0xAA);
        menuButtonSetProgress(self->sendingText, self->out);
        menuLabelSetText(self->sendingText, textGet(0x148C, 0), 0, 1);
        self->sendingText->text->flags = SPRITE_HIDDEN;
    }
    if (self->mode != VIEWER_MANAGE) {
        name[0] = 0;
        if (netSessionIsJoined()) {
            netSessionGetName(netSessionGetFirst(), name);
        } else {
            for (s32 i = 0; i < 8; i++) {
                if (i != playersGetLocalSlot() && netSessionIsConnected(i)) {
                    netSessionGetName(i, name);
                    break;
                }
            }
        }
        if (name[0] != 0) {
            self->friendTitle = (MenuLabel *) menuPut(0x129, 0x80, 0x10);
            menuButtonSetProgress(self->friendTitle, self->out);
            menuLabelSetText(self->friendTitle, textGet(0x11EE, 0), 5, 0);
            self->friendName = (MenuLabel *) menuPut(0x129, 0x80, 0x24);
            menuButtonSetProgress(self->friendName, self->out);
            menuLabelSetText(self->friendName, name, 5, 0);
        }
    }
    self->chooseScale = FX_ONE;
    self->eraseScale = FX_ONE;

    MenuIcon *icon = (MenuIcon *) menuPut(0x127, 0x7F, 0x59);
    menuButtonSetProgress(icon, self->out);
    slideSet(&icon->slide, 0, 0, 0);
    menuIconSetPicture(icon, 0x10F8, 0x10F5, 1);
    spriteSetFlags(icon->sprite, SPRITE_HIDDEN);
    spriteSetOrder(icon->sprite, 0x65);
    self->frame = icon;

    icon = (MenuIcon *) menuPut(0x127, 0x80, 0x59);
    menuButtonSetProgress(icon, self->out);
    slideSet(&icon->slide, 0, 0, 0);
    menuIconSetPicture(icon, 0x10F7, 0x10F5, 1);
    spriteSetFlags(icon->sprite, SPRITE_HIDDEN);
    spriteSetOrder(icon->sprite, 0x66);
    self->plate = icon;

    self->pad.mask = 0x2FFF;
    padAddUser(gPad, &self->pad, 7);
    if (self->mode != VIEWER_RECEIVE) {
        self->oneKind = FALSE;
        if (onlyFile != 0) {
            self->oneKind = TRUE;
            savedViewerSelectFile(self, onlyFile);
        } else {
            self->kind = 0;
            savedViewerChangeKind(self, 0);
        }
    }
    self->playData = NULL;
    self->asking = FALSE;
    savedViewerShowButtons(self);
    if (self->mode == VIEWER_RECEIVE) {
        savedViewerSetReceiveText(self, RECEIVE_WAIT);
    }
    self->state = VIEWER_READY;
    return self;
}

/* @implements main:0204B388 ds savedViewerDestroy */
SavedViewer *savedViewerDestroy(SavedViewer *self)
{
    if (self->mode == VIEWER_SEND) {
        netMessagesUnlisten(gNet, SHARE_ANSWER, (void *) savedViewerOnAnswer);
    }
    if (self->mode == VIEWER_RECEIVE) {
        netMessagesUnlisten(gNet, SHARE_ASK, (void *) savedViewerOnAsk);
    }
    padRemoveUser(gPad, &self->pad);
    savedViewerClearPicture(self);
    ACTOR_DROP(self->friendTitle)
    ACTOR_DROP(self->friendName)
    ACTOR_DROP(self->message)
    ACTOR_DROP(self->chosenMark)
    ACTOR_DROP(self->chooseText)
    ACTOR_DROP(self->eraseText)
    ACTOR_DROP(self->spareButtons[0])
    ACTOR_DROP(self->spareButtons[1])
    ACTOR_DROP(self->playText)
    ACTOR_DROP(self->arrows[ARROW_LEFT])
    ACTOR_DROP(self->arrows[ARROW_RIGHT])
    ACTOR_DROP(self->arrows[ARROW_UP])
    ACTOR_DROP(self->arrows[ARROW_DOWN])
    ACTOR_DROP(self->question)
    ACTOR_DROP(self->yesText)
    ACTOR_DROP(self->noText)
    ACTOR_DROP(self->title)
    ACTOR_DROP(self->plate)
    ACTOR_DROP(self->frame)
    ACTOR_DROP(self->erasedText)
    ACTOR_DROP(self->sendingText)
    ACTOR_DROP(self->countText)
    if (self->list != NULL) {
        saveDirFree(self->list);
        self->list = NULL;
    }
    glideDestroy(&self->ownOut);
    return self;
}

/* @implements main:0204B534 ds savedViewerClearPicture
   takes away what shows the present thing */
void savedViewerClearPicture(SavedViewer *self)
{
    if (self->data != NULL) {
        heapFree(saveDataGetFile(self->data));
        self->data = NULL;
    }
    if (self->picture != NULL) {
        self->picture->release();
        self->picture = NULL;
    }
    ACTOR_DROP(self->timeText)
    ACTOR_DROP(self->trackText)
    ACTOR_DROP(self->spareText)
    ACTOR_DROP(self->speedText)
    ACTOR_DROP(self->driverText)
    ACTOR_DROP(self->eventText)
    spriteSetFlags(self->plate->sprite, SPRITE_HIDDEN);
    spriteSetFlags(self->frame->sprite, SPRITE_HIDDEN);
}

/* @implements main:0204B608 ds savedViewerUpdate
   x and y: where the pen is */
void savedViewerUpdate(SavedViewer *self, s32 x, s32 y)
{
    s32 entered = FALSE;

    if (self->state != self->lastState) {
        self->lastState = self->state;
        entered = TRUE;
    }
    if (self->sendingText != NULL) {
        self->sendingText->text->flags = SPRITE_HIDDEN;
    }
    if (self->erasedTime != 0) {
        self->erasedTime--;
        if (self->erasedTime == 0) {
            ACTOR_DROP(self->erasedText)
        }
    }
    switch (self->state) {
    case VIEWER_READY:
        padReadUser(gPad, &self->pad);
        if (self->mode != VIEWER_RECEIVE) {
            savedViewerControl(self, x, y);
        }
        break;
    case VIEWER_PLAYING:
        if (!soundIsPlaying(self->sound)) {
            heapFree(self->playData);
            self->playData = NULL;
            self->sound = -1;
            musicSetVolume(gameOptions, 30);
            self->state = VIEWER_READY;
        }
        break;
    case VIEWER_ERASE:
        if (entered) {
            self->eraseJob = savesDelete(&self->list->entries[self->index]);
            ACTOR_DROP(self->erasedText)
            self->erasedText = (MenuLabel *) menuPut(0x129, 0x80, 0xB6);
            menuButtonSetProgress(self->erasedText, self->out);
            menuLabelSetText(self->erasedText, textGet(0x147D, 0), 0, 1);
            self->erasedTime = 30;
        }
        if (savesStepDelete(&self->eraseJob) && saveChipGetState() == 2) {
            s32 chosen = savedViewerIsChosen(self);
            s32 index = self->index;

            savedViewerChangeKind(self, 0);
            self->index = index;
            if (self->index >= self->list->count) {
                self->index = self->list->count - 1;
            }
            savedViewerMove(self, 0);
            savedViewerSetChosen(self, savedKinds[self->kind].file, -1);
            if (savedKinds[self->kind].file == SAVED_SOUND) {
                if (soundsAreSaving()) {
                    self->state = VIEWER_SAVE_SOUNDS;
                } else {
                    self->state = VIEWER_READY;
                }
            } else if (chosen) {
                self->state = VIEWER_SAVE_CHOICE;
            } else {
                self->state = VIEWER_READY;
            }
        }
        break;
    case VIEWER_SAVE_CHOICE:
    case VIEWER_SAVE_SOUNDS:
        if (entered) {
            if (self->state == VIEWER_SAVE_SOUNDS) {
                saveCommon();
            } else if (self->state == VIEWER_SAVE_CHOICE) {
                saveGame();
            }
        }
        if (!saveIsBusy()) {
            s32 index = self->index;

            savedViewerChangeKind(self, 0);
            self->index = index;
            if (self->index >= self->list->count) {
                self->index = self->list->count - 1;
            }
            savedViewerMove(self, 0);
            self->state = VIEWER_READY;
        }
        break;
    case VIEWER_SEND_ALL:
        if (entered && self->sent > 0) {
            savedViewerMove(self, 1);
        }
        if (!self->waiting) {
            if (self->askAgain != 0) {
                self->askAgain--;
            } else if (self->sent == self->list->count) {
                self->state = VIEWER_READY;
                savedViewerShowButtons(self);
            } else {
                s32 file = savedKinds[self->kind].file;
                ShareAsk ask;

                shareEventInit(&ask, SHARE_ASK, FALSE);
                ask.file = file;
                netMessagesPost(gNet, &ask, sizeof(ask), 0xFFFF);
                self->waiting = TRUE;
            }
        }
        if (self->state == VIEWER_SEND_ALL) {
            spriteClearFlags(self->sendingText->text, SPRITE_HIDDEN);
        }
        break;
    case VIEWER_TRANSFER:
        if (entered) {
            netTransferOpen();
            netTransferClearFinished();
            if (self->mode == VIEWER_RECEIVE) {
                netTransferSetAllocate(SHARE_CHANNEL, savedViewerGetRoom);
                netTransferSetReceived(SHARE_CHANNEL, 0);
            } else {
                netTransferSend(self->data, self->size, SHARE_CHANNEL);
            }
        }
        if (netTransferCountFinished() == 1) {
            netSessionClose();
            if (self->mode == VIEWER_RECEIVE) {
                self->state = VIEWER_STORE;
            } else if (self->sendingAll) {
                self->state = VIEWER_SEND_ALL;
            } else {
                savedViewerSetSendText(self, 1);
                self->state = VIEWER_READY;
            }
        }
        break;
    case VIEWER_STORE: {
        s32 failed = FALSE;
        s32 notBetter = FALSE;

        if (entered) {
            s32 kind = gReceivedThing.kind;
            s32 file = kind;

            if (kind == SAVED_GHOST) {
                file = SAVED_FRIEND_GHOST;
            }
            if (!saveKindIsNew(file, gReceivedThing.data, gReceivedThing.size)) {
                failed = TRUE;
            }
            if (!failed && kind == SAVED_FRIEND_GHOST) {
                if (!saveKindIsNew(SAVED_GHOST, gReceivedThing.data, gReceivedThing.size)) {
                    failed = TRUE;
                }
            }
            if (!failed) {
                if (kind == SAVED_GHOST) {
                    SavedGhost *ghost = (SavedGhost *) gReceivedThing.data;
                    s32 time;
                    u16 id = 0xFFFF;

                    if (driveIsToBeKept(ghost)) {
                        driveChooseKey(ghost->track, ghost->speed, ghost->time, &id);
                    }
                    if (id == 0xFFFF) {
                        failed = TRUE;
                        notBetter = TRUE;
                    } else {
                        time = ghost->time;
                        self->receivedId = saveBeginFile(file, gReceivedThing.data, gReceivedThing.size, id, &time);
                    }
                } else {
                    self->receivedId = saveBeginFile(file, gReceivedThing.data, gReceivedThing.size, 0xFFFF, NULL);
                }
            }
            if (failed) {
                heapFree(gReceivedThing.data);
            }
            gReceivedThing.data = NULL;
        }
        if (!failed && saveIsBusy()) {
            break;
        }
        if (gReceivedThing.kind == SAVED_GHOST) {
            savedViewerSelectFile(self, SAVED_FRIEND_GHOST);
        } else {
            savedViewerSelectFile(self, gReceivedThing.kind);
        }
        savedViewerSelectId(self, self->receivedId);
        if (failed) {
            savedViewerSetReceiveText(self, notBetter ? RECEIVE_NOT_BETTER : RECEIVE_HAS_IT);
            savedViewerClearPicture(self);
        } else {
            savedViewerSetReceiveText(self, RECEIVE_OK);
        }
        self->state = VIEWER_READY;
        break;
    }
    }
    if (self->mode == VIEWER_RECEIVE) {
        savedViewerBlinkReceive(self);
    }
    if (self->mode == VIEWER_SEND) {
        savedViewerBlinkSend(self);
    }
}

/* @implements main:0204BAA0 ds shareEventInit */
void shareEventInit(void *event, s32 kind, s32 reliable)
{
    u8 *head = (u8 *) event;

    *head = kind;
    *head |= 0x40;
    if (reliable) {
        *head |= 0x80;
    }
}

/* @implements main:0204BAB8 ds savedViewerIsBusy */
s32 savedViewerIsBusy(SavedViewer *self)
{
    if (self->state != VIEWER_READY) {
        return TRUE;
    }
    return FALSE;
}

/* @implements main:0204BAC8 ds savedViewerControl */
void savedViewerControl(SavedViewer *self, s32 x, s32 y)
{
    if (touchIsPressed() || (self->asking && (self->pad.pressed & PAD_A))) {
        if (self->asking) {
            if (touchedAt(x, y, self->yesText, 16, 12) || (self->pad.pressed & PAD_A)) {
                soundMenuOpen();
                savedViewerErase(self);
                self->asking = FALSE;
                savedViewerShowButtons(self);
            }
            if (touchedAt(x, y, self->noText, 16, 12)) {
                soundMenuDenied();
                self->asking = FALSE;
                savedViewerShowButtons(self);
            }
        } else {
            if (!self->oneKind) {
                if (touchedAt(x, y, self->arrows[ARROW_LEFT], 12, 12)) {
                    savedViewerChangeKind(self, 1);
                    soundMenuMove();
                }
                if (touchedAt(x, y, self->arrows[ARROW_RIGHT], 12, 12)) {
                    savedViewerChangeKind(self, -1);
                    soundMenuMove();
                }
            }
            if (self->list != NULL && self->list->count > 1) {
                if (touchedAt(x, y, self->arrows[ARROW_UP], 12, 12)) {
                    savedViewerMove(self, -1);
                    soundMenuMove();
                }
                if (touchedAt(x, y, self->arrows[ARROW_DOWN], 12, 12)) {
                    savedViewerMove(self, 1);
                    soundMenuMove();
                }
            }
            if (self->mode == VIEWER_MANAGE) {
                if (self->eraseText != NULL) {
                    s32 halfWidth = (menuLabelGetWidth(self->chooseText) >> 1) - 10;
                    s32 halfHeight = menuLabelGetHeight(self->chooseText) >> 1;

                    if (touchedAt(x, y, self->eraseText, halfWidth, halfHeight)) {
                        savedViewerAskErase(self);
                    }
                }
                if (self->chooseText != NULL) {
                    s32 halfWidth = menuLabelGetWidth(self->chooseText) >> 1;
                    s32 halfHeight = menuLabelGetHeight(self->chooseText) >> 1;

                    if (touchedAt(x, y, self->chooseText, halfWidth, halfHeight)) {
                        savedViewerChoose(self);
                    }
                }
                s32 halfWidth = menuLabelGetWidth(self->playText) >> 1;
                s32 halfHeight = menuLabelGetHeight(self->playText) >> 1;

                if (self->playText != NULL && touchedAt(x, y, self->playText, halfWidth, halfHeight)) {
                    savedViewerPlay(self);
                }
            } else {
                if (self->eraseText != NULL && touchedAt(x, y, self->eraseText, 0x60, 12)) {
                    savedViewerSend(self);
                    soundMenuOpen();
                }
                if (self->chooseText != NULL && touchedAt(x, y, self->chooseText, 0x60, 12)) {
                    savedViewerSendAll(self);
                    soundMenuOpen();
                }
            }
        }
    } else if (!self->asking) {
        if (!self->oneKind) {
            if (self->pad.pressed & PAD_LEFT) {
                savedViewerChangeKind(self, 1);
                soundMenuMove();
            }
            if (self->pad.pressed & PAD_RIGHT) {
                savedViewerChangeKind(self, -1);
                soundMenuMove();
            }
        }
        if (self->list != NULL && self->list->count > 1) {
            if (self->pad.pressed & PAD_UP) {
                savedViewerMove(self, -1);
                soundMenuMove();
            }
            if (self->pad.pressed & PAD_DOWN) {
                savedViewerMove(self, 1);
                soundMenuMove();
            }
        }
    }
}

/* @implements main:0204BDB8 ds savedViewerSend
   asks the friend whether there is room */
void savedViewerSend(SavedViewer *self)
{
    if (self->canSend) {
        s32 file;
        ShareAsk ask;

        self->sendingAll = FALSE;
        file = savedKinds[self->kind].file;
        shareEventInit(&ask, SHARE_ASK, FALSE);
        ask.file = file;
        netMessagesPost(gNet, &ask, sizeof(ask), 0xFFFF);
        self->eraseScale = 0x800;
    }
}

/* @implements main:0204BE08 ds savedViewerSendAll */
void savedViewerSendAll(SavedViewer *self)
{
    if (self->canSendAll) {
        self->sendingAll = TRUE;
        self->waiting = FALSE;
        self->askAgain = 0;
        self->sent = 0;
        self->chooseScale = 0x800;
        self->state = VIEWER_SEND_ALL;
        spriteSetFlags(self->chooseText->text, SPRITE_HIDDEN);
        spriteSetFlags(self->eraseText->text, SPRITE_HIDDEN);
    }
}

/* @implements main:0204BE50 ds savedViewerAskErase */
void savedViewerAskErase(SavedViewer *self)
{
    if (self->canErase) {
        soundMenuOpen();
        self->asking = TRUE;
        savedViewerShowButtons(self);
    }
}

/* @implements main:0204BE70 ds savedViewerChoose
   the thing shown becomes the one in use */
void savedViewerChoose(SavedViewer *self)
{
    if (self->canChoose) {
        if (!savedViewerIsChosen(self)) {
            soundMenuOpen();
            savedViewerStoreChoice(self);
            savedViewerShowMark(self);
            self->state = VIEWER_SAVE_CHOICE;
            self->chooseScale = 0x800;
        } else {
            soundMenuMove();
        }
    }
}

/* @implements main:0204BEA8 ds savedViewerSetAsking */
void savedViewerSetAsking(SavedViewer *self, s32 asking)
{
    self->asking = asking;
    savedViewerShowButtons(self);
}

/* @implements main:0204BEB8 ds savedViewerShowButtons
   shows the texts and arrows that can be used now and hides the others */
void savedViewerShowButtons(SavedViewer *self)
{
    bool hideChoose = false;
    bool hideErase = false;
    bool hideArrows = false;
    bool hidePlay = false;

    if (self->mode == VIEWER_RECEIVE) {
        return;
    }
    if (self->mode == VIEWER_MANAGE) {
        if (self->asking || self->oneKind) {
            if (!self->asking) {
                spriteSetFlags(self->title->text, SPRITE_HIDDEN);
            }
            for (s32 i = 0; i < sizeof(self->arrows) / sizeof(self->arrows[0]); i++) {
                spriteSetFlags(self->arrows[i]->sprite, SPRITE_HIDDEN);
            }
        } else {
            if (self->title != NULL) {
                spriteClearFlags(self->title->text, SPRITE_HIDDEN);
            }
            for (s32 i = 0; i < sizeof(self->arrows) / sizeof(self->arrows[0]); i++) {
                spriteClearFlags(self->arrows[i]->sprite, SPRITE_HIDDEN);
            }
        }
        if (self->asking) {
            spriteClearFlags(self->question->text, SPRITE_HIDDEN);
            spriteClearFlags(self->yesText->text, SPRITE_HIDDEN);
            spriteClearFlags(self->noText->text, SPRITE_HIDDEN);
        } else {
            spriteSetFlags(self->question->text, SPRITE_HIDDEN);
            spriteSetFlags(self->yesText->text, SPRITE_HIDDEN);
            spriteSetFlags(self->noText->text, SPRITE_HIDDEN);
        }
        if (self->asking || !self->canErase) {
            hideArrows = true;
            hideErase = true;
        }
        if (self->asking || savedKinds[self->kind].file != SAVED_SOUND || savedKinds[self->kind].file != SAVED_SOUND
            || self->list == NULL || self->list->count == 0) {
            hidePlay = true;
        }
        if (self->asking || !self->canChoose) {
            hideChoose = true;
        }
    }
    if (self->mode == VIEWER_SEND) {
        hidePlay = true;
        if (!self->canSend) {
            hideErase = true;
            hideArrows = true;
        }
        if (!self->canSendAll) {
            hideChoose = true;
        }
        if (self->state == VIEWER_SEND_ALL || self->state == VIEWER_TRANSFER) {
            hideChoose = true;
            hideErase = true;
        }
    }
    if (self->list == NULL || self->list->count <= 1) {
        hideArrows = true;
    }
    if (hideChoose) {
        spriteSetFlags(self->chooseText->text, SPRITE_HIDDEN);
    } else {
        spriteClearFlags(self->chooseText->text, SPRITE_HIDDEN);
    }
    if (hideErase) {
        spriteSetFlags(self->eraseText->text, SPRITE_HIDDEN);
    } else {
        spriteClearFlags(self->eraseText->text, SPRITE_HIDDEN);
    }
    if (self->playText != NULL) {
        if (hidePlay) {
            spriteSetFlags(self->playText->text, SPRITE_HIDDEN);
        } else {
            spriteClearFlags(self->playText->text, SPRITE_HIDDEN);
        }
    }
    if (self->list != NULL) {
        hideArrows |= self->list->count == 0;
    }
    if (hideArrows) {
        spriteSetFlags(self->arrows[ARROW_UP]->sprite, SPRITE_HIDDEN);
        spriteSetFlags(self->arrows[ARROW_DOWN]->sprite, SPRITE_HIDDEN);
    } else {
        spriteClearFlags(self->arrows[ARROW_UP]->sprite, SPRITE_HIDDEN);
        spriteClearFlags(self->arrows[ARROW_DOWN]->sprite, SPRITE_HIDDEN);
    }
}

/* @implements main:0204C0E8 ds savedViewerSetTitle */
void savedViewerSetTitle(SavedViewer *self)
{
    MenuLabel *label;

    ACTOR_DROP(self->title)
    label = (MenuLabel *) menuPut(0x129, 0x80, 0x10);
    menuButtonSetProgress(label, self->out);
    menuLabelSetText(label, textGet(savedKinds[self->kind].title, 0), 2, 1);
    slideSet(&label->slide, 2, 0, 0x1000);
    self->title = label;
}

/* @implements main:0204C15C ds savedViewerSelectFile */
void savedViewerSelectFile(SavedViewer *self, s32 file)
{
    s32 kind = -1;

    for (s32 i = 0; i < sizeof(savedKinds) / sizeof(savedKinds[0]); i++) {
        if (file == savedKinds[i].file) {
            kind = i;
            break;
        }
    }
    self->kind = kind;
    savedViewerChangeKind(self, 0);
}

/* @implements main:0204C18C ds savedViewerChangeKind
   by 1 or -1, 0 to read the present kind again; kinds that cannot be sent are passed over */
void savedViewerChangeKind(SavedViewer *self, s32 by)
{
    while (TRUE) {
        self->kind = fxWrap(self->kind + by, 0, SAVED_KINDS - 1);
        if (self->mode != VIEWER_SEND || savedKinds[self->kind].canSend) {
            break;
        }
        if (by == 0) {
            by = 1;
        }
    }
    if (self->list != NULL) {
        saveDirFree(self->list);
        self->list = NULL;
    }
    self->list = savesGetDir(savedKinds[self->kind].file);
    self->index = -1;
    self->canErase = FALSE;
    self->canChoose = FALSE;
    self->canSend = FALSE;
    self->canSendAll = FALSE;
    savedViewerMove(self, 1);
    savedViewerSetTitle(self);
    savedViewerShowButtons(self);
}

/* @implements main:0204C230 ds savedViewerSetAllowed */
void savedViewerSetAllowed(SavedViewer *self)
{
    if (self->list != NULL && self->list->count != 0) {
        if (self->mode == VIEWER_MANAGE) {
            self->canErase = TRUE;
            self->canChoose = savedKinds[self->kind].canChoose ? TRUE : FALSE;
        } else {
            self->canSend = TRUE;
            self->canSendAll = savedKinds[self->kind].canSendAll ? TRUE : FALSE;
        }
    }
}

/* @implements main:0204C294 ds savedViewerShowThing
   reads the present thing and shows it as its kind wants */
void savedViewerShowThing(SavedViewer *self)
{
    char timeText[24];
    void *billboard;

    self->data = saveFileReadIndex(savedKinds[self->kind].file, self->index, &self->size);
    if (self->data == NULL) {
        return;
    }
    spriteClearFlags(self->plate->sprite, SPRITE_HIDDEN);
    spriteClearFlags(self->frame->sprite, SPRITE_HIDDEN);
    switch (savedKinds[self->kind].file) {
    case SAVED_ICON: {
        void *copy = heapAlloc(self->size, 0x15);

        MI_CpuCopy8(self->data, copy, self->size);
        self->picture = spriteListAddFile(gSprites, copy, 0x61E, 0x7F, 0x59, 1);
        spriteSetSize(self->picture, 0x2000, 0x2000, 0);
        spriteSetFlags(self->picture, SPRITE_BITMAP);
        break;
    }
    case SAVED_BILLBOARD:
        billboard = NULL;
        imageMakeTiles(self->data, 64, 64, &billboard);
        self->picture = spriteListAddFile(gSprites, billboard, 0x61E, 0x7F, 0x59, 1);
        spriteSetFlags(self->picture, SPRITE_BITMAP);
        break;
    case SAVED_TRACK:
        spriteClearFlags(self->frame->sprite, SPRITE_HIDDEN);
        trackMakeThumbnail(self->data, &self->trackPicture, &self->trackInfo);
        self->picture = spriteListAddFile(gSprites, self->trackPicture, 0x10EF, 0x7F, 0x59, 1);
        spriteSetFlags(self->picture, SPRITE_BITMAP);
        break;
    case SAVED_SOUND: {
        s32 text;

        self->picture = spriteListAddAt(gSprites, 0x10F2, 0x10F4, 0x7F, 0x59, 1);
        switch (self->list->entries[self->index].head->id) {
        case 0: text = 0xB2B; break;
        case 1: text = 0xB2C; break;
        case 2: text = 0xB2D; break;
        case 3: text = 0xB2E; break;
        case 4: text = 0xB2F; break;
        }
        self->eventText = (MenuLabel *) menuPut(0x129, 0x80, 0x78);
        menuButtonSetProgress(self->eventText, self->out);
        menuLabelSetText(self->eventText, textGet(text, 0), 0, 1);
        break;
    }
    case SAVED_GHOST:
    case SAVED_FRIEND_GHOST: {
        SavedGhost *ghost = (SavedGhost *) self->data;

        self->picture = spriteListAddAt(gSprites, 0x10F3, 0x10F4, 0x7F, 0x59, 1);
        timeToAscii(ghost->time, timeText);
        self->timeText = (MenuLabel *) menuPut(0x129, 0x80, 0x82);
        menuButtonSetProgress(self->timeText, self->out);
        menuLabelSetAscii(self->timeText, timeText, 0, 1);
        self->trackText = (MenuLabel *) menuPut(0x129, 0x80, 0x37);
        menuButtonSetProgress(self->trackText, self->out);
        menuLabelSetText(self->trackText, textGet(trackGetName(ghost->track), 0), 0, 1);
        self->driverText = (MenuLabel *) menuPut(0x129, 0x80, 0x78);
        menuButtonSetProgress(self->driverText, self->out);
        menuLabelSetText(self->driverText, textGet(characterGetName(ghost->driver), 0), 0, 1);
        self->speedText = (MenuLabel *) menuPut(0x129, 0x80, 0x6E);
        menuButtonSetProgress(self->speedText, self->out);
        menuLabelSetText(self->speedText,
                      textGet(ghost->speed == 1 ? 0x5C2 : ghost->speed == 2 ? 0x5C3 : 0x5C1, 0), 0, 1);
        break;
    }
    }
    if (self->picture != NULL) {
        spriteListSetOrder(gSprites, self->picture, 0x64, objGetPriority());
    }
}

/* @implements main:0204C640 ds savedViewerMove
   to another thing of the kind, round at the ends; 0 shows the present one again */
void savedViewerMove(SavedViewer *self, s32 by)
{
    savedViewerClearPicture(self);
    ACTOR_DROP(self->countText)
    if (self->list != NULL && self->list->count != 0) {
        self->index = fxWrap(self->index + by, 0, self->list->count - 1);
        savedViewerShowThing(self);
        savedViewerSetCount(self);
    }
    savedViewerShowMark(self);
    savedViewerSetAllowed(self);
    if (savedViewerIsChosen(self)) {
        self->canChoose = FALSE;
    }
    savedViewerShowButtons(self);
}

/* @implements main:0204C6B0 ds savedViewerSetCount
   the text "3/12" */
void savedViewerSetCount(SavedViewer *self)
{
    ACTOR_DROP(self->countText)
    if (self->state != VIEWER_STORE) {
        u16 *number = (u16 *) arrayNewTagged(0x14, 0x2E);
        u16 *count = (u16 *) arrayNewTagged(0x14, 0x2E);
        u16 *text = (u16 *) arrayNewTagged(0x2A, 0x2E);
        u16 *end;

        textFromNumber(self->index + 1, number);
        textFromNumber(self->list->count, count);
        textCopy(number, text);
        end = text + textLength(number);
        textFromAscii("/", end);
        textCopy(count, end + 1);
        self->countText = (MenuLabel *) menuPut(0x129, 0xB6, 0x88);
        menuButtonSetProgress(self->countText, self->out);
        menuLabelSetText(self->countText, text, 2, 1);
        slideSet(&self->countText->slide, 3, 0, 0x1000);
        objectFree(number);
        objectFree(count);
        objectFree(text);
    }
}

/* @implements main:0204C78C ds savedViewerSelectId */
void savedViewerSelectId(SavedViewer *self, s32 id)
{
    s32 i = 0;
    u32 count;
    SavedList *list = self->list;

    count = list->count;
    for (; i < count; i++) {
        if (id == list->entries[i].head->id) {
            self->index = i - 1;
            savedViewerMove(self, 1);
            break;
        }
    }
}

/* @implements main:0204C7C0 ds savedViewerPlay */
void savedViewerPlay(SavedViewer *self)
{
    if (self->list != NULL && self->list->count != 0) {
        void *data = savesReadFile(self->list, self->index, NULL);

        if (savedKinds[self->kind].file == SAVED_SOUND) {
            self->playData = soundRecordingUnpack(data);
            musicSetVolume(0, 0);
            self->sound = soundPlayRecording(self->playData, FX_ONE, 3);
            self->state = VIEWER_PLAYING;
        }
        heapFree(saveDataGetFile(data));
    }
}

/* @implements main:0204C820 ds savedViewerErase */
void savedViewerErase(SavedViewer *self)
{
    if (self->list != NULL && self->list->count != 0) {
        self->state = VIEWER_ERASE;
    }
}

/* @implements main:0204C838 ds savedViewerStoreChoice */
void savedViewerStoreChoice(SavedViewer *self)
{
    if (self->list != NULL && self->list->count != 0) {
        savedViewerSetChosen(self, savedKinds[self->kind].file, self->list->entries[self->index].head->id);
    } else {
        savedViewerSetChosen(self, savedKinds[self->kind].file, -1);
    }
}

/* @implements main:0204C884 ds savedViewerIsChosen */
s32 savedViewerIsChosen(SavedViewer *self)
{
    if (self->list != NULL && self->list->count != 0) {
        u16 id = self->list->entries[self->index].head->id;

        switch (savedKinds[self->kind].file) {
        case SAVED_ICON:
            return id == gPictures.icon ? TRUE : FALSE;
        case SAVED_BILLBOARD:
            return id == gPictures.billboard ? TRUE : FALSE;
        }
    }
    return FALSE;
}

/* @implements main:0204C8E8 ds savedViewerSetChosen
   the game's mistake: a new icon is taken for the billboard too */
void savedViewerSetChosen(SavedViewer *self, s32 file, s32 id)
{
    switch (file) {
    case SAVED_ICON:
        gPictures.icon = id;
    case SAVED_BILLBOARD:
        gPictures.billboard = id;
        break;
    }
}

/* @implements main:0204C900 ds savedViewerShowMark */
void savedViewerShowMark(SavedViewer *self)
{
    if (self->mode != VIEWER_RECEIVE) {
        if (savedViewerIsChosen(self)) {
            spriteClearFlags(self->chosenMark->sprite, SPRITE_HIDDEN);
        } else {
            spriteSetFlags(self->chosenMark->sprite, SPRITE_HIDDEN);
        }
    }
}

/* @implements main:0204C930 ds savedViewerSetReceiveText */
void savedViewerSetReceiveText(SavedViewer *self, s32 text)
{
    s32 message;

    ACTOR_DROP(self->message)
    self->message = (MenuLabel *) menuPut(0x129, 0x80, 0xB5);
    menuButtonSetProgress(self->message, self->out);
    message = 0;
    if (text == RECEIVE_OK) {
        message = 0x1148;
        self->blink = NO_TEXT_SHOWN;
    } else if (text == RECEIVE_NO_ROOM) {
        message = 0x114A;
        self->blink = NO_TEXT_SHOWN;
    } else if (text == RECEIVE_HAS_IT) {
        message = 0x1234;
        self->blink = NO_TEXT_SHOWN;
    } else if (text == RECEIVE_NOT_BETTER) {
        message = 0x1235;
        self->blink = NO_TEXT_SHOWN;
    } else if (text == RECEIVE_WAIT) {
        message = 0x1149;
        self->blink = 0;
    }
    menuLabelSetText(self->message, textGet(message, 0), 0, 1);
}

/* @implements main:0204C9FC ds savedViewerSetSendText
   0 none, 1 it was sent, 2 the friend has no room */
void savedViewerSetSendText(SavedViewer *self, s32 text)
{
    s32 message;

    ACTOR_DROP(self->message)
    if (text == 0) {
        self->blink = 0;
        return;
    }
    self->message = (MenuLabel *) menuPut(0x129, 0x80, 0xB5);
    menuButtonSetProgress(self->message, self->out);
    message = 0;
    if (text == 1) {
        message = 0x1236;
        self->blink = NO_TEXT_SHOWN;
    } else if (text == 2) {
        message = 0x1237;
        self->blink = NO_TEXT_SHOWN;
    }
    menuLabelSetText(self->message, textGet(message, 0), 0, 0);
}

/* @implements main:0204CA9C ds savedViewerBlinkReceive */
void savedViewerBlinkReceive(SavedViewer *self)
{
    if (self->blink < 0) {
        self->blink++;
        if (self->blink == 0) {
            savedViewerSetReceiveText(self, RECEIVE_WAIT);
        }
    } else {
        self->blink = (self->blink + 1) & 31;
    }
    if (self->blink >= 0 && self->blink < 15) {
        spriteSetFlags(self->message->text, SPRITE_HIDDEN);
    } else {
        spriteClearFlags(self->message->text, SPRITE_HIDDEN);
    }
}

/* @implements main:0204CAF4 ds savedViewerBlinkSend */
void savedViewerBlinkSend(SavedViewer *self)
{
    if (self->blink < 0) {
        self->blink++;
        if (self->blink == 0) {
            savedViewerSetSendText(self, 0);
        }
    } else {
        self->blink = (self->blink + 1) & 31;
    }
    if (self->message != NULL) {
        if (self->blink >= 0 && self->blink < 15) {
            spriteSetFlags(self->message->text, SPRITE_HIDDEN);
        } else {
            spriteClearFlags(self->message->text, SPRITE_HIDDEN);
        }
    }
}

/* @implements main:0204CB4C ds savedViewerOnAsk
   a friend asks whether there is room for a thing of a kind */
void savedViewerOnAsk(SavedViewer *self, ShareAsk *ask)
{
    s32 accepted = FALSE;
    s32 busy;
    ShareAnswer answer;

    if (self->state == VIEWER_READY) {
        s32 file = (u8) ask->file;

        if (file == SAVED_GHOST) {
            file = SAVED_FRIEND_GHOST;
        }
        accepted = saveKindHasRoom(file) ? TRUE : FALSE;
    }
    busy = self->state != VIEWER_READY ? TRUE : FALSE;
    shareEventInit(&answer, SHARE_ANSWER, FALSE);
    answer.accepted = accepted;
    answer.busy = busy;
    netMessagesPost(gNet, &answer, sizeof(answer), 0xFFFF);
    if (accepted) {
        gReceivedThing.kind = (u8) ask->file;
        self->state = VIEWER_TRANSFER;
    } else if (!answer.busy) {
        savedViewerSetReceiveText(self, RECEIVE_NO_ROOM);
    }
}

/* @implements main:0204CBD0 ds savedViewerOnAnswer */
void savedViewerOnAnswer(SavedViewer *self, ShareAnswer *answer)
{
    if ((u8) answer->accepted) {
        self->sent++;
        self->state = VIEWER_TRANSFER;
    } else if (answer->busy) {
        self->askAgain = 60;
    } else if (self->sendingAll) {
        self->sendingAll = FALSE;
        self->askAgain = 0;
        self->state = VIEWER_READY;
    } else {
        savedViewerSetSendText(self, 2);
    }
    self->waiting = FALSE;
}

/* @implements main:0204CC24 ds savedViewerGetRoom
   makes room for what comes over the air */
void *savedViewerGetRoom(s32 a, s32 size)
{
    gReceivedThing.size = size;
    gReceivedThing.data = heapAlloc(size, 0x34);
    return gReceivedThing.data;
}

}
