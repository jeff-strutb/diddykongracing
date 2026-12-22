/* boot.c: the program's start: the idle thread and the game's thread.
 */
#include "game.h"

#define MAIN_STACK_WORDS 1024

extern u8 gIdleStackTop[];                 /* the idle thread's stack ends here */
extern u64 gMainStack[MAIN_STACK_WORDS + 1];
extern OSThread gIdleThread;
extern OSThread gMainThread;

void gameThread(void *arg);
void osInitialize(void);
void debugPrintf(const char *format, ...);
void crashStartThread(void);

void bootIdle(void *arg);

/* @implements 0x80065D40 us bootMain
   WHAT IT DOES: the first C function: starts the system and the idle thread
   HOW: the entry stub jumps here with .bss cleared
   WAITS: no
   entry: nothing; exit: the idle thread runs */
void bootMain(void) {
    osInitialize();
    osCreateThread(&gIdleThread, 1, bootIdle, NULL, gIdleStackTop, 0);
    osStartThread(&gIdleThread);
}

/* @implements 0x80065D98 us bootIdle
   WHAT IT DOES: starts the crash thread and the game's thread, then idles
   HOW: clears the words at both ends of the game's stack for bootCheckStack
   WAITS: never ends
   entry: nothing; exit: never */
void bootIdle(void *arg) {
    crashStartThread();
    osCreateThread(&gMainThread, 3, gameThread, NULL, &gMainStack[MAIN_STACK_WORDS], 10);
    gMainStack[MAIN_STACK_WORDS] = 0;
    gMainStack[0] = 0;
    osStartThread(&gMainThread);
    osSetThreadPri(NULL, 0);
    while (TRUE) {}
}

/* @implements 0x80065E30 us bootCheckStack
   WHAT IT DOES: warns when the game's stack ran past one of its ends
   HOW: the words at the ends count together, once a frame; they differ when one was written over
   WAITS: no
   entry: gMainStack; exit: the counts, a message */
void bootCheckStack(void) {
    gMainStack[MAIN_STACK_WORDS]++;
    gMainStack[0]++;
    if (gMainStack[MAIN_STACK_WORDS] != gMainStack[0]) {
        debugPrintf("WARNING: Stack overflow/underflow!!!\n");
    }
}
