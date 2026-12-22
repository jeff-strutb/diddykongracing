/* titlescreen.c: the makers' names at the start, then the title: the game's name over a running
 * demo, start and options, and the names of the cast; and the look at the controller pak before it,
 * which shows the same name (paklist.c has its messages and its list).
 */
#include "menucalls.h"

#define CAST_TRAIL 4                    /* pictures behind a moving name */
#define DEMO_END -1
#define DEMO_NO_OBJECT -2               /* as the players of a demo: show the level for a time */

/* One name of the cast and its way over the screen, times in seconds: 44 bytes */
typedef struct CastName {
    char *text;                 /* 0x00 */
    f32 inStart;                /* 0x04 */
    f32 inEnd;                  /* 0x08 */
    f32 outStart;               /* 0x0C */
    f32 outEnd;                 /* 0x10 */
    f32 fromX, fromY;           /* 0x14 */
    f32 x, y;                   /* 0x1C */
    f32 toX, toY;               /* 0x24 */
} CastName;

/* Where a name was a few frames ago */
typedef struct CastTrail {
    char *text;                 /* 0x00 */
    s16 x, y;                   /* 0x04 */
    s32 age;                    /* 0x08 */
} CastTrail;

/* gPakCheckState */
#define CHECK_SHOW_NAME 0
#define CHECK_KEEP_NAME 1
#define CHECK_RUN 2

extern f32 gLogosTimer;                 /* seconds left */
extern s32 gMenuSkipFade;               /* the next title starts with the demo, without the name */
extern s32 gTitleLogoTimer;             /* 0: the name is not shown; to 32: grows */
extern f32 gTitleShown;                 /* seconds since the name was at its size, to 6 */
extern s32 gTitleVolume;                /* of the music */
extern s32 gTitleCursor;                /* 0 start, 1 options */
extern char *gTitleLines[3];
extern s8 *gTitleDemos;                 /* triples: level, players, cutscene */
extern s32 gTitleDemo;                  /* the running one's place in it */
extern s16 gTitleDemoFrames;            /* until the next, 0: when the level ends */
extern f32 gCastTime;
extern s32 gCastNumber;
extern s32 gCastUnused;
extern CastName gCastNames[10];
extern s32 gCastTrailCount;
extern u8 gCastTrailColours[CAST_TRAIL * 5];
extern CastTrail gCastTrail[CAST_TRAIL];
extern s32 gMenuButtons[5];               /* buttons pressed now: four controllers, then all */
extern s16 gMenuStickNewYAll;                  /* the sticks of all: up is above 0 */
extern s32 gTrackSelectStartOver;
extern s32 gIsSecondAdventure;
extern s32 gTracksMode;
extern s32 gFileCursor;
extern s32 gMenuChoice;
extern u8 gFadeMenuOut[];                 /* transitions */
extern u8 gFadeLogosOut[];
extern u8 gFadeDemoOut[];
extern char gCopyrightText[];               /* "(C) COPYRIGHT RARE 1997" */
extern s32 gPakCheckTimer;
extern s32 gPakCheckState;
extern u8 gFadeMenuIn[];
extern u8 gFadePakCheckOut[];                 /* transitions */

s32 pakListLoop(s32 updateRate);

char gVersionText[] = "VERSION XXXXXXXX";        /* nothing shows it */
s16 gTitleLogoTextures[12] = { 80, 81, 82, 83, 84, 85, 86, 87, 88, 89, 90, -1 };
/* the game's name, in eleven strips from the left to the right */
MenuTexture gTitleLogo[12] = {
    { NULL, -75, -32 }, { NULL, -60, -32 }, { NULL, -45, -32 }, { NULL, -30, -32 }, { NULL, -15, -32 }, { NULL, 0, -32 },
    { NULL, 15, -32 }, { NULL, 30, -32 }, { NULL, 45, -32 }, { NULL, 60, -32 }, { NULL, 75, -32 }, { NULL, 0, 0 },
};

/* @implements 0x80082AAC us logosInit
   WHAT IT DOES: starts the makers' names: 16 seconds on a black screen
   HOW: a scene of the game draws the picture; here only its window and the time are set
   WAITS: no
   entry: nothing; exit: gLogosTimer */
void logosInit(void) {
    gMenuDelay = 0;
    gLogosTimer = 16.0f;
    backgroundSetFill(0, 0, 0);
    if (osTvType == OS_TV_PAL) {
        screenSetBox(0, 0, 38, 320, 224);
        screenSetViewport(0, 0x8000, 0x8000, 320, 284);
    } else {
        screenSetBox(0, 0, 40, 320, 196);
        screenSetViewport(0, 0x8000, 0x8000, 320, 240);
    }
    screensUpdate();
    screenTurnOn(0, 1);
}

/* @implements 0x80082B84 us logosLoop
   WHAT IT DOES: counts the makers' names down, writes the copyright line, then opens the title
   HOW: the line shows below 8.5 seconds; a yellow shadow flashes round it from 8 to 7 seconds
   WAITS: no
   entry: frames passed; exit: 0, to stay in the menus */
s32 logosLoop(s32 updateRate) {
    s32 alpha;
    s32 offsetY;
    s32 flash;

    if (osTvType == OS_TV_PAL) {
        offsetY = 26;
        if (gLogosTimer < 2.6f && gMenuDelay == 0) {
            transitionBegin(gFadeLogosOut);
            gMenuDelay = 1;
        }
        gLogosTimer -= updateRate / 50.0f;
    } else {
        offsetY = 0;
        if (gLogosTimer < 2.17f && gMenuDelay == 0) {
            transitionBegin(gFadeLogosOut);
            gMenuDelay = 1;
        }
        gLogosTimer -= updateRate / 60.0f;
    }
    if (gLogosTimer <= 0.0f) {
        screenTurnOff(0, 0);
        screenSetViewport(0, 0x8000, 0x8000, 0x8000, 0x8000);
        logosSetUpGame();
        menuOpen(MENU_TITLE);
    }
    if (gLogosTimer < 8.5) {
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
            fontDrawAt(&gMenuDlist, 159, offsetY + 212, gCopyrightText, 12);
            fontDrawAt(&gMenuDlist, 161, offsetY + 212, gCopyrightText, 12);
            fontDrawAt(&gMenuDlist, TEXT_CENTRE, offsetY + 211, gCopyrightText, 12);
            fontDrawAt(&gMenuDlist, TEXT_CENTRE, offsetY + 213, gCopyrightText, 12);
        }
        if (gLogosTimer > 8.0) {
            alpha = (8.5 - gLogosTimer) * 510.0;
        } else {
            alpha = 255;
        }
        fontSetColour(255, 255, 255, 255, alpha);
        fontDrawAt(&gMenuDlist, TEXT_CENTRE, offsetY + 212, gCopyrightText, 12);
    }
    return 0;
}

/* @implements 0x80082FAC us logosSetUpGame
   WHAT IT DOES: sets the game up by the settings read from the cartridge: extras, subtitles, texts
   HOW: the settings are read again after each change, though the change is to other variables
   WAITS: for the ROM
   entry: gMenuSettings; exit: the flags of gCodesOn, gIsSecondAdventure, gMenuText */
void logosSetUpGame(void) {
    s32 pad[2];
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
   HOW: a name slides in, stays and slides out by its four times; the trail keeps its last places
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
            j = gCastTrail[i].age * 5;
            fontSetColour(gCastTrailColours[j], gCastTrailColours[j + 1], gCastTrailColours[j + 2],
                          gCastTrailColours[j + 3], gCastTrailColours[j + 4]);
            fontDrawAt(&gMenuDlist, gCastTrail[i].x, gCastTrail[i].y, gCastTrail[i].text, 12);
            gCastTrail[i].age++;
            if (gCastTrail[i].age >= CAST_TRAIL) {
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
                x = name->fromX + (name->x - name->fromX) * elapsed / length;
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
                x = name->x + (name->toX - name->x) * elapsed / length;
                y = name->y + (name->toY - name->y) * elapsed / length;
                text = name->text;
                shown = TRUE;
            } else {
                gCastNumber++;
            }
        }
        if (shown) {
            if (gCastTrailCount < CAST_TRAIL) {
                gCastTrail[gCastTrailCount].text = text;
                gCastTrail[gCastTrailCount].x = x;
                gCastTrail[gCastTrailCount].y = y;
                gCastTrail[gCastTrailCount].age = 0;
                gCastTrailCount++;
            }
            fontSetColour(255, 255, 255, 0, 255);
            fontDrawAt(&gMenuDlist, x, y, text, 12);
        }
    }
}

/* @implements 0x8008353C us titleInit
   WHAT IT DOES: opens the title: its pictures, its music, the first demo level
   HOW: the demos come from file table 66; one with no players runs for 600 frames
   WAITS: for the ROM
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
    gTitleDemos = assetGet(66);
    players = gTitleDemos[1];
    gTitleDemoFrames = 0;
    if (players == DEMO_NO_OBJECT) {
        players = 0;
        gTitleDemoFrames = 600;
    }
    menuChangeScene(gTitleDemos[0], players, gTitleDemos[2]);
    gCastTime = 0.0f;
    gCastNumber = 0;
    gCastUnused = 0;
    gCastTrailCount = 0;
    gMenuCounter = 0;
    gTracksMode = 0;
}

/* @implements 0x8008377C us titleDraw
   WHAT IT DOES: draws the game's name, growing at first, and start and options under it; while the
        name is not shown, the cast's names during the first demo
   HOW: the chosen line glows by gMenuBlink
   WAITS: no
   entry: frames passed (not used), seconds passed; exit: gMenuDlist */
void titleDraw(s32 updateRate, f32 seconds) {
    s32 i;
    s32 y;
    s32 glow;
    f32 scale;

    if (gTitleLogoTimer != 0) {
        cameraDrawFlat(&gMenuDlist, &gMenuMtx);
        scale = gTitleLogoTimer * 0.03125f;
        gMenuSpriteOpacity = gTitleLogoTimer * 8 - 1;
        spriteSetFrameDirect(FALSE);
        if (scale != 1.0f) {
            texturesDrawScaled(&gMenuDlist, gTitleLogo, 160.0f, 52.0f, scale, scale, 0xFFFFFFFE, 1);
        } else {
            texturesDraw(&gMenuDlist, gTitleLogo, 160, 52, 255, 255, 255, 255);
        }
        if (gameNoJoypads() == 0) {
            i = 0;
            if (osTvType == OS_TV_PAL) {
                y = 218;
            } else {
                y = 192;
            }
            fontSelect(0);
            fontSetBackColour(0, 0, 0, 0);
            while (gTitleLines[i] != NULL) {
                if (i == gTitleCursor) {
                    glow = gMenuBlink;
                    glow = (glow & 0x1F) * 16;
                    if (glow >= 256) {
                        glow = 511 - glow;
                    }
                } else {
                    glow = 0;
                }
                fontSetColour(255, 255, 255, glow, gMenuSpriteOpacity);
                fontDrawAt(&gMenuDlist, TEXT_CENTRE, y, gTitleLines[i], 12);
                y += 16;
                i++;
            }
        }
    } else if (gTitleDemos[gTitleDemo] == gTitleDemos[0]) {
        titleDrawCast(seconds);
    }
}

/* @implements 0x800839E4 us titleLoop
   WHAT IT DOES: runs the title: changes the demo, brings the name in, takes the choice
   HOW: the music fades as the name comes in and is back at 5 seconds; 31 frames after a choice the
        character select or the options open
   WAITS: no
   entry: frames passed; exit: 0, to stay in the menus */
s32 titleLoop(s32 updateRate) {
    s32 cursor;
    s32 next;                   /* change the demo; which controller; the scene for the next level */
    s32 players;
    s8 *demo;                   /* not used */
    f32 seconds;
    Camera *camera;

    camera = cameraGet();
    gMenuBlink = (gMenuBlink + updateRate) & 0x3F;
    menuReadControllers();
    if (osTvType == OS_TV_PAL) {
        seconds = updateRate / 50.0f;
    } else {
        seconds = updateRate / 60.0f;
    }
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
            gCastUnused = 0;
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
        cursor = gTitleCursor;
        if (gMenuStickNewYAll < 0 && gTitleCursor <= 0) {
            gTitleCursor++;
        }
        if (gMenuStickNewYAll > 0 && gTitleCursor > 0) {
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
    if (gMenuDelay >= 31) {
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

/* @implements 0x800884F4 us pakCheckInit
   WHAT IT DOES: starts the look at the pak by showing the game's name
   HOW: loads the title's pictures
   WAITS: for the ROM
   entry: nothing; exit: gPakCheckState, gPakCheckTimer 0 */
void pakCheckInit(void) {
    s32 i;

    transitionBegin(gFadeMenuIn);
    backgroundSetBorder(0, 0, 0);
    menuTexturesLoad(gTitleLogoTextures);
    for (i = 0; i < 11; i++) {
        gTitleLogo[i].texture = gMenuTextures[gTitleLogoTextures[i]];
    }
    gPakCheckState = CHECK_SHOW_NAME;
    gPakCheckTimer = 0;
}

/* @implements 0x8008860C us pakCheckLoop
   WHAT IT DOES: shows the game's name for 32 frames, looks at the pak, shows it up to frame 140,
        then runs the pak's list
   HOW: the name is drawn below the screen, at 300, when it is not to be seen
   WAITS: for the controller pak
   entry: frames passed; exit: what the list returns */
s32 pakCheckLoop(s32 updateRate) {
    s32 result;
    s32 y;
    s32 centre;

    result = 0;
    centre = 120;
    if (osTvType == OS_TV_PAL) {
        centre = 132;
    }
    y = centre;
    switch (gPakCheckState) {
        case CHECK_SHOW_NAME:
            if (gPakCheckTimer < 32) {
                gPakCheckTimer += updateRate;
                if (gPakCheckTimer > 32) {
                    gPakCheckTimer = 32;
                }
            } else {
                pakListInit();
                gPakCheckState = CHECK_KEEP_NAME;
            }
            break;
        case CHECK_KEEP_NAME:
            if (gPakCheckTimer < 140) {
                gPakCheckTimer += updateRate;
                if (gPakCheckTimer > 140) {
                    gPakCheckTimer = 140;
                }
            } else {
                pakCheckFree();
                gPakCheckState = CHECK_RUN;
            }
            if (gPakCheckTimer > 128) {
                y = 300;
            }
            break;
        case CHECK_RUN:
            if (gMenuDelay != 0 && transitionActive() == 0) {
                transitionBegin(gFadePakCheckOut);
            }
            y = 300;
            result = pakListLoop(updateRate);
            break;
    }
    if (y < 300) {
        texturesDraw(&gMenuDlist, gTitleLogo, 160, y, 255, 255, 255, 255);
        drawReset(&gMenuDlist);
    }
    return result;
}

/* @implements 0x800887C4 us pakCheckFree
   WHAT IT DOES: frees the pictures of the game's name
   HOW: by their list
   WAITS: no
   entry: nothing; exit: nothing */
void pakCheckFree(void) {
    menuTexturesFree(gTitleLogoTextures);
}
