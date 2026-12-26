/* scratchcard.cpp: a turning card in the open world. Driving into it brings it in front of the camera, and on the lower screen
   lie three covered fields. The player picks one, scratches its cover off with the pen, can blow the crumbs away through the
   microphone, and gets 5, 10 or 20 coins, whatever lay under it. */
#include "ds.h"
#include "nitro.h"
#include "hubobjects.h"

#define CARDS 3
#define CARD_SIZE 0x20                          /* the points across a cover */
#define CARD_DONE 0xC8                          /* points free in the middle: the prize is won */
#define CRUMBS 30
#define FLYING_COINS 15
#define PAD_B 2

enum { PRIZE_5, PRIZE_10, PRIZE_20 };

struct Point { s32 x, y; };

struct ScratchCard : Drawn {
    Model model;                                /* 78 */
    Mtx43 matrix;                               /* 9C */
    u8 hidden;                                  /* CC */
    u32 lightData;                              /* D0 */
    Collider collider;                          /* D4 */
    Input input;                                /* 118 */
    s32 f128;
    fx32 time;                                  /* 12C: of the flight */
    Vec home;                                   /* 130 */
    fx32 spin;                                  /* 13C */
    Sprites sprites;                            /* 140 */
    Surface covers[CARDS];                      /* 14C */
    s32 chosen;                                 /* 224: -1 none */
    u8 coversMade;                              /* 228 */
    s32 prizes[CARDS];                          /* 22C */
    s32 coinsBefore;                            /* 238 */
    u16 turn;                                   /* 23C: the cover that is counted next */
    u16 rubbed[CARDS];                          /* 23E: points free */
    u16 rubbedTotal;                            /* 244 */
    u16 rubbedMiddle;                           /* 246 */
    Point crumbs[CRUMBS];                       /* 248 */
    Sprite *crumbSprite;                        /* 338 */
    u16 crumbCount, nextCrumb;                  /* 33C */
    s32 rubSound;                               /* 340 */
    s32 sound;                                  /* 344 */
    Sprite *coinSprite;                         /* 348 */
    Point coins[FLYING_COINS];                  /* 34C */
    u16 coinsMade, coinsFlying;                 /* 3C4 */
    u16 prizeCoins;                             /* 3C8 */
    u16 coinPause;                              /* 3CA: frames between two coins */
    u16 nextCoin;                               /* 3CC */
    s32 coinStepX, coinStepY;                   /* 3D0 */
    ObjectList things;                          /* 3D8 */
    Sign *back;                                 /* 410 */
    Sign *microphone;                           /* 414 */
    u8 marksProgress;                           /* 418 */

    void cornerButtonSlideIn();
    void cornerButtonSlideOut();
    void cornerSignSlideOut();
    void scratchCardChoose();
    void scratchCardCome();
    void scratchCardEnd();
    void scratchCardLeave();
    void scratchCardPay();
    void scratchCardScratch();
    void scratchCardTurn();
};

extern "C" {
extern u8 vtScratchCard[];
extern u8 vtScratchCardPart[];
/* The states a card is compared with or put into, and those of the signs it puts up, one constant for each place that
   names one. */
typedef void (ScratchCard::*ScratchCardState)();
ScratchCardState backThinkLeave2 = &ScratchCard::cornerButtonSlideOut;
ScratchCardState micSignThinkLeave2 = &ScratchCard::cornerSignSlideOut;
ScratchCardState scratchCardThinkTurn3 = &ScratchCard::scratchCardTurn;
ScratchCardState scratchCardThinkTurn2 = &ScratchCard::scratchCardTurn;
ScratchCardState scratchCardThinkLeave2 = &ScratchCard::scratchCardLeave;
ScratchCardState scratchCardThinkCome = &ScratchCard::scratchCardCome;
ScratchCardState scratchCardThinkChoose = &ScratchCard::scratchCardChoose;
ScratchCardState scratchCardThinkLeave = &ScratchCard::scratchCardLeave;
ScratchCardState scratchCardThinkScratch3 = &ScratchCard::scratchCardScratch;
ScratchCardState scratchCardThinkPay = &ScratchCard::scratchCardPay;
ScratchCardState scratchCardThinkEnd = &ScratchCard::scratchCardEnd;
ScratchCardState scratchCardThinkTurn = &ScratchCard::scratchCardTurn;
ScratchCardState scratchCardThinkScratch2 = &ScratchCard::scratchCardScratch;
ScratchCardState scratchCardThinkScratch = &ScratchCard::scratchCardScratch;
ScratchCardState backThinkEnter = &ScratchCard::cornerButtonSlideIn;
static inline ScratchCardState scratchCardState(ScratchCard *self) { return (ScratchCardState) self->think; }

s32 remainderS32(s32 a, s32 b);
u8 *spriteFileGet(s32 asset);

void scratchCardArm(ScratchCard *self);
void scratchCardMakeCovers(ScratchCard *self);
void scratchCardCount(ScratchCard *self);
void scratchCardRubSound(ScratchCard *self, s32 speed);
BOOL scratchCardStopSound(ScratchCard *self);
void scratchCardAddCrumb(ScratchCard *self, s32 x, s32 y);
void scratchCardBlowCrumbs(ScratchCard *self);
void scratchCardDrawCrumbs(ScratchCard *self);
void scratchCardAddCoin(ScratchCard *self, s32 x, s32 y);
void scratchCardMoveCoins(ScratchCard *self);
void scratchCardDrawCoins(ScratchCard *self);
BOOL scratchCardPenOn(s32 card, s32 x, s32 y);

/* @implements ov1:020EA048 ds scratchCardInit */
void scratchCardInit(ScratchCard *self)
{
    self->lightData = textureUse(0x3DF99785, 0);
    modelLoad(&self->model, 0x9FC);
    solidObjectSetBox(self, &self->pos, 0x1000, 0x2000, 0x1000);
    mapAdd(self, 0xBC9, 0x1283, 0, 1);
    scratchCardArm(self);
    self->crumbCount = 0;
    self->nextCrumb = 0;
    padAddUser(gPad, &self->input, 9);
    self->input.mask = 0;
    canvasSetSize(&self->covers[0], 0x40, 0x40, 0x20, 0x20);
    canvasSetSize(&self->covers[1], 0x40, 0x40, 0x20, 0x20);
    canvasSetSize(&self->covers[2], 0x40, 0x40, 0x20, 0x20);
    self->hidden = 0;
    self->coversMade = 0;
    objectSetState(self, (Think) scratchCardThinkTurn3);
}

/* @implements ov1:020EA11C ds scratchCardUpdate */
void scratchCardUpdate(ScratchCard *self)
{
    padReadUser(gPad, &self->input);
    objectListUpdate(&self->things, 0);
    (self->*self->think)();
    if (scratchCardState(self) != scratchCardThinkTurn2 && scratchCardState(self) != scratchCardThinkLeave2)
        DRIVER(gRacers)->stop();
    solidObjectSetBox(self, &self->pos, 0x1000, 0x2000, 0x1000);
}

/* @implements ov1:020EA204 ds scratchCardHit */
void scratchCardHit(ScratchCard *self)
{
    World *world = gScene;
    if (!world->busy) {
        world->busy = 1;
        self->collider.flags |= 1;
        objectSetState(self, (Think) scratchCardThinkCome);
    }
}

/* @implements ov1:020EA23C ds scratchCardArm
   lets it be driven into */
void scratchCardArm(ScratchCard *self)
{
    objectSetBody(self, &self->collider, 0xE, 0x1000);
    colliderSetKind(&self->collider, 4);
    self->collider.flags |= 2;
    colliderListAdd(gColliders, &self->collider);
    self->collider.flags &= ~1;
}

/* @implements ov1:020EA288 ds scratchCardDraw
   the last two calls get a second state that was never set up, as in the original */
void scratchCardDraw(ScratchCard *self, u8 *view)
{
    GroundShadow shadow;
    DrawState state;
    LightState light;
    DrawState second;

    if (!self->hidden) {
        drawListBegin(&state);
        textureGetState(self->lightData, &light);
        shadow.max = 8;
        shadowDraw(gGround->mesh, &shadow, 0, &self->pos, 0x14CD, &light, &state, 0, 0);
        modelBegin(&self->model, view + 0xC, &self->matrix, &state);
        drawListEnd(&state);
        if (self->polygon == -1) {
            keptListBegin(self->model.listSize, &self->polygon, &second);
            modelFinish(&self->model, &second);
            keptListEnd(self->polygon, &second);
        }
        keptListDraw(self->polygon);
    }
}

/* @implements ov1:020EA330 ds scratchCardDestroy */
ScratchCard *scratchCardDestroy(ScratchCard *self)
{
    *(void **) self = vtScratchCard;
    self->vt2 = vtScratchCardPart;
    padRemoveUser(gPad, &self->input);
    if (self->coversMade == 1) {
        canvasRelease(&self->covers[0]);
        canvasRelease(&self->covers[1]);
        canvasRelease(&self->covers[2]);
        self->coversMade = 0;
    }
    spriteListRemoveAll(&self->sprites, 1);
    objectListEmpty(&self->things);
    modelDestroy(&self->model);
    mapRemove(self);
    objectListDestroy(&self->things);
    __cxa_vec_cleanup(self->covers, CARDS, sizeof(Surface), canvasDestroy);
    spriteListDestroy(&self->sprites);
    solidObjectDestroy2(self);
    return self;
}

/* @implements ov1:020EA3D8 ds scratchCardDelete */
ScratchCard *scratchCardDelete(ScratchCard *self)
{
    *(void **) self = vtScratchCard;
    self->vt2 = vtScratchCardPart;
    padRemoveUser(gPad, &self->input);
    if (self->coversMade == 1) {
        canvasRelease(&self->covers[0]);
        canvasRelease(&self->covers[1]);
        canvasRelease(&self->covers[2]);
        self->coversMade = 0;
    }
    spriteListRemoveAll(&self->sprites, 1);
    objectListEmpty(&self->things);
    modelDestroy(&self->model);
    mapRemove(self);
    objectListDestroy(&self->things);
    __cxa_vec_cleanup(self->covers, CARDS, sizeof(Surface), canvasDestroy);
    spriteListDestroy(&self->sprites);
    solidObjectDestroy2(self);
    objectFree(self);
    return self;
}

/* @implements ov1:020EA488 ds scratchCardTurn
   waits for the player; it glitters every 32 frames */
void scratchCardTurn(ScratchCard *self)
{
    if (objectIsNewState(self))
        self->spin = 0x1000;
    self->rot.y += self->spin;
    if (!(gFrame & 0x1F))
        objectListMakeOwn(gObjects, 0x38, 4, self->pos.x, self->pos.y, self->pos.z);
    placedGetMtx(self, &self->matrix);
}

/* @implements ov1:020EA4E4 ds scratchCardCome
   to the front of the camera, turning faster; there it slows down; then up to the camera with its face to the player */
void scratchCardCome(ScratchCard *self)
{
    Vec ahead, front, close;

    if (objectIsNewState(self)) {
        self->input.mask = 0x2FFF;
        soundPlaySimple(0x23, FX_ONE, 3, 0);
        colliderListTake(gColliders, &self->collider);
        self->time = 0;
        self->home.x = self->pos.x;
        self->home.y = self->pos.y;
        self->home.z = self->pos.z;
        self->sound = soundPlaySimple(0xC6, FX_ONE, 3, 0);
    }
    Vec *cameraRot = &gCameras->rot;
    ahead.x = FX_MulFunc(-0x5000, fxSin(cameraRot->y));
    ahead.y = 0;
    ahead.z = FX_MulFunc(-0x5000, fxCos(cameraRot->y));
    VEC_Add(&ahead, &gCameras->pos, &front);
    if (self->time < 0x19A) {
        fx32 t = FX_MulFunc(self->time, 0xA000);
        vecLerp(&self->home, &front, &self->pos, t);
        self->spin = fxLerp(0x1000, 0x14000, t);
    } else if (self->time < 0x99A) {
        fx32 t = FX_MulFunc(self->time - 0x19A, 0x2000);
        self->pos.x = front.x;
        self->pos.y = front.y;
        self->pos.z = front.z;
        self->spin = fxLerp(0x14000, 0x1000, t);
        soundSetPitch(self->sound, fxLerp(0, -0x2000, t));
        soundSetTempo(self->sound, self->spin >> 4);
    } else {
        fx32 t = FX_MulFunc(self->time - 0x99A, 0x2800);
        VEC_MultAdd(0x3AE, &ahead, &gCameras->pos, &close);
        vecLerp(&front, &close, &self->pos, t);
        self->rot.y = fxLerp(self->rot.y, fxWrap(cameraRot->y + 0x80000, 0, 0x100000), t);
        self->spin = 0;
        if (self->sound) {
            soundStop(self->sound);
            self->sound = 0;
        }
    }
    self->rot.y = fxWrap(self->rot.y + self->spin, 0, 0x100000);
    self->time += 0x14;
    if (self->time > FX_ONE) {
        self->time = FX_ONE;
        objectSetState(self, (Think) scratchCardThinkChoose);
    }
    placedGetMtx(self, &self->matrix);
}

/* @implements ov1:020EA6E4 ds scratchCardChoose
   deals the three prizes at random, each of another worth, and waits for the pen */
void scratchCardChoose(ScratchCard *self)
{
    s32 x, y;

    if (objectIsNewState(self)) {
        Sprite *title = spriteListAddAt(&self->sprites, 0x9F3, 0x9F6, 0xF, 0x17, 0);
        spriteListSetOrder(&self->sprites, title, 0x83, objGetPriority());
        self->prizes[0] = randomBelow(&gRandom, 3);
        self->prizes[1] = fxWrap(self->prizes[0] + randomBelow(&gRandom, 2) + 1, 0, 2);
        s32 next = fxWrap(self->prizes[0] + 1, 0, 2);
        if (self->prizes[1] == next)
            self->prizes[2] = fxWrap(self->prizes[0] + 2, 0, 2);
        else
            self->prizes[2] = fxWrap(self->prizes[0] + 1, 0, 2);
        for (s32 i = 0; i < CARDS; i++) {
            s32 left;
            switch (i) {
            case 0:
                left = 0x18;
                break;
            case 1:
                left = 0x5D;
                break;
            case 2:
                left = 0xA2;
                break;
            }
            switch (self->prizes[i]) {
            case PRIZE_5: {
                Sprite *prize = spriteListAddAt(&self->sprites, 0xB66, 0xB69, left, 0x61, 0);
                spriteListSetOrder(&self->sprites, prize, 0x82, objGetPriority());
                break;
            }
            case PRIZE_10: {
                Sprite *prize = spriteListAddAt(&self->sprites, 0xB67, 0xB69, left, 0x61, 0);
                spriteListSetOrder(&self->sprites, prize, 0x82, objGetPriority());
                break;
            }
            case PRIZE_20: {
                Sprite *prize = spriteListAddAt(&self->sprites, 0xB68, 0xB69, left, 0x61, 0);
                spriteListSetOrder(&self->sprites, prize, 0x82, objGetPriority());
                break;
            }
            }
        }
        self->back = (Sign *) objectListMakeOwn(&self->things, 0xEF, 1, 0, 0, 0);
        scratchCardMakeCovers(self);
        u8 *picture = spriteFileGet(0x9F4) + 0xC;
        u8 *pixels = picture + *(u16 *) (picture + 4);
        for (s32 i = 0; i < CARDS; i++) {
            canvasLoadPixels(&self->covers[i], pixels, 0x200);
            canvasUpdate(&self->covers[i]);
        }
        self->hidden = 1;
        self->chosen = -1;
    }
    if (self->back->pressed || (self->input.pressed & PAD_B)) {
        soundPlaySimple(0x1B, FX_ONE, 3, 0);
        objectSetState(self->back, (Think) backThinkLeave2);
        objectSetState(self, (Think) scratchCardThinkLeave);
    }
    touchGetPlace(&x, &y);
    for (s32 i = 0; i < CARDS; i++) {
        self->covers[i].colour = 0;
        canvasDrawTwice(&self->covers[i], x, y, 7);
    }
    if (touchIsDown()) {
        for (s32 i = 0; i < CARDS; i++) {
            if (scratchCardPenOn(i, x, y))
                self->chosen = i;
        }
        if (self->chosen != -1) {
            canvasUpdate(&self->covers[self->chosen]);
            objectSetState(self->back, (Think) backThinkLeave2);
            objectSetState(self, (Think) scratchCardThinkScratch3);
        }
    }
    spriteListDraw(&self->sprites);
}

/* @implements ov1:020EA9D8 ds scratchCardScratch */
void scratchCardScratch(ScratchCard *self)
{
    s32 x, y, dx, dy, crumbX, crumbY;

    if (objectIsNewState(self)) {
        self->microphone = (Sign *) objectListMakeOwn(&self->things, 0xF1, 1, 0, 0, 0);
        self->turn = 0;
        self->rubbed[0] = 0;
        self->rubbed[1] = 0;
        self->rubbed[2] = 0;
        self->rubbedTotal = 0;
        self->rubbedMiddle = 0;
    }
    touchGetPlace(&x, &y);
    self->covers[self->chosen].colour = 0;
    canvasDrawTwice(&self->covers[self->chosen], x, y, 7);
    if (touchIsDown()) {
        canvasUpdate(&self->covers[self->chosen]);
        if (scratchCardPenOn(self->chosen, x, y)) {
            touchGetMove(&dx, &dy);
            scratchCardRubSound(self, dx * dx + dy * dy);
        } else {
            scratchCardRubSound(self, 0);
        }
    } else {
        scratchCardRubSound(self, 0);
    }
    s32 before = self->rubbedTotal;
    scratchCardCount(self);
    if (self->rubbedMiddle > CARD_DONE) {
        soundPlaySimple(0x1A, FX_ONE, 3, 0);
        objectSetState(self->back, (Think) backThinkEnter);
        objectSetState(self, (Think) scratchCardThinkPay);
    }
    if (self->rubbedTotal - before >= 1) {
        touchGetPlace(&crumbX, &crumbY);
        scratchCardAddCrumb(self, crumbX, crumbY);
    }
    scratchCardBlowCrumbs(self);
    scratchCardDrawCrumbs(self);
    spriteListDraw(&self->sprites);
}

/* @implements ov1:020EAB34 ds scratchCardPay
   the coins fly from the card to the number at the top of the screen; the covers can still be scratched. The coins are added to
   the saved progress when the player leaves. */
void scratchCardPay(ScratchCard *self)
{
    s32 x, y, dx, dy, crumbX, crumbY;

    if (objectIsNewState(self)) {
        Vec way;

        self->coinsMade = 0;
        self->coinSprite = NULL;
        self->coinsFlying = 0;
        self->nextCoin = 0;
        way.z = 0;
        switch (self->chosen) {
        case 0:
            way.x = -0x2E000;
            way.y = -0xA9000;
            break;
        case 1:
            way.x = -0x73000;
            way.y = -0xA9000;
            break;
        case 2:
            way.x = -0xB8000;
            way.y = -0xA9000;
            break;
        }
        switch (self->prizes[self->chosen]) {
        case PRIZE_5:
            self->prizeCoins = 5;
            self->coinPause = 6;
            break;
        case PRIZE_10:
            self->prizeCoins = 10;
            self->coinPause = 4;
            break;
        case PRIZE_20:
            self->prizeCoins = 20;
            self->coinPause = 2;
            break;
        }
        self->coinsBefore = progressGetCoins(gameProgress);
        VEC_Normalize(&way, &way);
        vecScale(0xE000, &way, &way);
        self->coinStepX = way.x >> 12;
        self->coinStepY = way.y >> 12;
        self->sound = soundPlaySimple(0xC9, FX_ONE, 3, 0);
    }
    if (self->coinsMade < self->prizeCoins && remainderS32(gFrame, self->coinPause) == 0) {
        switch (self->chosen) {
        case 0:
            scratchCardAddCoin(self, 0x38, 0x81);
            break;
        case 1:
            scratchCardAddCoin(self, 0x7D, 0x81);
            break;
        case 2:
            scratchCardAddCoin(self, 0xC2, 0x81);
            break;
        }
    }
    scratchCardMoveCoins(self);
    touchGetPlace(&x, &y);
    for (s32 i = 0; i < CARDS; i++) {
        self->covers[i].colour = 0;
        canvasDrawTwice(&self->covers[i], x, y, 7);
        canvasUpdate(&self->covers[i]);
    }
    if (touchIsDown()) {
        if (scratchCardPenOn(0, x, y) || scratchCardPenOn(1, x, y) || scratchCardPenOn(2, x, y)) {
            touchGetMove(&dx, &dy);
            scratchCardRubSound(self, dx * dx + dy * dy);
        } else {
            scratchCardRubSound(self, 0);
        }
    } else {
        scratchCardRubSound(self, 0);
    }
    s32 before = self->rubbedTotal;
    scratchCardCount(self);
    if (self->rubbedTotal - before >= 1) {
        touchGetPlace(&crumbX, &crumbY);
        scratchCardAddCrumb(self, crumbX, crumbY);
    }
    scratchCardBlowCrumbs(self);
    if (self->back->pressed || (self->input.pressed & PAD_B)) {
        scratchCardStopSound(self);
        if (self->sound) {
            soundStop(self->sound);
            self->sound = 0;
            soundPlaySimple(0xCA, FX_ONE, 3, 0);
        }
        objectSetState(self->back, (Think) backThinkLeave2);
        objectSetState(self->microphone, (Think) micSignThinkLeave2);
        if (self->coinsBefore + self->prizeCoins != progressGetCoins(gameProgress)) {
            if (self->marksProgress)
                progressSetInAdventure(gameProgress, 0x10);
            progressSetCoins(gameProgress, self->coinsBefore + self->prizeCoins);
            hudSend(0xB, 0, progressGetCoins(gameProgress));
            saveGame();
        }
        gScene->busy = 0;
        objectSetState(self, (Think) scratchCardThinkEnd);
    }
    scratchCardDrawCoins(self);
    scratchCardDrawCrumbs(self);
    spriteListDraw(&self->sprites);
}

/* @implements ov1:020EAE48 ds scratchCardLeave
   back to its place without a prize */
void scratchCardLeave(ScratchCard *self)
{
    if (objectIsNewState(self)) {
        scratchCardStopSound(self);
        canvasRelease(&self->covers[0]);
        canvasRelease(&self->covers[1]);
        canvasRelease(&self->covers[2]);
        self->coversMade = 0;
        spriteListRemoveAll(&self->sprites, 1);
        self->time = 0;
        self->input.mask = 0;
        gScene->busy = 0;
        if (self->back->gone)
            objectKill(self->back);
        if (self->microphone && self->microphone->pressed)
            objectKill(self->microphone);
        self->hidden = 0;
    }
    vecLerp(&self->pos, &self->home, &self->pos, 0xCD);
    self->time += 0x29;
    if (self->time > FX_ONE) {
        self->pos.x = self->home.x;
        self->pos.y = self->home.y;
        self->pos.z = self->home.z;
        scratchCardArm(self);
        objectSetState(self, (Think) scratchCardThinkTurn);
    }
    placedGetMtx(self, &self->matrix);
}

/* @implements ov1:020EAF38 ds scratchCardEnd */
void scratchCardEnd(ScratchCard *self)
{
    scratchCardStopSound(self);
    objectKill(self);
}

/* @implements ov1:020EAF48 ds scratchCardMakeCovers */
void scratchCardMakeCovers(ScratchCard *self)
{
    if (!self->coversMade) {
        canvasShowAt(&self->covers[0], 0x18, 0x61, 0, &self->sprites, 0x9F7, 1);
        canvasShowAt(&self->covers[1], 0x5D, 0x61, 0, &self->sprites, 0x9F7, 1);
        canvasShowAt(&self->covers[2], 0xA2, 0x61, 0, &self->sprites, 0x9F7, 1);
        for (s32 i = 0; i < CARDS; i++) {
            self->covers[i].colour = 0;
            self->covers[i].colour2 = 0;
            self->covers[i].brush = 0;
        }
    }
    self->coversMade = 1;
}

/* Counts round from 0 to limit - 1. */
u16 countRound(u16 *counter, s32 limit);

/* @implements ov1:020EAFE0 ds scratchCardCount
   counts the free points of one cover: of the chosen one, or later of a different one in each frame */
void scratchCardCount(ScratchCard *self)
{
    s32 card;

    self->rubbedMiddle = 0;
    if (!(scratchCardState(self) != scratchCardThinkScratch2)) {
        card = self->chosen;
    } else {
        countRound(&self->turn, CARDS);
        card = self->turn;
    }
    u16 *rubbed = self->rubbed;
    rubbed[card] = 0;
    for (s32 x = 0; x < CARD_SIZE; x++) {
        for (s32 y = 0; y < CARD_SIZE; y++) {
            if (canvasGet(&self->covers[card], x, y) == 0) {
                BOOL middle = scratchCardState(self) == scratchCardThinkScratch && x >= 6 && x <= 26 && y >= 6 && y <= 26;
                if (middle)
                    self->rubbedMiddle++;
                rubbed[card]++;
            }
        }
    }
    self->rubbedTotal = self->rubbed[0] + self->rubbed[1] + self->rubbed[2];
}

/* @implements ov1:020EB134 ds countRound */
u16 countRound(u16 *counter, s32 limit)
{
    (*counter)++;
    if (*counter >= limit)
        *counter = 0;
    return *counter;
}

/* @implements ov1:020EB148 ds scratchCardRubSound */
void scratchCardRubSound(ScratchCard *self, s32 speed)
{
    if (self->rubSound == 0 || !soundIsPlaying(self->rubSound))
        self->rubSound = soundPlaySimple(0x17, FX_ONE, 3, 0);
    soundSetPitch(self->rubSound, fxClamp((speed << 5) - 0x1000, -0x1000, 0x1FF00));
    soundSetVolume(self->rubSound, FX_MulFunc(fxClamp(speed << 10 >> 12, 0, 0x7F) << 12, 0x20));
}

/* @implements ov1:020EB1BC ds scratchCardStopSound */
BOOL scratchCardStopSound(ScratchCard *self)
{
    if (self->rubSound && soundIsPlaying(self->rubSound)) {
        soundStop(self->rubSound);
        self->rubSound = 0;
        return TRUE;
    }
    return FALSE;
}

/* @implements ov1:020EB1EC ds scratchCardWind
   how high the highest note is that the microphone hears: blowing has many high ones */
fx32 scratchCardWind(ScratchCard *self)
{
    u32 *levels = NULL;
    s32 count = 0;
    s32 highest = 0;

    soundMicGetHistogram(&levels, &count);
    if (levels) {
        for (s32 i = 0; i < count; i++) {
            if (levels[i])
                highest = i;
        }
    }
    highest -= 0x3C;
    if (highest > 0)
        return highest << 12;
    return 0;
}

/* @implements ov1:020EB230 ds scratchCardAddCrumb
   the oldest one goes when there are 30 */
void scratchCardAddCrumb(ScratchCard *self, s32 x, s32 y)
{
    s32 i = self->crumbCount;
    if (i < sizeof(self->crumbs) / sizeof(self->crumbs[0])) {
        if (i == 0 && self->crumbSprite == NULL)
            self->crumbSprite = spriteListAddAt(&self->sprites, 0x9F5, 0x9F7, x, y, 0);
        self->crumbCount++;
    } else {
        i = self->nextCrumb;
        self->nextCrumb = i + 1;
        if (self->nextCrumb >= CRUMBS)
            self->nextCrumb -= CRUMBS;
    }
    self->crumbs[i].x = x;
    self->crumbs[i].y = y;
}

/* @implements ov1:020EB2A8 ds scratchCardBlowCrumbs
   the wind of the microphone comes from below the lower screen */
void scratchCardBlowCrumbs(ScratchCard *self)
{
    Vec way = { 0, 0, 0 };
    fx32 wind = FX_MulFunc(scratchCardWind(self), 0xCD);
    for (s32 i = 0; i < self->crumbCount; i++) {
        if (wind) {
            way.x = (self->crumbs[i].x - 0x80) << 12;
            way.y = (self->crumbs[i].y - 0xFA) << 12;
            way.z = 0;
            VEC_Normalize(&way, &way);
            vecScale(wind, &way, &way);
            self->crumbs[i].x += way.x >> 12;
            self->crumbs[i].y += way.y >> 12;
        }
    }
    if (self->crumbCount)
        spriteMoveTo(self->crumbSprite, self->crumbs[0].x, self->crumbs[0].y);
}

/* @implements ov1:020EB358 ds scratchCardDrawCrumbs
   the first one is the sprite itself, the others are copies of it */
void scratchCardDrawCrumbs(ScratchCard *self)
{
    if (self->crumbCount > 1) {
        for (s32 i = 1; i < self->crumbCount; i++)
            spriteDrawAt(self->crumbSprite, self->crumbs[i].x, self->crumbs[i].y, 0);
    }
}

/* @implements ov1:020EB398 ds scratchCardAddCoin */
void scratchCardAddCoin(ScratchCard *self, s32 x, s32 y)
{
    s32 i = self->coinsFlying;
    if (i < sizeof(self->coins) / sizeof(self->coins[0])) {
        if (i == 0 && self->coinSprite == NULL) {
            self->coinSprite = spriteListAddAt(&self->sprites, 0x744, 0x745, x, y, 0);
            spritePlay(self->coinSprite, 0x2000);
            s32 screen = objGetPriority();
            spriteListSetOrder(&self->sprites, self->coinSprite, 0x80, screen);
        }
        self->coinsFlying++;
    } else {
        i = self->nextCoin;
        self->nextCoin = i + 1;
        if (self->nextCoin >= FLYING_COINS)
            self->nextCoin -= FLYING_COINS;
    }
    self->coins[i].x = x;
    self->coins[i].y = y;
    self->coinsMade++;
}

/* @implements ov1:020EB43C ds scratchCardMoveCoins
   a coin that has left the screen at the top is taken out of the list */
void scratchCardMoveCoins(ScratchCard *self)
{
    s32 landed[3];
    s32 landedCount = 0;

    for (s32 i = 0; i < self->coinsFlying; i++) {
        self->coins[i].x += self->coinStepX;
        self->coins[i].y += self->coinStepY;
        if (self->coins[i].y < 0) {
            s32 coins = progressGetCoins(gameProgress);
            hudSend(0xB, 0, self->coinsMade + coins);
            hudSend(0xB, 3, 0);
            landed[landedCount] = i;
            landedCount++;
        }
    }
    if (landedCount > 0) {
        s32 next = 0;
        s32 skipped = 0;
        for (s32 i = landed[0]; i < self->coinsFlying - landedCount; i++) {
            while (next < landedCount && i + skipped == landed[next]) {
                skipped++;
                next++;
            }
            self->coins[i].x = self->coins[i + skipped].x;
            self->coins[i].y = self->coins[i + skipped].y;
        }
        self->coinsFlying -= landedCount;
        if (self->nextCoin >= self->coinsMade)
            self->nextCoin = 0;
    }
    if (self->coinsFlying)
        spriteMoveTo(self->coinSprite, self->coins[0].x, self->coins[0].y);
    if (self->coinsMade >= self->prizeCoins && self->coinsFlying == 0 && self->coinSprite) {
        self->coinSprite->destroy();
        self->coinSprite = NULL;
        soundStop(self->sound);
        self->sound = 0;
        soundPlaySimple(0xCA, FX_ONE, 3, 0);
    }
}

/* @implements ov1:020EB5C8 ds scratchCardDrawCoins */
void scratchCardDrawCoins(ScratchCard *self)
{
    if (self->coinSprite && self->coinsFlying) {
        for (s32 i = 1; i < self->coinsFlying; i++)
            spriteDrawAt(self->coinSprite, self->coins[i].x, self->coins[i].y, 0);
    }
}

/* @implements ov1:020EB614 ds scratchCardPenOn */
BOOL scratchCardPenOn(s32 card, s32 x, s32 y)
{
    switch (card) {
    case 0:
        if (y > 0x61 && y < 0xA1 && x > 0x18 && x < 0x58)
            return TRUE;
        break;
    case 1:
        if (y > 0x61 && y < 0xA1 && x > 0x5D && x < 0x9D)
            return TRUE;
        break;
    case 2:
        if (y > 0x61 && y < 0xA1 && x > 0xA2 && x < 0xE2)
            return TRUE;
        break;
    }
    return FALSE;
}

/* @implements ov1:020EB664 ds scratchCardPartDraw
   from the part at 0x48 to the whole: the compiler's step */
asm void scratchCardPartDraw(void)
{
    push {r2}
    ldr r2, =0xFFFFFFB8
    add r0, r2, r0
    pop {r2}
    mov r12, r2
    ldr r2, =scratchCardDraw
    push {r2}
    mov r2, r12
    pop {pc}
}
}
