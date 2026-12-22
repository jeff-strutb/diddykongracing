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

extern s32 osTvType;                  /* the television's system: 0 PAL */
extern s8 gTrackVehicles[4];                /* the vehicle of each player */
extern s32 gTracksMode;                  /* 0 in the adventure, 1 in the tracks mode */
extern s32 gTrackLevel;                  /* which entry of LevelReturn is asked for */
extern s32 gMenuNextLevelSet;
extern s32 gMenuNextLevel;                  /* the level to load */
extern s32 gMenuChoice;                  /* each screen's own */
extern f32 gMenuModelStretch;                  /* how high models are drawn */
extern s8 gTrophyFromLobby;
extern u8 gFadeMenuOut[];                 /* transitions: out, in */
extern u8 gFadeMenuIn[];
extern s32 gMenuButtons[5];               /* buttons just pressed, the last of all together */
extern s16 gMenuStickNewY[4];               /* the sticks as steps, across and up */
extern s16 gMenuStickNewYAll[4];
extern s32 gMenuButtonsAll[5];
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
void trackVehicleDraw(s32 updateRate, s32 stage, s32 silverCoins);
s32 trackVehicleLoop(s32 updateRate);
void trackVehicleFree(void);

/* pausemenu.c */
void pauseMenuInit(void);
void pauseMenuDraw(s32 updateRate);
s32 pauseMenuLoop(Gfx **dlist, s32 updateRate);
void pauseMenuClose(void);
void pauseMenuCancel(void);

/* postrace.c */
void menuSetPortraits(void);
void postRaceInit(s32 kind, s32 arg1);
void postRaceLoadStep(void);
void postRaceUpdateMusic(s32 updateRate);
void postRaceDraw(s32 updateRate);
void postRaceSetMessage(s32 message);
s32 postRaceLoop(Gfx **dlist, Mtx **mtx, Vertex **vertices, s32 updateRate);
void postRaceFree(void);

/* racetally.c */
void raceTallyInit(void);
void raceTallyDraw(s32 updateRate, f32 away);
s32 raceTallyLoop(s32 updateRate);
void raceTallyFree(void);

/* nameentry.c */
void nameUnpack(s32 packed, char *name, s32 letters);
s32 namePack(char *name, s32 letters);
void nameTrim(char *from, char *to);
void nameEntryStart(s32 y, s32 nameX, s32 nameY, s32 font, s32 *letter, char *name, s32 length);
void nameEntryDraw(s32 updateRate);
s32 nameEntryLoop(s32 updateRate);
void nameEntryFree(void);

/* trophyrace.c */
void trophyRaceStart(void);
void trophyRoundInit(void);
void trophyRoundDraw(s32 updateRate);
s32 trophyRoundLoop(s32 updateRate);
void trophyRoundFree(void);

/* trophyrankings.c */
void trophyRankingsInit(void);
void trophyRankingsSetUp(s32 rankings);
void trophyRankingsDraw(s32 updateRate);
s32 trophyRankingsLoop(s32 updateRate);
void trophyRankingsFree(void);
s32 trophyRaceWorld(void);

/* ghostmenu.c */
void ghostMenuSort(void);
s32 ghostMenuErase(s32 index);
void ghostMenuInit(void);
void ghostMenuDraw(s32 updateRate);
s32 ghostMenuLoop(s32 updateRate);
void ghostMenuFree(void);

/* cutscenemenu.c */
void cutsceneMenuSetList(s8 *list, s32 number, s32 atEnd, s32 onStart, s32 onBack, s8 *portraits);
void cutsceneMenuInit(void);
s32 cutsceneMenuLoop(s32 updateRate);
void cutsceneMenuFree(void);

/* credits.c */
void creditsInit(void);
void creditsDrawShade(s32 x, s32 y, s32 width, s32 height, s32 opacity);
s32 creditsLoop(s32 updateRate);
void creditsFree(void);

/* menustate.c */
void menuSetCamera(void);
void menuNothing(void);
void menuInputStart(void);
void menuInputUpdate(void);
void menuControllersReset(void);
s32 menuSaveSlot(void);
s32 menuNextLevel(void);
s8 menuControllerOf(s32 player);
s8 menuControllerOf2(s32 player);
s8 menuVehicleOf(s32 player);
void menuSetVehicleOf(s32 player, s32 vehicle);
s8 *menuCharacters(void);
s32 menuCharacterOf(s32 player);
void menuSetTracksMode(s32 on);
s32 menuIsTracksMode(void);
void menuUnlockCodes(s32 flags);
s32 menuActiveCodes(void);
s32 menuPlayerCount(void);
s32 menuRacingPlayerCount(void);
s32 menuRacerCount(void);
GameState **menuSaveFiles(void);
void menuKeepTrackChoice(void);

/* menuassets.c */
void menuTexturesFree(s16 *textures);
void menuTextureFree(s32 texture);
void menuTexturesLoad(s16 *textures);
void menuTextureLoad(s32 texture);
void menuSpritesLoad(s16 *sprites);
void menuSpriteDraw(s32 sprite);
void menuModelDraw(ObjectModel *model);
void menuSpriteReset(s32 sprite);
void menuAssetsNothing(void);

/* dialoguemenus.c */
void dialogueStart(s32 dialogue);
void dialogueEnd(void);
s32 dialogueLoop(s32 dialogue);
void dialogueSetLineColour(s32 chosen);
void dialogueAddLine(char *text, s32 height, s32 answer);
void dialogueMoveCursor(void);
void dialogueForgetGreeting(void);
void dialogueSetResult(s32 vehicle);
void dialogueChangePage(s32 from, s32 to);
s32 dialogueTaj(void);
s32 dialogueBossAgain(void);
s32 dialogueTT(void);
void dialogueDrawStatus(void);
s32 dialogueTrophy(void);
void dialogueNothing(void);
void dialogueNothing2(void);
f32 dialogueDraw(s32 window, Gfx **dlist, Mtx **mtx, Vertex **vertices);

/* menusettings.c */
u64 *menuSettingsAddress(void);
s32 menuSettingsSet(u64 settings);
s32 menuSettingsClear(u64 settings);
u64 menuSettingsGet(void);
s32 menuLanguage(void);
void menuSetLanguage(s32 language);
s32 menuSettingBit0(void);
s32 menuIsAdventureTwo(void);
s32 menuIsTwoPlayerAdventure(void);
s32 menuCodeBit0(void);
s32 menuCodeBit1(void);

/* the calls menucalls.h does not have */
void audioSetMuteMode(s32 mode);
void soundPlayDelayed(u16 sound, void **handle, f32 seconds);
s32 ticksForTv(s32 frames);
s32 timeTrialIsChosen(void);
Object *objectSpawn(ObjectEntry *entry, s32 flags);
void objectFree(Object *obj);
void objectsFlushFreed(void);
void objectDraw(Gfx **dlist, Mtx **mtx, Vertex **vertices, Object *obj);
s32 ghostSave(s32 controller);
u8 ghostCanBeSaved(void);
void mirrorSetLight(f32 x, f32 y, f32 z);
void actorsHold(void);
s8 challengeGet(void);
void trackSetViewportLayout(s32 layout);
void timekeeperSpeak(u16 sound, s32 flags);
void wardenSpeak(u16 sound, s32 flags);
ModelInstance *modelNew(s32 id, s32 parts);
void modelFreeInstance(ModelInstance *model);
s32 cameraSetLayout(s32 layout);
void cameraSetActive(s32 player);
void cameraDrawView(Gfx **dlist, Mtx **mtx);
void spriteDrawFlat(Gfx **dlist, Mtx **mtx, Vertex **vertices, Transform *place, Sprite *sprite, s32 flags);
f32 matrixPush(Gfx **dlist, Mtx **mtx, Transform *place, f32 scaleY, f32 lift);
void matrixPop(Gfx **dlist);
u8 joypadPlug(s32 player);
u16 joypadHeld(s32 player);
s32 joypadStickY(s32 player);
s8 levelGetVehicle(s32 level);
s8 levelGetVehicles(s32 level);
s8 levelGetRaceType(s32 level);
s8 levelGetWorld(s32 level);
s8 levelGetHub(s32 world);
s32 levelIsRace(void);
LevelHeader *levelGetHeader(void);
char *levelGetName(s32 level);
void raceOpenAfterMenu(s32 a);
s32 gameGetMode(void);
void gameSetVehicle(s32 vehicle);
s32 gameGetLevel(void);
void saveRequestTimesWrite(void);
void saveRequestLapsWrite(void);
void saveRequestGameWrite(s32 slot);
void saveRequestOptionsWrite(void);
void gameHoldPause(s32 on);
void interruptsSetGuard(s32 on);
s32 randomRange(s32 low, s32 high);
s32 mathCos(s16 angle);
s32 mathSin(s16 angle);
void memSetFreeDelay(s32 frames);
void rumbleEnable(s32 on);
s32 pakDeleteGhost(s32 controller, s32 ghost);
s32 pakListGhosts(s32 controller, u8 *levels, u8 *vehicles, u8 *characters, u16 *times);
void backgroundSetTextures(Texture *left, Texture *right, s32 shift);
Texture *textureLoad(s32 id);
void textureFree(Texture *texture);
void textureSetFrame(Gfx **dlist, Texture *texture, s32 flags, s32 frame);
Sprite *spriteLoad(s32 id, s32 flags);
void spriteFree(Sprite *sprite);
void menuLoadText(s32 language);
void menuDrawBorder(Gfx **dlist, s32 x, s32 y, s32 width, s32 height, s32 borderWidth, s32 borderHeight, s32 topColour, s32 rightColour, s32 bottomColour, s32 leftColour);
void menuOpen(s32 menu);
void menuDrawTime(s32 time, s32 x, s32 y, u8 r, u8 g, u8 b, u8 small);
void menuElementsStart(MenuElement *elements, f32 secondsIn, f32 secondsShown, f32 secondsOut, s32 offsetY, s32 spriteOffsetY);
s32 menuElementsUpdate(s32 updateRate);
void menuElementsDraw(s32 state, MenuElement *elements, f32 progress);
void menuSetPairTextures(void);
s32 trackFindBonus(s32 level);
void textboxShow(s32 textId);
s32 textboxState(void);
s32 textboxDraw(void);
s32 fontTextWidth(char *text, s32 x, s32 font);
void textWindowShow(s32 window);
void textWindowHide(s32 window);
void textWindowHideSprites(s32 window);
s32 sceneLoadPending(void);
void sceneLoadTick(void);
s32 sceneLoadStart(s32 level, s32 cutscene);

#endif
