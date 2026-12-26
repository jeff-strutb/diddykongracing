/* itemgrid.h: the grid of things a player has saved (icons, billboards, sounds): pages of cells under tabs, turned with
   four arrows. Its owner gives it functions that make the pictures and say which cell is chosen. */
#ifndef DS_ITEMGRID_H
#define DS_ITEMGRID_H
#include "ds.h"
#include "menuparts.h"

typedef struct {
    s32 x, y;                                   /* 0: the middle, in dots */
    Sprite *sprite;                             /* 8 */
    s32 id;                                     /* C: number of the saved thing, -1 none */
    _Bool marked;                               /* 10 */
} GridCell;                                     /* 14 */

#define GRID_TAB_ALL_MARKED 1
#define GRID_TAB_SHOW_EMPTY 2
#define GRID_TAB_FIXED_SIZE 4                   /* as many pages as the most it can hold takes */

typedef struct {
    s16 title;                                  /* 0: text, -1 none */
    u16 *ids;                                   /* 4 */
    u8 count;                                   /* 8 */
    u8 most;                                    /* 9 */
    u8 pages;                                   /* A */
    u8 flags;                                   /* B */
} GridTab;                                      /* C */

enum { GRID_ARROW_BACK, GRID_ARROW_ON, GRID_ARROW_TAB_BACK, GRID_ARROW_TAB_ON };
/* A page goes out (even) and the next comes in (odd). */
enum {
    GRID_READY = 1, GRID_CLOSED = 2, GRID_BACK_IN = 3, GRID_BACK_OUT = 4, GRID_ON_IN = 5, GRID_ON_OUT = 6,
    GRID_TAB_BACK_IN = 7, GRID_TAB_BACK_OUT = 8, GRID_TAB_ON_IN = 9, GRID_TAB_ON_OUT = 10
};

struct ItemGrid {
    virtual s32 getNextTab();                   /* +00 */
    virtual s32 getLastTab();                   /* +04 */
    virtual void load();                        /* +08 */
    virtual s32 update(s32 x, s32 y);           /* +0C */
    KeyListener keys;                           /* 04 */
    u8 pad14[4];
    KeyRepeat repeats[4];                       /* 18 */
    Sprite *plate;                              /* 58: drawn on every cell in use */
    Sprite *arrows[4];                          /* 5C */
    Sprite *pageText;                           /* 6C */
    Sprite *mark;                               /* 70 */
    Sprite *cursor;                             /* 74: a corner, drawn four times */
    Sprite *title;                              /* 78 */
    s32 rows, columns;                          /* 7C */
    s32 gapX, gapY;                             /* 84 */
    s32 cellWidth, cellHeight;                  /* 8C */
    fx32 scaleX, scaleY;                        /* 94 */
    s32 x, right;                               /* 9C: the edges, the last two from the screen's */
    s32 y, bottom;                              /* A4 */
    GridCell *cells;                            /* AC */
    s32 chosenX, chosenY;                       /* B0 */
    Sprite *chosenSprite;                       /* B8 */
    s32 chosen;                                 /* BC: id of the thing in use */
    s32 fC0;
    s32 kind;                                   /* C4: which of the saved things, as the save has them */
    s32 total;                                  /* C8 */
    s32 state;                                  /* CC */
    s32 next;                                   /* D0: the state that follows */
    s32 after;                                  /* D4: and the one after that */
    _Bool closing;                              /* D8 */
    s32 cursorColumn, cursorRow;                /* DC */
    s32 selected;                               /* E4 */
    u16 cursorGap;                              /* E8 */
    u16 *markedIds;                             /* EC */
    u16 markedCount;                            /* F0 */
    _Bool noChoice;                             /* F2 */
    u8 padF3[9];
    s32 slideFrame;                             /* FC: of the turn, 0 to 7 */
    s32 slide;                                  /* 100: how far the page is out of its place */
    _Bool moving;                               /* 104 */
    s32 page;                                   /* 108 */
    s32 tab;                                    /* 10C */
    s32 tabCount;                               /* 110 */
    GridTab *tabs;                              /* 114 */
    void *owner;                                /* 118: the first argument of each function below */
    Sprite *(*makePicture)(void *owner, void *data, s32 size, void *(*make)(void *owner)); /* 11C */
    Sprite *(*makeEmpty)(void *owner);          /* 120 */
    s32 spare124;                               /* 124: the word 20 of the settings, never read */
    s32 (*getChosen)(void *owner);              /* 128 */
    void (*choose)(void *owner, s32 id, s32 marked); /* 12C */
    s32 (*getTab)(void *owner, u16 id);         /* 130: -1: it is not shown */
};

extern "C" {
s32 itemGridTouch(ItemGrid *self, s32 x, s32 y);
void itemGridPlaceCells(ItemGrid *self);
void itemGridClearPage(ItemGrid *self);
void itemGridShowPage(ItemGrid *self, s32 page);
void itemGridDraw(ItemGrid *self);
void itemGridClose(ItemGrid *self);
void itemGridOpen(ItemGrid *self);
void itemGridSetMarked(ItemGrid *self, const u16 *ids, u16 count);
void itemGridMarkCells(ItemGrid *self);
s32 itemGridIsSelectedMarked(ItemGrid *self);
s32 itemGridGetTotal(ItemGrid *self);
s32 itemGridGetTabCount(ItemGrid *self, s32 tab);
s32 itemGridIsClosed(ItemGrid *self);
s32 itemGridIsReady(ItemGrid *self);
void itemGridDrawCursor(ItemGrid *self, s32 x, s32 y);
s32 itemGridTurn(ItemGrid *self, u32 arrow);
void itemGridLoad(ItemGrid *self);
void itemGridReload(ItemGrid *self);
void itemGridFreeTabs(ItemGrid *self);
s32 itemGridNextTab(ItemGrid *self);
s32 itemGridLastTab(ItemGrid *self);
}

#endif
