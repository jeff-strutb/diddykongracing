/* machine.h: what the game asks of the machine it runs on (platform/). */
#ifndef MACHINE_H
#define MACHINE_H
#include "types.h"
#include "gbi.h"

/* The game ticks 60 times a second: wait for the next tick. */
void MachineRetraceWait(void);
/* not 0 once the window was closed: the run is to come to its end */
s32 MachineRunEnds(void);
/* Hand over a tick's finished display list. All it points at has been read when this returns.
 * The display shows pictures at its own rate, every one it can take, each drawn at the window's
 * own pixels and blended between the last two ticks' lists (platform/gfx) */
void MachineFrameDraw(const Gfx *list);
/* The window's shape, the same from one MachineRetraceWait to the next. The game counts in a
 * picture of 320 by 240, which lies in the window's middle as large as it fits; the window shows
 * *wide times 320 by *tall times 240 of it. One of the two is 1 and the other 1 or more */
void MachineView(f32 *wide, f32 *tall);
/* What the screen's camera and round corners take at each edge of the window, in the game's pixels; 0 where
 * there is nothing of the kind (os/touch.c) */
typedef struct MachineEdges {
    f32 left, top, right, bottom;
} MachineEdges;
void MachineSafe(MachineEdges *edges);

/* the controllers: a bit for each port that has one; all four as they are now */
u8 MachinePadsPresent(void);
void MachinePadsRead(OSContPad pads[4]);
/* the motor in a pad. Every pad stands for one with a Rumble Pak in it, for there is
 * nothing to put into it; one without a motor just does not shake */
s32 MachineRumblePresent(s32 pad);
void MachineRumbleSet(s32 pad, s32 on);

/* The Controller Pak in a pad: 16 notes in 123 pages of 256 bytes, laid out as a real
 * one is, in a file of its own. It lies beside the Rumble Pak, not in its place. Each
 * call gives 0 when it was done, else what was wrong. */
enum {
    MACHINE_PAK_NONE = 1,       /* no pad there, or no file can be made for it */
    MACHINE_PAK_FAILED = 4,     /* it could not be written */
    MACHINE_PAK_INVALID = 5,    /* no such note */
    MACHINE_PAK_EMPTY = 6,      /* the note was made and never written */
    MACHINE_PAK_NO_PAGES = 7,
    MACHINE_PAK_NO_NOTES = 8,
    MACHINE_PAK_EXISTS = 9,
    MACHINE_PAK_DAMAGED = 10,   /* its tables cannot be read until they are repaired */
    MACHINE_PAK_NO_ID = 11      /* nothing says that it is a pak: it has to be made new */
};

typedef struct PakFile {
    u32 file_size;              /* in bytes, whole pages */
    u32 game_code;              /* four letters */
    u16 company_code;           /* two letters, 0 for an empty place */
    u8 ext_name[4];             /* in the paks' own letters */
    u8 game_name[16];
} PakFile;

s32 MachinePakOpen(s32 pad);        /* look what is there; before the others, each time */
s32 MachinePakRepair(s32 pad);      /* make a damaged one good, empty if need be */
s32 MachinePakFormat(s32 pad);      /* make it new and empty, whatever it holds */
/* the note with these codes and names (file_size is not looked at) */
s32 MachinePakFind(s32 pad, const PakFile *file, s32 *number);
s32 MachinePakMake(s32 pad, const PakFile *file, s32 *number);
s32 MachinePakErase(s32 pad, const PakFile *file);
s32 MachinePakState(s32 pad, s32 number, PakFile *file);    /* file is left alone for no note */
s32 MachinePakRead(s32 pad, s32 number, s32 offset, s32 size, u8 *data);
s32 MachinePakWrite(s32 pad, s32 number, s32 offset, s32 size, const u8 *data);
s32 MachinePakNotes(s32 pad, s32 *most, s32 *used);
s32 MachinePakSpace(s32 pad, s32 *bytes);                   /* what is free */

/* The cartridge's EEPROM: 512 bytes, in a file of the save folder. It is written at once; without a
 * folder it lasts as long as the run. A new one is all zeros */
void MachineEepromRead(s32 offset, s32 size, u8 *data);
void MachineEepromWrite(s32 offset, s32 size, const u8 *data);

/* The mixer's thread and the game's both use the sound's state: whoever does holds
 * this. It may be taken again by the thread that has it. */
void MachineSoundLock(void);
void MachineSoundUnlock(void);
/* the mixer's thread sets out: from now on it calls SoundMix (audio/synthdriver.c) for the
 * time that passes */
void MachineSoundStart(void);

#endif
