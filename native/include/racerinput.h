/* racerinput.h: what the racing code keeps for the racer it is updating: the buttons and stick,
 * whether a player's pad or the computer sets them, and the values its vehicle moves by. All are
 * set anew for each racer in each tick.
 */
#ifndef RACERINPUT_H
#define RACERINPUT_H

#include "game.h"
#include "racepath.h"

extern f32 gRacerMaxHeight;              /* the height above which a plane is pushed down */
extern Camera *gRacerCamera;          /* the racer's camera */
extern Transform gRacerTransform;        /* a transform to build matrices from */
extern s32 gRacerButtons;              /* buttons held */
extern s32 gRacerButtonsPressed;              /* buttons pressed in this tick */
extern s32 gRacerButtonsReleased;              /* buttons released in this tick */
extern s32 gRacerStickX;              /* stick x */
extern s32 gRacerStickY;              /* stick y */
extern s32 gHoverCameraRisesFast;
extern s32 gRacerCountdown;              /* ticks until the race starts, 0 when it runs */
extern f32 gRaceOpeningTime;
extern f32 gRacerPushX;              /* what a collision moved the racer by */
extern f32 gRacerPushZ;
extern u16 gRacerSurfaceSound;           /* of the landing, 0: none */
extern u16 gRacerSurfaceVolume;
extern s32 gRacerTurnYaw;              /* the yaw to lean to */
extern s32 gRacerTurnRoll;              /* the roll to lean to */
extern s32 gRacerPlayer;              /* the player whose racer it is, -1 for the computer */
extern const f32 *gRacerStats;           /* acceleration, by the speed */
extern f32 gRacerGravity;              /* weight */
extern f32 gRacerHandling;              /* handling */
extern f32 gMagnetVelX;
extern f32 gMagnetVelZ;
extern s8 gRacerTalkState;
extern s8 gRacersBrake;               /* the racer is stopped */
extern s16 gCameraFlight;
extern s32 gRacerViews;              /* which screen layout: 0 for one player */

#endif
