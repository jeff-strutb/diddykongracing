/* trackSpeed.cpp: how fast each vehicle is on each track: a factor for the computer's racers, which is higher in a game of
   many, in the second adventure and with the harder races; and the pictures of the drivers in each vehicle. */
#include "ds.h"

extern "C" {
#include "nitro.h"
#include "game.h"

extern u8 gTrophyRace;                           /* the harder races are on */
extern s32 gLevel;                          /* the scene */
extern s32 gVehicle;                          /* the vehicle: 0 car, 1 hovercraft, 2 plane */
extern const s16 driverFilesCar[];
extern const s16 driverFilesHover[];
extern const s16 driverFilesPlane[];

BOOL playersAreMany(void);

const s16 *driverFilesOf(s32 vehicle);

/* which of two factors holds */
#define SPEEDS(hard, easy) if (fast) return hard; return easy

/* @implements main:0203CF54 ds driverFiles */
const s16 *driverFiles(void) {
    return driverFilesOf(gVehicle);
}

/* @implements main:0203CF64 ds driverFilesOf
   eight files for each character, the last FFFF */
const s16 *driverFilesOf(s32 vehicle) {
    switch (vehicle) {
    case 2:
        return driverFilesPlane;
    case 0:
        return driverFilesCar;
    case 1:
        return driverFilesHover;
    }
    return NULL;
}

/* @implements main:0203CF8C ds trackSpeedFactor
   4096 is one */
fx32 trackSpeedFactor(void) {
    BOOL fast = TRUE;

    if (!playersAreMany()) {
        BOOL is = TRUE;
        BOOL hard = FALSE;
        BOOL adventure = TRUE;
        s32 kind = gameKind;

        if (kind != 0 && kind != 2)
            adventure = FALSE;
        if (adventure && gTrophyRace)
            hard = TRUE;
        if (!hard && kind != 2)
            is = FALSE;
        if (!is)
            fast = FALSE;
    }
    switch (gVehicle) {
    case 0:
        switch (gLevel) {
        case 0x15: SPEEDS(0x1000, 0xC7B);
        case 0x16: SPEEDS(0x10CD, 0xC7B);
        case 0x17: SPEEDS(0x10CD, 0xC7B);
        case 0x18: SPEEDS(0x10CD, 0xE66);
        case 0x19: SPEEDS(0x10CD, 0x1052);
        case 0x1B: return 0x10CD;
        case 0x1A: SPEEDS(0x10CD, 0x1000);
        case 0x1C: SPEEDS(0x10CD, 0x1000);
        case 0x1D: SPEEDS(0x10CD, 0x1014);
        case 0x1F: SPEEDS(0x10A4, 0x1052);
        case 0x1E: SPEEDS(0x10CD, 0x1014);
        case 0x20: SPEEDS(0x119A, 0x1000);
        case 0x23: SPEEDS(0x10CD, 0x1014);
        case 0x22: SPEEDS(0x1333, 0x12B8);
        case 0x21: SPEEDS(0x10CD, 0x1014);
        case 0x24: SPEEDS(0x10CD, 0x11EC);
        case 0x25: SPEEDS(0x10CD, 0x1014);
        case 0x26: SPEEDS(0x10CD, 0x1014);
        case 0x27: SPEEDS(0x10CD, 0x1014);
        case 0x28: SPEEDS(0x10CD, 0x1014);
        case 0xC0: SPEEDS(0x10CD, 0x1014);
        case 0xC1: SPEEDS(0x10CD, 0x1014);
        case 0xC2: SPEEDS(0x10CD, 0x1014);
        case 0xC3: SPEEDS(0x10CD, 0x1014);
        }
        /* no break: the same scenes stand in all three */
    case 1:
        switch (gLevel) {
        case 0x15: SPEEDS(0x10CD, 0x1052);
        case 0x16: SPEEDS(0x10CD, 0x1052);
        case 0x17: SPEEDS(0x10CD, 0x1052);
        case 0x18: SPEEDS(0x10CD, 0x1014);
        case 0x19: SPEEDS(0x10CD, 0x1052);
        case 0x1B: SPEEDS(0x10CD, 0x108F);
        case 0x1A: SPEEDS(0x10CD, 0x1014);
        case 0x1C: SPEEDS(0x10CD, 0x1014);
        case 0x1D: SPEEDS(0x119A, 0x1029);
        case 0x1F: SPEEDS(0x119A, 0x1014);
        case 0x1E: SPEEDS(0x10CD, 0xF33);
        case 0x20: SPEEDS(0x119A, 0x1014);
        case 0x23: SPEEDS(0x10CD, 0x10A4);
        case 0x22: SPEEDS(0x1266, 0x119A);
        case 0x21: SPEEDS(0x10CD, 0x1014);
        case 0x24: SPEEDS(0x10CD, 0x10A4);
        case 0x25: SPEEDS(0x10CD, 0x1014);
        case 0x26: SPEEDS(0x10CD, 0x1014);
        case 0x27: SPEEDS(0x10CD, 0x1014);
        case 0x28: SPEEDS(0x10CD, 0x1014);
        case 0xC0: SPEEDS(0x10CD, 0x1014);
        case 0xC1: SPEEDS(0x10CD, 0x1014);
        case 0xC2: SPEEDS(0x10CD, 0x1014);
        case 0xC3: SPEEDS(0x10CD, 0x1014);
        }
        /* no break */
    case 2:
        switch (gLevel) {
        case 0x15: SPEEDS(0x1266, 0x1014);
        case 0x16: SPEEDS(0x1266, 0x1014);
        case 0x17: SPEEDS(0x1266, 0x1014);
        case 0x18: SPEEDS(0x10CD, 0xE66);
        case 0x19: SPEEDS(0x1266, 0x10CD);
        case 0x1B: SPEEDS(0x1266, 0x1014);
        case 0x1A: SPEEDS(0x1266, 0x1014);
        case 0x1C: SPEEDS(0x1266, 0x1014);
        case 0x1D: SPEEDS(0x1266, 0x1014);
        case 0x1F: SPEEDS(0x1266, 0x1014);
        case 0x1E: SPEEDS(0x1266, 0x1014);
        case 0x20: SPEEDS(0x1266, 0x1014);
        case 0x23: SPEEDS(0x11EC, 0x1148);
        case 0x22: SPEEDS(0x1266, 0x1014);
        case 0x21: SPEEDS(0x1266, 0x1014);
        case 0x24: SPEEDS(0x1266, 0x1014);
        case 0x25: SPEEDS(0x1266, 0x1014);
        case 0x26: SPEEDS(0x1266, 0x1014);
        case 0x27: SPEEDS(0x1266, 0x1014);
        case 0x28: SPEEDS(0x1266, 0x1014);
        case 0xC0: SPEEDS(0x1266, 0x1014);
        case 0xC1: SPEEDS(0x1266, 0x1014);
        case 0xC2: SPEEDS(0x1266, 0x1014);
        case 0xC3: SPEEDS(0x1266, 0x1014);
        }
    }
    return 0x1000;
}

/* @implements main:0203D4DC ds trackSpeedAt
   the top speed on this track; each step of level takes an eighth of the vehicle's share off */
fx32 trackSpeedAt(s32 level) {
    fx32 top, share;

    switch (gVehicle) {
    case 2:
        top = 0x5E00;
        share = 0xB00;
        break;
    case 0:
        top = 0x6200;
        share = 0xE00;
        break;
    case 1:
        top = 0x5200;
        share = 0xB00;
        break;
    default:
        top = 0x6200;
        share = 0xE00;
        break;
    }
    top = FX_MulFunc(top, trackSpeedFactor());
    return top - FX_MulFunc(share, FX_MulFunc(level << 12, 0x200));
}

}
