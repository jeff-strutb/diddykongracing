/* routeFinder.cpp: the shortest way between two points of a net of paths, found with the A star method. Every point
   that can be reached gets an entry first; then the search keeps an open and a closed list of them. */
#include "ds.h"
#include "nitro.h"

typedef struct { u8 pad00[8]; Vec pos; } PathPoint;

typedef struct RouteEntry {
    struct RouteEntry *prev, *next;             /* 00, 04 */
    PathPoint *point;                           /* 08 */
    struct RouteEntry *from;                    /* 0C: the entry before on the best way so far */
    s32 cost;                                   /* 10: from the start to here */
    s32 total;                                  /* 14: and from here straight to the end */
    u16 steps;                                  /* 18: points up to here */
    u8 known;                                   /* 1A: its neighbours have entries */
} RouteEntry;

typedef s32 (*RouteCost)(PathPoint *a, PathPoint *b);

typedef struct { PathPoint **points; s16 count; } Route;

typedef struct {
    RouteEntry *head, *tail;                    /* 00, 04 */
    s16 count;                                  /* 08 */
    void *path;                                 /* 0C */
    s32 unread10, unread14;                     /* 10: cleared and not read */
    Route route;                                /* 18: the last one found */
    RouteCost cost;                             /* 20 */
} RouteFinder;

extern "C" {

s32 pathNodeCountPrev(PathPoint *p, void *path);                /* the points that lead here */
PathPoint *pathNodeGetPrev(PathPoint *p, s32 i, void *path);
s32 pathNodeCountNext(PathPoint *p, void *path);                /* the points this one leads to */
PathPoint *pathNodeGetNext(PathPoint *p, s32 i, void *path);
void *stackAlloc(u32 size);
void stackFree(void *p);
void *heapAllocAligned(s32 size, s32 align, s32 tag);
void heapFree(void *p);
void *objectNew(u32 size);
void objectFree(void *p);

RouteEntry *routeFind(RouteFinder *self, PathPoint *point);
void routeFree(RouteFinder *self);
void routeKeep(RouteFinder *self, RouteEntry *last);
void routeListAdd(RouteFinder *self, RouteEntry *e);
void routeListClear(RouteFinder *self);
void routeListRemove(RouteFinder *self, RouteEntry *e);

/* @implements main:020211A4 ds routeDistance
   the straight way, from the root unit: its scale is only good for comparing */
s32 routeDistance(PathPoint *a, PathPoint *b)
{
    fx32 x;
    s64 y, z;

    if (a == b)
        return 0;
    x = a->pos.x - b->pos.x;
    y = a->pos.y - b->pos.y;
    z = a->pos.z - b->pos.z;
    reg_CP_SQRTCNT = 0;
    *(u32 *) 0x040002B8 = FX_MUL(x, x) + FX_MUL(y, y) + FX_MUL(z, z);
    while (reg_CP_SQRTCNT & 0x8000)
        ;
    while (reg_CP_SQRTCNT & 0x8000)
        ;
    return reg_CP_SQRT_RESULT;
}

/* @implements main:02021254 ds routeFinderInit */
RouteFinder *routeFinderInit(RouteFinder *self)
{
    self->head = NULL;
    self->tail = NULL;
    self->count = 0;
    self->unread10 = 0;
    self->unread14 = 0;
    self->route.count = 0;
    self->route.points = NULL;
    return self;
}

/* @implements main:02021268 ds routeFinderDestroy
   frees the entries and then takes them out of the list, although they are gone */
RouteFinder *routeFinderDestroy(RouteFinder *self)
{
    RouteEntry *e;

    routeFree(self);
    e = self->head;
    while (e) {
        RouteEntry *gone = e;
        e = e->next;
        objectFree(gone);
    }
    routeListClear(self);
    routeListClear(self);
    return self;
}

static inline RouteEntry *routeNewEntry(void)
{
    RouteEntry *e = (RouteEntry *) objectNew(sizeof(RouteEntry));
    if (e) {
        e->next = NULL;
        e->prev = NULL;
    }
    return e;
}

static inline void routeAddPoint(RouteFinder *self, PathPoint *point)
{
    RouteEntry *e = routeNewEntry();
    e->point = point;
    e->from = NULL;
    e->total = 0;
    e->cost = 0;
    e->known = 0;
    e->steps = 0;
    routeListAdd(self, e);
}

/* @implements main:02021294 ds routeFinderSetPath
   an entry for every point that can be reached from this one, both ways along each piece */
void routeFinderSetPath(RouteFinder *self, PathPoint *start, RouteCost cost, void *path)
{
    BOOL all;

    self->path = path;
    routeAddPoint(self, start);
    do {
        RouteEntry *e;
        all = TRUE;
        for (e = self->head; e; e = e->next) {
            if (!e->known) {
                s32 out = pathNodeCountNext(e->point, path);
                s32 n = out + pathNodeCountPrev(e->point, path);
                s32 i;
                for (i = 0; i < n; i++) {
                    PathPoint *next;
                    if (i < out)
                        next = pathNodeGetNext(e->point, i, path);
                    else
                        next = pathNodeGetPrev(e->point, i - out, path);
                    if (!routeFind(self, next)) {
                        routeAddPoint(self, next);
                        all = FALSE;
                    }
                }
                e->known = 1;
            }
        }
    } while (!all);
    self->cost = cost;
}

/* @implements main:0202136C ds routeFind */
RouteEntry *routeFind(RouteFinder *self, PathPoint *point)
{
    RouteEntry *e;
    for (e = self->head; e; e = e->next) {
        if (e->point == point)
            return e;
    }
    return NULL;
}

/* @implements main:02021384 ds routeSearch
   the way as a list of points, NULL if there is none */
Route *routeSearch(RouteFinder *self, PathPoint *start, PathPoint *end)
{
    RouteEntry **open = (RouteEntry **) stackAlloc(self->count * 4);
    RouteEntry **closed = (RouteEntry **) stackAlloc(self->count * 4);
    u16 closedCount = 0;
    u16 openCount = 1;
    RouteEntry *e = routeFind(self, start);

    routeFind(self, end);
    open[0] = e;
    e->cost = closedCount;
    e->total = self->cost(start, end);
    e->steps = openCount;
    do {
        s32 best, i, out, in;

        e = open[0];
        best = 0;
        for (i = 0; i < openCount; i++) {
            RouteEntry *o = open[i];
            if (o->total < e->total) {
                e = o;
                best = i;
            }
        }
        if (e->point == end)
            break;
        closed[closedCount] = e;
        closedCount++;
        openCount--;
        open[best] = open[openCount];

        out = pathNodeCountNext(e->point, self->path);
        in = pathNodeCountPrev(e->point, self->path);
        for (i = 0; i < out + in; i++) {
            PathPoint *next;
            RouteEntry *to;
            s32 openAt, cost, total, k;
            BOOL isWorse;                       /* than the way that is known: first of the open ones, then of the closed */

            if (i < out)
                next = pathNodeGetNext(e->point, i, self->path);
            else
                next = pathNodeGetPrev(e->point, i - out, self->path);
            cost = e->cost + self->cost(e->point, next);
            total = cost + self->cost(next, end);
            to = routeFind(self, next);
            isWorse = FALSE;
            openAt = -1;
            for (k = 0; k < openCount; k++) {
                if (open[k] == to) {
                    if (open[k]->total <= total)
                        isWorse = TRUE;
                    else
                        openAt = k;
                    break;
                }
            }
            if (!isWorse) {
                isWorse = FALSE;
                s32 closedAt = -1;
                for (k = 0; k < closedCount; k++) {
                    if (closed[k] == to) {
                        if (to->total <= total)
                            isWorse = TRUE;
                        else
                            closedAt = k;
                        break;
                    }
                }
                if (!isWorse) {
                    to->from = e;
                    to->cost = cost;
                    to->steps = e->steps + 1;
                    to->total = total;
                    if (closedAt != -1) {
                        closedCount--;
                        closed[closedAt] = closed[closedCount];
                    }
                    if (openAt == -1) {
                        open[openCount] = to;
                        openCount++;
                    }
                }
            }
        }
        e = NULL;
    } while (openCount != 0);
    stackFree(closed);
    stackFree(open);
    if (e == NULL)
        return NULL;
    routeKeep(self, e);
    return &self->route;
}

/* @implements main:0202157C ds routeFree */
void routeFree(RouteFinder *self)
{
    if (self->route.points) {
        heapFree(self->route.points);
        self->route.points = NULL;
        self->route.count = 0;
    }
}

/* @implements main:02021594 ds routeKeep
   writes the way down from its end back to its start */
void routeKeep(RouteFinder *self, RouteEntry *last)
{
    s32 i, steps;

    routeFree(self);
    self->route.points = (PathPoint **) heapAllocAligned(last->steps * 4, 4, 0x2B);
    steps = last->steps;
    self->route.count = steps;
    for (i = steps - 1; i >= 0; i--) {
        self->route.points[i] = last->point;
        last = last->from;
    }
}

/* @implements main:020215C8 ds routeListAdd */
void routeListAdd(RouteFinder *self, RouteEntry *e)
{
    if (self->tail) {
        e->prev = self->tail;
        self->tail->next = e;
    } else {
        self->head = e;
    }
    self->tail = e;
    self->count++;
}

/* @implements main:020215E4 ds routeListClear */
void routeListClear(RouteFinder *self)
{
    while (self->head)
        routeListRemove(self, self->head);
}

/* @implements main:020215FC ds routeListRemove */
void routeListRemove(RouteFinder *self, RouteEntry *e)
{
    if (self->head == self->tail) {
        self->head = NULL;
        self->tail = NULL;
    } else if (self->head == e) {
        self->head = e->next;
        self->head->prev = NULL;
    } else {
        RouteEntry *prev, *next;
        if (self->tail == e) {
            prev = e->prev;
            self->tail = prev;
            prev->next = NULL;
        } else {
            prev = e->prev;
            next = e->next;
            prev->next = next;
            next->prev = prev;
        }
    }
    e->next = NULL;
    e->prev = NULL;
    self->count--;
}

}
