/* collider.cpp: the two shapes an object can have when others run into it, a cylinder and a ball, and the list all of
   them are in. A test gives the time within the frame at which the two meet, with both on their way. */
#include "ds.h"
#include "nitro.h"
#include "collider.h"

extern "C" {

extern u8 vtCollider[];                         /* a table of functions with nothing in it */

HitTime pointMeetsBall(const Vec *from, const Vec *way, const Vec *to, fx32 radius);     /* when a point gets that near */
void vecMultAdd64(s64 s, const Vec *v, const Vec *add, Vec *out);

void colliderClearMask(Collider *self);
void colliderListAppend(ColliderList *self, Collider *item);
void colliderListRemove(ColliderList *self, Collider *item);
void colliderListClear(ColliderList *self);

/* @implements main:02019040 ds cylinderHitByBall
   first seen from above; where the ball is higher than the cylinder by then, it is tested against its top instead */
HitTime cylinderHitByBall(Collider *self, Collider *ball)
{
    Vec ownWay, ballWay, way, from, to;
    fx32 ballRadius;
    fx32 ownRadius;
    HitTime time;

    ownRadius = self->radius;
    ballRadius = ball->radius;

    VEC_Subtract(&self->to, &self->from, &ownWay);
    VEC_Subtract(&ball->to, &ball->from, &ballWay);
    VEC_Subtract(&ballWay, &ownWay, &way);
    from.x = ball->from.x;
    from.y = 0;
    from.z = ball->from.z;
    to.x = self->from.x;
    to.y = 0;
    to.z = self->from.z;
    way.y = 0;
    time = pointMeetsBall(&from, &way, &to, ownRadius + ballRadius);
    if (time != HIT_NEVER) {
        VEC_Subtract(&ballWay, &ownWay, &way);
        vecMultAdd64(time, &ballWay, &ball->from, &to);
        if (to.y - ball->radius > self->to.y + self->height) {
            from.x = ball->from.x;
            from.y = ball->from.y;
            from.z = ball->from.z;
            to.x = self->from.x;
            to.y = self->from.y + self->radius;
            to.z = self->from.z;
            time = pointMeetsBall(&from, &way, &to, ownRadius + ballRadius);
        }
    }
    return time;
}

/* @implements main:0201910C ds cylinderGetSize */
void cylinderGetSize(Collider *self, Vec16 *size)
{
    size->x = self->radius >> 4;
    size->y = self->height >> 4;
    size->z = self->radius >> 4;
}

/* @implements main:02019120 ds cylinderHit
   without an end for two cylinders, a mistake of the game; those are never tested */
HitTime cylinderHit(Collider *self, Collider *other)
{
    return other->hit(self);
}

/* @implements main:02019130 ds colliderInit */
Collider *colliderInit(Collider *self)
{
    self->next = NULL;
    self->prev = NULL;
    *(void **) self = vtCollider;
    self->mass = FX_ONE;
    colliderClearMask(self);
    return self;
}

/* @implements main:02019150 ds colliderPlace */
void colliderPlace(Collider *self, const Vec *at)
{
    self->from.x = at->x;
    self->from.y = at->y;
    self->from.z = at->z;
    self->to.x = at->x;
    self->to.y = at->y;
    self->to.z = at->z;
}

/* @implements main:0201916C ds colliderSetKind */
void colliderSetKind(Collider *self, s32 kind)
{
    u32 bit = kind - 1;

    self->mask[bit >> 5] |= 1 << (bit & 31);
}

/* @implements main:0201918C ds colliderUnsetKind */
void colliderUnsetKind(Collider *self, s32 kind)
{
    u32 bit = kind - 1;

    self->mask[bit >> 5] &= ~(1 << (bit & 31));
}

/* @implements main:020191AC ds colliderHasKind */
BOOL colliderHasKind(Collider *self, s32 kind)
{
    u32 bit = kind - 1;

    return (self->mask[bit >> 5] & (1 << (bit & 31))) ? TRUE : FALSE;
}

/* @implements main:020191D0 ds colliderClearMask */
void colliderClearMask(Collider *self)
{
    MIi_CpuClear32(0, self->mask, sizeof self->mask);
}

/* @implements main:020191E0 ds colliderListInit */
ColliderList *colliderListInit(ColliderList *self)
{
    self->head = NULL;
    self->tail = NULL;
    self->length = 0;
    colliderListClear(self);
    self->count = 0;
    self->axes[0] = 0;
    self->axes[1] = 2;
    self->left[0] = 0;
    self->left[1] = 0;
    self->left[2] = 0;
    return self;
}

/* @implements main:02019204 ds colliderListAdd */
void colliderListAdd(ColliderList *self, Collider *item)
{
    colliderListAppend(self, item);
    self->count++;
}

/* @implements main:02019218 ds colliderListTake */
void colliderListTake(ColliderList *self, Collider *item)
{
    colliderListRemove(self, item);
    self->count--;
}

#pragma thumb off

/* @implements main:0201922C ds colliderListAppend */
void colliderListAppend(ColliderList *self, Collider *item)
{
    if (self->tail != NULL) {
        item->prev = self->tail;
        self->tail->next = item;
    } else {
        self->head = item;
    }
    self->tail = item;
    self->length++;
}

/* @implements main:0201925C ds colliderListRemove */
void colliderListRemove(ColliderList *self, Collider *item)
{
    Collider *tail = self->tail;
    Collider *head = self->head;

    if (head == tail) {
        self->head = NULL;
        self->tail = NULL;
    } else if (head == item) {
        Collider *next = item->next;

        self->head = next;
        next->prev = NULL;
    } else if (tail == item) {
        Collider *prev = item->prev;

        self->tail = prev;
        prev->next = NULL;
    } else {
        Collider *prev = item->prev;
        Collider *next = item->next;

        prev->next = next;
        next->prev = prev;
    }
    item->next = NULL;
    item->prev = NULL;
    self->length--;
}

/* @implements main:020192D4 ds colliderListClear */
void colliderListClear(ColliderList *self)
{
    while (self->head != NULL) {
        colliderListRemove(self, self->head);
    }
}

#pragma thumb on

/* @implements main:02019300 ds ballHitByBall
   a little earlier than they touch: by 0.04 of a unit of their way */
HitTime ballHitByBall(Collider *self, Collider *ball)
{
    Vec ownWay, ballWay, way;
    HitTime time;

    VEC_Subtract(&self->to, &self->from, &ownWay);
    VEC_Subtract(&ball->to, &ball->from, &ballWay);
    VEC_Subtract(&ballWay, &ownWay, &way);
    time = pointMeetsBall(&ball->from, &way, &self->from, self->radius + ball->radius);
    if (time != HIT_NEVER) {
        time -= FX_DivFx64c(0xA0, VEC_Mag(&way));
        if (time < 0) {
            time = 0;
        }
    }
    return time;
}

/* @implements main:02019380 ds ballGetSize */
void ballGetSize(Collider *self, Vec16 *size)
{
    size->x = self->radius >> 4;
    size->y = self->radius >> 4;
    size->z = self->radius >> 4;
}

/* @implements main:02019394 ds ballHit */
HitTime ballHit(Collider *self, Collider *other)
{
    return other->hitByBall(self);
}

}
