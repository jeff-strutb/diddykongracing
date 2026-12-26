/* tajToken.cpp: a token of Taj's challenge on the island. When the player or Taj has taken it, it swells and shrinks away
   within ten frames. */
#include "ds.h"
#include "nitro.h"
#include "hub.h"

#define TOKEN_FRAMES 10

struct TajToken : HubSpriteObject {
    u8 taken;                           /* A4 */
    s32 age;                            /* A8: since it was taken */
};

extern "C" {

extern u8 vtTajToken[];
extern u8 vtTajTokenPart[];
extern const fx32 tajTokenSizes[TOKEN_FRAMES];         /* the size of a token that has been taken */

void tajTokenDraw(TajToken *self, HubCamera *view);

/* @implements ov1:020E8290 ds tajTokenStart */
void tajTokenStart(TajToken *self)
{
    spriteObjectSetAsset(self, 0xE2F);
    self->age = 0;
    mapAdd(self, 0xE91, 0xE92, 0, 0);
    mapAddAtEdge(self, 0xC9C, 0xC9D);
}

/* @implements ov1:020E82CC ds tajTokenUpdate */
void tajTokenUpdate(TajToken *self)
{
    if (!self->taken) {
        self->age = 0;
        return;
    }
    self->age++;
    if (self->age > TOKEN_FRAMES) {
        objectKill(self);
    }
}

/* @implements ov1:020E8300 ds tajTokenDestroy */
TajToken *tajTokenDestroy(TajToken *self)
{
    *(void **) self = vtTajToken;
    self->vt2 = vtTajTokenPart;
    mapRemove(self);
    mapRemoveAtEdge(self);
    spriteObjectDestroy2(self);
    return self;
}

/* @implements ov1:020E8328 ds tajTokenDelete */
TajToken *tajTokenDelete(TajToken *self)
{
    *(void **) self = vtTajToken;
    self->vt2 = vtTajTokenPart;
    mapRemove(self);
    mapRemoveAtEdge(self);
    spriteObjectDestroy2(self);
    objectFree(self);
    return self;
}

/* @implements ov1:020E8358 ds tajTokenDraw */
void tajTokenDraw(TajToken *self, HubCamera *view)
{
    if (!self->taken || self->age <= TOKEN_FRAMES) {
        self->scale.y = self->scale.x = self->age > 0 ? tajTokenSizes[self->age - 1] : FX_ONE;
        spriteObjectDraw(self, view);
    }
}

/* @implements ov1:020E8394 ds tajTokenSetTaken */
void tajTokenSetTaken(TajToken *self, u8 taken)
{
    self->taken = taken;
    if (taken == TRUE) {
        mapRemove(self);
        mapRemoveAtEdge(self);
    }
}

/* @implements ov1:020E83B0 ds tajTokenDrawThunk */
asm void tajTokenDrawThunk(void)
{
    push {r2}
    ldr r2, =0xFFFFFFB8
    add r0, r2, r0
    pop {r2}
    mov r12, r2
    ldr r2, =tajTokenDraw
    push {r2}
    mov r2, r12
    pop {pc}
}

}
