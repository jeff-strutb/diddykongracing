/* listener.cpp: tells events to all who wait for that kind, or asks the first of them. */
#include "ds.h"
#include "listener.h"

extern "C" {

extern u8 vtListener[];

Listener *listenersFind(ListenerTable *self, s64 key);
Listener *listenersFindNext(ListenerTable *self);
BOOL listenersHas(ListenerTable *self, Listener *listener);
void listenersPush(ListenerTable *self, Listener *listener);
void listenersTake(ListenerTable *self, Listener *listener);
void listenerBucketPush(ListenerBucket *self, Listener *listener);
BOOL listenerBucketHas(ListenerBucket *self, Listener *listener);
void listenerBucketTake(ListenerBucket *self, Listener *listener);
void eventFilterSet(EventFilter *self, s32 kind, s32 a, s32 b);
BOOL eventFilterMatches(EventFilter *self, EventFilter *event);

/* @implements main:02017ED0 ds listenersAsk
   the answer of the first who wants it, else 0 */
s32 listenersAsk(ListenerTable *self, EventFilter *event)
{
    self->asked = listenersFind(self, event->kind);
    self->event = event;
    while (self->asked != NULL) {
        if (eventFilterMatches(&self->asked->filter, event))
            return self->asked->answer(event);
        self->asked = listenersFindNext(self);
    }
    return 0;
}

/* @implements main:02017F20 ds listenersTell */
void listenersTell(ListenerTable *self, EventFilter *event)
{
    Listener *listener = listenersFind(self, event->kind);

    while (listener != NULL) {
        if (eventFilterMatches(&listener->filter, event))
            listener->hear(event);
        listener = listenersFindNext(self);
    }
}

/* @implements main:02017F54 ds listenersAdd */
void listenersAdd(ListenerTable *self, Listener *listener)
{
    listener->key = listener->filter.kind;
    if (!listenersHas(self, listener))
        listenersPush(self, listener);
}

/* @implements main:02017F74 ds listenersRemove */
void listenersRemove(ListenerTable *self, Listener *listener)
{
    if (listenersHas(self, listener))
        listenersTake(self, listener);
}

/* @implements main:02017F8C ds listenersPush */
void listenersPush(ListenerTable *self, Listener *listener)
{
    listenerBucketPush(&self->buckets[self->hash(listener->key)], listener);
}

/* @implements main:02017FAC ds listenersHas */
BOOL listenersHas(ListenerTable *self, Listener *listener)
{
    if (listener->key == -2)
        return FALSE;
    return listenerBucketHas(&self->buckets[self->hash(listener->key)], listener);
}

/* @implements main:02017FE0 ds listenersTake */
void listenersTake(ListenerTable *self, Listener *listener)
{
    listenerBucketTake(&self->buckets[self->hash(listener->key)], listener);
}

/* @implements main:02018000 ds listenersFind */
Listener *listenersFind(ListenerTable *self, s64 key)
{
    self->found = self->buckets[self->hash(key)].first;
    self->key = key;
    while (self->found != NULL) {
        if (self->found->key == key)
            return self->found;
        self->found = self->found->next;
    }
    return NULL;
}

/* @implements main:02018048 ds listenersFindNext */
Listener *listenersFindNext(ListenerTable *self)
{
    if (self->found == NULL)
        return NULL;
    self->found = self->found->next;
    while (self->found != NULL) {
        if (self->key == self->found->key)
            return self->found;
        self->found = self->found->next;
    }
    return NULL;
}

/* @implements main:02018094 ds listenerBucketPush */
void listenerBucketPush(ListenerBucket *self, Listener *listener)
{
    if (self->first != NULL)
        listener->next = self->first;
    else
        self->last = listener;
    self->first = listener;
}

/* @implements main:020180A4 ds listenerBucketHas */
BOOL listenerBucketHas(ListenerBucket *self, Listener *listener)
{
    for (Listener *at = self->first; at != NULL; at = at->next) {
        if (at == listener)
            return TRUE;
    }
    return FALSE;
}

/* @implements main:020180BC ds listenerBucketTake */
void listenerBucketTake(ListenerBucket *self, Listener *listener)
{
    if (self->first == self->last) {
        self->first = NULL;
        self->last = NULL;
    } else if (self->first == listener) {
        self->first = listener->next;
    } else if (self->last == listener) {
        self->last = self->first;
        while (self->last->next != listener)
            self->last = self->last->next;
        self->last->next = NULL;
    } else {
        Listener *before = self->first;

        while (before->next != listener)
            before = before->next;
        before->next = listener->next;
    }
    listener->next = NULL;
}

/* @implements main:0201810C ds listenersHash */
s32 listenersHash(ListenerTable *self, s64 key)
{
    return (self->count - 1) & (u32) key;
}

/* @implements main:02018118 ds eventFilterInit */
EventFilter *eventFilterInit(EventFilter *self)
{
    eventFilterSet(self, 0, -1, -1);
    return self;
}

/* @implements main:0201812C ds eventFilterSet */
void eventFilterSet(EventFilter *self, s32 kind, s32 a, s32 b)
{
    self->a = a;
    self->b = b;
    self->kind = kind;
}

/* @implements main:02018134 ds eventFilterMatches */
BOOL eventFilterMatches(EventFilter *self, EventFilter *event)
{
    if (event->kind == self->kind) {
        if (event->a != -1 && self->a != -1 && event->a != self->a)
            return FALSE;
        if (event->b != -1 && self->b != -1 && event->b != self->b)
            return FALSE;
        return TRUE;
    }
    return FALSE;
}

/* @implements main:02018180 ds eventInit */
EventFilter *eventInit(EventFilter *self)
{
    eventFilterInit(self);
    eventFilterSet(self, 0, -1, -1);
    return self;
}

/* @implements main:02018198 ds eventInit2 */
EventFilter *eventInit2(EventFilter *self)
{
    eventFilterInit(self);
    eventFilterSet(self, 0, -1, -1);
    return self;
}

/* @implements main:020181B0 ds listenerInit */
Listener *listenerInit(Listener *self)
{
    eventFilterInit(&self->filter);
    self->next = NULL;
    self->key = -2;
    *(void **) self = vtListener;
    eventFilterSet(&self->filter, 0, -1, -1);
    return self;
}

/* @implements main:020181DC ds listenerAnswer */
void listenerAnswer(void)
{
}

/* @implements main:020181E0 ds listenerHear */
void listenerHear(void)
{
}

}
