/* tokenplaces.cpp: Taj's token challenge, the part round it: how it starts and ends, its counters on the screen, and where
   the next token lies. What runs while it is on is in tajTokens.cpp. */
#include "ds.h"
#include "nitro.h"
#include "hubobjects.h"
#include "hubrace.h"

struct TokenRace : Challenge {
    u16 placeCount;                             /* AE */
    Placement *place;                           /* B0 */
    Thing *token;                               /* B4 */
    u16 playerTokens;                           /* B8 */
    u16 tajTokens;                              /* BA */
    fx32 outroLight;                            /* BC */
    Thing *arrow;                               /* C0 */
};

extern "C" {
extern u8 vtTokenRace[];
extern struct { u8 pad00[0x24]; s32 character; } gameChoices;    /* the settings of the race */
extern const s16 characterFaces[][2];               /* the picture and the colours of each character */

void hudNumberSetSign(HudPart *part, s32 picture, s32 colours);
void tajRacerGoTo(Rival *rival, Placement *to);    /* his way there */

void tokenRaceNext(TokenRace *self);
Placement *tokenRacePlace(TokenRace *self, u16 n);

/* @implements ov1:020EF268 ds tokenRaceStart */
void tokenRaceStart(TokenRace *self, s32 which)
{
    challengeStart(self);
    self->placeCount = 0;
    for (Placement *place = spawnerFindFirst(gSetups, 0xA5); place; place = spawnerFindNext(gSetups))
        self->placeCount++;
    self->playerTokens = 0;
    self->tajTokens = 0;
    self->place = NULL;
    self->arrow = objectListMakeOwn(gObjects, 0x111, 4, 0, 0, 0);
    tokenRaceNext(self);
}

/* @implements ov1:020EF2E0 ds tokenRaceDestroy */
TokenRace *tokenRaceDestroy(TokenRace *self)
{
    *(void **) self = vtTokenRace;
    if (self->arrow) {
        objectKill(self->arrow);
        self->arrow = NULL;
    }
    challengeEnd(self);
    return self;
}

/* @implements ov1:020EF30C ds tokenRaceDelete */
TokenRace *tokenRaceDelete(TokenRace *self)
{
    *(void **) self = vtTokenRace;
    if (self->arrow) {
        objectKill(self->arrow);
        self->arrow = NULL;
    }
    challengeEnd(self);
    objectFree(self);
    return self;
}

/* @implements ov1:020EF340 ds tokenRaceMakeHud */
void tokenRaceMakeHud(TokenRace *self)
{
    hudAdd(0x21, 0xEA, 0x19, 0, 3, 1, 0, 0xCD);
    HudPart *part = hudAdd(0x20, 0x17, 0x19, 0, 3, 1, 0, 0xCD);
    s32 character = gameChoices.character;
    hudNumberSetSign(part, characterFaces[character][0], characterFaces[character][1]);
}

/* @implements ov1:020EF39C ds tokenRaceShowHud */
void tokenRaceShowHud(TokenRace *self)
{
    hudSend(0x21, 0, 0);
    hudSend(0x20, 0, 0);
    hudSend(0x21, 3, 0);
    hudSend(0x20, 3, 0);
}

/* @implements ov1:020EF3C8 ds tokenRaceHideHud */
void tokenRaceHideHud(TokenRace *self)
{
    hudSend(0x21, 4, 0);
    hudSend(0x20, 4, 0);
    if (self->arrow) {
        guideArrowEnd(self->arrow);
        self->arrow = NULL;
    }
}

/* @implements ov1:020EF3F8 ds tokenRaceRemoveHud */
void tokenRaceRemoveHud(TokenRace *self)
{
    hudDrop(0x21, -1);
    hudDrop(0x20, -1);
    if (self->arrow) {
        guideArrowEnd(self->arrow);
        self->arrow = NULL;
    }
}

/* @implements ov1:020EF428 ds tokenRaceNext
   a token at another place than the last one */
void tokenRaceNext(TokenRace *self)
{
    Placement *old = self->place;
    do {
        self->place = tokenRacePlace(self, randomBelow(&gRandom, self->placeCount));
    } while (old == self->place);
    self->token = objectListMakeOwn(gObjects, 0xA5, 4, self->place->pos.x, self->place->pos.y, self->place->pos.z);
    tajRacerGoTo(self->rival, self->place);
    if (self->arrow)
        guideArrowPointAt(self->arrow, self->token);
}

/* @implements ov1:020EF4CC ds tokenRacePlace */
Placement *tokenRacePlace(TokenRace *self, u16 n)
{
    Placement *place = spawnerFindFirst(gSetups, 0xA5);
    for (s32 i = 1; i <= n; i++)
        place = spawnerFindNext(gSetups);
    return place;
}
}
