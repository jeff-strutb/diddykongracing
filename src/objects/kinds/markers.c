/* markers.c: the kinds that only mark a place: nodes, the clock man's cameras and what turns the
 * sky dome on and off.
 */
#include "kinds.h"

s32 nodeAdd(Object *obj);
void nodesMarkChanged(void);
void nodeTouch(s32 node);
void skySetObjectOn(s32 on);

/* @implements 0x8003CF00 us kind40Init
   WHAT IT DOES: nothing
   HOW: the kind has no state
   WAITS: no
   entry: the object, its entry; exit: nothing */
void kind40Init(Object *obj, ObjectEntry *entry) {
}

/* @implements 0x8003CF0C us kind40Update
   WHAT IT DOES: nothing
   HOW: the kind does not move
   WAITS: no
   entry: the object, the frame's ticks; exit: nothing */
void kind40Update(Object *obj, s32 updateRate) {
}

/* @implements 0x8003CF18 us cameraNodeInit
   WHAT IT DOES: keeps the square of the distance the camera is used in
   HOW: the entry's radius is in units of 8
   WAITS: no
   entry: the object, its entry; exit: prop0 */
void cameraNodeInit(Object *obj, CameraNodeEntry *entry) {
    f32 radius;

    radius = entry->radius * 8.0f;
    radius *= radius;
    obj->prop0.f = radius;
}

/* @implements 0x8003CF58 us skyControlInit
   WHAT IT DOES: sets up a point that turns the sky dome on or off
   HOW: prop0 says which, prop1 how near one must be
   WAITS: no
   entry: the object, its entry; exit: the object */
void skyControlInit(Object *obj, SkyControlEntry *entry) {
    obj->interaction->flags = HIT_NEAR;
    obj->interaction->type = HIT_BALL;
    obj->interaction->hitboxRadius = entry->radius;
    obj->prop0.i = entry->on;
    obj->prop1.i = entry->radius;
}

/* @implements 0x8003CF98 us skyControlUpdate
   WHAT IT DOES: turns the sky dome on or off when a racer is near
   HOW: by the distance
   WAITS: no
   entry: the object, the frame's ticks; exit: the sky's switch */
void skyControlUpdate(Object *obj, s32 updateRate) {
    if (obj->interaction->distance < obj->prop1.i) {
        skySetObjectOn(obj->prop0.i);
    }
}

/* @implements 0x8003CFE0 us nodeInit
   WHAT IT DOES: adds a node to those the walking objects follow
   HOW: one without a number gets the next free one
   WAITS: no
   entry: the object, its entry; exit: the entry's number */
void nodeInit(Object *obj, NodeEntry *entry) {
    u8 index;

    index = entry->index;
    if (index == NO_NODE) {
        index = nodeAdd(obj);
        entry->index = index;
    }
    nodeTouch(index);
    nodesMarkChanged();
}

/* @implements 0x8003D02C us nodeUpdate
   WHAT IT DOES: nothing
   HOW: a node does not move
   WAITS: no
   entry: the object, the frame's ticks; exit: nothing */
void nodeUpdate(Object *obj, s32 updateRate) {
}
