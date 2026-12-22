/* sceneload.c: changes the scene behind a menu while the menu keeps moving. A menu asks with
 * sceneLoadStart, calls sceneLoadTick every tick, and waits until sceneLoadPending says no. Loading
 * takes no time; the delay before it is the one the menus were made for.
 */
#include "game.h"

#define SCENE_DELAY 4                   /* the console's frames between asking and loading */
#define NO_CHANGE -1

extern s32 gScenePending;
extern s32 gSceneLevel;
extern s32 gSceneCutscene;
extern s32 gSceneDelay;                 /* ticks until it is loaded */

/* @implements 0x800C73E0 us sceneLoadPending
   WHAT IT DOES: says whether a scene is asked for and not there yet
   HOW: the flag is set by sceneLoadStart and cleared by sceneLoadTick
   WAITS: no
   entry: nothing; exit: 1 or 0 */
s32 sceneLoadPending(void) {
    return gScenePending;
}

/* @implements 0x800C73F0 us sceneLoadTick
   WHAT IT DOES: lets a tick pass, and loads the scene when the delay is over
   HOW: counts down to 0 once. The scene is still pending while it is loaded, by which menuChangeScene
   knows that the menu's drawing of this tick is to stay
   WAITS: no
   entry: nothing; exit: the scene is there, or one tick less to go */
void sceneLoadTick(void) {
    if (gScenePending && gSceneDelay > 0) {
        gSceneDelay--;
        if (gSceneDelay == 0) {
            menuChangeScene(gSceneLevel, NO_CHANGE, gSceneCutscene);
            gScenePending = FALSE;
        }
    }
}

/* sceneLoadCancel: the scene that is asked for is not wanted any more */
void sceneLoadCancel(void) {
    gScenePending = FALSE;
}

/* @implements 0x800C7458 us sceneLoadStart
   WHAT IT DOES: asks for a scene to be loaded
   HOW: keeps what to load and starts the delay, unless another is still on its way
   WAITS: no
   entry: the level and its cutscene; exit: 1 when taken, 0 when not */
s32 sceneLoadStart(s32 level, s32 cutscene) {
    if (!gScenePending) {
        gSceneDelay = tickCount(SCENE_DELAY);
        gSceneLevel = level;
        gSceneCutscene = cutscene;
        gScenePending = TRUE;
        return TRUE;
    }
    return FALSE;
}
