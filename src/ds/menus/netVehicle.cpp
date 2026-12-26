/* netVehicle.cpp: the screen Select Vehicle of a game with others. As with the track, the host chooses for all, or every
   player votes and the host draws one of the votes. A run of numbered states, `state`; `lastState` tells that one is
   new. */
#include "ds.h"
#include "nitro.h"
#include "frontscreen.h"

extern "C" {
#include "netscreens.h"

enum { VEHICLE_FADE_IN = 1, VEHICLE_LEAVE, VEHICLE_CHOOSE, VEHICLE_WAIT, VEHICLE_DRAW, VEHICLE_BACK };
#define BACK_TO_TRACKS 1
#define NOT_CHOSEN (-1)
#define NOT_DRAWN 3

typedef struct { u8 pad00[0x4A8]; s16 title; } TitleMenu;

struct VehicleScreen : NetScreen {
    s32 state;                                  /* 4908 */
    s32 lastState;                              /* 490C */
    u8 goesBack;                                /* 4910 */
    u8 wasHost;                                 /* 4911 */
    u8 follows;                                 /* 4912: the host chooses, this machine only shows it */
    u8 pad4913;
    s32 back;                                   /* 4914: the host has gone, and where to */
    Sprite *picture;                            /* 4918 */
    Widget *trackName;                          /* 491C */
    s32 direction;                              /* 4920: of the arrow that was pressed */
    ArrowPair *arrows;                          /* 4924 */
    u32 sentAt;                                 /* 4928 */
    s32 votes[8];                               /* 492C */
    s32 drawn;                                  /* 494C */
    s32 drawFrames;                             /* 4950 */
};                                              /* 4954 */

extern const s32 gVehicleScreenPictures[3][2];           /* the picture of each vehicle: cell and palette */

static inline s16 spriteGetCell(Sprite *self) { return *(s16 *) ((u8 *) self + 0x2C); }

ArrowPair *arrowPairInit(ArrowPair *self, s32 x, s32 y, s32 gap);
ArrowPair *arrowPairDestroy(ArrowPair *self);
void arrowPairUpdate(ArrowPair *self);
void arrowPairSetActive(ArrowPair *self, BOOL active);
void arrowPairShowLeft(ArrowPair *self, BOOL on);
void arrowPairShowRight(ArrowPair *self, BOOL on);
BOOL arrowPairTakeLeft(ArrowPair *self);        /* was it pressed */
BOOL arrowPairTakeRight(ArrowPair *self);

void vehicleScreenShow(VehicleScreen *self);
void vehicleScreenGotBack(VehicleScreen *self, BackMessage *message);
void vehicleScreenGotVehicle(VehicleScreen *self, VehicleMessage *message);

static inline void vehicleMessageInit(VehicleMessage *self, s32 vehicle, BOOL chosen)
{
    self->kind = NET_KIND_VEHICLE;
    self->kind |= NET_SURE;
    self->vehicle = vehicle;
    self->chosen = chosen;
}

/* @implements ov2:020EE254 ds vehicleScreenStart */
void vehicleScreenStart(VehicleScreen *self, Frontend *menu)
{
    Message message;

    netScreenStart(self, menu);
    mpScreenLoadBacks(self, 0);
    mpScreenShowRows(self, gNetGameKind == 1 ? 3 : 1, 6, 0, 0);
    musicStart(self->menu->level->song, gameOptions, 30);
    netMessagesListen(gNet, NET_KIND_BACK, (void *) vehicleScreenGotBack, self);
    netMessagesListen(gNet, NET_KIND_VEHICLE, (void *) vehicleScreenGotVehicle, self);
    netBarrierSet(gNet, 4);
    self->follows = netSessionIsJoined() && !gHasStrangers;
    if (self->follows) {
        netBarrierArrive(gNet);
    } else {
        netScreenSetBottomText(self, 0xC42, 1, -6);
    }
    if (gHasStrangers) {
        for (s32 i = 0; i < 8; i++) {
            self->votes[i] = NOT_CHOSEN;
        }
        self->drawn = NOT_DRAWN;
    }
    self->back = 6;
    gVehicle = trackGetFirstVehicle(gLastListTrack);
    vehicleScreenShow(self);
    gameTextInit(&message, textGet(((TitleMenu *) self->menu)->title, 0));
    gameTextWrap(&message, 0xD8, 3);
    self->trackName = objectListMakeOwn(gObjects, 0x12A, 4, 0x80000, 0x29000, 0);
    self->trackName->layer = 0;
    menuLabelSetText(self->trackName, message.chars, 3, 1);
    {
        ArrowPair *arrows = (ArrowPair *) objectNew(sizeof(ArrowPair));

        if (arrows) {
            arrows = arrowPairInit(arrows, 0x3A, 0x53, 0x6E);
        }
        self->arrows = arrows;
    }
    arrowPairSetActive(self->arrows, TRUE);
    if (self->follows) {
        arrowPairShowLeft(self->arrows, FALSE);
        arrowPairShowRight(self->arrows, FALSE);
    }
    self->panel.closesUp = 1;
    self->state = VEHICLE_FADE_IN;
    self->lastState = 0;
    gameClearModes();
    gameTextDestroy(&message);
}

/* @implements ov2:020EE420 ds vehicleScreenStop */
void vehicleScreenStop(VehicleScreen *self)
{
    ArrowPair *arrows;

    netScreenStop(self);
    spriteRemoveIn(&self->picture);
    menuLabelPointerRelease(&self->trackName);
    arrows = self->arrows;
    if (arrows) {
        arrowPairDestroy(arrows);
        objectFree(arrows);
    }
    bgSetClear(self->subBack);
    bgSetClear(self->mainBack);
    netScreenSetTitle(self, NO_TEXT, 0);
    netScreenSetBottomText(self, NO_TEXT, 1, 0);
    netMessagesUnlisten(gNet, NET_KIND_BACK, (void *) vehicleScreenGotBack);
    netMessagesUnlisten(gNet, NET_KIND_VEHICLE, (void *) vehicleScreenGotVehicle);
}

/* @implements ov2:020EE4A4 ds vehicleScreenSetScreens */
void vehicleScreenSetScreens(VehicleScreen *self)
{
    mpScreenSetVideo(self, FALSE, FALSE);
}

/* @implements ov2:020EE4B0 ds vehicleScreenUpdate */
void vehicleScreenUpdate(VehicleScreen *self)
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

            self->back = BACK_TO_TRACKS;
            backMessageInit(&message, self->back);
            netMessagesPost(gNet, &message, sizeof(message), TO_ALL);
            self->state = VEHICLE_LEAVE;
        } else {
            self->state = VEHICLE_BACK;
        }
        return;
    }
    if (!self->goesBack) {
        PlayersPanel *panel = &self->panel;

        panel->update(FALSE);
    }
    arrowPairUpdate(self->arrows);
    if (gHasStrangers) {
        for (s32 i = 0; i < 8; i++) {
            playersPanelSetReady(&self->panel, i, self->votes[i] != NOT_CHOSEN ? TRUE : FALSE);
        }
    }
    switch (self->state) {
    case VEHICLE_FADE_IN:
        if (fresh) {
            netScreenSetTitle(self, self->follows ? 0x987 : 0xCCE, 0);
            gameSceneStartWipe(self->menu, 1, TRUE, objSharedScreens(), 0);
        }
        gameSceneMoveWipe(self->menu);
        if (!gameSceneIsWiping(self->menu)) {
            if (!gIsDownloaded) {
                mpScreenShowBack(self);
            }
            mpScreenStartCountdown(self, 31);
            self->state = VEHICLE_CHOOSE;
        }
        break;
    case VEHICLE_LEAVE:
        if (fresh) {
            gameSceneStartWipe(self->menu, 1, FALSE, objSharedScreens(), 0);
            musicStop(30);
            mpScreenHideBack(self);
        }
        gameSceneMoveWipe(self->menu);
        if (gameSceneIsWiping(self->menu) || !musicIsOver()) {
            break;
        }
        if (self->back == BACK_TO_TRACKS) {
            self->nextScreen = NEXT_TRACK;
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
        } else {
            self->nextMode = gNetMode;
        }
        break;
    case VEHICLE_CHOOSE:
        mpScreenDrawCountdown(self);
        if (!self->follows) {
            if (arrowPairTakeLeft(self->arrows)) {
                self->direction = -1;
            } else if (arrowPairTakeRight(self->arrows)) {
                self->direction = 1;
            }
        }
        if (self->direction) {
            s32 i;
            s32 vehicle = gVehicle;
            BOOL found = FALSE;

            for (i = 0; i < 2; i++) {
                vehicle = fxWrap(vehicle + self->direction, 0, 2);
                if (trackHasVehicle(gLastListTrack, vehicle)) {
                    found = TRUE;
                    break;
                }
            }
            if (found) {
                gVehicle = vehicle;
                vehicleScreenShow(self);
                if (!gHasStrangers) {
                    VehicleMessage message;

                    vehicleMessageInit(&message, gVehicle, FALSE);
                    netMessagesPost(gNet, &message, sizeof(message), TO_ALL);
                }
                soundMenuMove();
            } else {
                soundMenuDenied();
            }
            self->direction = 0;
        }
        if (mpScreenLostPlayers(self)) {
            self->state = VEHICLE_BACK;
            return;
        }
        if (self->back == BACK_TO_TRACKS) {
            soundMenuBack();
            self->state = VEHICLE_LEAVE;
            return;
        }
        if (mpScreenCountdownIsOver(self)
            || (!self->follows && (menuButtonTakePress(self->bottomText) || (self->menu->pressed & KEY_A)))) {
            if (gHasStrangers) {
                self->votes[playersGetLocalSlot()] = gVehicle;
                self->state = VEHICLE_WAIT;
                soundMenuChoose();
            }
            netBarrierArrive(gNet);
        }
        if (!gHasStrangers && netBarrierPass(gNet, 0)) {
            soundMenuChoose();
            self->state = VEHICLE_LEAVE;
        }
        break;
    case VEHICLE_WAIT: {
        BOOL all;

        if (fresh) {
            arrowPairShowLeft(self->arrows, FALSE);
            arrowPairShowRight(self->arrows, FALSE);
            arrowPairUpdate(self->arrows);
            netScreenSetBottomText(self, 0x767, 1, -6);
        }
        if (gTime - self->sentAt > 30) {
            VehicleMessage message;

            vehicleMessageInit(&message, gVehicle, FALSE);
            netMessagesPost(gNet, &message, sizeof(message), TO_ALL);
            self->sentAt = gTime;
        }
        mpScreenDrawCountdown(self);
        if (mpScreenLostPlayers(self)) {
            self->state = VEHICLE_BACK;
            return;
        }
        if (self->back == BACK_TO_TRACKS) {
            soundMenuBack();
            self->state = VEHICLE_LEAVE;
            return;
        }
        all = TRUE;
        for (s32 i = 0; i < 8; i++) {
            if (netSessionIsConnected(i) && self->votes[i] == NOT_CHOSEN) {
                all = FALSE;
                break;
            }
        }
        if (all && netBarrierPass(gNet, 1)) {
            self->state = VEHICLE_DRAW;
        }
        break;
    }
    case VEHICLE_DRAW:
        if (fresh) {
            self->drawFrames = 0;
            if (netSessionIsHosting()) {
                VehicleMessage message;

                self->drawn = mostChosen(self->votes, 8, 3, &gRandom);
                vehicleMessageInit(&message, self->drawn, TRUE);
                netMessagesPost(gNet, &message, sizeof(message), TO_ALL);
            }
        }
        if (self->drawn != NOT_DRAWN && self->drawFrames == 0) {
            self->drawFrames = 1;
        }
        if (self->drawFrames == 30) {
            if (gVehicle != self->drawn) {
                soundMenuDenied();
            } else {
                soundMenuOpen();
            }
            gVehicle = self->drawn;
            vehicleScreenShow(self);
        }
        if (self->drawFrames == 90) {
            self->state = VEHICLE_LEAVE;
        }
        if (self->drawFrames) {
            self->drawFrames++;
        }
        if (mpScreenLostPlayers(self)) {
            self->state = VEHICLE_BACK;
        }
        break;
    case VEHICLE_BACK:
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
                self->state = VEHICLE_LEAVE;
            }
        }
        if (!playersAreMany()) {
            self->state = VEHICLE_LEAVE;
        }
        break;
    }
}

/* @implements ov2:020EEA68 ds vehicleScreenShow
   the picture of the chosen vehicle, unless it is there */
void vehicleScreenShow(VehicleScreen *self)
{
    if (self->picture && gVehicleScreenPictures[gVehicle][0] == spriteGetCell(self->picture)) {
        return;
    }
    if (self->picture) {
        self->picture->release();
        self->picture = NULL;
    }
    self->picture = spriteListAddAt(gSprites, gVehicleScreenPictures[gVehicle][0],
                                  gVehicleScreenPictures[gVehicle][1], 0x80, 0x6C, 1);
}

/* @implements ov2:020EEAD4 ds vehicleScreenGotBack */
void vehicleScreenGotBack(VehicleScreen *self, BackMessage *message)
{
    self->back = message->way;
}

/* @implements ov2:020EEAE0 ds vehicleScreenGotVehicle
   the choice of the host, or the vote that was drawn, or a vote */
void vehicleScreenGotVehicle(VehicleScreen *self, VehicleMessage *message)
{
    if (!gHasStrangers) {
        gVehicle = message->vehicle;
        vehicleScreenShow(self);
        soundMenuMove();
    } else if (message->chosen) {
        self->drawn = message->vehicle;
        soundMenuChoose();
    } else {
        self->votes[messageGetSender(message)] = message->vehicle;
    }
}

/* @implements ov2:020EEB34 ds vehicleScreenDestroy */
VehicleScreen *vehicleScreenDestroy(VehicleScreen *self)
{
    netScreenDestroy2(self);
    return self;
}

/* @implements ov2:020EEB40 ds vehicleScreenDelete */
VehicleScreen *vehicleScreenDelete(VehicleScreen *self)
{
    netScreenDestroy2(self);
    objectFree(self);
    return self;
}

}
