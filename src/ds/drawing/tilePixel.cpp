/* tilePixel.cpp: one dot of a picture that is kept in tiles. */
#include "ds.h"

extern "C" {

/* @implements main:020430A8 ds tilePixel
   tiles of 8 by 8 dots with 16 colours, two dots in a byte, the left one low */
u8 tilePixel(s32 x, s32 y, const u8 *tiles, s32 perRow) {
    u16 tile = ((x >> 3) + (y >> 3) * perRow) * 64;
    s32 row = (y & 7) * 8;
    u16 dot = row + (x & 7);
    u16 at = (tile + dot) >> 1;

    if ((x + 1) & 1)
        return tiles[at] & 0xF;
    return (tiles[at] >> 4) & 0xF;
}

}
