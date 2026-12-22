/* racehudfinish.c: the coins, the position, the laps with the words that slide in for them, the
 * warning of the wrong way, and what is shown when a racer has finished.
 */
#include "racehud.h"

#define HUD_SEE_THROUGH 160
#define VOICE_COINS 327
#define VOICE_FINAL_LAP 257
#define VOICE_LAP_TWO 256
#define VOICE_WINNER 258
#define SOUND_SLIDE 22
#define FINISH_WAIT 120
#define SLIDE_OUT 200.0f
#define FINISH_WORD 8                   /* the word beside a time, after its eight signs (hudDrawTime) */

/* @implements 0x800A47A0 us hudDrawCoins
   WHAT IT DOES: draws the eight silver coins above each other, grey those not found, and says so when
                 all are
   HOW: half a second after the last one
   WAITS: no
   entry: the racer and the ticks passed; exit: nothing */
void hudDrawCoins(Racer *racer, s32 updateRate) {
    s32 i;
    s32 y;

    hudAnchor(gHudView, HUD_LEFT, HUD_BOTTOM);
    gHud[HUD_COIN].y = (s32) gHud[HUD_COIN].y;
    y = gHud[HUD_COIN].y;
    for (i = 0; i < 8; i++) {
        if (i >= racer->silverCoins) {
            gHudColour = HUD_GREY;
        }
        hudDrawNumber(&gHud[HUD_COIN], i);
        gHud[HUD_COIN].y -= gHud[HUD_COIN].u.step.count;
    }
    if (racer->silverCoins == 8) {
        if (gHud[HUD_COIN].u.step.timer < 30) {
            gHud[HUD_COIN].u.step.timer += updateRate;
        }
        if (gHud[HUD_COIN].u.step.stage == 0 && gHud[HUD_COIN].u.step.timer >= 30) {
            gHud[HUD_COIN].u.step.stage = 1;
            if (gHudVoice == NULL) {
                soundPlay(VOICE_COINS, &gHudVoice);
            }
        }
    }
    gHud[HUD_COIN].y = y;
    gHudColour = HUD_NO_COLOUR;
}

/* @implements 0x800A497C us hudDrawWinner
   WHAT IT DOES: slides the two halves of the winner's sign together, holds them and lets them go on
   HOW: stage 0 starts the tune, 1 brings them in, 2 takes them off, 3 is the end
   WAITS: no
   entry: the racer and the ticks passed; exit: nothing */
void hudDrawWinner(Racer *racer, s32 updateRate) {
    HudElement *left;
    HudElement *right;
    s8 shown;
    f32 move;
    f32 further;

    shown = 0;
    left = &gHud[HUD_WINNER_LEFT];
    right = &gHud[HUD_WINNER_RIGHT];
    switch (left->u.step.stage) {
        case 0:
            musicSetVoiceLimit(24);
            musicPlay(25);
            soundPlay(SOUND_SLIDE, NULL);
            soundPlay(VOICE_WINNER, &gHudVoice);
            gHudSounds[0].volume = 127;
            gHudSounds[0].fade = 0;
            gHudSounds[0].player = racer->playerIndex;
            left->u.step.stage = 1;
            break;
        case 1:
            move = updateRate * HUD_SWIFT;
            left->x += move;
            if (left->x > -23.0f) {
                left->x = -23.0f;
            }
            right->x -= move;
            if (right->x < 22.0f) {
                right->x = 22.0f;
            }
            shown = 1;
            if (right->x == 22.0f) {
                left->u.step.timer += updateRate;
                if (left->u.step.timer >= FINISH_WAIT) {
                    left->u.step.timer = -FINISH_WAIT;
                    left->u.step.count++;
                }
                if (left->u.step.count == 2) {
                    left->u.step.stage = 2;
                    soundPlay(SOUND_SLIDE, NULL);
                    if (racer->playerIndex == gHudSounds[0].player) {
                        gHudSounds[0].fade = -1;
                    }
                }
            }
            break;
        case 2:
            move = updateRate * HUD_SWIFT;
            left->x += move;
            right->x += move;
            shown = 1;
            if (left->x > SLIDE_OUT) {
                left->u.step.stage = 3;
            }
            break;
        case 3:
            left->u.step.stage = 3;
            break;
    }
    if (shown) {
        hudColour(255, 255, 255, 210);
        hudAnchor(gHudView, HUD_CENTRE, HUD_MIDDLE);
        if (left->u.step.stage == 1) {
            hudDrawSliding(left, -23.0f);
            hudDrawSliding(right, 22.0f);
        } else {
            /* they leave as one */
            further = hudSlideOut(left->x, -23.0f);
            hudDrawMoved(left, further);
            hudDrawMoved(right, further);
        }
        hudColour(255, 255, 255, 255);
    }
}

/* @implements 0x800A4C34 us hudNothing
   WHAT IT DOES: nothing (unreached)
   HOW: an empty body
   WAITS: no
   entry: three values, not used; exit: nothing */
void hudNothing(s32 a, s32 b, s32 c) {
}

/* @implements 0x800A4C44 us hudDrawPosition
   WHAT IT DOES: draws the racer's position, turning the number over when it changes
   HOW: u.step of the number: the stage says it turns, the timer runs from -127 to 127 and is the angle;
        before the start the place on the grid is shown
   WAITS: no
   entry: the racer and the ticks passed; exit: nothing */
void hudDrawPosition(Racer *racer, s32 updateRate) {
    s32 position;
    f32 x;
    f32 turn;
    GameState *state;
    s32 suffix;

    if (racer->finished != 0) {
        return;
    }
    hudAnchor(gHudView, HUD_OUTER, HUD_TOP);
    position = racer->place;
    if (raceCountdown()) {
        if (levelGetType() == RACE_BOSS || challengeGet()) {
            position = 2;
        } else {
            state = gameStateGet();
            position = state->racers[gHudPlayer].startPosition;
            gHud[HUD_POSITION].frame = position;
            position++;
        }
    }
    if (gHudLayout < 2) {
        if (position < 4) {
            gHud[HUD_POSITION_SUFFIX].frame = position - 1;
        } else {
            gHud[HUD_POSITION_SUFFIX].frame = 3;
        }
        hudDraw(&gHud[HUD_POSITION_SUFFIX]);
    }
    turn = gHud[HUD_POSITION].u.step.timer + 129;
    turn = turn * 128.0f;
    turn = mathSinf((s32) turn);
    gHud[HUD_POSITION].scale = gHud[HUD_POSITION].u.step.count / 127.0f + (1.0 + 0.5 * turn);
    x = gHud[HUD_POSITION].x;
    gHud[HUD_POSITION].x -= 24.0f * gHud[HUD_POSITION].scale;
    hudDraw(&gHud[HUD_POSITION]);
    gHud[HUD_POSITION].x = x;
    if (gHud[HUD_POSITION].u.step.stage) {
        if (gHud[HUD_POSITION].u.step.timer < 127 - updateRate * 16) {
            gHud[HUD_POSITION].u.step.timer += updateRate * 16;
        } else {
            gHud[HUD_POSITION].u.step.timer = 127;
        }
    }
    if (position - 1 != gHud[HUD_POSITION].frame) {
        if (gHud[HUD_POSITION].u.step.stage && gHud[HUD_POSITION].u.step.timer > 0) {
            gHud[HUD_POSITION].u.step.timer = -gHud[HUD_POSITION].u.step.timer;
        } else {
            gHud[HUD_POSITION].u.step.timer = -127;
            gHud[HUD_POSITION].u.step.stage = 1;
        }
    }
    gHud[HUD_POSITION].frame = position - 1;
    if (gHud[HUD_POSITION].u.step.stage && gHud[HUD_POSITION].u.step.timer == 127) {
        gHud[HUD_POSITION].u.step.stage = 0;
    }
}

/* @implements 0x800A4F50 us hudDrawLaps
   WHAT IT DOES: draws the lap and how many there are, a flag that waves in the last one, and the words
                 that slide in from both sides when lap two or the last begins
   HOW: slide.on of HUD_LAP: 2 LAP TWO, 3 FINAL LAP, 0 none; they go off again after a second of the
        lap. In a split screen the numbers are on a page of their own
   WAITS: no
   entry: the racer and the ticks passed; exit: nothing */
void hudDrawLaps(Racer *racer, s32 updateRate) {
    s32 move;

    if (racer->finished == 0
        && (gHudLayout <= 0 || racer->lap <= 0 || LAP_OF(racer, racer->lap) >= 180)
        && (gHudLayout <= 0 || gHudPages[gHudLayout][racer->playerIndex] == HUD_PAGE_LAPS)) {
        hudAnchor(gHudView, gHudLayout == 0 ? HUD_LEFT : HUD_RIGHT_OR_CENTRE, HUD_TOP);
        if (racer->lapShown + 1 == gHudLevel->laps && gHudLayout < 2) {
            gHud[HUD_FLAG].u.step.stage += updateRate;
            if (gHud[HUD_FLAG].u.step.stage >= 7) {
                gHud[HUD_FLAG].frame++;
                gHud[HUD_FLAG].u.step.stage -= 6;
                if (gHud[HUD_FLAG].frame >= 5) {
                    gHud[HUD_FLAG].frame = 0;
                }
            }
            hudDraw(&gHud[HUD_FLAG]);
        }
        hudDraw(&gHud[HUD_LAP_WORD]);
        if (gHudLevel->laps - 1 <= racer->lapShown) {
            gHud[HUD_LAP_NUMBER].frame = gHudLevel->laps;
        } else {
            gHud[HUD_LAP_NUMBER].frame = racer->lapShown + 1;
        }
        gHud[HUD_LAP_TOTAL].frame = gHudLevel->laps;
        hudDraw(&gHud[HUD_LAP_NUMBER]);
        hudDraw(&gHud[HUD_LAP_SLASH]);
        hudDraw(&gHud[HUD_LAP_TOTAL]);
    }
    hudAnchor(gHudView, HUD_CENTRE, HUD_MIDDLE);
    if (gHudLayout == 1) {
        spriteSetMode(1);
    }
    if (gameIsPaused() == 0) {
        if (LAP_OF(racer, racer->lap) < 30 && gHud[HUD_LAP].u.slide.on == 0 && racer->finished == 0) {
            if (racer->lap == 1 && gHudLevel->laps >= 3) {
                gHud[HUD_LAP].u.slide.on = 2;
                gHud[HUD_LAP].u.slide.direction = 1;
                gHud[HUD_LAP].u.slide.arrived = 0;
                soundPlay(SOUND_SLIDE, NULL);
                switch (gHudLayout) {
                    case 0:
                        gHud[HUD_LAP].u.slide.target = -21;
                        gHud[HUD_LAP_TWO].u.slide.target = 32;
                        gHud[HUD_LAP].x = -200.0f;
                        gHud[HUD_LAP_TWO].x = 211.0f;
                        break;
                    case 1:
                        gHud[HUD_LAP].u.slide.target = -16;
                        gHud[HUD_LAP_TWO].u.slide.target = 27;
                        gHud[HUD_LAP].x = -200.0f;
                        gHud[HUD_LAP_TWO].x = 211.0f;
                        break;
                    default:
                        if (racer->playerIndex != 0 && racer->playerIndex != 2) {
                            gHud[HUD_LAP].u.slide.target = 60;
                            gHud[HUD_LAP_TWO].u.slide.target = 91;
                            gHud[HUD_LAP].x = -70.0f;
                            gHud[HUD_LAP_TWO].x = 221.0f;
                        } else {
                            gHud[HUD_LAP].u.slide.target = -90;
                            gHud[HUD_LAP_TWO].u.slide.target = -59;
                            gHud[HUD_LAP].x = -220.0f;
                            gHud[HUD_LAP_TWO].x = 71.0f;
                        }
                        break;
                }
            } else if (racer->lap + 1 == gHudLevel->laps && racer->lap != 0) {
                gHud[HUD_LAP].u.slide.on = 3;
                gHud[HUD_LAP].u.slide.direction = -1;
                gHud[HUD_LAP].u.slide.arrived = 0;
                soundPlay(SOUND_SLIDE, NULL);
                switch (gHudLayout) {
                    case 0:
                        gHud[HUD_LAP].u.slide.target = 51;
                        gHud[HUD_FINAL].u.slide.target = -41;
                        gHud[HUD_LAP].x = 210.0f;
                        gHud[HUD_FINAL].x = -200.0f;
                        break;
                    case 1:
                        gHud[HUD_LAP].u.slide.target = 41;
                        gHud[HUD_FINAL].u.slide.target = -31;
                        gHud[HUD_LAP].x = 210.0f;
                        gHud[HUD_FINAL].x = -200.0f;
                        break;
                    default:
                        if (racer->playerIndex != 0 && racer->playerIndex != 2) {
                            gHud[HUD_LAP].u.slide.target = 100;
                            gHud[HUD_FINAL].u.slide.target = 50;
                            gHud[HUD_LAP].x = 100.0f;
                            gHud[HUD_FINAL].x = -50.0f;
                        } else {
                            gHud[HUD_LAP].u.slide.target = -50;
                            gHud[HUD_FINAL].u.slide.target = -100;
                            gHud[HUD_LAP].x = 50.0f;
                            gHud[HUD_FINAL].x = -200.0f;
                        }
                        break;
                }
            }
        }
        if (gHud[HUD_LAP].u.slide.on) {
            if (gHud[HUD_LAP].u.slide.on == 2) {
                if (gHud[HUD_LAP].u.slide.direction == 1) {
                    move = updateRate * HUD_SWIFT;
                    if (gHud[HUD_LAP].x < gHud[HUD_LAP].u.slide.target - move) {
                        gHud[HUD_LAP].x += move;
                    } else {
                        gHud[HUD_LAP].x = gHud[HUD_LAP].u.slide.target;
                    }
                    if (gHud[HUD_LAP_TWO].x > gHud[HUD_LAP_TWO].u.slide.target + move) {
                        gHud[HUD_LAP_TWO].x -= move;
                    } else {
                        gHud[HUD_LAP_TWO].x = gHud[HUD_LAP_TWO].u.slide.target;
                    }
                    if (LAP_OF(racer, racer->lap) >= 60) {
                        gHud[HUD_LAP].u.slide.direction = -1;
                        soundPlay(SOUND_SLIDE, NULL);
                    }
                    if (gHud[HUD_LAP].x == gHud[HUD_LAP].u.slide.target
                        && gHud[HUD_LAP_TWO].x == gHud[HUD_LAP_TWO].u.slide.target
                        && gHud[HUD_LAP].u.slide.arrived == 0) {
                        if (gHudVoice == NULL) {
                            soundPlay(VOICE_LAP_TWO, &gHudVoice);
                        }
                        gHud[HUD_LAP].u.slide.arrived = 1;
                    }
                } else if (gHud[HUD_LAP].u.slide.direction == -1) {
                    gHud[HUD_LAP].x -= updateRate * HUD_SWIFT;
                    gHud[HUD_LAP_TWO].x += updateRate * HUD_SWIFT;
                    if (gHud[HUD_LAP].x < -SLIDE_OUT) {
                        gHud[HUD_LAP].u.slide.on = 0;
                    }
                }
                hudColour(255, 255, 255, HUD_SEE_THROUGH);
                hudDrawSliding(&gHud[HUD_LAP_TWO], gHud[HUD_LAP_TWO].u.slide.target);
                hudDrawSliding(&gHud[HUD_LAP], gHud[HUD_LAP].u.slide.target);
                hudColour(255, 255, 255, 255);
            } else if (gHud[HUD_LAP].u.slide.on == 3) {
                if (gHud[HUD_LAP].u.slide.direction == -1) {
                    move = updateRate * HUD_SWIFT;
                    if (gHud[HUD_LAP].x > gHud[HUD_LAP].u.slide.target + move) {
                        gHud[HUD_LAP].x -= move;
                    } else {
                        gHud[HUD_LAP].x = gHud[HUD_LAP].u.slide.target;
                    }
                    if (gHud[HUD_FINAL].x < gHud[HUD_FINAL].u.slide.target - move) {
                        gHud[HUD_FINAL].x += move;
                    } else {
                        gHud[HUD_FINAL].x = gHud[HUD_FINAL].u.slide.target;
                    }
                    if (LAP_OF(racer, racer->lap) >= 60) {
                        gHud[HUD_LAP].u.slide.direction = 1;
                        soundPlay(SOUND_SLIDE, NULL);
                    }
                    if (gHud[HUD_LAP].x == gHud[HUD_LAP].u.slide.target
                        && gHud[HUD_FINAL].x == gHud[HUD_FINAL].u.slide.target
                        && gHud[HUD_LAP].u.slide.arrived == 0) {
                        if (gHudVoice == NULL) {
                            soundPlay(VOICE_FINAL_LAP, &gHudVoice);
                        }
                        gHud[HUD_LAP].u.slide.arrived = 1;
                    }
                } else if (gHud[HUD_LAP].u.slide.direction == 1) {
                    gHud[HUD_LAP].x += updateRate * HUD_SWIFT;
                    gHud[HUD_FINAL].x -= updateRate * HUD_SWIFT;
                    if (gHud[HUD_LAP].x > SLIDE_OUT) {
                        gHud[HUD_LAP].u.slide.on = 0;
                    }
                }
                hudColour(255, 255, 255, HUD_SEE_THROUGH);
                hudDrawSliding(&gHud[HUD_FINAL], gHud[HUD_FINAL].u.slide.target);
                hudDrawSliding(&gHud[HUD_LAP], gHud[HUD_LAP].u.slide.target);
                hudColour(255, 255, 255, 255);
            }
        }
    }
    spriteSetMode(0);
}

/* @implements 0x800A5A64 us hudDrawWrongWay
   WHAT IT DOES: slides the words WRONG WAY in when the racer has gone the wrong way for two seconds
                 (wrongWayTime), and now and then has it said
   HOW: one saying is always followed by the other or by the same, ten seconds apart
   WAITS: no
   entry: the racer and the ticks passed; exit: nothing */
void hudDrawWrongWay(Racer *racer, s32 updateRate) {
    f32 move;

    hudAnchor(gHudView, HUD_CENTRE, HUD_MIDDLE);
    if (gHudLayout == 1) {
        spriteSetMode(1);
    }
    if (racer->wrongWayTime > 120
        && (gHudLayout != 0 || gHud[HUD_WRONG].x == gHud[HUD_WRONG].u.slide.target)
        && gameIsPaused() == 0) {
        if ((gHudWrongWaySaid || gHudWrongWayWait == 0) && gHudVoice == NULL) {
            if (gHudWrongWaySaid || randomRange(1, 10) >= 8) {
                gHudWrongWaySaid = 0;
                soundPlay(102, &gHudVoice);
                gHudWrongWayWait = randomRange(1, 480) + 120;
            } else {
                gHudWrongWaySaid = 1;
                soundPlay(103, &gHudVoice);
            }
        }
        gHudWrongWayWait -= updateRate;
        if (gHudWrongWayWait < 0) {
            gHudWrongWayWait = 0;
        }
    }
    if (gHud[HUD_WRONG].u.slide.on) {
        if (gHud[HUD_WRONG].u.slide.on == 1) {
            if (gHud[HUD_WRONG].u.slide.direction == 1) {
                move = updateRate * HUD_SWIFT;
                gHud[HUD_WRONG].x += move;
                if (gHud[HUD_WRONG].x > gHud[HUD_WRONG].u.slide.target) {
                    gHud[HUD_WRONG].x = gHud[HUD_WRONG].u.slide.target;
                }
                gHud[HUD_WAY].x -= move;
                if (gHud[HUD_WAY].x < gHud[HUD_WAY].u.slide.target) {
                    gHud[HUD_WAY].x = gHud[HUD_WAY].u.slide.target;
                }
                if (racer->wrongWayTime <= 90) {
                    gHud[HUD_WRONG].u.slide.direction = -1;
                    soundPlay(SOUND_SLIDE, NULL);
                }
            } else if (gHud[HUD_WRONG].u.slide.direction == -1) {
                move = updateRate * HUD_SWIFT;
                gHud[HUD_WRONG].x -= move;
                gHud[HUD_WAY].x += move;
                if (gHud[HUD_WRONG].x < -SLIDE_OUT) {
                    gHud[HUD_WRONG].u.slide.on = 0;
                }
            }
            if (gameIsPaused() == 0) {
                hudColour(255, 255, 255, HUD_SEE_THROUGH);
                hudDrawSliding(&gHud[HUD_WRONG], gHud[HUD_WRONG].u.slide.target);
                hudDrawSliding(&gHud[HUD_WAY], gHud[HUD_WAY].u.slide.target);
                hudColour(255, 255, 255, 255);
            }
        }
    } else if (racer->wrongWayTime > 120) {
        gHud[HUD_WRONG].u.slide.on = 1;
        gHud[HUD_WRONG].u.slide.direction = 1;
        gHud[HUD_WRONG].u.slide.target = -31;
        gHud[HUD_WAY].u.slide.target = 52;
        gHud[HUD_WRONG].u.slide.arrived = 0;
        if (gHudLayout == 1) {
            gHud[HUD_WRONG].u.slide.target = -21;
            gHud[HUD_WAY].u.slide.target = 42;
        } else if (gHudLayout >= 2) {
            if (racer->playerIndex == 0 || racer->playerIndex == 2) {
                gHud[HUD_WRONG].u.slide.target = -100;
                gHud[HUD_WAY].u.slide.target = -55;
            } else {
                gHud[HUD_WRONG].u.slide.target = 59;
                gHud[HUD_WAY].u.slide.target = 104;
            }
        }
        gHud[HUD_WAY].x = gHud[HUD_WAY].u.slide.target + 200;
        gHud[HUD_WRONG].x = gHud[HUD_WAY].u.slide.target - 200;
        soundPlay(SOUND_SLIDE, NULL);
    }
    spriteSetMode(0);
}

/* @implements 0x800A5F18 us hudDrawFinishTimes
   WHAT IT DOES: draws the finished racer's position and, with two views or more, its race time and its
                 best lap; the last one only did not finish
   HOW: not in a challenge, nor for two in one adventure; the times were put in their elements by
        hudDrawFinish
   WAITS: no
   entry: the racer; exit: nothing */
void hudDrawFinishTimes(Racer *racer) {
    s32 count;
    f32 move;
    HudElement *element;

    hudAnchor(gHudView, HUD_CENTRE, HUD_MIDDLE);
    element = &gHud[HUD_FINISH_POSITION];
    move = hudSlideOut(element->x - HUD_WIDTH / 2, element->u.finish.target);
    hudDrawMoved(element, move);
    hudDrawMoved(&gHud[HUD_FINISH_SUFFIX], move);
    if (!(levelGetType() & RACE_CHALLENGE) && menuIsTwoPlayerAdventure() == 0) {
        racersGet(&count);
        if (gHudViews >= 2 && (menuIsTwoPlayerAdventure() == 0 || gameIsAfterRace() == 0)) {
            fontSelect(0);
            if (count != racer->finishPlace) {
                fontSetColour(255, 255, 255, 0, 255);
                hudDrawFinishTime(&gHud[HUD_TIME], "RACE");
                hudDrawFinishTime(&gHud[HUD_LAP_TIME], "LAP");
            } else {
                element = &gHud[HUD_TIME];
                move = hudSlideOut(element->x - HUD_WIDTH / 2, element->u.time.target);
                gxKey(gHudDlist++, element, gHudSerial, FINISH_WORD);
                fontDrawAt(&gHudDlist, element->x - 35.0f + gHudMoveX + move, element->y + gHudMoveY,
                           "DID NOT FINISH", 0);
            }
        }
    }
}

/* WHAT IT DOES: draws one of a finished racer's times with its word before it
   HOW: the time is in the element, whose target is the place of rest from the picture's middle
   WAITS: no
   entry: the element and the word; exit: nothing */
void hudDrawFinishTime(HudElement *element, char *word) {
    f32 move;

    move = hudSlideOut(element->x - HUD_WIDTH / 2, element->u.time.target);
    gxKey(gHudDlist++, element, gHudSerial, FINISH_WORD);
    fontDrawAt(&gHudDlist, element->x - 40.0f + gHudMoveX + move, element->y + gHudMoveY, word, 0);
    hudDrawTime(element, 0, element->x + move, element->y, element->u.time.minutes, element->u.time.seconds,
                element->u.time.hundredths, 1);
}

/* @draft 0x800A6254 us hudDrawFinish
   WHAT IT DOES: brings in the finished racer's position and times, holds them and takes them off
   HOW: stage 0 sets the places and works the times out, 1 slides in, 2 holds for four seconds, 3 slides
        out where the race goes on, 4 fades the tune, 5 stays
   WAITS: no
   entry: the racer and the ticks passed; exit: nothing */
void hudDrawFinish(Racer *racer, s32 updateRate) {
    f32 timeX;
    f32 timeY;
    f32 lapX;
    f32 lapY;
    s32 raceType;
    s32 arrived;
    s32 step;
    s32 move;
    LevelHeader *level;
    s32 total;
    s32 best;
    s32 minutes;
    s32 seconds;
    s32 hundredths;
    s32 i;
    f32 leave;

    raceType = levelGetType();
    if (menuIsTwoPlayerAdventure() && gameIsAfterRace() && gHudFinishMoved == 0) {
        if (sharedTurnShowsSecond()) {
            gHud[HUD_FINISH_POSITION].y -= 108.0f;
            gHud[HUD_FINISH_SUFFIX].y -= 108.0f;
            gHud[HUD_TIME].y -= 108.0f;
            gHud[HUD_LAP_TIME].y -= 108.0f;
        }
        gHud[HUD_FINISH_POSITION].y += 35.0f;
        gHud[HUD_FINISH_SUFFIX].y += 35.0f;
        gHud[HUD_TIME].y += 35.0f;
        gHud[HUD_LAP_TIME].y += 35.0f;
        gHudSounds[0].player = racer->playerIndex;
        gHudFinishMoved = 1;
    }
    switch (gHud[HUD_FINISH_POSITION].u.finish.stage) {
        case 0:
            if (!(raceType & RACE_CHALLENGE)) {
                gHudSounds[0].volume = 127;
                gHudSounds[0].fade = 0;
                gHudSounds[0].player = racer->playerIndex;
                soundPlay(SOUND_SLIDE, NULL);
            }
            switch (gHudLayout) {
                case 0:
                case 1:
                    gHud[HUD_FINISH_POSITION].u.step.target = -20;
                    gHud[HUD_TIME].u.time.target = -15;
                    gHud[HUD_LAP_TIME].u.time.target = -15;
                    break;
                default:
                    if (racer->playerIndex == 0 || racer->playerIndex == 2) {
                        gHud[HUD_FINISH_POSITION].u.step.target = -90;
                        gHud[HUD_TIME].u.time.target = -85;
                        gHud[HUD_LAP_TIME].u.time.target = -85;
                    } else {
                        gHud[HUD_FINISH_POSITION].u.step.target = 55;
                        gHud[HUD_TIME].u.time.target = 60;
                        gHud[HUD_LAP_TIME].u.time.target = 60;
                    }
                    break;
            }
            if (racer->finishPlace < 4) {
                gHud[HUD_FINISH_SUFFIX].frame = racer->finishPlace - 1;
            } else {
                gHud[HUD_FINISH_SUFFIX].frame = 3;
            }
            gHud[HUD_FINISH_POSITION].frame = racer->finishPlace - 1;
            gHud[HUD_FINISH_POSITION].u.step.stage = 1;
            switch (gHudViews) {
                case 2:
                    timeX = 360.0f;
                    lapX = -40.0f;
                    if (racer->playerIndex == 0) {
                        timeY = 75.0f;
                        lapY = 90.0f;
                    } else {
                        timeY = 183.0f;
                        lapY = 198.0f;
                    }
                    gHud[HUD_TIME].x = timeX;
                    gHud[HUD_TIME].y = timeY;
                    gHud[HUD_LAP_TIME].x = lapX;
                    gHud[HUD_LAP_TIME].y = lapY;
                    break;
                case 3:
                case 4:
                    if (racer->playerIndex < 2) {
                        timeY = 75.0f;
                        lapY = 90.0f;
                    } else {
                        timeY = 183.0f;
                        lapY = 198.0f;
                    }
                    if (racer->playerIndex == 0 || racer->playerIndex == 2) {
                        timeX = 70.0f;
                        lapX = -230.0f;
                    } else {
                        timeX = 230.0f;
                        lapX = -70.0f;
                    }
                    gHud[HUD_TIME].x = timeX;
                    gHud[HUD_TIME].y = timeY;
                    gHud[HUD_LAP_TIME].x = lapX;
                    gHud[HUD_LAP_TIME].y = lapY;
                    break;
            }
            if (gHudViews != 1) {
                level = levelGetHeader();
                total = 0;
                best = LAP_OF(racer, 0);
                for (i = 0; i < level->laps; i++) {
                    if (LAP_OF(racer, i) < best) {
                        best = LAP_OF(racer, i);
                    }
                    total += LAP_OF(racer, i);
                }
                raceTimeSplit(best, &minutes, &seconds, &hundredths);
                gHud[HUD_LAP_TIME].u.time.minutes = minutes;
                gHud[HUD_LAP_TIME].u.time.seconds = seconds;
                gHud[HUD_LAP_TIME].u.time.hundredths = hundredths;
                raceTimeSplit(total, &minutes, &seconds, &hundredths);
                gHud[HUD_TIME].u.time.minutes = minutes;
                gHud[HUD_TIME].u.time.seconds = seconds;
                gHud[HUD_TIME].u.time.hundredths = hundredths;
            }
            break;
        case 1:
            step = updateRate * HUD_SWIFT;
            arrived = 1;
            move = updateRate * HUD_SWIFT;
            if (gHud[HUD_FINISH_POSITION].x < gHud[HUD_FINISH_POSITION].u.step.target - step + 160) {
                arrived = 0;
            } else {
                move = (gHud[HUD_FINISH_POSITION].u.step.target + 160) - gHud[HUD_FINISH_POSITION].x;
            }
            gHud[HUD_FINISH_POSITION].x += move;
            gHud[HUD_FINISH_SUFFIX].x += move;
            if (gHudViews != 1) {
                move = step;
                if (gHud[HUD_TIME].x > gHud[HUD_TIME].u.time.target + step + 160) {
                    arrived = 0;
                } else {
                    move = gHud[HUD_TIME].x - (gHud[HUD_TIME].u.time.target + 160);
                }
                gHud[HUD_TIME].x -= move;
                move = step;
                if (gHud[HUD_LAP_TIME].x < gHud[HUD_LAP_TIME].u.time.target - step + 160) {
                    arrived = 0;
                } else {
                    move = (gHud[HUD_LAP_TIME].u.time.target + 160) - gHud[HUD_LAP_TIME].x;
                }
                gHud[HUD_LAP_TIME].x += move;
            }
            if (arrived) {
                gHud[HUD_FINISH_POSITION].u.step.stage = 2;
                gHud[HUD_FINISH_POSITION].u.step.timer = -FINISH_WAIT;
                gHud[HUD_FINISH_POSITION].u.step.count = 0;
                if (gHudVoice == NULL) {
                    if (raceType == RACE_BATTLE) {
                        switch (racer->finishPlace) {
                            case 1:
                            case 2:
                                soundPlay(326, &gHudVoice);
                                break;
                            case 3:
                                soundPlay(332, &gHudVoice);
                                break;
                            default:
                                soundPlay(333, &gHudVoice);
                                break;
                        }
                    } else if (courseGhostGetLevel() == NULL) {
                        hudSayResult(racer);
                    }
                }
            }
            hudDrawFinishTimes(racer);
            break;
        case 2:
            gHud[HUD_FINISH_POSITION].u.step.timer += updateRate;
            if (gHud[HUD_FINISH_POSITION].u.step.timer >= FINISH_WAIT) {
                gHud[HUD_FINISH_POSITION].u.step.timer = -FINISH_WAIT;
                gHud[HUD_FINISH_POSITION].u.step.count++;
            }
            if (gHud[HUD_FINISH_POSITION].u.step.count == 2) {
                if (gHudViews == 1 || menuIsTwoPlayerAdventure()) {
                    gHud[HUD_FINISH_POSITION].u.step.stage = 3;
                    soundPlay(SOUND_SLIDE, NULL);
                } else {
                    gHud[HUD_FINISH_POSITION].u.step.stage = 4;
                }
            }
            hudDrawFinishTimes(racer);
            break;
        case 3:
            if (raceType == RACE_BATTLE) {
                gHud[HUD_FINISH_POSITION].u.step.stage = 4;
            } else {
                leave = updateRate * HUD_SWIFT;
                gHud[HUD_FINISH_POSITION].x -= leave;
                gHud[HUD_FINISH_SUFFIX].x -= leave;
                if (gHud[HUD_FINISH_POSITION].x < -SLIDE_OUT) {
                    gHud[HUD_FINISH_POSITION].u.step.stage = 4;
                }
                gHud[HUD_TIME].x += leave;
                gHud[HUD_LAP_TIME].x += leave;
            }
            hudDrawFinishTimes(racer);
            break;
        case 4:
            if (racer->playerIndex == gHudSounds[0].player) {
                gHudSounds[0].fade = -1;
            }
            gHud[HUD_FINISH_POSITION].u.step.stage = 5;
            gHud[HUD_FINISH_POSITION].u.step.timer = 0;
            hudDrawFinishTimes(racer);
            break;
        default:
            hudDrawFinishTimes(racer);
            break;
    }
}
