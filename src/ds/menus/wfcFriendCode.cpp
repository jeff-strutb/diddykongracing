/* wfcFriendCode.cpp: the pages of the Nintendo WFC menu for the friends: the menu that leads to them, the player's own
   friend code, the page where a friend's code is put in on ten keys, and the keyboard for a name. */
#include "ds.h"
#include "nitro.h"
#include "frontscreen.h"
#include "wfcscreens.h"

#pragma always_inline on                        /* the small functions, also inside one another */

extern "C" {
#define KEY_REMOVE 10
#define KEY_ENTER 11
#define LETTERS 36

/* the keys 0 to 9, delete and enter: middle, width, height, and which is beside each */
extern const u8 codeKeyX[12];
extern const u8 codeKeyWidths[12];
extern const u8 codeKeyY[12];
extern const u8 codeKeyUp[12];                  /* up */
extern const u8 codeKeyRight[12];               /* right */
extern const u8 codeKeyLeft[12];                /* left */
extern const u8 codeKeyDown[12];                /* down */
extern const u16 wfcBlankName[];                /* a name of one blank */
extern NameKey nameCommandKeys[3];              /* delete, blank, enter */
extern NameKey nameLetterKeys[LETTERS];
extern u16 gOwnName[11];                      /* the player's name */

void netSessionSetOwnName(const u16 *name);
void inetDeleteFriend(s32 friendIndex);            /* takes a friend away */
void inetRenameFriend(s32 friendIndex, const u16 *name);
void textAppend(const u16 *text, u16 *to, s32 size);         /* adds to a text */
void saveGame(void);
const u16 *keyboardGetText(NameKeyboard *self);
void keyboardSetLayout(NameKeyboard *self, s32 a, s32 b, s32 c, NameKey *letters, NameKey *others);

/* four corners round what is chosen; their colours run */
static inline Sprite *bracketsNew(void) {
    return spriteListAdd(gSprites, 0x1152, 0x114E, 1);
}

static inline void bracketsShine(Sprite **self) {
    if (gFrame & 1)
        objPaletteRotate((*self)->palette, 1, 0xF, 1, 1);
}

/* the keyboard of a page */
static inline NameKeyboard *nameKeyboardOpen(void) {
    wfcScreenShowRow(gWfcScreen, 8, 0);
    mpScreenShowBack(gWfcScreen);
    return (NameKeyboard *) objectListMakeOwn(gObjects, 0xED, 1, 0, 0, 0);
}

static inline void nameKeyboardClose(NameKeyboard **self) {
    if (*self) {
        objectKill(*self);
        *self = NULL;
    }
}

static inline void nameBracketsClose(Sprite **self) {
    if (*self) {
        (*self)->release();
        *self = NULL;
    }
}

static inline void nameMoveBrackets(NameKeyboard **keyboard, Sprite **brackets) {
    if (!*brackets) {
        *brackets = bracketsNew();
        spriteListSetOrder(gSprites, *brackets, 0x50, objGetPriority());
    }
    bracketsShine(brackets);
    s32 key = (*keyboard)->key;
    if (key > LETTERS - 1) {
        key -= LETTERS;
        spriteMove(*brackets, nameCommandKeys[key].x - 0x1E, nameCommandKeys[key].y - 0xB);
        spriteDrawAt(*brackets, nameCommandKeys[key].x + 0x20, nameCommandKeys[key].y - 0xB, 1);
        spriteDrawAt(*brackets, nameCommandKeys[key].x - 0x1E, nameCommandKeys[key].y + 9, 2);
        spriteDrawAt(*brackets, nameCommandKeys[key].x + 0x20, nameCommandKeys[key].y + 9, 3);
    } else {
        spriteMove(*brackets, nameLetterKeys[key].x - 0xA, nameLetterKeys[key].y - 0xB);
        spriteDrawAt(*brackets, nameLetterKeys[key].x + 0xC, nameLetterKeys[key].y - 0xB, 1);
        spriteDrawAt(*brackets, nameLetterKeys[key].x - 0xA, nameLetterKeys[key].y + 9, 2);
        spriteDrawAt(*brackets, nameLetterKeys[key].x + 0xC, nameLetterKeys[key].y + 9, 3);
    }
}

/* the enter key can only be reached while it is shown */
static inline BOOL codeKeyIsOpen(WfcFriendCode *self, s32 key) {
    if (key == KEY_ENTER)
        return !(((SpriteFlags *) self->enter->text)->flags & SPRITE_HIDDEN);
    return TRUE;
}

static inline void codeMoveKey(WfcFriendCode *self, s32 key) {
    if (codeKeyIsOpen(self, key)) {
        self->key = key;
        soundMenuMove();
    }
}

/* a code written in digits as a number */
static inline u64 codeRead(const u16 *text) {
    s64 value = 0;
    s64 scale = 1;
    for (s32 i = textLength(text) - 1; i >= 0; i--) {
        u32 digit = text[i];
        if (digit >= '0' && digit < '0' + 10) {
            value += scale * (s32) (digit - '0');
            scale *= 10;
        }
    }
    return value;
}

#pragma optimize_for_size on
/* @implements ov2:020F93F0 ds wfcFriendsLeave */
void wfcFriendsLeave(WfcFriends *self) {
    menuListClear(&gWfcScreen->list);
}

/* @implements ov2:020F9408 ds wfcFriendsEnter
   see one's own code, put in a friend's, look at the friends */
BOOL wfcFriendsEnter(WfcFriends *self, WfcPage *from) {
    wfcTurnIn();
    wfcScreenShowRow(gWfcScreen, 3, 0);
    mpScreenShowBack(gWfcScreen);
    menuListAdd(&gWfcScreen->list, 0xCBF, 0x1126, -1, -1);
    menuListAdd(&gWfcScreen->list, 0xCC0, 0x11B4, -1, -1);
    menuListAdd(&gWfcScreen->list, 0xF63, 0x11B9, -1, -1);
    if (self->selected == -1)
        self->selected = 0;
    menuListSelect(&gWfcScreen->list, self->selected);
    self->fresh = 1;
    if (!self->from) {
        self->from = from;
        return TRUE;
    }
    return FALSE;
}

/* @implements ov2:020F94C4 ds wfcFriendsUpdate */
void wfcFriendsUpdate(WfcFriends *self) {
    if (self->fresh)
        self->fresh = 0;
    if (mpScreenWantsBack(gWfcScreen)) {
        soundMenuBack();
        wfcSayNothing();
        wfcGoTo(7, self->from);
        return;
    }
    switch (self->selected = menuListTake(&gWfcScreen->list)) {
    case 0:
        soundMenuChoose();
        wfcSayNothing();
        wfcGoTo(7, &wfcOwnCodePage);
        break;
    case 1:
        soundMenuChoose();
        wfcSayNothing();
        wfcGoTo(7, &wfcFriendCodePage);
        break;
    case 2:
        soundMenuChoose();
        wfcSayNothing();
        wfcGoTo(7, &wfcRosterPage);
        break;
    }
}

/* @implements ov2:020F9598 ds ownCodeLeave */
void ownCodeLeave(WfcOwnCode *self) {
    menuLabelPointerRelease(&self->title);
    for (s32 i = 0; i < CODE_DIGITS; i++)
        menuLabelPointerRelease(&self->digits[i]);
}

/* @implements ov2:020F95B8 ds ownCodeEnter
   two lines of six digits; a text takes its place when the player has no code yet */
BOOL ownCodeEnter(WfcOwnCode *self, WfcPage *from) {
    if (inetGetFriendKey() == 0) {
        wfcShowText(9, 0xF6E, from);
        return TRUE;
    }
    wfcTurnIn();
    wfcScreenShowRow(gWfcScreen, 11, 0);
    mpScreenShowBack(gWfcScreen);
    self->title = objectListMakeOwn(gObjects, 0x129, 4, 0x80000, 0x35000, 0);
    menuLabelSetText(self->title, textGet(0xCC1, 0), 2, 1);
    inetFormatFriendKey(self->code, inetGetFriendKey());
    for (s32 i = 0; i < CODE_DIGITS; i++) {
        self->digits[i] = objectListMakeOwn(gObjects, 0x129, 4, (remainderS32(i, 6) * 24 + 0x43) << 12,
                                         (divideS32(i, 6) * 24 + 0x6D) << 12, 0);
        menuLabelSetText(self->digits[i], codeDigitTexts[self->code[i] - '0'], 2, 1);
    }
    self->from = from;
    self->fresh = 1;
    return TRUE;
}

/* @implements ov2:020F96FC ds ownCodeUpdate */
void ownCodeUpdate(WfcOwnCode *self) {
    if (self->fresh) {
        mpScreenSay(gWfcScreen, 0x11B5, -1, 0);
        self->fresh = 0;
    }
    if (mpScreenWantsBack(gWfcScreen)) {
        soundMenuBack();
        wfcGoTo(7, self->from);
        wfcSayNothing();
    }
}

/* @implements ov2:020F9750 ds friendCodeLeave */
void friendCodeLeave(WfcFriendCode *self) {
    for (s32 i = 0; i < 10; i++)
        textButtonDelete(&self->keys[i]);
    for (s32 i = 0; i < CODE_DIGITS; i++)
        menuLabelPointerRelease(&self->digits[i]);
    spriteRemoveIn(&self->cursor);
    textButtonDelete(&self->remove);
    textButtonDelete(&self->enter);
}

static inline TextButton *textButtonNew(void) { return (TextButton *) objectNew(sizeof(TextButton)); }

/* @implements ov2:020F9798 ds friendCodeEnter */
BOOL friendCodeEnter(WfcFriendCode *self, WfcPage *from) {
    wfcTurnIn();
    wfcScreenShowRow(gWfcScreen, 7, 0);
    mpScreenShowBack(gWfcScreen);
    for (s32 i = 0; i < 10; i++) {
        TextButton *key = textButtonNew();
        if (key)
            key = textButtonInit(key, codeKeyX[i], codeKeyY[i], codeDigitTexts[i], codeKeyWidths[i]);
        self->keys[i] = key;
    }
    TextButton *remove = textButtonNew();
    if (remove)
        remove = textButtonInit(remove, 0x96, 0x84, textGet(0x14AA, 0), 0x2E);
    self->remove = remove;
    TextButton *enter = textButtonNew();
    if (enter)
        enter = textButtonInit(enter, 0x7E, 0xA4, textGet(0xF6C, 0), 0x4E);
    self->enter = enter;
    textButtonShow(self->enter, FALSE);
    self->code[0] = 0;
    self->key = 0;
    self->fresh = 1;
    if (!self->from) {
        self->from = from;
        return TRUE;
    }
    return FALSE;
}

/* @implements ov2:020F9888 ds friendCodeUpdate
   the keys by the pen or the pad; a whole code goes to the service, which knows it is wrong, known, or the player's own */
void friendCodeUpdate(WfcFriendCode *self) {
    if (self->fresh) {
        mpScreenSay(gWfcScreen, 0xF6A, -1, 0);
        self->cursor = bracketsNew();
        spriteListSetOrder(gSprites, self->cursor, 0x50, objGetPriority());
        self->fresh = 0;
    }
    bracketsShine(&self->cursor);
    spriteMove(self->cursor, codeKeyX[self->key] - (codeKeyWidths[self->key] >> 1) + 2, codeKeyY[self->key] - 0xB);
    spriteDrawAt(self->cursor, codeKeyX[self->key] + (codeKeyWidths[self->key] >> 1) + 2, codeKeyY[self->key] - 0xB, 1);
    spriteDrawAt(self->cursor, codeKeyX[self->key] - (codeKeyWidths[self->key] >> 1) + 2, codeKeyY[self->key] + 9, 2);
    spriteDrawAt(self->cursor, codeKeyX[self->key] + (codeKeyWidths[self->key] >> 1) + 2, codeKeyY[self->key] + 9, 3);
    if (gPad.pressed & KEY_DOWN)
        codeMoveKey(self, codeKeyDown[self->key]);
    if (gPad.pressed & KEY_UP)
        codeMoveKey(self, codeKeyUp[self->key]);
    if (gPad.pressed & KEY_LEFT)
        codeMoveKey(self, codeKeyLeft[self->key]);
    if (gPad.pressed & KEY_RIGHT)
        codeMoveKey(self, codeKeyRight[self->key]);
    s32 length = textLength(self->code);
    for (s32 i = 0; i < 10; i++) {
        if (textButtonIsPressed(self->keys[i]) || (self->key == i && (gPad.pressed & KEY_A))) {
            if (length < CODE_DIGITS) {
                self->key = i;
                textAppend(codeDigitTexts[i], self->code, sizeof(self->code));
                soundMenuMove();
                if (length == CODE_DIGITS - 1)
                    textButtonShow(self->enter, TRUE);
                break;
            }
        }
    }
    if (length == CODE_DIGITS
        && (textButtonIsPressed(self->enter) || (self->key == KEY_ENTER && (gPad.pressed & KEY_A)))) {
        self->key = KEY_ENTER;
        wfcSayNothing();
        s32 result = inetAddFriendByKey(codeRead(self->code), wfcBlankName, &self->friendIndex);
        if (result == 0) {
            wfcFriendNamePageBase.nameIndex = self->friendIndex;
            wfcFriendNamePageBase.nameFrom = self->from;
            wfcGoTo(7, &wfcFriendNamePage);
            soundMenuChoose();
        } else {
            s32 text = 0xCC4;
            if (result == 2)
                text = 0x136E;
            else if (result == 3)
                text = 0x14FC;
            else if (result == 4)
                text = 0xCC6;
            mpScreenShowText(gWfcScreen, textGet(text, 0), 120, 0);
            soundMenuDenied();
            self->code[0] = 0;
            textButtonShow(self->enter, FALSE);
        }
    }
    if (textButtonIsPressed(self->remove) || (self->key == KEY_REMOVE && (gPad.pressed & KEY_A))) {
        self->key = KEY_REMOVE;
        soundMenuMove();
        textButtonShow(self->enter, FALSE);
        if (length)
            self->code[textLength(self->code) - 1] = 0;
    }
    if (mpScreenWantsBack(gWfcScreen)) {
        soundMenuBack();
        wfcSayNothing();
        wfcGoTo(7, self->from);
    }
    s32 now = textLength(self->code);
    if (now != length) {
        for (s32 i = 0; i < CODE_DIGITS; i++) {
            menuLabelPointerRelease(&self->digits[i]);
            if (i < now) {
                self->digits[i] = objectListMakeOwn(gObjects, 0x129, 4, (remainderS32(i, 6) * 24 + 0x43) << 12,
                                                 (divideS32(i, 6) * 24 + 0x1C) << 12, 0);
                menuLabelSetText(self->digits[i], codeDigitTexts[self->code[i] - '0'], 2, 1);
            }
        }
    }
}

/* @implements ov2:020F9D40 ds wfcNameEnter
   of the class that the two pages for a name come from; no object of it is made */
BOOL wfcNameEnter(WfcNewName *self, WfcPage *from) {
    self->keyboard = nameKeyboardOpen();
    self->keyboard->embedded = 1;
    keyboardSetLayout(self->keyboard, 2, 0x40, 13, nameLetterKeys, nameCommandKeys);
    self->brackets = NULL;
    return FALSE;
}

/* @implements ov2:020F9DA4 ds wfcNameUpdate */
void wfcNameUpdate(WfcNewName *self) {
    nameMoveBrackets(&self->keyboard, &self->brackets);
}

/* @implements ov2:020F9EB4 ds wfcNameLeave */
void wfcNameLeave(WfcNewName *self) {
    nameKeyboardClose(&self->keyboard);
    nameBracketsClose(&self->brackets);
}

/* @implements ov2:020F9ED8 ds newNameEnter */
BOOL newNameEnter(WfcNewName *self, WfcPage *from) {
    wfcTurnIn();
    self->keyboard = nameKeyboardOpen();
    self->keyboard->embedded = 1;
    keyboardSetLayout(self->keyboard, 2, 0x40, 13, nameLetterKeys, nameCommandKeys);
    self->brackets = NULL;
    self->fresh = 1;
    return FALSE;
}

/* @implements ov2:020F9F54 ds newNameUpdate
   the name goes to the options and to the service, and the card is written */
void newNameUpdate(WfcNewName *self) {
    if (self->fresh) {
        mpScreenSay(gWfcScreen, 0x14FA, -1, 0);
        self->fresh = 0;
    }
    nameMoveBrackets(&self->keyboard, &self->brackets);
    if (self->keyboard->done) {
        textCopy(keyboardGetText(self->keyboard), gOwnName);
        netSessionSetOwnName(gOwnName);
        saveGame();
        wfcSayNothing();
        nameKeyboardClose(&self->keyboard);
        WfcSaving *saving = (WfcSaving *) objectNew(sizeof(WfcSaving));
        if (saving)
            wfcSavingInit(saving, &wfcMainPage);
        wfcGoTo(7, saving);
    }
    if (mpScreenWantsBack(gWfcScreen)) {
        soundMenuBack();
        wfcSayNothing();
        wfcGoTo(7, &wfcMainPage);
    }
}

/* @implements ov2:020FA118 ds newNameLeave */
void newNameLeave(WfcNewName *self) {
    nameKeyboardClose(&self->keyboard);
    nameBracketsClose(&self->brackets);
}

/* @implements ov2:020FA13C ds friendNameLeave */
void friendNameLeave(WfcFriendName *self) {
    nameKeyboardClose(&self->keyboard);
    nameBracketsClose(&self->brackets);
}

/* @implements ov2:020FA160 ds friendNameEnter */
BOOL friendNameEnter(WfcFriendName *self, WfcPage *from) {
    self->keyboard = nameKeyboardOpen();
    self->keyboard->embedded = 1;
    keyboardSetLayout(self->keyboard, 2, 0x40, 13, nameLetterKeys, nameCommandKeys);
    self->brackets = NULL;
    self->fresh = 1;
    return FALSE;
}

/* @implements ov2:020FA1C8 ds friendNameUpdate
   without a name the new friend is taken away again */
void friendNameUpdate(WfcFriendName *self) {
    u16 text[0x200];
    if (self->fresh) {
        mpScreenSay(gWfcScreen, 0xF6D, -1, 0);
        self->fresh = 0;
    }
    nameMoveBrackets(&self->keyboard, &self->brackets);
    if (self->keyboard->done) {
        inetRenameFriend(self->friendIndex, keyboardGetText(self->keyboard));
        nameKeyboardClose(&self->keyboard);
        textCopy(textGet(0xCC5, 0), text);
        soundMenuChoose();
        WfcSaving *saving = (WfcSaving *) objectNew(sizeof(WfcSaving));
        if (saving) {
            WfcMessage *message = (WfcMessage *) objectNew(sizeof(WfcMessage));
            if (message)
                wfcMessageInit(message, text, self->from);
            wfcSavingInit(saving, message);
        }
        wfcGoTo(10, saving);
    }
    if (mpScreenWantsBack(gWfcScreen)) {
        inetDeleteFriend(self->friendIndex);
        soundMenuBack();
        wfcSayNothing();
        wfcGoTo(7, &wfcFriendCodePage);
    }
}
#pragma optimize_for_size off
}
