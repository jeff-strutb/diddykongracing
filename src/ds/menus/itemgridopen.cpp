/* itemgridopen.cpp: the first half of the grid of saved things: how it is made from its owner's settings, the pages and
   tabs that slide in and out, and the buttons. itemgrid.cpp has the other half. */
#include "ds.h"
#include "nitro.h"
#include "itemgrid.h"

#pragma optimize_for_size on

#define SPRITE_HIDDEN 0x40
#define LAST_TURN_FRAME 7

typedef struct { u16 title; u8 flags, most; } GridTabSetup;

typedef struct {
    s32 x, right, y, bottom;                    /* 00: the edges */
    s32 kind;                                   /* 10 */
    const GridTabSetup *tabs;                   /* 14 */
    Sprite *(*makePicture)(void *owner, void *data, s32 size, void *(*make)(void *owner)); /* 18 */
    Sprite *(*makeEmpty)(void *owner);          /* 1C */
    s32 spare;                                  /* 20: kept, but never read */
    s32 (*getChosen)(void *owner);              /* 24 */
    void (*choose)(void *owner, s32 id, s32 marked); /* 28 */
    s32 (*getTab)(void *owner, u16 id);         /* 2C */
    void *owner;                                /* 30 */
    u16 rows, columns;                          /* 34 */
    u16 cellWidth, cellHeight;                  /* 38 */
    u16 page, tab;                              /* 3C: the ones to show first */
    u16 tabCount;                               /* 40 */
    u16 cursorGap;                              /* 42 */
    u8 open;                                    /* 44: it comes in at once */
} ItemGridSetup;

extern "C" {
extern const void *const vtItemGrid[];

s32 divideS32(s32 a, s32 b);
void spriteClearFlags(Sprite *self, s32 flags);
void itemGridClearPage(ItemGrid *self);
void itemGridShowPage(ItemGrid *self, s32 page);
void itemGridDraw(ItemGrid *self);
s32 itemGridTurn(ItemGrid *self, u32 arrow);
void itemGridFreeTabs(ItemGrid *self);
s32 itemGridTouch(ItemGrid *self, s32 x, s32 y);

KeyListener *keyListenerInit(KeyListener *self);
void itemGridSetup(ItemGrid *self, const ItemGridSetup *setup);
s32 itemGridUseButtons(ItemGrid *self);

static inline s32 gridGap(s32 room, s32 cell, s32 count) {
    return divideS32(room - cell * count, count - 1);
}

static inline GridCell *gridCellAt(ItemGrid *self, s32 column, s32 row) {
    s32 i = column + row * self->columns;
    return &self->cells[i];
}

/* @implements main:0204910C ds itemGridInitEmpty
   a grid that is set up later with itemGridSetup */
ItemGrid *itemGridInitEmpty(ItemGrid *self)
{
    *(const void **) self = vtItemGrid;
    keyListenerInit(&self->keys);
    KeyRepeat *repeat = self->repeats;
    do {
        keyRepeatInit(repeat);
        repeat++;
    } while (repeat < self->repeats + 4);
    self->chosenSprite = NULL;
    self->pageText = NULL;
    self->title = NULL;
    self->plate = NULL;
    self->arrows[0] = NULL;
    self->arrows[1] = NULL;
    self->arrows[2] = NULL;
    self->arrows[3] = NULL;
    self->mark = NULL;
    self->cursor = NULL;
    self->markedIds = NULL;
    self->markedCount = 0;
    self->makePicture = NULL;
    self->makeEmpty = NULL;
    self->spare124 = 0;
    self->getChosen = NULL;
    self->choose = NULL;
    self->getTab = NULL;
    self->kind = 0;
    self->tabCount = 0;
    self->tabs = NULL;
    self->cells = NULL;
    self->selected = -1;
    self->cursorColumn = 0;
    self->cursorRow = 0;
    self->cursorGap = 0;
    self->closing = FALSE;
    self->tab = 0;
    self->page = 0;
    self->after = 0;
    self->state = 0;
    self->next = 0;
    self->moving = FALSE;
    return self;
}

/* @implements main:020491D8 ds keyListenerInit */
KeyListener *keyListenerInit(KeyListener *self)
{
    self->prev = NULL;
    self->next = NULL;
    self->pressed = 0;
    self->held = 0;
    self->mask = KEYS_ALL;
    return self;
}

/* @implements main:020491EC ds itemGridInit */
ItemGrid *itemGridInit(ItemGrid *self, const ItemGridSetup *setup)
{
    *(const void **) self = vtItemGrid;
    keyListenerInit(&self->keys);
    KeyRepeat *repeat = self->repeats;
    do {
        keyRepeatInit(repeat);
        repeat++;
    } while (repeat < self->repeats + 4);
    itemGridSetup(self, setup);
    return self;
}

/* @implements main:02049220 ds itemGridDestroy */
ItemGrid *itemGridDestroy(ItemGrid *self)
{
    *(const void **) self = vtItemGrid;
    padRemoveUser(&gPad, &self->keys);
    for (s32 i = 0; i < 4; i++) {
        if (self->arrows[i])
            self->arrows[i]->destroy();
    }
    SPRITE_DROP(self->cursor);
    SPRITE_DROP(self->mark);
    SPRITE_DROP(self->plate);
    itemGridClearPage(self);
    arrayFree(self->cells);
    itemGridFreeTabs(self);
    arrayFree(self->tabs);
    if (self->markedIds) {
        heapFree(self->markedIds);
        self->markedIds = NULL;
    }
    return self;
}

/* @implements main:020492BC ds itemGridSetup
   takes over the owner's settings, spreads the cells over the room between the edges and makes the sprites */
void itemGridSetup(ItemGrid *self, const ItemGridSetup *setup)
{
    padAddUser(&gPad, &self->keys, 7);
    self->rows = setup->rows;
    self->columns = setup->columns;
    self->cellWidth = setup->cellWidth;
    self->cellHeight = setup->cellHeight;
    self->x = setup->x;
    self->right = setup->right;
    self->y = setup->y;
    self->bottom = setup->bottom;
    self->scaleX = FX_MulFunc(self->cellWidth << 12, 0x40);
    self->scaleY = FX_MulFunc(self->cellHeight << 12, 0x40);

    s32 width = 0x100 - (self->x + self->right);
    s32 height = 0xC0 - (self->y + self->bottom);
    if (self->columns > 1)
        self->gapX = gridGap(width, self->cellWidth, self->columns);
    else
        self->gapX = width >> 1;
    if (self->rows > 1)
        self->gapY = gridGap(height, self->cellHeight, self->rows);
    else
        self->gapY = height >> 1;

    self->chosenSprite = NULL;
    self->pageText = NULL;
    self->title = NULL;
    self->plate = spriteListAddAt(gSprites, 0x10F7, 0x10F5, -0x30, -0x30, 1);
    self->arrows[GRID_ARROW_BACK] = spriteListAddAt(gSprites, 0x1226, 0x11F5, 13, self->y + (height >> 1) + 2, 1);
    self->arrows[GRID_ARROW_ON] = spriteListAddAt(gSprites, 0x144B, 0x11F5, 243, self->y + (height >> 1) + 2, 1);
    self->arrows[GRID_ARROW_TAB_BACK] = spriteListAddAt(gSprites, 0x144C, 0x11F5, 128, 32, 1);
    self->arrows[GRID_ARROW_TAB_ON] = spriteListAddAt(gSprites, 0x144D, 0x11F5, 128, 179, 1);
    spriteSetSize(self->arrows[GRID_ARROW_BACK], 0xC00, 0xC00, 0);
    spriteSetSize(self->arrows[GRID_ARROW_ON], 0xC00, 0xC00, 0);
    spriteSetSize(self->arrows[GRID_ARROW_TAB_BACK], 0xC00, 0xC00, 0);
    spriteSetSize(self->arrows[GRID_ARROW_TAB_ON], 0xC00, 0xC00, 0);
    spriteSetFlags(self->arrows[GRID_ARROW_BACK], SPRITE_HIDDEN);
    spriteSetFlags(self->arrows[GRID_ARROW_ON], SPRITE_HIDDEN);
    spriteSetFlags(self->arrows[GRID_ARROW_TAB_BACK], SPRITE_HIDDEN);
    spriteSetFlags(self->arrows[GRID_ARROW_TAB_ON], SPRITE_HIDDEN);
    self->mark = spriteListAddAt(gSprites, 0x886, 0x887, -0x20, -0x20, 1);
    self->cursor = spriteListAddAt(gSprites, 0x786, 0x788, -0x20, -0x20, 1);

    self->markedIds = NULL;
    self->markedCount = 0;
    self->owner = setup->owner;
    self->makePicture = setup->makePicture;
    self->makeEmpty = setup->makeEmpty;
    self->spare124 = setup->spare;
    self->getChosen = setup->getChosen;
    self->choose = setup->choose;
    self->getTab = setup->getTab;
    self->kind = setup->kind;
    self->tabCount = setup->tabCount;
    self->tabs = (GridTab *) arrayNew(self->tabCount * sizeof(GridTab));
    for (s32 i = 0; i < self->tabCount; i++) {
        self->tabs[i].ids = NULL;
        self->tabs[i].count = 0;
        self->tabs[i].title = setup->tabs[i].title;
        self->tabs[i].flags = setup->tabs[i].flags;
        self->tabs[i].most = 0;
        if (self->tabs[i].flags & GRID_TAB_FIXED_SIZE)
            self->tabs[i].most = setup->tabs[i].most;
    }
    self->load();

    s32 count = self->rows * self->columns;
    u32 size = count * sizeof(GridCell);
    self->cells = (GridCell *) arrayNew(size);
    MI_CpuFill8(self->cells, 0, size);
    for (s32 i = 0; i < count; i++) {
        self->cells[i].id = -1;
        self->cells[i].marked = FALSE;
    }

    self->selected = -1;
    self->cursorColumn = 0;
    self->cursorRow = 0;
    self->cursorGap = setup->cursorGap;
    self->closing = FALSE;
    self->tab = setup->tab;
    self->page = setup->page;
    self->after = 0;
    if (setup->open) {
        self->state = GRID_READY;
        self->next = GRID_ON_IN;
        self->moving = TRUE;
    } else {
        self->state = GRID_CLOSED;
        self->next = GRID_CLOSED;
        self->moving = FALSE;
    }
}

/* @implements main:02049698 ds itemGridUpdate
   one frame: a new state, then the work of the state. TRUE unless a thing was chosen. */
s32 itemGridUpdate(ItemGrid *self, s32 x, s32 y)
{
    s32 chosen;

    padReadUser(&gPad, &self->keys);
    chosen = FALSE;
    if (self->next != self->state) {
        switch (self->next) {
        case GRID_BACK_IN:
        case GRID_ON_IN:
        case GRID_TAB_BACK_IN:
        case GRID_TAB_ON_IN:
            itemGridShowPage(self, self->page);
            if (self->next == GRID_ON_IN || self->next == GRID_BACK_IN) {
                /* the page may be shorter: the cursor goes left to the last cell in use */
                if (!gridCellAt(self, self->cursorColumn, self->cursorRow)->sprite) {
                    s32 i;
                    s32 found = -1;
                    for (i = self->cursorColumn; i >= 0; i--) {
                        if (gridCellAt(self, i, self->cursorRow)->sprite) {
                            found = i;
                            break;
                        }
                    }
                    if (found == -1) {
                        self->cursorColumn = 0;
                        self->cursorRow = 0;
                    } else {
                        self->cursorColumn = found;
                    }
                }
            } else if (self->next == GRID_TAB_ON_IN) {
                if (!gridCellAt(self, self->cursorColumn, self->cursorRow)->sprite) {
                    s32 i;
                    s32 found = -1;
                    for (i = self->cursorRow; i >= 0; i--) {
                        if (gridCellAt(self, self->cursorColumn, i)->sprite) {
                            found = i;
                            break;
                        }
                    }
                    if (found == -1) {
                        self->cursorColumn = 0;
                        self->cursorRow = 0;
                    } else {
                        self->cursorRow = found;
                    }
                }
            }
            break;
        case GRID_CLOSED:
            itemGridClearPage(self);
            break;
        case 0:
        case GRID_READY:
        case GRID_BACK_OUT:
        case GRID_ON_OUT:
        case GRID_TAB_BACK_OUT:
            break;
        }
        self->state = self->next;
    }

    switch (self->state) {
    case 0:
    case GRID_CLOSED:
        break;
    case GRID_READY:
        if (self->pageText)
            spriteClearFlags(self->pageText, SPRITE_HIDDEN);
        spriteClearFlags(self->arrows[GRID_ARROW_TAB_BACK], SPRITE_HIDDEN);
        spriteClearFlags(self->arrows[GRID_ARROW_TAB_ON], SPRITE_HIDDEN);
        spriteClearFlags(self->arrows[GRID_ARROW_BACK], SPRITE_HIDDEN);
        spriteClearFlags(self->arrows[GRID_ARROW_ON], SPRITE_HIDDEN);
        if (self->getLastTab() == -1)
            spriteSetFlags(self->arrows[GRID_ARROW_TAB_BACK], SPRITE_HIDDEN);
        if (self->getNextTab() == -1)
            spriteSetFlags(self->arrows[GRID_ARROW_TAB_ON], SPRITE_HIDDEN);
        if (self->tabs[self->tab].pages == 1) {
            spriteSetFlags(self->arrows[GRID_ARROW_BACK], SPRITE_HIDDEN);
            spriteSetFlags(self->arrows[GRID_ARROW_ON], SPRITE_HIDDEN);
        }
        if (!self->closing)
            chosen = itemGridUseButtons(self) || itemGridTouch(self, x, y);
        break;
    case GRID_BACK_IN:
    case GRID_BACK_OUT:
    case GRID_ON_IN:
    case GRID_ON_OUT: {
        spriteSetFlags(self->arrows[GRID_ARROW_BACK], SPRITE_HIDDEN);
        spriteSetFlags(self->arrows[GRID_ARROW_ON], SPRITE_HIDDEN);
        spriteSetFlags(self->arrows[GRID_ARROW_TAB_BACK], SPRITE_HIDDEN);
        spriteSetFlags(self->arrows[GRID_ARROW_TAB_ON], SPRITE_HIDDEN);
        self->slide = 0;
        switch (self->state) {
        case 0:
        case 1:
        case 2:
            break;
        case GRID_BACK_IN:
            self->slide = 0xFC - self->slideFrame * 0x24;
            break;
        case GRID_BACK_OUT:
            self->slide -= self->slideFrame * 0x24;
            break;
        case GRID_ON_IN:
            self->slide = self->slideFrame * 0x24 - 0xFC;
            break;
        case GRID_ON_OUT:
            self->slide = self->slideFrame * 0x24;
            break;
        }
        s32 count = self->rows * self->columns;
        for (s32 i = 0; i < count; i++) {
            if (self->cells[i].sprite)
                self->cells[i].sprite->moveTo((self->slide + self->cells[i].x) << 12, self->cells[i].y << 12);
        }
        if (self->chosenSprite)
            self->chosenSprite->moveTo((self->chosenX + self->slide) << 12, self->chosenY << 12);
        if (self->pageText)
            spriteSetFlags(self->pageText, SPRITE_HIDDEN);
        if (self->title && self->moving)
            self->title->moveTo((self->slide + 10) << 12, 10 << 12);
        self->slideFrame++;
        if (self->slideFrame > LAST_TURN_FRAME) {
            self->slideFrame = 0;
            self->slide = 0;
            if (self->closing == TRUE) {
                self->next = GRID_CLOSED;
            } else {
                switch (self->state) {
                case 0:
                case 1:
                case 2:
                    break;
                case GRID_BACK_IN:
                case GRID_ON_IN:
                    self->next = GRID_READY;
                    break;
                case GRID_BACK_OUT:
                case GRID_ON_OUT:
                    self->next = self->after;
                    break;
                }
                self->after = 0;
                self->moving = FALSE;
            }
        }
        break;
    }
    case GRID_TAB_BACK_IN:
    case GRID_TAB_BACK_OUT:
    case GRID_TAB_ON_IN:
    case GRID_TAB_ON_OUT: {
        spriteSetFlags(self->arrows[GRID_ARROW_BACK], SPRITE_HIDDEN);
        spriteSetFlags(self->arrows[GRID_ARROW_ON], SPRITE_HIDDEN);
        spriteSetFlags(self->arrows[GRID_ARROW_TAB_BACK], SPRITE_HIDDEN);
        spriteSetFlags(self->arrows[GRID_ARROW_TAB_ON], SPRITE_HIDDEN);
        self->slide = 0;
        switch (self->state) {
        case GRID_TAB_BACK_IN:
            self->slide = 0xBD - self->slideFrame * 0x1B;
            break;
        case GRID_TAB_BACK_OUT:
            self->slide -= self->slideFrame * 0x1B;
            break;
        case GRID_TAB_ON_IN:
            self->slide = self->slideFrame * 0x1B - 0xBD;
            break;
        case GRID_TAB_ON_OUT:
            self->slide = self->slideFrame * 0x1B;
            break;
        }
        s32 count = self->rows * self->columns;
        for (s32 i = 0; i < count; i++) {
            if (self->cells[i].sprite)
                self->cells[i].sprite->moveTo(self->cells[i].x << 12, (self->slide + self->cells[i].y) << 12);
        }
        if (self->chosenSprite)
            self->chosenSprite->moveTo(self->chosenX << 12, (self->chosenY + self->slide) << 12);
        if (self->pageText)
            spriteSetFlags(self->pageText, SPRITE_HIDDEN);
        if (self->title)
            self->title->moveTo(10 << 12, (self->slide + 10) << 12);
        self->slideFrame++;
        if (self->slideFrame > LAST_TURN_FRAME) {
            self->slideFrame = 0;
            self->slide = 0;
            if (self->closing == TRUE) {
                self->next = GRID_CLOSED;
            } else {
                switch (self->state) {
                case GRID_TAB_BACK_IN:
                case GRID_TAB_ON_IN:
                    self->next = GRID_READY;
                    break;
                case GRID_TAB_BACK_OUT:
                case GRID_TAB_ON_OUT:
                    self->next = self->after;
                    break;
                }
                self->after = 0;
            }
        }
        break;
    }
    }
    itemGridDraw(self);
    return chosen ? FALSE : TRUE;
}

/* @implements main:02049C20 ds itemGridUseButtons
   L and R turn the page, the cross moves the cursor and turns over the edge, A chooses: TRUE */
s32 itemGridUseButtons(ItemGrid *self)
{
    s32 chosen = FALSE;
    s32 left = keyRepeatUpdate(&self->repeats[0], self->keys.held & KEY_LEFT ? 1 : 0, 2);
    s32 right = keyRepeatUpdate(&self->repeats[1], self->keys.held & KEY_RIGHT ? 1 : 0, 2);
    s32 up = keyRepeatUpdate(&self->repeats[2], self->keys.held & KEY_UP ? 1 : 0, 2);
    s32 down = keyRepeatUpdate(&self->repeats[3], self->keys.held & KEY_DOWN ? 1 : 0, 2);

    if (self->keys.pressed & 0x200) {
        itemGridTurn(self, GRID_ARROW_BACK);
    } else if (self->keys.pressed & 0x100) {
        itemGridTurn(self, GRID_ARROW_ON);
    } else if (left) {
        if (self->cursorColumn == 0) {
            if (itemGridTurn(self, GRID_ARROW_BACK))
                self->cursorColumn = self->columns - 1;
        } else if (self->cells[self->cursorColumn - 1 + self->cursorRow * self->columns].sprite) {
            soundMenuMove();
            self->cursorColumn--;
        }
    } else if (right) {
        if (self->cursorColumn == self->columns - 1) {
            if (itemGridTurn(self, GRID_ARROW_ON))
                self->cursorColumn = 0;
        } else if (self->cells[self->cursorColumn + 1 + self->cursorRow * self->columns].sprite) {
            soundMenuMove();
            self->cursorColumn++;
        }
    } else if (up) {
        if (self->cursorRow == 0) {
            if (itemGridTurn(self, GRID_ARROW_TAB_BACK)) {
                self->cursorColumn = 0;
                self->cursorRow = 0;
            }
        } else if (self->cells[self->cursorColumn + (self->cursorRow - 1) * self->columns].sprite) {
            soundMenuMove();
            self->cursorRow--;
        }
    } else if (down) {
        if (self->cursorRow == self->rows - 1) {
            if (itemGridTurn(self, GRID_ARROW_TAB_ON)) {
                self->cursorColumn = 0;
                self->cursorRow = 0;
            }
        } else if (self->cells[self->cursorColumn + (self->cursorRow + 1) * self->columns].sprite) {
            soundMenuMove();
            self->cursorRow++;
        }
    } else if (self->keys.pressed & KEY_A) {
        s32 i = self->cursorColumn + self->cursorRow * self->columns;
        self->selected = self->cells[i].id;
        self->choose(self->owner, self->selected, self->cells[i].marked);
        chosen = TRUE;
        soundMenuMove();
    }
    return chosen;
}

}
