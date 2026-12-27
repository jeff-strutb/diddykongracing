/* cutscenemenu.c: plays a list of cutscenes one after the other, and says what comes after them. */
#include "menuscreens.h"

extern const s8 *gCutsceneList;               /* the one that plays; three bytes each */
extern s32 gCutsceneAtEnd;              /* what the loop answers when the list is over, */
extern s32 gCutsceneOnStart;            /* when A or START is pressed (0: cannot), */
extern s32 gCutsceneOnBack;             /* and when B is (0: cannot) */
extern s8 *gCutscenePortraits;          /* characters shown at the left, -1 at the end; or 0 */
extern s32 gCutsceneIsIntro;            /* it started at the first of all lists: ends the music */
extern s16 gCutsceneMenuTextures[];                /* textures: the portraits */

/* @implements 0x8009ABD8 us cutsceneMenuSetList
   WHAT IT DOES: chooses the cutscenes to play and what follows them
   HOW: the lists stand one after the other, so number lists are passed over
   WAITS: no
   entry: the first list, the number, three answers, the portraits or 0; exit: the state */
void cutsceneMenuSetList(const s8 *list, s32 number, s32 atEnd, s32 onStart, s32 onBack, s8 *portraits) {
    s32 i;

    for (i = 0; i < number; i++) {
        while (*list != -1) {
            list += CUTSCENE_SIZE;
        }
        list++;
    }
    if (i == 0 && assetGet(CUTSCENE_TABLE) == list) {
        gCutsceneIsIntro = 1;
    } else {
        gCutsceneIsIntro = 0;
    }
    gCutsceneList = list;
    gCutsceneAtEnd = atEnd;
    gCutsceneOnStart = onStart;
    gCutsceneOnBack = onBack;
    gCutscenePortraits = portraits;
}

/* @implements 0x8009AC98 us cutsceneMenuInit
   WHAT IT DOES: loads the first cutscene of the list
   HOW: the portraits' textures only when there are portraits
   WAITS: no
   entry: gCutsceneList; exit: the screen's state */
void cutsceneMenuInit(void) {
    if (gCutscenePortraits != NULL) {
        menuTexturesLoad(gCutsceneMenuTextures);
        menuSetPortraits();
    }
    menuChangeScene(gCutsceneList[0], gCutsceneList[1], gCutsceneList[2]);
    gMenuDelay = 0;
    gMenuStage = 0;
}

/* @implements 0x8009ACFC us cutsceneMenuLoop
   WHAT IT DOES: goes on to the next cutscene when one is over, and draws the portraits,
        at the window's left edge
   HOW: actorsGetSignals says when; the buttons can end the list early
   WAITS: no
   entry: frames passed (not used); exit: 0 to stay, else what follows */
s32 cutsceneMenuLoop(s32 updateRate) {
    s32 i;
    s32 buttons;

    buttons = 0;
    if (!gMenuIgnoreInput) {
        for (i = 0; i < gMenuControllers; i++) {
            buttons |= joypadNew(i);
        }
    }
    if (actorsGetSignals()) {
        gCutsceneList += CUTSCENE_SIZE;
        if (gCutsceneList[0] >= 0) {
            menuChangeScene(gCutsceneList[0], gCutsceneList[1], gCutsceneList[2]);
        } else {
            if (gCutsceneIsIntro) {
                musicLock();
            }
            cutsceneMenuFree();
            return gCutsceneAtEnd;
        }
    }
    if (gCutsceneOnStart != 0 && (buttons & BUTTONS_ACCEPT)) {
        cutsceneMenuFree();
        return gCutsceneOnStart;
    }
    if (gCutsceneOnBack != 0 && (buttons & CONT_B)) {
        cutsceneMenuFree();
        return gCutsceneOnBack;
    }
    if (gCutscenePortraits != NULL) {
        gxAnchor(gMenuDlist++, GX_LEFT);
        for (i = 0; gCutscenePortraits[i] != -1; i++) {
            texturesDraw(&gMenuDlist, characterPortrait(gCutscenePortraits[i]), 24, (i * 44) + 16, 255, 255, 255, 255);
        }
        gxAnchor(gMenuDlist++, GX_CENTRE);
    }
    gMenuIgnoreInput = 0;
    return 0;
}

/* @implements 0x8009AF18 us cutsceneMenuFree
   WHAT IT DOES: frees the portraits' textures
   HOW: when there are portraits
   WAITS: no
   entry: nothing; exit: nothing */
void cutsceneMenuFree(void) {
    if (gCutscenePortraits != NULL) {
        menuTexturesFree(gCutsceneMenuTextures);
    }
}
