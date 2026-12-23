/* postrace.c: what follows a race for one player or two: the picture shrinks, the order or the times
 * come in, new records are signed, and a menu offers to race again, to save the ghost or to leave.
 */
#include "menuscreens.h"
#include "assets.h"
#include "dkr_touch.h"
#include "netrace.h"

/* gMenuStage: the numbers are the cases of postRaceLoop */
#define STAGE_WAIT 0
#define STAGE_SHRINK 1
#define STAGE_TIMES 2
#define STAGE_ORDER 3
#define STAGE_SIGN 4
#define STAGE_RECORDS 5
#define STAGE_MENU 6
#define STAGE_BUTTON 7                  /* nothing to choose: wait for A or START */
#define STAGE_LEAVE 8

#define SHRINK_TICKS 60
#define MUSIC_AFTER_RACE 24

/* state->racers[0].newRecords after a time trial: what was beaten */
#define RECORD_LAPS 0x7F                /* a bit for each lap */
#define RECORD_RACE 0x80

/* what the loop tells the game */
#define POST_STAY 0
#define POST_LOBBY 1
#define POST_RESTART 2
#define POST_QUIT 4
#define POST_TRACKS 5
#define POST_RANKINGS 8
#define POST_TROPHY 10
#define POST_CHARACTERS 12
#define POST_CUTSCENE 13

/* what saving the ghost answered, as postRaceSetMessage takes it */
#define GHOST_NO_PAK 5
#define GHOST_SWAP_PAK 8

#define TEXTURE_STEP_FIRST 10           /* the console's frames waited before the first texture */
#define BACK_WORLDS 5                   /* trackselect.c: TRACK_WORLDS */
#define SPRITE_FRAME 4                  /* the frame round the picture */

extern MenuSprite gMenuSpritesStart[];         /* gMenuSprites as they start */
extern MenuElement gPostRaceTimes[];    /* the laps 3 to 5 and the race 6 */
extern MenuElement gPostRaceOrder[];    /* eight portraits, the winner's last */
extern MenuElement gPostRaceRecords[];  /* the best race 3 and the best lap 6, and who made them */
extern char gPostRaceTimeName[4];
extern char gPostRaceLapName[4];
extern char *gGhostMessageBadPak[];              /* messages about the ghost: lines, the last 0 */
extern char *gGhostMessagePakFull[];
extern char *gGhostMessageNoPak[];
extern char *gGhostMessageCorrupt[];
extern char *gGhostMessageInsertPak[];
extern char *gGhostMessageInsertRumble[];
extern char **gPostRaceMessage;         /* one of them, or 0 */
extern s32 gPostRaceMessageLines;
extern s8 gPostRaceKind;                /* above 0 the menu is left out; above 1 a cutscene follows */
extern s32 gPostRaceLoadStep;           /* below 0: all is loaded */
extern s32 gPostRaceCanSaveGhost;
extern s32 gPostRaceShrink;             /* ticks since the picture began to shrink */
extern s32 gPostRaceSaving;             /* above 0: ticks since the ghost was asked to be saved */
extern Texture *gPostRaceBackground;
extern Texture *gPostRaceBackground2;
extern s32 gPostRaceBackgroundShift;
extern s16 gTrackBackTextures[BACK_WORLDS][3]; /* for each world the background's two textures and a shift */
extern s32 gScreenWidth;                  /* the screen's size, and half of it */
extern s32 gScreenHeight;
extern s32 gScreenHalfWidth;
extern s32 gScreenHalfHeight;
extern s32 gFileNaming;
extern MenuTexture gPortraitKrunch[2], gPortraitBumper[2], gPortraitTiptup[2], gPortraitConker[2], gPortraitTimber[2];
extern MenuTexture gPortraitBanjo[2], gPortraitDrumstick[2], gPortraitPipsy[2], gPortraitTT[2], gPortraitDiddy[2];
extern char gPostRaceInitials[4];              /* the initials entered last, at first DKR */
extern s32 gPostRaceInitialsLetter;                  /* the letter the entry of names stands at */
extern s32 gPostRaceTakeName;                  /* take the initials from the player's name once */

static f32 sFrameStretch = 1.0f;        /* of the frame's model, up against across */

/* postRaceViewSet: puts the picture of the race where it is after some ticks of its shrinking, and its
   frame round it. It starts from the edges of the machine's window: the view is stretched to them, and
   the frame with it (screenGetStretch)
   entry: 0 the whole screen, to SHRINK_TICKS; exit: the view, the frame's place and size */
static void postRaceViewSet(s32 count) {
    s32 left;
    s32 top;
    s32 bottom;
    f32 wide;
    f32 tall;

    left = (count * 80) / SHRINK_TICKS;
    top = ((gScreenHalfHeight - ((gScreenHalfHeight * 4) / 5)) * count) / SHRINK_TICKS;
    bottom = gScreenHeight - (((gScreenHalfHeight - (gScreenHalfHeight / 5)) * count) / SHRINK_TICKS);
    screenSetBox(0, left, top, 320 - left, bottom);
    screenGetStretch(0, &wide, &tall);
    gMenuSprites[SPRITE_FRAME].trans.x = 0.0f;
    gMenuSprites[SPRITE_FRAME].trans.y = (gScreenHalfHeight - ((top + bottom) >> 1)) * tall;
    gMenuSprites[SPRITE_FRAME].trans.scale = gMenuSpritesStart[SPRITE_FRAME].trans.scale * (2.0f - (count / 60.0f)) * wide;
    sFrameStretch = tall / wide;
}

/* @implements 0x80094604 us menuSetPortraits
   WHAT IT DOES: puts the loaded portraits of the ten racers into their drawing lists
   HOW: gMenuTextures 50 to 59; two are the other way round
   WAITS: no
   entry: nothing; exit: the lists gPortraits points to */
void menuSetPortraits(void) {
    gPortraitKrunch[0].texture = gMenuTextures[50];
    gPortraitBumper[0].texture = gMenuTextures[51];
    gPortraitTiptup[0].texture = gMenuTextures[52];
    gPortraitTimber[0].texture = gMenuTextures[54];
    gPortraitConker[0].texture = gMenuTextures[53];
    gPortraitBanjo[0].texture = gMenuTextures[55];
    gPortraitDrumstick[0].texture = gMenuTextures[56];
    gPortraitPipsy[0].texture = gMenuTextures[57];
    gPortraitTT[0].texture = gMenuTextures[58];
    gPortraitDiddy[0].texture = gMenuTextures[59];
}

/* @implements 0x80094688 us postRaceInit
   WHAT IT DOES: lists what the menu after the race offers and puts the world's background behind it
   HOW: one player outside a trophy race gets the menu, everyone else only waits for a button
   WAITS: no
   entry: gPostRaceKind, a number not used; exit: the screen's state */
void postRaceInit(s32 kind, s32 arg1) {
    s32 world;
    LevelHeader *header;

    if (netRaceIsOn()) {
        raceOpenAfterMenu(kind);        /* (src/net/netrace.c sees that the race is decided) */
        return;
    }
    rumbleEnable(0);
    header = levelGetHeader();
    gPostRaceKind = kind;
    if (menuIsTwoPlayerAdventure()) {
        trackSetViewportLayout(0);
    }
    gPostRaceCanSaveGhost = 0;
    if (gMenuControllers == 1 && gTrophyWorld == 0) {
        if (menuIsTracksMode() == 1) {
            gPostRaceOptions[0] = gMenuText[TEXT_TRY_AGAIN];
            gPostRaceOptions[1] = gMenuText[TEXT_SELECT_TRACK];
            gPostRaceOptions[2] = gMenuText[TEXT_SELECT_CHARACTER];
            gPostRaceOptionCount = 3;
            gPostRaceCanSaveGhost = 1;
        } else {
            if (kind == 0) {
                gPostRaceOptions[0] = gMenuText[TEXT_TRY_AGAIN];
                gPostRaceOptionCount = 1;
            } else {
                gPostRaceOptionCount = 0;
            }
            gPostRaceOptions[gPostRaceOptionCount++] = gMenuText[TEXT_RETURN_TO_LOBBY];
        }
        gPostRaceOptions[gPostRaceOptionCount++] = gMenuText[TEXT_QUIT];
        gMenuStage = STAGE_WAIT;
    } else {
        gMenuStage = STAGE_BUTTON;
    }
    gFileNaming = 0;
    gMenuBlink = 0;
    gMenuCounter = 0;
    gMenuDelay = 0;
    gMenuChoice = 0;
    gPakController = 0;
    gMenuIgnoreInput = 1;
    gPostRaceLoadStep = -1;
    gMenuConfirm = CONFIRM_NONE;
    gPostRaceMessage = NULL;
    gPostRaceSaving = 0;
    if (header->raceType & RACE_CHALLENGE) {
        gMenuIgnoreInput = 240;
    }
    if (gPostRaceKind != 0) {
        gMenuStage = STAGE_LEAVE;
        gMenuDelay = 100;
    }
    if (gameGetMode()) {
        gMenuStage = STAGE_BUTTON;
    }
    menuInputStart();
    raceOpenAfterMenu(kind);
    gScreenWidth = videoGetSize();
    gScreenHeight = (gScreenWidth >> 16) & 0xFFFF;
    gScreenWidth &= 0xFFFF;
    gScreenHalfWidth = gScreenWidth >> 1;
    gScreenHalfHeight = gScreenHeight >> 1;
    if (gMenuControllers == 1 && gTrophyWorld == 0) {
        gPostRaceLoadStep = 0;
        world = header->world - 1;
        if (gTrackBackTextures[world][0] != -1) {
            menuTextureLoad(gTrackBackTextures[world][0]);
            gPostRaceBackground = gMenuTextures[gTrackBackTextures[world][0]];
        } else {
            gPostRaceBackground = NULL;
        }
        if (gTrackBackTextures[world][1] != -1) {
            menuTextureLoad(gTrackBackTextures[world][1]);
            gPostRaceBackground2 = gMenuTextures[gTrackBackTextures[world][1]];
        } else {
            gPostRaceBackground2 = NULL;
        }
        gPostRaceBackgroundShift = gTrackBackTextures[world][2];
        if (!gameGetMode()) {
            backgroundSetTextures(gPostRaceBackground, gPostRaceBackground2, gPostRaceBackgroundShift);
        }
        screenTurnOn(0, 1);
        /* only the view: the frame's sprite is loaded some ticks from now (postRaceLoadStep) */
        screenSetBox(0, 0, 0, gScreenWidth, gScreenHeight);
    }
    audioSetMuteMode(2);
}

/* @implements 0x80094A5C us postRaceLoadStep
   WHAT IT DOES: loads one texture of the screen in each of the console's frames, then sets up the order of the race
   HOW: list gPostRaceTextures by gPostRaceLoadStep; in the two player adventure the order moves down one
        place, so that seven portraits are left between empty ones
   WAITS: no
   entry: nothing; exit: gPostRaceLoadStep, below 0 when done */
void postRaceLoadStep(void) {
    s32 i;
    s32 j;
    GameState *state;

    if (gPostRaceLoadStep >= 0 && gTickWhole) {
        if (gPostRaceLoadStep < TEXTURE_STEP_FIRST) {
            gPostRaceLoadStep++;
        } else if (gPostRaceTextures[gPostRaceLoadStep - TEXTURE_STEP_FIRST] == -1) {
            menuSpritesLoad(gPostRaceSprites);
            menuSetPortraits();
            state = gameStateGet();
            gPostRaceTimes[0].content.texture = gPortraits[state->racers[state->bestRacers[0]].character];
            if (!timeTrialIsChosen()) {
                for (i = 0; i < MAX_RACERS; i++) {
                    for (j = 0; j < MAX_RACERS; j++) {
                        if (i == state->racers[j].startPosition) {
                            gPostRaceOrder[7 - i].content.texture = gPortraits[state->racers[j].character];
                        }
                    }
                }
                if (menuIsTwoPlayerAdventure()) {
                    for (i = 0; i < 6; i++) {
                        gPostRaceOrder[i + 1].content.texture = gPostRaceOrder[i + 2].content.texture;
                    }
                    gPostRaceOrder[7].content.texture = gElementHidden;
                    gPostRaceOrder[0].content.texture = gElementHidden;
                }
            }
            gPostRaceLoadStep = -1;
        } else {
            menuTextureLoad(gPostRaceTextures[gPostRaceLoadStep - TEXTURE_STEP_FIRST]);
            gPostRaceLoadStep++;
        }
    }
}

/* @implements 0x80094C14 us postRaceUpdateMusic
   WHAT IT DOES: fades the race's music out after four seconds and starts the menu's a second later
   HOW: gMenuCounter, below 0 when that is over; gMenuChoice is 1 after the fade began
   WAITS: no
   entry: frames passed; exit: the counters */
void postRaceUpdateMusic(s32 updateRate) {
    gMenuBlink = (gMenuBlink + updateRate) & 0x3F;
    gPostRaceShrink += updateRate;
    if (gMenuCounter >= 0) {
        gMenuCounter += updateRate;
        switch (gMenuChoice) {
            case 0:
                if (gMenuCounter > 240) {
                    musicFade(-256);
                    gMenuChoice = 1;
                }
                break;
            case 1:
                if (gMenuCounter > 300) {
                    musicSetVoiceLimit(MUSIC_AFTER_RACE);
                    musicPlay(MUSIC_AFTER_RACE);
                    musicFade(256);
                }
                break;
        }
        if (gMenuCounter > 300) {
            gMenuCounter = -1;
        }
    }
}

/* @implements 0x80094D28 us postRaceDraw
   WHAT IT DOES: draws the stage the screen is at: the shrinking picture, the glow of what is new
        among times, order and records, or the menu in text window 7
   HOW: the times, the order and the records themselves are drawn by the elements' own code
   WAITS: no
   entry: frames passed (not used); exit: gMenuDlist */
void postRaceDraw(s32 updateRate) {
    GameState *state;
    s32 count;                  /* ticks, lines, a line; the menu's middle; how bright a line is */
    s32 top;
    s32 size;                   /* the height of a line of the menu */
    s32 gap;
    s32 glow;
    s32 i;
    s32 place;
    s32 colour;
    s32 lap;

    state = gameStateGet();
    if (gMenuControllers == 1) {
        cameraDrawFlat(&gMenuDlist, &gMenuMtx);
    }
    screenTurnOff(0, 1);
    glow = gMenuBlink * 8;
    if (glow >= 256) {
        glow = 511 - glow;
    }
    switch (gMenuStage) {
        case STAGE_SHRINK:
            count = gPostRaceShrink;
            if (count > SHRINK_TICKS) {
                count = SHRINK_TICKS;
            }
            postRaceViewSet(count);
            break;
        case STAGE_TIMES:
            for (i = 0; i < 3; i++) {
                if (state->isTimeTrial && (state->racers[0].newRecords & (1 << i))) {
                    gPostRaceTimes[i + 3].g = 192 - ((glow * 3) >> 2);
                    gPostRaceTimes[i + 3].b = 255 - glow;
                } else {
                    gPostRaceTimes[i + 3].g = 192;
                    gPostRaceTimes[i + 3].b = 255;
                }
            }
            if (state->isTimeTrial && (state->racers[0].newRecords & RECORD_RACE)) {
                gPostRaceTimes[6].r = (glow >> 1) + 128;
                gPostRaceTimes[6].g = 255 - glow;
                gPostRaceTimes[6].b = 255 - glow;
            } else {
                gPostRaceTimes[6].r = 128;
                gPostRaceTimes[6].g = 255;
                gPostRaceTimes[6].b = 255;
            }
            break;
        case STAGE_ORDER:
            for (i = 0; i < MAX_RACERS; i++) {
                colour = 255;
                place = i;
                if (menuIsTwoPlayerAdventure()) {
                    place--;
                    if (place == state->racers[1].startPosition) {
                        colour = (glow >> 1) + 128;
                    }
                }
                if (place == state->racers[0].startPosition) {
                    colour = (glow >> 1) + 128;
                }
                gPostRaceOrder[7 - i].r = colour;
                gPostRaceOrder[7 - i].g = colour;
                gPostRaceOrder[7 - i].b = colour;
            }
            break;
        case STAGE_RECORDS:
            if (state->isTimeTrial && (state->racers[0].newRecords & RECORD_LAPS)) {
                gPostRaceRecords[6].r = 255;
                gPostRaceRecords[6].g = 192 - ((glow * 3) >> 2);
                gPostRaceRecords[6].b = 255 - glow;
            } else {
                gPostRaceRecords[6].r = 255;
                gPostRaceRecords[6].g = 192;
                gPostRaceRecords[6].b = 255;
            }
            if (state->isTimeTrial && (state->racers[0].newRecords & RECORD_RACE)) {
                gPostRaceRecords[3].r = (glow >> 1) + 128;
                gPostRaceRecords[3].g = 255 - glow;
                gPostRaceRecords[3].b = 255 - glow;
            } else {
                gPostRaceRecords[3].r = 128;
                gPostRaceRecords[3].g = 255;
                gPostRaceRecords[3].b = 255;
            }
            break;
        case STAGE_MENU:
            textWindowHideSprites(WINDOW_MENU);
            textWindowClear(WINDOW_MENU);
            textWindowSetFont(WINDOW_MENU, 0);
            textWindowSetBackColour(WINDOW_MENU, 0, 0, 0, 0);
            if (gPostRaceSaving != 0) {
                count = 1;
            } else if (gPostRaceMessage != NULL) {
                count = gPostRaceMessageLines;
            } else {
                count = gPostRaceOptionCount;
            }
            if (count >= 5) {
                gap = 2;
                size = 13;
            } else {
                gap = 0;
                size = 16;
            }
            if (dkr_touch_shown()) {
                gap = 0;
                size = TOUCH_STEP;
                if (gPostRaceSaving == 0 && gPostRaceMessage == NULL && gMenuConfirm != CONFIRM_NONE) {
                    count = 3;
                }
            }
            top = ((count * size) + 1) >> 1;
            count = dkr_touch_shown() ? 234 - top : 192;
            textWindowSetBox(WINDOW_MENU, 0, count - top - gap - 4, 320, count + top + gap + 4);
            menuTouchText();
            textWindowSetFill(WINDOW_MENU, 64, 64, 255, 0);
            textWindowSetColour(WINDOW_MENU, 255, 0, 255, 64, 255);
            if (gPostRaceSaving != 0) {
                textWindowAdd(WINDOW_MENU, TEXT_CENTRE, 12, gMenuText[TEXT_PLEASE_WAIT], 1, ALIGN_CENTRE);
            } else if (gPostRaceMessage != NULL) {
                top = 12;
                for (count = 0; count < gPostRaceMessageLines; count++) {
                    textWindowAdd(WINDOW_MENU, TEXT_CENTRE, top, gPostRaceMessage[count], 1, ALIGN_CENTRE);
                    top += size;
                }
            } else if (gMenuConfirm != CONFIRM_NONE) {
                top -= menuGrown(24);
                textWindowAdd(WINDOW_MENU, TEXT_CENTRE, top + menuGrown(8), gMenuText[TEXT_QUIT_GAME_SURE], 1, ALIGN_CENTRE);
                count = 0;
                if (gMenuConfirm == CONFIRM_OK) {
                    count = glow;
                }
                textWindowSetColour(WINDOW_MENU, 255, 255, 255, count, 255);
                count = 0;
                dkr_touch_pick(CONFIRM_OK, DKR_THEN_A);
                textWindowAdd(WINDOW_MENU, TEXT_CENTRE, top + menuGrown(26), gMenuText[TEXT_OK], 1, ALIGN_CENTRE);
                if (gMenuConfirm == CONFIRM_CANCEL) {
                    count = glow;
                }
                textWindowSetColour(WINDOW_MENU, 255, 255, 255, count, 255);
                dkr_touch_pick(CONFIRM_CANCEL, DKR_THEN_A);
                textWindowAdd(WINDOW_MENU, TEXT_CENTRE, top + menuGrown(26) + size, gMenuText[TEXT_CANCEL], 1, ALIGN_CENTRE);
            } else {
                top = 12;
                for (count = 0; count < gPostRaceOptionCount; count++) {
                    if (count == gPakController) {
                        textWindowSetColour(WINDOW_MENU, 255, 255, 255, glow, 255);
                    } else {
                        textWindowSetColour(WINDOW_MENU, 255, 255, 255, 0, 255);
                    }
                    dkr_touch_pick(count, DKR_THEN_A);
                    textWindowAdd(WINDOW_MENU, 160, top, gPostRaceOptions[count], 1, ALIGN_CENTRE);
                    top += size;
                }
            }
            fontSetSize(1.0f);
            textWindowShow(WINDOW_MENU);
            break;
    }
    if (!gameGetMode() && gMenuControllers == 1 && gTrophyWorld == 0) {
        screenTurnOn(0, 1);
        gMenuModelStretch = sFrameStretch;
        if (gMenuStage > STAGE_WAIT) {
            menuKey(gMenuDlist++, MENU_KEY_OWN);
            menuSpriteDraw(SPRITE_FRAME);
            menuKey(gMenuDlist++, MENU_KEY_REST);
        }
        gMenuModelStretch = 1.0f;
    }
}

/* @implements 0x80095624 us postRaceSetMessage
   WHAT IT DOES: chooses the message about saving the ghost and counts its lines
   HOW: by the controller pak's answer
   WAITS: no
   entry: the answer, its low byte counts; exit: gPostRaceMessage */
void postRaceSetMessage(s32 message) {
    switch (message & 0xFF) {
        case 1:
        case 5: gPostRaceMessage = gGhostMessageNoPak; break;
        case 4:
        case 6: gPostRaceMessage = gGhostMessagePakFull; break;
        case 7:
            gPostRaceMessage = gGhostMessageInsertPak;
            break;
        case 8:
            gPostRaceMessage = gGhostMessageInsertRumble;
            break;
        case 9:
            gPostRaceMessage = gGhostMessageCorrupt;
            break;
        default:
            gPostRaceMessage = gGhostMessageBadPak;
            break;
    }
    gPostRaceMessageLines = 0;
    while (gPostRaceMessage[gPostRaceMessageLines] != NULL) {
        gPostRaceMessageLines++;
    }
}

/* @implements 0x80095728 us postRaceLoop
   WHAT IT DOES: runs the screen after a race, stage by stage, and answers what comes next
   HOW: a switch on gMenuStage; saving the ghost waits five of the console's frames so that its message is seen; a
        cutscene kind 9 starts another list than the rest
   WAITS: for the controller pak
   entry: the lists drawn into, frames passed; exit: a POST_ number, 0 to stay */
s32 postRaceLoop(Gfx **dlist, Mtx **mtx, Vertex **vertices, s32 updateRate) {
    s32 back;
    s32 accept;
    s32 moved;
    s32 i;
    s32 result;
    s32 buttons;
    s32 old;
    s32 players;
    GameState *state;
    RacerSetup *racer;
    char *option;

    back = 0;
    accept = 0;
    moved = 0;
    result = POST_STAY;
    gMenuDlist = *dlist;
    gMenuMtx = *mtx;
    gMenuVertices = *vertices;
    state = gameStateGet();
    players = gMenuControllers;
    if (menuIsTwoPlayerAdventure()) {
        players = 2;
    }
    if (gPostRaceCanSaveGhost != 0) {
        if (ghostCanBeSaved()) {
            gPostRaceOptions[gPostRaceOptionCount - 1] = gMenuText[TEXT_SAVE_GHOST];
            gPostRaceOptions[gPostRaceOptionCount++] = gMenuText[TEXT_QUIT];
        }
        gPostRaceCanSaveGhost = 0;
    }
    postRaceLoadStep();
    postRaceUpdateMusic(updateRate);
    if (gMenuDelay < 20 && gPostRaceKind == 0) {
        if (gPostRaceLoadStep < 0) {
            postRaceDraw(updateRate);
        }
    } else {
        backgroundSetTextures(NULL, NULL, 0);
    }
    menuInputUpdate();
    buttons = 0;
    if (!gMenuIgnoreInput && gPostRaceLoadStep < 0) {
        for (i = 0; i < players; i++) {
            buttons |= joypadNew(i);
        }
    }
    if (dkr_touch_picked() >= 0 && gMenuStage == STAGE_MENU && gPostRaceSaving == 0 && gPostRaceMessage == NULL) {
        if (gMenuConfirm != CONFIRM_NONE) {
            gMenuConfirm = dkr_touch_picked();
        } else {
            gPakController = dkr_touch_picked();
        }
    }
    switch (gMenuStage) {
        case STAGE_WAIT:
            if (buttons & BUTTONS_ACCEPT) {
                gMenuStage = STAGE_SHRINK;
                gPostRaceShrink = 0;
            }
            break;
        case STAGE_SHRINK:
            if (gPostRaceShrink > SHRINK_TICKS || (buttons & BUTTONS_ACCEPT)) {
                postRaceViewSet(SHRINK_TICKS);
                if (levelGetRaceType(state->level) & RACE_CHALLENGE) {
                    gMenuStage = STAGE_MENU;
                } else if (state->isTimeTrial == 0) {
                    menuElementsStart(gPostRaceOrder, 0.5f, 15.0f, 0.5f, 0, 0);
                    gMenuStage = STAGE_ORDER;
                } else {
                    racer = &state->racers[state->bestRacers[0]];
                    gPostRaceTimes[3].content.time = &racer->lapTimes[0];
                    gPostRaceTimes[4].content.time = &racer->lapTimes[1];
                    gPostRaceTimes[5].content.time = &racer->lapTimes[2];
                    gPostRaceTimes[6].content.time = &racer->raceTime;
                    menuElementsStart(gPostRaceTimes, 0.5f, 15.0f, 0.5f, 0, 0);
                    gMenuStage = STAGE_TIMES;
                }
            }
            break;
        case STAGE_TIMES:
            if (menuElementsUpdate(updateRate)) {
                if (gTrophyWorld != 0) {
                    musicFade(-128);
                    transitionBegin(gFadeMenuOut);
                    gMenuStage = STAGE_LEAVE;
                } else if (state->isTimeTrial) {
                    gPostRaceRecords[3].content.time = &state->recordsD[gTrackVehicles[0]][state->level];
                    gPostRaceRecords[6].content.time = &state->recordsB[gTrackVehicles[0]][state->level];
                    nameUnpack(state->recordsC[gTrackVehicles[0]][state->level], gPostRaceTimeName, 3);
                    nameUnpack(state->recordsA[gTrackVehicles[0]][state->level], gPostRaceLapName, 3);
                    if (state->racers[0].newRecords != 0) {
                        gMenuStage = STAGE_SIGN;
                        if (gTracksMode == 0 && gPostRaceTakeName != 0) {
                            nameUnpack(state->playerName, gPostRaceInitials, 3);
                            gPostRaceTakeName = 0;
                        }
                        nameEntryStart(196, 160, 120, 2, &gPostRaceInitialsLetter, gPostRaceInitials, 3);
                    } else {
                        menuElementsStart(gPostRaceRecords, 0.5f, 15.0f, 0.5f, 0, 0);
                        gMenuStage = STAGE_RECORDS;
                    }
                } else {
                    gMenuStage = STAGE_ORDER;
                    menuElementsStart(gPostRaceOrder, 0.5f, 15.0f, 0.5f, 0, 0);
                }
            }
            break;
        case STAGE_ORDER:
            if (menuElementsUpdate(updateRate)) {
                gMenuStage = STAGE_MENU;
            }
            break;
        case STAGE_SIGN:
            if (nameEntryLoop(updateRate)) {
                if (state->racers[0].newRecords & RECORD_LAPS) {
                    state->recordsA[gTrackVehicles[0]][state->level] = namePack(gPostRaceInitials, 3);
                    nameUnpack(state->recordsA[gTrackVehicles[0]][state->level], gPostRaceLapName, 3);
                }
                if (state->racers[0].newRecords & RECORD_RACE) {
                    state->recordsC[gTrackVehicles[0]][state->level] = namePack(gPostRaceInitials, 3);
                    nameUnpack(state->recordsC[gTrackVehicles[0]][state->level], gPostRaceTimeName, 3);
                }
                menuElementsStart(gPostRaceRecords, 0.5f, 15.0f, 0.5f, 0, 0);
                gMenuStage = STAGE_RECORDS;
            }
            break;
        case STAGE_RECORDS:
            if (menuElementsUpdate(updateRate)) {
                gMenuStage = STAGE_MENU;
            }
            break;
        case STAGE_MENU:
            if (gPostRaceSaving != 0) {
                gPostRaceSaving++;
                if (gPostRaceSaving >= tickCount(5)) {
                    audioSetMuteMode(3);
                    back = ghostSave(0);
                    if ((back & 0xFF) == GHOST_NO_PAK) {
                        back = ghostSave(0);
                    }
                    audioSetMuteMode(2);
                    if (back != 0) {
                        postRaceSetMessage(back);
                        back = 1;
                    } else {
                        if (gPostRaceMessage == gGhostMessageInsertPak) {
                            postRaceSetMessage(GHOST_SWAP_PAK);
                        } else {
                            gPostRaceMessage = NULL;
                        }
                        gPostRaceOptions[gPakController] = gMenuText[TEXT_QUIT];
                        gPakController = 0;
                        gPostRaceOptionCount--;
                    }
                    gPostRaceSaving = 0;
                }
            } else if (gPostRaceMessage != NULL) {
                if (buttons & BUTTONS_ACCEPT) {
                    accept = 1;
                    if (gPostRaceMessage == gGhostMessageInsertPak) {
                        gPostRaceSaving = 1;
                    } else {
                        gPostRaceMessage = NULL;
                    }
                } else if (buttons & CONT_B) {
                    gPostRaceMessage = NULL;
                    back = 1;
                }
            } else if (gMenuConfirm != CONFIRM_NONE) {
                if (buttons & BUTTONS_ACCEPT) {
                    if (gMenuConfirm == CONFIRM_OK) {
                        accept = 1;
                        musicFade(-128);
                        transitionBegin(gFadeMenuOut);
                        gMenuStage = STAGE_LEAVE;
                    } else {
                        back = 1;
                        gMenuConfirm = CONFIRM_NONE;
                    }
                } else if (buttons & CONT_B) {
                    back = 1;
                    gMenuConfirm = CONFIRM_NONE;
                } else {
                    old = gMenuConfirm;
                    for (i = 0; i < players; i++) {
                        if (gMenuStickY[i] > 0 && gMenuConfirm == CONFIRM_CANCEL) {
                            gMenuConfirm = CONFIRM_OK;
                        }
                        if (gMenuStickY[i] < 0 && gMenuConfirm == CONFIRM_OK) {
                            gMenuConfirm = CONFIRM_CANCEL;
                        }
                    }
                    if (old != gMenuConfirm) {
                        moved = 1;
                    }
                }
            } else if (buttons & BUTTONS_ACCEPT) {
                accept = 1;
                option = gPostRaceOptions[gPakController];
                if (option == gMenuText[TEXT_SAVE_GHOST]) {
                    gPostRaceSaving = 1;
                } else if (option == gMenuText[TEXT_QUIT]) {
                    gMenuConfirm = CONFIRM_CANCEL;
                } else {
                    musicFade(-128);
                    transitionBegin(gFadeMenuOut);
                    gMenuStage = STAGE_LEAVE;
                }
            } else {
                old = gPakController;
                for (i = 0; i < players; i++) {
                    if (gMenuStickY[i] < 0 && gPakController < gPostRaceOptionCount - 1) {
                        gPakController++;
                    }
                    if (gMenuStickY[i] > 0 && gPakController > 0) {
                        gPakController--;
                    }
                }
                if (old != gPakController) {
                    moved = 1;
                }
            }
            if (back) {
                soundPlay(SOUND_BACK, NULL);
            } else if (accept) {
                soundPlay(SOUND_SELECT, NULL);
            } else if (moved) {
                soundPlay(SOUND_MOVE, NULL);
            }
            break;
        case STAGE_BUTTON:
            if (buttons & BUTTONS_ACCEPT) {
                musicFade(-128);
                transitionBegin(gFadeMenuOut);
                gMenuStage = STAGE_LEAVE;
            }
            break;
        case STAGE_LEAVE:
            gMenuDelay += updateRate;
            if (gMenuDelay > 30) {
                if (state->isTimeTrial) {
                    if (state->racers[0].newRecords & RECORD_LAPS) {
                        saveRequestTimesWrite();
                    }
                    if (state->racers[0].newRecords & RECORD_RACE) {
                        saveRequestLapsWrite();
                    }
                }
                screenTurnOff(0, 0);
                postRaceFree();
                textWindowHide(WINDOW_MENU);
                textWindowClear(WINDOW_MENU);
                if (gPostRaceKind >= 2) {
                    if (gPostRaceKind == 9) {
                        cutsceneMenuSetList(assetGet(ASSET_CUTSCENES), gPostRaceKind, 270, 0, 0, 0);
                    } else {
                        cutsceneMenuSetList(assetGet(ASSET_CUTSCENES), gPostRaceKind, 257, 0, 0, 0);
                    }
                    result = POST_CUTSCENE;
                } else if (gTrophyWorld != 0) {
                    result = POST_TROPHY;
                } else if (gMenuControllers >= 2) {
                    result = POST_RANKINGS;
                } else {
                    option = gPostRaceOptions[gPakController];
                    if (option == gMenuText[TEXT_TRY_AGAIN]) {
                        if (gTracksMode == 0 && levelNameSound(gameGetLevel()) != -1) {
                            soundPlayDelayed(levelNameSound(gameGetLevel()), NULL, 1.0f);
                        }
                        result = POST_RESTART;
                    } else if (option == gMenuText[TEXT_SELECT_TRACK]) {
                        result = POST_TRACKS;
                    } else if (option == gMenuText[TEXT_SELECT_CHARACTER]) {
                        result = POST_CHARACTERS;
                    } else if (option == gMenuText[TEXT_RETURN_TO_LOBBY]) {
                        result = POST_LOBBY;
                    } else {
                        result = POST_QUIT;
                    }
                }
            }
            break;
    }
    if (gMenuIgnoreInput > 0) {
        gMenuIgnoreInput -= updateRate;
        if (gMenuIgnoreInput < 0) {
            gMenuIgnoreInput = 0;
        }
    }
    *dlist = gMenuDlist;
    *mtx = gMenuMtx;
    *vertices = gMenuVertices;
    return result;
}

/* @implements 0x80096790 us postRaceFree
   WHAT IT DOES: frees the screen's textures, the background's and the font
   HOW: the background by the level's world
   WAITS: no
   entry: nothing; exit: nothing */
void postRaceFree(void) {
    s32 world;
    LevelHeader *header;

    header = levelGetHeader();
    menuTexturesFree(gPostRaceTextures);
    world = header->world - 1;
    if (gPostRaceBackground != NULL) {
        menuTextureFree(gTrackBackTextures[world][0]);
    }
    gPostRaceBackground = NULL;
    if (gPostRaceBackground2 != NULL) {
        menuTextureFree(gTrackBackTextures[world][1]);
    }
    gPostRaceBackground2 = NULL;
    nameEntryFree();
    audioSetMuteMode(0);
}
