/* drawOrder.cpp: the start of the two display lists that take turns, and the size of a list. */
#include "ds.h"
#include "nitro.h"

extern "C" {

typedef struct { u8 queue[0x530]; } FrameList;

extern struct {
    FrameList lists[2];                                         /* 0 */
    FrameList *list;                                            /* A60: the one being filled */
    u8 which;                                                   /* A64 */
    u8 ready;                                                    /* A65: the other one is closed */
    u8 rows;                                                    /* A66: into which of its two rows lists go */
    u8 padA67;
    s32 heap;                                                   /* A68: the memory that kept lists are taken from */
} gDrawLists;
extern struct {
    u8 frames[0x1E938];                                         /* 0: the lists of one frame alone */
    u8 states[110];                                             /* 1E938 */
    s16 last;                                                   /* 1E9A6 */
} gFrameLists;

void drawListsOpen(void);
void keptListFree(s16 index);

void keptListsSetHeap(s32 value);

/* @implements main:02018424 ds frameListsInit */
void frameListsInit(void)
{
    gDrawLists.which = 0;
    gDrawLists.list = &gDrawLists.lists[gDrawLists.which];
    gDrawLists.ready = 0;
    drawListsOpen();
    gDrawLists.which ^= 1;
    gDrawLists.list = &gDrawLists.lists[gDrawLists.which];
    drawListsOpen();
    gFrameLists.last = -1;
    for (s32 i = 0; i < 110; i++) {
        gFrameLists.states[i] = 2;
        keptListFree(i);
    }
    keptListsSetHeap(0);
}

/* @implements main:020184A4 ds keptListsSetHeap */
void keptListsSetHeap(s32 value)
{
    gDrawLists.heap = value;
}

/* @implements main:020184B0 ds frameListsReset */
void frameListsReset(void)
{
    for (s32 i = 0; i < 110; i++) {
        gFrameLists.states[i] = 2;
        keptListFree(i);
    }
    OS_WaitVBlankIntr();
    OS_WaitVBlankIntr();
}

/* @implements main:020184E0 ds displayListBytes
   packed: four commands to a word, and some room to spare */
s32 displayListBytes(s32 commands, s32 params, BOOL packed)
{
    if (packed)
        return ((((commands + 3) >> 2) + params) << 2) + 0x20;
    return (commands + params) << 2;
}

}
