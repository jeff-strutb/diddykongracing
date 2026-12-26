/* surfacefilters.cpp: the questions "does this surface count?" that callers of the collision hand over. Each caller has
   its own, so that several are the same. The game built this file with the compiler's earlier version. */
/* @compiler 1.2/sp4 */
#include "ds.h"
#include "surface.h"

extern "C" {

#define SURFACE_4 0x4
#define SURFACE_8 0x8
#define SURFACE_100 0x100
#define SURFACE_40000 0x40000

#pragma thumb off

static inline BOOL isAny(u32 flags) { if (flags != 0) flags = TRUE; return flags; }
static inline BOOL isNone(u32 flags) { if (flags != 0) flags = FALSE; else flags = TRUE; return flags; }

/* @implements main:0205DAB8 ds surfaceForDrop */
BOOL surfaceForDrop(u32 flags)
{
    flags &= (SURFACE_WATER | SURFACE_DRIVE | SURFACE_100);
    return isNone(flags);
}

/* @implements main:0205DAD0 ds surfaceForLifeBalloon */
BOOL surfaceForLifeBalloon(u32 flags)
{
    flags &= SURFACE_100;
    return isNone(flags);
}

/* @implements main:0205DAE0 ds surfaceForRacerHead
   what is over a racer */
BOOL surfaceForRacerHead(u32 flags)
{
    flags &= SURFACE_4;
    return isAny(flags);
}

/* @implements main:0205DAEC ds surfaceForBeast */
BOOL surfaceForBeast(u32 flags)
{
    flags &= SURFACE_DRIVE;
    return isAny(flags);
}

/* @implements main:0205DAF8 ds surfaceForShot */
BOOL surfaceForShot(u32 flags)
{
    flags &= (SURFACE_WATER | SURFACE_100);
    return isNone(flags);
}

/* @implements main:0205DB10 ds surfaceForProp */
BOOL surfaceForProp(u32 flags)
{
    flags &= SURFACE_DRIVE;
    return isAny(flags);
}

/* @implements main:0205DB1C ds surfaceForSlick */
BOOL surfaceForSlick(u32 flags)
{
    flags &= SURFACE_DRIVE;
    return isAny(flags);
}

/* @implements main:0205DB28 ds surfaceForArenaCoin */
BOOL surfaceForArenaCoin(u32 flags)
{
    flags &= SURFACE_100;
    return isNone(flags);
}

/* @implements main:0205DB38 ds surfaceForPushProp */
BOOL surfaceForPushProp(u32 flags)
{
    flags &= SURFACE_100;
    return isNone(flags);
}

/* @implements main:0205DB48 ds surfaceForStanding */
BOOL surfaceForStanding(u32 flags)
{
    flags &= (SURFACE_DRIVE | SURFACE_100);
    return isNone(flags);
}

/* @implements main:0205DB58 ds surfaceForMissile */
BOOL surfaceForMissile(u32 flags)
{
    flags &= (SURFACE_40000 | SURFACE_100);
    return isNone(flags);
}

/* @implements main:0205DB70 ds surfaceForArenaShot */
BOOL surfaceForArenaShot(u32 flags)
{
    flags &= (SURFACE_100 | SURFACE_8);
    return isNone(flags);
}

#pragma thumb on

}
