/* paintcanvas.cpp: a picture of 16 colours that is painted with the pen. It is cut into sprites of 64 by 64 dots, and
   what counts as one dot for the painter can be a cell of several dots on the screen. */
#include "ds.h"
#include "nitro.h"
#include "menupage.h"

extern "C" {

/* One sprite of the picture. */
typedef struct {
    Sprite *sprite;                 /* 0 */
    void *image;                    /* 4 */
    u8 *pixels;                     /* 8: two to a byte, in tiles of 8 by 8 */
    s32 x;                          /* C: its middle */
    s32 y;                          /* 10 */
    s32 width;                      /* 14 */
    s32 height;                     /* 18 */
    s32 columns;                    /* 1C: in cells */
    s32 rows;                       /* 20 */
    s32 cellWidth;                  /* 24 */
    s32 cellHeight;                 /* 28 */
    s32 tilesX;                     /* 2C */
    s32 tilesY;                     /* 30 */
    s32 cellWidthShift;             /* 34: 0 when the width is no power of two */
    s32 cellHeightShift;            /* 38 */
    u8 changed;                     /* 3C: to be sent to the screen */
    u8 pad3D[0x3];
} CanvasTile;

/* The whole picture. */
typedef struct Canvas {
    CanvasTile *tiles;              /* 0 */
    s32 x;                          /* 4 */
    s32 y;                          /* 8 */
    s32 tilesX;                     /* C */
    s32 tilesY;                     /* 10 */
    s32 width;                      /* 14 */
    s32 height;                     /* 18 */
    s32 columns;                    /* 1C: in cells */
    s32 rows;                       /* 20 */
    s32 cellWidth;                  /* 24 */
    s32 cellHeight;                 /* 28 */
    u8 penDown;                     /* 2C */
    u8 penInside;                   /* 2D */
    u8 pad2E[0x2];
    s32 penX;                       /* 30: where the pen was last */
    s32 penY;                       /* 34 */
    u16 colour;                     /* 38 */
    u16 kept;                       /* 3A: the colour that is not painted over */
    s32 brush;                      /* 3C: 0 one cell, 1 two by two, 2 three by three */
    s16 palette;                    /* 40 */
    u8 keep;                        /* 42 */
    u8 pad43;
    void (*plot)(s32 x, s32 y, struct Canvas *self); /* 44: called for each point of a line */
} Canvas;

#define FILL_SIZE 0x200

typedef struct {
    u16 points[FILL_SIZE];          /* 0: x in the upper half, y in the lower */
    u32 count;                      /* 400 */
} FillStack;

u16 tilePixel(u16 x, u16 y, u8 *pixels, u16 stride);
void spriteSetFlags(Sprite *self, s32 flags);
void spriteListSetOrder(void *sprites, Sprite *sprite, s32 depth, s32 layer);
Sprite *spriteListAddFile(void *sprites, void *image, s16 palette, s32 x, s32 y, s32 screen);
s32 objGetPriority(void);
void *spriteFileMake(s32 width, s32 height, s32 colours, u8 **pixels);
BOOL touchIsDown(void);
BOOL touchIsPressed(void);
void lineWalk(s32 x0, s32 y0, s32 x1, s32 y1, void *plot, void *arg);
void *arrayNewTagged(u32 size, s32 tag);
BOOL isPowerOfTwo(u32 x);
s32 divideS32(s32 a, s32 b);

void canvasTileSetSize(CanvasTile *self, s32 width, s32 height, s32 columns, s32 rows, s32 cellWidth, s32 cellHeight,
                       s32 cellWidthShift, s32 cellHeightShift);
void canvasTileSet(CanvasTile *self, s32 x, s32 y, u16 colour);
BOOL fillStackPush(FillStack *self, u16 point);
BOOL fillStackPop(FillStack *self, u16 *point);
void canvasPaint(Canvas *self, s32 x, s32 y);

/* @implements main:020430F0 ds pixelSet
   Sets one dot of a picture of 16 colours in tiles; the width is given in tiles. */
void pixelSet(u16 x, u16 y, u8 *pixels, u16 stride, u16 colour)
{
    u16 tile = ((x >> 3) + (y >> 3) * stride) * 64;
    s32 row = (y & 7) * 8;
    u16 in = row + (x & 7);
    u16 at = (tile + in) >> 1;
    u8 two = pixels[at];

    if ((x + 1) & 1) {
        pixels[at] = (two & 0xF0) | (colour & 0xF);
    } else {
        pixels[at] = (u8) (colour << 4) | (two & 0xF);
    }
}

/* @implements main:02043150 ds pixelSetKeeping
   The same, but a dot that has the colour to be kept stays. */
void pixelSetKeeping(u16 x, u16 y, u8 *pixels, u16 stride, u16 colour, u16 kept)
{
    u16 tile = ((x >> 3) + (y >> 3) * stride) * 64;
    s32 row = (y & 7) * 8;
    u16 in = row + (x & 7);
    u16 at = (tile + in) >> 1;
    u8 two = pixels[at];

    if ((x + 1) & 1) {
        if ((two & 0xF) != kept) {
            pixels[at] = (two & 0xF0) | (colour & 0xF);
        }
    } else {
        if (((two >> 4) & 0xF) != kept) {
            pixels[at] = ((colour & 0xF) << 4) | (two & 0xF);
        }
    }
}

/* @implements main:020431BC ds powerOfTwoShift
   How far 1 is shifted to give a power of two, 0 for any other number. It squares instead of doubling, so that 8 and 32
   give 0 too and 16 gives 3. */
s32 powerOfTwoShift(s32 x)
{
    s32 shift;
    s32 power;

    if (isPowerOfTwo(x)) {
        power = 2;
        shift = 1;
        for (;;) {
            if (power == x) {
                return shift;
            }
            if (power > x) {
                break;
            }
            power *= power;
            shift++;
        }
    }
    return 0;
}

/* @implements main:020431E4 ds canvasTileInit */
CanvasTile *canvasTileInit(CanvasTile *self)
{
    self->sprite = NULL;
    self->image = NULL;
    self->pixels = NULL;
    return self;
}

/* @implements main:020431F0 ds canvasTileDestroy */
CanvasTile *canvasTileDestroy(CanvasTile *self)
{
    return self;
}

/* @implements main:020431F4 ds canvasTileRelease
   Lets the sprite go; its place in the structure keeps the old address. */
void canvasTileRelease(CanvasTile *self)
{
    if (self->sprite != NULL) {
        self->sprite->release();
    }
    self->pixels = NULL;
}

/* @implements main:0204320C ds canvasTileSetUp
   Sets the size in dots and in cells and works out the size of a cell. */
void canvasTileSetUp(CanvasTile *self, s32 width, s32 height, s32 columns, s32 rows)
{
    canvasTileSetSize(self, width, height, columns, rows, 0, 0, 0, 0);
    self->cellWidth = divideS32(self->width, self->columns);
    self->cellHeight = divideS32(self->height, self->rows);
}

/* @implements main:0204323C ds canvasTileSetSize */
void canvasTileSetSize(CanvasTile *self, s32 width, s32 height, s32 columns, s32 rows, s32 cellWidth, s32 cellHeight,
                       s32 cellWidthShift, s32 cellHeightShift)
{
    self->width = width;
    self->height = height;
    self->cellWidth = cellWidth;
    self->cellHeight = cellHeight;
    self->columns = columns;
    self->rows = rows;
    self->cellWidthShift = cellWidthShift;
    self->cellHeightShift = cellHeightShift;
    self->tilesX = self->width >> 3;
    self->tilesY = self->height >> 3;
}

/* @implements main:02043264 ds canvasTileShow
   Makes the picture in memory and the sprite that shows it. */
void canvasTileShow(CanvasTile *self, s32 x, s32 y, s32 screen, void *sprites, s16 palette)
{
    self->x = x;
    self->y = y;
    self->image = spriteFileMake(self->width, self->height, 0, &self->pixels);
    self->sprite = spriteListAddFile(sprites, self->image, palette, self->x, self->y, screen);
    self->image = NULL;
    spriteSetFlags(self->sprite, 0x400000);
}

/* @implements main:020432AC ds canvasTileClear */
void canvasTileClear(CanvasTile *self, s32 colour)
{
    u8 two = ((colour & 0xF) << 4) | (colour & 0xF);

    MI_CpuFill8(self->pixels, two, self->width * self->height >> 1);
    self->changed = TRUE;
}

/* @implements main:020432D4 ds canvasTileUpdate
   Sends what was painted to the screen. */
void canvasTileUpdate(CanvasTile *self)
{
    if (self->changed) {
        DC_StoreRange(self->pixels, self->width * self->height >> 1);
        spriteSetFlags(self->sprite, 0xC000);
        self->changed = FALSE;
    }
}

/* @implements main:02043300 ds canvasTileSetCell
   Paints the cell in which a dot lies. */
void canvasTileSetCell(CanvasTile *self, s32 x, s32 y, u16 colour)
{
    s32 left, top;

    if (self->cellWidthShift != 0) {
        left = x >> self->cellWidthShift;
    } else {
        left = divideS32(x, self->cellWidth);
    }
    if (self->cellHeightShift != 0) {
        top = y >> self->cellHeightShift;
    } else {
        top = divideS32(y, self->cellHeight);
    }
    left *= self->cellWidth;
    top *= self->cellHeight;
    for (s32 i = 0; i < self->cellWidth; i++) {
        for (s32 j = 0; j < self->cellHeight; j++) {
            canvasTileSet(self, left + i, top + j, colour);
        }
    }
}

/* @implements main:02043378 ds canvasTileSet */
void canvasTileSet(CanvasTile *self, s32 x, s32 y, u16 colour)
{
    pixelSet(x, y, self->pixels, self->tilesX, colour);
    self->changed = TRUE;
}

/* @implements main:020433A0 ds canvasTileSetKeeping */
void canvasTileSetKeeping(CanvasTile *self, s32 x, s32 y, u16 colour, u16 kept)
{
    pixelSetKeeping(x, y, self->pixels, self->tilesX, colour, kept);
    self->changed = TRUE;
}

/* @implements main:020433CC ds canvasPlot
   A point of a line, as the line drawer calls for it. */
void canvasPlot(s32 x, s32 y, Canvas *self)
{
    canvasPaint(self, x, y);
}

/* @implements main:020433E0 ds canvasInit */
Canvas *canvasInit(Canvas *self)
{
    self->tiles = NULL;
    self->brush = 0;
    self->colour = 1;
    self->kept = 0;
    self->keep = FALSE;
    self->penDown = FALSE;
    self->penInside = FALSE;
    self->plot = canvasPlot;
    return self;
}

/* @implements main:02043408 ds canvasDestroy */
Canvas *canvasDestroy(Canvas *self)
{
    if (self->tiles != NULL) {
        __cxa_vec_delete(self->tiles, sizeof(CanvasTile), 8, (NitroDtor) canvasTileDestroy);
    }
    return self;
}

/* @implements main:02043424 ds canvasSetSize
   Sets the size in dots and in cells and makes the parts. */
void canvasSetSize(Canvas *self, s32 width, s32 height, s32 columns, s32 rows)
{
    s32 widthShift, heightShift, tileColumns, tileRows;
    s32 count;
    CanvasTile *tiles;

    self->width = width;
    self->height = height;
    self->columns = columns;
    self->rows = rows;
    self->cellWidth = divideS32(self->width, self->columns);
    self->cellHeight = divideS32(self->height, self->rows);
    widthShift = powerOfTwoShift(self->cellWidth);
    heightShift = powerOfTwoShift(self->cellHeight);
    tileColumns = divideS32(0x40, self->cellWidth);
    tileRows = divideS32(0x40, self->cellHeight);
    self->tilesX = width >> 6;
    self->tilesY = height >> 6;
    count = self->tilesX * self->tilesY;
    tiles = (CanvasTile *) arrayNewTagged(count * sizeof(CanvasTile) + 8, 0x2E);
    if (tiles != NULL) {
        tiles = (CanvasTile *) __cxa_vec_newinit(tiles, count, sizeof(CanvasTile), 8, (NitroCtor) canvasTileInit, NULL);
    }
    self->tiles = tiles;
    for (s32 i = 0; i < count; i++) {
        canvasTileSetSize(&self->tiles[i], 0x40, 0x40, tileColumns, tileRows, self->cellWidth, self->cellHeight,
                          widthShift, heightShift);
    }
}

/* @implements main:020434DC ds canvasShow
   Puts the sprites on the screen, painted with colour 1. */
void canvasShow(Canvas *self, s32 x, s32 y, s32 screen, void *sprites, s16 palette)
{
    self->x = x;
    self->y = y;
    self->palette = palette;
    for (s32 j = 0; j < self->tilesY; j++) {
        for (s32 i = 0; i < self->tilesX; i++) {
            s32 at = i + j * self->tilesX;

            canvasTileShow(&self->tiles[at], x + i * 0x40 + 0x20, y + j * 0x40 + 0x20, screen, sprites, palette);
            canvasTileClear(&self->tiles[at], 1);
        }
    }
}

/* @implements main:02043568 ds canvasShowAt
   The same, and the sprites get their depth. */
void canvasShowAt(Canvas *self, s32 x, s32 y, s32 screen, void *sprites, s16 palette, s32 depth)
{
    s32 count;

    canvasShow(self, x, y, screen, sprites, palette);
    count = self->tilesX * self->tilesY;
    for (s32 i = 0; i < count; i++) {
        spriteListSetOrder(sprites, self->tiles[i].sprite, depth + 0x80, objGetPriority());
    }
}

/* @implements main:020435B8 ds canvasUpdate */
void canvasUpdate(Canvas *self)
{
    s32 count = self->tilesX * self->tilesY;

    for (s32 i = 0; i < count; i++) {
        canvasTileUpdate(&self->tiles[i]);
    }
}

/* @implements main:020435E0 ds canvasRelease */
void canvasRelease(Canvas *self)
{
    s32 count = self->tilesX * self->tilesY;

    for (s32 i = 0; i < count; i++) {
        canvasTileRelease(&self->tiles[i]);
    }
}

/* @implements main:02043608 ds canvasClear */
void canvasClear(Canvas *self, s32 colour)
{
    s32 count = self->tilesX * self->tilesY;

    for (s32 i = 0; i < count; i++) {
        canvasTileClear(&self->tiles[i], colour);
    }
}

/* @implements main:02043634 ds canvasIsInside
   Whether a point of the screen lies on the picture, its edge not counted. */
BOOL canvasIsInside(Canvas *self, s32 x, s32 y)
{
    if (x > self->x && x < self->x + self->width && y > self->y && y < self->y + self->height) {
        return TRUE;
    }
    return FALSE;
}

/* @implements main:02043660 ds canvasFromScreen */
void canvasFromScreen(Canvas *self, s32 x, s32 y, s32 *canvasX, s32 *canvasY)
{
    *canvasX = x - self->x;
    *canvasY = y - self->y;
}

/* @implements main:02043674 ds canvasTileAt
   The part in which a dot lies, and which one it is across and down; NULL outside. */
CanvasTile *canvasTileAt(Canvas *self, s32 x, s32 y, s32 *across, s32 *down)
{
    s32 i, j, at;

    if (x >= 0 && x < self->width && y >= 0 && y < self->height) {
        i = x >> 6;
        j = y >> 6;
        at = i + j * self->tilesX;
        *across = i;
        *down = j;
        return &self->tiles[at];
    }
    return NULL;
}

/* @implements main:020436AC ds canvasSetCell */
void canvasSetCell(Canvas *self, s32 x, s32 y)
{
    s32 down, across;
    CanvasTile *tile = canvasTileAt(self, x, y, &across, &down);

    if (tile != NULL) {
        canvasTileSetCell(tile, x - across * 0x40, y - down * 0x40, self->colour);
    }
}

/* @implements main:020436DC ds canvasGet
   The colour of a dot. A dot outside is not asked for. */
u16 canvasGet(Canvas *self, s32 x, s32 y)
{
    s32 down, across;
    CanvasTile *tile = canvasTileAt(self, x, y, &across, &down);

    return tilePixel(x - across * 0x40, y - down * 0x40, tile->pixels, tile->tilesX);
}

/* @implements main:02043714 ds canvasSet */
void canvasSet(Canvas *self, s32 x, s32 y)
{
    s32 down, across;
    CanvasTile *tile = canvasTileAt(self, x, y, &across, &down);

    s32 left = across * 0x40;
    s32 top = down * 0x40;

    if (self->keep) {
        canvasTileSetKeeping(tile, x - left, y - top, self->colour, self->kept);
    } else {
        canvasTileSet(tile, x - left, y - top, self->colour);
    }
}

/* @implements main:0204375C ds canvasPaint
   Sets the brush down at one place. */
void canvasPaint(Canvas *self, s32 x, s32 y)
{
    switch (self->brush) {
    case 0:
        canvasSetCell(self, x, y);
        break;
    case 1:
        canvasSetCell(self, x, y);
        canvasSetCell(self, x + self->cellWidth, y);
        canvasSetCell(self, x, y + self->cellHeight);
        canvasSetCell(self, x + self->cellWidth, y + self->cellHeight);
        break;
    case 2:
        canvasSetCell(self, x - self->cellWidth, y - self->cellHeight);
        canvasSetCell(self, x, y - self->cellHeight);
        canvasSetCell(self, x + self->cellWidth, y - self->cellHeight);
        canvasSetCell(self, x - self->cellWidth, y);
        canvasSetCell(self, x, y);
        canvasSetCell(self, x + self->cellWidth, y);
        canvasSetCell(self, x - self->cellWidth, y + self->cellHeight);
        canvasSetCell(self, x, y + self->cellHeight);
        canvasSetCell(self, x + self->cellWidth, y + self->cellHeight);
        break;
    }
}

/* @implements main:02043818 ds canvasFillFrom
   Fills the area of one colour round a dot: column by column, each piece to the left and right is kept for later. When
   more than 512 are waiting the rest stays as it is. */
void canvasFillFrom(Canvas *self, s32 *from)
{
    FillStack stack;
    u16 point;
    u16 old = canvasGet(self, from[0], from[1]);

    if (old != self->colour) {
        stack.count = 0;
        if (!fillStackPush(&stack, (from[0] << 8) | from[1])) {
            return;
        }
        while (fillStackPop(&stack, &point) != 1) {
            u8 x = point >> 8;
            s32 y = (u8) point;
            BOOL left, right;

            while (y >= 0 && old == canvasGet(self, x, y)) {
                y--;
            }
            y++;
            right = FALSE;
            left = FALSE;
            while (y < self->height && old == canvasGet(self, x, y)) {
                canvasSet(self, x, y);
                if (x > 0) {
                    if (!left && old == canvasGet(self, x - 1, y)) {
                        if (!fillStackPush(&stack, ((x - 1) << 8) | y)) {
                            return;
                        }
                        left = TRUE;
                    } else if (left && old != canvasGet(self, x - 1, y)) {
                        left = FALSE;
                    }
                }
                if (x < self->width - 1) {
                    if (!right && old == canvasGet(self, x + 1, y)) {
                        if (!fillStackPush(&stack, ((x + 1) << 8) | y)) {
                            return;
                        }
                        right = TRUE;
                    } else if (right && old != canvasGet(self, x + 1, y)) {
                        right = FALSE;
                    }
                }
                y++;
            }
        }
    }
}

/* @implements main:0204396C ds canvasDraw
   Draws with the pen: a line from where it was last, also when it has just left the picture. */
void canvasDraw(Canvas *self, s32 x, s32 y)
{
    s32 toX, toY;

    if (touchIsDown() || touchIsPressed()) {
        toX = x - self->x;
        toY = y - self->y;
        if (canvasIsInside(self, x, y)) {
            if (!self->penDown) {
                canvasPaint(self, toX, toY);
            } else {
                lineWalk(self->penX, self->penY, toX, toY, (void *) self->plot, self);
            }
            self->penInside = TRUE;
        } else {
            if (self->penInside == TRUE) {
                lineWalk(self->penX, self->penY, toX, toY, (void *) self->plot, self);
            }
            self->penInside = FALSE;
        }
        self->penX = toX;
        self->penY = toY;
        self->penDown = TRUE;
    } else {
        self->penDown = FALSE;
        self->penInside = FALSE;
    }
}

/* @implements main:02043A14 ds canvasDrawTwice
   The same, but each stroke is drawn first with another colour and then with its own over it; the kept colour stays. */
void canvasDrawTwice(Canvas *self, s32 x, s32 y, u16 under)
{
    s32 toX, toY;
    u16 colour;

    self->keep = TRUE;
    colour = self->colour;
    if (touchIsDown() || touchIsPressed()) {
        toX = x - self->x;
        toY = y - self->y;
        if (canvasIsInside(self, x, y)) {
            if (!self->penDown) {
                self->colour = under;
                canvasPaint(self, toX, toY);
                self->colour = colour;
                canvasPaint(self, toX, toY);
            } else {
                self->colour = under;
                lineWalk(self->penX, self->penY, toX, toY, (void *) self->plot, self);
                self->colour = colour;
                lineWalk(self->penX, self->penY, toX, toY, (void *) self->plot, self);
            }
            self->penInside = TRUE;
        } else {
            if (self->penInside == TRUE) {
                self->colour = under;
                lineWalk(self->penX, self->penY, toX, toY, (void *) self->plot, self);
                self->colour = colour;
                lineWalk(self->penX, self->penY, toX, toY, (void *) self->plot, self);
            }
            self->penInside = FALSE;
        }
        self->penX = toX;
        self->penY = toY;
        self->penDown = TRUE;
    } else {
        self->penDown = FALSE;
        self->penInside = FALSE;
    }
    self->keep = FALSE;
}

/* @implements main:02043B10 ds canvasErase
   Draws with colour 0. */
void canvasErase(Canvas *self, s32 x, s32 y)
{
    u16 colour = self->colour;

    self->colour = 0;
    canvasDraw(self, x, y);
    self->colour = colour;
}

/* @implements main:02043B24 ds canvasFill
   Fills from a point of the screen; FALSE when it lies outside. */
BOOL canvasFill(Canvas *self, s32 x, s32 y)
{
    s32 at[2];

    if (canvasIsInside(self, x, y)) {
        canvasFromScreen(self, x, y, &at[0], &at[1]);
        canvasFillFrom(self, at);
        return TRUE;
    }
    return FALSE;
}

/* @implements main:02043B5C ds canvasPickColour */
BOOL canvasPickColour(Canvas *self, s32 x, s32 y, u16 *colour)
{
    s32 at[2];

    if (canvasIsInside(self, x, y)) {
        canvasFromScreen(self, x, y, &at[0], &at[1]);
        *colour = canvasGet(self, at[0], at[1]);
        return TRUE;
    }
    return FALSE;
}

/* @implements main:02043B98 ds canvasLoadPixels
   Paints a picture of one dot to each cell, in tiles. */
void canvasLoadPixels(Canvas *self, u8 *pixels)
{
    s32 stride = self->columns >> 3;
    u16 colour = self->colour;

    for (s32 j = 0; j < self->rows; j++) {
        for (s32 i = 0; i < self->columns; i++) {
            self->colour = tilePixel(i, j, pixels, stride);
            canvasSetCell(self, i * self->cellWidth, j * self->cellHeight);
        }
    }
    self->colour = colour;
}

/* @implements main:02043BF8 ds canvasUnpack
   The same from lines of two dots to a byte, the left one in the lower half. */
void canvasUnpack(Canvas *self, u8 *packed)
{
    s32 colour = self->colour;

    for (s32 j = 0; j < self->rows; j++) {
        for (s32 i = 0; i < self->columns; i += 2) {
            u8 two = *packed++;
            s32 x, y;

            self->colour = two & 0xF;
            x = i * self->cellWidth;
            y = j * self->cellHeight;
            canvasSetCell(self, x, y);
            self->colour = (two >> 4) & 0xF;
            canvasSetCell(self, x + self->cellWidth, y);
        }
    }
    self->colour = colour;
}

/* @implements main:02043C6C ds canvasPack
   Writes the picture as such lines and gives their length, or 0 when there is not more room than they need. */
s32 canvasPack(Canvas *self, u8 *packed, s32 room)
{
    s32 count;

    if (room < self->columns * self->rows >> 1) {
        return 0;
    }
    count = 0;
    for (s32 y = 0; y < self->height; y += self->cellHeight) {
        for (s32 x = 0; x < self->width; x += self->cellWidth * 2) {
            u8 left = canvasGet(self, x, y);
            u8 right = canvasGet(self, x + self->cellWidth, y);

            packed[count++] = (u8) (right << 4) | (left & 0xF);
        }
    }
    return count;
}

/* @implements main:02043CE8 ds canvasSavePixels
   Writes the picture as tiles of one dot to each cell. */
s32 canvasSavePixels(Canvas *self, u8 *pixels, s32 room)
{
    s32 stride = self->columns >> 3;
    s32 count;

    if (room < self->columns * self->rows >> 1) {
        return 0;
    }
    count = 0;
    for (s32 j = 0; j < self->rows; j++) {
        for (s32 i = 0; i < self->columns; i++) {
            count++;
            pixelSet(i, j, pixels, stride, canvasGet(self, i * self->cellWidth, j * self->cellHeight));
        }
    }
    return count >> 1;
}

/* @implements main:02043D58 ds fillStackPush
   Gives 2, or 0 when the stack is full. */
BOOL fillStackPush(FillStack *self, u16 point)
{
    if (self->count < FILL_SIZE) {
        self->points[self->count] = point;
        self->count++;
        return 2;
    }
    return 0;
}

/* @implements main:02043D7C ds fillStackPop
   Gives 2, or 1 when the stack is empty. */
BOOL fillStackPop(FillStack *self, u16 *point)
{
    if (self->count != 0) {
        self->count--;
        *point = self->points[self->count];
        return 2;
    }
    return 1;
}

}
