/* wishicons.cpp: the player's icon in the wish shop: the board to draw one on, and the list of the icons on the card and
   of the game's own, where one is chosen, edited, copied or erased. The list also stops the change of mode until the
   card has been read or written, and the mode where things are unlocked ends this file. */
#include "ds.h"
#include "nitro.h"
#include "wishshop.h"

#define CARD_ICONS 1                            /* the kind of file on the card */
#define ICON_PIXELS 0x200
#define ICON_FILE 0x220
#define ICONS_MOST 6
#define ICON_BUILT_IN 0xFFE0                    /* the slots from here on are the game's own pictures */

extern "C" {
extern const MenuState iconsEditLeave;          /* five times wishIconListLeave */
extern const MenuState iconsRedrawLeave;
extern const MenuState iconsNewLeave;
extern const MenuState iconDrawnOut;          /* the base's way out of a mode */
extern const MenuState iconsBackLeave;
extern const MenuState iconsLeftDarken;          /* wishIconListDarken */
extern u8 vtIconList[];

void shopGoBack(UnlockList *self);           /* the player wants to leave */

/* A saved picture is freed by the block it was read in. */
static inline void cardDataFree(void *data)
{
    heapFree(saveDataGetFile(data));
}

/* The first icon ends the setting up of the player: saves it and goes to the main menu. */
static inline void finishSetup(WishShop *self)
{
    progressSetWizpigAmulet(gameProgress, 4);
    saveGame();
    self->nextScreen = 0x7E;
    menuPagesTurn(self);
}

/* @implements ov7:02105294 ds wishIconDrawStart
   Opens the drawing board, with the icon to be edited on it and what was drawn but not saved. */
void wishIconDrawStart(WishShop *self)
{
    menuPageAddBack(self, 1);
    self->help = 0x587;
    wishShopUpdateModels(self);
    self->board = (DrawingBoard *) objectListMakeOwn(gObjects, 0xF2, 1, 0, 0, 0);
    iconPainterSetUp(self->board, 1, 0x61E);
    if (self->slot != NO_SLOT) {
        u8 *data = (u8 *) saveReadFile(CARD_ICONS, self->slot);
        u8 *picture = data + 0xC;
        iconPainterSetPixels(self->board, picture + ((SavedPicture *) picture)->pixels, ICON_PIXELS, 1);
        cardDataFree(data);
    }
    if (self->image) {
        u8 *picture = (u8 *) self->image + 0xC;
        iconPainterSetPixels(self->board, picture + ((SavedPicture *) picture)->pixels, ICON_PIXELS, 0);
        heapFree(self->image);
        self->image = NULL;
    }
    self->drawing = 1;
}

/* @implements ov7:02105350 ds wishIconDrawUpdate
   A frame of the drawing: when the board is done, or the player goes back, the picture is taken from it and the list
   follows, with the question whether to save. */
void wishIconDrawUpdate(WishShop *self)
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
            u8 *pixels = NULL;
            self->image = spriteFileMake(0x20, 0x20, 0, &pixels);
            iconPainterGetPixels(self->board, pixels, ICON_PIXELS);
            if (back == TRUE)
                self->listStep = LIST_LEAVE;
            else
                self->listStep = LIST_SAVE;
        }
        wishShopSetNextMode(self, MODE_ICON_LIST, TRUE);
        wishListSay(self);
        menuPageSetState(self, iconDrawnOut);
    }
}

/* @implements ov7:02105408 ds wishIconDrawEnd
   Takes the drawing board away. */
void wishIconDrawEnd(WishShop *self)
{
    if (self->board) {
        objectKill(self->board);
        self->board = NULL;
    }
}

/* @implements ov7:02105424 ds wishListSay
   What the genie says to the step of a list of pictures; in the steps without a text it is silent. */
void wishListSay(WishShop *self)
{
    s32 text;
    switch (self->listStep) {
    case LIST_MANAGE:
        text = 0x1134;
        break;
    case LIST_FULL:
        text = 0x1133;
        break;
    case LIST_CHOOSE:
        if (progressGetWizpigAmulet(gameProgress) < 4)
            text = 0x1221;
        else
            text = 0x1130;
        break;
    case LIST_LEAVE:
        text = 0x1439;
        break;
    case LIST_DELETE:
        text = 0x10E1;
        break;
    case LIST_MENU:
        text = 0x148E;
        break;
    case LIST_NO_ROOM:
        text = 0x14B0;
        break;
    default:
        text = 0;
        break;
    }
    if (text != 0) {
        showItemSetText(self->genie, TRUE);
        self->genie->text = text;
    } else {
        showItemSetText(self->genie, FALSE);
    }
}

/* @implements ov7:021054D4 ds wishListReset
   The next list of pictures begins at its top, without a picture in hand. */
void wishListReset(WishShop *self)
{
    self->listStep = LIST_CHOOSE;
    self->drawing = 0;
    self->slot = NO_SLOT;
    self->copiedSlot = NO_SLOT;
    self->listScroll = 0;
}

/* @implements ov7:021054FC ds wishIconThumbnail
   Makes the sprite of an icon of the list. */
Sprite *wishIconThumbnail(PictureList *list, void *image)
{
    Sprite *sprite = spriteListAddFile(gSprites, image, 0x61E, 0, 0, 1);
    spriteSetFlags(sprite, 0x400000);
    return sprite;
}

/* @implements ov7:0210552C ds wishIconMark
   Makes the frame round the icon that is the player's. */
Sprite *wishIconMark(PictureList *list)
{
    return spriteListAdd(gSprites, 0x1084, 0x61E, 1);
}

/* @implements ov7:0210554C ds wishIconSetChosen
   Makes the icon of a slot the player's. */
void wishIconSetChosen(PictureList *list, s32 slot)
{
    gameOptions.icon = slot;
}

/* @implements ov7:02105558 ds wishIconGetChosen
   The slot of the player's icon. */
s32 wishIconGetChosen(PictureList *list)
{
    return gameOptions.icon;
}

/* @implements ov7:02105564 ds wishIconTouched
   The sound for an icon that has been touched. */
void wishIconTouched(PictureList *list, s32 slot, BOOL again)
{
    if (gameOptions.icon == slot && again)
        soundMenuBack();
    else
        soundMenuChoose();
}

/* @implements ov7:02105584 ds wishIconIsBuiltIn
   Is it one of the game's own icons? */
BOOL wishIconIsBuiltIn(PictureList *list, s32 slot)
{
    if (slot >= ICON_BUILT_IN)
        return TRUE;
    return FALSE;
}

/* @implements ov7:02105598 ds wishIconListStart
   Makes the list of the icons: the player's own, up to six, and the game's. A new one can be drawn unless one that has
   been drawn waits to be saved. */
void wishIconListStart(WishShop *self)
{
    PictureListSetup setup;
    s32 count;
    u16 slots[3];
    PictureSection sections[2];
    self->list = NULL;
    self->menu = NULL;
    self->task = NULL;
    self->dialog = NULL;
    self->copiedSlot = NO_SLOT;
    MI_CpuFill8(slots, 0, sizeof(slots));
    saveReadLetters1(slots, &count);
    menuPageAddBack(self, 1);
    u8 canAdd = TRUE;
    if (self->listStep == LIST_LEAVE || self->listStep == LIST_SAVE)
        canAdd = FALSE;
    sections[0].text = 0x129C;
    sections[0].count = ICONS_MOST;
    sections[0].most = ICONS_MOST;
    sections[1].text = 0x129D;
    sections[1].count = 1;
    setup.left = 0x28;
    setup.right = 0x28;
    setup.top = 0x34;
    setup.bottom = 0x24;
    setup.rows = 2;
    setup.columns = 3;
    setup.width = 0x20;
    setup.height = 0x20;
    setup.kind = CARD_ICONS;
    setup.sectionCount = 2;
    setup.sections = sections;
    setup.cursorGap = 4;
    setup.canAdd = canAdd;
    setup.section = 0;
    setup.scroll = self->listScroll;
    setup.owner = NULL;
    setup.thumbnail = wishIconThumbnail;
    setup.mark = wishIconMark;
    setup.setChosen = wishIconSetChosen;
    setup.getChosen = wishIconGetChosen;
    setup.touched = wishIconTouched;
    setup.isBuiltIn = wishIconIsBuiltIn;
    PictureList *list = (PictureList *) objectNewTagged(sizeof(PictureList), 0x2E);
    if (list) {
        itemGridInitEmpty(list);
        *(void **) list = vtIconList;
    }
    self->list = list;
    itemGridSetup(self->list, &setup);
    if (count)
        itemGridSetMarked(self->list, slots, count);
    wishListSay(self);
}

/* @implements ov7:021056B0 ds wishIconListUpdate
   A frame of the list of icons, by its step: choosing, the question what to do with an icon, copying one of the game's
   own to the card, erasing, saving what has been drawn, and looking after the saved data when the card is full. When
   writing fails the step stays the same with the drawing thrown away already. */
void wishIconListUpdate(WishShop *self)
{
    s32 x, y;
    menuPageGetTouch(self, &x, &y);
    switch (self->listStep) {
    case LIST_CHOOSE:
        if (!self->backButton)
            menuPageAddBack(self, 1);
        if (menuPageIsBack(self, x, y) && itemGridIsReady(self->list)) {
            soundMenuBack();
            if (progressGetWizpigAmulet(gameProgress) < 4) {
                wishShopSetNextMode(self, MODE_NAME, TRUE);
            } else {
                wishShopSetNextMode(self, MODE_PAGES, FALSE);
                saveGameLater();
            }
            wishShopSetPage(self, PAGE_PERSONALISE);
            menuPageSetState(self, iconsBackLeave);
            itemGridClose(self->list);
        }
        if (!self->list->update(x, y)) {
            self->slot = self->list->picked;
            self->listScroll = self->list->scroll;
            if (progressGetWizpigAmulet(gameProgress) < 4) {
                if (progressGetWizpigAmulet(gameProgress) < 4 && self->slot != NO_SLOT) {
                    if (self->slot < ICON_BUILT_IN) {
                        gameOptions.icon = self->slot;
                        finishSetup(self);
                    } else {
                        itemGridClose(self->list);
                        self->listStep = LIST_COPY;
                        wishListSay(self);
                    }
                } else {
                    itemGridClose(self->list);
                    self->listStep = LIST_MENU;
                }
            } else {
                BOOL ask = FALSE;
                if (gameOptions.icon != self->list->picked)
                    ask = TRUE;
                if (!itemGridIsSelectedMarked(self->list))
                    ask = TRUE;
                if (ask == TRUE) {
                    itemGridClose(self->list);
                    self->listStep = LIST_MENU;
                }
            }
        }
        break;
    case LIST_MENU:
        self->list->update(x, y);
        if (itemGridIsClosed(self->list) == TRUE) {
            if (self->list->picked == NO_SLOT) {
                wishShopSetNextMode(self, MODE_ICON, TRUE);
                wishShopSetPage(self, PAGE_PERSONALISE);
                menuPageSetState(self, iconsNewLeave);
                break;
            }
            if (!self->menu) {
                u32 size;
                wishListSay(self);
                u16 choices = 0;
                if (self->list->section == 1) {
                    choices |= 1 << PICTURE_ERASE | 1 << PICTURE_FAVOURITE;
                } else {
                    if (gameOptions.icon != self->list->picked)
                        choices |= 1 << PICTURE_FAVOURITE;
                    if (!itemGridIsSelectedMarked(self->list))
                        choices |= 1 << PICTURE_EDIT | 1 << PICTURE_ERASE;
                }
                void *data = saveFileRead(CARD_ICONS, self->list->picked, &size);
                void *image = heapAlloc(size, 0xD);
                MI_CpuCopy8(data, image, size);
                cardDataFree(data);
                PictureMenu *menu = (PictureMenu *) objectNewTagged(sizeof(PictureMenu), 0x2E);
                if (menu)
                    menu = pictureMenuInit(menu, choices, image, 0);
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
                    wishListSay(self);
                    break;
                case PICTURE_EDIT:
                    wishShopSetNextMode(self, MODE_ICON, TRUE);
                    wishShopSetPage(self, PAGE_PERSONALISE);
                    menuPageSetState(self, iconsEditLeave);
                    break;
                case PICTURE_FAVOURITE:
                    if (self->list->section == 0) {
                        wishIconSetChosen(NULL, self->list->picked);
                        saveGameLater();
                        self->listStep = LIST_CHOOSE;
                        wishListSay(self);
                        itemGridOpen(self->list);
                    } else {
                        self->listStep = itemGridGetTabCount(self->list, 0) < ICONS_MOST ? LIST_COPY : LIST_NO_ROOM;
                        wishListSay(self);
                    }
                    break;
                case 0:
                default:
                    self->listStep = LIST_CHOOSE;
                    wishListSay(self);
                    itemGridOpen(self->list);
                    break;
                }
                wishPictureMenuDelete(self);
            }
        }
        break;
    case LIST_NO_ROOM:
        self->list->update(x, y);
        if (itemGridIsClosed(self->list) == TRUE) {
            if (!self->dialog) {
                wishDialogOpen(self, 0x14B0);
                yesNoMakeSingle(self->dialog);
            }
            wishDialogTryBack(self, x, y);
            yesNoUpdate(self->dialog);
            if (self->dialog->state == 0) {
                self->listStep = LIST_CHOOSE;
                itemGridOpen(self->list);
                wishListSay(self);
                wishDialogDelete(self);
            }
        }
        break;
    case LIST_COPY:
        self->list->update(x, y);
        if (itemGridIsClosed(self->list) == TRUE) {
            if (!self->dialog)
                wishDialogOpen(self, 0x1427);
            wishDialogTryBack(self, x, y);
            yesNoUpdate(self->dialog);
            if (self->dialog->state == 0) {
                switch (self->dialog->answer) {
                case 1: {
                    u32 size;
                    void *data = saveFileRead(CARD_ICONS, self->list->picked, &size);
                    void *image = heapAlloc(size, 0x2E);
                    MI_CpuCopy8(data, image, size);
                    cardDataFree(data);
                    self->copiedSlot = saveBeginFile(CARD_ICONS, image, size, NO_PICTURE, 0);
                    if (self->copiedSlot != NO_SLOT)
                        self->listStep = LIST_COPYING;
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
        }
        break;
    case LIST_COPYING:
        if (!saveIsBusy()) {
            wishIconSetChosen(NULL, self->copiedSlot);
            saveGameLater();
            self->copiedSlot = NO_SLOT;
            if (progressGetWizpigAmulet(gameProgress) < 4) {
                finishSetup(self);
            } else {
                self->listStep = LIST_CHOOSE;
                wishListSay(self);
                itemGridOpen(self->list);
                itemGridReload(self->list);
            }
        }
        break;
    case LIST_DELETE:
        if (!self->dialog)
            wishDialogOpen(self, 0x149F);
        wishDialogTryBack(self, x, y);
        yesNoUpdate(self->dialog);
        if (self->dialog->state == 0) {
            switch (self->dialog->answer) {
            case 1: {
                if (gameOptions.icon == self->list->picked)
                    gameOptions.icon = NO_PICTURE;
                CardList *files = savesGetDir(CARD_ICONS);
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
    case LIST_SAVE: {
        s32 slot = saveBeginFile(CARD_ICONS, self->image, ICON_FILE, self->slot, 0);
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
            if (progressGetWizpigAmulet(gameProgress) < 4) {
                gameOptions.icon = self->slot;
                finishSetup(self);
            } else {
                if (gameOptions.icon == NO_PICTURE)
                    gameOptions.icon = self->slot;
                self->listStep = LIST_CHOOSE;
                itemGridReload(self->list);
                itemGridOpen(self->list);
                wishListSay(self);
            }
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
                wishListSay(self);
                break;
            case 0:
            case 2:
            default:
                self->listStep = LIST_CHOOSE;
                itemGridOpen(self->list);
                wishImageFree(self);
                wishListSay(self);
                break;
            }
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
            if (!self->manager->asking) {
                if (!savedViewerIsBusy(self->manager)) {
                    soundMenuBack();
                    wishManagerDelete(self);
                    if (self->copiedSlot != NO_SLOT) {
                        self->listStep = LIST_COPY;
                        self->copiedSlot = NO_SLOT;
                    } else if (self->slot == NO_SLOT) {
                        self->listStep = LIST_CHOOSE;
                        itemGridOpen(self->list);
                    } else {
                        self->listStep = LIST_SAVE;
                    }
                    wishListSay(self);
                } else {
                    soundMenuDenied();
                }
            } else {
                soundMenuBack();
                savedViewerSetAsking(self->manager, 0);
            }
        }
        if (self->manager)
            savedViewerUpdate(self->manager, x, y);
        break;
    case LIST_LEAVE:
        if (!self->dialog)
            wishDialogOpen(self, 0x10E1);
        if (menuPageIsBack(self, x, y) && self->dialog->state == 1)
            yesNoAnswerNo(self->dialog);
        if (yesNoUpdate(self->dialog) && self->dialog->state == 0) {
            switch (self->dialog->answer) {
            case 0:
                break;
            case 1:
                self->listStep = LIST_CHOOSE;
                wishListSay(self);
                itemGridOpen(self->list);
                wishImageFree(self);
                break;
            case 2:
                wishShopSetNextMode(self, MODE_ICON, TRUE);
                wishShopSetPage(self, PAGE_PERSONALISE);
                menuPageSetState(self, iconsRedrawLeave);
                break;
            }
            wishDialogDelete(self);
        }
        break;
    }
}

/* @implements ov7:02106234 ds wishIconListEnd
   Takes the list away; unless an icon is drawn next, the list begins at its top the next time. */
void wishIconListEnd(WishShop *self)
{
    wishListDelete(self);
    if (self->nextMode != MODE_ICON)
        wishListReset(self);
}

/* The coins at the top of the screen go on by themselves while the base menu works. */
static inline void updateCoins(void)
{
    if (hudGet())
        hudUpdate();
}

/* @implements ov7:02106268 ds wishIconListLeave
   The list slides out; then the screen goes dark, or the next mode comes once the card is free. */
void wishIconListLeave(WishShop *self)
{
    if (self->firstFrame)
        saveDoLater();
    updateCoins();
    self->list->update(0, 0);
    menuPageSlideOut(self);
    if (self->darken) {
        if (self->slide == self->slideTarget)
            menuPageSetState(self, iconsLeftDarken);
    } else if (self->slide == self->slideTarget && !saveIsBusy()) {
        menuPagesTurn(self);
    }
}

/* @implements ov7:021062E4 ds wishIconListDarken
   The screen goes dark behind the list; then the next mode comes once the card is free. */
void wishIconListDarken(WishShop *self)
{
    if (self->firstFrame) {
        self->fadeSpeed = 0x19A;
        gameSceneFadeOutSub(self, 0);
    }
    updateCoins();
    gameSceneFade(self);
    if (!gameSceneIsFading(self) && !saveIsBusy())
        menuPagesTurn(self);
}

/* @implements ov7:0210632C ds wishUnlockStart
   Starts the list of the things that can be unlocked. */
void wishUnlockStart(WishShop *self)
{
    menuPageAddBack(self, 1);
    self->help = 0x59E;
    self->unlocks = (UnlockList *) objectListMakeOwn(gObjects, 0xF4, 1, 0, 0, 0);
}

/* @implements ov7:02106368 ds wishUnlockUpdate
   A frame of that list: the genie says what the list wants said, and the first page follows it. */
void wishUnlockUpdate(WishShop *self)
{
    s32 x, y;
    wishShopUpdateModels(self);
    hudUpdate();
    if (menuPageGetTouch(self, &x, &y) && menuPageIsBack(self, x, y))
        shopGoBack(self->unlocks);
    if (self->unlocks->done) {
        objectKill(self->unlocks);
        self->nextMode = MODE_PAGES;
        menuPagesTurn(self);
        wishShopSetPage(self, PAGE_ROOT);
    }
    self->help = self->unlocks->text;
    self->genie->text = self->help;
    savingSignSetPos(gSavingSign, 0x55, 0xA);
    savingSignUpdate(gSavingSign, 1);
}

/* @implements ov7:02106408 ds wishUnlockEnd
   Nothing is left to do. */
void wishUnlockEnd(WishShop *self)
{
}
}
