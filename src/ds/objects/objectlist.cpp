/* objectlist.cpp: the list of all objects of a level, in the order they are updated. While the list is updated no object
   leaves it: the dead are taken out in a second walk, and those made in between wait for the next frame.
   Behind it a table by key: chains of nodes, the chain found from the lowest bits of a 64-bit key. */
#include "ds.h"
#include "nitro.h"
#include "object.h"

extern "C" {

#define RACERS 8
#define FIRST_OWN_ID 0x10000000                 /* ids below come from the level's file */
#define CHAINS 64

typedef enum { KIND_NONE } ObjectKind;          /* the numbers objectMake knows */

static inline ObjectKind kindOf(Object *object) { return (ObjectKind) object->kind; }

typedef struct KeyNode {
    struct KeyNode *next;                       /* 0 */
    u64 key;                                    /* 4 */
} KeyNode;

typedef struct { KeyNode *head, *tail; } KeyChain;

struct KeyTable {
    virtual s32 hash(u64 key);                  /* +00 */
    KeyChain chains[CHAINS];                    /* 004 */
    s32 size;                                   /* 204 */
    KeyNode *cursor;                            /* 208 */
    u32 sought[2];                              /* 20C: the key looked for */
};                                              /* 214 bytes */

extern KeyTable gObjectKeys;
extern u32 gObjectNextId;
extern u8 vtKeyTable[];

extern s32 playersGetLocal(void);
extern void placedSetPos(Object *self, fx32 x, fx32 y, fx32 z);
extern void placedSetScale(Object *self, fx32 x, fx32 y, fx32 z);
extern void placedSetRot(Object *self, s32 x, s32 y, s32 z);
extern fx32 vecDistanceSquared(Vec *a, Vec *b);      /* how far apart */
extern Object *objectMake(s32 kind);         /* makes an object of that kind, nothing when there is no memory */

void objectListInsert(ObjectList *self, Object *object);
void objectListEmpty(ObjectList *self);
void objectListRemove(ObjectList *self, Object *object);
void objectListAddLast(ObjectList *self, Object *object);
void objectListAddBefore(ObjectList *self, Object *object, Object *before);
void objectListUnlink(ObjectList *self, Object *object);
void objectListUnlinkAll(ObjectList *self);
void objectListAddFirst(ObjectList *self, Object *object);
void keyTableClear(KeyTable *self);
void keyTableEmpty(KeyTable *self);
void keyChainAdd(KeyChain *self, KeyNode *node);
void keyChainEmpty(KeyChain *self);
KeyTable *keyTableDestroyBase(KeyTable *self);
KeyChain *keyChainInit(KeyChain *self);
KeyChain *keyChainDestroy(KeyChain *self);

static inline s32 objectGetKind(Object *self) { return self->kind; }

/* what a new object goes through; one made between two updates counts as old at once */
static inline void objectListEnter(ObjectList *self, Object *object, fx32 x, fx32 y, fx32 z) {
    placedSetPos(object, x, y, z);
    placedSetScale(object, FX_ONE, FX_ONE, FX_ONE);
    placedSetRot(object, 0, 0, 0);
    object->start();
    objectListInsert(self, object);
    if (!self->updating && !(object->flags & OBJECT_DEAD))
        object->flags &= ~OBJECT_JUST_MADE;
}

/* @implements main:0200ED20 ds objectListInit */
ObjectList *objectListInit(ObjectList *self) {
    self->head = NULL;
    self->tail = NULL;
    self->count = 0;
    self->updating = FALSE;
    return self;
}

/* @implements main:0200ED30 ds objectListDestroy */
ObjectList *objectListDestroy(ObjectList *self) {
    objectListEmpty(self);
    objectListUnlinkAll(self);
    return self;
}

/* @implements main:0200ED44 ds objectsClearKeys */
void objectsClearKeys(void) {
    keyTableClear(&gObjectKeys);
}

/* @implements main:0200ED54 ds objectNewId
   an id no other machine gives: the player stands in the upper bits */
u32 objectNewId(s32 player) {
    return (player + 1) << 28 | gObjectNextId++;
}

/* @implements main:0200ED68 ds objectListUpdate */
void objectListUpdate(ObjectList *self, Spawner *spawner) {
    self->updating = TRUE;
    for (Object *object = self->head; object; object = object->next) {
        if (!(object->flags & OBJECT_JUST_MADE))
            object->update();
    }
    Object *next;
    for (Object *object = self->head; object; object = next) {
        next = object->next;
        if (object->flags & OBJECT_DEAD) {
            if (spawner && object->id < FIRST_OWN_ID)
                spawnerForget(spawner, object);
            objectListRemove(self, object);
            if (object)
                object->free();
        } else {
            object->flags &= ~OBJECT_JUST_MADE;
        }
    }
    self->updating = FALSE;
}

/* @implements main:0200EDF4 ds objectListMake */
Object *objectListMake(ObjectList *self, s32 kind, s32 order, fx32 x, fx32 y, fx32 z, u32 id) {
    Object *object = objectMake(kind);
    if (object) {
        objectSetIdentity(object, kind, id, order);
        objectListEnter(self, object, x, y, z);
    }
    return object;
}

/* @implements main:0200EE70 ds objectListMakeFrom
   from a record of the level's file */
Object *objectListMakeFrom(ObjectList *self, Placement *place, u32 id) {
    Object *object = objectMake(place->kind);
    if (object) {
        objectSetPlacement(object, place, id, 4);
        objectListEnter(self, object, place->x, place->y, place->z);
    }
    return object;
}

/* @implements main:0200EEEC ds objectListMakeOwn
   with a new id of this machine */
Object *objectListMakeOwn(ObjectList *self, s32 kind, s32 order, fx32 x, fx32 y, fx32 z) {
    return objectListMake(self, kind, order, x, y, z, objectNewId(playersGetLocal()));
}

/* @implements main:0200EF1C ds objectListInsert
   behind all of the same order */
void objectListInsert(ObjectList *self, Object *object) {
    if (object->id < RACERS)
        self->byId[object->id] = object;
    Object *at;
    for (at = self->head; at; at = at->next) {
        if ((s32) at->order > (s32) object->order)
            break;
    }
    if (!at)
        objectListAddLast(self, object);
    else
        objectListAddBefore(self, object, at);
}

/* @implements main:0200EF58 ds objectListEmpty */
void objectListEmpty(ObjectList *self) {
    Object *object;
    while ((object = self->head) != NULL) {
        objectListRemove(self, object);
        if (object)
            object->free();
    }
}

/* @implements main:0200EF80 ds objectListRemove */
void objectListRemove(ObjectList *self, Object *object) {
    if (object->id < RACERS)
        self->byId[object->id] = NULL;
    objectListUnlink(self, object);
}

/* @implements main:0200EF98 ds objectListFindKind
   the first of a kind; objectListFindNext goes on from there */
Object *objectListFindKind(ObjectList *self, s32 kind) {
    self->sought = kind;
    for (self->cursor = self->head; self->cursor; self->cursor = self->cursor->next) {
        if (kind == self->cursor->kind)
            return self->cursor;
    }
    return NULL;
}

/* @implements main:0200EFB8 ds objectListFindId */
Object *objectListFindId(ObjectList *self, u32 id) {
    if (id < RACERS)
        return self->byId[id];
    for (self->cursor = self->head; self->cursor; self->cursor = self->cursor->next) {
        if (id == self->cursor->id)
            return self->cursor;
    }
    return NULL;
}

/* @implements main:0200EFE4 ds objectListFindNext */
Object *objectListFindNext(ObjectList *self) {
    if (!self->cursor)
        return NULL;
    for (self->cursor = self->cursor->next; self->cursor; self->cursor = self->cursor->next) {
        if (kindOf(self->cursor) == self->sought)
            return self->cursor;
    }
    return NULL;
}

/* @implements main:0200F010 ds objectListGetFirst */
Object *objectListGetFirst(ObjectList *self) {
    return self->head;
}

/* @implements main:0200F014 ds objectListFindNear
   the first of the kinds given that is not farther from an object than so much */
Object *objectListFindNear(ObjectList *self, s32 *kinds, u32 count, Object *from, fx32 range) {
    Object *object = self->head;
    while (object) {
        if (object == from) {
            object = object->next;
        } else {
            for (u32 i = 0; i < count; i++) {
                if (kinds[i] == objectGetKind(object) && vecDistanceSquared(&from->pos, &object->pos) <= range)
                    return object;
            }
            object = object->next;
        }
    }
    return NULL;
}

/* @implements main:0200F07C ds objectListAddLast */
void objectListAddLast(ObjectList *self, Object *object) {
    if (self->tail) {
        object->prev = self->tail;
        self->tail->next = object;
    } else {
        self->head = object;
    }
    self->tail = object;
    self->count++;
}

/* @implements main:0200F098 ds objectListAddBefore */
void objectListAddBefore(ObjectList *self, Object *object, Object *before) {
    if (!before) {
        objectListAddFirst(self, object);
        return;
    }
    Object *prev = before->prev;
    if (!prev) {
        objectListAddFirst(self, object);
        return;
    }
    prev->next = object;
    before->prev = object;
    object->prev = prev;
    object->next = before;
    self->count++;
}

/* @implements main:0200F0C4 ds objectListUnlink */
void objectListUnlink(ObjectList *self, Object *object) {
    if (self->head == self->tail) {
        self->head = NULL;
        self->tail = NULL;
    } else if (self->head == object) {
        Object *next = object->next;
        self->head = next;
        next->prev = NULL;
    } else if (self->tail == object) {
        Object *prev = object->prev;
        self->tail = prev;
        prev->next = NULL;
    } else {
        Object *prev = object->prev;
        Object *next = object->next;
        prev->next = next;
        next->prev = prev;
    }
    object->next = NULL;
    object->prev = NULL;
    self->count--;
}

/* @implements main:0200F108 ds objectListUnlinkAll */
void objectListUnlinkAll(ObjectList *self) {
    while (self->head)
        objectListUnlink(self, self->head);
}

/* @implements main:0200F120 ds keyTableClear */
void keyTableClear(KeyTable *self) {
    keyTableEmpty(self);
}

/* @implements main:0200F128 ds keyTableAdd */
void keyTableAdd(KeyTable *self, KeyNode *node) {
    keyChainAdd(&self->chains[self->hash(node->key)], node);
}

/* @implements main:0200F148 ds keyTableEmpty */
void keyTableEmpty(KeyTable *self) {
    for (s32 i = 0; i < self->size; i++)
        keyChainEmpty(&self->chains[i]);
}

/* @implements main:0200F170 ds keyTableFind */
KeyNode *keyTableFind(KeyTable *self, u64 key) {
    self->cursor = self->chains[self->hash(key)].head;
    self->sought[0] = (u32) key;
    self->sought[1] = (u32) (key >> 32);
    while (self->cursor) {
        if (self->cursor->key == key)
            return self->cursor;
        self->cursor = self->cursor->next;
    }
    return NULL;
}

/* @implements main:0200F1B8 ds keyChainAdd */
void keyChainAdd(KeyChain *self, KeyNode *node) {
    if (self->head)
        node->next = self->head;
    else
        self->tail = node;
    self->head = node;
}

/* @implements main:0200F1C8 ds keyChainRemove */
void keyChainRemove(KeyChain *self, KeyNode *node) {
    if (self->head == self->tail) {
        self->head = NULL;
        self->tail = NULL;
    } else if (self->head == node) {
        self->head = node->next;
    } else if (self->tail == node) {
        for (self->tail = self->head; self->tail->next != node; self->tail = self->tail->next)
            ;
        self->tail->next = NULL;
    } else {
        KeyNode *before;
        for (before = self->head; before->next != node; before = before->next)
            ;
        before->next = node->next;
    }
    node->next = NULL;
}

/* @implements main:0200F218 ds keyChainEmpty */
void keyChainEmpty(KeyChain *self) {
    while (self->head)
        keyChainRemove(self, self->head);
}

/* @implements main:0200F230 ds objectListAddFirst */
void objectListAddFirst(ObjectList *self, Object *object) {
    if (self->head) {
        object->next = self->head;
        self->head->prev = object;
    } else {
        self->tail = object;
    }
    self->head = object;
    self->count++;
}

/* @implements main:0200F24C ds keyTableHash
   the size is a power of two */
s32 keyTableHash(KeyTable *self, u64 key) {
    return (self->size - 1) & (u32) key;
}

/* @implements main:0200F258 ds keyTableDestroy */
KeyTable *keyTableDestroy(KeyTable *self) {
    keyTableDestroyBase(self);
    return self;
}

/* @implements main:0200F264 ds keyTableInit */
KeyTable *keyTableInit(KeyTable *self) {
    *(void **) self = vtKeyTable;
    __cxa_vec_ctor(self->chains, CHAINS, sizeof(KeyChain), (NitroCtor) keyChainInit, (NitroDtor) keyChainDestroy);
    self->size = CHAINS;
    return self;
}

/* @implements main:0200F298 ds keyTableDestroyBase */
KeyTable *keyTableDestroyBase(KeyTable *self) {
    __cxa_vec_cleanup(self->chains, CHAINS, sizeof(KeyChain), (NitroDtor) keyChainDestroy);
    return self;
}

/* @implements main:0200F2B0 ds keyChainInit */
KeyChain *keyChainInit(KeyChain *self) {
    self->head = NULL;
    self->tail = NULL;
    return self;
}

/* @implements main:0200F2B8 ds keyChainDestroy */
KeyChain *keyChainDestroy(KeyChain *self) {
    keyChainEmpty(self);
    return self;
}

}
