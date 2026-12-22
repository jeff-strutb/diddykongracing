/* racehud.h: the displays over a race. Everything drawn is one of the 59 elements of gHud, a set of
 * which each view has its own; an element names the picture it shows by its place in gHudAssetIds.
 *
 * The elements' places are those of the cartridge's picture, 320 by 240: textures count from its upper
 * left corner and downwards, sprites and objects from its middle and upwards. In a window of another
 * shape each moves with an edge of its view: hudAnchor says which, for all drawn until the next one.
 */
#ifndef RACEHUD_H
#define RACEHUD_H

#include "game.h"
#include "assets.h"
#include "audio.h"
#include "gamestate.h"
#include "level.h"
#include "menu.h"

/* One picture on the screen: 32 bytes. It starts as a Transform does */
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

/* PACK_HUD_LIST, 0: s16[]: the kind (HUD_KIND) and number of each picture; ends with -1 */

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
#define HUD_WIDTH 320                   /* the cartridge's picture */
#define HUD_HEIGHT 240

/* hudAnchor: the edges of a view, and the whole window in place of a view's number */
#define HUD_LEFT -1
#define HUD_CENTRE 0
#define HUD_RIGHT 1
#define HUD_TOP -1
#define HUD_MIDDLE 0
#define HUD_BOTTOM 1
#define HUD_WINDOW -1
/* the window's side a view of a split screen lies at, the left one with a view as wide as the window */
#define HUD_OUTER (gHudLayout >= 2 && (gHudView & 1) ? HUD_RIGHT : HUD_LEFT)
/* what one player and two have at the right edge stands in the middle of a smaller view */
#define HUD_RIGHT_OR_CENTRE (gHudLayout >= 2 ? HUD_CENTRE : HUD_RIGHT)

/* the colour of what comes next, and see-through */
#define hudColour(r, g, b, a) gDPSetPrimColor(gHudDlist++, 0, 0, r, g, b, a)
/* an element; and one that is drawn several times in different places, with the number of this one */
#define hudDraw(element) hudDrawElement(element, element, 0)
#define hudDrawNumber(element, number) hudDrawElement(element, element, number)
#define LAP_OF(racer, i) ((racer)->lapTimes[i])

/* A sound that is held and turned up and down */
typedef struct HudSound {
    u16 sound;
    u8 volume;                  /* 0: off, 127: full */
    s8 fade;                    /* what the volume changes by in a tick */
    SoundState *handle;
    s32 snd_8;
    s8 player;                  /* whose finish started it, -1: nobody's */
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
extern u8 *gHudAssetAges;               /* 0x80126CD8 */
extern HudElement *gHud;                /* 0x80126CDC  the view's that is drawn */
extern HudElement *gHudViewSets[4];     /* 0x80126CE0 */
extern const s16 *gHudAssetIds;         /* 0x80126CF0  PACK_HUD_LIST */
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
extern SoundPoint *gHudStartLine;             /* 0x80126D3C */
extern SoundState *gHudVoice;                 /* 0x80126D40 */
extern SoundState *gHudBalloonSound;          /* 0x80126D44 */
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
extern GameState *gHudState;            /* 0x80127184 */
extern u8 gHudCoinRace;                 /* 0x80127188 */
extern u8 gHudFinishMoved;              /* 0x80127189 */
extern u8 gHudSwapped;                  /* 0x8012718A  the two players' views are exchanged */
extern u8 gHudSlideEnd;                 /* 0x8012718B */
extern s32 gHudPakX;                    /* 0x8012718C */
extern s32 gHudPakY;                    /* 0x80127190 */
extern ColourCycle *gHudPakColour;      /* 0x80127194 */

/* racehuddraw.c */
extern f32 gHudWide;                    /* MachineView's, for this tick */
extern f32 gHudTall;
extern s32 gHudMoveX;                   /* how far the elements are moved, right and down (hudAnchor) */
extern s32 gHudMoveY;
extern u32 gHudSerial;                  /* another after each hudReset: for gxKey */

#endif
