/* itemBalloon.cpp: the balloons with a weapon or a gift in them, one kind of object for each colour. A popped one waits
   and grows again at the same place. */
#include "pickup.h"

/* the colours as racerGiveItem has them */
#define BALLOON_RED 1
#define BALLOON_BLUE 2
#define BALLOON_GREEN 3
#define BALLOON_YELLOW 4
#define BALLOON_RAINBOW 5

struct ItemBalloon : CourseObject {
    virtual void draw(Camera *cam);             /* +34 */
    virtual void initCollider(s32 kind, fx32 height, fx32 radius);      /* +38 */
    virtual void take(u16 player);              /* +3C */
    u8 pad78[8];                                /* 78: the picture */
    void *material;                             /* 80 */
    fx32 width, height;                         /* 84, 88 */
    u32 drawFlags;                              /* 8C: how the picture is drawn */
    Vec centre;                                 /* 90 */
    u8 pad9C[8];
    PickupPart part;                            /* A4 */
    fx32 colliderHeight;                        /* F8 */
    s32 wait;                                   /* FC */
    fx32 size;                                  /* 100: 0x1000 is full */
    s32 colour;                                 /* 104 */

    void itemBalloonFull();
    void itemBalloonGrow();
    void itemBalloonPopped();
};

/* The steps a balloon is compared with or put into, one constant for each place that names one. */
typedef void (ItemBalloon::*BalloonStep)();
static inline BalloonStep itemBalloonGetStep(ItemBalloon *self) { return (BalloonStep) self->step; }
extern const BalloonStep itemBalloonGrownFull, itemBalloonGrowAgain, itemBalloonTakenPop, itemBalloonIsGrowing,
    itemBalloonIsFull, itemBalloonStartFull;
const BalloonStep itemBalloonIsFull = &ItemBalloon::itemBalloonFull;
const BalloonStep itemBalloonIsGrowing = &ItemBalloon::itemBalloonGrow;
const BalloonStep itemBalloonTakenPop = &ItemBalloon::itemBalloonPopped;
const BalloonStep itemBalloonGrowAgain = &ItemBalloon::itemBalloonGrow;
const BalloonStep itemBalloonGrownFull = &ItemBalloon::itemBalloonFull;
const BalloonStep itemBalloonStartFull = &ItemBalloon::itemBalloonFull;

extern "C" {

extern s32 gRaceKind;                          /* the kind of race */

BOOL sceneIsBoss(s32 level);
void pickupDraw(void *self, void *view);     /* any pickup drawn, and touched */
void pickupHit(void *self, ObjectContact *contact);
void pickupTake(ItemBalloon *self, u16 player);
void racerGiveItem(PickupRacer *racer, s32 colour);

/* @implements main:020218A8 ds itemBalloonStart */
void itemBalloonStart(ItemBalloon *self)
{
    s32 file = -1;
    fx32 height = 0;

    pickupPartInit(&self->part);
    switch (self->kind) {
    case 0x9A:
        self->part.animA = 0x74D;
        self->part.animB = 0xB9C;
        file = 0x3CD;
        height = 0x4CD;
        self->colour = BALLOON_BLUE;
        break;
    case 0x93:
        if (sceneIsBoss(gLevel) && gRaceKind == 3)
            file = 0x140B;
        else
            file = 0x3D0;
        self->part.animA = 0x754;
        self->part.animB = 0xB9C;
        height = 0x4CD;
        self->colour = BALLOON_RED;
        break;
    case 0xB6:
        self->part.animA = 0x751;
        self->part.animB = 0xB9C;
        file = 0x3CE;
        height = 0x4CD;
        self->colour = BALLOON_GREEN;
        break;
    case 0x9C:
        file = 0x3CF;
        self->part.animA = 0x757;
        self->part.animB = 0xB9C;
        height = 0x4CD;
        self->colour = BALLOON_YELLOW;
        break;
    case 0x9B:
        file = 0x432;
        self->part.animA = 0x753;
        self->part.animB = 0xB9C;
        height = 0x4CD;
        self->colour = BALLOON_RAINBOW;
        break;
    }
    spriteObjectSetAsset(self, file);
    self->drawFlags = 20;
    solidObjectSetBox(self, &self->centre, self->width, 0x3000, self->width);
    pickupStartAnim((Pickup *) self);
    self->initCollider(14, height, 0x4CD);
    objectSetState(self, (ObjectStep) itemBalloonStartFull);
}

/* @implements main:02021A24 ds itemBalloonUpdate */
void itemBalloonUpdate(ItemBalloon *self)
{
    (self->*self->step)();
}

/* @implements main:02021A44 ds itemBalloonTake
   it can be taken when it is full or nearly so */
void itemBalloonTake(ItemBalloon *self, u16 player)
{
    if (itemBalloonIsFull == itemBalloonGetStep(self)
        || (itemBalloonIsGrowing == itemBalloonGetStep(self) && self->size > 0xCCD)) {
        pickupTake(self, player);
        objectSetState(self, (ObjectStep) itemBalloonTakenPop);
        racerGiveItem(gRacers[player], self->colour);
    }
}

/* @implements main:02021AF8 ds itemBalloonFull
   state */
void itemBalloonFull(ItemBalloon *self)
{
}

/* @implements main:02021AFC ds itemBalloonPopped
   state: five frames without a balloon */
void itemBalloonPopped(ItemBalloon *self)
{
    if (objectIsNewState(self))
        self->wait = 5;
    if (self->wait == 0)
        objectSetState(self, (ObjectStep) itemBalloonGrowAgain);
    else
        self->wait--;
}

/* @implements main:02021B38 ds itemBalloonGrow
   state: from nothing; from four fifths on it can be touched */
void itemBalloonGrow(ItemBalloon *self)
{
    if (objectIsNewState(self)) {
        self->part.isThere = 1;
        self->size = 0;
    }
    if (self->size >= FX_ONE) {
        self->size = FX_ONE;
        objectSetState(self, (ObjectStep) itemBalloonGrownFull);
    } else {
        if (self->size >= 0xCCD && (self->part.collider.flags & COLLIDER_OFF)) {
            pickupStartAnim((Pickup *) self);
            self->part.collider.flags &= ~COLLIDER_OFF;
        }
        self->size += 0x40;
    }
    placedSetScale(self, self->size, self->size, self->size);
}

/* @implements main:02021BB8 ds itemBalloonDestroy */
ItemBalloon *itemBalloonDestroy(ItemBalloon *self)
{
    pickupPartDestroy(&self->part);
    spriteObjectDestroy2(self);
    return self;
}

/* @implements main:02021BCC ds itemBalloonDelete */
ItemBalloon *itemBalloonDelete(ItemBalloon *self)
{
    pickupPartDestroy(&self->part);
    spriteObjectDestroy2(self);
    objectFree(self);
    return self;
}

/* @implements main:02021BE8 ds pickupDrawFromList
   this and the next: from the part at 0x48 or the one at 0xA4 to the whole, the compiler's step */
asm void pickupDrawFromList(void)
{
    push {r2}
    ldr r2, =0xFFFFFFB8
    add r0, r2, r0
    pop {r2}
    mov r12, r2
    ldr r2, =pickupDraw
    push {r2}
    mov r2, r12
    pop {pc}
}

/* @implements main:02021C04 ds pickupHitFromPart */
asm void pickupHitFromPart(void)
{
    push {r2}
    ldr r2, =0xFFFFFF5C
    add r0, r2, r0
    pop {r2}
    mov r12, r2
    ldr r2, =pickupHit
    push {r2}
    mov r2, r12
    pop {pc}
}

/* @implements main:02021C20 ds pickupDrawFromPart */
asm void pickupDrawFromPart(void)
{
    push {r2}
    ldr r2, =0xFFFFFF5C
    add r0, r2, r0
    pop {r2}
    mov r12, r2
    ldr r2, =pickupDraw
    push {r2}
    mov r2, r12
    pop {pc}
}

/* @implements main:02021C3C ds itemBalloonUpdateFromPart */
asm void itemBalloonUpdateFromPart(void)
{
    push {r2}
    ldr r2, =0xFFFFFF5C
    add r0, r2, r0
    pop {r2}
    mov r12, r2
    ldr r2, =itemBalloonUpdate
    push {r2}
    mov r2, r12
    pop {pc}
}

/* @implements main:02021C58 ds itemBalloonStartFromPart */
asm void itemBalloonStartFromPart(void)
{
    push {r2}
    ldr r2, =0xFFFFFF5C
    add r0, r2, r0
    pop {r2}
    mov r12, r2
    ldr r2, =itemBalloonStart
    push {r2}
    mov r2, r12
    pop {pc}
}

/* @implements main:02021C74 ds itemBalloonTakeFromPart */
asm void itemBalloonTakeFromPart(void)
{
    push {r2}
    ldr r2, =0xFFFFFF5C
    add r0, r2, r0
    pop {r2}
    mov r12, r2
    ldr r2, =itemBalloonTake
    push {r2}
    mov r2, r12
    pop {pc}
}

}
