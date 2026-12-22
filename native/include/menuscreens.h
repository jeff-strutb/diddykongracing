/* menuscreens.h: the screens between and after the races (vehicle choice, pause, end of a race,
 * trophy races, ghosts, cutscenes, credits), the talks in the hub, and the textures, input and
 * settings all menus use. The numbers are indices of gMenuText.
 */
#ifndef MENUSCREENS_H
#define MENUSCREENS_H

#include "menucalls.h"
#include "level.h"

#define TEXT_RETURN 5
#define TEXT_ENTER_INITIALS 8
#define TEXT_BEST_TIME 9
#define TEXT_BEST_LAP 10
#define TEXT_SILVER_COIN 11
#define TEXT_CHALLENGE 13
#define TEXT_TRY_AGAIN 23
#define TEXT_SELECT_TRACK 24
#define TEXT_RETURN_TO_LOBBY 25
#define TEXT_SELECT_CHARACTER 26
#define TEXT_SAVE_GHOST 27
#define TEXT_QUIT 28
#define TEXT_RACE_ORDER 31
#define TEXT_RANKINGS 33
#define TEXT_TROPHY_RACE 70
#define TEXT_CANCEL 85
#define TEXT_CONTINUE 98
#define TEXT_PLEASE_WAIT 124
#define TEXT_RESTART_RACE 126
#define TEXT_RESTART_CHALLENGE 127
#define TEXT_ABANDON_CHALLENGE 128
#define TEXT_QUIT_TROPHY_RACE 129
#define TEXT_QUIT_TROPHY_RACE_SURE 130
#define TEXT_QUIT_GAME 131
#define TEXT_QUIT_GAME_SURE 132
#define TEXT_PAUSE_OPTIONS 133
#define TEXT_OK 134
#define TEXT_ROUND_ONE 138              /* four of them */

/* the question whether to quit: gMenuConfirm */
#define CONFIRM_NONE 0
#define CONFIRM_OK 1
#define CONFIRM_CANCEL 2

#define WINDOW_MENU 7                   /* the text window of these menus */
#define ALIGN_CENTRE 12

#define VEHICLE_CAR 0
#define VEHICLE_HOVERCRAFT 1
#define VEHICLE_PLANE 2

#define RACE_BOSS 8                     /* race types */
#define RACE_CHALLENGE 0x40

#define TROPHY_ROUNDS 4
#define TROPHY_TABLE 26                 /* assetGet: six levels to a world */
#define CUTSCENE_TABLE 25
#define ALPHABET_SIZE 31

#define GHOSTS 6

/* a list of cutscenes: three bytes each, a level, its players and its cutscene; -1 ends it */
#define CUTSCENE_SIZE 3

extern s8 gTrackVehicles[4];                /* the vehicle of each player */
extern s32 gTracksMode;                  /* 0 in the adventure, 1 in the tracks mode */
extern s32 gTrackLevel;                  /* which entry of LevelReturn is asked for */
extern s32 gMenuNextLevelSet;
extern s32 gMenuNextLevel;                  /* the level to load */
extern s32 gMenuChoice;                  /* each screen's own */
extern f32 gMenuModelStretch;                  /* how high models are drawn */
extern s8 gTrophyFromLobby;
extern u32 gMenuButtons[5];             /* buttons just pressed, the last of all together */
extern s16 gMenuStickNewY[5];           /* the sticks as steps, up is above 0 */
#define gMenuButtonsAll (&gMenuButtons[4])
#define gMenuStickNewYAll (&gMenuStickNewY[4])
extern s16 gLevelNameSounds[];                /* the sound that says a level's name, -1 */
extern MenuTexture *gPortraits[];       /* the portraits by character */
extern char gNameAlphabet[];               /* the letters of names */
extern s32 gTrophyWorld;                  /* the world of the trophy race, 0 outside one */
extern s32 gTrophyRound;                  /* its round */
extern s16 gPostRaceTextures[];                /* textures of the menus after a race */
extern s16 gPostRaceSprites[];                /* their sprites */

/* what a menu after a race offers */
extern char *gPostRaceOptions[9];
extern s32 gPostRaceOptionCount;                  /* how many */
extern s32 gPakController;                  /* the chosen one, also of the pause menu */
extern s32 gMenuConfirm;                  /* the CONFIRM_ state */

/* trackvehicle.c */

/* pausemenu.c */

/* postrace.c */

/* racetally.c */

/* nameentry.c */

/* trophyrace.c */

/* trophyrankings.c */

/* ghostmenu.c */

/* cutscenemenu.c */

/* credits.c */

/* menustate.c */

/* menuassets.c */

/* dialoguemenus.c */

/* menusettings.c */

/* the calls menucalls.h does not have */

#endif
