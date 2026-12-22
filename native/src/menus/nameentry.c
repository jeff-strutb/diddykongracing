/* nameentry.c: names: three letters packed into 15 bits, and the row of letters that turns past to
 * enter them.
 */
#include "menuscreens.h"
#include "dkr_touch.h"

/* the letters after Z . ? of the row */
#define LETTER_SPACE 28
#define LETTER_DELETE 29
#define LETTER_OK 30

#define LETTER_WIDTH 40
#define THING_NAME 100                  /* the name itself, to dkr_touch.h; a letter is its number */
#define STICK_LIMIT 34
#define REPEAT_FIRST 28                 /* ticks until a held stick moves again, and then every 6 */
#define REPEAT_NEXT 6

extern s32 gNameEntryY;                 /* of the row of letters */
extern s32 gNameEntryNameX;             /* where the name is written, in which font */
extern s32 gNameEntryNameY;
extern s32 gNameEntryFont;
extern s32 gNameEntryCount;             /* letters entered */
extern char gNameEntryLetter[4];        /* one letter as a text */
extern s32 *gNameEntryChosen;           /* the letter under the cursor, kept by the caller */
extern char *gNameEntryName;
extern s32 gNameEntryLength;
extern f32 gNameEntryScroll;            /* the letter in the middle, follows gNameEntryChosen */
extern s32 gNameEntryDone;
extern s32 gNameEntryDirection;         /* the stick's: -1, 0, 1 */
extern s32 gNameEntryHeld;              /* and for how many ticks */

/* @implements 0x800976F8 us nameUnpack
   WHAT IT DOES: writes a packed name out as text
   HOW: 5 bits a letter, the last lowest, through gNameAlphabet
   WAITS: no
   entry: the packed name, room for the text and its end, the number of letters; exit: name */
void nameUnpack(s32 packed, char *name, s32 letters) {
    s32 i;

    name[letters] = '\0';
    for (i = letters - 1; i >= 0; i--) {
        name[i] = gNameAlphabet[packed & 0x1F];
        packed = (u32) packed >> 5;
    }
}

/* @implements 0x80097744 us namePack
   WHAT IT DOES: packs a name into 5 bits a letter
   HOW: spaces after the end; a letter that is not in the row gives 31
   WAITS: no
   entry: the name, the number of letters; exit: the packed name */
s32 namePack(char *name, s32 letters) {
    s32 packed;
    s32 more;
    s32 i;
    s32 j;
    char letter;

    packed = 0;
    more = 1;
    for (i = 0; i < letters; i++) {
        if (name[i] == '\0') {
            more = 0;
        }
        if (!more) {
            letter = ' ';
        } else {
            letter = name[i];
        }
        for (j = 0; j < ALPHABET_SIZE && letter != gNameAlphabet[j]; j++) {
        }
        packed = (packed << 5) | (j & 0x1F);
    }
    return packed;
}

/* @implements 0x800977D0 us nameTrim
   WHAT IT DOES: copies a name without the spaces at its end
   HOW: a run of spaces is copied only when a letter follows it
   WAITS: no
   entry: the name, room for the copy; exit: to */
void nameTrim(char *from, char *to) {
    s32 i;
    s32 start;

    i = 0;
    start = 0;
    while (from[i]) {
        if (from[i] == ' ') {
            start = i;
            i++;
            while (from[i] == ' ') {
                i++;
            }
            if (from[i]) {
                while (start < i) {
                    *to++ = from[start++];
                }
            }
        } else {
            *to++ = from[i++];
        }
    }
    *to = '\0';
}

/* @implements 0x80097874 us nameEntryStart
   WHAT IT DOES: begins the entry of a name
   HOW: only the state; nameEntryLoop does the rest
   WAITS: no
   entry: the row's y, the name's x, y and font, the letter to start at, the name's buffer and
   length; exit: the entry's state */
void nameEntryStart(s32 y, s32 nameX, s32 nameY, s32 font, s32 *letter, char *name, s32 length) {
    gNameEntryY = y;
    gNameEntryNameX = nameX;
    gNameEntryNameY = nameY;
    gNameEntryFont = font;
    gNameEntryChosen = letter;
    gNameEntryName = name;
    gNameEntryLength = length;
    gNameEntryCount = 0;
    gNameEntryScroll = *gNameEntryChosen;
    gNameEntryDone = 0;
    gNameEntryDirection = 0;
    gNameEntryHeld = 0;
    fontLoad(2);
}

/* nameLetterTouch: a letter of the row; the row turns the shorter way to it. With a full name only the
   last two do something: OK as A, DEL as B */
static void nameLetterTouch(s32 letter, s32 x, s32 y) {
    s32 right;

    right = letter - *gNameEntryChosen;
    if (right > ALPHABET_SIZE / 2) {
        right -= ALPHABET_SIZE;
    } else if (right < -(ALPHABET_SIZE / 2)) {
        right += ALPHABET_SIZE;
    }
    if (gNameEntryCount < gNameEntryLength) {
        dkr_touch_box(x - 18, y - 14, x + 18, y + 14, letter, right, 0, DKR_THEN_A);
    } else if (letter == LETTER_OK || letter == LETTER_DELETE) {
        dkr_touch_box(x - 18, y - 14, x + 18, y + 14, letter, 0, 0, letter == LETTER_OK ? DKR_THEN_A : DKR_THEN_B);
    }
}

/* nameEntryFinish: ends the entry; what is missing of the name are spaces, and one not touched stays */
static void nameEntryFinish(void) {
    s32 i;

    if (gNameEntryCount != 0 || gNameEntryName[0] == '\0') {
        for (i = gNameEntryCount; i < gNameEntryLength; i++) {
            gNameEntryName[i] = ' ';
        }
    }
    gNameEntryName[gNameEntryLength] = '\0';
    soundPlay(SOUND_SELECT, NULL);
    gNameEntryDone = 1;
}

/* nameEntryPut: one more letter; behind the last OK is chosen */
static void nameEntryPut(s32 letter) {
    gNameEntryName[gNameEntryCount] = gNameAlphabet[letter];
    gNameEntryCount++;
    gNameEntryName[gNameEntryCount] = '\0';
    soundPlay(SOUND_SELECT, NULL);
    if (gNameEntryCount >= gNameEntryLength) {
        *gNameEntryChosen = LETTER_OK;
    }
}

/* nameEntryKey: takes what was typed on the system's keyboard */
static void nameEntryKey(void) {
    s32 key;
    s32 letter;

    dkr_text_ask(gNameEntryCount > 0 ? gNameEntryName : "");
    key = dkr_text_key();
    if (key == '\r') {
        nameEntryFinish();
    } else if (key == '\b') {
        if (gNameEntryCount > 0) {
            gNameEntryCount--;
            gNameEntryName[gNameEntryCount] = '\0';
        }
        soundPlay(SOUND_BACK, NULL);
    } else if (key != 0 && gNameEntryCount < gNameEntryLength) {
        for (letter = 0; letter <= LETTER_SPACE; letter++) {
            if (gNameAlphabet[letter] == key) {
                nameEntryPut(letter);
                break;
            }
        }
    }
}

/* @implements 0x80097918 us nameEntryDraw
   WHAT IT DOES: draws the row of letters around the chosen one, and the name so far
   HOW: from the middle to the window's right edge, then to the left; the last three are SP, DEL and OK
   WAITS: no
   entry: frames passed (not used); exit: gMenuDlist */
void nameEntryDraw(s32 updateRate) {
    s32 x;
    s32 letter;
    s32 startX;
    s32 stepX;
    s32 step;
    s32 pass;
    s32 first;
    s32 y;
    s32 place;                  /* counted from the middle */
    s32 left;
    s32 top;
    s32 right;
    s32 bottom;
    char name[8];
    char *text;

    videoGetEdges(&left, &top, &right, &bottom);
    first = gNameEntryScroll;
    startX = 160 - (s32) ((gNameEntryScroll - first) * 40.0f);
    fontSetBackColour(0, 0, 0, 0);
    fontSelect(0);
    fontSetColour(0, 0, 0, 255, 128);
    fontDrawAt(&gMenuDlist, 162, gNameEntryY - 22, gMenuText[TEXT_ENTER_INITIALS], ALIGN_CENTRE);
    fontSetColour(255, 128, 255, 96, 255);
    fontDrawAt(&gMenuDlist, 160, gNameEntryY - 24, gMenuText[TEXT_ENTER_INITIALS], ALIGN_CENTRE);
    y = gNameEntryY;
    pass = 0;
    do {
        x = startX;
        letter = first;
        if (pass != 0) {
            x -= LETTER_WIDTH;
            letter--;
            stepX = -LETTER_WIDTH;
            step = -1;
        } else {
            stepX = LETTER_WIDTH;
            step = 1;
        }
        place = pass != 0 ? -1 : 0;
        while (x >= left - 15 && x < right + 16) {
            if (letter < 0) {
                letter = LETTER_OK;
            }
            if (letter > LETTER_OK) {
                letter = 0;
            }
            /* 15 to each side are every letter once; the row goes round, so the next are the same again */
            menuKey(gMenuDlist++, MENU_KEY_LINE + letter + ((place + 15 + 62) / 31) * 32);
            if (letter == *gNameEntryChosen) {
                fontSetColour(255, 255, 255, 0, 255);
            } else {
                fontSetColour(0, 0, 0, 128, 255);
            }
            nameLetterTouch(letter, x, y);
            if (letter < LETTER_SPACE) {
                fontSelect(2);
                gNameEntryLetter[0] = gNameAlphabet[letter];
                fontDrawAt(&gMenuDlist, x, y, gNameEntryLetter, ALIGN_CENTRE);
            } else {
                fontSelect(0);
                if (letter == LETTER_SPACE) {
                    fontDrawAt(&gMenuDlist, x, y, "SP", ALIGN_CENTRE);
                } else if (letter == LETTER_DELETE) {
                    fontDrawAt(&gMenuDlist, x, y, "DEL", ALIGN_CENTRE);
                } else {
                    fontDrawAt(&gMenuDlist, x, y, "OK", ALIGN_CENTRE);
                }
            }
            x += stepX;
            letter += step;
            place += step;
        }
        pass++;
    } while (pass < 2);
    menuKey(gMenuDlist++, MENU_KEY_REST);
    text = name;
    nameTrim(gNameEntryName, text);
    if (text != NULL) {
        fontSelect(gNameEntryFont);
        fontSetColour(0, 0, 0, 255, 128);
        fontDrawAt(&gMenuDlist, gNameEntryNameX + 1, gNameEntryNameY + 3, text, ALIGN_CENTRE);
        fontSetColour(255, 255, 255, 0, 255);
        dkr_touch_box(gNameEntryNameX - 30, gNameEntryNameY - 12, gNameEntryNameX + 30, gNameEntryNameY + 12, THING_NAME, 0, 0, DKR_THEN_TYPE);
        fontDrawAt(&gMenuDlist, gNameEntryNameX, gNameEntryNameY, text, ALIGN_CENTRE);
    }
}

/* @implements 0x80097D10 us nameEntryLoop
   WHAT IT DOES: runs the entry of a name with the first controller
   HOW: the stick turns the row, repeating while held; the row follows by a tenth of the shorter way
        each tick; a full name takes only the end or one letter back
   WAITS: no
   entry: frames passed; exit: 1 when the name is finished */
s32 nameEntryLoop(s32 updateRate) {
    s32 letter;
    s32 stick;
    s32 buttons;
    s32 i;
    f32 target;
    f32 up;
    f32 down;
    f32 step;

    buttons = joypadNew(0);
    stick = joypadStickX(0);
    if (stick >= -STICK_LIMIT && stick <= STICK_LIMIT) {
        stick = 0;
    }
    if (stick < 0) {
        if (gNameEntryDirection >= 0) {
            gNameEntryHeld = 0;
            gNameEntryDirection = -1;
        }
        gNameEntryHeld += updateRate;
        if (updateRate != gNameEntryHeld) {
            if (gNameEntryHeld < REPEAT_FIRST) {
                stick = 0;
            } else {
                gNameEntryHeld -= REPEAT_NEXT;
            }
        }
    } else if (stick > 0) {
        if (gNameEntryDirection <= 0) {
            gNameEntryHeld = 0;
            gNameEntryDirection = 1;
        }
        gNameEntryHeld += updateRate;
        if (updateRate != gNameEntryHeld) {
            if (gNameEntryHeld < REPEAT_FIRST) {
                stick = 0;
            } else {
                gNameEntryHeld -= REPEAT_NEXT;
            }
        }
    } else {
        gNameEntryHeld = 0;
        gNameEntryDirection = 0;
    }
    target = *gNameEntryChosen;
    for (i = 0; i < updateRate; i++) {
        if (gNameEntryScroll <= target) {
            up = target - gNameEntryScroll;
            down = target - (gNameEntryScroll + 31.0f);
        } else {
            up = (target + 31.0f) - gNameEntryScroll;
            down = target - gNameEntryScroll;
        }
        if (up * up < down * down) {
            step = up;
        } else {
            step = down;
        }
        gNameEntryScroll += step * 0.1f;
        while (gNameEntryScroll >= 31.0f) {
            gNameEntryScroll -= 31.0f;
        }
        while (gNameEntryScroll < 0.0f) {
            gNameEntryScroll += 31.0f;
        }
    }
    if (gNameEntryCount < gNameEntryLength) {
        if (buttons & BUTTONS_ACCEPT) {
            if (*gNameEntryChosen < LETTER_DELETE) {
                nameEntryPut(*gNameEntryChosen);
            } else if (*gNameEntryChosen == LETTER_DELETE) {
                if (gNameEntryCount > 0) {
                    gNameEntryCount--;
                    gNameEntryName[gNameEntryCount] = '\0';
                }
                soundPlay(SOUND_BACK, NULL);
            } else {
                nameEntryFinish();
            }
        } else if (buttons & CONT_B) {
            if (gNameEntryCount > 0) {
                gNameEntryCount--;
            }
            gNameEntryName[gNameEntryCount] = '\0';
            soundPlay(SOUND_BACK, NULL);
        } else {
            letter = *gNameEntryChosen;
            if (stick < 0) {
                letter--;
            }
            if (stick > 0) {
                letter++;
            }
            if (letter < 0) {
                letter = LETTER_OK;
            }
            if (letter > LETTER_OK) {
                letter = 0;
            }
            if (letter != *gNameEntryChosen) {
                soundPlay(SOUND_MOVE, NULL);
                *gNameEntryChosen = letter;
            }
        }
    } else if (buttons & BUTTONS_ACCEPT) {
        soundPlay(SOUND_SELECT, NULL);
        gNameEntryDone = 1;
    } else if (buttons & CONT_B) {
        gNameEntryCount--;
        gNameEntryName[gNameEntryCount] = '\0';
        soundPlay(SOUND_BACK, NULL);
    }
    if (!gNameEntryDone) {
        nameEntryKey();
    }
    nameEntryDraw(updateRate);
    return gNameEntryDone;
}

/* @implements 0x800981E8 us nameEntryFree
   WHAT IT DOES: frees the large font the entry took
   HOW: font 2
   WAITS: no
   entry: nothing; exit: nothing */
void nameEntryFree(void) {
    fontFree(2);
}
