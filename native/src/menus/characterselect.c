/* characterselect.c: the character select screen. Each player who presses A joins, moves over the
 * characters with the stick and takes one; each character plays its own part of the music.
 */
#include "menuselect.h"
#include "dkr_touch.h"

#define NO_CHARACTER -1
#define CHARACTER_9 9                   /* always one of the computer's racers */

#define TUNE_FADE_TICKS 20

/* a character's voice number is added to one of these */
#define VOICE_TAKEN 135
#define VOICE_LEFT 147
#define VOICE_START 414

#define SOUND_CURSOR 236
#define SOUND_NO_PLACE 348

#define PLACES 10                       /* the most gSelectPlaces has */

extern SelectPlace *gSelectPlaces;      /* the table for the characters that are open */
extern SelectPlace gSelectPlacesFirst[];        /* the first eight */
extern SelectPlace gSelectPlacesWithDrumstick[];        /* by which of the two hidden characters are open */
extern SelectPlace gSelectPlacesWithTT[];
extern SelectPlace gSelectPlacesAll[];
extern s8 gSelectTaken[PLAYERS];        /* 1: a character was taken in this frame, 2: before */
extern s32 gSelectUnused;
extern SelectTune gSelectTuneOld;
extern SelectTune gSelectTuneNext;
extern s16 gSelectTextures[];
extern s16 gSelectSprites[];
extern struct SoundState *gMenuVoices[PLAYERS];      /* the voice each player's character speaks with */

/* @implements 0x8008AEB4 us gameSetKind
   WHAT IT DOES: remembers what is played: an adventure, tracks or a save file's game
   HOW: kinds 1 and 3 are one
   WAITS: no
   entry: the kind; for kind 2 a pointer to the word to remember; exit: nothing */
void gameSetKind(s32 kind, s32 *entry) {
    switch (kind) {
        default:
            gGameKind = 0;
            break;
        case 1:
        case 3:
            gGameKind = 1;
            break;
        case 2:
            gGameKind = 2;
            gGameKindFile = *entry;
            break;
    }
}

/* @implements 0x8008AF00 us selectOnlyPlayer
   WHAT IT DOES: makes one controller the only one in the game
   HOW: its player has the second place, the others none
   WAITS: no
   entry: the controller; exit: nothing */
void selectOnlyPlayer(s32 controller) {
    s32 i;

    gMenuControllers = 1;
    i = 0;
    do {
        if (i == controller) {
            gSelectPlayerPlace[i] = 1;
        } else {
            gSelectPlayerPlace[i] = -1;
        }
        i++;
    } while (i < 8);
    for (i = 0; i < PLAYERS; i++) {
        if (i == controller) {
            gSelectJoined[i] = TRUE;
        } else {
            gSelectJoined[i] = FALSE;
        }
    }
}

/* @implements 0x8008AFCC us selectInit
   WHAT IT DOES: opens the character select screen
   HOW: the places depend on which hidden characters are open; the music plays with only the part
        of the first player's character
   WAITS: no
   entry: nothing; exit: nothing */
void selectInit(void) {
    s32 i;
    s32 found;

    found = FALSE;
    joypadResetMap();
    if (menuCodeBit1()) {
        if (menuCodeBit0()) {
            gSelectPlaces = gSelectPlacesAll;
        } else {
            gSelectPlaces = gSelectPlacesWithDrumstick;
        }
    } else if (menuCodeBit0()) {
        gSelectPlaces = gSelectPlacesWithTT;
    } else {
        gSelectPlaces = gSelectPlacesFirst;
    }
    for (i = 0; i < PLAYERS; i++) {
        gSelectTaken[i] = 0;
    }
    gPlayersReady = 0;
    gMenuDelay = 0;
    gMenuBlink = 0;
    gSelectUnused = 0;
    for (i = 0; i < PLAYERS && !found; i++) {
        if (gSelectJoined[i]) {
            found = TRUE;
            gSelectTuneNext.character = gSelectPlaces[gSelectPlayerPlace[i]].character;
            gSelectTuneNext.volume = 127;
            gSelectTuneNext.timer = 1;
        }
    }
    gSelectTuneNow.character = NO_CHARACTER;
    gSelectTuneNow.volume = 0;
    gSelectTuneNow.timer = 0;
    gSelectTuneOld.character = NO_CHARACTER;
    gSelectTuneOld.volume = 0;
    gSelectTuneOld.timer = 0;
    musicPlay(TUNE_SELECT);
    for (i = 0; i < CHARACTERS; i++) {
        if (i != gSelectTuneNext.character) {
            musicChannelOff(gCharacterChannels[i][0]);
            musicChannelOff(gCharacterChannels[i][1]);
        }
    }
    musicChannelOff(6);
    musicLock();
    menuTexturesLoad(gSelectTextures);
    menuSpritesLoad(gSelectSprites);
    transitionBegin(gFadeMenuIn);
    fontLoad(2);
}

/* @implements 0x8008B20C us selectDraw
   WHAT IT DOES: draws the title, and OK? when every player has taken a character
   HOW: the characters themselves are objects of the level behind the menu
   WAITS: no
   entry: frames since the last call; exit: the display list extended */
void selectDraw(s32 updateRate) {
    s32 y;
    f32 wide;
    f32 tall;

    if (gMenuDelay > -23 && gMenuDelay < 23) {
        fontSelect(2);
        fontSetBackColour(0, 0, 0, 0);
        fontSetColour(0, 0, 0, 255, 128);
        fontDrawAt(&gMenuDlist, 161, 35, gMenuText[135], 12);
        fontSetColour(255, 255, 255, 0, 255);
        fontDrawAt(&gMenuDlist, 160, 32, gMenuText[135], 12);
        if (gPlayersReady == gMenuControllers && gMenuControllers > 0) {
            y = 208;
            if (dkr_touch_shown()) {    /* room for GO BACK; in a tall window both are under the characters */
                MachineView(&wide, &tall);
                y = 198 + 40 * MIN((tall - 1.0f) * 2.0f, 1.0f);
            }
            menuDrawOk(160, y, 28, PLACES);
        }
        drawReset(&gMenuDlist);
        cameraSetFov(40.0f);
    }
}

/* @implements 0x8008B358 us selectJoin
   WHAT IT DOES: lets a player who is not in yet join with A or START
   HOW: gives him the first place no other player is on
   WAITS: no
   entry: nothing; exit: nothing */
void selectJoin(void) {
    s32 i;
    s32 j;
    s32 place;
    s32 isFree;

    for (i = 0; i < PLAYERS; i++) {
        if (!gSelectJoined[i] && (gMenuButtons[i] & BUTTONS_ACCEPT)) {
            place = -1;
            do {
                place++;
                isFree = TRUE;
                for (j = 0; j < PLAYERS && isFree; j++) {
                    if (gSelectJoined[j] && place == gSelectPlayerPlace[j]) {
                        isFree = FALSE;
                    }
                }
            } while (!isFree);
            gSelectPlayerPlace[i] = place;
            gSelectJoined[i] = 1;
            gMenuControllers++;
            gSelectTuneNext.character = gSelectPlaces[gSelectPlayerPlace[i]].character;
            gSelectTuneNext.volume = 0;
            gSelectTuneNext.timer = TUNE_FADE_TICKS;
            soundPlay(SOUND_SELECT, NULL);
        }
    }
}

/* @implements 0x8008B4C8 us selectAllTaken
   WHAT IT DOES: when every player has a character: A or START goes on, B gives one back
   HOW: the character of the player who pressed says so; the music fades when an adventure's save
        file or no further menu of this music follows
   WAITS: no
   entry: nothing; exit: gMenuDelay 1 when it goes on */
void selectAllTaken(void) {
    s32 i;
    u32 buttons;
    s32 player;

    buttons = 0;
    for (i = 0; i < PLAYERS; i++) {
        if (gSelectJoined[i]) {
            buttons |= gMenuButtons[i];
        }
    }
    if (buttons & BUTTONS_ACCEPT) {
        gMenuDelay = 1;
        saveRequestAllRead();
        transitionBegin(gFadeMenuOut);
        player = -1;
        for (i = 0; (i < PLAYERS) & (player < 0); i++) {
            if (gMenuButtons[i] & BUTTONS_ACCEPT) {
                player = i;
            }
        }
        if (gMenuVoices[player] != NULL) {
            soundStop(gMenuVoices[player]);
        }
        soundPlay(gSelectPlaces[gSelectPlayerPlace[player]].character + VOICE_START, &gMenuVoices[player]);
        if (gMenuControllers >= 3 || (gMenuControllers >= 2 && !(gCodesOn & CODE_TWO_PLAYER_ADVENTURE)) || gGameKind == 1) {
            musicFade(-128);
        }
    } else {
        for (i = 0; i < PLAYERS; i++) {
            if (gSelectJoined[i] && gSelectTaken[i] && (gMenuButtons[i] & CONT_B)) {
                gSelectTaken[i] = 0;
                gPlayersReady--;
                if (gMenuVoices[i] != NULL) {
                    soundStop(gMenuVoices[i]);
                }
                soundPlay(gSelectPlaces[gSelectPlayerPlace[i]].character + VOICE_LEFT, &gMenuVoices[i]);
            }
        }
    }
}

/* @implements 0x8008B758 us selectPlayers
   WHAT IT DOES: while players still choose: A takes the character, B gives it back or leaves the
        game, the stick moves on
   HOW: the music follows the character moved to; when the one it plays for leaves, it goes to the
        first player left
   WAITS: no
   entry: for each player whether he was in before this frame; exit: gMenuDelay -1 when the last
        player has left */
void selectPlayers(s8 *joined) {
    s32 i;
    s32 j;
    s32 found;
    SelectPlace *place;

    for (i = 0; i < PLAYERS; i++) {
        if (joined[i]) {
            if (gSelectTaken[i]) {
                if (gMenuButtons[i] & CONT_B) {
                    gSelectTaken[i] = 0;
                    gPlayersReady--;
                    if (gMenuVoices[i] != NULL) {
                        soundStop(gMenuVoices[i]);
                    }
                    soundPlay(gSelectPlaces[gSelectPlayerPlace[i]].character + VOICE_LEFT, &gMenuVoices[i]);
                }
            } else if (gMenuButtons[i] & CONT_B) {
                gMenuControllers--;
                gSelectJoined[i] = 0;
                if (gMenuControllers > 0) {
                    if (gSelectTuneNow.character == gSelectPlaces[gSelectPlayerPlace[i]].character && gSelectTuneNext.timer <= 0) {
                        found = FALSE;
                        for (j = 0; j < PLAYERS && !found; j++) {
                            if (gSelectJoined[j]) {
                                found = TRUE;
                                gSelectTuneNext.character = gSelectPlaces[gSelectPlayerPlace[j]].character;
                                gSelectTuneNext.volume = 0;
                                gSelectTuneNext.timer = TUNE_FADE_TICKS;
                            }
                        }
                    }
                }
                gSelectPlayerPlace[i] = -1;
                if (gMenuControllers <= 0) {
                    gMenuDelay = -1;
                    transitionBegin(gFadeMenuOut);
                }
            } else if (gMenuButtons[i] & BUTTONS_ACCEPT) {
                gSelectTaken[i] = 1;
                gPlayersReady++;
                if (gMenuVoices[i] != NULL) {
                    soundStop(gMenuVoices[i]);
                }
                soundPlay(gSelectPlaces[gSelectPlayerPlace[i]].character + VOICE_TAKEN, &gMenuVoices[i]);
            } else {
                place = &gSelectPlaces[gSelectPlayerPlace[i]];
                if (gMenuStickNewY[i] > 0) {
                    selectMovePlayer(i, place->up, 2, SOUND_CURSOR, SOUND_NO_PLACE);
                } else if (gMenuStickNewY[i] < 0) {
                    selectMovePlayer(i, place->down, 2, SOUND_CURSOR, SOUND_NO_PLACE);
                } else if (gMenuStickNewX[i] < 0) {
                    selectMovePlayer(i, place->left, 4, SOUND_CURSOR, SOUND_NO_PLACE);
                } else if (gMenuStickNewX[i] > 0) {
                    selectMovePlayer(i, place->right, 4, SOUND_CURSOR, SOUND_NO_PLACE);
                }
                if (place->character != gSelectPlaces[gSelectPlayerPlace[i]].character) {
                    gSelectTuneNext.character = gSelectPlaces[gSelectPlayerPlace[i]].character;
                    gSelectTuneNext.volume = 0;
                    gSelectTuneNext.timer = TUNE_FADE_TICKS;
                }
            }
        }
    }
}

/* selectWay: how many steps of the stick it is from one place to another, and which is the first: the
   places know their neighbours only. exit: the steps, -1 when there is no way; way: 0 up, 1 down, 2 left, 3 right */
static s32 selectWay(s32 from, s32 to, s32 *way) {
    s32 queue[PLACES];
    s32 steps[PLACES];
    s32 first[PLACES];
    s32 head;
    s32 count;
    s32 i;
    s32 next;
    s8 *places[4];

    for (i = 0; i < PLACES; i++) {
        steps[i] = -1;
    }
    steps[from] = 0;
    queue[0] = from;
    count = 1;
    for (head = 0; head < count; head++) {
        places[0] = gSelectPlaces[queue[head]].up;
        places[1] = gSelectPlaces[queue[head]].down;
        places[2] = gSelectPlaces[queue[head]].left;
        places[3] = gSelectPlaces[queue[head]].right;
        for (i = 0; i < 4; i++) {
            next = places[i][0];
            if (next >= 0 && next < PLACES && steps[next] < 0) {
                steps[next] = steps[queue[head]] + 1;
                first[next] = head == 0 ? i : first[queue[head]];
                queue[count++] = next;
            }
        }
    }
    *way = steps[to] > 0 ? first[to] : 0;
    return steps[to];
}

/* selectTouch: a character stands here in the picture; a tap on it chooses it, or gives the one that
   was taken back first
   entry: its place, its feet's and its head's place in the picture; exit: nothing */
void selectTouch(s32 place, s32 x, s32 top, s32 bottom) {
    /* what is seen of each character, in hundredths of what the caller takes for his height */
    static const u8 seen[] = { 80, 60, 70, 65, 77, 50, 44, 50, 44, 55 };
    s32 steps;
    s32 way;

    if (!gSelectJoined[0] || gMenuDelay != 0 || place < 0 || place >= PLACES || gSelectPlayerPlace[0] < 0) {
        return;
    }
    steps = selectWay(gSelectPlayerPlace[0], place, &way);
    if (steps < 0) {
        return;
    }
    if (gSelectPlaces[place].character < (s32) sizeof(seen)) {
        top = bottom - (bottom - top) * seen[gSelectPlaces[place].character] / 100;
    }
    if (steps != 0 && gSelectTaken[0]) {
        dkr_touch_box(x - 16, top, x + 16, bottom, place, 0, 0, DKR_THEN_BACK);
    } else {
        dkr_touch_box(x - 16, top, x + 16, bottom, place, way == 2 ? -steps : way == 3 ? steps : 0,
                      way == 0 ? -steps : way == 1 ? steps : 0, DKR_THEN_A);
    }
}

/* @implements 0x8008BB3C us selectComputerRacers
   WHAT IT DOES: gives the computer's racers their characters
   HOW: character 9 is always in the race; the others are drawn by lot until none is there twice
   WAITS: no
   entry: how many characters the players have taken; exit: gRacerCharacters filled */
void selectComputerRacers(s32 count) {
    s32 i;
    s32 j;
    s32 found;
    s32 last;

    last = 7;
    if (menuCodeBit1()) {
        last = 8;
    }
    if (menuCodeBit0()) {
        last++;
    }
    if (count < 8) {
        found = FALSE;
        for (i = 0; i < count && !found; i++) {
            if (gRacerCharacters[i] == CHARACTER_9) {
                found = TRUE;
            }
        }
        if (!found) {
            gRacerCharacters[count] = CHARACTER_9;
            count++;
        }
    }
    for (i = count; i < 8; i++) {
        do {
            gRacerCharacters[i] = gSelectPlaces[randomRange(0, last)].character;
            found = FALSE;
            for (j = 0; j < i; j++) {
                if (gRacerCharacters[j] == gRacerCharacters[i]) {
                    found = TRUE;
                }
            }
        } while (found);
    }
}

/* @implements 0x8008BD24 us selectLoop
   WHAT IT DOES: runs the character select screen
   HOW: goes on to the game select while the kind of game allows so many players, else to the track
        select; back to the title
   WAITS: no
   entry: frames since the last call; exit: 0 */
s32 selectLoop(s32 updateRate) {
    s32 i;
    s32 count;
    s32 players;
    s8 joined[PLAYERS];
    s32 place;

    selectDraw(updateRate);
    selectFadeMusic(updateRate);
    menuReadControllers();
    for (place = 0; place < PLAYERS; place++) {
        if (gSelectTaken[place] == 1) {
            gSelectTaken[place] = 2;
        }
    }
    gMenuIgnoreInput = 0;
    if (gMenuDelay == 0) {
        for (place = 0; place < PLAYERS; place++) { joined[place] = gSelectJoined[place]; }
        selectJoin();
        if (gPlayersReady == gMenuControllers) {
            selectAllTaken();
        } else {
            selectPlayers(joined);
        }
    } else if (gMenuDelay > 0) {
        gMenuDelay += updateRate;
        if (gMenuDelay > 30) {
            players = 0;
            if (gGameKind == 0) {
                players++;
                if (gCodesOn & CODE_TWO_PLAYER_ADVENTURE) {
                    players++;
                }
            }
            selectFree();
            count = 0;
            for (i = 0; i < PLAYERS; i++) {
                if (gSelectJoined[i]) {
                    gRacerCharacters[count] = gSelectPlaces[gSelectPlayerPlace[i]].character;
                    count++;
                }
            }
            selectComputerRacers(count);
            joypadAssign(gSelectJoined);
            gTracksMode = 1;
            if (players >= gMenuControllers) {
                musicLock();
                menuChangeScene(LEVEL_GAME_SELECT, -1, 0);
                if (gMenuControllers == 1 && gCautionShown == 0) {
                    menuOpen(MENU_CAUTION);
                } else {
                    menuOpen(MENU_GAME_SELECT);
                }
            } else {
                musicUnlock();
                menuJoinSaves();
                gameStateSetRacers();
                menuOpen(MENU_TRACK_SELECT);
                return 0;
            }
        }
    } else if (gMenuDelay < 0) {
        gMenuDelay -= updateRate;
        if (gMenuDelay < -30) {
            musicUnlock();
            selectFree();
            gMenuControllers = 1;
            menuOpen(MENU_TITLE);
        }
    }
    return 0;
}

/* @implements 0x8008BFE8 us selectMovePlayer
   WHAT IT DOES: moves a player to the first place of a list that nobody else is on
   HOW: with a code two players may be on one place
   WAITS: no
   entry: the player, the list and its length, the sounds for moved and not; exit: nothing */
void selectMovePlayer(s32 player, s8 *places, s32 count, u16 soundMoved, u16 soundStuck) {
    s32 i;
    s32 j;
    s32 taken;

    i = 0;
    taken = TRUE;
    while (taken && i < count && places[i] != -1) {
        taken = FALSE;
        if (!(menuActiveCodes() & CODE_SAME_CHARACTER)) {
            for (j = 0; j < PLAYERS && !taken; j++) {
                if (j != player && gSelectPlayerPlace[j] == places[i]) {
                    taken = TRUE;
                }
            }
            if (taken) {
                i++;
            }
        }
    }
    if (!taken) {
        gSelectPlayerPlace[player] = places[i];
        soundPlay(soundMoved, NULL);
    } else {
        soundPlay(soundStuck, NULL);
    }
}

/* @implements 0x8008C128 us selectFree
   WHAT IT DOES: gives back what the character select screen loaded, at once
   HOW: turns the delay of freeing off meanwhile
   WAITS: no
   entry: nothing; exit: the kind of game is adventure again */
void selectFree(void) {
    menuTexturesFree(gSelectTextures);
    memSetFreeDelay(0);
    fontFree(2);
    memSetFreeDelay(2);
    gGameKind = 0;
}

/* @implements 0x8008C168 us selectFadeMusic
   WHAT IT DOES: fades from one character's part of the music to the next one's
   HOW: each has two channels; one part comes up and one goes down by 4 a tick. When a third comes
        in, the one that still goes down is cut off
   WAITS: no
   entry: frames since the last call; exit: nothing */
void selectFadeMusic(s32 updateRate) {
    if (gSelectTuneNext.timer > 0) {
        gSelectTuneNext.timer -= updateRate;
        if (gSelectTuneNext.timer <= 0) {
            if (gSelectTuneOld.character >= 0) {
                musicChannelOff(gCharacterChannels[gSelectTuneOld.character][0]);
                musicChannelOff(gCharacterChannels[gSelectTuneOld.character][1]);
            }
            gSelectTuneOld.character = gSelectTuneNow.character;
            if (gSelectTuneNow.character >= 0) {
                gSelectTuneOld.volume = gSelectTuneNow.volume;
            }
            gSelectTuneNow.character = gSelectTuneNext.character;
            if (gSelectTuneNow.character >= 0) {
                gSelectTuneNow.volume = gSelectTuneNext.volume;
                musicChannelOn(gCharacterChannels[gSelectTuneNow.character][0]);
                musicChannelOn(gCharacterChannels[gSelectTuneNow.character][1]);
            }
        }
    }
    if (gSelectTuneNow.character >= 0) {
        gSelectTuneNow.volume += updateRate * 4;
        if (gSelectTuneNow.volume > 127) {
            gSelectTuneNow.volume = 127;
        }
        musicChannelSetFade(gCharacterChannels[gSelectTuneNow.character][0], gSelectTuneNow.volume);
        musicChannelSetFade(gCharacterChannels[gSelectTuneNow.character][1], gSelectTuneNow.volume);
    }
    if (gSelectTuneOld.character >= 0) {
        gSelectTuneOld.volume -= updateRate * 4;
        if (gSelectTuneOld.character != gSelectTuneNow.character) {
            if (gSelectTuneOld.volume < 0) {
                musicChannelOff(gCharacterChannels[gSelectTuneOld.character][0]);
                musicChannelOff(gCharacterChannels[gSelectTuneOld.character][1]);
            } else {
                musicChannelSetFade(gCharacterChannels[gSelectTuneOld.character][0], gSelectTuneOld.volume);
                musicChannelSetFade(gCharacterChannels[gSelectTuneOld.character][1], gSelectTuneOld.volume);
            }
        }
        if (gSelectTuneOld.volume < 0) {
            gSelectTuneOld.character = NO_CHARACTER;
        }
    }
}
