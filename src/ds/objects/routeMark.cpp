/* routeMark.cpp: the numbered marks of a challenge that a vehicle has to pass one after the other. Something that
   touches a mark sets `isHit`; the mark swells and is gone for three seconds. The two functions for the second table
   of all objects of the island are here too. */
#include "ds.h"
#include "nitro.h"
#include "hub.h"

enum { MARK_OFF, MARK_READY, MARK_TAKEN, MARK_GONE, MARK_BACK };

struct RouteMark : HubSpriteObject {
    s32 number;                         /* A4 */
    u8 isHit;                           /* A8 */
    u8 isHidden;                        /* A9 */
    u8 padAA[2];
    s32 timer;                          /* AC */
    s32 stage;                          /* B0 */
};

extern "C" {

extern u8 vtRouteMark[];
extern u8 vtRouteMarkPart[];
extern const fx32 routeMarkSizes[10];   /* the size of a mark that has been taken */
extern s32 routeMarkCount;              /* how many marks there are */

void routeMarkDraw(RouteMark *self, HubCamera *view);

/* @implements ov1:020E37AC ds routeMarkStart */
void routeMarkStart(RouteMark *self)
{
    self->timer = 0;
    routeMarkCount++;
    self->number = -1;
    self->stage = MARK_OFF;
}

/* @implements ov1:020E37D0 ds routeMarkSetNumber */
void routeMarkSetNumber(RouteMark *self, s32 number)
{
    self->number = number;
    spriteObjectSetAsset(self, 0xE6F);
    self->width = FX_MulFunc(0x4CD, self->width);
    self->height = FX_MulFunc(0x4CD, self->height);
    mapAdd(self, 0x12AA, 0x12AB, 0, 0);
    self->stage = MARK_READY;
}

/* @implements ov1:020E382C ds routeMarkUpdate */
void routeMarkUpdate(RouteMark *self)
{
    switch (self->stage) {
    case MARK_OFF:
        break;
    case MARK_READY:
        if (self->isHit) {
            self->timer = 0;
            self->stage = MARK_TAKEN;
        }
        break;
    case MARK_TAKEN:
        self->timer++;
        if (self->timer == 11) {
            self->stage = MARK_GONE;
            mapRemove(self);
            self->timer = 0;
        }
        break;
    case MARK_GONE:
        self->timer++;
        if (self->isHit) {
            self->timer = 0;
        }
        if (self->timer == 180) {
            self->stage = MARK_BACK;
            mapAdd(self, 0x12AA, 0x12AB, 0, 0);
            self->timer = 10;
        }
        break;
    case MARK_BACK:
        self->timer--;
        if (self->isHit) {
            self->stage = MARK_TAKEN;
        }
        if (self->timer == 0) {
            self->stage = MARK_READY;
        }
        break;
    }
}

/* @implements ov1:020E3918 ds routeMarkDestroy */
RouteMark *routeMarkDestroy(RouteMark *self)
{
    *(void **) self = vtRouteMark;
    self->vt2 = vtRouteMarkPart;
    routeMarkCount--;
    if (self->stage != MARK_GONE) {
        mapRemove(self);
    }
    spriteObjectDestroy2(self);
    return self;
}

/* @implements ov1:020E3950 ds routeMarkDelete */
RouteMark *routeMarkDelete(RouteMark *self)
{
    *(void **) self = vtRouteMark;
    self->vt2 = vtRouteMarkPart;
    routeMarkCount--;
    if (self->stage != MARK_GONE) {
        mapRemove(self);
    }
    spriteObjectDestroy2(self);
    objectFree(self);
    return self;
}

/* @implements ov1:020E3990 ds routeMarkDraw */
void routeMarkDraw(RouteMark *self, HubCamera *view)
{
    GXDLInfo list;
    fx32 width, height;
    BOOL scaled;

    if (self->stage != MARK_GONE && self->stage != MARK_OFF && !self->isHidden) {
        self->scale.y = self->scale.x = self->timer > 0 ? routeMarkSizes[self->timer - 1] : FX_ONE;
        scaled = FALSE;
        drawListBegin(&list);
        if (self->scale.x != FX_ONE || self->scale.y != FX_ONE) {
            width = self->width;
            height = self->height;
            self->width = width * self->scale.x >> 12;
            scaled = TRUE;
            self->height = self->height * self->scale.y >> 12;
        }
        billboardDrawAt(self->picture, view, &list, &self->pos);
        if (scaled) {
            self->width = width;
            self->height = height;
        }
        drawListEnd(&list);
    }
}

/* @implements ov1:020E3A38 ds routeMarkIsReady */
BOOL routeMarkIsReady(RouteMark *self)
{
    if (self->stage == MARK_GONE || self->stage == MARK_OFF || self->isHidden || self->scale.x != FX_ONE) {
        return FALSE;
    }
    return TRUE;
}

/* @implements ov1:020E3A64 ds hubObjectThunk
   the second function of the second table of every object: self is the table's place in the object */
asm void hubObjectThunk(void)
{
    push {r2}
    ldr r2, =0xFFFFFFB8
    add r0, r2, r0
    pop {r2}
    mov r12, r2
    ldr r2, =solidObjectGetAreas
    push {r2}
    mov r2, r12
    pop {pc}
}

/* @implements ov1:020E3A80 ds routeMarkDrawThunk */
asm void routeMarkDrawThunk(void)
{
    push {r2}
    ldr r2, =0xFFFFFFB8
    add r0, r2, r0
    pop {r2}
    mov r12, r2
    ldr r2, =routeMarkDraw
    push {r2}
    mov r2, r12
    pop {pc}
}

}
