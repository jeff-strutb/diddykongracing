/* listener.h: events and those who wait for them, in a table by the kind of event. */
#ifndef DS_LISTENER_H
#define DS_LISTENER_H
#include "ds.h"

/* An event, or which ones a listener wants. */
typedef struct EventFilter {
    s32 a, b;                       /* 0, 4: -1 any */
    s32 kind;                       /* 8 */
} EventFilter;

struct Listener {
    virtual s32 answer(EventFilter *event);
    virtual void hear(EventFilter *event);
    EventFilter filter;             /* 4 */
    Listener *next;                 /* 10: in its bucket */
    s64 key;                        /* 14: the kind; -2 in no table yet */
};

typedef struct ListenerBucket { Listener *first, *last; } ListenerBucket;
struct ListenerTable {
    virtual s32 hash(s64 key);
    ListenerBucket buckets[64];     /* 4 */
    s32 count;                      /* 204: of the buckets */
    Listener *found;                /* 208 */
    s64 key;                        /* 20C */
    Listener *asked;                /* 214 */
    EventFilter *event;             /* 218 */
};

extern "C" {
s32 listenersAsk(ListenerTable *self, EventFilter *event);
void listenersTell(ListenerTable *self, EventFilter *event);
}
#endif
