/* wfcRoster.cpp: the friends of the Nintendo WFC menu, five to a page: names and whether they are there, and for the
   chosen one the friend code, the picture he sent and his wins and losses in each kind of game. A button at the bottom
   goes over to erasing friends. Then the page of the wireless settings, and the one that erases. */
#include "ds.h"
#include "nitro.h"
#include "frontscreen.h"
#include "wfcscreens.h"

#pragma always_inline on                        /* the small functions, also inside one another */

extern "C" {
#define ROSTER_BUTTON ROSTER_ROWS               /* the cursor is on the button at the bottom */
#define PICTURE_BYTES 0x220
#define PICTURE_ID(friendIndex) ((friendIndex) + 0xFFE0)
#define GX_GetVisiblePlane() ((reg_GX_DISPCNT & 0x1F00) >> 8)

extern const s16 rosterStateTexts[8];             /* what a friend does, as texts */
extern const u8 rosterRowMiddle[6];              /* middle of each row and of the button, */
extern const u8 rosterRowHalfWidth[6];              /* and half its width */
extern u8 gCardMessageOff;                           /* no message when the card is pulled out */
extern u8 gameOptions;                           /* volume of the music */
extern u8 gRecords[];                         /* the records of the game */
extern Background *gMainBack, *gSubBack;     /* of the main and the other screen */

void *saveDataGetFile(void *data);                /* the start of the file these data are in */
void saveDirFree(FileList *files);
s32 saveChipGetState(void);
void inetCheckSettings(void);
void inetClearSettings(void);
void inetDeleteFriend(s32 friendIndex);
void textFromNumber(s32 number, u16 *text);
void musicStart(s32 song, s32 volume, s32 frames);
void *heapAlloc(s32 size, s32 tag);
void *heapAllocAligned(s32 size, s32 align, s32 tag);
void heapFree(void *p);
void recordsForget(void *records, s8 friendIndex);
void *saveReadFile(s32 kind, s32 id);          /* a file on the card, none NULL */
void *savesDelete(FileEntry *entry);
BOOL savesStepDelete(void **file);
FileList *savesGetDir(s32 kind);

static inline Widget *rosterText(fx32 x, fx32 y, s32 text, s32 screen) {
    Widget *self = objectListMakeOwn(gObjects, 0x129, 4, x, y, 0);
    menuLabelSetText(self, textGet(text, 0), 2, screen);
    return self;
}

/* whether they are there, where it has changed */
static inline void rosterShowStates(WfcRoster *self) {
    for (s32 i = 0; i < ROSTER_ROWS; i++) {
        if (self->friends[i] && self->friends[i]->shownState != self->friends[i]->state) {
            menuLabelPointerRelease(&self->states[i]);
            self->states[i] = objectListMakeOwn(gObjects, 0x129, 4, 0xAE000, (i * 32 + 0x15) << 12, 0);
            ((TextWidget *) self->states[i])->align = 0;
            menuLabelSetText(self->states[i], textGet(rosterStateTexts[self->friends[i]->state], 0), 2, 1);
            widgetSetArea(self->states[i]);
            self->friends[i]->shownState = self->friends[i]->state;
        }
    }
}

/* the names of the page */
static inline void rosterFill(WfcRoster *self) {
    s32 i = 0;
    BOOL offline = FALSE;
    if (!inetIsOnline())
        offline = TRUE;
    FriendStatus *status;
    if (offline)
        status = inetFindFirstFriend();
    else
        status = inetGetFirstFriend();
    while (status && i < (self->page + 1) * ROSTER_ROWS) {
        if (i >= self->page * ROSTER_ROWS) {
            self->friends[i - self->page * ROSTER_ROWS] = status;
            self->names[i - self->page * ROSTER_ROWS] =
                objectListMakeOwn(gObjects, 0x129, 4, 0xE000, ((i - self->page * ROSTER_ROWS) * 32 + 0x15) << 12, 0);
            ((TextWidget *) self->names[i - self->page * ROSTER_ROWS])->align = 1;
            self->saved[i - self->page * ROSTER_ROWS] = &gFriendNames[inetGetFriendCursor()];
            if (offline)
                menuLabelSetText(self->names[i - self->page * ROSTER_ROWS], gFriendNames[inetGetFriendCursor()].name, 2, 1);
            else
                menuLabelSetText(self->names[i - self->page * ROSTER_ROWS], status->saved->name, 2, 1);
            if (offline) {
                for (s32 kind = 0; kind < 5; kind++) {
                    self->friends[i - self->page * ROSTER_ROWS]->saved->wins[kind] = gameFriends.saved[inetGetFriendCursor()].wins[kind];
                    self->friends[i - self->page * ROSTER_ROWS]->saved->losses[kind] = gameFriends.saved[inetGetFriendCursor()].losses[kind];
                }
            }
            s32 row = i - self->page * ROSTER_ROWS;
            menuLabelSetAreaTo(self->names[row], 0x80 - rosterRowHalfWidth[row], row * 32 + 7, rosterRowHalfWidth[row] + 0x80, row * 32 + 0x1F);
            status->shownState = 0xFF;
        }
        if (offline)
            status = inetFindNextFriend();
        else
            status = inetGetNextFriend();
        i++;
    }
}

/* code, picture and record of the chosen friend; the name stands for a code that is not known yet */
static inline void rosterShowFriend(WfcRoster *self) {
    BOOL offline = FALSE;
    if (!inetIsOnline())
        offline = TRUE;
    if (self->erasing)
        return;
    menuLabelPointerRelease(&self->code);
    spriteRemoveIn(&self->photo);
    for (s32 i = 0; i < 5; i++) {
        menuLabelPointerRelease(&self->wins[i]);
        menuLabelPointerRelease(&self->losses[i]);
    }
    self->code = objectListMakeOwn(gObjects, 0x129, 4, 0xA000, 0x35000, 0);
    ((TextWidget *) self->code)->align = 1;
    u16 code[CODE_DIGITS + 1];
    u16 number[10];
    u64 key = DWC_GetFriendKey(&gFriends[self->friends[self->cursor]->index]);
    if (key != 0) {
        inetFormatFriendKey(code, key);
        menuLabelSetText(self->code, code, 2, 0);
    } else if (offline) {
        menuLabelSetText(self->code, self->saved[self->cursor]->name, 2, 0);
    } else {
        menuLabelSetText(self->code, self->friends[self->cursor]->saved->name, 2, 0);
    }
    self->photoFile = saveReadFile(1, PICTURE_ID(self->friends[self->cursor]->index));
    if (self->photoFile) {
        void *picture = heapAlloc(PICTURE_BYTES, 0);
        MI_CpuCopy8(self->photoFile, picture, PICTURE_BYTES);
        self->photo = spriteListAddFile(gSprites, picture, 0x61E, 0x98, 0x2F, 0);
        spriteSetFlags(self->photo, 0x400000);
        heapFree(saveDataGetFile(self->photoFile));
    } else {
        self->photo = spriteListAddAt(gSprites, 0x1084, 0x61E, 0x98, 0x2F, 0);
    }
    for (s32 i = 0; i < 5; i++) {
        textFromNumber(self->friends[self->cursor]->saved->wins[i], number);
        fx32 y = (i * 24 + 0x55) << 12;
        self->wins[i] = objectListMakeOwn(gObjects, 0x129, 4, 0xC0000, y, 0);
        menuLabelSetText(self->wins[i], number, 2, 0);
        textFromNumber(self->friends[self->cursor]->saved->losses[i], number);
        self->losses[i] = objectListMakeOwn(gObjects, 0x129, 4, 0xE0000, y, 0);
        menuLabelSetText(self->losses[i], number, 2, 0);
    }
}

/* how far the picture behind the names is moved while a page is turned */
static inline s32 rosterShift(s32 time, s32 way) { return (u8) (time * way * 16); }

/* the arrows stand where there is another page */
static inline void rosterShowArrows(WfcRoster *self) {
    arrowPairShowLeft(self->pages, self->page ? TRUE : FALSE);
    arrowPairShowRight(self->pages, (self->page + 1) * ROSTER_ROWS < inetCountFriends() ? TRUE : FALSE);
}

static inline void rosterMakeButton(WfcRoster *self, s32 text) {
    self->remove = objectListMakeOwn(gObjects, 0x129, 4, 0x80000, 0xB5000, 0);
    menuLabelSetText(self->remove, textGet(text, 0), 2, 1);
    widgetSetArea(self->remove);
}

static inline void rosterFreeButton(WfcRoster *self) {
    if (self->remove) {
        objectKill(self->remove);
        self->remove = NULL;
    }
}

#pragma optimize_for_size on
/* @implements ov2:020FA3C4 ds rosterLeave */
void rosterLeave(WfcRoster *self) {
    for (s32 i = 0; i < ROSTER_ROWS; i++) {
        menuLabelPointerRelease(&self->names[i]);
        menuLabelPointerRelease(&self->states[i]);
    }
    menuLabelPointerRelease(&self->title);
    menuLabelPointerRelease(&self->won);
    menuLabelPointerRelease(&self->lost);
    menuLabelPointerRelease(&self->remove);
    for (s32 i = 0; i < 5; i++) {
        if (self->kinds[i]) {
            objectKill(self->kinds[i]);
            self->kinds[i] = NULL;
        }
    }
    ArrowPair *pages = self->pages;
    if (pages) {
        if (pages) {
            arrowPairDestroy(pages);
            objectFree(pages);
        }
        self->pages = NULL;
    }
    menuLabelPointerRelease(&self->code);
    spriteRemoveIn(&self->photo);
    for (s32 i = 0; i < 5; i++) {
        menuLabelPointerRelease(&self->wins[i]);
        menuLabelPointerRelease(&self->losses[i]);
    }
    spriteRemoveIn(&self->cursorSprite);
}

/* @implements ov2:020FA488 ds rosterEnter
   without friends only a text is shown, and then the page before */
BOOL rosterEnter(WfcRoster *self, WfcPage *from) {
    if (!inetCountFriends()) {
        WfcPage *next;
        if (inetIsOnline())
            next = &wfcOnlinePage;
        else
            next = &wfcFriendsPage;
        if (from == &wfcOnlinePage || from == &wfcFriendsPage)
            wfcShowText(9, 0x1145, next);
        else
            wfcShowText(11, 0x1145, next);
        return FALSE;
    }
    for (s32 i = 0; i < ROSTER_ROWS; i++)
        self->friends[i] = NULL;
    if (!inetIsOnline())
        inetResetFriends();
    while (self->page > 0 && self->page * ROSTER_ROWS >= inetCountFriends())
        self->page--;
    self->cursor = 0;
    self->scroll = 0;
    self->scrollTime = 0;
    self->erasing = 0;
    wfcTurnIn();
    wfcScreenShowRow(gWfcScreen, 9, 0);
    u32 planes = GX_GetVisiblePlane();
    GX_SetVisiblePlane(planes | 2);
    bgSetOffset(bgSetGet(gSubBack, 1), 0, 0x780);
    mpScreenShowBack(gWfcScreen);
    self->title = objectListMakeOwn(gObjects, 0x129, 4, 0x80000, 0xD000, 0);
    menuLabelSetText(self->title, textGet(0xF63, 0), 2, 0);
    self->won = objectListMakeOwn(gObjects, 0x129, 4, 0xC0000, 0x3C000, 0);
    menuLabelSetText(self->won, textGet(0x113A, 0), 2, 0);
    self->lost = objectListMakeOwn(gObjects, 0x129, 4, 0xE0000, 0x3C000, 0);
    menuLabelSetText(self->lost, textGet(0x113B, 0), 2, 0);
    rosterMakeButton(self, 0x113C);
    for (s32 i = 0; i < 5; i++) {
        self->kinds[i] = objectListMakeOwn(gObjects, 0x129, 4, 0xA000, (i * 24 + 0x55) << 12, 0);
        ((TextWidget *) self->kinds[i])->align = 1;
        menuLabelSetText(self->kinds[i], textGet(netGameKindTexts[i], 0), 2, 0);
    }
    self->pages = arrowPairNew(2, 0x98, 0xDE);
    arrowPairSetActive(self->pages, TRUE);
    if (!inetCountFriends())
        spriteSetFlags(self->remove->sprite, SPRITE_HIDDEN);
    rosterFill(self);
    rosterShowStates(self);
    rosterShowFriend(self);
    rosterShowArrows(self);
    arrowPairUpdate(self->pages);
    self->fresh = 1;
    return FALSE;
}

/* @implements ov2:020FAC28 ds rosterUpdate
   up and down choose a friend or the button, the arrows turn the page in 17 frames; while erasing, a chosen friend is
   erased after a question */
void rosterUpdate(WfcRoster *self) {
    if (self->fresh) {
        self->cursorSprite = spriteListAdd(gSprites, 0x1152, 0x114E, 1);
        spriteListSetOrder(gSprites, self->cursorSprite, 0x50, objGetPriority());
        self->fresh = 0;
    }
    rosterShowStates(self);
    arrowPairUpdate(self->pages);
    if (arrowPairTakeLeft(self->pages) && self->scroll == 0) {
        soundMenuMove();
        self->scroll = -1;
        self->scrollTime = 0;
    }
    if (arrowPairTakeRight(self->pages) && self->scroll == 0) {
        soundMenuMove();
        self->scroll = 1;
        self->scrollTime = 0;
    }
    if ((gPad.pressed & KEY_DOWN) && self->scroll == 0) {
        soundMenuMove();
        if (self->cursor == ROSTER_BUTTON) {
            self->cursor = 0;
            rosterShowFriend(self);
        } else {
            self->cursor++;
            if (!self->friends[self->cursor] || self->cursor == ROSTER_BUTTON)
                self->cursor = ROSTER_BUTTON;
            else
                rosterShowFriend(self);
        }
    }
    if ((gPad.pressed & KEY_UP) && self->scroll == 0) {
        soundMenuMove();
        if (self->cursor == ROSTER_BUTTON) {
            do {
                self->cursor--;
            } while (!self->friends[self->cursor]);
            rosterShowFriend(self);
        } else if (self->cursor == 0) {
            self->cursor = ROSTER_BUTTON;
        } else {
            self->cursor = remainderS32(self->cursor + ROSTER_ROWS, ROSTER_ROWS + 1);
            rosterShowFriend(self);
        }
    }
    s32 touched = -1;
    if (self->scroll == 0) {
        for (s32 i = 0; i < ROSTER_ROWS; i++) {
            if (self->friends[i] && menuButtonTakePress(self->names[i]))
                touched = i;
        }
    }
    if (touched != -1 && self->cursor != touched) {
        self->cursor = touched;
        if (!self->erasing) {
            soundMenuMove();
            rosterShowFriend(self);
        }
    }
    objPaletteRotate(self->cursorSprite->palette, 1, 0xF, 1, 1);
    spriteMove(self->cursorSprite, rosterRowMiddle[self->cursor] - rosterRowHalfWidth[self->cursor], self->cursor * 32 + 7);
    spriteDrawAt(self->cursorSprite, rosterRowMiddle[self->cursor] + rosterRowHalfWidth[self->cursor], self->cursor * 32 + 7, 1);
    spriteDrawAt(self->cursorSprite, rosterRowMiddle[self->cursor] - rosterRowHalfWidth[self->cursor], self->cursor * 32 + 0x1F, 2);
    spriteDrawAt(self->cursorSprite, rosterRowMiddle[self->cursor] + rosterRowHalfWidth[self->cursor], self->cursor * 32 + 0x1F, 3);
    if (self->scroll == 0)
        spriteClearFlags(self->cursorSprite, SPRITE_HIDDEN);
    else
        spriteSetFlags(self->cursorSprite, SPRITE_HIDDEN);
    if (self->scroll != 0) {
        bgSetOffset(bgSetGet(gMainBack, 1), rosterShift(self->scrollTime, self->scroll), 0x6C0);
        for (s32 i = 0; i < ROSTER_ROWS; i++) {
            menuLabelPointerRelease(&self->names[i]);
            menuLabelPointerRelease(&self->states[i]);
            self->friends[i] = NULL;
        }
        spriteSetFlags(self->remove->sprite, SPRITE_HIDDEN);
        arrowPairShowLeft(self->pages, FALSE);
        arrowPairShowRight(self->pages, FALSE);
        self->scrollTime++;
        if (self->scrollTime == 17) {
            self->page += self->scroll;
            self->scroll = 0;
            spriteClearFlags(self->remove->sprite, SPRITE_HIDDEN);
            rosterFill(self);
            self->cursor = 0;
            rosterShowFriend(self);
        }
    } else {
        rosterShowArrows(self);
    }
    BOOL erase = FALSE;
    BOOL pressed = menuButtonTakePress(self->remove);
    BOOL taken = FALSE;
    if (self->cursor == ROSTER_BUTTON && (gPad.pressed & KEY_A))
        taken = TRUE;
    if (pressed || taken) {
        soundMenuChoose();
        if (self->erasing) {
            self->erasing = 0;
            wfcSayNothing();
            spriteClearFlags(self->title->sprite, SPRITE_HIDDEN);
            spriteClearFlags(self->won->sprite, SPRITE_HIDDEN);
            spriteClearFlags(self->lost->sprite, SPRITE_HIDDEN);
            rosterFreeButton(self);
            rosterMakeButton(self, 0x113C);
            for (s32 i = 0; i < 5; i++)
                spriteClearFlags(self->kinds[i]->sprite, SPRITE_HIDDEN);
            spriteClearFlags(self->code->sprite, SPRITE_HIDDEN);
            spriteClearFlags(self->photo, SPRITE_HIDDEN);
            for (s32 i = 0; i < 5; i++) {
                spriteClearFlags(self->wins[i]->sprite, SPRITE_HIDDEN);
                spriteClearFlags(self->losses[i]->sprite, SPRITE_HIDDEN);
            }
            u32 planes = GX_GetVisiblePlane();
            GX_SetVisiblePlane(planes | 2);
        } else if (pressed && self->cursor < ROSTER_BUTTON) {
            erase = TRUE;
        } else {
            self->erasing = 1;
            mpScreenSay(gWfcScreen, 0x117A, -1, 0);
            spriteSetFlags(self->title->sprite, SPRITE_HIDDEN);
            spriteSetFlags(self->won->sprite, SPRITE_HIDDEN);
            spriteSetFlags(self->lost->sprite, SPRITE_HIDDEN);
            rosterFreeButton(self);
            rosterMakeButton(self, 0xF8A);
            for (s32 i = 0; i < 5; i++)
                spriteSetFlags(self->kinds[i]->sprite, SPRITE_HIDDEN);
            spriteSetFlags(self->code->sprite, SPRITE_HIDDEN);
            spriteSetFlags(self->photo, SPRITE_HIDDEN);
            for (s32 i = 0; i < 5; i++) {
                spriteSetFlags(self->wins[i]->sprite, SPRITE_HIDDEN);
                spriteSetFlags(self->losses[i]->sprite, SPRITE_HIDDEN);
            }
            u32 planes = GX_GetVisiblePlane();
            GX_SetVisiblePlane(planes & ~2);
        }
    }
    if (erase
        || (((gPad.pressed & KEY_A) || touched == self->cursor) && self->erasing && self->cursor < ROSTER_BUTTON)) {
        soundMenuChoose();
        wfcSayNothing();
        WfcQuestion *question = (WfcQuestion *) objectNew(sizeof(WfcQuestion));
        if (question) {
            WfcEraseFriend *page = (WfcEraseFriend *) objectNew(sizeof(WfcEraseFriend));
            if (page) {
                WfcSaving *saving = (WfcSaving *) objectNew(sizeof(WfcSaving));
                if (saving)
                    wfcSavingInit(saving, &wfcRosterPage);
                wfcEraseFriendInit(page, saving, self->friends[self->cursor]->index);
            }
            wfcQuestionInit(question, textGet(0x117B, 0), page, &wfcRosterPage, 0);
        }
        wfcGoTo(7, question);
    } else if (mpScreenWantsBack(gWfcScreen)) {
        soundMenuBack();
        wfcSayNothing();
        if (inetIsOnline())
            wfcGoTo(7, &wfcOnlinePage);
        else
            wfcGoTo(7, &wfcFriendsPage);
    }
}

/* @implements ov2:020FC294 ds wfcSettingsLeave */
void wfcSettingsLeave(WfcSettings *self) {
}

/* @implements ov2:020FC298 ds wfcSettingsEnter */
BOOL wfcSettingsEnter(WfcSettings *self, WfcPage *from) {
    self->from = from;
    wfcGoTo(10, NULL);
    return TRUE;
}

/* @implements ov2:020FC2B0 ds wfcSettingsUpdate
   the settings are a program of the library: it runs here to its end, with 256 KB of the heap */
void wfcSettingsUpdate(WfcSettings *self) {
    s32 language;
    s32 region;
    wfcScreenGoAway(gWfcScreen);
    void *work = heapAllocAligned(0x40000, 0x20, 0x24);
    switch (gameLanguage) {
    case 0:
        language = 1;
        break;
    case 1:
        language = 2;
        break;
    case 2:
        language = 3;
        break;
    case 3:
        language = 4;
        break;
    case 4:
        language = 5;
        break;
    case 5:
        language = 0;
        break;
    }
    switch (gameRegion) {
    case 1:
        region = 0x20;
        break;
    case 2:
        region = 0;
        break;
    case 3:
        region = 0x10;
        break;
    }
    DWC_SetAuthServer(2);
    gCardMessageOff = 1;
    DWC_StartUtility(work, language, region);
    gCardMessageOff = 0;
    heapFree(work);
    OS_EnableInterrupts();
    OS_EnableIrq();
    wfcScreenComeBack(gWfcScreen);
    inetClearSettings();
    inetCheckSettings();
    musicStart(gWfcScreen->menu->level->song, gameOptions, 30);
    wfcGoTo(10, self->from);
}

/* the page after it goes too, if it was not reached */
static inline WfcEraseFriend *eraseFriendEnd(WfcEraseFriend *self) {
    *(void **) self = vtWfcSettingsUpdate;
    if (self->next && !self->next->isFixed()) {
        if (self->next)
            self->next->free();
    }
    return self;
}

/* @implements ov2:020FC39C ds eraseFriendDestroy */
WfcEraseFriend *eraseFriendDestroy(WfcEraseFriend *self) {
    eraseFriendEnd(self);
    return self;
}

/* @implements ov2:020FC3C8 ds eraseFriendDelete */
WfcEraseFriend *eraseFriendDelete(WfcEraseFriend *self) {
    eraseFriendEnd(self);
    objectFree(self);
    return self;
}

/* @implements ov2:020FC3FC ds eraseFriendLeave */
void eraseFriendLeave(WfcEraseFriend *self) {
}

/* @implements ov2:020FC400 ds eraseFriendEnter
   out of the list and the records; the friend's picture is a file on the card, looked up here */
BOOL eraseFriendEnter(WfcEraseFriend *self, WfcPage *from) {
    wfcGoTo(10, NULL);
    inetDeleteFriend(self->friendIndex);
    recordsForget(gRecords, self->friendIndex);
    self->files = savesGetDir(1);
    for (u32 i = 0; i < self->files->count; i++) {
        u16 id = self->files->entries[i].head->id;
        if (id == PICTURE_ID(self->friendIndex))
            self->file = savesDelete(&self->files->entries[i]);
    }
    return FALSE;
}
#pragma optimize_for_size off

/* @implements ov2:020FC464 ds eraseFriendUpdate */
void eraseFriendUpdate(WfcEraseFriend *self) {
    if (!self->file || (savesStepDelete(&self->file) && saveChipGetState() == 2)) {
        saveDirFree(self->files);
        wfcGoTo(9, self->next);
        self->next = NULL;
    }
}
}
