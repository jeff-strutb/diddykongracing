/* tajTokens.cpp: Taj's token challenge on the island, the part that runs while it is on: who takes the next token,
   ten to win, and how it ends when the player has won. */
#include "ds.h"
#include "nitro.h"

extern "C" {
#include "hubthings.h"

struct Token : HubThing {
    u8 pad48[0x5C];
    u8 taken;                                   /* A4 */
};

struct TokenChallenge : HubThing {
    virtual void v20(); virtual void v24(); virtual void v28(); virtual void v2C(); virtual void v30(); virtual void v34();
    virtual void clearAway();                   /* +38 */
    HubPlayer *player;                          /* 48 */
    u8 pad4C[0x1C];
    HubThing *taj;                              /* 68: his racer */
    u8 pad6C[8];
    u32 frames;                                 /* 74: since the end began */
    u8 pad78[0x34];
    u8 givenUp;                                 /* AC */
    u8 padAD;
    u16 placeCount;                             /* AE */
    s32 place;                                  /* B0 */
    Token *token;                               /* B4: the one they both go for */
    u16 playerTokens;                           /* B8 */
    u16 tajTokens;                              /* BA */
    fx32 light;                                 /* BC: of both screens, 0 to -16 */
};

#define TOKENS_TO_WIN 10

extern const ThingState tokenStateWon;
extern const ThingState tokenStateLost;
extern const ThingState tokenStateGivenUp;
extern const ThingState tokenStateRace;
/* the constants of all the challenges of the island lie in one block, tokenStateRace is the fifth of them */
typedef struct { void *fn; s32 adj; } StateWords;
extern const StateWords challengeStates[17];

/* is it in this state? own is the constant itself, inBlock the same found from the start of the block */
static inline BOOL tokenStateDiffers(const HubThing *self, const StateWords *inBlock, const ThingState *own)
{
    BOOL elsewhere;
    BOOL differs = TRUE;
    StateWords now = *(const StateWords *) &self->state;
    void *other = inBlock->fn;
    const StateWords *mine = &now;
    const StateWords *rest = (const StateWords *) own;

    if (now.fn == other) {
        elsewhere = FALSE;
        if (mine->adj != rest->adj) {
            void *fn = ((const StateWords *) &self->state)->fn;
            s32 adj = ((const StateWords *) &self->state)->adj;

            now.fn = fn;
            now.adj = adj;
            if (fn != NULL)
                elsewhere = TRUE;
        }
        if (!elsewhere)
            differs = FALSE;
    }
    return differs;
}

void musicSetTempo(fx32 speed);
void racerPlace(HubPlayer *player, fx32 x, fx32 y, fx32 z, s32 yaw);
void hudSend(s32 sign, s32 a, s32 b);
PlaceRecord *hubFindStart(void *level, s32 id);
void tajTokenSetTaken(Token *token, BOOL taken);
void tokenRaceNext(TokenChallenge *self);
void tajBodyToPlace(void *taj);
void tajEndChallenge(void *taj, BOOL won);

/* @implements ov1:020EF4F4 ds tajTokensUpdate
   gives the token to who is near enough and sets out the next one; ten end the challenge, and so does giving up */
void tajTokensUpdate(TokenChallenge *self)
{
    BOOL taken = FALSE;
    if (vecDistanceSquared(&self->player->pos, &self->token->pos) < 0x1CCD) {
        if (!self->token->taken) {
            taken = TRUE;
            self->playerTokens++;
            hudSend(0x20, taken, taken);
            if (self->playerTokens >= TOKENS_TO_WIN)
                objectSetState(self, tokenStateWon);
            soundPlaySimple(0xCE, 0x1000, 3, 0);
        }
    } else if (vecDistanceSquared(&self->taj->pos, &self->token->pos) < 0x1000 && !self->token->taken) {
        taken = TRUE;
        self->tajTokens++;
        hudSend(0x21, taken, taken);
        if (self->tajTokens >= 8)
            musicSetTempo(0x1333);
        if (self->tajTokens >= TOKENS_TO_WIN)
            objectSetState(self, tokenStateLost);
        soundPlaySimple(0x1B, 0xC00, 3, 0);
    }
    if (taken) {
        tajTokenSetTaken(self->token, TRUE);
        if (!tokenStateDiffers(self, &challengeStates[4], &tokenStateRace))
            tokenRaceNext(self);
    }
    if (self->givenUp) {
        objectKill(self->token);
        self->token = NULL;
        objectSetState(self, tokenStateGivenUp);
    }
}

/* @implements ov1:020EF664 ds tajTokensMarkWon */
void tajTokensMarkWon(TokenChallenge *self)
{
    progressSet(gameProgress, WON_TOKENS);
}

/* @implements ov1:020EF674 ds tajTokensRunEnd
   the player vanishes in sparks, both screens go dark, he stands beside Taj on the island and they light up again;
   TRUE when it is over */
BOOL tajTokensRunEnd(TokenChallenge *self, BOOL first)
{
    if (first) {
        objectListMakeOwn(gObjects, 0x5C, 4, self->taj->pos.x, self->taj->pos.y, self->taj->pos.z);
        objectKill(self->taj);
        self->taj = NULL;
    }
    if (self->frames > 0x3C && self->frames < 0x46) {
        s32 aside = randomBelow(0x4CD);
        s32 ahead = randomBelow(0x4CD);
        HubPlayer *player = self->player;
        objectListMakeOwn(gObjects, 0x119, 4, player->pos.x + aside - 0x266, player->pos.y + 0xCCD, player->pos.z + ahead - 0x266);
    }
    if (self->frames == 0x46) {
        sceneItemHide(&self->player->vtDrawn, TRUE);
        soundPlaySimple(0xD1, 0x1000, 3, 0);
    } else if (self->frames == 0x64) {
        self->light = 0;
        G2_SetBlendBrightness(0x1F, 0);
        G2S_SetBlendBrightness(0x1F, 0);
    } else if (self->frames > 0x64 && self->frames < 1000 && self->light > -0x10000) {
        self->light -= 0xB33;
        G2_ChangeBlendBrightness(self->light >> 12);
        G2S_ChangeBlendBrightness(self->light >> 12);
    } else if (self->frames < 1000 && self->light <= -0x10000) {
        PlaceRecord *place;
        HubPlayer *player;
        HubThing *taj;
        self->frames = 1000;
        self->clearAway();
        place = hubFindStart(gScene, 0x64);
        player = self->player;
        racerPlace(player, place->pos.x, place->pos.y, place->pos.z, -(place->own.mark.yaw & 0xFFFFF));
        sceneItemHide(&player->vtDrawn, FALSE);
        taj = (HubThing *) objectListFindKind(gObjects, 0x73);
        player = self->player;
        placedSetPos(taj, player->pos.x - 0x4000, player->pos.y, player->pos.z - 0x1000);
        tajBodyToPlace(taj);
        tajEndChallenge(taj, TRUE);
    } else if (self->frames > 1000) {
        self->light += 0xB33;
        G2_ChangeBlendBrightness(self->light >> 12);
        G2S_ChangeBlendBrightness(self->light >> 12);
        if (self->light >= 0) {
            G2_ChangeBlendBrightness(0);
            G2S_ChangeBlendBrightness(0);
            return TRUE;
        }
    }
    return FALSE;
}
}
