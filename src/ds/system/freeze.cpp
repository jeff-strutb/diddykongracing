/* freeze.cpp: things that stand still for a frame: one bit for each reason. A reason holds from the next frame on and must
   be given anew in every frame. */
#include "ds.h"

extern "C" {

typedef struct { u32 now, next; } Freeze;

extern Freeze freeze;

/* @implements main:0203F884 ds freezeAdd */
void freezeAdd(u32 reasons, BOOL atOnce) {
    reasons = freeze.next = freeze.next | reasons;
    if (atOnce)
        freeze.now = reasons;
}

/* @implements main:0203F898 ds freezeUpdate */
void freezeUpdate(void) {
    freeze.now = freeze.next;
    freeze.next = 0;
}

/* @implements main:0203F8A8 ds freezeIsOn */
BOOL freezeIsOn(void) {
    if (freeze.now)
        return TRUE;
    return FALSE;
}

/* @implements main:0203F8BC ds freezeHas */
BOOL freezeHas(u32 reasons) {
    if (freeze.now & reasons)
        return TRUE;
    return FALSE;
}

}
