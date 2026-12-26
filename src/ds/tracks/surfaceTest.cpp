/* surfaceTest.cpp: which groups of triangles a search of the track wants, by their flags. Each is given to
   surfaceHitsInit. 0x100 is what nothing touches but the few that ask for it; 0x400 is the ground wheels stand on.
   The game built this file with the compiler's earlier version, as it did surfacefilters.cpp. */
/* @compiler 1.2/sp4 */
#include "ds.h"

extern "C" {
#include "surface.h"

#pragma thumb off

static inline BOOL isAny(u32 flags) {
    if (flags != 0)
        flags = TRUE;
    return flags;
}

static inline BOOL isNone(u32 flags) {
    if (flags != 0)
        flags = FALSE;
    else
        flags = TRUE;
    return flags;
}

/* @implements itcm:01FFF790 ds surfaceTestShadow
   shadows fall on it */
BOOL surfaceTestShadow(u32 flags) {
    flags &= SURFACE_DRIVE;
    return isAny(flags);
}

/* @implements itcm:01FFF79C ds surfaceTestCar
   what a car runs into: not the ground its wheels feel for, and not water */
BOOL surfaceTestCar(u32 flags) {
    flags &= 0x20500;
    return isNone(flags);
}

/* @implements itcm:01FFF7B4 ds surfaceTestGround */
BOOL surfaceTestGround(u32 flags) {
    flags &= 0x100;
    return isNone(flags);
}

/* @implements itcm:01FFF7C4 ds surfaceTestPlane */
BOOL surfaceTestPlane(u32 flags) {
    flags &= 0xE0500;
    return isNone(flags);
}

/* @implements itcm:01FFF7DC ds surfaceTestHovercraft */
BOOL surfaceTestHovercraft(u32 flags) {
    flags &= 0xA0500;
    return isNone(flags);
}

/* @implements itcm:01FFF7F4 ds surfaceTestWheel */
BOOL surfaceTestWheel(u32 flags) {
    flags &= SURFACE_DRIVE;
    return isAny(flags);
}

/* @implements itcm:01FFF800 ds surfaceTestWater */
BOOL surfaceTestWater(u32 flags) {
    flags &= SURFACE_WATER;
    return isAny(flags);
}

/* @implements itcm:01FFF80C ds surfaceTestCamera */
BOOL surfaceTestCamera(u32 flags) {
    flags &= 0xD0100;
    return isNone(flags);
}

#pragma thumb on

}
