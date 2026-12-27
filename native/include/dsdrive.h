/* dsdrive.h: how the racers drive that only the Nintendo DS cartridge has: as they do there. The files of
 * src/racing/ds are that game's own code (../src/ds) with this game's names, and work out the same numbers
 * bit for bit: whole numbers of 32 bits, with 12 of them behind the point. A unit of this game is 64 there.
 * An angle's full turn is 1 << 20. That game counts 30 frames in a second. */
#ifndef DSDRIVE_H
#define DSDRIVE_H
#include "game.h"

typedef s32 fx32;
typedef s16 fx16;
#define FX_ONE 0x1000
#define FX_MOST 0x7FFFFFFF
#define DS_ANGLE_FULL 0x100000
#define DS_ANGLE_HALF 0x80000
#define DS_ANGLE_MASK 0xFFFFF
#define DS_NO_WATER ((fx32) 0x90000000)

/* a product, rounded, and one that is not */
static inline fx32 dsMul(fx32 a, fx32 b) { return (fx32) (((s64) a * b + 0x800) >> 12); }
static inline fx32 dsMulDown(fx32 a, fx32 b) { return (fx32) (((s64) a * b) >> 12); }
/* one of 32 bits: what does not fit is lost */
static inline fx32 dsMulShort(fx32 a, fx32 b) { return a * b >> 12; }
static inline s32 dsAbs(s32 x) { return x < 0 ? -x : x; }

typedef struct DsVec {
    fx32 x, y, z;
} DsVec;
typedef struct DsVec16 {
    fx16 x, y, z;
} DsVec16;
typedef struct DsMtx {
    fx32 m[3][3];
} DsMtx;

static inline void dsVecSet(DsVec *v, fx32 x, fx32 y, fx32 z) {
    v->x = x;
    v->y = y;
    v->z = z;
}

typedef struct DsRandom {
    u64 x, mul, add;
} DsRandom;

/* ---- the ground: what the lines and balls of that game are tried against ---- */

#define DS_SURFACE_SOFT 0x8             /* it is not seen: no blow and no sparks */
#define DS_SURFACE_CEILING 0x4          /* what can be over a racer */
#define DS_SURFACE_DRIVE 0x400          /* wheels stand on it */
#define DS_SURFACE_WATER 0x20000

/* the kinds of ground, in the flags that go with a texture */
#define DS_GROUND_ROAD 0x800
#define DS_GROUND_GRASS 0x1000
#define DS_GROUND_SAND 0x2000
#define DS_GROUND_SNOW 0x4000
#define DS_GROUND_KINDS 0xF800

typedef struct DsTriangle {
    s16 texture;                        /* its number doubled, -1 none; bit 0: corners 0 and 2 change places */
    DsVec16 normal;
    u16 corners[3];
    u16 axis;                           /* along which the normal is longest */
} DsTriangle;

typedef struct DsGroup {
    s32 first;
    s32 count;
    u32 flags;
    u32 cells;                          /* which parts of the area it touches */
} DsGroup;

typedef struct DsArea {
    u32 flags;                          /* of all its groups */
    s32 groupCount;
    const DsGroup *groups;
    const DsTriangle *triangles;
    const u32 *cells;                   /* for each triangle */
    const DsVec16 *corners;
    DsVec origin;
    DsVec min, size;                    /* the box round it */
    DsVec gridMin, gridSize;            /* the same from its origin, cut into cells */
} DsArea;

/* a box a racer in the air may not rise out of: its kind of place is 0xB7 there */
typedef struct DsLid {
    DsVec middle, size;
} DsLid;

/* a patch of water that rises and falls, a rectangle seen from above */
typedef struct DsPatch {
    s32 area;
    s32 width, depth;                   /* points */
    s32 x1, z1, x2, z2;                 /* 64 to a unit */
    s32 top;                            /* where it is level, in the heights' unit */
} DsPatch;

/* and all of a track's: they share one field of heights, which is stepped 30 times in a second */
#define DS_WATER_SIDE 8                 /* points along the field at the most, */
#define DS_WATER_POINTS 35              /* along a patch, */
#define DS_WATER_PATCHES 32
#define DS_WATER_PICTURES 32
typedef struct DsWater {
    fx32 time, speed, damping;          /* of a step */
    fx32 height;                        /* what its heights are multiplied by */
    s32 width, depth;                   /* points of the field */
    s32 pictures, pictureCount;         /* the first one's number in PACK_TEXTURE_2D */
    s32 pictureSide, pictureTime;       /* texels; frames for each, less one */
    s32 patchCount;
    const DsPatch *patches;
} DsWater;

/* the pack's PACK_DS_GROUND n: of the level model n: a track of that cartridge as it is there, another level made
 * into the same from this cartridge's shape */
typedef struct DsGround {
    const DsArea *areas;
    s32 areaCount;
    const u16 *textureFlags;
    const s8 *surfaces;                 /* the same as this game names them: LevelTexture.surface */
    s32 textureCount;
    const s16 *tree;                    /* the areas by place; NULL: they are looked through one by one */
    s32 treeLength;
    fx32 lowest;
    const DsLid *lids;                  /* none in a level of this cartridge, which has a greatest height */
    s32 lidCount;
    const DsWater *water;               /* what of it rises and falls; NULL: none */
    const DsVec *flight;                /* what bends the camera's way to the start, */
    s32 flightCount;                    /* 0: it has none */
} DsGround;

typedef struct DsRay {
    DsVec from, to, way;
} DsRay;
typedef struct DsBall {
    DsVec from, to, way;
    fx32 radius;
} DsBall;
typedef struct DsBox {
    DsVec min, max;
} DsBox;

typedef struct DsHit {
    const DsTriangle *triangle;
    const DsArea *area;
    DsVec16 normal;
    DsVec line[2];
    s64 when;                           /* the part of the line before the hit, 32 bits behind the point */
    u32 flags;
    u32 cells;
} DsHit;

typedef s32 (*DsSurfaceTest)(u32 flags);

#define DS_HITS 5
typedef struct DsHits {                 /* by the order of time */
    DsSurfaceTest wanted;
    s32 max, count;
    s64 nearest;
    DsHit hit[DS_HITS];
} DsHits;

/* a thing that moves and can be hit: its faces in its own space, and the way between that and the world */
typedef struct DsMove {
    f32 m[4][3];
} DsMove;
typedef struct DsSolid {
    DsArea area;
    s32 count;
    const u32 *flags;                   /* of each triangle */
    DsMove in, inBefore, out;           /* world to thing, now and the tick before; thing to world */
    fx32 shrink;
    struct Object *thing;
    s32 isHit;                          /* in this step; the way of the face that was */
    DsVec hitNormal;
    DsBox box;                          /* round it at both places */
} DsSolid;
extern DsSolid gDsSolids[];
extern s32 gDsSolidCount;

/* ---- the drivers and what they drive ---- */

typedef struct DsStats {
    fx32 weight;
    fx32 steerSlow, steerFast;          /* the car's */
    u16 steerRate, power, topSpeed, driftSpeed;
    s32 planeTopSpeed, planeSteer, planeTurnRate, planeLowerSpeed;
    s32 hoverTopSpeed, hoverTurnStep, hoverTurnMost, hoverPower;
} DsStats;

typedef struct DsBoost {
    s32 flame, time, idleUse, use;
    fx32 speed, idleSpeed, part;
} DsBoost;

typedef struct DsSurfaceKind {
    s32 number, low, high, red, green, blue;
} DsSurfaceKind;

#define DS_BOOST_KINDS 14
enum {
    DS_BOOST_ZIPPER = 1, DS_BOOST_ZIPPER_IDLE, DS_BOOST_BALLOON, DS_BOOST_BALLOON_2, DS_BOOST_BALLOON_3,
    DS_BOOST_START = 11, DS_BOOST_START_PERFECT
};
#define DS_SQUASH_DOWN 5
#define DS_SQUASH_BACK 10
#define DS_VEHICLES 3

/* the pack's PACK_DS_DRIVE 0: the tables of that cartridge's program, and where its vehicles' wheels are */
typedef struct DsTables {
    s16 sines[0x1000][2];               /* sine and cosine */
    s16 angles[0x81];                   /* of a direction, by its slope */
    DsStats stats[14];                  /* of each racer, in the order of racers.h */
    DsStats bossStats;                  /* what all drive with against a boss */
    DsStats machineStats;               /* and the computer's cars */
    DsBoost boosts[DS_BOOST_KINDS];
    DsSurfaceKind surfaces[5];          /* of the ground: none, road, grass, sand, snow */
    s32 squashDown[DS_SQUASH_DOWN];
    s32 squashBackHeights[DS_SQUASH_BACK];
    s32 squashBackWidths[DS_SQUASH_BACK];
    DsVec wheels[DS_VEHICLES][4];
} DsTables;

extern const DsTables *gDsTables;       /* NULL: the game was made without that cartridge */
extern const DsGround *gDsGround;
extern fx32 gDsCeiling;                 /* where the ground has no lids */
extern s32 gDsBlock;                    /* the block of the level the racer is in */

enum { DS_CAR, DS_HOVER, DS_PLANE };
#define ROLL_GREATEST 0x3CCC0           /* of a plane */
/* How the N64 game's racers follow the stick, the part of the way in a frame: the steering (racerFollowStick, hoverUpdate,
 * planeUpdate), a plane's stick up and down, and how it leans, turns and dips after them */
#define FOLLOW_SIDE 0x400
#define FOLLOW_DOWN 0x200
#define FOLLOW_LEAN 0x200
enum { DS_PLAYER = 1, DS_COMPUTER };

#define DS_WHEELS 4
#define DS_NO_TEXTURE -1
#define DS_KEPT_HITS 8

/* what can hit it */
enum { DS_HIT_SPIN = 1, DS_HIT_SPIN_LONG, DS_HIT_ROLL, DS_HIT_SQUASH, DS_HIT_BUBBLE };

typedef struct DsButtons {
    u8 accel, brake, drift;
    u8 left, right, noseDown, noseUp;
    u8 brakePressed;                    /* in this frame */
    fx32 steers, dives;                 /* the stick, each -1 to 1: to the right, and the nose down */
} DsButtons;

/* a racer as that game keeps it, but for its picture and its sounds */
typedef struct DsRacer {
    s32 vehicle;
    s32 isComputer;                     /* it is one of the computer's racers */
    s32 driver;                         /* who holds the wheel: DS_PLAYER or DS_COMPUTER, also for a player who is done */
    s32 control;                        /* 1 at the start, 3 in the race */
    s32 inBossRace;
    const DsStats *stats;
    const DsStats *machineStats;
    DsVec pos;
    DsVec rot;
    DsVec scale;
    s32 squashTime;                     /* -1 not squashed */
    u8 inChute;                         /* carried along a pipe or a slide */
    u8 noFriction;
    u8 straight;
    u8 moved;
    u8 still;
    u8 spinning;
    u8 notDrifting;
    u8 hopping;                         /* from a hop until it stands again */
    fx32 spin;                          /* added to the heading when drawn */
    fx32 slip;                          /* the pull of a slipstream */
    s32 slipWait;
    s32 slipRacer;                      /* in whose slipstream it is, -1 none */
    fx32 sideSpeed, forwardSpeed, speed;
    DsVec velocity;                     /* 16 to one of a place, in a frame */
    fx32 heading, pitch, roll;
    DsButtons buttons;
    fx32 turnedBy;                      /* how far it is thrown round */
    DsRandom random;
    DsRandom common;                    /* that game's own, which all there draw from */
    fx32 steerAngle;
    s32 spinTime;
    fx32 topSpeedBonus, powerBonus;
    fx32 weight;                        /* what it pushes others with */
    fx32 turnLeft, pitchLeft;           /* what a blow has left of turning it */
    s8 wheelsOnGround, wheelsOnWater;
    u8 groundWheels, lastGroundWheels;  /* a bit for each wheel */
    u8 waterWheels, lastWaterWheels;
    u32 surface;                        /* the flags of all the wheels stand on */
    u32 surfaceBelow;
    DsVec forward, up;
    DsVec lastPos;                      /* of the ball in its middle */
    DsVec lastPos2;
    fx32 wheelFall[DS_WHEELS];
    DsVec wheelAt[DS_WHEELS];           /* on the racer */
    DsVec16 wheelNormal[DS_WHEELS];     /* of the ground there */
    fx32 wheelWater[DS_WHEELS];         /* the height of the water there */
    s32 wheelTexture[DS_WHEELS];        /* the number of the ground's texture there, or DS_NO_TEXTURE */
    DsVec wheelPlace[DS_WHEELS];        /* in the world */
    u8 wheelHitCount[DS_KEPT_HITS];
    DsHit wheelHits[DS_KEPT_HITS];
    DsVec wheelMiddle;
    fx32 shakeHeading, shakePitch, shakeRoll;
    s32 boostKind;                      /* DS_BOOST_ */
    s32 boost;                          /* what is left of it, 0 none */
    s32 boostAside;                     /* does not point the way the boost goes yet */
    DsVec boostWay;                     /* the angles it sets */
    fx32 boostSpeed;
    s32 slowTotal, slowTime;
    s32 hit;                            /* DS_HIT_, what hit it since the last frame, 0 nothing */
    u8 zipped;                          /* it is on a zipper */
    s32 hurtWait;                       /* frames until something can hit it again */
    fx32 spinFall;
    fx32 thrown;                        /* 0 to 1 thrown aside, to 2 coming back */
    fx32 thrownBy, thrownRate;
    s32 bubbleTime;                     /* caught in a bubble */
    fx32 bubbleTop;
    u8 bubbleLifts;
    /* what happened in a frame, for who asks for it */
    u8 touchesWall;
    u8 looksAway;                       /* the driver does something else than steer */
    fx32 blow;                          /* the speed of a hard blow against a wall, */
    DsVec blowNormal;
    fx32 rubs;                          /* or along one */
    DsVec rubNormal;
    /* the car's */
    s32 driftDir;                       /* -1, 0, 1 */
    fx32 bumpAngle;
    fx32 leanSteer, leanBump;
    s32 driftTime;
    fx32 frontWheelTurn;
    fx32 driftLean;
    fx32 topSpeed, power;               /* the hovercraft's too, and the plane's */
    fx32 steerSlow, steerFast;
    s16 airTime;
    s16 reversing;
    /* the hovercraft's */
    fx32 turnSpeed, rudder, fanTurn;
    fx32 flatSpeed;
    s16 hopTime;
    u8 hitWall, hopReleased;
    fx32 waterPower, turnMost;
    /* the plane's */
    s32 engineOff;                      /* frames without engine after a hard crash */
    fx32 stickSide, stickDown;          /* the stick as the plane follows it */
    fx32 push;                          /* the speed the engine gives */
    fx32 turn;
    fx32 bobPhase, bobSize, bobSizeTo, bobRate;
    fx32 swayPhase, swaySize, swaySizeTo, swayRate, sway;
    fx32 spinShare, spinAngle;
    fx32 travel;
    fx32 boostTop;
    fx32 pitchFrom, pitchTo, pitchShare;
    fx32 rollPart, hopPitch;
    fx32 height;
    s32 knockTime;
    DsVec nose, lastNose;
    u8 isHopping, isFloating, isUnderCeiling, isBobbing, isSwaying, isSliding, hitBelow;
    fx32 lowerSpeed, turnRate;
    s32 brakeTime;
    s32 frames;
} DsRacer;

typedef struct DsView {                 /* a camera of this game */
    f32 x, y, z;
    s16 yaw, pitch, roll;
} DsView;

/* a racer of this game that drives so (dsdriver.c) */
typedef struct DsPose {
    f32 x, y, z;
    s16 yaw, pitch, roll;
    s16 heading;                        /* the yaw without what only the body turns by */
    s16 drawYaw, drawPitch;
    s16 frontWheels, fan;               /* the yaw of a car's front wheels and of a hovercraft's fan */
    f32 steers;                         /* the driver's arms: 0 all the way to the right, 1 to the left */
} DsPose;
typedef struct DsDriver {
    DsRacer self;
    u8 drives;                          /* self is where the racer is */
    u8 heldEarly;                       /* the throttle was down too early before the start */
    u8 pressed;                         /* DS_PRESSED_: since the last frame */
    s8 startBoost;                      /* DS_BOOST_START, for the start, 0 none */
    s8 boostTime;                       /* as it was written to the racer */
    s32 sinceStart;                     /* frames */
    s32 frames;
    DsPose from, to;                    /* before the frame and after it: a tick is half of one */
    f32 x, y, z;                        /* where the racer was put, */
    f32 velX, velY, velZ;               /* and its speed: what is different now came from outside */
} DsDriver;
extern DsDriver gDsDrivers[];
enum { DS_PRESSED_ACCEL = 1, DS_PRESSED_BRAKE = 2 };

/* that game's frame: every second tick of this one's; the picture of a wave or a random size goes by it */
extern u32 gDsFrame;

#endif
