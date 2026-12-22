/* crash.c: what happens when the program crashes: a thread of its own notes the registers, the
 * stack and what the objects' code did last in a file "CORE" on the controller pak; the next start
 * shows it page by page. Only with a cheat that turns it on.
 */
#include "game.h"

#define CHEAT_CRASH_DUMP 0x08000000
#define EVENT_BREAK 2
#define EVENT_FAULT 8
#define PI_PRIORITY 150
#define NOTES 3
#define STACK_BYTES 512
#define HISTORY 512
#define ALL_INTERRUPTS 0xFF01
#define THREAD_INTERRUPTS 0x6C01
#define PAGE_FRAMES 60
#define NO_NOTE -1
#define CAUSE_MEMORY -1                 /* not a fault: the allocator gave up */

/* the file: the thread, its stack, the history of objects */
#define DUMP_SIZE 2048
#define DUMP_STACK 512
#define DUMP_HISTORY 1024

typedef struct {
    char *name[NOTES];
} CrashNames;

extern u64 gCrashStack[0x200];
extern OSThread gCrashThread;
extern OSMesgQueue gCrashQueue;
extern OSMesg gCrashMsgs[8];
extern OSMesg gCrashPiMsgs[8];
extern OSMesgQueue gCrashPiQueue;
extern OSThread gCrashSavedThread;      /* the dump read back */
extern s32 gCrashSavedStack[STACK_BYTES / 4];
extern u16 gCrashSavedHistory[HISTORY];
extern s32 gCrashNotes[NOTES];          /* which object is being set up, moved, drawn */
extern s32 gCrashFound;                 /* -1: not looked for yet */
extern s32 gCrashPage;
extern s32 gCrashPageTime;
extern CrashNames gCrashNoteNames;           /* setup, control, print */

void piCreateManager(OSPri priority, OSMesgQueue *queue, OSMesg *messages, s32 count);
s16 *objectLogGet(s32 *newest, s32 *count);
s32 pakOpen(s32 pad);
s32 pakFinish(s32 pad);
s32 pakDeleteFile(s32 pad, s32 file);
s32 pakFindFile(s32 pad, char *name, char *extension, s32 *file);
s32 pakReadFile(s32 pad, s32 file, void *data, s32 size);
s32 pakWriteFile(s32 pad, s32 file, char *name, char *extension, void *data, s32 size);
s32 menuActiveCodes(void);
OSThread *__osGetActiveQueue(void);
void osStopThread(OSThread *thread);
s32 printText(const char *format, ...);
void printSetPosition(u16 x, u16 y);

void crashThreadMain(void *arg);
void crashOpenInterrupts(void);
void crashStopThreads(void);
void crashSaveFault(void);

/* @implements 0x800B6F50 us crashStartThread
   WHAT IT DOES: starts the thread that waits for a crash
   HOW: at the highest priority; no object is noted yet
   WAITS: no
   entry: nothing; exit: it runs */
void crashStartThread(void) {
    s32 i;

    osCreateThread(&gCrashThread, 0, crashThreadMain, NULL, &gCrashStack[ARRLEN(gCrashStack)], 255);
    osStartThread(&gCrashThread);
    for (i = 0; i < NOTES; i++) {
        gCrashNotes[i] = NO_NOTE;
    }
}

/* @implements 0x800B6FC4 us crashThreadMain
   WHAT IT DOES: waits for a fault or a break, then saves what is known
   HOW: with the cheat on; saving does not come back once a thread has stopped
   WAITS: for messages, for ever
   entry: nothing; exit: never */
void crashThreadMain(void *arg) {
    s32 msg;
    s32 events = 0;

    osCreateMesgQueue(&gCrashQueue, gCrashMsgs, ARRLEN(gCrashMsgs));
    osSetEventMesg(OS_EVENT_FAULT, &gCrashQueue, (OSMesg) EVENT_FAULT);
    osSetEventMesg(OS_EVENT_CPU_BREAK, &gCrashQueue, (OSMesg) EVENT_BREAK);
    piCreateManager(PI_PRIORITY, &gCrashPiQueue, gCrashPiMsgs, ARRLEN(gCrashPiMsgs));
    while (TRUE) {
        osRecvMesg(&gCrashQueue, (OSMesg *) &msg, OS_MESG_BLOCK);
        if (menuActiveCodes() & CHEAT_CRASH_DUMP) {
            events |= msg;
            if ((events & EVENT_FAULT) || (events & EVENT_BREAK)) {
                events &= ~EVENT_FAULT;
                crashOpenInterrupts();
                crashStopThreads();
                crashSaveFault();
            }
        }
    }
}

/* @implements 0x800B70D0 us crashOpenInterrupts
   WHAT IT DOES: lets only the interrupts through that the idle thread needs for the pak
   HOW: changes the status saved for the thread of priority 0
   WAITS: no
   entry: the list of threads; exit: that thread's status register */
void crashOpenInterrupts(void) {
    OSThread *thread;

    thread = __osGetActiveQueue();
    while (thread->priority != -1) {
        if (thread->priority == 0) {
            thread->context.sr &= ~ALL_INTERRUPTS;
            thread->context.sr |= THREAD_INTERRUPTS;
            break;
        }
        thread = thread->tlnext;
    }
}

/* @implements 0x800B7144 us crashStopThreads
   WHAT IT DOES: stops the game's threads
   HOW: all with priorities 1 to 127
   WAITS: no
   entry: the list of threads; exit: they are stopped */
void crashStopThreads(void) {
    OSThread *thread;

    thread = __osGetActiveQueue();
    while (thread->priority != -1) {
        if (thread->priority > 0 && thread->priority < 128) {
            osStopThread(thread);
        }
        thread = thread->tlnext;
    }
}

/* @draft 0x800B71B0 us crashSaveFault
   WHAT IT DOES: writes the thread that faulted to the pak
   HOW: its registers with the notes in place of three floats, 512 bytes of its stack, and the
   history of objects newest first; then stops for good
   WAITS: never ends when a thread has faulted
   entry: the list of threads; exit: the file CORE */
void crashSaveFault(void) {
    OSThread *thread;
    u8 dump[DUMP_SIZE];
    s32 unused;
    s32 i;
    s32 index;
    s32 count;
    s16 *history;

    thread = __osGetActiveQueue();
    while (thread->priority != -1) {
        if (thread->priority > 0 && thread->priority < 128) {
            if ((thread->flags & 2) || (thread->flags & 1)) {
                break;
            }
        }
        thread = thread->tlnext;
    }
    if (thread->priority != -1) {
        thread->context.fp0.f.f_odd = gCrashNotes[0];
        thread->context.fp0.f.f_even = gCrashNotes[1];
        thread->context.fp2.f.f_odd = gCrashNotes[2];
        bcopy(thread, dump, sizeof(OSThread));
        bcopy((void *) (u32) thread->context.sp, dump + DUMP_STACK, STACK_BYTES);
        history = objectLogGet(&index, &count);
        for (i = 0; i < count; i++) {
            ((s16 *) (dump + DUMP_HISTORY))[i] = history[index];
            index--;
            if (index < 0) {
                index += count;
            }
        }
        pakWriteFile(0, -1, "CORE", "", dump, DUMP_SIZE);
        while (TRUE) {}
    }
}

/* @draft 0x800B7460 us crashSaveMemory
   WHAT IT DOES: with the cheat on, writes to the pak that the allocator had no room
   HOW: made up registers: who asked, how much and the colour, the cause -1; then stops for good
   WAITS: never ends with the cheat on
   entry: who asked, size, colour; exit: the file CORE */
void crashSaveMemory(u32 address, s32 size, u32 colour) {
    OSThread thread;
    u8 dump[DUMP_SIZE];
    s32 i;
    s32 index;
    s16 *history;

    if (menuActiveCodes() & CHEAT_CRASH_DUMP) {
        bzero(&thread, sizeof(OSThread));
        thread.context.pc = address;
        thread.context.fp0.f.f_odd = gCrashNotes[0];
        thread.context.fp0.f.f_even = gCrashNotes[1];
        thread.context.fp2.f.f_odd = gCrashNotes[2];
        thread.context.a0 = size;
        thread.context.a1 = colour;
        thread.context.cause = CAUSE_MEMORY;
        bcopy(&thread, dump, sizeof(OSThread));
        bzero(dump + DUMP_STACK, STACK_BYTES);
        history = objectLogGet(&index, &size);
        for (i = 0; i < size; i++) {
            ((s16 *) (dump + DUMP_HISTORY))[i] = history[index];
            index--;
            if (index < 0) {
                index += size;
            }
        }
        pakWriteFile(0, -1, "CORE", "", dump, DUMP_SIZE);
        while (TRUE) {}
    }
}

/* @implements 0x800B76B8 us crashNoteObject
   WHAT IT DOES: notes which object the game is busy with, for the dump
   HOW: one number each for setting up, moving and drawing
   WAITS: no
   entry: 0 to 2, the object's number or -1; exit: gCrashNotes */
void crashNoteObject(s32 kind, s32 object) {
    if (kind >= 0 && kind < NOTES) {
        gCrashNotes[kind] = object;
    }
}

/* @implements 0x800B76DC us crashLoad
   WHAT IT DOES: looks for a dump of an earlier crash on the pak, once
   HOW: reads it and deletes the file
   WAITS: for the pak
   entry: nothing; exit: 1 when there was one, else 0 */
s32 crashLoad(void) {
    s32 file;
    s32 unused;
    u8 dump[DUMP_SIZE];

    if (gCrashFound != -1) {
        return gCrashFound;
    }
    gCrashFound = FALSE;
    if (pakOpen(0) == 0) {
        if (pakFindFile(0, "CORE", "", &file) == 0) {
            if (pakReadFile(0, file, dump, DUMP_SIZE) == 0) {
                bcopy(dump, &gCrashSavedThread, sizeof(OSThread));
                bcopy(dump + DUMP_STACK, gCrashSavedStack, STACK_BYTES);
                bcopy(dump + DUMP_HISTORY, gCrashSavedHistory, sizeof(gCrashSavedHistory));
                gCrashFound = TRUE;
            }
        }
    }
    pakFinish(0);
    if (gCrashFound) {
        pakDeleteFile(0, file);
    }
    return gCrashFound;
}

/* @implements 0x800B77D4 us crashTurnPage
   WHAT IT DOES: goes on to the next page of the crash screen after a second
   HOW: counts frames
   WAITS: no
   entry: frames passed; exit: gCrashPage */
void crashTurnPage(s32 updateRate) {
    gCrashPageTime += updateRate;
    if (gCrashPageTime > PAGE_FRAMES) {
        gCrashPageTime = 0;
        gCrashPage++;
    }
}

/* @draft 0x800B7810 us crashPrint
   WHAT IT DOES: prints a page of the crash screen
   HOW: the registers, three pages of stack, the history, then from the start again. The third
   page of stack reads 64 bytes past its end, into the history
   WAITS: no
   entry: the dump, gCrashPage; exit: text on the debug print */
void crashPrint(void) {
    s32 unused;
    CrashNames names;
    s32 i;
    s32 j;
    s32 named;
    s32 *stack;
    u16 *history;

    names = gCrashNoteNames;
    named = FALSE;
    printSetPosition(16, 32);
    switch ((u32) gCrashPage) {
        case 0:
            gCrashNotes[0] = gCrashSavedThread.context.fp0.f.f_odd;
            gCrashNotes[1] = gCrashSavedThread.context.fp0.f.f_even;
            gCrashNotes[2] = gCrashSavedThread.context.fp2.f.f_odd;
            if (gCrashSavedThread.context.cause == CAUSE_MEMORY) {
                printText(" epc\t\t0x%08x\n", gCrashSavedThread.context.pc);
                printText(" cause\t\tmmAlloc(%d,0x%8x)\n", (u32) gCrashSavedThread.context.a0,
                          (u32) gCrashSavedThread.context.a1);
                for (i = 0; i < NOTES; i++) {
                    if (gCrashNotes[i] != NO_NOTE) {
                        if (!named) {
                            named = TRUE;
                            printText(" object\t\t");
                        }
                        printText("%s %d ", names.name[i], gCrashNotes[i]);
                    }
                }
                printText("\n");
                printText("\n\n\n\n\n\n\n\n\n\n\n\n\n\n");
            } else {
                printText(" Fault in thread %d\n", gCrashSavedThread.id);
                printText(" epc\t\t0x%08x\n", gCrashSavedThread.context.pc);
                printText(" cause\t\t0x%08x\n", gCrashSavedThread.context.cause);
                printText(" sr\t\t0x%08x\n", gCrashSavedThread.context.sr);
                printText(" badvaddr\t0x%08x\n", gCrashSavedThread.context.badvaddr);
                for (i = 0; i < NOTES; i++) {
                    if (gCrashNotes[i] != NO_NOTE) {
                        if (!named) {
                            named = TRUE;
                            printText(" object\t\t");
                        }
                        printText("%s %d ", names.name[i], gCrashNotes[i]);
                    }
                }
                printText("\n");
                printText(" at 0x%08x v0 0x%08x v1 0x%08x\n", (u32) gCrashSavedThread.context.at,
                          (u32) gCrashSavedThread.context.v0, (u32) gCrashSavedThread.context.v1);
                printText(" a0 0x%08x a1 0x%08x a2 0x%08x\n", (u32) gCrashSavedThread.context.a0,
                          (u32) gCrashSavedThread.context.a1, (u32) gCrashSavedThread.context.a2);
                printText(" a3 0x%08x t0 0x%08x t1 0x%08x\n", (u32) gCrashSavedThread.context.a3,
                          (u32) gCrashSavedThread.context.t0, (u32) gCrashSavedThread.context.t1);
                printText(" t2 0x%08x t3 0x%08x t4 0x%08x\n", (u32) gCrashSavedThread.context.t2,
                          (u32) gCrashSavedThread.context.t3, (u32) gCrashSavedThread.context.t4);
                printText(" t5 0x%08x t6 0x%08x t7 0x%08x\n", (u32) gCrashSavedThread.context.t5,
                          (u32) gCrashSavedThread.context.t6, (u32) gCrashSavedThread.context.t7);
                printText(" s0 0x%08x s1 0x%08x s2 0x%08x\n", (u32) gCrashSavedThread.context.s0,
                          (u32) gCrashSavedThread.context.s1, (u32) gCrashSavedThread.context.s2);
                printText(" s3 0x%08x s4 0x%08x s5 0x%08x\n", (u32) gCrashSavedThread.context.s3,
                          (u32) gCrashSavedThread.context.s4, (u32) gCrashSavedThread.context.s5);
                printText(" s6 0x%08x s7 0x%08x t8 0x%08x\n", (u32) gCrashSavedThread.context.s6,
                          (u32) gCrashSavedThread.context.s7, (u32) gCrashSavedThread.context.t8);
                printText(" t9 0x%08x gp 0x%08x sp 0x%08x\n", (u32) gCrashSavedThread.context.t9,
                          (u32) gCrashSavedThread.context.gp, (u32) gCrashSavedThread.context.sp);
                printText(" s8 0x%08x ra 0x%08x\n\n", (u32) gCrashSavedThread.context.s8,
                          (u32) gCrashSavedThread.context.ra);
            }
            break;
        case 1:
        case 2:
        case 3:
            stack = &gCrashSavedStack[(gCrashPage - 1) * 48];
            for (i = 0; i < 16; i++) {
                printText("   %08x %08x %08x\n", stack[0], stack[16], stack[32]);
                stack++;
            }
            break;
        case 4:
            history = &gCrashSavedHistory[(gCrashPage - 4) * 128];
            for (i = 0; i < 16; i++) {
                printText("  ");
                for (j = 0; j < 8; j++) {
                    printText("%04x ", *history);
                    history++;
                }
                printText("\n");
            }
            break;
        case 5:
            gCrashPage = 0;
            break;
    }
}

/* @draft 0x800B7D10 us crashStackPointer
   WHAT IT DOES: the caller's stack pointer
   HOW: the address just past the locals
   WAITS: no
   entry: nothing; exit: the pointer; its caller's return address lies 20 bytes on */
void *crashStackPointer(void) {
    s32 local[2];

    return &local[2];
}
