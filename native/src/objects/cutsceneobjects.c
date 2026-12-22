/* cutsceneobjects.c: the objects that move by keys in a cutscene: which of them belong to the one
 * that runs, and their order. Between them a few that give out small pieces of the object code's data.
 */
#include "objectparts.h"
#include "objectmap.h"
#include "tick.h"

#define BEHAVIOR_KIND39 39
#define BEHAVIOR_KEY 49                 /* a key of an animation: a place, a time, an object to move */
#define BEHAVIOR_SWAP 83                /* where a moved object stands between the scenes */
#define OUT_OF_CUTSCENE 0x2000          /* Object.trans.flags */
#define SWAP_OBJECTS 10                 /* so many places a cutscene can set for its objects */

extern s8 gActorCameraCount;
extern s32 gObjectListsMade;
extern s8 *gCountdowns;                 /* eight */
extern s8 gSwapCount;
extern s8 gSwapKeep;
extern Object **gObjects;             /* all objects */
extern s32 gObjectCount;
extern s32 gFirstTickedObject;                  /* the first that takes part */
extern Object **gActorKeys;             /* the keys, sorted */
extern s16 gActorKeyCount;
extern s16 gCutscene;                  /* the cutscene */
extern s16 gObjectListSplit;
extern s8 gCutsceneChanged;                   /* another cutscene was set */

Object *gSwapObjects[SWAP_OBJECTS];     /* the places set for this cutscene's objects */

/* @implements 0x8001E2EC us countdownTick
   WHAT IT DOES: counts one of eight counters down
   HOW: by one for each of the console's frames, not below 0
   WAITS: no
   entry: which; exit: what is left, 0 for a number that does not exist */
s8 countdownTick(s32 index) {
    if (index >= 0 && index < COUNTDOWNS) {
        if (gTickWhole && gCountdowns[index] > 0) {
            gCountdowns[index]--;
        }
        return gCountdowns[index];
    }
    return 0;
}

/* @implements 0x8001E344 us countdownStart
   WHAT IT DOES: sets one of eight counters to 8
   HOW: tests the number
   WAITS: no
   entry: which; exit: the counter */
void countdownStart(s32 index) {
    if (index >= 0 && index < COUNTDOWNS) {
        gCountdowns[index] = 8;
    }
}

/* @implements 0x8001E36C us kind39GetPlace
   WHAT IT DOES: gives the place of the object of behaviour 39 with a number
   HOW: the last in the list with it
   WAITS: no
   entry: the number, room for the place; exit: the place, -32000 three times when there is none */
void kind39GetPlace(s32 number, f32 *x, f32 *y, f32 *z) {
    s32 i;
    Object *obj;

    *x = -32000.0f;
    *y = -32000.0f;
    *z = -32000.0f;
    for (i = 0; i < gObjectCount; i++) {
        obj = gObjects[i];
        if (obj != NULL && !(obj->trans.flags & 0x8000) && obj->behaviorId == BEHAVIOR_KIND39
            && number == obj->prop0.i) {
            *x = obj->trans.x;
            *y = obj->trans.y;
            *z = obj->trans.z;
        }
    }
}

/* @implements 0x8001E440 us cutsceneGetId
   WHAT IT DOES: which cutscene is set
   HOW: gCutscene
   WAITS: no
   entry: nothing; exit: its number */
s16 cutsceneGetId(void) {
    return gCutscene;
}

/* @implements 0x8001E450 us cutsceneSetFirstId
   WHAT IT DOES: sets the cutscene before the level's objects are made
   HOW: without the work of cutsceneSetId
   WAITS: no
   entry: its number; exit: gCutscene */
void cutsceneSetFirstId(s32 id) {
    gCutscene = id;
}

/* @implements 0x8001E45C us cutsceneSetId
   WHAT IT DOES: sets the cutscene while the level runs
   HOW: when it is another one the next cutsceneInit starts anew
   WAITS: no
   entry: its number; exit: gCutscene, gCutsceneChanged */
void cutsceneSetId(s32 id) {
    if (id != gCutscene) {
        gCutscene = id;
        gObjectListsMade = 0;
        gCutsceneChanged = TRUE;
        if (gameGetMode() == 1) {
            frameKeepPicture();
        }
    }
}

/* @implements 0x8001E4C4 us cutscenePartObjects
   WHAT IT DOES: puts what does not belong to the cutscene at the start of the object list
   HOW: marks the keys of other cutscenes and the objects they move, then goes in from both ends and
   exchanges
   WAITS: no
   entry: the object list; exit: the list, gFirstTickedObject is the first that takes part */
void cutscenePartObjects(void) {
    s32 i;
    s32 last;
    s32 end;
    s32 stop;
    Object *obj;
    Object *moved;
    ActorKey *entry;

    for (i = 0; i < gObjectCount; i++) {
        gObjects[i]->trans.flags &= ~OUT_OF_CUTSCENE;
    }
    for (i = 0; i < gObjectCount; i++) {
        obj = gObjects[i];
        if (obj != NULL && !(obj->trans.flags & 0x8000) && obj->behaviorId == BEHAVIOR_KEY) {
            entry = (ActorKey *) obj->entry;
            if (entry->cutscene != gCutscene && entry->cutscene != KEY_ANY_CUTSCENE) {
                moved = obj->data.obj;
                obj->trans.flags |= OUT_OF_CUTSCENE;
                if (moved != NULL) {
                    moved->trans.flags |= OUT_OF_CUTSCENE;
                }
            }
        }
    }
    i = 0;
    last = gObjectCount - 1;
    end = last;
    while (i <= last) {
        stop = 0;
        while (i <= end && stop == 0) {
            if (gObjects[i]->trans.flags & OUT_OF_CUTSCENE) {
                i++;
            } else {
                stop = -1;
            }
        }
        stop = 0;
        while (last >= 0 && stop == 0) {
            if (gObjects[last]->trans.flags & OUT_OF_CUTSCENE) {
                stop = -1;
            } else {
                last--;
            }
        }
        if (i < last) {
            obj = gObjects[i];
            gObjects[i] = gObjects[last];
            gObjects[last] = obj;
            i++;
            last--;
        }
    }
    gFirstTickedObject = i;
    gObjectListSplit = 0;
}

/* @implements 0x8001E6EC us cutsceneSwapIn
   WHAT IT DOES: puts objects moved by keys at the places set for them, and keeps where they were
   HOW: only those that have solid faces or only those that have none. This goes on every tick; an
   object that comes to its place for the first time jumps there
   WAITS: no
   entry: TRUE: without solid faces; exit: their places, each SwapData */
void cutsceneSwapIn(s8 notSolid) {
    s32 i;
    s32 j;
    s32 kind;
    Object *obj;
    Object *moved;
    SwapEntry *entry;
    SwapData *data;

    for (i = 0; i < gSwapCount; i++) {
        obj = gSwapObjects[i];
        entry = (SwapEntry *) obj->entry;
        data = obj->data.any;
        if (entry->cutscene == gCutscene || entry->cutscene == KEY_ANY_CUTSCENE) {
            for (j = 0; j < gActorKeyCount && entry->key != gActorKeys[j]->prop1.i; j++) {
            }
            if (j != gActorKeyCount && (moved = gActorKeys[j]->data.obj) != NULL) {
                if (moved->collision != NULL) {
                    kind = FALSE;
                } else {
                    kind = TRUE;
                }
                if (notSolid != kind) {
                    data->x = moved->trans.x;
                    data->y = moved->trans.y;
                    data->z = moved->trans.z;
                    if (data->obj != moved) {
                        objectNewSerial(moved);
                    }
                    data->obj = moved;
                    moved->trans.x = obj->trans.x;
                    moved->trans.y = obj->trans.y;
                    moved->trans.z = obj->trans.z;
                }
            } else {
                data->obj = NULL;
            }
        }
    }
    gSwapKeep = FALSE;
}

/* @implements 0x8001E89C us cutsceneSwapOut
   WHAT IT DOES: puts the objects moved by cutsceneSwapIn back
   HOW: the first time after cutsceneInit it does nothing
   WAITS: no
   entry: each SwapData; exit: the places */
void cutsceneSwapOut(void) {
    s32 i;
    Object *obj;
    SwapData *data;

    if (gSwapKeep) {
        gSwapKeep = FALSE;
        return;
    }
    for (i = 0; i < gSwapCount; i++) {
        obj = gSwapObjects[i];
        data = obj->data.any;
        if (data->obj != NULL) {
            data->obj->trans.x = data->x;
            data->obj->trans.y = data->y;
            data->obj->trans.z = data->z;
        }
    }
}

/* @implements 0x8001E93C us cutsceneInit
   WHAT IT DOES: makes the lists of keys and swap places for the cutscene that is set
   HOW: a new cutscene first frees what the old keys moved. The keys are sorted by track, those of
   every cutscene first, then by order; in the end each track is numbered from 0 on
   WAITS: no
   entry: the object list; exit: gActorKeys, gSwapObjects, each key's order */
void cutsceneInit(void) {
    s32 i;
    s32 count;
    s32 sorted;
    s32 current;
    Object *obj;
    Object *other;
    ActorKey *entry;
    ActorKey *nextEntry;
    s16 track;
    s16 nextTrack;
    s32 number;
    SwapEntry *swap;

    if (gCutsceneChanged) {
        for (count = 0; count < gActorKeyCount; count++) {
            obj = gActorKeys[count];
            entry = (ActorKey *) obj->entry;
            if (obj->data.obj != NULL && entry->cutscene != KEY_ANY_CUTSCENE) {
                objectFree(obj->data.obj);
                obj->data.obj = NULL;
            }
        }
    }
    if (gActorCameraCount > 20) {
        gActorCameraCount = 0;
    }
    count = 0;
    cutscenePartObjects();
    for (i = 0; i < gObjectCount; i++) {
        obj = gObjects[i];
        if (obj != NULL && !(obj->trans.flags & 0x8000) && obj->behaviorId == BEHAVIOR_SWAP) {
            swap = (SwapEntry *) obj->entry;
            if (swap->cutscene != gCutscene && swap->cutscene != KEY_ANY_CUTSCENE) {
                ((SwapData *) obj->data.any)->obj = NULL;
            } else if (count < SWAP_OBJECTS) {
                gSwapObjects[count] = obj;
                count++;
            }
        }
    }
    gSwapCount = count;
    gSwapKeep = TRUE;
    gActorKeyCount = 0;
    count = 0;
    for (i = gFirstTickedObject; i < gObjectCount; i++) {
        obj = gObjects[i];
        if (obj != NULL && !(obj->trans.flags & 0x8000) && obj->behaviorId == BEHAVIOR_KEY
            && count < ACTOR_KEYS) {
            gActorKeys[count] = obj;
            count++;
        }
    }
    do {
        sorted = TRUE;
        for (i = 0; i < count - 1; i++) {
            entry = (ActorKey *) gActorKeys[i]->entry;
            nextEntry = (ActorKey *) gActorKeys[i + 1]->entry;
            track = entry->track;
            nextTrack = nextEntry->track;
            if (entry->cutscene == KEY_ANY_CUTSCENE) {
                track -= 400;
            }
            if (nextEntry->cutscene == KEY_ANY_CUTSCENE) {
                nextTrack -= 400;
            }
            if (nextTrack < track) {
                other = gActorKeys[i];
                gActorKeys[i] = gActorKeys[i + 1];
                gActorKeys[i + 1] = other;
                sorted = FALSE;
            } else if (track == nextTrack) {
                if (nextEntry->order < entry->order) {
                    other = gActorKeys[i];
                    gActorKeys[i] = gActorKeys[i + 1];
                    gActorKeys[i + 1] = other;
                    sorted = FALSE;
                } else if (entry->order == nextEntry->order) {
                    if (gActorKeys[i + 1]->prop0.i == 1 || gActorKeys[i]->prop0.i == 2) {
                        other = gActorKeys[i];
                        gActorKeys[i] = gActorKeys[i + 1];
                        gActorKeys[i + 1] = other;
                        sorted = FALSE;
                    }
                }
            }
        }
    } while (!sorted);
    current = -101;
    number = 0;
    for (i = 0; i < count; i++) {
        entry = (ActorKey *) gActorKeys[i]->entry;
        if (current != entry->track) {
            current = entry->track;
            number = 0;
        }
        entry->order = number;
        number++;
        gActorKeys[i]->prop0.i = 0;
    }
    gActorKeyCount = count;
    if (gCutsceneChanged) {
        actorsStart();
    }
    gCutsceneChanged = FALSE;
}
