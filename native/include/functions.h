/* functions.h: every function of the game, once, as it is defined.
 * Written by tools/fork.py --protos from the definitions in src; do not edit.
 * A record of a file's own is named by its tag. */
#ifndef DKR_FUNCTIONS_H
#define DKR_FUNCTIONS_H
#include <stdarg.h>

struct ALBank;
struct ALCSPlayer;
struct ALCSeq;
struct ALEvent;
struct ALEventListItem;
struct ALEventQueue;
struct ALInstrument;
struct ALPlayer;
struct ALSequence;
struct ALSound;
struct ALVoice;
struct ALVoiceState;
struct ALWaveTable;
struct ActorKey;
struct ActorState;
struct AiTuning;
struct AnimatorEntry;
struct BananaThiefEntry;
struct BlockTreeNode;
struct BoostCone;
struct BoostEntry;
struct BridgeEntry;
struct BubblerEntry;
struct ButterflyEntry;
struct ByteEntry;
struct Checkpoint;
struct CheckpointEntry;
struct ClipPoint;
struct ColourCycle;
struct DkrImage;
struct DkrTouchGame;
struct DkrTouchGlyph;
struct DoorEntry;
struct DsArea;
struct DsBox;
struct DsHits;
struct DsMtx;
struct DsRacer;
struct DsRandom;
struct DsRay;
struct DsThingEntry;
struct DsVec;
struct DsVec16;
struct DsView;
struct EffectBoxEntry;
struct Egg;
struct EmitterDesc;
struct ExitEntry;
struct FishEntry;
struct FlagEntry;
struct FlareSwitchEntry;
struct FogChangerEntry;
struct FrogEntry;
struct GameState;
struct GateEntry;
struct GhostNode;
struct GoldenBalloonEntry;
struct HudElement;
struct InfoPointEntry;
struct LaserGunEntry;
struct LevelBlock;
struct LevelHeader;
struct LevelModel;
struct LevelNameEntry;
struct Light;
struct LightCycle;
struct LightMapEntry;
struct LineSoundEntry;
struct LogEntry;
struct MenuElement;
struct MenuTexture;
struct ModelContact;
struct MusicDef;
struct MusicFadeEntry;
struct MusicPointEntry;
struct MusicSetEntry;
struct NetFound;
struct NetInput;
struct NetPacket;
struct NetPlayer;
struct NetRaceResult;
struct NetRaceSetup;
struct NodeEntry;
struct ObjectLight;
struct PanelSet;
struct Particle;
struct ParticleDesc;
struct ParticleEmitter;
struct ParticlePool;
struct Plane;
struct PointSoundEntry;
struct PointXZ;
struct RaceState;
struct RacerEntry;
struct RainLayer;
struct RainPlace;
struct ReverbEntry;
struct ReverbLine;
struct SaveEntry;
struct SceneryEntry;
struct SelectPlace;
struct SetupPointEntry;
struct SkyControlEntry;
struct SoundDef;
struct SoundPlayer;
struct SoundPoint;
struct SoundPointReal;
struct SoundState;
struct SpriteHeader;
struct SpritePlace;
struct SurfaceHeight;
struct Swell;
struct SwitchEntry;
struct TTDoorEntry;
struct TexScrollEntry;
struct TextWindow;
struct TextboxStyle;
struct TimedEntry;
struct TorchEntry;
struct TrailParticle;
struct TriangleBatch;
struct TriggerEntry;
struct VehicleSound;
struct Walker;
struct WaveTrack;
struct WaveTriangle;
struct WeaponBalloonEntry;
struct WeaponState;
struct WeatherEntry;
struct WindowText;
struct WorldKeyEntry;
struct YawEntry;

typedef s32 ALMicroTime;
typedef u8 ALPan;
typedef s32 fx32;
typedef s32 (*DsSurfaceTest)(u32 flags);

/* audio/audiolines.c */
void audioLinesInit(void);
void lineJinglesStop(void);
void lineJinglesAllow(void);
void audioLinesReset(void);
void linesHeardStop(void);
void audioLinesUpdate(Object **racers, s32 count, s32 ticks);
s32 soundPanAt(f32 dx, f32 dz, s32 yaw);
s32 lineNearest(f32 x, f32 y, f32 z, f32 *segment, f32 *nearX, f32 *nearY, f32 *nearZ);
void soundPointPlay(u16 id, f32 x, f32 y, f32 z, u8 flags, struct SoundPoint **owner);
void soundPointPlayWide(u16 soundId, f32 x, f32 y, f32 z, u8 flags, u8 volume, f32 pitch, struct SoundPoint **owner);
void soundPointMove(struct SoundPoint *point, f32 x, f32 y, f32 z);
void soundPointStop(struct SoundPoint *point);
void soundPointAdd(u16 soundId, f32 x, f32 y, f32 z, u8 flags, u8 minVolume, u8 volume, u16 range, u8 squared, u8 pitch, struct SoundPoint **owner);
void audioLineAdd(u8 type, u16 soundId, f32 x, f32 y, f32 z, u8 minVolume, u8 volume, u8 pitch, u16 range, u8 squared, u8 line, u8 point);
void reverbLineAdd(f32 x, f32 y, f32 z, u8 reverb, u8 line, u8 point);
s32 audioLineIsWhole(u8 line);
s32 reverbLineIsWhole(u8 line);
void soundSetReverbAt(struct SoundState *state, f32 x, f32 y, f32 z);
u8 reverbLineLevel(struct ReverbLine *line, f32 x, f32 y, f32 z);
void soundPointRemove(s32 index);
void soundPointsForget(const void *memory, size_t size);

/* audio/compactseq.c */
void alCSeqNew(struct ALCSeq *seq, const struct ALSequence *tune, u8 *bytes);
s32 alCSeqNextDelta(struct ALCSeq *seq, s32 *deltaTicks);
void alCSeqNextEvent(struct ALCSeq *seq, struct ALEvent *evt);

/* audio/events.c */
void alEvtqNew(struct ALEventQueue *evtq);
void alEvtqPostEvent(struct ALEventQueue *evtq, const struct ALEvent *evt, s32 delta);
void alEvtqRemove(struct ALEventQueue *evtq, struct ALEventListItem *item);
s32 alEvtqNextEvent(struct ALEventQueue *evtq, struct ALEvent *evt);
void alEvtqFlushType(struct ALEventQueue *evtq, s32 type);
void alEvtqRescale(struct ALEventQueue *evtq, s32 type, s32 oldTick, s32 newTick);

/* audio/fxpull.c */
void fxNew(s32 bus, const s32 *param);
void fxPull(s32 bus, s16 *left, s16 *right);
void fxSetEnabled(u8 enabled);

/* audio/music.c */
void musicInit(void);
void audioFullVolume(u8 mode);
void audioSetMuteMode(s32 mode);
void musicLock(void);
void musicUnlock(void);
void musicPlay(u8 id);
void musicSetLeastFxMix(u8 value);
void musicFade(s32 length);
void musicFadeCancel(void);
void musicUpdate(u8 ticks);
void soundPlayDelayed(u16 id, struct SoundState **handle, f32 seconds);
void soundCancelDelayed(void);
void soundForgetDelayed(const void *memory, size_t size);
u16 musicGetChannels(void);
void musicSetChannels(u16 mask);
void musicChannelOff(u8 chan);
s32 musicChannelIsOff(s32 chan);
void musicChannelOn(u8 chan);
void musicChannelSetPan(u8 chan, u8 pan);
void musicChannelSetVolume(u8 chan, u8 volume);
u8 musicChannelGetVolume(u8 chan);
void musicChannelSetFade(u8 chan, u8 fade);
u8 musicChannelGetFade(u8 chan);
void musicChannelsReset(void);
u8 musicCrossFade(u8 up, u8 down, s32 step);
void musicGetEffectMixes(u8 *mixes);
void musicScaleTempo(f32 scale);
void musicSetTempo(s32 tempo);
s16 musicGetTempo(void);
u8 musicIsPlaying(void);
f32 musicBeat(void);
void musicGetDef(u8 id, u8 *tempo, u8 *volume, u8 *reverb);
void jinglePlay(u8 id);
void jingleSetTempo(s32 tempo);
void musicStop(void);
void musicTurnOn(u8 on);
u8 musicIsOn(void);
void jingleStop(void);
u8 musicGetPlaying(void);
u8 musicGetNext(void);
u8 jingleGetId(void);
void musicSetVolume(u8 volume);
void musicSetMasterVolume(u32 volume);
u8 musicGetVolume(void);
s32 musicGetMasterVolume(void);
void jingleSetVolume(u8 volume);
void jingleSetPan(u8 pan);
void jinglePlayLocked(u8 id);
u8 jingleGetLocked(void);
void soundSetAllGroupVolumes(u16 volume);
u16 soundGetRange(u16 id);
void soundPlay(u16 id, struct SoundState **handle);
void soundPlayAt(u16 id, f32 x, f32 y, f32 z, struct SoundState **handle);
void soundPlayRaw(u16 id, struct SoundState **handle);
void soundSetVolumeOf(u16 id, struct SoundState *state, u8 volume);
void soundSetVolume(struct SoundState *state, u8 volume);
void soundSetPitch(struct SoundState *state, f32 pitch);
u16 soundBankCount(void);
u8 musicSequenceCount(void);
void soundGetTable(const struct SoundDef **table, s32 *size, s32 *count);
void musicGetTable(const struct MusicDef **table, s32 *size, s32 *count);
u8 soundIsLooped(u16 id);
struct ALCSPlayer *musicNewPlayer(void);
void musicQueue(u8 id, struct ALCSPlayer *seqp);
void musicStartQueued(struct ALCSPlayer *seqp, u8 *buffer, u8 *next, struct ALCSeq *seq);
void musicStopPlayer(struct ALCSPlayer *seqp);
void musicSetReverb(u8 reverb);
u8 musicGetReverb(void);

/* audio/seqcommands.c */
void alCSPSetSeq(struct ALCSPlayer *seqp, struct ALCSeq *seq);
void alCSPSetBank(struct ALCSPlayer *seqp, const struct ALBank *bank);
void alCSPPlay(struct ALCSPlayer *seqp);
void alCSPStop(struct ALCSPlayer *seqp);
s32 alCSPGetState(struct ALCSPlayer *seqp);
void alCSPSetVol(struct ALCSPlayer *seqp, s16 vol);
s32 alCSPGetTempo(struct ALCSPlayer *seqp);
void alCSPSetTempo(struct ALCSPlayer *seqp, s32 tempo);
void alCSPSetChlPan(struct ALCSPlayer *seqp, u8 chan, u8 pan);
void alCSPSetChlVol(struct ALCSPlayer *seqp, u8 chan, u8 vol);
u8 alCSPGetChlVol(struct ALCSPlayer *seqp, u8 chan);
u8 alCSPGetChlFXMix(struct ALCSPlayer *seqp, u8 chan);
void seqpSetLeastFxMix(struct ALCSPlayer *seqp, u8 mix);
void seqpChannelOff(struct ALCSPlayer *seqp, u8 chan);
void seqpChannelOn(struct ALCSPlayer *seqp, u8 chan);
void seqpSetChannelFade(struct ALCSPlayer *seqp, u8 chan, u8 fade);
u8 seqpGetChannelFade(struct ALCSPlayer *seqp, u8 chan);

/* audio/seqplayer.c */
void seqpNew(struct ALCSPlayer *seqp);
ALMicroTime seqpVoiceHandler(void *node);
void seqpPostNextEvent(struct ALCSPlayer *seqp);
void seqpHandleNextEvent(struct ALCSPlayer *seqp);
void seqpHandleMidi(struct ALCSPlayer *seqp, struct ALEvent *event);
void seqpHandleMeta(struct ALCSPlayer *seqp, struct ALEvent *event);
void seqpSetTempo(struct ALCSPlayer *seqp, f32 tempo);

/* audio/seqvoice.c */
struct ALVoiceState *seqMapVoice(struct ALCSPlayer *seqp, u8 key, u8 vel, u8 chan);
void seqUnmapVoice(struct ALCSPlayer *seqp, struct ALVoice *voice);
struct ALVoiceState *seqLookupVoice(struct ALCSPlayer *seqp, u8 key, u8 chan);
const struct ALSound *seqLookupSound(struct ALCSPlayer *seqp, u8 key, u8 vel, u8 chan);
s16 seqVoiceVolume(struct ALVoiceState *vs, struct ALCSPlayer *seqp);
ALMicroTime seqVoiceDelta(struct ALVoiceState *vs, ALMicroTime t);
ALPan seqVoicePan(struct ALVoiceState *vs, struct ALCSPlayer *seqp);
void seqReleaseVoice(struct ALCSPlayer *seqp, struct ALVoice *voice, ALMicroTime deltaTime);
s32 seqVoiceNeedsNoteKill(struct ALCSPlayer *seqp, struct ALVoice *voice, ALMicroTime killTime);
void seqInitFromBank(struct ALCSPlayer *seqp, const struct ALBank *bank);
void seqSetInstrument(struct ALCSPlayer *seqp, const struct ALInstrument *inst, s32 chan);
void seqResetChannel(struct ALCSPlayer *seqp, s32 chan);
void seqInitChannels(struct ALCSPlayer *seqp);

/* audio/soundplayer.c */
void soundSetMasterVolume(u32 volume);
s32 soundGetMasterVolume(void);
void soundPlayerInit(void);
ALMicroTime soundPlayerHandler(void *node);
void soundHandleEvent(struct SoundPlayer *player, struct ALEvent *event);
void soundEnd(struct SoundState *state);
void soundPostSweep(struct SoundState *state);
void soundRemoveEvents(struct ALEventQueue *evtq, struct SoundState *state, u16 types);
u16 soundCountStates(u16 *unused, u16 *used);
struct SoundState *soundNewState(const struct ALSound *sound);
void soundFreeState(struct SoundState *state);
void soundForget(const void *memory, size_t size);
u8 soundGetPhase(struct SoundState *state);
struct SoundState *soundStart(const struct ALBank *bank, s16 soundId, struct SoundState **handle);
struct SoundState *soundStartChain(const struct ALBank *bank, s16 soundId, struct SoundState **handle);
void soundStop(struct SoundState *state);
void soundStopAll(u8 flags);
void soundStopEvery(void);
void soundStopChained(void);
void soundStopLooped(void);
void soundSend(struct SoundState *state, s16 type, u32 value);
u16 soundGetGroupVolume(u8 group);
void soundSetGroupVolume(u8 group, u16 volume);

/* audio/synthdriver.c */
void synthNew(void);
void alSynAddPlayer(struct ALPlayer *client);
s32 synthTimeToSamples(s32 micros);
void SoundMix(f32 *lr, s32 frames);
void alSynFreeVoice(struct ALVoice *voice);
void alSynAllocVoice(struct ALVoice *voice, s32 bus);
void alSynStartVoice(struct ALVoice *voice, const struct ALWaveTable *wave);
void alSynStopVoice(struct ALVoice *voice);
void alSynSetVol(struct ALVoice *voice, s16 volume, s32 microseconds);
void alSynSetPitch(struct ALVoice *voice, f32 ratio);
void synthSetMix(struct ALVoice *voice, u8 fxMix);
void alSynSetFXMix(struct ALVoice *voice, u8 fxMix);
void synthSetPan(struct ALVoice *voice, u8 pan);
f32 alCents2Ratio(s32 cents);

/* audio/synthfilters.c */
s32 synthBetween(const s16 *last, u32 fraction);
void synthMixVoice(struct ALVoice *v, s16 **dry, s16 **wet, s32 count);
void synthSettleVoice(struct ALVoice *v);

/* audio/tuneplayer.c */
s32 tuneCount(void);
void tunePlay(s32 number);
void tuneStop(void);
s32 tuneIsBusy(void);
s32 tuneIsPlaying(void);
void tuneSetVolume(s32 volume);
s32 tuneGetTempo(void);
void tuneSetTempo(s32 tempo);
void tuneMix(f32 *left, f32 *right, s32 count);

/* audio/vehiclesound.c */
struct VehicleSound *vehicleSoundNew(s32 character, s32 vehicle);
void vehicleSoundUpdate(Object *obj, u32 pressed, u32 held, s32 ticks);
void vehicleSoundCar(Object *obj, u32 pressed, u32 held, s32 ticks);
void vehicleSoundHovercraft(Object *obj, u32 pressed, u32 held, s32 ticks);
void vehicleSoundPlane(Object *obj, u32 pressed, u32 held, s32 ticks);
void vehicleSoundFree(Object *obj);
void vehicleSoundsFreeAll(void);
void vehicleSoundsUpdate(Object **racers, s32 count, Camera *cameras, u8 cameraCount, s32 ticks);
void vehicleSoundsTurnOn(void);
void vehicleSoundsTurnOff(void);
u8 vehicleSoundsAreOn(void);
f32 logNatural(f32 x);

/* audio/voicestart.c */
void bootSetSoundOutput(s32 output);
s32 bootPan(s32 pan);
void bootStartVoice(struct ALVoice *voice, const struct ALWaveTable *wave, f32 pitch, s16 volume, u8 pan, u8 fxMix, s32 microseconds);

/* drawing/camera.c */
void cameraInit(void);
void cameraSetZoom(s32 camera, s32 zoom);
void cameraShakeOn(void);
void cameraShakeOff(void);
f32 cameraGetFov(void);
void cameraSetFov(f32 fov);
MtxF *cameraGetModelView(void);
s32 cameraGetLayout(void);
s32 cameraGetActive(void);
void cameraDrawStill(Gfx **dlist, Mtx **mtx);
f32 cameraDistance(f32 x, f32 y, f32 z);
f32 cameraNearest(f32 x, f32 y, f32 z);
void cameraPlace(s32 x, s32 y, s32 z, s32 roll, s32 pitch, s32 yaw);
void cameraPlaceCutscene(s32 index, f32 x, f32 y, f32 z, s16 yaw, s16 pitch, s16 roll);
s8 cameraInCutscene(void);
void cameraEndCutscene(void);
s32 cameraSetLayout(s32 layout);
void cameraSetActive(s32 camera);
void cameraMarkCut(s32 camera);
void screensUpdate(void);
void screenTurnOn(s32 screen, s32 now);
void screenTurnOff(s32 screen, s32 now);
s32 screenIsOn(s32 screen);
void screenSetBox(s32 screen, s32 x1, s32 y1, s32 x2, s32 y2);
void screenSetWhole(s32 screen);
void screenSetViewport(s32 screen, s32 x, s32 y, s32 width, s32 height);
void screenGetStretch(s32 screen, f32 *x, f32 *y);
s32 screenGetScissor(s32 screen, s32 *x1, s32 *y1, s32 *x2, s32 *y2);
void screenGetBox(s32 screen, s32 *x1, s32 *y1, s32 *x2, s32 *y2);
void screenGetFullBox(s32 *x1, s32 *y1, s32 *x2, s32 *y2);
void cameraDrawView(Gfx **dlist, Mtx **mtx);
void cameraScissor(Gfx **dlist);
void cameraLoadMatrices(Gfx **dlist, Mtx **mtx);
void cameraViewShape(f32 *halfWidthTan, f32 *halfHeightTan);
void cameraViewBox(f32 *left, f32 *top, f32 *right, f32 *bottom);
s32 cameraSeesSphere(f32 x, f32 y, f32 z, f32 radius);
s32 cameraSeesBox(f32 x1, f32 y1, f32 z1, f32 x2, f32 y2, f32 z2);
s32 cameraProject(f32 x, f32 y, f32 z, f32 *pictureX, f32 *pictureY, f32 *depth);
void cameraSetFlatHeight(f32 scale);
void cameraDrawFlat(Gfx **dlist, Mtx **mtx);
void cameraDrawFilm(Gfx **dlist, MtxF view, f32 fov, f32 nearZ, f32 farZ);
void cameraPutFilm(Gfx **dlist, Mtx **mtx, MtxF place);
void cameraDrawFlatView(Gfx **dlist, Mtx **mtx, f32 *wide, f32 *tall);
void cameraDrawFullScreen(Gfx **dlist);
void matrixDrawWorld(Gfx **dlist, Mtx **mtx);
void spriteSetFrameDirect(s32 on);
s32 spriteDraw(Gfx **dlist, Mtx **mtx, Vertex **vertices, Transform *place, s32 frame, Sprite *sprite, s32 flags);
void spriteDrawFlat(Gfx **dlist, Mtx **mtx, Vertex **vertices, Transform *place, s32 frame, Sprite *sprite, s32 flags);
void matrixDrawPair(Gfx **dlist, Mtx **mtx, Transform *outer, Transform *inner, f32 scaleY);
void matrixPush(Gfx **dlist, Mtx **mtx, Transform *trans, f32 scaleY, f32 offsetY);
void matrixLoadHead(Gfx **dlist, Mtx **mtx, ModelInstance *instance, s16 angle);
void cameraGetRelative(f32 *x, f32 *y, f32 *z);
void matrixPop(Gfx **dlist);
void cameraMove(f32 x, f32 y, f32 z);
void cameraMoveAhead(f32 x, f32 y, f32 z);
void cameraTurn(s32 yaw, s32 pitch, s32 roll);
Camera *cameraGetPlayers(void);
Camera *cameraGetPlayer(void);
Camera *cameraGet(void);
Camera *cameraGetAll(void);
MtxF *cameraGetMatrix(void);
MtxF *cameraGetPerspective(void);
MtxF *cameraGetViewMatrix(void);
f32 cameraDepthOf(f32 x, f32 y, f32 z);
void cameraShakeNear(f32 x, f32 y, f32 z, f32 radius, f32 strength);
void cameraShakeAll(f32 strength);

/* drawing/font.c */
void fontSetSize(f32 size);
void fontInit(void);
void fontSetTight(s32 on);
void fontLoad(s32 font);
void fontFree(s32 font);
void fontSelect(s32 font);
Texture *fontLetterTexture(s32 font, u8 letter);
void fontSetColour(s32 r, s32 g, s32 b, s32 a, s32 opacity);
void fontSetBackColour(s32 r, s32 g, s32 b, s32 a);
void fontDrawNext(Gfx **dlist, const char *text, s32 align);
void fontDrawAt(Gfx **dlist, s32 x, s32 y, const char *text, s32 align);
void fontDrawInWindow(Gfx **dlist, s32 window, const char *text, s32 align);
void fontDrawInWindowAt(Gfx **dlist, s32 window, s32 x, s32 y, const char *text, s32 align);
void fontDrawText(Gfx **dlist, struct TextWindow *window, const char *text, s32 align, f32 scale);
s32 fontTextWidth(const char *text, s32 x, s32 font);
void textWindowSetBox(s32 window, s32 x1, s32 y1, s32 x2, s32 y2);
void textWindowSetFont(s32 window, s32 font);
void textWindowSetFill(s32 window, s32 r, s32 g, s32 b, s32 a);
void textWindowSetColour(s32 window, s32 r, s32 g, s32 b, s32 a, s32 opacity);
void textWindowSetBackColour(s32 window, s32 r, s32 g, s32 b, s32 a);
void textWindowScroll(s32 window, s32 dx, s32 dy);
void textWindowResetScroll(s32 window);
struct WindowText *textWindowAddNext(s32 window, const char *text, s32 order, s32 align);
struct WindowText *textWindowAdd(s32 window, s32 x, s32 y, const char *text, s32 order, s32 align);
void textWindowRemove(s32 window, struct WindowText *text);
void textWindowClear(s32 window);
void textWindowMoveText(s32 window, struct WindowText *text, s32 dx, s32 dy, s32 unit);
void textWindowShow(s32 window);
void textWindowHide(s32 window);
void textWindowSetFlag1(s32 window);
void textWindowClearFlag1(s32 window);
void textWindowShowSprites(s32 window);
void textWindowHideSprites(s32 window);
void textWindowsDraw(Gfx **dlist, Mtx **mtx, Vertex **vertices);
void textWriteNumber(char **out, s32 number);
void textFillRect(Gfx **dlist, s32 x1, s32 y1, s32 x2, s32 y2);
void textShade(Gfx **dlist, s32 x1, s32 y1, s32 x2, s32 y2, s32 opacity);
void textWindowDraw(Gfx **dlist, Mtx **mtx, Vertex **vertices, s32 window);
void textPutNumber(const char *from, char *to, s32 number);

/* drawing/framecopy.c */
void viewDrawBars(Gfx **dlist);
void viewDrawWideBars(Gfx **dlist);

/* drawing/rcp.c */
void backgroundSetBorder(u8 r, u8 g, u8 b);
void backgroundSetFill(s32 r, s32 g, s32 b);
void backgroundClear(Gfx **dlist, void *arg, s32 fill);
void rcpStartDrawing(Gfx **dlist);
void rcpResetState(Gfx **dlist);
void backgroundSetTextures(Texture *texture1, Texture *texture2, s32 step);
void backgroundDrawTextures(Gfx **dlist);
void backgroundSetChecker(s32 colour1, s32 colour2, s32 width, s32 height);
void backgroundStopChecker(void);
void backgroundDrawChecker(Gfx **dlist);
void backgroundSetDraw(void (*draw)(Gfx **dlist, void *arg));
void texturesDraw(Gfx **dlist, struct MenuTexture *elements, s32 x, s32 y, u8 r, u8 g, u8 b, u8 a);
void texturesDrawScaled(Gfx **dlist, struct MenuTexture *elements, f32 x, f32 y, f32 scaleX, f32 scaleY, u32 colour, s32 flags);

/* drawing/screens.c */
const DkrImage *screenLoad(s32 screen);
void screenDraw(Gfx **dlist, const DkrImage *screen);

/* drawing/textureanimation.c */
void textureAnimate(Texture *texture, u32 *flags, s32 *frame, s32 ticks);
void colourCycleInit(struct ColourCycle *cycle);
void colourCycleUpdate(struct ColourCycle *cycle, s32 ticks);
void lightCycleInit(struct LightCycle *cycle);
void lightCycleUpdate(struct LightCycle *cycle, s32 ticks);
void drawColoured(Gfx **dlist, u32 mode, u32 primitive, u32 environment);

/* drawing/texturecommands.c */
void textureMakeCommands(Texture *texture, Gfx *cmd);

/* drawing/textures.c */
void texturesInit(void);
void drawForbidFlags(s32 flags);
void drawAllowFlags(s32 flags);
Texture *textureLoad(s32 id);
void textureFree(Texture *texture);
void textureSetColour(u32 colour);
void drawReset(Gfx **dlist);
void drawPlainOn(void);
void drawPlainOff(void);
Texture *textureFrame(Texture *texture, s32 frame);
void textureSet(Gfx **dlist, Texture *texture, s32 flags);
void textureSetFrame(Gfx **dlist, Texture *texture, s32 flags, s32 frame);
void textureSetTwoLayers(Gfx **dlist, Texture *texture, s32 flags, s32 frame);
void spriteSetMode(s32 on);
void spriteSetFlags(Gfx **dlist, s32 flags);
Sprite *spriteLoad(s32 id, s32 unused);
s32 textureMemory(s32 id);
s32 spriteInfo(s32 id, s32 *x, s32 *y, s32 *frames, s32 *format, s32 *memory);
void spriteFrameInfo(s32 id, s32 frame, s32 *width, s32 *height, s32 *memory);
void spriteFree(Sprite *sprite);
void spriteBuildFrame(const struct SpriteHeader *header, Sprite *sprite, s32 frame);

/* drawing/transition.c */
s32 transitionBegin(const Transition *transition);
s32 transitionUpdate(s32 ticks);
void transitionDraw(Gfx **dlist, Mtx **mtx, Vertex **vertices);
void transitionEnd(void);
void transitionFadeBegin(void);
void transitionFadeUpdate(s32 ticks);
void transitionFadeDraw(Gfx **dlist, Mtx **mtx, Vertex **vertices);
void transitionShapeBegin(s32 vertexCount, s32 triangleCount, s16 *places, u8 *from, u8 *to, u8 *alphaFrom, u8 *alphaTo, u8 *corners);
void transitionShapeUpdate(s32 ticks);
void transitionSidesDraw(Gfx **dlist, Mtx **mtx, Vertex **vertices);
void transitionEndsDraw(Gfx **dlist, Mtx **mtx, Vertex **vertices);
void transitionIrisBegin(void);
void transitionIrisUpdate(s32 ticks);
void transitionIrisDraw(Gfx **dlist, Mtx **mtx, Vertex **vertices);
void transitionWavesDraw(Gfx **dlist, Mtx **mtx, Vertex **vertices);
void transitionSlantDraw(Gfx **dlist, Mtx **mtx, Vertex **vertices);
void transitionColourBegin(void);
void transitionColourUpdate(s32 ticks);
void transitionColourDraw(Gfx **dlist, Mtx **mtx, Vertex **vertices);

/* drawing/video.c */
void videoInit(void);
u32 videoGetSize(void);
void videoGetEdges(s32 *left, s32 *top, s32 *right, s32 *bottom);

/* effects/bytestring.c */
u8 *bytesCopy(u8 *to, u8 *from);
u8 *bytesAppend(u8 *to, u8 *from);
s32 bytesCompare(u8 *a, u8 *b);
s32 bytesCompareCount(u8 *a, u8 *b, s32 count);
u8 *bytesFill(u8 *to, s32 value, u32 count);

/* effects/emitters.c */
void emitterChange(struct ParticleEmitter *emitter, s32 descId, s32 particleId, s16 x, s16 y, s16 z);
void emitterSetDefault(struct ParticleEmitter *emitter, s32 descId, s32 particleId);
void emitterSet(struct ParticleEmitter *emitter, s32 descId, s32 particleId, s16 x, s16 y, s16 z);
void emittersScrollTextures(s32 updateRate);
void emitterStart(Object *obj, s32 index);
void emitterStop(Object *obj, s32 index);
void emittersUpdateRacer(Object *obj, s32 updateRate);
void emittersUpdate(Object *obj, s32 updateRate);
void emitterEmit(Object *obj, struct ParticleEmitter *emitter, s32 updateRate);

/* effects/emittertable.c */
const struct ParticleDesc *particleDescGet(s32 index);
const struct ParticleDesc *particleDescNext(s32 *index);
const struct ParticleDesc *particleDescPrevious(s32 *index);
const struct EmitterDesc *emitterDescGet(s32 index);
const struct EmitterDesc *emitterDescNext(s32 *index);
const struct EmitterDesc *emitterDescPrevious(s32 *index);
void emitterRaiseOpacity(Object *obj, s32 index, s32 step, s32 limit);
void emitterLowerOpacity(Object *obj, s32 index, s32 step, s32 limit);

/* effects/lensflare.c */
void flareHide(void);
void flareShow(void);
void flareRemove(Object *obj);
void flareSet(Object *obj);
void flareDraw(Gfx **dList, Mtx **mtx, Vertex **vtx, Camera *camera);
void flareAddBlocker(Object *obj);
void flareRemoveBlocker(Object *obj);
void flareCheckBlockers(Camera *camera);

/* effects/particledraw.c */
void particlesDrawLate(Gfx **dList, Mtx **mtx, Vertex **vtx);
void particleDraw(struct Particle *p, Gfx **dList, Mtx **mtx, Vertex **vtx, s32 skipFlags);

/* effects/particlemake.c */
void particleSetClear(struct Particle *p);
s32 emitterShare(s32 amount, s32 updateRate);
struct Particle *particleMakePoint(Object *obj, struct ParticleEmitter *emitter, s32 updateRate);
void ribbonColour(const struct ParticleEmitter *emitter, const struct Particle *p, Vertex *vertex);
struct Particle *particleMakeRibbon(Object *obj, struct ParticleEmitter *emitter, s32 updateRate);
struct Particle *particleMake(Object *obj, struct ParticleEmitter *emitter);
struct Particle *particleAlloc(s32 kind);
void particleFree(struct Particle *p);
void emitterFreeTrail(struct ParticleEmitter *emitter);

/* effects/particlemotion.c */
void particleUpdate(struct Particle *p, s32 updateRate);
void particleLeaveTrail(struct TrailParticle *p);

/* effects/particlesetup.c */
struct ParticlePool *particlePool(s32 kind);
void particlesFree(void);
void particlesFreeAll(void);
void emittersFree(void);
void emittersInit(void);
void particlesInit(s32 triangles, s32 quads, s32 sprites, s32 lines, s32 trails);
void particleFitTriangle(struct Particle *p);
void particleFitQuad(struct Particle *p);

/* effects/rain.c */
void rainInit(s32 intensity, s32 opacity);
void rainFree(void);
void rainChange(s32 index, s32 intensity, s32 opacity, f32 seconds);
void rainFog(void);
void rainSetOpacity(s32 opacity);
void rainUpdate(s32 index, s32 updateRate);
void rainSplashes(s32 player, s32 updateRate);
void rainDrawSplashes(s32 index);
void rainThunder(s32 intensity, s32 opacity, s32 updateRate);
void rainPlaySound(s32 intensity);
void rainMoveLayer(struct RainLayer *layer, s32 updateRate);
void rainDrawLayer(struct RainLayer *layer, struct RainPlace *place, s32 density, f32 wide, f32 tall);

/* effects/weather.c */
void weatherInit(void);
void weatherSetDepth(s16 a, s16 b);
s32 weatherView(void);
void weatherFree(void);
void weatherStart(s32 kind, s32 count, s32 velX, s32 velY, s32 velZ, s32 intensity, s32 opacity);
void weatherChange(s32 view, s32 velX, s32 velY, s32 velZ, s32 intensity, s32 opacity, s32 time);
void weatherUpdate(Gfx **dList, Mtx **mtx, Vertex **vtx, Triangle **tri, s32 updateRate);

/* math/mathutil.c */
void mtxToFixed(MtxF in, s32 out[4][4]);
void guMtxXFMF(MtxF m, f32 x, f32 y, f32 z, f32 *ox, f32 *oy, f32 *oz);
void mtxRotateVec(MtxF m, const Vec3f *in, Vec3f *out);
void mtxMultiply(MtxF a, MtxF b, MtxF out);
void mtxToRsp(MtxF in, Mtx *out);
void randomSetSeed(u32 seed);
void randomSaveSeed(void);
void randomRestoreSeed(void);
u32 randomGetSeed(void);
s32 randomRange(s32 low, s32 high);
void vecReflect(Vec3s *direction, const Vec3s *normal);
void mtxRotateShort(s32 m[4][4], Vec3s *vec);
void mtxFromTransform(MtxF m, const Transform *trans);
void mtxScaleY(MtxF m, f32 scale);
void mtxMoveY(MtxF m, f32 distance);
void mtxFromInverse(MtxF m, const Transform *trans);
void mtxFlatTurn(MtxF m, s32 angle, f32 scale, f32 aspect);
void vecRotateShort(const Vec3s *angles, Vec3s *vec);
void vecRotate(const Transform *trans, Vec3f *vec);
void vecRotateInverse(const Transform *trans, Vec3f *vec);
void vecRotateForward(const Transform *trans, Vec3f *vec);
s32 pointInTriangle(s32 x, s32 z, const Vertex *a, const Vertex *b, const Vertex *c);
void mtxTranslation(MtxF m, f32 x, f32 y, f32 z);
void mtxScaling(MtxF m, f32 x, f32 y, f32 z);
s32 mathAtan2(s32 x, s32 z);
s32 mathAtan2f(f32 x, f32 z);
f32 mathSinf(s16 angle);
f32 mathCosf(s16 angle);
s32 mathCos(s16 angle);
s32 mathSin(s16 angle);
s32 mathSinCoarse(s16 angle);
f32 triangleArea(f32 x1, f32 z1, f32 x2, f32 z2, f32 x3, f32 z3);

/* menus/bonustracks.c */
const char *bonusTrackWorld(s32 track);
s32 bonusTrackIsOpen(s32 track);
void bonusTracksTellEnd(void);
void bonusTracksTell(s32 ticks, s32 plays);

/* menus/caption.c */
void captionSet(const char *from);
void captionDraw(s32 opacity);
void captionHide(void);

/* menus/characterselect.c */
void gameSetKind(s32 kind, s32 *entry);
s32 selectIsAdventure(void);
void selectOpen(s32 kind);
void selectOpenGame(s32 starts);
void selectOnlyPlayer(s32 controller);
void selectInit(void);
void selectDraw(s32 updateRate);
void selectJoin(void);
void selectAllTaken(void);
void selectPlayers(s8 *joined);
void selectTouch(s32 place, s32 x, s32 top, s32 bottom);
void selectComputerRacers(s32 count, s32 adventure);
s32 selectLoop(s32 updateRate);
void selectMovePlayer(s32 player, s8 *places, s32 count, u16 soundMoved, u16 soundStuck);
void selectFree(void);
void selectFadeMusic(s32 updateRate);

/* menus/credits.c */
void creditsInit(void);
void creditsDrawShade(s32 left, s32 top, s32 right, s32 bottom, s32 opacity);
s32 creditsLoop(s32 updateRate);
void creditsFree(void);

/* menus/cutscenemenu.c */
void cutsceneMenuSetList(const s8 *list, s32 number, s32 atEnd, s32 onStart, s32 onBack, s8 *portraits);
void cutsceneMenuInit(void);
s32 cutsceneMenuLoop(s32 updateRate);
void cutsceneMenuFree(void);

/* menus/dialoguemenus.c */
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
f32 dialogueDraw(s32 window, Gfx **dlist, Mtx **mtx, Vertex **vertices);

/* menus/fileselect.c */
void fileSelectInit(void);
void fileDrawSprite(s32 sprite, s32 x, s32 y, s32 r, s32 g, s32 b, s32 opacity);
void fileSelectDraw(s32 updateRate);
s32 fileSelectChoose(s32 updateRate);
void fileSelectCopy(s32 updateRate);
void fileSelectErase(s32 updateRate);
s32 fileSelectLoop(s32 updateRate);
void fileSelectFree(void);

/* menus/gameselect.c */
void cautionInit(void);
s32 cautionLoop(s32 updateRate);
void cautionFree(void);
void gameSelectInit(void);
void gameSelectDraw(s32 updateRate);
s32 gameSelectLoop(s32 updateRate);
void gameSelectFree(void);

/* menus/ghostmenu.c */
void ghostMenuSort(void);
s32 ghostMenuErase(s32 index);
void ghostMenuInit(void);
void ghostMenuDraw(s32 updateRate);
s32 ghostMenuLoop(s32 updateRate);
void ghostMenuFree(void);

/* menus/magiccodes.c */
void magicCodesInit(void);
void magicCodesDraw(s32 updateRate);
s32 magicCodesLoop(s32 updateRate);
void magicCodesFree(void);
void magicListInit(void);
void magicListDraw(s32 updateRate);
void magicCodeExclude(s32 code, s32 group, s32 others);
s32 magicListLoop(s32 updateRate);
void magicListFree(void);
void romChecksumPrint(void);

/* menus/menuassets.c */
void menuTexturesFree(s16 *textures);
void menuTextureFree(s32 texture);
void menuTexturesLoad(s16 *textures);
void menuTextureLoad(s32 texture);
void menuSpritesLoad(s16 *sprites);
void menuSpriteReset(s32 sprite);
void menuAssetsNothing(void);
void menuSpriteDraw(s32 sprite);
void menuModelDraw(ObjectModel *model);

/* menus/menuelements.c */
s32 menuFarX(s32 far, s32 near);
s32 menuFarY(s32 far, s32 near);
void menuDrawTime(s32 time, s32 x, s32 y, u8 r, u8 g, u8 b, u8 small);
void menuDrawNumber(s32 number, s32 x, s32 y, s32 r, s32 g, s32 b, s32 opacity, s32 font, s32 flags);
void menuElementsStart(struct MenuElement *elements, f32 secondsIn, f32 secondsShown, f32 secondsOut, s32 offsetY, s32 spriteOffsetY);
s32 menuElementsUpdate(s32 updateRate);
void menuElementsDraw(s32 state, struct MenuElement *elements, f32 progress);
s32 menuGrown(s32 length);
void menuTouchText(void);
void menuDrawOk(s32 x, s32 y, s32 under, s32 thing);

/* menus/menupanel.c */
void menuPanelsFree(void);
void menuPanelsAlloc(s32 count);
void menuPanelsExchange(struct PanelSet *set);
void menuPanelSetRepeat(f32 u, f32 v);
void menuPanelMake(Gfx **dlist, s32 x, s32 y, s32 width, s32 height, s32 borderWidth, s32 borderHeight, s32 colour, Texture *texture);
void menuPanelsDraw(Gfx **dlist);
void menuPanelsSwap(void);
void menuDrawBorder(Gfx **dlist, s32 x, s32 y, s32 width, s32 height, s32 borderWidth, s32 borderHeight, s32 topColour, s32 rightColour, s32 bottomColour, s32 leftColour);

/* menus/menusettings.c */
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

/* menus/menushared.c */
void menuSetPairTextures(void);
void menuSetVehicleSigns(void);
void menuSetArrowTextures(void);
void menuReadControllers(void);

/* menus/menustate.c */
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
s32 menuRecordVehicle(void);
void menuSetVehicleOf(s32 player, s32 vehicle);
s8 *menuCharacters(void);
s32 menuCharacterOf(s32 player);
void menuSetTracksMode(s32 on);
s32 menuIsTracksMode(void);
void menuUnlockCodes(s32 flags);
s32 menuActiveCodes(void);
s32 menuPlayerCount(void);
s32 menuViewerCount(void);
s32 menuRacingPlayerCount(void);
s32 menuRacerCount(void);
struct GameState **menuSaveFiles(void);
void menuKeepTrackChoice(void);

/* menus/menusystem.c */
void menuLoadText(s32 language);
void menuInit(void);
void menuSkipTitleFade(void);
void menuOpen(s32 menu);
void menuCloseOpen(void);
s32 menuUpdate(Gfx **dlist, Mtx **mtx, Vertex **vertices, Triangle **triangles, s32 updateRate);
void menuJoinSaves(void);
void menuDrawBlinkingText(Gfx **dlist, s32 updateRate);

/* menus/nameentry.c */
void nameUnpack(s32 packed, char *name, s32 letters);
s32 namePack(char *name, s32 letters);
void nameTrim(char *from, char *to);
void nameEntryStart(s32 y, s32 nameX, s32 nameY, s32 font, s32 *letter, char *name, s32 length);
void nameEntryDraw(s32 updateRate);
s32 nameEntryLoop(s32 updateRate);
void nameEntryFree(void);

/* menus/netmenu.c */
char *networkText(void);
void netMenuInit(void);
void netMenuFree(void);
s32 netMenuIsAway(void);
s32 netMenuLoop(s32 updateRate);

/* menus/optionsscreen.c */
void optionsInit(void);
void optionsDraw(s32 updateRate);
s32 optionsLoop(s32 updateRate);
void optionsFree(void);
void audioOptionsInit(void);
void audioOptionsDraw(s32 updateRate);
s32 audioOptionsLoop(s32 updateRate);
void audioOptionsFree(void);

/* menus/padnames.c */
void padNamesDraw(Gfx **dlist);

/* menus/paklist.c */
s32 pakListRead(s32 *controller, s32 direction);
s32 pakListPickMessage(void);
void pakCheckInit(void);
s32 pakCheckLoop(s32 updateRate);
void pakCheckFree(void);
void pakListInit(void);
void pakListDraw(s32 updateRate);

/* menus/paklistinput.c */
s32 pakListLoop(s32 updateRate);
void pakListFree(void);

/* menus/pausemenu.c */
void pauseMenuInit(void);
void pauseMenuDraw(s32 updateRate);
s32 pauseMenuLoop(Gfx **dlist, s32 updateRate);
void pauseMenuClose(void);
void pauseMenuCancel(void);
s32 pauseMenuHasWay(s32 leaves);
s32 pauseMenuTakeWay(s32 leaves);

/* menus/pausescreen.c */
char *keysText(void);
char *exitGameText(void);
void exitGame(void);
s32 pauseScreenAsk(s32 player);
s32 pauseScreenToTitle(void);
void pauseScreenAtTitle(void);
s32 pauseScreenAnswer(void);
void pauseScreenInit(void);
void fpsDraw(Gfx **dlist);
s32 pauseScreenFrame(Gfx **dlist, Mtx **mtx, s32 shown);
void pauseScreenRun(Gfx *behind);

/* menus/postrace.c */
void menuSetPortraits(void);
void postRaceInit(s32 kind, s32 arg1);
void postRaceLoadStep(void);
void postRaceUpdateMusic(s32 updateRate);
void postRaceDraw(s32 updateRate);
void postRaceSetMessage(s32 message);
s32 postRaceLoop(Gfx **dlist, Mtx **mtx, Vertex **vertices, s32 updateRate);
void postRaceFree(void);

/* menus/racehud.c */
void hudInit(s32 layout);
void hudReset(void);
void hudFree(void);
u8 hudIsInPlace(void);
void hudDrawView(Gfx **dlist, Mtx **mtx, Vertex **vertices, Object *obj, s32 updateRate);
void hudStopSounds(void);
void hudUpdateSounds(s32 updateRate);

/* menus/racehuddraw.c */
void hudAnchor(s32 view, s32 across, s32 down);
f32 hudSlideOut(f32 x, f32 rest);
void hudDrawMoved(struct HudElement *element, f32 move);
void hudDrawSliding(struct HudElement *element, f32 rest);
void hudDrawWaiting(void);
void hudFreeAsset(s32 asset);
Object *hudSpawnAsset(s32 asset);
void hudDrawAll(Gfx **dlist, Mtx **mtx, Vertex **vertices, s32 updateRate);
void hudPlaceMapMark(f32 x, f32 z, f32 sine, f32 cosine, f32 ratio);
void hudDrawElement(const struct HudElement *element, const void *owner, s32 part);
void hudDrawModel(ObjectModel *model);
void hudHide(s32 leave);
void hudHideNow(s32 leave);
void hudRestart(void);
void hudSetOn(u8 on);

/* menus/racehudfinish.c */
void hudDrawCoins(Racer *racer, s32 updateRate);
void hudDrawWinner(Racer *racer, s32 updateRate);
void hudNothing(s32 a, s32 b, s32 c);
void hudDrawPosition(Racer *racer, s32 updateRate);
void hudDrawLaps(Racer *racer, s32 updateRate);
void hudDrawWrongWay(Racer *racer, s32 updateRate);
void hudDrawFinishTimes(Racer *racer);
void hudDrawFinishTime(struct HudElement *element, char *word);
void hudDrawFinish(Racer *racer, s32 updateRate);

/* menus/racehuditems.c */
void hudSayResult(Racer *racer);
void hudDrawTrialFinish(Racer *racer, s32 updateRate);
void hudDrawBalloons(Racer *racer);
void hudSay(u16 sound);
void hudSayLater(u16 sound, f32 seconds, s32 owner);
void hudSayNot(u16 sound, s32 owner);
void hudDrawItem(Object *obj, s32 updateRate);
void hudDrawMagnet(Object *obj);
void hudDrawRaceTime(Racer *racer, s32 updateRate);
void hudDrawTime(const void *owner, s32 row, s32 x, s32 y, s32 minutes, s32 seconds, s32 hundredths, s32 small);
void hudLoadMap(struct LevelModel *level);
s8 hudGetMapMode(void);

/* menus/racehudmodes.c */
void hudDrawRace(s32 countdown, Object *obj, s32 updateRate);
void hudDrawTurnSign(Racer *racer, s32 updateRate);
void hudDrawBananaChallenge(s32 countdown, Object *obj, s32 updateRate);
void hudDrawEggChallenge(s32 countdown, Object *obj, s32 updateRate);
void hudAnchorRacer(s32 number);
void hudDrawEggs(Object *obj, s32 updateRate);
void hudDrawRacerEggs(Racer *racer, s32 updateRate);
void hudDrawBattle(s32 countdown, Object *obj, s32 updateRate);
void hudDrawLives(Object *obj, s32 updateRate);
void hudDrawRacerLives(Racer *racer, s32 updateRate);
void hudDrawBossRace(s32 countdown, Object *obj, s32 updateRate);
void hudDrawTajRace(s32 countdown, Object *obj, s32 updateRate);
void hudDrawHub(Object *obj, s32 updateRate);

/* menus/racehudtrial.c */
void hudDrawTimeTrial(s32 countdown, Object *obj, s32 updateRate);
void hudWatchSetPose(u8 face, u8 nextFace, u8 pose, u8 speed, u8 swings);
void hudRestNeedle(void);
void hudDrawSpeed(Object *obj, s32 updateRate);
void hudDrawStart(s32 countdown, s32 updateRate);
void hudDrawBananas(Racer *racer, s32 updateRate);
void hudDrawBananasAt(Racer *racer, s32 updateRate);
void hudDrawChallengeBananas(Racer *racer);

/* menus/racetally.c */
void raceTallyInit(void);
void raceTallyDraw(s32 updateRate, f32 away);
s32 raceTallyLoop(s32 updateRate);
void raceTallyFree(void);

/* menus/roster.c */
s32 characterCount(void);
s32 characterLike(s32 character);
s32 characterObject(s32 character, s32 vehicle);
s32 characterSound(s32 first, s32 which, s32 character);
char *characterName(s32 character);
const u8 *characterColour(s32 character);
s32 characterHudPortrait(s32 character);
s32 characterPicture(s32 character);
void rosterPortraits(void);
struct MenuTexture *characterPortrait(s32 character);
void rosterWithDiddy(s32 picture, void (*each)(s32 picture));
s32 newcomersOpen(void);
void rosterAdventureWon(void);
s32 rosterFromSaves(struct GameState **files);
s32 rosterScene(s32 adventure);
struct SelectPlace *rosterPlaces(s32 *count, s32 adventure);

/* menus/saveoptions.c */
void saveOptionsInit(void);
void saveOptionsDrawEntry(struct SaveEntry *entry, s32 x, s32 y);
void saveOptionsDraw(s32 updateRate);
s32 saveOptionsAddFreeSpace(s32 controller, s32 *pakState, struct SaveEntry *entries, s32 *count, s32 size, s32 slot);
void saveOptionsAddNewGames(struct SaveEntry *entries, s32 *count);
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

/* menus/sceneload.c */
s32 sceneLoadPending(void);
void sceneLoadTick(void);
void sceneLoadCancel(void);
s32 sceneLoadStart(s32 level, s32 cutscene);

/* menus/story.c */
s32 storyIsThere(void);
void storyInit(void);
void storyFree(void);
s32 storyLoop(s32 updateRate);

/* menus/textbox.c */
void subtitlesInit(void);
void subtitlesFree(void);
void subtitlesSet(s32 on);
void subtitlesDraw(void);
void subtitlesNext(void);
void subtitlesUpdate(s32 ticks);
void textboxInit(void);
void textboxFree(void);
void textboxSetNumber(s32 number);
void textboxCancelDelayed(void);
void textboxShowLater(s32 textId, f32 seconds);
void textboxShow(s32 textId);
s32 textboxState(void);
void textboxUpdate(s32 ticks);
s32 textboxDraw(void);
s32 textboxCommand(s32 at, struct TextboxStyle *style);

/* menus/titlescreen.c */
void logosInit(void);
s32 logosLoop(s32 updateRate);
void logosSetUpGame(void);
void titleDrawCast(f32 seconds);
void titleInit(void);
void titleDraw(s32 updateRate, f32 seconds);
s32 titleLoop(s32 updateRate);
void titleFree(void);

/* menus/trackselect.c */
void trackViewSet(s32 x, s32 y, s32 step);
s32 trackBackgroundOn(void);
void trackSelectInit(void);
void trackSetScreen(s32 screen);
s32 trackSelectLoop(s32 updateRate);
void trackSelectFree(void);
void trackSelectLeave(void);
void trackBackgroundDraw(Gfx **dlist, void *matrices);
void trackPanelDraw(s32 x, s32 y, char *title, char *name, s32 opacity, s32 sprite, s32 chosen, struct MenuTexture *border, s32 arrows, s32 key);
void trackPanelsDraw(s32 updateRate);
void trackSelectScroll(s32 updateRate);
void trackSelectInput(s32 updateRate);

/* menus/tracksetup.c */
void trackSetUpVoice(s32 updateRate);
s32 setUpVehicleLine(s32 vehicles, s32 vehicle);
void setUpTouch(s32 id, s32 line, s32 chosen, s32 x, s32 y, s32 asked, s32 choice);
s32 trackVehiclesOpen(void);
void trackSetUpVehicles(void);
void trackSetUpDraw(s32 updateRate);
void trackSetUpInput(s32 updateRate);
s32 trackFindBonus(s32 level);
s16 levelNameSound(s32 level);
void trackEntryInit(void);

/* menus/trackvehicle.c */
void trackVehicleDraw(s32 updateRate, s32 stage, s32 silverCoins);
s32 trackVehicleLoop(s32 updateRate);
void trackVehicleFree(void);

/* menus/trophyrace.c */
void trophyRaceStart(void);
void trophyRoundInit(void);
void trophyRoundDraw(s32 updateRate);
s32 trophyRoundLoop(s32 updateRate);
void trophyRoundFree(void);

/* menus/trophyrankings.c */
void trophyRankingsSetUp(s32 rankings);
void trophyRankingsInit(void);
void trophyRankingsDraw(s32 updateRate);
s32 trophyRankingsLoop(s32 updateRate);
void trophyRankingsFree(void);
s32 trophyRaceWorld(void);

/* net/netgame.c */
s32 netGameState(void);
s32 netGameWhy(void);
s32 netGameIsHost(void);
s32 netGameCount(void);
s32 netGameLocal(void);
s32 netGameLevel(void);
s32 netGameComputers(void);
const struct NetPlayer *netGamePlayer(s32 player);
s32 netGameIsOpen(void);
s32 netGameNearby(void);
void netGameSetNearby(s32 on);
void netGameSearch(void);
s32 netGameHost(s32 character, s32 level);
void netGameJoin(const struct NetFound *found, s32 character);
void netGameLeave(void);
void netGameWish(s32 character, s32 vehicle);
void netGameSetReady(s32 ready);
s32 netGameAllReady(void);
s32 netGameIsTaken(s32 character);
void netGameSetLevel(s32 level);
void netGameSetComputers(s32 on);
s32 netGameCanBegin(void);
void netGameBegin(void);
void netGameLoad(void);
void netGameEndRace(void);
void netGameTick(void);
void netGamePoll(void);
s32 netGameTicks(s32 tick);
struct NetInput netGameOwnInput(s32 tick, struct NetInput held);
void netGameSend(void);
void netGameRace(void);
void netGameFrame(void);

/* net/netoverlay.c */
s32 netOverlayIsOpen(void);
void netOverlayStart(void);
void netOverlayTick(struct NetInput held);
struct NetInput netOverlayInput(struct NetInput held);
void netOverlayDraw(Gfx **dlist, Mtx **mtx, Vertex **vertices);

/* net/netpacket.c */
void packetStart(struct NetPacket *packet, s32 kind);
void packetPut8(struct NetPacket *packet, u32 value);
void packetPut16(struct NetPacket *packet, u32 value);
void packetPut32(struct NetPacket *packet, u32 value);
void packetSend(const struct NetPacket *packet, NetAddress to);
u32 packetGet8(struct NetPacket *packet);
u32 packetGet16(struct NetPacket *packet);
u32 packetGet32(struct NetPacket *packet);
s32 packetReceive(struct NetPacket *packet, NetAddress *from, s32 *version);

/* net/netrace.c */
s32 netRaceIsOn(void);
s32 netRaceIsTicking(void);
s32 netRaceIsAgain(void);
s32 netRaceIsShowing(void);
s32 netRaceLocal(void);
s32 netRaceViews(s32 layout);
s32 netRaceTick(void);
s32 netRaceWaitsFor(void);
s32 netRaceIsRunning(void);
s32 netRaceIsOver(void);
const struct NetRaceResult *netRaceGetResult(void);
s32 netRaceHudIsInPlace(void);
s32 netRaceTells(s32 kind, s32 value);
void netRaceTakeInput(s32 player, s32 tick, struct NetInput input);
void netRaceLoses(s32 player, s32 tick);
s32 netRaceKnown(s32 player);
s32 netRaceLostAt(s32 player);
s32 netRaceNextTick(void);
s32 netRaceGetInput(s32 player, s32 tick, struct NetInput *input);
s32 netRaceCertain(void);
s32 netRaceHashAt(s32 tick, u32 *hash);
void netRaceKeepStart(void);
void netRaceBegin(const struct NetRaceSetup *setup);
s32 netRaceRacers(void);
void netRaceStart(void);
void netRaceEnd(void);
s32 netRaceFrame(void);
void netRaceShown(void);

/* net/netsearch.c */
void searchAsk(NetAddress at);
void searchStart(void);
void searchTick(void);
void searchTake(struct NetPacket *packet, NetAddress from, s32 version);
s32 searchCount(void);
const struct NetFound *searchGet(s32 i);

/* net/netsound.c */
void netSoundOwner(s32 racer);
s32 netSoundLength(u16 soundId, f32 pitch);
void netSoundPlay(u16 id, s32 raw, s32 placed, f32 x, f32 y, f32 z, struct SoundState **handle);
void netSoundStop(struct SoundState *state);
void netSoundStopLooped(void);
void netSoundSend(struct SoundState *state, s16 type, u32 value);
void netSoundForget(const void *memory, size_t size);
void netVehicleNote(Object *obj, u32 pressed, u32 held);
void netSoundsTick(void);
struct SoundPointReal *netSoundPoint(struct SoundPoint *point);
void netSoundsShow(void);
void netSoundsStop(void);

/* net/nettest.c */
s32 netAutoInput(s32 tick, struct NetInput *out);
s32 netTestStart(void);
void netTestPoll(void);
void netTestTell(void);
s32 netTestInput(s32 tick, struct NetInput *input);
s32 netTestRuns(void);
void netTestHashes(void);
s32 netTestMenu(void);
void netTestPlay(void);

/* net/racestate.c */
void raceStateSave(struct RaceState *to);
void raceStateRestore(const struct RaceState *from);
void raceStateFree(struct RaceState *state);
void raceStateLetGo(void);
s32 raceStateCompare(const struct RaceState *with, const char *why);
u32 raceStateHash(void);

/* objects/actorpath.c */
void actorsStart(void);
void actorSetUp(Object *key, Object *actor);
void actorMake(Object *key, struct ActorKey *entry);
s8 actorsGetListId(void);
void actorsSetListId(s32 id);
s32 trackCountKeys(s32 track);
void actorsHold(void);
s32 actorUpdate(Object *actor, s32 ticks, Object *animated);
s32 actorClaimPriority(s8 priority);
void actorStart(Object *actor, struct ActorState *state, struct ActorKey *entry);
void actorReachKey(Object *actor, struct ActorKey *entry, struct ActorState *state, s32 first);
void actorStartTrack(s32 track);
s8 actorsGetSignals(void);
s32 actorFinish(Object *actor, s32 ticks);
s32 actorPlace(s32 track);
f32 curveAt(f32 *points, s32 index, f32 t);
f32 curveAtWithSlope(f32 *points, s32 index, f32 t, f32 *slope);
f32 curveSlope(f32 *points, s32 index, f32 t);
f32 lineAt(f32 *points, s32 index, f32 t);
f32 lineAtWithSlope(f32 *points, s32 index, f32 t, f32 *slope);

/* objects/ainodes.c */
void nodesInit(void);
s32 nodeZoneAt(f32 y);
s32 nodeAdd(Object *obj);
s32 nodeNearest(f32 x, f32 y, f32 z, s32 mode);
f32 nodePathMove(struct Walker *path, Object *obj, f32 speed, f32 distance, s32 user);
s32 nodeNext(s32 number, s32 from, s32 user);
s32 nodeFindWay(s32 start, s32 target, s32 from, s32 user);
void nodesMarkChanged(void);
void nodeTouch(s32 number);
Object *nodeGetTouchedBefore(s32 *number);
Object *nodeGet(s32 number);

/* objects/animate.c */
s32 objectAnimate(Object *obj);

/* objects/bigracer.c */
s32 characterIsBig(s32 character);
s32 characterVehicle(s32 character, s32 vehicle);
s32 objectIsBigRacer(const Object *obj);
void bigRacerUpdate(Object *obj, s32 ticks);
void bigRacerCamera(const Object *obj, f32 *distance, f32 *height);
void bigRacerShield(const Object *obj, Transform *shield, f32 *stretch);
f32 bigRacerMagnet(const Object *obj);
void bigRacerPose(Object *obj, s32 on);
s32 bigRacerCarpet(Object *obj);
void bigRacerCarpetEnd(Object *obj);

/* objects/boosteffects.c */
void boostsInit(void);
void boostsFree(void);
void boostBuildCone(struct BoostCone *cone, Transform *trans, f32 radius, f32 length, s16 angle, Texture *texture);
void boostShow(Object *owner, s32 index, s32 vehicle, s32 look, s32 claim);
void boostsUpdate(s32 ticks);
Object *boostObject(s32 index);

/* objects/checkpoints.c */
void checkpointSetPath(s32 path);
s16 checkpointGetPath(void);
void checkpointsInit(void);
s32 checkpointPassed(s32 index, Object *obj, f32 oldX, f32 oldY, f32 oldZ, f32 *way, u8 *onBranch);
s32 checkpointCurve(Object *obj, s32 index, u8 branch, s32 sideways, s32 up, f32 way, f32 *outX, f32 *outY, f32 *outZ);
f32 racerDistanceTo(Racer *racer, Racer *other);
f32 racerDistanceLeftInLap(Racer *racer);
struct Checkpoint *checkpointAt(s32 index);
struct Checkpoint *checkpointGet(s32 index, s32 branch);
s32 checkpointCount(void);

/* objects/cutsceneobjects.c */
s8 countdownTick(s32 index);
void countdownStart(s32 index);
void kind39GetPlace(s32 number, f32 *x, f32 *y, f32 *z);
s16 cutsceneGetId(void);
void cutsceneSetFirstId(s32 id);
void cutsceneSetId(s32 id);
void cutscenePartObjects(void);
void cutsceneSwapIn(s8 notSolid);
void cutsceneSwapOut(void);
void cutsceneInit(void);

/* objects/kinds/animated.c */
void animationInit(Object *obj, struct ActorKey *entry, s32 again);
void animatedLoop(Object *obj, s32 updateRate);
void doorOpenerLoop(Object *obj, s32 updateRate);
void overridePositionInit(Object *obj, ObjectEntry *entry);
void animatedNothing(Object *obj, ObjectEntry *entry);
void pigShipInit(Object *obj, ObjectEntry *entry);
void pigShipLoop(Object *obj, s32 updateRate);
void hoverAnimatedLoop(Object *obj, s32 updateRate);
void solidAnimatedInit(Object *obj, ObjectEntry *entry);
void solidAnimatedLoop(Object *obj, s32 updateRate);
void solidPlainInit(Object *obj, ObjectEntry *entry);
void solidNoisyInit(Object *obj, ObjectEntry *entry);
void solidPlainNoisyInit(Object *obj, ObjectEntry *entry);
void solidNoisyLoop(Object *obj, s32 updateRate);
void animatedNothing2(Object *obj, ObjectEntry *entry);
void characterSelectLoop(Object *obj, s32 updateRate);
void cameraAnimatedLoop(Object *obj, s32 updateRate);
void animatedNothing3(Object *obj, ObjectEntry *entry);
void carAnimatedLoop(Object *obj, s32 updateRate);
void dinosaurInit(Object *obj, ObjectEntry *entry);
void dinosaurLoop(Object *obj, s32 updateRate);

/* objects/kinds/animatedthings.c */
void boostedThingUpdate(Object *obj, s32 updateRate);
void levelNameInit(Object *obj, struct LevelNameEntry *entry);
void levelNameUpdate(Object *obj, s32 updateRate);
void turningThingUpdate(Object *obj, s32 updateRate);

/* objects/kinds/bananas.c */
void bananaThiefInit(Object *obj, struct BananaThiefEntry *entry);
void bananaThiefUpdate(Object *obj, s32 updateRate);
void flyingBananaInit(Object *obj, ObjectEntry *entry);
void flyingBananaUpdate(Object *obj, s32 updateRate);
void bananaSpawnerInit(Object *obj, ObjectEntry *entry);
void bananaSpawnerUpdate(Object *obj, s32 updateRate);
void bananaInit(Object *obj, ObjectEntry *entry);
void bananaUpdate(Object *obj, s32 updateRate);

/* objects/kinds/butterfly.c */
void butterflyInit(Object *obj, struct ButterflyEntry *entry, s32 again);
void butterflyUpdate(Object *obj, s32 updateRate);

/* objects/kinds/collectables.c */
void silverCoinInit2(Object *obj, ObjectEntry *entry);
void silverCoinInit(Object *obj, ObjectEntry *entry);
void silverCoinUpdate(Object *obj, s32 updateRate);
void worldKeyInit(Object *obj, struct WorldKeyEntry *entry);
void worldKeyUpdate(Object *obj, s32 updateRate);
void weaponBalloonInit(Object *obj, struct WeaponBalloonEntry *entry);
void weaponBalloonUpdate(Object *obj, s32 updateRate);
void kind23Init(Object *obj, ObjectEntry *entry);
void kind23Update(Object *obj, s32 updateRate);

/* objects/kinds/doors.c */
void doorInit(Object *obj, struct DoorEntry *entry);
void doorUpdate(Object *obj, s32 updateRate);
void ttDoorInit(Object *obj, struct TTDoorEntry *entry);
void ttDoorUpdate(Object *obj, s32 updateRate);
void triggerInit(Object *obj, struct TriggerEntry *entry);
void triggerUpdate(Object *obj, s32 updateRate);
void bridgeInit(Object *obj, struct BridgeEntry *entry);
void bridgeUpdate(Object *obj, s32 updateRate);
void bridgeSwitchInit(Object *obj, struct SwitchEntry *entry);
void bridgeSwitchUpdate(Object *obj, s32 updateRate);

/* objects/kinds/effectbox.c */
void torchInit(Object *obj, struct TorchEntry *entry);
void torchLoop(Object *obj, s32 updateRate);
void effectBoxInit(Object *obj, struct EffectBoxEntry *entry);
void effectBoxLoop(Object *obj, s32 updateRate);

/* objects/kinds/eggs.c */
void eggInit(Object *obj, ObjectEntry *entry);
void eggLoop(Object *obj, s32 updateRate);
void eggCreatorInit(Object *obj, ObjectEntry *entry);
void eggCreatorLoop(Object *obj, s32 updateRate);
void eggTake(Object *obj, struct Egg *egg);

/* objects/kinds/emitters.c */
void bubblerInit(Object *obj, struct BubblerEntry *entry);
void bubblerUpdate(Object *obj, s32 updateRate);
void boostInit(Object *obj, struct BoostEntry *entry);
void kind94Init(Object *obj, ObjectEntry *entry, s32 again);
void kind94Update(Object *obj, s32 updateRate);
void nearEmitterInit(Object *obj, ObjectEntry *entry);
void nearEmitterUpdate(Object *obj, s32 updateRate);

/* objects/kinds/fish.c */
void fishInit(Object *obj, struct FishEntry *entry, s32 again);
void fishLoop(Object *obj, s32 updateRate);

/* objects/kinds/frog.c */
void frogInit(Object *obj, struct FrogEntry *entry);
void frogUpdate(Object *obj, s32 updateRate);

/* objects/kinds/gates.c */
void infoPointInit(Object *obj, struct InfoPointEntry *entry);
void infoPointLoop(Object *obj, s32 updateRate);
void exitInit(Object *obj, struct ExitEntry *entry);
void exitLoop(Object *obj, s32 updateRate);
void cameraControlInit(Object *obj, struct ByteEntry *entry);
void cameraControlLoop(Object *obj, s32 updateRate);
void setupPointInit(Object *obj, struct SetupPointEntry *entry);
void setupPointLoop(Object *obj, s32 updateRate);
void checkpointInit(Object *obj, struct CheckpointEntry *entry, s32 again);
void checkpointLoop(Object *obj, s32 updateRate);
void vehicleGateInit(Object *obj, struct GateEntry *entry);
void vehicleGateLoop(Object *obj, s32 updateRate);
void bonusGateInit(Object *obj, struct GateEntry *entry);

/* objects/kinds/goldenballoon.c */
void bananaGateUpdate(Object *obj, s32 updateRate);
void goldenBalloonInit(Object *obj, struct GoldenBalloonEntry *entry);
void goldenBalloonUpdate(Object *obj, s32 updateRate);

/* objects/kinds/hubplaces.c */
void trophyCabinetInit(Object *obj, struct YawEntry *entry);
void trophyCabinetLoop(Object *obj, s32 updateRate);
void hornPlaceInit(Object *obj, struct SceneryEntry *entry);
void hornPlaceLoop(Object *obj, s32 updateRate);
void warpInit(Object *obj, struct ByteEntry *entry);
void warpLoop(Object *obj, s32 updateRate);

/* objects/kinds/lasers.c */
void shotInit(Object *obj, ObjectEntry *entry);
void shotLoop(Object *obj, s32 updateRate);
void laserGunInit(Object *obj, struct LaserGunEntry *entry);
void laserGunLoop(Object *obj, s32 updateRate);
void laserBoltInit(Object *obj, ObjectEntry *entry);
void laserBoltLoop(Object *obj, s32 updateRate);

/* objects/kinds/markers.c */
void kind40Init(Object *obj, ObjectEntry *entry);
void kind40Update(Object *obj, s32 updateRate);
void cameraNodeInit(Object *obj, struct FogChangerEntry *entry);
void skyControlInit(Object *obj, struct SkyControlEntry *entry);
void skyControlUpdate(Object *obj, s32 updateRate);
void nodeInit(Object *obj, struct NodeEntry *entry);
void nodeUpdate(Object *obj, s32 updateRate);

/* objects/kinds/musicfades.c */
void musicFadeInit(Object *obj, struct MusicFadeEntry *entry);
void musicPointInit(Object *obj, struct MusicPointEntry *entry);
void musicSetInit(Object *obj, struct MusicSetEntry *entry);

/* objects/kinds/parkwarden.c */
void wardenInit(Object *obj, ObjectEntry *entry);
void wardenSetGreeting(u16 soundId);
void wardenLoop(Object *obj, s32 updateRate);
void wardenSpeak(u16 soundId, s32 stop);
void goldenWardenLoop(Object *obj, s32 updateRate);
f32 talkerHeight(void);

/* objects/kinds/racemarkers.c */
void ghostInit(Object *obj, ObjectEntry *entry);
void ghostLoop(Object *obj, s32 updateRate);
void characterFlagInit(Object *obj, struct FlagEntry *entry);
void characterFlagLoop(Object *obj, s32 updateRate);
void positionArrowInit(Object *obj, ObjectEntry *entry);
void positionArrowLoop(Object *obj, s32 updateRate);
s32 positionArrowInView(Object *obj);

/* objects/kinds/scenery.c */
void sceneryInit(Object *obj, struct SceneryEntry *entry);
void sceneryLoop(Object *obj, s32 updateRate);

/* objects/kinds/smoke.c */
void lavaSpurtInit(Object *obj, struct TimedEntry *entry);
void lavaSpurtLoop(Object *obj, s32 updateRate);
void smokeInit(Object *obj, ObjectEntry *entry);
void smokeLoop(Object *obj, s32 updateRate);
void burstInit(Object *obj, ObjectEntry *entry);
void burstLoop(Object *obj, s32 updateRate);
void wardenSmokeInit(Object *obj, ObjectEntry *entry);
void wardenSmokeLoop(Object *obj, s32 updateRate);
void explosionInit(Object *obj, ObjectEntry *entry);
void explosionLoop(Object *obj, s32 updateRate);

/* objects/kinds/soundplaces.c */
void pointSoundInit(Object *obj, struct PointSoundEntry *entry);
void lineSoundInit(Object *obj, struct LineSoundEntry *entry);
void reverbInit(Object *obj, struct ReverbEntry *entry);

/* objects/kinds/surroundings.c */
void texScrollInit(Object *obj, struct TexScrollEntry *entry, s32 again);
void texScrollUpdate(Object *obj, s32 updateRate);
void lightInit(Object *obj, ObjectEntry *entry, s32 again);
void buoyInit(Object *obj, ObjectEntry *entry, s32 again);
void buoyUpdate(Object *obj, s32 updateRate);
void logInit(Object *obj, struct LogEntry *entry, s32 again);
void logUpdate(Object *obj, s32 updateRate);
void weatherZoneInit(Object *obj, struct WeatherEntry *entry);
void weatherZoneUpdate(Object *obj, s32 updateRate);
void lensFlareInit(Object *obj, ObjectEntry *entry);
void lensFlareSwitchInit(Object *obj, struct FlareSwitchEntry *entry, s32 again);
void waveGeneratorInit(Object *obj, ObjectEntry *entry, s32 again);

/* objects/kinds/textureanimator.c */
void animatorInit(Object *obj, struct AnimatorEntry *entry, s32 again);
void animatorLoop(Object *obj, s32 updateRate);

/* objects/kinds/timekeeper.c */
void timekeeperInit(Object *obj, ObjectEntry *entry);
void timekeeperLoop(Object *obj, s32 updateRate);
void timekeeperSpeak(u16 soundId, s32 stop);

/* objects/kinds/weapons.c */
void weaponInit(Object *obj, ObjectEntry *entry);
void weaponUpdate(Object *obj, s32 updateRate);
void rocketUpdate(Object *obj, s32 updateRate);
void rocketFlyStraight(Object *obj, s32 updateRate, struct WeaponState *weapon);
void rocketFlyHoming(Object *obj, s32 updateRate, struct WeaponState *weapon);
void rocketSoundsReset(void);
void rocketSoundsRemove(void);
void rocketUpdateSound(Object *obj, struct WeaponState *weapon, u16 soundId);
void trapUpdate(Object *obj, s32 updateRate);
void explosionMake(f32 x, f32 y, f32 z, s32 objectId, s32 soundId, f32 scale, s32 setting);

/* objects/kinds/zippers.c */
void airZipperInit(Object *obj, struct SceneryEntry *entry);
void airZipperLoop(Object *obj, s32 updateRate);
void groundZipperInit(Object *obj, struct SceneryEntry *entry);
void groundZipperLoop(Object *obj, s32 updateRate);

/* objects/kindtable.c */
size_t kindDataSize(s32 kind);
void kindInit(Object *obj, ObjectEntry *entry);
s32 kindParts(s32 kind);
void kindUpdate(Object *obj, s32 ticks);

/* objects/lights.c */
void lightsFree(void);
void lightsInit(s32 count);
struct Light *lightAddFromMap(Object *obj, struct LightMapEntry *entry);
struct Light *lightAddToObject(Object *obj, struct ObjectLight *entry);
void lightTurnOff(struct Light *light);
void lightTurnOn(struct Light *light);
void lightToggle(struct Light *light);
void lightFadeColour(struct Light *light, s32 r, s32 rTime, s32 g, s32 gTime, s32 b, s32 bTime);
void lightFadeBrightness(struct Light *light, s32 brightness, s32 time);
void lightsUpdate(s32 ticks);
void lightUpdate(struct Light *light, s32 ticks);
void lightRemove(struct Light *light);
s32 lightsGetCount(void);
void objectSetLights(Object *obj);
void lightsMix(void);
f32 lightGetStrength(struct Light *light);
f32 lightGetFacing(struct Light *light);

/* objects/mapentries.c */
void mapFinish(s32 slot);
s32 mapOfObject(Object *obj);
void mapRemoveEntry(ObjectEntry *entry);
void mapReplaceEntry(u8 *entry, u8 *other);
ObjectEntry *mapAddEntry(ObjectEntry *entry, s32 slot);
Object *objectAt(s32 index);
Object **objectList(s32 *first, s32 *count);
s32 objectListCount(void);
s32 objectParticleCount(void);
void objectListAddParticle(Object *particle);

/* objects/models.c */
void modelsInit(void);
ModelInstance *modelNew(s32 id, s32 wants);
ModelInstance *modelNewInstance(ObjectModel *model, s32 wants);
void modelFreeInstance(ModelInstance *instance);
void modelFree(ObjectModel *model);
void modelMakePlanes(ObjectModel *model);
void modelFindNeighbours(ObjectModel *model);
s32 modelFindEdge(ObjectModel *model, s32 skip, s32 from, s32 to, s32 *batchFound, s32 *edge);
s32 edgeIsSame(Vertex *vertices, s32 a, s32 b, s32 c, s32 d);
s32 modelMakeNormals(ObjectModel *model);
void modelsLimitMotions(s32 count);
void objectFixAnimation(Object *obj);

/* objects/musiczones.c */
Object *objectFindKind62(void);
void musicZonesUpdate(Object *obj, f32 oldX, f32 oldY, f32 oldZ, s32 updateRate);

/* objects/objectbatches.c */
void objectScrollTexture(Object *obj, s32 ticks);
void objectModelsAge(void);
s32 objectDrawBatches(ObjectModel *model, Object *obj, s32 first, s32 mode, s32 headTurned);
s32 objectListSplit(s32 *count);
void objectMarkCut(struct BlockTreeNode *cut, s32 unused, s32 start, s32 end, s32 *first, s32 *last, s32 mark);

/* objects/objectcollision.c */
void objectsCollide(void);
void objectCollidePair(Object *obj, Object *other);
void racerBump(Object *obj, Racer *racer);
void objectCollideModelBalls(Object *obj, Object *other);
void collisionInit(Object *obj);
Object *objectFindKind85(f32 x, f32 y, f32 z, f32 range, s32 flat);
s32 racersNear(f32 x, f32 y, f32 z, f32 range, s32 flat, Object **found);
void collisionUpdateMatrices(Object *obj);
s32 objectHitModels(Object *obj, s32 count, s32 *hits, f32 *oldPos, f32 *newPos, f32 *radii, s8 *surfaces);
struct ModelContact *contactTake(Object *obj, Object *model);
struct ModelContact *contactNew(Object *obj, Object *model);
void contactsTick(void);
s32 modelPushCorners(ObjectModel *model, s32 count, s32 *hits, f32 *oldX, f32 *oldY, f32 *oldZ, f32 *newX, f32 *newY, f32 *newZ, f32 *radii, s8 *surfaces, f32 scale);

/* objects/objectdraw.c */
void objectDrawMesh(Object *obj, const Vertex *vertices, s32 vertexCount, const Triangle *triangles, s32 triangleCount, Texture *texture, s32 flags, s32 frame, f32 stretch);
void objectDrawOwnMesh(Object *obj);
void objectDrawSprite(Object *obj);
void objectsOwnLight(s32 on);
void objectDrawModel(Object *obj);
void laterListsReset(void);
void laterListsDraw(Gfx **dlist);
void laterListStart(Gfx **dlist);
void laterListEnd(Gfx **dlist);
void objectDrawBelow(Gfx **dlist, Mtx **matrices, Vertex **vertices, Object *obj);
void objectDraw(Gfx **dlist, Mtx **matrices, Vertex **vertices, Object *obj);
void racerPoseSet(Object *obj);
void racerPoseClear(Object *obj);
void objectDrawPrepare(Object *obj);
void objectDrawByModel(Object *obj);
void objectDrawFinish(Object *obj);
void objectDrawBoost(Object *obj);
void objectDrawNearer(Object *parent, Sprite *sprite, struct SpritePlace *place, s32 flags);
void racerDrawShield(Gfx **dlist, Mtx **matrices, Vertex **vertices, Object *obj);
void racerDrawMagnet(Gfx **dlist, Mtx **matrices, Vertex **vertices, Object *obj);

/* objects/objectfree.c */
void objectFree(Object *obj);
void objectsFlushFreed(void);
void objectDestroy(Object *obj, s32 all);

/* objects/objectlighting.c */
void shadingSetLevel(f32 ambient, f32 diffuse, s16 roll, s16 pitch, s16 yaw);
void shadingChange(Object *obj, f32 ambient, f32 diffuse, s16 roll, s16 pitch, s16 yaw);
void shadingSet(ObjectShading *shading, f32 ambient, f32 diffuse, s16 roll, s16 pitch, s16 yaw);
void mirrorSetLight(f32 x, f32 y, f32 z);
void modelShade(ObjectModel *model, Object *obj, s32 view, f32 brightness);
void modelLight(Object *obj, ObjectModel *model, s16 view, Object *unused, f32 brightness, f32 unused2);
void modelMirror(ObjectModel *model, s16 roll, s16 pitch, s16 yaw);

/* objects/objectsetup.c */
void objectsInit(void);
void objectsReset(void);
void objectsFreeAll(void);
ObjectHeader *objectHeaderLoad(s32 kind);
void objectHeaderRelease(s32 kind);
void objectMapLoad(s32 mapId, s32 slot);
void doorsClear(void);
void doorSet(Object *door, s32 index);
s32 doorAdd(Object *door);

/* objects/objectsort.c */
s32 objectSplitByPlane(s32 first, s32 last, f32 value, s32 kind);
void objectSortByDepth(s32 first, s32 last);

/* objects/objectspawn.c */
void objectNewSerial(Object *obj);
Object *objectSpawn(ObjectEntry *entry, s32 flags);
void objectFreeModels(Object *obj, s32 count, s32 modelType);
void objectInitLights(Object *obj);
void objectInitShading(Object *obj, ObjectShading *shading, s32 count);
s32 objectInitParts(Object *obj);
void objectInitEmitters(Object *obj, struct ParticleEmitter *emitters);
s32 objectInitShadow(Object *obj, ShadowData *shadow);
s32 objectInitWaterEffect(Object *obj, ShadowData *effect);
void objectInitInteraction(Object *obj, ObjectInteraction *interaction);
void objectInitCollision(Object *obj, ObjectCollision *collision);
Object *objectSpawnPart(s32 kind);

/* objects/objecttick.c */
void objectsTick(s32 ticks);
void objectAnimateTextures(Object *obj, s32 ticks);
void objectShowNumber(ObjectModel *model, Object *obj);
void objectsSetNew(void);
s32 raceCountdown(void);
s32 raceCountdownBefore(void);
s32 objectStepNoise(Object *obj, s32 index, s32 before, s32 oddSound, s32 evenSound);
void objectMoveAnywhere(void);
s32 objectMove(Object *obj, f32 moveX, f32 moveY, f32 moveZ);

/* objects/objshade.c */
void objShadeStill(ObjectModel *model, Object *obj, f32 brightness);
void objShadeTurning(Object *obj, ObjectModel *model, s32 lightFollowsCamera, f32 brightness);

/* objects/racefinish.c */
void raceUpdatePlaces(s32 updateRate);
s32 raceMarkWon(struct GameState *state);
void finishStart(s32 won);
void finishUpdate(s32 updateRate);
s16 finishGetTimer(void);
s32 finishGetSceneTime(void);

/* objects/racerlists.c */
Object *racerAhead(Racer *racer, s32 places, f32 *distance);
Object **racersGet(s32 *count);
Object **racersGetByPlayer(s32 *count);
Object **racersGetByPlace(s32 *count);
Object *racerGet(s32 index);
Object *racerGetByPlayer(s32 index);
void kind10Init(void);
Object *kind10Get(s32 index);
Object *kind10Nearest(Object *obj, s32 *index);

/* objects/racerspawn.c */
void racersSpawn(s32 vehicle, s32 entrance, s32 playerCount);
s32 ghostSaveProblem(void);
void raceStartTurnedRound(void);
s32 racersAreMixed(void);
s32 raceIsScene(void);
s32 sharedTurn(void);
s32 sharedTurnShowsSecond(void);
void sharedTurnPass(void);
void sharedTurnReset(void);
s32 airZippersAreShown(void);
s32 silverCoinsAreOut(void);
void racerChangeVehicle(Object *obj, s32 vehicle);
void racerChangeVehicleTick(void);
void timeTrialSet(s32 on);
u8 timeTrialIsChosen(void);
u8 raceIsTimeTrial(void);

/* objects/racetimes.c */
void timesUpdateRecords(void);
s32 ghostFits(void);
Object *ghostGetObject(void);
s32 courseGhostLoad(s32 level);
s32 courseGhostIsBeaten(Object *obj);
void courseGhostBeaten(s32 level, Racer *racer);
s32 courseGhostPrepare(s32 level);
Object *courseGhostGetLevel(void);
s32 courseGhostWasBeaten(void);
s32 ghostLoad(s32 controller);
s32 ghostSave(s32 controller);
u8 ghostCanBeSaved(void);
void ghostForget(void);

/* objects/tajchallenge.c */
void challengePrepare(s32 path);
void challengeStart(void);
void challengeDropBalloon(s32 cell, f32 x, f32 y, f32 z);
void challengeEnd(s32 result);
struct Checkpoint *racerPutAtLastCheckpoint(Object *obj, Racer *racer);
s8 challengeGet(void);
Object *kind87FindFarthest(f32 x, f32 z);
s32 bossRaceGet(void);
s8 doorsAreHeldOpen(void);
void doorsHoldOpen(s32 value);

/* racing/bossclimb.c */
void bossClimbInit(Object *obj, Racer *racer);
void bossClimbUpdate(s32 updateRate, f32 updateRateF, Object *obj, Racer *racer, s32 *held, s32 *pressed, s32 *startTimer);
void bossSetSounds(u16 *sounds);
void bossPlaySoundAt(f32 x, f32 y, f32 z, s32 kind);
void bossPlaySound(s32 kind);
void bossRaceEnd(Racer *racer, s8 *stage);
void bossFadeInFront(Object *obj, Racer *racer, s32 margin);

/* racing/bossdive.c */
void bossDiveUpdate(s32 updateRate, f32 updateRateF, Object *obj, Racer *racer, s32 *held, s32 *pressed, s32 *startTimer);

/* racing/bossdrop.c */
void bossDropUpdate(s32 updateRate, f32 updateRateF, Object *obj, Racer *racer, s32 *held, s32 *pressed, s32 *startTimer);

/* racing/bossfinal.c */
void bossFinalUpdate(s32 updateRate, f32 updateRateF, Object *obj, Racer *racer, s32 *held, s32 *pressed, s32 *startTimer);

/* racing/bosshover.c */
void bossHoverUpdate(s32 updateRate, f32 updateRateF, Object *obj, Racer *racer, s32 *held, s32 *stick, s32 *startTimer);
void bossDropObstacles(Object *obj, Racer *racer, f32 behind, s32 objectId, s32 soundId);

/* racing/bosswall.c */
void bossWallUpdate(s32 updateRate, f32 updateRateF, Object *obj, Racer *racer, s32 *held, s32 *pressed, s32 *startTimer);

/* racing/car.c */
void carUpdate(s32 updateRate, f32 updateRateF, Object *obj, Racer *racer);
void racerFollowObject(Object *obj, Racer *racer, f32 updateRateF);
void racerEaseAngles(Racer *racer, s32 updateRate, s16 yaw, s16 pitch, s16 roll);
void carDrive(Object *obj, Racer *racer, s32 updateRate, f32 updateRateF);
s32 wardenIsCalled(void);
void wardenCallSet(s32 value);
void racerUpdateGaze(Object *obj, Racer *racer, s32 updateRate);
void racerRelaxGaze(Racer *racer);
s32 racerLookAt(Object *obj, Racer *racer, Object *target, f32 range);
void carUpdateAnimation(Object *obj, Racer *racer, s32 updateRate);
void carPlayAnimation(Object *obj, Racer *racer, s32 animation, s32 start, s32 length, s32 step, s32 flags, s32 updateRate);
void carSpin(Object *obj, Racer *racer, s32 updateRate, f32 updateRateF);
void carFly(Object *obj, Racer *racer, s32 updateRate, f32 updateRateF);
void carTurnBody(Racer *racer);
void racerUpdateGravity(Object *obj, Racer *racer);
void racerUpdatePedals(Racer *racer);
void carUpdateWheels(Object *obj, Racer *racer, f32 updateRateF);
void carTakeHit(Object *obj, Racer *racer, s32 updateRate);
void carUpdateComputer(Object *obj, Racer *racer, s32 updateRate, f32 updateRateF);
void carDriveComputer(Object *obj, Racer *racer, s32 updateRate, f32 updateRateF);

/* racing/computerdriver.c */
void racerAiPlan(Object *obj, Racer *racer, s32 updateRate);
void racerAiLearn(s32 running, Racer *racer, s32 updateRate);
void racerAiUpdate(Object *obj, Racer *racer, s32 updateRate);
s32 racerAiChance(s32 percent);
void racerAiBattle(Object *obj, Racer *racer, s32 updateRate);
void racerAiCountEggs(Object **racers);
void racerAiEggs(Object *obj, Racer *racer, s32 updateRate);
void racerAiRace(Object *obj, Racer *racer, s32 updateRate);

/* racing/ds/dscamera.c */
s32 dsWantCamera(u32 flags);
s32 dsCameraSlide(const struct DsVec *last, struct DsVec *place, struct DsVec *normal);
s32 dsCameraSees(const struct DsVec *from, const struct DsVec *to);
void dsViewBetween(const struct DsView *from, const struct DsView *to, f32 share, struct DsView *view);
fx32 dsFlightPlace(const struct DsVec *nodes, s32 count, fx32 at, struct DsVec *pos);
void dsFlightsLoad(void);
s32 dsFlightIs(s32 number);
s32 dsFlightUpdate(s32 number);

/* racing/ds/dscar.c */
void dsCarTurnAround(struct DsRacer *self, s32 frames, s32 toRight);
void dsCarDrive(struct DsRacer *self);
void dsCarLean(struct DsRacer *self);
void dsCarSetSteering(struct DsRacer *self);
void dsCarSetHandling(struct DsRacer *self, fx32 share);

/* racing/ds/dsdriver.c */
s32 dsDrives(const Racer *racer);
void dsDriversLoad(s32 modelId);
s32 dsDriverTakes(Racer *racer);
s32 dsDriverPush(Object *obj, const Object *other, s32 isUpright, const Vec3f *otherSpeed);
void dsDriverUpdate(s32 updateRate, f32 updateRateF, Object *obj, Racer *racer);

/* racing/ds/dsground.c */
s32 dsWantAny(u32 flags);
s32 dsWantCar(u32 flags);
s32 dsWantPlane(u32 flags);
s32 dsWantHover(u32 flags);
s32 dsWantWheel(u32 flags);
s32 dsWantWater(u32 flags);
s32 dsWantCeiling(u32 flags);
u32 dsAreaCells(const struct DsArea *area, const struct DsBox *box);
void dsHitsInit(struct DsHits *self, s32 max, DsSurfaceTest wanted);
u32 dsHitsFlags(const struct DsHits *self);
u32 dsHitsTextureFlags(const struct DsHits *self);
s32 dsGroundHitRay(const struct DsRay *ray, struct DsHits *hits);
void dsGroundHitRayOf(const struct DsRay *ray, struct DsHits *hits, u32 flags);
s32 dsGroundHitLine(const struct DsVec *from, const struct DsVec *to, struct DsHits *hits);
s32 dsGroundHitBall(const struct DsVec *from, const struct DsVec *to, fx32 radius, struct DsHits *hits);

/* racing/ds/dshover.c */
void dsHoverDrive(struct DsRacer *self);
void dsHoverUpdateSpeed(struct DsRacer *self);
void dsHoverSlideOff(struct DsRacer *self, const struct DsVec *normal, const struct DsVec *move, const struct DsVec *at, struct DsVec *velocity, struct DsVec *out, const struct DsVec *was, s64 part);
void dsHoverTurnAround(struct DsRacer *self, s32 frames, s32 toRight);
void dsHoverUpdateWeight(struct DsRacer *self);
void dsHoverSetHandling(struct DsRacer *self);

/* racing/ds/dsmaths.c */
fx32 dsClamp(fx32 x, fx32 low, fx32 high);
fx32 dsWrap(fx32 x, fx32 low, fx32 high);
s64 dsDivide64(fx32 a, fx32 b);
fx32 dsDiv(fx32 a, fx32 b);
s32 dsDivideWhole(s32 a, s32 b);
s32 dsDivideSmall(s32 a, s32 b);
fx32 dsMulPart(fx32 a, s64 part);
fx32 dsSqrt(fx32 x);
fx32 dsLerp(fx32 a, fx32 b, fx32 t);
fx32 dsEaseOut(fx32 a, fx32 b, fx32 t);
fx32 dsApproach(fx32 a, fx32 b, fx32 part);
fx32 dsStep(fx32 a, fx32 b, fx32 step);
fx32 dsAngleLerp(fx32 a, fx32 b, fx32 t);
s32 dsAngleWay(s32 from, s32 to);
fx32 dsSin(fx32 angle);
fx32 dsCos(fx32 angle);
fx32 dsSinCos(fx32 angle, fx32 *sine);
s16 dsArc(fx32 y, fx32 x);
fx32 dsAtan2(fx32 y, fx32 x);
void dsVecZero(struct DsVec *v);
s32 dsVecIsZero(const struct DsVec *v);
s32 dsVecEqual(const struct DsVec *a, const struct DsVec *b);
void dsVecAdd(const struct DsVec *a, const struct DsVec *b, struct DsVec *out);
void dsVecSub(const struct DsVec *a, const struct DsVec *b, struct DsVec *out);
void dsVecScale(fx32 s, const struct DsVec *v, struct DsVec *out);
void dsVecShiftRight(const struct DsVec *v, struct DsVec *out, s32 shift);
fx32 dsVecDot(const struct DsVec *a, const struct DsVec *b);
fx32 dsVecDot16(const struct DsVec *a, const struct DsVec16 *b);
void dsVecCross(const struct DsVec *a, const struct DsVec *b, struct DsVec *out);
void dsVecMulAdd(fx32 s, const struct DsVec *v, const struct DsVec *add, struct DsVec *out);
void dsVecMulAddPart(s64 s, const struct DsVec *v, const struct DsVec *add, struct DsVec *out);
fx32 dsVecLength(const struct DsVec *v);
fx32 dsVecDistance(const struct DsVec *a, const struct DsVec *b);
fx32 dsVecDistanceSquared(const struct DsVec *a, const struct DsVec *b);
fx32 dsVecLengthSquared(const struct DsVec *v);
fx32 dsVecToUnit(const struct DsVec *v, struct DsVec *out);
void dsVecNormalize(const struct DsVec *v, struct DsVec *out);
void dsVecReflect(const struct DsVec *normal, struct DsVec *v, fx32 scale);
void dsVecTurnX(const struct DsVec *v, struct DsVec *out, fx32 sine, fx32 cosine);
void dsVecTurnY(const struct DsVec *v, struct DsVec *out, fx32 sine, fx32 cosine);
s32 dsVecLongestAxis(const struct DsVec *v);
void dsVecFromFine(const struct DsVec *v, struct DsVec *out);
void dsMtxApply(const struct DsVec *v, const struct DsMtx *m, struct DsVec *out);
void dsMtxTurnAxis(struct DsMtx *m, const struct DsVec *axis, fx32 sine, fx32 cosine);
void dsMtxTurnY(struct DsMtx *m, fx32 sine, fx32 cosine);
void dsMtxFromAngles(struct DsMtx *m, const struct DsVec *angle);
void dsMtxMoveUp(fx32 s, const struct DsMtx *m, const struct DsVec *from, struct DsVec *out);
u32 dsRandomBelow(struct DsRandom *random, u32 max);
s32 dsRandomBetween(struct DsRandom *random, s32 low, s32 high);
fx32 dsSpeedDrag(fx32 speed, fx32 top, fx32 range, fx32 power, fx32 grip);

/* racing/ds/dsmotion.c */
fx32 dsRacerHeight(struct DsRacer *self, fx32 down, fx32 up);
s32 dsRacerDrag(struct DsRacer *self, fx32 *drag, fx32 speed);
void dsRacerStartBoost(struct DsRacer *self, s32 kind);
void dsRacerSlowDown(struct DsRacer *self, s32 frames);
void dsRacerThrowAside(struct DsRacer *self, fx32 by);
void dsRacerUpdateThrown(struct DsRacer *self);
s32 dsRacerHit(struct DsRacer *self, s32 hit);
void dsRacerFrame(struct DsRacer *self);
void dsRacerPlace(struct DsRacer *self, fx32 x, fx32 y, fx32 z, fx32 heading);
void dsRacerInit(struct DsRacer *self, s32 racer, s32 vehicle, s32 isComputer, s32 inBossRace, fx32 share);

/* racing/ds/dsplane.c */
void dsPlaneDrive(struct DsRacer *self);
void dsPlaneUpdateSpin(struct DsRacer *self);
void dsPlaneUpdateKnock(struct DsRacer *self);
void dsPlaneSpinOut(struct DsRacer *self);
void dsPlaneWheelWays(struct DsRacer *self, const struct DsVec *wheels, struct DsVec *front, struct DsVec *back);
void dsPlaneWheelsFall(struct DsRacer *self, struct DsVec *wheels, fx32 *fall, fx32 rise, fx32 drop);
void dsPlaneHitWall(struct DsRacer *self, const struct DsVec *normal, const struct DsVec *step, const struct DsVec *from, struct DsVec *velocity, struct DsVec *to, const struct DsVec *dir, s64 share);
void dsPlaneTilt(struct DsRacer *self, const struct DsVec *normal, fx32 heading, fx32 *pitch, fx32 *roll);
void dsPlaneUpdateWeight(struct DsRacer *self);
void dsPlaneSetHandling(struct DsRacer *self, fx32 share);

/* racing/ds/dsstep.c */
s32 dsWheelUpdate(struct DsRacer *self, struct DsVec *wheels, fx32 *fall, s32 wheel);
void dsSlideOff(struct DsRacer *self, const struct DsVec *normal, const struct DsVec *move, const struct DsVec *at, struct DsVec *velocity, struct DsVec *out, const struct DsVec *was, s64 part);
void dsRacerMove(struct DsRacer *self);

/* racing/ds/dsthings.c */
const struct DsThingEntry *dsThingOf(const Object *obj);
void dsThingInit(Object *obj);
s32 dsThingMeets(const Object *obj, const struct DsThingEntry *thing, const Object *racerObj);
Object *dsThingTaker(const Object *obj, const struct DsThingEntry *thing);
s32 dsPlanesRace(void);
f32 dsBalloonGrown(s32 ticks, s32 *isThere);
f32 dsPlantRoom(const Object *plant, const Object *racerObj, Vec3f *sphere);
s32 dsIsPlant(const Object *obj);
s32 dsPlantIsUnder(f32 above, f32 room);
void dsPlantHit(Object *obj, const Vec3f *speed);
void dsPlantUpdate(Object *obj);
void dsBuoyUpdate(Object *obj);
void dsLogHit(Object *obj, Object *racerObj, const struct DsVec *normal);
void dsLogUpdate(Object *obj, s32 updateRate);

/* racing/ds/dswater.c */
void dsWaterUpdate(s32 ticks);
fx32 dsWaterHeight(fx32 x, fx32 z, fx32 none, fx32 limit);
s32 dsWaterAt(f32 x, f32 z, f32 *y);
void dsWaterLoad(void);
void dsWaterFree(void);
void dsWaterDraw(Gfx **dList, Mtx **mtx, s32 view, const u8 *drawn);

/* racing/ds/dsworld.c */
void dsSolidsFind(Object *racer);
fx32 dsGroundWater(fx32 x, fx32 z, fx32 none, fx32 limit);
s32 dsLidHeight(const struct DsVec *pos, fx32 *height);
s32 dsRacerCeiling(struct DsRacer *self, fx32 *height);

/* racing/hovercraft.c */
void hoverTurnCamera(Object *obj, Racer *racer);
void hoverUpdate(s32 updateRate, f32 updateRateF, Object *obj, Racer *racer);
void hoverTakeHit(Object *obj, Racer *racer);
void hoverUpdateCamera(f32 updateRateF, Object *obj, Racer *racer);
f32 hoverFloat(Object *obj, Racer *racer, Vec3f *normal, s8 surface, s32 updateRate, s32 steer, f32 slide);

/* racing/level.c */
void levelListInit(void);
s32 levelGetInfo4(s32 level);
s32 levelFindNext(s32 level, s8 raceType, s8 world);
s32 levelFindPrevious(s32 level, s8 raceType, s8 world);
s32 levelCountOfType(s8 raceType);
s32 levelCountOfWorld(s8 world);
s32 levelGetVehicle(s32 level);
s32 levelGetVehicles(s32 level);
s8 levelGetRaceType(s32 level);
s8 levelGetWorld(s32 level);
s8 levelGetHub(s32 world);
s32 levelIsBonus(s32 level);
s32 levelCountOwn(void);
void levelGetCounts(s32 *levels, s32 *worlds);
s32 levelIsRace(void);
void levelLoad(s32 level, s32 players, s32 entrance, s32 vehicle, s32 cutscene);
void levelStartMusic(f32 volume);
s32 levelGetId(void);
u8 levelGetType(void);
struct LevelHeader *levelGetHeader(void);
u8 levelGetLast(void);
const char *levelGetName(s32 level);
void levelFree(void);
void levelLoadAi(s8 *indices);
void levelFreeAi(void);
struct AiTuning *levelGetAi(void);
s8 levelIsTimeTrial(void);
void levelPush(s32 level, s32 entrance, s32 vehicle, s32 cutscene);
void levelPop(s32 *level, s32 *entrance, s32 *vehicle, s32 *cutscene);
void levelStackClear(void);
s16 levelStackDepth(void);
s8 levelBossReplay(void);

/* racing/planehandling.c */
void planeUpdateLean(s32 updateRate, Object *obj, Racer *racer);
void planeTakeHit(Object *obj, Racer *racer);
void planeUpdateCamera(f32 updateRateF, Object *obj, Racer *racer);

/* racing/planeupdate.c */
void planeUpdate(s32 updateRate, f32 updateRateF, Object *obj, Racer *racer);

/* racing/racerai.c */
void racersHold(void);
void cameraFlyOut(void);
void racerDriveIntoDoor(Racer *racer, s32 updateRate);
void racerUpdateComputer(Object *obj, Racer *racer, s32 updateRate, f32 updateRateF);
void racerSlideAlong(Object *obj, Racer *racer, s32 updateRate, f32 updateRateF);
void racerStepBack(Racer *racer);

/* racing/racercamera.c */
void racerUpdateCamera(Object *obj, Racer *racer, f32 updateRateF);
void racerSetCameraMode(Object *obj, Racer *racer, s32 mode, f32 updateRateF);
void cameraUpdateChase(f32 updateRateF, Object *obj, Racer *racer);
void cameraUpdateFinish(f32 updateRateF, Object *obj, Racer *racer);
void cameraUpdateTrackside(f32 updateRateF, Object *obj, Racer *racer);
void cameraUpdateFixed(f32 updateRateF, Object *obj, Racer *racer);

/* racing/racercollide.c */
void racerCollideWheels(Object *obj, Racer *racer, s32 updateRate);
void racerCollidePoint(Object *obj, Racer *racer, s32 updateRate);

/* racing/racerghost.c */
void ghostRecordInit(void);
void ghostStart(void);
void ghostKeep(s32 level);
s16 ghostLevel(void);
s32 ghostLoadPak(s32 pad, s32 level, s16 vehicle, s16 *character, s16 *time);
s32 ghostLoadStaff(s32 number, s16 *time);
void ghostFreeStaff(void);
s32 ghostSavePak(s32 pad, s32 level, s16 vehicle, s16 character, s16 time);
void ghostRecord(Object *obj, s32 updateRate);
s16 ghostIsFull(void);
s32 ghostPlay(Object *obj);

/* racing/raceritems.c */
void racerUseItem(Object *obj, Racer *racer, s32 updateRate);
void racerHorn(Object *obj, Racer *racer);
Object *racerFindTarget(Object *obj, Racer *racer, f32 *outDistance);
void racerUpdateMagnet(Object *obj, Racer *racer, s32 updateRate);
void racerPlaySound(Object *obj, s32 soundId);
void racerSetNextSound(Object *obj, s32 soundId, s32 delay);
void racerPlayVoice(Object *obj, s32 soundId, s32 range, s32 flags);
f32 racerStartBoost(Object *obj, Racer *racer);
void racerSetAxes(Object *obj, Racer *racer);
void racerDropBananas(Object *obj, Racer *racer, s32 number);
void racerFollowStick(Racer *racer, s32 unused, f32 updateRateF);

/* racing/racerloop.c */
void racerUpdateLoop(s32 updateRate, f32 updateRateF, Object *obj, Racer *racer);
void racerUpdateLoopCamera(f32 updateRateF, Object *obj, Racer *racer);

/* racing/racerpath.c */
void racerPathPoint(Object *obj, Racer *racer, f32 *outX, f32 *outY, f32 *outZ);
void racerFollowPath(Object *obj, Racer *racer, s32 updateRate);
void raceTimeSplit(s32 time, s32 *minutes, s32 *seconds, s32 *hundredths);

/* racing/racerupdate.c */
void racerUpdateAsPlane(s32 updateRate, f32 updateRateF, Object *obj, Racer *racer);
void racerInit(Object *obj, struct RacerEntry *entry);
void racerUpdate(Object *obj, s32 updateRate);
void racerUpdateBrakeCount(Racer *racer);

/* saves/controllerpak.c */
s32 pakOpen(s32 controller);
void pakInit(void);
s32 pakRepair(s32 controller);
s32 pakFormat(s32 controller);
s32 pakListFiles(s32 controller, s32 most, char **names, char **extensions, s32 *sizes, u8 *types);
void pakFreeNames(void);
s32 pakFreeSpace(s32 controller, s32 *bytesFree, s32 *filesFree);
s32 pakDeleteFile(s32 controller, s32 file);
s32 pakCopyFile(s32 controller, s32 file, s32 toController);
s32 pakFindFile(s32 controller, char *name, char *extension, s32 *file);
s32 pakReadFile(s32 controller, s32 file, void *data, s32 size);
s32 pakWriteFile(s32 controller, s32 file, char *name, char *extension, void *data, s32 size);
s32 pakFileSize(s32 controller, s32 file, s32 *size);
char *pakToText(u8 *from, char *to, s32 length);
u8 *pakFromText(char *from, u8 *to, s32 length);
s32 pakFileType(s32 controller, s32 file);

/* saves/ghostfile.c */
s16 ghostChecksum(const u8 *ghost);
void ghostPack(u8 *ghost, s16 character, s16 time, s16 nodeCount, const struct GhostNode *nodes);
s32 ghostFileBytes(void);
s32 pakLoadGhost(s32 controller, s16 level, s16 vehicle, s16 *character, s16 *time, s16 *nodeCount, struct GhostNode *nodes);
s32 pakNewGhostFile(s32 controller, s32 file, const u8 *others, s32 size, s16 level, s16 vehicle, s16 character, s16 time, s16 nodeCount, const struct GhostNode *nodes);
s32 pakSaveGhost(s32 controller, s16 level, s16 vehicle, s16 character, s16 time, s16 nodeCount, const struct GhostNode *nodes);
s32 pakDeleteGhost(s32 controller, s32 slot);
s32 pakListGhosts(s32 controller, u8 *levels, u8 *vehicles, u8 *characters, s16 *times);

/* saves/rumble.c */
s32 rumbleController(s32 player);
void rumbleEnable(u8 on);
s32 rumbleHasPak(s16 player);
void rumbleStart(s16 player, u8 kind);
void rumbleStartScaled(s16 player, u8 kind, f32 part);
void rumbleSet(s16 player, s16 strength, s16 time);
void rumbleStop(s16 player);
void rumbleStopAll(void);
void rumbleTick(s32 ticks);

/* saves/savefile.c */
u32 packRead(s32 bits);
void gameUnpack(struct GameState *game, u8 *data);
void gamePack(struct GameState *game, u8 *data);
void timesUnpack(struct GameState *game, u8 *data, u8 halves);
void timesPack(struct GameState *game, u8 *data);
s32 pakGameBytes(void);
s32 pakTimesBytes(void);
s32 pakFreeExtension(s32 controller, s32 type, char *extension);
s32 pakLoadGame(s32 controller, char *extension, struct GameState *game);
s32 pakSaveGame(s32 controller, struct GameState *game);
s32 pakLoadTimes(s32 controller, char *extension, struct GameState *game);
s32 pakSaveTimes(s32 controller, struct GameState *game);
s32 gameLoad(s32 slot, struct GameState *game);
void gameErase(s32 slot, struct GameState *game);
s32 gameSave(s32 slot, struct GameState *game);
s32 timesLoad(struct GameState *game, u8 halves);
s32 timesSave(struct GameState *game, u8 halves);
s32 settingsChecksum(u64 settings);
s32 settingsLoad(u64 *settings);
s32 settingsSave(u64 *settings);

/* system/game.c */
void gameThread(void);
void gameInit(void);
void gameFrame(void);
void gameStartLevel(s32 players, s32 level, s32 vehicle);
void gameLoadLevel(s32 level, s32 players, s32 entrance, s32 vehicle);
void gameFreeLevel(void);
void raceUpdate(s32 updateRate);
s32 raceMayPause(void);
void raceStartScene(void);
void raceOpenAfterMenu(s32 kind);
void raceTakeReturn(s32 a);
void raceTakeExit(struct ExitEntry *entry);
s32 gameGetMode(void);
void gameSetMode(s32 mode);
void gameOpenMenu(s32 menu, s32 level, s32 cutscene);
void gameSetVehicle(s32 vehicle);
void gameSetLoadedVehicle(s32 vehicle);
s32 gameGetVehicle(void);
void menuLoadScene(s32 level, s32 players, s32 entrance, s32 vehicle, s32 cutscene);
void menuFreeScene(void);
void menuDrawScene(s32 updateRate);
void menuFrame(s32 updateRate);
void menuLeaveToTitle(void);
void menuChangeScene(s32 level, s32 players, s32 cutscene);
void gameStateInit(void);
void gameStateSetRacers(void);
void gameStateLoadTimes(struct GameState *state, s32 which);
void gameStateClear(struct GameState *state);
void gameStateReset(void);
struct GameState *gameStateGet(void);
s8 gameIsPaused(void);
s8 gameIsAfterRace(void);
s32 gameGetLevel(void);
void saveRequestTimesRead(void);
void saveRequestLapsRead(void);
void saveRequestBothRead(void);
void saveRequestGameRead(s32 slot);
void saveRequestAllRead(void);
void saveRequestTimesWrite(void);
void saveRequestLapsWrite(void);
void saveRequestBothWrite(void);
void saveRequestGameWriteAlways(s32 slot);
void saveRequestGameWrite(s32 slot);
void saveRequestGameErase(s32 slot);
void saveRequestOptionsRead(void);
void saveRequestOptionsWrite(void);
void buffersMake(void);
void buffersInit(void);
void exitStart(s32 kind);
void exitStartAgain(void);
void exitStartRankings(void);
void exitStartStarScene(void);
void exitStartLevel(s32 level);
void gameHoldPause(s8 time);
void racersSwap(void);
void frameKeepPicture(void);
void introUpdate(void);
s32 gameNoJoypads(void);

/* system/joypad.c */
s32 joypadInit(void);
s32 joypadRead(s32 saves, s32 updateRate);
void joypadSet(s32 player, u16 buttons, s8 x, s8 y);
void joypadRaw(s32 plug, u16 *buttons, s8 *x, s8 *y);
void joypadTurn(s32 player);
void joypadResetMap(void);
void joypadAssign(s8 *active);
s32 joypadPlug(s32 player);
void joypadSwapFirst(void);
u16 joypadHeld(s32 player);
u16 joypadNew(s32 player);
u16 joypadLetGo(s32 player);
s8 joypadStickX(s32 player);
s8 joypadStickY(s32 player);
s8 joypadDeadZone(s8 stick);
void joypadIgnoreNew(void);

/* system/memory.c */
u8 *memStretch(size_t *used);
void memStretchWatch(s32 watch);
void memInit(void);
void *memAllocSafe(size_t size, u32 colour);
size_t memWhose(size_t at, u32 *colour, size_t *size);
void memFreeShown(void);
void *memAlloc(size_t size, u32 colour);
void *memAllocOutside(size_t size, u32 colour);
void memSetFreeDelay(s32 frames);
void memFree(void *data);
void memTickFreesRace(void);
void memTickFrees(void);

/* system/print.c */
char *printDigits(u64 value, char *end, u32 base, s32 capitals);
void printMarkNumbers(s32 mark);
s32 printFormat(char *s, const char *format, ...);
s32 printFormatList(char *s, const char *format, va_list args);
void printInit(void);
s32 printText(const char *format, ...);
void printDraw(Gfx **dlist);
void printClear(void);
void printSetColour(u8 r, u8 g, u8 b, u8 a);
void printSetBackground(u8 r, u8 g, u8 b, u8 a);
void printSetPosition(u16 x, u16 y);
s32 printTextWidth(const char *format, ...);
s32 printDrawPiece(Gfx **dlist, u8 *text);
void printDrawBackground(Gfx **dlist, u32 left, u32 top, u32 right, u32 bottom);
s32 printDrawCharacter(Gfx **dlist, s32 c);
void printSetMargins(void);
void printGoHome(void);
void printNewLine(void);

/* system/romload.c */
const void *assetGet(s32 index);
void *assetOwn(s32 index);

/* system/touchgame.c */
void touchGlyph(s32 c, struct DkrTouchGlyph *g);
const struct DkrImage *touchWood(void);
s32 touchPicture(s32 what, s32 n, u32 *rgba, s32 *w, s32 *h);
s32 touchDrives(void);
void touchGame(struct DkrTouchGame *g);

/* tracks/blockplanes.c */
void blockBuildPlanes(struct LevelBlock *block);

/* tracks/blocks.c */
void trackDrawView(s32 updateRate);
void trackSetBatchFlags(s32 flags);
void trackDrawWorld(void);
void blockDraw(s32 blockId, s32 second);
void blocksSort(s32 node, s32 first, s32 last, u8 *order, s32 *count);
void blockAddVisible(s32 block, s32 *count, u8 *order);
s32 blockAt(f32 x, f32 y, f32 z);
s32 blocksOverPoint(s32 x, s32 z, s32 *list);
s32 blocksTouchingBox(s32 *list, s16 x1, s16 y1, s16 z1, s16 x2, s16 y2, s16 z2);
BoundingBox *blockGetBounds(s32 block);
void viewPlanesUpdate(void);
s32 blockInView(BoundingBox *box);
s32 trackObjectInView(Object *obj);
void hitSetMode(s32 value);
s32 hitGetNormal(f32 *x, f32 *y, f32 *z);
void hitSetNormal(f32 x, f32 y, f32 z, s32 steep);

/* tracks/collision.c */
s32 hitListGather(s32 count, const f32 *from, const f32 *to, s32 kind);
s32 blockCellMask(BoundingBox *box, s32 xMin, s32 zMin, s32 xMax, s32 zMax);
s8 hitListMovePoints(const f32 *from, f32 *to, const f32 *radius, s8 *surface, s32 count, s32 *hits);

/* tracks/fog.c */
void fogSet(s32 view, s16 near, s16 far, u8 r, u8 g, u8 b);
void fogGet(s32 view, s16 *near, s16 *far, u8 *r, u8 *g, u8 *b);
void fogClear(s32 view);
void fogUpdate(s32 views, s32 updateRate);
void fogTurn(s32 view);
void fogDraw(s32 view);
void fogChangerUpdate(Object *obj);
void fogChange(s32 view, s32 r, s32 g, s32 b, s32 near, s32 far, s32 time);
void viewDirectionUpdate(void);

/* tracks/heights.c */
s32 surfaceFindWater(f32 y, f32 *height, f32 *normal);
s32 surfaceHeightsAt(s32 cell, f32 x, f32 z, struct SurfaceHeight ***list);
s32 blockWaterHeight(Object *obj, f32 *height, f32 *normal, s32 useWaves);
s32 blockHeightsAt(s32 cell, f32 x, f32 z, f32 *heights);

/* tracks/levelload.c */
void trackLoadLevel(s32 modelId);
void blockFindWater(struct LevelBlock *block);
struct LevelModel *trackGetLevelModel(void);
void trackFree(void);
void blockFindCells(struct LevelBlock *block, BoundingBox *box);

/* tracks/shadows.c */
void shadowsAlloc(void);
void shadowDraw(Object *obj, ShadowData *shadow);
void waterEffectDraw(Object *obj, ShadowData *effect);
void shadowsUpdate(s32 kind, s32 waterKind, s32 updateRate);
void shadowShadeObject(Object *obj, s32 updateRate);
void shadowBuild(Object *obj, s32 isWater);
void shadowCutWaveGrid(void);
void shadowCutBlock(struct LevelBlock *block, s32 cellMask, s32 isWater);
void shadowCutWaves(s32 cell);
void shadowSetHeights(void);
void shadowBuildMesh(void);
f32 shadowLitPart(void);
s32 shadowBoxTouches(f32 xMin, f32 zMin, f32 xMax, f32 zMax, s32 count, struct ClipPoint *points);
s32 shadowClip(s32 count, struct ClipPoint *points, s32 sides, struct PointXZ *square);
void shadowFindGround(struct ClipPoint *points);

/* tracks/sky.c */
void trackAnimateTextures(s32 updateRate);
void skyCreate(s32 objectId);
void skySetObjectOn(s32 on);
void skyDrawPlane(void);
void skyDrawObject(void);

/* tracks/swells.c */
f32 swellHeightAt(s32 patch, s32 column, s32 row);
void swellRemove(Object *obj);
void swellAddObject(Object *obj);
struct Swell *swellAdd(Object *obj, f32 x, f32 z, f32 radius, s32 angle, f32 speed, f32 length, f32 height, s32 flags);
void swellsUpdate(s32 updateRate);
void wavePowerUpdate(Object *obj);

/* tracks/trackcamera.c */
s32 trackCameraBehindWall(void);
s32 ttCamUpdate(s32 updateRate);

/* tracks/trackdraw.c */
s32 trackSetViewportLayout(s32 layout);
void trackInit(s32 modelId, s32 skyId, s32 layout, s32 vehicle, s32 entrance, s32 mapId, s32 secondMapId);
void trackAdvance(s32 viewports, s32 tickRate);
void trackDraw(Gfx **dList, Mtx **mtx, Vertex **vtx, Triangle **tri, s32 updateRate);

/* tracks/transitionflags.c */
void transitionsDisable(void);
void transitionsEnable(void);
s32 transitionActive(void);

/* tracks/void.c */
void voidAlloc(s32 viewports);
void voidFree(void);
void voidDraw(u8 *blockIds, s32 count, s32 viewport);
void voidAddBox(BoundingBox *box, f32 sine, f32 cosine, f32 distance);
void voidAddBlock(struct LevelBlock *block, f32 sine, f32 cosine, f32 distance);
void voidAddPoint(f32 placeAcross, f32 placeY, s32 flags);
void voidFillStrip(s16 count, s16 *edges, f32 right, f32 left);
s32 voidAddWall(f32 *lower, f32 *upper, f32 left, f32 right);

/* tracks/waveblocks.c */
void wavesReadModel(struct LevelModel *model, struct LevelHeader *header);
void wavesFindTexture(struct LevelModel *model, struct LevelHeader *header);
void wavesPlacePatches(struct LevelModel *model);
void wavesMakeEdges(void);
void wavesMeasureDepths(struct LevelModel *model);

/* tracks/wavegrid.c */
void waveGridPlace(struct LevelModel *model);
void waveGridDepths(struct LevelModel *model);
void waveGridAddBlock(struct LevelBlock *block);
s32 waveBatchHidden(struct LevelBlock *block, struct TriangleBatch *batch, s32 hasWaves);
s32 waveGridPatchAt(f32 x, f32 z);
s32 wavePatchAt(s32 block, f32 x, f32 z);
s32 waveGridPatchIn(s32 patch, f32 x1, f32 z1, f32 x2, f32 z2);

/* tracks/waves.c */
void wavesClearView(void);
void wavesFindView(s32 x, s32 y, s32 z, s32 view, s32 updateRate);
s32 wavesAddBlock(struct LevelBlock *block);
void wavePatchShade(s32 patch, s32 view);
void wavePatchPlain(s32 patch, s32 view);
void wavesUpdate(s32 updateRate);
void wavesFade(s32 view, s32 updateRate);
void waveTextureLoad(Texture *texture, s32 slot);
void wavesDraw(Gfx **dList, Mtx **mtx, s32 view);
f32 waveHeightAt(s32 patch, f32 x, f32 z, f32 *normal);

/* tracks/wavesetup.c */
void wavesFree(void);
void wavesAlloc(void);
void wavesReadHeader(struct LevelHeader *header);
void wavesInit(struct LevelModel *model, struct LevelHeader *header, s32 viewports);

/* tracks/wavetriangles.c */
s32 waveTrianglesIn(s32 patch, struct WaveTriangle *triangles, struct Plane *planes, f32 x1, f32 z1, f32 x2, f32 z2);
struct WaveTrack *waveTrackMake(s32 patch, f32 x, f32 z);
f32 waveTrackNext(struct WaveTrack *track, s32 updateRate);

#endif
