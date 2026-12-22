/* transitionflags.c: whether the transitions between scenes may run, and whether one does. */
#include "game.h"

extern s32 gTransitionsOff;
extern u16 gTransitionTicks;
extern u16 gTransitionHold;
extern s8 gTransitionCovers;

/* transitionsDisable
   WHAT IT DOES: keeps new transitions from starting
   HOW: a flag
   entry: nothing; exit: nothing */
void transitionsDisable(void) {
    gTransitionsOff = 1;
}

/* transitionsEnable
   WHAT IT DOES: lets transitions start again
   HOW: a flag
   entry: nothing; exit: nothing */
void transitionsEnable(void) {
    gTransitionsOff = 0;
}

/* transitionActive
   WHAT IT DOES: tells whether a transition is on the screen
   HOW: it runs, or it stays after that and covers what is drawn
   entry: nothing; exit: 1 or 0 */
s32 transitionActive(void) {
    return (gTransitionTicks || (gTransitionHold && gTransitionCovers)) != 0;
}
