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

/* The Controller Pak in a pad: 16 notes, each as large as what is written to it, in a file of
 * its own. It lies beside the Rumble Pak, not in its place. Each call gives 0 when it was
 * done, else what was wrong. */
enum {
    MACHINE_PAK_NONE = 1,       /* no pad there, or no file can be made for it */
    MACHINE_PAK_FAILED = 4,     /* it could not be written */
    MACHINE_PAK_INVALID = 5,    /* no such note */
    MACHINE_PAK_EMPTY = 6,      /* the note was made and never written */
    MACHINE_PAK_NO_PAGES = 7,
    MACHINE_PAK_NO_NOTES = 8,
    MACHINE_PAK_EXISTS = 9
};

typedef struct PakFile {
    u32 file_size;              /* in bytes, whole pages */
    u32 game_code;              /* four letters */
    u16 company_code;           /* two letters, 0 for an empty place */
    u8 ext_name[4];             /* in the paks' own letters */
    u8 game_name[16];
} PakFile;

s32 MachinePakOpen(s32 pad);        /* look what is there; before the others, each time */
s32 MachinePakRepair(s32 pad);      /* opens it: a damaged one is put aside then */
s32 MachinePakFormat(s32 pad);      /* make it new and empty, whatever it holds */
/* the note with these codes and names (file_size is not looked at) */
s32 MachinePakFind(s32 pad, const PakFile *file, s32 *number);
s32 MachinePakMake(s32 pad, const PakFile *file, s32 *number);
s32 MachinePakErase(s32 pad, const PakFile *file);
s32 MachinePakState(s32 pad, s32 number, PakFile *file);    /* file is left alone for no note */
s32 MachinePakRead(s32 pad, s32 number, s32 offset, s32 size, u8 *data);
s32 MachinePakWrite(s32 pad, s32 number, s32 size, const u8 *data);     /* all of it: it gets so large */
s32 MachinePakNotes(s32 pad, s32 *most, s32 *used);
s32 MachinePakSpace(s32 pad, s32 *bytes);                   /* what is free */

/* What the game keeps besides: each a file of the save folder, all zeros when it is missing. It is written at once;
 * without a folder it lasts as long as the run. The OLD ones are only read */
enum {
    MACHINE_SAVE_ADVENTURES,
    MACHINE_SAVE_SETTINGS,
    MACHINE_SAVE_TIMES,
    MACHINE_SAVE_OLD_EEPROM,        /* the cartridge's 512 bytes, which had all three before */
    MACHINE_SAVE_OLD_DS_TIMES,      /* and the times of the DS cartridge's tracks */
    MACHINE_SAVES
};
#define MACHINE_SAVE_MOST 8192      /* the most bytes one may have */
void MachineSaveRead(s32 which, s32 offset, s32 size, u8 *data);
void MachineSaveWrite(s32 which, s32 size, const u8 *data);     /* the whole file, always the same size */

/* The mixer's thread and the game's both use the sound's state: whoever does holds
 * this. It may be taken again by the thread that has it. */
void MachineSoundLock(void);
void MachineSoundUnlock(void);
/* the mixer's thread sets out: from now on it calls SoundMix (audio/synthdriver.c) for the
 * time that passes */
void MachineSoundStart(void);

/* The local network (platform/os/net.c): packets to other machines, which may be lost, come twice or in
 * another order. Addresses are numbers, 192.168.0.1 is 0xC0A80001 */
typedef struct NetAddress {
    u32 ip;
    u16 port;
} NetAddress;
#define NET_PORT 26797                      /* a host takes this port or one of the next */
#define NET_PORTS 4
#define NET_PACKET 1200                     /* the most bytes in one */
s32 MachineNetOpen(u16 port);               /* 0: any free port. FALSE when it is taken */
void MachineNetClose(void);
void MachineNetSend(NetAddress to, const u8 *data, s32 size);
s32 MachineNetReceive(NetAddress *from, u8 *data);      /* its size; 0 when none has come */
/* the i-th of this machine's networks: its own address there, and the bits that are the network's */
s32 MachineNetNetwork(s32 i, u32 *ip, u32 *mask);
/* Nearby play: devices that share no network, where the system has a way for that (host.h). It carries the
 * same packets: those to all, and those to the addresses that came with an answer */
enum { NET_NEAR_OFF, NET_NEAR_HOST, NET_NEAR_FIND, NET_NEAR_KEEP };     /* KEEP: finds nobody new */
enum { NET_NEAR_IDLE, NET_NEAR_ON, NET_NEAR_REFUSED, NET_NEAR_NO_RADIO };
s32 MachineNetRank(NetAddress a);           /* how good a way it is: 2 a network, 1 direct Wi-Fi, 0 Bluetooth */
s32 MachineNearbyCan(void);
void MachineNearby(s32 mode);               /* NET_NEAR_OFF ... */
s32 MachineNearbyState(void);               /* NET_NEAR_IDLE ... */
/* TRUE when any device can come into the host's own network, by this name and password */
s32 MachineNearbyNetwork(const char **name, const char **password);
u32 MachineNetRandom(void);                 /* a number nobody foresees */
/* what two machines must have alike to run the same race: the layout of the game's data */
u32 MachineNetBuild(void);
u64 MachineTime(void);                      /* microseconds, from anywhere; it never stands still */
/* While a game over the network runs, time does not stand still in the background */
void MachineKeepRunning(s32 on);
/* moves the ticks to come by that many microseconds, later when above 0: so machines keep in step */
void MachineClockShift(s32 microseconds);

/* The variables of the game that are a race's state: two pieces of the program, their starts and sizes
 * (platform/os/sections.c) */
void MachineRaceVariables(u8 *start[2], size_t size[2]);

#endif
