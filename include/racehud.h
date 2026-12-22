/* racehud.h: the displays over a race. Everything drawn is one of the 59 elements of gHud, a set of
 * which each view has its own; an element names the picture it shows by its place in gHudAssetIds.
 */
#ifndef RACEHUD_H
#define RACEHUD_H

#include "game.h"
#include "gamestate.h"
#include "level.h"
#include "menu.h"

/* One picture on the screen: 32 bytes. It starts as a Transform does and is drawn as one. */
typedef struct HudElement {
    s16 yaw;                    /* 0x00 */
    s16 pitch;                  /* 0x02 */
    s16 roll;                   /* 0x04 */
    s16 asset;                  /* 0x06  into gHudAssets */
    f32 scale;                  /* 0x08 */
    f32 x;                      /* 0x0C */
    f32 y;                      /* 0x10 */
    f32 z;                      /* 0x14 */
    s16 frame;                  /* 0x18 */
    union {
        s8 b[4];
        struct { s8 stage, timer, count, target; } step;
        struct { u8 stage; s8 timer, count, target; } finish;
        struct { s8 on, direction, target, arrived; } slide;
        struct { s8 minutes, seconds, hundredths, target; } time;
        struct { s8 item_0, size, shown, level; } item;
        struct { s8 pulse, shown, ban_2, ban_3; } banana;
    } u;                        /* 0x1A  each element's own */
    s16 hud_1E;                 /* 0x1E */
} HudElement;

/* the elements */
#define HUD_POSITION 0
#define HUD_POSITION_SUFFIX 1
#define HUD_ITEM 2                      /* the balloon's weapon */
#define HUD_LAP_WORD 3
#define HUD_LAP_NUMBER 4
#define HUD_LAP_SLASH 5
#define HUD_LAP_TOTAL 6
#define HUD_BANANA 7
#define HUD_BANANA_DIGIT 8
#define HUD_BANANA_DIGIT_2 9
#define HUD_TIME_WORD 10
#define HUD_TIME 11                     /* where the race time is written */
#define HUD_GO 12
#define HUD_GET_READY 13
#define HUD_TRIAL_FINISH 14
#define HUD_MAP_MARK 15
#define HUD_FLAG 16
#define HUD_MAGNET 17
#define HUD_BANANA_CROSS 18
#define HUD_BALLOON 19
#define HUD_BALLOON_CROSS 20
#define HUD_BALLOON_DIGIT 21
#define HUD_BALLOON_DIGIT_2 22
#define HUD_LAP_TIME 23
#define HUD_LAP_TIME_WORD 24
#define HUD_LAP_TIME_NUMBER 25
#define HUD_WATCH 26
#define HUD_BANANA_STILL 27
#define HUD_BANANA_SPARKLE 28
#define HUD_FINAL 29                    /* these three slide in from the sides */
#define HUD_LAP 30
#define HUD_LAP_TWO 31
#define HUD_CHALLENGE_BANANA 32
#define HUD_TURN_SIGN 33
#define HUD_WATCH_HAND 34
#define HUD_WRONG 35
#define HUD_WAY 36
#define HUD_SPEED_NEEDLE 38
#define HUD_SPEED_MARKS 39              /* six of them */
#define HUD_SPEED_DIAL 45
#define HUD_COIN 46
#define HUD_FINISH_POSITION 47
#define HUD_FINISH_SUFFIX 48
#define HUD_ITEM_COUNT 49
#define HUD_PORTRAIT 50
#define HUD_EGG 51
#define HUD_LIFE_52 52
#define HUD_LIFE_53 53
#define HUD_LIFE_DIGIT 54
#define HUD_LIFE_DIGIT_2 55
#define HUD_WINNER_LEFT 56
#define HUD_RIVAL 57
#define HUD_WINNER_RIGHT 58
#define HUD_ELEMENTS 59

/* pictures the code asks for by number */
#define ASSET_PORTRAITS 56              /* by the character */
#define ASSET_MAP_DOT 14
#define ASSET_MAP_ARROW 27
#define ASSET_MAGNET 40                 /* its place is in the world, not on the screen */
#define ASSET_KEEP_FRAMES 60            /* an asset not drawn for so long is given back */

/* the two high bits of a picture's number: what kind it is */
#define HUD_KIND 0xC000
#define HUD_IS_TEXTURE 0xC000
#define HUD_IS_SPRITE 0x8000
#define HUD_IS_OBJECT 0x4000
#define HUD_NUMBER 0x3FFF

/* gHudLeave */
#define HUD_LEAVE_SLIDE 1
#define HUD_LEAVE_FADE 2

/* gHudPages: what a player of a split screen chose to see */
#define HUD_PAGE_TIME 1
#define HUD_PAGE_BANANAS 2
#define HUD_PAGE_LAPS 3

/* LevelHeader.raceType, levelGetType */
#define RACE_NORMAL 0
#define RACE_HUB 5
#define RACE_BOSS 8
#define RACE_CHALLENGE 0x40
#define RACE_BATTLE 64
#define RACE_BANANAS 65
#define RACE_EGGS 66

#define BUTTON_C_RIGHT CONT_F
#define BUTTON_C_DOWN CONT_D

#define HUD_COLOUR 0xFFFF               /* who asked for the memory */
#define HUD_NO_COLOUR 0xFFFFFFFE        /* gHudColour: as it is, and drawn with the others at the end */
#define HUD_GREY 0x80808080
#define HUD_SWIFT 13                    /* what slides goes so far in a tick */
/* the colour of what comes next, and see-through */
#define hudColour(r, g, b, a) gDPSetPrimColor(gHudDlist++, 0, 0, r, g, b, a)
#define hudDraw(element) hudDrawElement(&gHudDlist, &gHudMtx, &gHudVertices, element)
#define LAP_OF(racer, i) ((&(racer)->lapTimes)[i])

/* A sound that is held and turned up and down: 16 bytes */
typedef struct HudSound {
    u16 sound;                  /* 0x00 */
    u8 volume;                  /* 0x02  0: off, 127: full */
    s8 fade;                    /* 0x03  what the volume changes by in a tick */
    void *handle;               /* 0x04 */
    s32 snd_8;                  /* 0x08 */
    s8 player;                  /* 0x0C  whose finish started it, -1: nobody's */
} HudSound;

/* Where an element goes with two players, and with more */
typedef struct HudPlaceTwo {
    s16 element;                /* 0x00  -1: the end */
    s16 x;                      /* 0x02 */
    s16 y;                      /* 0x04 */
} HudPlaceTwo;

typedef struct HudPlaceFour {
    s16 element;                /* 0x00  -1: the end */
    s16 x;                      /* 0x02  in the views on the left */
    s16 y;                      /* 0x04 */
    s16 xRight;                 /* 0x06 */
} HudPlaceFour;

extern s32 osTvType;                  /* the console's television: 0 is PAL */

extern HudElement gHudStart[HUD_ELEMENTS]; /* 0x800E1E64 */
extern HudPlaceTwo gHudPlacesTwo[];     /* 0x800E25C4 */
extern HudPlaceFour gHudPlacesFour[];   /* 0x800E2684 */
extern HudSound gHudSounds[2];          /* 0x800E2770 */
extern u8 gHudShowsTurns;               /* 0x800E2790 */
extern u8 gHudPages[4][4];              /* 0x800E2794  by layout and player */
extern s8 gHudShowsMap[4];              /* 0x800E27A4  by layout: the map, else the speed */
extern s8 gHudShowsMapKept;             /* 0x800E27A8 */
extern u32 gHudLapColours[];            /* 0x800E27AC */
extern u8 gHudTurnsFlash;               /* 0x800E27B8 */
extern u8 gHudRacerColours[][3];        /* 0x800E27BC  by the character */
extern u32 gHudColour;                  /* 0x800E2834 */
extern f32 gHudTopSpeed;                /* 0x800E2838 */

extern s8 gHudSlide;                    /* 0x80126CD0  0 to gHudSlideEnd */
extern s8 gHudLeaving;                  /* 0x80126CD1 */
extern s8 gHudOff;                      /* 0x80126CD2 */
extern s8 gHudLeave;                    /* 0x80126CD3 */
extern s8 gHudStartStage;               /* 0x80126CD4  counts the start's sounds */
extern s8 gHudStretch;                  /* 0x80126CD5  made taller on PAL */
extern u8 *gHudAssetAges;               /* 0x80126CD8 */
extern HudElement *gHud;                /* 0x80126CDC  the view's that is drawn */
extern HudElement *gHudViewSets[4];     /* 0x80126CE0 */
extern s16 *gHudAssetIds;               /* 0x80126CF0  ends with -1 */
extern void **gHudAssets;               /* 0x80126CF4 */
extern s32 gHudAssetCount;              /* 0x80126CF8 */
extern Gfx *gHudDlist;                  /* 0x80126CFC */
extern Mtx *gHudMtx;                    /* 0x80126D00 */
extern Vertex *gHudVertices;            /* 0x80126D04 */
extern s32 gHudView;                    /* 0x80126D08 */
extern s32 gHudLayout;                  /* 0x80126D0C  players less one */
extern s32 gHudPlayer;                  /* 0x80126D10 */
extern s32 gHudMapLeft;                 /* 0x80126D14 */
extern s32 gHudMapTop;                  /* 0x80126D18 */
extern s32 gHudMapWidth;                /* 0x80126D1C */
extern s32 gHudMapHeight;               /* 0x80126D20 */
extern s32 gHudOffsetX;                 /* 0x80126D24  how far off the screen all is before the start */
extern s32 gHudBounceX;                 /* 0x80126D28 */
extern u16 gHudBounceAngle;             /* 0x80126D2C */
extern f32 gHudBounceSize;              /* 0x80126D30 */
extern u8 gHudInPlace;                  /* 0x80126D34 */
extern u8 gHudBouncing;                 /* 0x80126D35 */
extern u8 gHudTimeHidden;               /* 0x80126D36 */
extern u8 gHudViews;                    /* 0x80126D37 */
extern u8 gHudWrongWaySaid;             /* 0x80126D38 */
extern void *gHudStartLine;             /* 0x80126D3C */
extern void *gHudVoice;                 /* 0x80126D40 */
extern void *gHudBalloonSound;          /* 0x80126D44 */
extern u16 gHudLastVoice;               /* 0x80126D48 */
extern s32 gHudLapVoiceWait;            /* 0x80126D4C */
extern s32 gHudGhostVoiceWait;          /* 0x80126D50 */
extern u8 gHudMapR;                     /* 0x80126D54 */
extern u8 gHudMapG;                     /* 0x80126D55 */
extern u8 gHudMapB;                     /* 0x80126D56 */
extern s32 gHudMapX;                    /* 0x80126D58 */
extern s32 gHudMapY;                    /* 0x80126D5C */
extern LevelHeader *gHudLevel;          /* 0x80126D60 */
extern u8 gHudLapVoices;                /* 0x80126D64 */
extern u8 gHudWatchNextFace;            /* 0x80126D65 */
extern u8 gHudWatchFace;                /* 0x80126D66 */
extern u8 gHudWatchPose;                /* 0x80126D67 */
extern u8 gHudWatchSwings;              /* 0x80126D68  plays back and forth */
extern s8 gHudWatchSpeed;               /* 0x80126D69 */
extern s32 gHudWrongWayWait;            /* 0x80126D6C */
extern u8 gHudFinishTune;               /* 0x80126D70 */
extern u8 gHudGhostRace;                /* 0x80126D71 */
extern s32 gHudLaterTime;               /* 0x80126D74 */
extern s32 gHudLaterOwner;              /* 0x80126D78 */
extern u16 gHudLaterSound;              /* 0x80126D7C */
extern MenuTexture gHudTextures[128];   /* 0x80126D80  drawn together */
extern s32 gHudTextureCount;            /* 0x80127180 */
extern GameState *gHudState;            /* 0x80127184 */
extern u8 gHudCoinRace;                 /* 0x80127188 */
extern u8 gHudFinishMoved;              /* 0x80127189 */
extern u8 gHudSwapped;                  /* 0x8012718A  the two players' views are exchanged */
extern u8 gHudSlideEnd;                 /* 0x8012718B */
extern s32 gHudPakX;                    /* 0x8012718C */
extern s32 gHudPakY;                    /* 0x80127190 */
extern ColourCycle *gHudPakColour;      /* 0x80127194 */

void hudReset(void);
void hudUpdateSounds(s32 updateRate);
void hudDrawRace(s32 countdown, Object *obj, s32 updateRate);
void hudDrawTurnSign(Racer *racer, s32 updateRate);
void hudDrawBananaChallenge(s32 countdown, Object *obj, s32 updateRate);
void hudDrawEggChallenge(s32 countdown, Object *obj, s32 updateRate);
void hudDrawEggs(Object *obj, s32 updateRate);
void hudDrawRacerEggs(Racer *racer, s32 updateRate);
void hudDrawBattle(s32 countdown, Object *obj, s32 updateRate);
void hudDrawLives(Object *obj, s32 updateRate);
void hudDrawRacerLives(Racer *racer, s32 updateRate);
void hudDrawBossRace(s32 countdown, Object *obj, s32 updateRate);
void hudDrawTajRace(s32 countdown, Object *obj, s32 updateRate);
void hudDrawHub(Object *obj, s32 updateRate);
void hudDrawTimeTrial(s32 countdown, Object *obj, s32 updateRate);
void hudWatchSetPose(u8 face, u8 nextFace, u8 pose, u8 speed, u8 swings);
void hudDrawSpeed(Object *obj, s32 updateRate);
void hudDrawStart(s32 countdown, s32 updateRate);
void hudDrawBananas(Racer *racer, s32 updateRate);
void hudDrawChallengeBananas(Racer *racer);
void hudDrawCoins(Racer *racer, s32 updateRate);
void hudDrawWinner(Racer *racer, s32 updateRate);
void hudDrawPosition(Racer *racer, s32 updateRate);
void hudDrawLaps(Racer *racer, s32 updateRate);
void hudDrawWrongWay(Racer *racer, s32 updateRate);
void hudDrawFinishTimes(Racer *racer);
void hudDrawFinish(Racer *racer, s32 updateRate);
void hudSayResult(Racer *racer);
void hudDrawTrialFinish(Racer *racer, s32 updateRate);
void hudDrawBalloons(Racer *racer);
void hudSayLater(u16 sound, f32 seconds, s32 owner);
void hudDrawItem(Object *obj, s32 updateRate);
void hudDrawMagnet(Object *obj);
void hudDrawRaceTime(Racer *racer, s32 updateRate);
void hudDrawTime(s32 x, s32 y, s32 minutes, s32 seconds, s32 hundredths, s32 small);
void hudPlaceMapMark(f32 x, f32 z, f32 sine, f32 cosine, f32 ratio);
void hudDrawElement(Gfx **dlist, Mtx **mtx, Vertex **vertices, HudElement *element);
void hudDrawModel(ObjectModel *model);

void musicPlay(u8 tune);
void musicSetVoiceLimit(u8 voices);
void musicChannelsReset(void);
s32 musicIsPlaying(void);
f32 musicBeat(void);
void musicStop(void);
void soundPlay(u16 sound, void **handle);
void soundSetVolumeOf(u16 sound, void *handle, u8 volume);
void soundSetVoiceLimit(s32 count);
void soundStop(void *handle);
void soundSetGroupVolume(u8 group, u16 volume);
void soundPointPlayWide(u16 sound, f32 x, f32 y, f32 z, u8 kind, u8 volume, f32 pitch, void **handle);
s32 ticksForTv(s32 frames);
s32 ghostSaveProblem(void);
s32 sharedTurn(void);
s32 sharedTurnShowsSecond(void);
s32 silverCoinsAreOut(void);
s32 raceIsTimeTrial(void);
Object *objectSpawn(ObjectEntry *entry, s32 flags);
void objectFree(Object *obj);
void objectsFlushFreed(void);
s32 raceCountdown(void);
void objectDraw(Gfx **dlist, Mtx **mtx, Vertex **vertices, Object *obj);
Object *objectFindKind62(void);
u32 finishGetSceneTime(void);
s32 ghostFits(void);
Object *ghostGetObject(void);
Object *courseGhostGetLevel(void);
s32 courseGhostWasBeaten(void);
Object **racersGet(s32 *count);
Object **racersGetByPlayer(s32 *count);
Object *racerGetByPlayer(s32 player);
void *assetGet(s32 table);
s32 cutsceneGetId(void);
s32 challengeGet(void);
s32 bossRaceGet(void);
LevelModel *trackGetLevelModel(void);
void raceTimeSplit(s32 time, s32 *minutes, s32 *seconds, s32 *hundredths);
ModelInstance *modelNew(s32 id, s32 parts);
void modelFreeInstance(ModelInstance *model);
void objectAnimate(Object *obj);
void cameraSetFlatAspect(s8 on);
s32 cameraGetLayout(void);
s32 cameraGetActive(void);
s32 cameraInCutscene(void);
s32 cameraSetLayout(s32 layout);
void cameraDrawView(Gfx **dlist, Mtx **mtx);
void cameraDrawFlat(Gfx **dlist, Mtx **mtx);
void matrixDrawWorld(Gfx **dlist, Mtx **mtx);
void spriteSetFrameDirect(s32 on);
s32 spriteDraw(Gfx **dlist, Mtx **mtx, Vertex **vertices, Transform *place, Sprite *sprite, s32 flags);
void spriteDrawFlat(Gfx **dlist, Mtx **mtx, Vertex **vertices, Transform *place, Sprite *sprite, s32 flags);
f32 matrixPush(Gfx **dlist, Mtx **mtx, Transform *place, f32 scaleY, f32 lift);
void matrixPop(Gfx **dlist);
Camera *cameraGet(void);
s32 joypadNew(s32 player);
void levelStartMusic(f32 tempo);
s32 levelGetId(void);
s32 levelGetType(void);
LevelHeader *levelGetHeader(void);
s32 gameGetMode(void);
GameState *gameStateGet(void);
s32 gameIsPaused(void);
s32 gameIsAfterRace(void);
s32 randomRange(s32 low, s32 high);
f32 mathSinf(s16 angle);
f32 mathCosf(s16 angle);
void *memAllocSafe(s32 size, u32 colour);
void memFree(void *data);
void *romLoadFile(u32 file);
void rcpStartDrawing(Gfx **dlist);
void rcpResetState(Gfx **dlist);
void texturesDraw(Gfx **dlist, MenuTexture *textures, s32 x, s32 y, u8 r, u8 g, u8 b, u8 a);
void texturesDrawScaled(Gfx **dlist, MenuTexture *textures, f32 x, f32 y, f32 scaleX, f32 scaleY, u32 colour, s32 flags);
void drawForbidFlags(s32 flags);
void drawAllowFlags(s32 flags);
Texture *textureLoad(s32 id);
void textureFree(Texture *texture);
void drawReset(Gfx **dlist);
void textureSet(Gfx **dlist, Texture *texture, s32 flags);
void spriteSetMode(s32 on);
Sprite *spriteLoad(s32 id, s32 flags);
s32 spriteInfo(s32 id, s32 *width, s32 *height, s32 *c, s32 *d, s32 *e);
s32 spriteFrameInfo(s32 id, s32 frame, s32 *left, s32 *top, s32 *c);
void spriteFree(Sprite *sprite);
void colourCycleInit(ColourCycle *cycle);
void colourCycleUpdate(ColourCycle *cycle, s32 updateRate);
s32 menuActiveCodes(void);
s32 menuIsTwoPlayerAdventure(void);
void textboxShowLater(s32 line, f32 seconds);
void fontSetTight(s32 on);
void fontSelect(s32 font);
void fontSetColour(s32 r, s32 g, s32 b, s32 a, s32 opacity);
void fontDrawAt(Gfx **dlist, s32 x, s32 y, char *text, s32 align);
f32 sqrtf(f32 x);

#endif
