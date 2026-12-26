/* playersPanel.cpp: the panel with the players of a game with others: a line for each with his number, his name, his
   character, a sign when he is ready, and while the room fills his vehicle too. Every half second each console tells the
   others its character, its vehicle and how the vehicles are tuned (message 22). */
#include "ds.h"
#include "nitro.h"
#include "frontscreen.h"

extern "C" {
#define DS_OWN_OPTIONS
#include "netscreens.h"

#define PLAYERS 8
#define CHARACTER_FIRST 3                       /* for a player who has never chosen */
#define PANEL_VEHICLE 0x12D                     /* the kind of object */
#define TEAM_SPRITE 0xDD3
#define FRAMES_BETWEEN 30

/* where the things of a line stand */
#define NUMBER_X 0x14000
#define NAME_X 0x80000
#define TEAM_X 0x26000
#define FACE_X 0xE4000
#define READY_X 0xE8000
#define LINE_Y(self, down) (((self)->y << 12) + (down) + ((self)->line << 16))

typedef struct {
    s16 factor[3];                              /* 00 */
    s32 body, colourSet, engine;                /* 08 */
} Tuning;                                       /* 14 */

typedef struct {
    u8 music, effects, unused02, rumble;
    u8 characters[PLAYERS];                     /* 04 */
    Tuning tuning[3][PLAYERS];                  /* 0C: for each vehicle; the player's is the first */
} Options;

extern Options gameOptions;

typedef struct { u8 *data; s32 bit; } BitStream;
typedef struct { u8 pad00[0x10]; s32 id; } MadeObject;
typedef struct { u8 kind; u8 bits[0x13]; } PlayerMessage;               /* 22 */
typedef struct { s32 cell, palette; } SpriteId;
typedef struct { s16 cell, palette; } FaceId;

extern Tuning gameSentCars[PLAYERS];              /* the tuning of all players: the cars */
extern Tuning gameSentHovercraft[PLAYERS];              /* the hovercraft */
extern Tuning gameSentPlanes[PLAYERS];              /* the planes */
extern u8 gameProgress[];                         /* the saved game */
extern const FaceId characterFaces[];               /* a small face of each character, -1 none */
extern const SpriteId gPlaceSigns[3];        /* first, second, third */
extern u8 gHostsDownload;
extern u8 vtPanelRow[];
extern u8 vtPlayersPanel[];

s32 textLength(const u16 *text);             /* its length */
s32 bitsRead(const u8 *bits, s32 bit, s32 count, BOOL isSigned);
void bitStreamInit(BitStream *self, u8 *data);
void bitStreamSeek(BitStream *self, s32 bit);
s32 bitStreamRead(BitStream *self, s32 count, BOOL isSigned);
void bitStreamWrite(BitStream *self, s32 value, s32 count);
void *objectListFindId(void *objects, s32 id);
s32 progressGetLastVehicle(void *save, s32 a);           /* the vehicle it was last driven with */
void tuningInit(Tuning *self);               /* the ordinary one */
void menuRacerSetCharacter(void *self, s32 character);
void menuRacerSetVehicle(void *self, s32 vehicle);
void menuRacerSetParts(void *self, const Tuning *tuning);
void menuRacerSetSeat(void *self, s32 slot);
void menuRacerSetReady(void *self);
void menuRacerLeave(void *self);

void panelRowClear(PanelRow *self);
void panelRowHideSprites(PanelRow *self);
void panelRowHideVehicle(PanelRow *self);
void panelRowRemoveVehicle(PanelRow *self);
void panelRowSetCharacter(PanelRow *self, s32 character);
void panelRowSetReady(PanelRow *self, BOOL ready);
void panelRowSetY(PanelRow *self, s32 y);
void playersPanelAddRow(PlayersPanel *self, const u16 *name, s32 slot);
void playersPanelStopVehicles(PlayersPanel *self);
void playersPanelGotPlayer(PlayersPanel *self, PlayerMessage *message);

/* @implements ov2:020EFBAC ds panelRowInit */
PanelRow *panelRowInit(PanelRow *self, PlayersPanel *panel, const u16 *name, s32 slot, u8 closesUp)
{
    *(void **) self = vtPanelRow;
    self->panel = panel;
    for (s32 i = 0; i < 11; i++) {
        self->name[i] = name[i];
    }
    self->slot = slot;
    self->closesUp = closesUp;
    self->face = NULL;
    self->readySign = NULL;
    self->placeSign = NULL;
    self->character = 0;
    self->place = 3;
    self->readyKnown = 0;
    self->ready = 0;
    self->vehicle = -1;
    return self;
}

/* @implements ov2:020EFC00 ds panelRowDestroy */
PanelRow *panelRowDestroy(PanelRow *self)
{
    *(void **) self = vtPanelRow;
    panelRowClear(self);
    return self;
}

/* @implements ov2:020EFC14 ds panelRowDelete */
PanelRow *panelRowDelete(PanelRow *self)
{
    *(void **) self = vtPanelRow;
    panelRowClear(self);
    objectFree(self);
    return self;
}

/* @implements ov2:020EFC30 ds panelRowUpdate */
void panelRowUpdate(PanelRow *self, BOOL screen)
{
    s32 length = textLength(self->name);
    s32 line = self->slot;

    if (self->closesUp) {
        /* one line up for each player before this one who is not there */
        for (s32 there = netSessionGetConnected() | ~((1 << self->slot) - 1); there != -1; there >>= 1) {
            if (!(there & 1)) {
                line--;
            }
        }
    }
    if (line != self->line) {
        self->line = line;
        textSymbolRemove(&self->number);
    }
    if (netSessionIsConnected(self->slot)) {
        netSessionGetName(self->slot, self->name);
        if (!self->nameText || length != textLength(self->name)) {
            textSymbolRemove(&self->nameText);
            self->nameText = spriteListAddText(gSprites, self->name, 2, screen);
            self->nameText->moveTo(NAME_X - (self->nameText->width << 12) / 2, LINE_Y(self, 0x21000));
            self->nameText->finish();
        } else {
            self->nameText->moveTo(NAME_X - (self->nameText->width << 12) / 2, LINE_Y(self, 0x21000));
        }
    }
    if (!self->number) {
        self->number = spriteListAddNumber(gSprites, self->line + 1, 2, screen);
        self->number->moveTo(NUMBER_X, LINE_Y(self, 0x21000));
        self->number->finish();
    } else {
        self->number->moveTo(NUMBER_X, LINE_Y(self, 0x21000));
    }
    if (!self->placeSign && self->place != 3) {
        self->placeSign = spriteListAdd(gSprites, gPlaceSigns[self->place].cell,
                                        gPlaceSigns[self->place].palette, screen);
        self->placeSign->moveTo(FACE_X, LINE_Y(self, 0x26000));
    } else if (self->placeSign) {
        self->placeSign->moveTo(FACE_X, LINE_Y(self, 0x26000));
    }
    if (!self->face && self->character && !self->readyKnown) {
        if (characterFaces[self->character].cell != -1 && characterFaces[self->character].palette != -1) {
            self->face = spriteListAdd(gSprites, characterFaces[self->character].cell,
                                       characterFaces[self->character].palette, screen);
            self->face->moveTo(FACE_X, LINE_Y(self, 0x28000));
        }
    } else if (self->readyKnown) {
        spriteRemoveIn(&self->face);
    }
    if (self->face) {
        self->face->moveTo(FACE_X, LINE_Y(self, 0x28000));
    }
    if (!self->readySign && self->readyKnown) {
        self->readySign = spriteListAdd(gSprites, 0xDD3, 0xDD2, screen);
        self->readySign->moveTo(READY_X, LINE_Y(self, 0x27000));
        spriteSetFrame(self->readySign, !self->ready);
    } else if (self->readySign) {
        self->readySign->moveTo(READY_X, LINE_Y(self, 0x27000));
    }
    if (!self->teamSign && gNetGameKind == 1 && !self->readySign && !gHostsDownload) {
        switch (gameChoices[self->slot].team) {
        case 0:
            self->teamSign = spriteListAdd(gSprites, TEAM_SPRITE, 0xDD2, screen);
            spriteSetFrame(self->teamSign, 0);
            break;
        case 1:
            self->teamSign = spriteListAdd(gSprites, TEAM_SPRITE, 0xE9C, screen);
            spriteSetFrame(self->teamSign, 0);
            break;
        case 2:
            self->teamSign = spriteListAdd(gSprites, TEAM_SPRITE, 0xDD2, screen);
            spriteSetFrame(self->teamSign, 1);
            break;
        case 3:
            self->teamSign = spriteListAdd(gSprites, TEAM_SPRITE, 0xE9C, screen);
            spriteSetFrame(self->teamSign, 1);
            break;
        }
        self->teamSign->moveTo(TEAM_X, LINE_Y(self, 0x27000));
    } else if (self->teamSign) {
        self->teamSign->moveTo(TEAM_X, LINE_Y(self, 0x27000));
    }
}

/* @implements ov2:020EFFCC ds panelRowHideSprites
   they are made again in the next frame */
void panelRowHideSprites(PanelRow *self)
{
    textSymbolRemove(&self->nameText);
    textSymbolRemove(&self->number);
    spriteRemoveIn(&self->face);
    spriteRemoveIn(&self->readySign);
    spriteRemoveIn(&self->teamSign);
    spriteRemoveIn(&self->placeSign);
}

/* @implements ov2:020F0000 ds panelRowClear */
void panelRowClear(PanelRow *self)
{
    panelRowHideVehicle(self);
    panelRowHideSprites(self);
}

/* @implements ov2:020F0010 ds panelRowHideVehicle */
void panelRowHideVehicle(PanelRow *self)
{
    void *vehicle = objectListFindId(gObjects, self->vehicle);

    if (vehicle) {
        menuRacerLeave(vehicle);
    }
}

/* @implements ov2:020F002C ds panelRowMakeVehicle
   his own vehicle with his character in it, or a car with the number of his place */
void panelRowMakeVehicle(PanelRow *self)
{
    Widget *object;

    panelRowRemoveVehicle(self);
    object = objectListMakeOwn(gObjects, PANEL_VEHICLE, 4, 0, 0, 0);
    if (gHasStrangers || gHostsDownload) {
        Tuning tuning;

        menuRacerSetVehicle(object, 0);
        menuRacerSetCharacter(object, self->slot + 1);
        tuningInit(&tuning);
        menuRacerSetParts(object, &tuning);
    } else {
        s32 vehicle = self->panel->vehicle[self->slot];
        s32 character;

        if (vehicle < 0 || vehicle >= 3) {
            vehicle = 0;
        }
        character = self->panel->character[self->slot];
        if (character <= 0 || character >= 13) {
            character = CHARACTER_FIRST;
        }
        menuRacerSetVehicle(object, vehicle);
        menuRacerSetCharacter(object, character);
        switch (vehicle) {
        case 0:
            menuRacerSetParts(object, &gameSentCars[self->slot]);
            break;
        case 1:
            menuRacerSetParts(object, &gameSentHovercraft[self->slot]);
            break;
        case 2:
            menuRacerSetParts(object, &gameSentPlanes[self->slot]);
            break;
        }
    }
    menuRacerSetSeat(object, self->slot);
    menuRacerSetReady(object);
    self->vehicle = ((MadeObject *) object)->id;
}

/* @implements ov2:020F0124 ds panelRowRemoveVehicle */
void panelRowRemoveVehicle(PanelRow *self)
{
    void *vehicle = objectListFindId(gObjects, self->vehicle);

    if (vehicle) {
        if (vehicle) {
            objectKill(vehicle);
        }
        self->vehicle = -1;
    }
}

/* @implements ov2:020F0148 ds panelRowSetCharacter */
void panelRowSetCharacter(PanelRow *self, s32 character)
{
    if (self->face && character != self->character) {
        spriteRemoveIn(&self->face);
    }
    self->character = character;
}

/* @implements ov2:020F0168 ds panelRowSetReady */
void panelRowSetReady(PanelRow *self, BOOL ready)
{
    self->readyKnown = 1;
    if (self->ready != ready) {
        spriteRemoveIn(&self->readySign);
        self->ready = ready;
    }
}

/* @implements ov2:020F018C ds panelRowSetY */
void panelRowSetY(PanelRow *self, s32 y)
{
    self->y = y;
    panelRowHideSprites(self);
}

/* @implements ov2:020F0198 ds playersPanelInit */
PlayersPanel *playersPanelInit(PlayersPanel *self)
{
    *(void **) self = vtPlayersPanel;
    for (s32 i = 0; i < PLAYERS; i++) {
        self->rows[i] = NULL;
        self->known[i] = 0;
        self->character[i] = 0;
    }
    self->showsVehicles = 0;
    self->keepsRows = 0;
    self->y = 0;
    self->closesUp = 0;
    self->sentAt = 0;
    netMessagesListen(gNet, NET_KIND_PLAYER, (void *) playersPanelGotPlayer, self);
    return self;
}

/* @implements ov2:020F01F0 ds playersPanelDestroy */
PlayersPanel *playersPanelDestroy(PlayersPanel *self)
{
    *(void **) self = vtPlayersPanel;
    self->clear();
    netMessagesUnlisten(gNet, NET_KIND_PLAYER, (void *) playersPanelGotPlayer);
    return self;
}

/* @implements ov2:020F021C ds playersPanelDelete */
PlayersPanel *playersPanelDelete(PlayersPanel *self)
{
    *(void **) self = vtPlayersPanel;
    self->clear();
    netMessagesUnlisten(gNet, NET_KIND_PLAYER, (void *) playersPanelGotPlayer);
    objectFree(self);
    return self;
}

/* @implements ov2:020F024C ds playersPanelAddRow */
void playersPanelAddRow(PlayersPanel *self, const u16 *name, s32 slot)
{
    PanelRow *row = (PanelRow *) objectNew(sizeof(PanelRow));

    if (row) {
        row = panelRowInit(row, self, name, slot, self->closesUp);
    }
    panelRowSetY(row, self->y);
    self->rows[slot] = row;
}

static inline void streamAddTuning(BitStream *self, const Tuning *tunings, s32 slot)
{
    bitStreamWrite(self, tunings[slot].factor[0], 13);
    bitStreamWrite(self, tunings[slot].factor[1], 13);
    bitStreamWrite(self, tunings[slot].factor[2], 13);
    bitStreamWrite(self, tunings[slot].body, 4);
    bitStreamWrite(self, tunings[slot].engine, 2);
    bitStreamWrite(self, tunings[slot].colourSet, 2);
}

static inline void playerMessageInit(PlayerMessage *self, s32 slot, u8 vehicle, u8 character)
{
    BitStream stream;

    self->kind = NET_KIND_PLAYER;
    self->kind |= NET_SURE;
    self->kind |= NET_PASS_ON;
    bitStreamInit(&stream, self->bits);
    bitStreamWrite(&stream, (u8) slot, 3);
    bitStreamWrite(&stream, vehicle, 3);
    streamAddTuning(&stream, gameSentCars, slot);
    streamAddTuning(&stream, gameSentHovercraft, slot);
    streamAddTuning(&stream, gameSentPlanes, slot);
    bitStreamWrite(&stream, character, 4);
}

/* @implements ov2:020F0284 ds playersPanelUpdate */
void playersPanelUpdate(PlayersPanel *self, BOOL screen)
{
    if (gTime - self->sentAt >= FRAMES_BETWEEN) {
        s32 slot;

        self->sentAt = gTime;
        slot = playersGetLocalSlot();
        if (self->known[slot]) {
            PlayerMessage message;

            playerMessageInit(&message, slot, self->vehicle[slot], self->character[slot]);
            netMessagesPost(gNet, &message, sizeof(message), TO_ALL);
        }
    }
    for (s32 i = 0; i < PLAYERS; i++) {
        if (!self->rows[i] && netSessionIsConnected(i)) {
            u16 name[11];

            netSessionGetName(i, name);
            playersPanelAddRow(self, name, i);
        }
        if (self->rows[i] && !netSessionIsConnected(i) && !self->keepsRows) {
            self->known[i] = 0;
            if (self->rows[i]) {
                self->rows[i]->free();
            }
            self->rows[i] = NULL;
        }
        if (self->rows[i]) {
            self->rows[i]->update(screen);
            if (self->showsVehicles && !objectListFindId(gObjects, self->rows[i]->vehicle)
                && (gHostsDownload || gHasStrangers ? TRUE : self->known[i])) {
                self->rows[i]->makeVehicle();
            }
        }
    }
}

/* @implements ov2:020F04FC ds playersPanelIsComplete
   the messages of all who are there have come */
BOOL playersPanelIsComplete(PlayersPanel *self)
{
    for (s32 i = 0; i < PLAYERS; i++) {
        if (i != playersGetLocalSlot() && netSessionIsConnected(i) && !self->known[i]) {
            return FALSE;
        }
    }
    return TRUE;
}

/* @implements ov2:020F052C ds playersPanelClear */
void playersPanelClear(PlayersPanel *self)
{
    for (s32 i = 0; i < PLAYERS; i++) {
        PanelRow *row = self->rows[i];

        if (row) {
            if (row) {
                row->free();
            }
            self->rows[i] = NULL;
        }
    }
}

/* @implements ov2:020F0550 ds playersPanelReadOwn
   what this player has saved, for the next message */
void playersPanelReadOwn(PlayersPanel *self)
{
    s32 slot = playersGetLocalSlot();

    gameSentCars[slot] = gameOptions.tuning[0][0];
    gameSentHovercraft[slot] = gameOptions.tuning[1][0];
    gameSentPlanes[slot] = gameOptions.tuning[2][0];
    self->character[slot] = gameOptions.characters[0];
    self->vehicle[slot] = progressGetLastVehicle(gameProgress, 0);
    self->known[slot] = 1;
    if (!self->character[slot]) {
        self->character[slot] = CHARACTER_FIRST;
    }
    self->sentAt = 0;
}

/* @implements ov2:020F0640 ds playersPanelHideVehicles */
void playersPanelHideVehicles(PlayersPanel *self)
{
    for (s32 i = 0; i < PLAYERS; i++) {
        if (self->rows[i]) {
            panelRowHideVehicle(self->rows[i]);
        }
    }
    playersPanelStopVehicles(self);
}

/* @implements ov2:020F0664 ds playersPanelShowVehicles */
void playersPanelShowVehicles(PlayersPanel *self)
{
    self->showsVehicles = 1;
}

/* @implements ov2:020F066C ds playersPanelStopVehicles */
void playersPanelStopVehicles(PlayersPanel *self)
{
    self->showsVehicles = 0;
}

/* @implements ov2:020F0674 ds playersPanelKeepRows
   who leaves stays on the panel */
void playersPanelKeepRows(PlayersPanel *self)
{
    self->keepsRows = 1;
}

/* @implements ov2:020F067C ds playersPanelDropRows */
void playersPanelDropRows(PlayersPanel *self)
{
    self->keepsRows = 0;
}

/* @implements ov2:020F0684 ds playersPanelSetCharacter */
void playersPanelSetCharacter(PlayersPanel *self, s32 slot, s32 character)
{
    PanelRow *row = self->rows[slot];

    if (row) {
        panelRowSetCharacter(row, character);
    }
}

/* @implements ov2:020F0698 ds playersPanelSetReady */
void playersPanelSetReady(PlayersPanel *self, s32 slot, BOOL ready)
{
    PanelRow *row = self->rows[slot];

    if (row) {
        panelRowSetReady(row, ready);
    }
}

/* @implements ov2:020F06AC ds playersPanelSetY */
void playersPanelSetY(PlayersPanel *self, s32 y)
{
    self->y = y;
    for (s32 i = 0; i < PLAYERS; i++) {
        if (self->rows[i]) {
            panelRowSetY(self->rows[i], y);
        }
    }
}

static inline void streamTakeTuning(BitStream *self, Tuning *tunings, s32 slot)
{
    tunings[slot].factor[0] = bitStreamRead(self, 13, FALSE);
    tunings[slot].factor[1] = bitStreamRead(self, 13, FALSE);
    tunings[slot].factor[2] = bitStreamRead(self, 13, FALSE);
    tunings[slot].body = bitStreamRead(self, 4, FALSE);
    tunings[slot].engine = bitStreamRead(self, 2, FALSE);
    tunings[slot].colourSet = bitStreamRead(self, 2, FALSE);
}

/* @implements ov2:020F06CC ds playersPanelGotPlayer */
void playersPanelGotPlayer(PlayersPanel *self, PlayerMessage *message)
{
    s32 slot = bitsRead(message->bits, 0, 3, FALSE);
    BitStream stream;

    bitStreamInit(&stream, message->bits);
    bitStreamSeek(&stream, 6);
    streamTakeTuning(&stream, gameSentCars, slot);
    streamTakeTuning(&stream, gameSentHovercraft, slot);
    streamTakeTuning(&stream, gameSentPlanes, slot);
    self->vehicle[slot] = bitsRead(message->bits, 3, 3, FALSE);
    self->character[slot] = bitsRead(message->bits, 0x93, 4, FALSE);
    self->known[slot] = 1;
}

}
