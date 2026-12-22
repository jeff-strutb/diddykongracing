/* trophyrankings.c: after each round of a trophy race: the order of the round, then the points, added
 * up one by one; after the last round the trophies of the world.
 */
#include "menuscreens.h"

void menuSpritesLoad(s16 *sprites);
s32 joypadNew(s32 player);

/* gMenuStage */
#define STAGE_ORDER 0                   /* the order of the round */
#define STAGE_TURN 1                    /* the rankings come in */
#define STAGE_POINTS 2                  /* the points are counted */
#define STAGE_LEAVE 3

#define MENU_TROPHY_ROUND 20
#define MENU_TRACK_SELECT 15
#define MENU_CUTSCENE 23
#define TROPHY_CUTSCENES 31             /* assetGet: three to a world */
#define RESULT_LOBBY 0x200              /* with the level to go to */
#define RESULT_TRACKS 261

#define TEXT_TROPHY_CEREMONY 145

extern MenuElement gTrophyElements[];   /* two titles, then for each racer portrait, place and points */
extern s16 *gTrophyPlaces[];            /* by the number of racers: the x of their elements, the y;
                                           from 16 on for PAL */
extern s32 gTrophyPoints[8];            /* 9 7 5 3 1 0 0 0 */
extern s32 gTrophyRacers;               /* how many are shown */
extern s32 gTrophyLastRound;            /* the round just raced */
extern s32 gTrophyToAdd[8];             /* points each racer still gets */
extern u8 gTrophyOrder[8];              /* the racer at each place of the round */
extern u8 gTrophyOrderHuman[8];         /* whether a player is there */
u8 gTrophyRanking[8];            /* the racer at each place by points */
extern u8 gTrophyRankingHuman[8];
extern s8 gTrophyWinners[8];            /* the characters of the players who take the trophy, -1 */
extern s16 gTrophyRankingsTextures[];                /* textures */
extern s16 gTrophyRankingsSprites[];                /* sprites */

/* @implements 0x80098774 us trophyRankingsSetUp
   WHAT IT DOES: fills the elements with the order of the round or with the rankings
   HOW: from five racers on there are two columns, the second comes from above and leaves below
   WAITS: no
   entry: 0 the order, 1 the rankings; exit: gTrophyElements */
void trophyRankingsSetUp(s32 rankings) {
    GameState *state;
    char *title;
    s16 *x;
    s16 *y;
    s32 element;
    s32 height;
    s32 i;
    s32 j;

    state = gameStateGet();
    if (rankings) {
        title = gMenuText[TEXT_RANKINGS];
    } else {
        title = gMenuText[TEXT_RACE_ORDER];
    }
    gTrophyElements[0].content.text = title;
    gTrophyElements[1].content.text = title;
    i = (gTrophyRacers - 1) << 1;
    height = 240;
    if (osTvType == 0) {
        i += 16;
        height = 264;
    }
    x = gTrophyPlaces[i];
    i++;
    y = gTrophyPlaces[i];
    element = 2;
    if (x != NULL && y != NULL) {
        for (i = 0; i < gTrophyRacers; i++) {
            for (j = 0; j < 3; j++) {
                gTrophyElements[element + j].fromX = *x;
                gTrophyElements[element + j].x = *x;
                gTrophyElements[element + j].toX = *x++;
                if (gTrophyRacers >= 5 && i >= (gTrophyRacers >> 1)) {
                    gTrophyElements[element + j].fromY = *y - height;
                    gTrophyElements[element + j].y = *y;
                    gTrophyElements[element + j].toY = *y++ + height;
                } else {
                    gTrophyElements[element + j].fromY = *y + height;
                    gTrophyElements[element + j].y = *y;
                    gTrophyElements[element + j].toY = *y++ - height;
                }
            }
            if (gTrophyRacers & 3) {
                j = i;
                if (i >= 3) {
                    j = i - 3;
                }
            } else {
                j = i & 3;
            }
            gTrophyElements[element + 2].g = 255 - (j * 64);
            if (rankings) {
                gTrophyElements[element].content.texture = gPortraits[state->racers[gTrophyRanking[i]].character];
                gTrophyElements[element + 2].content.number = &state->racers[gTrophyRanking[i]].points;
            } else {
                gTrophyElements[element].content.texture = gPortraits[state->racers[gTrophyOrder[i]].character];
                gTrophyElements[element + 2].content.number = &gTrophyPoints[i];
            }
            element += 3;
        }
    }
    gTrophyElements[element].content.any = NULL;
}

/* @implements 0x80098A24 us trophyRankingsInit
   WHAT IT DOES: ends a round: goes on to the next that has a track, sorts the racers by their points
        with those of the round and shows the order of the round
   HOW: a bubble sort; the points are only added on the screen, so the sums are made here
   BUG: before the last round three lines are counted, two are set
   WAITS: for the ROM
   entry: nothing; exit: the screen's state */
void trophyRankingsInit(void) {
    s32 i;
    s32 j;
    s32 points[8];
    s32 swap;
    GameState *state;
    s8 *table;

    state = gameStateGet();
    table = assetGet(TROPHY_TABLE);
    gMenuStage = STAGE_ORDER;
    gMenuDelay = 0;
    gMenuBlink = 0;
    gMenuCounter = 0;
    menuInputStart();
    menuTexturesLoad(gTrophyRankingsTextures);
    menuSpritesLoad(gTrophyRankingsSprites);
    gTrophyLastRound = gTrophyRound;
    do {
        gTrophyRound++;
    } while (gTrophyRound < TROPHY_ROUNDS && table[((gTrophyWorld - 1) * 6) + gTrophyRound] == -1);
    if (gTrophyRound < TROPHY_ROUNDS) {
        gPostRaceOptions[0] = gMenuText[TEXT_CONTINUE];
        gPostRaceOptions[1] = gMenuText[TEXT_QUIT_TROPHY_RACE];
        gPostRaceOptionCount = 3;
    } else {
        gPostRaceOptions[0] = gMenuText[TEXT_TROPHY_CEREMONY];
        gPostRaceOptionCount = 1;
    }
    gPakController = 0;
    menuSetPortraits();
    if (gMenuControllers >= 3) {
        gTrophyRacers = gMenuControllers;
    } else if (gMenuControllers == 2 || menuIsTwoPlayerAdventure()) {
        gTrophyRacers = menuRacerCount();
    } else {
        gTrophyRacers = 8;
    }
    for (i = 0; i < gTrophyRacers; i++) {
        for (j = 0; j < gTrophyRacers; j++) {
            if (i == state->racers[j].startPosition) {
                gTrophyOrder[i] = j;
                if (j < gMenuControllers) {
                    gTrophyOrderHuman[i] = 1;
                } else {
                    gTrophyOrderHuman[i] = 0;
                }
            }
        }
    }
    for (i = 0; i < gTrophyRacers; i++) {
        gTrophyToAdd[i] = gTrophyPoints[state->racers[i].startPosition];
    }
    for (i = 0; i < gTrophyRacers; i++) {
        gTrophyRanking[i] = i;
        points[i] = state->racers[i].points + gTrophyToAdd[i];
    }
    for (i = gTrophyRacers - 1; i > 0; i--) {
        for (j = 0; j < i; j++) {
            if (points[j] < points[j + 1]) {
                swap = points[j];
                points[j] = points[j + 1];
                points[j + 1] = swap;
                swap = gTrophyRanking[j];
                gTrophyRanking[j] = gTrophyRanking[j + 1];
                gTrophyRanking[j + 1] = swap;
            }
        }
    }
    if (menuIsTwoPlayerAdventure()) {
        j = 2;
    } else {
        j = gMenuControllers;
    }
    for (i = 0; i < gTrophyRacers; i++) {
        if (gTrophyRanking[i] < j) {
            gTrophyRankingHuman[i] = 1;
        } else {
            gTrophyRankingHuman[i] = 0;
        }
    }
    fontLoad(2);
    musicSetVoiceLimit(24);
    musicPlay(24);
    musicFade(256);
    trophyRankingsSetUp(0);
    menuElementsStart(gTrophyElements, 0.5f, 20.0f, 0.5f, 0, 0);
}

/* @implements 0x80098EBC us trophyRankingsDraw
   WHAT IT DOES: makes the players' portraits glow, and draws the elements while they stand
   HOW: not from three players on, then all are players
   WAITS: no
   entry: frames passed; exit: the elements' colours, gMenuDlist */
void trophyRankingsDraw(s32 updateRate) {
    s32 i;
    s32 glow;
    s32 shade;
    s32 stage;
    s32 element;

    gMenuBlink = (gMenuBlink + updateRate) & 0x3F;
    glow = gMenuBlink * 8;
    if (glow >= 256) {
        glow = 511 - glow;
    }
    for (i = 0, element = 2; i < gTrophyRacers; i++, element += 3) {
        shade = 255;
        if (gMenuControllers < 3) {
            stage = gMenuStage;
            if ((stage == STAGE_ORDER && gTrophyOrderHuman[i]) || (stage != STAGE_ORDER && gTrophyRankingHuman[i])) {
                shade = (glow >> 1) + 128;
            }
        }
        gTrophyElements[element].r = shade;
        gTrophyElements[element].g = shade;
        gTrophyElements[element].b = shade;
    }
    if (gMenuStage == STAGE_POINTS || gMenuStage == STAGE_LEAVE) {
        menuElementsDraw(1, gTrophyElements, 1.0f);
    }
}

/* @implements 0x80098FD4 us trophyRankingsLoop
   WHAT IT DOES: runs the rankings: order, points, then the next round, or after the last one the
        trophy of the best player and its cutscene
   HOW: a point goes over every ten frames, or all at once with A or START; the trophy is kept only
        when it is better than the one the world has
   BUG: without a player in the ranking the place would be read before it is set
   WAITS: no
   entry: frames passed; exit: 0 to stay, else what to go on with */
s32 trophyRankingsLoop(s32 updateRate) {
    s32 i;
    s32 count;
    s32 buttons;
    s32 old;
    s32 result;
    s32 changed;
    s32 place;
    s32 trophy;
    GameState *state;
    s32 character;

    result = 0;
    state = gameStateGet();
    if (gMenuDelay > -20 && gMenuDelay < 20) {
        trophyRankingsDraw(updateRate);
    }
    menuInputUpdate();
    switch (gMenuStage) {
        case STAGE_ORDER:
            if (menuElementsUpdate(updateRate)) {
                gMenuStage = STAGE_TURN;
                trophyRankingsSetUp(1);
                menuElementsStart(gTrophyElements, 0.5f, 0.0f, 0.0f, 0, 0);
            }
            break;
        case STAGE_TURN:
            if (menuElementsUpdate(updateRate)) {
                gMenuStage = STAGE_POINTS;
                menuElementsDraw(1, gTrophyElements, 1.0f);
            }
            break;
        case STAGE_POINTS:
            gMenuCounter += updateRate;
            if (gMenuCounter > 10) {
                gMenuCounter -= 10;
                changed = 0;
                for (i = 0; i < gTrophyRacers; i++) {
                    if (gTrophyToAdd[i] > 0) {
                        gTrophyToAdd[i]--;
                        state->racers[i].points++;
                        changed = 1;
                    }
                }
                if (changed) {
                    soundPlay(94, NULL);
                }
            }
            old = gPakController;
            buttons = 0;
            for (i = 0; i < gMenuControllers; i++) {
                buttons |= joypadNew(i);
                if (gMenuStickY[i] < 0) {
                    gPakController++;
                }
                if (gMenuStickY[i] > 0) {
                    gPakController--;
                }
            }
            if (gPakController < 0) {
                gPakController = 0;
            }
            if (gPakController >= gPostRaceOptionCount) {
                gPakController = gPostRaceOptionCount - 1;
            }
            if (old != gPakController) {
                soundPlay(SOUND_MOVE, NULL);
            }
            if (buttons & BUTTONS_ACCEPT) {
                musicFade(-128);
                transitionBegin(gFadeMenuOut);
                gMenuStage = STAGE_LEAVE;
                for (i = 0; i < gTrophyRacers; i++) {
                    state->racers[i].points += gTrophyToAdd[i];
                }
            }
            break;
        case STAGE_LEAVE:
            gMenuDelay += updateRate;
            if (gMenuDelay > 30) {
                trophyRankingsFree();
                textWindowHide(WINDOW_MENU);
                textWindowClear(WINDOW_MENU);
                if (gTrophyRound < TROPHY_ROUNDS) {
                    menuOpen(MENU_TROPHY_ROUND);
                } else {
                    count = 0;
                    for (i = 0; i < gTrophyRacers; i++) {
                        if (gTrophyRankingHuman[i]) {
                            character = state->racers[gTrophyRanking[i]].character;
                            if (count == 0) {
                                place = i;
                                gTrophyWinners[count] = character;
                                count++;
                            } else if (state->racers[gTrophyRanking[i]].points == state->racers[gTrophyRanking[place]].points) {
                                gTrophyWinners[count] = character;
                                count++;
                            }
                        }
                    }
                    if (gMenuControllers == 1 && !menuIsTwoPlayerAdventure()) {
                        count = 0;
                    }
                    gTrophyWinners[count] = -1;
                    if (gTracksMode == 1) {
                        if (place >= 3) {
                            menuOpen(MENU_TRACK_SELECT);
                        } else {
                            result = RESULT_TRACKS;
                        }
                    } else {
                        result = 1;
                        state->level = levelGetHub(state->world);
                        if (gTrophyFromLobby) {
                            gTrophyFromLobby = 0;
                            result = state->level | RESULT_LOBBY;
                            if (place < 3) {
                                i = (state->world - 1) << 1;
                                trophy = (3 - place) & 3;
                                count = (state->trophies >> i) & 3;
                                if (count < trophy) {
                                    state->trophies &= ~(3 << i);
                                    state->trophies |= trophy << i;
                                    saveRequestGameWrite(menuSaveSlot());
                                }
                            }
                        }
                    }
                    if (place < 3) {
                        cutsceneMenuSetList(assetGet(TROPHY_CUTSCENES), ((gTrophyWorld - 1) * 3) + place, result, 0, 0, gTrophyWinners);
                        result = 0;
                        menuOpen(MENU_CUTSCENE);
                    }
                    gTrophyWorld = 0;
                }
            }
            break;
    }
    gMenuIgnoreInput = 0;
    return result;
}

/* @implements 0x80099600 us trophyRankingsFree
   WHAT IT DOES: frees the rankings' textures and the large font
   HOW: by the list gTrophyRankingsTextures
   WAITS: no
   entry: nothing; exit: nothing */
void trophyRankingsFree(void) {
    menuTexturesFree(gTrophyRankingsTextures);
    fontFree(2);
}

/* @implements 0x8009962C us trophyRaceWorld
   WHAT IT DOES: answers which world's trophy race is on
   HOW: gTrophyWorld
   WAITS: no
   entry: nothing; exit: the world, 0 outside a trophy race */
s32 trophyRaceWorld(void) {
    return gTrophyWorld;
}
