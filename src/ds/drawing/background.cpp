/* background.cpp: the picture layers behind the 3D and in the menus. A picture is a map of blocks of 4 x 4 characters, larger
   than the hardware's own map; as it scrolls, only the row and the column that come into sight are worked out and written.
   There are three kinds: Bg with all its characters in the hardware, WideBg, whose characters are loaded one by one as they
   appear, and DrawnBg, whose map the game writes itself. */
#include "ds.h"
#include "nitro.h"
#include "background.h"

extern "C" {

typedef void (*BgLoader)(const void *src, u32 offset, u32 size);

extern u8 vtBg[];                        /* Bg */
extern u8 vtBgSetLoad[];                        /* WideBg */
extern u8 vtDrawnBg[];                        /* DrawnBg */

s32 vramAlloc(s32 heap, s32 size);
s32 vramAllocAligned(s32 heap, s32 size, s32 align);
void vramFree(s32 heap, s32 offset, s32 size);
void *heapAlloc(u32 size, u32 align);
void heapFree(void *p);
void heapNameNext(s32 tag);
void *objectNew(u32 size);
void objectFree(void *p);
BgDesc *backdropLayer(BgList *list, s32 layer);
void backdropLoad(s32 number, BgList *out);
void GX_LoadBG0Char(const void *src, u32 offset, u32 size);
void GX_LoadBG1Char(const void *src, u32 offset, u32 size);
void GX_LoadBG2Char(const void *src, u32 offset, u32 size);
void GX_LoadBG3Char(const void *src, u32 offset, u32 size);
void GXS_LoadBG0Char(const void *src, u32 offset, u32 size);
void GXS_LoadBG1Char(const void *src, u32 offset, u32 size);
void GXS_LoadBG2Char(const void *src, u32 offset, u32 size);
void GXS_LoadBG3Char(const void *src, u32 offset, u32 size);

void bgSetLoad(BgSet *self, BgList *list, s32 screen);
void bgSetClear(BgSet *self);
void bgSetPriority(Bg *self, s32 priority);
void bgSetControl(Bg *self);
void bgLoadCharsAt(Bg *self, void *chars, s32 offset, s32 size);
BgLoader bgGetLoader(Bg *self);
void bgRedraw(Bg *self);
void bgFillRow(Bg *self, s32 count, s32 blockX, s32 blockY, s32 subX, s32 subY);
void bgFillColumn(Bg *self, s32 count, s32 blockX, s32 blockY, s32 subX, s32 subY);
u16 *bgGetPlace(Bg *self, s32 x, s32 y);
void wideBgFillRow(WideBg *self, s32 count, s32 blockX, s32 blockY, s32 subX, s32 subY, s32 placeX, s32 placeY);
void wideBgFillColumn(WideBg *self, s32 count, s32 blockX, s32 blockY, s32 subX, s32 subY, s32 placeX, s32 placeY);
void drawnBgClear(DrawnBg *self);

/* The library's types for the parts of a layer's control register. */
typedef enum {
    GX_BG_SCRSIZE_TEXT_256x256, GX_BG_SCRSIZE_TEXT_512x256, GX_BG_SCRSIZE_TEXT_256x512, GX_BG_SCRSIZE_TEXT_512x512
} GXBGScrSizeText;
typedef enum { GX_BG_COLORMODE_16, GX_BG_COLORMODE_256 } GXBGColorMode;
typedef enum { GX_BG_SCRBASE_0x0000, GX_BG_SCRBASE_0xf800 = 31 } GXBGScrBase;       /* in steps of 0x800 */
typedef enum { GX_BG_CHARBASE_0x00000, GX_BG_CHARBASE_0x3c000 = 15 } GXBGCharBase;  /* in steps of 0x4000 */

#define BG_CONTROL(name, reg) \
    static inline void name(GXBGScrSizeText size, GXBGColorMode colours, GXBGScrBase screenBase, GXBGCharBase charBase) { \
        reg = (u16) ((reg & 0x43) | (size << 14) | (colours << 7) | (screenBase << 8) | (charBase << 2)); \
    }
BG_CONTROL(bg0SetControl, reg_G2_BG0CNT)
BG_CONTROL(bg1SetControl, reg_G2_BG1CNT)
BG_CONTROL(bg2SetControl, reg_G2_BG2CNT)
BG_CONTROL(bg3SetControl, reg_G2_BG3CNT)
BG_CONTROL(subBg0SetControl, reg_G2S_DB_BG0CNT)
BG_CONTROL(subBg1SetControl, reg_G2S_DB_BG1CNT)
BG_CONTROL(subBg2SetControl, reg_G2S_DB_BG2CNT)
BG_CONTROL(subBg3SetControl, reg_G2S_DB_BG3CNT)

/* @implements main:02004D88 ds bgSetInit */
BgSet *bgSetInit(BgSet *self) {
    for (s32 i = 0; i < 4; i++)
        self->bg[i] = NULL;
    return self;
}

/* @implements main:02004D9C ds bgSetDestroy */
BgSet *bgSetDestroy(BgSet *self) {
    bgSetClear(self);
    return self;
}

Bg *bgInit(Bg *self);
Bg *bgInit2(Bg *self);

/* @implements main:02004DA8 ds bgSetLoad
   makes the layers of a screen, each of the kind it needs, and loads their colours */
void bgSetLoad(BgSet *self, BgList *list, s32 screen) {
    self->id = list->id;
    for (s32 i = 0; i < 4; i++) {
        BgDesc *desc = backdropLayer(list, i);
        if (desc->flags & BG_ON) {
            heapNameNext(0x2D);
            if (desc->flags & BG_DRAWN) {
                Bg *bg = (Bg *) objectNew(sizeof(DrawnBg));
                if (bg) {
                    bgInit(bg);
                    *(void **) bg = vtDrawnBg;
                }
                self->bg[i] = bg;
            } else if (desc->chars->count > 0x339 || (desc->chars->count > 0x200 && (desc->flags & BG_256))) {
                Bg *bg = (Bg *) objectNew(sizeof(WideBg));
                if (bg) {
                    bgInit(bg);
                    *(void **) bg = vtBgSetLoad;
                }
                self->bg[i] = bg;
            } else {
                Bg *bg = (Bg *) objectNew(sizeof(Bg));
                if (bg)
                    bg = bgInit2(bg);
                self->bg[i] = bg;
            }
            self->bg[i]->setup(desc, i, screen);
        } else {
            self->bg[i] = NULL;
        }
    }
    if (list->palette) {
        list->palette[0] = 0;
        DC_StoreRange(list->palette, 2);
        if (screen == 0)
            GX_LoadBGPltt(list->palette, 0, 0x200);
        else
            GXS_LoadBGPltt(list->palette, 0, 0x200);
    }
}

/* @implements main:02004E9C ds bgSetLoadNumber */
void bgSetLoadNumber(BgSet *self, s32 number, s32 screen) {
    BgList list;
    backdropLoad(number, &list);
    bgSetLoad(self, &list, screen);
}

/* @implements main:02004EBC ds bgSetScroll */
void bgSetScroll(BgSet *self, fx32 x, fx32 y) {
    self->x = x;
    self->y = y;
    for (s32 i = 0; i < 4; i++) {
        if (self->bg[i])
            self->bg[i]->scroll(x, y);
    }
}

/* @implements main:02004EE4 ds bgSetClear */
void bgSetClear(BgSet *self) {
    for (s32 i = 0; i < 4; i++) {
        Bg *bg = self->bg[i];
        if (bg) {
            if (bg)
                bg->del();
            self->bg[i] = NULL;
        }
    }
}

/* @implements main:02004F08 ds bgSetUpdate */
void bgSetUpdate(BgSet *self) {
    for (s32 i = 0; i < 4; i++) {
        if (self->bg[i])
            self->bg[i]->scroll(self->x, self->y);
    }
}

/* @implements main:02004F2C ds bgSetFlush */
void bgSetFlush(BgSet *self) {
    for (s32 i = 0; i < 4; i++) {
        if (self->bg[i])
            self->bg[i]->flush();
    }
}

/* @implements main:02004F48 ds bgSetGet */
Bg *bgSetGet(BgSet *self, s32 layer) {
    return self->bg[layer];
}

/* @implements main:02004F50 ds bgInit */
Bg *bgInit(Bg *self) {
    *(void **) self = vtBg;
    return self;
}

/* @implements main:02004F5C ds bgInit2 */
Bg *bgInit2(Bg *self) {
    *(void **) self = vtBg;
    return self;
}

/* @implements main:02004F68 ds bgDestroy */
Bg *bgDestroy(Bg *self) {
    *(void **) self = vtBg;
    self->freeMemory();
    return self;
}

/* @implements main:02004F80 ds bgDelete */
Bg *bgDelete(Bg *self) {
    *(void **) self = vtBg;
    self->freeMemory();
    objectFree(self);
    return self;
}

/* @implements main:02004F9C ds bgDestroy2 */
Bg *bgDestroy2(Bg *self) {
    *(void **) self = vtBg;
    self->freeMemory();
    return self;
}

/* @implements main:02004FB4 ds bgSetup */
void bgSetup(Bg *self, BgDesc *desc, s32 layer, s32 screen) {
    self->layer = layer;
    self->screen = screen;
    self->flags = desc->flags;
    self->priority = desc->priority;
    self->blocksFile = desc->blocks;
    self->charsFile = desc->chars;
    self->mapFile = desc->map;
    self->speed = desc->speed;
    self->offsetX = desc->x;
    self->offsetY = desc->y;
    if (self->flags & BG_ON) {
        BgChars *chars = self->charsFile;
        self->chars = chars->data;
        self->charCount = chars->count;
        BgMap *map = self->mapFile;
        self->map = map->block;
        self->mapWidth = map->width;
        self->mapHeight = map->height;
        BgBlocks *blocks = self->blocksFile;
        self->blocks = blocks->block;
        self->blockCount = blocks->count;
        self->width = 32;
        self->height = 32;
        self->rowLength = 33;
        self->columnLength = 25;
        if (self->flags & BG_WIDE)
            self->width = 64;
        if (self->flags & BG_HIGH)
            self->height = 64;
        if (!(self->flags & BG_SCROLLS_X))
            self->rowLength = self->width;
        if (!(self->flags & BG_SCROLLS_Y))
            self->columnLength = self->height;
        self->charSize = 0x20;
        self->colourMode = 0;
        if (self->flags & BG_256) {
            self->charSize = 0x40;
            self->colourMode = 1;
        }
        switch (self->flags & (BG_WIDE | BG_HIGH)) {
        case BG_WIDE | BG_HIGH:
            self->sizeMode = 3;
            break;
        case BG_WIDE:
            self->sizeMode = 1;
            break;
        case BG_HIGH:
            self->sizeMode = 2;
            break;
        default:
            self->sizeMode = 0;
            break;
        }
        self->allocScreen();
        bgSetPriority(self, self->priority);
        self->drawn = FALSE;
    }
}

/* @implements main:020050C8 ds bgSetPlace */
void bgSetPlace(Bg *self, fx32 x, fx32 y) {
    self->x = x * self->speed >> 12;
    self->y = y * self->speed >> 12;
    self->x += self->offsetX;
    self->y += self->offsetY;
}

/* @implements main:020050FC ds bgScroll */
void bgScroll(Bg *self, fx32 x, fx32 y) {
    bgSetPlace(self, x, y);
    if (!self->drawn) {
        self->loadChars();
        bgRedraw(self);
    } else {
        self->step();
    }
}

/* @implements main:02005128 ds bgStep
   goes by one character at most towards the place wanted and works out the row and the column that come in */
void bgStep(Bg *self) {
    _Bool left = FALSE;
    _Bool right = FALSE;
    _Bool up = FALSE;
    _Bool down = FALSE;
    self->rowPlace = NULL;
    self->columnPlace = NULL;
    if ((self->x & ~7) != (self->lastX & ~7)) {
        if (self->x < self->lastX) {
            self->moveLeft();
            left = TRUE;
        } else {
            self->moveRight();
            right = TRUE;
        }
    }
    if ((self->y & ~7) != (self->lastY & ~7)) {
        if (self->y < self->lastY) {
            self->moveUp();
            up = TRUE;
        } else {
            self->moveDown();
            down = TRUE;
        }
    }
    if (left)
        self->fillLeft();
    else if (right)
        self->fillRight();
    if (up)
        self->fillTop();
    else if (down)
        self->fillBottom();
}

/* @implements main:020051E4 ds bgFlush */
void bgFlush(Bg *self) {
    if (self->columnPlace)
        self->drawColumn();
    if (self->rowPlace)
        self->drawRow();
    if (!(self->flags & BG_FIXED)) {
        switch (self->screen) {
        case 0:
            switch (self->layer) {
            case 0:
                G2_SetBGOffset(reg_G2_BG0OFS, self->x, self->y);
                break;
            case 1:
                G2_SetBGOffset(reg_G2_BG1OFS, self->x, self->y);
                break;
            case 2:
                G2_SetBGOffset(reg_G2_BG2OFS, self->x, self->y);
                break;
            case 3:
                G2_SetBGOffset(reg_G2_BG3OFS, self->x, self->y);
                break;
            }
            break;
        case 1:
            switch (self->layer) {
            case 0:
                G2_SetBGOffset(reg_G2S_DB_BG0OFS, self->x, self->y);
                break;
            case 1:
                G2_SetBGOffset(reg_G2S_DB_BG1OFS, self->x, self->y);
                break;
            case 2:
                G2_SetBGOffset(reg_G2S_DB_BG2OFS, self->x, self->y);
                break;
            case 3:
                G2_SetBGOffset(reg_G2S_DB_BG3OFS, self->x, self->y);
                break;
            }
            break;
        }
    }
}

/* @implements main:02005370 ds bgSetOffset */
void bgSetOffset(Bg *self, s32 x, s32 y) {
    self->offsetX = x;
    self->offsetY = y;
    bgSetPlace(self, x, y);
    bgRedraw(self);
}

/* @implements main:02005384 ds bgSetPriority */
void bgSetPriority(Bg *self, s32 priority) {
    switch (self->screen) {
    case 0:
        switch (self->layer) {
        case 0:
            G2_SetBGPriority(reg_G2_BG0CNT, priority);
            break;
        case 1:
            G2_SetBGPriority(reg_G2_BG1CNT, priority);
            break;
        case 2:
            G2_SetBGPriority(reg_G2_BG2CNT, priority);
            break;
        case 3:
            G2_SetBGPriority(reg_G2_BG3CNT, priority);
            break;
        }
        break;
    case 1:
        switch (self->layer) {
        case 0:
            G2_SetBGPriority(reg_G2S_DB_BG0CNT, priority);
            break;
        case 1:
            G2_SetBGPriority(reg_G2S_DB_BG1CNT, priority);
            break;
        case 2:
            G2_SetBGPriority(reg_G2S_DB_BG2CNT, priority);
            break;
        case 3:
            G2_SetBGPriority(reg_G2S_DB_BG3CNT, priority);
            break;
        }
        break;
    }
    self->priority = priority;
}

/* @implements main:0200546C ds bgAllocScreen */
void bgAllocScreen(Bg *self) {
    switch (self->screen) {
    case 0:
        self->screenOffset = vramAlloc(2, self->width * self->height * 2);
        self->screenBase = self->screenOffset / 0x800;
        break;
    case 1:
        self->screenOffset = vramAlloc(3, self->width * self->height * 2);
        self->screenBase = self->screenOffset / 0x800;
        break;
    }
}

/* @implements main:020054C0 ds bgLoadChars */
void bgLoadChars(Bg *self) {
    s32 heap = self->screen == 0 ? 2 : 3;
    self->charBytes = self->charCount * self->charSize;
    if (self->charSize == 0x20)
        self->charOffset = vramAllocAligned(heap, self->charBytes, 15);
    else
        self->charOffset = vramAllocAligned(heap, self->charBytes, 16);
    self->charBase = self->charOffset / 0x4000;
    self->charOffset -= self->charBase * 0x4000;
    self->firstChar = self->charOffset / self->charSize;
    bgSetControl(self);
    bgLoadCharsAt(self, self->chars, self->charOffset, self->charCount * self->charSize);
}

/* @implements main:02005530 ds bgFreeMemory */
void bgFreeMemory(Bg *self) {
    switch (self->screen) {
    case 0:
        vramFree(2, self->screenOffset, self->width * self->height * 2);
        if (self->charBytes)
            vramFree(2, self->charOffset + self->charBase * 0x4000, self->charBytes);
        break;
    case 1:
        vramFree(3, self->screenOffset, self->width * self->height * 2);
        if (self->charBytes)
            vramFree(3, self->charOffset + self->charBase * 0x4000, self->charBytes);
        break;
    }
}

/* @implements main:020055A0 ds bgLoadCharsAt */
void bgLoadCharsAt(Bg *self, void *chars, s32 offset, s32 size) {
    bgGetLoader(self)(chars, offset, size);
}

/* @implements main:020055B8 ds bgGetLoader
   the library's function that loads characters for this layer */
BgLoader bgGetLoader(Bg *self) {
    switch (self->screen) {
    case 0:
        switch (self->layer) {
        case 0:
            return GX_LoadBG0Char;
        case 1:
            return GX_LoadBG1Char;
        case 2:
            return GX_LoadBG2Char;
        case 3:
            return GX_LoadBG3Char;
        }
        break;
    case 1:
        switch (self->layer) {
        case 0:
            return GXS_LoadBG0Char;
        case 1:
            return GXS_LoadBG1Char;
        case 2:
            return GXS_LoadBG2Char;
        case 3:
            return GXS_LoadBG3Char;
        }
        break;
    }
    return NULL;
}

/* @implements main:0200563C ds bgSetControl */
void bgSetControl(Bg *self) {
    switch (self->screen) {
    case 0:
        switch (self->layer) {
        case 0:
            bg0SetControl((GXBGScrSizeText) self->sizeMode, (GXBGColorMode) self->colourMode,
                (GXBGScrBase) self->screenBase, (GXBGCharBase) self->charBase);
            break;
        case 1:
            bg1SetControl((GXBGScrSizeText) self->sizeMode, (GXBGColorMode) self->colourMode,
                (GXBGScrBase) self->screenBase, (GXBGCharBase) self->charBase);
            break;
        case 2:
            bg2SetControl((GXBGScrSizeText) self->sizeMode, (GXBGColorMode) self->colourMode,
                (GXBGScrBase) self->screenBase, (GXBGCharBase) self->charBase);
            break;
        case 3:
            bg3SetControl((GXBGScrSizeText) self->sizeMode, (GXBGColorMode) self->colourMode,
                (GXBGScrBase) self->screenBase, (GXBGCharBase) self->charBase);
            break;
        }
        break;
    case 1:
        switch (self->layer) {
        case 0:
            subBg0SetControl((GXBGScrSizeText) self->sizeMode, (GXBGColorMode) self->colourMode,
                (GXBGScrBase) self->screenBase, (GXBGCharBase) self->charBase);
            break;
        case 1:
            subBg1SetControl((GXBGScrSizeText) self->sizeMode, (GXBGColorMode) self->colourMode,
                (GXBGScrBase) self->screenBase, (GXBGCharBase) self->charBase);
            break;
        case 2:
            subBg2SetControl((GXBGScrSizeText) self->sizeMode, (GXBGColorMode) self->colourMode,
                (GXBGScrBase) self->screenBase, (GXBGCharBase) self->charBase);
            break;
        case 3:
            subBg3SetControl((GXBGScrSizeText) self->sizeMode, (GXBGColorMode) self->colourMode,
                (GXBGScrBase) self->screenBase, (GXBGCharBase) self->charBase);
            break;
        }
        break;
    }
}

/* @implements main:020057D4 ds bgFindPlace */
void bgFindPlace(Bg *self) {
    self->blockX = self->x / 32 % self->mapWidth;
    self->blockX2 = (self->x + 256) / 32 % self->mapWidth;
    self->blockY = self->y / 32 % self->mapHeight;
    self->blockY2 = (self->y + 192) / 32 % self->mapHeight;
    self->subX = self->x / 8 % 4;
    self->subX2 = (self->x + 256) / 8 % 4;
    self->subY = self->y / 8 % 4;
    self->subY2 = (self->y + 192) / 8 % 4;
}

/* @implements main:020058D0 ds bgRedraw
   draws the whole screen: begins 200 lines below and goes up to the place */
void bgRedraw(Bg *self) {
    self->y += 200;
    self->findPlace();
    self->lastX = self->x;
    self->lastY = self->y;
    self->y -= 200;
    self->drawn = TRUE;
    while ((self->y & ~7) != (self->lastY & ~7)) {
        self->step();
        self->flush();
    }
}

/* @implements main:02005944 ds bgFillTop */
void bgFillTop(Bg *self) {
    bgFillRow(self, self->rowLength, self->blockX, self->blockY, self->subX, self->subY);
    self->rowPlace = bgGetPlace(self, self->lastX, self->lastY);
}

/* @implements main:02005984 ds bgFillBottom */
void bgFillBottom(Bg *self) {
    bgFillRow(self, self->rowLength, self->blockX, self->blockY2, self->subX, self->subY2);
    self->rowPlace = bgGetPlace(self, self->lastX, self->lastY + (self->columnLength - 1) * 8);
}

/* @implements main:020059D0 ds bgFillLeft */
void bgFillLeft(Bg *self) {
    bgFillColumn(self, self->columnLength, self->blockX, self->blockY, self->subX, self->subY);
    self->columnPlace = bgGetPlace(self, self->lastX, self->lastY);
}

/* @implements main:02005A10 ds bgFillRight */
void bgFillRight(Bg *self) {
    bgFillColumn(self, self->columnLength, self->blockX2, self->blockY, self->subX2, self->subY);
    self->columnPlace = bgGetPlace(self, self->lastX + (self->rowLength - 1) * 8, self->lastY);
}

/* @implements main:02005A5C ds bgMoveUp */
void bgMoveUp(Bg *self) {
    self->subY--;
    if (self->subY < 0) {
        self->subY = 3;
        self->blockY--;
        if (self->blockY < 0)
            self->blockY += self->mapHeight;
    }
    self->subY2--;
    if (self->subY2 < 0) {
        self->subY2 = 3;
        self->blockY2--;
        if (self->blockY2 < 0)
            self->blockY2 += self->mapHeight;
    }
    self->lastY -= 8;
}

/* @implements main:02005AE0 ds bgMoveDown */
void bgMoveDown(Bg *self) {
    self->subY++;
    if (self->subY == 4) {
        self->subY = 0;
        self->blockY++;
        if (self->blockY >= self->mapHeight)
            self->blockY -= self->mapHeight;
    }
    self->subY2++;
    if (self->subY2 == 4) {
        self->subY2 = 0;
        self->blockY2++;
        if (self->blockY2 >= self->mapHeight)
            self->blockY2 -= self->mapHeight;
    }
    self->lastY += 8;
}

/* @implements main:02005B64 ds bgMoveLeft */
void bgMoveLeft(Bg *self) {
    self->subX--;
    if (self->subX < 0) {
        self->subX = 3;
        self->blockX--;
        if (self->blockX < 0)
            self->blockX += self->mapWidth;
    }
    self->subX2--;
    if (self->subX2 < 0) {
        self->subX2 = 3;
        self->blockX2--;
        if (self->blockX2 < 0)
            self->blockX2 += self->mapWidth;
    }
    self->lastX -= 8;
}

/* @implements main:02005BE8 ds bgMoveRight */
void bgMoveRight(Bg *self) {
    self->subX++;
    if (self->subX == 4) {
        self->subX = 0;
        self->blockX++;
        if (self->blockX >= self->mapWidth)
            self->blockX -= self->mapWidth;
    }
    self->subX2++;
    if (self->subX2 == 4) {
        self->subX2 = 0;
        self->blockX2++;
        if (self->blockX2 >= self->mapWidth)
            self->blockX2 -= self->mapWidth;
    }
    self->lastX += 8;
}

/* @implements main:02005C6C ds bgFillRow
   so many characters to the right from a place of the map into `row` */
void bgFillRow(Bg *self, s32 count, s32 blockX, s32 blockY, s32 subX, s32 subY) {
    u16 *from = &self->blocks[self->map[blockX + blockY * self->mapWidth]][subY][subX];
    u16 *to = self->row;
    for (; subX < 4; subX++) {
        *to++ = self->firstChar + *from++;
        count--;
    }
    while (count >= 4) {
        blockX++;
        if (blockX >= self->mapWidth)
            blockX -= self->mapWidth;
        from = self->blocks[self->map[blockX + blockY * self->mapWidth]][subY];
        for (s32 i = 0; i < 4; i++)
            *to++ = self->firstChar + *from++;
        count -= 4;
    }
    blockX++;
    if (blockX >= self->mapWidth)
        blockX -= self->mapWidth;
    from = self->blocks[self->map[blockX + blockY * self->mapWidth]][subY];
    while (count--)
        *to++ = self->firstChar + *from++;
}

/* @implements main:02005D5C ds bgFillColumn */
void bgFillColumn(Bg *self, s32 count, s32 blockX, s32 blockY, s32 subX, s32 subY) {
    u16 *from = &self->blocks[self->map[blockX + blockY * self->mapWidth]][subY][subX];
    u16 *to = self->column;
    for (; subY < 4; subY++, from += 4) {
        *to++ = self->firstChar + *from;
        count--;
    }
    while (count >= 4) {
        blockY++;
        if (blockY >= self->mapHeight)
            blockY -= self->mapHeight;
        from = &self->blocks[self->map[blockX + blockY * self->mapWidth]][0][subX];
        for (s32 i = 0; i < 4; i++, from += 4)
            *to++ = self->firstChar + *from;
        count -= 4;
    }
    blockY++;
    if (blockY >= self->mapHeight)
        blockY -= self->mapHeight;
    from = &self->blocks[self->map[blockX + blockY * self->mapWidth]][0][subX];
    for (; count--; from += 4)
        *to++ = self->firstChar + *from;
}

/* @implements main:02005E64 ds bgDrawRow
   the hardware's map lies in pieces of 32 x 32 */
void bgDrawRow(Bg *self) {
    s32 at = (self->lastX & (self->width * 8 - 1)) >> 3;
    u16 *to = self->rowPlace;
    for (s32 i = 0; i < self->rowLength; i++) {
        *to++ = self->row[i];
        at++;
        if (!(at & 31)) {
            if (at == self->width) {
                at = 0;
                to -= (self->width - 32) * 32 + 32;
            } else {
                to += 31 * 32;
            }
        }
    }
}

/* @implements main:02005ECC ds bgDrawColumn */
void bgDrawColumn(Bg *self) {
    u16 *to = self->columnPlace;
    s32 at = (self->lastY & (self->height * 8 - 1)) >> 3;
    for (s32 i = 0; i < self->columnLength; i++) {
        *to = self->column[i];
        to += 32;
        at++;
        if (!(at & 31)) {
            if (at == self->height) {
                at = 0;
                to -= self->width * (self->height - 32) + 32 * 32;
            } else {
                to += (self->width - 32) * 32;
            }
        }
    }
}

/* @implements main:02005F44 ds bgGetScreen */
u16 *bgGetScreen(Bg *self) {
    u16 *screen = NULL;
    switch (self->screen) {
    case 0:
        switch (self->layer) {
        case 0:
            screen = (u16 *) G2_GetBG0ScrPtr();
            break;
        case 1:
            screen = (u16 *) G2_GetBG1ScrPtr();
            break;
        case 2:
            screen = (u16 *) G2_GetBG2ScrPtr();
            break;
        case 3:
            screen = (u16 *) G2_GetBG3ScrPtr();
            break;
        }
        break;
    case 1:
        switch (self->layer) {
        case 0:
            screen = (u16 *) G2S_GetBG0ScrPtr();
            break;
        case 1:
            screen = (u16 *) G2S_GetBG1ScrPtr();
            break;
        case 2:
            screen = (u16 *) G2S_GetBG2ScrPtr();
            break;
        case 3:
            screen = (u16 *) G2S_GetBG3ScrPtr();
            break;
        }
        break;
    }
    return screen;
}

/* which of the pieces of 32 x 32 characters a column or row lies in, in a map of that size */
static inline s32 bgPieceOf(s32 at, s32 size) {
    return (at >> 5) & ((size >> 5) - 1);
}

/* @implements main:02005FCC ds bgGetPlace
   where the character at a place of the picture stands in the hardware's map */
u16 *bgGetPlace(Bg *self, s32 x, s32 y) {
    u16 *screen = bgGetScreen(self);
    if (x < 0)
        x += 7;
    x >>= 3;
    if (y < 0)
        y += 7;
    y >>= 3;
    x &= self->width - 1;
    y &= self->height - 1;
    return screen + bgPieceOf(x, self->width) * 0x400 + bgPieceOf(y, self->height) * (self->width * 32)
        + (y & 31) * 32 + (x & 31);
}

/* @implements main:02006028 ds wideBgSetup */
void wideBgSetup(WideBg *self, BgDesc *desc, s32 layer, s32 screen) {
    bgSetup(self, desc, layer, screen);
    self->charBits = (u8 *) &self->blocks[self->blockCount];
}

/* @implements main:02006040 ds wideBgLoadChars
   room for one screen of characters, 33 x 25 */
void wideBgLoadChars(WideBg *self) {
    s32 heap = self->screen == 0 ? 2 : 3;
    self->charBytes = self->charSize * (33 * 25);
    if (self->charSize == 0x20)
        self->charOffset = vramAllocAligned(heap, self->charBytes, 15);
    else
        self->charOffset = vramAllocAligned(heap, self->charBytes, 16);
    self->charBase = self->charOffset / 0x4000;
    self->charOffset -= self->charBase * 0x4000;
    self->firstChar = self->charOffset / self->charSize;
    bgSetControl(self);
}

/* @implements main:020060A4 ds wideBgFindPlace */
void wideBgFindPlace(WideBg *self) {
    bgFindPlace(self);
    self->placeX = self->x / 8 % 33;
    self->placeX2 = (self->x / 8 + 32) % 33;
    self->placeY = self->y / 8 % 25;
    self->placeY2 = (self->y / 8 + 24) % 25;
}

/* @implements main:0200611C ds wideBgFillTop */
void wideBgFillTop(WideBg *self) {
    wideBgFillRow(self, self->rowLength, self->blockX, self->blockY, self->subX, self->subY, self->placeX, self->placeY);
    self->rowPlace = bgGetPlace(self, self->lastX, self->lastY);
}

/* @implements main:0200616C ds wideBgFillBottom */
void wideBgFillBottom(WideBg *self) {
    wideBgFillRow(self, self->rowLength, self->blockX, self->blockY2, self->subX, self->subY2, self->placeX, self->placeY2);
    self->rowPlace = bgGetPlace(self, self->lastX, self->lastY + 192);
}

/* @implements main:020061BC ds wideBgFillLeft */
void wideBgFillLeft(WideBg *self) {
    wideBgFillColumn(self, self->columnLength, self->blockX, self->blockY, self->subX, self->subY, self->placeX, self->placeY);
    self->columnPlace = bgGetPlace(self, self->lastX, self->lastY);
}

/* @implements main:0200620C ds wideBgFillRight */
void wideBgFillRight(WideBg *self) {
    wideBgFillColumn(self, self->columnLength, self->blockX2, self->blockY, self->subX2, self->subY, self->placeX2, self->placeY);
    self->columnPlace = bgGetPlace(self, self->lastX + 256, self->lastY);
}

/* @implements main:02006260 ds wideBgMoveUp */
void wideBgMoveUp(WideBg *self) {
    bgMoveUp(self);
    self->placeY--;
    if (self->placeY < 0)
        self->placeY = 24;
    self->placeY2--;
    if (self->placeY2 < 0)
        self->placeY2 = 24;
}

/* @implements main:02006294 ds wideBgMoveDown */
void wideBgMoveDown(WideBg *self) {
    bgMoveDown(self);
    self->placeY++;
    if (self->placeY == 25)
        self->placeY = 0;
    self->placeY2++;
    if (self->placeY2 == 25)
        self->placeY2 = 0;
}

/* @implements main:020062C8 ds wideBgMoveLeft */
void wideBgMoveLeft(WideBg *self) {
    bgMoveLeft(self);
    self->placeX--;
    if (self->placeX < 0)
        self->placeX = 32;
    self->placeX2--;
    if (self->placeX2 < 0)
        self->placeX2 = 32;
}

/* @implements main:020062FC ds wideBgMoveRight */
void wideBgMoveRight(WideBg *self) {
    bgMoveRight(self);
    self->placeX++;
    if (self->placeX == 33)
        self->placeX = 0;
    self->placeX2++;
    if (self->placeX2 == 33)
        self->placeX2 = 0;
}

/* @implements main:02006330 ds wideBgFillRow
   as bgFillRow; the numbers of the characters go into `rowChars`, and `row` gets the place in the hardware that each is
   loaded to, with its palette and turns */
void wideBgFillRow(WideBg *self, s32 count, s32 blockX, s32 blockY, s32 subX, s32 subY, s32 placeX, s32 placeY) {
    s32 i;
    u16 *to = self->row;
    u16 *chars = self->rowChars;
    s32 left = count;
    BgBlock *blocks = self->blocks;
    u16 *from = &blocks[self->map[blockX + blockY * self->mapWidth]][subY][subX];
    u8 *bits = self->charBits + ((u32) ((u8 *) from - (u8 *) blocks) >> 1);
    s32 number;
    for (; subX < 4; subX++, left--) {
        *to++ = *bits++ << 10;
        *chars++ = *from++;
    }
    while (left >= 4) {
        blockX++;
        if (blockX >= self->mapWidth)
            blockX -= self->mapWidth;
        blocks = self->blocks;
        from = blocks[self->map[blockX + blockY * self->mapWidth]][subY];
        bits = self->charBits + ((u32) ((u8 *) from - (u8 *) blocks) >> 1);
        for (i = 0; i < 4; i++) {
            *to++ = *bits++ << 10;
            *chars++ = *from++;
        }
        left -= 4;
    }
    blockX++;
    if (blockX >= self->mapWidth)
        blockX -= self->mapWidth;
    blocks = self->blocks;
    from = blocks[self->map[blockX + blockY * self->mapWidth]][subY];
    bits = self->charBits + ((u32) ((u8 *) from - (u8 *) blocks) >> 1);
    while (left--) {
        *to++ = *bits++ << 10;
        *chars++ = *from++;
    }
    number = self->firstChar + (placeX + placeY * self->rowLength);
    for (i = 0; i < count; i++) {
        self->row[i] += number;
        number++;
        placeX++;
        if (placeX >= self->rowLength) {
            placeX -= self->rowLength;
            number -= self->rowLength;
        }
    }
}

/* @implements main:020064BC ds wideBgFillColumn */
void wideBgFillColumn(WideBg *self, s32 count, s32 blockX, s32 blockY, s32 subX, s32 subY, s32 placeX, s32 placeY) {
    s32 i;
    u16 *chars = self->columnChars;
    s32 left = count;
    BgBlock *blocks = self->blocks;
    u16 *to = self->column;
    u16 *from = &blocks[self->map[blockX + blockY * self->mapWidth]][subY][subX];
    u8 *bits = self->charBits + ((u32) ((u8 *) from - (u8 *) blocks) >> 1);
    s32 number;
    for (; subY < 4; subY++) {
        *chars++ = *from;
        from += 4;
        *to++ = *bits << 10;
        bits += 4;
        left--;
    }
    while (left >= 4) {
        blockY++;
        if (blockY >= self->mapHeight)
            blockY -= self->mapHeight;
        blocks = self->blocks;
        from = &blocks[self->map[blockX + blockY * self->mapWidth]][0][subX];
        bits = self->charBits + ((u32) ((u8 *) from - (u8 *) blocks) >> 1);
        for (i = 0; i < 4; i++) {
            *chars++ = *from;
            from += 4;
            *to++ = *bits << 10;
            bits += 4;
        }
        left -= 4;
    }
    blockY++;
    if (blockY >= self->mapHeight)
        blockY -= self->mapHeight;
    blocks = self->blocks;
    from = &blocks[self->map[blockX + blockY * self->mapWidth]][0][subX];
    bits = self->charBits + ((u32) ((u8 *) from - (u8 *) blocks) >> 1);
    while (left--) {
        *chars++ = *from;
        from += 4;
        *to++ = *bits << 10;
        bits += 4;
    }
    number = self->firstChar + (placeX + placeY * self->rowLength);
    for (i = 0; i < count; i++) {
        self->column[i] += number;
        number += self->rowLength;
        placeY++;
        if (placeY >= self->columnLength) {
            placeY -= self->columnLength;
            number -= self->rowLength * self->columnLength;
        }
    }
}

/* @implements main:02006658 ds wideBgDrawRow */
void wideBgDrawRow(WideBg *self) {
    BgLoader load;
    bgDrawRow(self);
    load = bgGetLoader(self);
    for (s32 i = 0; i < self->rowLength; i++)
        load(self->chars + self->rowChars[i] * self->charSize, (self->row[i] & 0x3FF) * self->charSize, self->charSize);
}

/* @implements main:020066A8 ds wideBgDrawColumn */
void wideBgDrawColumn(WideBg *self) {
    BgLoader load;
    bgDrawColumn(self);
    load = bgGetLoader(self);
    for (s32 i = 0; i < self->columnLength; i++)
        load(self->chars + self->columnChars[i] * self->charSize, (self->column[i] & 0x3FF) * self->charSize, self->charSize);
}

/* @implements main:020066F8 ds wideBgDestroy */
WideBg *wideBgDestroy(WideBg *self) {
    bgDestroy2(self);
    return self;
}

/* @implements main:02006704 ds wideBgDelete */
WideBg *wideBgDelete(WideBg *self) {
    bgDestroy2(self);
    objectFree(self);
    return self;
}

/* @implements main:02006718 ds drawnBgDestroy */
DrawnBg *drawnBgDestroy(DrawnBg *self) {
    *(void **) self = vtDrawnBg;
    heapFree(self->screenMap);
    bgDestroy2(self);
    return self;
}

/* @implements main:02006738 ds drawnBgDelete */
DrawnBg *drawnBgDelete(DrawnBg *self) {
    *(void **) self = vtDrawnBg;
    heapFree(self->screenMap);
    bgDestroy2(self);
    objectFree(self);
    return self;
}

/* @implements main:02006760 ds drawnBgSetup */
void drawnBgSetup(DrawnBg *self, BgDesc *desc, s32 layer, s32 screen) {
    self->layer = layer;
    self->screen = screen;
    self->flags = desc->flags;
    self->priority = desc->priority;
    self->blocksFile = desc->blocks;
    self->charsFile = desc->chars;
    self->mapFile = desc->map;
    self->speed = desc->speed;
    self->offsetX = desc->x;
    self->offsetY = desc->y;
    self->width = 32;
    self->height = 32;
    self->rowLength = 33;
    self->columnLength = 25;
    if (self->flags & BG_WIDE)
        self->width = 64;
    if (self->flags & BG_HIGH)
        self->height = 64;
    if (!(self->flags & BG_SCROLLS_X))
        self->rowLength = self->width;
    if (!(self->flags & BG_SCROLLS_Y))
        self->columnLength = self->height;
    self->charSize = 0x20;
    self->colourMode = 0;
    if (self->flags & BG_256) {
        self->charSize = 0x40;
        self->colourMode = 1;
    }
    switch (self->flags & (BG_WIDE | BG_HIGH)) {
    case BG_WIDE | BG_HIGH:
        self->sizeMode = 3;
        break;
    case BG_WIDE:
        self->sizeMode = 1;
        break;
    case BG_HIGH:
        self->sizeMode = 2;
        break;
    default:
        self->sizeMode = 0;
        break;
    }
    self->allocScreen();
    bgSetPriority(self, self->priority);
    self->screenMap = (u16 *) heapAlloc(self->width * 2 * self->height, 0x1E);
}

/* @implements main:02006854 ds drawnBgSetChar */
void drawnBgSetChar(DrawnBg *self, s32 x, s32 y, s32 number) {
    self->screenMap[x + y * self->width] = number + self->firstChar;
    self->dirty = TRUE;
}

/* @implements main:0200687C ds drawnBgSetChars
   other characters; the map is emptied */
void drawnBgSetChars(DrawnBg *self, u8 *chars, s32 count) {
    self->charBytes = count * self->charSize;
    self->chars = chars;
    self->charCount = count;
    self->loadChars();
    drawnBgClear(self);
}

/* @implements main:020068A0 ds drawnBgClear */
void drawnBgClear(DrawnBg *self) {
    for (s32 y = 0; y < self->height; y++) {
        for (s32 x = 0; x < self->width; x++)
            drawnBgSetChar(self, x, y, 0);
    }
}

/* @implements main:020068E4 ds drawnBgScroll */
void drawnBgScroll(DrawnBg *self, fx32 x, fx32 y) {
    bgSetPlace(self, x, y);
    self->step();
}

/* @implements main:020068F8 ds drawnBgStep */
void drawnBgStep(DrawnBg *self) {
}

/* @implements main:020068FC ds drawnBgFlush */
void drawnBgFlush(DrawnBg *self) {
    bgFlush(self);
    if (self->dirty) {
        s32 size = self->width * self->height * 2;
        DC_StoreRange(self->screenMap, size);
        switch (self->screen) {
        case 0:
            switch (self->layer) {
            case 0:
                GX_LoadBG0Scr(self->screenMap, 0, size);
                break;
            case 1:
                GX_LoadBG1Scr(self->screenMap, 0, size);
                break;
            case 2:
                GX_LoadBG2Scr(self->screenMap, 0, size);
                break;
            case 3:
                GX_LoadBG3Scr(self->screenMap, 0, size);
                break;
            }
            break;
        case 1:
            switch (self->layer) {
            case 0:
                GXS_LoadBG0Scr(self->screenMap, 0, size);
                break;
            case 1:
                GXS_LoadBG1Scr(self->screenMap, 0, size);
                break;
            case 2:
                GXS_LoadBG2Scr(self->screenMap, 0, size);
                break;
            case 3:
                GXS_LoadBG3Scr(self->screenMap, 0, size);
                break;
            }
            break;
        }
        self->dirty = FALSE;
    }
}

}
