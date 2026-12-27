/* menuselect.h: the screens before a race: the characters, the kind of game, the save file, the
 * track and how it is raced.
 */
#ifndef MENUSELECT_H
#define MENUSELECT_H

#include "menucalls.h"
#include "level.h"
#include "racers.h"

#define PLAYERS 4
#define ALL_PLAYERS 4                   /* the entry after the players': all of them together */

/* menu numbers menu.h does not have */
#define MENU_FILE_SELECT 6
#define MENU_TRACK_SELECT 15
#define MENU_GAME_SELECT 19
#define MENU_TROPHY_ROUND 20
#define MENU_CREDITS 25
#define MENU_CAUTION 28

#define LEVEL_CHARACTER_SELECT 22
#define LEVEL_GAME_SELECT 39

#define TUNE_SELECT 26

#define TEXTURE_PANEL 67

#define TEXT_BEST_TIME 9
#define TEXT_BEST_LAP 10
#define WINDOW_MENU 7                   /* the text window of these menus */
#define ALIGN_CENTRE 12

#define VEHICLE_CAR 0
#define VEHICLE_PLANE 2

#define RACE_BOSS 8                     /* race types */
#define RACE_CHALLENGE 0x40

#define TROPHY_TABLE 26                 /* assetGet: six levels to a world */
#define CUTSCENE_TABLE 25

/* gCodesOn: a bit for each magic code */
#define CODE_CREDITS 0x400
#define CODE_SAME_CHARACTER 0x400000
#define CODE_TWO_PLAYER_ADVENTURE 0x1000000
#define CODE_EXTRA_BALLOON 0x4000000
#define CODE_ROM_CHECKSUM 0x10000000

/* A part of a level's flags, GameState.courseFlags */
#define COURSE_VISITED 1
#define COURSE_WON 2
#define COURSE_SILVER_COINS 4

#define FLAG_SECOND_ADVENTURE 4         /* of GameState.cutsceneFlags */

/* A place on the character select screen: 14 bytes. The lists name the places the stick leads to,
   the best first; -1 ends each. */
typedef struct SelectPlace {
    s8 up[2];                   /* 0x00 */
    s8 down[2];                 /* 0x02 */
    s8 left[4];                 /* 0x04 */
    s8 right[4];                /* 0x08 */
    s16 character;              /* 0x0C  whose place it is */
} SelectPlace;

/* A character's part of the music while it is faded: 4 bytes */
typedef struct SelectTune {
    s8 character;               /* 0x00  -1: none */
    s8 timer;                   /* 0x01  frames until it starts */
    s16 volume;                 /* 0x02 */
} SelectTune;

/* What is shown of a save file: 12 bytes */
typedef struct FileInfo {
    u8 second;                  /* 0x00  of the second adventure */
    u8 used;                    /* 0x01 */
    u16 balloons;               /* 0x02 */
    char name[8];               /* 0x04 */
} FileInfo;

/* A panel on the screen and its text: 16 bytes */
typedef struct MenuBox {
    s16 x, y;                   /* 0x00 */
    s16 width, height;          /* 0x04 */
    s16 borderWidth, borderHeight; /* 0x08 */
    s16 textX, textY;           /* 0x0C  from its place */
} MenuBox;

extern s32 gTracksMode;                  /* 0 in the adventure, 1 in the tracks mode */
extern s32 gMenuNextLevelSet;
extern s32 gMenuNextLevel;                  /* the level to load */
extern f32 gMenuModelStretch;                  /* how high models are drawn */
extern s8 gTrophyFromLobby;
extern s16 gLevelNameSounds[];                /* the sound that says a level's name, -1 */
extern s32 gTrophyWorld;                  /* the world of the trophy race, 0 outside one */
extern s32 gTrophyRound;                  /* its round */

extern s32 gCodesKnown;                 /* a bit for each code found */
extern s32 gCodesOn;                    /* a bit for each code switched on */

extern u32 gMenuButtons[PLAYERS + 1];   /* pressed in this frame */
extern u32 gMenuButtonsHeld[PLAYERS + 1];
extern s16 gMenuStickNewX[PLAYERS + 1];
extern s16 gMenuStickNewY[PLAYERS + 1];

extern s8 gSelectJoined[PLAYERS];
extern s8 gSelectPlayerPlace[8];
extern s8 gRacerCharacters[8];          /* the characters of the next race */
extern s32 gPlayersReady;               /* how many have taken a character or a vehicle */
extern SelectTune gSelectTuneNow;
extern u8 gCharacterChannels[OLD_RACERS][2];
extern s32 gGameKind;                   /* 0: adventure, 1: tracks, 2: a save file's */
extern s32 gGameKindFile;
extern s32 gCautionShown;
extern s32 gMenuChoice;                 /* each screen's own */
extern s32 gIsSecondAdventure;
extern MenuSprite gMenuSpritesStart[];  /* what gMenuSprites starts with */

extern s8 gTrackVehicles[PLAYERS];      /* the vehicle of each player */
extern s32 gTrackVoiceTimer;            /* frames until the level's name is spoken, 0: was */
extern MenuTexture gCarPicture[3];       /* three pictures, each as chosen and as not */
extern MenuTexture gHovercraftPicture[3];
extern MenuTexture gPlanePicture[3];
extern MenuTexture gTimeTrialOnPicture[3];
extern MenuTexture gTimeTrialOffPicture[3];
extern MenuTexture gCarSignChosen[];
extern MenuTexture gCarSign[];
extern MenuTexture gHovercraftSignChosen[];
extern MenuTexture gHovercraftSign[];
extern MenuTexture gPlaneSignChosen[];
extern MenuTexture gPlaneSign[];
extern MenuTexture gTimeTrialOnSignChosen[];
extern MenuTexture gTimeTrialOffSignChosen[];
extern MenuTexture gTimeTrialOnSign[];
extern MenuTexture gTimeTrialOffSign[];
extern MenuTexture gPlayerSign1[];
extern MenuTexture gPlayerSign2[];
extern MenuTexture gPlayerSign3[];
extern MenuTexture gPlayerSign4[];
extern MenuTexture gVehicleSign[];
extern MenuTexture gTimeTrialSign[];
extern MenuTexture gStaffTimeSign[];

/* the track select screen */
#define TRACK_WORLDS 5                  /* rows */
#define ROW_BONUS TRACK_WORLDS          /* and one more with the tracks of the DS cartridge */
#define TRACK_ROWS (TRACK_WORLDS + 1)
#define WORLD_TRACKS 6                  /* columns: four tracks, the trophy race, the challenge */
#define COLUMN_TROPHY 4
#define COLUMN_CHALLENGE 5

#define TRACKS_NONE -1                  /* gTrackScreen: which part of it runs */
#define TRACKS_CHOOSE 0
#define TRACKS_SET_UP 1
#define TRACKS_DONE 2

#define TUNE_TRACKS 24

/* A picture of gMenuSprites on top of a track's window */
#define SPRITE_TRACK 4
#define SPRITE_CHALLENGE 5
#define SPRITE_TROPHY 6

extern s32 gTrackScreen;
extern s32 gTrackColumn;
extern s32 gTrackRow;
extern s16 gTrackGrid[TRACK_WORLDS][WORLD_TRACKS]; /* the levels, -1: not open */
extern s16 gTrackBonus[WORLD_TRACKS];   /* the levels of the row more, -1: none */
extern s32 gTrackLevel;                 /* the one under the cursor */
extern s32 gTrackWorld;                 /* its row, counted from 1 */
extern s32 gTrackShownColumn;           /* the one that runs in the window */
extern s32 gTrackShownRow;
extern s32 gTrackShownLevel;
extern s8 gTrackReady[PLAYERS];         /* the player has taken a vehicle */
extern s32 gTrackTimeTrial;             /* one player: 1 a time trial, 0 a race */
extern s32 gTrackRaces;                 /* two players: how many races, 0: 2, 1: 4, 2: 6 */
extern s32 gTrackSecondAdventure;
extern s32 gTrackDrawnBehind;           /* trackBackgroundDraw draws before the scene */
extern struct SoundState *gTrackRaceVoice; /* the voice that says a race is chosen */
extern struct SoundState *gTrackTimeTrialVoice;
extern f32 gTrackModelStretch;           /* of the frame round the level that runs, up against across */
extern s32 gScreenWidth;
extern s32 gScreenHeight;
extern s32 gScreenHalfWidth;
extern s32 gScreenHalfHeight;
extern s32 gTitleVolume;                /* the music's, also of the track select */

/* characterselect.c */

/* gameselect.c */

/* fileselect.c */

/* menushared.c */

/* trackselect.c */

/* tracksetup.c */

/* the calls menucalls.h does not have */

#endif
