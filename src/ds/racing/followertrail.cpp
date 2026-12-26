/* followertrail.cpp: what a racer draws behind him in a row: his lives as balloons, or the coins he carries
   home. Each goes from its own place to that of the one before it; when the racer has come far enough all places
   move up by one. */
#include "ds.h"
#include "nitro.h"

extern "C" {

#define FOLLOWERS_MOST 5

struct Follower {
    virtual void drop();                        /* +00 */
    virtual void goToBase(void *base);          /* +04: it is brought home */
    Vec pos;                                    /* 04 */
    const Vec *next;                            /* 10: the place of the one before, or the head of the row */
    fx32 part;                                  /* 14: of the way there, 0 to 1 */
    fx32 delay;                                 /* 18: the part at which it joined the row */
    s32 place;                                  /* 1C: in the row */
};                                              /* 20 */
typedef struct { u8 pad00[0x20]; Vec pos; } FollowerOwner;
typedef struct {
    Follower *items[FOLLOWERS_MOST];            /* 00 */
    s32 count;                                  /* 14 */
    FollowerOwner *owner;                       /* 18 */
    Vec pos;                                    /* 1C: the head of the row */
    fx32 part;                                  /* 28 */
    fx32 spacing;                               /* 2C */
    fx32 minStep;                               /* 30: square of how far the owner must be from the head to pull it */
    fx32 rate;                                  /* 34: 1 / spacing */
} FollowerTrail;                                /* 38 */

fx32 vecDistanceSquared(const Vec *a, const Vec *b);                 /* the square of the distance */
fx32 fxWrap(fx32 x, fx32 low, fx32 high);
void vecLerp(const Vec *a, const Vec *b, Vec *out, fx32 t);
void vecScale(fx32 s, const Vec *v, Vec *out);

/* @implements ov0:020F6470 ds followerGetPos */
void followerGetPos(Follower *self, Vec *out) {
    fx32 part = self->part;

    if (self->delay > 0) {
        part -= self->delay;
        if (part < 0)
            part = 0;
    }
    vecLerp(&self->pos, self->next, out, part);
}

/* @implements ov0:020F6490 ds followerDrop
   nothing, unless a kind of follower has its own */
void followerDrop(Follower *self) {
}

/* @implements ov0:020F6494 ds followerGoToBase
   nothing, unless a kind of follower has its own */
void followerGoToBase(Follower *self, void *base) {
}

/* @implements ov0:020F6498 ds followerTrailInit */
void followerTrailInit(FollowerTrail *self) {
    self->count = 0;
    self->owner = NULL;
    self->part = 0;
    self->spacing = 0x800;
    self->minStep = 0x400;
    self->rate = 0x2000;
}

/* @implements ov0:020F64B0 ds followerTrailSetSpacing */
void followerTrailSetSpacing(FollowerTrail *self, fx32 spacing, fx32 minStep, fx32 rate) {
    self->spacing = spacing;
    self->minStep = minStep;
    self->rate = rate;
}

/* @implements ov0:020F64B8 ds followerTrailSetOwner */
void followerTrailSetOwner(FollowerTrail *self, void *owner) {
    self->owner = (FollowerOwner *) owner;
}

/* @implements ov0:020F64BC ds followerTrailUpdate */
void followerTrailUpdate(FollowerTrail *self) {
    fx32 apart;
    fx32 way;

    if (self->count == 0)
        return;
    apart = vecDistanceSquared(&self->owner->pos, &self->pos);
    FX_SqrtAsync(apart);
    if (apart > self->minStep) {
        way = FX_GetSqrtResult();
        self->part = FX_MulFunc(self->rate, fxWrap(way, 0, self->spacing));
        do {
            for (s32 i = self->count - 1; i >= 0; i--) {
                if (i > 0) {
                    self->items[i]->pos = self->items[i - 1]->pos;
                } else {
                    self->items[0]->pos = self->pos;
                }
                self->items[i]->part = self->part;
                self->items[i]->delay = 0;
            }
            if (way > self->spacing) {
                Vec step;
                VEC_Subtract(&self->owner->pos, &self->pos, &step);
                VEC_Normalize(&step, &step);
                vecScale(self->spacing, &step, &step);
                VEC_Add(&step, &self->pos, &self->pos);
                way -= self->spacing;
            }
        } while (way > self->spacing);
    } else {
        self->part = FX_MulFunc(self->rate, FX_GetSqrtResult());
        for (s32 i = 0; i < self->count; i++)
            self->items[i]->part = self->part;
    }
}

/* @implements ov0:020F65A4 ds followerTrailAdd */
void followerTrailAdd(FollowerTrail *self, Follower *item, const Vec *at) {
    if (self->count < FOLLOWERS_MOST) {
        item->next = self->count == 0 ? &self->pos : &self->items[self->count - 1]->pos;
        item->pos.x = at->x;
        item->pos.y = at->y;
        item->pos.z = at->z;
        item->delay = self->part;
        item->place = self->count;
        self->items[self->count] = item;
        self->count++;
    }
}

/* @implements ov0:020F65E0 ds followerTrailDropLast */
void followerTrailDropLast(FollowerTrail *self) {
    if (self->count > 0) {
        self->items[self->count - 1]->drop();
        self->count--;
    }
}

/* @implements ov0:020F6600 ds followerTrailDropAll */
void followerTrailDropAll(FollowerTrail *self) {
    for (s32 i = 0; i < self->count; i++)
        self->items[i]->drop();
    self->count = 0;
}

/* @implements ov0:020F6628 ds followerTrailBringHome */
void followerTrailBringHome(FollowerTrail *self, void *base) {
    for (s32 i = 0; i < self->count; i++)
        self->items[i]->goToBase(base);
    self->count = 0;
}

/* @implements ov0:020F6654 ds followerTrailRemove
   takes one out of the row; those behind it get the places before them */
void followerTrailRemove(FollowerTrail *self, Follower *item) {
    s32 place;

    for (place = self->count - 1; place >= 0; place--)
        if (self->items[place] == item)
            break;
    if (place < 0)
        return;
    for (s32 i = self->count - 2; i >= place; i--) {
        self->items[i + 1]->pos = self->items[i]->pos;
        self->items[i + 1]->next = self->items[i]->next;
        self->items[i + 1]->part = self->items[i]->part;
        self->items[i + 1]->delay = self->items[i]->delay;
        self->items[i + 1]->place = self->items[i]->place;
    }
    for (; place < self->count - 1; place++)
        self->items[place] = self->items[place + 1];
    for (s32 i = 1; i < self->count - 1; i++)
        self->items[i]->next = &self->items[i - 1]->pos;
    self->count--;
}

}
