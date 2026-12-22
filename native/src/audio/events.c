/* events.c: the queues of events the players live by, as the audio library had them. Each event waits
 * a time after the one before it. The game posts from its own thread while the mixer's takes them, so
 * every change is made under the sound's lock.
 */
#include <stdio.h>
#include <stdlib.h>
#include "game.h"
#include "alibrary.h"

#define ITEMS 64                /* made at a time */

/* puts a link after another */
static void linkAfter(ALLink *element, ALLink *after) {
    element->next = after->next;
    element->prev = after;
    if (after->next != NULL) {
        after->next->prev = element;
    }
    after->next = element;
}

/* takes a link out of its list */
static void linkOut(ALLink *element) {
    if (element->next != NULL) {
        element->next->prev = element->prev;
    }
    if (element->prev != NULL) {
        element->prev->next = element->next;
    }
}

/* The library's: empties a queue */
void alEvtqNew(ALEventQueue *evtq) {
    evtq->freeList.next = NULL;
    evtq->freeList.prev = NULL;
    evtq->allocList.next = NULL;
    evtq->allocList.prev = NULL;
}

/* more items for a queue: it has no end, where the library lost what came to a full one */
static void eventsMake(ALEventQueue *evtq) {
    ALEventListItem *items;
    s32 i;

    items = calloc(ITEMS, sizeof(ALEventListItem));
    if (items == NULL) {
        fprintf(stderr, "dkr: no memory for the sound's events\n");
        abort();
    }
    for (i = 0; i < ITEMS; i++) {
        linkAfter(&items[i].node, &evtq->freeList);
    }
}

/* puts an item into the queue at its time from now, which becomes the time after the one before it */
static void itemInsert(ALEventQueue *evtq, ALEventListItem *item) {
    ALLink *node;
    ALEventListItem *next;
    s32 last;

    last = item->delta == AL_EVTQ_END;
    if (last) {
        item->delta = 0;
    }
    for (node = &evtq->allocList; node->next != NULL; node = node->next) {
        next = (ALEventListItem *) node->next;
        if (!last) {
            if (item->delta < next->delta) {
                next->delta -= item->delta;
                break;
            }
            item->delta -= next->delta;
        }
    }
    linkAfter(&item->node, node);
}

/* The library's: puts an event into the queue
   entry: the queue, the event, microseconds from now, AL_EVTQ_END for after all others; of two at the
   same time the one posted first comes first */
void alEvtqPostEvent(ALEventQueue *evtq, const ALEvent *evt, s32 delta) {
    ALEventListItem *item;

    MachineSoundLock();
    if (evtq->freeList.next == NULL) {
        eventsMake(evtq);
    }
    item = (ALEventListItem *) evtq->freeList.next;
    linkOut(&item->node);
    item->evt = *evt;
    item->delta = delta;
    itemInsert(evtq, item);
    MachineSoundUnlock();
}

/* takes an item out before its time: the one after it waits for both */
void alEvtqRemove(ALEventQueue *evtq, ALEventListItem *item) {
    if (item->node.next != NULL) {
        ((ALEventListItem *) item->node.next)->delta += item->delta;
    }
    linkOut(&item->node);
    linkAfter(&item->node, &evtq->freeList);
}

/* The library's: takes the next event
   entry: the queue, where the event goes; exit: the microseconds until it is due. An empty queue gives
   AL_NO_EVT */
s32 alEvtqNextEvent(ALEventQueue *evtq, ALEvent *evt) {
    ALEventListItem *item;
    s32 delta;

    MachineSoundLock();
    item = (ALEventListItem *) evtq->allocList.next;
    if (item != NULL) {
        *evt = item->evt;
        delta = item->delta;
        linkOut(&item->node);
        linkAfter(&item->node, &evtq->freeList);
    } else {
        evt->type = AL_NO_EVT;
        delta = 0;
    }
    MachineSoundUnlock();
    return delta;
}

/* The library's: takes all events of a kind out */
void alEvtqFlushType(ALEventQueue *evtq, s32 type) {
    ALLink *node;
    ALLink *next;

    MachineSoundLock();
    for (node = evtq->allocList.next; node != NULL; node = next) {
        next = node->next;
        if (((ALEventListItem *) node)->evt.type == type) {
            alEvtqRemove(evtq, (ALEventListItem *) node);
        }
    }
    MachineSoundUnlock();
}

/* The ends of notes wait in microseconds, but are meant in ticks: when the tempo changes from one length
   of a tick to another each is taken out and put back at its time by the new one */
void alEvtqRescale(ALEventQueue *evtq, s32 type, s32 oldTick, s32 newTick) {
    ALLink *node;
    ALLink *next;
    ALEventListItem *item;
    ALLink taken;
    ALLink *last;
    s32 time;

    MachineSoundLock();
    taken.next = NULL;
    taken.prev = NULL;
    last = &taken;
    time = 0;
    for (node = evtq->allocList.next; node != NULL; node = next) {
        next = node->next;
        item = (ALEventListItem *) node;
        time += item->delta;
        if (item->evt.type == type) {
            if (next != NULL) {
                time -= item->delta;
                ((ALEventListItem *) next)->delta += item->delta;
                item->delta += time;
            } else {
                item->delta = time;
            }
            linkOut(node);
            linkAfter(node, last);
            last = node;
        }
    }
    for (node = taken.next; node != NULL; node = next) {
        next = node->next;
        item = (ALEventListItem *) node;
        item->delta = newTick * (s32) ((u32) item->delta / (u32) oldTick);
        itemInsert(evtq, item);
    }
    MachineSoundUnlock();
}
