/* entry.c: the hand-written function of entry.s in C: the program's first instructions.
 */
#include "ultra.h"

#define BSS_SIZE 0x41490

extern u32 gBssStart[];         /* the first thing in .bss */

void bootMain(void);

/* @draft 0x80000400 us programStart
   WHAT IT DOES: clears .bss and starts the game
   HOW: 8 bytes at a time. In C the last step is a call; the assembly sets the stack pointer to
   gCameras, below which the first stack lies, and jumps. sp is no value C can set
   WAITS: no
   entry: nothing; exit: never */
void programStart(void) {
    u32 *word;
    s32 left;

    word = gBssStart;
    left = BSS_SIZE;
    do {
        left -= 8;
        word[0] = 0;
        word[1] = 0;
        word += 2;
    } while (left != 0);
    bootMain();
}
