/* netoverlay.c: what lies over a race over the network: the menu START opens, and who is waited for.
 *
 * The race does not stand still for the menu: the others drive on, and so does this one's racer, who holds
 * nothing meanwhile. So nothing of it is the race's, and the race hears nothing of START. */
#include "netplay.h"
#include "menuscreens.h"
#include "dkr_touch.h"

#define LINES 2
#define NEWS_TICKS 180                  /* that somebody has left is said for so long */
#define FONT_PLAIN 0
#define NONE -1

static s32 sOpen;
static s32 sLine;
static s32 sBlink;
static u16 sHeld;                       /* the buttons of the frame before */
static s32 sStick;                      /* the stick was up or down in it */
static s32 sFresh;                      /* what was held as the menu closed is not for the race yet */
static s32 sGone[NET_PLAYERS];          /* ticks it is still said, NONE: he is there */

/* the menu is open: the touch wheel gives way (touchgame.c) */
s32 netOverlayIsOpen(void) {
    return netRaceIsOn() && sOpen;
}

/* a race begins */
void netOverlayStart(void) {
    s32 i;

    sOpen = FALSE;
    sHeld = 0xFFFF;
    sStick = 0;
    sFresh = FALSE;
    for (i = 0; i < NET_PLAYERS; i++) {
        sGone[i] = NONE;
    }
}

/* netOverlayTick: the menu's controls, once a frame
   entry: what is held at the first plug; exit: sOpen, sLine, or the race left */
void netOverlayTick(NetInput held) {
    u16 pressed;
    s32 stick;
    s32 opens;
    s32 i;

    sBlink = (sBlink + 1) & 0x3F;
    pressed = held.buttons & ~sHeld;
    sHeld = held.buttons;
    stick = held.y > 40 || (held.buttons & CONT_UP) ? 1 : held.y < -40 || (held.buttons & CONT_DOWN) ? -1 : 0;
    if (sFresh && held.buttons == 0) {
        sFresh = FALSE;
    }
    opens = !sOpen;
    if (!sOpen) {
        if (pressed & CONT_START) {
            sOpen = TRUE;
            sLine = 0;
            soundPlay(SOUND_SELECT, NULL);
        }
    } else if (dkr_touch_picked() >= 0) {
        sLine = dkr_touch_picked();
    }
    if (!sOpen || opens) {
        /* nothing else of this frame is for it */
    } else if (pressed & CONT_B) {
        sOpen = FALSE;
        sFresh = TRUE;
        soundPlay(SOUND_BACK, NULL);
    } else if (pressed & BUTTONS_ACCEPT) {
        soundPlay(SOUND_SELECT, NULL);
        sOpen = FALSE;
        sFresh = TRUE;
        if (sLine == 1) {
            if (netGameIsHost()) {
                netGameEndRace();
            } else {
                netGameLeave();
            }
        }
    } else if (stick != 0 && stick != sStick) {
        sLine = stick < 0 ? 1 : 0;
        soundPlay(SOUND_MOVE, NULL);
    }
    sStick = stick;
    for (i = 0; i < NET_PLAYERS; i++) {
        if (sGone[i] == NONE && netRaceLostAt(i) != NONE) {
            sGone[i] = NEWS_TICKS;
        } else if (sGone[i] > 0) {
            sGone[i]--;
        }
    }
}

/* what the race gets of it */
NetInput netOverlayInput(NetInput held) {
    if (sOpen || sFresh) {
        memset(&held, 0, sizeof(held));
    }
    held.buttons &= ~CONT_START;
    return held;
}

static void drawWords(Gfx **dlist, s32 y, const char *text) {
    fontSelect(FONT_PLAIN);
    fontSetBackColour(0, 0, 0, 0);
    fontSetColour(0, 0, 0, 255, 160);
    fontDrawAt(dlist, 161, y + 1, text, ALIGN_CENTRE);
    fontSetColour(255, 255, 255, 0, 255);
    fontDrawAt(dlist, 160, y, text, ALIGN_CENTRE);
}

/* netOverlayDraw
   entry: the lists; exit: longer */
void netOverlayDraw(Gfx **dlist, Mtx **mtx, Vertex **vertices) {
    char text[48];
    s32 glow;
    s32 who;
    s32 y;
    s32 i;

    cameraDrawFlat(dlist, mtx);
    if (sOpen) {
        glow = sBlink * 8;
        if (glow >= 256) {
            glow = 511 - glow;
        }
        textWindowClear(WINDOW_MENU);
        textWindowSetBox(WINDOW_MENU, 160 - menuGrown(80), 120 - menuGrown(38), 160 + menuGrown(80), 120 + menuGrown(38));
        textWindowSetFill(WINDOW_MENU, 64, 64, 255, 192);
        textWindowDraw(dlist, NULL, NULL, WINDOW_MENU);
        fontSelect(FONT_PLAIN);
        menuTouchText();
        fontSetBackColour(0, 0, 0, 0);
        fontSetColour(255, 255, 128, 128, 255);
        fontDrawAt(dlist, TEXT_CENTRE, 120 - menuGrown(24), "THE RACE GOES ON!", ALIGN_CENTRE);
        for (i = 0; i < LINES; i++) {
            fontSetColour(255, 255, 255, i == sLine ? glow : 0, 255);
            dkr_touch_pick(i, DKR_THEN_A);
            fontDrawAt(dlist, TEXT_CENTRE, 120 - menuGrown(2) + i * menuGrown(20),
                       i == 0 ? gMenuText[TEXT_CONTINUE] : netGameIsHost() ? "END THE RACE" : "LEAVE THE GAME", ALIGN_CENTRE);
        }
        return;
    }
    if (!netRaceIsRunning()) {
        drawWords(dlist, 120, "WAITING FOR ALL PLAYERS");
        return;
    }
    who = netRaceWaitsFor();
    if (who != NONE) {
        snprintf(text, sizeof(text), "WAITING FOR PLAYER %d", who + 1);
        drawWords(dlist, 120, text);
    }
    for (i = 0, y = 64; i < NET_PLAYERS; i++) {
        if (sGone[i] > 0) {
            snprintf(text, sizeof(text), "PLAYER %d HAS LEFT", i + 1);
            drawWords(dlist, y, text);
            y += 16;
        }
    }
}
