/* racemarkers.c: what shows the racers of a race: the ghost of a time trial, the flags with the
 * characters' faces and the arrows over the computer's racers.
 */
#include "bigracer.h"
#include "kinds.h"
#include "racer.h"

#define SEEN_FROM_BOTH 0x40             /* Triangle.vi.s.flags */

extern Vertex gFlagCorners[4];          /* the four corners of a flag */

/* @implements 0x80035E20 us ghostInit
   WHAT IT DOES: sets the ghost of a time trial up
   HOW: its time starts at 0; it keeps its header
   WAITS: no
   entry: the object, its entry; exit: prop0 and prop1 */
void ghostInit(Object *obj, ObjectEntry *entry) {
    obj->prop0.i = 0;
    obj->prop1.p = obj->header;
}

/* @implements 0x80035E34 us ghostLoop
   WHAT IT DOES: moves the ghost along the way it recorded
   HOW: the time runs once the countdown is over; the propeller or fan of a hovercraft or plane
   shows its two models in turn, 30 a second
   WAITS: no
   entry: the object, frames; exit: prop0 the time, its place */
void ghostLoop(Object *obj, s32 updateRate) {
    Racer *racer;
    Object *racerObj;

    if (!objectIsBigRacer(obj)) {
        obj->animationId = 0;
        obj->animFrame = 40;
    }
    if (raceCountdown() == 0) {
        obj->prop0.i += updateRate;
    }
    ghostPlay(obj);
    bigRacerUpdate(obj, updateRate);
    emittersUpdate(obj, updateRate);
    racerObj = racerGet(0);
    racer = racerObj->data.racer;
    if (obj->attach != NULL && obj->attach->count == 1) {     /* Taj and Wizpig have no parts */
        switch (racer->vehicle) {
        case 1:
        case 2:
            racerObj = obj->attach->objects[0];
            racerObj->trans.yaw = 0x4000;
            if (gTickWhole) {
                racerObj->modelIndex++;
                racerObj->modelIndex &= 1;
            }
            break;
        }
    }
}

/* @implements 0x80035EF8 us characterFlagInit
   WHAT IT DOES: sets a flag with a character's face up
   HOW: 64 is the full size, 10 the least; the face is not known yet
   WAITS: no
   entry: the object, its entry; exit: prop0 the racer, prop1 -1, yaw and scale */
void characterFlagInit(Object *obj, FlagEntry *entry) {
    f32 scale;

    obj->prop0.i = entry->racerIndex;
    obj->prop1.i = -1;
    obj->trans.yaw = (entry->yaw & 0x3F) << 10;
    scale = entry->scale & 0xFF;
    if (scale < 10) {
        scale = 10;
    }
    scale /= 64;
    obj->trans.scale = obj->header->scale * scale;
}

/* @implements 0x80035F6C us characterFlagLoop
   WHAT IT DOES: puts the racer's face on the flag as soon as the racer is there
   HOW: two triangles over the whole texture, written once
   WAITS: no
   entry: the object, frames; exit: prop1 the character, the flag's triangles */
void characterFlagLoop(Object *obj, s32 updateRate) {
    Object *racerObj;
    Racer *racer;
    CharacterFlag *flag;
    s32 u;
    s32 v;

    if (obj->prop1.i < 0) {
        racerObj = racerGet(obj->prop0.i);
        if (racerObj != NULL) {
            racer = racerObj->data.racer;
            flag = obj->data.any;
            obj->prop1.i = racer->characterId;
            if (obj->prop1.i < 0 || obj->prop1.i >= characterCount()) {
                obj->prop1.i = 0;
            }
            flag->vertices = gFlagCorners;
            flag->texture = obj->textures[obj->prop1.i];
            u = (flag->texture->width - 1) << 5;
            v = (flag->texture->height - 1) << 5;
            flag->triangles[0] = (Triangle){ { { SEEN_FROM_BOTH, 0, 1, 3 } }, 0, 0, u, 0, 0, v };
            flag->triangles[1] = (Triangle){ { { SEEN_FROM_BOTH, 1, 2, 3 } }, u, 0, u, v, 0, v };
        }
    }
}

/* @implements 0x80037624 us positionArrowInit
   WHAT IT DOES: hides the arrow
   HOW: the loop shows it
   WAITS: no
   entry: the object, its entry; exit: flags */
void positionArrowInit(Object *obj, ObjectEntry *entry) {
    obj->trans.flags |= OBJECT_HIDDEN;
}

/* @implements 0x8003763C us positionArrowLoop
   WHAT IT DOES: gives the arrow to the racer in its position
   HOW: only a computer's racer shows it. How large it is hangs on the camera: the racer sees to that, or
   with more than one view positionArrowInView
   WAITS: no
   entry: the object (prop0: the position), frames; exit: positionArrow the arrow, its picture */
void positionArrowLoop(Object *obj, s32 updateRate) {
    Object **racers;
    Object *racerObj;
    Racer *racer;
    s32 count;

    obj->trans.flags |= OBJECT_HIDDEN;
    racers = racersGetByPlace(&count);
    if (obj->prop0.i < count) {
        racerObj = racers[obj->prop0.i];
        racer = racerObj->data.racer;
        if (racer->playerIndex == -1) {
            obj->trans.flags &= ~OBJECT_HIDDEN;
            racer->positionArrow = obj;
        }
        obj->animFrame = obj->prop0.i * 127;
    }
}

/* positionArrowInView: makes an arrow as large as the view that is drawn next needs it
   The same size on the screen however far it is, and none over a racer that is near
   Entry: the arrow; exit: its scale; 1 when it is seen, else 0 */
s32 positionArrowInView(Object *obj) {
    f32 depth;

    depth = -cameraDepthOf(obj->trans.x, obj->trans.y, obj->trans.z);
    obj->trans.scale = MAX(depth / ARROW_DEPTH, 1.0f);
    return depth >= ARROW_NEAREST;
}
