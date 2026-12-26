/* itemname.cpp: the names of the things a balloon gives. */
#include "ds.h"

extern "C" {

/* @implements main:02028560 ds itemGetNameText
   the text for each of the twenty; the missile's for all else */
s32 itemGetNameText(s32 item)
{
    switch (item) {
    case 1: return 0x12B3;
    case 2: return 0x12B4;
    case 3: return 0x12B5;
    case 4: return 0x12B6;
    case 5: return 0x12B7;
    case 6: return 0x12B8;
    case 7: return 0x12B9;
    case 8: return 0x12BA;
    case 9: return 0x12BB;
    case 10: return 0x12BC;
    case 11: return 0x12BD;
    case 12: return 0x12BE;
    case 13: return 0x12BF;
    case 14: return 0x12C0;
    case 15: return 0x12C1;
    case 16: return 0x12C2;
    case 17: return 0x12C3;
    case 18: return 0x12C4;
    case 19: return 0x12C5;
    case 20: return 0x12C6;
    }
    return 0x12B3;
}

}
