/* racehudmodes.c: which displays go with which kind of race, and those only the challenges have: the
 * lives, the eggs and the bananas each racer holds.
 */
#include "racehud.h"

#define HUD_SEE_THROUGH 160
#define ROW_STEP 55.0f                  /* from one racer's row to the next */
#define COLUMN_STEP 68.0f

/* @implements 0x800A0DC0 us hudDrawRace
   WHAT IT DOES: draws the displays of an ordinary race
   HOW: one after another; the laps only where the race has them, the coins only in a coin race
   WAITS: no
   entry: the countdown, the racer and the ticks passed; exit: nothing */
void hudDrawRace(s32 countdown, Object *obj, s32 updateRate) {
    Racer *racer;

    racer = obj->data.racer;
    spriteSetFrameDirect(1);
    hudDrawTurnSign(racer, updateRate);
    hudDrawWrongWay(racer, updateRate);
    hudDrawStart(countdown, updateRate);
    if (gHudLevel->raceType == RACE_NORMAL) {
        hudDrawLaps(racer, updateRate);
    }
    hudDrawBananas(racer, updateRate);
    hudDrawRaceTime(racer, updateRate);
    hudDrawPosition(racer, updateRate);
    hudDrawSpeed(obj, updateRate);
    if (gHudCoinRace) {
        if (racer->finished == 0) {
            hudDrawCoins(racer, updateRate);
        }
    }
    hudDrawItem(obj, updateRate);
    spriteSetFrameDirect(0);
}

/* @implements 0x800A0EB4 us hudDrawTurnSign
   WHAT IT DOES: shows the sign for the turn ahead on both sides, or a flashing one when the signs
                 have just been turned on
   HOW: turnSign says which: 1 to 3 to one side, 4 to 6 to the other, 7 upside down, 8 straight on;
        30 and more are not mirrored in the mirrored adventure
   WAITS: no
   entry: the racer and the ticks passed; exit: nothing */
void hudDrawTurnSign(Racer *racer, s32 updateRate) {
    HudElement *sign;

    if (gHudShowsTurns == 0) {
        return;
    }
    if (racer->turnSignTime > 0) {
        racer->turnSignTime -= updateRate;
        if ((u8) racer->turnSign != 0) {
            sign = &gHud[HUD_TURN_SIGN];
            switch ((u8) racer->turnSign) {
                case 1:
                    sign->asset = 33;
                    sign->yaw = 0;
                    break;
                case 2:
                    sign->asset = 32;
                    sign->yaw = 0;
                    break;
                case 3:
                    sign->asset = 31;
                    sign->yaw = 0;
                    break;
                case 4:
                    sign->asset = 33;
                    sign->yaw = -0x8000;
                    break;
                case 5:
                    sign->asset = 32;
                    sign->yaw = -0x8000;
                    break;
                case 6:
                    sign->asset = 31;
                    sign->yaw = -0x8000;
                    break;
                case 7:
                    sign->asset = 30;
                    sign->yaw = -0x8000;
                    sign->pitch = -0x8000;
                    break;
                case 8:
                    sign->asset = 30;
                    sign->yaw = 0;
                    break;
                default:
                    sign->asset = 29;
                    sign->yaw = 0;
                    break;
            }
            if ((menuActiveCodes() & 4) && (u8) racer->turnSign < 30) {
                sign->yaw = 0x8000 - sign->yaw;
            }
            if (gHudLayout == 0 && racer->finished == 0 && (u8) racer->turnSign != 0 && gHudTurnsFlash == 0) {
                hudColour(255, 255, 255, HUD_SEE_THROUGH);
                hudAnchor(gHudView, HUD_LEFT, HUD_MIDDLE);
                hudDraw(sign);
                sign->x = -sign->x;
                hudAnchor(gHudView, HUD_RIGHT, HUD_MIDDLE);
                hudDrawNumber(sign, 1);
                sign->x = -sign->x;
                sign->pitch = 0;
                hudColour(255, 255, 255, 255);
            }
        }
    } else {
        racer->turnSignTime = 0;
    }
    if (gHudTurnsFlash) {
        if (gHudTurnsFlash & 0x20) {
            hudColour(255, 255, 255, HUD_SEE_THROUGH);
            sign = &gHud[HUD_TURN_SIGN];
            sign->yaw = 0;
            sign->pitch = 0;
            sign->asset = 29;
            if ((menuActiveCodes() & 4) && (u8) racer->turnSign < 30) {
                sign->yaw = 0x8000 - sign->yaw;
            }
            hudAnchor(gHudView, HUD_LEFT, HUD_MIDDLE);
            hudDraw(sign);
            sign->x = -sign->x;
            hudAnchor(gHudView, HUD_RIGHT, HUD_MIDDLE);
            hudDrawNumber(sign, 1);
            sign->x = -sign->x;
            hudColour(255, 255, 255, 255);
        }
        if (updateRate < gHudTurnsFlash) {
            gHudTurnsFlash -= updateRate;
        } else {
            gHudTurnsFlash = 0;
        }
    }
}

/* @draft 0x800A1248 us hudDrawBananaChallenge
   WHAT IT DOES: draws the displays of the challenge for bananas
   HOW: alone, all racers' bananas are in the one view, with twice the room after the second
   WAITS: no
   entry: the countdown, the racer and the ticks passed; exit: nothing */
void hudDrawBananaChallenge(s32 countdown, Object *obj, s32 updateRate) {
    Racer *racer;
    Object **racers;
    s32 count;
    s32 i;

    racer = obj->data.racer;
    racers = racersGet(&count);
    spriteSetFrameDirect(1);
    hudDrawStart(countdown, updateRate);
    switch (gHudViews) {
        case 1:
            for (i = 0; i < count; i++) {
                hudAnchor(gHudView, i < 2 ? HUD_LEFT : HUD_RIGHT, HUD_TOP);
                hudDrawChallengeBananas(racers[i]->data.racer);
                if (i == 1) {
                    gHud[HUD_PORTRAIT].x += ROW_STEP;
                    gHud[HUD_CHALLENGE_BANANA].x += ROW_STEP;
                }
                gHud[HUD_PORTRAIT].x += ROW_STEP;
                gHud[HUD_CHALLENGE_BANANA].x += ROW_STEP;
            }
            gHud[HUD_PORTRAIT].x -= 275.0f;
            gHud[HUD_CHALLENGE_BANANA].x -= 275.0f;
            break;
        case 3:
        case 4:
            hudAnchor(gHudView, HUD_OUTER, HUD_TOP);
            hudDrawChallengeBananas(racer);
            break;
    }
    racer = obj->data.racer;
    drawReset(&gHudDlist);
    hudDrawBananas(racer, updateRate);
    hudDrawItem(obj, updateRate);
    spriteSetFrameDirect(0);
}

/* @implements 0x800A1428 us hudDrawEggChallenge
   WHAT IT DOES: draws the displays of the challenge for eggs
   HOW: the eggs' brightness is counted here, from -128 to 127 and round again
   WAITS: no
   entry: the countdown, the racer and the ticks passed; exit: nothing */
void hudDrawEggChallenge(s32 countdown, Object *obj, s32 updateRate) {
    Racer *racer;

    racer = obj->data.racer;
    if (racer->finished == 0) {
        spriteSetFrameDirect(1);
        hudDrawStart(countdown, updateRate);
        hudDrawItem(obj, updateRate);
        if (gHud[HUD_EGG].u.step.stage <= 127 - updateRate * 2) {
            gHud[HUD_EGG].u.step.stage += updateRate * 2;
        } else {
            gHud[HUD_EGG].u.step.stage += updateRate * 2 - 255;
        }
        if (gHudViews != 2) {
            hudDrawEggs(obj, updateRate);
        }
        spriteSetFrameDirect(0);
    }
}

/* WHAT IT DOES: anchors a racer's face and what it holds, in a challenge
   HOW: for one player two racers at each side, for two all in a column at the window's right edge, for
   more in the racer's own view
   WAITS: no
   entry: which of the four racers; exit: gHudMoveX and gHudMoveY */
void hudAnchorRacer(s32 number) {
    if (gHudViews == 1) {
        hudAnchor(gHudView, number < 2 ? HUD_LEFT : HUD_RIGHT, HUD_TOP);
    } else if (gHudViews == 2) {
        hudAnchor(HUD_WINDOW, HUD_RIGHT, HUD_MIDDLE);
    } else {
        hudAnchor(gHudView, HUD_CENTRE, HUD_TOP);
    }
}

/* @implements 0x800A14F0 us hudDrawEggs
   WHAT IT DOES: draws the eggs of the four racers, or of the view's own racer in three or four views
   HOW: beside each other for one player, two at each side of the window, below each other for two
   WAITS: no
   entry: the view's racer, 0: the first one, and the ticks passed; exit: nothing */
void hudDrawEggs(Object *obj, s32 updateRate) {
    Object **racers;
    Racer *other;
    Racer *racer;
    s32 count;
    s32 i;
    s32 finished;
    s32 x;
    s32 eggX;
    s32 y;
    s32 eggY;

    racers = racersGet(&count);
    if (gHudViews == 2) {
        finished = 0;
        for (i = 0; i < count; i++) {
            other = racers[i]->data.racer;
            if (other->playerIndex != -1 && other->finished != 0) {
                finished++;
            }
        }
        if (finished == 2) {
            return;
        }
    }
    if (obj != NULL) {
        racer = obj->data.racer;
    } else {
        racer = racers[0]->data.racer;
    }
    if (count == 4) {
        spriteSetFrameDirect(1);
        x = gHud[HUD_PORTRAIT].x;
        y = gHud[HUD_PORTRAIT].y;
        eggX = gHud[HUD_EGG].x - x;
        eggY = gHud[HUD_EGG].y - y;
        for (i = 0; i < 4; i++) {
            other = racers[i]->data.racer;
            if (gHudViews < 3 || racer->playerIndex == other->playerIndex) {
                hudAnchorRacer(i);
                hudDrawRacerEggs(other, updateRate);
            }
            gHudColour = HUD_NO_COLOUR;
            if (gHudViews == 1) {
                gHud[HUD_PORTRAIT].x += COLUMN_STEP;
            } else if (gHudViews == 2) {
                gHud[HUD_PORTRAIT].x = x;
                gHud[HUD_PORTRAIT].y += ROW_STEP;
                gHud[HUD_EGG].y += ROW_STEP;
            }
            gHud[HUD_EGG].x = gHud[HUD_PORTRAIT].x + eggX;
        }
        gHud[HUD_PORTRAIT].x = x;
        gHud[HUD_EGG].x = x + eggX;
        gHud[HUD_PORTRAIT].y = y;
        gHud[HUD_EGG].y = y + eggY;
        spriteSetFrameDirect(0);
    }
}

/* @implements 0x800A19A4 us hudDrawRacerEggs
   WHAT IT DOES: draws a racer's face, the eggs it has hatched and those it is hatching
   HOW: the latter glow; there are three at most
   WAITS: no
   entry: the racer and the ticks passed, not used; exit: gHudColour is changed */
void hudDrawRacerEggs(Racer *racer, s32 updateRate) {
    s32 i;
    s32 eggs;
    s32 opacity;
    s32 x;

    x = gHud[HUD_EGG].x;
    gHud[HUD_PORTRAIT].asset = characterHudPortrait(racer->characterId);
    if (gHudViews < 3 || (gHudViews == 3 && racer->playerIndex == -1)) {
        hudDrawNumber(&gHud[HUD_PORTRAIT], racer->racerIndex);
    }
    if (gHud[HUD_EGG].u.step.stage < 0) {
        opacity = gHud[HUD_EGG].u.step.stage * 2 + 256;
    } else {
        opacity = 255 - gHud[HUD_EGG].u.step.stage * 2;
    }
    if (opacity >= 255) {
        opacity = 254;
    }
    for (i = 0; i < racer->lap && i < 3; i++) {
        hudDrawNumber(&gHud[HUD_EGG], racer->racerIndex * 4 + i);
        gHud[HUD_EGG].x += 12.0f;
    }
    gHudColour = opacity | 0xFFFFFF00;
    eggs = i;
    for (i = 0; i < racer->eggsInNest && eggs < 3; i++, eggs++) {
        hudDrawNumber(&gHud[HUD_EGG], racer->racerIndex * 4 + eggs);
        gHud[HUD_EGG].x += 12.0f;
    }
    gHud[HUD_EGG].x = x;
}

/* @implements 0x800A1C04 us hudDrawBattle
   WHAT IT DOES: draws the displays of a battle
   HOW: alone, all racers' lives; for two nothing here (hudDrawAll shows the lives); else bananas
   WAITS: no
   entry: the countdown, the racer and the ticks passed; exit: nothing */
void hudDrawBattle(s32 countdown, Object *obj, s32 updateRate) {
    Object **racers;
    Racer *racer;
    s32 count;
    s32 finished;
    s32 i;

    racer = obj->data.racer;
    if (gHudViews == 1 && racer->finished != 0) {
        return;
    }
    spriteSetFrameDirect(1);
    hudDrawStart(countdown, updateRate);
    hudDrawItem(obj, updateRate);
    racers = racersGet(&count);
    switch (gHudViews) {
        case 1:
            hudDrawLives(obj, updateRate);
            break;
        case 2:
            finished = 0;
            for (i = 0; i < count; i++) {
                racer = racers[i]->data.racer;
                if (racer->playerIndex != -1 && racer->finished != 0) {
                    finished++;
                }
            }
            if (finished == 2) {
                return;
            }
            break;
        default:
            hudDrawBananas(racer, updateRate);
            break;
    }
    spriteSetFrameDirect(0);
}

/* @implements 0x800A1E48 us hudDrawLives
   WHAT IT DOES: draws the lives of the four racers, or of the view's own racer in three or four views
   HOW: the face and what stands beside it are moved together; the crossed picture's y goes the other
        way, as it is a sprite measured from the middle
   WAITS: no
   entry: the view's racer, 0: the first one, and the ticks passed; exit: nothing */
void hudDrawLives(Object *obj, s32 updateRate) {
    Object **racers;
    Racer *other;
    Racer *racer;
    s32 count;
    s32 i;
    s32 x;
    s32 y;
    s32 column;
    s32 row;
    s32 moveX;
    s32 moveY;
    s32 rowX;
    s32 rowY;

    racers = racersGet(&count);
    i = 0;
    if (obj != NULL) {
        racer = obj->data.racer;
    } else {
        racer = racers[i]->data.racer;
    }
    spriteSetFrameDirect(1);
    if (count == 4) {
        x = gHud[HUD_PORTRAIT].x;
        y = gHud[HUD_PORTRAIT].y;
        column = x;
        row = 0;
        for (i = 0; i < 4; i++) {
            other = racers[i]->data.racer;
            moveX = column - gHud[HUD_PORTRAIT].x;
            moveY = (row + y) - gHud[HUD_PORTRAIT].y;
            gHud[HUD_PORTRAIT].x += moveX;
            gHud[HUD_PORTRAIT].y += moveY;
            gHud[HUD_LIFE_52].x += moveX;
            gHud[HUD_LIFE_52].y -= moveY;
            gHud[HUD_LIFE_53].x += moveX;
            gHud[HUD_LIFE_53].y += moveY;
            gHud[HUD_LIFE_DIGIT].x += moveX;
            gHud[HUD_LIFE_DIGIT].y += moveY;
            gHud[HUD_LIFE_DIGIT_2].x += moveX;
            gHud[HUD_LIFE_DIGIT_2].y += moveY;
            if (gHudViews < 3 || racer->playerIndex == other->playerIndex) {
                hudAnchorRacer(i);
                hudDrawRacerLives(other, updateRate);
            }
            if (gHudViews == 1) {
                column += 68;
            } else if (gHudViews == 2) {
                row += (s32) ROW_STEP;
            }
        }
        moveX = x - gHud[HUD_PORTRAIT].x;
        moveY = y - gHud[HUD_PORTRAIT].y;
        gHud[HUD_PORTRAIT].x += moveX;
        gHud[HUD_PORTRAIT].y += moveY;
        gHud[HUD_LIFE_52].x += moveX;
        gHud[HUD_LIFE_52].y -= moveY;
        gHud[HUD_LIFE_53].x += moveX;
        gHud[HUD_LIFE_53].y += moveY;
        gHud[HUD_LIFE_DIGIT].x += moveX;
        gHud[HUD_LIFE_DIGIT].y += moveY;
        gHud[HUD_LIFE_DIGIT_2].x += moveX;
        gHud[HUD_LIFE_DIGIT_2].y += moveY;
    }
    spriteSetFrameDirect(0);
}

/* @implements 0x800A22F4 us hudDrawRacerLives
   WHAT IT DOES: draws a racer's face and how many bananas or lives it holds (bananas)
   HOW: one digit or two; for two players the single digit stands 6 to the right and the pictures
        beside it are left out
   WAITS: no
   entry: the racer and the ticks passed, not used; exit: nothing */
void hudDrawRacerLives(Racer *racer, s32 updateRate) {
    gHud[HUD_PORTRAIT].asset = characterHudPortrait(racer->characterId);
    if (gHudViews < 3 || (gHudViews == 3 && racer->playerIndex == -1)) {
        hudDrawNumber(&gHud[HUD_PORTRAIT], racer->racerIndex);
        rcpStartDrawing(&gHudDlist);
        drawReset(&gHudDlist);
    }
    if (racer->bananas < 10) {
        gHud[HUD_LIFE_DIGIT].frame = racer->bananas;
        if (gHudViews == 2) {
            gHud[HUD_LIFE_DIGIT].x += 6.0f;
        }
    } else {
        gHud[HUD_LIFE_DIGIT].frame = racer->bananas / 10;
        gHud[HUD_LIFE_DIGIT_2].frame = racer->bananas % 10;
        hudDrawNumber(&gHud[HUD_LIFE_DIGIT_2], racer->racerIndex);
    }
    hudDrawNumber(&gHud[HUD_LIFE_DIGIT], racer->racerIndex);
    if (gHudViews == 2 && racer->bananas < 10) {
        gHud[HUD_LIFE_DIGIT].x -= 6.0f;
    }
    if (gHudViews != 2) {
        hudDrawNumber(&gHud[HUD_LIFE_53], racer->racerIndex);
        spriteSetMode(1);
        hudDrawNumber(&gHud[HUD_LIFE_52], racer->racerIndex);
        spriteSetMode(0);
    }
}

/* @implements 0x800A258C us hudDrawBossRace
   WHAT IT DOES: draws the displays of a race against a boss
   HOW: the laps only when there are two or more
   WAITS: no
   entry: the countdown, the racer and the ticks passed; exit: nothing */
void hudDrawBossRace(s32 countdown, Object *obj, s32 updateRate) {
    Racer *racer;

    racer = obj->data.racer;
    spriteSetFrameDirect(1);
    hudDrawWrongWay(racer, updateRate);
    hudDrawStart(countdown, updateRate);
    hudDrawRaceTime(racer, updateRate);
    hudDrawItem(obj, updateRate);
    if (levelGetHeader()->laps >= 2) {
        hudDrawLaps(racer, updateRate);
    }
    hudDrawSpeed(obj, updateRate);
    hudDrawPosition(racer, updateRate);
    spriteSetFrameDirect(0);
}

/* @implements 0x800A263C us hudDrawTajRace
   WHAT IT DOES: draws the displays of a race where challengeGet is set: no bananas and no weapon
   HOW: one after another
   WAITS: no
   entry: the countdown, the racer and the ticks passed; exit: nothing */
void hudDrawTajRace(s32 countdown, Object *obj, s32 updateRate) {
    Racer *racer;

    racer = obj->data.racer;
    spriteSetFrameDirect(1);
    hudDrawWrongWay(racer, updateRate);
    hudDrawLaps(racer, updateRate);
    hudDrawPosition(racer, updateRate);
    hudDrawRaceTime(racer, updateRate);
    hudDrawStart(countdown, updateRate);
    hudDrawSpeed(obj, updateRate);
    spriteSetFrameDirect(0);
}

/* @implements 0x800A26C8 us hudDrawHub
   WHAT IT DOES: draws the displays of a place without a race: the balloons, the speed, and with two in
                 one adventure the face of the other
   HOW: for one view only
   WAITS: no
   entry: the racer and the ticks passed; exit: nothing */
void hudDrawHub(Object *obj, s32 updateRate) {
    Racer *racer;
    HudElement *face;

    if (cameraGetLayout() == 0) {
        racer = obj->data.racer;
        spriteSetFrameDirect(1);
        hudDrawBalloons(racer);
        hudDrawSpeed(obj, updateRate);
        if (menuIsTwoPlayerAdventure()) {
            face = &gHud[HUD_RIVAL];
            face->asset = characterHudPortrait(gameStateGet()->racers[1].character);
            hudAnchor(gHudView, HUD_RIGHT, HUD_TOP);
            hudDraw(face);
        }
        spriteSetFrameDirect(0);
    }
}
