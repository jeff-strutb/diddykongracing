/* netTrack.cpp: the screen Select a Track of a game with others. The host moves the list and the others see his choice,
   or every player votes and the host draws one of the votes. When the time is over the choice stands as it is. A run of
   numbered states, `state`; `lastState` tells that one is new. */
#include "ds.h"
#include "nitro.h"
#include "frontscreen.h"

extern "C" {
#include "netscreens.h"

/* the parts of the list of tracks this screen looks at; all of it is in tracklist.h */
typedef struct {
    s32 y;                                      /* 00 */
    Sprite *frame;                              /* 04 */
    Sprite *picture;                            /* 08 */
    Sprite *vehicles[3];                        /* 0C */
} TrackRow;

typedef struct {
    u8 pad00[0x6A];
    u8 active;                                  /* 6A */
    u8 pad6B[0x55];
    s32 selected;                               /* C0 */
    u8 padC4[0xC];
    u8 done;                                    /* D0 */
    u8 padD1[3];
    TrackRow rows[28];                          /* D4 */
    Widget *cursor;                             /* 374 */
    Widget *scroller;                           /* 378 */
} TrackList;                                    /* 37C */

typedef struct {
    u8 pad00[8];
    s16 frame;                                  /* 08 */
    s16 picture;                                /* 0A */
    s16 palette;                                /* 0C */
    s16 sound;                                  /* 0E */
    s16 title;                                  /* 10 */
    u8 pad12[2];
    s32 raceMode;                               /* 14 */
    s32 trialMode;                              /* 18 */
    s32 fourthMode;                             /* 1C: for the kind of game 4 */
    u8 pad20[2];
    s16 lockedFrame;                            /* 22 */
    s16 lockedPicture;                          /* 24 */
    s16 lockedPalette;                          /* 26 */
    s32 track;                                  /* 28 */
} TrackListItem;

typedef struct { u8 pad00[0x4A8]; s16 title; } TitleMenu;

enum { TRACK_FADE_IN = 1, TRACK_LEAVE, TRACK_CHOOSE, TRACK_WAIT, TRACK_DRAW, TRACK_BACK };
#define BACK_TO_START 3
#define NOTHING (-1)

struct TrackScreen : NetScreen {
    s32 state;                                  /* 4908 */
    s32 lastState;                              /* 490C */
    u8 goesBack;                                /* 4910 */
    u8 wasHost;                                 /* 4911 */
    u8 follows;                                 /* 4912: the host chooses, this machine only shows it */
    u8 pad4913;
    s32 back;                                   /* 4914: the host has gone, and where to */
    TrackList *list;                            /* 4918 */
    Sprite *frame;                              /* 491C */
    Sprite *picture;                            /* 4920 */
    Widget *name;                               /* 4924 */
    s32 shown;                                  /* 4928: the track the three belong to, -1 none */
    u8 shownLocked;                             /* 492C */
    u8 pad492D[3];
    s32 kind;                                   /* 4930: which list: 0 races, 1 battles, 2 trophies */
    u32 voteSentAt;                             /* 4934 */
    u32 sentAt;                                 /* 4938 */
    s32 votes[8];                               /* 493C: -1 not yet */
    s32 drawn;                                  /* 495C: the vote that won */
    s32 drawStep;                               /* 4960: 1 once it is known */
    u8 pad4964[8];
    s32 waitFrames;                             /* 496C */
};                                              /* 4970 */

extern u8 gLastListKind;                           /* the kind of the list */
extern u8 gChooseTrackAgain;
extern u8 gTrophyRace;

const TrackListItem *trackListKindItem(s32 kind, s32 i);
s32 trackListKindCount(s32 kind);
BOOL trackListIsLocked(TrackList *self, s32 i);
void trackListSetKind(TrackList *self, s32 kind);
void trackListMoveCursor(TrackList *self);
TrackList *trackListInit2(TrackList *self);  /* made */
TrackList *trackListDestroy2(TrackList *self);  /* unmade */
void trackListStart(TrackList *self, Frontend *menu, s32 screen, s32 a);
void trackListUpdate(TrackList *self);        /* update */
void trackListUpdateShared(TrackList *self);        /* update when the game goes over the internet */
void trackListEmpty(TrackList *self);        /* take it from the screen */
s32 trophyBegin(s32 mode);                    /* begin a trophy */
s32 trophyGetVehicle(void);                        /* its vehicle */
void gameClearPoints(void);

void trackScreenShow(TrackScreen *self, s32 i, BOOL locked);
void trackScreenGotBack(TrackScreen *self, BackMessage *message);
void trackScreenGotTrack(TrackScreen *self, TrackMessage *message);

static inline void trackMessageInit(TrackMessage *self, s32 track, BOOL locked, BOOL chosen)
{
    self->kind = NET_KIND_TRACK;
    self->kind |= NET_SURE;
    self->track = track;
    self->locked = locked;
    self->chosen = chosen;
}

static inline void trackScreenDeleteList(TrackScreen *self)
{
    TrackList *list = self->list;

    if (list) {
        trackListDestroy2(list);
        objectFree(list);
    }
}

static inline void trackScreenUpdateList(TrackScreen *self)
{
    if (self->list) {
        if (gOverInternet) {
            trackListUpdateShared(self->list);
            if (self->list->done) {
                trackListEmpty(self->list);
            }
        } else {
            trackListUpdate(self->list);
        }
    }
}

static inline void hideSprite(Sprite *sprite)
{
    if (sprite) {
        spriteSetFlags(sprite, SPRITE_HIDDEN);
    }
}

/* @implements ov2:020ED3A8 ds trackItemGetMode
   the mode of the game that runs this track */
s32 trackItemGetMode(s32 kind, s32 i)
{
    const TrackListItem *item = trackListKindItem(kind, i);

    if (gNetGameKind == 4) {
        return item->fourthMode;
    }
    return item->raceMode;
}

/* @implements ov2:020ED3C4 ds trackScreenStart */
void trackScreenStart(TrackScreen *self, Frontend *menu)
{
    netScreenStart(self, menu);
    gameClearModes();
    self->follows = netSessionIsJoined() && !gHasStrangers;
    mpScreenLoadBacks(self, 0);
    mpScreenShowRows(self, self->follows ? (gNetGameKind == 1 ? 3 : 1) : (gNetGameKind == 1 ? 4 : 2), 7, 0, 0);
    if (!self->follows) {
        s32 planes = GXS_GetVisiblePlane();

        GXS_SetVisiblePlane(planes & ~2);
    }
    musicStart(self->menu->level->song, gameOptions, 30);
    netMessagesListen(gNet, NET_KIND_BACK, (void *) trackScreenGotBack, self);
    netMessagesListen(gNet, NET_KIND_TRACK, (void *) trackScreenGotTrack, self);
    netBarrierSet(gNet, 3);
    switch (gNetGameKind) {
    case 1:
        self->kind = 1;
        break;
    case 2:
        self->kind = 2;
        break;
    default:
        self->kind = 0;
        break;
    }
    if (!self->follows) {
        TrackList *list = (TrackList *) objectNew(sizeof(TrackList));

        if (list) {
            list = trackListInit2(list);
        }
        self->list = list;
        trackListSetKind(self->list, self->kind);
        trackListStart(self->list, menu, 1, 0);
    } else {
        trackScreenShow(self, 0, TRUE);
        gLastListKind = self->kind;
        netBarrierArrive(gNet);
    }
    if (gHasStrangers) {
        for (s32 i = 0; i < 8; i++) {
            self->votes[i] = NOTHING;
        }
    }
    self->drawn = NOTHING;
    self->shown = NOTHING;
    self->back = 1;
    gNetMode = 0;
    self->panel.closesUp = 1;
    self->state = TRACK_FADE_IN;
    self->lastState = 0;
}

/* @implements ov2:020ED580 ds trackScreenStop */
void trackScreenStop(TrackScreen *self)
{
    netScreenStop(self);
    bgSetClear(self->subBack);
    bgSetClear(self->mainBack);
    netScreenSetTitle(self, NO_TEXT, 0);
    if (self->list) {
        trackListEmpty(self->list);
        trackScreenDeleteList(self);
    }
    spriteRemoveIn(&self->frame);
    spriteRemoveIn(&self->picture);
    menuLabelPointerRelease(&self->name);
    netMessagesUnlisten(gNet, NET_KIND_BACK, (void *) trackScreenGotBack);
    netMessagesUnlisten(gNet, NET_KIND_TRACK, (void *) trackScreenGotTrack);
    gChooseTrackAgain = 0;
}

/* @implements ov2:020ED618 ds trackScreenSetScreens */
void trackScreenSetScreens(TrackScreen *self)
{
    mpScreenSetVideo(self, FALSE, FALSE);
}

/* @implements ov2:020ED624 ds trackScreenUpdate */
void trackScreenUpdate(TrackScreen *self)
{
    bool fresh = false;

    if (self->state != self->lastState) {
        fresh = true;
        self->lastState = self->state;
    }
    netScreenUpdate(self);
    if (mpScreenWantsBack(self)) {
        soundMenuBack();
        if (netSessionIsHosting()) {
            BackMessage message;

            self->back = BACK_TO_START;
            backMessageInit(&message, self->back);
            netMessagesPost(gNet, &message, sizeof(message), TO_ALL);
            self->state = TRACK_LEAVE;
        } else {
            self->state = TRACK_BACK;
        }
        return;
    }
    if (!self->goesBack) {
        PlayersPanel *panel = &self->panel;

        panel->update(FALSE);
    }
    if (gHasStrangers) {
        for (s32 i = 0; i < 8; i++) {
            playersPanelSetReady(&self->panel, i, self->votes[i] != NOTHING ? TRUE : FALSE);
        }
    }
    switch (self->state) {
    case TRACK_FADE_IN:
        if (fresh) {
            s32 title = 0x986;

            if (self->follows) {
                title = 0x987;
            } else if (gNetGameKind == 2) {
                title = 0x135C;
            }
            netScreenSetTitle(self, title, 0);
            gameSceneStartWipe(self->menu, 1, TRUE, objSharedScreens(), 0);
            if (!gHasStrangers) {
                for (s32 i = 0; i < 8; i++) {
                    if (netSessionIsConnected(i)) {
                        playersPanelSetCharacter(&self->panel, i, gameChoices[i].character);
                    }
                }
            }
        }
        gameSceneMoveWipe(self->menu);
        if (!gameSceneIsWiping(self->menu)) {
            if (!gIsDownloaded) {
                mpScreenShowBack(self);
            }
            mpScreenStartCountdown(self, 31);
            self->state = TRACK_CHOOSE;
        }
        trackScreenUpdateList(self);
        if (netSessionIsHosting() && !gHasStrangers && gTime - self->sentAt > 10) {
            TrackMessage message;
            s32 track = self->list->selected;

            trackMessageInit(&message, track, trackListIsLocked(self->list, track), FALSE);
            netMessagesPost(gNet, &message, sizeof(message), TO_ALL);
            self->sentAt = gTime;
        }
        break;
    case TRACK_LEAVE:
        if (fresh) {
            gTrophyRace = 0;
            gameSceneStartWipe(self->menu, 1, FALSE, objSharedScreens(), 0);
            musicStop(30);
            mpScreenHideBack(self);
        }
        if (self->list && self->list->cursor) {
            trackListMoveCursor(self->list);
        }
        gameSceneMoveWipe(self->menu);
        if (gameSceneIsWiping(self->menu) || !musicIsOver()) {
            break;
        }
        if (self->back == BACK_TO_START) {
            gChooseRacerAgain = 1;
            self->nextMode = 10;
        } else if (self->goesBack) {
            if (gOverInternet) {
                self->nextMode = 13;
            } else if (self->wasHost) {
                if (gInNetGame) {
                    gameLeaveNet();
                    self->nextMode = 11;
                } else {
                    self->nextMode = 10;
                }
            } else {
                self->nextMode = 10;
            }
        } else if (gNetGameKind == 2) {
            gTrophyRace = 1;
            self->nextMode = trophyBegin(gNetMode);
            gameClearPoints();
            gVehicle = trophyGetVehicle();
        } else if (gNetGameKind == 1) {
            gVehicle = trackGetFirstVehicle(gLastListTrack);
            self->nextMode = gNetMode;
        } else {
            self->nextScreen = NEXT_VEHICLE;
        }
        break;
    case TRACK_CHOOSE:
        if (fresh && self->list) {
            self->list->active = 1;
        }
        trackScreenUpdateList(self);
        mpScreenDrawCountdown(self);
        if (mpScreenLostPlayers(self)) {
            self->state = TRACK_BACK;
            return;
        }
        if (!self->follows && gNetMode != trackItemGetMode(self->kind, self->list->selected)) {
            s32 track;

            gNetMode = trackItemGetMode(self->kind, self->list->selected);
            track = self->list->selected;
            self->sentAt = 0;
            if (trackListIsLocked(self->list, track)) {
                netScreenSetBottomText(self, NO_TEXT, 0, 0);
            } else {
                ((TitleMenu *) self->menu)->title = trackListKindItem(self->kind, track)->title;
                netScreenSetBottomText(self, ((TitleMenu *) self->menu)->title, 0, 0);
            }
        }
        if (self->back == BACK_TO_START) {
            self->state = TRACK_LEAVE;
            return;
        }
        if (!self->follows) {
            if (self->list && self->list->done) {
                if (!gHasStrangers) {
                    netBarrierArrive(gNet);
                } else {
                    self->state = TRACK_WAIT;
                }
                self->shown = self->list->selected;
            } else if (mpScreenCountdownIsOver(self)) {
                self->shown = self->list->selected;
                if (trackListIsLocked(self->list, self->list->selected)) {
                    /* the time is over on a locked track: the first open one is taken */
                    for (s32 i = 0; i < trackListKindCount(self->kind); i++) {
                        if (!trackListIsLocked(self->list, i)) {
                            for (s32 j = 0; j < trackListKindCount(self->kind); j++) {
                                hideSprite(self->list->rows[j].frame);
                                hideSprite(self->list->rows[j].picture);
                                hideSprite(self->list->rows[j].vehicles[0]);
                                hideSprite(self->list->rows[j].vehicles[1]);
                                hideSprite(self->list->rows[j].vehicles[2]);
                            }
                            menuIconPointerRelease(&self->list->cursor);
                            if (self->list->scroller) {
                                objectKill(self->list->scroller);
                                self->list->scroller = NULL;
                            }
                            trackScreenShow(self, i, FALSE);
                            if (!gHasStrangers) {
                                TrackMessage message;

                                trackMessageInit(&message, i, FALSE, FALSE);
                                netMessagesPost(gNet, &message, sizeof(message), TO_ALL);
                                netBarrierArrive(gNet);
                            } else {
                                self->votes[playersGetLocal()] = i;
                                self->state = TRACK_WAIT;
                            }
                            break;
                        }
                    }
                } else if (!gHasStrangers) {
                    netBarrierArrive(gNet);
                } else {
                    self->state = TRACK_WAIT;
                }
            }
        }
        if (!gHasStrangers && (self->follows ? !self->shownLocked : TRUE) && netBarrierPass(gNet, 0)) {
            soundPlaySimple(trackListKindItem(self->kind, self->shown)->sound, 0x1000, 3, 0);
            self->state = TRACK_LEAVE;
        }
        if (!self->follows && netSessionIsHosting() && !gHasStrangers && gTime - self->sentAt > 10) {
            TrackMessage message;
            s32 track = self->list->selected;
            BOOL chosen = self->shown != NOTHING ? TRUE : FALSE;

            trackMessageInit(&message, track, trackListIsLocked(self->list, track), chosen);
            netMessagesPost(gNet, &message, sizeof(message), TO_ALL);
            self->sentAt = gTime;
        }
        break;
    case TRACK_WAIT: {
        BOOL all;

        if (fresh) {
            if (self->votes[playersGetLocal()] == NOTHING) {
                s32 selected = self->list->selected;

                self->votes[playersGetLocal()] = selected;
            }
            trackScreenShow(self, self->list->selected, FALSE);
            if (self->list) {
                trackListEmpty(self->list);
                trackScreenDeleteList(self);
                self->list = NULL;
            }
            soundMenuChoose();
            self->waitFrames = 1;
        } else if (self->waitFrames == 1) {
            s32 planes = GXS_GetVisiblePlane();

            GXS_SetVisiblePlane(planes | 2);
            self->waitFrames++;
        }
        if (mpScreenLostPlayers(self)) {
            self->state = TRACK_BACK;
            return;
        }
        if (self->back == BACK_TO_START) {
            self->state = TRACK_LEAVE;
            return;
        }
        if (gTime - self->voteSentAt > 30) {
            TrackMessage message;

            trackMessageInit(&message, self->votes[playersGetLocal()], FALSE, FALSE);
            netMessagesPost(gNet, &message, sizeof(message), TO_ALL);
            self->voteSentAt = gTime;
        }
        mpScreenDrawCountdown(self);
        all = TRUE;
        for (s32 i = 0; i < 8; i++) {
            if (netSessionIsConnected(i) && self->votes[i] == NOTHING) {
                all = FALSE;
                break;
            }
        }
        if (all && self->waitFrames == 2) {
            self->state = TRACK_DRAW;
        }
        break;
    }
    case TRACK_DRAW:
        if (fresh) {
            textSymbolRemove(&self->countSprite);
            if (netSessionIsHosting()) {
                TrackMessage message;

                self->drawn = mostChosen(self->votes, 8, 28, &gRandom);
                trackScreenShow(self, self->drawn, FALSE);
                trackMessageInit(&message, self->drawn, FALSE, TRUE);
                netMessagesPost(gNet, &message, sizeof(message), TO_ALL);
            }
            self->drawStep = 0;
        }
        if (mpScreenLostPlayers(self)) {
            self->state = TRACK_BACK;
            return;
        }
        if (self->drawStep == 0 && self->drawn != NOTHING) {
            soundPlaySimple(trackListKindItem(self->kind, self->drawn)->sound, 0x1000, 3, 0);
            netBarrierArrive(gNet);
            self->drawStep = 1;
        }
        if (self->drawStep == 1 && netBarrierPass(gNet, 0)) {
            self->state = TRACK_LEAVE;
        }
        break;
    case TRACK_BACK:
        if (fresh) {
            self->goesBack = 1;
            if (netSessionIsHosting()) {
                self->wasHost = 1;
            }
            netSessionReset();
        }
        if (netSessionIsIdle()) {
            if (gInNetGame) {
                netSessionClose();
            } else {
                self->state = TRACK_LEAVE;
            }
        }
        if (!playersAreMany()) {
            self->state = TRACK_LEAVE;
        }
        break;
    }
}

/* @implements ov2:020EDFE4 ds trackScreenShow
   one track in the middle of the screen, in place of the list */
void trackScreenShow(TrackScreen *self, s32 i, BOOL locked)
{
    s32 before = self->shown;

    self->shown = i;
    gNetMode = trackItemGetMode(self->kind, i);
    gLastListTrack = trackListKindItem(self->kind, i)->track;
    self->shownLocked = locked;
    spriteRemoveIn(&self->frame);
    spriteRemoveIn(&self->picture);
    menuLabelPointerRelease(&self->name);
    if (before != self->shown) {
        soundMenuMove();
    }
    if (locked) {
        self->frame = spriteListAdd(gSprites, trackListKindItem(self->kind, i)->lockedFrame,
                                    trackListKindItem(self->kind, i)->lockedPalette, 1);
        self->picture = spriteListAdd(gSprites, trackListKindItem(self->kind, i)->lockedPicture,
                                      trackListKindItem(self->kind, i)->lockedPalette, 1);
    } else {
        Message message;

        self->frame = spriteListAdd(gSprites, trackListKindItem(self->kind, i)->frame,
                                    trackListKindItem(self->kind, i)->palette, 1);
        self->picture = spriteListAdd(gSprites, trackListKindItem(self->kind, i)->picture,
                                      trackListKindItem(self->kind, i)->palette, 1);
        ((TitleMenu *) self->menu)->title = trackListKindItem(self->kind, i)->title;
        gameTextInit(&message, textGet(((TitleMenu *) self->menu)->title, 0));
        gameTextWrap(&message, 0xD8, 3);
        self->name = objectListMakeOwn(gObjects, 0x129, 4, 0x80000, 0xA1000, 0);
        menuLabelSetText(self->name, message.chars, 3, 1);
        gameTextDestroy(&message);
    }
    self->frame->moveTo(0x80000, 0x46000);
    self->picture->moveTo(0x80000, 0x46000);
}

/* @implements ov2:020EE1AC ds trackScreenGotBack */
void trackScreenGotBack(TrackScreen *self, BackMessage *message)
{
    self->back = message->way;
}

/* @implements ov2:020EE1B8 ds trackScreenGotTrack
   the choice of the host, or a vote, or the vote that was drawn */
void trackScreenGotTrack(TrackScreen *self, TrackMessage *message)
{
    if (!gHasStrangers) {
        if (message->chosen) {
            netBarrierArrive(gNet);
        }
        trackScreenShow(self, message->track, message->locked ? TRUE : FALSE);
    } else if (message->chosen) {
        self->drawn = message->track;
        trackScreenShow(self, self->drawn, FALSE);
    } else {
        self->votes[messageGetSender(message)] = message->track;
        playersPanelSetReady(&self->panel, messageGetSender(message), TRUE);
    }
}

/* @implements ov2:020EE234 ds trackScreenDestroy */
TrackScreen *trackScreenDestroy(TrackScreen *self)
{
    netScreenDestroy2(self);
    return self;
}

/* @implements ov2:020EE240 ds trackScreenDelete */
TrackScreen *trackScreenDelete(TrackScreen *self)
{
    netScreenDestroy2(self);
    objectFree(self);
    return self;
}

}
