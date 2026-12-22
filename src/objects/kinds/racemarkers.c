/* racemarkers.c: what shows the racers of a race: the ghost of a time trial, the flags with the
 * characters' faces and the arrows over the computer's racers.
 */
#include "kinds.h"

#define CHARACTERS 10

extern Vertex gFlagCorners[];           /* the four corners of a flag */

s32 raceCountdown(void);
Object **racersGetByPlace(s32 *count);
Object *racerGet(s32 player);
s32 ghostPlay(Object *obj);
void emittersUpdate(Object *obj, s32 updateRate);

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
   shows its two models in turn
   WAITS: no
   entry: the object, frames; exit: prop0 the time, its place */
void ghostLoop(Object *obj, s32 updateRate) {
    Racer *racer;
    Object *racerObj;

    obj->animationId = 0;
    obj->animFrame = 40;
    if (raceCountdown() == 0) {
        obj->prop0.i += updateRate;
    }
    ghostPlay(obj);
    emittersUpdate(obj, updateRate);
    racerObj = racerGet(0);
    racer = racerObj->data.racer;
    if (obj->attach->count == 1) {
        switch (racer->vehicle) {
        case 1:
        case 2:
            racerObj = obj->attach->objects[0];
            racerObj->trans.yaw = 0x4000;
            racerObj->modelIndex++;
            racerObj->modelIndex &= 1;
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
            if (obj->prop1.i < 0 || obj->prop1.i >= CHARACTERS) {
                obj->prop1.i = 0;
            }
            flag->vertices = gFlagCorners;
            flag->texture = ((Texture **) obj->models)[obj->prop1.i];
            u = (flag->texture->width - 1) << 21;
            v = (flag->texture->height - 1) << 5;
            flag->triangles[0].corners = 0x40000103;
            flag->triangles[0].uv[0] = 0;
            flag->triangles[0].uv[1] = u;
            flag->triangles[0].uv[2] = v;
            flag->triangles[1].corners = 0x40010203;
            flag->triangles[1].uv[0] = u;
            flag->triangles[1].uv[1] = u | v;
            flag->triangles[1].uv[2] = v;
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
   HOW: only a computer's racer shows it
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
