/* wishbillboards.cpp: the player's billboard in the wish shop: the board to draw one on, and the list of the billboards
   on the card, where one is chosen, edited or erased. The icons have the same two modes in wishicons.cpp; here there
   are no pictures of the game's own and nothing is copied. */
#include "ds.h"
#include "nitro.h"
#include "wishshop.h"

#define CARD_BILLBOARDS 6                       /* the kind of file on the card */
#define BILLBOARD_FILE 0x800
#define BILLBOARDS_MOST 6

extern "C" {
extern const MenuState billboardsRedrawLeave;          /* four times wishBillboardListLeave */
extern const MenuState billboardsEditLeave;
extern const MenuState billboardsNewLeave;
extern const MenuState billboardsBackLeave;
extern const MenuState billboardDrawnOut;          /* the base's way out of a mode */
extern const MenuState billboardsLeftDarken;          /* wishBillboardListDarken */

/* A saved picture is freed by the block it was read in. */
static inline void cardDataFree(void *data)
{
    heapFree(saveDataGetFile(data));
}

/* @implements ov7:02106D90 ds wishBillboardDrawStart
   Opens the drawing board, with the billboard to be edited on it and what was drawn but not saved. */
void wishBillboardDrawStart(WishShop *self)
{
    menuPageAddBack(self, 1);
    self->help = 0x148D;
    wishShopUpdateModels(self);
    self->board = (DrawingBoard *) objectListMakeOwn(gObjects, 0xF2, 1, 0, 0, 0);
    iconPainterSetUp(self->board, 0, 0x61E);
    if (self->slot != NO_SLOT) {
        void *data = saveReadFile(CARD_BILLBOARDS, self->slot);
        iconPainterSetPicture(self->board, data, BILLBOARD_FILE, 1);
        cardDataFree(data);
    }
    if (self->image) {
        iconPainterSetPicture(self->board, self->image, BILLBOARD_FILE, 0);
        heapFree(self->image);
        self->image = NULL;
    }
    self->drawing = 1;
}

/* @implements ov7:02106E40 ds wishBillboardDrawUpdate
   A frame of the drawing: when the board is done, or the player goes back, the picture is taken from it and the list
   follows, with the question whether to save. */
void wishBillboardDrawUpdate(WishShop *self)
{
    s32 x, y;
    menuPageGetTouch(self, &x, &y);
    BOOL back = FALSE;
    if (menuPageIsBack(self, x, y)) {
        soundMenuBack();
        back = TRUE;
        iconPainterFinish(self->board);
    }
    if (self->drawing == 1 && self->board->done == 1) {
        if (!iconPainterIsChanged(self->board)) {
            self->listStep = LIST_CHOOSE;
        } else {
            self->image = heapAlloc(BILLBOARD_FILE, 0);
            iconPainterGetPicture(self->board, self->image, BILLBOARD_FILE);
            if (back == TRUE)
                self->listStep = LIST_LEAVE;
            else
                self->listStep = LIST_SAVE;
        }
        wishShopSetNextMode(self, MODE_BILLBOARD_LIST, TRUE);
        wishListSay(self);
        menuPageSetState(self, billboardDrawnOut);
    }
}

/* @implements ov7:02106EF4 ds wishBillboardDrawEnd
   Takes the drawing board away. */
void wishBillboardDrawEnd(WishShop *self)
{
    if (self->board) {
        objectKill(self->board);
        self->board = NULL;
    }
}

/* @implements ov7:02106F10 ds wishBillboardThumbnail
   Makes the sprite of a billboard of the list from its saved dots, which it frees. */
Sprite *wishBillboardThumbnail(PictureList *list, void *pixels)
{
    void *image = NULL;
    imageMakeTiles(pixels, 0x40, 0x40, &image);
    heapFree(pixels);
    Sprite *sprite = spriteListAddFile(gSprites, image, 0x61E, 0, 0, 1);
    spriteSetFlags(sprite, 0x400000);
    return sprite;
}

/* @implements ov7:02106F58 ds wishBillboardMark
   Makes the frame round the billboard that is the player's, twice the size of the icons'. */
Sprite *wishBillboardMark(PictureList *list)
{
    Sprite *sprite = spriteListAdd(gSprites, 0x1084, 0x61E, 1);
    spriteSetSize(sprite, 0x2000, 0x2000, 0);
    return sprite;
}

/* @implements ov7:02106F88 ds wishBillboardSetChosen
   Makes the billboard of a slot the player's. */
void wishBillboardSetChosen(PictureList *list, s32 slot)
{
    gameOptions.billboard = slot;
}

/* @implements ov7:02106F94 ds wishBillboardGetChosen
   The slot of the player's billboard. */
s32 wishBillboardGetChosen(PictureList *list)
{
    return gameOptions.billboard;
}

/* @implements ov7:02106FA0 ds wishBillboardTouched
   The sound for a billboard that has been touched. */
void wishBillboardTouched(PictureList *list, s32 slot, BOOL again)
{
    if (gameOptions.billboard == slot && again)
        soundMenuBack();
    else
        soundMenuChoose();
}

/* @implements ov7:02106FC0 ds wishBillboardListStart
   Makes the list of the player's billboards, up to six. A new one can be drawn unless one that has been drawn waits to
   be saved. */
void wishBillboardListStart(WishShop *self)
{
    PictureListSetup setup;
    s32 count;
    u16 slots[3];
    PictureSection sections[1];
    self->list = NULL;
    self->menu = NULL;
    self->task = NULL;
    self->dialog = NULL;
    MI_CpuFill8(slots, 0, sizeof(slots));
    saveReadLetters6(slots, &count);
    menuPageAddBack(self, 1);
    u8 canAdd = TRUE;
    if (self->listStep == LIST_LEAVE || self->listStep == LIST_SAVE)
        canAdd = FALSE;
    sections[0].text = 0x1435;
    sections[0].count = BILLBOARDS_MOST;
    sections[0].most = BILLBOARDS_MOST;
    setup.left = 0x2C;
    setup.right = 0x2C;
    setup.top = 0x42;
    setup.bottom = 0x40;
    setup.rows = 1;
    setup.columns = 2;
    setup.width = 0x40;
    setup.height = 0x40;
    setup.kind = CARD_BILLBOARDS;
    setup.sectionCount = 1;
    setup.sections = sections;
    setup.cursorGap = 0xC;
    setup.canAdd = canAdd;
    setup.section = 0;
    setup.scroll = self->listScroll;
    setup.owner = NULL;
    setup.thumbnail = wishBillboardThumbnail;
    setup.mark = wishBillboardMark;
    setup.setChosen = wishBillboardSetChosen;
    setup.getChosen = wishBillboardGetChosen;
    setup.touched = wishBillboardTouched;
    setup.isBuiltIn = NULL;
    PictureList *list = (PictureList *) objectNewTagged(sizeof(PictureList), 0x2E);
    if (list)
        list = (PictureList *) itemGridInit(list, &setup);
    self->list = list;
    if (count)
        itemGridSetMarked(self->list, slots, count);
    wishListSay(self);
}

/* @implements ov7:021070B0 ds wishBillboardListUpdate
   A frame of the list of billboards, by its step: choosing, the question what to do with one, erasing, saving what has
   been drawn, and looking after the saved data when the card is full. When writing fails the step stays the same with
   the drawing thrown away already. */
void wishBillboardListUpdate(WishShop *self)
{
    s32 x, y;
    menuPageGetTouch(self, &x, &y);
    switch (self->listStep) {
    case LIST_CHOOSE:
        if (menuPageIsBack(self, x, y) && itemGridIsReady(self->list)) {
            wishShopSetNextMode(self, MODE_PAGES, FALSE);
            wishShopSetPage(self, PAGE_PERSONALISE);
            menuPageSetState(self, billboardsBackLeave);
            itemGridClose(self->list);
            soundMenuBack();
        }
        if (!self->list->update(x, y)) {
            u16 choices = 0;
            if (gameOptions.billboard != self->list->picked)
                choices |= 1 << PICTURE_FAVOURITE;
            if (!itemGridIsSelectedMarked(self->list))
                choices |= 1 << PICTURE_EDIT | 1 << PICTURE_ERASE;
            if (choices) {
                itemGridClose(self->list);
                self->listStep = LIST_MENU;
            }
        }
        break;
    case LIST_MENU:
        self->list->update(x, y);
        if (itemGridIsClosed(self->list) == TRUE) {
            if (self->list->picked == NO_SLOT) {
                wishShopSetNextMode(self, MODE_BILLBOARD, TRUE);
                wishShopSetPage(self, PAGE_PERSONALISE);
                self->slot = NO_SLOT;
                self->listScroll = self->list->scroll;
                menuPageSetState(self, billboardsNewLeave);
                break;
            }
            if (!self->menu) {
                u32 size;
                wishListSay(self);
                u16 choices = 0;
                if (gameOptions.billboard != self->list->picked)
                    choices |= 1 << PICTURE_FAVOURITE;
                if (!itemGridIsSelectedMarked(self->list))
                    choices |= 1 << PICTURE_EDIT | 1 << PICTURE_ERASE;
                void *data = saveFileRead(CARD_BILLBOARDS, self->list->picked, &size);
                void *image = NULL;
                imageMakeTiles(data, 0x40, 0x40, &image);
                cardDataFree(data);
                PictureMenu *menu = (PictureMenu *) objectNewTagged(sizeof(PictureMenu), 0x2E);
                if (menu)
                    menu = pictureMenuInit(menu, choices, image, 1);
                self->menu = menu;
            }
            if (menuPageIsBack(self, x, y) && self->menu->state == 1) {
                pictureMenuCancel(self->menu);
                soundMenuBack();
            }
            if (pictureMenuUpdate(self->menu, x, y) == TRUE && self->menu->state == 0) {
                switch (pictureMenuAnswer(self->menu)) {
                case PICTURE_ERASE:
                    self->listStep = LIST_DELETE;
                    break;
                case PICTURE_EDIT:
                    wishShopSetNextMode(self, MODE_BILLBOARD, TRUE);
                    wishShopSetPage(self, PAGE_PERSONALISE);
                    self->slot = self->list->picked;
                    self->listScroll = self->list->scroll;
                    menuPageSetState(self, billboardsEditLeave);
                    break;
                case PICTURE_FAVOURITE:
                    wishBillboardSetChosen(NULL, self->list->picked);
                    saveGameLater();
                    self->listStep = LIST_CHOOSE;
                    itemGridOpen(self->list);
                    break;
                case 0:
                default:
                    self->listStep = LIST_CHOOSE;
                    itemGridOpen(self->list);
                    break;
                }
                wishListSay(self);
                wishPictureMenuDelete(self);
            }
        }
        break;
    case LIST_DELETE:
        if (!self->dialog)
            wishDialogOpen(self, 0x14D7);
        wishDialogTryBack(self, x, y);
        yesNoUpdate(self->dialog);
        if (self->dialog->state == 0) {
            switch (self->dialog->answer) {
            case 1: {
                if (gameOptions.billboard == self->list->picked)
                    gameOptions.billboard = NO_PICTURE;
                CardList *files = savesGetDir(CARD_BILLBOARDS);
                self->task = savesDelete(&files->files[saveDirFind(files, self->list->picked)]);
                saveDirFree(files);
                self->listStep = LIST_DELETING;
                break;
            }
            case 0:
            case 2:
            default:
                self->listStep = LIST_CHOOSE;
                itemGridOpen(self->list);
                break;
            }
            wishListSay(self);
            wishDialogDelete(self);
        }
        break;
    case LIST_DELETING:
        if (savesStepDelete(&self->task) && saveChipGetState() == 2) {
            self->task = NULL;
            self->listStep = LIST_CHOOSE;
            wishListSay(self);
            itemGridOpen(self->list);
            itemGridReload(self->list);
        }
        break;
    case LIST_LEAVE:
        if (!self->dialog)
            wishDialogOpen(self, 0x10E1);
        wishDialogTryBack(self, x, y);
        if (yesNoUpdate(self->dialog) && self->dialog->state == 0) {
            switch (self->dialog->answer) {
            case 1:
                self->listStep = LIST_CHOOSE;
                wishListSay(self);
                itemGridOpen(self->list);
                wishImageFree(self);
                break;
            case 0:
            case 2:
            default:
                wishShopSetNextMode(self, MODE_BILLBOARD, TRUE);
                wishShopSetPage(self, PAGE_PERSONALISE);
                menuPageSetState(self, billboardsRedrawLeave);
                break;
            }
            wishListSay(self);
            wishDialogDelete(self);
        }
        break;
    case LIST_SAVE: {
        s32 slot = saveBeginFile(CARD_BILLBOARDS, self->image, BILLBOARD_FILE, self->slot, 0);
        self->image = NULL;
        if (slot != NO_SLOT) {
            self->slot = slot;
            self->listStep = LIST_SAVING;
        }
        wishListSay(self);
        break;
    }
    case LIST_SAVING:
        if (!self->savingText)
            wishSavingShow(self);
        if (saveIsBusy()) {
            spritePlay(self->savingPicture, FX_ONE);
        } else {
            wishSavingHide(self);
            if (gameOptions.billboard == NO_PICTURE)
                gameOptions.billboard = self->slot;
            self->listStep = LIST_CHOOSE;
            itemGridReload(self->list);
            itemGridOpen(self->list);
            wishListSay(self);
        }
        break;
    case LIST_FULL:
        if (!self->dialog)
            wishDialogOpen(self, 0x112F);
        wishDialogTryBack(self, x, y);
        yesNoUpdate(self->dialog);
        if (self->dialog->state == 0) {
            switch (self->dialog->answer) {
            case 1:
                self->listStep = LIST_MANAGE;
                break;
            case 0:
            case 2:
            default:
                self->listStep = LIST_CHOOSE;
                itemGridOpen(self->list);
                wishImageFree(self);
                break;
            }
            wishListSay(self);
            wishDialogDelete(self);
        }
        break;
    case LIST_MANAGE:
        if (!self->manager) {
            SaveManager *manager = (SaveManager *) objectNewTagged(sizeof(SaveManager), 0x2E);
            if (manager)
                manager = (SaveManager *) savedViewerInit(manager, 1, 0, &self->slide);
            self->manager = manager;
        }
        if (menuPageIsBack(self, x, y)) {
            if (!savedViewerIsBusy(self->manager)) {
                soundMenuBack();
                wishManagerDelete(self);
                if (self->slot != NO_SLOT) {
                    self->listStep = LIST_SAVE;
                } else {
                    self->listStep = LIST_CHOOSE;
                    itemGridOpen(self->list);
                }
                wishListSay(self);
            } else {
                soundMenuDenied();
            }
        }
        if (self->manager)
            savedViewerUpdate(self->manager, x, y);
        break;
    }
}

/* @implements ov7:02107864 ds wishBillboardListEnd
   Takes the list away; unless a billboard is drawn next, the list begins at its top the next time. */
void wishBillboardListEnd(WishShop *self)
{
    wishListDelete(self);
    if (self->nextMode != MODE_BILLBOARD)
        wishListReset(self);
}

/* @implements ov7:02107898 ds wishBillboardListLeave
   The list slides out; then the screen goes dark, or the next mode comes once the card is free. */
void wishBillboardListLeave(WishShop *self)
{
    hudUpdate();
    if (self->firstFrame)
        saveDoLater();
    self->list->update(0, 0);
    menuPageSlideOut(self);
    if (self->darken) {
        if (self->slide == self->slideTarget)
            menuPageSetState(self, billboardsLeftDarken);
    } else if (self->slide == self->slideTarget && !saveIsBusy()) {
        menuPagesTurn(self);
    }
}

/* @implements ov7:0210790C ds wishBillboardListDarken
   The screen goes dark behind the list; then the next mode comes once the card is free. */
void wishBillboardListDarken(WishShop *self)
{
    hudUpdate();
    if (self->firstFrame)
        gameSceneFadeOutSub(self, 0);
    gameSceneFade(self);
    if (!gameSceneIsFading(self) && !saveIsBusy())
        menuPagesTurn(self);
}
}
