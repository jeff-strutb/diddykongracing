/* titlescreen.c: the makers' names at the start, then the title: the game's name over a running
 * demo, start and options, and the names of the cast.
 */
#include "menuselect.h"
#include "assets.h"
#include "dkr_touch.h"

#define CAST_TRAIL 4                    /* pictures behind a moving name, one of the console's frames apart */
#define CAST_TRAIL_TICKS (CAST_TRAIL * 2)
#define TITLE_EXIT 2                    /* the port's own two: not in a scripted run */
#define TITLE_NETWORK -1                /* no line comes to it by itself (titleChoice) */
#define DEMO_END -1
#define DEMO_NO_OBJECT -2               /* as the players of a demo: show the level for a time */

/* One name of the cast and its way over the screen, times in seconds */
typedef struct CastName {
    char *text;
    f32 inStart;
    f32 inEnd;
    f32 outStart;
    f32 outEnd;
    f32 fromX, fromY;
    f32 x, y;
    f32 toX, toY;
} CastName;

/* Where a name was a few ticks ago */
typedef struct CastTrail {
    char *text;
    s16 x, y;
    s32 age;                    /* in ticks */
} CastTrail;

extern f32 gLogosTimer;                 /* seconds left */
extern s32 gMenuSkipFade;               /* the next title starts with the demo, without the name */
extern s32 gTitleLogoTimer;             /* 0: the name is not shown; to 32: grows */
extern f32 gTitleShown;                 /* seconds since the name was at its size, to 6 */
extern s32 gTitleCursor;                /* 0 start, 1 options, TITLE_EXIT */
extern char *gTitleLines[3];
extern const s8 *gTitleDemos;                 /* triples: level, players, cutscene */
extern s32 gTitleDemo;                  /* the running one's place in it */
extern s16 gTitleDemoFrames;            /* until the next, 0: when the level ends */
extern f32 gCastTime;
extern s32 gCastNumber;
extern CastName gCastNames[10];
extern s32 gCastTrailCount;
extern u8 gCastTrailColours[CAST_TRAIL * 5];
extern CastTrail gCastTrail[CAST_TRAIL_TICKS];
extern s32 gTrackSelectStartOver;
extern s32 gFileCursor;
extern Transition gFadeLogosOut[1];
extern Transition gFadeDemoOut[1];
extern char gCopyrightText[];               /* "(C) COPYRIGHT RARE 1997" */

#define LOGOS_SKIP_SECONDS 0.6f         /* gFadeMenuOut has covered the picture by then */
#define BUTTONS_SKIP (CONT_A | CONT_B | CONT_G | CONT_START)

OUTSIDE_RACE static s32 sLogosNoLine = FALSE;  /* they were ended before the copyright line came */

/* logosSkip
   WHAT IT DOES: ends the makers' names early when anybody presses a button; a tap is A
   HOW: covers the picture and leaves the names' time only as much as that takes; once their own end has
        begun it goes on. Not in a scripted run, which has the cartridge's timing
   WAITS: no
   entry: nothing; exit: gLogosTimer, gMenuDelay, sLogosNoLine */
static void logosSkip(void) {
    s32 i;
    s32 buttons;

    if (gMenuDelay != 0 || keysText() == NULL) {
        return;
    }
    for (i = 0, buttons = 0; i < 4; i++) {
        buttons |= joypadNew(i);
    }
    if (buttons & BUTTONS_SKIP) {
        sLogosNoLine = gLogosTimer >= 8.5f;
        transitionBegin(gFadeMenuOut);
        gMenuDelay = 1;
        gLogosTimer = LOGOS_SKIP_SECONDS;
    }
}

/* @implements 0x80082AAC us logosInit
   WHAT IT DOES: starts the makers' names: 16 seconds on a black screen
   HOW: a scene of the game draws the picture; here only its window and the time are set
   WAITS: no
   entry: nothing; exit: gLogosTimer */
void logosInit(void) {
    gMenuDelay = 0;
    gLogosTimer = 16.0f;
    sLogosNoLine = FALSE;
    backgroundSetFill(0, 0, 0);
    screenSetWhole(0);
    screenSetViewport(0, 0x8000, 0x8000, 320, 240);
    screensUpdate();
    screenTurnOn(0, 1);
}

/* @implements 0x80082B84 us logosLoop
   WHAT IT DOES: counts the makers' names down, writes the copyright line, then opens the title
   HOW: the line shows below 8.5 seconds; a yellow shadow flashes round it from 8 to 7 seconds. It
        stays as near to the window's foot whatever its shape, with a dark shadow: no black bar is behind it
   WAITS: no
   entry: frames passed; exit: 0, to stay in the menus */
s32 logosLoop(s32 updateRate) {
    s32 alpha;
    s32 flash;
    s32 y;
    f32 wide;
    f32 tall;

    MachineView(&wide, &tall);
    y = 120 + 92 * tall;
    logosSkip();
    if (gLogosTimer < 2.17f && gMenuDelay == 0) {
        transitionBegin(gFadeLogosOut);
        gMenuDelay = 1;
    }
    gLogosTimer -= updateRate / 60.0f;
    if (gLogosTimer <= 0.0f) {
        screenTurnOff(0, 0);
        screenSetViewport(0, 0x8000, 0x8000, 0x8000, 0x8000);
        logosSetUpGame();
        menuOpen(MENU_TITLE);
    }
    if (gLogosTimer < 8.5 && !sLogosNoLine) {
        fontSelect(1);
        fontSetBackColour(0, 0, 0, 0);
        if (gLogosTimer < 8.0 && gLogosTimer >= 7.5) {
            flash = (8.0 - gLogosTimer) * 510.0;
        } else if (gLogosTimer < 7.5 && gLogosTimer >= 7.0) {
            flash = (gLogosTimer - 7.0) * 510.0;
        } else {
            flash = 0;
        }
        if (flash != 0) {
            fontSetColour(255, 255, 0, 255, flash);
            fontDrawAt(&gMenuDlist, 159, y, gCopyrightText, 12);
            fontDrawAt(&gMenuDlist, 161, y, gCopyrightText, 12);
            fontDrawAt(&gMenuDlist, TEXT_CENTRE, y - 1, gCopyrightText, 12);
            fontDrawAt(&gMenuDlist, TEXT_CENTRE, y + 1, gCopyrightText, 12);
        }
        if (gLogosTimer > 8.0) {
            alpha = (8.5 - gLogosTimer) * 510.0;
        } else {
            alpha = 255;
        }
        if (flash == 0) {
            fontSetColour(0, 0, 0, 255, alpha / 2);
            fontDrawAt(&gMenuDlist, 161, y + 1, gCopyrightText, 12);
        }
        fontSetColour(255, 255, 255, 255, alpha);
        fontDrawAt(&gMenuDlist, TEXT_CENTRE, y, gCopyrightText, 12);
    }
    return 0;
}

/* @implements 0x80082FAC us logosSetUpGame
   WHAT IT DOES: sets the game up by the settings read from the cartridge: extras, subtitles, texts
   HOW: the settings are read again after each change, though the change is to other variables
   WAITS: no
   entry: gMenuSettings; exit: the flags of gCodesOn, gIsSecondAdventure, gMenuText */
void logosSetUpGame(void) {
    u64 settings;

    settings = gMenuSettings;
    if (settings & 2) {
        menuUnlockCodes(2);
        settings = gMenuSettings;
    }
    if ((settings & SETTING_BONUSES) == SETTING_BONUSES) {
        menuUnlockCodes(1);
        settings = gMenuSettings;
    }
    if (settings & 1) {
        gIsSecondAdventure = 1;
    } else {
        gIsSecondAdventure = 0;
    }
    if (!(settings & SETTING_SUBTITLES)) {
        subtitlesSet(0);
    }
    menuLoadText(menuLanguage());
}

/* @implements 0x80083098 us titleDrawCast
   WHAT IT DOES: draws the names of the cast, one after the other, each with a fading trail
   HOW: a name slides in, stays and slides out by its four times; the trail keeps its last places,
        of which those one, two, three and four of the console's frames ago are drawn
   WAITS: no
   entry: seconds passed; exit: gCastTime, gCastNumber, the trail */
void titleDrawCast(f32 seconds) {
    s32 i;
    s32 j;                      /* first where the colour is */
    s32 shown;
    s32 x;
    s32 y;
    CastName *name;
    f32 elapsed;
    char *text;
    f32 length;
    s32 frame;                  /* the ticks of one of the console's frames */

    frame = tickCount(1);
    shown = FALSE;
    x = 0;
    y = 0;
    text = NULL;
    if (gCastNumber < 10) {
        name = &gCastNames[gCastNumber];
        gCastTime += seconds;
        fontSelect(2);
        fontSetBackColour(0, 0, 0, 0);
        i = 0;
        while (i < gCastTrailCount) {
            gCastTrail[i].age++;
            if (gCastTrail[i].age % frame == 0) {
                j = gCastTrail[i].age / frame - 1;
                gxKey(gMenuDlist++, gCastTrail[i].text, gMenuKeySerial, MENU_KEY_OWN + 1 + j);
                j *= 5;
                fontSetColour(gCastTrailColours[j], gCastTrailColours[j + 1], gCastTrailColours[j + 2],
                              gCastTrailColours[j + 3], gCastTrailColours[j + 4]);
                fontDrawAt(&gMenuDlist, gCastTrail[i].x, gCastTrail[i].y, gCastTrail[i].text, 12);
            }
            if (gCastTrail[i].age >= CAST_TRAIL * frame) {
                gCastTrailCount--;
                for (j = i; j < gCastTrailCount; j++) {
                    gCastTrail[j].text = gCastTrail[j + 1].text;
                    gCastTrail[j].x = gCastTrail[j + 1].x;
                    gCastTrail[j].y = gCastTrail[j + 1].y;
                    gCastTrail[j].age = gCastTrail[j + 1].age;
                }
            } else {
                i++;
            }
        }
        if (gCastTime >= name->inStart) {
            if (gCastTime < name->inEnd) {
                elapsed = gCastTime - name->inStart;
                length = name->inEnd - name->inStart;
                x = menuFarX(name->fromX, name->x);
                x = x + (name->x - x) * elapsed / length;
                y = name->fromY + (name->y - name->fromY) * elapsed / length;
                text = name->text;
                shown = TRUE;
            } else if (gCastTime <= name->outStart) {
                x = name->x;
                y = name->y;
                text = name->text;
                shown = TRUE;
            } else if (gCastTime < name->outEnd) {
                elapsed = gCastTime - name->outStart;
                length = name->outEnd - name->outStart;
                x = name->x + (menuFarX(name->toX, name->x) - name->x) * elapsed / length;
                y = name->y + (name->toY - name->y) * elapsed / length;
                text = name->text;
                shown = TRUE;
            } else {
                gCastNumber++;
            }
        }
        if (shown) {
            if (gCastTrailCount < CAST_TRAIL * frame) {
                gCastTrail[gCastTrailCount].text = text;
                gCastTrail[gCastTrailCount].x = x;
                gCastTrail[gCastTrailCount].y = y;
                gCastTrail[gCastTrailCount].age = 0;
                gCastTrailCount++;
            }
            gxKey(gMenuDlist++, text, gMenuKeySerial, MENU_KEY_OWN);
            fontSetColour(255, 255, 255, 0, 255);
            fontDrawAt(&gMenuDlist, x, y, text, 12);
        }
    }
}

/* @draft 0x8008353C us titleInit
   WHAT IT DOES: opens the title: its pictures, its music, the first demo level
   HOW: the demos come from file table 66; one with no players runs for 600 ticks
   WAITS: no
   entry: gMenuSkipFade; exit: the title's state, the level asked for */
void titleInit(void) {
    s32 i;
    s32 players;

    gTrackSelectStartOver = 1;
    gMenuBlink = 0;
    gMenuDelay = 0;
    menuControllersReset();
    gFileCursor = 0;
    gTitleCursor = 0;
    gMenuControllers = 4;
    joypadResetMap();
    musicPlay(1);
    gTitleVolume = musicGetVolume();
    if (gMenuSkipFade) {
        gTitleLogoTimer = 0;
        gMenuSkipFade = FALSE;
    } else {
        gTitleLogoTimer = 1;
    }
    gTitleShown = 0.0f;
    gMenuStage = 0;
    menuTexturesLoad(gTitleLogoTextures);
    for (i = 0; i < 11; i++) {
        gTitleLogo[i].texture = gMenuTextures[gTitleLogoTextures[i]];
    }
    musicSetVoiceLimit(27);
    cameraShakeOn();
    fontSelect(0);
    fontLoad(2);
    audioFullVolume(0);
    timeTrialSet(0);
    gTitleDemo = 0;
    gTitleDemos = assetGet(ASSET_TITLE_DEMOS);
    players = gTitleDemos[1];
    gTitleDemoFrames = 0;
    if (players == DEMO_NO_OBJECT) {
        players = 0;
        gTitleDemoFrames = 600;
    }
    menuChangeScene(gTitleDemos[0], players, gTitleDemos[2]);
    gCastTime = 0.0f;
    gCastNumber = 0;
    gCastTrailCount = 0;
    gMenuCounter = 0;
    gTracksMode = 0;
}

/* titleChoice: what a line stands for: with the network game there it is the second
   entry: the line; exit: 0 start, 1 options, or the port's own */
static s32 titleChoice(s32 line) {
    if (networkText() == NULL || line == 0) {
        return line;
    }
    return line == 1 ? TITLE_NETWORK : line - 1;
}

/* titleLine: the text of a line under the name, NULL past the last. The way out of the program is not
   there in a scripted run */
static char *titleLine(s32 line) {
    line = titleChoice(line);
    if (line == TITLE_NETWORK) {
        return networkText();
    }
    if (line == TITLE_EXIT) {
        return exitGameText();
    }
    return line < TITLE_EXIT ? gTitleLines[line] : NULL;
}

/* @implements 0x8008377C us titleDraw
   WHAT IT DOES: draws the game's name, growing at first, and start, options and the way out under it;
        while the name is not shown, the cast's names during the first demo
   HOW: the chosen line glows by gMenuBlink
   WAITS: no
   entry: frames passed (not used), seconds passed; exit: gMenuDlist */
void titleDraw(s32 updateRate, f32 seconds) {
    s32 i;
    s32 y;
    s32 step;
    s32 glow;
    f32 scale;

    if (gTitleLogoTimer != 0) {
        cameraDrawFlat(&gMenuDlist, &gMenuMtx);
        scale = gTitleLogoTimer * 0.03125f;
        gMenuSpriteOpacity = gTitleLogoTimer * 8 - 1;
        spriteSetFrameDirect(FALSE);
        menuKey(gMenuDlist++, MENU_KEY_OWN);
        if (scale != 1.0f) {
            texturesDrawScaled(&gMenuDlist, gTitleLogo, 160.0f, 52.0f, scale, scale, 0xFFFFFFFE, 1);
        } else {
            texturesDraw(&gMenuDlist, gTitleLogo, 160, 52, 255, 255, 255, 255);
        }
        if (gameNoJoypads() == 0) {
            i = 0;
            y = titleLine(3) != NULL ? 184 : 192;
            step = titleLine(3) != NULL ? 14 : 16;
            if (dkr_touch_shown()) {
                y = titleLine(3) != NULL ? 138 : 152;
                step = TOUCH_STEP;
            }
            fontSelect(0);
            menuTouchText();
            fontSetBackColour(0, 0, 0, 0);
            while (titleLine(i) != NULL) {
                if (i == gTitleCursor) {
                    glow = gMenuBlink;
                    glow = (glow & 0x1F) * 16;
                    if (glow >= 256) {
                        glow = 511 - glow;
                    }
                } else {
                    glow = 0;
                }
                menuKey(gMenuDlist++, MENU_KEY_LINE + i);
                fontSetColour(255, 255, 255, glow, gMenuSpriteOpacity);
                dkr_touch_pick(i, DKR_THEN_A);
                fontDrawAt(&gMenuDlist, TEXT_CENTRE, y, titleLine(i), 12);
                y += step;
                i++;
            }
        }
        menuKey(gMenuDlist++, MENU_KEY_REST);
    } else if (gTitleDemos[gTitleDemo] == gTitleDemos[0]) {
        titleDrawCast(seconds);
    }
}

/* @implements 0x800839E4 us titleLoop
   WHAT IT DOES: runs the title: changes the demo, brings the name in, takes the choice
   HOW: the music fades as the name comes in and is back at 5 seconds; 30 ticks after a choice the
        character select or the options open, or the program ends
   WAITS: no
   entry: frames passed; exit: 0, to stay in the menus */
s32 titleLoop(s32 updateRate) {
    s32 cursor;
    s32 next;                   /* change the demo; which controller; the scene for the next level */
    s32 players;
    f32 seconds;
    Camera *camera;

    camera = cameraGet();
    gMenuBlink = (gMenuBlink + updateRate) & 0x3F;
    menuReadControllers();
    seconds = updateRate / 60.0f;
    if (gMenuDelay < 20) {
        titleDraw(updateRate, seconds);
    }
    if (gMenuDelay != 0) {
        gMenuDelay += updateRate;
    }
    if (gTitleDemos[gTitleDemo] == gTitleDemos[0]) {
        gMenuCounter += updateRate;
    }
    next = FALSE;
    if (gTitleDemoFrames > 0) {
        gTitleDemoFrames -= updateRate;
        if (gTitleDemoFrames < 60 && gTitleDemoFrames + updateRate >= 60) {
            musicFade(-768);
            transitionBegin(gFadeDemoOut);
        }
        if (gTitleDemoFrames <= 0) {
            next = TRUE;
        }
    } else {
        gTitleDemoFrames = 0;
    }
    if (gMenuDelay == 0 && (actorsGetSignals() || next)) {
        gTitleDemo += 3;
        if (gTitleDemos[gTitleDemo] == DEMO_END) {
            gTitleDemo = 0;
        }
        if (gTitleLogoTimer == 0) {
            gTitleLogoTimer = 1;
        }
        players = gTitleDemos[gTitleDemo + 1];
        gTitleDemoFrames = 0;
        if (players == DEMO_NO_OBJECT) {
            players = 0;
            gTitleDemoFrames = 1500;
        }
        menuChangeScene(gTitleDemos[gTitleDemo], players, gTitleDemos[gTitleDemo + 2]);
        if (gTitleDemos[gTitleDemo] == gTitleDemos[0]) {
            gCastTime = 0.0f;
            gCastNumber = 0;
            gCastTrailCount = 0;
            gMenuCounter = 0;
        }
    }
    if (gTitleLogoTimer != 0) {
        if (gTitleLogoTimer < 32) {
            if (gTitleLogoTimer == 1) {
                soundPlay(SOUND_WHOOSH, NULL);
            }
            gTitleLogoTimer += updateRate;
            if (gTitleLogoTimer >= 32) {
                gTitleLogoTimer = 32;
                camera->shake = 8.0f;
                soundPlay(17, NULL);
            }
        } else if (gTitleShown < 6.0f) {
            gTitleShown += seconds;
            if (gTitleShown > 0.67f && gMenuStage == 0) {
                soundPlay(261, NULL);
                gMenuStage = 1;
            } else if (gTitleShown > 2.83f && gMenuStage == 1) {
                soundPlay(262, NULL);
                gMenuStage = 2;
            }
        }
    }
    if (gTitleShown > 0.0f) {
        if (gTitleShown < 0.5f) {
            musicSetVolume((s32) (gTitleVolume * (1.0f - gTitleShown)));
        } else if (gTitleShown < 4.5f) {
            musicSetVolume(gTitleVolume >> 1);
        } else if (gTitleShown < 5.0f) {
            musicSetVolume((s32) (gTitleVolume * (gTitleShown - 4.0f)));
        } else {
            musicSetVolume(gTitleVolume);
        }
    }
    if (gTitleLogoTimer == 0) {
        if (gMenuButtons[4] & BUTTONS_ACCEPT) {
            gTitleLogoTimer = 1;
        }
    } else if (gMenuDelay == 0 && gameNoJoypads() == 0) {
        if (dkr_touch_picked() >= 0) {
            gTitleCursor = dkr_touch_picked();
        }
        cursor = gTitleCursor;
        if (gMenuStickNewY[ALL_PLAYERS] < 0 && titleLine(gTitleCursor + 1) != NULL) {
            gTitleCursor++;
        }
        if (gMenuStickNewY[ALL_PLAYERS] > 0 && gTitleCursor > 0) {
            gTitleCursor--;
        }
        if (cursor != gTitleCursor) {
            soundPlay(SOUND_MOVE, NULL);
        }
        if (gMenuButtons[4] & BUTTONS_ACCEPT) {
            for (next = 3; next > 0 && !(gMenuButtons[next] & BUTTONS_ACCEPT); next--) {
            }
            selectOnlyPlayer(next);
            gMenuDelay = 1;
            transitionBegin(gFadeMenuOut);
            transitionsDisable();
            soundPlay(SOUND_SELECT, NULL);
        }
    }
    if (gMenuDelay >= 31 && titleChoice(gTitleCursor) == TITLE_EXIT) {
        exitGame();
    } else if (gMenuDelay >= 31) {
        titleFree();
        transitionsEnable();
        if (gTitleCursor == 0) {
            next = 0;
            if (menuCodeBit1()) {
                next = 1;
            }
            if (menuCodeBit0()) {
                next ^= 3;
            }
            menuChangeScene(22, -1, next);
            gameSetKind(0, NULL);
            menuOpen(MENU_CHARACTER_SELECT);
            return 0;
        }
        gMenuChoice = 0;
        menuChangeScene(39, -1, 0);
        if (titleChoice(gTitleCursor) == TITLE_NETWORK) {
            menuOpen(MENU_NETWORK);
            return 0;
        }
        menuOpen(MENU_OPTIONS);
        return 0;
    }
    gMenuIgnoreInput = FALSE;
    return 0;
}

/* @implements 0x80084118 us titleFree
   WHAT IT DOES: closes the title: frees its pictures and font
   HOW: undoes titleInit
   WAITS: no
   entry: nothing; exit: nothing */
void titleFree(void) {
    menuTexturesFree(gTitleLogoTextures);
    musicSetVoiceLimit(16);
    cameraShakeOff();
    fontFree(2);
    audioFullVolume(1);
}
