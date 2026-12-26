/* listCommands.cpp: commands of the geometry engine written into a display list, by the shortest one that will do. The
   library has the same for corners and places in a texture; these save the calls, and the "loose" ones write a
   list that is not packed, a word for each command (see LooseList in model.cpp). They are assembly: they use lr as a
   register and jump into the function that closes the command. The C beside them serves machines without this one's
   instructions (DS_NO_ASM). */
#include "ds.h"
#include "nitro.h"
#include "model.h"

extern "C" {

#define VTX_16 0x23
#define VTX_10_XYZ 0x24
#define VTX_XY 0x25
#define VTX_XZ 0x26
#define TEXCOORD 0x22
#define PACK(low, high) ((u32) (u16) (low) | (u32) (high) << 16)

extern u32 gPolygonId;
extern u8 gMirrored;                                            /* the whole picture, left and right */

typedef struct LooseList LooseList;
void looseListPut1(LooseList *self, u32 command, u32 a);
void looseListPut2(LooseList *self, u32 command, u32 a, u32 b);
void looseListNext(LooseList *self, s32 params);
void G3C_Vtx10(GXDLInfo *list, fx16 x, fx16 y, fx16 z);
void mtx33Scale(const Mtx33 *m, Mtx33 *out, fx32 s);

void looseListClose(LooseList *self, s32 params);
void listVtx10(GXDLInfo *list, fx16 x, fx16 y, fx16 z);

#pragma thumb off

/* @implements itcm:01FFC508 ds modelPushJoints
   the matrix of every joint seen from the camera, one after the other onto the stack of matrices */
void modelPushJoints(Model *self, const Mtx43 *view, GXDLInfo *list) {
    ModelFile *file = self->file;
    u16 count = file->joints;

    if (file->flags & 1) {
        Mtx43 m;
        for (u32 i = 0; i < count; i++) {
            MTX_Concat43(&self->joints[i], view, &m);
            G3C_LoadMtx43(list, &m);
            G3C_PushMtx(list);
        }
    } else {
        Mtx43 m;
        for (u32 i = 0; i < count; i++) {
            MTX_Concat43(&self->joints[i], view, &m);
            mtx33Scale((Mtx33 *) &m, (Mtx33 *) &m, 64 * FX_ONE);
            G3C_LoadMtx43(list, &m);
            G3C_PushMtx(list);
        }
    }
}

#ifndef DS_NO_ASM

/* @implements itcm:01FFC5F4 ds listVtx16 */
asm void listVtx16(GXDLInfo *list, fx16 x, fx16 y, fx16 z) {
    stmdb sp!, {r0, lr}
    mvn lr, #0
    and r1, r1, lr, lsr #16
    orr r2, r1, r2, lsl #16
    and r3, r3, lr, lsr #16
    mov r1, #VTX_16
    bl G3CS_Direct2
    ldmia sp!, {r0, lr}
    mov r1, #2
    b G3C_UpdateGXDLInfo
}

/* @implements itcm:01FFC61C ds looseListVtx16 */
asm void looseListVtx16(LooseList *list, fx16 x, fx16 y, fx16 z) {
    stmdb sp!, {r0, lr}
    mvn lr, #0
    and r1, r1, lr, lsr #16
    orr r2, r1, r2, lsl #16
    and r3, r3, lr, lsr #16
    mov r1, #VTX_16
    blx looseListPut2
    ldmia sp!, {r0, lr}
    mov r1, #2
    b looseListClose
}

#else

void listVtx16(GXDLInfo *list, fx16 x, fx16 y, fx16 z) {
    G3CS_Direct2(list, VTX_16, PACK(x, y), (u16) z);
    G3C_UpdateGXDLInfo(list, 2);
}

void looseListVtx16(LooseList *list, fx16 x, fx16 y, fx16 z) {
    looseListPut2(list, VTX_16, PACK(x, y), (u16) z);
    looseListClose(list, 2);
}

#endif

/* @implements itcm:01FFC644 ds looseListClose
   looseListNext, near enough for a jump */
void looseListClose(LooseList *self, s32 params) {
    looseListNext(self, params);
}

#ifndef DS_NO_ASM

/* @implements itcm:01FFC650 ds listVtxXY
   a corner with the z of the last one */
asm void listVtxXY(GXDLInfo *list, fx16 x, fx16 y) {
    stmdb sp!, {r0, lr}
    mvn lr, #0
    and r1, r1, lr, lsr #16
    orr r2, r1, r2, lsl #16
    mov r1, #VTX_XY
    bl G3CS_Direct1
    ldmia sp!, {r0, lr}
    mov r1, #1
    b G3C_UpdateGXDLInfo
}

/* @implements itcm:01FFC674 ds looseListVtxXY */
asm void looseListVtxXY(LooseList *list, fx16 x, fx16 y) {
    stmdb sp!, {r0, lr}
    mvn lr, #0
    and r1, r1, lr, lsr #16
    orr r2, r1, r2, lsl #16
    mov r1, #VTX_XY
    blx looseListPut1
    ldmia sp!, {r0, lr}
    mov r1, #1
    b looseListClose
}

/* @implements itcm:01FFC698 ds listVtxXZ
   a corner with the y of the last one */
asm void listVtxXZ(GXDLInfo *list, fx16 x, fx16 z) {
    stmdb sp!, {r0, lr}
    mvn lr, #0
    and r1, r1, lr, lsr #16
    orr r2, r1, r2, lsl #16
    mov r1, #VTX_XZ
    bl G3CS_Direct1
    ldmia sp!, {r0, lr}
    mov r1, #1
    b G3C_UpdateGXDLInfo
}

/* @implements itcm:01FFC6BC ds listTexCoord
   in points of the texture, 12 bits behind the point */
asm void listTexCoord(GXDLInfo *list, fx32 s, fx32 t) {
    stmdb sp!, {r0, lr}
    mov r1, r1, asr #8
    mov r1, r1, lsl #16
    mov r1, r1, lsr #16
    mov r2, r2, lsr #8
    orr r2, r1, r2, lsl #16
    mov r1, #TEXCOORD
    bl G3CS_Direct1
    ldmia sp!, {r0, lr}
    mov r1, #1
    b G3C_UpdateGXDLInfo
}

#else

void listVtxXY(GXDLInfo *list, fx16 x, fx16 y) {
    G3CS_Direct1(list, VTX_XY, PACK(x, y));
    G3C_UpdateGXDLInfo(list, 1);
}

void looseListVtxXY(LooseList *list, fx16 x, fx16 y) {
    looseListPut1(list, VTX_XY, PACK(x, y));
    looseListClose(list, 1);
}

void listVtxXZ(GXDLInfo *list, fx16 x, fx16 z) {
    G3CS_Direct1(list, VTX_XZ, PACK(x, z));
    G3C_UpdateGXDLInfo(list, 1);
}

void listTexCoord(GXDLInfo *list, fx32 s, fx32 t) {
    G3CS_Direct1(list, TEXCOORD, PACK(s >> 8, t >> 8));
    G3C_UpdateGXDLInfo(list, 1);
}

#endif

/* @implements itcm:01FFCD44 ds polygonNextId
   12 to 63 in turn: polygons one can see through hide each other when they have the same number */
s32 polygonNextId(void) {
    gPolygonId++;
    if (gPolygonId > 51)
        gPolygonId = 0;
    return gPolygonId + 12;
}

#ifndef DS_NO_ASM

/* @implements itcm:01FFCD74 ds listVtx
   in the short form when all three are multiples of 64 */
asm void listVtx(GXDLInfo *list, fx16 x, fx16 y, fx16 z) {
    tst r1, #63
    tsteq r2, #63
    tsteq r3, #63
    beq listVtx10
    b listVtx16
}

#else

void listVtx(GXDLInfo *list, fx16 x, fx16 y, fx16 z) {
    if (((x | y | z) & 63) == 0)
        listVtx10(list, x, y, z);
    else
        listVtx16(list, x, y, z);
}

#endif

/* @implements itcm:01FFCD88 ds listVtx10 */
void listVtx10(GXDLInfo *list, fx16 x, fx16 y, fx16 z) {
    G3C_Vtx10(list, x, y, z);
}

#ifndef DS_NO_ASM

/* @implements itcm:01FFCD94 ds listVtxAfter
   the same with the last corner known: as the way from it when it lies near */
asm void listVtxAfter(GXDLInfo *list, fx16 x, fx16 y, fx16 z, s32 lastX, s32 lastY, s32 lastZ) {
    tst r1, #63
    tsteq r2, #63
    tsteq r3, #63
    beq listVtx10
    stmdb sp!, {r4, r5, r6, lr}
    ldr r4, [sp, #16]
    ldr r5, [sp, #20]
    ldr r6, [sp, #24]
    subs lr, r1, r4
    mvnmi lr, lr
    cmp lr, #512
    bge far
    subs lr, r2, r5
    mvnmi lr, lr
    cmp lr, #512
    bge far
    subs lr, r3, r6
    mvnmi lr, lr
    cmp lr, #512
    bge far
    sub r1, r1, r4
    sub r2, r2, r5
    sub r3, r3, r6
    blx G3C_VtxDiff
    ldmia sp!, {r4, r5, r6, lr}
    bx lr
far:
    bl listVtx16
    ldmia sp!, {r4, r5, r6, lr}
    bx lr
}

#else

void listVtxAfter(GXDLInfo *list, fx16 x, fx16 y, fx16 z, s32 lastX, s32 lastY, s32 lastZ) {
    s32 dx = x - lastX, dy = y - lastY, dz = z - lastZ;

    if (((x | y | z) & 63) == 0)
        listVtx10(list, x, y, z);
    else if (dx >= -512 && dx < 512 && dy >= -512 && dy < 512 && dz >= -512 && dz < 512)
        G3C_VtxDiff(list, dx, dy, dz);
    else
        listVtx16(list, x, y, z);
}

#endif

/* @implements itcm:01FFCE08 ds drawSetMirrored */
void drawSetMirrored(BOOL mirrored) {
    gMirrored = mirrored;
}

/* @implements itcm:01FFCE18 ds drawIsMirrored */
BOOL drawIsMirrored(void) {
    return gMirrored ? TRUE : FALSE;
}

/* @implements itcm:01FFCE34 ds drawGetSides
   the sides of polygons to be drawn, for G3C_PolygonAttr: a mirror turns front to back */
s32 drawGetSides(void) {
    return gMirrored ? 1 : 2;
}

#pragma thumb on

}
