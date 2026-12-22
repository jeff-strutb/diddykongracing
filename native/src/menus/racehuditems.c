/* racehuditems.c: what the finish of a trial says, the balloons, the weapon held, the magnet's
 * target, the race time and how a time is written.
 */
#include "racehud.h"
#include "dkr_touch.h"
#include "objectparts.h"
#include "netrace.h"

#define HUD_SEE_THROUGH 160
#define SOUND_SLIDE 22
#define VOICE_WINNER 258
#define VOICE_WINNER_TROPHY 325
#define SOUND_BLINK 254
#define ITEM_FULL 16                    /* u.item.size: how large the weapon's picture has grown */
#define ITEM_SHOWN 120
#define LONGEST_TIME 36000
#define ASSET_BIG_DIGITS 9
#define ASSET_SMALL_DIGITS 10
#define ASSET_BIG_COLON 11
#define ASSET_SMALL_COLON 12

/* @implements 0x800A6DB4 us hudSayResult
   WHAT IT DOES: says who won, in the way for a race of the trophy when it is one
   HOW: the high bit of the racer's points
   WAITS: no
   entry: the racer, or 0; exit: nothing */
void hudSayResult(Racer *racer) {
    GameState *state;

    state = gameStateGet();
    if (racer != NULL) {
        if (state->racers[racer->playerIndex].newRecords & 0x80) {
            soundPlay(VOICE_WINNER_TROPHY, &gHudVoice);
        } else {
            soundPlay(VOICE_WINNER, &gHudVoice);
        }
    }
}

/* @implements 0x800A6E30 us hudDrawTrialFinish
   WHAT IT DOES: slides the word for the end of a time trial in, holds it for four seconds and takes it off
   HOW: stage 0 starts, 1 slides in, 2 holds, 3 slides back, 4 fades the tune, 5 is the end
   WAITS: no
   entry: the racer and the ticks passed; exit: nothing */
void hudDrawTrialFinish(Racer *racer, s32 updateRate) {
    s32 move;
    f32 rest;

    hudAnchor(gHudView, HUD_CENTRE, HUD_MIDDLE);
    rest = gHudLayout < 2 ? 0.0f : racer->playerIndex == 0 || racer->playerIndex == 2 ? -80.0f : 80.0f;
    switch (gHud[HUD_TRIAL_FINISH].u.finish.stage) {
        case 0:
            gHudSounds[0].volume = 127;
            gHudSounds[0].fade = 0;
            gHudSounds[0].player = racer->playerIndex;
            soundPlay(SOUND_SLIDE, NULL);
            switch (gHudLayout) {
                case 0:
                case 1:
                    gHud[HUD_TRIAL_FINISH].x = -200.0f;
                    gHud[HUD_TRIAL_FINISH].u.step.target = 0;
                    break;
                default:
                    if (racer->playerIndex == 0 || racer->playerIndex == 2) {
                        gHud[HUD_TRIAL_FINISH].u.step.target = -80;
                        gHud[HUD_TRIAL_FINISH].x = -200.0f;
                    } else {
                        gHud[HUD_TRIAL_FINISH].u.step.target = 80;
                        gHud[HUD_TRIAL_FINISH].x = -40.0f;
                    }
                    break;
            }
            gHud[HUD_TRIAL_FINISH].u.step.stage = 1;
            break;
        case 1:
            move = updateRate * HUD_SWIFT;
            if (gHud[HUD_TRIAL_FINISH].x < gHud[HUD_TRIAL_FINISH].u.step.target - move) {
                gHud[HUD_TRIAL_FINISH].x += move;
            } else {
                gHud[HUD_TRIAL_FINISH].x = gHud[HUD_TRIAL_FINISH].u.step.target;
                gHud[HUD_TRIAL_FINISH].u.step.stage = 2;
                gHud[HUD_TRIAL_FINISH].u.step.timer = -120;
                if (gHudVoice == NULL && gHudGhostRace == 0) {
                    hudSayResult(racer);
                }
            }
            hudDrawSliding(&gHud[HUD_TRIAL_FINISH], rest);
            break;
        case 2:
            gHud[HUD_TRIAL_FINISH].u.step.timer += updateRate;
            if (gHud[HUD_TRIAL_FINISH].u.step.timer >= 120) {
                gHud[HUD_TRIAL_FINISH].u.step.stage = 3;
                switch (gHudLayout) {
                    case 0:
                    case 1:
                        gHud[HUD_TRIAL_FINISH].u.step.target = 56;
                        break;
                    default:
                        if (racer->playerIndex == 0 || racer->playerIndex == 2) {
                            gHud[HUD_TRIAL_FINISH].u.step.target = 56;
                        } else {
                            gHud[HUD_TRIAL_FINISH].u.step.target = -40;
                        }
                        break;
                }
                soundPlay(SOUND_SLIDE, NULL);
            }
            hudDrawSliding(&gHud[HUD_TRIAL_FINISH], rest);
            break;
        case 3:
            gHud[HUD_TRIAL_FINISH].x -= updateRate * HUD_SWIFT;
            if (gHud[HUD_TRIAL_FINISH].x < gHud[HUD_TRIAL_FINISH].u.step.target) {
                gHud[HUD_TRIAL_FINISH].u.step.stage = 4;
            }
            hudDrawSliding(&gHud[HUD_TRIAL_FINISH], rest);
            break;
        case 4:
            gHudSounds[0].fade = -1;
            gHud[HUD_TRIAL_FINISH].u.step.stage = 5;
            gHud[HUD_TRIAL_FINISH].u.step.timer = 0;
            break;
    }
}

/* @implements 0x800A718C us hudDrawBalloons
   WHAT IT DOES: draws how many golden balloons the player has
   HOW: in the scene a balloon is given (cutsceneGetId is 10) the new one is counted only from a certain
        time on, with a sound just then
   WAITS: no
   entry: the racer, not used; exit: nothing */
void hudDrawBalloons(Racer *racer) {
    s32 balloons;
    s32 time;
    GameState *state;

    state = gameStateGet();
    hudAnchor(gHudView, HUD_LEFT, HUD_TOP);
    time = 840;
    if (state->cutsceneFlags & 4) {
        gHud[HUD_BALLOON].asset = 69;
    }
    if (cutsceneGetId() == 10 && finishGetSceneTime() < time) {
        balloons = state->balloons[0] - 1;
    } else {
        balloons = state->balloons[0];
        if (cutsceneGetId() == 10 && finishGetSceneTime() < time + 8 && gHudBalloonSound == NULL) {
            soundPlay(SOUND_BLINK, &gHudBalloonSound);
        }
    }
    if (balloons < 0) {
        balloons = 0;
    }
    if (balloons / 10) {
        gHud[HUD_BALLOON_DIGIT].frame = balloons / 10;
        gHud[HUD_BALLOON_DIGIT_2].frame = balloons % 10;
        hudDraw(&gHud[HUD_BALLOON_DIGIT_2]);
    } else {
        gHud[HUD_BALLOON_DIGIT].frame = balloons % 10;
    }
    hudDraw(&gHud[HUD_BALLOON_DIGIT]);
    hudDraw(&gHud[HUD_BALLOON]);
    spriteSetMode(0);
    hudDraw(&gHud[HUD_BALLOON_CROSS]);
}

/* @implements 0x800A7440 us hudSay
   WHAT IT DOES: says something, unless something is being said or the game is paused (unreached)
   HOW: gHudVoice is the one voice
   WAITS: no
   entry: the sound; exit: nothing */
void hudSay(u16 sound) {
    if (gHudVoice == NULL && gameIsPaused() == 0) {
        soundPlay(sound, &gHudVoice);
    }
}

/* @implements 0x800A7484 us hudSayLater
   WHAT IT DOES: has something said after some seconds, unless something waits already
   HOW: hudUpdateSounds counts gHudLaterTime down
   WAITS: no
   entry: the sound, the seconds and who asks, for hudSayNot; exit: nothing */
void hudSayLater(u16 sound, f32 seconds, s32 owner) {
    if (netRaceIsTicking() && (owner != netRaceLocal() || !netRaceTells(TELLS_WORDS, sound))) {
        return;
    }
    if (gHudLaterTime == 0) {
        gHudLaterSound = sound;
        gHudLaterTime = seconds * 60.0f;
        gHudLaterOwner = owner;
    }
}

/* @implements 0x800A74EC us hudSayNot
   WHAT IT DOES: takes back what hudSayLater was asked
   HOW: only the same sound of the same owner
   WAITS: no
   entry: the sound and the owner; exit: nothing */
void hudSayNot(u16 sound, s32 owner) {
    if (sound == gHudLaterSound && gHudLaterOwner == owner) {
        gHudLaterTime = 0;
    }
}

/* @implements 0x800A7520 us hudDrawItem
   WHAT IT DOES: draws the weapon the racer holds: it grows and turns in, beats, and shrinks when it is
                 used; and how many are left
   HOW: the picture is the balloon's colour times three and its level; the last two of a weapon blink,
        the very last has no number
   WAITS: no
   entry: the racer's object and the ticks passed; exit: nothing */
void hudDrawItem(Object *obj, s32 updateRate) {
    Racer *racer;
    s32 frame;
    s32 hidden;

    racer = obj->data.racer;
    if (racer->finished != 0) {
        return;
    }
    hudAnchor(gHudView, HUD_OUTER, HUD_BOTTOM);
    hidden = racer->playerIndex == 0 && dkr_touch_shown();  /* its button shows it (os/touch.c) */
    frame = racer->balloonKind * 3 + racer->balloonLevel;
    if (racer->balloonLevel != gHud[HUD_ITEM].u.item.level) {
        if (racer->balloonLevel == 0) {
            gHud[HUD_ITEM].u.item.shown = ITEM_SHOWN;
        } else if (gHudViews == 1) {
            gHud[HUD_ITEM].u.item.shown = 0;
        } else {
            gHud[HUD_ITEM].u.item.shown = ITEM_SHOWN;
        }
        gHud[HUD_ITEM].u.item.level = racer->balloonLevel;
    }
    if (racer->balloonUses > 0) {
        if (gHud[HUD_ITEM].u.item.size < ITEM_FULL && racer->itemPictureStill == 0) {
            gHud[HUD_ITEM].roll = gHud[HUD_ITEM].u.item.size << 12;
            gHud[HUD_ITEM].scale = gHud[HUD_ITEM].u.item.size * 0.04687 + 0.25;
        } else {
            gHud[HUD_ITEM].roll = 0;
            gHud[HUD_ITEM].scale = 1.0f;
        }
        gHud[HUD_ITEM].frame = frame;
        gHud[HUD_ITEM].u.item.size += updateRate;
        if (gHud[HUD_ITEM].u.item.size > ITEM_FULL) {
            gHud[HUD_ITEM].u.item.size = ITEM_FULL;
            gHud[HUD_ITEM].u.item.shown += updateRate;
            if (gHud[HUD_ITEM].u.item.shown > ITEM_SHOWN) {
                gHud[HUD_ITEM].u.item.shown = ITEM_SHOWN;
            } else if (gHudLayout == 0) {
                gHud[HUD_ITEM].scale +=
                    0.18 * mathSinf((s32) ((f32) gHud[HUD_ITEM].u.item.shown * 682.6583 * 4.0));
            }
        }
        if (gHudLayout > 0) {
            gHud[HUD_ITEM].scale *= 0.75;
        }
        if (gHud[HUD_ITEM].scale != 1.0) {
            spriteSetMode(1);
        }
        if (!hidden) {
            hudDraw(&gHud[HUD_ITEM]);
        }
        spriteSetMode(0);
        if (racer->balloonUses >= 4) {
            gHud[HUD_ITEM_COUNT].u.step.stage = -128;
        }
        if (racer->balloonUses < 3) {
            gHud[HUD_ITEM_COUNT].u.step.stage -= updateRate;
        }
        if (racer->balloonUses >= 3
            || ((gHud[HUD_ITEM_COUNT].u.step.stage + 128) % 32 < 20 && racer->balloonUses != 1)) {
            hudColour(255, 255, 255, HUD_SEE_THROUGH);
            gHud[HUD_ITEM_COUNT].frame = racer->balloonUses - 1;
            if (!hidden) {
                hudDraw(&gHud[HUD_ITEM_COUNT]);
            }
            hudColour(255, 255, 255, 255);
        }
    } else if (gHud[HUD_ITEM].u.item.size > 0) {
        gHud[HUD_ITEM].roll = gHud[HUD_ITEM].u.item.size << 12;
        gHud[HUD_ITEM].scale = gHud[HUD_ITEM].u.item.size * 0.04687 + 0.25;
        gHud[HUD_ITEM].u.item.size -= updateRate;
        gHud[HUD_ITEM].frame = frame;
        if (gHud[HUD_ITEM].u.item.size < 0) {
            gHud[HUD_ITEM].u.item.size = 0;
        }
        if (gHudLayout != 0) {
            gHud[HUD_ITEM].scale = gHud[HUD_ITEM].scale / 2;
        }
        if (!hidden) {
            hudDraw(&gHud[HUD_ITEM]);
        }
    }
    hudColour(255, 255, 255, 255);
}

/* @implements 0x800A7A60 us hudDrawMagnet
   WHAT IT DOES: draws the sight over the racer the magnet would pull at
   HOW: as a sprite in the world, only in the view of the player who has the magnet
   WAITS: no
   entry: the view's racer; exit: nothing */
void hudDrawMagnet(Object *obj) {
    Sprite *sprite;
    HudElement *sight;
    Racer *racer;
    SpritePlace place;

    racer = obj->data.racer;
    if (racer->itemTarget != NULL) {
        if (cameraGetActive() == racer->playerIndex) {
            sight = &gHud[HUD_MAGNET];
            sight->x = racer->itemTarget->trans.x;
            sight->y = racer->itemTarget->trans.y;
            sight->z = racer->itemTarget->trans.z;
            sprite = gHudAssets[sight->asset];
            if (sprite != NULL) {
                gHudAssetAges[sight->asset] = 0;
                cameraDrawView(&gHudDlist, &gHudMtx);
                matrixDrawWorld(&gHudDlist, &gHudMtx);
                place.trans.yaw = sight->yaw;
                place.trans.pitch = sight->pitch;
                place.trans.roll = sight->roll;
                place.trans.flags = 0;
                place.trans.scale = sight->scale;
                place.trans.x = sight->x;
                place.trans.y = sight->y;
                place.trans.z = sight->z;
                place.frame = sight->frame;
                place.nearer = 0;
                gxKey(gHudDlist++, sight, racer->itemTarget->serial, 0);
                spriteDraw(&gHudDlist, &gHudMtx, &gHudVertices, &place.trans, place.frame, sprite, 256);
            }
        }
    }
}

/* @implements 0x800A7B68 us hudDrawRaceTime
   WHAT IT DOES: draws the race time; after each lap the lap's time blinks for three seconds in its place
   HOW: the last digit of a running time is made up, it just goes round, thirty steps a second
   WAITS: no
   entry: the racer and the ticks passed; exit: nothing */
void hudDrawRaceTime(Racer *racer, s32 updateRate) {
    s32 time;
    s32 i;
    s32 minutes;
    s32 seconds;
    s32 hundredths;
    s32 stands;
    s32 blink;

    if (gHudLayout == 0 || gHudPages[gHudLayout][racer->playerIndex] == HUD_PAGE_TIME
        || (gHudLayout > 0 && racer->lap > 0 && LAP_OF(racer, racer->lap) < 180)) {
        if (racer->finished) {
            return;
        }
        hudAnchor(gHudView, HUD_RIGHT_OR_CENTRE, HUD_TOP);
        blink = gHud[HUD_TIME_WORD].u.step.stage + 127;
        if (racer->lap > 0 && LAP_OF(racer, racer->lap) < 180
            && racer->lap < gHudLevel->laps) {
            time = LAP_OF(racer, racer->lap - 1);
            stands = 1;
            if (blink == 0) {
                blink = 180;
            }
        } else {
            time = 0;
            for (i = 0; i <= racer->lapShown && i < gHudLevel->laps; i++) {
                time += LAP_OF(racer, i);
            }
            stands = time == 0 || racer->finished != 0 || gameIsPaused() != 0;
            blink = 0;
            gHud[HUD_TIME_WORD].u.step.stage = -127;
        }
        if (gHudLayout == 0) {
            hudDraw(&gHud[HUD_TIME_WORD]);
        }
        if (LONGEST_TIME < time) {
            time = LONGEST_TIME;
        }
        raceTimeSplit(time, &minutes, &seconds, &hundredths);
        if (stands || LONGEST_TIME == time) {
            if (blink > updateRate) {
                blink -= updateRate;
            } else {
                blink = 0;
            }
            gHud[HUD_TIME_WORD].u.step.stage = blink - 127;
            if (blink % 30 > 20) {
                gHudTimeHidden = 1;
                return;
            }
            if (gHudTimeHidden) {
                if (gHudLayout == 0) {
                    soundPlay(SOUND_BLINK, NULL);
                }
                gHudTimeHidden = 0;
            }
        } else {
            hundredths = gHud[HUD_TIME_WORD].u.step.timer + hundredths / 10 * 10;
            gHud[HUD_TIME_WORD].u.step.timer += gTickWhole;
            if (gHud[HUD_TIME_WORD].u.step.timer >= 10) {
                gHud[HUD_TIME_WORD].u.step.timer = 0;
            }
        }
        if (gHudViews == 1) {
            hudDrawTime(&gHud[HUD_TIME], 0, gHud[HUD_TIME].x, gHud[HUD_TIME].y, minutes, seconds, hundredths, 0);
        } else {
            hudDrawTime(&gHud[HUD_TIME], 0, gHud[HUD_TIME].x, gHud[HUD_TIME].y, minutes, seconds, hundredths, 1);
        }
        hudColour(255, 255, 255, 255);
    }
}

/* @implements 0x800A7FBC us hudDrawTime
   WHAT IT DOES: writes a time, two digits each for minutes, seconds and hundredths, with marks between
   HOW: one element moved from sign to sign; the small signs stand closer
   WAITS: no
   entry: whose it is and which of its times, for what is blended from tick to tick; the place, the three
   numbers and whether small; exit: nothing */
void hudDrawTime(const void *owner, s32 row, s32 x, s32 y, s32 minutes, s32 seconds, s32 hundredths, s32 small) {
    HudElement sign;
    s32 toUnits;
    s32 toMark;
    s32 fromMark;
    s32 markDown;
    s32 digits;
    s32 mark;

    row *= 8;
    sign.x = x;
    sign.y = y;
    sign.roll = 0;
    sign.pitch = 0;
    sign.yaw = 0;
    sign.scale = 1.0f;
    sign.z = 0.0f;
    if (small == 0) {
        toUnits = 11;
        toMark = 10;
        fromMark = 10;
        markDown = 2;
        digits = ASSET_BIG_DIGITS;
        mark = ASSET_BIG_COLON;
    } else {
        toUnits = 10;
        toMark = 8;
        fromMark = 7;
        markDown = 0;
        digits = ASSET_SMALL_DIGITS;
        mark = ASSET_SMALL_COLON;
    }
    sign.asset = digits;
    sign.frame = minutes / 10;
    hudDrawElement(&sign, owner, row + 0);
    sign.x += toUnits;
    sign.frame = minutes % 10;
    hudDrawElement(&sign, owner, row + 1);
    sign.x += toMark;
    sign.y += markDown;
    sign.asset = mark;
    sign.frame = 0;
    hudDrawElement(&sign, owner, row + 2);
    sign.x += fromMark;
    sign.y -= markDown;
    sign.asset = digits;
    sign.frame = seconds / 10;
    hudDrawElement(&sign, owner, row + 3);
    sign.x += toUnits;
    sign.frame = seconds % 10;
    hudDrawElement(&sign, owner, row + 4);
    sign.x += toMark;
    sign.y += markDown;
    sign.asset = mark;
    sign.frame = 0;
    hudDrawElement(&sign, owner, row + 5);
    sign.x += fromMark;
    sign.y -= markDown;
    sign.asset = digits;
    sign.frame = hundredths / 10;
    hudDrawElement(&sign, owner, row + 6);
    sign.x += toUnits;
    sign.frame = hundredths % 10;
    hudDrawElement(&sign, owner, row + 7);
}

/* @implements 0x800A83B4 us hudLoadMap
   WHAT IT DOES: loads the level's map and notes its colour and size
   HOW: LevelModel.minimapId is the sprite's number; minimap is NULL until now
   WAITS: no
   entry: the level's model; exit: nothing */
void hudLoadMap(LevelModel *level) {
    s32 unused;

    gHudMapR = ((u32) level->minimapColour >> 16) & 0xFF;
    gHudMapG = ((u32) level->minimapColour >> 8) & 0xFF;
    gHudMapB = level->minimapColour & 0xFF;
    spriteInfo(level->minimapId, &gHudMapWidth, &gHudMapHeight, &unused, &unused, &unused);
    spriteFrameInfo(level->minimapId, 0, &gHudMapLeft, &gHudMapTop, &unused);
    level->minimap = spriteLoad(level->minimapId, 1);
}

/* @implements 0x800A8458 us hudGetMapMode
   WHAT IT DOES: tells whether the map is shown with the present number of players
   HOW: gHudShowsMap
   WAITS: no
   entry: nothing; exit: 1 for the map */
s8 hudGetMapMode(void) {
    return gHudShowsMap[gHudLayout];
}
