/* racehud.c: the displays over a race: what they need is loaded and put in its place here, and each
 * frame the view's player gets the ones that go with the kind of race. The sounds that go on while a
 * display is shown are looked after here too.
 */
#include "racehud.h"

#define ASSET_FILE_HUD 17
#define ASSET_FILE_PAK_COLOURS 58
#define VOLUME_FULL 127

/* @implements 0x8009ECF0 us hudInit
   WHAT IT DOES: loads the list of the displays' pictures and makes a set of elements for each view
   HOW: only four sprites are loaded now, the others when first drawn; the layout given is not used,
        it is asked for again
   WAITS: for the ROM
   entry: the layout; exit: nothing */
void hudInit(s32 layout) {
    s32 i;
    s32 sets;

    gHudLayout = cameraGetLayout();
    gHudViews = cameraSetLayout(gHudLayout);
    gHudState = gameStateGet();
    gHudCoinRace = silverCoinsAreOut();
    gHudAssetIds = romLoadFile(ASSET_FILE_HUD);
    gHudAssetCount = 0;
    while (gHudAssetIds[gHudAssetCount] != -1) {
        gHudAssetCount++;
    }
    gHudAssets = memAllocSafe(gHudAssetCount * 5, HUD_COLOUR);
    gHudAssetAges = (u8 *) &gHudAssets[gHudAssetCount];
    for (i = 0; i < gHudAssetCount; i++) {
        gHudAssetAges[i] = 0;
        gHudAssets[i] = NULL;
    }
    gHudAssets[1] = spriteLoad(gHudAssetIds[1] & HUD_NUMBER, 1);
    gHudAssets[23] = spriteLoad(gHudAssetIds[23] & HUD_NUMBER, 1);
    gHudAssets[8] = spriteLoad(gHudAssetIds[8] & HUD_NUMBER, 1);
    gHudAssets[17] = spriteLoad(gHudAssetIds[17] & HUD_NUMBER, 1);
    if (gHudViews != 3) {
        sets = gHudViews;
    } else {
        sets = 4;
    }
    gHudViewSets[0] = memAllocSafe(sets * (HUD_ELEMENTS * sizeof(HudElement)), HUD_COLOUR);
    gHudViewSets[1] = gHudViewSets[0] + HUD_ELEMENTS;
    gHudViewSets[2] = gHudViewSets[1] + HUD_ELEMENTS;
    gHudViewSets[3] = gHudViewSets[2] + HUD_ELEMENTS;
    hudReset();
    gHudLapVoices = 0;
    gHudWrongWayWait = 0;
    gHudLastVoice = 0;
    gHudWatchFace = 4;
    gHudWatchNextFace = 0;
    gHudWatchPose = 4;
    gHudWatchSpeed = 1;
    gHudWatchSwings = 1;
    gHudFinishTune = 0;
    gHudLaterSound = 0;
    gHudLaterTime = 0;
    gHudStartLine = NULL;
    gHudBalloonSound = NULL;
    gHudLeave = 0;
    gHudPakColour = assetGet(ASSET_FILE_PAK_COLOURS);
    colourCycleInit(gHudPakColour);
    soundSetGroupVolume(0, 32767);
    soundSetGroupVolume(2, 32767);
    for (i = 0; i < 2; i++) {
        gHudSounds[i].volume = 0;
        gHudSounds[i].fade = 0;
        gHudSounds[i].player = -1;
        if (gHudSounds[i].handle != NULL) {
            soundStop(gHudSounds[i].handle);
        }
    }
}

/* @draft 0x8009F034 us hudReset
   WHAT IT DOES: puts every element of every set where it belongs in this kind of race
   HOW: a table for one player, then the changes for two or more, for the kind of race and for PAL
   WAITS: no
   entry: nothing; exit: nothing */
void hudReset(void) {
    s32 raceType;
    s32 set;
    s32 sets;
    s32 i;
    s32 shift;

    raceType = levelGetType();
    if (raceType == 1 || raceType == RACE_HUB) {
        gHudOffsetX = 0;
        gHudInPlace = 1;
    } else {
        if (gHudLayout < 2) {
            gHudOffsetX = 320;
            gHudBounceSize = 2.0f;
        } else {
            gHudOffsetX = 200;
            gHudBounceSize = 2.0f;
        }
        gHudInPlace = 0;
    }
    gHudBounceAngle = 0;
    gHudStartStage = 0;
    gHudTimeHidden = 0;
    gHudWrongWaySaid = 0;
    gHudBouncing = 0;
    gHudSlide = 0;
    if (osTvType == 0) {
        gHudSlideEnd = 60;
    } else {
        gHudSlideEnd = 50;
    }
    gHudLeaving = 0;
    gHudOff = 0;
    gHudStretch = 0;
    gHudFinishMoved = 0;
    gHudLapVoiceWait = -100;
    gHudGhostVoiceWait = randomRange(120, 360);
    gHudSwapped = sharedTurn();
    gHudPakX = 55;
    gHudPakY = 179;
    if (osTvType == 0) {
        gHudPakY += 30;
        gHudPakX -= 4;
    }
    if (courseGhostGetLevel() == NULL) {
        gHudGhostRace = 0;
    } else {
        gHudGhostRace = 1;
    }
    if (gHudViews != 3) {
        sets = gHudViews;
    } else {
        sets = 4;
    }
    for (set = 0; set < sets; set++) {
        gHud = gHudViewSets[set];
        for (i = 0; i < HUD_ELEMENTS; i++) {
            gHud[i].x = gHudStart[i].x;
            gHud[i].y = gHudStart[i].y;
            gHud[i].z = gHudStart[i].z;
            gHud[i].scale = gHudStart[i].scale;
            gHud[i].roll = gHudStart[i].roll;
            gHud[i].pitch = gHudStart[i].pitch;
            gHud[i].yaw = gHudStart[i].yaw;
            gHud[i].asset = gHudStart[i].asset;
            gHud[i].frame = gHudStart[i].frame;
            gHud[i].u.b[0] = gHudStart[i].u.b[0];
            gHud[i].u.b[1] = gHudStart[i].u.b[1];
            gHud[i].u.b[2] = gHudStart[i].u.b[2];
            gHud[i].u.b[3] = gHudStart[i].u.b[3];
        }
        gHud[HUD_COIN].u.step.count = 5;
        if (gHudLayout == 1) {
            for (i = 0; gHudPlacesTwo[i].element != -1; i++) {
                gHud[gHudPlacesTwo[i].element].x = gHudPlacesTwo[i].x;
                if ((gHudAssetIds[gHud[gHudPlacesTwo[i].element].asset] & HUD_KIND) == HUD_IS_TEXTURE) {
                    if (set == 0) {
                        gHud[gHudPlacesTwo[i].element].y = gHudPlacesTwo[i].y;
                    } else {
                        gHud[gHudPlacesTwo[i].element].y = gHudPlacesTwo[i].y + 108;
                    }
                } else if (set == 0) {
                    gHud[gHudPlacesTwo[i].element].y = gHudPlacesTwo[i].y + 60;
                } else {
                    gHud[gHudPlacesTwo[i].element].y = gHudPlacesTwo[i].y - 48;
                }
            }
            gHud[HUD_PORTRAIT].x = 263.0f;
            gHud[HUD_PORTRAIT].y = 17.0f;
            gHud[HUD_CHALLENGE_BANANA].x = 247.0f;
            gHud[HUD_CHALLENGE_BANANA].y = 45.0f;
            gHud[HUD_EGG].x = 259.0f;
            gHud[HUD_EGG].y = 49.0f;
            gHud[HUD_LIFE_52].x = 103.0f;
            gHud[HUD_LIFE_52].y = 49.0f;
            gHud[HUD_LIFE_53].x = 264.0f;
            gHud[HUD_LIFE_53].y = 50.0f;
            gHud[HUD_LIFE_DIGIT].x = 265.0f;
            gHud[HUD_LIFE_DIGIT].y = 51.0f;
            gHud[HUD_LIFE_DIGIT_2].x = 274.0f;
            gHud[HUD_LIFE_DIGIT_2].y = 51.0f;
            gHud[HUD_PORTRAIT].y = 17.0f;
            gHud[HUD_COIN].u.step.count = 3;
        } else if (gHudLayout == 2 || gHudLayout == 3) {
            for (i = 0; gHudPlacesFour[i].element != -1; i++) {
                if ((gHudAssetIds[gHud[gHudPlacesFour[i].element].asset] & HUD_KIND) == HUD_IS_TEXTURE) {
                    if (set == 0 || set == 2) {
                        gHud[gHudPlacesFour[i].element].x = gHudPlacesFour[i].x;
                    } else {
                        gHud[gHudPlacesFour[i].element].x = gHudPlacesFour[i].xRight + 160;
                    }
                    if (set == 0 || set == 1) {
                        gHud[gHudPlacesFour[i].element].y = gHudPlacesFour[i].y;
                    } else {
                        gHud[gHudPlacesFour[i].element].y = gHudPlacesFour[i].y + 108;
                    }
                } else {
                    if (set == 0 || set == 2) {
                        gHud[gHudPlacesFour[i].element].x = gHudPlacesFour[i].x - 80;
                    } else {
                        gHud[gHudPlacesFour[i].element].x = gHudPlacesFour[i].xRight + 80;
                    }
                    if (set == 0 || set == 1) {
                        gHud[gHudPlacesFour[i].element].y = gHudPlacesFour[i].y + 60;
                    } else {
                        gHud[gHudPlacesFour[i].element].y = gHudPlacesFour[i].y - 48;
                    }
                }
            }
        }
        if (gHudLayout != 0) {
            /* the smaller pictures of a split screen */
            for (i = 0; i < HUD_ELEMENTS; i++) {
                if (gHud[i].asset == 9) {
                    gHud[i].asset = 10;
                } else if (gHud[i].asset == 4) {
                    gHud[i].asset = 15;
                } else if (gHud[i].asset == 11) {
                    gHud[i].asset = 12;
                } else if (gHud[i].asset == 18) {
                    gHud[i].asset = 28;
                } else if (gHud[i].asset == 54) {
                    gHud[i].scale *= 0.6;
                } else if (i != 0 && i != 1 && i != 2 && i != 37 && i != 47 && i != 48 && i != 3 && i != 50
                           && i != 51 && (i < 52 || i >= 56 || i == 28 || i == 9)) {
                    gHud[i].scale *= 0.75;
                }
            }
        }
        if (gHudLayout >= 2) {
            gHud[HUD_LAP].scale = 1.0f;
            gHud[HUD_LAP_TWO].scale = 1.0f;
            gHud[HUD_FINAL].scale = 1.0f;
            gHud[HUD_GO].scale = 1.0f;
            gHud[HUD_GET_READY].scale = 1.0f;
            gHud[HUD_WRONG].scale = 1.0f;
            gHud[HUD_WAY].scale = 1.0f;
            gHud[HUD_TRIAL_FINISH].scale = 1.0f;
            gHud[HUD_LAP].asset = 38;
            gHud[HUD_LAP_TWO].asset = 43;
            gHud[HUD_FINAL].asset = 41;
            gHud[HUD_GO].asset = 37;
            gHud[HUD_GET_READY].asset = 39;
            gHud[HUD_WRONG].asset = 45;
            gHud[HUD_WAY].asset = 44;
            gHud[HUD_TRIAL_FINISH].asset = 42;
        } else {
            gHud[HUD_ITEM].u.item.level = 1;
            gHud[HUD_BANANA_STILL].u.b[3] = 1;
        }
        if (raceIsTimeTrial()) {
            gHud[HUD_BANANA].x += -25.0f;
            gHud[HUD_BANANA_DIGIT].x += -25.0f;
            gHud[HUD_BANANA_DIGIT_2].x += -25.0f;
            gHud[HUD_BANANA_SPARKLE].x += -25.0f;
            gHud[HUD_BANANA_STILL].x += -25.0f;
            gHud[HUD_BANANA_CROSS].x += -25.0f;
            gHud[HUD_LAP_NUMBER].x += -58.0f;
            gHud[HUD_LAP_SLASH].x += -58.0f;
            gHud[HUD_LAP_TOTAL].x += -58.0f;
            gHud[HUD_LAP_WORD].x += -58.0f;
            gHud[HUD_FLAG].x += -58.0f;
        }
        switch (levelGetType()) {
            case RACE_BOSS:
                gHud[HUD_BANANA].x += -120.0f;
                gHud[HUD_BANANA_DIGIT].x += -120.0f;
                gHud[HUD_BANANA_DIGIT_2].x += -120.0f;
                gHud[HUD_BANANA_SPARKLE].x += -120.0f;
                gHud[HUD_BANANA_STILL].x += -120.0f;
                gHud[HUD_BANANA_CROSS].x += -120.0f;
                gHud[HUD_LAP_WORD].x += 28.0f;
                gHud[HUD_LAP_NUMBER].x += 28.0f;
                gHud[HUD_LAP_SLASH].x += 28.0f;
                gHud[HUD_LAP_TOTAL].x += 28.0f;
                gHud[HUD_FLAG].x += 28.0f;
                break;
            case RACE_BANANAS:
                if (osTvType == 0) {
                    gHud[HUD_CHALLENGE_BANANA].y -= 4.0f;
                }
                if (gHudViews >= 3) {
                    if (set == 0 || set == 2) {
                        shift = 15;
                    } else {
                        shift = -10;
                    }
                } else if (gHudViews == 1) {
                    shift = -10;
                } else {
                    shift = 0;
                }
                gHud[HUD_BANANA_STILL].x += shift;
                gHud[HUD_BANANA].x += shift;
                gHud[HUD_BANANA_DIGIT].x += shift;
                gHud[HUD_BANANA_DIGIT_2].x += shift;
                gHud[HUD_BANANA_SPARKLE].x += shift;
                gHud[HUD_BANANA_CROSS].x += shift;
                break;
        }
        if (challengeGet()) {
            gHud[HUD_LAP_WORD].x += 28.0f;
            gHud[HUD_LAP_NUMBER].x += 28.0f;
            gHud[HUD_LAP_SLASH].x += 28.0f;
            gHud[HUD_LAP_TOTAL].x += 28.0f;
            gHud[HUD_FLAG].x += 28.0f;
        }
        if (osTvType == 0) {
            for (i = 0; i < HUD_ELEMENTS; i++) {
                gHud[i].y *= 1.2;
                gHud[i].x -= 4.0f;
                if ((gHudAssetIds[gHud[i].asset] & HUD_KIND) == HUD_IS_TEXTURE) {
                    gHud[i].y -= 10.0f;
                }
            }
            for (i = HUD_SPEED_MARKS; i < HUD_COIN; i++) {
                gHud[i].y += 10.0f;
            }
        }
        gHud[HUD_BALLOON].scale = 1.0f;
        gHud[HUD_BALLOON_CROSS].asset = 18;
        gHud[HUD_BALLOON_DIGIT].asset = 9;
        gHud[HUD_BALLOON_DIGIT_2].asset = 9;
    }
    if (levelGetType() & RACE_CHALLENGE) {
        gHudShowsMapKept = gHudShowsMap[1];
        gHudShowsMap[1] = 0;
    } else {
        gHudShowsMap[1] = gHudShowsMapKept;
    }
}

/* @implements 0x800A003C us hudFree
   WHAT IT DOES: gives back all the pictures and the sets of elements
   HOW: each picture by its kind
   WAITS: no
   entry: nothing; exit: nothing */
void hudFree(void) {
    s32 i;

    for (i = 0; i < gHudAssetCount; i++) {
        if (gHudAssets[i] != NULL) {
            if ((gHudAssetIds[i] & HUD_KIND) == HUD_IS_TEXTURE) {
                textureFree(gHudAssets[i]);
            } else if (gHudAssetIds[i] & HUD_IS_SPRITE) {
                spriteFree(gHudAssets[i]);
            } else if (gHudAssetIds[i] & HUD_IS_OBJECT) {
                objectFree(gHudAssets[i]);
            } else {
                modelFreeInstance(gHudAssets[i]);
            }
            gHudAssets[i] = NULL;
        }
    }
    memFree(gHudViewSets[0]);
    memFree(gHudAssetIds);
    gHudAssetCount = 0;
    memFree(gHudAssets);
    objectsFlushFreed();
}

/* @implements 0x800A0190 us hudIsInPlace
   WHAT IT DOES: tells whether the displays have come in and the race can be steered
   HOW: gHudInPlace
   WAITS: no
   entry: nothing; exit: 1 when they have */
u8 hudIsInPlace(void) {
    return gHudInPlace;
}

/* @implements 0x800A01A0 us hudDrawView
   WHAT IT DOES: draws the displays of one view: the buttons that change them, how they come in at
                 the start and leave, then those of the kind of race
   HOW: the lists' ends are kept in globals while it runs
   WAITS: no
   entry: the display list, matrices, vertices, the view's racer and the ticks since the last frame;
   exit: the three lists are moved on */
void hudDrawView(Gfx **dlist, Mtx **mtx, Vertex **vertices, Object *obj, s32 updateRate) {
    s32 countdown;
    Racer *racer;

    gHudView = cameraGetActive();
    if (gHudSwapped) {
        obj = racerGetByPlayer(1 - gHudView);
    }
    gHudLevel = levelGetHeader();
    if (obj == NULL && cutsceneGetId() == 10) {
        obj = racerGetByPlayer(0);
    }
    if (obj == NULL || (gHudLevel->hudOff & 2)) {
        return;
    }
    if (gameGetMode() == 1) {
        return;
    }
    gHudDlist = *dlist;
    gHudMtx = *mtx;
    gHudVertices = *vertices;
    gHudTextureCount = 0;
    if (gHudLeaving) {
        gHudSlide += updateRate;
        if (gHudSlide > gHudSlideEnd) {
            gHudSlide = gHudSlideEnd;
        }
    } else {
        gHudSlide -= updateRate;
        if (gHudSlide < 0) {
            gHudSlide = 0;
        }
    }
    if (gHudOff) {
        return;
    }
    racer = obj->data.racer;
    if (gHudSwapped) {
        gHudPlayer = 1 - racer->playerIndex;
    } else {
        gHudPlayer = racer->playerIndex;
    }
    gHud = gHudViewSets[gHudView];
    if (cutsceneGetId() != 10) {
        if (gHudLayout == 0) {
            if ((joypadNew(gHudPlayer) & BUTTON_C_DOWN) && racer->finished == 0
                && (gHudLevel->raceType == 0 || gHudLevel->raceType == 3) && gHudInPlace) {
                gHudShowsTurns = 1 - gHudShowsTurns;
                soundPlay(gHudShowsTurns + 335, NULL);
                if (gHudShowsTurns) {
                    gHudTurnsFlash = 120;
                } else {
                    gHudTurnsFlash = 0;
                }
            }
        } else if ((joypadNew(gHudPlayer) & BUTTON_C_DOWN) && racer->finished == 0
                   && !(gHudLevel->raceType & RACE_CHALLENGE) && gHudInPlace) {
            if (gHudPages[gHudLayout][racer->playerIndex] < 3) {
                gHudPages[gHudLayout][racer->playerIndex]++;
            } else {
                gHudPages[gHudLayout][racer->playerIndex] = 0;
            }
            soundPlay(336 - (gHudPages[gHudLayout][racer->playerIndex] == 0), NULL);
        }
        if ((joypadNew(gHudPlayer) & BUTTON_C_RIGHT) && racer->finished == 0 && gHudInPlace && gHudSlide == 0) {
            gHudShowsMap[gHudLayout] = 1 - gHudShowsMap[gHudLayout];
            if (gHudShowsMap[gHudLayout] == 0) {
                soundPlay(93, NULL);
            } else {
                soundPlay(94, NULL);
            }
        }
    }
    if (gHudStartStage == 0) {
        if ((gHudLevel->raceType & RACE_CHALLENGE) || gHudLevel->raceType == 0 || gHudLevel->raceType == 3
            || gHudLevel->raceType == RACE_BOSS) {
            gHudSounds[0].volume = VOLUME_FULL;
            gHudSounds[1].volume = VOLUME_FULL;
            musicStop();
            musicChannelsReset();
            musicPlay(30);
            soundSetVoiceLimit(12);
        } else {
            levelStartMusic(1.0f);
        }
        gHudStartStage++;
    }
    gDPPipeSync(gHudDlist++);
    rcpResetState(&gHudDlist);
    rcpStartDrawing(&gHudDlist);
    drawAllowFlags(-1);
    drawForbidFlags(2);
    spriteSetMode(0);
    if (cameraInCutscene() == 0 && gHudInPlace == 0 && racer->playerIndex == 0) {
        if (gHudBouncing) {
            gHudBounceX = mathSinf(gHudBounceAngle) * gHudBounceSize * 8.0f;
            gHudBounceAngle += updateRate << 11;
            if (gHudBounceAngle >= 0x8000) {
                gHudBounceAngle -= 0x8000;
                gHudBounceSize = gHudBounceSize / 2;
                if (gHudBounceSize <= 0.125) {
                    gHudInPlace = 1;
                    gHudOffsetX = 0;
                }
            }
        } else {
            if (gHudStartStage == 1) {
                soundPlay(22, NULL);
                gHudStartStage++;
            }
            gHudOffsetX -= updateRate * HUD_SWIFT;
            if (gHudOffsetX < 0) {
                gHudOffsetX = 0;
            }
            if (gHudOffsetX == 0) {
                gHudBouncing = 1;
                soundPlay(23, NULL);
                gHudBounceX = 0;
            }
        }
    }
    gDPSetPrimColor(gHudDlist++, 0, 0, 255, 255, 255, 255);
    hudDrawMagnet(obj);
    cameraDrawFlat(&gHudDlist, &gHudMtx);
    gDPSetEnvColor(gHudDlist++, 255, 255, 255, 0);
    countdown = raceCountdown() >> 1;
    if (raceIsTimeTrial()) {
        hudDrawTimeTrial(countdown, obj, updateRate);
    } else if (cutsceneGetId() == 10) {
        spriteSetFrameDirect(1);
        hudDrawBalloons(racer);
        spriteSetFrameDirect(0);
    } else {
        switch (levelGetType()) {
            case RACE_NORMAL:
            case 3:
                if (challengeGet()) {
                    hudDrawTajRace(countdown, obj, updateRate);
                } else {
                    hudDrawRace(countdown, obj, updateRate);
                }
                break;
            case RACE_BOSS:
                hudDrawBossRace(countdown, obj, updateRate);
                break;
            case RACE_BANANAS:
                hudDrawBananaChallenge(countdown, obj, updateRate);
                break;
            case RACE_BATTLE:
                hudDrawBattle(countdown, obj, updateRate);
                break;
            case RACE_EGGS:
                hudDrawEggChallenge(countdown, obj, updateRate);
                break;
            default:
                hudDrawHub(obj, updateRate);
                break;
        }
    }
    if (racer->finished == 1) {
        spriteSetFrameDirect(1);
        if (raceIsTimeTrial()) {
            hudDrawTrialFinish(racer, updateRate);
        } else if (cameraGetLayout() == 0 && racer->finishPlace == 1
                   && (menuIsTwoPlayerAdventure() == 0 || levelGetType() == RACE_BOSS)) {
            hudDrawWinner(racer, updateRate);
        } else {
            hudDrawFinish(racer, updateRate);
        }
        spriteSetFrameDirect(0);
    }
    gHudLeaving = 0;
    spriteSetMode(1);
    if (gHudTextureCount != 0) {
        gHudTextures[gHudTextureCount].texture = NULL;
        texturesDraw(&gHudDlist, gHudTextures, 0, 0, 255, 255, 255, 255);
    }
    *dlist = gHudDlist;
    *mtx = gHudMtx;
    *vertices = gHudVertices;
    drawAllowFlags(-1);
}

/* @implements 0x800A0B74 us hudStopSounds
   WHAT IT DOES: stops the two held sounds
   HOW: by their handles
   WAITS: no
   entry: nothing; exit: nothing */
void hudStopSounds(void) {
    s32 i;

    for (i = 0; i < 2; i++) {
        if (gHudSounds[i].handle != NULL) {
            soundStop(gHudSounds[i].handle);
            gHudSounds[i].handle = NULL;
            gHudSounds[i].volume = 0;
        }
    }
}

/* @draft 0x800A0BD4 us hudUpdateSounds
   WHAT IT DOES: says what was put off with hudSayLater, turns the held sounds up and down, and after
                 the start gives the music its voices back
   HOW: a sound of volume 0 is stopped
   WAITS: no
   entry: the ticks since the last frame; exit: nothing */
void hudUpdateSounds(s32 updateRate) {
    s32 i;

    if (gHudLaterTime > 0) {
        gHudLaterTime -= updateRate;
        if (gHudLaterTime <= 0) {
            gHudLaterTime = 0;
            if (gHudVoice == NULL) {
                soundPlay(gHudLaterSound, &gHudVoice);
            }
        }
    }
    for (i = 0; i < 2; i++) {
        if (gHudSounds[i].volume != 0) {
            if (gHudSounds[i].handle == NULL) {
                soundPlay(gHudSounds[i].sound, &gHudSounds[i].handle);
            }
            soundSetVolumeOf(gHudSounds[i].sound, gHudSounds[i].handle, gHudSounds[i].volume);
            if (gHudSounds[i].fade > 0) {
                if (VOLUME_FULL - gHudSounds[i].fade * updateRate >= gHudSounds[i].volume) {
                    gHudSounds[i].volume += gHudSounds[i].fade * updateRate;
                } else {
                    gHudSounds[i].fade = 0;
                    gHudSounds[i].volume = VOLUME_FULL;
                }
            } else if (gHudSounds[i].fade < 0) {
                if (-(gHudSounds[i].fade * updateRate) < gHudSounds[i].volume) {
                    gHudSounds[i].volume += gHudSounds[i].fade * updateRate;
                } else {
                    gHudSounds[i].fade = 0;
                    gHudSounds[i].volume = 0;
                }
            }
        } else if (gHudSounds[i].handle != NULL) {
            soundStop(gHudSounds[i].handle);
            gHudSounds[i].handle = NULL;
        }
    }
    if (gHudFinishTune && gHudSounds[0].volume == 0) {
        gHudFinishTune = 0;
        if (gHudViews == 1) {
            soundSetVoiceLimit(8);
        } else if (gHudViews == 2) {
            soundSetVoiceLimit(12);
        } else {
            soundSetVoiceLimit(16);
        }
    }
}
