/* racerlists.c: the lists of the racers' objects, and the list of the objects of behaviour 10.
 */
#include "game.h"

#define BEHAVIOR_10 10
#define MAX_KIND10 20

extern Object **gObjects;             /* all objects */
extern s32 gObjectCount;
extern Object **gKind10Objects;         /* sorted by prop0 */
extern s32 gKind10Count;
extern Object **gRacers;             /* the racers' objects */
extern Object **gRacersByPlace;             /* the same by their places */
extern Object **gRacersByIndex;             /* the same by the players */
extern s32 gRacerCount;                  /* how many */

f32 racerDistanceTo(Racer *racer, Racer *other);

/* @implements 0x8001B7A8 us racerAhead
   WHAT IT DOES: gives the racer some places before another, and how far it is
   HOW: by the list in the order of places
   WAITS: no
   entry: the racer, how many places less one is meant (0: the one before); exit: the object or NULL,
   the distance along the track */
Object *racerAhead(Racer *racer, s32 places, f32 *distance) {
    Racer *other;
    Object *obj;

    places = racer->racePlace - places - 1;
    if (places < 0 || places >= gRacerCount) {
        return NULL;
    }
    obj = gRacersByPlace[places];
    if (obj == NULL) {
        return NULL;
    }
    other = obj->data.racer;
    *distance = racerDistanceTo(racer, other);
    return obj;
}

/* @implements 0x8001BA74 us racersGet
   WHAT IT DOES: gives the racers' objects
   HOW: the list in the order they were made
   WAITS: no
   entry: room for the number; exit: the list, the number */
Object **racersGet(s32 *count) {
    *count = gRacerCount;
    return gRacers;
}

/* @implements 0x8001BA90 us racersGetByPlayer
   WHAT IT DOES: gives the racers' objects, the players' first
   HOW: the list sorted by players
   WAITS: no
   entry: room for the number; exit: the list, the number */
Object **racersGetByPlayer(s32 *count) {
    *count = gRacerCount;
    return gRacersByIndex;
}

/* @implements 0x8001BAAC us racersGetByPlace
   WHAT IT DOES: gives the racers' objects, the first in the race first
   HOW: the list sorted by places
   WAITS: no
   entry: room for the number; exit: the list, the number */
Object **racersGetByPlace(s32 *count) {
    *count = gRacerCount;
    return gRacersByPlace;
}

/* @implements 0x8001BAC8 us racerGet
   WHAT IT DOES: gives one racer's object
   HOW: tests the number
   WAITS: no
   entry: its number; exit: the object or NULL */
Object *racerGet(s32 index) {
    if (gRacerCount == 0) {
        return NULL;
    }
    if (index < 0 || index >= gRacerCount) {
        return NULL;
    }
    return gRacers[index];
}

/* @implements 0x8001BB18 us racerGetByPlayer
   WHAT IT DOES: gives the object of a player's racer
   HOW: tests the number
   WAITS: no
   entry: the player; exit: the object or NULL */
Object *racerGetByPlayer(s32 index) {
    if (gRacerCount == 0) {
        return NULL;
    }
    if (index < 0 || index >= gRacerCount) {
        return NULL;
    }
    return gRacersByIndex[index];
}

/* @implements 0x8001BC54 us kind10Init
   WHAT IT DOES: lists the objects of behaviour 10
   HOW: up to 20, then exchanges neighbours until their numbers (prop0) rise
   WAITS: no
   entry: the object list; exit: the list and its length */
void kind10Init(void) {
    s32 i;
    s32 sorted;
    Object *obj;

    gKind10Count = 0;
    for (i = 0; i < gObjectCount; i++) {
        obj = gObjects[i];
        if (!(obj->trans.flags & 0x8000) && obj->behaviorId == BEHAVIOR_10 && gKind10Count < MAX_KIND10) {
            gKind10Objects[gKind10Count] = obj;
            gKind10Count++;
        }
    }
    do {
        sorted = TRUE;
        for (i = 0; i < gKind10Count - 1; i++) {
            if (gKind10Objects[i + 1]->prop0.i < gKind10Objects[i]->prop0.i) {
                obj = gKind10Objects[i];
                gKind10Objects[i] = gKind10Objects[i + 1];
                gKind10Objects[i + 1] = obj;
                sorted = FALSE;
            }
        }
    } while (!sorted);
}

/* @implements 0x8001BD94 us kind10Get
   WHAT IT DOES: gives an object of behaviour 10
   HOW: tests the number
   WAITS: no
   entry: its place in the list; exit: the object or NULL */
Object *kind10Get(s32 index) {
    if (index < 0 || index >= gKind10Count) {
        return NULL;
    }
    return gKind10Objects[index];
}

/* @implements 0x8001BDD4 us kind10Nearest
   WHAT IT DOES: gives the nearest of three neighbours in the list of behaviour 10
   HOW: the one it had, the next and the one before, the list taken as a ring
   WAITS: no
   entry: the object it is for, the place in the list; exit: the nearest or NULL, its place */
Object *kind10Nearest(Object *obj, s32 *index) {
    s32 next;
    s32 last;
    Object *best;
    Object *nextObj;
    Object *lastObj;
    f32 dx;
    f32 dy;
    f32 dz;
    f32 bestDist;
    f32 dist;

    if (gKind10Count == 0) {
        return NULL;
    }
    next = *index + 1;
    if (next >= gKind10Count) {
        next = 0;
    }
    last = *index - 1;
    if (last < 0) {
        last = gKind10Count - 1;
    }
    best = gKind10Objects[*index];
    nextObj = gKind10Objects[next];
    lastObj = gKind10Objects[last];
    dx = best->trans.x - obj->trans.x;
    dy = best->trans.y - obj->trans.y;
    dz = best->trans.z - obj->trans.z;
    bestDist = dx * dx + dy * dy + dz * dz;
    dx = nextObj->trans.x - obj->trans.x;
    dy = nextObj->trans.y - obj->trans.y;
    dz = nextObj->trans.z - obj->trans.z;
    dist = dx * dx + dy * dy + dz * dz;
    dx = lastObj->trans.x - obj->trans.x;
    dy = lastObj->trans.y - obj->trans.y;
    dz = lastObj->trans.z - obj->trans.z;
    if (dist < bestDist) {
        *index = next;
        bestDist = dist;
        best = nextObj;
    }
    dist = dx * dx + dy * dy + dz * dz;
    if (dist < bestDist) {
        *index = last;
        best = lastObj;
    }
    return best;
}
