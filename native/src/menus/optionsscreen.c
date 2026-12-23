/* optionsscreen.c: the options (language, subtitles, the three option screens) and the sound options. */
#include "menucalls.h"
#include "dkr_touch.h"

/* the lines of the options */
#define OPTION_LANGUAGE 0
#define OPTION_SUBTITLES 1
#define OPTION_AUDIO 2
#define OPTION_SAVES 3
#define OPTION_CODES 4
#define OPTION_KEYS 5                   /* the port's own; not there in a scripted run */
#define OPTION_COUNT (optionReturn() + 1)

/* the lines of the sound options by gMenuCursor; without the music test return is number 3 */
#define AUDIO_STEREO 0
#define AUDIO_SOUND_VOLUME 1
#define AUDIO_MUSIC_VOLUME 2
#define AUDIO_MUSIC_TEST 3
#define AUDIO_MAX_VOLUME 256

/* indices of gAudioLines */
#define AUDIO_LINE_RETURN 3
#define AUDIO_LINE_MUSIC_TEST 6

#define BAR_LEFT 96                     /* of both volumes; two steps to a pixel */

#define FLAG_MUSIC_TEST 0x40            /* of gCodesOn: opened by a magic code */

#define PRESS_NONE 0
#define PRESS_MOVE 1
#define PRESS_SELECT 2
#define PRESS_BACK 3

extern s32 gMenuChoice;
extern char *gOptionsLines[7];
extern s16 gAudioOptionsTextures[6];               /* textures of the sound options */
extern s16 gAudioOptionsSprites[2];
extern MenuLine gAudioLines[8];
extern char *gAudioModes[3];            /* stereo, mono, headphones */
extern char *gMusicTestText;            /* its two digits are written over */
extern s32 gMusicTestTune;
extern s32 gSoundVolume;
extern s32 gMusicVolume;
extern s32 gAudioMode;
extern struct SoundState *gVolumeSound;              /* plays while the sound volume is chosen */
extern s32 gCodesOn;

/* optionReturn: which line leads back: the last, after the controls when they are there */
static s32 optionReturn(void) {
    return keysText() != NULL ? OPTION_KEYS + 1 : OPTION_KEYS;
}

/* optionLine: the text of a line, NULL past the last */
static char *optionLine(s32 line) {
    if (line == optionReturn()) {
        return gOptionsLines[OPTION_KEYS];
    }
    if (line == OPTION_KEYS) {
        return keysText();
    }
    return line < OPTION_KEYS ? gOptionsLines[line] : NULL;
}

/* @implements 0x8008415C us optionsInit
   WHAT IT DOES: opens the options and starts their music
   HOW: tune 24
   WAITS: no
   entry: nothing; exit: the options' state */
void optionsInit(void) {
    gMenuBlink = 0;
    gMenuDelay = 0;
    transitionBegin(gFadeMenuIn);
    fontLoad(2);
    fontSelect(2);
    musicSetVoiceLimit(24);
    musicPlay(24);
    musicLock();
}

/* @implements 0x800841B8 us optionsDraw
   WHAT IT DOES: draws the title of the options and their lines
   HOW: the chosen line glows by gMenuBlink
   WAITS: no
   entry: frames passed (not used); exit: gMenuDlist */
void optionsDraw(s32 updateRate) {
    s32 i;
    s32 y;
    s32 step;
    s32 glow;

    fontSelect(2);
    fontSetBackColour(0, 0, 0, 0);
    fontSetColour(0, 0, 0, 255, 128);
    fontDrawAt(&gMenuDlist, 161, 35, gMenuText[36], 12);
    fontSetColour(255, 255, 255, 0, 255);
    fontDrawAt(&gMenuDlist, 160, 32, gMenuText[36], 12);
    i = 0;
    y = 76;
    step = OPTION_COUNT > 6 ? 23 : 28;  /* the last of seven lines stands as low as the last of six */
    if (dkr_touch_shown()) {
        y = 66;
        step = OPTION_COUNT > 6 ? TOUCH_STEP : 30;
    }
    fontSelect(0);
    menuTouchText();
    while (optionLine(i) != NULL) {
        if (i == gMenuChoice) {
            glow = gMenuBlink * 8;
            if (gMenuBlink >= 32) {
                glow = 511 - glow;
            }
        } else {
            glow = 0;
        }
        fontSetColour(255, 255, 255, glow, 255);
        dkr_touch_pick(i, i == OPTION_LANGUAGE || i == OPTION_SUBTITLES ? DKR_THEN_SIDE : DKR_THEN_A);
        fontDrawAt(&gMenuDlist, TEXT_CENTRE, y, optionLine(i), 12);
        i++;
        y += step;
    }
}

/* @implements 0x8008435C us optionsLoop
   WHAT IT DOES: runs the options: moves the choice, changes the language and the subtitles, opens
        the other option screens
   HOW: all four controllers together; the language goes between English and the second
   WAITS: no
   entry: frames passed; exit: 0, to stay in the menus */
s32 optionsLoop(s32 updateRate) {
    s32 buttons;
    s32 i;
    s32 cursor;
    s32 stickX;
    s32 stickY;
    s64 language;

    gMenuBlink = (gMenuBlink + updateRate) & 0x3F;
    if (gMenuDelay != 0) {
        if (gMenuDelay > 0) {
            gMenuDelay += updateRate;
        } else {
            gMenuDelay -= updateRate;
        }
    }
    if (gMenuDelay > -20 && gMenuDelay < 35) {
        optionsDraw(updateRate);
    }
    buttons = 0;
    stickX = 0;
    stickY = 0;
    if (!gMenuIgnoreInput && gMenuDelay == 0) {
        for (i = 0; i < 4; i++) {
            buttons |= joypadNew(i);
            stickX += gMenuStickX[i];
            stickY += gMenuStickY[i];
        }
        if (dkr_touch_picked() >= 0) {
            gMenuChoice = dkr_touch_picked();
        }
    }
    if ((buttons & CONT_B) || ((buttons & BUTTONS_ACCEPT) && gMenuChoice == optionReturn())) {
        musicFade(-128);
        gMenuDelay = -1;
        transitionBegin(gFadeMenuOut);
        soundPlay(SOUND_BACK, NULL);
    } else if ((buttons & BUTTONS_ACCEPT) && gMenuChoice == OPTION_KEYS) {
        pauseScreenAsk(0);
    } else if ((buttons & BUTTONS_ACCEPT) && gMenuChoice >= OPTION_AUDIO) {
        gMenuDelay = 31;
        soundPlay(SOUND_SELECT, NULL);
    } else if (gMenuChoice == OPTION_LANGUAGE && stickX != 0) {
        language = menuLanguage();
        if (language == 0) {
            menuSetLanguage(2);
        } else {
            menuSetLanguage(0);
        }
        soundPlay(SOUND_MOVE, NULL);
    } else if (gMenuChoice == OPTION_SUBTITLES && stickX != 0) {
        if (gMenuSettings & SETTING_SUBTITLES) {
            soundPlay(SOUND_MOVE, NULL);
            menuSettingsClear(SETTING_SUBTITLES);
            subtitlesSet(0);
            gOptionsLines[OPTION_SUBTITLES] = gMenuText[183];
        } else {
            soundPlay(SOUND_MOVE, NULL);
            menuSettingsSet(SETTING_SUBTITLES);
            subtitlesSet(1);
            gOptionsLines[OPTION_SUBTITLES] = gMenuText[182];
        }
    } else {
        cursor = gMenuChoice;
        if (stickY < 0) {
            gMenuChoice++;
            if (gMenuChoice >= OPTION_COUNT) {
                gMenuChoice = OPTION_COUNT - 1;
            }
        }
        if (stickY > 0) {
            gMenuChoice--;
            if (gMenuChoice < 0) {
                gMenuChoice = 0;
            }
        }
        if (cursor != gMenuChoice) {
            soundPlay(SOUND_MOVE, NULL);
        }
    }
    if (gMenuDelay >= 31) {
        if (gMenuChoice == OPTION_AUDIO) {
            optionsFree();
            menuOpen(MENU_AUDIO_OPTIONS);
        } else if (gMenuChoice == OPTION_SAVES) {
            optionsFree();
            menuOpen(MENU_SAVE_OPTIONS);
        } else {
            optionsFree();
            menuOpen(MENU_MAGIC_CODES);
        }
        return 0;
    }
    if (gMenuDelay < -30) {
        musicUnlock();
        optionsFree();
        menuOpen(MENU_TITLE);
        return 0;
    }
    gMenuIgnoreInput = FALSE;
    return 0;
}

/* @implements 0x80084734 us optionsFree
   WHAT IT DOES: closes the options
   HOW: frees the large font
   WAITS: no
   entry: nothing; exit: nothing */
void optionsFree(void) {
    fontFree(2);
}

/* @implements 0x80084754 us audioOptionsInit
   WHAT IT DOES: opens the sound options, with the music test when its magic code was given
   HOW: the music test's line is the last of the list; without it return moves up
   WAITS: no
   entry: nothing; exit: the lines, the two volumes, gMenuStage: how many lines there are */
void audioOptionsInit(void) {
    gMenuCursor = 0;
    gMenuBlink = 0;
    gMenuDelay = 0;
    gVolumeSound = NULL;
    gMenuCounter = -1;
    menuTexturesLoad(gAudioOptionsTextures);
    menuSpritesLoad(gAudioOptionsSprites);
    menuSetArrowTextures();
    transitionBegin(gFadeMenuIn);
    menuPanelsAlloc(2);
    gMusicVolume = musicGetMasterVolume();
    gSoundVolume = soundGetMasterVolume();
    if (gCodesOn & FLAG_MUSIC_TEST) {
        gAudioLines[AUDIO_LINE_MUSIC_TEST].text = gMusicTestText;
        gAudioLines[AUDIO_LINE_RETURN].y = 212;
        musicSetVoiceLimit(32);
        gMenuStage = 5;
    } else {
        gAudioLines[AUDIO_LINE_MUSIC_TEST].text = NULL;
        gAudioLines[AUDIO_LINE_RETURN].y = 192;
        gMenuStage = 4;
    }
    fontLoad(2);
}

/* audioLineTouch: what a tap on a line does, when there is something to it */
static void audioLineTouch(s32 line) {
    if (line == 0) {
        dkr_touch_pick(AUDIO_STEREO, DKR_THEN_SIDE);
    } else if (line == AUDIO_LINE_RETURN) {
        dkr_touch_pick(gMenuStage - 1, DKR_THEN_A);
    } else if (line == AUDIO_LINE_MUSIC_TEST) {
        dkr_touch_pick(AUDIO_MUSIC_TEST, DKR_THEN_A);
    }
}

/* musicVolumeTurn: sets the music's volume; when the music had ended it begins again */
static void musicVolumeTurn(s32 volume) {
    gMusicVolume = volume;
    if (gMusicVolume < 0) {
        gMusicVolume = 0;
    } else if (gMusicVolume > AUDIO_MAX_VOLUME) {
        gMusicVolume = AUDIO_MAX_VOLUME;
    }
    musicSetMasterVolume(gMusicVolume);
    if (musicIsPlaying() == 0) {
        if (gMenuCounter >= 0) {
            musicUnlock();
            musicPlay(gMusicTestTune);
        } else {
            musicUnlock();
            musicSetVoiceLimit(24);
            musicPlay(24);
            musicLock();
        }
    }
}

/* @implements 0x80084854 us audioOptionsDraw
   WHAT IT DOES: draws the sound options: two bars with a knob each, and the lines
   HOW: writes the tune's number over the two digits in the music test's text
   WAITS: no
   entry: frames passed (not used); exit: gMenuDlist */
void audioOptionsDraw(s32 updateRate) {
    s32 i;
    s32 chosen;                 /* first a place in the text, then the line that glows */
    s32 glow;                   /* first the tune's number */
    s32 y;

    glow = gMusicTestTune;
    chosen = 0;
    while (gMusicTestText[chosen] < '0' || gMusicTestText[chosen] > '9') {
        chosen++;
    }
    gMusicTestText[chosen] = glow / 10 + '0';
    chosen++;
    glow -= glow / 10 * 10;
    gMusicTestText[chosen] = glow + '0';
    glow = gMenuBlink << 3;
    if (glow >= 256) {
        glow = 511 - glow;
    }
    gAudioLines[0].text = gAudioModes[gAudioMode];
    cameraDrawFlat(&gMenuDlist, &gMenuMtx);
    y = 113;
    menuPanelMake(NULL, -72, 120 - y, 144, 14, 6, 4, 0xFFC040FF, gMenuTextures[68]);
    menuPanelMake(NULL, -72, 80 - y, 144, 14, 6, 4, 0xFFC040FF, gMenuTextures[68]);
    menuPanelsDraw(&gMenuDlist);
    textWindowClear(7);
    textWindowSetFill(7, 0, 0, 0, 255);
    textWindowSetBox(7, 94, 117, 226, 123);
    textWindowDraw(&gMenuDlist, NULL, NULL, 7);
    textWindowSetBox(7, 94, 157, 226, 163);
    textWindowDraw(&gMenuDlist, NULL, NULL, 7);
    menuKey(gMenuDlist++, MENU_KEY_OWN);
    texturesDraw(&gMenuDlist, gArrowRight, (gSoundVolume >> 1) + 96, 120, 255, 255, 255, 255);
    menuKey(gMenuDlist++, MENU_KEY_OWN + 1);
    texturesDraw(&gMenuDlist, gArrowRight, (gMusicVolume >> 1) + 96, 160, 255, 255, 255, 255);
    menuKey(gMenuDlist++, MENU_KEY_REST);
    drawReset(&gMenuDlist);
    fontSetBackColour(0, 0, 0, 0);
    i = 0;
    if (gMenuStage < 5) {
        chosen = gMenuCursor;
    } else if (gMenuCursor < AUDIO_MUSIC_TEST) {
        chosen = gMenuCursor;
    } else if (gMenuCursor == AUDIO_MUSIC_TEST) {
        chosen = AUDIO_LINE_MUSIC_TEST;
    } else {
        chosen = AUDIO_LINE_RETURN;
    }
    while (gAudioLines[i].text != NULL) {
        fontSelect(gAudioLines[i].font);
        if (i == chosen) {
            fontSetColour(255, 255, 255, glow, 255);
        } else {
            fontSetColour(gAudioLines[i].r, gAudioLines[i].g, gAudioLines[i].b, gAudioLines[i].a, gAudioLines[i].opacity);
        }
        if (gAudioLines[i].font == 0) {
            menuTouchText();
        }
        audioLineTouch(i);
        fontDrawAt(&gMenuDlist, gAudioLines[i].x, gAudioLines[i].y, gAudioLines[i].text, gAudioLines[i].align);
        i++;
    }
}

/* @implements 0x80084C74 us audioOptionsLoop
   WHAT IT DOES: runs the sound options: stereo, mono or headphones, the two volumes, the music test
   HOW: all four sticks together, less 24, turn the volumes a quarter of that in one of the console's
        frames; a sound plays while the sound volume is
        chosen. gMenuCounter is the tune being tested, or below 0
   WAITS: no
   entry: frames passed; exit: 0, to stay in the menus */
s32 audioOptionsLoop(s32 updateRate) {
    s32 i;
    s32 buttons;
    s32 stickX;
    s32 stickY;
    s32 turn;
    s32 press;
    f32 slide;

    press = PRESS_NONE;
    gMenuBlink = (gMenuBlink + updateRate) & 0x3F;
    if (gMenuDelay != 0) {
        if (gMenuDelay > 0) {
            gMenuDelay += updateRate;
        } else {
            gMenuDelay -= updateRate;
        }
    }
    if (gMenuDelay > -20 && gMenuDelay < 20) {
        audioOptionsDraw(updateRate);
    }
    if (!gMenuIgnoreInput && gMenuDelay == 0) {
        stickX = 0;
        stickY = 0;
        buttons = 0;
        turn = 0;
        for (i = 0; i < 4; i++) {
            buttons |= joypadNew(i);
            turn += joypadStickX(i);
            stickX += gMenuStickX[i];
            stickY += gMenuStickY[i];
        }
        if (turn < 0) {
            turn += 24;
            if (turn > 0) {
                turn = 0;
            }
        } else {
            turn -= 24;
            if (turn < 0) {
                turn = 0;
            }
        }
        turn = tickSplit(turn >> 2);
        if (dkr_touch_picked() >= 0) {
            gMenuCursor = dkr_touch_picked();
        }
        slide = dkr_touch_slide(BAR_LEFT, 113, BAR_LEFT + AUDIO_MAX_VOLUME / 2, 127);
        if (slide >= 0.0f) {
            gMenuCursor = AUDIO_SOUND_VOLUME;
            gSoundVolume = slide * AUDIO_MAX_VOLUME;
            soundSetMasterVolume(gSoundVolume);
        }
        slide = dkr_touch_slide(BAR_LEFT, 153, BAR_LEFT + AUDIO_MAX_VOLUME / 2, 167);
        if (slide >= 0.0f) {
            gMenuCursor = AUDIO_MUSIC_VOLUME;
            musicVolumeTurn(slide * AUDIO_MAX_VOLUME);
        }
        if (((buttons & BUTTONS_ACCEPT) && gMenuStage == gMenuCursor + 1) || (buttons & CONT_B)) {
            gMenuDelay = -1;
            transitionBegin(gFadeMenuOut);
            if (gMenuCounter >= 0) {
                musicFade(-128);
            }
            press = PRESS_BACK;
        } else if (stickY < 0 && gMenuCursor < gMenuStage - 1) {
            gMenuCursor++;
            press = PRESS_MOVE;
        } else if (stickY > 0 && gMenuCursor > 0) {
            gMenuCursor--;
            press = PRESS_MOVE;
        } else if (gMenuCursor == AUDIO_STEREO && stickX != 0) {
            if (stickX < 0) {
                gAudioMode--;
            } else {
                gAudioMode++;
            }
            if (gAudioMode < 0) {
                gAudioMode = 2;
            }
            if (gAudioMode >= 3) {
                gAudioMode = 0;
            }
            bootSetSoundOutput(gAudioMode);
            press = PRESS_MOVE;
        } else if (turn != 0 && (gMenuCursor == AUDIO_SOUND_VOLUME || gMenuCursor == AUDIO_MUSIC_VOLUME)) {
            if (gMenuCursor == AUDIO_SOUND_VOLUME) {
                gSoundVolume += turn;
                if (gSoundVolume < 0) {
                    gSoundVolume = 0;
                } else if (gSoundVolume > AUDIO_MAX_VOLUME) {
                    gSoundVolume = AUDIO_MAX_VOLUME;
                }
                soundSetMasterVolume(gSoundVolume);
            } else if (gMenuCursor == AUDIO_MUSIC_VOLUME) {
                musicVolumeTurn(gMusicVolume + turn);
            }
        } else if (gMenuStage >= 5 && gMenuCursor == AUDIO_MUSIC_TEST) {
            if (stickX < 0 && gMusicTestTune > 0) {
                gMusicTestTune--;
                press = PRESS_MOVE;
            } else if (stickX > 0 && gMusicTestTune < musicSequenceCount() - 1) {
                gMusicTestTune++;
                press = PRESS_MOVE;
            }
            if (buttons & BUTTONS_ACCEPT) {
                musicUnlock();
                musicSetVoiceLimit(24);
                musicPlay(gMusicTestTune);
                gMenuCounter = gMusicTestTune;
            }
        }
        if (gMenuCursor == AUDIO_SOUND_VOLUME) {
            if (gVolumeSound == NULL) {
                soundPlay(411, &gVolumeSound);
            }
        } else if (gVolumeSound != NULL) {
            soundStop(gVolumeSound);
        }
        if (press == PRESS_BACK) {
            soundPlay(SOUND_BACK, NULL);
        } else if (press == PRESS_SELECT) {
            soundPlay(SOUND_SELECT, NULL);
        } else if (press == PRESS_MOVE) {
            soundPlay(SOUND_MOVE, NULL);
        }
    }
    if (gMenuDelay < -30) {
        audioOptionsFree();
        menuOpen(MENU_OPTIONS);
        return 0;
    }
    gMenuIgnoreInput = FALSE;
    return 0;
}

/* @implements 0x800851FC us audioOptionsFree
   WHAT IT DOES: closes the sound options; the options' music comes back after a music test
   HOW: undoes audioOptionsInit; the panels' memory is not freed until menuPanelsAlloc is called
   WAITS: no
   entry: nothing; exit: nothing */
void audioOptionsFree(void) {
    if (gVolumeSound != NULL) {
        soundStop(gVolumeSound);
    }
    if (gMenuCounter >= 0) {
        musicSetVoiceLimit(24);
        musicPlay(24);
        musicFade(256);
        musicLock();
    }
    menuTexturesFree(gAudioOptionsTextures);
    fontFree(2);
}
