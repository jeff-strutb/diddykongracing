/* pausescreen.c: the menu that stops the game, wherever it is: in a race, on the title, in any menu. It
 * shows what each player's keys and controller buttons do and changes them, and has the lines for the
 * window, the counter of pictures, the karts, the title and the way out, and in a race those that begin it again and
 * leave it. ESCAPE or a controller's VIEW opens and closes it, and in a race START as well, in place of the
 * cartridge's pause menu. A scripted run has none of this: its screens are the cartridge's.
 *
 * While it is there no tick of the game is run: the last picture is drawn again with the menu over it
 * (pauseScreenRun). Only a game over the network goes on under it, whose other players cannot wait; the
 * game sees nothing pressed meanwhile (si.c).
 *
 * All it draws with is loaded once, at the start, so that nothing of a race's memory changes for it.
 */
#include "menuscreens.h"
#include "menuselect.h"
#include "font.h"
#include "textures.h"
#include "netgame.h"
#include "netrace.h"
#include "dkr_keys.h"
#include "plat.h"

/* the things that can be chosen, by number */
#define ITEM_BUTTONS 0
#define ITEM_TABS 10
#define ITEM_ROWS 20
#define ITEM_NONE -1

#define BUTTONS 10
#define ROWS 12

/* what a button does */
enum { DO_RESUME, DO_RESTART, DO_LEAVE, DO_LEAVE_GAME, DO_DEFAULTS, DO_WINDOW, DO_FPS, DO_CRT, DO_KARTS, DO_TITLE, DO_QUIT };

/* where all is, in the 320 by 240 of the menus' picture */
#define TITLE_Y 17
#define BUTTON_X 2
#define BUTTON_Y 35
#define BUTTON_W 121
#define BUTTON_STEP 29                  /* at most; many buttons stand closer */
#define BUTTON_GAP 4
#define BUTTONS_H 188                   /* all of them, down to the table's lower edge */
#define TABLE_X 126
#define TABLE_W 192
#define TAB_Y 33
#define TAB_H 21
#define TAB_W 48                       /* a sign's size */
#define TAB_STEP 48
#define TABLE_Y 54
#define TABLE_H 169
#define HEAD_Y 64
#define ROW_Y 72                        /* the first row's top */
#define ROW_H 11
#define PAD_NAME_Y 213
#define NAME_X (TABLE_X + 5)
#define NAME_W 76
#define KEYS_X 239                      /* the middles of the two columns */
#define KEYS_W 62
#define PAD_X 291
#define PAD_W 40
#define HINT_Y 231

#define TEXTURE_SIGNS 44                /* the first player's, of the menus' pictures */
#define PANELS (BUTTONS + 1)
#define WOOD 0xFFFFFFFF                 /* the colours of the panels */
#define WOOD_CHOSEN 0xFFE080FF
#define TABLE_BLUE 0x3848C8D8

#define FONT_PLAIN 0
#define FONT_SMALL 1                    /* has every sign a key can have */
#define FONT_LARGE 2
#define SMALL_DOWN 4                    /* the letters stand so much above the middle of their line */
#define PLAIN_DOWN 2

#define FLAT_COMMANDS 16
#define ASK_NONE -1

/* gGameMode */
#define MODE_INTRO -1
#define MODE_RACE 0
#define MODE_MENU 1

extern s32 gGameMode;
extern Font *gFonts;
extern TextWindow *gTextWindows;
extern Gfx gTextSetup[];
extern Gfx gTextFillMode[2];
extern Gfx *gGfxBuffers[2];
extern Mtx *gMtxBuffers[2];
extern Gfx *gGfx;
extern Mtx *gMtx;
extern s32 gFrameIndex;
extern u8 gAudioMuteMode;
extern u8 gRumbleOn;
extern s32 gFontTight;

/* what is done, in the order of the table, and with which input */
static const struct {
    const char *name;
    s32 input;
} sRows[ROWS] = {
    { "ACCELERATE", DKR_IN_A },
    { "BRAKE", DKR_IN_B },
    { "USE ITEM", DKR_IN_Z },
    { "HOP / SLIDE", DKR_IN_R },
    { "STEER LEFT", DKR_IN_STICK_LEFT },
    { "STEER RIGHT", DKR_IN_STICK_RIGHT },
    { "DIVE", DKR_IN_STICK_UP },
    { "CLIMB / REVERSE", DKR_IN_STICK_DOWN },
    { "CAMERA", DKR_IN_C_UP },
    { "RACE DISPLAY", DKR_IN_C_DOWN },
    { "MAP", DKR_IN_C_RIGHT },
    { "PAUSE", DKR_IN_START },
};

static char sControlsText[] = "CONTROLS";
static char sExitText[] = "EXIT GAME";

static Texture *sWood;
static Texture *sLetters[FONT_TEXTURES];    /* the large font's */
static PanelSet sPanels;
static MenuTexture sSigns[DKR_PADS][2];     /* the players' signs, as the menus have them */

static s32 sWanted;                     /* it is to open: the player who wants it, from 1 */
static s32 sOpen;
static s32 sCrtRow = ITEM_NONE;
static s32 sHolds;                      /* and the game stands still for it */
static s32 sToTitle;                    /* the title was chosen, and the game is not there yet */
static s32 sItem;                       /* the one that is chosen */
static s32 sPlayer;                     /* whose controls are shown */
static s32 sSure;                       /* the button that has asked whether to do it, or ASK_NONE */
static s32 sBlink;
static u32 sSerial;                     /* another each time it opens: gxKey */
static s32 sButtons[BUTTONS];           /* what each does */
static s32 sButtonCount;
static s32 sButtonStep;                 /* from one to the next */
static s32 sAnswer;                     /* what the race is to do, for pauseScreenAnswer */

/* ---- what the rest of the game asks ---- */

/* keysText: the options' line that opens it, NULL when there is none */
char *keysText(void) {
    return dkr_scripted() ? NULL : sControlsText;
}

/* exitGameText: the title's line that ends the program, NULL when there is none */
char *exitGameText(void) {
    return dkr_scripted() || !dkr_can_quit() ? NULL : sExitText;
}

/* exitGame: asks the run to come to its end; the game's loop sees it (MachineRunEnds) */
void exitGame(void) {
    dkr_os_end();
}

/* pauseScreenAsk: has it opened at the end of this frame
   entry: the player whose controls it shows; exit: 1, or 0 in a scripted run, which has none */
s32 pauseScreenAsk(s32 player) {
    if (dkr_scripted()) {
        return FALSE;
    }
    sWanted = player + 1;
    return TRUE;
}

/* pauseScreenToTitle: the title was chosen: what runs is to give way to it */
s32 pauseScreenToTitle(void) {
    return sToTitle;
}

/* pauseScreenAtTitle: and it does */
void pauseScreenAtTitle(void) {
    sToTitle = FALSE;
}

/* pauseScreenAnswer: what was chosen for the race that is on, once
   exit: a number as pauseMenuLoop's, 0 for nothing */
s32 pauseScreenAnswer(void) {
    s32 answer;

    answer = sAnswer;
    sAnswer = 0;
    return answer;
}

/* pauseScreenInit: loads what it draws with, for good */
void pauseScreenInit(void) {
    const PictureList *pictures;
    s32 i;

    pictures = packFile(PACK_PICTURE_LIST, 0);
    sWood = textureLoad(pictures->pictures[TEXTURE_PANEL] & 0x3FFF);
    for (i = 0; i < DKR_PADS; i++) {
        sSigns[i][0].texture = textureLoad(pictures->pictures[TEXTURE_SIGNS + i] & 0x3FFF);
    }
    for (i = 0; i < FONT_TEXTURES && gFonts[FONT_LARGE].textureIds[i] != -1; i++) {
        sLetters[i] = textureLoad(gFonts[FONT_LARGE].textureIds[i]);
    }
    menuPanelsExchange(&sPanels);
    menuPanelsAlloc(PANELS);
    menuPanelsExchange(&sPanels);
}

/* ---- opened and closed ---- */

/* whether the title is what is on, or what comes before it */
static s32 isAtTitle(void) {
    return gGameMode == MODE_INTRO ||
           (gGameMode == MODE_MENU && (gMenuId == MENU_TITLE || gMenuId == MENU_LOGOS || gMenuId == MENU_PAK_CHECK));
}

static void buttonAdd(s32 does) {
    sButtons[sButtonCount++] = does;
}

static void menuOverOpen(void) {
    sPlayer = sWanted - 1;
    sWanted = 0;
    sOpen = TRUE;
    sItem = ITEM_BUTTONS;
    sSure = ASK_NONE;
    sBlink = 0;
    sSerial++;
    sButtonCount = 0;
    buttonAdd(DO_RESUME);
    if (netRaceIsOn()) {
        if (netGameIsHost()) {
            buttonAdd(DO_LEAVE);        /* (his alone: it takes all players back to the lobby) */
        } else {
            buttonAdd(DO_LEAVE_GAME);   /* the race goes on without him */
        }
    } else if (raceMayPause()) {
        if (pauseMenuHasWay(FALSE)) {
            buttonAdd(DO_RESTART);
        }
        if (pauseMenuHasWay(TRUE)) {
            buttonAdd(DO_LEAVE);
        }
    }
    buttonAdd(DO_DEFAULTS);
    if (dkr_full_screen() >= 0) {
        buttonAdd(DO_WINDOW);
    }
    buttonAdd(DO_FPS);
    if (dkr_crt_value(CRT_ENABLED) >= 0) {
        buttonAdd(DO_CRT);
    }
    if (packCount(PACK_DS_DRIVE) != 0) {
        buttonAdd(DO_KARTS);            /* (without the DS cartridge they are the original ones) */
    }
    if (!isAtTitle()) {
        buttonAdd(DO_TITLE);
    }
    if (dkr_can_quit()) {
        buttonAdd(DO_QUIT);
    }
    sButtonStep = MIN(BUTTON_STEP, BUTTONS_H / sButtonCount);
    dkr_menu_open(TRUE);
    soundPlay(SOUND_SELECT, NULL);
}

static void menuOverClose(void) {
    sOpen = FALSE;
    dkr_menu_open(FALSE);
}

/* ---- its controls ---- */

typedef struct Box {
    s32 x, y, w, h;
} Box;

/* boxOf: where a thing is
   entry: its number; exit: 1, or 0 when there is no such thing */
static s32 boxOf(s32 item, Box *box) {
    if (item >= ITEM_ROWS && item < ITEM_ROWS + ROWS) {
        box->x = TABLE_X + 4;
        box->y = ROW_Y + (item - ITEM_ROWS) * ROW_H;
        box->w = TABLE_W - 8;
        box->h = ROW_H;
        return TRUE;
    }
    if (item >= ITEM_TABS && item < ITEM_TABS + DKR_PADS) {
        box->x = TABLE_X + (item - ITEM_TABS) * TAB_STEP;
        box->y = TAB_Y;
        box->w = TAB_W;
        box->h = TAB_H;
        return TRUE;
    }
    if (item >= ITEM_BUTTONS && item < ITEM_BUTTONS + sButtonCount) {
        box->x = BUTTON_X;
        box->y = BUTTON_Y + (item - ITEM_BUTTONS) * sButtonStep;
        box->w = BUTTON_W;
        box->h = sButtonStep - (sButtonStep < BUTTON_STEP ? BUTTON_GAP / 2 : BUTTON_GAP);
        return TRUE;
    }
    return FALSE;
}

/* the thing at a place, or ITEM_NONE */
static s32 itemAt(f32 x, f32 y) {
    Box box;
    s32 item;

    for (item = 0; item < ITEM_ROWS + ROWS; item++) {
        if (boxOf(item, &box) && x >= box.x && x < box.x + box.w && y >= box.y && y < box.y + box.h) {
            return item;
        }
    }
    return ITEM_NONE;
}

/* itemStep: where a step leads to from the one that is chosen
   entry: the step, 1 is right or down; exit: the thing, the same one where there is nothing */
static s32 itemStep(s32 x, s32 y) {
    s32 n;

    if (sItem >= ITEM_ROWS) {
        n = sItem - ITEM_ROWS;
        if (y != 0) {
            return n + y < 0 ? ITEM_TABS + sPlayer : n + y >= ROWS ? sItem : sItem + y;
        }
        if (x < 0) {                    /* to the button beside it */
            n = (ROW_Y + n * ROW_H - BUTTON_Y) / sButtonStep;
            return ITEM_BUTTONS + MIN(n, sButtonCount - 1);
        }
        return sItem;
    }
    if (sItem >= ITEM_TABS) {
        n = sItem - ITEM_TABS;
        if (y != 0) {
            return y > 0 ? ITEM_ROWS : sItem;
        }
        return n + x < 0 ? ITEM_BUTTONS : n + x >= DKR_PADS ? sItem : sItem + x;
    }
    n = sItem - ITEM_BUTTONS;
    if (y != 0) {
        return ITEM_BUTTONS + (n + y + sButtonCount) % sButtonCount;
    }
    if (x > 0) {
        n = (BUTTON_Y + n * sButtonStep + sButtonStep / 2 - ROW_Y) / ROW_H;
        return n < 0 ? ITEM_TABS + sPlayer : ITEM_ROWS + MIN(n, ROWS - 1);
    }
    return sItem;
}

/* itemMove: another one is chosen; a player's sign shows his controls at once */
static void itemMove(s32 item) {
    if (item == sItem) {
        return;
    }
    sItem = item;
    sSure = ASK_NONE;
    if (item >= ITEM_TABS && item < ITEM_TABS + DKR_PADS) {
        sPlayer = item - ITEM_TABS;
    }
    soundPlay(SOUND_MOVE, NULL);
}

/* hasControls: whether there is anything to press that a player's row could wait for */
static s32 hasControls(s32 player) {
    char name[DKR_PAD_LINE];

    return player < DKR_KEY_SETS || dkr_pad_name(player, name, sizeof(name));
}

static void buttonPress(s32 button) {
    s32 does;

    does = sButtons[button];
    if ((does == DO_LEAVE || does == DO_LEAVE_GAME || does == DO_TITLE || does == DO_QUIT) && sSure != button) {
        sSure = button;                 /* only the second press does it */
        soundPlay(SOUND_SELECT, NULL);
        return;
    }
    soundPlay(does == DO_RESUME ? SOUND_BACK : SOUND_SELECT, NULL);
    switch (does) {
        case DO_RESUME:
            menuOverClose();
            break;
        case DO_RESTART:
        case DO_LEAVE:
            menuOverClose();
            if (sHolds) {
                sAnswer = pauseMenuTakeWay(does == DO_LEAVE);
            } else {
                netGameEndRace();
            }
            break;
        case DO_LEAVE_GAME:
            menuOverClose();
            if (netGameIsOpen()) {      /* (it may have come to its end under the menu) */
                netGameLeave();
            }
            break;
        case DO_DEFAULTS:
            dkr_keys_reset(sPlayer);
            break;
        case DO_WINDOW:
            dkr_set_full_screen(!dkr_full_screen());
            break;
        case DO_CRT:
            sCrtRow = CRT_ENABLED;
            break;
        case DO_FPS:
            dkr_set_fps_shown(!dkr_fps_shown());
            break;
        case DO_KARTS:
            dkr_set_karts_original(!dkr_karts_original());
            break;
        case DO_TITLE:
            sToTitle = TRUE;
            menuOverClose();
            break;
        case DO_QUIT:
            menuOverClose();
            exitGame();
            break;
    }
}

static void itemPress(void) {
    if (sItem < ITEM_TABS) {
        buttonPress(sItem - ITEM_BUTTONS);
    } else if (sItem < ITEM_ROWS) {
        itemMove(ITEM_ROWS);
    } else if (hasControls(sPlayer)) {
        dkr_keys_capture(sPlayer, sRows[sItem - ITEM_ROWS].input);
        soundPlay(SOUND_SELECT, NULL);
    } else {
        soundPlay(SOUND_BACK, NULL);
    }
}

#define CRT_X 8
#define CRT_Y 40
#define CRT_W 132
#define CRT_STEP 24

static void crtTick(DkrMenuInput in) {
    s32 row;
    s32 delta;

    if (in.clicked && in.px >= CRT_X && in.px < CRT_X + CRT_W &&
        in.py >= CRT_Y && in.py < CRT_Y + CRT_ROWS * CRT_STEP) {
        sCrtRow = (s32)(in.py - CRT_Y) / CRT_STEP;
        in.choose = TRUE;
        if (sCrtRow >= CRT_CURVE && sCrtRow <= CRT_VIGNETTE) {
            delta = (s32)((in.px - CRT_X - 6) * 100 / (CRT_W - 12));
            dkr_crt_edit(sCrtRow, MAX(0, MIN(100, delta)) - dkr_crt_value(sCrtRow));
            return;
        }
    }
    row = sCrtRow;
    if (in.back || (in.choose && row == CRT_BACK)) {
        sCrtRow = ITEM_NONE;
        soundPlay(SOUND_BACK, NULL);
    } else if (in.y) {
        sCrtRow = (row + CRT_ROWS + in.y) % CRT_ROWS;
        soundPlay(SOUND_MOVE, NULL);
    } else if (row == CRT_ENABLED && (in.choose || in.x)) {
        dkr_crt_edit(row, in.choose ? 0 : in.x);
        soundPlay(SOUND_SELECT, NULL);
    } else if (row >= CRT_CURVE && row <= CRT_VIGNETTE && in.x) {
        dkr_crt_edit(row, 2 * in.x);
    } else if (row == CRT_RESET && in.choose) {
        dkr_crt_edit(row, 0);
        soundPlay(SOUND_SELECT, NULL);
    }
}

/* menuOverTick: its controls, once a tick */
static void menuOverTick(void) {
    static s32 waited;
    DkrMenuInput in;
    s32 waits;
    s32 item;

    sBlink = (sBlink + 1) & 0x3F;
    dkr_menu_read(&in);
    if (sCrtRow != ITEM_NONE) {
        crtTick(in);
        return;
    }
    waits = dkr_keys_capturing() >= 0;
    if (waited && !waits) {
        soundPlay(SOUND_SELECT, NULL);  /* it has its new one, or keeps the old */
    }
    waited = waits;
    if (waits) {
        return;
    }
    item = in.pointed ? itemAt(in.px, in.py) : ITEM_NONE;
    if (item != ITEM_NONE && (in.clicked || item < ITEM_TABS || item >= ITEM_ROWS)) {
        itemMove(item);                 /* (a player's sign is pressed, not only passed over) */
        if (in.clicked && item >= ITEM_TABS && item < ITEM_ROWS) {
            return;
        }
        if (in.clicked) {
            itemPress();
            return;
        }
    }
    if (in.back) {
        soundPlay(SOUND_BACK, NULL);
        menuOverClose();
    } else if (in.choose) {
        itemPress();
    } else if (in.side != 0) {
        sPlayer = (sPlayer + in.side + DKR_PADS) % DKR_PADS;
        if (sItem >= ITEM_TABS && sItem < ITEM_ROWS) {
            sItem = ITEM_TABS + sPlayer;
        }
        soundPlay(SOUND_MOVE, NULL);
    } else if (in.y != 0) {
        itemMove(itemStep(0, in.y));
    } else if (in.x != 0) {
        itemMove(itemStep(in.x, 0));
    }
}

/* ---- its picture ---- */

/* fillBox: a rectangle of one colour, which may let through what is below it */
static void fillBox(Gfx **dlist, s32 x, s32 y, s32 w, s32 h, s32 r, s32 g, s32 b, s32 a) {
    gSPDisplayList((*dlist)++, gTextSetup);
    gSPShortList((*dlist)++, gTextFillMode, 2);
    gDPSetEnvColor((*dlist)++, r, g, b, a);
    gDPFillRectangle((*dlist)++, x, y, x + w, y + h);
    gDPPipeSync((*dlist)++);
}

static void words(Gfx **dlist, s32 x, s32 y, const char *text, s32 align) {
    s32 font;

    font = gTextWindows->font;
    fontDrawAt(dlist, x, y + (font == FONT_SMALL ? SMALL_DOWN : font == FONT_PLAIN ? PLAIN_DOWN : 0), text, align);
}

/* wordsShaded: words with a shadow, which can be read on wood
   entry: the display list, their middle, the text, how much of the colour the chosen thing glows in; exit: it longer */
static void wordsShaded(Gfx **dlist, s32 x, s32 y, const char *text, s32 glow) {
    fontSetColour(0, 0, 0, 255, 160);
    words(dlist, x + 1, y + 1, text, ALIGN_CENTRE);
    fontSetColour(255, 255, 255, glow, 255);
    words(dlist, x, y, text, ALIGN_CENTRE);
}

/* wordsWithin: words that stand closer when there is little room for them, and are cut at their end when
   that does not help */
static void wordsWithin(Gfx **dlist, s32 x, s32 y, const char *text, s32 width, s32 align) {
    char cut[64];
    s32 tight;
    s32 n;

    tight = gFontTight;
    snprintf(cut, sizeof(cut), "%s", text);
    if (fontTextWidth(cut, 0, FONT_SMALL) > width) {
        fontSetTight(TRUE);
    }
    for (n = strlen(cut); n > 1 && fontTextWidth(cut, 0, FONT_SMALL) > width; n--) {
        cut[n - 1] = '\0';
    }
    words(dlist, x, y, cut, align);
    fontSetTight(tight);
}

static const char *buttonText(s32 button) {
    if (sSure == button) {
        return sButtons[button] == DO_LEAVE && netRaceIsOn() ? "END IT FOR ALL?" : "ARE YOU SURE?";
    }
    switch (sButtons[button]) {
        case DO_RESUME: return "RESUME";
        case DO_RESTART: return "RESTART RACE";
        case DO_LEAVE: return "QUIT RACE";
        case DO_LEAVE_GAME: return "LEAVE GAME";
        case DO_DEFAULTS: return "DEFAULT CONTROLS";
        case DO_WINDOW: return dkr_full_screen() ? "WINDOWED" : "FULL SCREEN";
        case DO_CRT: return "CRT SETTINGS";
        case DO_FPS: return dkr_fps_shown() ? "FPS COUNTER: ON" : "FPS COUNTER: OFF";
        case DO_KARTS: return dkr_karts_original() ? "KARTS: ORIGINAL" : "KARTS: RESTORED";
        case DO_TITLE: return "QUIT TO TITLE";
    }
    return "QUIT GAME";
}

static void drawPanels(Gfx **dlist) {
    Box box;
    s32 item;

    menuPanelsExchange(&sPanels);
    menuPanelMake(NULL, TABLE_X - 160, 120 - TABLE_Y, TABLE_W, TABLE_H, 4, 4, TABLE_BLUE, NULL);
    for (item = ITEM_BUTTONS; item < ITEM_BUTTONS + sButtonCount; item++) {
        boxOf(item, &box);
        menuPanelMake(NULL, box.x - 160, 120 - box.y, box.w, box.h, 4, 4, item == sItem ? WOOD_CHOSEN : WOOD, sWood);
    }
    menuPanelsDraw(dlist);
    menuPanelsExchange(&sPanels);
}

/* drawTable: the shown player's controls
   entry: the display list, how bright the chosen row is; exit: the list, longer */
static void drawTable(Gfx **dlist, s32 glow) {
    char keys[40];
    char pad[24];
    char name[DKR_PAD_LINE];
    s32 hasPad;
    s32 hasKeys;
    s32 waits;
    s32 y;
    s32 i;

    waits = dkr_keys_capturing() >= 0;
    hasPad = dkr_pad_name(sPlayer, name, sizeof(name));
    hasKeys = sPlayer < DKR_KEY_SETS;
    fontSelect(FONT_SMALL);
    fontSetBackColour(0, 0, 0, 0);
    if (sItem >= ITEM_ROWS) {
        fillBox(dlist, TABLE_X + 4, ROW_Y + (sItem - ITEM_ROWS) * ROW_H, TABLE_W - 8, ROW_H, 255, 160 + glow / 4, 64, 150);
    }
    for (i = 0; i < ROWS; i++) {
        y = ROW_Y + i * ROW_H;
        if (hasKeys) {
            fillBox(dlist, KEYS_X - KEYS_W / 2, y + 1, KEYS_W, ROW_H - 2, 0, 0, 40, 120);
        }
        fillBox(dlist, PAD_X - PAD_W / 2, y + 1, PAD_W, ROW_H - 2, 0, 0, 40, 120);
    }
    fontSetColour(255, 255, 128, 255, 255);
    if (hasKeys) {
        words(dlist, KEYS_X, HEAD_Y, "KEYBOARD", ALIGN_CENTRE);
    }
    words(dlist, PAD_X, HEAD_Y, "PAD", ALIGN_CENTRE);
    for (i = 0; i < ROWS; i++) {
        y = ROW_Y + i * ROW_H + ROW_H / 2;
        fontSetColour(255, 255, 255, 255, 255);
        wordsWithin(dlist, NAME_X, y, sRows[i].name, NAME_W, ALIGN_MIDDLE_Y);
        if (waits && i == sItem - ITEM_ROWS) {
            if (sBlink & 16) {
                fontSetColour(255, 255, 0, 255, 255);
                words(dlist, hasKeys ? (KEYS_X - KEYS_W / 2 + PAD_X + PAD_W / 2) / 2 : PAD_X, y,
                      hasKeys ? hasPad ? "PRESS A CONTROL" : "PRESS A KEY" : "PRESS", ALIGN_CENTRE);
            }
            continue;
        }
        dkr_keys_labels(sPlayer, sRows[i].input, keys, sizeof(keys), pad, sizeof(pad));
        /* (player 2's own controller takes the keyboard from him) */
        fontSetColour(255, 255, 255, 255, sPlayer == 1 && hasPad ? 110 : 255);
        if (hasKeys) {
            wordsWithin(dlist, KEYS_X, y, keys[0] != '\0' ? keys : "-", KEYS_W - 2, ALIGN_CENTRE);
        }
        fontSetColour(255, 255, 255, 255, hasPad ? 255 : 110);
        wordsWithin(dlist, PAD_X, y, pad[0] != '\0' ? pad : "-", PAD_W - 2, ALIGN_CENTRE);
    }
    fontSetColour(160, 224, 255, 255, 255);
    wordsWithin(dlist, TABLE_X + TABLE_W / 2, PAD_NAME_Y, hasPad ? name : "NO GAME CONTROLLER", TABLE_W - 12, ALIGN_CENTRE);
}

/* Leave the rest of the paused frame at normal brightness for comparison. */
static void drawCrt(Gfx **dlist, s32 glow) {
    static const char *labels[] = {"CRT EFFECT", "CURVATURE", "SCANLINES", "RGB MASK", "VIGNETTE",
                                   "RESTORE DEFAULT", "BACK"};
    char text[32];
    s32 i, y, level;

    fillBox(dlist, CRT_X - 3, CRT_Y - 23, CRT_W + 6, CRT_ROWS * CRT_STEP + 44, 12, 22, 72, 226);
    fontSelect(FONT_PLAIN);
    fontSetBackColour(0, 0, 0, 0);
    wordsShaded(dlist, CRT_X + CRT_W / 2, CRT_Y - 12, "CRT SETTINGS", 0);
    fontSelect(FONT_SMALL);
    for (i = 0; i < CRT_ROWS; i++) {
        y = CRT_Y + CRT_STEP * i;
        if (i == sCrtRow) {
            fillBox(dlist, CRT_X, y, CRT_W, CRT_STEP - 1, 255, 150 + glow / 4, 48, 176);
        }
        if (i >= CRT_CURVE && i <= CRT_VIGNETTE) {
            level = dkr_crt_value(i);
            fillBox(dlist, CRT_X + 6, y + 16, CRT_W - 12, 3, 0, 0, 40, 200);
            if (level > 0) {
                fillBox(dlist, CRT_X + 6, y + 16, (CRT_W - 12) * level / 100, 3, 255, 226, 88, 255);
            }
            snprintf(text, sizeof(text), "%s  %d%%", labels[i], level);
            wordsShaded(dlist, CRT_X + CRT_W / 2, y + 8, text, 0);
        } else {
            snprintf(text, sizeof(text), "%s%s", labels[i],
                     i == CRT_ENABLED ? (dkr_crt_value(i) ? ": ON" : ": OFF") : "");
            wordsShaded(dlist, CRT_X + CRT_W / 2, y + 12, text, 0);
        }
    }
    wordsShaded(dlist, CRT_X + CRT_W / 2, CRT_Y + CRT_STEP * CRT_ROWS + 9, "LEFT / RIGHT TO ADJUST", 0);
}

/* menuOverDraw: the menu over all that was drawn before
   entry: the display list; exit: it extended, the text's font and colours as they were */
static void menuOverDraw(Gfx **dlist) {
    Texture *letters[FONT_TEXTURES];
    TextWindow kept;
    Box box;
    const char *title;
    s32 tight;
    s32 bright;
    u32 serial;
    s32 glow;
    s32 left;
    s32 top;
    s32 right;
    s32 bottom;
    s32 i;

    glow = sBlink * 8;
    if (glow >= 256) {
        glow = 511 - glow;
    }
    kept = *gTextWindows;
    serial = gMenuKeySerial;
    gMenuKeySerial = ~sSerial;          /* (no menu's that may be open below) */
    /* (the font may be nobody's at the moment; its letters are kept here) */
    memcpy(letters, gFonts[FONT_LARGE].textures, sizeof(letters));
    memcpy(gFonts[FONT_LARGE].textures, sLetters, sizeof(sLetters));
    menuKey((*dlist)++, MENU_KEY_REST);
    /* (the race may have drawn one player's part of the screen last) */
    gDPSetScissor((*dlist)++, G_SC_NON_INTERLACE, 0, 0, 320, 240);
    if (sCrtRow != ITEM_NONE) {
        menuKey((*dlist)++, MENU_KEY_OWN);
        drawCrt(dlist, glow);
        menuKey((*dlist)++, MENU_KEY_REST);
        memcpy(gFonts[FONT_LARGE].textures, letters, sizeof(letters));
        gMenuKeySerial = serial;
        *gTextWindows = kept;
        return;
    }
    videoGetEdges(&left, &top, &right, &bottom);
    fillBox(dlist, left, top, right - left, bottom - top, 0, 0, 0, 140);
    drawPanels(dlist);
    menuKey((*dlist)++, MENU_KEY_OWN);
    title = sHolds ? "PAUSED" : "CONTROLS";
    fontSelect(FONT_LARGE);
    fontSetBackColour(0, 0, 0, 0);
    fontSetColour(0, 0, 0, 255, 128);
    words(dlist, 162, TITLE_Y + 3, title, ALIGN_CENTRE);
    fontSetColour(255, 255, 255, 0, 255);
    words(dlist, 160, TITLE_Y, title, ALIGN_CENTRE);
    tight = gFontTight;
    fontSetTight(TRUE);
    fontSelect(FONT_PLAIN);
    for (i = 0; i < sButtonCount; i++) {
        boxOf(ITEM_BUTTONS + i, &box);
        wordsShaded(dlist, box.x + box.w / 2, box.y + box.h / 2, buttonText(i), i == sItem - ITEM_BUTTONS ? glow / 2 : 0);
    }
    fontSetTight(tight);
    drawReset(dlist);
    for (i = 0; i < DKR_PADS; i++) {
        boxOf(ITEM_TABS + i, &box);
        bright = i == sPlayer ? 255 : 110;
        texturesDraw(dlist, sSigns[i], box.x, box.y, bright, bright, bright, 255);
    }
    drawReset(dlist);
    rcpStartDrawing(dlist);
    drawTable(dlist, glow);
    if (boxOf(sItem, &box) && sItem < ITEM_ROWS) {
        i = 0xFFFF0000 | (glow << 8) | 255;
        menuDrawBorder(dlist, box.x, box.y, box.w, box.h, 2, 2, i, i, i, i);
    }
    fontSelect(FONT_SMALL);
    fontSetBackColour(0, 0, 0, 0);
    wordsShaded(dlist, 160, HINT_Y,
                dkr_keys_capturing() < 0 ? "CHOOSE A CONTROL TO CHANGE IT"
                : dkr_touch_there()      ? "A TOUCH LEAVES IT AS IT WAS"
                                         : "ESCAPE LEAVES IT AS IT WAS",
                0);
    menuKey((*dlist)++, MENU_KEY_REST);
    memcpy(gFonts[FONT_LARGE].textures, letters, sizeof(letters));
    gMenuKeySerial = serial;
    *gTextWindows = kept;
}

/* fpsDraw: the counter of the pictures shown, in the window's upper left corner, above the race display
   entry: the display list; exit: it extended */
void fpsDraw(Gfx **dlist) {
    TextWindow kept;
    char text[16];
    s32 left;
    s32 top;
    s32 right;
    s32 bottom;

    if (dkr_scripted() || !dkr_fps_shown()) {
        return;
    }
    if (dkr_fps() >= 0) {
        snprintf(text, sizeof(text), "%d FPS", dkr_fps());
    } else {
        snprintf(text, sizeof(text), "- FPS");
    }
    videoGetEdges(&left, &top, &right, &bottom);
    kept = *gTextWindows;
    rcpStartDrawing(dlist);
    gDPSetScissor((*dlist)++, G_SC_NON_INTERLACE, 0, 0, 320, 240);
    fontSelect(FONT_SMALL);
    fontSetColour(255, 255, 255, 0, 255);
    fontSetBackColour(0, 0, 0, 0xA0);
    gxAnchor((*dlist)++, GX_LEFT);
    fontDrawAt(dlist, 6, top + 3, text, 0);
    gxAnchor((*dlist)++, GX_CENTRE);
    *gTextWindows = kept;
}

/* ---- run ---- */

/* pauseScreenFrame: at the end of a frame's drawing: opens the menu when it is asked for, and over a game
   that cannot wait runs and draws it
   entry: the display list and the matrices, whether the frame is shown; exit: 1 when the game is to stand still
   (pauseScreenRun) once the frame is handed over */
s32 pauseScreenFrame(Gfx **dlist, Mtx **mtx, s32 shown) {
    s32 player;

    player = dkr_menu_asked();
    if (player != 0) {
        sWanted = player;
    }
    if (sWanted != 0 && !sOpen && shown && !sToTitle) {
        menuOverOpen();
        sHolds = netGameState() == NET_OFF;
        if (sHolds) {
            return TRUE;
        }
    }
    if (sOpen) {
        menuOverTick();
    }
    if (sOpen) {
        rcpStartDrawing(dlist);
        gxAnchor((*dlist)++, GX_CENTRE);
        cameraDrawFlat(dlist, mtx);
        menuOverDraw(dlist);
    }
    return FALSE;
}

/* pauseScreenRun
   WHAT IT DOES: keeps the game where it is while the menu is there
   HOW: each retrace shows the frame's own display list again, and the menu over it; the sound is the
        pause's, only the menu's own and quiet music
   WAITS: for the player
   entry: the frame's list, whose memory nobody touches before the next frame; exit: the menu closed, or
   the run at its end */
void pauseScreenRun(Gfx *behind) {
    static Gfx flat[2][FLAT_COMMANDS];
    Gfx *end;
    s32 mute;
    s32 rumble;

    mute = gAudioMuteMode;
    rumble = gRumbleOn;
    audioSetMuteMode(1);
    rumbleEnable(FALSE);
    /* (once: the views it takes would else run out, there are so many for a frame) */
    gMtx = gMtxBuffers[gFrameIndex];
    end = flat[gFrameIndex];
    cameraDrawFlat(&end, &gMtx);
    gSPEndDisplayList(end++);
    while (sOpen) {
        MachineRetraceWait();
        if (MachineRunEnds()) {
            menuOverClose();
            break;
        }
        menuOverTick();
        if (!sOpen) {
            break;
        }
        gGfx = gGfxBuffers[gFrameIndex];
        gSPDisplayList(gGfx++, behind);
        rcpStartDrawing(&gGfx);
        gxAnchor(gGfx++, GX_CENTRE);
        gSPDisplayList(gGfx++, flat[gFrameIndex]);
        menuOverDraw(&gGfx);
        fpsDraw(&gGfx);
        gSPEndDisplayList(gGfx++);
        MachineFrameDraw(gGfxBuffers[gFrameIndex]);
    }
    rumbleEnable(rumble);
    if (sAnswer == 0) {                 /* (else the race is quiet until it is gone, as under the cartridge's menu) */
        audioSetMuteMode(sToTitle ? 0 : mute);
    }
    sHolds = FALSE;
}
