/* trigger.h: places in a level that do something when an object comes in or goes out. */
#ifndef DS_TRIGGER_H
#define DS_TRIGGER_H
#include "ds.h"

struct TriggerCondition {
    virtual BOOL isMet(s32 id);             /* +00: for the object with this number */
};

/* What happens at a zone. The condition says whether the first or the other of each pair of functions is called. */
struct TriggerAction {
    virtual TriggerAction *destroy();       /* +00 */
    virtual TriggerAction *remove();        /* +04 */
    virtual void enter(s32 id);             /* +08 */
    virtual void leave(s32 id);             /* +0C */
    virtual void enterElse(s32 id);         /* +10 */
    virtual void leaveElse(s32 id);         /* +14 */
    TriggerAction *next;                    /* 04 */
    TriggerCondition *enterCondition;       /* 08: owned; none: always met */
    TriggerCondition *leaveCondition;       /* 0C */
};

typedef struct { TriggerAction *head, *tail; } TriggerActionList;

/* A circle on the map. */
struct TriggerZone {
    virtual TriggerZone *destroy();         /* +00 */
    virtual TriggerZone *remove();          /* +04 */
    virtual BOOL contains(const Vec *at);   /* +08 */
    TriggerZone *next;                      /* 04 */
    TriggerActionList actions;              /* 08 */
    fx32 x;                                 /* 10 */
    fx32 z;                                 /* 14 */
    fx32 radiusSquare;                      /* 18 */
    s32 bit;                                /* 1C: its bit in what a visitor is inside of */
    s32 id;                                 /* 20: of all zones that are switched together */
    bool on;                                /* 24 */
};

/* A circle that ends above and below. */
struct TriggerCylinder : TriggerZone {
    fx32 bottom;                            /* 28 */
    fx32 top;                               /* 2C */
};

typedef struct { TriggerZone *head, *tail; } TriggerZoneList;

extern "C" {
TriggerAction *triggerActionInit(TriggerAction *self);
TriggerAction *triggerActionDestroy2(TriggerAction *self);
void triggerActionSetCondition(TriggerAction *self, TriggerCondition *condition);
TriggerZone *triggerZoneInit(TriggerZone *self);
TriggerZone *triggerZoneInit2(TriggerZone *self);
void triggerZonePlace(TriggerZone *self, fx32 x, fx32 z, fx32 radius, s32 id);
void triggerZoneAddAction(TriggerZone *self, TriggerAction *action);
TriggerCylinder *triggerCylinderInit(TriggerCylinder *self);
void triggerCylinderSetHeight(TriggerCylinder *self, fx32 bottom, fx32 top);
}

#endif
