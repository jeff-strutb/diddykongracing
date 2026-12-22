/* sceneload.c: changes the scene behind a menu on a thread of its own, so that the menu keeps moving
 * while the level is read. A menu asks with sceneLoadStart, calls sceneLoadTick every frame, and waits
 * until sceneLoadPending says no.
 */
#include "ultra.h"

#define SCENE_THREAD_ID 30
#define SCENE_THREAD_PRIORITY 8
#define SCENE_STACK_WORDS 0x400
#define SCENE_MESSAGE 10
#define SCENE_DELAY 4                   /* frames between asking and loading */
#define NO_CHANGE -1

extern OSThread gSceneThread;
extern OSMesgQueue gSceneQueue;
extern OSMesg gSceneMessages[2];
extern u64 gSceneStack[SCENE_STACK_WORDS];
extern s32 gScenePending;
extern s32 gSceneLevel;
extern s32 gSceneCutscene;
extern s32 gSceneDelay;

void menuChangeScene(s32 level, s32 players, s32 cutscene);
void osStopThread(OSThread *thread);
void sceneThreadMain(void *arg);

/* @implements 0x800C7350 us menuSceneThreadStart
   WHAT IT DOES: makes the thread that loads scenes and starts it
   HOW: with a queue of two messages
   WAITS: no
   entry: nothing; exit: the thread waits for its message */
void menuSceneThreadStart(void) {
    osCreateMesgQueue(&gSceneQueue, gSceneMessages, 2);
    osCreateThread(&gSceneThread, SCENE_THREAD_ID, sceneThreadMain, NULL, &gSceneStack[SCENE_STACK_WORDS],
                   SCENE_THREAD_PRIORITY);
    osStartThread(&gSceneThread);
}

/* @implements 0x800C73BC us menuSceneThreadStop
   WHAT IT DOES: stops the thread that loads scenes
   HOW: by the system's call
   WAITS: no
   entry: nothing; exit: nothing more is loaded */
void menuSceneThreadStop(void) {
    osStopThread(&gSceneThread);
}

/* @implements 0x800C73E0 us sceneLoadPending
   WHAT IT DOES: says whether a scene is asked for and not there yet
   HOW: the flag is set by sceneLoadStart and cleared by the thread
   WAITS: no
   entry: nothing; exit: 1 or 0 */
s32 sceneLoadPending(void) {
    return gScenePending;
}

/* @implements 0x800C73F0 us sceneLoadTick
   WHAT IT DOES: lets a frame pass, and wakes the thread when the delay is over
   HOW: counts down to 0 once
   WAITS: no
   entry: nothing; exit: the message sent, or one frame less to go */
void sceneLoadTick(void) {
    if (gScenePending && gSceneDelay > 0) {
        gSceneDelay--;
        if (gSceneDelay == 0) {
            osSendMesg(&gSceneQueue, (OSMesg) SCENE_MESSAGE, OS_MESG_NOBLOCK);
        }
    }
}

/* @implements 0x800C7448 us sceneLoadDelayLeft
   WHAT IT DOES: gives the frames left before loading starts
   HOW: reads the counter; nothing calls it
   WAITS: no
   entry: nothing; exit: frames */
s32 sceneLoadDelayLeft(void) {
    return gSceneDelay;
}

/* @implements 0x800C7458 us sceneLoadStart
   WHAT IT DOES: asks for a scene to be loaded
   HOW: keeps what to load and starts the delay, unless another is still on its way
   WAITS: no
   entry: the level and its cutscene; exit: 1 when taken, 0 when not */
s32 sceneLoadStart(s32 level, s32 cutscene) {
    if (!gScenePending) {
        gSceneDelay = SCENE_DELAY;
        gSceneLevel = level;
        gSceneCutscene = cutscene;
        gScenePending = TRUE;
        return TRUE;
    }
    return FALSE;
}

/* @implements 0x800C74A0 us sceneThreadMain
   WHAT IT DOES: the thread: loads the scene that is asked for each time it is woken
   HOW: any other message is ignored
   WAITS: for a message, for ever
   entry: not used; exit: never */
void sceneThreadMain(void *arg) {
    s32 message = 0;

    while (TRUE) {
        osRecvMesg(&gSceneQueue, (OSMesg *) &message, OS_MESG_BLOCK);
        switch (message) {
            case SCENE_MESSAGE:
                menuChangeScene(gSceneLevel, NO_CHANGE, gSceneCutscene);
                gScenePending = FALSE;
                break;
        }
    }
}
