/* transitionflags.c: whether the transitions between scenes may run, and whether one does. */
#include "game.h"

extern s32 gTransitionsOff;
extern u16 gTransitionTicks;
extern u16 gTransitionHold;
extern s8 gTransitionCovers;

/* @implements 0x800C0170 us transitionsDisable
   WHAT IT DOES: keeps new transitions from starting
   HOW: a flag
   WAITS: no
   entry: nothing; exit: nothing */
void transitionsDisable(void) {
    gTransitionsOff = 1;
}

/* @implements 0x800C0180 us transitionsEnable
   WHAT IT DOES: lets transitions start again
   HOW: a flag
   WAITS: no
   entry: nothing; exit: nothing */
void transitionsEnable(void) {
    gTransitionsOff = 0;
}

/* @implements 0x800C018C us transitionActive
   WHAT IT DOES: tells whether a transition is on the screen
   HOW: it runs, or it stays after that and covers what is drawn. There is no `return`: the ROM leaves the
        result of the last test in v0, where the callers read it, and has no move at the end, which every
        text with a `return` gives. Another compiler needs `return active;` here
   WAITS: no
   entry: nothing; exit: 1 or 0 */
s32 transitionActive(void) {
    s32 active;

    active = gTransitionTicks || (gTransitionHold && gTransitionCovers);
    if (active != 0);                       /* a test that left no code */
}
