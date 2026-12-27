/* joypad.c: the controllers: read once a tick, with what is new and what was let go, and the saves
 * that were asked for. Players go through a map to the four plugs.
 */
#include "game.h"
#include "gamestate.h"

#define PADS 4
#define STICK_DEAD 8
#define STICK_MAX 70

/* what joypadRead is asked to save or load first */
#define SAVE_LOAD_RECORDS 0x003
#define SAVE_LOAD_FILE 0x004
#define SAVE_LOAD_FILES 0x008
#define SAVE_WRITE_RECORDS 0x030
#define SAVE_WRITE_FILE 0x040
#define SAVE_ERASE_FILE 0x080
#define SAVE_LOAD_OPTIONS 0x100
#define SAVE_WRITE_OPTIONS 0x200

extern OSContPad gJoypads[PADS];
extern OSContPad gJoypadsBefore[PADS];
extern u16 gJoypadPressed[PADS];
extern u16 gJoypadReleased[PADS];
extern u8 gJoypadMap[PADS];             /* the plug of each player */
extern s32 gJoypadNone;                 /* no controller in the first plug */
extern u16 gJoypadMask;

/* @implements 0x8006A10C us joypadInit
   WHAT IT DOES: finds the controllers
   HOW: only the first plug is looked at for the answer
   WAITS: no
   entry: nothing; exit: 0, or -1 without a controller in the first plug */
s32 joypadInit(void) {
    joypadResetMap();
    gJoypadNone = !(MachinePadsPresent() & 1);
    return gJoypadNone ? -1 : 0;
}

/* @implements 0x8006A1C4 us joypadRead
   WHAT IT DOES: reads the controllers, does the saves asked for and the rumble
   HOW: a controller that was pulled out holds nothing down
   WAITS: no
   entry: SAVE_ bits (bits 8 to 11 also hold file numbers), the tick's length; exit: the bits still to
   do: none */
s32 joypadRead(s32 saves, s32 updateRate) {
    s32 i;
    GameState *state;
    GameState **files;

    for (i = 0; i < PADS; i++) {
        gJoypadsBefore[i] = gJoypads[i];
    }
    MachinePadsRead(gJoypads);
    for (i = 0; i < PADS; i++) {
        if (gJoypads[i].errno_) {
            gJoypads[i].button = 0;
            gJoypads[i].stick_x = 0;
            gJoypads[i].stick_y = 0;
        }
    }
    if (saves != 0) {
        state = gameStateGet();
        if (saves & SAVE_LOAD_RECORDS) {
            timesLoad(state, saves & SAVE_LOAD_RECORDS);
        }
        if (saves & SAVE_LOAD_FILES) {
            files = menuSaveFiles();
            for (i = 0; i < 3; i++) {
                gameLoad(i, files[i]);
            }
            if (rosterFromSaves(files)) {   /* (what is asked for in here is forgotten) */
                settingsSave(menuSettingsAddress());
            }
        }
        if (saves & SAVE_LOAD_FILE) {
            gameLoad((saves >> 8) & 3, state);
        }
        if ((saves & SAVE_WRITE_RECORDS) >> 4) {
            timesSave(state, (saves & SAVE_WRITE_RECORDS) >> 4);
        }
        if (saves & SAVE_WRITE_FILE) {
            gameSave((saves >> 10) & 3, state);
        }
        if (saves & SAVE_ERASE_FILE) {
            gameErase((saves >> 10) & 3, state);
        }
        if (saves & SAVE_LOAD_OPTIONS) {
            settingsLoad(menuSettingsAddress());
        }
        if (saves & SAVE_WRITE_OPTIONS) {
            settingsSave(menuSettingsAddress());
        }
    }
    rumbleTick(updateRate);
    for (i = 0; i < PADS; i++) {
        if (gJoypadNone) {
            gJoypads[i].button = 0;
        }
        gJoypadPressed[i] = ((gJoypads[i].button ^ gJoypadsBefore[i].button) & gJoypads[i].button) & gJoypadMask;
        gJoypadReleased[i] = ((gJoypads[i].button ^ gJoypadsBefore[i].button) & gJoypadsBefore[i].button) & gJoypadMask;
    }
    return 0;
}

/* A player's buttons and stick for a tick of a race over the network
   entry: the player, what he holds; exit: as joypadRead leaves it */
void joypadSet(s32 player, u16 buttons, s8 x, s8 y) {
    gJoypadsBefore[player] = gJoypads[player];
    gJoypads[player].button = buttons;
    gJoypads[player].stick_x = x;
    gJoypads[player].stick_y = y;
    gJoypads[player].errno_ = 0;
    gJoypadPressed[player] = buttons & ~gJoypadsBefore[player].button;
    gJoypadReleased[player] = ~buttons & gJoypadsBefore[player].button;
}

/* What is held at a plug, as it was read; exit: through the pointers */
void joypadRaw(s32 plug, u16 *buttons, s8 *x, s8 *y) {
    *buttons = gJoypads[plug].button;
    *x = gJoypads[plug].stick_x;
    *y = gJoypads[plug].stick_y;
}

/* A race over the network is drawn as its player's own: he is the first for that
   entry: the player; exit: what he holds is the first one's, and nobody else holds anything */
void joypadTurn(s32 player) {
    s32 i;

    gJoypads[0] = gJoypads[player];
    gJoypadPressed[0] = gJoypadPressed[player];
    gJoypadReleased[0] = gJoypadReleased[player];
    for (i = 1; i < PADS; i++) {
        gJoypads[i].button = 0;
        gJoypadPressed[i] = 0;
        gJoypadReleased[i] = 0;
    }
}

/* @implements 0x8006A434 us joypadResetMap
   WHAT IT DOES: gives each player the plug of the same number
   HOW: fills the map
   WAITS: no
   entry: nothing; exit: gJoypadMap */
void joypadResetMap(void) {
    s32 i;

    for (i = 0; i < PADS; i++) {
        gJoypadMap[i] = i;
    }
}

/* @implements 0x8006A458 us joypadAssign
   WHAT IT DOES: gives the plugs that take part to the first players
   HOW: those that take part first, then the others, each in order
   WAITS: no
   entry: four flags; exit: gJoypadMap */
void joypadAssign(s8 *active) {
    s32 i;
    s32 player;

    player = 0;
    for (i = 0; i < PADS; i++) {
        if (active[i]) {
            gJoypadMap[player++] = i;
        }
    }
    for (i = 0; i < PADS; i++) {
        if (!active[i]) {
            gJoypadMap[player++] = i;
        }
    }
}

/* @implements 0x8006A4F8 us joypadPlug
   WHAT IT DOES: which plug a player holds
   HOW: from the map
   WAITS: no
   entry: player; exit: plug 0 to 3 */
s32 joypadPlug(s32 player) {
    return gJoypadMap[player];
}

/* @implements 0x8006A50C us joypadSwapFirst
   WHAT IT DOES: swaps the first two players' controllers
   HOW: in the map
   WAITS: no
   entry: nothing; exit: gJoypadMap */
void joypadSwapFirst(void) {
    s32 first;

    first = gJoypadMap[0];
    gJoypadMap[0] = gJoypadMap[1];
    gJoypadMap[1] = first;
}

/* @implements 0x8006A528 us joypadHeld
   WHAT IT DOES: the buttons a player holds down
   HOW: of the last read
   WAITS: no
   entry: player; exit: CONT_ bits */
u16 joypadHeld(s32 player) {
    return gJoypads[gJoypadMap[player]].button;
}

/* @implements 0x8006A554 us joypadNew
   WHAT IT DOES: the buttons a player has just pressed
   HOW: of the last read
   WAITS: no
   entry: player; exit: CONT_ bits */
u16 joypadNew(s32 player) {
    return gJoypadPressed[gJoypadMap[player]];
}

/* @implements 0x8006A578 us joypadLetGo
   WHAT IT DOES: the buttons a player has just let go
   HOW: of the last read
   WAITS: no
   entry: player; exit: CONT_ bits */
u16 joypadLetGo(s32 player) {
    return gJoypadReleased[gJoypadMap[player]];
}

/* @implements 0x8006A59C us joypadStickX
   WHAT IT DOES: a player's stick, left and right
   HOW: with the dead zone taken out
   WAITS: no
   entry: player; exit: -70 to 70 */
s8 joypadStickX(s32 player) {
    return joypadDeadZone(gJoypads[gJoypadMap[player]].stick_x);
}

/* @implements 0x8006A5E0 us joypadStickY
   WHAT IT DOES: a player's stick, up and down
   HOW: with the dead zone taken out
   WAITS: no
   entry: player; exit: -70 to 70 */
s8 joypadStickY(s32 player) {
    return joypadDeadZone(gJoypads[gJoypadMap[player]].stick_y);
}

/* @implements 0x8006A624 us joypadDeadZone
   WHAT IT DOES: takes the dead zone out of a stick's reading and limits it
   HOW: 8 off towards the middle, at most 70 either way
   WAITS: no
   entry: the reading; exit: -70 to 70 */
s8 joypadDeadZone(s8 stick) {
    if (stick < STICK_DEAD && stick > -STICK_DEAD) {
        return 0;
    }
    if (stick > 0) {
        stick -= STICK_DEAD;
        if (stick > STICK_MAX) {
            stick = STICK_MAX;
        }
    } else {
        stick += STICK_DEAD;
        if (stick < -STICK_MAX) {
            stick = -STICK_MAX;
        }
    }
    return stick;
}

/* @implements 0x8006A6A0 us joypadIgnoreNew
   WHAT IT DOES: no button press or release is reported any more
   HOW: clears the mask both go through
   WAITS: no
   entry: nothing; exit: gJoypadMask */
void joypadIgnoreNew(void) {
    gJoypadMask = 0;
}
