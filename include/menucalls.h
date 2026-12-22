/* menucalls.h: the calls of the menu system's screens: the menu system's own functions, and those of
 * the text, texture, sound, save and level code it uses.
 */
#ifndef MENUCALLS_H
#define MENUCALLS_H

#include "menu.h"

/* menusystem.c */
void menuLoadText(s32 language);
void menuInit(void);
void menuSkipTitleFade(void);
void menuOpen(s32 menu);
s32 menuUpdate(Gfx **dlist, Mtx **mtx, Vertex **vertices, Triangle **triangles, s32 updateRate);
void menuJoinSaves(void);
void menuDrawBlinkingText(Gfx **dlist, s32 updateRate);

/* menupanel.c */
void menuPanelsFree(void);
void menuPanelsAlloc(s32 count);
void menuPanelSetRepeat(f32 u, f32 v);
void menuPanelMake(Gfx **dlist, s32 x, s32 y, s32 width, s32 height, s32 borderWidth, s32 borderHeight, s32 colour, Texture *texture);
void menuPanelsDraw(Gfx **dlist);
void menuPanelsSwap(void);
void menuDrawBorder(Gfx **dlist, s32 x, s32 y, s32 width, s32 height, s32 borderWidth, s32 borderHeight, s32 topColour, s32 rightColour, s32 bottomColour, s32 leftColour);

/* menuelements.c */
void menuDrawTime(s32 time, s32 x, s32 y, u8 r, u8 g, u8 b, u8 small);
void menuDrawNumber(s32 number, s32 x, s32 y, s32 r, s32 g, s32 b, s32 opacity, s32 font, s32 flags);
void menuElementsStart(MenuElement *elements, f32 secondsIn, f32 secondsShown, f32 secondsOut, s32 offsetY, s32 spriteOffsetY);
s32 menuElementsUpdate(s32 updateRate);
void menuElementsDraw(s32 state, MenuElement *elements, f32 progress);

/* titlescreen.c */
void logosInit(void);
s32 logosLoop(s32 updateRate);
void logosSetUpGame(void);
void titleDrawCast(f32 seconds);
void titleInit(void);
void titleDraw(s32 updateRate, f32 seconds);
s32 titleLoop(s32 updateRate);
void titleFree(void);

/* optionsscreen.c */
void optionsInit(void);
void optionsDraw(s32 updateRate);
s32 optionsLoop(s32 updateRate);
void optionsFree(void);
void audioOptionsInit(void);
void audioOptionsDraw(s32 updateRate);
s32 audioOptionsLoop(s32 updateRate);
void audioOptionsFree(void);

/* saveoptions.c */
void saveOptionsInit(void);
void saveOptionsDrawEntry(SaveEntry *entry, s32 x, s32 y);
void saveOptionsDraw(s32 updateRate);
s32 saveOptionsAddFreeSpace(s32 controller, s32 *pakState, SaveEntry *entries, s32 *count, s32 size, s32 slot);
void saveOptionsAddNewGames(SaveEntry *entries, s32 *count);
s32 saveOptionsListSources(void);
s32 saveOptionsListTargets(void);
void saveOptionsScroll(s32 updateRate);
s32 saveOptionsCopy(void);
void saveOptionsOpenMessage(s32 error);
s32 saveOptionsChooseSource(s32 buttons, s32 stickX);
s32 saveOptionsChooseTarget(s32 buttons, s32 stickX);
s32 saveOptionsConfirm(s32 buttons, s32 stickX);
s32 saveOptionsAnswerMessage(s32 buttons, s32 stickY);
s32 saveOptionsLoop(s32 updateRate);
void saveOptionsFree(void);

/* paklist.c */
s32 pakListRead(s32 *controller, s32 direction);
s32 pakListPickMessage(void);
void pakCheckInit(void);
s32 pakCheckLoop(s32 updateRate);
void pakCheckFree(void);
void pakListInit(void);
void pakListDraw(s32 updateRate);

/* sound and music */
void audioFullVolume(u8 on);
void musicLock(void);
void musicUnlock(void);
void musicPlay(u8 tune);
void musicSetVoiceLimit(u8 voices);
void musicFade(s32 fade);
s32 musicIsPlaying(void);
void musicStop(void);
void musicSetVolume(u8 volume);
void musicSetMasterVolume(u32 volume);
u8 musicGetVolume(void);
s32 musicGetMasterVolume(void);
void soundPlay(u16 sound, void **handle);
u8 musicSequenceCount(void);
void soundSetMasterVolume(u32 volume);
s32 soundGetMasterVolume(void);
void soundStop(void *handle);

/* objects, levels, the game */
void timeTrialSet(s32 on);
void *assetGet(s32 table);
s32 actorsGetSignals(void);
void raceTimeSplit(s32 time, s32 *minutes, s32 *seconds, s32 *hundredths);
void levelGetCounts(s32 *levels, s32 *worlds);
void menuChangeScene(s32 level, s32 players, s32 cutscene);
void gameStateLoadTimes(GameState *state, s32 flags);
GameState *gameStateGet(void);
void saveRequestBothRead(void);
void saveRequestGameRead(s32 slot);
void saveRequestAllRead(void);
void saveRequestBothWrite(void);
void saveRequestGameWriteAlways(s32 slot);
void saveRequestGameErase(s32 slot);
s32 gameNoJoypads(void);

/* the screen and the camera */
void bootSetSoundOutput(s32 mode);
void cameraShakeOn(void);
void cameraShakeOff(void);
void screensUpdate(void);
void screenTurnOn(s32 view, s32 now);
void screenTurnOff(s32 view, s32 now);
void screenSetBox(s32 view, s32 x1, s32 y1, s32 x2, s32 y2);
void screenSetViewport(s32 view, s32 x, s32 y, s32 width, s32 height);
void cameraDrawFlat(Gfx **dlist, Mtx **mtx);
void spriteSetFrameDirect(s32 on);
Camera *cameraGet(void);
void backgroundSetBorder(s32 r, s32 g, s32 b);
void backgroundSetFill(s32 r, s32 g, s32 b);
void texturesDraw(Gfx **dlist, MenuTexture *textures, s32 x, s32 y, u8 r, u8 g, u8 b, s32 a);
void texturesDrawScaled(Gfx **dlist, MenuTexture *textures, f32 x, f32 y, f32 scaleX, f32 scaleY, u32 colour, s32 flags);
s32 videoGetSize(void);
void drawReset(Gfx **dlist);
void spriteSetMode(s32 on);
s32 transitionActive(void);
s32 transitionBegin(void *transition);
void transitionsDisable(void);
void transitionsEnable(void);

/* controllers, memory, the ROM's files */
void joypadResetMap(void);
s32 joypadNew(s32 player);
s32 joypadStickX(s32 player);
void *memAllocSafe(s32 size, u32 colour);
void memFree(void *data);
void *romLoadFile(u32 file);
s32 romLoadPart(u32 file, void *to, s32 start, s32 size);

/* save files and controller paks */
s32 pakGameBytes(void);
s32 pakTimesBytes(void);
s32 pakLoadGame(s32 controller, char *extension, GameState *state);
s32 pakSaveGame(s32 controller, GameState *state);
s32 pakLoadTimes(s32 controller, char *extension);
s32 pakSaveTimes(s32 controller, GameState *state);
s32 ghostFileBytes(void);
s32 pakRepair(s32 controller);
s32 pakFormat(s32 controller);
s32 pakListFiles(s32 controller, s32 files, char **names, char **extensions, u32 *sizes, u8 *types);
void pakFreeNames(void);
s32 pakFreeSpace(s32 controller, u32 *bytesFree, s32 *filesFree);
s32 pakDeleteFile(s32 controller, s32 file);
s32 pakCopyFile(s32 controller, s32 file, s32 toController);

/* text */
void subtitlesSet(s32 on);
void fontLoad(s32 font);
void fontFree(s32 font);
void fontSelect(s32 font);
void fontSetColour(s32 r, s32 g, s32 b, s32 a, s32 opacity);
void fontSetBackColour(s32 r, s32 g, s32 b, s32 a);
void fontDrawAt(Gfx **dlist, s32 x, s32 y, char *text, s32 align);
void textWindowSetBox(s32 window, s32 x1, s32 y1, s32 x2, s32 y2);
void textWindowSetFont(s32 window, s32 font);
void textWindowSetFill(s32 window, s32 r, s32 g, s32 b, s32 a);
void textWindowSetColour(s32 window, s32 r, s32 g, s32 b, s32 a, s32 opacity);
void textWindowSetBackColour(s32 window, s32 r, s32 g, s32 b, s32 a);
WindowText *textWindowAdd(s32 window, s32 x, s32 y, char *text, s32 number, s32 align);
void textWindowClear(s32 window);
void textWindowDraw(Gfx **dlist, Mtx **mtx, Vertex **vertices, s32 window);

/* the rest of the menu system */
void gameSetKind(s32 kind, s32 *entry);
void selectOnlyPlayer(s32 controller);
void menuSetArrowTextures(void);
void menuReadControllers(void);
void nameUnpack(s32 packed, char *name, s32 letters);
void nameTrim(char *from, char *to);
void menuInputStart(void);
void menuInputUpdate(void);
void menuControllersReset(void);
void menuUnlockCodes(s32 flags);
void menuTexturesFree(s16 *textures);
void menuTexturesLoad(s16 *textures);
void menuTextureLoad(s32 texture);
void menuSpritesLoad(s16 *sprites);
void menuSpriteDraw(s32 sprite);
s32 menuSettingsSet(u64 settings);
s32 menuSettingsClear(u64 settings);
s32 menuLanguage(void);
void menuSetLanguage(s32 language);
s32 menuSettingBit0(void);
s32 menuCodeBit0(void);
s32 menuCodeBit1(void);

#endif
