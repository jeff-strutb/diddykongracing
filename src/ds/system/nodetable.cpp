/* nodetable.cpp: a table of 64 short lists in which things are found again by a number, and the two kinds of list that
   go with it: one chained forward only, the other both ways with a count. */
#include "ds.h"
#include "nitro.h"

#define NODE_LISTS 64

typedef struct TableNode {
    u8 pad00[0x10];
    struct TableNode *next;                     /* 10 */
} TableNode;
typedef struct { TableNode *first, *last; } NodeList;

typedef struct { void *vt; NodeList lists[NODE_LISTS]; u32 count; } NodeTable;          /* 208 */

typedef struct ChainNode {
    u8 pad00[4];
    struct ChainNode *prev, *next;              /* 04, 08 */
} ChainNode;
typedef struct { ChainNode *first, *last; s16 count; } NodeChain;

extern "C" {

extern u8 vtNodeTablePart[];

NodeList *nodeListMake(NodeList *self);
NodeList *nodeListUnmake(NodeList *self);
void nodeListEmpty(NodeList *self);
void nodeListTakeOut(NodeList *self, TableNode *node);
void nodeChainRemove(NodeChain *self, ChainNode *node);

/* @implements ov0:020E6E00 ds nodeTableMake */
NodeTable *nodeTableMake(NodeTable *self)
{
    self->vt = vtNodeTablePart;
    __cxa_vec_ctor(self->lists, NODE_LISTS, sizeof(NodeList), (void *(*)(void *)) nodeListMake, (void *(*)(void *)) nodeListUnmake);
    self->count = NODE_LISTS;
    return self;
}

/* @implements ov0:020E6E34 ds nodeTableUnmake */
NodeTable *nodeTableUnmake(NodeTable *self)
{
    __cxa_vec_cleanup(self->lists, NODE_LISTS, sizeof(NodeList), (void *(*)(void *)) nodeListUnmake);
    return self;
}

/* @implements ov0:020E6E4C ds nodeListMake */
NodeList *nodeListMake(NodeList *self)
{
    self->first = NULL;
    self->last = NULL;
    return self;
}

/* @implements ov0:020E6E54 ds nodeListUnmake */
NodeList *nodeListUnmake(NodeList *self)
{
    nodeListEmpty(self);
    return self;
}

/* @implements ov0:020E6E60 ds nodeListEmpty */
void nodeListEmpty(NodeList *self)
{
    while (self->first)
        nodeListTakeOut(self, self->first);
}

/* @implements ov0:020E6E78 ds nodeChainClear */
void nodeChainClear(NodeChain *self)
{
    while (self->first)
        nodeChainRemove(self, self->first);
}

/* @implements ov0:020E6E90 ds nodeTableHash
   the list a number belongs to */
u32 nodeTableHash(NodeTable *self, u32 key)
{
    return (self->count - 1) & key;
}

/* @implements ov0:020E6E9C ds nodeListTakeOut */
void nodeListTakeOut(NodeList *self, TableNode *node)
{
    if (self->first == self->last) {
        self->first = NULL;
        self->last = NULL;
    } else if (self->first == node) {
        self->first = node->next;
    } else if (self->last == node) {
        self->last = self->first;
        while (self->last->next != node)
            self->last = self->last->next;
        self->last->next = NULL;
    } else {
        TableNode *before = self->first;
        while (before->next != node)
            before = before->next;
        before->next = node->next;
    }
    node->next = NULL;
}

/* @implements ov0:020E6EEC ds nodeChainRemove */
void nodeChainRemove(NodeChain *self, ChainNode *node)
{
    if (self->first == self->last) {
        self->first = NULL;
        self->last = NULL;
    } else if (self->first == node) {
        self->first = node->next;
        self->first->prev = NULL;
    } else if (self->last == node) {
        self->last = node->prev;
        self->last->next = NULL;
    } else {
        ChainNode *prev = node->prev;
        ChainNode *next = node->next;
        prev->next = next;
        next->prev = prev;
    }
    node->next = NULL;
    node->prev = NULL;
    self->count--;
}

}
