/* racehudtrial.c: the time trial with its talking stopwatch, the speedometer, the start and the
 * count of bananas.
 */
#include "racehud.h"

#define ASSET_WATCH 20
#define ASSET_WATCH_HAND 34
#define VOICE_GHOST 327                 /* three of them, for a ghost close by */
#define VOICE_LAP 331
#define VOICE_FASTEST_LAP 324
#define WATCH_TURN 1092                 /* a sixtieth of a turn */
#define NEEDLE_REST 25744
#define SPARKLE_FRAMES 6

/* An animation of an object model: 8 bytes */
typedef struct HudAnimation {
    void *data;                 /* 0x00 */
    s32 frames;                 /* 0x04 */
} HudAnimation;

/* @implements 0x800A277C us hudDrawTimeTrial
   WHAT IT DOES: draws the displays of a time trial: the stopwatch, which moves with the music and
                 speaks, its hand, the laps' times and what went wrong with the ghost's file
   HOW: the watch is an object of its own, made here when it is missing. Its poses: 4 nods to the
        beat, 5 the start of a lap, 6 pointing, 7 a mistake; 255 none
   WAITS: no
   entry: the countdown, the racer and the ticks since the last frame; exit: nothing */
void hudDrawTimeTrial(s32 countdown, Object *obj, s32 updateRate) {
    s32 i;
    s32 y;
    s32 minutes;
    s32 seconds;
    s32 hundredths;
    s32 time;
    s32 nod;
    Racer *racer;
    Object *watch;
    ModelInstance *instance;
    ObjectEntry watchEntry;
    ObjectEntry handEntry;
    Object *ghost;
    s32 frames;
    f32 beat;
    f32 dx;
    f32 dy;
    f32 dz;
    s32 level;
    u16 voice;

    racer = obj->data.racer;
    time = 0;
    if (gHudAssets[ASSET_WATCH] == NULL) {
        watchEntry.objectId = gHudAssetIds[ASSET_WATCH] & HUD_NUMBER;
        watchEntry.size = sizeof(ObjectEntry);
        watchEntry.x = 0;
        watchEntry.y = 0;
        watchEntry.z = 0;
        gHudAssets[ASSET_WATCH] = objectSpawn(&watchEntry, 0);
        gHud[HUD_WATCH].yaw = -0x8000;
        if (gHudAssets[ASSET_WATCH] != NULL) {
            ((Object *) gHudAssets[ASSET_WATCH])->animFrame = 0;
        }
    }
    if (gHudAssets[ASSET_WATCH_HAND] == NULL) {
        handEntry.objectId = gHudAssetIds[ASSET_WATCH_HAND] & HUD_NUMBER;
        handEntry.size = sizeof(ObjectEntry);
        handEntry.x = 0;
        handEntry.y = 0;
        handEntry.z = 0;
        gHudAssets[ASSET_WATCH_HAND] = objectSpawn(&handEntry, 0);
        gHud[HUD_WATCH_HAND].yaw = -0x8000;
    }
    watch = gHudAssets[ASSET_WATCH];
    if (watch == NULL) {
        return;
    }
    watch->animationId = gHudWatchPose;
    instance = *watch->models;
    instance->model->animationTicks = updateRate;
    if (gHudWatchPose != 255) {
        if (gHudWatchPose == 4 && (raceCountdown() || musicIsPlaying() == 0)) {
            watch->animFrame = 16;
        } else if (gHudWatchPose == 4) {
            beat = musicBeat();
            nod = (((HudAnimation *) instance->model->animations)[gHudWatchPose].frames - 1) << 4;
            if (beat == -1.0) {
                watch->animFrame = 0;
            } else if (beat > 0.5) {
                beat = beat - 0.5;
                beat = beat * 2.0;
                watch->animFrame = nod - beat * nod;
            } else {
                beat = beat * 2;
                watch->animFrame = nod * beat;
            }
        } else if (gameIsPaused() == 0) {
            if (gHudWatchSpeed < 0) {
                if (watch->animFrame > -(updateRate * gHudWatchSpeed)) {
                    watch->animFrame += updateRate * gHudWatchSpeed;
                } else {
                    watch->animFrame = 1;
                    gHudWatchSpeed = -gHudWatchSpeed;
                }
            } else {
                watch->animFrame += updateRate * gHudWatchSpeed;
                frames = (((HudAnimation *) instance->model->animations)[gHudWatchPose].frames - 1) << 4;
                if (watch->animFrame >= frames) {
                    if (gHudWatchSwings) {
                        gHudWatchSpeed = -gHudWatchSpeed;
                        watch->animFrame = frames - 1;
                    } else {
                        watch->animFrame = 0;
                        if (racer->wrongWayTime == 0 && racer->finished == 0) {
                            hudWatchSetPose(4, 0, 4, 1, 1);
                        }
                    }
                }
            }
        }
        objectAnimate(watch);
    }
    hudDraw(&gHud[HUD_WATCH]);
    for (i = 0; i <= racer->lap && i < 5; i++) {
        time += LAP_OF(racer, i);
    }
    if (osTvType == 0) {
        time = (f32) time * 1.2;
    }
    if (ticksForTv(36000) < time) {
        time = ticksForTv(36000);
    }
    gHud[HUD_WATCH_HAND].roll = time * WATCH_TURN + 32760;
    if (ghostSaveProblem() <= 0) {
        hudDraw(&gHud[HUD_WATCH_HAND]);
    }
    time = (time / 60 + 30) % 60;
    gHud[HUD_WATCH_HAND].roll = time * WATCH_TURN;
    gHud[HUD_WATCH_HAND].y = gHud[HUD_WATCH].y + 28.0f;
    if (ghostSaveProblem() <= 0) {
        hudDraw(&gHud[HUD_WATCH_HAND]);
    }
    instance->modelType = 0;
    spriteSetFrameDirect(1);
    hudDrawTurnSign(racer, updateRate);
    if (racer->finished == 0) {
        y = gHud[HUD_LAP_TIME].y;
        for (i = 0; i < racer->lapShown && i < gHudLevel->laps; i++) {
            raceTimeSplit(LAP_OF(racer, i), &minutes, &seconds, &hundredths);
            gHudColour = gHudLapColours[i];
            hudDrawTime(gHud[HUD_LAP_TIME].x, y, minutes, seconds, hundredths, 1);
            gHudColour = HUD_NO_COLOUR;
            y += 12;
            hudColour(255, 255, 255, 255);
            gHud[HUD_LAP_TIME_NUMBER].frame = i + 1;
            hudDraw(&gHud[HUD_LAP_TIME_NUMBER]);
            hudDraw(&gHud[HUD_LAP_TIME_WORD]);
            gHud[HUD_LAP_TIME_NUMBER].y += 12.0f;
            gHud[HUD_LAP_TIME_WORD].y += 12.0f;
        }
        gHud[HUD_LAP_TIME_NUMBER].y -= i * 12;
        gHud[HUD_LAP_TIME_WORD].y -= i * 12;
        if (racer->eventFlags & 4) {
            if (gHudLapVoiceWait <= 0) {
                hudWatchSetPose(7, 3, 0, 4, 0);
                gHudLapVoiceWait = 60;
                racer->eventFlags &= ~4;
            }
        }
        if (gHudLapVoiceWait > 0) {
            gHudLapVoiceWait -= updateRate;
            if (gHudLapVoiceWait < 0) {
                gHudLapVoiceWait = 0;
            }
        }
        if (gHudLapVoiceWait == 0 && racer->finished == 0) {
            gHudLapVoiceWait = -100;
            if (gHudVoice == NULL) {
                voice = randomRange(0, gHudLapVoices + 2) + VOICE_LAP;
                while (voice == gHudLastVoice) {
                    voice = randomRange(0, gHudLapVoices + 2) + VOICE_LAP;
                }
                gHudLastVoice = voice;
                soundPlay(voice, &gHudVoice);
                gHudLapVoices = 1;
            }
        }
    }
    if (racer->lap > 0 && racer->lap < gHudLevel->laps && LAP_OF(racer, racer->lap) < 20
        && gHudVoice == NULL && racer->vehicle < 3) {
        gHudState = gameStateGet();
        level = levelGetId();
        if (LAP_OF(racer, racer->lap - 1) < gHudState->recordsB[racer->vehicle][level]) {
            time = LAP_OF(racer, racer->lap - 1);
            for (i = 0; i < racer->lap - 1; i++) {
                if (LAP_OF(racer, i) <= time) {
                    time = 0;
                }
            }
            if (time) {
                soundPlay(VOICE_FASTEST_LAP, &gHudVoice);
            }
        }
    }
    if (ghostFits()) {
        ghost = ghostGetObject();
        if (ghost != NULL && raceCountdown() == 0 && racer->finished == 0) {
            dx = ghost->trans.x - obj->trans.x;
            dy = ghost->trans.y - obj->trans.y;
            dz = ghost->trans.z - obj->trans.z;
            if (sqrtf(dx * dx + dy * dy + dz * dz) < 600.0f && gHudVoice == NULL && gHudGhostVoiceWait == 0) {
                voice = randomRange(0, 2) + VOICE_GHOST;
                while (voice == gHudLastVoice) {
                    voice = randomRange(0, 2) + VOICE_GHOST;
                }
                gHudLastVoice = voice;
                soundPlay(voice, &gHudVoice);
                gHudGhostVoiceWait = randomRange(120, 1200);
            }
            gHudGhostVoiceWait -= updateRate;
            if (gHudGhostVoiceWait < 0) {
                gHudGhostVoiceWait = 0;
            }
        }
    }
    if (LAP_OF(racer, racer->lap) < 30 && racer->lap != 0) {
        hudWatchSetPose(5, 1, 2, 2, 0);
    } else if (racer->boostTime > 0) {
        hudWatchSetPose(6, 2, 3, 2, 0);
    } else if (racer->wrongWayTime > 120) {
        hudWatchSetPose(6, 3, 1, 4, 0);
    }
    hudDrawLaps(racer, updateRate);
    hudDrawRaceTime(racer, updateRate);
    hudDrawBananas(racer, updateRate);
    hudDrawWrongWay(racer, updateRate);
    hudDrawStart(countdown, updateRate);
    hudDrawSpeed(obj, updateRate);
    if (ghostSaveProblem() > 0) {
        char *line1;
        char *line2;
        char *line3;

        switch (ghostSaveProblem()) {
            case 1:
                line1 = "CAN'T";
                line2 = "SAVE";
                line3 = "GHOST";
                break;
            case 2:
                line1 = " CONTROLLER";
                line2 = "PAK";
                line3 = "FULL";
                break;
            case 3:
                line1 = " CONTROLLER";
                line2 = "PAK";
                line3 = "DAMAGED";
                break;
        }
        fontSetTight(1);
        fontSelect(0);
        fontSetColour(0, 0, 0, 255, 255);
        fontDrawAt(&gHudDlist, gHudPakX + gHudOffsetX + gHudBounceX + 1, gHudPakY + 1, line1, 12);
        fontDrawAt(&gHudDlist, gHudPakX + gHudOffsetX + gHudBounceX + 1, gHudPakY + 15, line2, 12);
        fontDrawAt(&gHudDlist, gHudPakX + gHudOffsetX + gHudBounceX + 1, gHudPakY + 29, line3, 12);
        fontSetColour(gHudPakColour->r, gHudPakColour->g, gHudPakColour->b, 128, gHudPakColour->a);
        fontDrawAt(&gHudDlist, gHudPakX + gHudOffsetX + gHudBounceX, gHudPakY, line1, 12);
        fontDrawAt(&gHudDlist, gHudPakX + gHudOffsetX + gHudBounceX, gHudPakY + 14, line2, 12);
        fontDrawAt(&gHudDlist, gHudPakX + gHudOffsetX + gHudBounceX, gHudPakY + 28, line3, 12);
        colourCycleUpdate(gHudPakColour, updateRate);
        fontSetTight(0);
    }
    spriteSetFrameDirect(0);
}

/* @implements 0x800A36CC us hudWatchSetPose
   WHAT IT DOES: gives the stopwatch another face and another movement
   HOW: the face is a texture of its model: the batches that show the present ones are changed; face
        4 is animated, which its batches' flags and the model must say
   WAITS: no
   entry: the face, the texture beside it, the animation, its speed and whether it plays back and
   forth; exit: nothing */
void hudWatchSetPose(u8 face, u8 nextFace, u8 pose, u8 speed, u8 swings) {
    Object *watch;
    ModelInstance *instance;
    TriangleBatch *batch;
    s32 i;

    if (raceIsTimeTrial()) {
        watch = gHudAssets[ASSET_WATCH];
        if (watch != NULL) {
            instance = *watch->models;
            for (i = 0; i < instance->model->numberOfBatches; i++) {
                batch = &((TriangleBatch *) instance->model->batches)[i];
                if (batch->textureIndex == gHudWatchFace) {
                    batch->textureIndex = face;
                    if (face == 4) {
                        ((TriangleBatch *) instance->model->batches)[i].flags |= 0x810000;
                        instance->model->animatedBatches = 1;
                    } else {
                        ((TriangleBatch *) instance->model->batches)[i].flags &= ~0x810000;
                        instance->model->animatedBatches = 0;
                    }
                } else if (batch->textureIndex == gHudWatchNextFace) {
                    batch->textureIndex = nextFace;
                }
            }
            gHudWatchFace = face;
            gHudWatchNextFace = nextFace;
            gHudWatchPose = pose;
            gHudWatchSpeed = speed;
            gHudWatchSwings = swings;
        }
    }
}

/* @implements 0x800A3870 us hudRestNeedle
   WHAT IT DOES: puts the speedometer's needle back to nothing
   HOW: at once
   WAITS: no
   entry: nothing; exit: nothing */
void hudRestNeedle(void) {
    gHud[HUD_SPEED_NEEDLE].roll = NEEDLE_REST;
}

/* @implements 0x800A3884 us hudDrawSpeed
   WHAT IT DOES: draws the speedometer of a player alone, unless he chose the map
   HOW: the needle follows the speed, half the way each frame when rising and an eighth when falling
   WAITS: no
   entry: the racer and the ticks since the last frame, not used; exit: nothing */
void hudDrawSpeed(Object *obj, s32 updateRate) {
    f32 speed;
    Racer *racer;
    s32 opacity;

    if (gHudViews == 1 && cameraInCutscene() == 0) {
        racer = obj->data.racer;
        if (racer->finished == 0) {
            if (racer->vehicle == 2) {
                speed = sqrtf(obj->velX * obj->velX + obj->velY * obj->velY + obj->velZ * obj->velZ);
            } else {
                speed = sqrtf(obj->velX * obj->velX + obj->velZ * obj->velZ);
            }
            if (gHudTopSpeed < speed) {
                gHudTopSpeed = speed;
            }
            speed = speed * 4.0f;
            if (racer->slideSide) {
                speed += 7.0f;
            }
            if (speed > 100.0f) {
                speed = 100.0f;
            }
            if (racer->forwardSpeed > 0.0f) {
                speed = 0.0f;
            }
            speed = 100.0f - speed;
            speed = speed * 300.0f;
            if (speed > 25744.0f) {
                speed = 25744.0f;
            }
            if (gameIsPaused() == 0) {
                if (speed < gHud[HUD_SPEED_NEEDLE].roll) {
                    gHud[HUD_SPEED_NEEDLE].roll += (speed - gHud[HUD_SPEED_NEEDLE].roll) / 2;
                } else {
                    gHud[HUD_SPEED_NEEDLE].roll += (speed - gHud[HUD_SPEED_NEEDLE].roll) / 8;
                }
            }
            if (gHudShowsMap[gHudLayout] == 0) {
                if (gHudLeave & HUD_LEAVE_FADE) {
                    opacity = 255.0f - gHudSlide * 255.0f / gHudSlideEnd;
                } else {
                    opacity = 255;
                }
                hudDraw(&gHud[HUD_SPEED_DIAL]);
                drawReset(&gHudDlist);
                spriteSetMode(1);
                hudColour(255, 255, 255, opacity);
                hudDraw(&gHud[HUD_SPEED_NEEDLE]);
                spriteSetMode(0);
                hudDraw(&gHud[HUD_SPEED_MARKS]);
                hudDraw(&gHud[HUD_SPEED_MARKS + 1]);
                hudDraw(&gHud[HUD_SPEED_MARKS + 2]);
                hudDraw(&gHud[HUD_SPEED_MARKS + 3]);
                hudDraw(&gHud[HUD_SPEED_MARKS + 4]);
                hudDraw(&gHud[HUD_SPEED_MARKS + 5]);
            }
        }
    }
}

/* @implements 0x800A3CE4 us hudDrawStart
   WHAT IT DOES: draws the words before the start and at it, with their sounds, and now and then lets a
                 racer say something while all wait
   HOW: gHudStartStage goes on by one with each sound, so each is heard once for all views; the GO of
        a view stays for a second and then goes off to the left
   WAITS: no
   entry: the countdown and the ticks since the last frame; exit: nothing */
void hudDrawStart(s32 countdown, s32 updateRate) {
    if (gameIsPaused()) {
        return;
    }
    if (countdown == 0 && gHudSounds[0].player == -1) {
        gHudSounds[0].fade = -1;
        gHudSounds[1].fade = -1;
    }
    if (gHudLayout == 1) {
        spriteSetMode(1);
    }
    if (countdown > 0) {
        if (gHudInPlace) {
            hudColour(255, 255, 255, countdown * 255 / 40);
            hudDraw(&gHud[HUD_GET_READY]);
            hudColour(255, 255, 255, 255);
            if (gHudStartStage == 2) {
                soundPlay(24, &gHudVoice);
                gHudStartStage++;
            }
        }
        if (gHudStartLine == NULL && bossRaceGet() == 0) {
            f32 pitch;
            s32 volume;
            Object **racers;
            Object *speaker;
            Racer *racer;
            s32 count;

            racers = racersGet(&count);
            speaker = racers[randomRange(1, count) - 1];
            racer = speaker->data.racer;
            if (racer->vehicle == 0 && randomRange(0, 100) >= 96) {
                pitch = 1.25 - randomRange(0, 7) * 0.5 / 7.0;
                volume = randomRange(0, 7) * 63 / 7 + 24;
                soundPointPlayWide(76, speaker->trans.x, speaker->trans.y, speaker->trans.z, 4,
                              volume, pitch * 100.0f, &gHudStartLine);
            }
        }
    } else if (gHud[HUD_GO].x > -200.0f) {
        hudColour(255, 255, 255, 160);
        hudDraw(&gHud[HUD_GO]);
        hudColour(255, 255, 255, 255);
        gHud[HUD_GO].u.b[gHudView] += updateRate;
        if (gHud[HUD_GO].u.b[gHudView] >= 60) {
            if (gHudStartStage == 4) {
                if (cameraGetLayout() >= 2) {
                    musicPlay(0);
                } else {
                    levelStartMusic(1.0f);
                }
                soundPlay(22, NULL);
                gHudStartStage++;
            }
            gHud[HUD_GO].x -= updateRate * 8;
        }
        if (gHudStartStage == 3) {
            soundPlay(25, &gHudVoice);
            if (courseGhostGetLevel() != NULL && courseGhostWasBeaten() == 0) {
                hudSayLater(587, 1.7f, 0);
                textboxShowLater(82, 1.7f);
            }
            gHudFinishTune = 1;
            gHudStartStage++;
        }
    }
    spriteSetMode(0);
}

/* @implements 0x800A4154 us hudDrawBananas
   WHAT IT DOES: draws the bananas the racer holds: one that turns when another is picked up, and sparkles,
                 a cross and the number
   HOW: in a split screen only on the page the player chose, and not in the first three seconds of a
        lap, when the lap time stands there
   WAITS: no
   entry: the racer and the ticks since the last frame; exit: nothing */
void hudDrawBananas(Racer *racer, s32 updateRate) {
    s32 count;
    s32 tens;
    s32 units;
    u8 frame;

    if (racer->playerIndex == -1
        || ((gHudLayout <= 0 || gHudPages[gHudLayout][racer->playerIndex] == HUD_PAGE_BANANAS
             || gHudLevel->raceType == RACE_BANANAS || gHudLevel->raceType == RACE_BATTLE)
            && racer->finished == 0
            && (gHudLayout <= 0 || racer->lap <= 0 || LAP_OF(racer, racer->lap) >= 180
                || (gHudLevel->raceType & RACE_CHALLENGE)))) {
        hudDraw(&gHud[HUD_BANANA_CROSS]);
        count = racer->bananas;
        frame = gHud[HUD_BANANA].frame;
        if (gHud[HUD_BANANA].u.banana.pulse == 0 && racer->bananas != gHud[HUD_BANANA].u.banana.shown) {
            gHud[HUD_BANANA].u.banana.pulse = 2;
            gHud[HUD_BANANA].u.banana.shown = racer->bananas;
        } else if (gHud[HUD_BANANA].u.banana.pulse) {
            gHud[HUD_BANANA_SPARKLE].scale = 2.0f;
            frame += updateRate * HUD_SWIFT;
            if (frame < (gHud[HUD_BANANA].frame & 0xFF)) {
                gHud[HUD_BANANA].u.banana.pulse--;
                if (gHud[HUD_BANANA].u.banana.pulse == 0) {
                    gHud[HUD_BANANA_SPARKLE].u.step.timer = 1;
                    gHud[HUD_BANANA_SPARKLE].u.step.stage = SPARKLE_FRAMES;
                    frame = 0;
                    gHud[HUD_BANANA_SPARKLE].frame = 1;
                }
            }
        }
        if (frame == 0) {
            spriteSetMode(1);
            cameraSetFlatAspect(1);
            hudDraw(&gHud[HUD_BANANA_STILL]);
            cameraSetFlatAspect(0);
            spriteSetMode(0);
            gHud[HUD_BANANA].frame = frame;
            if (gHud[HUD_BANANA_SPARKLE].u.step.timer) {
                gHud[HUD_BANANA_SPARKLE].u.step.stage -= updateRate;
                if (gHud[HUD_BANANA_SPARKLE].u.step.stage < 0) {
                    gHud[HUD_BANANA_SPARKLE].u.step.stage = SPARKLE_FRAMES;
                    if (gHud[HUD_BANANA_SPARKLE].frame == SPARKLE_FRAMES) {
                        gHud[HUD_BANANA_SPARKLE].frame = 0;
                        gHud[HUD_BANANA_SPARKLE].u.step.timer--;
                    } else {
                        gHud[HUD_BANANA_SPARKLE].frame++;
                    }
                }
                cameraSetFlatAspect(1);
                hudDraw(&gHud[HUD_BANANA_SPARKLE]);
                cameraSetFlatAspect(0);
            }
        } else {
            gHud[HUD_BANANA].frame = frame + 128;
            spriteSetFrameDirect(0);
            spriteSetMode(1);
            cameraSetFlatAspect(1);
            hudDraw(&gHud[HUD_BANANA]);
            spriteSetMode(0);
            cameraSetFlatAspect(0);
            spriteSetFrameDirect(1);
            gHud[HUD_BANANA].frame -= 128;
        }
        if (count / 10) {
            gHud[HUD_BANANA_DIGIT].frame = count / 10;
            gHud[HUD_BANANA_DIGIT_2].frame = count % 10;
            hudDraw(&gHud[HUD_BANANA_DIGIT_2]);
        } else {
            gHud[HUD_BANANA_DIGIT].frame = count % 10;
        }
        hudDraw(&gHud[HUD_BANANA_DIGIT]);
        hudColour(255, 255, 255, 255);
    }
}

/* @implements 0x800A45F0 us hudDrawChallengeBananas
   WHAT IT DOES: draws a racer's face and above it ten bananas, grey those it has not brought home
   HOW: each three pixels above the last
   WAITS: no
   entry: the racer; exit: nothing */
void hudDrawChallengeBananas(Racer *racer) {
    s32 i;
    s32 y;

    y = gHud[HUD_CHALLENGE_BANANA].y;
    if (gHudViews < 3 || (gHudViews == 3 && racer->playerIndex == -1)) {
        gHud[HUD_PORTRAIT].asset = racer->characterId + ASSET_PORTRAITS;
        gHudStretch = 1;
        hudDraw(&gHud[HUD_PORTRAIT]);
        gHudStretch = 0;
    }
    for (i = 0; i < 10; i++) {
        if (i >= racer->lap) {
            gHudColour = HUD_GREY;
        }
        gHudStretch = 1;
        hudDraw(&gHud[HUD_CHALLENGE_BANANA]);
        gHudStretch = 0;
        gHud[HUD_CHALLENGE_BANANA].y -= 3.0f;
    }
    gHud[HUD_CHALLENGE_BANANA].y = y;
    gHudColour = HUD_NO_COLOUR;
    gHudStretch = 0;
}
