/* joypad.c: the controllers: read once a frame, with what is new and what was let go, and the
 * saves that have to be done between two reads. Players go through a map to the four plugs.
 */
#include "game.h"
#include "gamestate.h"

#define PADS 4
#define NO_CONTROLLER 8             /* errno: nothing answers */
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

extern OSMesgQueue gJoypadQueue;
extern OSMesg gJoypadMsgs[1];
extern OSMesg gJoypadEventMsg;
extern OSContStatus gJoypadStatus[PADS];
extern OSContPad gJoypads[PADS];
extern OSContPad gJoypadsBefore[PADS];
extern u16 gJoypadPressed[PADS];
extern u16 gJoypadReleased[PADS];
u8 gJoypadMap[PADS];                    /* defined here, so its addresses share one lui */
extern s32 gJoypadNone;                 /* no controller in the first plug */
extern u16 gJoypadMask;

GameState *gameStateGet(void);
void rumbleTick(s32 updateRate);
s32 gameLoad(s32 slot, GameState *state);
s32 gameErase(s32 slot, GameState *state);
s32 gameSave(s32 slot, GameState *state);
s32 timesLoad(GameState *state, u8 parts);
s32 timesSave(GameState *state, u8 parts);
s32 settingsLoad(u64 *options);
s32 settingsSave(u64 *options);
GameState **menuSaveFiles(void);
u64 *menuSettingsAddress(void);

void joypadResetMap(void);
s8 joypadDeadZone(s8 stick);

/* @implements 0x8006A10C us joypadInit
   WHAT IT DOES: finds the controllers and starts the first read
   HOW: only the first plug is looked at for the answer
   WAITS: for the serial interface, in osContInit
   entry: nothing; exit: 0, or -1 without a controller in the first plug */
s32 joypadInit(void) {
    s32 unused;
    u8 pattern;
    s32 found;

    osCreateMesgQueue(&gJoypadQueue, gJoypadMsgs, 1);
    osSetEventMesg(OS_EVENT_SI, &gJoypadQueue, gJoypadEventMsg);
    osContInit(&gJoypadQueue, &pattern, gJoypadStatus);
    osContStartReadData(&gJoypadQueue);
    joypadResetMap();
    gJoypadNone = FALSE;
    found = pattern;
    if (found != 0);                    /* a test that left no code */
    if ((found & 1) && !(gJoypadStatus[0].errno & NO_CONTROLLER)) {
        return 0;
    }
    gJoypadNone = TRUE;
    return -1;
}

/* @implements 0x8006A1C4 us joypadRead
   WHAT IT DOES: takes the last read, does the saves asked for and the rumble, starts the next read
   HOW: the serial interface is free only between the two, so the saves are done there; without a
   finished read only the buttons' changes are worked out again
   WAITS: for the saves
   entry: SAVE_ bits (bits 8 to 11 also hold file numbers), frames passed; exit: the bits still to do */
s32 joypadRead(s32 saves, s32 updateRate) {
    s32 i;
    OSMesg msg;
    GameState *state;
    GameState **files;

    if (osRecvMesg(&gJoypadQueue, &msg, OS_MESG_NOBLOCK) == 0) {
        for (i = 0; i < PADS; i++) {
            gJoypadsBefore[i] = gJoypads[i];
        }
        osContGetReadData(gJoypads);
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
            saves = 0;
        }
        rumbleTick(updateRate);
        osContStartReadData(&gJoypadQueue);
    }
    for (i = 0; i < PADS; i++) {
        if (gJoypadNone) {
            gJoypads[i].button = 0;
        }
        gJoypadPressed[i] = ((gJoypads[i].button ^ gJoypadsBefore[i].button) & gJoypads[i].button) & gJoypadMask;
        gJoypadReleased[i] = ((gJoypads[i].button ^ gJoypadsBefore[i].button) & gJoypadsBefore[i].button) & gJoypadMask;
    }
    return saves;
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
