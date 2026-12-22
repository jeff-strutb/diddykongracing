/* objectsort.c: brings the list of objects into the order they are drawn in.
 */
#include "game.h"

#define SORT_X_NEAR 0
#define SORT_Y_NEAR 1
#define SORT_Z_NEAR 2
#define SORT_X_FAR 8
#define SORT_Y_FAR 9
#define SORT_Z_FAR 10

extern Object **gObjects;             /* all objects */

f32 cameraDepthOf(f32 x, f32 y, f32 z);

/* @implements 0x80014B50 us objectSplitByPlane
   WHAT IT DOES: parts a run of the object list in two: those below a value of x, y or z come first
   HOW: walks in from both ends and exchanges two that stand on the wrong side; an object's radius is
   taken off (kinds 0 to 2) or added (kinds 8 to 10) before it is compared
   WAITS: no
   entry: first and last place, the value, the kind; exit: the place where the upper part starts */
s32 objectSplitByPlane(s32 first, s32 last, f32 value, s32 kind) {
    s32 start;
    s32 end;
    Object *temp;

    start = first;
    end = last;
    switch (kind) {
        case SORT_X_NEAR:
            while (last >= first) {
                while (first <= end && gObjects[first]->trans.x - gObjects[first]->radius < value) {
                    first++;
                }
                while (last >= start && value <= gObjects[last]->trans.x - gObjects[last]->radius) {
                    last--;
                }
                if (first < last) {
                    temp = gObjects[first];
                    gObjects[first] = gObjects[last];
                    gObjects[last] = temp;
                    first++;
                    last--;
                }
            }
            break;
        case SORT_Y_NEAR:
            while (last >= first) {
                while (first <= end && gObjects[first]->trans.y - gObjects[first]->radius < value) {
                    first++;
                }
                while (last >= start && value <= gObjects[last]->trans.y - gObjects[last]->radius) {
                    last--;
                }
                if (first < last) {
                    temp = gObjects[first];
                    gObjects[first] = gObjects[last];
                    gObjects[last] = temp;
                    first++;
                    last--;
                }
            }
            break;
        case SORT_Z_NEAR:
            while (last >= first) {
                while (first <= end && gObjects[first]->trans.z - gObjects[first]->radius < value) {
                    first++;
                }
                while (last >= start && value <= gObjects[last]->trans.z - gObjects[last]->radius) {
                    last--;
                }
                if (first < last) {
                    temp = gObjects[first];
                    gObjects[first] = gObjects[last];
                    gObjects[last] = temp;
                    first++;
                    last--;
                }
            }
            break;
        case SORT_X_FAR:
            while (last >= first) {
                while (first <= end && gObjects[first]->trans.x + gObjects[first]->radius < value) {
                    first++;
                }
                while (last >= start && value <= gObjects[last]->trans.x + gObjects[last]->radius) {
                    last--;
                }
                if (first < last) {
                    temp = gObjects[first];
                    gObjects[first] = gObjects[last];
                    gObjects[last] = temp;
                    first++;
                    last--;
                }
            }
            break;
        case SORT_Y_FAR:
            while (last >= first) {
                while (first <= end && gObjects[first]->trans.y + gObjects[first]->radius < value) {
                    first++;
                }
                while (last >= start && value <= gObjects[last]->trans.y + gObjects[last]->radius) {
                    last--;
                }
                if (first < last) {
                    temp = gObjects[first];
                    gObjects[first] = gObjects[last];
                    gObjects[last] = temp;
                    first++;
                    last--;
                }
            }
            break;
        case SORT_Z_FAR:
            while (last >= first) {
                while (first <= end && gObjects[first]->trans.z + gObjects[first]->radius < value) {
                    first++;
                }
                while (last >= start && value <= gObjects[last]->trans.z + gObjects[last]->radius) {
                    last--;
                }
                if (first < last) {
                    temp = gObjects[first];
                    gObjects[first] = gObjects[last];
                    gObjects[last] = temp;
                    first++;
                    last--;
                }
            }
            break;
    }
    return first;
}

/* @implements 0x80015348 us objectSortByDepth
   WHAT IT DOES: works out how far each object is from the camera and sorts a run of the list, the
   farthest first
   HOW: the distance is minus the depth in the camera's space; a kind with header flag 0x80 only has
   16000 taken off what it had. Then neighbours are exchanged until nothing moves
   WAITS: no
   entry: first and last place; exit: the list and each object's cameraDistance
   bug: for an empty place it writes 0 through the NULL pointer */
void objectSortByDepth(s32 first, s32 last) {
    s32 i;
    s32 sorted;
    Object *obj;

    if (first <= last) {
        for (i = first; i <= last; i++) {
            obj = gObjects[i];
            if (obj != NULL) {
                if (obj->trans.flags & 0x8000) {
                    obj->cameraDistance = -cameraDepthOf(obj->trans.x, obj->trans.y, obj->trans.z);
                } else if (obj->header->flags & 0x80) {
                    obj->cameraDistance += -16000.0f;
                } else {
                    obj->cameraDistance = -cameraDepthOf(obj->trans.x, obj->trans.y, obj->trans.z);
                }
            } else {
                obj->cameraDistance = 0.0f;
            }
        }
        do {
            sorted = TRUE;
            for (i = first; i < last; i++) {
                if (gObjects[i]->cameraDistance < gObjects[i + 1]->cameraDistance) {
                    obj = gObjects[i];
                    gObjects[i] = gObjects[i + 1];
                    gObjects[i + 1] = obj;
                    sorted = FALSE;
                }
            }
        } while (!sorted);
    }
}
