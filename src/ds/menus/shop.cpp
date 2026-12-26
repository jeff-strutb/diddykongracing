/* shop.cpp: the shop of the main menu: a list of 22 things to be bought with coins, which rolls under the pen or
   follows the cursor, and the question before each purchase. The ware that costs nothing and is no flag of the saved
   game, number 21, starts something instead of being bought. */
#include "ds.h"
#include "nitro.h"
#include "menuparts.h"

#define SHOP_ITEMS 22
#define SHOP_ICONS 5
#define ROW_HEIGHT 40
#define ITEM_NO_FLAG -1
#define PRICE_X 208
#define YES_X 0x46
#define NO_X 0xBA
#define ANSWER_Y 0x8D

typedef struct {
    s32 icon;
    s16 name;                                   /* 4: message */
    s16 text;                                   /* 6: message that explains it */
    u16 price;                                  /* 8 */
    u8 secret;                                  /* A: without a name until it can be bought */
    u8 pad0B;
    s32 flag;                                   /* C: what it sets in the saved game */
} ShopItem;
typedef struct { s16 cell, palette; } ShopIcon;
typedef struct { u8 game; u8 common; } SaveWanted;     /* files to be written when the card is free */

/* The part of the screen the pen rolls. */
struct Scroller : Actor {
    u8 pad48[0x14];
    fx32 speed;                                 /* 5C */
};

struct Shop : Actor {
    KeyListener keys;                           /* 48 */
    u8 pad58[4];
    KeyRepeat up;                               /* 5C */
    KeyRepeat down;                             /* 6C */
    Scroller *scroller;                         /* 7C */
    Sprite *names[SHOP_ITEMS];                  /* 80 */
    Sprite *prices[SHOP_ITEMS];                 /* D8 */
    Sprite *icons[SHOP_ICONS];                  /* 130 */
    Sprite *tick;                               /* 144: on what is owned */
    Sprite *cursorCorner;                       /* 148 */
    Sprite *yesText;                            /* 14C */
    Sprite *noText;                             /* 150 */
    Sprite *yesButton;                          /* 154 */
    Sprite *noButton;                           /* 158 */
    Sprite *question;                           /* 15C */
    Sprite *itemName;                           /* 160 */
    Sprite *coin;                               /* 164 */
    Sprite *arrows[2];                          /* 168 */
    u8 closed;                                  /* 170 */
    u8 pad171[3];
    s32 oldBackground;                          /* 174 */
    s32 scroll;                                 /* 178: height of the first row */
    u8 followCursor;                            /* 17C */
    u8 cursor;                                  /* 17D */
    u8 items[SHOP_ITEMS];                       /* 17E */
    u8 count;                                   /* 194 */
    u8 pad195[3];
    s32 cursorShown;                            /* 198 */
    s32 choice;                                 /* 19C: 0 yes, 1 no, -1 none yet */
    u8 startsTrial;                             /* 1A0 */
    u8 pad1A1[3];
    s32 sound;                                  /* 1A4 */
    s32 message;                                /* 1A8: what the shopkeeper says */

    void shopStateOpening();
    void shopStateChoosing();
    void shopStateAsking();
    void shopStateLeaving();
};

extern "C" {
extern u8 vtShop[];                        /* of the shop */
/* The states the shop is compared with or put into, one constant for each place that names one. The order is the one that
   lays them out as in the game. */
typedef void (Shop::*ShopState)();
static inline ShopState shopState(Shop *self) { return (ShopState) self->state; }
extern const ShopState shopStateIsAsking, shopToChoosing1, shopToAsking, shopStateIsChoosing, shopToOpening, shopToLeaving,
    shopToChoosing2;
const ShopState shopToLeaving = &Shop::shopStateLeaving;
const ShopState shopToOpening = &Shop::shopStateOpening;
const ShopState shopStateIsChoosing = &Shop::shopStateChoosing;
const ShopState shopToAsking = &Shop::shopStateAsking;
const ShopState shopToChoosing1 = &Shop::shopStateChoosing;
const ShopState shopStateIsAsking = &Shop::shopStateAsking;
const ShopState shopToChoosing2 = &Shop::shopStateChoosing;
extern const ShopIcon shopIcons[SHOP_ICONS];
extern const ShopItem shopItems[SHOP_ITEMS];
extern u8 gameProgress[];                         /* the saved game */
extern SaveWanted shopSaveWanted;
extern s32 gameKind;                            /* 2: adventure two */

void gameSetNextScene(s32 what);
s32 progressSpendCoins(void *save, s32 coins);
s32 progressGetCoins(void *save);
s32 progressCountTtAmulet(void *save);
s32 progressHas(void *save, s32 flag);
s32 progressMayChoose(void *save);
void progressUnlock(void *save, s32 flag);
s32 progressIsUnlocked(void *save, s32 flag);
s32 progressIsComplete(void *save);
s32 saveIsBusy(void);
void saveGame(void);
void saveCommon(void);
s32 plateFrameForWidth(s32 width, s32 a);
void hudSend(s32 kind, s32 what, s32 value);
void wishShopNumberText(u16 *text, s32 price, s32 owned);

void shopLeave(Shop *self);
void shopStartTrial(Shop *self);
void shopMakeList(Shop *self);
void shopDrawList(Shop *self);
s32 shopIsForSale(s32 item);
s32 shopIsOwned(s32 item);
void shopChoose(Shop *self);
void shopRemoveList(Shop *self);
void shopRemoveQuestion(Shop *self);

/* @implements main:02052668 ds shopDestroy */
Shop *shopDestroy(Shop *self)
{
    *(void **) self = vtShop;
    shopRemoveQuestion(self);
    shopRemoveList(self);
    padRemoveUser(&gPad, &self->keys);
    objectDestroy2(self);
    return self;
}

/* @implements main:02052698 ds shopDelete */
Shop *shopDelete(Shop *self)
{
    *(void **) self = vtShop;
    shopRemoveQuestion(self);
    shopRemoveList(self);
    padRemoveUser(&gPad, &self->keys);
    objectDestroy2(self);
    objectFree(self);
    return self;
}

/* @implements main:020526CC ds shopStart */
void shopStart(Shop *self)
{
    s32 i;
    for (i = 0; i < SHOP_ITEMS; i++) {
        self->names[i] = NULL;
        self->prices[i] = NULL;
    }
    for (i = 0; i < SHOP_ICONS; i++)
        self->icons[i] = spriteListAddAt(gSprites, shopIcons[i].cell, shopIcons[i].palette, 0x10E, 0xD2, 1);
    self->tick = spriteListAddAt(gSprites, 0x1361, 0x1362, 0x10E, 0xD2, 1);
    padAddUser(&gPad, &self->keys, 7);
    self->keys.mask = KEY_DOWN | KEY_UP | KEY_LEFT | KEY_RIGHT | KEY_A;
    keyRepeatSet(&self->up, 16, 8);
    keyRepeatSet(&self->down, 16, 8);
    shopSaveWanted.game = 0;
    shopSaveWanted.common = 0;
    hudSend(11, 0, progressGetCoins(gameProgress));
    self->message = 0x59E;
    self->scroll = ROW_HEIGHT;
    self->closed = 0;
    self->followCursor = 0;
    self->coin = NULL;
    objectSetState(self, (ActorState) shopToOpening);
}

/* @implements main:020527D0 ds shopUpdate
   runs the state, and writes what was bought to the card as soon as that is free */
void shopUpdate(Shop *self)
{
    (self->*self->state)();
    if (shopSaveWanted.game && !saveIsBusy()) {
        shopSaveWanted.game = 0;
        saveGame();
    }
    if (shopSaveWanted.common && !saveIsBusy()) {
        shopSaveWanted.common = 0;
        saveCommon();
    }
}

/* @implements main:02052828 ds shopTouchList
   the pen puts the cursor on a row, and a second time chooses it */
void shopTouchList(Shop *self)
{
    s32 x, y;
    touchGetPlace(&x, &y);
    for (s32 i = 0; i < self->count; i++) {
        if (self->names[i] != NULL && isNearMiddle(x, y, 0x71, self->scroll + i * ROW_HEIGHT, 100, 12)) {
            if (self->cursor != i)
                self->cursor = i;
            else
                shopChoose(self);
        }
    }
}

/* @implements main:0205289C ds shopGoBack
   from the list out of the shop, from the question back to the list */
void shopGoBack(Shop *self)
{
    if (shopState(self) == shopStateIsChoosing) {
        soundMenuBack();
        shopLeave(self);
        return;
    }
    if (shopState(self) == shopStateIsAsking) {
        self->keys.mask &= ~KEY_B;
        shopRemoveQuestion(self);
        shopMakeList(self);
        self->message = 0x59E;
        objectSetState(self, (ActorState) shopToChoosing2);
    }
}

/* @implements main:02052968 ds shopLeave */
void shopLeave(Shop *self)
{
    objectSetState(self, (ActorState) shopToLeaving);
}

/* @implements main:02052978 ds shopStartTrial */
void shopStartTrial(Shop *self)
{
    self->startsTrial = 1;
    shopLeave(self);
}

/* @implements main:02052988 ds shopMakeList */
void shopMakeList(Shop *self)
{
    self->scroller = (Scroller *) objectListMakeOwn(gObjects, 0xF6, 1, 0, 0, 0);
    self->cursorCorner = spriteListAddAt(gSprites, 0x786, 0x788, 13, self->scroll - 10, 1);
    self->coin = spriteListAddAt(gSprites, 0x74E, 0x79E, -48, -48, 1);
    self->count = 0;
    for (s32 i = 0; i < SHOP_ITEMS; i++) {
        self->items[self->count] = i;
        self->count++;
    }
    shopDrawList(self);
}

/* @implements main:02052A20 ds shopDrawList
   makes the names and prices of the rows that can be seen, removes the others, and puts everything in its place */
void shopDrawList(Shop *self)
{
    u16 priceText[16];
    for (s32 i = 0; i < self->count; i++) {
        s32 kind = self->items[i];
        Sprite *name, *price;
        const ShopItem *item = &shopItems[kind];
        s32 y = self->scroll + i * ROW_HEIGHT;
        if (y > -8 && y < 200) {
            name = self->names[i];
            if (name == NULL) {
                const u16 *text;
                if (shopItems[kind].secret && !shopIsForSale(kind) && !shopIsOwned(kind))
                    text = textGet(0x125B, 0);
                else
                    text = textGet(shopItems[kind].name, 0);
                name = spriteListAddTextAt(gSprites, text, 2, 50, y, 1);
                name->finish();
                spriteSetPriority(name, 0);
                self->names[i] = name;
                if (!item->secret || shopIsForSale(kind))
                    wishShopNumberText(priceText, item->price, shopIsOwned(kind));
                else
                    priceText[0] = 0;
                if (priceText[0] != 0) {
                    price = spriteListAddTextAt(gSprites, priceText, 0, PRICE_X, y, 1);
                    spriteSetPriority(price, 0);
                    price->finish();
                    self->prices[i] = price;
                } else {
                    self->prices[i] = NULL;
                    price = NULL;
                }
            } else {
                price = self->prices[i];
            }
            name->moveTo(name->x & ~0xFFF, (y - (name->height >> 1)) << 12);
            if (price != NULL) {
                price->moveTo((PRICE_X - price->width) << 12, (y + (name->height >> 1)) << 12);
                spriteDrawAt(self->coin, (price->x >> 12) - 10, (price->y >> 12) + 3, 0);
            }
            spriteDrawAt(self->icons[item->icon], 28, y + 4, 0);
            if (shopIsForSale(kind) && shopIsOwned(kind))
                spriteDrawAt(self->tick, 204, y + 11, 0);
        } else {
            SPRITE_DROP(self->names[i]);
            SPRITE_DROP(self->prices[i]);
        }
    }
    while (self->names[self->cursor] == NULL) {
        if (self->scroll + self->cursor * ROW_HEIGHT < 96)
            self->cursor++;
        else
            self->cursor--;
    }
    self->cursorCorner->moveTo(13 << 12, (self->scroll + self->cursor * ROW_HEIGHT - 10) << 12);
    objPaletteRotate(self->cursorCorner->palette, 1, 15, 1, 1);
    spriteDrawSizedAt(self->cursorCorner, 13, self->scroll + self->cursor * ROW_HEIGHT + 17, FX_ONE, -FX_ONE, 0, 0);
    spriteDrawSizedAt(self->cursorCorner, 209, self->scroll + self->cursor * ROW_HEIGHT - 10, -FX_ONE, FX_ONE, 0, 0);
    spriteDrawSizedAt(self->cursorCorner, 209, self->scroll + self->cursor * ROW_HEIGHT + 17, -FX_ONE, -FX_ONE, 0, 0);
}

/* @implements main:02052D30 ds shopIsForSale
   some things can only be bought after something was reached in the game */
s32 shopIsForSale(s32 item)
{
    switch (item) {
    case 0: case 1: case 2: case 3: case 8: case 9: case 10: case 11: case 12: case 17: case 18:
        return 1;
    case 4:
        return 1;
    case 5:
        return progressMayChoose(gameProgress);
    case 6: case 7:
        if (progressCountTtAmulet(gameProgress) > 0 || gameKind == 2 || shopIsOwned(item))
            return 1;
        return 0;
    case 13: case 14: case 15: case 16: case 19: case 20: case 21:
        return shopIsOwned(item);
    }
    return 0;
}

/* @implements main:02052DB8 ds shopBuy */
void shopBuy(s32 item)
{
    if (shopItems[item].flag != ITEM_NO_FLAG) {
        progressUnlock(gameProgress, shopItems[item].flag);
        progressSpendCoins(gameProgress, shopItems[item].price);
        shopSaveWanted.game = 1;
        shopSaveWanted.common = 1;
        hudSend(11, 0, progressGetCoins(gameProgress));
    }
}

/* @implements main:02052E04 ds shopIsOwned */
s32 shopIsOwned(s32 item)
{
    if (shopItems[item].flag == ITEM_NO_FLAG) {
        switch (item) {
        case 19: case 20:
            return progressMayChoose(gameProgress);
        case 21:
            if (progressHas(gameProgress, 0x2000) || progressIsComplete(gameProgress))
                return 1;
            return 0;
        }
        return 0;
    }
    return progressIsUnlocked(gameProgress, shopItems[item].flag);
}

/* @implements main:02052E60 ds shopChoose
   the key on the row under the cursor */
void shopChoose(Shop *self)
{
    if (shopIsOwned(self->items[self->cursor])) {
        if (self->items[self->cursor] == 21) {
            shopStartTrial(self);
        } else {
            soundStop(self->sound);
            self->sound = soundPlaySimple(0x1B, FX_ONE, 3, 0);
        }
        return;
    }
    if (!shopIsForSale(self->items[self->cursor])) {
        soundMenuDenied();
        return;
    }
    if (progressGetCoins(gameProgress) < shopItems[self->items[self->cursor]].price) {
        soundMenuDenied();
        self->message = 0xB75;
        return;
    }
    soundMenuChoose();
    objectSetState(self, (ActorState) shopToAsking);
}

/* @implements main:02052F0C ds shopRemoveList */
void shopRemoveList(Shop *self)
{
    for (s32 i = 0; i < SHOP_ITEMS; i++) {
        SPRITE_DROP(self->names[i]);
        SPRITE_DROP(self->prices[i]);
    }
    SPRITE_DROP(self->cursorCorner);
    if (self->scroller != NULL) {
        objectKill(self->scroller);
        self->scroller = NULL;
    }
    SPRITE_DROP(self->coin);
}

/* @implements main:02052F8C ds shopRemoveQuestion */
void shopRemoveQuestion(Shop *self)
{
    SPRITE_DROP(self->noButton);
    SPRITE_DROP(self->noText);
    SPRITE_DROP(self->yesButton);
    SPRITE_DROP(self->yesText);
    SPRITE_DROP(self->question);
    SPRITE_DROP(self->itemName);
    SPRITE_DROP(self->arrows[0]);
    SPRITE_DROP(self->arrows[1]);
}

/* @implements main:02053054 ds shopStateOpening */
void shopStateOpening(Shop *self)
{
    struct GameMode *mode = gScene;
    if (objectIsNewState(self)) {
        self->oldBackground = gMainBack->screen;
        shopMakeList(self);
        self->cursor = 0;
        gameSceneFadeInSub(mode, 0);
    }
    gameSceneFade(mode);
    if (gameSceneIsFading(mode) == 0)
        objectSetState(self, (ActorState) shopToChoosing1);
}

/* @implements main:020530B0 ds shopStateChoosing
   the cursor goes with the keys and the list follows it; under the pen the list rolls and keeps rolling */
void shopStateChoosing(Shop *self)
{
    s32 cursor = self->cursor;
    if (touchIsPressed()) {
        self->followCursor = 0;
        shopTouchList(self);
    }
    padReadUser(&gPad, &self->keys);
    if (keyRepeatUpdate(&self->up, self->keys.held & KEY_UP ? 1 : 0, 2)) {
        self->followCursor = 1;
        self->cursor = fxClamp(self->cursor - 1, 0, self->count - 1);
    } else if (keyRepeatUpdate(&self->down, self->keys.held & KEY_DOWN ? 1 : 0, 2)) {
        self->followCursor = 1;
        self->cursor = fxClamp(self->cursor + 1, 0, self->count - 1);
    } else if (self->keys.pressed & KEY_A) {
        shopChoose(self);
    }
    self->scroll -= (self->scroller->speed * 0x300) >> 12;
    self->scroll = fxClamp(self->scroll, -(self->count * ROW_HEIGHT - 192), ROW_HEIGHT);
    shopDrawList(self);
    if (self->cursorShown != self->cursor) {
        self->cursorShown = self->cursor;
        if (!shopItems[self->items[self->cursor]].secret || shopIsForSale(self->items[self->cursor]))
            self->message = shopItems[self->items[self->cursor]].text;
        else
            self->message = 0x125B;
    }
    if (self->followCursor && self->scroller->speed == 0) {
        s32 y = self->names[self->cursor]->y >> 12;
        if (y > 144)
            self->scroll -= 4;
        else if (y < 48)
            self->scroll += 4;
    }
    if (self->cursor != cursor)
        soundMenuMove();
}

/* @implements main:02053250 ds shopStateAsking
   buy it, yes or no: with the pen the first touch marks an answer and the second one takes it */
void shopStateAsking(Shop *self)
{
    if (objectIsNewState(self)) {
        self->keys.mask |= KEY_B;
        Message *message = (Message *) objectNew(sizeof(Message));
        if (message != NULL)
            message = gameTextInit(message, textGet(0xB60, 0));
        gameTextWrap(message, 216, 2);
        self->question = spriteListAddText(gSprites, message->chars, 0x202, 1);
        self->question->moveTo((128 - (self->question->width >> 1)) << 12, 0x51 << 12);
        if (message != NULL) {
            gameTextDestroy(message);
            objectFree(message);
        }
        self->itemName = spriteListAddText(gSprites, textGet(shopItems[self->items[self->cursor]].name, 0), 0x202,
                                       1);
        self->itemName->moveTo((128 - (self->itemName->width >> 1)) << 12, 48 << 12);
        shopRemoveList(self);

        Sprite *yes = spriteListAddTextAt(gSprites, textGet(0x81F, 0), 2, YES_X, ANSWER_Y, 1);
        yes->moveTo((YES_X - (yes->width >> 1)) << 12, (ANSWER_Y - (yes->height >> 1)) << 12);
        spriteSetPriority(yes, 0);
        self->yesText = yes;
        self->yesButton = spriteListAddAt(gSprites, plateFrameForWidth(yes->width, 0), 0x9C7, YES_X, ANSWER_Y, 1);

        Sprite *no = spriteListAddTextAt(gSprites, textGet(0x820, 0), 2, NO_X, ANSWER_Y, 1);
        no->moveTo((NO_X - (no->width >> 1)) << 12, (ANSWER_Y - (no->height >> 1)) << 12);
        spriteSetPriority(no, 0);
        self->noText = no;
        self->noButton = spriteListAddAt(gSprites, plateFrameForWidth(no->width, 0), 0x9C7, NO_X, ANSWER_Y, 1);

        self->arrows[0] = spriteListAdd(gSprites, 0xD0C, 0xD0A, 1);
        self->arrows[1] = spriteListAdd(gSprites, 0xD0C, 0xD0A, 1);
        spriteSetFlags(self->arrows[0], 1);
        spriteSetPriority(self->arrows[0], 0);
        spriteSetPriority(self->arrows[1], 0);
        self->choice = -1;
    }
    padReadUser(&gPad, &self->keys);
    s32 want = -1;
    if (touchIsPressed() || self->keys.pressed) {
        BOOL yes = FALSE;
        BOOL no = FALSE;
        s32 x = 0;
        s32 y = 0;
        touchGetPlace(&x, &y);
        if (isNearMiddle(x, y, YES_X, ANSWER_Y, 32, 8)) {
            if (self->choice == 0)
                yes = TRUE;
            else
                want = 0;
        } else if (isNearMiddle(x, y, NO_X, ANSWER_Y, 32, 8)) {
            if (self->choice == 1)
                no = TRUE;
            else
                want = 1;
        }
        u16 pressed = self->keys.pressed;
        if ((pressed & KEY_RIGHT) && self->choice == 0)
            want = 1;
        if ((pressed & KEY_LEFT) && self->choice == 1)
            want = 0;
        if (pressed & KEY_A) {
            if (self->choice == 1)
                no = TRUE;
            else
                yes = TRUE;
        }
        if (yes) {
            soundMenuOpen();
            shopBuy(self->items[self->cursor]);
            shopGoBack(self);
        } else if (no) {
            soundMenuBack();
            shopGoBack(self);
        }
    }
    if (((want != self->choice && want != -1) || self->choice == -1) && self->arrows[0] != NULL) {
        s32 x;
        switch (want) {
        case 1:
            x = NO_X;
            self->choice = 1;
            break;
        case 0:
        default:
            x = YES_X;
            self->choice = 0;
            break;
        }
        self->arrows[0]->moveTo((x - 36) << 12, ANSWER_Y << 12);
        self->arrows[1]->moveTo((x + 36) << 12, ANSWER_Y << 12);
    }
}

/* @implements main:020535C4 ds shopStateLeaving */
void shopStateLeaving(Shop *self)
{
    struct GameMode *mode = gScene;
    if (objectIsNewState(self))
        gameSceneFadeOutSub(mode, 0);
    gameSceneFade(mode);
    if (gameSceneIsFading(mode) == 0) {
        shopRemoveQuestion(self);
        for (s32 i = 0; i < SHOP_ICONS; i++)
            SPRITE_DROP(self->icons[i]);
        SPRITE_DROP(self->tick);
        self->closed = 1;
        if (self->startsTrial)
            gameSetNextScene(0xB7);
    }
}
}
