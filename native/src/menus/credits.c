/* credits.c: the credits: a script of names that come and go, the levels behind them in turn, and at
 * the start and the end of each level the racers in a ring.
 */
#include "menuselect.h"
#include "assets.h"

/* a word of the script gCreditsScript: a number of a text, or a command in the top four bits */
#define CREDITS_COMMAND 0xF000
#define CREDITS_RESTART 0x1000
#define CREDITS_TEXTS 0x2000            /* the texts after it come in; the low bits: how long they stay */
#define CREDITS_REPLACE 0x3000          /* the same, but the first text before them stays */
#define CREDITS_NEXT_LEVEL 0x4000
#define CREDITS_SKIP 0x5000
#define CREDITS_LEVELS 0x6000           /* numbers of levels with who holds their record */

/* words of the script and texts that depend on how the credits were reached */
#define CREDITS_LAST_WORD 130
#define CREDITS_LAST_TEXT 84
#define CREDITS_CODE_SCENE 9

/* gMenuStage */
#define STAGE_LEVEL 0
#define STAGE_APPEAR 1
#define STAGE_RING_OUT 2
#define STAGE_LEVEL_PLAYS 3
#define STAGE_RING_IN 4

#define SCENE_SIZE 4                    /* bytes of a level in the list */
#define RING 72                         /* the racers of the cartridge stand so far from the middle */
#define RING_MORE 6                     /* and so much farther for each one more */
#define MUSIC_CREDITS 8
#define MUSIC_CREDITS_LAST 37
#define MENU_LOGOS_AFTER 1
#define MENU_LEVEL 21

extern MenuTexture *gPortraits[];       /* the portraits by character */
extern s32 gCreditsPosition;            /* in the script */
extern s32 gCreditsScene;               /* the level behind the names */
extern s32 gCreditsUnused;
extern s32 gCreditsHold;                /* no names until the next level shows */
extern s32 gCreditsTexts;               /* names are on the screen */
extern s32 gCreditsTime;                /* how long these stay */
extern s16 gCreditsScript[];
extern char *gCreditsNames[];
extern char *gCreditsMakers[];          /* who holds the record of each level */
extern char *gCreditsEndings[5];
extern s32 gCreditsCodes[];             /* bits of codes of which one is told at the end */
extern MenuElement gCreditsElements[];
extern s32 gCreditsByCode;                  /* reached by a code */
extern Gfx gCreditsShadeMode[];
extern s16 gCreditsTextures[];                /* textures */
extern s16 gCreditsSprites[];                /* sprites */

/* @implements 0x8009AF48 us creditsInit
   WHAT IT DOES: sets up the credits: the picture, the music and the last lines
   HOW: the end differs by whether the last boss is beaten; without that a random magic code is told
   WAITS: no
   entry: nothing; exit: the credits' state */
void creditsInit(void) {
    s32 code;
    s32 bits;
    GameState *state;

    state = gameStateGet();
    gMenuDelay = 0;
    gCreditsPosition = 0;
    gCreditsScene = 0;
    gMenuStage = STAGE_LEVEL;
    gMenuCounter = 40;
    gMenuChoice = 0;
    gCreditsUnused = 0;
    gCreditsHold = 0;
    gCreditsTexts = 0;
    backgroundSetFill(0, 0, 0);
    screenSetWhole(0);
    screenSetViewport(0, 0x8000, 0x8000, 320, 240);
    screensUpdate();
    screenTurnOn(0, 1);
    menuTexturesLoad(gCreditsTextures);
    menuSpritesLoad(gCreditsSprites);
    menuSetPortraits();
    fontLoad(2);
    gCreditsScript[CREDITS_LAST_WORD] = CREDITS_RESTART;
    if (gCreditsByCode != 0) {
        musicPlay(MUSIC_CREDITS);
        gCreditsNames[CREDITS_LAST_TEXT] = gCreditsEndings[2];
        gCreditsNames[CREDITS_LAST_TEXT + 1] = gCreditsEndings[3];
        gCreditsNames[CREDITS_LAST_TEXT + 2] = gCreditsEndings[4];
        gCreditsByCode = 0;
    } else {
        if (state->bosses & 0x20) {
            musicPlay(MUSIC_CREDITS_LAST);
            gCreditsNames[CREDITS_LAST_TEXT] = gCreditsEndings[1];
            gCreditsScript[CREDITS_LAST_WORD] = CREDITS_LEVELS | 500;
            gCreditsScene = CREDITS_CODE_SCENE;
        } else {
            musicPlay(MUSIC_CREDITS);
            gCreditsNames[CREDITS_LAST_TEXT] = gCreditsEndings[0];
        }
        bits = gCreditsCodes[randomRange(0, 20)];
        code = -1;
        while (bits != 0) {
            bits >>= 1;
            code++;
        }
        gCreditsNames[CREDITS_LAST_TEXT + 1] = (char *) gCodeTable + gCodeTable->starts[code][1];
        gCreditsNames[CREDITS_LAST_TEXT + 2] = (char *) gCodeTable + gCodeTable->starts[code][0];
    }
    musicLock();
    transitionsDisable();
}

/* @implements 0x8009B1E4 us creditsDrawShade
   WHAT IT DOES: draws a black rectangle over the picture
   HOW: with the display list gCreditsShadeMode and the primitive colour
   WAITS: no
   entry: its edges, how dark, held between 0 and 255; exit: gMenuDlist */
void creditsDrawShade(s32 left, s32 top, s32 right, s32 bottom, s32 opacity) {
    if (opacity >= 256) {
        opacity = 255;
    }
    if (opacity < 0) {
        opacity = 0;
    }
    gSPDisplayList(gMenuDlist++, gCreditsShadeMode);
    gDPSetPrimColor(gMenuDlist++, 0, 0, 0, 0, 0, opacity);
    gDPSetCombine(gMenuDlist++, 0xFFFFFF, 0xFFFDF6FB);
    gDPFillRectangle(gMenuDlist++, left, top, right, bottom);
    gDPPipeSync(gMenuDlist++);
    gDPSetPrimColor(gMenuDlist++, 0, 0, 255, 255, 255, 255);
    drawReset(&gMenuDlist);
}

/* creditsRingStep: how much faster than on the console the ring of racers opens: it goes past the
   window's corners in the time it took to go past those of 320 by 240 */
static f32 creditsRingStep(void) {
    f32 wide;
    f32 tall;

    MachineView(&wide, &tall);
    wide *= 160.0f;
    tall *= 120.0f;
    return sqrtf(wide * wide + tall * tall) / 200.0f;
}

/* @implements 0x8009B32C us creditsLoop
   WHAT IT DOES: runs the credits: the script, the ring of racers and the levels behind
   HOW: gMenuCounter is 40 when the picture is dark and the ring closed, 0 when it is light; a
        command of the script that brings texts ends the frame's reading
   WAITS: no
   entry: frames passed; exit: 0, to stay in the menus */
s32 creditsLoop(s32 updateRate) {
    s32 i;
    s32 next;
    s32 count;
    s32 y;
    s32 font;
    s32 step;
    s32 found;
    s32 done;
    s32 type;
    const s8 *scenes;
    const s8 *order;
    s8 isLevels;
    s32 buttons;
    s32 left;
    s32 top;
    s32 right;
    s32 bottom;

    done = 0;
    order = assetGet(ASSET_LEVEL_ORDER);
    scenes = assetGet(ASSET_CREDITS_SCENES);
    sceneLoadTick();
    if (gMenuDelay == 0) {
        transitionsEnable();
        transitionBegin(NULL);
        transitionsDisable();
    }
    if (screenGetScissor(0, &left, &top, &right, &bottom)) {
        creditsDrawShade(left, top, right, bottom, gMenuCounter * 8);
    }
    if (gMenuCounter > 0) {
        gMenuChoice += updateRate << 8;
        if (gMenuCounter >= 40) {
            next = 0;
        } else {
            next = 40 - gMenuCounter;
        }
        next = (s32) (next * 5 * creditsRingStep()) + RING + (characterCount() - OLD_RACERS) * RING_MORE;
        font = gMenuChoice;
        y = (videoGetSize() >> 17) & 0x7FFF;
        for (i = 0; i < characterCount(); i++) {
            menuKey(gMenuDlist++, MENU_KEY_OWN + i);
            texturesDraw(&gMenuDlist, characterPortrait(i), ((mathSin((s16) font) * next) >> 16) + 140,
                         ((mathCos((s16) font) * next) >> 16) + y - 20, 255, 255, 255, 255);
            font += 0x10000 / characterCount();
        }
        menuKey(gMenuDlist++, MENU_KEY_REST);
        drawReset(&gMenuDlist);
    }
    if (gCreditsTexts) {
        gCreditsTexts = menuElementsUpdate(updateRate) == 0;
    }
    if (!gCreditsHold && !gCreditsTexts) {
        found = 0;
        do {
            type = gCreditsScript[gCreditsPosition] & CREDITS_COMMAND;
            isLevels = (gCreditsScript[gCreditsPosition] & CREDITS_COMMAND) == CREDITS_LEVELS;
            switch (type) {
                case CREDITS_RESTART:
                    done = 1;
                    gCreditsPosition = 0;
                    gMenuIgnoreInput = 0;
                    break;
                case CREDITS_TEXTS:
                case CREDITS_LEVELS:
                    gCreditsTime = gCreditsScript[gCreditsPosition] & ~CREDITS_COMMAND;
                    gCreditsPosition++;
                    i = gCreditsPosition;
                    type = gCreditsScript[gCreditsPosition] & CREDITS_COMMAND;
                    found = 1;
                    font = 0;
                    step = 20;
                    count = 0;
                    while (type == 0) {
                        gCreditsPosition++;
                        type = gCreditsScript[gCreditsPosition] & CREDITS_COMMAND;
                    }
                    y = 120;
                    if (gCreditsPosition - i == 1) {
                        y -= 14;
                        font = 2;
                    } else if (isLevels) {
                        y -= (gCreditsPosition - i) * 16;
                        y += 3;
                        step = 32;
                    } else {
                        y -= (gCreditsPosition - i) * 16;
                        y += 8;
                    }
                    gCreditsElements[0].fromX = 480;
                    if (type == CREDITS_REPLACE) {
                        gCreditsElements[0].toX = 160;
                    } else {
                        gCreditsElements[0].toX = -160;
                    }
                    for (next = i, count = 0; next < gCreditsPosition; next++) {
                        gCreditsElements[count].fromY = y;
                        gCreditsElements[count].y = y;
                        gCreditsElements[count].toY = y;
                        if (isLevels) {
                            gCreditsElements[count].font = 0;
                            gCreditsElements[count].g = 0;
                            gCreditsElements[count].a = 48;
                            gCreditsElements[count].content.text = (char *) levelGetName(order[gCreditsScript[next]]);
                            count++;
                            gCreditsElements[count].fromY = y + 14;
                            gCreditsElements[count].y = y + 14;
                            gCreditsElements[count].toY = y + 14;
                            gCreditsElements[count].font = 0;
                            gCreditsElements[count].content.text = gCreditsMakers[gCreditsScript[next]];
                            count++;
                        } else {
                            if (count & 1) {
                                gCreditsElements[count].g = 255;
                                gCreditsElements[count].a = 0;
                            }
                            gCreditsElements[count].font = font;
                            gCreditsElements[count].content.text = gCreditsNames[gCreditsScript[next]];
                            count++;
                        }
                        font = 2;
                        y += step;
                        step = 32;
                    }
                    gCreditsElements[count].content.text = NULL;
                    menuElementsStart(gCreditsElements, 0.5f, gCreditsTime / 60.0f, 0.5f, 0, 0);
                    gCreditsTexts = menuElementsUpdate(0) == 0;
                    break;
                case CREDITS_REPLACE:
                    gCreditsTime = gCreditsScript[gCreditsPosition] & ~CREDITS_COMMAND;
                    gCreditsPosition++;
                    i = gCreditsPosition;
                    type = gCreditsScript[gCreditsPosition] & CREDITS_COMMAND;
                    found = 1;
                    while (type == 0) {
                        gCreditsPosition++;
                        type = gCreditsScript[gCreditsPosition] & CREDITS_COMMAND;
                    }
                    gCreditsElements[0].fromX = 160;
                    if (type == CREDITS_REPLACE) {
                        gCreditsElements[0].toX = 160;
                    } else {
                        gCreditsElements[0].toX = -160;
                    }
                    for (next = i; next < gCreditsPosition; next++) {
                        gCreditsElements[next - i + 1].content.text = gCreditsNames[gCreditsScript[next]];
                    }
                    gCreditsElements[next - i + 1].content.text = NULL;
                    menuElementsStart(gCreditsElements, 0.5f, gCreditsTime / 60.0f, 0.5f, 0, 0);
                    gCreditsTexts = menuElementsUpdate(0) == 0;
                    break;
                case CREDITS_NEXT_LEVEL:
                    gCreditsPosition++;
                    gCreditsHold = 1;
                    found = 1;
                    break;
                case CREDITS_SKIP:
                    gCreditsPosition++;
                    break;
            }
        } while (!found);
    }
    buttons = 0;
    if (!gMenuIgnoreInput && gMenuDelay == 0) {
        for (i = 0; i < 4; i++) {
            buttons |= joypadNew(i);
        }
    }
    switch (gMenuStage) {
        case STAGE_LEVEL:
            sceneLoadStart(scenes[gCreditsScene * SCENE_SIZE], scenes[(gCreditsScene * SCENE_SIZE) + 2]);
            gMenuStage = STAGE_APPEAR;
            gMenuCounter = 40;
            break;
        case STAGE_APPEAR:
            if (sceneLoadPending() == 0) {
                gMenuStage = STAGE_RING_OUT;
                gMenuBlink = 40;
                gCreditsHold = 0;
            }
            break;
        case STAGE_RING_OUT:
            gMenuBlink -= updateRate;
            gMenuCounter -= updateRate;
            if (gMenuBlink <= 0) {
                gMenuBlink += 600;
                gMenuStage = STAGE_LEVEL_PLAYS;
            }
            break;
        case STAGE_LEVEL_PLAYS:
            gMenuBlink -= updateRate;
            if (gMenuCounter > 0) {
                gMenuCounter -= updateRate;
            } else {
                gMenuCounter = 0;
            }
            if (gMenuBlink <= 0) {
                gMenuBlink = 40;
                gMenuStage = STAGE_RING_IN;
            }
            break;
        case STAGE_RING_IN:
            gMenuBlink -= updateRate;
            gMenuCounter += updateRate;
            if (gMenuBlink <= 0) {
                gMenuStage = STAGE_LEVEL;
                gCreditsScene++;
                if (scenes[gCreditsScene * SCENE_SIZE] < 0) {
                    gCreditsScene = 0;
                    gMenuIgnoreInput = 0;
                }
            }
            break;
    }
    if ((buttons & BUTTONS_ACCEPT) || (buttons & CONT_B) || done) {
        gMenuDelay = 1;
        transitionsEnable();
        transitionBegin(gFadeMenuOut);
        transitionsDisable();
        musicFade(-128);
    }
    if (gMenuDelay > 0) {
        gMenuDelay += updateRate;
        if (sceneLoadPending() == 0 && gMenuDelay > 30) {
            musicUnlock();
            creditsFree();
            menuChangeScene(MENU_LEVEL, -1, 0);
            menuOpen(MENU_LOGOS_AFTER);
        }
    }
    return 0;
}

/* @implements 0x8009BCF0 us creditsFree
   WHAT IT DOES: ends the credits: the full picture again, their textures and font freed
   HOW: by the list gCreditsTextures
   WAITS: no
   entry: nothing; exit: nothing */
void creditsFree(void) {
    transitionsEnable();
    screenTurnOff(0, 0);
    screenSetViewport(0, 0x8000, 0x8000, 0x8000, 0x8000);
    menuTexturesFree(gCreditsTextures);
    fontFree(2);
}
