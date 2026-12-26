/* factory.cpp: makes the objects of the game by their number, as the files of the courses and the scenes ask for them.
   Every kind has its constructor here: it calls the one of the kind it is built on, then makes the parts it adds and puts
   its own tables of functions in. Where a kind has parents of its own, their tables are put in first, one after the
   other. */
#include "ds.h"
#include "nitro.h"

extern "C" {

/* parts that objects are made of */
typedef struct { u8 *table; u8 pad04[0x30]; s32 kind; u8 pad38[0xC]; } Ball, Cylinder;          /* 44 */
typedef struct { void *prev, *next; u16 pressed, held; u8 pad0C[2]; u16 mask; } KeyListener;    /* 10 */
typedef struct { u8 *table; s32 first; s64 second; } BoxMaker;       /* 10: makes a text box; what the numbers say is not known */
typedef struct { void *head, *tail; s16 count; u8 pad0A[2]; } SpriteList;                       /* C */
typedef struct { u8 pad00[0x38]; } ObjectList;
typedef struct { u8 pad00[0x188]; } Model;
typedef struct { u8 pad00[0x34]; } Body;
typedef struct { u8 pad00[0x10]; } KeyRepeat;
typedef struct { u8 pad00[0x1C]; } BackdropView;
typedef struct { u8 pad00[0x48]; } Canvas;
typedef struct { u8 pad00[0x20]; } Listener;
typedef struct { u8 pad00[0xC]; } ButtonEvent;
typedef struct { u8 pad00[0x24]; } ButtonArea, Tuning;
typedef struct { u8 pad00[4]; } RouteFinder, MarkTrail;                                         /* and more */

enum { SHAPE_BALL = 1, SHAPE_CYLINDER = 2 };
#define KEYS_ALL 0x2FFF
#define OBJECT_KINDS 0x15F

/* the tables of functions; the second one of a kind is for drawing */
extern u8 modelObjectPartTable[], vtTreeFall[], vtMenuThingBMain[], vtBoxMakerBase[], vtTouchObject[], vtCylinder[], vtShot[];
extern u8 vtRoller[], vtRollerPart[], vtItemBalloon[], vtItemBalloonPart[], vtItemBalloonPart2[], vtRacerGlow[], vtRacerGlowPart[];
extern u8 vtTwinTrail[], vtTwinTrailPart[], vtWheelTrail[], vtWheelTrailPart[], vtBlast[], vtBlastPart[], vtButterflyField[];
extern u8 vtButterfly[], vtButterflyPart[], vtBossDust[], vtBossDustPart[], vtOrnament[], vtOrnamentPart[], vtCannonball[];
extern u8 vtShotPart[], vtCannon[], vtTurntable[], vtTurntablePart[], vtSmokeRing[], vtSmokeRingPart[], vtSeeker[];
extern u8 vtSeekerPart[], vtRing[], vtRingRocket[], vtRingRocketPart[], vtSnowball[], vtSnowballPart[], vtSnowBurst[];
extern u8 vtSnowBurstPart[], vtSoundPlace[], vtSpaceship[], vtSpaceshipPart[], vtSparks[], vtSparksPart[], vtStreaks[];
extern u8 vtStreaksPart[], vtStartPlayPlane[], vtStartPlayHover[], vtStartPlayCar[], vtTreeNuts[], vtTreeNutsPart[], vtTreeLeaves[];
extern u8 vtTreeLeavesPart[], vtTreeSnow[], vtTreeSnowPart[], vtTreeNothing[], vtTreeNothingPart[], vtTreeNutsPart2[], vtWindmill[];
extern u8 vtWindmillPart[], vtBubblePop[], vtBubblePopPart[], vtBubble[], vtBubblePart[], vtBubblePart2[], vtThrownCoin[];
extern u8 vtThrownCoinPart[], vtThrownCoinPart2[], vtCoin[], vtCoinPart[], vtCoinPart2[], vtFlatProp[], vtFlatPropPart[];
extern u8 vtMine[], vtMinePart[], vtMinePart2[], vtShotSmoke[], vtShotSmokePart[], vtSlickSolid[], vtSlickSolidPart[];
extern u8 vtSlickSolidPart2[], vtSlick[], vtSlickPart[], vtSlickPart2[], vtPickupPart[], vtKey[], vtKeyPart[];
extern u8 vtKeyPart2[], vtPickup[], vtPickupPart2[], vtPickupPart3[], vtSpinner[], vtSpinnerPart[], vtSeekMine[];
extern u8 vtSeekMinePart[], vtSeekMinePart2[], vtNoisyProp[], vtNoisyPropPart[], vtGreyPuff[], vtGreyPuffPart[], vtGuideArrow[];
extern u8 vtGuideArrowPart[], vtLooseBalloon[], vtLooseBalloonPart[], vtExplosion[], vtExplosionPart[], vtMenuRacer[], vtMenuThingB[];
extern u8 vtMenuThingC[], vtMenuThingCPart[], vtMenuThingA[], vtMenuThingAPart[], vtKeyboard[], vtTouchPlate[], vtShop[];
extern u8 vtBoxMaker[], vtBodyCylinder[], vtTouchPlatePart[], vtBodyCylinderLast[], vtNoControl[], vtShockGate[], vtShockGatePart[];
extern u8 vtShockSmoke[], vtShockSmokePart[], vtFloatProp[], vtFloatPropPart[], vtBell[], vtBellPart[];
extern u8 vtPathFlapper[], vtPathFlapperPart[], vtPasser[], vtPasserPart[], vtSwimmingWhale[];
extern u8 vtSwimmingWhalePart[], vtWhale[], vtWhalePart[], vtFountain[], vtFountainPart[];
extern u8 vtArenaMissile[], vtArenaMissilePart[], vtBoostGate[], vtBoostGatePart[], vtBoostGatePart2[];
extern u8 vtBaseSign[], vtBaseSignPart[], vtLifeBalloon[], vtLifeBalloonPart[], vtLifeBalloonPart2[];
extern u8 vtBeast[], vtBeastPart[], vtArenaEgg[], vtArenaEggPart[], vtFlyer[];
extern u8 vtFlyerPart[], vtArenaCoin[], vtArenaCoinPart[], vtArenaCoinPart2[], vtCarpet[];
extern u8 vtCarpetPart[], vtTouchScenery[], vtTouchSceneryPart[], vtNetCar[], vtNetCarPart[];
extern u8 vtNetPlane[], vtNetPlanePart[], vtNetHover[], vtNetHoverPart[], vtWishGateGetFlags[];
extern u8 vtWishGateGetFlagsPart[], vtWishCloud[], vtWishCloudPart[], vtArenaCoinPart3[], vtRouteMark[];
extern u8 vtRouteMarkPart[], vtHubStatue[], vtHubStatuePart[], vtHubSparks[], vtHubSparksPart[];
extern u8 vtBallPuzzle[], vtBallPuzzlePart[], vtPuzzlePrize[], vtPuzzlePrizePart[], vtTajRacer[];
extern u8 vtTajRacerPart[], vtTajToken[], vtTajTokenPart[], vtDrawPuzzle[], vtDrawPuzzlePart[];
extern u8 vtRubPad[], vtCandle[], vtCandlePart[], vtSmoke[], vtSmokePart[];
extern u8 vtFixedThing[], vtFixedThingPart[], vtRingDoor[], vtRingDoorPart[], vtScratchCard[];
extern u8 vtScratchCardPart[], vtTrophyStatue[], vtTrophyStatuePart[], vtCrossLine[], vtBigThing[];
extern u8 vtBigThingPart[], vtCannonBall[], vtCannonBallPart[], vtCannonTarget[], vtCannonTargetPart[];
extern u8 vtHubCannon[], vtHubCannonPart[], vtTrophyDoor[], vtTrophyDoorPart[], vtMedal[];
extern u8 vtMedalPart[], vtPortal[], vtPortalPart[], vtChallenge[], vtCandleRace[];
extern u8 vtTokenRace[], vtTajRace[], vtRubSparkle[], vtTajLamp[], vtTajLampPart[];
extern u8 vtLampSpark[], vtLampSparkPart[], vtLooseProp[], vtLoosePropPart[], vtHangingProp[];
extern u8 vtHangingPropPart[], vtSmokeColumn[], vtSmokeColumnPart[], vtGrass[], vtGrassPart[];
extern u8 vtTaj[], vtTajPart[], vtTt[], vtTtPart[], vtFrog[];
extern u8 vtFrogPart[], vtMenuSign[], vtMenuFigure[], vtMenuFigurePart[], vtResultsTrophy[];
extern u8 vtResultsTrophyPart[], vtScreenFigure[], vtScreenFigurePart[], vtSlidingFigure[], vtSlidingFigurePart[];
extern u8 vtShowItem[], vtShowItemPart[], vtShowHover[], vtShowHoverPart[], vtShowCar[];
extern u8 vtShowCarPart[], vtShowVehicle[], vtShowVehiclePart[], vtShowPlane[], vtShowPlanePart[];
extern u8 vtShowKeeper[], vtShowKeeperPart[], vtWalker[], vtWalkerPart[], vtBubbler[];
extern u8 vtBubblerPart[], vtSmokey[], vtSmokeyPart[], vtWally[], vtWallyPart[];
extern u8 vtWizpig[], vtWizpigPart[], vtSpark[], vtSparkPart[], vtWizpig2[];
extern u8 vtWizpig2Part[], vtBossMine[], vtBossMinePart[], vtBossMinePart2[], vtPenPlane[];
extern u8 vtPenPlanePart[], vtPenControl[], vtWheelControl[], vtNoControlPart[], vtTapSnowball[];
extern u8 vtTapSnowballPart[], vtBossFire[], vtBossFirePart[], vtBossBubble[], vtBossBubblePart[];
extern u8 vtBossBubblePart2[], vtShockBox[], vtShockBoxPart[], vtBossBreath[], vtBossBreathPart[];
extern s32 gRaceKind;                          /* the kind of race */
extern s32 gLevel;                          /* the scene now */

void *objectNew(u32 size);                  /* cleared memory for an object */
BOOL sceneIsSilverCoins(s32 scene);
BOOL sceneIsWorld(s32 scene);
void canvasInit(Canvas *self);
void canvasDestroy(Canvas *self);
void bossInit(void *self);
void bgSetInit(void *self);
void objectInit(void *self);
void solidObjectInit(void *self);
void spriteObjectInit(void *self);
void objectListInit(void *self);
void screenModelInit(void *self);
void touchObjectInit(void *self);
void touchModelInit(void *self);
void touchPictureInit(void *self);
void hitMeshSetFresh(void *self);
void spriteListInit(void *self);
void touchCircleInit(void *self);
void eventInit2(void *self);
void keyRepeatInit(void *self);
void colliderInit(void *self);
void splineInit(void *self);
void particlesInit(void *self);
void routeFinderInit(void *self);
void startPlayInit(void *self);
void carInit(void *self);
void trapInit(void *self);
void pathMissileInit(void *self);
void guidedMissileInit(void *self);
void hovercraftInit(void *self);
void shotInit(void *self);
void hoverInit(void *self);
void tuningInit(void *self);
void scribblePadInit(void *self);
void touchSceneryZoneInit(void *self);
void frogTrailInit(void *self);

void *touchCoinInit(void *self);
void *cannonballInit(void *self);
void *carInit2(void *self);
void *guidedMissileInit2(void *self);
void *patrollerInit(void *self);
void *hovercraftInit2(void *self);
void *hoverInit2(void *self);
void *shieldInit(void *self);
void *targetMarkInit(void *self);
void *menuIconInit(void *self);
void *menuIconPairInit(void *self);
void *menuLabelInit(void *self);
void *menuPlateInit(void *self);
void *cornerButtonInit(void *self);
void *iconPainterInit(void *self);
void *scribblePadInit2(void *self);
void *cornerSignInit(void *self);
void *pauseMenuInit(void *self);
void *leverInit(void *self, s32 which);
void *voiceRecorderInit(void *self);
void *textBoxInit(void *self);
void *drawbridgeInit(void *self);
void *touchBalloonInit(void *self);
void *purseInit(void *self);
void *doorInit(void *self);
void *worldChoiceInit(void *self);
void *menuCharacterInit(void *self, s32 which);
void *penCarInit(void *self);
void *penHoverInit(void *self);
void *snowShotInit(void *self);
void *icicleInit(void *self);

void *tokenRaceMake(void *memory);
void *candleRaceMake(void *memory);
void *tajRaceMake(void *memory);
void *netCarMake(void *memory);
void *netHoverMake(void *memory);
void *netPlaneMake(void *memory);
void *shotSmokeMake(void *memory);
void *blastMake(void *memory);
void *mineMake(void *memory);
void *slickMake(void *memory);
void *slickSolidMake(void *memory);
void *bubbleMake(void *memory);
void *seekMineMake(void *memory);
void *ringMake(void *memory);
void *ringRocketMake(void *memory);
void *seekerMake(void *memory);
void *startPlayCarMake(void *memory);
void *startPlayPlaneMake(void *memory);
void *startPlayHoverMake(void *memory);
void *wheelTrailMake(void *memory);
void *twinTrailMake(void *memory);
void *streaksMake(void *memory);
void *racerGlowMake(void *memory);
void *bossDustMake(void *memory);
void *greyPuffMake(void *memory);
void *arenaMissileMake(void *memory);
void *boostGateMake(void *memory);
void *carpetMake(void *memory);
void *smokeMake(void *memory);
void *guideArrowMake(void *memory);
void *hubSparksMake(void *memory);
void *rubPadMake(void *memory);
void *bigThingMake(void *memory);
void *portalMake(void *memory);
void *trophyStatueMake(void *memory);
void *keyboardMake(void *memory);
void *menuSignMake(void *memory);
void *menuRacerMake(void *memory);
void *resultsTrophyMake(void *memory);
void *menuFigureMake(void *memory);
void *shopMake(void *memory);
void *showKeeperMake(void *memory);
void *showCarMake(void *memory);
void *showHoverMake(void *memory);
void *showPlaneMake(void *memory);
void *menuThingAMake(void *memory);
void *menuThingBMake(void *memory);
void *menuThingCMake(void *memory);
void *rubSparkleMake(void *memory);
void *cannonBallMake(void *memory);
void *thrownCoinMake(void *memory);
void *medalMake(void *memory);
void *wishCloudMake(void *memory);
void *wishGateMake(void *memory);
void *slidingFigureMake(void *memory);
void *screenFigureMake(void *memory);
void *touchPlateMake(void *memory);
void *itemBalloonMake(void *memory);
void *keyMake(void *memory);
void *touchSceneryMake(void *memory);
void *spinnerMake(void *memory);
void *hangingPropMake(void *memory);
void *loosePropMake(void *memory);
void *floatPropMake(void *memory);
void *flatPropMake(void *memory);
void *candleMake(void *memory);
void *pickupMake(void *memory);
void *coinMake(void *memory);
void *noisyPropMake(void *memory);
void *ringDoorMake(void *memory);
void *fixedThingMake(void *memory);
void *bellMake(void *memory);
void *ornamentMake(void *memory);
void *trophyDoorMake(void *memory);
void *tajMake(void *memory);
void *windmillMake(void *memory);
void *fountainMake(void *memory);
void *sparksMake(void *memory);
void *treeNutsMake(void *memory);
void *treeLeavesMake(void *memory);
void *treeSnowMake(void *memory);
void *treeNothingMake(void *memory);
void *flyerMake(void *memory);
void *beastMake(void *memory);
void *passerMake(void *memory);
void *snowballMake(void *memory);
void *snowBurstMake(void *memory);
void *pathFlapperMake(void *memory);
void *whaleMake(void *memory);
void *swimmingWhaleMake(void *memory);
void *butterflyFieldMake(void *memory);
void *butterflyMake(void *memory);
void *rollerMake(void *memory);
void *turntableMake(void *memory);
void *spaceshipMake(void *memory);
void *cannonMake(void *memory);
void *soundPlaceMake(void *memory);
void *tajTokenMake(void *memory);
void *hubStatueMake(void *memory);
void *tajLampMake(void *memory);
void *hubCannonMake(void *memory);
void *cannonTargetMake(void *memory);
void *ballPuzzleMake(void *memory);
void *puzzlePrizeMake(void *memory);
void *tajRacerMake(void *memory);
void *explosionMake(void *memory);
void *crossLineMake(void *memory);
void *looseBalloonMake(void *memory);
void *scratchCardMake(void *memory);
void *lampSparkMake(void *memory);
void *frogMake(void *memory);
void *ttMake(void *memory);
void *smokeColumnMake(void *memory);
void *drawPuzzleMake(void *memory);
void *baseSignMake(void *memory);
void *arenaEggMake(void *memory);
void *arenaCoinMake(void *memory);
void *lifeBalloonMake(void *memory);
void *routeMarkMake(void *memory);
void *penPlaneMake(void *memory);
void *walkerMake(void *memory);
void *bubblerMake(void *memory);
void *smokeyMake(void *memory);
void *wallyMake(void *memory);
void *wizpigMake(void *memory);
void *wizpig2Make(void *memory);
void *penControlMake(void *memory);
void *noControlMake(void *memory);
void *wheelControlMake(void *memory);
void *bossMineMake(void *memory);
void *tapSnowballMake(void *memory);
void *bossFireMake(void *memory);
void *shockSmokeMake(void *memory);
void *bossBubbleMake(void *memory);
void *shockGateMake(void *memory);
void *shockBoxMake(void *memory);
void *bossBreathMake(void *memory);
void *sparkMake(void *memory);
void *grassMake(void *memory);
void *bubblePopMake(void *memory);
void *smokeRingMake(void *memory);

/* 0x110 */
typedef struct {
    u8 *table;                                  /* 000 */
    u8 pad004[0x48];
    s32 which;                                  /* 04C: 0 to 2 a race against Taj, 3 the torches, 4 the tokens */
    KeyListener keys;                           /* 050 */
    u8 pad060[0x20];
    KeyListener keys2;                          /* 080 */
    u8 pad090[0x34];
} TokenRace;                                      /* C4 */

/* 0x10F */
typedef struct {
    u8 *table;                                  /* 000 */
    u8 pad004[0x48];
    s32 which;                                  /* 04C: 0 to 2 a race against Taj, 3 the torches, 4 the tokens */
    KeyListener keys;                           /* 050 */
    u8 pad060[0x20];
    KeyListener keys2;                          /* 080 */
    u8 pad090[0x58];
} CandleRace;                                     /* E8 */

/* 0x10E */
typedef struct {
    u8 *table;                                  /* 000 */
    u8 pad004[0x48];
    s32 which;                                  /* 04C: 0 to 2 a race against Taj, 3 the torches, 4 the tokens */
    KeyListener keys;                           /* 050 */
    u8 pad060[0x20];
    KeyListener keys2;                          /* 080 */
    u8 pad090[0x20];
    ObjectList objects;                         /* 0B0 */
    u8 pad0E8[0x1C];
} TajRace;                                        /* 104 */

/* 0xFA */
typedef struct {
    u8 *table;                                  /* 000 */
    u8 pad004[0x44];
    u8 *drawTable;                              /* 048 */
    u8 pad04C[0x106C];
} NetCar;                                         /* 10B8 */

/* 0xFB */
typedef struct {
    u8 *table;                                  /* 000 */
    u8 pad004[0x44];
    u8 *drawTable;                              /* 048 */
    u8 pad04C[0x91C];
} NetHover;                                       /* 968 */

/* 0xFC */
typedef struct {
    u8 *table;                                  /* 000 */
    u8 pad004[0x44];
    u8 *drawTable;                              /* 048 */
    u8 pad04C[0xD6C];
} NetPlane;                                       /* DB8 */

/* 0x11B */
typedef struct {
    u8 *table;                                  /* 000 */
    u8 pad004[0x44];
    u8 *drawTable;                              /* 048 */
    u8 pad04C[0x90];
} ShotSmoke;                                      /* DC */

/* 0x11A */
typedef struct {
    u8 *table;                                  /* 000 */
    u8 pad004[0x44];
    u8 *drawTable;                              /* 048 */
    u8 pad04C[0x100];
} Blast;                                          /* 14C */

/* 0x147 */
typedef struct {
    u8 *table;                                  /* 000 */
    u8 pad004[0x44];
    u8 *drawTable;                              /* 048 */
    u8 pad04C[0x58];
    u8 *partTable;                              /* 0A4 */
    u8 pad0A8[0x5C];
} Mine;                                           /* 104 */

/* 0x145 */
typedef struct {
    u8 *table;                                  /* 000 */
    u8 pad004[0x44];
    u8 *drawTable;                              /* 048 */
    u8 pad04C[0x58];
    u8 *partTable;                              /* 0A4 */
    u8 pad0A8[0x29C];
} Slick;                                          /* 344 */

/* 0x146 */
typedef struct {
    u8 *table;                                  /* 000 */
    u8 pad004[0x44];
    u8 *drawTable;                              /* 048 */
    u8 pad04C[0x58];
    u8 *partTable;                              /* 0A4 */
    u8 pad0A8[0x5C];
} SlickSolid;                                     /* 104 */

/* 0x148 */
typedef struct {
    u8 *table;                                  /* 000 */
    u8 pad004[0x44];
    u8 *drawTable;                              /* 048 */
    u8 pad04C[0x58];
    u8 *partTable;                              /* 0A4 */
    u8 pad0A8[0x78];
} Bubble;                                         /* 120 */

/* 0x149 */
typedef struct {
    u8 *table;                                  /* 000 */
    u8 pad004[0x44];
    u8 *drawTable;                              /* 048 */
    u8 pad04C[0x58];
    u8 *partTable;                              /* 0A4 */
    u8 pad0A8[0x70];
} SeekMine;                                       /* 118 */

/* 0x14C */
typedef struct {
    u8 *table;                                  /* 000 */
    u8 pad004[0xB4];
    ObjectList objects;                         /* 0B8 */
    u8 pad0F0[0x14];
} Ring;                                           /* 104 */

/* 0x14B */
typedef struct {
    u8 *table;                                  /* 000 */
    u8 pad004[0x44];
    u8 *drawTable;                              /* 048 */
    u8 pad04C[0x130];
} RingRocket;                                     /* 17C */

/* 0x14F */
typedef struct {
    u8 *table;                                  /* 000 */
    u8 pad004[0x44];
    u8 *drawTable;                              /* 048 */
    u8 pad04C[0x148];
} Seeker;                                         /* 194 */

/* 0x101 */
typedef struct {
    u8 *table;                                  /* 000 */
    u8 pad004[0xFC];
} StartPlayCar;                                   /* 100 */

/* 0x102 */
typedef struct {
    u8 *table;                                  /* 000 */
    u8 pad004[0xF4];
} StartPlayPlane;                                 /* F8 */

/* 0x103 */
typedef struct {
    u8 *table;                                  /* 000 */
    u8 pad004[0xE8];
} StartPlayHover;                                 /* EC */

/* 0x113 */
typedef struct {
    u8 *table;                                  /* 000 */
    u8 pad004[0x44];
    u8 *drawTable;                              /* 048 */
    u8 pad04C[0xB8];
} WheelTrail;                                     /* 104 */

/* 0x114 */
typedef struct {
    u8 *table;                                  /* 000 */
    u8 pad004[0x44];
    u8 *drawTable;                              /* 048 */
    u8 pad04C[0xB0];
} TwinTrail;                                      /* FC */

/* 0x116 */
typedef struct {
    u8 *table;                                  /* 000 */
    u8 pad004[0x44];
    u8 *drawTable;                              /* 048 */
    u8 pad04C[0xAC];
} Streaks;                                        /* F8 */

/* 0x117 */
typedef struct {
    u8 *table;                                  /* 000 */
    u8 pad004[0x44];
    u8 *drawTable;                              /* 048 */
    u8 pad04C[0x104];
} RacerGlow;                                      /* 150 */

/* 0x118 */
typedef struct {
    u8 *table;                                  /* 000 */
    u8 pad004[0x44];
    u8 *drawTable;                              /* 048 */
    u8 pad04C[0xAC];
} BossDust;                                       /* F8 */

/* 0x11D */
typedef struct {
    u8 *table;                                  /* 000 */
    u8 pad004[0x44];
    u8 *drawTable;                              /* 048 */
    u8 pad04C[0x8C];
} GreyPuff;                                       /* D8 */

/* 0x14D */
typedef struct {
    u8 *table;                                  /* 000 */
    u8 pad004[0x44];
    u8 *drawTable;                              /* 048 */
    u8 pad04C[0xFC];
} ArenaMissile;                                   /* 148 */

/* 0x14E */
typedef struct {
    u8 *table;                                  /* 000 */
    u8 pad004[0x44];
    u8 *drawTable;                              /* 048 */
    u8 pad04C[0x2C];
    u8 *partTable;                              /* 078 */
    u8 pad07C[0x4];
    Ball ball;                                  /* 080 */
    u8 pad0C4[0x5C];
} BoostGate;                                      /* 120 */

/* 0x104 */
typedef struct {
    u8 *table;                                  /* 000 */
    u8 pad004[0x44];
    u8 *drawTable;                              /* 048 */
    u8 pad04C[0x138];
} Carpet;                                         /* 184 */

/* 0x115 */
typedef struct {
    u8 *table;                                  /* 000 */
    u8 pad004[0x44];
    u8 *drawTable;                              /* 048 */
    u8 pad04C[0xAC];
} Smoke;                                          /* F8 */

/* 0x111 */
typedef struct {
    u8 *table;                                  /* 000 */
    u8 pad004[0x44];
    u8 *drawTable;                              /* 048 */
    u8 pad04C[0x14C];
} GuideArrow;                                     /* 198 */

/* 0x119 */
typedef struct {
    u8 *table;                                  /* 000 */
    u8 pad004[0x44];
    u8 *drawTable;                              /* 048 */
    u8 pad04C[0x80];
} HubSparks;                                      /* CC */

/* 0x108 */
typedef struct {
    u8 *table;                                  /* 000 */
    u8 pad004[0x98];
} RubPad;                                         /* 9C */

/* 0x85 */
typedef struct {
    u8 *table;                                  /* 000 */
    u8 pad004[0x44];
    u8 *drawTable;                              /* 048 */
    u8 pad04C[0x138];
    Model model;                                /* 184 */
} BigThing;                                       /* 30C */

/* 0x10C */
typedef struct {
    u8 *table;                                  /* 000 */
    u8 pad004[0x44];
    u8 *drawTable;                              /* 048 */
    u8 pad04C[0x84];
} Portal;                                         /* D0 */

/* 0x84 */
typedef struct {
    u8 *table;                                  /* 000 */
    u8 pad004[0x44];
    u8 *drawTable;                              /* 048 */
    u8 pad04C[0x138];
    Model model;                                /* 184 */
    u8 pad30C[0x4];
} TrophyStatue;                                   /* 310 */

/* 0xED */
typedef struct {
    u8 *table;                                  /* 000 */
    u8 pad004[0x44];
    KeyListener keys;                           /* 048 */
    u8 pad058[0x4];
    KeyRepeat repeat;                           /* 05C */
    KeyRepeat repeat2;                          /* 06C */
    KeyRepeat repeat3;                          /* 07C */
    KeyRepeat repeat4;                          /* 08C */
    u8 pad09C[0x158];
} Keyboard;                                       /* 1F4 */

/* 0x12C */
typedef struct {
    u8 *table;                                  /* 000 */
    u8 pad004[0x4C];
} MenuSign;                                       /* 50 */

/* 0x12D */
typedef struct {
    u8 *table;                                  /* 000 */
    u8 pad004[0x54];
    Body body;                                  /* 058 */
    u8 pad08C[0x5C];
} MenuRacer;                                      /* E8 */

/* 0x142 */
typedef struct {
    u8 *table;                                  /* 000 */
    u8 pad004[0x44];
    u8 *drawTable;                              /* 048 */
    u8 pad04C[0x160];
} ResultsTrophy;                                  /* 1AC */

/* 0x13A */
typedef struct {
    u8 *table;                                  /* 000 */
    u8 pad004[0x44];
    u8 *drawTable;                              /* 048 */
    u8 pad04C[0x150];
} MenuFigure;                                     /* 19C */

/* 0xF4 */
typedef struct {
    u8 *table;                                  /* 000 */
    u8 pad004[0x44];
    KeyListener keys;                           /* 048 */
    u8 pad058[0x4];
    KeyRepeat repeat;                           /* 05C */
    KeyRepeat repeat2;                          /* 06C */
    u8 pad07C[0x130];
} Shop;                                           /* 1AC */

/* 0x13B */
typedef struct {
    u8 *table;                                  /* 000 */
    u8 pad004[0x44];
    u8 *drawTable;                              /* 048 */
    u8 pad04C[0x164];
} ShowKeeper;                                     /* 1B0 */

/* 0x13C */
typedef struct {
    u8 *table;                                  /* 000 */
    u8 pad004[0x44];
    u8 *drawTable;                              /* 048 */
    u8 pad04C[0x23C];
    Tuning tuning;                              /* 288 */
    u8 pad2AC[0x84];
} ShowCar;                                        /* 330 */

/* 0x13D */
typedef struct {
    u8 *table;                                  /* 000 */
    u8 pad004[0x44];
    u8 *drawTable;                              /* 048 */
    u8 pad04C[0x23C];
    Tuning tuning;                              /* 288 */
    u8 pad2AC[0x4];
} ShowHover;                                      /* 2B0 */

/* 0x13E */
typedef struct {
    u8 *table;                                  /* 000 */
    u8 pad004[0x44];
    u8 *drawTable;                              /* 048 */
    u8 pad04C[0x23C];
    Tuning tuning;                              /* 288 */
    u8 pad2AC[0x1C];
} ShowPlane;                                      /* 2C8 */

/* 0x13F */
typedef struct {
    u8 *table;                                  /* 000 */
    u8 pad004[0x44];
    u8 *drawTable;                              /* 048 */
    u8 pad04C[0x23C];
    Tuning tuning;                              /* 288 */
    u8 pad2AC[0x84];
} MenuThingA;                                     /* 330 */

/* 0x140 */
typedef struct {
    u8 *table;                                  /* 000 */
    u8 pad004[0x44];
    u8 *drawTable;                              /* 048 */
    u8 pad04C[0x23C];
    Tuning tuning;                              /* 288 */
    u8 pad2AC[0x4];
} MenuThingB;                                     /* 2B0 */

/* 0x141 */
typedef struct {
    u8 *table;                                  /* 000 */
    u8 pad004[0x44];
    u8 *drawTable;                              /* 048 */
    u8 pad04C[0x23C];
    Tuning tuning;                              /* 288 */
    u8 pad2AC[0x1C];
} MenuThingC;                                     /* 2C8 */

/* 0x112 */
typedef struct {
    u8 *table;                                  /* 000 */
    u8 pad004[0x44];
    SpriteList sprites;                         /* 048 */
    u8 pad054[0x4];
} RubSparkle;                                     /* 58 */

/* 0x107 */
typedef struct {
    u8 *table;                                  /* 000 */
    u8 pad004[0x44];
    u8 *drawTable;                              /* 048 */
    u8 pad04C[0x138];
    Ball ball;                                  /* 184 */
    u8 pad1C8[0x10];
    MarkTrail trail;                            /* 1D8 */
    u8 pad1DC[0x1C8];
} CannonBall;                                     /* 3A4 */

/* 0x10A */
typedef struct {
    u8 *table;                                  /* 000 */
    u8 pad004[0x44];
    u8 *drawTable;                              /* 048 */
    u8 pad04C[0x58];
    u8 *partTable;                              /* 0A4 */
    u8 pad0A8[0x4];
    Ball ball;                                  /* 0AC */
    u8 pad0F0[0x2C];
} ThrownCoin;                                     /* 11C */

/* 0x10B */
typedef struct {
    u8 *table;                                  /* 000 */
    u8 pad004[0x44];
    u8 *drawTable;                              /* 048 */
    u8 pad04C[0x190];
} Medal;                                          /* 1DC */

/* 0x15D */
typedef struct {
    u8 *table;                                  /* 000 */
    u8 pad004[0x44];
    u8 *drawTable;                              /* 048 */
    u8 pad04C[0x108];
} WishCloud;                                      /* 154 */

/* 0x15E */
typedef struct {
    u8 *table;                                  /* 000 */
    u8 pad004[0x44];
    u8 *drawTable;                              /* 048 */
    u8 pad04C[0x13C];
} WishGate;                                       /* 188 */

/* 0xB */
typedef struct {
    u8 *table;                                  /* 000 */
    u8 pad004[0x44];
    u8 *drawTable;                              /* 048 */
    u8 pad04C[0x13C];
} SlidingFigure;                                  /* 188 */

/* 0xC0 */
typedef struct {
    u8 *table;                                  /* 000 */
    u8 pad004[0x44];
    u8 *drawTable;                              /* 048 */
    u8 pad04C[0x194];
} ScreenFigure;                                   /* 1E0 */

/* 0x47 */
typedef struct {
    u8 *table;                                  /* 000 */
    u8 pad004[0x58];
    Cylinder cylinder;                          /* 05C */
    u8 pad0A0[0x4];
} TouchPlate;                                     /* A4 */

/* 0x93, 0x9A to 0x9C, 0xB6 */
typedef struct {
    u8 *table;                                  /* 000 */
    u8 pad004[0x44];
    u8 *drawTable;                              /* 048 */
    u8 pad04C[0x58];
    u8 *partTable;                              /* 0A4 */
    u8 pad0A8[0x4];
    Ball ball;                                  /* 0AC */
    u8 pad0F0[0x18];
} ItemBalloon;                                    /* 108 */

/* 0xA1 to 0xA4 */
typedef struct {
    u8 *table;                                  /* 000 */
    u8 pad004[0x44];
    u8 *drawTable;                              /* 048 */
    u8 pad04C[0x2C];
    u8 *partTable;                              /* 078 */
    u8 pad07C[0x4];
    Ball ball;                                  /* 080 */
    u8 pad0C4[0x2C];
} Key;                                            /* F0 */

/* 0x3F, 0x86, 0x87, 0x8C, 0x8D, 0x8F to 0x91, 0xA8 to 0xAC, 0xB0, 0xB1, 0xB5 */
typedef struct {
    u8 *table;                                  /* 000 */
    u8 pad004[0x44];
    u8 *drawTable;                              /* 048 */
    u8 pad04C[0x214];
    Cylinder cylinder;                          /* 260 */
    u8 pad2A4[0x20];
    Listener listener;                          /* 2C4 */
    ButtonEvent event;                          /* 2E4 */
    ButtonArea area;                            /* 2F0 */
    u8 pad314[0x24];
} TouchScenery;                                   /* 338 */

/* 0x3F, 0x86, 0x87, 0x8C, 0x8D, 0x8F to 0x91, 0xA8 to 0xAC, 0xB0, 0xB1, 0xB5 */
typedef struct {
    u8 *table;                                  /* 000 */
    u8 pad004[0x44];
    u8 *drawTable;                              /* 048 */
    u8 pad04C[0x214];
    Cylinder cylinder;                          /* 260 */
    u8 pad2A4[0x20];
} Spinner;                                        /* 2C4 */

/* 0x4E to 0x50 */
typedef struct {
    u8 *table;                                  /* 000 */
    u8 pad004[0x44];
    u8 *drawTable;                              /* 048 */
    u8 pad04C[0x138];
    Ball ball;                                  /* 184 */
    u8 pad1C8[0x44];
} HangingProp;                                    /* 20C */

/* 0x4B to 0x4D */
typedef struct {
    u8 *table;                                  /* 000 */
    u8 pad004[0x44];
    u8 *drawTable;                              /* 048 */
    u8 pad04C[0x138];
    Ball ball;                                  /* 184 */
    u8 pad1C8[0x1C];
} LooseProp;                                      /* 1E4 */

/* 0x8B */
typedef struct {
    u8 *table;                                  /* 000 */
    u8 pad004[0x44];
    u8 *drawTable;                              /* 048 */
    u8 pad04C[0x5C];
} FloatProp;                                      /* A8 */

/* 0x2F to 0x32, 0x53, 0x5B, 0x8E */
typedef struct {
    u8 *table;                                  /* 000 */
    u8 pad004[0x44];
    u8 *drawTable;                              /* 048 */
    u8 pad04C[0x58];
} FlatProp;                                       /* A4 */

/* 0x5B */
typedef struct {
    u8 *table;                                  /* 000 */
    u8 pad004[0x44];
    u8 *drawTable;                              /* 048 */
    u8 pad04C[0x5C];
    Ball ball;                                  /* 0A8 */
    u8 pad0EC[0x84];
} Candle;                                         /* 170 */

/* 0x94 to 0x99 */
typedef struct {
    u8 *table;                                  /* 000 */
    u8 pad004[0x44];
    u8 *drawTable;                              /* 048 */
    u8 pad04C[0x58];
    u8 *partTable;                              /* 0A4 */
    u8 pad0A8[0x4];
    Ball ball;                                  /* 0AC */
    u8 pad0F0[0xC];
} Pickup;                                         /* FC */

/* 0x68, 0x92 */
typedef struct {
    u8 *table;                                  /* 000 */
    u8 pad004[0x44];
    u8 *drawTable;                              /* 048 */
    u8 pad04C[0x58];
    u8 *partTable;                              /* 0A4 */
    u8 pad0A8[0x4];
    Ball ball;                                  /* 0AC */
    u8 pad0F0[0x10];
} Coin;                                           /* 100 */

/* 0x88 to 0x8A */
typedef struct {
    u8 *table;                                  /* 000 */
    u8 pad004[0x44];
    u8 *drawTable;                              /* 048 */
    u8 pad04C[0x98];
    Ball ball;                                  /* 0E4 */
    u8 pad128[0x244];
} NoisyProp;                                      /* 36C */

/* 0xAF */
typedef struct {
    u8 *table;                                  /* 000 */
    u8 pad004[0x44];
    u8 *drawTable;                              /* 048 */
    u8 pad04C[0x1D0];
    Model model;                                /* 21C */
    ObjectList objects;                         /* 3A4 */
    KeyListener keys;                           /* 3DC */
    u8 pad3EC[0x24];
} RingDoor;                                       /* 410 */

/* 0x36 */
typedef struct {
    u8 *table;                                  /* 000 */
    u8 pad004[0x44];
    u8 *drawTable;                              /* 048 */
    u8 pad04C[0x138];
} FixedThing;                                     /* 184 */

/* 0x52, 0x55 */
typedef struct {
    u8 *table;                                  /* 000 */
    u8 pad004[0x44];
    u8 *drawTable;                              /* 048 */
    u8 pad04C[0x48];
    Ball ball;                                  /* 094 */
    u8 pad0D8[0x14];
} Bell;                                           /* EC */

/* 0x2, 0x54 */
typedef struct {
    u8 *table;                                  /* 000 */
    u8 pad004[0x44];
    u8 *drawTable;                              /* 048 */
    u8 pad04C[0x138];
    Ball ball;                                  /* 184 */
    u8 pad1C8[0x4];
} Ornament;                                       /* 1CC */

/* 0xE7 */
typedef struct {
    u8 *table;                                  /* 000 */
    u8 pad004[0x44];
    u8 *drawTable;                              /* 048 */
    u8 pad04C[0x218];
    Ball ball;                                  /* 264 */
    u8 pad2A8[0x18];
    KeyListener keys;                           /* 2C0 */
    u8 pad2D0[0x2C];
} TrophyDoor;                                     /* 2FC */

/* 0x73 */
typedef struct {
    u8 *table;                                  /* 000 */
    u8 pad004[0x44];
    u8 *drawTable;                              /* 048 */
    u8 pad04C[0x1D0];
    ObjectList objects;                         /* 21C */
    KeyListener keys;                           /* 254 */
    u8 pad264[0x4];
    Ball ball;                                  /* 268 */
    u8 pad2AC[0x8];
    Body body;                                  /* 2B4 */
    u8 pad2E8[0x158];
} Taj;                                            /* 440 */

/* 0x2B */
typedef struct {
    u8 *table;                                  /* 000 */
    u8 pad004[0x44];
    u8 *drawTable;                              /* 048 */
    u8 pad04C[0x138];
    Model model;                                /* 184 */
} Windmill;                                       /* 30C */

/* 0x3A */
typedef struct {
    u8 *table;                                  /* 000 */
    u8 pad004[0x44];
    u8 *drawTable;                              /* 048 */
    u8 pad04C[0x80];
} Fountain;                                       /* CC */

/* 0x38 */
typedef struct {
    u8 *table;                                  /* 000 */
    u8 pad004[0x44];
    u8 *drawTable;                              /* 048 */
    u8 pad04C[0x80];
} Sparks;                                         /* CC */

/* 0x3E */
typedef struct {
    u8 *table;                                  /* 000 */
    u8 pad004[0x44];
    u8 *drawTable;                              /* 048 */
    u8 pad04C[0x88];
} TreeNuts;                                       /* D4 */

/* 0x3B */
typedef struct {
    u8 *table;                                  /* 000 */
    u8 pad004[0x44];
    u8 *drawTable;                              /* 048 */
    u8 pad04C[0xC8];
} TreeLeaves;                                     /* 114 */

/* 0x3C */
typedef struct {
    u8 *table;                                  /* 000 */
    u8 pad004[0x44];
    u8 *drawTable;                              /* 048 */
    u8 pad04C[0x88];
} TreeSnow;                                       /* D4 */

/* 0x3D */
typedef struct {
    u8 *table;                                  /* 000 */
    u8 pad004[0x44];
    u8 *drawTable;                              /* 048 */
    u8 pad04C[0x88];
} TreeNothing;                                    /* D4 */

/* 0x9E */
typedef struct {
    u8 *table;                                  /* 000 */
    u8 pad004[0x44];
    u8 *drawTable;                              /* 048 */
    u8 pad04C[0x2C];
    Body body;                                  /* 078 */
    u8 pad0AC[0x14C];
    Ball ball;                                  /* 1F8 */
} Flyer;                                          /* 23C */

/* 0x9D */
typedef struct {
    u8 *table;                                  /* 000 */
    u8 pad004[0x44];
    u8 *drawTable;                              /* 048 */
    u8 pad04C[0x30];
    Body body;                                  /* 07C */
    u8 pad0B0[0x19C];
    Ball parts[4];                              /* 24C */
    Ball ball;                                  /* 35C */
    Ball ball2;                                 /* 3A0 */
    u8 pad3E4[0x50];
} Beast;                                          /* 434 */

/* 0x51 */
typedef struct {
    u8 *table;                                  /* 000 */
    u8 pad004[0x44];
    u8 *drawTable;                              /* 048 */
    u8 pad04C[0x15C];
} Passer;                                         /* 1A8 */

/* 0xA7, 0xB2 */
typedef struct {
    u8 *table;                                  /* 000 */
    u8 pad004[0x44];
    u8 *drawTable;                              /* 048 */
    u8 pad04C[0x30];
    Body body;                                  /* 07C */
    u8 pad0B0[0xA8];
    Ball ball;                                  /* 158 */
    u8 pad19C[0x14];
} Snowball;                                       /* 1B0 */

/* 0x41 */
typedef struct {
    u8 *table;                                  /* 000 */
    u8 pad004[0x44];
    u8 *drawTable;                              /* 048 */
    u8 pad04C[0x80];
} SnowBurst;                                      /* CC */

/* 0xBB */
typedef struct {
    u8 *table;                                  /* 000 */
    u8 pad004[0x44];
    u8 *drawTable;                              /* 048 */
    u8 pad04C[0x68];
    Body body;                                  /* 0B4 */
    u8 pad0E8[0x4];
} PathFlapper;                                    /* EC */

/* 0xA0 */
typedef struct {
    u8 *table;                                  /* 000 */
    u8 pad004[0x44];
    u8 *drawTable;                              /* 048 */
    u8 pad04C[0x144];
    Model model;                                /* 190 */
} Whale;                                          /* 318 */

/* 0x9F */
typedef struct {
    u8 *table;                                  /* 000 */
    u8 pad004[0x44];
    u8 *drawTable;                              /* 048 */
    u8 pad04C[0x138];
    Body body;                                  /* 184 */
    u8 pad1B8[0x34];
} SwimmingWhale;                                  /* 1EC */

/* 0xB8 */
typedef struct {
    u8 *table;                                  /* 000 */
    u8 pad004[0x50];
} ButterflyField;                                 /* 54 */

/* 0xBA */
typedef struct {
    u8 *table;                                  /* 000 */
    u8 pad004[0x44];
    u8 *drawTable;                              /* 048 */
    u8 pad04C[0xB8];
} Butterfly;                                      /* 104 */

/* 0xA6 */
typedef struct {
    u8 *table;                                  /* 000 */
    u8 pad004[0x44];
    u8 *drawTable;                              /* 048 */
    u8 pad04C[0x80];
    Body body;                                  /* 0CC */
    u8 pad100[0x8];
    Ball ball;                                  /* 108 */
} Roller;                                         /* 14C */

/* 0xD8 */
typedef struct {
    u8 *table;                                  /* 000 */
    u8 pad004[0x44];
    u8 *drawTable;                              /* 048 */
    u8 pad04C[0x138];
    Model model;                                /* 184 */
    u8 pad30C[0xC];
} Turntable;                                      /* 318 */

/* 0x57 */
typedef struct {
    u8 *table;                                  /* 000 */
    u8 pad004[0x44];
    u8 *drawTable;                              /* 048 */
    u8 pad04C[0x80];
    Body body;                                  /* 0CC */
    u8 pad100[0x14];
    Ball ball;                                  /* 114 */
} Spaceship;                                      /* 158 */

/* 0x45 */
typedef struct {
    u8 *table;                                  /* 000 */
    u8 pad004[0x54];
} Cannon;                                         /* 58 */

/* 0x59 */
typedef struct {
    u8 *table;                                  /* 000 */
    u8 pad004[0x5C];
} SoundPlace;                                     /* 60 */

/* 0xA5 */
typedef struct {
    u8 *table;                                  /* 000 */
    u8 pad004[0x44];
    u8 *drawTable;                              /* 048 */
    u8 pad04C[0x60];
} TajToken;                                       /* AC */

/* 0xD5 */
typedef struct {
    u8 *table;                                  /* 000 */
    u8 pad004[0x44];
    u8 *drawTable;                              /* 048 */
    u8 pad04C[0x138];
    Model model;                                /* 184 */
} HubStatue;                                      /* 30C */

/* 0xB4 */
typedef struct {
    u8 *table;                                  /* 000 */
    u8 pad004[0x44];
    u8 *drawTable;                              /* 048 */
    u8 pad04C[0x1D0];
    ObjectList objects;                         /* 21C */
    KeyListener keys;                           /* 254 */
    u8 pad264[0x28];
} TajLamp;                                        /* 28C */

/* 0xAD */
typedef struct {
    u8 *table;                                  /* 000 */
    u8 pad004[0x44];
    u8 *drawTable;                              /* 048 */
    u8 pad04C[0x1D0];
    ObjectList objects;                         /* 21C */
    KeyListener keys;                           /* 254 */
    u8 pad264[0x4];
    Cylinder cylinder;                          /* 268 */
    u8 pad2AC[0x20];
} HubCannon;                                      /* 2CC */

/* 0x48 to 0x4A */
typedef struct {
    u8 *table;                                  /* 000 */
    u8 pad004[0x44];
    u8 *drawTable;                              /* 048 */
    u8 pad04C[0x138];
    Model model;                                /* 184 */
    ObjectList objects;                         /* 30C */
    Ball ball;                                  /* 344 */
    u8 pad388[0x4];
} CannonTarget;                                   /* 38C */

/* 0xBF */
typedef struct {
    u8 *table;                                  /* 000 */
    u8 pad004[0x44];
    u8 *drawTable;                              /* 048 */
    u8 pad04C[0x1D0];
    ObjectList objects;                         /* 21C */
    KeyListener keys;                           /* 254 */
    u8 pad264[0x4C];
    Body body;                                  /* 2B0 */
    u8 pad2E4[0x28];
    Cylinder cylinder;                          /* 30C */
    u8 pad350[0x4];
} BallPuzzle;                                     /* 354 */

/* 0x109 */
typedef struct {
    u8 *table;                                  /* 000 */
    u8 pad004[0x44];
    u8 *drawTable;                              /* 048 */
    u8 pad04C[0x6C];
} PuzzlePrize;                                    /* B8 */

/* 0x5E */
typedef struct {
    u8 *table;                                  /* 000 */
    u8 pad004[0x44];
    u8 *drawTable;                              /* 048 */
    u8 pad04C[0x2C];
    Body body;                                  /* 078 */
    u8 pad0AC[0x230];
    Ball ball;                                  /* 2DC */
    u8 pad320[0x10];
    RouteFinder route;                          /* 330 */
    u8 pad334[0x70];
} TajRacer;                                       /* 3A4 */

/* 0x5C */
typedef struct {
    u8 *table;                                  /* 000 */
    u8 pad004[0x44];
    u8 *drawTable;                              /* 048 */
    u8 pad04C[0x54];
} Explosion;                                      /* A0 */

/* 0x5D */
typedef struct {
    u8 *table;                                  /* 000 */
    u8 pad004[0x50];
} CrossLine;                                      /* 54 */

/* 0x60 */
typedef struct {
    u8 *table;                                  /* 000 */
    u8 pad004[0x44];
    u8 *drawTable;                              /* 048 */
    u8 pad04C[0x70];
} LooseBalloon;                                   /* BC */

/* 0x61 */
typedef struct {
    u8 *table;                                  /* 000 */
    u8 pad004[0x44];
    u8 *drawTable;                              /* 048 */
    u8 pad04C[0x88];
    Ball ball;                                  /* 0D4 */
    KeyListener keys;                           /* 118 */
    u8 pad128[0x18];
    SpriteList sprites;                         /* 140 */
    Canvas canvases[3];                         /* 14C */
    u8 pad224[0x1B4];
    ObjectList objects;                         /* 3D8 */
    u8 pad410[0xC];
} ScratchCard;                                    /* 41C */

/* 0x42 */
typedef struct {
    u8 *table;                                  /* 000 */
    u8 pad004[0x44];
    u8 *drawTable;                              /* 048 */
    u8 pad04C[0xD4];
} LampSpark;                                      /* 120 */

/* 0xBC */
typedef struct {
    u8 *table;                                  /* 000 */
    u8 pad004[0x44];
    u8 *drawTable;                              /* 048 */
    u8 pad04C[0x250];
    Ball ball;                                  /* 29C */
    u8 pad2E0[0x10];
    MarkTrail trail;                            /* 2F0 */
    u8 pad2F4[0x1D0];
} Frog;                                           /* 4C4 */

/* 0xE0 */
typedef struct {
    u8 *table;                                  /* 000 */
    u8 pad004[0x44];
    u8 *drawTable;                              /* 048 */
    u8 pad04C[0x1D0];
    ObjectList objects;                         /* 21C */
    BoxMaker maker;                             /* 254 */
    KeyListener keys;                           /* 264 */
    u8 pad274[0x4];
    Ball ball;                                  /* 278 */
    Body body;                                  /* 2BC */
    u8 pad2F0[0x70];
} Tt;                                             /* 360 */

/* 0x5A */
typedef struct {
    u8 *table;                                  /* 000 */
    u8 pad004[0x44];
    u8 *drawTable;                              /* 048 */
    u8 pad04C[0xD0];
} SmokeColumn;                                    /* 11C */

/* 0x5F */
typedef struct {
    u8 *table;                                  /* 000 */
    u8 pad004[0x44];
    u8 *drawTable;                              /* 048 */
    u8 pad04C[0x1D0];
    ObjectList objects;                         /* 21C */
    KeyListener keys;                           /* 254 */
    u8 pad264[0x30];
    SpriteList sprites;                         /* 294 */
    u8 pad2A0[0x34];
} DrawPuzzle;                                     /* 2D4 */

/* 0xD9 */
typedef struct {
    u8 *table;                                  /* 000 */
    u8 pad004[0x44];
    u8 *drawTable;                              /* 048 */
    u8 pad04C[0x13C];
    Model model;                                /* 188 */
} BaseSign;                                       /* 310 */

/* 0x74 */
typedef struct {
    u8 *table;                                  /* 000 */
    u8 pad004[0x44];
    u8 *drawTable;                              /* 048 */
    u8 pad04C[0x5C];
    Ball ball;                                  /* 0A8 */
    u8 pad0EC[0x34];
} ArenaEgg;                                       /* 120 */

/* 0x75 */
typedef struct {
    u8 *table;                                  /* 000 */
    u8 pad004[0x44];
    u8 *drawTable;                              /* 048 */
    u8 pad04C[0x58];
    u8 *partTable;                              /* 0A4 */
    u8 pad0A8[0x20];
    Ball ball;                                  /* 0C8 */
    u8 pad10C[0x8C];
} ArenaCoin;                                      /* 198 */

/* 0x151 */
typedef struct {
    u8 *table;                                  /* 000 */
    u8 pad004[0x44];
    u8 *drawTable;                              /* 048 */
    u8 pad04C[0x58];
    u8 *partTable;                              /* 0A4 */
    u8 pad0A8[0x7C];
} LifeBalloon;                                    /* 124 */

/* 0xC3 */
typedef struct {
    u8 *table;                                  /* 000 */
    u8 pad004[0x44];
    u8 *drawTable;                              /* 048 */
    u8 pad04C[0x78];
} RouteMark;                                      /* C4 */

/* 0xFF */
typedef struct {
    u8 *table;                                  /* 000 */
    u8 pad004[0x44];
    u8 *drawTable;                              /* 048 */
    u8 pad04C[0xD14];
    s32 landNode;                               /* D60: of the path, where it comes down */
    u8 padD64[0x24];
} PenPlane;                                       /* D88 */

/* 0xE3 */
typedef struct {
    u8 *table;                                  /* 000 */
    u8 pad004[0x44];
    u8 *drawTable;                              /* 048 */
    u8 pad04C[0x214];
    Ball parts[2];                              /* 260 */
    Ball ball;                                  /* 2E8 */
    Ball ball2;                                 /* 32C */
    u8 pad370[0xC];
} Walker;                                         /* 37C */

/* 0xE4 */
typedef struct {
    u8 *table;                                  /* 000 */
    u8 pad004[0x44];
    u8 *drawTable;                              /* 048 */
    u8 pad04C[0x1D0];
    Ball ball;                                  /* 21C */
    Ball ball2;                                 /* 260 */
    u8 pad2A4[0x30];
} Bubbler;                                        /* 2D4 */

/* 0xE5 */
typedef struct {
    u8 *table;                                  /* 000 */
    u8 pad004[0x44];
    u8 *drawTable;                              /* 048 */
    u8 pad04C[0x210];
    Ball ball;                                  /* 25C */
    u8 pad2A0[0x10];
} Smokey;                                         /* 2B0 */

/* 0xE2 */
typedef struct {
    u8 *table;                                  /* 000 */
    u8 pad004[0x44];
    u8 *drawTable;                              /* 048 */
    u8 pad04C[0x1D0];
    Ball ball;                                  /* 21C */
    u8 pad260[0x18];
} Wally;                                          /* 278 */

/* 0xDE */
typedef struct {
    u8 *table;                                  /* 000 */
    u8 pad004[0x44];
    u8 *drawTable;                              /* 048 */
    u8 pad04C[0x1CC];
    Ball ball;                                  /* 218 */
    u8 pad25C[0x50];
} Wizpig;                                         /* 2AC */

/* 0xDF */
typedef struct {
    u8 *table;                                  /* 000 */
    u8 pad004[0x44];
    u8 *drawTable;                              /* 048 */
    u8 pad04C[0x1EC];
    Ball ball;                                  /* 238 */
    Ball ball2;                                 /* 27C */
    u8 pad2C0[0x3C];
} Wizpig2;                                        /* 2FC */

/* 0x152, 0x153 */
typedef struct {
    u8 *table;                                  /* 000 */
    u8 pad004[0x43];
    u8 stopped;                                 /* 047 */
    u8 pad048[0x48];
    SpriteList sprites;                         /* 090 */
    SpriteList sprites2;                        /* 09C */
    u8 pad0A8[0x32C];
} PenControl;                                     /* 3D4 */

/* 0x154 */
typedef struct {
    u8 *table;                                  /* 000 */
    u8 pad004[0x43];
    u8 stopped;                                 /* 047 */
    u8 pad048[0x40];
} NoControl;                                      /* 88 */

/* 0x155 */
typedef struct {
    u8 *table;                                  /* 000 */
    u8 pad004[0x43];
    u8 stopped;                                 /* 047 */
    u8 pad048[0xC];
    SpriteList sprites;                         /* 054 */
    u8 pad060[0x24];
    BackdropView view;                          /* 084 */
    u8 pad0A0[0x8];
} WheelControl;                                   /* A8 */

/* 0x156, 0x157 */
typedef struct {
    u8 *table;                                  /* 000 */
    u8 pad004[0x44];
    u8 *drawTable;                              /* 048 */
    u8 pad04C[0x58];
    u8 *partTable;                              /* 0A4 */
    u8 pad0A8[0x4];
    Ball ball;                                  /* 0AC */
    u8 pad0F0[0x64];
} BossMine;                                       /* 154 */

/* 0xB2 */
typedef struct {
    u8 *table;                                  /* 000 */
    u8 pad004[0x44];
    u8 *drawTable;                              /* 048 */
    u8 pad04C[0x1D4];
    Body body;                                  /* 220 */
    u8 pad254[0xA8];
    Ball ball;                                  /* 2FC */
    u8 pad340[0x14];
} TapSnowball;                                    /* 354 */

/* 0x158 */
typedef struct {
    u8 *table;                                  /* 000 */
    u8 pad004[0x44];
    u8 *drawTable;                              /* 048 */
    u8 pad04C[0xB4];
    Ball ball;                                  /* 100 */
    u8 pad144[0x10];
} BossFire;                                       /* 154 */

/* 0x159 */
typedef struct {
    u8 *table;                                  /* 000 */
    u8 pad004[0x44];
    u8 *drawTable;                              /* 048 */
    u8 pad04C[0xA8];
} ShockSmoke;                                     /* F4 */

/* 0x15A */
typedef struct {
    u8 *table;                                  /* 000 */
    u8 pad004[0x44];
    u8 *drawTable;                              /* 048 */
    u8 pad04C[0x58];
    u8 *partTable;                              /* 0A4 */
    u8 pad0A8[0x84];
} BossBubble;                                     /* 12C */

/* 0xE6 */
typedef struct {
    u8 *table;                                  /* 000 */
    u8 pad004[0x44];
    u8 *drawTable;                              /* 048 */
    u8 pad04C[0x138];
    Model model;                                /* 184 */
    u8 pad30C[0xC];
} ShockGate;                                      /* 318 */

/* 0xDB */
typedef struct {
    u8 *table;                                  /* 000 */
    u8 pad004[0x44];
    u8 *drawTable;                              /* 048 */
    u8 pad04C[0x138];
    Cylinder cylinder;                          /* 184 */
    u8 pad1C8[0xC];
} ShockBox;                                       /* 1D4 */

/* 0x15B */
typedef struct {
    u8 *table;                                  /* 000 */
    u8 pad004[0x44];
    u8 *drawTable;                              /* 048 */
    u8 pad04C[0x108];
} BossBreath;                                     /* 154 */

/* 0x15C */
typedef struct {
    u8 *table;                                  /* 000 */
    u8 pad004[0x44];
    u8 *drawTable;                              /* 048 */
    u8 pad04C[0x94];
} Spark;                                          /* E0 */

/* 0xB3 */
typedef struct {
    u8 *table;                                  /* 000 */
    u8 pad004[0x44];
    u8 *drawTable;                              /* 048 */
    u8 pad04C[0x48];
} Grass;                                          /* 94 */

/* 0x11C */
typedef struct {
    u8 *table;                                  /* 000 */
    u8 pad004[0x44];
    u8 *drawTable;                              /* 048 */
    u8 pad04C[0x88];
} BubblePop;                                      /* D4 */

/* 0x11E */
typedef struct {
    u8 *table;                                  /* 000 */
    u8 pad004[0x44];
    u8 *drawTable;                              /* 048 */
    u8 pad04C[0x88];
} SmokeRing;                                      /* D4 */

#define MAKE(size, init) { void *made = objectNew(size); if (made != NULL) made = init(made); return made; }
#define MAKE_WITH(size, init, which) { \
    void *made = objectNew(size); if (made != NULL) made = init(made, which); return made; }

static inline void ballInit(Ball *self)
{
    colliderInit(self);
    self->table = vtShot;
    self->kind = SHAPE_BALL;
    self->table = vtCannonball;
    self->table = vtShotPart;
}

static inline void ballPartInit(Ball *self)
{
    colliderInit(self);
    self->table = vtShot;
    self->kind = SHAPE_BALL;
    self->table = vtShotPart;
}

static inline void cylinderInit(Cylinder *self)
{
    colliderInit(self);
    self->table = vtCylinder;
    self->kind = SHAPE_CYLINDER;
    self->table = vtBodyCylinder;
    self->table = vtBodyCylinderLast;
}

static inline void boxMakerBaseInit(BoxMaker *self, s32 a, s64 b)
{
    self->first = a;
    self->second = b;
    self->table = vtBoxMakerBase;
}

static inline void boxMakerInit(BoxMaker *self, s32 a, s64 b)
{
    boxMakerBaseInit(self, a, b);
    self->table = vtBoxMaker;
}

static inline void keysInit(KeyListener *self)
{
    self->next = NULL;
    self->prev = NULL;
    self->pressed = 0;
    self->held = 0;
    self->mask = KEYS_ALL;
}

/* @implements main:0205A5E0 ds objectMake
   an object of a kind, 0 when there is none of this number or no memory */
void *objectMake(u32 kind)
{
    switch (kind) {
    case 0xF7:
        MAKE(0x1060, carInit2)
    case 0xF8:
        MAKE(0x904, hovercraftInit2)
    case 0xF9:
        MAKE(0xD54, hoverInit2)
    case 0xFA:
        MAKE(sizeof(NetCar), netCarMake)
    case 0xFB:
        MAKE(sizeof(NetHover), netHoverMake)
    case 0xFC:
        MAKE(sizeof(NetPlane), netPlaneMake)
    case 0x143:
        MAKE(0x168, guidedMissileInit2)
    case 0x11B:
        MAKE(sizeof(ShotSmoke), shotSmokeMake)
    case 0x11A:
        MAKE(sizeof(Blast), blastMake)
    case 0x144:
        MAKE(0x17C, patrollerInit)
    case 0x147:
        MAKE(sizeof(Mine), mineMake)
    case 0x145:
        MAKE(sizeof(Slick), slickMake)
    case 0x146:
        MAKE(sizeof(SlickSolid), slickSolidMake)
    case 0x148:
        MAKE(sizeof(Bubble), bubbleMake)
    case 0x149:
        MAKE(sizeof(SeekMine), seekMineMake)
    case 0x14A:
        MAKE(0xE8, shieldInit)
    case 0x14C:
        MAKE(sizeof(Ring), ringMake)
    case 0x14B:
        MAKE(sizeof(RingRocket), ringRocketMake)
    case 0x14F:
        MAKE(sizeof(Seeker), seekerMake)
    case 0x101:
        MAKE(sizeof(StartPlayCar), startPlayCarMake)
    case 0x102:
        MAKE(sizeof(StartPlayPlane), startPlayPlaneMake)
    case 0x103:
        MAKE(sizeof(StartPlayHover), startPlayHoverMake)
    case 0x113:
        MAKE(sizeof(WheelTrail), wheelTrailMake)
    case 0x114:
        MAKE(sizeof(TwinTrail), twinTrailMake)
    case 0x116:
        MAKE(sizeof(Streaks), streaksMake)
    case 0x117:
        MAKE(sizeof(RacerGlow), racerGlowMake)
    case 0x118:
        MAKE(sizeof(BossDust), bossDustMake)
    case 0x11D:
        MAKE(sizeof(GreyPuff), greyPuffMake)
    case 0x14D:
        MAKE(sizeof(ArenaMissile), arenaMissileMake)
    case 0x14E:
        MAKE(sizeof(BoostGate), boostGateMake)
    case 0x105:
        MAKE(0x84, purseInit)
    case 0x104:
        MAKE(sizeof(Carpet), carpetMake)
    case 0x115:
        MAKE(sizeof(Smoke), smokeMake)
    case 0x110:
        MAKE(sizeof(TokenRace), tokenRaceMake)
    case 0x10F:
        MAKE(sizeof(CandleRace), candleRaceMake)
    case 0x10E:
        MAKE(sizeof(TajRace), tajRaceMake)
    case 0x111:
        MAKE(sizeof(GuideArrow), guideArrowMake)
    case 0x119:
        MAKE(sizeof(HubSparks), hubSparksMake)
    case 0xF0:
        MAKE(0x9C, scribblePadInit2)
    case 0x108:
        MAKE(sizeof(RubPad), rubPadMake)
    case 0x85:
        MAKE(sizeof(BigThing), bigThingMake)
    case 0x10C:
        MAKE(sizeof(Portal), portalMake)
    case 0x84:
        MAKE(sizeof(TrophyStatue), trophyStatueMake)
    case 0xEF:
        MAKE(0x5C, cornerButtonInit)
    case 0xF1:
        MAKE(0x5C, cornerSignInit)
    case 0xF2:
        MAKE(0xD0, iconPainterInit)
    case 0xED:
        MAKE(sizeof(Keyboard), keyboardMake)
    case 0x12C:
        MAKE(sizeof(MenuSign), menuSignMake)
    case 0x12D:
        MAKE(sizeof(MenuRacer), menuRacerMake)
    case 0x142:
        MAKE(sizeof(ResultsTrophy), resultsTrophyMake)
    case 0xF3:
        MAKE(0x118, voiceRecorderInit)
    case 0x13A:
        MAKE(sizeof(MenuFigure), menuFigureMake)
    case 0xF5:
        MAKE_WITH(0x64, leverInit, 0)
    case 0xF6:
        MAKE_WITH(0x64, leverInit, 1)
    case 0xF4:
        MAKE(sizeof(Shop), shopMake)
    case 0x13B:
        MAKE(sizeof(ShowKeeper), showKeeperMake)
    case 0x13C:
        MAKE(sizeof(ShowCar), showCarMake)
    case 0x13D:
        MAKE(sizeof(ShowHover), showHoverMake)
    case 0x13E:
        MAKE(sizeof(ShowPlane), showPlaneMake)
    case 0x13F:
        MAKE(sizeof(MenuThingA), menuThingAMake)
    case 0x140:
        MAKE(sizeof(MenuThingB), menuThingBMake)
    case 0x141:
        MAKE(sizeof(MenuThingC), menuThingCMake)
    case 0xEE:
        MAKE(0xCC, textBoxInit)
    case 0x127:
        MAKE(0xB0, menuIconInit)
    case 0x128:
        MAKE(0xC0, menuIconPairInit)
    case 0x129:
        MAKE(0xC4, menuLabelInit)
    case 0x12A:
        MAKE(0xD8, menuPlateInit)
    case 0xEC:
        MAKE(0x11C, pauseMenuInit)
    case 0x112:
        MAKE(sizeof(RubSparkle), rubSparkleMake)
    case 0x107:
        MAKE(sizeof(CannonBall), cannonBallMake)
    case 0x10A:
        MAKE(sizeof(ThrownCoin), thrownCoinMake)
    case 0x10B:
        MAKE(sizeof(Medal), medalMake)
    case 0x15D:
        MAKE(sizeof(WishCloud), wishCloudMake)
    case 0x15E:
        MAKE(sizeof(WishGate), wishGateMake)
    case 0xB:
        MAKE(sizeof(SlidingFigure), slidingFigureMake)
    case 0xC0:
        MAKE(sizeof(ScreenFigure), screenFigureMake)
    case 0x47:
        MAKE(sizeof(TouchPlate), touchPlateMake)
    case 0x93:
    case 0x9A:
    case 0x9B:
    case 0x9C:
    case 0xB6:
        MAKE(sizeof(ItemBalloon), itemBalloonMake)
    case 0xA1:
    case 0xA2:
    case 0xA3:
    case 0xA4:
        MAKE(sizeof(Key), keyMake)
    case 0x3F:
    case 0x86:
    case 0x87:
    case 0x8C:
    case 0x8D:
    case 0x8F:
    case 0x90:
    case 0x91:
    case 0xA8:
    case 0xA9:
    case 0xAA:
    case 0xAB:
    case 0xAC:
    case 0xB0:
    case 0xB1:
    case 0xB5:
        if (sceneIsSilverCoins(gLevel))
            MAKE(sizeof(TouchScenery), touchSceneryMake)
        else
            MAKE(sizeof(Spinner), spinnerMake)
    case 0x4E:
    case 0x4F:
    case 0x50:
        MAKE(sizeof(HangingProp), hangingPropMake)
    case 0x4B:
    case 0x4C:
    case 0x4D:
        MAKE(sizeof(LooseProp), loosePropMake)
    case 0x8B:
        MAKE(sizeof(FloatProp), floatPropMake)
    case 0x2F:
    case 0x30:
    case 0x31:
    case 0x32:
    case 0x53:
    case 0x8E:
        MAKE(sizeof(FlatProp), flatPropMake)
    case 0x5B:
        if (sceneIsWorld(gLevel))
            MAKE(sizeof(Candle), candleMake)
        else
            MAKE(sizeof(FlatProp), flatPropMake)
    case 0x94:
    case 0x95:
    case 0x96:
    case 0x97:
    case 0x98:
    case 0x99:
        MAKE(sizeof(Pickup), pickupMake)
    case 0x68:
    case 0x92:
        MAKE(sizeof(Coin), coinMake)
    case 0x88:
    case 0x89:
    case 0x8A:
        MAKE(sizeof(NoisyProp), noisyPropMake)
    case 0x29:
    case 0x62:
    case 0x63:
    case 0xAE:
    case 0xCF:
    case 0xD0:
    case 0xD1:
    case 0xD2:
    case 0xD3:
    case 0xD4:
    case 0xD6:
    case 0xD7:
        MAKE(0x268, doorInit)
    case 0xAF:
        MAKE(sizeof(RingDoor), ringDoorMake)
    case 0x36:
        MAKE(sizeof(FixedThing), fixedThingMake)
    case 0x52:
    case 0x55:
        MAKE(sizeof(Bell), bellMake)
    case 0x2:
    case 0x54:
        MAKE(sizeof(Ornament), ornamentMake)
    case 0xE7:
        MAKE(sizeof(TrophyDoor), trophyDoorMake)
    case 0x73:
        MAKE(sizeof(Taj), tajMake)
    case 0x2B:
        MAKE(sizeof(Windmill), windmillMake)
    case 0xDA:
        MAKE(0x244, drawbridgeInit)
    case 0x3A:
        MAKE(sizeof(Fountain), fountainMake)
    case 0x38:
        MAKE(sizeof(Sparks), sparksMake)
    case 0x3E:
        MAKE(sizeof(TreeNuts), treeNutsMake)
    case 0x3B:
        MAKE(sizeof(TreeLeaves), treeLeavesMake)
    case 0x3C:
        MAKE(sizeof(TreeSnow), treeSnowMake)
    case 0x3D:
        MAKE(sizeof(TreeNothing), treeNothingMake)
    case 0x9E:
        MAKE(sizeof(Flyer), flyerMake)
    case 0x9D:
        MAKE(sizeof(Beast), beastMake)
    case 0x51:
        MAKE(sizeof(Passer), passerMake)
    case 0xA7:
        MAKE(sizeof(Snowball), snowballMake)
    case 0x41:
        MAKE(sizeof(SnowBurst), snowBurstMake)
    case 0xBB:
        MAKE(sizeof(PathFlapper), pathFlapperMake)
    case 0xA0:
        MAKE(sizeof(Whale), whaleMake)
    case 0x9F:
        MAKE(sizeof(SwimmingWhale), swimmingWhaleMake)
    case 0xB8:
        MAKE(sizeof(ButterflyField), butterflyFieldMake)
    case 0xBA:
        MAKE(sizeof(Butterfly), butterflyMake)
    case 0xA6:
        MAKE(sizeof(Roller), rollerMake)
    case 0xD8:
        MAKE(sizeof(Turntable), turntableMake)
    case 0x57:
        MAKE(sizeof(Spaceship), spaceshipMake)
    case 0x44:
        MAKE(0x138, cannonballInit)
    case 0x45:
        MAKE(sizeof(Cannon), cannonMake)
    case 0x59:
        MAKE(sizeof(SoundPlace), soundPlaceMake)
    case 0x56:
        MAKE(0x26C, touchBalloonInit)
    case 0x58:
        MAKE(0x278, touchCoinInit)
    case 0xA5:
        MAKE(sizeof(TajToken), tajTokenMake)
    case 0xD5:
        MAKE(sizeof(HubStatue), hubStatueMake)
    case 0xB4:
        MAKE(sizeof(TajLamp), tajLampMake)
    case 0xAD:
        MAKE(sizeof(HubCannon), hubCannonMake)
    case 0x48:
    case 0x49:
    case 0x4A:
        MAKE(sizeof(CannonTarget), cannonTargetMake)
    case 0xBF:
        MAKE(sizeof(BallPuzzle), ballPuzzleMake)
    case 0x109:
        MAKE(sizeof(PuzzlePrize), puzzlePrizeMake)
    case 0x5E:
        MAKE(sizeof(TajRacer), tajRacerMake)
    case 0x5C:
        MAKE(sizeof(Explosion), explosionMake)
    case 0x5D:
        MAKE(sizeof(CrossLine), crossLineMake)
    case 0x60:
        MAKE(sizeof(LooseBalloon), looseBalloonMake)
    case 0x61:
        MAKE(sizeof(ScratchCard), scratchCardMake)
    case 0x42:
        MAKE(sizeof(LampSpark), lampSparkMake)
    case 0xBC:
        MAKE(sizeof(Frog), frogMake)
    case 0xE0:
        MAKE(sizeof(Tt), ttMake)
    case 0x5A:
        MAKE(sizeof(SmokeColumn), smokeColumnMake)
    case 0x5F:
        MAKE(sizeof(DrawPuzzle), drawPuzzleMake)
    case 0xD9:
        MAKE(sizeof(BaseSign), baseSignMake)
    case 0x74:
        MAKE(sizeof(ArenaEgg), arenaEggMake)
    case 0x75:
        MAKE(sizeof(ArenaCoin), arenaCoinMake)
    case 0x151:
        MAKE(sizeof(LifeBalloon), lifeBalloonMake)
    case 0x12E:
        MAKE_WITH(0x200, menuCharacterInit, 3)
    case 0x12F:
        MAKE_WITH(0x200, menuCharacterInit, 1)
    case 0x130:
        MAKE_WITH(0x200, menuCharacterInit, 5)
    case 0x131:
        MAKE_WITH(0x200, menuCharacterInit, 8)
    case 0x132:
        MAKE_WITH(0x200, menuCharacterInit, 9)
    case 0x133:
        MAKE_WITH(0x200, menuCharacterInit, 7)
    case 0x134:
        MAKE_WITH(0x200, menuCharacterInit, 4)
    case 0x135:
        MAKE_WITH(0x200, menuCharacterInit, 10)
    case 0x136:
        MAKE_WITH(0x200, menuCharacterInit, 2)
    case 0x137:
        MAKE_WITH(0x200, menuCharacterInit, 6)
    case 0x138:
        MAKE_WITH(0x200, menuCharacterInit, 11)
    case 0x139:
        MAKE_WITH(0x200, menuCharacterInit, 12)
    case 0xC3:
        MAKE(sizeof(RouteMark), routeMarkMake)
    case 0xFD:
        MAKE(0x1080, penCarInit)
    case 0xFE:
        MAKE(0x92C, penHoverInit)
    case 0xFF:
        MAKE(sizeof(PenPlane), penPlaneMake)
    case 0xE3:
        MAKE(sizeof(Walker), walkerMake)
    case 0xE4:
        MAKE(sizeof(Bubbler), bubblerMake)
    case 0xE5:
        MAKE(sizeof(Smokey), smokeyMake)
    case 0xE2:
        MAKE(sizeof(Wally), wallyMake)
    case 0xDE:
        MAKE(sizeof(Wizpig), wizpigMake)
    case 0xDF:
        MAKE(sizeof(Wizpig2), wizpig2Make)
    case 0x152:
    case 0x153:
        MAKE(sizeof(PenControl), penControlMake)
    case 0x154:
        MAKE(sizeof(NoControl), noControlMake)
    case 0x155:
        MAKE(sizeof(WheelControl), wheelControlMake)
    case 0x156:
    case 0x157:
        MAKE(sizeof(BossMine), bossMineMake)
    case 0xB2:
        if (gRaceKind == 3)
            MAKE(sizeof(TapSnowball), tapSnowballMake)
        else
            MAKE(sizeof(Snowball), snowballMake)
    case 0xE1:
        MAKE(0x2F0, snowShotInit)
    case 0xC2:
        MAKE(0x2E0, icicleInit)
    case 0x158:
        MAKE(sizeof(BossFire), bossFireMake)
    case 0x159:
        MAKE(sizeof(ShockSmoke), shockSmokeMake)
    case 0x15A:
        MAKE(sizeof(BossBubble), bossBubbleMake)
    case 0xE6:
        MAKE(sizeof(ShockGate), shockGateMake)
    case 0xDB:
        MAKE(sizeof(ShockBox), shockBoxMake)
    case 0x15B:
        MAKE(sizeof(BossBreath), bossBreathMake)
    case 0x15C:
        MAKE(sizeof(Spark), sparkMake)
    case 0x150:
        MAKE(0x50, targetMarkInit)
    case 0xB3:
        MAKE(sizeof(Grass), grassMake)
    case 0x10D:
        MAKE(0xD8, worldChoiceInit)
    case 0x11C:
        MAKE(sizeof(BubblePop), bubblePopMake)
    case 0x11E:
        MAKE(sizeof(SmokeRing), smokeRingMake)
    }
    return NULL;
}

/* @implements main:0205B5DC ds tokenRaceMake
   kind 0x110 */
void *tokenRaceMake(void *memory)
{
    TokenRace *self = (TokenRace *) memory;

    objectInit(self);
    self->table = vtChallenge;
    keysInit(&self->keys);
    keysInit(&self->keys2);
    self->table = vtTokenRace;
    self->which = 4;
    return self;
}

/* @implements main:0205B638 ds candleRaceMake
   kind 0x10F */
void *candleRaceMake(void *memory)
{
    CandleRace *self = (CandleRace *) memory;

    objectInit(self);
    self->table = vtChallenge;
    keysInit(&self->keys);
    keysInit(&self->keys2);
    self->table = vtCandleRace;
    self->which = 3;
    return self;
}

/* @implements main:0205B694 ds tajRaceMake
   kind 0x10E */
void *tajRaceMake(void *memory)
{
    TajRace *self = (TajRace *) memory;

    objectInit(self);
    self->table = vtChallenge;
    keysInit(&self->keys);
    keysInit(&self->keys2);
    self->table = vtTajRace;
    objectListInit(&self->objects);
    self->which = 0;
    return self;
}

/* @implements main:0205B6F8 ds netCarMake
   kind 0xFA */
void *netCarMake(void *memory)
{
    NetCar *self = (NetCar *) memory;

    carInit(self);
    self->table = vtNetCar;
    self->drawTable = vtNetCarPart;
    return self;
}

/* @implements main:0205B714 ds netHoverMake
   kind 0xFB */
void *netHoverMake(void *memory)
{
    NetHover *self = (NetHover *) memory;

    hovercraftInit(self);
    self->table = vtNetHover;
    self->drawTable = vtNetHoverPart;
    return self;
}

/* @implements main:0205B730 ds netPlaneMake
   kind 0xFC */
void *netPlaneMake(void *memory)
{
    NetPlane *self = (NetPlane *) memory;

    hoverInit(self);
    self->table = vtNetPlane;
    self->drawTable = vtNetPlanePart;
    return self;
}

/* @implements main:0205B74C ds shotSmokeMake
   kind 0x11B */
void *shotSmokeMake(void *memory)
{
    ShotSmoke *self = (ShotSmoke *) memory;

    particlesInit(self);
    self->table = vtShotSmoke;
    self->drawTable = vtShotSmokePart;
    return self;
}

/* @implements main:0205B768 ds blastMake
   kind 0x11A */
void *blastMake(void *memory)
{
    Blast *self = (Blast *) memory;

    particlesInit(self);
    self->table = vtBlast;
    self->drawTable = vtBlastPart;
    return self;
}

/* @implements main:0205B784 ds mineMake
   kind 0x147 */
void *mineMake(void *memory)
{
    Mine *self = (Mine *) memory;

    trapInit(self);
    self->table = vtMine;
    self->drawTable = vtMinePart;
    self->partTable = vtMinePart2;
    return self;
}

/* @implements main:0205B7AC ds slickMake
   kind 0x145 */
void *slickMake(void *memory)
{
    Slick *self = (Slick *) memory;

    trapInit(self);
    self->table = vtSlick;
    self->drawTable = vtSlickPart;
    self->partTable = vtSlickPart2;
    return self;
}

/* @implements main:0205B7D4 ds slickSolidMake
   kind 0x146 */
void *slickSolidMake(void *memory)
{
    SlickSolid *self = (SlickSolid *) memory;

    trapInit(self);
    self->table = vtSlickSolid;
    self->drawTable = vtSlickSolidPart;
    self->partTable = vtSlickSolidPart2;
    return self;
}

/* @implements main:0205B7FC ds bubbleMake
   kind 0x148 */
void *bubbleMake(void *memory)
{
    Bubble *self = (Bubble *) memory;

    trapInit(self);
    self->table = vtBubble;
    self->drawTable = vtBubblePart;
    self->partTable = vtBubblePart2;
    return self;
}

/* @implements main:0205B824 ds seekMineMake
   kind 0x149 */
void *seekMineMake(void *memory)
{
    SeekMine *self = (SeekMine *) memory;

    trapInit(self);
    self->table = vtSeekMine;
    self->drawTable = vtSeekMinePart;
    self->partTable = vtSeekMinePart2;
    return self;
}

/* @implements main:0205B84C ds ringMake
   kind 0x14C */
void *ringMake(void *memory)
{
    Ring *self = (Ring *) memory;

    objectInit(self);
    self->table = vtRing;
    objectListInit(&self->objects);
    return self;
}

/* @implements main:0205B868 ds ringRocketMake
   kind 0x14B */
void *ringRocketMake(void *memory)
{
    RingRocket *self = (RingRocket *) memory;

    guidedMissileInit(self);
    self->table = vtRingRocket;
    self->drawTable = vtRingRocketPart;
    return self;
}

/* @implements main:0205B884 ds seekerMake
   kind 0x14F */
void *seekerMake(void *memory)
{
    Seeker *self = (Seeker *) memory;

    pathMissileInit(self);
    self->table = vtSeeker;
    self->drawTable = vtSeekerPart;
    return self;
}

/* @implements main:0205B8A0 ds startPlayCarMake
   kind 0x101 */
void *startPlayCarMake(void *memory)
{
    StartPlayCar *self = (StartPlayCar *) memory;

    startPlayInit(self);
    self->table = vtStartPlayCar;
    return self;
}

/* @implements main:0205B8B4 ds startPlayPlaneMake
   kind 0x102 */
void *startPlayPlaneMake(void *memory)
{
    StartPlayPlane *self = (StartPlayPlane *) memory;

    startPlayInit(self);
    self->table = vtStartPlayPlane;
    return self;
}

/* @implements main:0205B8C8 ds startPlayHoverMake
   kind 0x103 */
void *startPlayHoverMake(void *memory)
{
    StartPlayHover *self = (StartPlayHover *) memory;

    startPlayInit(self);
    self->table = vtStartPlayHover;
    return self;
}

/* @implements main:0205B8DC ds wheelTrailMake
   kind 0x113 */
void *wheelTrailMake(void *memory)
{
    WheelTrail *self = (WheelTrail *) memory;

    particlesInit(self);
    self->table = vtWheelTrail;
    self->drawTable = vtWheelTrailPart;
    return self;
}

/* @implements main:0205B8F8 ds twinTrailMake
   kind 0x114 */
void *twinTrailMake(void *memory)
{
    TwinTrail *self = (TwinTrail *) memory;

    particlesInit(self);
    self->table = vtTwinTrail;
    self->drawTable = vtTwinTrailPart;
    return self;
}

/* @implements main:0205B914 ds streaksMake
   kind 0x116 */
void *streaksMake(void *memory)
{
    Streaks *self = (Streaks *) memory;

    particlesInit(self);
    self->table = vtStreaks;
    self->drawTable = vtStreaksPart;
    return self;
}

/* @implements main:0205B930 ds racerGlowMake
   kind 0x117 */
void *racerGlowMake(void *memory)
{
    RacerGlow *self = (RacerGlow *) memory;

    particlesInit(self);
    self->table = vtRacerGlow;
    self->drawTable = vtRacerGlowPart;
    return self;
}

/* @implements main:0205B94C ds bossDustMake
   kind 0x118 */
void *bossDustMake(void *memory)
{
    BossDust *self = (BossDust *) memory;

    particlesInit(self);
    self->table = vtBossDust;
    self->drawTable = vtBossDustPart;
    return self;
}

/* @implements main:0205B968 ds greyPuffMake
   kind 0x11D */
void *greyPuffMake(void *memory)
{
    GreyPuff *self = (GreyPuff *) memory;

    particlesInit(self);
    self->table = vtGreyPuff;
    self->drawTable = vtGreyPuffPart;
    return self;
}

/* @implements main:0205B984 ds arenaMissileMake
   kind 0x14D */
void *arenaMissileMake(void *memory)
{
    ArenaMissile *self = (ArenaMissile *) memory;

    shotInit(self);
    self->table = vtArenaMissile;
    self->drawTable = vtArenaMissilePart;
    return self;
}

/* @implements main:0205B9A0 ds boostGateMake
   kind 0x14E */
void *boostGateMake(void *memory)
{
    BoostGate *self = (BoostGate *) memory;

    solidObjectInit(self);
    self->partTable = vtPickupPart;
    ballInit(&self->ball);
    self->table = vtKey;
    self->drawTable = vtKeyPart;
    self->partTable = vtKeyPart2;
    self->table = vtBoostGate;
    self->drawTable = vtBoostGatePart;
    self->partTable = vtBoostGatePart2;
    return self;
}

/* @implements main:0205BA18 ds carpetMake
   kind 0x104 */
void *carpetMake(void *memory)
{
    Carpet *self = (Carpet *) memory;

    solidObjectInit(self);
    self->table = vtCarpet;
    self->drawTable = vtCarpetPart;
    return self;
}

/* @implements main:0205BA34 ds smokeMake
   kind 0x115 */
void *smokeMake(void *memory)
{
    Smoke *self = (Smoke *) memory;

    particlesInit(self);
    self->table = vtStreaks;
    self->drawTable = vtStreaksPart;
    self->table = vtSmoke;
    self->drawTable = vtSmokePart;
    return self;
}

/* @implements main:0205BA60 ds guideArrowMake
   kind 0x111 */
void *guideArrowMake(void *memory)
{
    GuideArrow *self = (GuideArrow *) memory;

    screenModelInit(self);
    self->table = vtGuideArrow;
    self->drawTable = vtGuideArrowPart;
    return self;
}

/* @implements main:0205BA7C ds hubSparksMake
   kind 0x119 */
void *hubSparksMake(void *memory)
{
    HubSparks *self = (HubSparks *) memory;

    particlesInit(self);
    self->table = vtHubSparks;
    self->drawTable = vtHubSparksPart;
    return self;
}

/* @implements main:0205BA98 ds rubPadMake
   kind 0x108 */
void *rubPadMake(void *memory)
{
    RubPad *self = (RubPad *) memory;

    scribblePadInit(self);
    self->table = vtRubPad;
    return self;
}

/* @implements main:0205BAAC ds bigThingMake
   kind 0x85 */
void *bigThingMake(void *memory)
{
    BigThing *self = (BigThing *) memory;

    solidObjectInit(self);
    self->table = modelObjectPartTable;
    self->drawTable = vtTouchObject;
    self->table = vtBigThing;
    self->drawTable = vtBigThingPart;
    hitMeshSetFresh(&self->model);
    return self;
}

/* @implements main:0205BAE4 ds portalMake
   kind 0x10C */
void *portalMake(void *memory)
{
    Portal *self = (Portal *) memory;

    particlesInit(self);
    self->table = vtPortal;
    self->drawTable = vtPortalPart;
    return self;
}

/* @implements main:0205BB00 ds trophyStatueMake
   kind 0x84 */
void *trophyStatueMake(void *memory)
{
    TrophyStatue *self = (TrophyStatue *) memory;

    solidObjectInit(self);
    self->table = modelObjectPartTable;
    self->drawTable = vtTouchObject;
    self->table = vtTrophyStatue;
    self->drawTable = vtTrophyStatuePart;
    hitMeshSetFresh(&self->model);
    return self;
}

/* @implements main:0205BB38 ds keyboardMake
   kind 0xED */
void *keyboardMake(void *memory)
{
    Keyboard *self = (Keyboard *) memory;

    objectInit(self);
    self->table = vtKeyboard;
    keysInit(&self->keys);
    keyRepeatInit(&self->repeat);
    keyRepeatInit(&self->repeat2);
    keyRepeatInit(&self->repeat3);
    keyRepeatInit(&self->repeat4);
    return self;
}

/* @implements main:0205BB8C ds menuSignMake
   kind 0x12C */
void *menuSignMake(void *memory)
{
    MenuSign *self = (MenuSign *) memory;

    objectInit(self);
    self->table = vtMenuSign;
    return self;
}

/* @implements main:0205BBA0 ds menuRacerMake
   kind 0x12D */
void *menuRacerMake(void *memory)
{
    MenuRacer *self = (MenuRacer *) memory;

    objectInit(self);
    self->table = vtMenuRacer;
    splineInit(&self->body);
    return self;
}

/* @implements main:0205BBBC ds resultsTrophyMake
   kind 0x142 */
void *resultsTrophyMake(void *memory)
{
    ResultsTrophy *self = (ResultsTrophy *) memory;

    screenModelInit(self);
    self->table = vtResultsTrophy;
    self->drawTable = vtResultsTrophyPart;
    return self;
}

/* @implements main:0205BBD8 ds menuFigureMake
   kind 0x13A */
void *menuFigureMake(void *memory)
{
    MenuFigure *self = (MenuFigure *) memory;

    screenModelInit(self);
    self->table = vtMenuFigure;
    self->drawTable = vtMenuFigurePart;
    return self;
}

/* @implements main:0205BBF4 ds shopMake
   kind 0xF4 */
void *shopMake(void *memory)
{
    Shop *self = (Shop *) memory;

    objectInit(self);
    self->table = vtShop;
    keysInit(&self->keys);
    keyRepeatInit(&self->repeat);
    keyRepeatInit(&self->repeat2);
    return self;
}

/* @implements main:0205BC38 ds showKeeperMake
   kind 0x13B */
void *showKeeperMake(void *memory)
{
    ShowKeeper *self = (ShowKeeper *) memory;

    screenModelInit(self);
    self->table = vtShowItem;
    self->drawTable = vtShowItemPart;
    self->table = vtShowKeeper;
    self->drawTable = vtShowKeeperPart;
    return self;
}

/* @implements main:0205BC64 ds showCarMake
   kind 0x13C */
void *showCarMake(void *memory)
{
    ShowCar *self = (ShowCar *) memory;

    screenModelInit(self);
    self->table = vtShowItem;
    self->drawTable = vtShowItemPart;
    self->table = vtShowVehicle;
    self->drawTable = vtShowVehiclePart;
    tuningInit(&self->tuning);
    self->table = vtShowCar;
    self->drawTable = vtShowCarPart;
    return self;
}

/* @implements main:0205BCAC ds showHoverMake
   kind 0x13D */
void *showHoverMake(void *memory)
{
    ShowHover *self = (ShowHover *) memory;

    screenModelInit(self);
    self->table = vtShowItem;
    self->drawTable = vtShowItemPart;
    self->table = vtShowVehicle;
    self->drawTable = vtShowVehiclePart;
    tuningInit(&self->tuning);
    self->table = vtShowHover;
    self->drawTable = vtShowHoverPart;
    return self;
}

/* @implements main:0205BCF4 ds showPlaneMake
   kind 0x13E */
void *showPlaneMake(void *memory)
{
    ShowPlane *self = (ShowPlane *) memory;

    screenModelInit(self);
    self->table = vtShowItem;
    self->drawTable = vtShowItemPart;
    self->table = vtShowVehicle;
    self->drawTable = vtShowVehiclePart;
    tuningInit(&self->tuning);
    self->table = vtShowPlane;
    self->drawTable = vtShowPlanePart;
    return self;
}

/* @implements main:0205BD3C ds menuThingAMake
   kind 0x13F */
void *menuThingAMake(void *memory)
{
    MenuThingA *self = (MenuThingA *) memory;

    screenModelInit(self);
    self->table = vtShowItem;
    self->drawTable = vtShowItemPart;
    self->table = vtShowVehicle;
    self->drawTable = vtShowVehiclePart;
    tuningInit(&self->tuning);
    self->table = vtShowCar;
    self->drawTable = vtShowCarPart;
    self->table = vtMenuThingA;
    self->drawTable = vtMenuThingAPart;
    return self;
}

/* @implements main:0205BD94 ds menuThingBMake
   kind 0x140 */
void *menuThingBMake(void *memory)
{
    MenuThingB *self = (MenuThingB *) memory;

    screenModelInit(self);
    self->table = vtShowItem;
    self->drawTable = vtShowItemPart;
    self->table = vtShowVehicle;
    self->drawTable = vtShowVehiclePart;
    tuningInit(&self->tuning);
    self->table = vtShowHover;
    self->drawTable = vtShowHoverPart;
    self->table = vtMenuThingBMain;
    self->drawTable = vtMenuThingB;
    return self;
}

/* @implements main:0205BDEC ds menuThingCMake
   kind 0x141 */
void *menuThingCMake(void *memory)
{
    MenuThingC *self = (MenuThingC *) memory;

    screenModelInit(self);
    self->table = vtShowItem;
    self->drawTable = vtShowItemPart;
    self->table = vtShowVehicle;
    self->drawTable = vtShowVehiclePart;
    tuningInit(&self->tuning);
    self->table = vtShowPlane;
    self->drawTable = vtShowPlanePart;
    self->table = vtMenuThingC;
    self->drawTable = vtMenuThingCPart;
    return self;
}

/* @implements main:0205BE44 ds rubSparkleMake
   kind 0x112 */
void *rubSparkleMake(void *memory)
{
    RubSparkle *self = (RubSparkle *) memory;

    objectInit(self);
    self->table = vtRubSparkle;
    spriteListInit(&self->sprites);
    return self;
}

/* @implements main:0205BE60 ds cannonBallMake
   kind 0x107 */
void *cannonBallMake(void *memory)
{
    CannonBall *self = (CannonBall *) memory;

    solidObjectInit(self);
    self->table = modelObjectPartTable;
    self->drawTable = vtTouchObject;
    self->table = vtCannonBall;
    self->drawTable = vtCannonBallPart;
    ballInit(&self->ball);
    frogTrailInit(&self->trail);
    return self;
}

/* @implements main:0205BEC4 ds thrownCoinMake
   kind 0x10A */
void *thrownCoinMake(void *memory)
{
    ThrownCoin *self = (ThrownCoin *) memory;

    spriteObjectInit(self);
    self->partTable = vtPickupPart;
    ballInit(&self->ball);
    self->table = vtPickup;
    self->drawTable = vtPickupPart2;
    self->partTable = vtPickupPart3;
    self->table = vtCoin;
    self->drawTable = vtCoinPart;
    self->partTable = vtCoinPart2;
    self->table = vtThrownCoin;
    self->drawTable = vtThrownCoinPart;
    self->partTable = vtThrownCoinPart2;
    return self;
}

/* @implements main:0205BF64 ds medalMake
   kind 0x10B */
void *medalMake(void *memory)
{
    Medal *self = (Medal *) memory;

    solidObjectInit(self);
    self->table = modelObjectPartTable;
    self->drawTable = vtTouchObject;
    self->table = vtMedal;
    self->drawTable = vtMedalPart;
    return self;
}

/* @implements main:0205BF90 ds wishCloudMake
   kind 0x15D */
void *wishCloudMake(void *memory)
{
    WishCloud *self = (WishCloud *) memory;

    solidObjectInit(self);
    self->table = vtWishCloud;
    self->drawTable = vtWishCloudPart;
    return self;
}

/* @implements main:0205BFAC ds wishGateMake
   kind 0x15E */
void *wishGateMake(void *memory)
{
    WishGate *self = (WishGate *) memory;

    solidObjectInit(self);
    self->table = modelObjectPartTable;
    self->drawTable = vtTouchObject;
    self->table = vtWishGateGetFlags;
    self->drawTable = vtWishGateGetFlagsPart;
    return self;
}

/* @implements main:0205BFD8 ds slidingFigureMake
   kind 0xB */
void *slidingFigureMake(void *memory)
{
    SlidingFigure *self = (SlidingFigure *) memory;

    solidObjectInit(self);
    self->table = modelObjectPartTable;
    self->drawTable = vtTouchObject;
    self->table = vtSlidingFigure;
    self->drawTable = vtSlidingFigurePart;
    return self;
}

/* @implements main:0205C004 ds screenFigureMake
   kind 0xC0 */
void *screenFigureMake(void *memory)
{
    ScreenFigure *self = (ScreenFigure *) memory;

    solidObjectInit(self);
    self->table = modelObjectPartTable;
    self->drawTable = vtTouchObject;
    self->table = vtScreenFigure;
    self->drawTable = vtScreenFigurePart;
    return self;
}

/* @implements main:0205C030 ds touchPlateMake
   kind 0x47 */
void *touchPlateMake(void *memory)
{
    TouchPlate *self = (TouchPlate *) memory;

    objectInit(self);
    self->table = vtTouchPlate;
    colliderInit(&self->cylinder);
    self->cylinder.table = vtTouchPlatePart;
    return self;
}

/* @implements main:0205C054 ds itemBalloonMake
   kind 0x93, 0x9A to 0x9C, 0xB6 */
void *itemBalloonMake(void *memory)
{
    ItemBalloon *self = (ItemBalloon *) memory;

    spriteObjectInit(self);
    self->partTable = vtPickupPart;
    ballInit(&self->ball);
    self->table = vtPickup;
    self->drawTable = vtPickupPart2;
    self->partTable = vtPickupPart3;
    self->table = vtItemBalloon;
    self->drawTable = vtItemBalloonPart;
    self->partTable = vtItemBalloonPart2;
    return self;
}

/* @implements main:0205C0D8 ds keyMake
   kind 0xA1 to 0xA4 */
void *keyMake(void *memory)
{
    Key *self = (Key *) memory;

    solidObjectInit(self);
    self->partTable = vtPickupPart;
    ballInit(&self->ball);
    self->table = vtKey;
    self->drawTable = vtKeyPart;
    self->partTable = vtKeyPart2;
    return self;
}

/* @implements main:0205C138 ds touchSceneryMake
   kind 0x3F, 0x86, 0x87, 0x8C, 0x8D, 0x8F to 0x91, 0xA8 to 0xAC, 0xB0, 0xB1, 0xB5 */
void *touchSceneryMake(void *memory)
{
    TouchScenery *self = (TouchScenery *) memory;

    touchPictureInit(self);
    self->table = vtSpinner;
    self->drawTable = vtSpinnerPart;
    cylinderInit(&self->cylinder);
    self->table = vtTouchScenery;
    self->drawTable = vtTouchSceneryPart;
    touchSceneryZoneInit(&self->listener);
    eventInit2(&self->event);
    touchCircleInit(&self->area);
    return self;
}

/* @implements main:0205C1B0 ds spinnerMake
   kind 0x3F, 0x86, 0x87, 0x8C, 0x8D, 0x8F to 0x91, 0xA8 to 0xAC, 0xB0, 0xB1, 0xB5 */
void *spinnerMake(void *memory)
{
    Spinner *self = (Spinner *) memory;

    touchPictureInit(self);
    self->table = vtSpinner;
    self->drawTable = vtSpinnerPart;
    cylinderInit(&self->cylinder);
    return self;
}

/* @implements main:0205C1FC ds hangingPropMake
   kind 0x4E to 0x50 */
void *hangingPropMake(void *memory)
{
    HangingProp *self = (HangingProp *) memory;

    solidObjectInit(self);
    self->table = modelObjectPartTable;
    self->drawTable = vtTouchObject;
    self->table = vtHangingProp;
    self->drawTable = vtHangingPropPart;
    ballInit(&self->ball);
    return self;
}

/* @implements main:0205C258 ds loosePropMake
   kind 0x4B to 0x4D */
void *loosePropMake(void *memory)
{
    LooseProp *self = (LooseProp *) memory;

    solidObjectInit(self);
    self->table = modelObjectPartTable;
    self->drawTable = vtTouchObject;
    self->table = vtLooseProp;
    self->drawTable = vtLoosePropPart;
    ballInit(&self->ball);
    return self;
}

/* @implements main:0205C2B4 ds floatPropMake
   kind 0x8B */
void *floatPropMake(void *memory)
{
    FloatProp *self = (FloatProp *) memory;

    solidObjectInit(self);
    self->table = vtFlatProp;
    self->drawTable = vtFlatPropPart;
    self->table = vtFloatProp;
    self->drawTable = vtFloatPropPart;
    return self;
}

/* @implements main:0205C2E0 ds flatPropMake
   kind 0x2F to 0x32, 0x53, 0x5B, 0x8E */
void *flatPropMake(void *memory)
{
    FlatProp *self = (FlatProp *) memory;

    solidObjectInit(self);
    self->table = vtFlatProp;
    self->drawTable = vtFlatPropPart;
    return self;
}

/* @implements main:0205C2FC ds candleMake
   kind 0x5B */
void *candleMake(void *memory)
{
    Candle *self = (Candle *) memory;

    spriteObjectInit(self);
    self->table = vtCandle;
    self->drawTable = vtCandlePart;
    ballInit(&self->ball);
    return self;
}

/* @implements main:0205C34C ds pickupMake
   kind 0x94 to 0x99 */
void *pickupMake(void *memory)
{
    Pickup *self = (Pickup *) memory;

    spriteObjectInit(self);
    self->partTable = vtPickupPart;
    ballInit(&self->ball);
    self->table = vtPickup;
    self->drawTable = vtPickupPart2;
    self->partTable = vtPickupPart3;
    return self;
}

/* @implements main:0205C3B4 ds coinMake
   kind 0x68, 0x92 */
void *coinMake(void *memory)
{
    Coin *self = (Coin *) memory;

    spriteObjectInit(self);
    self->partTable = vtPickupPart;
    ballInit(&self->ball);
    self->table = vtPickup;
    self->drawTable = vtPickupPart2;
    self->partTable = vtPickupPart3;
    self->table = vtCoin;
    self->drawTable = vtCoinPart;
    self->partTable = vtCoinPart2;
    return self;
}

/* @implements main:0205C438 ds noisyPropMake
   kind 0x88 to 0x8A */
void *noisyPropMake(void *memory)
{
    NoisyProp *self = (NoisyProp *) memory;

    solidObjectInit(self);
    self->table = vtNoisyProp;
    self->drawTable = vtNoisyPropPart;
    ballInit(&self->ball);
    return self;
}

/* @implements main:0205C488 ds ringDoorMake
   kind 0xAF */
void *ringDoorMake(void *memory)
{
    RingDoor *self = (RingDoor *) memory;

    touchModelInit(self);
    self->table = vtRingDoor;
    self->drawTable = vtRingDoorPart;
    hitMeshSetFresh(&self->model);
    objectListInit(&self->objects);
    keysInit(&self->keys);
    return self;
}

/* @implements main:0205C4D8 ds fixedThingMake
   kind 0x36 */
void *fixedThingMake(void *memory)
{
    FixedThing *self = (FixedThing *) memory;

    solidObjectInit(self);
    self->table = modelObjectPartTable;
    self->drawTable = vtTouchObject;
    self->table = vtFixedThing;
    self->drawTable = vtFixedThingPart;
    return self;
}

/* @implements main:0205C504 ds bellMake
   kind 0x52, 0x55 */
void *bellMake(void *memory)
{
    Bell *self = (Bell *) memory;

    solidObjectInit(self);
    self->table = vtBell;
    self->drawTable = vtBellPart;
    ballInit(&self->ball);
    return self;
}

/* @implements main:0205C554 ds ornamentMake
   kind 0x2, 0x54 */
void *ornamentMake(void *memory)
{
    Ornament *self = (Ornament *) memory;

    solidObjectInit(self);
    self->table = modelObjectPartTable;
    self->drawTable = vtTouchObject;
    self->table = vtOrnament;
    self->drawTable = vtOrnamentPart;
    ballInit(&self->ball);
    return self;
}

/* @implements main:0205C5B0 ds trophyDoorMake
   kind 0xE7 */
void *trophyDoorMake(void *memory)
{
    TrophyDoor *self = (TrophyDoor *) memory;

    touchObjectInit(self);
    self->table = vtTrophyDoor;
    self->drawTable = vtTrophyDoorPart;
    ballInit(&self->ball);
    keysInit(&self->keys);
    return self;
}

/* @implements main:0205C620 ds tajMake
   kind 0x73 */
void *tajMake(void *memory)
{
    Taj *self = (Taj *) memory;

    touchModelInit(self);
    self->table = vtTaj;
    self->drawTable = vtTajPart;
    objectListInit(&self->objects);
    keysInit(&self->keys);
    ballInit(&self->ball);
    splineInit(&self->body);
    return self;
}

/* @implements main:0205C69C ds windmillMake
   kind 0x2B */
void *windmillMake(void *memory)
{
    Windmill *self = (Windmill *) memory;

    solidObjectInit(self);
    self->table = modelObjectPartTable;
    self->drawTable = vtTouchObject;
    self->table = vtWindmill;
    self->drawTable = vtWindmillPart;
    hitMeshSetFresh(&self->model);
    return self;
}

/* @implements main:0205C6D4 ds fountainMake
   kind 0x3A */
void *fountainMake(void *memory)
{
    Fountain *self = (Fountain *) memory;

    particlesInit(self);
    self->table = vtFountain;
    self->drawTable = vtFountainPart;
    return self;
}

/* @implements main:0205C6F0 ds sparksMake
   kind 0x38 */
void *sparksMake(void *memory)
{
    Sparks *self = (Sparks *) memory;

    particlesInit(self);
    self->table = vtSparks;
    self->drawTable = vtSparksPart;
    return self;
}

/* @implements main:0205C70C ds treeNutsMake
   kind 0x3E */
void *treeNutsMake(void *memory)
{
    TreeNuts *self = (TreeNuts *) memory;

    particlesInit(self);
    self->table = vtTreeFall;
    self->drawTable = vtTreeNutsPart2;
    self->table = vtTreeNuts;
    self->drawTable = vtTreeNutsPart;
    return self;
}

/* @implements main:0205C738 ds treeLeavesMake
   kind 0x3B */
void *treeLeavesMake(void *memory)
{
    TreeLeaves *self = (TreeLeaves *) memory;

    particlesInit(self);
    self->table = vtTreeFall;
    self->drawTable = vtTreeNutsPart2;
    self->table = vtTreeLeaves;
    self->drawTable = vtTreeLeavesPart;
    return self;
}

/* @implements main:0205C764 ds treeSnowMake
   kind 0x3C */
void *treeSnowMake(void *memory)
{
    TreeSnow *self = (TreeSnow *) memory;

    particlesInit(self);
    self->table = vtTreeFall;
    self->drawTable = vtTreeNutsPart2;
    self->table = vtTreeSnow;
    self->drawTable = vtTreeSnowPart;
    return self;
}

/* @implements main:0205C790 ds treeNothingMake
   kind 0x3D */
void *treeNothingMake(void *memory)
{
    TreeNothing *self = (TreeNothing *) memory;

    particlesInit(self);
    self->table = vtTreeFall;
    self->drawTable = vtTreeNutsPart2;
    self->table = vtTreeNothing;
    self->drawTable = vtTreeNothingPart;
    return self;
}

/* @implements main:0205C7BC ds flyerMake
   kind 0x9E */
void *flyerMake(void *memory)
{
    Flyer *self = (Flyer *) memory;

    solidObjectInit(self);
    self->table = vtFlyer;
    self->drawTable = vtFlyerPart;
    splineInit(&self->body);
    ballInit(&self->ball);
    return self;
}

/* @implements main:0205C810 ds beastMake
   kind 0x9D */
void *beastMake(void *memory)
{
    Beast *self = (Beast *) memory;
    Ball *part;

    solidObjectInit(self);
    self->table = vtBeast;
    self->drawTable = vtBeastPart;
    splineInit(&self->body);
    part = self->parts;
    do {
        ballPartInit(part);
    } while (++part < self->parts + 4);
    ballInit(&self->ball);
    ballInit(&self->ball2);
    return self;
}

/* @implements main:0205C8A4 ds passerMake
   kind 0x51 */
void *passerMake(void *memory)
{
    Passer *self = (Passer *) memory;

    solidObjectInit(self);
    self->table = modelObjectPartTable;
    self->drawTable = vtTouchObject;
    self->table = vtPasser;
    self->drawTable = vtPasserPart;
    return self;
}

/* @implements main:0205C8D0 ds snowballMake
   kind 0xA7, 0xB2 */
void *snowballMake(void *memory)
{
    Snowball *self = (Snowball *) memory;

    solidObjectInit(self);
    self->table = vtSnowball;
    self->drawTable = vtSnowballPart;
    splineInit(&self->body);
    ballInit(&self->ball);
    return self;
}

/* @implements main:0205C924 ds snowBurstMake
   kind 0x41 */
void *snowBurstMake(void *memory)
{
    SnowBurst *self = (SnowBurst *) memory;

    particlesInit(self);
    self->table = vtSnowBurst;
    self->drawTable = vtSnowBurstPart;
    return self;
}

/* @implements main:0205C940 ds pathFlapperMake
   kind 0xBB */
void *pathFlapperMake(void *memory)
{
    PathFlapper *self = (PathFlapper *) memory;

    spriteObjectInit(self);
    self->table = vtPathFlapper;
    self->drawTable = vtPathFlapperPart;
    splineInit(&self->body);
    return self;
}

/* @implements main:0205C964 ds whaleMake
   kind 0xA0 */
void *whaleMake(void *memory)
{
    Whale *self = (Whale *) memory;

    solidObjectInit(self);
    self->table = modelObjectPartTable;
    self->drawTable = vtTouchObject;
    self->table = vtWhale;
    self->drawTable = vtWhalePart;
    hitMeshSetFresh(&self->model);
    return self;
}

/* @implements main:0205C99C ds swimmingWhaleMake
   kind 0x9F */
void *swimmingWhaleMake(void *memory)
{
    SwimmingWhale *self = (SwimmingWhale *) memory;

    solidObjectInit(self);
    self->table = modelObjectPartTable;
    self->drawTable = vtTouchObject;
    self->table = vtSwimmingWhale;
    self->drawTable = vtSwimmingWhalePart;
    splineInit(&self->body);
    return self;
}

/* @implements main:0205C9D4 ds butterflyFieldMake
   kind 0xB8 */
void *butterflyFieldMake(void *memory)
{
    ButterflyField *self = (ButterflyField *) memory;

    objectInit(self);
    self->table = vtButterflyField;
    return self;
}

/* @implements main:0205C9E8 ds butterflyMake
   kind 0xBA */
void *butterflyMake(void *memory)
{
    Butterfly *self = (Butterfly *) memory;

    solidObjectInit(self);
    self->table = vtButterfly;
    self->drawTable = vtButterflyPart;
    return self;
}

/* @implements main:0205CA04 ds rollerMake
   kind 0xA6 */
void *rollerMake(void *memory)
{
    Roller *self = (Roller *) memory;

    solidObjectInit(self);
    self->table = vtRoller;
    self->drawTable = vtRollerPart;
    splineInit(&self->body);
    ballInit(&self->ball);
    return self;
}

/* @implements main:0205CA58 ds turntableMake
   kind 0xD8 */
void *turntableMake(void *memory)
{
    Turntable *self = (Turntable *) memory;

    solidObjectInit(self);
    self->table = modelObjectPartTable;
    self->drawTable = vtTouchObject;
    self->table = vtTurntable;
    self->drawTable = vtTurntablePart;
    hitMeshSetFresh(&self->model);
    return self;
}

/* @implements main:0205CA90 ds spaceshipMake
   kind 0x57 */
void *spaceshipMake(void *memory)
{
    Spaceship *self = (Spaceship *) memory;

    solidObjectInit(self);
    self->table = vtSpaceship;
    self->drawTable = vtSpaceshipPart;
    splineInit(&self->body);
    ballInit(&self->ball);
    return self;
}

/* @implements main:0205CAE4 ds cannonMake
   kind 0x45 */
void *cannonMake(void *memory)
{
    Cannon *self = (Cannon *) memory;

    objectInit(self);
    self->table = vtCannon;
    return self;
}

/* @implements main:0205CAF8 ds soundPlaceMake
   kind 0x59 */
void *soundPlaceMake(void *memory)
{
    SoundPlace *self = (SoundPlace *) memory;

    objectInit(self);
    self->table = vtSoundPlace;
    return self;
}

/* @implements main:0205CB0C ds tajTokenMake
   kind 0xA5 */
void *tajTokenMake(void *memory)
{
    TajToken *self = (TajToken *) memory;

    spriteObjectInit(self);
    self->table = vtTajToken;
    self->drawTable = vtTajTokenPart;
    return self;
}

/* @implements main:0205CB28 ds hubStatueMake
   kind 0xD5 */
void *hubStatueMake(void *memory)
{
    HubStatue *self = (HubStatue *) memory;

    solidObjectInit(self);
    self->table = modelObjectPartTable;
    self->drawTable = vtTouchObject;
    self->table = vtHubStatue;
    self->drawTable = vtHubStatuePart;
    hitMeshSetFresh(&self->model);
    return self;
}

/* @implements main:0205CB60 ds tajLampMake
   kind 0xB4 */
void *tajLampMake(void *memory)
{
    TajLamp *self = (TajLamp *) memory;

    touchModelInit(self);
    self->table = vtTajLamp;
    self->drawTable = vtTajLampPart;
    objectListInit(&self->objects);
    keysInit(&self->keys);
    return self;
}

/* @implements main:0205CBA4 ds hubCannonMake
   kind 0xAD */
void *hubCannonMake(void *memory)
{
    HubCannon *self = (HubCannon *) memory;

    touchModelInit(self);
    self->table = vtHubCannon;
    self->drawTable = vtHubCannonPart;
    objectListInit(&self->objects);
    keysInit(&self->keys);
    cylinderInit(&self->cylinder);
    return self;
}

/* @implements main:0205CC18 ds cannonTargetMake
   kind 0x48 to 0x4A */
void *cannonTargetMake(void *memory)
{
    CannonTarget *self = (CannonTarget *) memory;

    solidObjectInit(self);
    self->table = modelObjectPartTable;
    self->drawTable = vtTouchObject;
    self->table = vtCannonTarget;
    self->drawTable = vtCannonTargetPart;
    hitMeshSetFresh(&self->model);
    objectListInit(&self->objects);
    ballInit(&self->ball);
    return self;
}

/* @implements main:0205CC88 ds ballPuzzleMake
   kind 0xBF */
void *ballPuzzleMake(void *memory)
{
    BallPuzzle *self = (BallPuzzle *) memory;

    touchModelInit(self);
    self->table = vtBallPuzzle;
    self->drawTable = vtBallPuzzlePart;
    objectListInit(&self->objects);
    keysInit(&self->keys);
    splineInit(&self->body);
    cylinderInit(&self->cylinder);
    return self;
}

/* @implements main:0205CD04 ds puzzlePrizeMake
   kind 0x109 */
void *puzzlePrizeMake(void *memory)
{
    PuzzlePrize *self = (PuzzlePrize *) memory;

    spriteObjectInit(self);
    self->table = vtPuzzlePrize;
    self->drawTable = vtPuzzlePrizePart;
    return self;
}

/* @implements main:0205CD20 ds tajRacerMake
   kind 0x5E */
void *tajRacerMake(void *memory)
{
    TajRacer *self = (TajRacer *) memory;

    solidObjectInit(self);
    self->table = vtTajRacer;
    self->drawTable = vtTajRacerPart;
    splineInit(&self->body);
    ballInit(&self->ball);
    routeFinderInit(&self->route);
    return self;
}

/* @implements main:0205CD7C ds explosionMake
   kind 0x5C */
void *explosionMake(void *memory)
{
    Explosion *self = (Explosion *) memory;

    solidObjectInit(self);
    self->table = vtExplosion;
    self->drawTable = vtExplosionPart;
    return self;
}

/* @implements main:0205CD98 ds crossLineMake
   kind 0x5D */
void *crossLineMake(void *memory)
{
    CrossLine *self = (CrossLine *) memory;

    objectInit(self);
    self->table = vtCrossLine;
    return self;
}

/* @implements main:0205CDAC ds looseBalloonMake
   kind 0x60 */
void *looseBalloonMake(void *memory)
{
    LooseBalloon *self = (LooseBalloon *) memory;

    spriteObjectInit(self);
    self->table = vtLooseBalloon;
    self->drawTable = vtLooseBalloonPart;
    return self;
}

/* @implements main:0205CDC8 ds scratchCardMake
   kind 0x61 */
void *scratchCardMake(void *memory)
{
    ScratchCard *self = (ScratchCard *) memory;

    solidObjectInit(self);
    self->table = vtScratchCard;
    self->drawTable = vtScratchCardPart;
    ballInit(&self->ball);
    keysInit(&self->keys);
    spriteListInit(&self->sprites);
    __cxa_vec_ctor(self->canvases, 3, sizeof(Canvas), (NitroCtor) canvasInit, (NitroDtor) canvasDestroy);
    objectListInit(&self->objects);
    return self;
}

/* @implements main:0205CE70 ds lampSparkMake
   kind 0x42 */
void *lampSparkMake(void *memory)
{
    LampSpark *self = (LampSpark *) memory;

    particlesInit(self);
    self->table = vtLampSpark;
    self->drawTable = vtLampSparkPart;
    return self;
}

/* @implements main:0205CE8C ds frogMake
   kind 0xBC */
void *frogMake(void *memory)
{
    Frog *self = (Frog *) memory;

    touchModelInit(self);
    self->table = vtFrog;
    self->drawTable = vtFrogPart;
    ballInit(&self->ball);
    frogTrailInit(&self->trail);
    return self;
}

/* @implements main:0205CEE0 ds ttMake
   kind 0xE0 */
void *ttMake(void *memory)
{
    Tt *self = (Tt *) memory;

    touchModelInit(self);
    self->table = vtTt;
    self->drawTable = vtTtPart;
    objectListInit(&self->objects);
    boxMakerInit(&self->maker, 0, -2);
    keysInit(&self->keys);
    ballInit(&self->ball);
    splineInit(&self->body);
    return self;
}

/* @implements main:0205CF88 ds smokeColumnMake
   kind 0x5A */
void *smokeColumnMake(void *memory)
{
    SmokeColumn *self = (SmokeColumn *) memory;

    particlesInit(self);
    self->table = vtSmokeColumn;
    self->drawTable = vtSmokeColumnPart;
    return self;
}

/* @implements main:0205CFA4 ds drawPuzzleMake
   kind 0x5F */
void *drawPuzzleMake(void *memory)
{
    DrawPuzzle *self = (DrawPuzzle *) memory;

    touchObjectInit(self);
    self->table = vtDrawPuzzle;
    self->drawTable = vtDrawPuzzlePart;
    objectListInit(&self->objects);
    keysInit(&self->keys);
    spriteListInit(&self->sprites);
    return self;
}

/* @implements main:0205CFF4 ds baseSignMake
   kind 0xD9 */
void *baseSignMake(void *memory)
{
    BaseSign *self = (BaseSign *) memory;

    solidObjectInit(self);
    self->table = modelObjectPartTable;
    self->drawTable = vtTouchObject;
    self->table = vtBaseSign;
    self->drawTable = vtBaseSignPart;
    hitMeshSetFresh(&self->model);
    return self;
}

/* @implements main:0205D02C ds arenaEggMake
   kind 0x74 */
void *arenaEggMake(void *memory)
{
    ArenaEgg *self = (ArenaEgg *) memory;

    spriteObjectInit(self);
    self->table = vtArenaEgg;
    self->drawTable = vtArenaEggPart;
    ballInit(&self->ball);
    return self;
}

/* @implements main:0205D07C ds arenaCoinMake
   kind 0x75 */
void *arenaCoinMake(void *memory)
{
    ArenaCoin *self = (ArenaCoin *) memory;

    spriteObjectInit(self);
    self->partTable = vtArenaCoinPart3;
    self->table = vtArenaCoin;
    self->drawTable = vtArenaCoinPart;
    self->partTable = vtArenaCoinPart2;
    ballInit(&self->ball);
    return self;
}

/* @implements main:0205D0E4 ds lifeBalloonMake
   kind 0x151 */
void *lifeBalloonMake(void *memory)
{
    LifeBalloon *self = (LifeBalloon *) memory;

    spriteObjectInit(self);
    self->partTable = vtArenaCoinPart3;
    self->table = vtLifeBalloon;
    self->drawTable = vtLifeBalloonPart;
    self->partTable = vtLifeBalloonPart2;
    return self;
}

/* @implements main:0205D118 ds routeMarkMake
   kind 0xC3 */
void *routeMarkMake(void *memory)
{
    RouteMark *self = (RouteMark *) memory;

    spriteObjectInit(self);
    self->table = vtRouteMark;
    self->drawTable = vtRouteMarkPart;
    return self;
}

/* @implements main:0205D134 ds penPlaneMake
   kind 0xFF */
void *penPlaneMake(void *memory)
{
    PenPlane *self = (PenPlane *) memory;

    hoverInit(self);
    self->table = vtPenPlane;
    self->drawTable = vtPenPlanePart;
    self->landNode = 0;
    return self;
}

/* @draft main:0205D158 ds walkerMake
   kind 0xE3 */
void *walkerMake(void *memory)
{
    Walker *self = (Walker *) memory;
    Ball *part;

    bossInit(self);
    self->table = vtWalker;
    self->drawTable = vtWalkerPart;
    part = self->parts;
    do {
        ballPartInit(part);
    } while (++part < self->parts + 2);
    ballInit(&self->ball);
    ballInit(&self->ball2);
    return self;
}

/* @implements main:0205D1E4 ds bubblerMake
   kind 0xE4 */
void *bubblerMake(void *memory)
{
    Bubbler *self = (Bubbler *) memory;

    bossInit(self);
    self->table = vtBubbler;
    self->drawTable = vtBubblerPart;
    ballInit(&self->ball);
    ballInit(&self->ball2);
    return self;
}

/* @implements main:0205D250 ds smokeyMake
   kind 0xE5 */
void *smokeyMake(void *memory)
{
    Smokey *self = (Smokey *) memory;

    bossInit(self);
    self->table = vtSmokey;
    self->drawTable = vtSmokeyPart;
    ballInit(&self->ball);
    return self;
}

/* @implements main:0205D29C ds wallyMake
   kind 0xE2 */
void *wallyMake(void *memory)
{
    Wally *self = (Wally *) memory;

    bossInit(self);
    self->table = vtWally;
    self->drawTable = vtWallyPart;
    ballInit(&self->ball);
    return self;
}

/* @implements main:0205D2E8 ds wizpigMake
   kind 0xDE */
void *wizpigMake(void *memory)
{
    Wizpig *self = (Wizpig *) memory;

    bossInit(self);
    self->table = vtWizpig;
    self->drawTable = vtWizpigPart;
    ballInit(&self->ball);
    return self;
}

/* @implements main:0205D334 ds wizpig2Make
   kind 0xDF */
void *wizpig2Make(void *memory)
{
    Wizpig2 *self = (Wizpig2 *) memory;

    bossInit(self);
    self->table = vtWizpig2;
    self->drawTable = vtWizpig2Part;
    ballInit(&self->ball);
    ballInit(&self->ball2);
    return self;
}

/* @implements main:0205D3A0 ds penControlMake
   kind 0x152, 0x153 */
void *penControlMake(void *memory)
{
    PenControl *self = (PenControl *) memory;

    objectInit(self);
    self->table = vtNoControl;
    self->stopped = 0;
    self->table = vtPenControl;
    spriteListInit(&self->sprites);
    spriteListInit(&self->sprites2);
    return self;
}

/* @implements main:0205D3D4 ds noControlMake
   kind 0x154 */
void *noControlMake(void *memory)
{
    NoControl *self = (NoControl *) memory;

    objectInit(self);
    self->table = vtNoControl;
    self->stopped = 0;
    self->table = vtNoControlPart;
    return self;
}

/* @implements main:0205D3F8 ds wheelControlMake
   kind 0x155 */
void *wheelControlMake(void *memory)
{
    WheelControl *self = (WheelControl *) memory;

    objectInit(self);
    self->table = vtNoControl;
    self->stopped = 0;
    self->table = vtWheelControl;
    spriteListInit(&self->sprites);
    bgSetInit(&self->view);
    return self;
}

/* @implements main:0205D42C ds bossMineMake
   kind 0x156, 0x157 */
void *bossMineMake(void *memory)
{
    BossMine *self = (BossMine *) memory;

    spriteObjectInit(self);
    self->partTable = vtPickupPart;
    ballInit(&self->ball);
    self->table = vtPickup;
    self->drawTable = vtPickupPart2;
    self->partTable = vtPickupPart3;
    self->table = vtBossMine;
    self->drawTable = vtBossMinePart;
    self->partTable = vtBossMinePart2;
    return self;
}

/* @implements main:0205D4B0 ds tapSnowballMake
   kind 0xB2 */
void *tapSnowballMake(void *memory)
{
    TapSnowball *self = (TapSnowball *) memory;

    touchModelInit(self);
    self->table = vtTapSnowball;
    self->drawTable = vtTapSnowballPart;
    splineInit(&self->body);
    ballInit(&self->ball);
    return self;
}

/* @implements main:0205D504 ds bossFireMake
   kind 0x158 */
void *bossFireMake(void *memory)
{
    BossFire *self = (BossFire *) memory;

    spriteObjectInit(self);
    self->table = vtBossFire;
    self->drawTable = vtBossFirePart;
    ballInit(&self->ball);
    return self;
}

/* @implements main:0205D550 ds shockSmokeMake
   kind 0x159 */
void *shockSmokeMake(void *memory)
{
    ShockSmoke *self = (ShockSmoke *) memory;

    particlesInit(self);
    self->table = vtShockSmoke;
    self->drawTable = vtShockSmokePart;
    return self;
}

/* @implements main:0205D56C ds bossBubbleMake
   kind 0x15A */
void *bossBubbleMake(void *memory)
{
    BossBubble *self = (BossBubble *) memory;

    trapInit(self);
    self->table = vtBossBubble;
    self->drawTable = vtBossBubblePart;
    self->partTable = vtBossBubblePart2;
    return self;
}

/* @implements main:0205D594 ds shockGateMake
   kind 0xE6 */
void *shockGateMake(void *memory)
{
    ShockGate *self = (ShockGate *) memory;

    solidObjectInit(self);
    self->table = modelObjectPartTable;
    self->drawTable = vtTouchObject;
    self->table = vtShockGate;
    self->drawTable = vtShockGatePart;
    hitMeshSetFresh(&self->model);
    return self;
}

/* @implements main:0205D5CC ds shockBoxMake
   kind 0xDB */
void *shockBoxMake(void *memory)
{
    ShockBox *self = (ShockBox *) memory;

    solidObjectInit(self);
    self->table = modelObjectPartTable;
    self->drawTable = vtTouchObject;
    self->table = vtShockBox;
    self->drawTable = vtShockBoxPart;
    cylinderInit(&self->cylinder);
    return self;
}

/* @implements main:0205D628 ds bossBreathMake
   kind 0x15B */
void *bossBreathMake(void *memory)
{
    BossBreath *self = (BossBreath *) memory;

    particlesInit(self);
    self->table = vtBossBreath;
    self->drawTable = vtBossBreathPart;
    return self;
}

/* @implements main:0205D644 ds sparkMake
   kind 0x15C */
void *sparkMake(void *memory)
{
    Spark *self = (Spark *) memory;

    solidObjectInit(self);
    self->table = vtSpark;
    self->drawTable = vtSparkPart;
    return self;
}

/* @implements main:0205D660 ds grassMake
   kind 0xB3 */
void *grassMake(void *memory)
{
    Grass *self = (Grass *) memory;

    solidObjectInit(self);
    self->table = vtGrass;
    self->drawTable = vtGrassPart;
    return self;
}

/* @implements main:0205D67C ds bubblePopMake
   kind 0x11C */
void *bubblePopMake(void *memory)
{
    BubblePop *self = (BubblePop *) memory;

    particlesInit(self);
    self->table = vtSparks;
    self->drawTable = vtSparksPart;
    self->table = vtBubblePop;
    self->drawTable = vtBubblePopPart;
    return self;
}

/* @implements main:0205D6A8 ds smokeRingMake
   kind 0x11E */
void *smokeRingMake(void *memory)
{
    SmokeRing *self = (SmokeRing *) memory;

    particlesInit(self);
    self->table = vtSmokeRing;
    self->drawTable = vtSmokeRingPart;
    return self;
}

}
