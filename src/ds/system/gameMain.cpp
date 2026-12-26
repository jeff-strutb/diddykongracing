/* gameMain.cpp: where the start code of the library enters the game. */
#include "ds.h"

extern "C" {

void gameRun(void);

#pragma optimize_for_size on

/* @implements main:02003000 ds gameMain */
void gameMain(void) {
    gameRun();
}

#pragma optimize_for_size off

}
