/* racerinput.h: what the racing code keeps for the racer it is updating: the buttons and stick,
 * whether a player's pad or the computer sets them, and the values its vehicle moves by. All are
 * globals of racing/racer.c, set anew for each racer in each frame.
 */
#ifndef RACERINPUT_H
#define RACERINPUT_H

#include "game.h"

#define BUTTON_A 0x8000
#define BUTTON_B 0x4000
#define BUTTON_Z 0x2000
#define BUTTON_R 0x0010

extern f32 gRacerMaxHeight;              /* the height above which a plane is pushed down */
extern Camera *gRacerCamera;          /* the racer's camera */
extern Transform gRacerTransform;        /* a transform to build matrices from */
extern s32 gRacerButtons;              /* buttons held */
extern s32 gRacerButtonsPressed;              /* buttons pressed in this frame */
extern s32 gRacerButtonsReleased;              /* buttons released in this frame */
extern s32 gRacerStickX;              /* stick x */
extern s32 gRacerStickY;              /* stick y */
extern s32 gHoverCameraRisesFast;
extern s32 gRacerCountdown;              /* frames until the race starts, 0 when it runs */
extern f32 gRaceOpeningTime;
extern f32 gRacerPushX;              /* what a collision moved the racer by */
extern f32 gRacerPushZ;
extern s16 gRacerSurfaceSound;
extern s32 gRacerTurnYaw;              /* the yaw to lean to */
extern s32 gRacerTurnRoll;              /* the roll to lean to */
extern s32 gRacerPlayer;              /* the player whose racer it is, -1 for the computer */
extern f32 *gRacerStats;             /* acceleration, by the speed */
extern f32 gRacerGravity;              /* weight */
extern f32 gRacerHandling;              /* handling */
extern f32 gMagnetVelX;
extern f32 gMagnetVelZ;
extern s8 gRacerTalkState;
extern s8 gRacersBrake;               /* the racer is stopped */
extern s16 gCameraFlight;
extern s32 gRacerViews;              /* which screen layout: 0 for one player */

/* A racer's row of the misc table 20, its boost's flame: 0x80 bytes */
typedef struct {
    u8 flame_0[0x70];
    u8 state;                   /* 0x70 */
    f32 strength;               /* 0x74 */
    u8 flame_78[8];
} BoostFlame;

/* Angles wrap at a full turn: brings a difference of two back to half a turn either way */
#define WRAP_ANGLE(angle)      \
    if ((angle) > 0x8000) {    \
        (angle) -= 0xFFFF;     \
    }                          \
    if ((angle) < -0x8000) {   \
        (angle) += 0xFFFF;     \
    }

#endif
