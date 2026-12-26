/* savefiles.cpp: page 0x10 of the front menu, the saved games. Three pictures stand on a circle, a full one for a place
   in use; the chosen one shows its player's name, the time played and the button that erases it. A button below them
   puts everything back as it left the factory. Both ask first. What stands on the screen follows `save`; the next one
   is made when the old one has slid away (saveSlide). */
#include "ds.h"
#include "nitro.h"
#include "frontmenu.h"

extern "C" {

enum { SAVE_NONE, SAVE_LIST, SAVE_ASK_ERASE, SAVE_ASK_RESET, SAVE_DONE };
#define NO_FILE (-1)
#define NAME_NONE 0xFFFF

extern s32 gameSlot;                          /* the saved game that is played */
extern s32 gSlotIcon;
extern u8 gPlayTime[];
extern struct { u8 pad0[0x32]; u16 emblem, portrait; } gPictures;
extern struct { u8 pad0[0x24]; s32 character; } gameChoices;
extern u8 gameProgress[];                         /* the progress in the game that is played */
extern u8 gRecords[];                         /* the best times */
extern void *gSprites;                        /* sprites */
extern void *gObjects;                        /* objects */

s32 fxWrap(s32 value, s32 low, s32 high);        /* wraps round */
void spriteListSetOrder(void *sprites, Sprite *sprite, s32 depth, s32 priority);
s32 objGetPriority(void);
void textCopy(const u16 *text, u16 *to);
void longTimeToAscii(u32 frames, void *text);     /* the time in letters */
void *heapAlloc(u32 size, s32 tag);
void recordsForget(void *times, s8 file);       /* forgets the records of a file */
void gameDrawCharacters(void);
void progressReset(void *progress);
u32 progressGetPlayed0(void *progress);              /* its frames up to now */
void saveLoadGameInto(s32 file, SaveMain *main, SaveTimes *times, SaveWorld *world);
BOOL saveIsBusy(void);                       /* a save is under way */
void saveDeleteGame(s32 file);                   /* erase */
void saveCommon(void);
u8 saveGetGames(void);
void playTimeKeep(void *self);
void menuLabelSetAscii(MenuLabel *self, const void *text, s32 font, s32 screen);
void savesOpen(void);
void savesErase(void);
void iconRingPos(FrontMenu *self, s32 n, fx32 *x, fx32 *y, s32 centreX, s32 centreY, s32 radius, s32 count);
void frontMenuCycleRing(FrontMenu *self);

void filesRead(FrontMenu *self);
void filesControl(FrontMenu *self, s32 x, s32 y);
void filesSlideTexts(FrontMenu *self);
void filesShow(FrontMenu *self, s32 file);
s32 filesFindAt(FrontMenu *self, s32 x, s32 y);
void filesMakeScreen(FrontMenu *self);
void filesSelect(FrontMenu *self, s32 file);
BOOL filesTextIsAt(FrontMenu *self, MenuLabel *text, s32 x, s32 y);

/* @implements ov2:020E3CF8 ds filesEnter */
void filesEnter(FrontMenu *self)
{
    menuPagesAddTitle(self);
    menuPageAddBack(self, 1);
    self->saveSlide = 0;
    self->save = SAVE_NONE;
    self->saveNext = SAVE_LIST;
    self->fileCount = 3;
    self->file = gameSlot;
    filesRead(self);
    spriteSetFlags(self->fileCursor->sprite, 0x40);
    filesMakeScreen(self);
    cornerCursorInit(&self->cursorFrame, 1);
    cornerCursorHide(&self->cursorFrame);
    self->showFiles = TRUE;
}

/* @implements ov2:020E3D70 ds filesRead */
void filesRead(FrontMenu *self)
{
    self->filesUsed = saveGetGames();
    for (s32 i = 0; i < 3; i++) {
        if (self->filesUsed & (1 << i))
            saveLoadGameInto(i, &self->saveMains[i], &self->saveTimes[i], &self->saveWorlds[i]);
    }
}

/* @implements ov2:020E3DC4 ds filesUpdate
   also puts the corners round the button that the A button would press */
void filesUpdate(FrontMenu *self)
{
    s32 x, y;
    if (self->readFiles) {
        filesRead(self);
        self->readFiles = FALSE;
    }
    switch (self->saveSlide) {
    case 1:
        if (glideStep(&self->out))
            self->saveSlide = 0;
        cornerCursorHide(&self->cursorFrame);
        break;
    case 2:
        if (glideStep(&self->out)) {
            filesMakeScreen(self);
            if (self->save == SAVE_DONE) {
                self->saveSlide = 0;
            } else {
                self->saveSlide = 1;
                self->out.value = 0x80000;
                self->out.target = 0;
            }
            cornerCursorHide(&self->cursorFrame);
        } else {
            cornerCursorHide(&self->cursorFrame);
        }
        break;
    case 0:
        if (menuPageGetTouch(self, &x, &y))
            filesControl(self, x, y);
        if (self->save == SAVE_DONE && !saveIsBusy()) {
            self->saveNext = SAVE_LIST;
            self->saveSlide = 2;
            filesRead(self);
            if (!self->filesUsed)
                frontMenuLeavePage(self);
        }
        if (self->nextPage != 0x10)
            break;
        switch (self->save) {
        case SAVE_NONE:
            break;
        case SAVE_LIST:
            if (self->showFiles) {
                filesSelect(self, self->file);
                filesShow(self, self->file);
                self->showFiles = FALSE;
            }
            if (self->file < self->fileCount) {
                if (self->filesUsed & (1 << self->file)) {
                    cornerCursorShow(&self->cursorFrame);
                    s32 width = menuLabelGetWidth(self->eraseButton);
                    s32 height = menuLabelGetHeight(self->eraseButton);
                    cornerCursorUpdate(&self->cursorFrame, 0xC6 - (width >> 1), 0x6E - (height >> 1), width, height);
                } else {
                    cornerCursorHide(&self->cursorFrame);
                }
            } else if (self->file == self->fileCount) {
                cornerCursorShow(&self->cursorFrame);
                s32 width = menuLabelGetWidth(self->resetButton);
                s32 height = menuLabelGetHeight(self->resetButton);
                cornerCursorUpdate(&self->cursorFrame, 0x80 - (width >> 1), 0xA5 - (height >> 1), width, height);
            }
            break;
        case SAVE_ASK_ERASE:
        case SAVE_ASK_RESET: {
            cornerCursorShow(&self->cursorFrame);
            s32 width = menuLabelGetWidth(self->answer);
            s32 height = menuLabelGetHeight(self->answer);
            cornerCursorUpdate(&self->cursorFrame, (self->answer->pos.x >> 12) - (width >> 1) - (width & 1),
                              (self->answer->pos.y >> 12) - (height >> 1) - (height & 1), width, height);
            break;
        }
        case SAVE_DONE:
            break;
        }
        break;
    }
    frontMenuCycleRing(self);
}

/* @implements ov2:020E4000 ds filesLeave */
void filesLeave(FrontMenu *self)
{
    self->saveNext = SAVE_NONE;
    filesMakeScreen(self);
    for (s32 i = 0; i < 3; i++)
        menuIconPointerRelease(&self->filePictures[i]);
    cornerCursorDestroy(&self->cursorFrame);
    self->file = gSlotIcon;
}

/* the records name a file by a number from -2 down */
static inline s8 fileCode(s32 file)
{
    if (file < 0)
        return -1;
    return -2 - file;
}

/* @implements ov2:020E4048 ds filesControl
   the pad goes round the three files and the button below; in a question it goes between yes and no */
void filesControl(FrontMenu *self, s32 x, s32 y)
{
    u16 keys = self->pad.pressed;
    s32 next = SAVE_NONE;
    BOOL pressed = FALSE;
    s32 step, file;
    if (keys & MENU_KEY_A)
        pressed = TRUE;
    switch (self->save) {
    case SAVE_LIST:
        step = 0;
        if (keys & (MENU_KEY_LEFT | MENU_KEY_DOWN))
            step = -1;
        else if (keys & (MENU_KEY_RIGHT | MENU_KEY_UP))
            step = 1;
        if (step) {
            s32 to = fxWrap(self->file + step, 0, 3);
            filesSelect(self, to);
            filesShow(self, to);
            soundMenuMove();
        }
        if (menuPageIsBack(self, x, y)) {
            soundMenuBack();
            frontMenuLeavePage(self);
            filesSlideTexts(self);
            cornerCursorHide(&self->cursorFrame);
            spriteSetFlags(self->fileCursor->sprite, 0x40);
            break;
        }
        if (!touchIsPressed() && !pressed)
            break;
        file = filesFindAt(self, x, y);
        if (file != NO_FILE) {
            if (file == self->file) {
                if (self->eraseButton)
                    goto erase;
                if (soundIsPlaying(self->moveSound))
                    soundStop(self->moveSound);
                self->moveSound = soundPlaySimple(27, 0x1000, 3, 0);
            } else {
                filesSelect(self, file);
                filesShow(self, file);
                soundMenuMove();
            }
        } else if (!self->eraseButton && pressed && self->file != self->fileCount) {
            if (soundIsPlaying(self->moveSound))
                soundStop(self->moveSound);
            self->moveSound = soundPlaySimple(27, 0x1000, 3, 0);
        } else if (filesTextIsAt(self, self->eraseButton, x, y) || (self->eraseButton && pressed)) {
        erase:
            next = SAVE_ASK_ERASE;
            soundMenuChoose();
            filesSlideTexts(self);
            spriteSetFlags(self->fileCursor->sprite, 0x40);
        } else if (filesTextIsAt(self, self->resetButton, x, y) || (self->file == self->fileCount && pressed)) {
            s32 count = self->fileCount;
            if (self->file == count) {
                next = SAVE_ASK_RESET;
                soundMenuChoose();
            } else {
                filesSelect(self, count);
                filesShow(self, count);
                spriteSetFlags(self->fileCursor->sprite, 0x40);
                soundMenuMove();
            }
        }
        break;
    case SAVE_ASK_RESET:
        if (keys & (MENU_KEY_LEFT | MENU_KEY_RIGHT)) {
            soundMenuMove();
            if (self->answer == self->yesButton)
                self->answer = self->noButton;
            else
                self->answer = self->yesButton;
        }
        if (menuPageIsBack(self, x, y)) {
            soundMenuBack();
            next = SAVE_LIST;
        } else if (touchIsPressed() || pressed) {
            if (filesTextIsAt(self, self->yesButton, x, y) || (pressed && self->answer == self->yesButton)) {
                if (self->answer == self->yesButton) {
                    soundMenuOpen();
                    progressReset(gameProgress);
                    gPictures.portrait = NAME_NONE;
                    gPictures.emblem = NAME_NONE;
                    gameChoices.character = 0;
                    gameDrawCharacters();
                    savesErase();
                    savesOpen();
                    next = SAVE_DONE;
                    gameSlot = NO_FILE;
                    if (self->chosenTitle) {
                        objectKill(self->chosenTitle);
                        self->chosenTitle = NULL;
                    }
                } else {
                    self->answer = self->yesButton;
                    soundMenuMove();
                }
            } else if (filesTextIsAt(self, self->noButton, x, y) || (pressed && self->answer == self->noButton)) {
                if (self->answer == self->noButton) {
                    soundMenuDenied();
                    next = SAVE_LIST;
                } else {
                    self->answer = self->noButton;
                    soundMenuMove();
                }
            }
        }
        break;
    case SAVE_ASK_ERASE:
        if (keys & (MENU_KEY_LEFT | MENU_KEY_RIGHT)) {
            soundMenuMove();
            if (self->answer == self->yesButton)
                self->answer = self->noButton;
            else
                self->answer = self->yesButton;
        }
        self->showFiles = TRUE;
        if (menuPageIsBack(self, x, y)) {
            soundMenuBack();
            next = SAVE_LIST;
        } else if (touchIsPressed() || pressed) {
            if (filesTextIsAt(self, self->yesButton, x, y) || (pressed && self->answer == self->yesButton)) {
                if (self->answer == self->yesButton) {
                    soundMenuOpen();
                    recordsForget(gRecords, fileCode(self->file));
                    gPictures.portrait = NAME_NONE;
                    gPictures.emblem = NAME_NONE;
                    saveDeleteGame(self->file);
                    if (gameSlot == self->file)
                        gameSlot = NO_FILE;
                    saveCommon();
                    next = SAVE_DONE;
                } else {
                    self->answer = self->yesButton;
                    soundMenuMove();
                }
            } else if (filesTextIsAt(self, self->noButton, x, y) || (pressed && self->answer == self->noButton)) {
                if (self->answer == self->noButton) {
                    soundMenuDenied();
                    next = SAVE_LIST;
                } else {
                    self->answer = self->noButton;
                    soundMenuMove();
                }
            }
        }
        break;
    }
    if (next) {
        self->saveNext = next;
        self->saveSlide = 2;
        self->out.target = 0x80000;
    }
}

/* @implements ov2:020E44E8 ds filesSlideTexts
   the texts of the chosen file stand still while one chooses; now they leave with the rest, to the right */
void filesSlideTexts(FrontMenu *self)
{
    if (self->eraseButton) {
        menuButtonSetProgress(self->eraseButton, &self->out);
        slideSet(&self->eraseButton->slide, SLIDE_RIGHT, 0, 0x1000);
        menuButtonSetProgress(self->fileName, &self->out);
        slideSet(&self->fileName->slide, SLIDE_RIGHT, 0, 0x1000);
        menuButtonSetProgress(self->fileTime, &self->out);
        slideSet(&self->fileTime->slide, SLIDE_RIGHT, 0, 0x1000);
    } else if (self->emptyText) {
        menuButtonSetProgress(self->emptyText, &self->out);
        slideSet(&self->emptyText->slide, SLIDE_RIGHT, 0, 0x1000);
    }
}

/* @implements ov2:020E4580 ds filesShow
   the name, the time played and the button that erases; or (EMPTY); nothing for the button below the files */
void filesShow(FrontMenu *self, s32 file)
{
    MenuLabel *label;
    if (file >= 0 && file < self->fileCount) {
        menuLabelPointerRelease(&self->fileName);
        menuLabelPointerRelease(&self->fileTime);
        menuLabelPointerRelease(&self->eraseButton);
        menuLabelPointerRelease(&self->emptyText);
        if (self->filesUsed & (1 << file)) {
            u16 *name = (u16 *) heapAlloc(0x16, 0x15);
            void *time = heapAlloc(0x28, 0x15);
            fx32 over;
            u32 frames;
            const u16 *text;

            label = (MenuLabel *) objectListMakeOwn(&self->objects, MENU_LABEL, 4, 0xC5000, 0x30000, 0);
            textCopy(self->saveMains[file].name, name);
            menuLabelSetText(label, name, 5, 1);
            label->align = 0;
            self->fileName = label;
            over = ((menuLabelGetWidth(self->fileName) << 12) >> 1) - 0x3A000;
            if (over > 0)
                placedSetPos(self->fileName, 0xC5000 - over, 0x30000, 0);

            playTimeKeep(gPlayTime);
            frames = self->saveWorlds[file].frames;
            if (file == gameSlot)
                frames = progressGetPlayed0(gameProgress);
            longTimeToAscii(frames, time);
            label = (MenuLabel *) objectListMakeOwn(&self->objects, MENU_LABEL, 4, 0xC5000, 0x44000, 0);
            menuLabelSetAscii(label, time, 5, 1);
            label->align = 0;
            self->fileTime = label;

            label = (MenuLabel *) objectListMakeOwn(&self->objects, MENU_LABEL, 4, 0xC5000, 0x6E000, 0);
            text = textGet(0x134B, NULL);
            if (file == gameSlot)
                text = textGet(0x148B, NULL);
            menuLabelSetText(label, text, 5, 1);
            label->align = 0;
            self->eraseButton = label;
            heapFree(name);
            heapFree(time);
        } else {
            label = (MenuLabel *) objectListMakeOwn(&self->objects, MENU_LABEL, 4, 0xC5000, 0x3A000, 0);
            menuLabelSetText(label, textGet(0x148A, NULL), 5, 1);
            label->align = 0;
            self->emptyText = label;
        }
    } else if (file == self->fileCount) {
        menuLabelPointerRelease(&self->fileName);
        menuLabelPointerRelease(&self->fileTime);
        menuLabelPointerRelease(&self->eraseButton);
        menuLabelPointerRelease(&self->emptyText);
    }
}

/* @implements ov2:020E47A0 ds filesFindAt
   the file whose picture is less than 32 dots from the place, or -1 */
s32 filesFindAt(FrontMenu *self, s32 x, s32 y)
{
    for (s32 i = 0; i < self->savePlaces; i++) {
        fx32 fileX, fileY;
        fx32 dx, dy;
        iconRingPos(self, i, &fileX, &fileY, 0x4C, 0x56, 0x32, self->fileCount);
        dy = (y << 12) - fileY;
        dx = (x << 12) - fileX;
        if (FX_MUL(dx, dx) + FX_MUL(dy, dy) < 0x400000)
            return i;
    }
    return NO_FILE;
}

/* @implements ov2:020E4850 ds filesMakeScreen
   takes away what `save` has put up and makes what `saveNext` needs */
void filesMakeScreen(FrontMenu *self)
{
    switch (self->save) {
    case SAVE_NONE:
        break;
    case SAVE_LIST:
        for (s32 i = 0; i < 3; i++)
            menuIconPointerRelease(&self->filePictures[i]);
        menuLabelPointerRelease(&self->fileName);
        menuLabelPointerRelease(&self->fileTime);
        menuLabelPointerRelease(&self->resetButton);
        menuLabelPointerRelease(&self->eraseButton);
        menuLabelPointerRelease(&self->emptyText);
        break;
    case SAVE_ASK_ERASE:
        menuLabelPointerRelease(&self->fileName);
        menuLabelPointerRelease(&self->fileTime);
        /* no break */
    case SAVE_ASK_RESET:
        menuLabelPointerRelease(&self->yesButton);
        menuLabelPointerRelease(&self->noButton);
        menuLabelPointerRelease(&self->question);
        break;
    case SAVE_DONE:
        break;
    }
    switch (self->saveNext) {
    case SAVE_NONE:
        break;
    case SAVE_LIST: {
        for (s32 i = 0; i < 3; i++) {
            fx32 x, y;
            MenuIcon *icon;
            s32 frame = 0x11A8;
            Sprite *sprite;
            if (self->filesUsed & (1 << i))
                frame = 0x11CB;
            iconRingPos(self, i, &x, &y, 0x4C, 0x56, 0x32, self->fileCount);
            icon = (MenuIcon *) objectListMakeOwn(gObjects, MENU_ICON, 4, x, y, 0);
            menuIconSetPicture(icon, frame, 0x11A6, 1);
            sprite = icon->sprite;
            spriteListSetOrder(gSprites, sprite, 0x50, objGetPriority());
            self->filePictures[i] = icon;
            menuButtonSetProgress(icon, &self->out);
            slideSet(&icon->slide, SLIDE_LEFT, 0, 0x1000);
        }
        MenuLabel *resetButton = (MenuLabel *) objectListMakeOwn(&self->objects, MENU_LABEL, 4, 0x80000, 0xA6000, 0);
        menuLabelSetText(resetButton, textGet(0x134A, NULL), 5, 1);
        resetButton->align = 0;
        self->resetButton = resetButton;
        menuButtonSetProgress(resetButton, &self->out);
        slideSet(&resetButton->slide, SLIDE_BELOW, 0, 0x1000);
        break;
    }
    case SAVE_ASK_RESET: {
        MenuLabel *yesButton = (MenuLabel *) objectListMakeOwn(&self->objects, MENU_LABEL, 4, 0x28000, 0xA0000, 0);
        menuButtonSetProgress(yesButton, &self->out);
        slideSet(&yesButton->slide, SLIDE_LEFT, 0, 0x1000);
        menuLabelSetText(yesButton, textGet(0x81F, NULL), 5, 1);
        yesButton->align = 0;
        self->yesButton = yesButton;

        MenuLabel *noButton = (MenuLabel *) objectListMakeOwn(&self->objects, MENU_LABEL, 4, 0xD8000, 0xA0000, 0);
        menuButtonSetProgress(noButton, &self->out);
        slideSet(&noButton->slide, SLIDE_RIGHT, 0, 0x1000);
        menuLabelSetText(noButton, textGet(0x820, NULL), 5, 1);
        noButton->align = 0;
        self->noButton = noButton;

        MenuLabel *question = (MenuLabel *) objectListMakeOwn(&self->objects, MENU_LABEL, 4, 0x80000, 0x60000, 0);
        menuButtonSetProgress(question, &self->out);
        slideSet(&question->slide, SLIDE_ABOVE, 0, 0x1000);
        menuLabelSetText(question, textGet(0x1363, NULL), 5, 1);
        question->align = 0;
        self->question = question;
        self->answer = self->noButton;
        break;
    }
    case SAVE_ASK_ERASE: {
        u16 *name;
        void *time;
        MenuLabel *yesButton = (MenuLabel *) objectListMakeOwn(&self->objects, MENU_LABEL, 4, 0x28000, 0xA0000, 0);
        menuButtonSetProgress(yesButton, &self->out);
        slideSet(&yesButton->slide, SLIDE_LEFT, 0, 0x1000);
        menuLabelSetText(yesButton, textGet(0x81F, NULL), 5, 1);
        yesButton->align = 0;
        self->yesButton = yesButton;

        MenuLabel *noButton = (MenuLabel *) objectListMakeOwn(&self->objects, MENU_LABEL, 4, 0xD8000, 0xA0000, 0);
        menuButtonSetProgress(noButton, &self->out);
        slideSet(&noButton->slide, SLIDE_RIGHT, 0, 0x1000);
        menuLabelSetText(noButton, textGet(0x820, NULL), 5, 1);
        noButton->align = 0;
        self->noButton = noButton;

        MenuLabel *question = (MenuLabel *) objectListMakeOwn(&self->objects, MENU_LABEL, 4, 0x80000, 0x46000, 0);
        menuButtonSetProgress(question, &self->out);
        slideSet(&question->slide, SLIDE_ABOVE, 0, 0x1000);
        menuLabelSetText(question, textGet(0x136D, NULL), 5, 1);
        question->align = 0;
        self->question = question;

        name = (u16 *) heapAlloc(0x16, 0x15);
        time = heapAlloc(0x28, 0x15);
        MenuLabel *nameLabel = (MenuLabel *) objectListMakeOwn(&self->objects, MENU_LABEL, 4, 0x80000, 0x73000, 0);
        menuButtonSetProgress(nameLabel, &self->out);
        slideSet(&nameLabel->slide, SLIDE_BELOW, 0, 0x1000);
        textCopy(self->saveMains[self->file].name, name);
        menuLabelSetText(nameLabel, name, 5, 1);
        nameLabel->align = 0;
        self->fileName = nameLabel;

        longTimeToAscii(self->saveWorlds[self->file].frames, time);
        MenuLabel *timeLabel = (MenuLabel *) objectListMakeOwn(&self->objects, MENU_LABEL, 4, 0x80000, 0x87000, 0);
        menuButtonSetProgress(timeLabel, &self->out);
        slideSet(&timeLabel->slide, SLIDE_BELOW, 0, 0x1000);
        menuLabelSetAscii(timeLabel, time, 5, 1);
        timeLabel->align = 0;
        self->fileTime = timeLabel;
        heapFree(name);
        heapFree(time);
        self->answer = self->noButton;
        break;
    }
    case SAVE_DONE:
        break;
    }
    self->save = self->saveNext;
    self->saveNext = SAVE_NONE;
}

/* @implements ov2:020E4D58 ds filesSelect
   puts the cursor on the picture; the button below has none */
void filesSelect(FrontMenu *self, s32 file)
{
    self->file = file;
    if (self->file < self->fileCount) {
        fx32 x, y;
        iconRingPos(self, file, &x, &y, 0x4C, 0x56, 0x32, self->fileCount);
        placedSetPos(self->fileCursor, x, y, 0);
        spriteClearFlags(self->fileCursor->sprite, 0x40);
    } else {
        spriteSetFlags(self->fileCursor->sprite, 0x40);
    }
}

/* @implements ov2:020E4DC0 ds filesTextIsAt */
BOOL filesTextIsAt(FrontMenu *self, MenuLabel *text, s32 x, s32 y)
{
    if (text) {
        s32 centreX = text->pos.x >> 12;
        s32 centreY = text->pos.y >> 12;
        s32 width = menuLabelGetWidth(text);
        s32 height = menuLabelGetHeight(text);
        if (x >= centreX - (width >> 1) && x < centreX + (width >> 1) && y >= centreY - (height >> 1)
            && y < centreY + (height >> 1))
            return TRUE;
    }
    return FALSE;
}

}
