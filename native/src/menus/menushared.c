/* menushared.c: what several menu screens share: the arrows and icons they draw, and the buttons
 * and sticks of all controllers.
 */
#include "menuselect.h"

/* @implements 0x8008E45C us menuSetPairTextures
   WHAT IT DOES: gives three pictures their textures, two pieces each
   HOW: numbers 24 to 29
   WAITS: no
   entry: nothing; exit: nothing */
void menuSetPairTextures(void) {
    gCarPicture[0].texture = gMenuTextures[24];
    gCarPicture[1].texture = gMenuTextures[25];
    gHovercraftPicture[0].texture = gMenuTextures[26];
    gHovercraftPicture[1].texture = gMenuTextures[27];
    gPlanePicture[0].texture = gMenuTextures[28];
    gPlanePicture[1].texture = gMenuTextures[29];
}

/* @implements 0x8008E4B0 us menuSetArrowTextures
   WHAT IT DOES: gives the four arrows their textures
   HOW: numbers 60 to 63
   WAITS: no
   entry: nothing; exit: nothing */
void menuSetArrowTextures(void) {
    gArrowUp[0].texture = gMenuTextures[61];
    gArrowRight[0].texture = gMenuTextures[60];
    gArrowDown[0].texture = gMenuTextures[63];
    gArrowLeft[0].texture = gMenuTextures[62];
}

/* @implements 0x8008E4EC us menuReadControllers
   WHAT IT DOES: works out which buttons were pressed in this frame, for each player and for all
   HOW: those held now and not in the frame before; while input is ignored A, B and START count as
        held, so that one must let go of them first
   WAITS: no
   entry: nothing; exit: gMenuButtons, gMenuStickNewX and gMenuStickNewY */
void menuReadControllers(void) {
    s32 i;
    u32 held[PLAYERS + 1];

    if (gMenuIgnoreInput == 0) {
        for (i = 0; i <= ALL_PLAYERS; i++) {
            held[i] = 0;
            gMenuStickNewX[i] = 0;
            gMenuStickNewY[i] = 0;
        }
        for (i = 0; i < PLAYERS; i++) {
            held[i] = joypadHeld(i);
            gMenuStickNewX[i] = gMenuStickX[i];
            gMenuStickNewY[i] = gMenuStickY[i];
            if (i < gMenuControllers) {
                held[ALL_PLAYERS] |= held[i];
                gMenuStickNewX[ALL_PLAYERS] += gMenuStickX[i];
                gMenuStickNewY[ALL_PLAYERS] += gMenuStickY[i];
            }
        }
        for (i = 0; i <= ALL_PLAYERS; i++) {
            gMenuButtons[i] = held[i] & ~gMenuButtonsHeld[i];
            gMenuButtonsHeld[i] = held[i];
        }
    } else {
        for (i = 0; i <= ALL_PLAYERS; i++) {
            gMenuButtonsHeld[i] = CONT_A | CONT_B | CONT_START;
            gMenuButtons[i] = 0;
            gMenuStickNewX[i] = 0;
            gMenuStickNewY[i] = 0;
        }
    }
}
