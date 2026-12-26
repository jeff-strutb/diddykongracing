/* statuspanel.cpp: puts up what the player has won in the adventure: the balloons and coins with their numbers, the
   pieces of the two amulets left and right, the keys, and the trophies of the four worlds. What he has not yet is drawn
   in the palette of shadows. */
#include "ds.h"
#include "nitro.h"
#include "statuspanel.h"

#define PALETTE_SHADOW 0xDBE

typedef struct { s16 cell[4]; } PieceCells;
typedef struct { s32 bit; s16 cell, palette; s32 x, y; } StatusKey;
typedef struct { s32 gold, silver, bronze; s16 cell, palette; s32 x, y; } StatusTrophy;

extern "C" {

extern const PieceCells amuletPieceCells[2];              /* right and left */
extern const StatusKey statusKeys[4];
extern const StatusTrophy statusTrophies[4];
extern u8 gameProgress[];                         /* the progress in the adventure */

void textFromNumber(s32 number, u16 *to);
s32 progressGetBalloons(void *progress);              /* coins */
s32 progressGetCoins(void *progress);              /* balloons */
s32 progressHasKey(void *progress, s32 bit);
s32 progressWorldIs(void *progress, s32 bits);
s32 progressCountTtAmulet(void *progress);              /* pieces of the amulet on the left */
s32 progressCountWorlds(void *progress);              /* and on the right */

/* @implements main:0204D9B0 ds statusPanelInit */
StatusPanel *statusPanelInit(StatusPanel *self, SpriteGroup *sprites, s32 screen)
{
    u16 text[6];
    s32 i;

    self->sprites = sprites;
    self->screen = screen;
    self->balloon = spriteListAddAt(self->sprites, 0xBBC, 0xBBD, 0x73, 0x1C, self->screen);
    spriteSetFrame(self->balloon, 4);
    textFromNumber(progressGetCoins(gameProgress), text);
    self->balloonText = spriteListAddTextAt(self->sprites, text, 2, 0x80, 0x18, self->screen);
    self->coin = spriteListAddAt(self->sprites, 0xC37, 0xC38, 0x75, 0xA7, self->screen);
    textFromNumber(progressGetBalloons(gameProgress), text);
    self->coinText = spriteListAddTextAt(self->sprites, text, 2, 0x87, 0xA0, self->screen);

    PieceCells right = amuletPieceCells[0];
    for (i = 0; i < progressCountWorlds(gameProgress); i++) {
        self->rightPieces[i] = spriteListAddAt(self->sprites, right.cell[i], 0xD0D, 0xDC, 0x60, self->screen);
    }
    for (; i < 4; i++) {
        self->rightPieces[i] = spriteListAddAt(self->sprites, right.cell[i], PALETTE_SHADOW, 0xDC, 0x60, self->screen);
    }

    PieceCells left = amuletPieceCells[1];
    for (i = 0; i < progressCountTtAmulet(gameProgress); i++) {
        self->leftPieces[i] = spriteListAddAt(self->sprites, left.cell[i], 0xD0E, 0x24, 0x60, self->screen);
    }
    for (; i < 4; i++) {
        self->leftPieces[i] = spriteListAddAt(self->sprites, left.cell[i], PALETTE_SHADOW, 0x24, 0x60, self->screen);
    }

    for (s32 k = 0; k < 4; k++) {
        self->keys[k] = spriteListAddAt(self->sprites, statusKeys[k].cell,
                                      progressHasKey(gameProgress, statusKeys[k].bit) ? statusKeys[k].palette
                                                                                   : PALETTE_SHADOW,
                                      statusKeys[k].x, statusKeys[k].y, self->screen);
    }

    for (s32 k = 0; k < 4; k++) {
        s32 trophy = -1;

        if (progressWorldIs(gameProgress, statusTrophies[k].gold)) {
            trophy = 0x12E0;
        } else if (progressWorldIs(gameProgress, statusTrophies[k].silver)) {
            trophy = 0x12DF;
        } else if (progressWorldIs(gameProgress, statusTrophies[k].bronze)) {
            trophy = 0x12DE;
        }
        self->worlds[k] = spriteListAddAt(self->sprites, statusTrophies[k].cell,
                                        trophy == -1 ? PALETTE_SHADOW : statusTrophies[k].palette, statusTrophies[k].x,
                                        statusTrophies[k].y, self->screen);
        if (trophy == -1) {
            self->trophies[k] = spriteListAddAt(self->sprites, 0x12DE, PALETTE_SHADOW, statusTrophies[k].x, statusTrophies[k].y,
                                              self->screen);
        } else {
            self->trophies[k] = spriteListAddAt(self->sprites, trophy, 0x12E5, statusTrophies[k].x, statusTrophies[k].y,
                                              self->screen);
        }
    }
    MI_CpuFill8(self->clearedWords, 0, sizeof(self->clearedWords));
    self->setFlag = TRUE;
    self->clearedFirst = 0;
    self->clearedSecond = 0;
    return self;
}

/* @implements main:0204DC60 ds statusPanelDestroy */
StatusPanel *statusPanelDestroy(StatusPanel *self)
{
    SPRITE_DROP(self->balloon)
    SPRITE_DROP(self->balloonText)
    SPRITE_DROP(self->coin)
    SPRITE_DROP(self->coinText)
    for (s32 i = 0; i < 4; i++) {
        SPRITE_DROP(self->leftPieces[i])
    }
    for (s32 i = 0; i < 4; i++) {
        SPRITE_DROP(self->rightPieces[i])
    }
    for (s32 i = 0; i < 4; i++) {
        SPRITE_DROP(self->keys[i])
    }
    for (s32 i = 0; i < 4; i++) {
        SPRITE_DROP(self->worlds[i])
        SPRITE_DROP(self->trophies[i])
    }
    return self;
}

/* @implements main:0204DD28 ds statusPanelSetCoins */
void statusPanelSetCoins(StatusPanel *self, s32 coins)
{
    u16 text[6];

    textFromNumber(coins, text);
    if (self->coinText != NULL) {
        self->coinText->destroy();
    }
    self->coinText = spriteListAddTextAt(self->sprites, text, 2, 0x87, 0xA0, self->screen);
}

}
