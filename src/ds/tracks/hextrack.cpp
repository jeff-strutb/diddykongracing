/* hextrack.cpp: the track that the player draws himself, laid on six-sided cells: which cell is under the pen, how two
   cells lie to each other, the packed form of a drawn track, and the little picture made of it, piece by piece. A cell
   is 16 points wide and a row 5 high; cells with odd y stand half a cell to the right. */
#include "ds.h"
#include "nitro.h"

extern "C" {

typedef struct { s32 x, y; } HexCell;

enum { HEX_UP_LEFT, HEX_UP_RIGHT, HEX_DOWN_LEFT, HEX_DOWN_RIGHT, HEX_UP, HEX_DOWN };

#define HEX_FIELD 0x88                          /* the field under the pen, in points */
#define HEX_PIECES_MOST 85
#define ABS(x) (((x) ^ ((x) >> 31)) - ((x) >> 31))

/* a drawn track, packed */
typedef struct {
    u8 count;                                   /* 0 */
    u8 pad1;
    u8 x, y;                                    /* 2: the first cell */
    u8 directions[1];                           /* 4: 3 bits for each piece, the way on from it */
} HexPacked;

/* the picture a track is drawn in */
typedef struct {
    u16 *pixels;                                /* 00 */
    s32 width, height;                          /* 04, 08 */
    s32 boxWidth, boxHeight;                    /* 0C, 10: what may be drawn on */
    s32 left, top;                              /* 14, 18 */
    u16 *sheet;                                 /* 1C: the pieces, 16 beside each other */
    u16 colours[256];                           /* 20: one for each row of the picture */
} HexCanvas;

#define SHEET_WIDTH 256
#define PIECE_WIDTH 16
#define PIECE_HEIGHT 10
#define SHEET_SHADE 240                         /* where the shade of a piece begins */
#define PIECE_INK 0x83FF

extern s8 hexPieces[6][6];                     /* the piece for the way in and the way out, -1 for none */
extern u8 hexCorners[PIECE_HEIGHT][PIECE_WIDTH];        /* the corners of a cell: 1, 2, 4, 8 belong to neighbours */
extern s32 hexScenes[4];
extern s16 hexOwner;
extern struct { s16 count, next; } hexSceneState;

fx32 fxWrap(long x, long from, long to);
u16 colourMix(u16 a, u16 b, fx32 part);
void *assetGet(s32 file);
s32 bitsRead(u8 *bits, s32 at, s32 count, s32 how);
void imageMakeBackground(u16 *pixels, s32 width, s32 height, u16 colour, s32 a, s32 b, s32 c, s32 d);
void imageMakeSprite(u16 *pixels, s32 width, s32 height, s32 a, s32 b, s32 clear);

void hexCellCentre(s32 x, s32 y, fx32 *outX, fx32 *outY);
void hexCanvasLoadColours(HexCanvas *self);

s32 divideS32(s32 a, s32 b);
s32 remainderS32(s32 a, s32 b);

/* @implements main:02059AF8 ds hexPiece */
s32 hexPiece(s32 from, s32 to)
{
    return hexPieces[0][to + from * 6];
}

/* @implements main:02059B08 ds hexOpposite */
s32 hexOpposite(s32 direction)
{
    switch (direction) {
    case HEX_UP_LEFT:
        return HEX_DOWN_RIGHT;
    case HEX_UP_RIGHT:
        return HEX_DOWN_LEFT;
    case HEX_DOWN_LEFT:
        return HEX_UP_RIGHT;
    case HEX_DOWN_RIGHT:
        return HEX_UP_LEFT;
    case HEX_UP:
        return HEX_DOWN;
    case HEX_DOWN:
        return HEX_UP;
    }
    return -1;
}

/* @implements main:02059B44 ds hexPieceIsEven
   the three straight pieces and the two bends that lie the same on both sides */
BOOL hexPieceIsEven(s32 piece)
{
    switch (piece) {
    case 2:
    case 3:
    case 4:
    case 5:
    case 14:
    case 15:
    case 22:
    case 23:
    case 26:
    case 27:
        return TRUE;
    }
    return FALSE;
}

/* @implements main:02059B8C ds hexBlockIsMarked
   blocks of the built track that get a flag of their own */
BOOL hexBlockIsMarked(s32 block)
{
    switch (block) {
    case 30:
    case 32:
    case 34:
    case 36:
    case 38:
    case 40:
    case 42:
    case 44:
    case 46:
    case 48:
    case 50:
    case 52:
        return TRUE;
    }
    return FALSE;
}

/* @implements main:02059BD4 ds hexCellAt
   the cell under a point of the field; while the pen moves the cell it was in reaches farther, so that it does not
   flicker between two */
void hexCellAt(s32 x, s32 y, BOOL moving, HexCell *from, HexCell *out)
{
    s32 inX, column, row, left, top;
    u8 corner;
    fx32 reach, dx, dy;

    if (x < 0 || x > HEX_FIELD || y < 0 || y > HEX_FIELD) {
        out->x = from->x;
        out->y = from->y;
        return;
    }
    column = divideS32(x + 9, PIECE_WIDTH);
    row = divideS32(y + 6, PIECE_HEIGHT) * 2;
    inX = remainderS32(x + 9, PIECE_WIDTH);
    corner = hexCorners[remainderS32(y + 6, PIECE_HEIGHT)][inX];
    if (corner & 1) {
        column--;
        row--;
    } else if (corner & 2) {
        row--;
    } else if (corner & 4) {
        column--;
        row++;
    } else if (corner & 8) {
        row++;
    }
    if (!moving || (from->x == -1 && from->y == -1)) {
        out->x = column;
        out->y = row;
        return;
    }
    left = from->x * PIECE_WIDTH;
    top = from->y * 5;
    if (from->y & 1)
        left += 8;
    reach = FX_MulFunc(0xA000, 0xE66);
    dy = ((y + 6) - (top + 5)) << 12;
    left += 8;
    dx = ((x + 9) - left) << 12;
    if (FX_MUL(dx, dx) + FX_MUL(dy, dy) < FX_MUL(reach, reach)) {
        out->x = from->x;
        out->y = from->y;
        return;
    }
    out->x = column;
    out->y = row;
}

/* @implements main:02059D60 ds hexDirection
   from one cell towards another; -1 for the same */
s32 hexDirection(HexCell *from, HexCell *to)
{
    fx32 fromX, fromY, toX, toY;

    hexCellCentre(from->x, from->y, &fromX, &fromY);
    fromX = FX_MulFunc(fromX, 0x10);
    fromY = FX_MulFunc(fromY, 0xA);
    hexCellCentre(to->x, to->y, &toX, &toY);
    toX = FX_MulFunc(toX, 0x10);
    toY = FX_MulFunc(toY, 0xA);
    if (toX > fromX && toY > fromY)
        return HEX_DOWN_RIGHT;
    if (toX > fromX && toY < fromY)
        return HEX_UP_RIGHT;
    if (toX < fromX && toY > fromY)
        return HEX_DOWN_LEFT;
    if (toX < fromX && toY < fromY)
        return HEX_UP_LEFT;
    if (toX == fromX && toY > fromY)
        return HEX_DOWN;
    if (toX == fromX && toY < fromY)
        return HEX_UP;
    return -1;
}

/* @implements main:02059E20 ds hexStep */
void hexStep(HexCell *from, s32 direction, HexCell *to)
{
    to->x = from->x;
    to->y = from->y;
    switch (direction) {
    case HEX_UP:
        to->y -= 2;
        break;
    case HEX_DOWN:
        to->y += 2;
        break;
    case HEX_DOWN_RIGHT:
        to->y++;
        if (from->y & 1)
            to->x++;
        break;
    case HEX_DOWN_LEFT:
        to->y++;
        if (!(from->y & 1))
            to->x--;
        break;
    case HEX_UP_LEFT:
        to->y--;
        if (!(from->y & 1))
            to->x--;
        break;
    case HEX_UP_RIGHT:
        to->y--;
        if (from->y & 1)
            to->x++;
        break;
    }
}

/* @implements main:02059EAC ds hexAreNeighbours */
BOOL hexAreNeighbours(HexCell *a, HexCell *b)
{
    if (a->x == b->x && ABS(a->y - b->y) == 2)
        return TRUE;
    if (!(a->y & 1)) {
        if (a->x >= b->x && a->x - b->x <= 1 && ABS(b->y - a->y) == 1)
            return TRUE;
    } else if (b->x >= a->x && b->x - a->x <= 1 && ABS(b->y - a->y) == 1) {
        return TRUE;
    }
    return FALSE;
}

/* @implements main:02059F10 ds hexCellCentre
   in cells, not in points */
void hexCellCentre(s32 x, s32 y, fx32 *outX, fx32 *outY)
{
    fx32 centreX = x << 12;
    fx32 centreY = y << 11;

    if (y & 1)
        centreX += 0xC00;
    *outX = centreX + 0x800;
    *outY = centreY + 0x800;
}

static inline s32 hexPrevious(s32 i, s32 count)
{
    return fxWrap(i - 1, 0, count - 1);
}

/* @implements main:02059F34 ds hexUnpackPieces
   the piece in each cell of a packed track, by the ways of the cell before and of its own */
BOOL hexUnpackPieces(HexPacked *packed, s32 *pieces)
{
    s32 directions[HEX_PIECES_MOST];
    s32 count = packed->count;

    if (count > HEX_PIECES_MOST)
        return FALSE;
    for (s32 i = 0; i < count; i++)
        directions[i] = bitsRead(packed->directions, i * 3, 3, 0);
    for (s32 i = 0; i < count; i++)
        pieces[i] = hexPiece(hexOpposite(directions[hexPrevious(i, count)]), directions[i]);
    return TRUE;
}

/* @implements main:02059FA8 ds hexUnpackCells */
BOOL hexUnpackCells(HexPacked *packed, HexCell *cells)
{
    HexCell cell, next;
    s32 count = packed->count;

    if (count > HEX_PIECES_MOST)
        return FALSE;
    cell.x = packed->x;
    cell.y = packed->y;
    for (s32 i = 0; i < count; i++) {
        cells[i].x = cell.x;
        cells[i].y = cell.y;
        hexStep(&cell, bitsRead(packed->directions, i * 3, 3, 0), &next);
        cell.x = next.x;
        cell.y = next.y;
    }
    return TRUE;
}

/* @implements main:0205A008 ds hexCanvasInit */
HexCanvas *hexCanvasInit(HexCanvas *self, u16 *pixels, s32 width, s32 height, s32 boxWidth, s32 boxHeight, s32 left, s32 top)
{
    self->pixels = pixels;
    self->width = width;
    self->height = height;
    self->boxWidth = boxWidth;
    self->boxHeight = boxHeight;
    self->left = left;
    self->top = top;
    hexCanvasLoadColours(self);
    self->sheet = (u16 *) assetGet(0xFB5);
    return self;
}

/* @implements main:0205A038 ds hexCanvasSetColour
   one colour for all rows */
void hexCanvasSetColour(HexCanvas *self, u16 colour)
{
    MIi_CpuClear16(colour, self->colours, sizeof(self->colours));
}

/* @implements main:0205A04C ds hexCanvasLoadColours */
void hexCanvasLoadColours(HexCanvas *self)
{
    MIi_CpuCopy16(assetGet(0xFA1), self->colours, sizeof(self->colours));
}

/* @implements main:0205A068 ds hexCanvasPlace
   the corner of a cell in the picture */
void hexCanvasPlace(HexCanvas *self, s32 x, s32 y, s32 *outX, s32 *outY)
{
    *outX = x * PIECE_WIDTH;
    *outY = y * 5;
    if (y & 1)
        *outX += 8;
    *outX += self->left - 9;
    *outY += self->top - 6;
}

/* @implements main:0205A09C ds hexCanvasClip
   the part of a piece that lies in the box */
void hexCanvasClip(HexCanvas *self, s32 x, s32 y, s32 *outLeft, s32 *outRight, s32 *outTop, s32 *outBottom)
{
    s32 left, right, top, bottom;

    left = self->left - x;
    if (left < 0)
        left = 0;
    right = self->boxWidth + self->left - x;
    if (right > PIECE_WIDTH)
        right = PIECE_WIDTH;
    top = self->top - y;
    if (top < 0)
        top = 0;
    bottom = self->boxHeight + self->top - y;
    if (bottom > PIECE_HEIGHT)
        bottom = PIECE_HEIGHT;
    *outLeft = left;
    *outRight = right;
    *outTop = top;
    *outBottom = bottom;
}

#pragma thumb off

/* @implements main:0205A0DC ds hexCanvasDrawPiece
   draws a piece into its cell in the colours of the rows; below 1 the part lets the shade through */
void hexCanvasDrawPiece(HexCanvas *self, s32 x, s32 y, s32 piece, fx32 part)
{
    s32 atX, atY, left, right, top, bottom;
    u16 *shades, *inks, *colours;

    hexCanvasPlace(self, x, y, &atX, &atY);
    hexCanvasClip(self, atX, atY, &left, &right, &top, &bottom);
    shades = self->sheet + SHEET_SHADE;
    inks = self->sheet + piece * PIECE_WIDTH;
    colours = self->colours;
    for (s32 row = top; row < bottom; row++) {
        s32 line = atY + row;
        u16 *to;
        u16 colour = colours[line];
        to = self->pixels;
        to += left + (atX + self->width * line);
        u16 *shade = shades + (left + row * SHEET_WIDTH);
        u16 *ink = inks + (left + row * SHEET_WIDTH);
        s32 count = right - left + 1;

        if (part < FX_ONE) {
            while (--count) {
                u16 inked = *ink++;
                u16 shaded = *shade++;
                if (inked == PIECE_INK)
                    *to = colourMix(colour, shaded, part) | 0x8000;
                to++;
            }
        } else {
            while (--count) {
                if (*ink++ == PIECE_INK)
                    *to = colour | 0x8000;
                to++;
            }
        }
    }
}

/* @implements main:0205A268 ds hexCanvasClearCell */
void hexCanvasClearCell(HexCanvas *self, s32 x, s32 y)
{
    s32 atX, atY, left, right, top, bottom;
    s32 column;
    u16 *line, *to;

    hexCanvasPlace(self, x, y, &atX, &atY);
    hexCanvasClip(self, atX, atY, &left, &right, &top, &bottom);
    line = self->pixels + (left + (atX + self->width * (atY + top)));
    for (s32 row = top; row < bottom; row++) {
        to = line;
        line += self->width;
        for (column = left; column < right; column++) {
            u8 corner = hexCorners[row][column];
            if (corner == 0 || (corner & 0x40))
                *to = 0;
            to++;
        }
    }
}

#pragma thumb on

/* @implements main:0205A360 ds hexCanvasFill */
void hexCanvasFill(HexCanvas *self, u32 colour)
{
    if (colour == 0)
        MIi_CpuClearFast(0, self->pixels, self->width * self->height * 2);
    else
        MIi_CpuClearFast(colour << 16 | colour, self->pixels, self->width * self->height * 2);
}

/* @implements main:0205A390 ds hexCanvasOutline */
void hexCanvasOutline(HexCanvas *self, s32 a, s32 b, s32 c, s32 d, u16 colour)
{
    imageMakeBackground(self->pixels, self->width, self->height, colour, a, b, c, d);
}

/* @implements main:0205A3B4 ds hexCanvasShrink
   a small copy; both steps go by the new width, so it must be a square one */
BOOL hexCanvasShrink(HexCanvas *self, u16 *out, s32 width, s32 height)
{
    fx32 y, stepX, stepY;

    stepX = FX_Div(self->width, width);
    stepY = FX_Div(self->height, width);
    y = 0;

    for (s32 row = 0; row < height; row++) {
        fx32 x = 0;
        for (s32 column = 0; column < width; column++) {
            s32 fromX = x >> 12, fromY = y >> 12;
            out[row * width + column] = self->pixels[fromX + self->width * fromY];
            x += stepX;
        }
        y += stepY;
    }
    return TRUE;
}

/* @implements main:0205A440 ds hexCanvasMakeIcon
   the picture as the tiles of an icon */
void hexCanvasMakeIcon(HexCanvas *self, s32 tiles, s32 palette)
{
    u16 small[64 * 64];

    hexCanvasShrink(self, small, 64, 64);
    imageMakeSprite(small, 64, 64, tiles, palette, 0x7C1F);
}

/* @implements main:0205A4AC ds hexOwnerGet
   the player whose turn it is to draw, -1 at first */
s32 hexOwnerGet(void)
{
    return hexOwner;
}

/* @implements main:0205A4B8 ds hexOwnerIs */
BOOL hexOwnerIs(s32 player)
{
    return player == hexOwner ? TRUE : FALSE;
}

/* @implements main:0205A4CC ds hexOwnerSet */
void hexOwnerSet(s32 player)
{
    hexOwner = player;
}

/* @implements main:0205A4D8 ds hexSceneReset */
void hexSceneReset(void)
{
    hexSceneState.next = 0;
    hexSceneState.count = 0;
}

/* @implements main:0205A4E8 ds hexSceneNext
   the next of the four scenes of this mode in turn; counts how many there were */
s32 hexSceneNext(void)
{
    s32 now = hexScenes[hexSceneState.next];

    hexSceneState.next = fxWrap(hexSceneState.next + 1, 0, 3);
    hexSceneState.count++;
    return now;
}

/* @implements main:0205A518 ds hexSceneCount */
s32 hexSceneCount(void)
{
    return hexSceneState.count;
}

}
