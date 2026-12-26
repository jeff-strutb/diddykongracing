/* itemgrid.cpp: the second half of the grid of saved things: the touch on a cell, the pages and tabs, the drawing and
   the lists of what each tab shows. The things are read from the save by their number each time a page comes up. */
#include "ds.h"
#include "nitro.h"
#include "itemgrid.h"

#pragma optimize_for_size on

#define SPRITE_HIDDEN 0x40

typedef Sprite *(*GridPicture)(void *owner, void *data, s32 size);    /* the call here leaves out the last argument */
typedef struct { s32 x, y; } GridPlace;                 /* the first two words of a cell */
typedef struct { u8 pad0[8]; u16 id; } SavedHead;
typedef struct { s32 f0; SavedHead *head; u8 pad8[0x18]; } SavedEntry;
typedef struct { u8 pad0[8]; u32 count; SavedEntry *entries; } SavedList;

extern "C" {

void *saveDataGetFile(void *data);                        /* the block a thing's data lies in */
void saveDirFree(SavedList *list);
void *saveFileRead(s32 kind, s32 id, s32 *size);
void *arrayNewTagged(u32 size, s32 tag);                 /* new[] */
void textFromAscii(const char *text, u16 *to);
SavedList *savesGetDir(s32 kind);
s32 divideS32(s32 a, s32 b);

static inline s32 itemGridGetCount(ItemGrid *self) { return self->rows * self->columns; }
static inline s32 itemGridGetIndex(ItemGrid *self, s32 column, s32 row) { return column + row * self->columns; }

/* @implements main:02049E88 ds itemGridTouch
   true when the cell under the cursor was touched again: it is chosen; another cell only takes the cursor */
s32 itemGridTouch(ItemGrid *self, s32 x, s32 y)
{
    s32 chosen = FALSE;

    if (touchIsPressed()) {
        if (!(self->arrows[0]->flags & SPRITE_HIDDEN)
            && isNearMiddle(x, y, self->arrows[0]->x >> 12, self->arrows[0]->y >> 12, 12, 12)) {
            itemGridTurn(self, GRID_ARROW_BACK);
        } else if (!(self->arrows[1]->flags & SPRITE_HIDDEN)
                   && isNearMiddle(x, y, self->arrows[1]->x >> 12, self->arrows[1]->y >> 12, 12, 12)) {
            itemGridTurn(self, GRID_ARROW_ON);
        } else if (!(self->arrows[2]->flags & SPRITE_HIDDEN)
                   && isNearMiddle(x, y, self->arrows[2]->x >> 12, self->arrows[2]->y >> 12, 12, 12)) {
            itemGridTurn(self, GRID_ARROW_TAB_BACK);
        } else if (!(self->arrows[3]->flags & SPRITE_HIDDEN)
                   && isNearMiddle(x, y, self->arrows[3]->x >> 12, self->arrows[3]->y >> 12, 12, 12)) {
            itemGridTurn(self, GRID_ARROW_TAB_ON);
        } else {
            s32 halfHeight;
            s32 halfWidth = self->cellWidth >> 1;

            halfHeight = self->cellHeight >> 1;

            for (s32 row = 0; row < self->rows; row++) {
                for (s32 column = 0; column < self->columns; column++) {
                    if (isNearMiddle(x, y, halfWidth + (self->x + column * (self->cellWidth + self->gapX)),
                                      halfHeight + (self->y + row * (self->cellHeight + self->gapY)), halfWidth,
                                      halfHeight)) {
                        s32 i = itemGridGetIndex(self, column, row);
                        s32 cursor = itemGridGetIndex(self, self->cursorColumn, self->cursorRow);

                        if (self->cells[i].sprite == NULL) {
                            break;
                        }
                        if (cursor == i) {
                            self->selected = self->cells[i].id;
                            self->choose(self->owner, self->selected, self->cells[i].marked);
                            chosen = TRUE;
                        } else {
                            self->cursorRow = divideS32(i, self->columns);
                            self->cursorColumn = i - self->cursorRow * self->columns;
                        }
                        soundMenuMove();
                        break;
                    }
                }
            }
        }
    }
    return chosen;
}

/* @implements main:0204A068 ds itemGridPlaceCells
   and puts the frame round the thing in use */
void itemGridPlaceCells(ItemGrid *self)
{
    s32 i = 0;

    for (s32 row = 0; row < self->rows; row++) {
        for (s32 column = 0; column < self->columns; column++) {
            self->cells[i].x = self->x + column * (self->cellWidth + self->gapX);
            self->cells[i].y = self->y + row * (self->cellHeight + self->gapY);
            self->cells[i].x += self->cellWidth >> 1;
            self->cells[i].y += self->cellHeight >> 1;
            if (!self->noChoice) {
                s32 chosen = -1;

                if (self->getChosen != NULL) {
                    chosen = self->getChosen(self->owner);
                }
                if (chosen != -1 && chosen == self->cells[i].id) {
                    self->chosen = self->cells[i].id;
                    *(GridPlace *) &self->chosenX = *(GridPlace *) &self->cells[i].x;
                    self->chosenX -= (self->cellWidth >> 1) + 5;
                    self->chosenY -= (self->cellHeight >> 1) + 5;
                    if (self->chosenSprite != NULL) {
                        self->chosenSprite->moveTo(self->chosenX << 12, self->chosenY << 12);
                    } else {
                        self->chosenSprite = spriteListAddAt(gSprites, 0x10F1, 0x10F4, self->chosenX, self->chosenY, 1);
                    }
                }
            }
            i++;
        }
    }
    self->slideFrame = 0;
    self->slide = 0;
}

/* @implements main:0204A1F8 ds itemGridClearPage */
void itemGridClearPage(ItemGrid *self)
{
    SPRITE_DROP(self->chosenSprite)
    SPRITE_DROP(self->pageText)
    SPRITE_DROP(self->title)
    s32 count = self->rows * self->columns;
    for (s32 i = 0; i < count; i++) {
        SPRITE_DROP(self->cells[i].sprite)
    }
}

/* @implements main:0204A270 ds itemGridShowPage */
void itemGridShowPage(ItemGrid *self, s32 page)
{
    u16 pageWide[8];
    s32 size;
    char pageText[8];
    s32 count = self->rows * self->columns;
    s32 i;
    s32 entry;

    itemGridClearPage(self);
    for (s32 j = 0; j < count; j++) {
        self->cells[j].marked = FALSE;
    }
    i = 0;
    for (entry = page * count; entry < self->tabs[self->tab].count; entry++) {
        void *data;
        void *copy;

        if (i == count) {
            break;
        }
        self->cells[i].id = self->tabs[self->tab].ids[entry];
        data = saveFileRead(self->kind, self->cells[i].id, &size);
        copy = heapAlloc(size, 0x2E);
        MI_CpuCopy8(data, copy, size);
        heapFree(saveDataGetFile(data));
        self->cells[i].sprite = ((GridPicture) self->makePicture)(self->owner, copy, size);
        i++;
    }
    for (; i < count; i++) {
        if (self->tabs[self->tab].flags & GRID_TAB_SHOW_EMPTY) {
            self->cells[i].sprite = self->makeEmpty(self->owner);
        }
        self->cells[i].id = -1;
    }
    itemGridPlaceCells(self);
    if (self->tabs[self->tab].title != -1) {
        self->title = spriteListAddTextAt(gSprites, textGet(self->tabs[self->tab].title, 0), 2, 10, 10, 1);
        self->title->finish();
    }
    self->page = page;
    snprintf(pageText, 8, "%d/%d", self->page + 1, self->tabs[self->tab].pages);
    textFromAscii(pageText, pageWide);
    self->pageText = spriteListAddTextAt(gSprites, pageWide, 2, 0xF6 - textWidth(pageWide, 2), 0xAE, 1);
    self->pageText->finish();
    itemGridMarkCells(self);
}

/* @implements main:0204A43C ds itemGridDraw */
void itemGridDraw(ItemGrid *self)
{
    s32 y;
    s32 x;
    s32 count = self->rows * self->columns;
    s32 halfWidth = self->cellWidth >> 1;
    s32 halfHeight = self->cellHeight >> 1;

    for (s32 i = 0; i < count; i++) {
        if (self->cells[i].sprite != NULL) {
            spriteGetPlace(self->cells[i].sprite, &x, &y);
            if (self->cells[i].marked) {
                spriteDrawSizedAt(self->mark, x + halfWidth + 2, y + halfHeight + 2, FX_ONE, FX_ONE, 0, 0);
            }
            if (self->kind == 6) {
                spriteDrawSizedAt(self->plate, x + 1, y, self->scaleX, self->scaleY, 0, 0);
            } else {
                spriteDrawSizedAt(self->plate, x, y, self->scaleX, self->scaleY, 0, 0);
            }
        }
    }
    if (self->state == GRID_READY && self->next == GRID_READY) {
        Sprite *sprite = self->cells[self->cursorColumn + self->cursorRow * self->columns].sprite;

        if (sprite != NULL) {
            spriteGetPlace(sprite, &x, &y);
            itemGridDrawCursor(self, x, y);
        }
    }
    if (self->chosenSprite != NULL) {
        spriteListSetOrder(gSprites, self->chosenSprite, 0, 0);
    }
}

/* @implements main:0204A56C ds itemGridClose */
void itemGridClose(ItemGrid *self)
{
    self->next = GRID_BACK_OUT;
    self->after = GRID_CLOSED;
    self->closing = TRUE;
    self->moving = TRUE;
}

/* @implements main:0204A58C ds itemGridOpen */
void itemGridOpen(ItemGrid *self)
{
    self->next = GRID_ON_IN;
    self->closing = FALSE;
    self->selected = -1;
    self->moving = TRUE;
}

/* @implements main:0204A5AC ds itemGridSetMarked
   gives the things that get a mark; the list is copied */
void itemGridSetMarked(ItemGrid *self, const u16 *ids, u16 count)
{
    self->markedCount = count;
    if (self->markedIds != NULL) {
        heapFree(self->markedIds);
        self->markedIds = NULL;
    }
    if (self->markedCount != 0) {
        self->markedIds = (u16 *) heapAlloc(self->markedCount * sizeof(u16), 0x2E);
        MI_CpuCopy8(ids, self->markedIds, self->markedCount * sizeof(u16));
    }
    itemGridMarkCells(self);
}

/* @implements main:0204A600 ds itemGridMarkCells */
void itemGridMarkCells(ItemGrid *self)
{
    s32 count = self->rows * self->columns;

    if (self->tabs[self->tab].flags & GRID_TAB_ALL_MARKED) {
        for (s32 i = 0; i < count; i++) {
            self->cells[i].marked = TRUE;
        }
    } else {
        for (s32 i = 0; i < count; i++) {
            if (self->markedIds != NULL) {
                for (s32 j = 0; j < self->markedCount; j++) {
                    if (self->cells[j].id == self->markedIds[j]) {
                        self->cells[j].marked = TRUE;
                        break;
                    }
                }
            }
        }
    }
}

/* what is only read, so the object is const here; the compiler then reads each of them again */
static inline s32 itemGridGetSelected(const ItemGrid *self) { return self->selected; }
static inline const GridCell *itemGridGetCell(const ItemGrid *self, s32 i) { return &self->cells[i]; }

/* @implements main:0204A690 ds itemGridIsSelectedMarked */
s32 itemGridIsSelectedMarked(ItemGrid *self)
{
    if (self->selected != -1) {
        s32 count;

        if (self->tabs[self->tab].flags & GRID_TAB_ALL_MARKED) {
            return TRUE;
        }
        count = itemGridGetCount(self);
        for (s32 i = 0; i < count; i++) {
            if (itemGridGetSelected(self) == itemGridGetCell(self, i)->id) {
                return itemGridGetCell(self, i)->marked;
            }
        }
    }
    return FALSE;
}

/* @implements main:0204A6F4 ds itemGridGetTotal */
s32 itemGridGetTotal(ItemGrid *self)
{
    return self->total;
}

/* @implements main:0204A6FC ds itemGridGetTabCount */
s32 itemGridGetTabCount(ItemGrid *self, s32 tab)
{
    return self->tabs[tab].count;
}

/* @implements main:0204A70C ds itemGridIsClosed */
s32 itemGridIsClosed(ItemGrid *self)
{
    if (self->closing && self->state == GRID_CLOSED && self->next == GRID_CLOSED) {
        return TRUE;
    }
    return FALSE;
}

/* @implements main:0204A730 ds itemGridIsReady */
s32 itemGridIsReady(ItemGrid *self)
{
    if (self->state == GRID_READY) {
        return TRUE;
    }
    return FALSE;
}

/* @implements main:0204A740 ds itemGridDrawCursor
   four corners round the place */
void itemGridDrawCursor(ItemGrid *self, s32 x, s32 y)
{
    s32 gap = (self->cellWidth >> 1) + self->cursorGap;
    s32 top;
    s32 left;

    objPaletteRotate(self->cursor->palette, 1, 15, 1, 1);
    top = y - gap;
    left = x - gap;
    spriteDrawSizedAt(self->cursor, left, top, FX_ONE, FX_ONE, 0, 0);
    spriteDrawSizedAt(self->cursor, x + gap, top, -FX_ONE, FX_ONE, 0, 0);
    spriteDrawSizedAt(self->cursor, x + gap, y + gap + 1, -FX_ONE, -FX_ONE, 0, 0);
    spriteDrawSizedAt(self->cursor, left, y + gap + 1, FX_ONE, -FX_ONE, 0, 0);
}

/* @implements main:0204A7D8 ds itemGridTurn
   an arrow was pressed; false when there is no other page or tab that way */
s32 itemGridTurn(ItemGrid *self, u32 arrow)
{
    switch (arrow) {
    case GRID_ARROW_BACK: {
        u32 pages = self->tabs[self->tab].pages;

        if (pages > 1) {
            if (self->page > 0) {
                self->page--;
            } else {
                self->page = pages - 1;
            }
            self->next = GRID_BACK_OUT;
            self->after = GRID_BACK_IN;
            soundMenuMove();
            return TRUE;
        }
        break;
    }
    case GRID_ARROW_ON: {
        u32 pages = self->tabs[self->tab].pages;

        if (pages > 1) {
            if (self->page < (s32) (pages - 1)) {
                self->page++;
            } else {
                self->page = 0;
            }
            self->next = GRID_ON_OUT;
            self->after = GRID_ON_IN;
            soundMenuMove();
            return TRUE;
        }
        break;
    }
    case GRID_ARROW_TAB_BACK: {
        s32 tab = self->getLastTab();

        if (tab != -1) {
            self->tab = tab;
            self->page = 0;
            self->next = GRID_TAB_BACK_OUT;
            self->after = GRID_TAB_BACK_IN;
            soundMenuMove();
            return TRUE;
        }
        break;
    }
    case GRID_ARROW_TAB_ON: {
        s32 tab = self->getNextTab();

        if (tab != -1) {
            self->tab = tab;
            self->page = 0;
            self->next = GRID_TAB_ON_OUT;
            self->after = GRID_TAB_ON_IN;
            soundMenuMove();
            return TRUE;
        }
        break;
    }
    }
    return FALSE;
}

/* @implements main:0204A8EC ds itemGridLoad
   sorts the numbers of all things of the kind into the tabs */
void itemGridLoad(ItemGrid *self)
{
    SavedList *list;

    itemGridFreeTabs(self);
    list = savesGetDir(self->kind);
    for (s32 i = 0; i < list->count; i++) {
        s32 tab;
        u16 id = list->entries[i].head->id;

        tab = 0;
        if (self->getTab != NULL) {
            tab = self->getTab(self->owner, id);
        }
        if (tab >= 0) {
            self->tabs[tab].count++;
            self->total++;
        }
    }
    for (s32 i = 0; i < self->tabCount; i++) {
        if (self->tabs[i].count != 0) {
            self->tabs[i].ids = (u16 *) arrayNewTagged(self->tabs[i].count * sizeof(u16), 0x2E);
        }
        if (self->tabs[i].flags & GRID_TAB_FIXED_SIZE) {
            self->tabs[i].pages = divideS32(self->tabs[i].most, self->rows * self->columns);
        } else {
            self->tabs[i].pages =
                divideS32(self->tabs[i].count + (self->rows * self->columns - 1), self->rows * self->columns);
        }
        self->tabs[i].count = 0;
    }
    for (s32 i = 0; i < list->count; i++) {
        s32 tab;
        u16 id = list->entries[i].head->id;

        tab = 0;
        if (self->getTab != NULL) {
            tab = self->getTab(self->owner, id);
        }
        if (tab >= 0) {
            self->tabs[tab].ids[self->tabs[tab].count] = id;
            self->tabs[tab].count++;
        }
    }
    saveDirFree(list);
}

/* @implements main:0204AA28 ds itemGridReload */
void itemGridReload(ItemGrid *self)
{
    itemGridFreeTabs(self);
    self->load();
}

/* @implements main:0204AA3C ds itemGridFreeTabs */
void itemGridFreeTabs(ItemGrid *self)
{
    for (s32 i = 0; i < self->tabCount; i++) {
        self->tabs[i].count = 0;
        if (self->tabs[i].ids != NULL) {
            arrayFree(self->tabs[i].ids);
            self->tabs[i].ids = NULL;
        }
    }
    self->total = 0;
}

/* @implements main:0204AA88 ds itemGridNextTab
   -1 when the next one is empty */
s32 itemGridNextTab(ItemGrid *self)
{
    if (self->tab < self->tabCount - 1 && self->tabs[self->tab + 1].count != 0) {
        return self->tab + 1;
    }
    return -1;
}

/* @implements main:0204AAB4 ds itemGridLastTab */
s32 itemGridLastTab(ItemGrid *self)
{
    if (self->tab > 0 && self->tabs[self->tab - 1].count != 0) {
        return self->tab - 1;
    }
    return -1;
}

}
