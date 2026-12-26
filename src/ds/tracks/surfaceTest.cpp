/* surfaceTest.cpp: which groups of triangles a search of the track wants, by their flags. Each is given to
   surfaceHitsInit. 0x100 is what nothing touches but the few that ask for it; 0x400 is the ground wheels stand on.
   Those that ask for groups without some flags keep a result no compiler would, and are assembly here; the C of each
   stands beside it for machines without this one's instructions (DS_NO_ASM). */
#include "ds.h"

extern "C" {
#include "surface.h"

#pragma thumb off

static inline BOOL isAny(u32 flags) {
    if (flags != 0)
        flags = TRUE;
    return flags;
}

/* @implements itcm:01FFF790 ds surfaceTestShadow
   shadows fall on it */
BOOL surfaceTestShadow(u32 flags) {
    flags &= SURFACE_DRIVE;
    return isAny(flags);
}

#ifndef DS_NO_ASM

/* @implements itcm:01FFF79C ds surfaceTestCar
   what a car runs into: not the ground its wheels feel for, and not water */
asm BOOL surfaceTestCar(u32 flags) {
    ldr r1, =0x20500
    ands r0, r0, r1
    moveq r0, #1
    movne r0, #0
    bx lr
}

#else

BOOL surfaceTestCar(u32 flags) {
    return (flags & 0x20500) == 0;
}

#endif

#ifndef DS_NO_ASM

/* @implements itcm:01FFF7B4 ds surfaceTestGround */
asm BOOL surfaceTestGround(u32 flags) {
    ands r0, r0, #0x100
    moveq r0, #1
    movne r0, #0
    bx lr
}

#else

BOOL surfaceTestGround(u32 flags) {
    return (flags & 0x100) == 0;
}

#endif

#ifndef DS_NO_ASM

/* @implements itcm:01FFF7C4 ds surfaceTestPlane */
asm BOOL surfaceTestPlane(u32 flags) {
    ldr r1, =0xE0500
    ands r0, r0, r1
    moveq r0, #1
    movne r0, #0
    bx lr
}

#else

BOOL surfaceTestPlane(u32 flags) {
    return (flags & 0xE0500) == 0;
}

#endif

#ifndef DS_NO_ASM

/* @implements itcm:01FFF7DC ds surfaceTestHovercraft */
asm BOOL surfaceTestHovercraft(u32 flags) {
    ldr r1, =0xA0500
    ands r0, r0, r1
    moveq r0, #1
    movne r0, #0
    bx lr
}

#else

BOOL surfaceTestHovercraft(u32 flags) {
    return (flags & 0xA0500) == 0;
}

#endif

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

#ifndef DS_NO_ASM

/* @implements itcm:01FFF80C ds surfaceTestCamera */
asm BOOL surfaceTestCamera(u32 flags) {
    ldr r1, =0xD0100
    ands r0, r0, r1
    moveq r0, #1
    movne r0, #0
    bx lr
}

#else

BOOL surfaceTestCamera(u32 flags) {
    return (flags & 0xD0100) == 0;
}

#endif

#pragma thumb on

}
