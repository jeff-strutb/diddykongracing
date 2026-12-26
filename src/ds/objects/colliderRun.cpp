/* colliderRun.cpp: all colliders of the level run into each other, once a frame. Each has a way for the frame. The pair
   that meets first is found, all move on to that moment, the two are told and may choose a new way for the rest of the
   frame; then the search begins again, up to 15 times. So that not every one is tried with every other, they are sorted
   along one axis and cut into groups that do not overlap, each group once more along a second axis, and only within what
   is left are pairs tried. The axis that parted them better comes first in the next search. */
#include "ds.h"
#include "nitro.h"

extern "C" {

#define ROUNDS 15
#define WHOLE_FRAME 0x100000000LL               /* a time has 32 bits behind the point */
#define FIRST_PAIRS 10
#define TOUCH_PAIRS 20
#define COLLIDER_OFF 1
#define COLLIDER_TOUCH 2                        /* is told, but stops nobody */

struct Contact;

/* the collider as this search sees it (collider.h has its shapes) */
struct Body {
    virtual void getSize(s16 *size);            /* +00 */
    virtual s64 meet(Body *other);              /* +04: when; negative never */
    virtual s64 meetBall(Body *ball);           /* +08 */
    virtual void hit(Contact *contact);         /* +0C */
    virtual void moved(Vec *at);                /* +10 */
    Body *prev;                                 /* 04 */
    Body *next;                                 /* 08 */
    Vec from, to;                               /* 0C, 18 */
    fx32 mass;                                  /* 24 */
    u32 flags;                                  /* 28: COLLIDER_ */
    s32 f2C;                                    /* 2C */
    s32 kind;                                   /* 30 */
};

/* a body on its way through the frame */
typedef struct {
    Body *body;                                 /* 00 */
    fx32 low, high;                             /* 04: along the axis of the moment, over its whole way */
    s16 size[3];                                /* 0C: in 1/16 */
    Vec at, to, way;                            /* 14, 20, 2C */
} Step;                                         /* 38 */

/* what a body is told of a hit */
struct Contact {
    Vec *at, *otherAt;                          /* 00 */
    Vec way, otherWay;                          /* 08, 14 */
    Body *other;                                /* 20 */
    s64 when;                                   /* 24: part of the way of this round */
    s64 left;                                   /* 2C: what is left of the frame */
    Step *step, *otherStep;                     /* 34 */
};                                              /* 3C */

typedef struct { Step *a, *b; s64 when; } StepPair;
typedef struct {
    Body *first, *last;                         /* 000 */
    s16 length, f0A;                            /* 008 */
    s16 count;                                  /* 00C */
    s16 axes[2];                                /* 00E: 0 x, 1 y, 2 z */
    s16 left[3];                                /* 012: how many are left with a neighbour before and after each axis */
    s64 nearest;                                /* 018 */
    StepPair pairs[FIRST_PAIRS];                /* 020: those that meet at that time */
    s32 pairCount;                              /* 0C0 */
    StepPair touches[TOUCH_PAIRS];              /* 0C4 */
    s32 touchCount;                             /* 204 */
} ColliderWorld;

void *stackAlloc(u32 size);
void stackFree(void *p);
s64 fxMul64(s64 a, s64 b);                /* the smaller one */
BOOL colliderHasKind(Body *self, s32 kind);
void vecMultAdd64(s64 s, const Vec *v, const Vec *add, Vec *out);

void collidersTell(ColliderWorld *self, Contact *contact, Step *a, Step *b);
void collidersPart(ColliderWorld *self, Step **order, s32 count, s32 depth);
void collidersGroup(ColliderWorld *self, Step **order, s32 count, s32 depth);
void collidersAdvance(ColliderWorld *self, Step *steps, s32 count, s64 when);
void collidersTryPairs(ColliderWorld *self, Step **order, s32 count);
void collidersChooseAxes(ColliderWorld *self);
void collidersSort(ColliderWorld *self, Step **order, s32 from, s32 to);

#pragma thumb off

/* @implements itcm:01FFDC68 ds collidersRun */
void collidersRun(ColliderWorld *self) {
    Contact contact;
    s32 count, rounds;
    s64 time;
    Step *steps;
    Step **order;
    s32 kept;
    s32 i;
    Body *body;

    if (self->count == 0)
        return;
    steps = (Step *) stackAlloc(self->count * sizeof(Step));
    order = (Step **) stackAlloc(self->count * sizeof(Step *));
    count = 0;
    body = self->first;
    for (i = 0; i < self->count; i++) {
        if (!(body->flags & COLLIDER_OFF)) {
            Step *step = &steps[count];
            step->body = body;
            step->at = body->from;
            step->to = body->to;
            order[count] = step;
            body->getSize(step->size);
            count++;
        }
        body = body->next;
    }
    if (count > 0) {
        rounds = 0;
        time = 0;
        do {
            self->pairCount = 0;
            self->touchCount = 0;
            self->nearest = WHOLE_FRAME;
            self->left[0] = count;
            collidersPart(self, order, count, 0);
            collidersChooseAxes(self);
            time += fxMul64(self->nearest, WHOLE_FRAME - time);
            kept = 0;
            for (i = 0; i < self->touchCount; i++) {
                if (self->touches[i].when <= self->nearest)
                    self->touches[kept++] = self->touches[i];
            }
            collidersAdvance(self, steps, count, self->nearest);
            contact.when = self->nearest;
            contact.left = WHOLE_FRAME - time;
            Step *a, *b;
            for (s32 i = 0; i < self->pairCount; i++) {
                a = self->pairs[i].a;
                b = self->pairs[i].b;
                if (!(a->body->flags & COLLIDER_OFF) && !(b->body->flags & COLLIDER_OFF)) {
                    collidersTell(self, &contact, a, b);
                    collidersTell(self, &contact, b, a);
                    a->to = a->body->to;
                    b->to = b->body->to;
                }
            }
            if (kept > 0) {
                if (kept > 1) {
                    s32 i;
                    s32 last = kept - 1;
                    BOOL sorted;
                    do {
                        sorted = TRUE;
                        for (i = 0; i < last; i++) {
                            if (self->touches[i].when > self->touches[i + 1].when) {
                                StepPair pair = self->touches[i];
                                self->touches[i] = self->touches[i + 1];
                                self->touches[i + 1] = pair;
                                sorted = FALSE;
                            }
                        }
                        last--;
                    } while (!sorted);
                }
                for (s32 i = 0; i < kept; i++) {
                    Step *a = self->touches[i].a;
                    Step *b = self->touches[i].b;
                    if (!(a->body->flags & COLLIDER_OFF) && !(b->body->flags & COLLIDER_OFF)) {
                        contact.when = self->touches[i].when;
                        collidersTell(self, &contact, a, b);
                        collidersTell(self, &contact, b, a);
                        a->to = a->body->to;
                        b->to = b->body->to;
                    }
                }
            }
            rounds++;
        } while (rounds < ROUNDS && time < WHOLE_FRAME);
        for (i = 0; i < count; i++) {
            steps[i].body->from = steps[i].at;
            steps[i].body->moved(&steps[i].at);
        }
    }
    stackFree(order);
    stackFree(steps);
}

/* @implements itcm:01FFE150 ds collidersTell
   a hears of b, if it runs into things of that kind */
void collidersTell(ColliderWorld *self, Contact *contact, Step *a, Step *b) {
    if (colliderHasKind(a->body, b->body->kind)) {
        contact->way = a->way;
        contact->otherWay = b->way;
        contact->at = &a->at;
        contact->otherAt = &b->at;
        contact->other = b->body;
        contact->step = a;
        contact->otherStep = b;
        a->body->hit(contact);
    }
}

/* @implements itcm:01FFE1E0 ds collidersPart
   sorts the steps along the axis of this depth and hands on each group that overlaps */
void collidersPart(ColliderWorld *self, Step **order, s32 count, s32 depth) {
    s32 axis = self->axes[depth];
    s32 i, start;
    fx32 high;

    for (i = 0; i < count; i++) {
        fx32 at = (&order[i]->at.x)[axis];
        fx32 to = (&order[i]->to.x)[axis];
        s32 size = order[i]->size[axis] << 4;
        order[i]->low = (at < to ? at : to) - size;
        order[i]->high = (at > to ? at : to) + size;
    }
    if (count == 2) {
        if (order[0]->low > order[1]->high)
            return;
        if (order[0]->high < order[1]->low)
            return;
        collidersGroup(self, order, 2, depth);
        return;
    }
    collidersSort(self, order, 0, count);
    high = order[0]->high;
    start = 0;
    for (i = 1; i < count; i++) {
        if (order[i]->low > high) {
            if (i - start > 1)
                collidersGroup(self, &order[start], i - start, depth);
            start = i;
            high = order[i]->high;
        } else {
            high = high > order[i]->high ? high : order[i]->high;
        }
    }
    if (i - start > 1)
        collidersGroup(self, &order[start], i - start, depth);
}

/* @implements itcm:01FFE338 ds collidersGroup */
void collidersGroup(ColliderWorld *self, Step **order, s32 count, s32 depth) {
    self->left[depth + 1] += count;
    if (depth == 1)
        collidersTryPairs(self, order, count);
    else
        collidersPart(self, order, count, depth + 1);
}

/* @implements itcm:01FFE370 ds collidersAdvance
   all move to where they are at that time */
void collidersAdvance(ColliderWorld *self, Step *steps, s32 count, s64 when) {
    while (count--) {
        VEC_Subtract(&steps->to, &steps->at, &steps->way);
        vecMultAdd64(when, &steps->way, &steps->at, &steps->at);
        steps++;
    }
}

/* @implements itcm:01FFE3C8 ds collidersTryPairs
   keeps the pairs that meet first, and all that only touch before them. A mistake of the game: the time of a touch is
   never stored, so collidersRun chooses and sorts them by what lay there before */
void collidersTryPairs(ColliderWorld *self, Step **order, s32 count) {
    Step **end = order + count;
    Step **p, **q;

    for (p = order; p < end; p++) {
        for (q = p + 1; q < end; q++) {
            Step *a = *p;
            Step *b = *q;
            s64 when;
            if (a->high < b->low)
                continue;
            if (!colliderHasKind(a->body, b->body->kind) && !colliderHasKind(b->body, a->body->kind))
                continue;
            a->body->from = a->at;
            b->body->from = b->at;
            when = a->body->meet(b->body);
            if (when < 0 || self->nearest < when)
                continue;
            if ((a->body->flags & COLLIDER_TOUCH) || (b->body->flags & COLLIDER_TOUCH)) {
                if (self->touchCount < TOUCH_PAIRS) {
                    self->touches[self->touchCount].a = a;
                    self->touches[self->touchCount].b = b;
                    self->touchCount++;
                }
            } else {
                if (when < self->nearest) {
                    self->pairCount = 0;
                    self->nearest = when;
                }
                if (self->pairCount < FIRST_PAIRS) {
                    self->pairs[self->pairCount].a = a;
                    self->pairs[self->pairCount].b = b;
                    self->pairCount++;
                }
            }
        }
    }
}

/* @implements itcm:01FFE554 ds collidersChooseAxes
   the axis that left fewer behind goes first */
void collidersChooseAxes(ColliderWorld *self) {
    self->left[0] -= self->left[1];
    self->left[1] -= self->left[2];
    if (self->left[0] < self->left[1]) {
        s16 axis = self->axes[0];
        self->axes[0] = self->axes[1];
        self->axes[1] = axis;
    }
    self->left[0] = 0;
    self->left[1] = 0;
    self->left[2] = 0;
}

/* @implements itcm:01FFE5A8 ds collidersSort
   by their low ends, with steps of 1, 4, 13 and so on */
void collidersSort(ColliderWorld *self, Step **order, s32 from, s32 to) {
    s32 count = to - from;
    s32 limit = count * 0x1C79 >> 16;           /* a ninth */
    s32 gap = 1;
    s32 i;

    while (gap < limit)
        gap += gap * 2 + 1;
    order += from;
    for (; gap > 0; gap = gap * 0x5555 >> 16) {
        for (i = gap; i < count; i++) {
            Step *step = order[i];
            s32 j = i;
            while (j >= gap && order[j - gap]->low > step->low) {
                order[j] = order[j - gap];
                j -= gap;
            }
            order[j] = step;
        }
    }
}

#pragma thumb on

}
