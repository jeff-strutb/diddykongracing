/* wishshop.cpp: the shop where the genie improves and paints the three vehicles, and from which the player's name, icon,
   billboard and sounds are made. This file has the pages with their rows, the purchases, the genie and the vehicles
   beside the list, and the frame of the screen; the modes that draw, record and paint have files of their own. */
#include "ds.h"
#include "nitro.h"
#include "wishshop.h"


typedef struct {
    u8 count;                                   /* 00 */
    u8 pad01[3];
    s32 back;                                   /* 04: page the button back leads to, -1 out of the shop */
    s32 next[5];                                /* 08: page each row leads to */
    s16 titles[5];                              /* 1C: messages */
    s16 help[5];                                /* 26: what the genie says of each row */
} WishPage;                                     /* 30 */
typedef struct { u16 text[2]; } CoinSign;
typedef struct { const void *vt; void *next, *prev; const void *description; } ScreenMaker;
typedef struct { NitroDtorLink link; ScreenMaker maker; } ScreenMakerRecord;

/* The whole file was built for size, with the helpers inside helpers put in place too. */
#pragma optimize_for_size on
#pragma always_inline on

extern "C" {
extern const WishPage wishPages[];
extern const CoinSign wishCoinSign;           /* the sign of a coin and the end of the text */

/* The states the shop is put into and those the genie and the vehicles are compared with, one constant for each place that
   names one. They stand in the reverse order of the ROM's table, but its last one is also the last here. */
extern MenuState wishStateNameUpdate;
extern MenuState wishStateNameEnd;
extern MenuState wishStatePaintUpdate;
extern MenuState wishStatePaintEnd;
extern MenuState wishStateBillboardDrawUpdate;
extern MenuState wishStatePagesUpdate;
extern MenuState wishStateIconDrawUpdate;
extern MenuState wishStateIconDrawEnd;
extern MenuState wishStateIconListUpdate;
extern ObjectState wishStateModelLeaving;
extern MenuState wishStateBillboardListUpdate;
extern MenuState wishStateRun;
extern MenuState wishStateSoundUpdate;
extern MenuState wishStateSoundEnd;
extern MenuState wishStateUnlockUpdate;
extern MenuState wishStateBillboardDrawEnd;
extern MenuState wishStateLeaveScreen;
extern MenuState wishStateLeaveMode;
extern ObjectState wishStateModelLeaving2;
extern MenuState wishStateBillboardListEnd;
extern MenuState wishStateUnlockEnd;
extern MenuState wishStateIconListEnd;
extern MenuState wishStatePagesEnd;
MenuState wishStateNameEnd = &WishShop::namePageLeave;
MenuState wishStatePaintUpdate = &WishShop::wishPaintUpdate;
MenuState wishStatePaintEnd = &WishShop::wishPaintEnd;
MenuState wishStateBillboardDrawUpdate = &WishShop::wishBillboardDrawUpdate;
MenuState wishStatePagesUpdate = &WishShop::wishShopUpdatePages;
MenuState wishStateIconDrawUpdate = &WishShop::wishIconDrawUpdate;
MenuState wishStateIconDrawEnd = &WishShop::wishIconDrawEnd;
MenuState wishStateIconListUpdate = &WishShop::wishIconListUpdate;
ObjectState wishStateModelLeaving = &WishObject::stateLeaves;
MenuState wishStateBillboardListUpdate = &WishShop::wishBillboardListUpdate;
MenuState wishStateRun = &WishShop::slideIn;
MenuState wishStateSoundUpdate = &WishShop::wishSoundUpdate;
MenuState wishStateSoundEnd = &WishShop::wishSoundEnd;
MenuState wishStateUnlockUpdate = &WishShop::wishUnlockUpdate;
MenuState wishStateBillboardDrawEnd = &WishShop::wishBillboardDrawEnd;
MenuState wishStateLeaveScreen = &WishShop::slideOut;
MenuState wishStateLeaveMode = &WishShop::slideOut;
ObjectState wishStateModelLeaving2 = &WishObject::stateGone;
MenuState wishStateBillboardListEnd = &WishShop::wishBillboardListEnd;
MenuState wishStateUnlockEnd = &WishShop::wishUnlockEnd;
MenuState wishStateIconListEnd = &WishShop::wishIconListEnd;
MenuState wishStatePagesEnd = &WishShop::wishShopEndPages;
MenuState wishStateNameUpdate = &WishShop::namePageControl;

extern const u16 wishOneSpace[];              /* one space */
extern const u16 wishTwoSpaces[];              /* two spaces */
extern u8 vtWishShop[];
extern u8 vtWishShopMakerInitGlobal[];
extern u8 wishShopDescription[];                     /* the screen 0x11 and its level */
extern ScreenMakerRecord wishShopMakerStatics;
extern NitroDtorLink wishShopMakerLink;            /* the start of it */
extern ScreenMaker wishShopMaker;

void *menuPagesInit(void *self);
void objectListEmpty(void *objects);
void namePageBuild(WishShop *self);             /* the mode where the name is entered */
void boxLoadChars(Backdrop *self, s32 a);
void showItemLeave(WishModel *self, BOOL left);
void showItemStand(WishModel *self);
void menuLabelSetIcon(WishLabel *self, s32 left, s32 right, s32 palette);
s32 menuLabelGetWidth(WishLabel *self);
s32 plateFrameForWidth(s32 width, s32 a);
void menuPlateSetPicture(WishLabel *self, s32 frame, s32 palette, s32 screen);
void menuLabelPlace(WishLabel *self);
void menuPlatePlace(WishLabel *self);
void progressBuyCarParts(void *save, s32 upgrades);
BOOL progressHasCarParts(void *save, s32 upgrades);
void progressBuyHoverParts(void *save, s32 upgrades);
BOOL progressHasHoverParts(void *save, s32 upgrades);
void progressBuyPlaneParts(void *save, s32 upgrades);
BOOL progressHasPlaneParts(void *save, s32 upgrades);

void wishShopBuy(WishShop *self);
void wishShopAsk(WishShop *self);

static inline ObjectState modelState(WishModel *model)
{
    return model->state;
}

/* Is it on its way out already? */
static inline BOOL modelIsLeaving(WishModel *model)
{
    BOOL leaving = TRUE;
    if (wishStateModelLeaving != modelState(model)) {
        if (wishStateModelLeaving2 != modelState(model))
            leaving = FALSE;
    }
    return leaving;
}

/* The same question, asked through one more function: the compiler then gives the two copies of the state the other
   places on the stack, as in wishShopStart. */
static inline BOOL modelStateIsNot(WishModel *model, ObjectState &state)
{
    return state != modelState(model);
}

static inline BOOL modelIsLeavingToo(WishModel *model)
{
    BOOL leaving = TRUE;
    if (modelStateIsNot(model, wishStateModelLeaving)) {
        if (modelStateIsNot(model, wishStateModelLeaving2))
            leaving = FALSE;
    }
    return leaving;
}

/* Lets the genie or a vehicle come in, says what it is to say and sends the one that is not wanted away. */
static inline void updateModels(WishShop *self)
{
    WishModel **model;
    BOOL left;
    if (self->wait > 1) {
        self->wait--;
        return;
    }
    for (s32 i = SHOW_GENIE; i < SHOW_PLANE + 1; i++) {
        switch (i) {
        case SHOW_GENIE:
            model = &self->genie;
            left = TRUE;
            break;
        case SHOW_CAR:
            model = &self->car;
            left = FALSE;
            break;
        case SHOW_HOVERCRAFT:
            model = &self->hovercraft;
            left = FALSE;
            break;
        case SHOW_PLANE:
            model = &self->plane;
            left = FALSE;
            break;
        default:
            return;
        }
        if (*model == NULL) {
            if (self->shown == i || self->wanted == i) {
                switch (i) {
                case SHOW_GENIE:
                    self->genie = (WishModel *) objectListMakeOwn(self->objects, 0x13B, 4, -0x28000, 0xB0000, -0x1000);
                    self->genie->targetX = 0x28000;
                    break;
                case SHOW_CAR:
                    self->car = (WishModel *) objectListMakeOwn(self->objects, 0x13C, 4, 0x128000, 0x60000, -0x1000);
                    self->car->targetX = 0x80000;
                    self->car->light = 1;
                    placedSetRot(self->car, 0xA000, 0x80000, 0);
                    self->car->setColours(&gameOptions.vehicles[0]);
                    break;
                case SHOW_HOVERCRAFT:
                    self->hovercraft = (WishModel *) objectListMakeOwn(self->objects, 0x13D, 4, 0x128000, 0x60000, -0x1000);
                    self->hovercraft->targetX = 0x80000;
                    self->hovercraft->light = 1;
                    placedSetRot(self->hovercraft, 0xA000, 0x80000, 0);
                    self->hovercraft->setColours(&gameOptions.vehicles[1]);
                    break;
                case SHOW_PLANE:
                    self->plane = (WishModel *) objectListMakeOwn(self->objects, 0x13E, 4, 0x128000, 0x60000, -0x1000);
                    self->plane->targetX = 0x80000;
                    self->plane->light = 1;
                    placedSetRot(self->plane, 0xA000, 0x80000, 0);
                    self->plane->setColours(&gameOptions.vehicles[2]);
                    break;
                }
                (*model)->text = self->help;
                showItemSetText(*model, FALSE);
            }
        } else {
            if (!gameSceneIsWiping(self))
                showItemSetText(*model, TRUE);
            else
                showItemSetText(*model, FALSE);
            if ((self->shown == i && self->wanted != 0 && self->wanted != i)
                    || (self->shown != i && self->wanted != i)) {
                if ((*model)->gone) {
                    objectKill(*model);
                    *model = NULL;
                    self->shown = self->wanted;
                    self->wanted = 0;
                } else if (!modelIsLeavingToo(*model)) {
                    showItemLeave(*model, left);
                }
            } else {
                (*model)->text = self->help;
                if (self->mode == MODE_PAINT) {
                    WishModel *painted = *model;
                    switch (i) {
                    case SHOW_CAR:
                        painted->setColours(&gameOptions.vehicles[0]);
                        break;
                    case SHOW_HOVERCRAFT:
                        painted->setColours(&gameOptions.vehicles[1]);
                        break;
                    case SHOW_PLANE:
                        painted->setColours(&gameOptions.vehicles[2]);
                        break;
                    }
                }
            }
        }
    }
    if (self->wait == 1) {
        if (self->car)
            showItemStand(self->car);
        else if (self->hovercraft)
            showItemStand(self->hovercraft);
        else if (self->plane)
            showItemStand(self->plane);
        self->wait = 0;
    }
    G2_SetBlendAlpha(2, 5, 6, 10);
}

/* Is the change to this mode one that goes through black? */
static inline BOOL modeDarkens(s32 mode)
{
    return mode == MODE_NAME || mode == MODE_BILLBOARD || mode == MODE_SOUND || mode == MODE_UNLOCK || mode == MODE_ICON;
}

/* A page as a type of its own (its numbers are the PAGE_ names): the next one is then kept while it is compared. */
enum PageNumber { NO_PAGE = -1 };

/* The next page comes when the rows have gone. */
static inline void turnPage(WishShop *self)
{
    PageNumber next = (PageNumber) self->nextPage;

    if (next != self->page) {
        self->lastPage = self->page;
        self->page = self->nextPage;
        self->step = 3;
    }
}

/* Takes the rows of the page away. */
static inline void clearPage(WishShop *self)
{
    for (s32 i = 0; i < 5; i++) {
        menuLabelPointerRelease(&self->extras[i]);
        menuPlatePointerRelease(&self->labels[i]);
    }
    spriteRemoveIn(&self->arrowLeft);
    spriteRemoveIn(&self->arrowRight);
}

/* Puts the rows where they stand while they slide in or out, every other one from the other side, and the two arrows
   beside the row with the cursor. */
static inline void placeRows(WishShop *self, s32 in)
{
    fx32 out = self->offset << 12;
    if (in)
        out = -out;
    if (self->fromRight)
        out = -out;
    for (s32 i = 0; i < self->itemCount; i++) {
        WishLabel *label = self->labels[i];
        if (label) {
            placedSetPos(label, out + 0x80000, label->pos.y, 0);
            menuLabelPlace(label);
            menuPlatePlace(label);
        }
        if (i == self->cursor && self->arrowLeft) {
            s32 x;
            fx32 y = ((label->pos.y >> 12) + 2) << 12;
            x = out >> 12;
            self->arrowLeft->moveTo((x + 0x71 - (label->width >> 1)) << 12, y);
            x += 0x8F;
            self->arrowRight->moveTo((x + (label->width >> 1)) << 12, y);
        }
        out = -out;
    }
}

/* Chooses who stands beside the page and what the genie says of the row. */
static inline void setHelp(WishShop *self, s32 page, s32 item)
{
    switch (page) {
    case -1:
        break;
    case 2: case 3: case 4: case 5: case 6: case 7: case 8:
        self->wanted = SHOW_CAR;
        break;
    case 9: case 10: case 11: case 12: case 13: case 14: case 15:
        self->wanted = SHOW_HOVERCRAFT;
        break;
    case 16: case 17: case 18: case 19: case 20: case 21: case 22:
        self->wanted = SHOW_PLANE;
        break;
    case PAGE_ROOT:
    case PAGE_PERSONALISE:
    case PAGE_BUY:
    case PAGE_TOO_POOR:
    default:
        self->wanted = SHOW_GENIE;
        break;
    }
    if (page != -1) {
        if (!self->opened) {
            self->help = 0x598;
        } else {
            s32 text = wishPages[page].help[item];
            if (text != -1 && text != 0)
                self->help = text;
        }
    }
}

/* One upgrade of a page: number n of the vehicle, bought already when its bit is set. */
#define UPGRADE_STATE(item, owns, vehicle, bit, n, cost)                        \
        case item:                                                              \
            *owned = owns(gameProgress, bit);                                     \
            *price = cost;                                                      \
            *fitted = gameOptions.vehicles[vehicle].upgrade == n;                \
            break;
#define UPGRADE_PAGE_STATE(page, owns, vehicle, bit, n, cost1, cost2)           \
    case page:                                                                  \
        switch (item) {                                                         \
        UPGRADE_STATE(0, owns, vehicle, bit, n, cost1)                          \
        UPGRADE_STATE(1, owns, vehicle, bit << 1, n + 1, cost2)                 \
        UPGRADE_STATE(2, owns, vehicle, bit << 2, n + 2, cost2)                 \
        default:                                                                \
            hasPrice = FALSE;                                                   \
            break;                                                              \
        }                                                                       \
        break;

/* The page of the bodywork: 0 the plain vehicle, 1 the first improvement, then the way to the special ones. */
#define BODYWORK_STATE(owns, vehicle)                                           \
        case 0:                                                                 \
            *owned = TRUE;                                                      \
            *price = 0;                                                         \
            *fitted = gameOptions.vehicles[vehicle].upgrade == 0;                \
            break;                                                              \
        UPGRADE_STATE(1, owns, vehicle, 1, 1, 25)
#define SPECIAL_STATE(vehicle)                                                  \
            if ((u32) gameOptions.vehicles[vehicle].upgrade <= 1) {              \
                hasPrice = FALSE;                                               \
                *fitted = FALSE;                                                \
                *owned = FALSE;                                                 \
            } else {                                                            \
                hasPrice = TRUE;                                                \
                *fitted = TRUE;                                                 \
                *owned = TRUE;                                                  \
            }                                                                   \
            break;

/* Is the row an upgrade, does the player own it, what does it cost and is it on the vehicle? A caller that does not ask
   for the last gives NULL, and the answer goes to unused. */
static inline void itemState(_Bool &hasPrice, u8 *ownedTo, s32 *priceTo, u8 *fitted, u8 *unused, s32 page, u8 item)
{
    u8 *owned = ownedTo;
    s32 *price = priceTo;
    hasPrice = TRUE;
    if (!fitted)
        fitted = unused;
    *fitted = FALSE;
    switch (page) {
    case 3:
        switch (item) {
        BODYWORK_STATE(progressHasCarParts, 0)
        case 2:
            *fitted = TRUE;
        default:
            SPECIAL_STATE(0)
        }
        break;
    UPGRADE_PAGE_STATE(5, progressHasCarParts, 0, 0x2, 2, 50, 100)
    UPGRADE_PAGE_STATE(6, progressHasCarParts, 0, 0x10, 5, 70, 140)
    UPGRADE_PAGE_STATE(7, progressHasCarParts, 0, 0x80, 8, 50, 100)
    UPGRADE_PAGE_STATE(8, progressHasCarParts, 0, 0x400, 11, 50, 100)
    case 10:
        switch (item) {
        BODYWORK_STATE(progressHasHoverParts, 1)
        default:
            SPECIAL_STATE(1)
        }
        break;
    UPGRADE_PAGE_STATE(12, progressHasHoverParts, 1, 0x2, 2, 50, 100)
    UPGRADE_PAGE_STATE(13, progressHasHoverParts, 1, 0x10, 5, 50, 100)
    UPGRADE_PAGE_STATE(14, progressHasHoverParts, 1, 0x80, 8, 50, 100)
    UPGRADE_PAGE_STATE(15, progressHasHoverParts, 1, 0x400, 11, 50, 100)
    case 17:
        switch (item) {
        BODYWORK_STATE(progressHasPlaneParts, 2)
        default:
            SPECIAL_STATE(2)
        }
        break;
    UPGRADE_PAGE_STATE(19, progressHasPlaneParts, 2, 0x2, 2, 50, 100)
    UPGRADE_PAGE_STATE(20, progressHasPlaneParts, 2, 0x10, 5, 50, 100)
    UPGRADE_PAGE_STATE(21, progressHasPlaneParts, 2, 0x80, 8, 50, 100)
    UPGRADE_PAGE_STATE(22, progressHasPlaneParts, 2, 0x400, 11, 50, 100)
    default:
        hasPrice = FALSE;
        break;
    }
}

/* Makes the rows of the page: the title, behind it the price of what is not bought yet, or a tick beside what is on the
   vehicle. The way to the special improvements, the sounds and the billboard are left out until they are earned. */
static inline void buildPage(WishShop *self)
{
    u16 text[50];
    CoinSign coin;
    CoinSign space;
    u16 number[4];
    s32 price;
    _Bool unused;
    _Bool fitted;
    _Bool owned;
    self->itemCount = wishPages[self->page].count;
    coin = wishCoinSign;
    for (s32 i = 0; i < self->itemCount; i++) {
        if ((self->page == 3 && i == 2 && !progressHasCarParts(gameProgress, 1))
                || (self->page == 10 && i == 2 && !progressHasHoverParts(gameProgress, 1))
                || (self->page == 17 && i == 2 && !progressHasPlaneParts(gameProgress, 1))
                || (self->page == PAGE_PERSONALISE && i == 3 && !progressIsUnlocked(gameProgress, 0x20000))
                || (self->page == PAGE_PERSONALISE && i == 2 && !progressIsUnlocked(gameProgress, 0x40000))) {
            self->labels[i] = NULL;
            continue;
        }
        _Bool hasPrice;
        s32 palette;
        s32 right;
        WishLabel *label;
        s32 row = i;
        if (self->page == PAGE_PERSONALISE && i == 3 && !progressIsUnlocked(gameProgress, 0x40000))
            row = i - 1;
        s32 y = (((row << 12) - ((self->itemCount << 12) >> 1)) * 40 >> 12) + 0x74;
        label = (WishLabel *) objectListMakeOwn(self->objects, 0x12A, 4, 0x80000, y << 12, 0);
        menuButtonSetProgress(label, &self->slide);
        slideSet(&label->scale, 0, 0, FX_ONE);
        itemState(hasPrice, (u8 *) &owned, &price, (u8 *) &fitted, (u8 *) &unused, self->page, i);
        u16 *title = textGet(wishPages[self->page].titles[i], 0);
        s32 left = 0;
        right = 0;
        palette = 0;
        if (hasPrice && fitted) {
            textCopy(title, text);
            textAppend(wishOneSpace, text, 100);
            left = 0x109B;
            right = 0x109C;
            palette = 0x19A;
        } else if (hasPrice && !owned) {
            space = coin;
            textCopy(title, text);
            textAppend(wishTwoSpaces, text, 100);
            textAppend(space.text, text, 100);
            textFromNumber(price, number);
            textAppend(number, text, 100);
        } else {
            textCopy(title, text);
        }
        menuLabelSetText(label, text, 2, 1);
        slideSet(&label->frameScale, 0, 0, FX_ONE);
        if (left)
            menuLabelSetIcon(label, left, right, palette);
        s32 frame = plateFrameForWidth(menuLabelGetWidth(label) + 5, 0);
        menuPlateSetPicture(label, frame, 0x9C7, 1);
        switch (frame) {
        case 0x9C8:
            label->width = 0x20;
            break;
        case 0x9C9:
            label->width = 0x40;
            break;
        case 0x9CA:
            label->width = 0x60;
            break;
        case 0x9CB:
            label->width = 0x80;
            break;
        case 0x9CC:
            label->width = 0xA0;
            break;
        case 0x9CD:
            label->width = 0xC0;
            break;
        default:
            label->width = 0x80;
            break;
        }
        self->labels[i] = label;
    }
    self->arrowLeft = spriteListAdd(gSprites, 0xD0C, 0xD0A, 1);
    self->arrowRight = spriteListAdd(gSprites, 0xD0C, 0xD0A, 1);
    spriteSetFlags(self->arrowLeft, 1);
    spriteSetPriority(self->arrowLeft, 0);
    spriteSetPriority(self->arrowRight, 0);
    self->cursor = 0;
    placeRows(self, TRUE);
}

/* Puts the cursor back on a row, with its help. */
static inline void showCursor(WishShop *self, u8 cursor)
{
    self->cursor = cursor;
    placeRows(self, TRUE);
    setHelp(self, self->page, self->cursor);
}

/* @implements ov7:02101380 ds wishShopNumberText
   Writes a number as text, or an empty text when it is 0 or not to be shown. */
void wishShopNumberText(u16 *text, s32 number, s32 hide)
{
    if (hide != 0 || number == 0) {
        text[0] = 0;
        return;
    }
    textFromNumber(number, text);
}

/* @implements ov7:0210139C ds wishShopDestroy
   Takes the shop apart: the coins at the top of the screen, the scene above and the backdrops. */
WishShop *wishShopDestroy(WishShop *self)
{
    *(void **) self = vtWishShop;
    if (hudExists())
        hudRemove();
    mainSceneDestroy(&self->scene);
    bgSetDestroy(&self->backSub);
    bgSetDestroy(&self->backMain);
    menuPageDestroyBase(self);
    return self;
}

/* @implements ov7:021013E0 ds wishShopDelete
   The same, and gives the memory back. */
WishShop *wishShopDelete(WishShop *self)
{
    *(void **) self = vtWishShop;
    if (hudExists())
        hudRemove();
    mainSceneDestroy(&self->scene);
    bgSetDestroy(&self->backSub);
    bgSetDestroy(&self->backMain);
    menuPageDestroyBase(self);
    objectFree(self);
    return self;
}

/* @implements ov7:0210142C ds wishShopDraw
   Draws the backdrop of the upper screen. */
void wishShopDraw(WishShop *self)
{
    bgSetFlush(&self->backMain);
}

/* @implements ov7:0210143C ds wishShopStart
   Starts the shop: with its first page, or with the name when the player has not been set up completely. */
void wishShopStart(WishShop *self)
{
    menuPageStart(self);
    if (progressGetWizpigAmulet(gameProgress) < 4) {
        self->mode = MODE_NAME;
        self->page = PAGE_PERSONALISE;
        self->shown = SHOW_GENIE;
        self->darken = TRUE;
    } else {
        self->mode = MODE_PAGES;
        self->page = PAGE_ROOT;
        self->shown = SHOW_GENIE;
        self->darken = FALSE;
    }
    self->nextMode = self->mode;
    self->genie = NULL;
    self->car = NULL;
    self->hovercraft = NULL;
    self->plane = NULL;
    self->help = 0x598;
    self->opened = FALSE;
    self->wanted = self->shown;
    updateModels(self);
    self->startMode();
    self->modeStarted = TRUE;
    wishListReset(self);
    self->arrowLeft = NULL;
    self->arrowRight = NULL;
    gameSceneSetFadeStep(self, 0xCD);
}

/* @implements ov7:02101898 ds wishShopSetScreens
   Gives out the video memory and sets both screens, then loads the scene above and the two backdrops. */
void wishShopSetScreens(WishShop *self)
{
    vramInit();
    vramSetBanks(0, 1);
    vramMakeHeap(0, 0xA);
    vramSetBanks(1, 0x60);
    vramMakeHeap(1, 0xA);
    vramSetBanks(2, 2);
    vramMakeHeap(2, 0xE);
    vramSetBanks(4, 0x10);
    vramMakeHeap(4, 4);
    vramSetBanks(3, 4);
    vramMakeHeap(3, 0xE);
    vramSetBanks(5, 8);
    vramMakeHeap(5, 7);
    vramSetBanks(8, 0x100);
    vramMakeHeap(8, 9);
    reg_G3X_DISP3DCNT = (reg_G3X_DISP3DCNT & ~0x3000) | 8;
    reg_G3X_DISP3DCNT = (reg_G3X_DISP3DCNT & ~0x3000) | 0x10;
    reg_G3X_DISP3DCNT &= ~0x3002;
    G3X_SetClearColor(0x7E10, 0, 0x7FFF, 0x3F, TRUE);
    reg_G3_SWAP_BUFFERS = 2;
    reg_G3_VIEWPORT = 0xBFFF0000;
    GX_DispOn();
    GX_SetGraphicsMode(1, 0, 1);
    G2_SetBlendAlpha(2, 5, 10, 6);
    G2_SetBGPriority(reg_G2_BG0CNT, 1);
    GXS_DispOn();
    GXS_SetGraphicsMode(0);
    objListsInit(0);
    objSetPriority(1);
    menuPageSetScene(self, &self->scene);
    bgSetLoadNumber(&self->backMain, 0x4E, 0);
    bgSetScroll(&self->backMain, 0, 0);
    bgSetFlush(&self->backMain);
    bgSetLoadNumber(&self->backSub, 0x4F, 1);
    bgSetScroll(&self->backSub, 0, 0);
    bgSetFlush(&self->backSub);
    boxLoadChars(&self->backMain, 0xD);
    gSubBack = &self->backMain;
    gMainBack = &self->backSub;
}

/* @implements ov7:02101A3C ds wishShopStartMode
   Starts the mode the shop has changed to and sets what it does each frame and when it ends. */
void wishShopStartMode(WishShop *self)
{
    switch (self->mode) {
    case MODE_PAGES:
        for (s32 i = 0; i < 5; i++) {
            self->labels[i] = NULL;
            self->extras[i] = NULL;
        }
        menuPageAddBack(self, 1);
        if (!hudExists()) {
            hudCreate();
            hudAdd(0xB, 0x1E, 0x14, 0, 3, 3, 0, 0xCD);
            hudSend(0xB, 0, progressGetCoins(gameProgress));
            hudSend(0xB, 3, 0);
        }
        self->chosen = NO_ITEM;
        self->nextPage = self->page;
        self->step = 0;
        menuPagesSetPage(self, (MenuState) wishStatePagesUpdate, (MenuState) wishStatePagesEnd);
        break;
    case MODE_NAME:
        namePageBuild(self);
        menuPagesSetPage(self, (MenuState) wishStateNameUpdate, (MenuState) wishStateNameEnd);
        break;
    case MODE_PAINT:
        wishPaintStart(self);
        menuPagesSetPage(self, (MenuState) wishStatePaintUpdate, (MenuState) wishStatePaintEnd);
        break;
    case MODE_BILLBOARD:
        wishBillboardDrawStart(self);
        menuPagesSetPage(self, (MenuState) wishStateBillboardDrawUpdate, (MenuState) wishStateBillboardDrawEnd);
        break;
    case MODE_ICON:
        wishIconDrawStart(self);
        menuPagesSetPage(self, (MenuState) wishStateIconDrawUpdate, (MenuState) wishStateIconDrawEnd);
        break;
    case MODE_ICON_LIST:
        wishIconListStart(self);
        menuPagesSetPage(self, (MenuState) wishStateIconListUpdate, (MenuState) wishStateIconListEnd);
        break;
    case MODE_BILLBOARD_LIST:
        wishBillboardListStart(self);
        menuPagesSetPage(self, (MenuState) wishStateBillboardListUpdate, (MenuState) wishStateBillboardListEnd);
        break;
    case MODE_SOUND:
        wishSoundStart(self);
        menuPagesSetPage(self, (MenuState) wishStateSoundUpdate, (MenuState) wishStateSoundEnd);
        break;
    case MODE_UNLOCK:
        wishUnlockStart(self);
        menuPagesSetPage(self, (MenuState) wishStateUnlockUpdate, (MenuState) wishStateUnlockEnd);
        break;
    }
}

/* @implements ov7:02101C4C ds wishShopUpdatePages
   A frame of the pages: the rows slide in, the player chooses, the rows slide out, and the next page, mode or screen
   follows. */
void wishShopUpdatePages(WishShop *self)
{
    s32 x, y;
    wishShopUpdateModels(self);
    switch (self->step) {
    case 0:
        self->offset = 200;
        if (self->page != -1)
            wishShopBuildPage(self);
        wishShopSetHelp(self, self->page, self->cursor);
        self->step = 1;
        break;
    case 1:
        if (self->offset < 0x10) {
            self->offset = 0;
            self->fromRight = FALSE;
            self->step = 2;
        } else {
            self->offset -= 0x10;
        }
        wishShopPlaceRows(self, TRUE);
        break;
    case 2:
        self->opened = TRUE;
        if (menuPageGetTouch(self, &x, &y))
            wishShopControl(self, x, y);
        if (self->nextScreen != gLevel) {
            menuPageSetState(self, (MenuState) wishStateLeaveScreen);
        } else {
            turnPage(self);
        }
        break;
    case 3:
        if (self->offset > 200 - 0x10) {
            self->offset = 200;
            wishShopClearPage(self);
            if (self->nextScreen != gLevel || self->nextMode != self->mode) {
                BOOL darken = FALSE;
                if (self->nextMode != self->mode && modeDarkens(self->nextMode))
                    darken = TRUE;
                self->darken = darken;
                menuPageSetState(self, (MenuState) wishStateLeaveMode);
            } else {
                self->lastChosen = self->chosen;
                self->step = 0;
            }
        } else {
            self->offset += 0x10;
        }
        wishShopPlaceRows(self, FALSE);
        break;
    }
    savingSignSetPos(gSavingSign, 0x55, 0xA);
    savingSignUpdate(gSavingSign, 1);
}

/* @implements ov7:02101DE4 ds wishShopEndPages
   The end of the mode with the pages: takes the rows away. */
void wishShopEndPages(WishShop *self)
{
    clearPage(self);
}

/* @implements ov7:02101E28 ds wishShopClearPage
   Takes the rows and the arrows away before the next page is made. */
void wishShopClearPage(WishShop *self)
{
    clearPage(self);
}

/* @implements ov7:02101E6C ds wishShopRebuildPage
   Makes the page again with the cursor where it was, after another upgrade has been put on, and lets the vehicle come
   in anew with it. */
void wishShopRebuildPage(WishShop *self)
{
    u8 cursor = self->cursor;
    clearPage(self);
    buildPage(self);
    showCursor(self, cursor);
    if (self->car) {
        objectKill(self->car);
        self->car = NULL;
    }
    if (self->hovercraft) {
        objectKill(self->hovercraft);
        self->hovercraft = NULL;
    }
    if (self->plane) {
        objectKill(self->plane);
        self->plane = NULL;
    }
    self->wait = 3;
}

/* @implements ov7:02102BCC ds wishShopControl
   Reads pen and buttons on a page: the button back leads to the page before, the first touch of a row moves the cursor
   there and the second chooses it; up and down step over rows that are left out. */
void wishShopControl(WishShop *self, s32 x, s32 y)
{
    self->chosen = NO_ITEM;
    if (menuPageIsBack(self, x, y)) {
        soundMenuBack();
        self->nextPage = wishPages[self->page].back;
        if (self->nextPage == -1)
            self->nextScreen = 0x7F;
        self->fromRight = TRUE;
        wishShopChoose(self);
    } else {
        s32 cursor = self->cursor;
        if (touchIsPressed()) {
            for (s32 i = 0; i < 5; i++) {
                WishLabel *label = self->labels[i];
                if (label && isNearMiddle(x, y, wishLabelX(label) >> 12, wishLabelY(label) >> 12, 0x40, 0x10))
                    self->chosen = i;
            }
        }
        if (self->pressed & KEY_A)
            self->chosen = self->cursor;
        if (cursor == self->chosen) {
            self->nextPage = wishPages[self->page].next[self->chosen];
            wishShopChoose(self);
            if (self->nextPage == PAGE_TOO_POOR)
                soundMenuDenied();
            else
                soundMenuChoose();
        } else if (self->chosen != NO_ITEM) {
            soundMenuMove();
            self->cursor = self->chosen;
            wishShopPlaceRows(self, TRUE);
            wishShopSetHelp(self, self->page, self->cursor);
        }
    }
    if (self->pressed & KEY_DOWN) {
        s32 i = self->cursor + 1;
        while (i < self->itemCount && !self->labels[i])
            i++;
        if (i < self->itemCount && self->labels[i]) {
            soundMenuMove();
            self->cursor = i;
            wishShopPlaceRows(self, TRUE);
            wishShopSetHelp(self, self->page, self->cursor);
        }
    } else if (self->pressed & KEY_UP) {
        s32 i = self->cursor - 1;
        while (i >= 0 && !self->labels[i])
            i--;
        if (i >= 0 && self->labels[i]) {
            soundMenuMove();
            self->cursor = i;
            wishShopPlaceRows(self, TRUE);
            wishShopSetHelp(self, self->page, self->cursor);
        }
    }
}

/* @implements ov7:02102DA8 ds wishLabelX
   Where a row stands across the screen. */
fx32 wishLabelX(WishLabel *label)
{
    return label->pos.x;
}

/* @implements ov7:02102DAC ds wishLabelY
   And how far down. */
fx32 wishLabelY(WishLabel *label)
{
    return label->pos.y;
}

/* @implements ov7:02102DB0 ds wishShopBuildPage
   Makes the rows of the page with prices and ticks, and the two arrows of the cursor.
   The text of buildPage once more, with the coin last among the variables: the places on the stack depend on it. Change
   both together. */
void wishShopBuildPage(WishShop *self)
{
    u16 text[50];
    CoinSign space;
    u16 number[4];
    s32 price;
    CoinSign coin;
    _Bool unused;
    _Bool fitted;
    _Bool owned;
    self->itemCount = wishPages[self->page].count;
    coin = wishCoinSign;
    for (s32 i = 0; i < self->itemCount; i++) {
        if ((self->page == 3 && i == 2 && !progressHasCarParts(gameProgress, 1))
                || (self->page == 10 && i == 2 && !progressHasHoverParts(gameProgress, 1))
                || (self->page == 17 && i == 2 && !progressHasPlaneParts(gameProgress, 1))
                || (self->page == PAGE_PERSONALISE && i == 3 && !progressIsUnlocked(gameProgress, 0x20000))
                || (self->page == PAGE_PERSONALISE && i == 2 && !progressIsUnlocked(gameProgress, 0x40000))) {
            self->labels[i] = NULL;
            continue;
        }
        _Bool hasPrice;
        s32 palette;
        s32 right;
        WishLabel *label;
        s32 row = i;
        if (self->page == PAGE_PERSONALISE && i == 3 && !progressIsUnlocked(gameProgress, 0x40000))
            row = i - 1;
        s32 y = (((row << 12) - ((self->itemCount << 12) >> 1)) * 40 >> 12) + 0x74;
        label = (WishLabel *) objectListMakeOwn(self->objects, 0x12A, 4, 0x80000, y << 12, 0);
        menuButtonSetProgress(label, &self->slide);
        slideSet(&label->scale, 0, 0, FX_ONE);
        itemState(hasPrice, (u8 *) &owned, &price, (u8 *) &fitted, (u8 *) &unused, self->page, i);
        u16 *title = textGet(wishPages[self->page].titles[i], 0);
        s32 left = 0;
        right = 0;
        palette = 0;
        if (hasPrice && fitted) {
            textCopy(title, text);
            textAppend(wishOneSpace, text, 100);
            left = 0x109B;
            right = 0x109C;
            palette = 0x19A;
        } else if (hasPrice && !owned) {
            space = coin;
            textCopy(title, text);
            textAppend(wishTwoSpaces, text, 100);
            textAppend(space.text, text, 100);
            textFromNumber(price, number);
            textAppend(number, text, 100);
        } else {
            textCopy(title, text);
        }
        menuLabelSetText(label, text, 2, 1);
        slideSet(&label->frameScale, 0, 0, FX_ONE);
        if (left)
            menuLabelSetIcon(label, left, right, palette);
        s32 frame = plateFrameForWidth(menuLabelGetWidth(label) + 5, 0);
        menuPlateSetPicture(label, frame, 0x9C7, 1);
        switch (frame) {
        case 0x9C8:
            label->width = 0x20;
            break;
        case 0x9C9:
            label->width = 0x40;
            break;
        case 0x9CA:
            label->width = 0x60;
            break;
        case 0x9CB:
            label->width = 0x80;
            break;
        case 0x9CC:
            label->width = 0xA0;
            break;
        case 0x9CD:
            label->width = 0xC0;
            break;
        default:
            label->width = 0x80;
            break;
        }
        self->labels[i] = label;
    }
    self->arrowLeft = spriteListAdd(gSprites, 0xD0C, 0xD0A, 1);
    self->arrowRight = spriteListAdd(gSprites, 0xD0C, 0xD0A, 1);
    spriteSetFlags(self->arrowLeft, 1);
    spriteSetPriority(self->arrowLeft, 0);
    spriteSetPriority(self->arrowRight, 0);
    self->cursor = 0;
    placeRows(self, TRUE);
}

#pragma always_inline off

/* Buys one upgrade and puts it on. */
#define UPGRADE_BUY(item, buys, vehicle, bit, n)                                \
        case item:                                                              \
            buys(gameProgress, bit);                                              \
            gameOptions.vehicles[vehicle].upgrade = n;                           \
            break;
#define UPGRADE_PAGE_BUY(page, buys, vehicle, bit, n)                           \
    case page:                                                                  \
        switch (self->lastChosen) {                                             \
        UPGRADE_BUY(0, buys, vehicle, bit, n)                                   \
        UPGRADE_BUY(1, buys, vehicle, bit << 1, n + 1)                          \
        UPGRADE_BUY(2, buys, vehicle, bit << 2, n + 2)                          \
        }                                                                       \
        break;

/* @implements ov7:02103920 ds wishShopBuy
   Buys the upgrade chosen on the page before the question, puts it on the vehicle, takes the coins and saves. */
void wishShopBuy(WishShop *self)
{
    switch (self->lastPage) {
    case 3:
        switch (self->lastChosen) {
        UPGRADE_BUY(1, progressBuyCarParts, 0, 1, 1)
        }
        break;
    UPGRADE_PAGE_BUY(5, progressBuyCarParts, 0, 0x2, 2)
    UPGRADE_PAGE_BUY(6, progressBuyCarParts, 0, 0x10, 5)
    UPGRADE_PAGE_BUY(7, progressBuyCarParts, 0, 0x80, 8)
    UPGRADE_PAGE_BUY(8, progressBuyCarParts, 0, 0x400, 11)
    case 10:
        switch (self->lastChosen) {
        UPGRADE_BUY(1, progressBuyHoverParts, 1, 1, 1)
        }
        break;
    UPGRADE_PAGE_BUY(12, progressBuyHoverParts, 1, 0x2, 2)
    UPGRADE_PAGE_BUY(13, progressBuyHoverParts, 1, 0x10, 5)
    UPGRADE_PAGE_BUY(14, progressBuyHoverParts, 1, 0x80, 8)
    UPGRADE_PAGE_BUY(15, progressBuyHoverParts, 1, 0x400, 11)
    case 17:
        switch (self->lastChosen) {
        UPGRADE_BUY(1, progressBuyPlaneParts, 2, 1, 1)
        }
        break;
    UPGRADE_PAGE_BUY(19, progressBuyPlaneParts, 2, 0x2, 2)
    UPGRADE_PAGE_BUY(20, progressBuyPlaneParts, 2, 0x10, 5)
    UPGRADE_PAGE_BUY(21, progressBuyPlaneParts, 2, 0x80, 8)
    UPGRADE_PAGE_BUY(22, progressBuyPlaneParts, 2, 0x400, 11)
    }
    progressSpendCoins(gameProgress, self->price);
    hudSend(0xB, 0, progressGetCoins(gameProgress));
    saveGame();
}

/* @implements ov7:02103D24 ds wishShopAsk
   Leads to the question whether to buy, or to the page that says the coins do not suffice. */
void wishShopAsk(WishShop *self)
{
    if (progressGetCoins(gameProgress) >= self->price)
        self->nextPage = PAGE_BUY;
    else
        self->nextPage = PAGE_TOO_POOR;
}

/* Puts an upgrade on that is owned already, or asks whether to buy it. */
#define UPGRADE_CHOOSE(item, owns, vehicle, bit, n, cost)                       \
        case item:                                                              \
            if (owns(gameProgress, bit)) {                                        \
                gameOptions.vehicles[vehicle].upgrade = n;                       \
                wishShopRebuildPage(self);                                      \
            } else {                                                            \
                self->price = cost;                                             \
                wishShopAsk(self);                                              \
            }                                                                   \
            break;
#define UPGRADE_PAGE_CHOOSE(page, owns, vehicle, bit, n, cost1, cost2)          \
    case page:                                                                  \
        switch (self->chosen) {                                                 \
        UPGRADE_CHOOSE(0, owns, vehicle, bit, n, cost1)                         \
        UPGRADE_CHOOSE(1, owns, vehicle, bit << 1, n + 1, cost2)                \
        UPGRADE_CHOOSE(2, owns, vehicle, bit << 2, n + 2, cost2)                \
        }                                                                       \
        break;
#define BODYWORK_CHOOSE(page, owns, vehicle)                                    \
    case page:                                                                  \
        switch (self->chosen) {                                                 \
        case 0:                                                                 \
            gameOptions.vehicles[vehicle].upgrade = 0;                           \
            wishShopRebuildPage(self);                                          \
            break;                                                              \
        UPGRADE_CHOOSE(1, owns, vehicle, 1, 1, 25)                              \
        }                                                                       \
        break;

/* @implements ov7:02103D4C ds wishShopChoose
   Does what the row chosen stands for, apart from the page it leads to: a mode, another screen, an upgrade. */
void wishShopChoose(WishShop *self)
{
    switch (self->page) {
    case PAGE_ROOT:
        switch (self->chosen) {
        case 2:
            self->nextMode = MODE_UNLOCK;
            break;
        case 3:
            self->nextScreen = 0xE;
            break;
        }
        break;
    case PAGE_CAR:
        switch (self->chosen) {
        case 0:
            self->wanted = SHOW_CAR;
            self->help = 0x59A;
            self->nextMode = MODE_PAINT;
            break;
        }
        break;
    BODYWORK_CHOOSE(3, progressHasCarParts, 0)
    UPGRADE_PAGE_CHOOSE(5, progressHasCarParts, 0, 0x2, 2, 50, 100)
    UPGRADE_PAGE_CHOOSE(6, progressHasCarParts, 0, 0x10, 5, 70, 140)
    UPGRADE_PAGE_CHOOSE(7, progressHasCarParts, 0, 0x80, 8, 50, 100)
    UPGRADE_PAGE_CHOOSE(8, progressHasCarParts, 0, 0x400, 11, 50, 100)
    case PAGE_HOVERCRAFT:
        switch (self->chosen) {
        case 0:
            self->wanted = SHOW_HOVERCRAFT;
            self->nextMode = MODE_PAINT;
            self->help = 0x59A;
            break;
        }
        break;
    BODYWORK_CHOOSE(10, progressHasHoverParts, 1)
    UPGRADE_PAGE_CHOOSE(12, progressHasHoverParts, 1, 0x2, 2, 50, 100)
    UPGRADE_PAGE_CHOOSE(13, progressHasHoverParts, 1, 0x10, 5, 50, 100)
    UPGRADE_PAGE_CHOOSE(14, progressHasHoverParts, 1, 0x80, 8, 50, 100)
    UPGRADE_PAGE_CHOOSE(15, progressHasHoverParts, 1, 0x400, 11, 50, 100)
    case PAGE_PLANE:
        switch (self->chosen) {
        case 0:
            self->wanted = SHOW_PLANE;
            self->nextMode = MODE_PAINT;
            self->help = 0x59A;
            break;
        }
        break;
    BODYWORK_CHOOSE(17, progressHasPlaneParts, 2)
    UPGRADE_PAGE_CHOOSE(19, progressHasPlaneParts, 2, 0x2, 2, 50, 100)
    UPGRADE_PAGE_CHOOSE(20, progressHasPlaneParts, 2, 0x10, 5, 50, 100)
    UPGRADE_PAGE_CHOOSE(21, progressHasPlaneParts, 2, 0x80, 8, 50, 100)
    UPGRADE_PAGE_CHOOSE(22, progressHasPlaneParts, 2, 0x400, 11, 50, 100)
    case PAGE_BUY:
        if (self->chosen == 0) {
            wishShopBuy(self);
            self->nextPage = wishShopVehiclePage(self, self->lastPage);
        } else {
            self->nextPage = self->lastPage;
        }
        break;
    case PAGE_TOO_POOR:
        self->nextPage = self->lastPage;
        break;
    case PAGE_PERSONALISE:
        switch (self->chosen) {
        case 0:
            self->nextMode = MODE_NAME;
            break;
        case 1:
            wishListReset(self);
            self->nextMode = MODE_ICON_LIST;
            break;
        case 3:
            wishListReset(self);
            self->nextMode = MODE_BILLBOARD_LIST;
            break;
        }
        break;
    case PAGE_SOUNDS:
        switch (self->chosen) {
        case 0:
        case 1:
        case 2:
        case 3:
        case 4:
            self->nextMode = MODE_SOUND;
            break;
        }
        break;
    }
}

/* @implements ov7:0210465C ds wishShopVehiclePage
   The first page of the vehicle a page belongs to. The game shifts by 22 where it should compare with 22, so nearly
   every page from 16 on counts as the plane's. */
s32 wishShopVehiclePage(WishShop *self, s32 page)
{
    if (page >= 2 && page <= 8)
        return PAGE_CAR;
    if (page >= 9 && page <= 15)
        return PAGE_HOVERCRAFT;
    if (page >= 16 && page << 22)
        return PAGE_PLANE;
    return PAGE_ROOT;
}

/* @implements ov7:02104684 ds wishShopSetHelp
   Chooses who stands beside the page and what is said of the row; until the first page has been open, the welcome. */
void wishShopSetHelp(WishShop *self, s32 page, s32 item)
{
    setHelp(self, page, item);
}

#pragma always_inline on

/* @implements ov7:02104730 ds wishShopUpdateModels
   A frame of the genie and the three vehicles: one of them stands beside the list, and the one before slides out.
   The text of updateModels once more: called as an inline function it compiles differently. Change both together. */
void wishShopUpdateModels(WishShop *self)
{
    WishModel **model;
    BOOL left;
    if (self->wait > 1) {
        self->wait--;
        return;
    }
    for (s32 i = SHOW_GENIE; i < SHOW_PLANE + 1; i++) {
        switch (i) {
        case SHOW_GENIE:
            model = &self->genie;
            left = TRUE;
            break;
        case SHOW_CAR:
            model = &self->car;
            left = FALSE;
            break;
        case SHOW_HOVERCRAFT:
            model = &self->hovercraft;
            left = FALSE;
            break;
        case SHOW_PLANE:
            model = &self->plane;
            left = FALSE;
            break;
        default:
            return;
        }
        if (*model == NULL) {
            if (self->shown == i || self->wanted == i) {
                switch (i) {
                case SHOW_GENIE:
                    self->genie = (WishModel *) objectListMakeOwn(self->objects, 0x13B, 4, -0x28000, 0xB0000, -0x1000);
                    self->genie->targetX = 0x28000;
                    break;
                case SHOW_CAR:
                    self->car = (WishModel *) objectListMakeOwn(self->objects, 0x13C, 4, 0x128000, 0x60000, -0x1000);
                    self->car->targetX = 0x80000;
                    self->car->light = 1;
                    placedSetRot(self->car, 0xA000, 0x80000, 0);
                    self->car->setColours(&gameOptions.vehicles[0]);
                    break;
                case SHOW_HOVERCRAFT:
                    self->hovercraft = (WishModel *) objectListMakeOwn(self->objects, 0x13D, 4, 0x128000, 0x60000, -0x1000);
                    self->hovercraft->targetX = 0x80000;
                    self->hovercraft->light = 1;
                    placedSetRot(self->hovercraft, 0xA000, 0x80000, 0);
                    self->hovercraft->setColours(&gameOptions.vehicles[1]);
                    break;
                case SHOW_PLANE:
                    self->plane = (WishModel *) objectListMakeOwn(self->objects, 0x13E, 4, 0x128000, 0x60000, -0x1000);
                    self->plane->targetX = 0x80000;
                    self->plane->light = 1;
                    placedSetRot(self->plane, 0xA000, 0x80000, 0);
                    self->plane->setColours(&gameOptions.vehicles[2]);
                    break;
                }
                (*model)->text = self->help;
                showItemSetText(*model, FALSE);
            }
        } else {
            if (!gameSceneIsWiping(self))
                showItemSetText(*model, TRUE);
            else
                showItemSetText(*model, FALSE);
            if ((self->shown == i && self->wanted != 0 && self->wanted != i)
                    || (self->shown != i && self->wanted != i)) {
                if ((*model)->gone) {
                    objectKill(*model);
                    *model = NULL;
                    self->shown = self->wanted;
                    self->wanted = 0;
                } else if (!modelIsLeaving(*model)) {
                    showItemLeave(*model, left);
                }
            } else {
                (*model)->text = self->help;
                if (self->mode == MODE_PAINT) {
                    WishModel *painted = *model;
                    switch (i) {
                    case SHOW_CAR:
                        painted->setColours(&gameOptions.vehicles[0]);
                        break;
                    case SHOW_HOVERCRAFT:
                        painted->setColours(&gameOptions.vehicles[1]);
                        break;
                    case SHOW_PLANE:
                        painted->setColours(&gameOptions.vehicles[2]);
                        break;
                    }
                }
            }
        }
    }
    if (self->wait == 1) {
        if (self->car)
            showItemStand(self->car);
        else if (self->hovercraft)
            showItemStand(self->hovercraft);
        else if (self->plane)
            showItemStand(self->plane);
        self->wait = 0;
    }
    G2_SetBlendAlpha(2, 5, 6, 10);
}

#pragma always_inline off

/* @implements ov7:02104ACC ds wishShopPlaceRows
   Places the rows and the arrows of the cursor for the way they have still to slide; in: they are coming. */
void wishShopPlaceRows(WishShop *self, s32 in)
{
    placeRows(self, in);
}

/* The coins at the top of the screen go on by themselves while the base menu works. */
static inline void updateCoins(void)
{
    if (hudGet())
        hudUpdate();
}

/* @implements ov7:02104B94 ds wishShopFadeOut
   The screen goes dark; then everything is taken away and the next screen is asked for. */
void wishShopFadeOut(WishShop *self)
{
    updateCoins();
    if (self->firstFrame) {
        musicStop(0x1E);
        gameSceneStartWipe(self, 1, 0, 0, 1);
    } else {
        gameSceneMoveWipe(self);
        if (!gameSceneIsWiping(self)) {
            hudRemove();
            objectListEmpty(gObjects);
            menuLabelPointerRelease(&self->title2);
            menuLabelPointerRelease(&self->title);
            menuIconPointerRelease(&self->backButton);
            if (musicIsOver())
                gameSetNextScene(self->nextScreen);
        }
    }
}

/* @implements ov7:02104C18 ds wishShopFadeIn
   Shows the planes of both screens and lets the light come up. */
void wishShopFadeIn(WishShop *self)
{
    updateCoins();
    if (self->firstFrame) {
        GXS_SetVisiblePlane(0x11);
        GX_SetVisiblePlane(0x17);
        gameSceneStartWipe(self, 1, 1, 0, 0);
    } else {
        gameSceneMoveWipe(self);
        if (!gameSceneIsWiping(self))
            menuPageSetState(self, (MenuState) wishStateRun);
    }
}

/* @implements ov7:02104C90 ds wishShopSlideIn
   The page comes in. */
void wishShopSlideIn(WishShop *self)
{
    updateCoins();
    menuPageSlideIn(self);
}

/* @implements ov7:02104CA8 ds wishShopSlideOut
   The page goes out. */
void wishShopSlideOut(WishShop *self)
{
    updateCoins();
    menuPagesSlideOut(self);
}

/* @implements ov7:02104CC0 ds wishShopModeIn
   The next mode comes in. */
void wishShopModeIn(WishShop *self)
{
    updateCoins();
    menuPagesPageIn(self);
}

/* @implements ov7:02104CD8 ds wishShopModeOut
   The mode goes out. */
void wishShopModeOut(WishShop *self)
{
    updateCoins();
    menuPagesPageOut(self);
}

/* @implements ov7:02104CF0 ds wishShopRun
   A frame of the mode that runs. */
void wishShopRun(WishShop *self)
{
    updateCoins();
    menuPagesControl(self);
}

/* @implements ov7:02104D08 ds wishShopMakerDestroy
   Takes the maker of the shop out of the list of screens. */
ScreenMaker *wishShopMakerDestroy(ScreenMaker *self)
{
    sceneMakerDestroy(self);
    return self;
}

/* @implements ov7:02104D14 ds wishShopMake
   Makes the shop. */
WishShop *wishShopMake(void)
{
    WishShop *self = (WishShop *) objectNew(sizeof(WishShop));
    if (self) {
        menuPagesInit(self);
        *(void **) self = vtWishShop;
        bgSetInit(&self->backMain);
        bgSetInit(&self->backSub);
        mainSceneInit(&self->scene);
    }
    return self;
}

/* @implements ov7:02108C0C ds wishShopMakerInitGlobal
   Before the game starts: enters the shop in the list of screens as number 0x11. */
void wishShopMakerInitGlobal(void)
{
    sceneMakerInit(&wishShopMaker, wishShopDescription);
    wishShopMakerStatics.maker.vt = vtWishShopMakerInitGlobal;
    __register_global_object(&wishShopMaker, (NitroDtor) wishShopMakerDestroy, &wishShopMakerLink);
}
}
