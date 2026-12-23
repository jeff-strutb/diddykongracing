/* netmenu.c: the network game's screens: host or find a game, the games that were found, and the lobby,
 * where the players meet, choose what they are and what they drive, and come back to after each race.
 * Who is there and what they want is kept by src/net/netgame.c; the track is chosen on the game's own
 * screen for it (trackselect.c). The texts are the port's own and there in English only.
 */
#include "menuscreens.h"
#include "menuselect.h"
#include "netgame.h"
#include "dkr_touch.h"
#include <stdlib.h>

/* gMenuStage */
#define STAGE_FIRST 0
#define STAGE_FIND 1
#define STAGE_LOBBY 2

/* the lines of the first screen */
#define FIRST_HOST 0
#define FIRST_FIND 1
#define FIRST_NEARBY 2                  /* only where there is such a thing */
#define FIRST_RETURN 3
#define FIRST_TOP 96
#define FIRST_STEP 24

/* what can be chosen in the lobby, from the top down; the host has all of them, the others READY where he has START */
#define LOBBY_VEHICLE 0
#define LOBBY_CHARACTER 1
#define LOBBY_TRACK 2
#define LOBBY_COMPUTERS 3
#define LOBBY_START 4
#define LOBBY_LEAVE 5
#define LOBBY_LINES 6

#define TO_STAGE -1                     /* sLeaving: not to a menu; the title's number is 0 */

#define FONT_PLAIN 0
#define FONT_SMALL 1
#define FONT_LARGE 2

#define SCENE LEVEL_GAME_SELECT         /* the level behind these screens */
#define TUNE 24
#define TRACK_START 5                   /* the level a new game begins with: the first of the first world */
#define PANELS (NET_PLAYERS + 4)        /* the cards and the buttons */
#define VOICE_START 414                 /* a character's voice number is added */
#define SOUND_NOT_OPEN 106

/* a player's card, and the row of characters under them */
#define CARD_LEFT 12
#define CARD_STEP 75
#define CARD_WIDTH 71
#define CARD_TOP 34
#define CARD_HEIGHT 94
#define ROW_TOP 145
#define ROW_STEP 29
#define ROW_SCALE 0.65f
#define PORTRAIT 40
#define LINE_TOP 184
#define LINE_STEP 15

/* with touch: larger lines, and the lobby's are buttons, two beside each other */
#define TOUCH_FIRST_TOP 82
#define TOUCH_FIRST_STEP 30
#define BUTTON_WIDTH 146
#define BUTTON_HEIGHT 27
#define BUTTON_LEFT 12
#define BUTTON_RIGHT 162
#define BUTTON_TOP 179
#define BUTTON_LOW 210

#define THING_CHARACTER 20              /* to dkr_touch.h: the characters, the vehicle, the games */
#define THING_VEHICLE 40
#define THING_GAME 50

#define KEY_CARD MENU_KEY_OWN           /* and the player */
#define KEY_ROW (MENU_KEY_OWN + 0x10)   /* and the place in the row */

#define PRESS_NONE 0
#define PRESS_MOVE 1
#define PRESS_SELECT 2
#define PRESS_BACK 3
#define PRESS_WRONG 4

static s16 sPortraitTextures[] = { 50, 51, 52, 53, 54, 55, 56, 57, 58, 59, -1 };
static s16 sSignTextures[] = { 24, 25, 26, 27, 28, 29, 30, 31, 32, 33, 34, 35, 44, 45, 46, 47, 60, 61, 62, 63, TEXTURE_PANEL, -1 };
static char *sNames[CHARACTERS] = {
    "KRUNCH", "BUMPER", "TIPTUP", "CONKER", "TIMBER", "BANJO", "DRUMSTICK", "PIPSY", "T.T.", "DIDDY",
};
static char sTitle[] = "NETWORK GAME";

static s32 sAway;                       /* the screen has made room for a race */
static s32 sLeaving = TO_STAGE;                    /* where the fade leads to: a menu number, or TO_STAGE */
static s32 sToStage;
static s32 sTurnedAway;                /* why the last game that was asked could not be joined (NET_WHY_) */
static s32 sTrackChosen = TRACK_START;
static s32 sCharacterChosen = -1;       /* what the player was last */
static u8 sOpen[CHARACTERS];            /* the characters that can be chosen, from left to right */
static s32 sOpenCount;
static struct SoundState *sVoice;

extern MenuTexture *gVehiclePictures[]; /* three to a vehicle: its picture, its line taken and not */
extern MenuTexture *gPlayerSigns[PLAYERS];
extern u8 gPauseColours[4][4];          /* the players' colours */
extern char *gPlaceNames[];
extern SelectPlace *gSelectPlaces;
extern SelectPlace gSelectPlacesAll[];
extern SelectPlace gSelectPlacesWithDrumstick[];
extern SelectPlace gSelectPlacesWithTT[];
extern SelectPlace gSelectPlacesFirst[];

/* networkText: the title's line that opens the screen, NULL when there is none: a scripted run has the
   cartridge's title */
char *networkText(void) {
    return keysText() != NULL || getenv("DKR_NETWORK") != NULL ? sTitle : NULL;
}

/* netCharacterName: a character's name */
char *netCharacterName(s32 character) {
    return character >= 0 && character < CHARACTERS ? sNames[character] : "";
}

/* the characters that are open here, as on the screen where they are chosen; the computer's racers are
   drawn from the same (selectComputerRacers) */
static void openCharacters(void) {
    SelectPlace *places;
    s32 i;

    sOpenCount = 8;
    if (menuCodeBit1()) {
        places = menuCodeBit0() ? gSelectPlacesAll : gSelectPlacesWithDrumstick;
        sOpenCount += menuCodeBit0() ? 2 : 1;
    } else if (menuCodeBit0()) {
        places = gSelectPlacesWithTT;
        sOpenCount++;
    } else {
        places = gSelectPlacesFirst;
    }
    gSelectPlaces = places;
    for (i = 0; i < sOpenCount; i++) {
        sOpen[i] = places[i].character;
    }
}

/* the place of a character in the row; -1: it is not open here */
static s32 openPlace(s32 character) {
    s32 i;

    for (i = 0; i < sOpenCount; i++) {
        if (sOpen[i] == character) {
            return i;
        }
    }
    return -1;
}

/* ---- opened and closed ---- */

/* netMenuInit
   WHAT IT DOES: opens the network game's screen: the lobby when a game is on, else the first
   entry: nothing; exit: its pictures loaded, the music on */
void netMenuInit(void) {
    s32 state;

    gMenuDelay = 0;
    gMenuBlink = 0;
    gMenuConfirm = CONFIRM_NONE;
    sAway = FALSE;
    sLeaving = TO_STAGE;
    sVoice = NULL;
    state = netGameState();
    gMenuStage = state >= NET_LOBBY ? STAGE_LOBBY : STAGE_FIRST;
    gMenuCursor = gMenuStage != STAGE_LOBBY ? FIRST_HOST : !netGameIsHost() || netGameCount() < 2 ? LOBBY_CHARACTER : LOBBY_START;
    openCharacters();
    if (sCharacterChosen < 0) {
        sCharacterChosen = sOpen[0];
    }
    fontLoad(FONT_LARGE);
    menuTexturesLoad(sPortraitTextures);
    menuTexturesLoad(sSignTextures);
    menuSetPortraits();
    menuSetPairTextures();
    menuSetArrowTextures();
    menuSetVehicleSigns();
    menuPanelsAlloc(PANELS);
    menuPanelSetRepeat(1.0f, 1.0f);
    transitionBegin(gFadeMenuIn);
    musicSetVoiceLimit(24);
    musicPlay(TUNE);
    musicLock();
}

/* netMenuFree: gives back what the screen loaded */
void netMenuFree(void) {
    musicUnlock();
    menuPanelsFree();
    menuTexturesFree(sSignTextures);
    menuTexturesFree(sPortraitTextures);
    fontFree(FONT_LARGE);
}

/* netMenuIsAway: whether a race can be loaded: the screen is black and has given everything back */
s32 netMenuIsAway(void) {
    return gMenuId == MENU_NETWORK && sAway;
}

/* ---- drawing ---- */

static s32 glowNow(void) {
    s32 glow;

    glow = gMenuBlink * 8;
    return glow >= 256 ? 511 - glow : glow;
}

static void drawTitle(char *title, s32 y) {
    fontSelect(FONT_LARGE);
    fontSetBackColour(0, 0, 0, 0);
    fontSetColour(0, 0, 0, 255, 128);
    fontDrawAt(&gMenuDlist, 161, y + 3, title, ALIGN_CENTRE);
    fontSetColour(255, 255, 255, 0, 255);
    fontDrawAt(&gMenuDlist, 160, y, title, ALIGN_CENTRE);
}

/* a line to choose; it glows when the cursor is on it */
static void drawLine(s32 line, s32 x, s32 y, char *text, s32 then) {
    menuKey(gMenuDlist++, MENU_KEY_LINE + line);
    fontSelect(FONT_PLAIN);
    fontSetBackColour(0, 0, 0, 0);
    fontSetColour(255, 255, 255, line == gMenuCursor && gMenuConfirm == CONFIRM_NONE ? glowNow() : 0, 255);
    menuTouchText();
    dkr_touch_pick(line, then);
    fontDrawAt(&gMenuDlist, x, y, text, ALIGN_CENTRE);
    menuKey(gMenuDlist++, MENU_KEY_REST);
}

/* the wood of one of the lobby's buttons; with the cards', for all of them are drawn at once */
static void buttonMake(s32 line, s32 x, s32 y) {
    menuPanelMake(NULL, x - 160, 120 - y, BUTTON_WIDTH, BUTTON_HEIGHT, 4, 4, line == gMenuCursor ? 0xFFE080FF : 0xB0E0C0FF,
                  gMenuTextures[TEXTURE_PANEL]);
}

/* and what is on it, as large as it has room for */
static void buttonDraw(s32 line, s32 x, s32 y, char *text, s32 then) {
    s32 width;

    menuKey(gMenuDlist++, MENU_KEY_LINE + line);
    fontSelect(FONT_PLAIN);
    width = fontTextWidth(text, 0, FONT_PLAIN);
    if (width * TOUCH_GROWS > BUTTON_WIDTH - 12) {
        fontSetSize((BUTTON_WIDTH - 12.0f) / width);
    } else {
        fontSetSize(TOUCH_GROWS);
    }
    fontSetBackColour(0, 0, 0, 0);
    fontSetColour(255, 255, 255, line == gMenuCursor && gMenuConfirm == CONFIRM_NONE ? glowNow() : 0, 255);
    dkr_touch_pick_box(x, y, x + BUTTON_WIDTH, y + BUTTON_HEIGHT, line, then);
    fontDrawAt(&gMenuDlist, x + BUTTON_WIDTH / 2, y + BUTTON_HEIGHT / 2 + 1, text, ALIGN_CENTRE);
    menuKey(gMenuDlist++, MENU_KEY_REST);
}

static void drawSmall(s32 x, s32 y, const char *text, s32 r, s32 g, s32 b) {
    fontSelect(FONT_SMALL);
    fontSetBackColour(0, 0, 0, 0);
    fontSetColour(0, 0, 0, 255, 192);
    fontDrawAt(&gMenuDlist, (x == TEXT_CENTRE ? 160 : x) + 1, y + 1, text, ALIGN_CENTRE);
    fontSetColour(r, g, b, 255, 255);
    fontDrawAt(&gMenuDlist, x == TEXT_CENTRE ? 160 : x, y, text, ALIGN_CENTRE);
}

/* why the last game is over, or could not be joined; NULL: nothing to say */
static const char *whyText(void) {
    switch (netGameWhy() != NET_WHY_NOTHING ? netGameWhy() : sTurnedAway) {
        case NET_WHY_FULL:
            return "THAT GAME IS FULL";
        case NET_WHY_OTHER_GAME:
            return "THAT GAME IS ANOTHER VERSION";
        case NET_WHY_CLOSED:
            return "THE HOST HAS CLOSED THE GAME";
        case NET_WHY_LOST:
            return "THE CONNECTION TO THE GAME WAS LOST";
        case NET_WHY_NO_NETWORK:
            return "THERE IS NO NETWORK";
    }
    return NULL;
}

/* what stands in the way of nearby play; NULL: nothing, or it is off */
static const char *nearbyTrouble(void) {
    switch (MachineNearbyState()) {
        case NET_NEAR_REFUSED:
            return "ALLOW NEARBY PLAY IN THE SYSTEM'S SETTINGS";
        case NET_NEAR_NO_RADIO:
            return "TURN ON WI-FI OR BLUETOOTH";
    }
    return NULL;
}

static void firstDraw(void) {
    s32 y;
    s32 step;

    drawTitle(sTitle, 34);
    y = dkr_touch_shown() ? TOUCH_FIRST_TOP : FIRST_TOP;
    step = dkr_touch_shown() ? TOUCH_FIRST_STEP : FIRST_STEP;
    drawLine(FIRST_HOST, TEXT_CENTRE, y, "HOST A GAME", DKR_THEN_A);
    drawLine(FIRST_FIND, TEXT_CENTRE, y += step, "FIND A GAME", DKR_THEN_A);
    if (MachineNearbyCan()) {
        drawLine(FIRST_NEARBY, TEXT_CENTRE, y += step, netGameNearby() ? "NEARBY PLAY: ON" : "NEARBY PLAY: OFF", DKR_THEN_SIDE);
    }
    drawLine(FIRST_RETURN, TEXT_CENTRE, y + step, gMenuText[TEXT_RETURN], DKR_THEN_A);
    if (whyText() != NULL) {
        drawSmall(TEXT_CENTRE, 200, whyText(), 255, 255, 128);
    } else if (netGameNearby()) {
        drawSmall(TEXT_CENTRE, 196, "2 TO 4 PLAYERS, CLOSE BY OR ON THE SAME NETWORK", 192, 224, 255);
        drawSmall(TEXT_CENTRE, 208, "CLOSE BY: ANY PHONES, WITH WI-FI OR BLUETOOTH ON", 192, 224, 255);
    } else {
        drawSmall(TEXT_CENTRE, 200, "2 TO 4 PLAYERS ON THE SAME NETWORK", 192, 224, 255);
    }
}

/* the games that were found: a panel for each, with its host's portrait */
static void findDraw(void) {
    static char dots[] = "LOOKING FOR GAMES...";
    char text[48];
    const NetFound *found;
    s32 count;
    s32 y;
    s32 i;

    drawTitle("FIND A GAME", 24);
    count = searchCount();
    if (gMenuCursor > count) {
        gMenuCursor = count;
    }
    cameraDrawFlat(&gMenuDlist, &gMenuMtx);
    for (i = 0, y = 46; i < count; i++, y += 28) {
        menuPanelMake(NULL, -130, 120 - y, 260, 26, 4, 4, i == gMenuCursor ? 0xFFE080FF : 0xB0E0C0FF, gMenuTextures[TEXTURE_PANEL]);
    }
    menuPanelsDraw(&gMenuDlist);
    for (i = 0, y = 46; i < count; i++, y += 28) {
        found = searchGet(i);
        texturesDrawScaled(&gMenuDlist, gPortraits[found->character], 36, y + 2, 0.55f, 0.55f, 0xFFFFFFFF, 0);
        drawReset(&gMenuDlist);
        dkr_touch_pick_box(30, y, 290, y + 26, THING_GAME + i, DKR_THEN_A);
        fontSelect(FONT_PLAIN);
        fontSetBackColour(0, 0, 0, 0);
        fontSetColour(255, 255, 255, i == gMenuCursor ? glowNow() : 0, 255);
        snprintf(text, sizeof(text), "%s'S GAME", sNames[found->character]);
        fontDrawAt(&gMenuDlist, 128, y + 13, text, ALIGN_CENTRE);
        if (!found->fits) {
            snprintf(text, sizeof(text), "OTHER VERSION");
        } else if (found->racing) {
            snprintf(text, sizeof(text), "RACING");
        } else {
            snprintf(text, sizeof(text), "%d OF %d", found->players, NET_PLAYERS);
        }
        drawSmall(243, y + 13, text, 255, 255, 255);
    }
    if (netGameState() == NET_JOINING) {
        drawSmall(TEXT_CENTRE, dkr_touch_shown() ? 206 : 214, netGameWhy() == NET_WHY_RACING ? "WAITING FOR THE RACE TO END" : "JOINING...", 255, 255, 128);
    } else if (whyText() != NULL) {
        drawSmall(TEXT_CENTRE, dkr_touch_shown() ? 206 : 214, whyText(), 255, 255, 128);
    }
    if (count == 0) {
        dots[17] = gMenuBlink & 0x10 ? '.' : ' ';
        dots[18] = gMenuBlink & 0x20 ? '.' : ' ';
        drawSmall(TEXT_CENTRE, 110, dots, 192, 224, 255);
        if (nearbyTrouble() != NULL) {
            drawSmall(TEXT_CENTRE, 130, nearbyTrouble(), 255, 255, 128);
        }
    }
    gMenuCursor = gMenuCursor > count ? count : gMenuCursor;
    drawLine(count, TEXT_CENTRE, dkr_touch_shown() ? 226 : 228, gMenuText[TEXT_RETURN], DKR_THEN_A);
}

/* a list of textures with its middle at x, wherever the list itself has it */
static void drawMiddle(MenuTexture *list, s32 x, s32 y) {
    s32 left;
    s32 right;
    s32 i;

    left = 0x7FFF;
    right = -0x7FFF;
    for (i = 0; list[i].texture != NULL; i++) {
        left = list[i].x < left ? list[i].x : left;
        right = list[i].x + list[i].texture->width > right ? list[i].x + list[i].texture->width : right;
    }
    texturesDraw(&gMenuDlist, list, x - (left + right) / 2, y, 255, 255, 255, 255);
}

/* a player's card: his sign, the character and the vehicle; the one whose place is free is dark */
static void cardDraw(s32 player) {
    const NetPlayer *who;
    char text[24];
    s32 bright;
    s32 x;
    s32 own;

    x = CARD_LEFT + player * CARD_STEP;
    who = netGamePlayer(player);
    own = player == netGameLocal();
    bright = who != NULL ? 255 : 96;
    menuKey(gMenuDlist++, KEY_CARD + player);
    texturesDraw(&gMenuDlist, gPlayerSigns[player], x + 12, CARD_TOP + 5, bright, bright, bright, 255);
    if (who == NULL) {
        drawReset(&gMenuDlist);
        drawSmall(x + CARD_WIDTH / 2, CARD_TOP + 50, gMenuBlink & 0x20 ? "WAITING" : "", 224, 224, 224);
        return;
    }
    texturesDraw(&gMenuDlist, gPortraits[who->character], x + 16, CARD_TOP + 27, 255, 255, 255, 255);
    drawMiddle(gVehiclePictures[who->vehicle * 3 + (own && gMenuCursor == LOBBY_VEHICLE ? 1 : 2)], x + CARD_WIDTH / 2, CARD_TOP + 69);
    if (own) {
        drawReset(&gMenuDlist);
        menuDrawBorder(&gMenuDlist, x, CARD_TOP, CARD_WIDTH, CARD_HEIGHT, 2, 2, 0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF);
        drawMiddle(gArrowLeft, x + 7, CARD_TOP + 80);
        drawMiddle(gArrowRight, x + CARD_WIDTH - 7, CARD_TOP + 80);
        dkr_touch_pick_box(x, CARD_TOP + 67, x + CARD_WIDTH, CARD_TOP + CARD_HEIGHT, THING_VEHICLE, DKR_THEN_SIDE);
    }
    drawReset(&gMenuDlist);
    text[0] = 0;
    if (who->ready) {
        snprintf(text, sizeof(text), "READY");
    } else if (who->place != 0) {       /* in the last race */
        snprintf(text, sizeof(text), who->wins != 0 ? "%s, " : "%s", gPlaceNames[who->place - 1]);
    }
    if (who->wins != 0 && !who->ready) {
        snprintf(text + strlen(text), sizeof(text) - strlen(text), "WON %d", who->wins);
    }
    drawSmall(x + CARD_WIDTH / 2, CARD_TOP + CARD_HEIGHT + 10, text, who->ready ? 128 : 255, 255, 128);
}

/* the row of characters: those of others are dark, one's own stands out */
static void rowDraw(void) {
    s32 own;
    s32 left;
    s32 x;
    s32 taken;
    s32 bright;
    s32 grow;
    s32 i;

    own = openPlace(netGamePlayer(netGameLocal())->character);
    left = 160 - sOpenCount * ROW_STEP / 2;
    for (i = 0; i < sOpenCount; i++) {
        x = left + i * ROW_STEP + 1;
        taken = netGameIsTaken(sOpen[i]);
        bright = taken ? 72 : i == own ? 255 : 176;
        grow = i == own ? 3 : 0;
        menuKey(gMenuDlist++, KEY_ROW + i);
        texturesDrawScaled(&gMenuDlist, gPortraits[sOpen[i]], x - grow, ROW_TOP - grow, ROW_SCALE + grow * 2.0f / PORTRAIT,
                           ROW_SCALE + grow * 2.0f / PORTRAIT, (u32) bright << 24 | bright << 16 | bright << 8 | 0xFF, 0);
        if (!taken) {
            dkr_touch_pick_box(x - 1, ROW_TOP - 2, x + 27, ROW_TOP + 28, THING_CHARACTER + i, DKR_THEN_NOTHING);
        }
        if (i == own) {
            drawReset(&gMenuDlist);
            menuDrawBorder(&gMenuDlist, x - grow - 1, ROW_TOP - grow - 1, 34, 34, 2, 2,
                           gMenuCursor == LOBBY_CHARACTER ? 0xFF000000 | glowNow() << 16 | 0xFF : 0xC0C0C0FF,
                           gMenuCursor == LOBBY_CHARACTER ? 0xFF000000 | glowNow() << 16 | 0xFF : 0xC0C0C0FF,
                           gMenuCursor == LOBBY_CHARACTER ? 0xFF000000 | glowNow() << 16 | 0xFF : 0xC0C0C0FF,
                           gMenuCursor == LOBBY_CHARACTER ? 0xFF000000 | glowNow() << 16 | 0xFF : 0xC0C0C0FF);
        }
    }
    menuKey(gMenuDlist++, MENU_KEY_REST);
    drawReset(&gMenuDlist);
}

/* the question whether to leave, over everything else */
static void confirmDraw(void) {
    s32 step;

    step = dkr_touch_shown() ? TOUCH_STEP : 18;
    dkr_touch_clear();
    textWindowClear(WINDOW_MENU);
    if (dkr_touch_shown()) {
        textWindowSetBox(WINDOW_MENU, 30, 120 - TOUCH_QUESTION / 2, 290, 120 + TOUCH_QUESTION / 2);
    } else {
        textWindowSetBox(WINDOW_MENU, 70, 84, 250, 160);
    }
    textWindowSetFill(WINDOW_MENU, 64, 64, 255, 224);
    textWindowDraw(&gMenuDlist, NULL, NULL, WINDOW_MENU);
    fontSelect(FONT_PLAIN);
    menuTouchText();
    fontSetBackColour(0, 0, 0, 0);
    fontSetColour(255, 255, 255, 0, 255);
    fontDrawAt(&gMenuDlist, TEXT_CENTRE, dkr_touch_shown() ? 88 : 100, netGameIsHost() ? "CLOSE THE GAME?" : "LEAVE THE GAME?", ALIGN_CENTRE);
    fontSetColour(255, 255, 255, gMenuConfirm == CONFIRM_OK ? glowNow() : 0, 255);
    dkr_touch_pick(CONFIRM_OK, DKR_THEN_A);
    fontDrawAt(&gMenuDlist, TEXT_CENTRE, 122, gMenuText[TEXT_OK], ALIGN_CENTRE);
    fontSetColour(255, 255, 255, gMenuConfirm == CONFIRM_CANCEL ? glowNow() : 0, 255);
    dkr_touch_pick(CONFIRM_CANCEL, DKR_THEN_A);
    fontDrawAt(&gMenuDlist, TEXT_CENTRE, 122 + step, gMenuText[TEXT_CANCEL], ALIGN_CENTRE);
}

/* whether a line of the lobby is there now */
static s32 lobbyHas(s32 line) {
    if (line == LOBBY_TRACK || line == LOBBY_COMPUTERS) {
        return netGameIsHost();
    }
    if (line == LOBBY_START) {
        return netGameCount() > 1;
    }
    return TRUE;
}

/* the line of who is not the host: a choice, and what it is now */
static char *readyText(void) {
    return netGamePlayer(netGameLocal())->ready ? "READY: YES" : "READY: NO";
}

/* the lobby's lines */
static void lobbyLines(void) {
    char text[64];

    snprintf(text, sizeof(text), "TRACK: %s", levelGetName(netGameLevel()));
    if (netGameIsHost()) {
        drawLine(LOBBY_TRACK, TEXT_CENTRE, LINE_TOP, text, DKR_THEN_A);
        drawLine(LOBBY_COMPUTERS, TEXT_CENTRE, LINE_TOP + LINE_STEP, netGameComputers() ? "COMPUTER RACERS: ON" : "COMPUTER RACERS: OFF",
                 DKR_THEN_SIDE);
        if (netGameCount() < 2) {
            drawSmall(TEXT_CENTRE, LINE_TOP + LINE_STEP * 2, "WAITING FOR PLAYERS TO JOIN", 192, 224, 255);
        } else {
            drawLine(LOBBY_START, TEXT_CENTRE, LINE_TOP + LINE_STEP * 2, netGameAllReady() ? "START THE RACE" : "NOT ALL ARE READY", DKR_THEN_A);
        }
    } else {
        fontSelect(FONT_PLAIN);
        fontSetBackColour(0, 0, 0, 0);
        fontSetColour(192, 224, 255, 0, 255);
        fontDrawAt(&gMenuDlist, TEXT_CENTRE, LINE_TOP, text, ALIGN_CENTRE);
        drawSmall(TEXT_CENTRE, LINE_TOP + LINE_STEP, netGameComputers() ? "WITH COMPUTER RACERS" : "PLAYERS ONLY", 192, 224, 255);
        drawLine(LOBBY_START, TEXT_CENTRE, LINE_TOP + LINE_STEP * 2, readyText(), DKR_THEN_A);
    }
    drawLine(LOBBY_LEAVE, TEXT_CENTRE, LINE_TOP + LINE_STEP * 3, "LEAVE", DKR_THEN_A);
}

/* the same for a finger, on the buttons that lobbyDraw made */
static void lobbyButtons(void) {
    char text[64];
    s32 middle;

    middle = BUTTON_RIGHT + BUTTON_WIDTH / 2;
    snprintf(text, sizeof(text), "TRACK: %s", levelGetName(netGameLevel()));
    if (netGameIsHost()) {
        buttonDraw(LOBBY_TRACK, BUTTON_LEFT, BUTTON_TOP, text, DKR_THEN_A);
        buttonDraw(LOBBY_COMPUTERS, BUTTON_RIGHT, BUTTON_TOP, netGameComputers() ? "COMPUTERS: ON" : "COMPUTERS: OFF", DKR_THEN_RIGHT);
        if (netGameCount() < 2) {
            drawSmall(middle, BUTTON_LOW + 8, "WAITING FOR", 192, 224, 255);
            drawSmall(middle, BUTTON_LOW + 20, "PLAYERS TO JOIN", 192, 224, 255);
        } else {
            buttonDraw(LOBBY_START, BUTTON_RIGHT, BUTTON_LOW, netGameAllReady() ? "START" : "NOT ALL ARE READY", DKR_THEN_A);
        }
    } else {
        fontSelect(FONT_PLAIN);
        fontSetBackColour(0, 0, 0, 0);
        fontSetColour(192, 224, 255, 0, 255);
        fontDrawAt(&gMenuDlist, TEXT_CENTRE, BUTTON_TOP + 5, text, ALIGN_CENTRE);
        drawSmall(TEXT_CENTRE, BUTTON_TOP + 23, netGameComputers() ? "WITH COMPUTER RACERS" : "PLAYERS ONLY", 192, 224, 255);
        buttonDraw(LOBBY_START, BUTTON_RIGHT, BUTTON_LOW, readyText(), DKR_THEN_A);
    }
    buttonDraw(LOBBY_LEAVE, BUTTON_LEFT, BUTTON_LOW, "LEAVE", DKR_THEN_A);
}

static void lobbyDraw(void) {
    char text[64];
    const char *name;
    const char *password;
    u8 *colour;
    s32 there;
    s32 i;

    drawTitle("LOBBY", 17);
    cameraDrawFlat(&gMenuDlist, &gMenuMtx);
    for (i = 0; i < NET_PLAYERS; i++) {
        colour = gPauseColours[i];
        there = i < netGameCount();
        menuPanelMake(NULL, CARD_LEFT + i * CARD_STEP - 160, 120 - CARD_TOP, CARD_WIDTH, CARD_HEIGHT, 5, 5,
                      there ? (u32) (colour[0] | 0x60) << 24 | (colour[1] | 0x60) << 16 | (colour[2] | 0x60) << 8 | 0xFF : 0x606060FF,
                      gMenuTextures[TEXTURE_PANEL]);
    }
    if (dkr_touch_shown()) {
        if (netGameIsHost()) {
            buttonMake(LOBBY_TRACK, BUTTON_LEFT, BUTTON_TOP);
            buttonMake(LOBBY_COMPUTERS, BUTTON_RIGHT, BUTTON_TOP);
        }
        if (lobbyHas(LOBBY_START)) {
            buttonMake(LOBBY_START, BUTTON_RIGHT, BUTTON_LOW);
        }
        buttonMake(LOBBY_LEAVE, BUTTON_LEFT, BUTTON_LOW);
    }
    menuPanelsDraw(&gMenuDlist);
    for (i = 0; i < NET_PLAYERS; i++) {
        cardDraw(i);
    }
    menuKey(gMenuDlist++, MENU_KEY_REST);
    rowDraw();
    if (dkr_touch_shown()) {
        lobbyButtons();
    } else {
        lobbyLines();
    }
    if (netGameWhy() == NET_WHY_APART) {
        drawSmall(TEXT_CENTRE, 4, "THE RACE WAS STOPPED: THE MACHINES DID NOT AGREE", 255, 128, 128);
    } else if (netGameIsHost() && nearbyTrouble() != NULL) {
        drawSmall(TEXT_CENTRE, 4, nearbyTrouble(), 255, 255, 128);
    } else if (netGameIsHost() && netGameCount() < NET_PLAYERS && MachineNearbyNetwork(&name, &password)) {
        /* (for a computer, or an iPhone that is to have more than Bluetooth) */
        snprintf(text, sizeof(text), "WI-FI: %s  PASSWORD: %s", name, password);
        drawSmall(TEXT_CENTRE, 4, text, 192, 224, 255);
    }
    if (gMenuConfirm != CONFIRM_NONE) {
        confirmDraw();
    }
}

/* ---- the controls ---- */

/* fades out, then on to a menu, or to a stage of this one */
static void leaveTo(s32 menu, s32 stage) {
    gMenuDelay = 1;
    sLeaving = menu;
    sToStage = stage;
    transitionBegin(gFadeMenuOut);
}

static s32 firstInput(s32 buttons, s32 stickX, s32 stickY) {
    s32 by;

    if (dkr_touch_picked() >= 0) {
        gMenuCursor = dkr_touch_picked();
    }
    if ((buttons & CONT_B) || ((buttons & BUTTONS_ACCEPT) && gMenuCursor == FIRST_RETURN)) {
        musicFade(-128);
        leaveTo(MENU_TITLE, 0);
        return PRESS_BACK;
    }
    if (gMenuCursor == FIRST_NEARBY && (stickX != 0 || (buttons & BUTTONS_ACCEPT))) {
        netGameSetNearby(!netGameNearby());
        return PRESS_MOVE;
    }
    if (buttons & BUTTONS_ACCEPT) {
        if (gMenuCursor == FIRST_HOST) {
            if (!netGameHost(sCharacterChosen, sTrackChosen)) {
                return PRESS_WRONG;
            }
            leaveTo(TO_STAGE, STAGE_LOBBY);
        } else {
            netGameSearch();
            if (netGameState() != NET_SEARCH) {
                return PRESS_WRONG;
            }
            leaveTo(TO_STAGE, STAGE_FIND);
        }
        return PRESS_SELECT;
    }
    by = stickY < 0 ? 1 : stickY > 0 ? -1 : 0;
    if (gMenuCursor + by == FIRST_NEARBY && !MachineNearbyCan()) {
        by *= 2;
    }
    if (by != 0 && gMenuCursor + by >= FIRST_HOST && gMenuCursor + by <= FIRST_RETURN) {
        gMenuCursor += by;
        return PRESS_MOVE;
    }
    return PRESS_NONE;
}

static s32 findInput(s32 buttons, s32 stickY) {
    const NetFound *found;
    s32 count;

    count = searchCount();
    if (dkr_touch_picked() >= THING_GAME) {
        gMenuCursor = MIN(dkr_touch_picked() - THING_GAME, count);
    } else if (dkr_touch_picked() >= 0) {
        gMenuCursor = count;            /* RETURN */
    }
    if (netGameState() == NET_JOINING) {
        if ((buttons & CONT_B) || ((buttons & BUTTONS_ACCEPT) && gMenuCursor >= count)) {
            netGameLeave();
            netGameSearch();
            return PRESS_BACK;
        }
        buttons = 0;                    /* the cursor can still go to RETURN */
    }
    if (buttons != 0 || stickY != 0) {
        sTurnedAway = NET_WHY_NOTHING;
    }
    if ((buttons & CONT_B) || ((buttons & BUTTONS_ACCEPT) && gMenuCursor >= count)) {
        netGameLeave();
        leaveTo(TO_STAGE, STAGE_FIRST);
        return PRESS_BACK;
    }
    if (buttons & BUTTONS_ACCEPT) {
        found = searchGet(gMenuCursor);
        if (!found->fits || (!found->racing && found->players == NET_PLAYERS)) {
            return PRESS_WRONG;
        }
        netGameJoin(found, sCharacterChosen);
        return PRESS_SELECT;
    }
    if (stickY < 0 && gMenuCursor < count) {
        gMenuCursor++;
        return PRESS_MOVE;
    }
    if (stickY > 0 && gMenuCursor > 0) {
        gMenuCursor--;
        return PRESS_MOVE;
    }
    return PRESS_NONE;
}

static s32 lobbyMove(s32 by) {
    s32 line;

    for (line = gMenuCursor + by; line >= 0 && line < LOBBY_LINES; line += by) {
        if (lobbyHas(line)) {
            gMenuCursor = line;
            return PRESS_MOVE;
        }
    }
    return PRESS_NONE;
}

/* the player is another character now: the one at a place of the row */
static s32 lobbyBecomes(s32 place) {
    sCharacterChosen = sOpen[place];
    netGameWish(sCharacterChosen, netGamePlayer(netGameLocal())->vehicle);
    if (sVoice != NULL) {
        soundStop(sVoice);
    }
    soundPlay(sCharacterChosen + VOICE_START, &sVoice);
    return PRESS_MOVE;
}

static s32 lobbyCharacter(s32 by) {
    s32 place;

    place = openPlace(netGamePlayer(netGameLocal())->character);
    if (place < 0) {
        place = by > 0 ? -1 : sOpenCount;
    }
    for (place += by; place >= 0 && place < sOpenCount; place += by) {
        if (!netGameIsTaken(sOpen[place])) {
            return lobbyBecomes(place);
        }
    }
    return PRESS_NONE;
}

static s32 lobbyVehicle(s32 by) {
    const NetPlayer *own;
    s32 vehicles;
    s32 vehicle;
    s32 i;

    own = netGamePlayer(netGameLocal());
    vehicles = levelGetVehicles(netGameLevel());
    vehicle = own->vehicle;
    for (i = 0; i < 3; i++) {
        vehicle = (vehicle + by + 3) % 3;
        if (vehicles & 1 << vehicle) {
            break;
        }
    }
    if (vehicle == own->vehicle) {
        return PRESS_WRONG;
    }
    netGameWish(own->character, vehicle);
    return PRESS_MOVE;
}

static s32 lobbyInput(s32 buttons, s32 stickX, s32 stickY) {
    s32 tapped;

    tapped = dkr_touch_picked();
    if (gMenuConfirm != CONFIRM_NONE) {
        if (tapped >= 0) {
            gMenuConfirm = tapped;
        }
        if ((buttons & BUTTONS_ACCEPT) && gMenuConfirm == CONFIRM_OK) {
            netGameLeave();
            gMenuConfirm = CONFIRM_NONE;
            leaveTo(TO_STAGE, STAGE_FIRST);
            return PRESS_BACK;
        }
        if (buttons & (BUTTONS_ACCEPT | CONT_B)) {
            gMenuConfirm = CONFIRM_NONE;
            return PRESS_BACK;
        }
        if (stickY != 0) {
            gMenuConfirm = stickY > 0 ? CONFIRM_OK : CONFIRM_CANCEL;
            return PRESS_MOVE;
        }
        return PRESS_NONE;
    }
    if (tapped >= THING_CHARACTER && tapped < THING_CHARACTER + sOpenCount) {
        gMenuCursor = LOBBY_CHARACTER;
        tapped -= THING_CHARACTER;
        return !netGameIsTaken(sOpen[tapped]) && sOpen[tapped] != netGamePlayer(netGameLocal())->character ? lobbyBecomes(tapped)
                                                                                                         : PRESS_NONE;
    }
    if (tapped >= 0) {
        gMenuCursor = tapped == THING_VEHICLE ? LOBBY_VEHICLE : tapped;
    }
    if (!lobbyHas(gMenuCursor)) {
        gMenuCursor = LOBBY_CHARACTER;
    }
    if ((buttons & CONT_B) || ((buttons & BUTTONS_ACCEPT) && gMenuCursor == LOBBY_LEAVE)) {
        gMenuConfirm = CONFIRM_CANCEL;
        return PRESS_SELECT;
    }
    if (stickX != 0 || (buttons & BUTTONS_ACCEPT)) {
        switch (gMenuCursor) {
            case LOBBY_CHARACTER:
                return stickX != 0 ? lobbyCharacter(stickX > 0 ? 1 : -1) : PRESS_NONE;
            case LOBBY_VEHICLE:
                return lobbyVehicle(stickX >= 0 ? 1 : -1);
            case LOBBY_COMPUTERS:
                netGameSetComputers(!netGameComputers());
                return PRESS_MOVE;
            case LOBBY_TRACK:
                if (buttons & BUTTONS_ACCEPT) {
                    leaveTo(MENU_TRACK_SELECT, 0);
                    return PRESS_SELECT;
                }
                return PRESS_NONE;
            case LOBBY_START:
                if (!netGameIsHost()) {
                    netGameSetReady(!netGamePlayer(netGameLocal())->ready);
                    return PRESS_MOVE;
                }
                if (buttons & BUTTONS_ACCEPT) {
                    if (!netGameCanBegin()) {
                        return PRESS_WRONG;
                    }
                    netGameBegin();
                    return PRESS_SELECT;
                }
        }
        return PRESS_NONE;
    }
    return stickY != 0 ? lobbyMove(stickY < 0 ? 1 : -1) : PRESS_NONE;
}

/* the screen is black: on to where it was left to */
static void netMenuGo(void) {
    s32 menu;

    if (netGameState() == NET_STARTING) {
        netMenuFree();
        sAway = TRUE;
        return;
    }
    menu = sLeaving;
    sLeaving = TO_STAGE;
    if (menu == TO_STAGE) {
        gMenuStage = sToStage;
        if (gMenuStage == STAGE_LOBBY && !netGameIsOpen()) {
            gMenuStage = STAGE_FIRST;
        }
        gMenuCursor = gMenuStage == STAGE_LOBBY ? LOBBY_CHARACTER : 0;
        gMenuDelay = 0;
        gMenuKeySerial++;
        transitionBegin(gFadeMenuIn);
        return;
    }
    netMenuFree();
    if (menu == MENU_TRACK_SELECT) {
        gTracksMode = 1;
        gameStateSetRacers();
        menuChangeScene(-1, -1, 0);
    }
    menuOpen(menu);
}

/* netMenuLoop: runs the screen
   entry: ticks since the last call; exit: 0, to stay in the menus */
s32 netMenuLoop(s32 updateRate) {
    s32 state;
    s32 buttons;
    s32 stickX;
    s32 stickY;
    s32 press;
    s32 i;

    state = netGameState();
    if (sAway) {
        if (state != NET_STARTING) {    /* the race is over */
            menuOpen(MENU_NETWORK);
        }
        return 0;
    }
    gMenuBlink = (gMenuBlink + updateRate) & 0x3F;
    if (netGameIsOpen() && netGameIsHost()) {
        sTrackChosen = netGameLevel();
    }
    if (gMenuDelay != 0) {
        gMenuDelay += updateRate;
    } else if (state == NET_STARTING) {
        gMenuConfirm = CONFIRM_NONE;
        soundPlay(SOUND_WHOOSH, NULL);
        musicFade(-128);
        leaveTo(TO_STAGE, STAGE_LOBBY);
    } else if (gMenuStage == STAGE_FIND && state == NET_LOBBY) {
        soundPlay(SOUND_SELECT, NULL);
        leaveTo(TO_STAGE, STAGE_LOBBY);
    } else if (gMenuStage == STAGE_FIND && state == NET_OFF && gMenuBlink < updateRate) {
        if (netGameWhy() != NET_WHY_NOTHING) {
            sTurnedAway = netGameWhy(); /* (it stays on the screen while the search goes on) */
        }
        netGameSearch();
    } else if (gMenuStage == STAGE_LOBBY && !netGameIsOpen()) {
        soundPlay(SOUND_BACK, NULL);    /* (the host has closed it, or it was lost) */
        gMenuConfirm = CONFIRM_NONE;
        leaveTo(TO_STAGE, STAGE_FIRST);
    }
    if (gMenuDelay > 30) {
        netMenuGo();
        return 0;
    }
    if (gMenuDelay < 20) {
        if (gMenuStage == STAGE_FIRST) {
            firstDraw();
        } else if (gMenuStage == STAGE_FIND) {
            findDraw();
        } else if (netGameIsOpen()) {
            lobbyDraw();
        }
    }
    press = PRESS_NONE;
    if (!gMenuIgnoreInput && gMenuDelay == 0) {
        buttons = 0;
        stickX = 0;
        stickY = 0;
        for (i = 0; i < PLAYERS; i++) {
            buttons |= joypadNew(i);
            stickX += gMenuStickX[i];
            stickY += gMenuStickY[i];
        }
        if (gMenuStage == STAGE_FIRST) {
            press = firstInput(buttons, stickX, stickY);
        } else if (gMenuStage == STAGE_FIND) {
            press = findInput(buttons, stickY);
        } else {
            press = lobbyInput(buttons, stickX, stickY);
        }
    }
    if (press == PRESS_BACK) {
        soundPlay(SOUND_BACK, NULL);
    } else if (press == PRESS_SELECT) {
        soundPlay(SOUND_SELECT, NULL);
    } else if (press == PRESS_MOVE) {
        soundPlay(SOUND_MOVE, NULL);
    } else if (press == PRESS_WRONG) {
        soundPlay(SOUND_NOT_OPEN, NULL);
    }
    gMenuIgnoreInput = FALSE;
    return 0;
}
