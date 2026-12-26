/* netCharacter.cpp: the screen Player Select of a game with others: thirteen portraits, a frame round the chosen one, and
   the places without a player filled with characters the game drives. A run of numbered states, `state`; `lastState`
   tells that one is new. At the end the small functions of the two waiting rooms of netLobby.cpp. */
#include "ds.h"
#include "nitro.h"
#include "frontscreen.h"

#pragma optimize_for_size on

extern "C" {
#include "netscreens.h"

#define CHARACTERS 13                           /* 0 is nobody */
enum { CHARACTER_WAIT = 1, CHARACTER_FADE_IN, CHARACTER_LEAVE, CHARACTER_CHOOSE, CHARACTER_BACK };

typedef struct {
    u8 pad000[0x1FC];
    s32 character;                              /* 1FC */
} Portrait;
typedef struct { u16 frame; Sprite *corners[4]; } ChoiceFrame;          /* 14 */
typedef struct {
    s32 id;                                     /* 00 */
    u8 pad04[0xC];
    s16 x, y;                                   /* 10: its portrait */
    u8 width, height;                           /* 14 */
} CharacterSpot;
typedef struct { u8 pad00[0x18]; s32 voice; } CharacterSounds;

struct CharacterScreen : NetScreen {
    Portrait *portraits[CHARACTERS];            /* 4908 */
    Widget *names[CHARACTERS];                  /* 493C */
    u8 locked;                                  /* 4970: the choice stands */
    u8 pad4971[3];
    s32 firstCharacter;                         /* 4974 */
    s32 character;                              /* 4978 */
    u8 goesBack;                                /* 497C */
    u8 wasHost;                                 /* 497D */
    u8 pad497E[2];
    ChoiceFrame frame;                          /* 4980 */
    s32 state;                                  /* 4994 */
    s32 lastState;                              /* 4998 */
    s32 wait;                                   /* 499C: frames until it leaves */
    u8 skipsFade;                               /* 49A0 */
    u8 pad49A1[3];
    u32 sentAt;                                 /* 49A4 */
    u8 ready[8];                                /* 49A8: who has chosen */
};                                              /* 49B0 */

/* E: bits 0 to 2 the player, 3 to 6 his character, 7 the game drives him, 8 the choice stands */
typedef struct { u8 kind; u8 bits[2]; } CharacterMessage;

extern u8 gMirroredTracks;                           /* the second adventure: the tracks are mirrored */
extern u8 gChooseTrackAgain;

BOOL netSessionAreAll(u16 players);                /* these are all that are connected */
s32 bitsRead(const u8 *bits, s32 bit, s32 count, BOOL isSigned);
void bitsWrite(u8 *bits, s32 bit, u8 value, s32 count);
void netClockStart(NetMail *self);
void hexOwnerSet(s32 a);
void hexSceneReset(void);
const CharacterSounds *characterGetInfo(s32 character);
const CharacterSpot *characterGridFind(s32 character);
void menuCharacterPlayChosen(Portrait *self);         /* it is glad to be chosen */
BOOL menuCharacterTakeTouch(Portrait *self);         /* it has been touched */
void menuCharacterSetBig(Portrait *self, s32 lit, s32 a);
void characterGridMove(Portrait **portraits, u16 *pressed, s32 *character);     /* the pad moves the choice */
void characterGridMake(Portrait **portraits, Widget **names);
void cornerCursorInitTop(ChoiceFrame *self);
void cornerCursorUpdate(ChoiceFrame *self, s32 x, s32 y, s32 width, s32 height);

CharacterMessage *characterMessageInit(CharacterMessage *self, u8 character, u8 slot, u8 isDriven, u8 locked);
void characterScreenGotCharacter(CharacterScreen *self, CharacterMessage *message);

/* @implements ov2:020EF36C ds characterScreenStart */
void characterScreenStart(CharacterScreen *self, Frontend *menu)
{
    const CharacterSpot *spot;

    netScreenStart(self, menu);
    if (!gInNetGame && !gIsDownloaded) {
        musicStart(self->menu->level->song, gameOptions, 30);
    }
    mpScreenLoadBacks(self, 9);
    mpScreenShowRows(self, -1, gNetGameKind == 1 ? 3 : 1, 1, 0);
    characterGridMake(self->portraits, self->names);
    cornerCursorInitTop(&self->frame);
    self->character = 3;
    self->firstCharacter = self->character;
    spot = characterGridFind(self->character);
    cornerCursorUpdate(&self->frame, spot->x, spot->y, spot->width, spot->height);
    netMessagesListen(gNet, NET_KIND_CHARACTER, (void *) characterScreenGotCharacter, self);
    netBarrierSet(gNet, 2);
    for (s32 i = 0; i < 8; i++) {
        gameChoices[i].character = 0;
        gameChoices[i].computer = 0;
        self->ready[i] = 0;
    }
    self->panel.closesUp = 1;
    self->state = CHARACTER_WAIT;
    self->lastState = 0;
    gMirroredTracks = gGameRules[3] ? TRUE : FALSE;
}

/* @implements ov2:020EF490 ds characterScreenStop */
void characterScreenStop(CharacterScreen *self)
{
    netScreenStop(self);
    bgSetClear(self->mainBack);
    bgSetClear(self->subBack);
    netScreenSetTitle(self, NO_TEXT, 0);
    netMessagesUnlisten(gNet, NET_KIND_CHARACTER, (void *) characterScreenGotCharacter);
    gChooseRacerAgain = 0;
    for (s32 i = 1; i < CHARACTERS; i++) {
        if (self->portraits[i]) {
            objectKill(self->portraits[i]);
            self->portraits[i] = NULL;
        }
        menuLabelPointerRelease(&self->names[i]);
    }
}

/* @implements ov2:020EF504 ds characterScreenSetScreens */
void characterScreenSetScreens(CharacterScreen *self)
{
    mpScreenSetVideo(self, TRUE, TRUE);
}

/* @implements ov2:020EF510 ds characterScreenUpdate */
void characterScreenUpdate(CharacterScreen *self)
{
    BOOL fresh = FALSE;
    s32 picked = 0;

    if (self->state != self->lastState) {
        fresh = TRUE;
        self->lastState = self->state;
    }
    netScreenUpdate(self);
    if (mpScreenWantsBack(self)) {
        soundMenuBack();
        self->state = CHARACTER_BACK;
        return;
    }
    switch (self->state) {
    case CHARACTER_WAIT:
        if (fresh) {
            netBarrierArrive(gNet);
        }
        if (mpScreenLostPlayers(self)) {
            self->skipsFade = 1;
            self->state = CHARACTER_BACK;
        } else if (netBarrierPass(gNet, 0)) {
            netBarrierSet(gNet, 9);
            self->state = CHARACTER_FADE_IN;
        }
        break;
    case CHARACTER_FADE_IN: {
        PlayersPanel *panel;

        if (fresh) {
            gameSceneStartWipe(self->menu, 1, TRUE, objSharedScreens(), 0);
            netScreenSetTitle(self, 0x78A, 1);
            if (gGameRules[1] && !netSessionIsJoined()) {
                for (s32 i = 0; i < 8 && (!gOverInternet || i < 6); i++) {
                    if (!netSessionIsConnected(i)) {
                        CharacterMessage message;

                        gameChoices[i].character = i + 1;
                        gameChoices[i].computer = 1;
                        self->ready[i] = 1;
                        characterMessageInit(&message, gameChoices[i].character, i, 1, 1);
                        netMessagesPost(gNet, &message, sizeof(message), TO_ALL);
                    }
                }
            }
            netClockStart(gNet);
        }
        gameSceneMoveWipe(self->menu);
        if (!gameSceneIsWiping(self->menu)) {
            mpScreenStartCountdown(self, 31);
            self->state = CHARACTER_CHOOSE;
        }
        panel = &self->panel;
        panel->update(TRUE);
        break;
    }
    case CHARACTER_LEAVE:
        if (fresh) {
            mpScreenHideBack(self);
            if (!self->skipsFade) {
                gameSceneStartWipe(self->menu, 1, FALSE, objSharedScreens(), 0);
            }
            musicStop(30);
        }
        if (self->wait) {
            self->wait--;
        } else {
            gameSceneMoveWipe(self->menu);
            if ((!gameSceneIsWiping(self->menu) || self->skipsFade) && musicIsOver()) {
                if (self->goesBack) {
                    if (gOverInternet) {
                        self->nextMode = 13;
                    } else if (self->wasHost) {
                        if (gInNetGame) {
                            gameLeaveNet();
                            self->nextMode = 11;
                        } else {
                            self->nextScreen = NEXT_JOIN;
                        }
                    } else {
                        self->nextScreen = 3;
                    }
                } else if (gNetGameKind != 3) {
                    gChooseTrackAgain = 1;
                    self->nextMode = 20;
                } else {
                    if (gNetGameKind == 3) {
                        hexSceneReset();
                        hexOwnerSet(-1);
                    }
                    self->nextMode = 138;
                }
            }
        }
        if (!self->goesBack) {
            PlayersPanel *panel = &self->panel;

            panel->update(TRUE);
        }
        break;
    case CHARACTER_CHOOSE: {
        PlayersPanel *panel;
        const CharacterSpot *spot;
        u16 chosen;

        if (fresh && !gIsDownloaded) {
            mpScreenShowBack(self);
        }
        mpScreenDrawCountdown(self);
        panel = &self->panel;
        panel->update(TRUE);
        if (!self->locked) {
            s32 before = self->character;

            characterGridMove(self->portraits, &self->menu->pressed, &self->character);
            for (s32 i = 1; i < CHARACTERS; i++) {
                if (self->portraits[i] && menuCharacterTakeTouch(self->portraits[i])) {
                    /* the second touch takes it */
                    if (self->character == self->portraits[i]->character) {
                        picked = i;
                    } else {
                        self->character = i;
                    }
                    break;
                }
            }
            if (self->menu->pressed & KEY_A) {
                picked = self->character;
            }
            if (before != self->character) {
                soundMenuMove();
            }
            if (mpScreenCountdownIsOver(self)) {
                picked = self->character;
            }
        }
        spot = characterGridFind(self->character);
        cornerCursorUpdate(&self->frame, spot->x, spot->y, spot->width, spot->height);
        if (picked) {
            s32 slot;

            self->sentAt = 0;
            menuCharacterPlayChosen(self->portraits[self->character]);
            soundPlaySimple((s16) characterGetInfo(self->character)->voice, FX_ONE, 3, 0);
            self->locked = 1;
            for (s32 i = 1; i < CHARACTERS; i++) {
                if (self->portraits[i] && self->character != self->portraits[i]->character) {
                    menuCharacterSetBig(self->portraits[i], 0, 0);
                }
            }
            slot = playersGetLocalSlot();
            playersPanelSetCharacter(&self->panel, slot, self->character);
            gameChoices[slot].character = self->character;
            self->ready[slot] = 1;
        }
        if (gTime - self->sentAt > 30) {
            CharacterMessage message;

            characterMessageInit(&message, self->character, playersGetLocalSlot(), 0, self->locked);
            netMessagesPost(gNet, &message, sizeof(message), TO_ALL);
            self->sentAt = gTime;
        }
        if (mpScreenLostPlayers(self)) {
            self->state = CHARACTER_BACK;
            break;
        }
        chosen = 0;
        for (s32 i = 0; i < 8; i++) {
            if (netSessionIsConnected(i) && self->ready[i]) {
                chosen |= 1 << i;
            }
        }
        if (chosen && netSessionCountOthers() > 0 && netSessionAreAll(chosen) && gameChoices[playersGetLocalSlot()].character
            && !gNet->waiting) {
            netBarrierArrive(gNet);
        }
        if (netBarrierPass(gNet, 0)) {
            self->state = CHARACTER_LEAVE;
            self->wait = 45;
        }
        break;
    }
    case CHARACTER_BACK:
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
                self->state = CHARACTER_LEAVE;
            }
        }
        if (!playersAreMany()) {
            self->state = CHARACTER_LEAVE;
        }
        break;
    }
}

/* @implements ov2:020EFA44 ds characterMessageInit */
CharacterMessage *characterMessageInit(CharacterMessage *self, u8 character, u8 slot, u8 isDriven, u8 locked)
{
    self->kind = NET_KIND_CHARACTER;
    self->kind |= NET_SURE;
    self->kind |= NET_PASS_ON;
    bitsWrite(self->bits, 0, slot, 3);
    bitsWrite(self->bits, 3, character, 4);
    bitsWrite(self->bits, 7, isDriven, 1);
    bitsWrite(self->bits, 8, locked, 1);
    return self;
}

/* @implements ov2:020EFA94 ds characterScreenGotCharacter */
void characterScreenGotCharacter(CharacterScreen *self, CharacterMessage *message)
{
    s32 slot = bitsRead(message->bits, 0, 3, FALSE);
    s32 character;

    if (netSessionIsConnected(slot)) {
        playersPanelSetCharacter(&self->panel, slot, bitsRead(message->bits, 3, 4, FALSE));
    }
    character = bitsRead(message->bits, 3, 4, FALSE);
    gameChoices[slot].character = character;
    gameChoices[slot].computer = bitsRead(message->bits, 7, 1, FALSE) ? TRUE : FALSE;
    if (bitsRead(message->bits, 8, 1, FALSE) ? TRUE : FALSE) {
        self->ready[slot] = 1;
    }
}

/* @implements ov2:020EFB28 ds characterScreenDestroy */
CharacterScreen *characterScreenDestroy(CharacterScreen *self)
{
    netScreenDestroy2(self);
    return self;
}

/* @implements ov2:020EFB34 ds characterScreenDelete */
CharacterScreen *characterScreenDelete(CharacterScreen *self)
{
    netScreenDestroy2(self);
    objectFree(self);
    return self;
}

/* @implements ov2:020EFB48 ds joinLobbyDestroy */
NetScreen *joinLobbyDestroy(NetScreen *self)
{
    netScreenDestroy2(self);
    return self;
}

/* @implements ov2:020EFB54 ds joinLobbyDelete */
NetScreen *joinLobbyDelete(NetScreen *self)
{
    netScreenDestroy2(self);
    objectFree(self);
    return self;
}

/* @implements ov2:020EFB68 ds roomMessageInit */
RoomMessage *roomMessageInit(RoomMessage *self, s32 game, const u8 *options)
{
    mailMessageInit(&self->kind, NET_KIND_ROOM, FALSE);
    self->game = game;
    netOptionsCopy(self->options, options);
    self->unused08 = 0;
    return self;
}

/* @implements ov2:020EFB8C ds friendLobbyDestroy */
NetScreen *friendLobbyDestroy(NetScreen *self)
{
    netScreenDestroy2(self);
    return self;
}

/* @implements ov2:020EFB98 ds friendLobbyDelete */
NetScreen *friendLobbyDelete(NetScreen *self)
{
    netScreenDestroy2(self);
    objectFree(self);
    return self;
}

}
