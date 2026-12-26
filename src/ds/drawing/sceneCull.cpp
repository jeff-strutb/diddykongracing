/* sceneCull.cpp: what of a scene can be seen. A track is divided into rooms, and for the room the camera stands in a row
   of bits says which others are seen from there; a thing outside those is left out, and so is one whose box lies wholly
   on the far side of one of the six planes of the picture. */
#include "ds.h"
#include "nitro.h"
#include "scene.h"

extern "C" {

#define DRAWN_ITEMS 180                                         /* a frame has room for so many */

typedef struct { fx32 x, y, z, w; } Vec4;
typedef struct { u32 *count; } Rooms;                           /* the track's file begins with the number of them */

void mtx44Mul(const Mtx44 *a, const Mtx44 *b, Mtx44 *ab);
BOOL sceneIsRoomHidden(Scene *self, SceneItem *item, u32 *seen);
void mtx44AddToColumns(Mtx44 *corners, const Vec *way, fx32 w);     /* moves all four */

#pragma thumb off

/* @implements itcm:01FF84D0 ds roomIsSeen
   a room there is none of counts as seen */
u32 roomIsSeen(const Rooms *rooms, const u32 *seen, u32 room) {
    if (room >= *rooms->count)
        return TRUE;
    return seen[room >> 5] & 1 << (room & 31);
}

#ifndef DS_NO_ASM

/* @implements itcm:01FFC380 ds clipPlanesOutside
   a bit for each plane of the picture all four corners lie outside of */
asm u32 clipPlanesOutside(const Mtx44 *corners) {
    stmdb sp!, {r4}
    mov r1, r0
    mov r0, #63
    mov r4, #4
corner:
    ldr r2, [r1, #12]
    ldr r3, [r1, #8]
    cmp r3, r2
    biclt r0, r0, #32
    cmn r3, r2
    ldr r3, [r1, #4]
    bicge r0, r0, #16
    cmp r3, r2
    biclt r0, r0, #8
    cmn r3, r2
    ldr r3, [r1], #16
    bicge r0, r0, #4
    cmp r3, r2
    biclt r0, r0, #2
    cmn r3, r2
    bicge r0, r0, #1
    cmp r0, #0
    subnes r4, r4, #1
    bne corner
    ldmia sp!, {r4}
    bx lr
}

#else

u32 clipPlanesOutside(const Mtx44 *corners) {
    const Vec4 *corner = (const Vec4 *) corners;
    u32 outside = 63;
    s32 i;

    for (i = 0; i < 4 && outside; i++) {
        s64 w = corner[i].w;
        if (corner[i].z < w)
            outside &= ~32;
        if (corner[i].z + w >= 0)
            outside &= ~16;
        if (corner[i].y < w)
            outside &= ~8;
        if (corner[i].y + w >= 0)
            outside &= ~4;
        if (corner[i].x < w)
            outside &= ~2;
        if (corner[i].x + w >= 0)
            outside &= ~1;
    }
    return outside;
}

#endif

/* a thing's box as SceneItem keeps it */
typedef struct { Vec corner, size; } ItemBox;

static inline void cornerSet(Mtx44 *corners, s32 n, fx32 x, fx32 y, fx32 z) {
    corners->m[n][0] = x;
    corners->m[n][1] = y;
    corners->m[n][2] = z;
    corners->m[n][3] = FX_ONE;
}

/* @implements itcm:01FFC3E4 ds boxIsInView
   its floor is brought into the picture, and from there the height is added for its top */
BOOL boxIsInView(const ItemBox *box, const Mtx44 *clip) {
    Mtx44 floor, seen;
    u32 outside;
    fx32 x = box->corner.x, width = box->size.x, depth = box->size.z;
    fx32 y = box->corner.y, z = box->corner.z;

    cornerSet(&floor, 0, x, y, z);
    cornerSet(&floor, 1, x, y, z + depth);
    cornerSet(&floor, 2, x + width, y, z + depth);
    cornerSet(&floor, 3, x + width, y, z);
    mtx44Mul(&floor, clip, &seen);
    outside = clipPlanesOutside(&seen);
    if (outside != 0) {
        Vec up;
        fx32 height = box->size.y;
        up.x = FX_MUL(height, clip->m[1][0]);
        up.y = FX_MUL(height, clip->m[1][1]);
        up.z = FX_MUL(height, clip->m[1][2]);
        mtx44AddToColumns(&seen, &up, FX_MUL(height, clip->m[1][3]));
        outside &= clipPlanesOutside(&seen);
    }
    return outside == 0;
}

/* @implements itcm:01FFCC40 ds mainSceneFindSeen
   marks the items that can be seen and collects them */
void mainSceneFindSeen(MainScene *self, SceneItem **items, s32 *count) {
    Mtx44 view, clip;
    SceneItem *item;

    *count = 0;
    MTX_Copy43To44_(&self->view.matrix, &view);
    mtx44Mul(&view, &self->matrix, &clip);
    for (item = self->items.head; item; item = item->next) {
        item->flags &= ~3;
        if (!(item->flags & 0x10)) {
            if (item->flags & 0xC) {
                item->flags |= 3;
            } else if (!(self->seenRooms && sceneIsRoomHidden(self, item, self->seenRooms))
                       && (!self->useBoxes || boxIsInView((ItemBox *) &item->corner, &clip))) {
                item->flags |= 3;
            }
        }
        if (item->flags & 3 && *count < DRAWN_ITEMS) {
            items[*count] = item;
            (*count)++;
        }
    }
}

#pragma thumb on

}
