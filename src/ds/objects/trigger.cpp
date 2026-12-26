/* trigger.cpp: zones of a level that do something when an object comes in or goes out. A zone is a circle on the map,
   with a bottom and a top if wanted, and holds a list of actions. The set of a level knows the zones and the objects
   that can set them off, each with a bit for every zone it is inside of. */
#include "ds.h"
#include "nitro.h"
#include "trigger.h"

extern "C" {

#include "worldobject.h"

typedef struct TriggerVisitor TriggerVisitor;
struct TriggerVisitor {
    TriggerVisitor *next;                   /* 00 */
    u32 inside;                             /* 04: the zones it is in */
    WorldObject *object;                    /* 08 */
    u8 gone;                                /* 0C: to be freed at the next update */
};

typedef struct { TriggerVisitor *head, *tail; } TriggerVisitorList;

typedef struct {
    u32 used;                               /* 00: the bits that zones have */
    TriggerZoneList zones;                  /* 04 */
    TriggerVisitorList visitors;            /* 0C */
} TriggerSet;

extern u8 vtTriggerZone[];
extern u8 vtTriggerCylinder[];
extern u8 vtTriggerAction[];

void heapNameNext(s32 tag);
void *objectNew(u32 size);

TriggerZone *triggerZoneDestroy2(TriggerZone *self);
void triggerZoneDeleteActions(TriggerZone *self);
void triggerSetDeleteZones(TriggerSet *self);
void triggerSetForgetZone(TriggerSet *self, TriggerZone *zone);
void triggerSetDeleteVisitors(TriggerSet *self);
void triggerVisitorListAppend(TriggerVisitorList *self, TriggerVisitor *item);
void triggerVisitorListRemove(TriggerVisitorList *self, TriggerVisitor *item);
void triggerVisitorListClear(TriggerVisitorList *self);
void triggerZoneListAppend(TriggerZoneList *self, TriggerZone *item);
void triggerZoneListClear(TriggerZoneList *self);
void triggerActionListAppend(TriggerActionList *self, TriggerAction *item);
void triggerActionListRemove(TriggerActionList *self, TriggerAction *item);
void triggerActionListClear(TriggerActionList *self);

/* @implements main:020193A4 ds triggerActionInit */
TriggerAction *triggerActionInit(TriggerAction *self)
{
    self->next = NULL;
    *(void **) self = vtTriggerAction;
    self->leaveCondition = NULL;
    self->enterCondition = NULL;
    return self;
}

/* @implements main:020193B8 ds triggerActionDestroy */
TriggerAction *triggerActionDestroy(TriggerAction *self)
{
    *(void **) self = vtTriggerAction;
    if (self->enterCondition != NULL) {
        objectFree(self->enterCondition);
    }
    if (self->leaveCondition != NULL) {
        objectFree(self->leaveCondition);
    }
    return self;
}

/* @implements main:020193DC ds triggerActionDelete */
TriggerAction *triggerActionDelete(TriggerAction *self)
{
    *(void **) self = vtTriggerAction;
    if (self->enterCondition != NULL) {
        objectFree(self->enterCondition);
    }
    if (self->leaveCondition != NULL) {
        objectFree(self->leaveCondition);
    }
    objectFree(self);
    return self;
}

/* @implements main:02019408 ds triggerActionDestroy2 */
TriggerAction *triggerActionDestroy2(TriggerAction *self)
{
    *(void **) self = vtTriggerAction;
    if (self->enterCondition != NULL) {
        objectFree(self->enterCondition);
    }
    if (self->leaveCondition != NULL) {
        objectFree(self->leaveCondition);
    }
    return self;
}

/* @implements main:0201942C ds triggerActionSetCondition */
void triggerActionSetCondition(TriggerAction *self, TriggerCondition *condition)
{
    if (self->enterCondition != NULL) {
        objectFree(self->enterCondition);
    }
    self->enterCondition = condition;
}

/* @implements main:02019440 ds triggerActionLeave */
void triggerActionLeave(TriggerAction *self, s32 id)
{
}

/* @implements main:02019444 ds triggerActionEnter */
void triggerActionEnter(TriggerAction *self, s32 id)
{
}

/* @implements main:02019448 ds triggerActionLeaveElse */
void triggerActionLeaveElse(TriggerAction *self, s32 id)
{
}

/* @implements main:0201944C ds triggerActionEnterElse */
void triggerActionEnterElse(TriggerAction *self, s32 id)
{
}

/* @implements main:02019450 ds triggerZoneInit */
TriggerZone *triggerZoneInit(TriggerZone *self)
{
    self->next = NULL;
    *(void **) self = vtTriggerZone;
    self->actions.head = NULL;
    self->actions.tail = NULL;
    self->id = 0;
    self->on = TRUE;
    return self;
}

/* @implements main:0201946C ds triggerZoneInit2 */
TriggerZone *triggerZoneInit2(TriggerZone *self)
{
    self->next = NULL;
    *(void **) self = vtTriggerZone;
    self->actions.head = NULL;
    self->actions.tail = NULL;
    self->id = 0;
    self->on = TRUE;
    return self;
}

/* @implements main:02019488 ds triggerZoneDestroy */
TriggerZone *triggerZoneDestroy(TriggerZone *self)
{
    *(void **) self = vtTriggerZone;
    triggerZoneDeleteActions(self);
    triggerActionListClear(&self->actions);
    return self;
}

/* @implements main:020194A4 ds triggerZoneDelete */
TriggerZone *triggerZoneDelete(TriggerZone *self)
{
    *(void **) self = vtTriggerZone;
    triggerZoneDeleteActions(self);
    triggerActionListClear(&self->actions);
    objectFree(self);
    return self;
}

/* @implements main:020194C8 ds triggerZoneDestroy2 */
TriggerZone *triggerZoneDestroy2(TriggerZone *self)
{
    *(void **) self = vtTriggerZone;
    triggerZoneDeleteActions(self);
    triggerActionListClear(&self->actions);
    return self;
}

/* @implements main:020194E4 ds triggerZonePlace */
void triggerZonePlace(TriggerZone *self, fx32 x, fx32 z, fx32 radius, s32 id)
{
    self->x = x;
    self->z = z;
    self->radiusSquare = FX_MUL(radius, radius);
    self->id = id;
}

/* @implements main:02019510 ds triggerZoneDeleteActions */
void triggerZoneDeleteActions(TriggerZone *self)
{
    TriggerAction *action = self->actions.head;

    while (action != NULL) {
        TriggerAction *done = action;

        action = action->next;
        if (done != NULL) {
            done->remove();
        }
    }
    triggerActionListClear(&self->actions);
}

/* @implements main:02019534 ds triggerZoneAddAction */
void triggerZoneAddAction(TriggerZone *self, TriggerAction *action)
{
    triggerActionListAppend(&self->actions, action);
}

/* @implements main:02019540 ds triggerZoneGetDistance
   from its middle, squared */
fx32 triggerZoneGetDistance(TriggerZone *self, fx32 x, fx32 z)
{
    fx32 dx = self->x - x;
    fx32 dz = self->z - z;

    return FX_MUL(dx, dx) + FX_MUL(dz, dz);
}

/* @implements main:02019584 ds triggerZoneContains */
BOOL triggerZoneContains(TriggerZone *self, const Vec *at)
{
    if (triggerZoneGetDistance(self, at->x, at->z) < self->radiusSquare) {
        return TRUE;
    }
    return FALSE;
}

/* @implements main:020195A0 ds triggerZoneEnter */
void triggerZoneEnter(TriggerZone *self, s32 id)
{
    TriggerAction *action = self->actions.head;

    while (action != NULL) {
        if (action->enterCondition != NULL && !action->enterCondition->isMet(id)) {
            action->enterElse(id);
            action = action->next;
        } else {
            action->enter(id);
            action = action->next;
        }
    }
}

/* @implements main:020195DC ds triggerZoneLeave */
void triggerZoneLeave(TriggerZone *self, s32 id)
{
    TriggerAction *action = self->actions.head;

    while (action != NULL) {
        if (action->leaveCondition != NULL && !action->leaveCondition->isMet(id)) {
            action->leaveElse(id);
            action = action->next;
        } else {
            action->leave(id);
            action = action->next;
        }
    }
}

/* @implements main:02019618 ds triggerZoneGetAction */
TriggerAction *triggerZoneGetAction(TriggerZone *self, s32 index)
{
    TriggerAction *action;
    s32 i = 0;

    for (action = self->actions.head; action != NULL; action = action->next) {
        if (i == index) {
            return action;
        }
        i++;
    }
    return NULL;
}

/* @implements main:02019630 ds triggerCylinderInit */
TriggerCylinder *triggerCylinderInit(TriggerCylinder *self)
{
    triggerZoneInit(self);
    *(void **) self = vtTriggerCylinder;
    triggerCylinderSetHeight(self, 0x80000000, 0x7FFFFFFF);
    return self;
}

/* @implements main:02019650 ds triggerCylinderSetHeight */
void triggerCylinderSetHeight(TriggerCylinder *self, fx32 bottom, fx32 top)
{
    self->bottom = bottom;
    self->top = top;
}

/* @implements main:02019658 ds triggerCylinderContains */
BOOL triggerCylinderContains(TriggerCylinder *self, const Vec *at)
{
    if (at->y > self->bottom && at->y < self->top) {
        return triggerZoneContains(self, at);
    }
    return FALSE;
}

/* @implements main:02019674 ds triggerSetInit */
TriggerSet *triggerSetInit(TriggerSet *self)
{
    self->zones.head = NULL;
    self->zones.tail = NULL;
    self->visitors.head = NULL;
    self->visitors.tail = NULL;
    self->used = 0;
    return self;
}

/* @implements main:02019684 ds triggerSetDestroy */
TriggerSet *triggerSetDestroy(TriggerSet *self)
{
    triggerSetDeleteZones(self);
    triggerSetDeleteVisitors(self);
    triggerVisitorListClear(&self->visitors);
    triggerZoneListClear(&self->zones);
    return self;
}

/* @implements main:020196A4 ds triggerSetTakeBit
   -1 when all 32 have a zone */
s32 triggerSetTakeBit(TriggerSet *self)
{
    for (u32 i = 0; i < 32; i++) {
        if (!(self->used & (1 << i))) {
            self->used |= 1 << i;
            return i;
        }
    }
    return -1;
}

/* @implements main:020196D0 ds triggerSetAddZone */
void triggerSetAddZone(TriggerSet *self, TriggerZone *zone)
{
    zone->bit = triggerSetTakeBit(self);
    triggerZoneListAppend(&self->zones, zone);
}

/* @implements main:020196E8 ds triggerSetDeleteZones */
void triggerSetDeleteZones(TriggerSet *self)
{
    TriggerZone *zone = self->zones.head;
    TriggerVisitor *visitor;

    while (zone != NULL) {
        TriggerZone *done = zone;

        zone = zone->next;
        if (done != NULL) {
            done->remove();
        }
    }
    triggerZoneListClear(&self->zones);
    self->used = 0;
    for (visitor = self->visitors.head; visitor != NULL; visitor = visitor->next) {
        visitor->inside = 0;
    }
}

static inline BOOL triggerVisitorIsInside(TriggerVisitor *visitor, s32 bit)
{
    return (visitor->inside & (1 << bit)) ? TRUE : FALSE;
}

/* @implements main:0201971C ds triggerSetUpdateVisitor */
void triggerSetUpdateVisitor(TriggerSet *self, TriggerVisitor *visitor)
{
    const Vec *at = &visitor->object->pos;
    TriggerZone *zone;

    for (zone = self->zones.head; zone != NULL; zone = zone->next) {
        if (!zone->on) {
            continue;
        }
        if (zone->contains(at)) {
            if (!triggerVisitorIsInside(visitor, zone->bit)) {
                triggerZoneEnter(zone, visitor->object->id);
                visitor->inside |= 1 << zone->bit;
            }
        } else if (triggerVisitorIsInside(visitor, zone->bit) == TRUE) {
            triggerZoneLeave(zone, visitor->object->id);
            visitor->inside &= ~(1 << zone->bit);
        }
    }
}

/* @implements main:020197AC ds triggerSetFindVisitor */
TriggerVisitor *triggerSetFindVisitor(TriggerSet *self, WorldObject *object)
{
    TriggerVisitor *visitor;

    for (visitor = self->visitors.head; visitor != NULL; visitor = visitor->next) {
        if (visitor->object == object) {
            return visitor;
        }
    }
    return NULL;
}

/* @implements main:020197C4 ds triggerSetAddVisitor */
void triggerSetAddVisitor(TriggerSet *self, WorldObject *object)
{
    TriggerVisitor *visitor;

    if (triggerSetFindVisitor(self, object) != NULL) {
        return;
    }
    heapNameNext(0x1C);
    visitor = (TriggerVisitor *) objectNew(sizeof(TriggerVisitor));
    if (visitor != NULL) {
        visitor->next = NULL;
        visitor->object = NULL;
        visitor->inside = 0;
        visitor->gone = FALSE;
    }
    visitor->object = object;
    triggerVisitorListAppend(&self->visitors, visitor);
}

/* @implements main:020197F8 ds triggerSetRemoveVisitor */
void triggerSetRemoveVisitor(TriggerSet *self, WorldObject *object)
{
    TriggerVisitor *visitor = triggerSetFindVisitor(self, object);

    if (visitor != NULL) {
        visitor->gone = TRUE;
    }
}

/* @implements main:02019808 ds triggerSetDeleteVisitors */
void triggerSetDeleteVisitors(TriggerSet *self)
{
    TriggerVisitor *visitor = self->visitors.head;

    while (visitor != NULL) {
        TriggerVisitor *done = visitor;

        visitor = visitor->next;
        objectFree(done);
    }
    triggerVisitorListClear(&self->visitors);
}

/* @implements main:02019828 ds triggerSetUpdate */
void triggerSetUpdate(TriggerSet *self)
{
    TriggerVisitor *visitor = self->visitors.head;

    while (visitor != NULL) {
        if (visitor->gone) {
            TriggerVisitor *next = visitor->next;

            triggerVisitorListRemove(&self->visitors, visitor);
            objectFree(visitor);
            visitor = next;
        } else {
            triggerSetUpdateVisitor(self, visitor);
            visitor = visitor->next;
        }
    }
}

/* @implements main:02019860 ds triggerSetFindZone
   the one with just this place and size */
TriggerZone *triggerSetFindZone(TriggerSet *self, fx32 x, fx32 z, fx32 radius)
{
    TriggerZone *zone = self->zones.head;
    fx32 radiusSquare = FX_MUL(radius, radius);

    while (zone != NULL) {
        if (triggerZoneGetDistance(zone, x, z) == 0 && radiusSquare == zone->radiusSquare) {
            return zone;
        }
        zone = zone->next;
    }
    return NULL;
}

/* @implements main:020198AC ds triggerSetSwitchOff */
void triggerSetSwitchOff(TriggerSet *self, s32 id)
{
    TriggerZone *zone;

    for (zone = self->zones.head; zone != NULL; zone = zone->next) {
        if (zone->id == id) {
            zone->on = FALSE;
            triggerSetForgetZone(self, zone);
        }
    }
}

/* @implements main:020198D8 ds triggerSetSwitchOn */
void triggerSetSwitchOn(TriggerSet *self, s32 id)
{
    TriggerZone *zone;

    for (zone = self->zones.head; zone != NULL; zone = zone->next) {
        if (zone->id == id) {
            zone->on = TRUE;
        }
    }
}

/* @implements main:020198F4 ds triggerSetForgetZone
   nobody is inside it any more */
void triggerSetForgetZone(TriggerSet *self, TriggerZone *zone)
{
    TriggerVisitor *visitor;

    for (visitor = self->visitors.head; visitor != NULL; visitor = visitor->next) {
        u32 bit = 1 << zone->bit;

        if (visitor->inside & bit) {
            visitor->inside &= ~bit;
        }
    }
}

/* @implements main:0201991C ds triggerVisitorListAppend */
void triggerVisitorListAppend(TriggerVisitorList *self, TriggerVisitor *item)
{
    if (self->tail != NULL) {
        self->tail->next = item;
    } else {
        self->head = item;
    }
    self->tail = item;
}

/* @implements main:0201992C ds triggerVisitorListRemove */
void triggerVisitorListRemove(TriggerVisitorList *self, TriggerVisitor *item)
{
    TriggerVisitor *prev;

    if (self->head == self->tail) {
        self->head = NULL;
        self->tail = NULL;
    } else if (self->head == item) {
        self->head = item->next;
    } else if (self->tail == item) {
        self->tail = self->head;
        while (self->tail->next != item) {
            self->tail = self->tail->next;
        }
        self->tail->next = NULL;
    } else {
        prev = self->head;
        while (prev->next != item) {
            prev = prev->next;
        }
        prev->next = item->next;
    }
    item->next = NULL;
}

/* @implements main:0201997C ds triggerVisitorListClear */
void triggerVisitorListClear(TriggerVisitorList *self)
{
    while (self->head != NULL) {
        triggerVisitorListRemove(self, self->head);
    }
}

/* @implements main:02019994 ds triggerZoneListAppend */
void triggerZoneListAppend(TriggerZoneList *self, TriggerZone *item)
{
    if (self->tail != NULL) {
        self->tail->next = item;
    } else {
        self->head = item;
    }
    self->tail = item;
}

/* @implements main:020199A4 ds triggerZoneListRemove */
void triggerZoneListRemove(TriggerZoneList *self, TriggerZone *item)
{
    TriggerZone *prev;

    if (self->head == self->tail) {
        self->head = NULL;
        self->tail = NULL;
    } else if (self->head == item) {
        self->head = item->next;
    } else if (self->tail == item) {
        self->tail = self->head;
        while (self->tail->next != item) {
            self->tail = self->tail->next;
        }
        self->tail->next = NULL;
    } else {
        prev = self->head;
        while (prev->next != item) {
            prev = prev->next;
        }
        prev->next = item->next;
    }
    item->next = NULL;
}

/* @implements main:020199F4 ds triggerZoneListClear */
void triggerZoneListClear(TriggerZoneList *self)
{
    while (self->head != NULL) {
        triggerZoneListRemove(self, self->head);
    }
}

/* @implements main:02019A0C ds triggerActionListAppend */
void triggerActionListAppend(TriggerActionList *self, TriggerAction *item)
{
    if (self->tail != NULL) {
        self->tail->next = item;
    } else {
        self->head = item;
    }
    self->tail = item;
}

/* @implements main:02019A1C ds triggerActionListClear */
void triggerActionListClear(TriggerActionList *self)
{
    while (self->head != NULL) {
        triggerActionListRemove(self, self->head);
    }
}

/* @implements main:02019A34 ds triggerCylinderDestroy */
TriggerCylinder *triggerCylinderDestroy(TriggerCylinder *self)
{
    triggerZoneDestroy2(self);
    return self;
}

/* @implements main:02019A40 ds triggerCylinderDelete */
TriggerCylinder *triggerCylinderDelete(TriggerCylinder *self)
{
    triggerZoneDestroy2(self);
    objectFree(self);
    return self;
}

/* @implements main:02019A54 ds triggerActionListRemove */
void triggerActionListRemove(TriggerActionList *self, TriggerAction *item)
{
    TriggerAction *prev;

    if (self->head == self->tail) {
        self->head = NULL;
        self->tail = NULL;
    } else if (self->head == item) {
        self->head = item->next;
    } else if (self->tail == item) {
        self->tail = self->head;
        while (self->tail->next != item) {
            self->tail = self->tail->next;
        }
        self->tail->next = NULL;
    } else {
        prev = self->head;
        while (prev->next != item) {
            prev = prev->next;
        }
        prev->next = item->next;
    }
    item->next = NULL;
}

}
