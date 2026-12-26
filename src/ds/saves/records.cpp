/* records.cpp: the best times of every track, for each vehicle and both ways round, and by whom: a letter that stands
   beside the time. The letter is kept as itself, or as the number of the saved game that has it. */
#include "ds.h"

extern "C" {
#include "nitro.h"
#include "game.h"

#define NO_TIME 0x8C64                          /* ten minutes, in sixtieths */
#define LETTER_NONE 0xFFFF
#define LETTER_FIRST 0xFFE0

extern const u16 recordsFirstTotals[TRACKS][3];
extern const u16 recordsFirstLaps[TRACKS][3];

BOOL playersAreMany(void);
s32 playersGetLocal(void);
void saveReadInitials(u16 *letters);

s32 recordsFirstTotal(s32 track, s32 vehicle);
s32 recordsFirstLap(s32 track, s32 vehicle);
s8 recordsHolder(s32 player);
u16 recordsLetter(s32 holder, u16 *letters);
void recordsSetTotal(Records *self, s32 track, s32 vehicle, s32 way, s32 time, s32 player);
void recordsSetLap(Records *self, s32 track, s32 vehicle, s32 way, s32 time, s32 player);

/* @implements main:0203E170 ds recordsInit
   the makers' times, the same for both ways round */
void recordsInit(Records *self) {
    for (s32 track = 0; track < TRACKS; track++) {
        for (s32 i = 0; i < 2; i++) {
            BOOL way = i ? TRUE : FALSE;
            recordsSetTotal(self, track, 0, way, recordsFirstTotal(track, 0), NOBODY);
            recordsSetTotal(self, track, 1, way, recordsFirstTotal(track, 1), NOBODY);
            recordsSetTotal(self, track, 2, way, recordsFirstTotal(track, 2), NOBODY);
            recordsSetLap(self, track, 0, way, recordsFirstLap(track, 0), NOBODY);
            recordsSetLap(self, track, 1, way, recordsFirstLap(track, 1), NOBODY);
            recordsSetLap(self, track, 2, way, recordsFirstLap(track, 2), NOBODY);
        }
    }
}

/* @implements main:0203E230 ds recordsForget
   takes a holder's name from all times; they stay */
void recordsForget(Records *self, s32 holder) {
    if (holder == NOBODY)
        return;
    for (s32 track = 0; track < TRACKS; track++) {
        for (s32 vehicle = 0; vehicle < 3; vehicle++) {
            for (s32 way = 0; way < 2; way++) {
                if (holder == self->totalBy[track][vehicle][way])
                    self->totalBy[track][vehicle][way] = NOBODY;
                if (holder == self->lapBy[track][vehicle][way])
                    self->lapBy[track][vehicle][way] = NOBODY;
            }
        }
    }
}

/* @implements main:0203E290 ds recordsSetTotal */
void recordsSetTotal(Records *self, s32 track, s32 vehicle, s32 way, s32 time, s32 player) {
    self->total[track][vehicle][way] = time;
    self->totalBy[track][vehicle][way] = recordsHolder(player);
}

/* @implements main:0203E2C4 ds recordsGetTotal */
s32 recordsGetTotal(Records *self, s32 track, s32 vehicle, s32 way) {
    return self->total[track][vehicle][way];
}

/* @implements main:0203E2D8 ds recordsGetTotalLetter */
u16 recordsGetTotalLetter(Records *self, s32 track, s32 vehicle, s32 way) {
    return recordsLetter(self->totalBy[track][vehicle][way], NULL);
}

/* @implements main:0203E2F4 ds recordsGetTotalLetterFrom
   with the letters of the saved games at hand */
u16 recordsGetTotalLetterFrom(Records *self, s32 track, s32 vehicle, s32 way, u16 *letters) {
    return recordsLetter(self->totalBy[track][vehicle][way], letters);
}

/* @implements main:0203E310 ds recordsSetLap */
void recordsSetLap(Records *self, s32 track, s32 vehicle, s32 way, s32 time, s32 player) {
    self->lap[track][vehicle][way] = time;
    self->lapBy[track][vehicle][way] = recordsHolder(player);
}

/* @implements main:0203E34C ds recordsGetLap */
s32 recordsGetLap(Records *self, s32 track, s32 vehicle, s32 way) {
    return self->lap[track][vehicle][way];
}

/* @implements main:0203E368 ds recordsGetLapLetter */
u16 recordsGetLapLetter(Records *self, s32 track, s32 vehicle, s32 way) {
    return recordsLetter(self->lapBy[track][vehicle][way], NULL);
}

/* @implements main:0203E384 ds recordsGetLapLetterFrom */
u16 recordsGetLapLetterFrom(Records *self, s32 track, s32 vehicle, s32 way, u16 *letters) {
    return recordsLetter(self->lapBy[track][vehicle][way], letters);
}

/* @implements main:0203E3A0 ds recordsFirstTotal */
s32 recordsFirstTotal(s32 track, s32 vehicle) {
    if (vehicle == 0)
        return recordsFirstTotals[track][0];
    if (vehicle == 1)
        return recordsFirstTotals[track][1];
    if (vehicle == 2)
        return recordsFirstTotals[track][2];
    return NO_TIME;
}

/* @implements main:0203E3E0 ds recordsFirstLap */
s32 recordsFirstLap(s32 track, s32 vehicle) {
    if (vehicle == 0)
        return recordsFirstLaps[track][0];
    if (vehicle == 1)
        return recordsFirstLaps[track][1];
    if (vehicle == 2)
        return recordsFirstLaps[track][2];
    return NO_TIME;
}

/* @implements main:0203E420 ds recordsHolder
   what is kept for a racer: -2 less the saved game's number for the one steered here, the letter of another player */
s8 recordsHolder(s32 player) {
    s8 holder = NOBODY;

    if (player == playersGetLocal()) {
        if (gameSlot >= 0)
            holder = -2 - gameSlot;
    } else if (player != NOBODY && playersAreMany()) {
        holder = gameSlots[player];
    }
    return holder;
}

/* @implements main:0203E468 ds recordsLetter */
u16 recordsLetter(s32 holder, u16 *letters) {
    u16 own[4];
    s32 slot;

    if (holder == NOBODY)
        return LETTER_NONE;
    if (holder >= 0)
        return (u16) holder + LETTER_FIRST;
    slot = -(holder + 2);
    if (gameSlot == slot)
        return gameOptions.initial;
    if (letters)
        return letters[slot];
    saveReadInitials(own);
    return own[slot];
}

}
