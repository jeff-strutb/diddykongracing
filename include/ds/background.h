/* background.h: the picture layers of both screens: up to four Bg of one screen in a BgSet. */
#ifndef BACKGROUND_H
#define BACKGROUND_H
#include "ds.h"

/* flags of a layer */
enum {
    BG_ON = 1,
    BG_SCROLLS_X = 2, BG_SCROLLS_Y = 4,         /* one more column or row is kept at the edge */
    BG_WIDE = 8, BG_HIGH = 0x10,                /* the hardware's map is 64 characters wide, high */
    BG_256 = 0x20,                              /* 256 colours */
    BG_FIXED = 0x40,                            /* its offset is not set */
    BG_DRAWN = 0x80                             /* its map is made by the game (DrawnBg) */
};

typedef u16 BgBlock[4][4];

typedef struct { u16 width, height; u16 block[1]; } BgMap;      /* in blocks */
typedef struct { s32 count; BgBlock block[1]; } BgBlocks;
typedef struct { u32 count; u8 data[1]; } BgChars;

/* a layer in its file */
typedef struct {
    u8 flags;
    u8 priority;
    u8 pad02[2];
    BgBlocks *blocks;                           /* 04 */
    BgChars *chars;                             /* 08 */
    BgMap *map;                                 /* 0C */
    fx32 speed;                                 /* 10: how far it moves when the screen moves by one */
    s16 x, y;                                   /* 14 */
} BgDesc;                                       /* 0x18 */

typedef struct { s32 id; u16 *palette; BgDesc desc[4]; } BgList;       /* 0x68 */

struct Bg {
    virtual void moveUp();                      /* +00: by one row of characters */
    virtual void moveDown();                    /* +04 */
    virtual void moveLeft();                    /* +08 */
    virtual void moveRight();                   /* +0C */
    virtual void fillTop();                     /* +10: the row that comes in at the top, */
    virtual void fillBottom();                  /* +14 */
    virtual void fillLeft();                    /* +18 */
    virtual void fillRight();                   /* +1C */
    virtual void drawRow();                     /* +20: and into the hardware with it */
    virtual void drawColumn();                  /* +24 */
    virtual void findPlace();                   /* +28 */
    virtual void allocScreen();                 /* +2C */
    virtual void loadChars();                   /* +30 */
    virtual void freeMemory();                  /* +34 */
    virtual Bg *destroy();                      /* +38 */
    virtual Bg *del();                          /* +3C */
    virtual void setup(BgDesc *desc, s32 layer, s32 screen);    /* +40 */
    virtual void scroll(fx32 x, fx32 y);        /* +44 */
    virtual void step();                        /* +48 */
    virtual void flush();                       /* +4C */
    u8 flags;                                   /* 04 */
    u8 priority;                                /* 05 */
    BgBlocks *blocksFile;                       /* 08 */
    BgChars *charsFile;                         /* 0C */
    BgMap *mapFile;                             /* 10 */
    fx32 speed;                                 /* 14 */
    s16 offsetX, offsetY;                       /* 18 */
    BgBlock *blocks;                            /* 1C */
    u8 *chars;                                  /* 20 */
    u16 *map;                                   /* 24 */
    s32 screenOffset;                           /* 28 */
    s32 charOffset;                             /* 2C */
    s32 screenBase;                             /* 30 */
    s32 charBase;                               /* 34 */
    s32 colourMode;                             /* 38 */
    s32 sizeMode;                               /* 3C */
    s32 charSize;                               /* 40 */
    u32 charCount;                              /* 44 */
    s32 blockCount;                             /* 48 */
    s32 layer;                                  /* 4C: 0 to 3 */
    s32 screen;                                 /* 50: 0 main, 1 sub */
    u16 *rowPlace;                              /* 54: where the new row goes, NULL none */
    u16 *columnPlace;                           /* 58 */
    u16 column[64];                             /* 5C */
    u16 row[64];                                /* DC */
    s32 width, height;                          /* 15C: of the hardware's map, in characters */
    s32 rowLength, columnLength;                /* 164 */
    s32 mapWidth, mapHeight;                    /* 16C: in blocks */
    s32 lastX, lastY;                           /* 174: the place that is drawn */
    s32 x, y;                                   /* 17C: the place wanted */
    _Bool drawn;                                /* 184 */
    s32 blockX, blockX2;                        /* 188: block at the left and at the right edge */
    s32 blockY, blockY2;                        /* 190 */
    s32 subX, subX2;                            /* 198: the character in that block */
    s32 subY, subY2;                            /* 1A0 */
    s32 firstChar;                              /* 1A8 */
    s32 charBytes;                              /* 1AC */
};                                              /* 1B0 */

/* a layer with more characters than fit into the hardware: they are loaded as they come into sight, each place of the
   33 x 25 on the screen having its own */
struct WideBg : Bg {
    u16 columnChars[64];                        /* 1B0 */
    u16 rowChars[64];                           /* 230 */
    u8 *charBits;                               /* 2B0: for every character of the blocks its palette and turns */
    s32 placeX, placeX2;                        /* 2B4: 0 to 32 */
    s32 placeY, placeY2;                        /* 2BC: 0 to 24 */
};                                              /* 2C4 */

struct DrawnBg : Bg {
    u16 *screenMap;                             /* 1B0 */
    _Bool dirty;                                /* 1B4 */
};                                              /* 1B8 */

typedef struct {
    s32 id;                                     /* 00: the number of its backdrop */
    Bg *bg[4];                                  /* 04 */
    fx32 x, y;                                  /* 14 */
} BgSet;

#endif
