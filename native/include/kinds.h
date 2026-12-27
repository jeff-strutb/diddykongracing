/* kinds.h: what the kinds of object read from the level's map (the entries) and what each keeps
 * for itself (Object.data). A field named by its offset is not explained yet.
 *
 * An entry keeps the cartridge's fields in their order and sizes: its offsets are given, the numbers
 * in brackets are the kinds (Object.behaviorId) it belongs to, and only its halves are turned round
 * when the pack is made. All of them hold bytes and halves alone, so an entry has the same size as on
 * the cartridge; one that is longer in the maps than its type has nothing but zeros behind it.
 * Kinds of the maps whose entry is not here:
 *   (1) RacerEntry, (11) also StartEntry      objectparts.h
 *   (33) LightMapEntry                        light.h
 *   (49) ActorKey                             actor.h
 *   (31, 32, 36, 46, 62, 65, 87, 88, 95, 110) ObjectEntry alone; 31 and 36 have four bytes more that
 *                                             nothing reads
 * All other kinds are made in play, never by a map: 5, 18 and 45 the weapons and the egg, 6, 22, 25
 * and 90 smoke and bursts, 76 and 78 a flying banana and a bolt, 108 and 116 a boss's shots, and what
 * the actors' keys (49) move.
 *
 * What a kind keeps for itself begins as zeros and holds what it needs: pointers are pointers.
 */
#ifndef KINDS_H
#define KINDS_H

#include "game.h"
#include "actor.h"

struct SoundPoint;
struct SoundState;
struct Swell;

/* Object.behaviorId */
#define KIND_RACER 1
#define KIND_SHOT_ONCE 108              /* a boss's shot that flies until its time is up */
#define KIND_SHOT_SEEKING 116           /* one that goes on to the racer it touches */

/* Object.trans.flags */
#define OBJECT_HIDDEN 0x4000

/* ObjectInteraction.flags and type, as objectcollision.c reads them */
#define HIT_PUSHED 0x1
#define HIT_NEAR 0x2                    /* only the distance is wanted */
#define HIT_TOUCHED 0x8
#define HIT_FAR 0x20
#define HIT_BUMPED 0x40
#define HIT_MODELS 0x80
#define HIT_LOOKS_AT_MODELS 0x100
#define HIT_BALL 0
#define HIT_CYLINDER 1
#define HIT_FACES 2
#define HIT_MODEL_BALLS 3
#define HIT_FLAT_BALL 4                 /* a ball whose height is not counted */

/* numbers of objects the kinds make (ObjectEntry.objectId) */
#define OBJECT_SMOKE_RING 12
#define OBJECT_EXPLOSION 44
#define OBJECT_EGG 52
#define OBJECT_TROPHY 128
#define OBJECT_LASER_BOLT 198
#define OBJECT_SHOT_ON_GROUND 298

#define NO_NODE 255

/* How far a thing falls or rises in a tick, whose speed goes down by gravity in each: gravity was
 * taken from the speed first, then the thing moved. In the console's two ticks at once it fell a
 * little farther than in two single ones */
static inline f32 fallWay(f32 speed, f32 gravity, s32 rate) {
    return rate == 1 ? speed - gravity * 0.5f : speed * rate;
}

/* The arc of a thing that is thrown and moves first, then loses speed. In a frame of the console it
 * moved by its speed for two ticks, then the speed became speed * keep - loss. A tick goes throwWay
 * far and makes the speed throwSpeed; two ticks come to the place and the speed the console's frame
 * gave, wherever they begin. throwBack gives the speed that goes a way in a tick: what is left after
 * a wall cut it. */
static inline f32 throwWay(f32 speed, f64 keep, f64 loss, s32 rate) {
    f64 half;

    if (rate != 1) {
        return speed * rate;
    }
    half = 1.0 + sqrt(keep);
    return speed * 2.0 / half + loss / (half * half);
}
static inline f32 throwBack(f32 way, f64 keep, f64 loss, s32 rate) {
    f64 half;

    if (rate != 1) {
        return way / rate;
    }
    half = 1.0 + sqrt(keep);
    return (way - loss / (half * half)) * half * 0.5;
}
static inline f32 throwSpeed(f32 speed, f64 keep, f64 loss, s32 rate) {
    if (rate != 1) {
        return speed * keep - loss;
    }
    return speed * sqrt(keep) - loss / (1.0 + sqrt(keep));
}

/* (2, 57, 82, 93, 99, 100) */
typedef struct SceneryEntry {
    ObjectEntry common;         /* 0x00 */
    u8 modelIndex;              /* 0x08 */
    u8 scale;                   /* 0x09  64 is 1 */
    u8 yaw;                     /* 0x0A */
    u8 height;                  /* 0x0B  of what one can bump into, 0: nothing */
} SceneryEntry;

/* (2, 17, 28, 36, 57, 67, 82, 88, 93, 110) a thing on a track of the DS cartridge (racing/ds/dsthings.c); lengths are
 * 64 to a unit */
typedef struct DsThingEntry {
    ObjectEntry common;         /* 0x00 */
    u8 own[4];                  /* 0x08  what the entry of its kind has there */
    u16 scale;                  /* 0x0C  of its header's, 0x1000 is 1 */
    s16 reach;                  /* 0x0E  of its sphere or cylinder; a buoy's height */
    s16 above;                  /* 0x10  its middle above its place; of a buoy, its place above its foot */
    s16 shadow;                 /* 0x12  half as wide */
} DsThingEntry;
#define DS_BALLOON_TIME 140             /* ticks until a balloon that was taken there is as large as before */

/* (116) */
typedef struct ShotData {
    struct SoundState *sound;
} ShotData;

/* (79) */
typedef struct LaserGunEntry {
    ObjectEntry common;         /* 0x00 */
    u8 yaw;                     /* 0x08 */
    u8 pitch;                   /* 0x09 */
    s8 aims;                    /* 0x0A */
    s8 delay;                   /* 0x0B */
    u8 boltTime;                /* 0x0C */
    u8 range;                   /* 0x0D */
} LaserGunEntry;

/* (79) */
typedef struct LaserGun {
    s16 timer;                  /* ticks until the next bolt */
    s8 aims;                    /* it turns to the racer */
    s8 delay;
    u8 boltTime;
    u8 range;
} LaserGun;

/* (28) */
typedef struct TorchEntry {
    ObjectEntry common;         /* 0x00 */
    u8 speed;                   /* 0x08 */
    u8 scale;                   /* 0x09 */
    u8 tent_A[2];               /* 0x0A */
} TorchEntry;

/* (73) a box that gives the racers in it an effect */
typedef struct EffectBoxEntry {
    ObjectEntry common;         /* 0x00 */
    u8 sizeX;                   /* 0x08  half the box: units of 3 */
    u8 sizeY;                   /* 0x09 */
    u8 sizeZ;                   /* 0x0A */
    u8 yaw;                     /* 0x0B */
    u8 effect;                  /* 0x0C */
    u8 strength;                /* 0x0D */
    u8 ebx_E[2];                /* 0x0E */
} EffectBoxEntry;

/* (74) */
typedef struct YawEntry {
    ObjectEntry common;         /* 0x00 */
    u8 yaw;                     /* 0x08 */
} YawEntry;

/* (74) */
typedef struct TrophyCabinet {
    s32 musicTimer;
    s16 textTimer;
} TrophyCabinet;

/* the states of an egg */
#define EGG_FREE 0
#define EGG_CARRIED 1
#define EGG_FALLING 2
#define EGG_IN_NEST 3
#define EGG_HATCHED 4

/* (45) */
typedef struct Egg {
    Object *creator;            /* its place, whose prop0.p is this egg */
    s16 timer;
    s8 nest;                    /* the racer whose nest it lies in */
    s8 state;
} Egg;

/* (92) a place of the egg challenge the computer's racers go for */
typedef struct EggPlaceEntry {
    ObjectEntry common;         /* 0x00 */
    s8 kind;                    /* 0x08  0: where the eggs appear, 2: a nest */
    s8 owner;                   /* 0x09 */
} EggPlaceEntry;

/* (47) */
typedef struct FlagEntry {
    ObjectEntry common;         /* 0x00 */
    s16 flag_8;                 /* 0x08 */
    s16 scale;                  /* 0x0A */
    s16 yaw;                    /* 0x0C */
    s16 racerIndex;             /* 0x0E */
} FlagEntry;

/* (47) */
typedef struct CharacterFlag {
    Triangle triangles[2];
    const Vertex *vertices;
    Texture *texture;
} CharacterFlag;

/* (3) */
typedef struct FishEntry {
    ObjectEntry common;         /* 0x00 */
    u16 radius;                 /* 0x08 */
    u8 jumpHeight;              /* 0x0A */
    u8 modelIndex;              /* 0x0B */
    u8 scale;                   /* 0x0C  in hundredths */
    u8 stretch;                 /* 0x0D  in hundredths: how high it is drawn */
    u8 speed;                   /* 0x0E */
    u8 yaw;                     /* 0x0F */
} FishEntry;

/* (3) */
typedef struct Fish {
    Triangle triangles[8];
    Vertex vertices[12];        /* two times six, used in turn */
    Texture *texture;
    u8 buffer;
    u8 riseTime;
    s16 angle;                  /* how far round its figure of eight */
    s16 speed;
    s16 tailAngle;
    s16 yaw;
    s16 tail;                   /* moves on by the way it swims */
    f32 x;
    f32 y;
    f32 z;
    f32 radius;
    f32 jumpHeight;
} Fish;

/* (68) */
typedef struct TimedEntry {
    ObjectEntry common;         /* 0x00 */
    u8 delay;                   /* 0x08 */
    u8 firstDelay;              /* 0x09 */
} TimedEntry;

/* (4) what moves the texture of one batch of the level */
typedef struct AnimatorEntry {
    ObjectEntry common;         /* 0x00 */
    s8 batch;                   /* 0x08 */
    s8 speedU;                  /* 0x09 */
    s8 speedV;                  /* 0x0A */
    u8 aent_B;                  /* 0x0B */
} AnimatorEntry;

/* (4) */
typedef struct Animator {
    s16 block;
    s16 batch;
    s16 speedU;
    s16 speedV;
    s16 restU;                  /* sixteenths left over */
    s16 restV;
} Animator;

/* (31, 62, 77) one who walks along the nodes and speaks to the player: the clock man and the park
 * warden; and the golden balloon, which only moves */
typedef struct Walker {
    f32 pathDistance;           /* of the way from nodes[1] to nodes[2], 0 to 1 */
    f32 frame;                  /* of its animation */
    f32 pathStep;               /* what a tick adds to it for a speed of 1 */
    u8 nodes[5];                /* the way it takes; nodes[1] is NO_NODE when lost */
    u8 fogR;                    /* the fog before the talk */
    u8 fogG;
    u8 fogB;
    f32 speed;
    s16 turnTimer;
    s16 turnYaw;
    s16 fogNear;
    s16 fogFar;
    s16 instruments;
    s32 musicTimer;
    s32 musicTime;
    u16 musicVolume;
    s8 musicOn;
} Walker;

/* ActorKey.track */
#define TRACK_KEEP -2
#define TRACK_ALWAYS 0x80

/* (52) */
typedef struct InfoPointEntry {
    ObjectEntry common;         /* 0x00 */
    u8 textId;                  /* 0x08 */
    u8 visible;                 /* 0x09 */
    u8 radius;                  /* 0x0A */
    u8 yaw;                     /* 0x0B */
} InfoPointEntry;

/* (10, 98) */
typedef struct ByteEntry {
    ObjectEntry common;         /* 0x00 */
    s8 value;                   /* 0x08 */
} ByteEntry;

/* (11) */
typedef struct SetupPointEntry {
    ObjectEntry common;         /* 0x00 */
    u8 index;                   /* 0x08 */
    u8 entrance;                /* 0x09 */
    u8 yaw;                     /* 0x0A */
    s8 vehicle;                 /* 0x0B  -1: the player's own */
} SetupPointEntry;

/* (7) */
typedef struct ExitEntry {
    ObjectEntry common;         /* 0x00 */
    s8 levels[2];               /* 0x08  where it leads, by the adventure */
    s8 entrances[2];            /* 0x0A */
    s8 exit_C[2];               /* 0x0C */
    s8 cutscenes[2];            /* 0x0E */
    u8 radius;                  /* 0x10 */
    u8 yaw;                     /* 0x11 */
    s8 exit_12[2];              /* 0x12 */
    s8 levelCutscenes[2];       /* 0x14 */
    s8 exit_16;                 /* 0x16 */
    s8 entrance;                /* 0x17 */
    s8 kind;                    /* 0x18 */
    s8 exit_19;                 /* 0x19 */
} ExitEntry;

/* (30, 41) */
typedef struct GateEntry {
    ObjectEntry common;         /* 0x00 */
    u8 radius;                  /* 0x08 */
    u8 yaw;                     /* 0x09 */
    u8 kind;                    /* 0x0A */
    u8 gent_B;                  /* 0x0B */
} GateEntry;

/* (7, 30, 41, 55) a round gate: exit, another vehicle, bananas, trigger. A racer in the radius has gone
 * through when it is behind the plane. */
typedef struct Gate {
    f32 normalX;                /* 0x00 */
    f32 normalY;                /* 0x04 */
    f32 normalZ;                /* 0x08 */
    f32 distance;               /* 0x0C */
    s32 radius;                 /* 0x10 */
    union {
        s8 exit;                /* 0 or 1: only with fewer or more balloons */
        u8 vehicle;             /* 30: the new vehicle, 0: the one before */
        u8 flags;               /* 55: bit 0: not the computer's racers, bit 1: not the players */
    } kind;                     /* 0x14 */
} Gate;

/* (13) */
typedef struct CheckpointEntry {
    ObjectEntry common;         /* 0x00 */
    u8 scale;                   /* 0x08 */
    u8 number;                  /* 0x09 */
    u8 yaw;                     /* 0x0A */
    s8 offsetX[4];              /* 0x0B  where each of the four paths crosses it */
    s8 offsetY[4];              /* 0x0F */
    s8 kind[4];                 /* 0x13  what a computer racer does here */
    u8 isBranch;                /* 0x17 */
    u8 cent_18;                 /* 0x18 */
    u8 turnSign;                /* 0x19 */
    s8 path;                    /* 0x1A  which of the level's courses it belongs to */
    u8 cent_1B;                 /* 0x1B */
} CheckpointEntry;

/* The kinds from the golden balloon on; the number in brackets is Object.behaviorId */

/* (77) */
typedef struct GoldenBalloonEntry {
    ObjectEntry common;         /* 0x00 */
    s8 number;                  /* 0x08  its bit in the level's flags, -1: the next free one */
    u8 scale;                   /* 0x09  64: as the model */
    s8 cutscene;                /* 0x0A  0: always there, else the world whose bit must be set */
    u8 gbe_B;                   /* 0x0B */
} GoldenBalloonEntry;

/* (14) */
typedef struct DoorEntry {
    ObjectEntry common;         /* 0x00 */
    u8 closedAngle;             /* 0x08  a turn is 64 */
    u8 openAngle;               /* 0x09 */
    u8 model;                   /* 0x0A */
    u8 radius;                  /* 0x0B */
    s8 number;                  /* 0x0C  its bit in the level's flags, -1: the next free one */
    u8 balloons;                /* 0x0D  how many open it */
    u8 flags;                   /* 0x0E */
    u8 text;                    /* 0x0F  what is said while it is shut, -1: nothing */
    u8 vehicles;                /* 0x10  1: car, 2: hovercraft, 4: plane keep it shut */
    s8 key;                     /* 0x11  the world whose key opens it, -1: balloons do */
    u8 scale;                   /* 0x12 */
    s8 ofWorld;                 /* 0x13  the balloons are this world's, not all */
    s8 level;                   /* 0x14  the level behind it */
    u8 balloonsAgain;           /* 0x15  how many for the second race */
} DoorEntry;

/* (111) */
typedef struct TTDoorEntry {
    ObjectEntry common;         /* 0x00 */
    u8 closedAngle;             /* 0x08 */
    u8 openAngle;               /* 0x09 */
    u8 radius;                  /* 0x0A */
    u8 text;                    /* 0x0B */
    u8 scale;                   /* 0x0C */
    u8 ttd_D;                   /* 0x0D */
    s8 side;                    /* 0x0E  which half of the door */
    u8 ttd_F;                   /* 0x0F */
} TTDoorEntry;

/* (14, 111) what both doors keep. objectShowNumber puts balloons on the door */
typedef struct DoorState {
    f32 y;                      /* where it is when shut */
    struct SoundPoint *sound;   /* while it moves */
    s32 musicTimer;             /* until the music is loud again */
    s16 textTimer;              /* until the text may come again */
    s8 number;
    u8 flags;                   /* bit 0: only opens near a racer, bit 1: goes up; the other door: which half */
    u8 balloons;
    u8 radius;
    s8 text;
    s8 key;
    s8 moving;                  /* 1: opens, -1: shuts, 0: stands */
} DoorState;

/* (55) */
typedef struct TriggerEntry {
    ObjectEntry common;         /* 0x00 */
    u8 radius;                  /* 0x08 */
    s8 number;                  /* 0x09  its bit in the level's flags, -1: the next free one */
    u8 angle;                   /* 0x0A */
    u8 text;                    /* 0x0B  255: none */
    u8 animation;               /* 0x0C  255: none */
    u8 flags;                   /* 0x0D */
} TriggerEntry;

/* (38) */
typedef struct BridgeEntry {
    ObjectEntry common;         /* 0x00 */
    u8 model;                   /* 0x08 */
    u8 angle;                   /* 0x09 */
    u8 switchId;                /* 0x0A */
    u8 mode;                    /* 0x0B  0: by nearness, 2: by the vehicle, 3: a ramp that tips */
    u8 radius;                  /* 0x0C */
    u8 time;                    /* 0x0D */
    s8 height;                  /* 0x0E */
    u8 vehicles;                /* 0x0F */
} BridgeEntry;

/* (38) */
typedef struct BridgeState {
    f32 y;
    struct SoundPoint *sound;
} BridgeState;

/* (39) */
typedef struct SwitchEntry {
    ObjectEntry common;         /* 0x00 */
    u8 switchId;                /* 0x08 */
} SwitchEntry;

/* (15) changes the fog of who comes near */
typedef struct FogChangerEntry {
    ObjectEntry common;         /* 0x00 */
    u8 radius;                  /* 0x08  in units of 8 */
    u8 r;                       /* 0x09 */
    u8 g;                       /* 0x0A */
    u8 b;                       /* 0x0B */
    s16 near;                   /* 0x0C */
    s16 far;                    /* 0x0E */
    s16 time;                   /* 0x10 */
} FogChangerEntry;

/* (26) */
typedef struct SkyControlEntry {
    ObjectEntry common;         /* 0x00 */
    u8 on;                      /* 0x08 */
    u8 radius;                  /* 0x09 */
} SkyControlEntry;

/* (16) */
typedef struct NodeEntry {
    ObjectEntry common;         /* 0x00 */
    u8 kind;                    /* 0x08 */
    u8 index;                   /* 0x09  255: the next free one */
    u8 next[4];                 /* 0x0A  the numbers of its neighbours, 255: none */
    s8 zone;                    /* 0x0E */
    u8 nent_F;                  /* 0x0F */
} NodeEntry;

/* (16) */
typedef struct NodeData {
    Object *next[4];
    s16 distance[4];
    s8 last[4];                 /* the way taken last, for each of four kinds of user */
} NodeData;

/* (66) */
typedef struct BananaThiefEntry {
    ObjectEntry common;         /* 0x00 */
    s8 player;                  /* 0x08  from 1 */
} BananaThiefEntry;

/* (32) Object.prop0.i is its state: -1: taken, 0: lies, 1: falls; prop1.h[0] is the time until it can
 * be taken, prop1.h[1] the time in which it fades in */
typedef struct BananaState {
    Object *spawner;            /* the object that makes the next one, or NULL */
    s8 vehicle;                 /* of who dropped it; 2: a plane, it hangs in the air */
} BananaState;

/* (64) */
typedef struct WorldKeyEntry {
    ObjectEntry common;         /* 0x00 */
    u8 world;                   /* 0x08 */
} WorldKeyEntry;

/* (17) */
typedef struct WeaponBalloonEntry {
    ObjectEntry common;         /* 0x00 */
    u8 colourChecked;                   /* 0x08 */
    u8 colour;                  /* 0x09 */
    u8 scale;                   /* 0x0A */
    u8 wbe_B;                   /* 0x0B */
} WeaponBalloonEntry;

/* (17) */
typedef struct WeaponBalloonState {
    f32 scale;
    s16 growTime;               /* from 90 down to 0 after it was taken */
} WeaponBalloonState;

/* (5, 18) a weapon on its way or lying on the track. Object.prop0.i is the time it has left, prop1.trap
 * what one that lies does: state 0: falls, 1: lies, 2: caught somebody, 3: bursts; count, a bubble's
 * time around a racer or 1 for a slick on water; size, as it grows and shrinks */
typedef struct WeaponState {
    Object *target;
    Object *owner;
    Object *homingOn;           /* flies straight to it */
    f32 across;                 /* its place across the path when it passed the checkpoint */
    f32 speed;
    s16 offsetX;
    s16 offsetY;
    u8 type;
    s8 checkpoint;              /* -1: none */
    struct SoundPoint *sound;
} WeaponState;

#define WEAPON_ROCKET_HOMING 0
#define WEAPON_ROCKET 1
#define WEAPON_TRIPMINE 2
#define WEAPON_OIL_SLICK 3
#define WEAPON_ROCKET_THROUGH 6         /* no walls stop it */
#define WEAPON_BUBBLE 10

/* (22) */
typedef struct ExplosionEntry {
    ObjectEntry common;         /* 0x00 */
    u8 setting;                 /* 0x08 */
} ExplosionEntry;

/* (8) a sound at a place */
typedef struct PointSoundEntry {
    ObjectEntry common;         /* 0x00 */
    u16 soundId;                /* 0x08 */
    u16 range;                  /* 0x0A */
    u8 volume;                   /* 0x0C */
    u8 minVolume;                   /* 0x0D */
    u8 pitch;                   /* 0x0E */
    u8 squared;                   /* 0x0F */
    u8 priority;                  /* 0x10 */
} PointSoundEntry;

/* (8) */
typedef struct PointSound {
    u16 soundId;
    u16 range;
    u8 volume;
    u8 minVolume;
    u8 pitch;
    u8 squared;
} PointSound;

/* (9, 19) a corner of a line that sounds along its length */
typedef struct LineSoundEntry {
    ObjectEntry common;         /* 0x00 */
    u8 type;                    /* 0x08 */
    u8 volume;                   /* 0x09 */
    u16 soundId;                /* 0x0A */
    u8 lineIndex;                   /* 0x0C */
    u8 pointIndex;                   /* 0x0D */
    u16 hearingRange;                  /* 0x0E */
    u8 minVolume;                  /* 0x10 */
    u8 pitch;                  /* 0x11 */
    u8 squared;                  /* 0x12 */
    u8 priority;                  /* 0x13 */
} LineSoundEntry;

/* (9, 19) */
typedef struct LineSound {
    u8 type;
    u16 soundId;
    u16 hearingRange;
    u8 lineIndex;
    u8 pointIndex;
    u8 volume;
    u8 minVolume;
    u8 pitch;
    u8 squared;
} LineSound;

/* (27) a corner of a line that echoes */
typedef struct ReverbEntry {
    ObjectEntry common;         /* 0x00 */
    u8 amount;                  /* 0x08 */
    u8 line;                    /* 0x09 */
    u8 corner;                  /* 0x0A */
    u8 rve_B;                   /* 0x0B */
} ReverbEntry;

/* (27) */
typedef struct ReverbCorner {
    s16 amount;
    u8 line;
    u8 corner;
} ReverbCorner;

/* (29) */
typedef struct TexScrollEntry {
    ObjectEntry common;         /* 0x00 */
    s16 texture;                /* 0x08  of the level's textures */
    s8 speedU;                  /* 0x0A */
    s8 speedV;                  /* 0x0B */
} TexScrollEntry;

/* (29) */
typedef struct TexScroll {
    s16 texture;
    s16 speedU;                 /* quarters of a texture unit in a tick */
    s16 speedV;
    s16 restU;                  /* the quarters not moved yet */
    s16 restV;
} TexScroll;

/* (67) */
typedef struct LogEntry {
    ObjectEntry common;         /* 0x00 */
    u8 model;                   /* 0x08 */
    u8 scale;                   /* 0x09 */
    u8 angle;                   /* 0x0A */
    u8 lge_B;                   /* 0x0B */
} LogEntry;

/* (37) */
typedef struct WeatherEntry {
    ObjectEntry common;         /* 0x00 */
    s16 radius;                 /* 0x08 */
    s16 velX;                   /* 0x0A */
    s16 velY;                   /* 0x0C */
    s16 velZ;                   /* 0x0E */
    u8 intensity;               /* 0x10 */
    u8 opacity;                 /* 0x11 */
    s16 time;                   /* 0x12 */
} WeatherEntry;

/* (43) the sun, whose flare is drawn */
typedef struct FlareEntry {
    ObjectEntry common;         /* 0x00 */
    s16 pitch;                  /* 0x08 */
    s16 yaw;                    /* 0x0A */
    u8 nearSet;                 /* 0x0C  1 to 3, else none */
    u8 farSet;                  /* 0x0D */
    u8 middle;                  /* 0x0E */
    u8 fla_F;                   /* 0x0F */
    u8 r, g, b, a;              /* 0x10  what the whole screen is lit with */
} FlareEntry;

/* (44) */
typedef struct FlareSwitchEntry {
    ObjectEntry common;         /* 0x00 */
    s16 radius;                 /* 0x08 */
    u8 fls_A[10];               /* 0x0A */
} FlareSwitchEntry;

/* (59) makes a swell on the water */
typedef struct SwellEntry {
    ObjectEntry common;         /* 0x00 */
    u8 speed;                   /* 0x08  sixteenths */
    u8 angle;                   /* 0x09 */
    u16 radius;                 /* 0x0A */
    u16 height;                 /* 0x0C  sixteenths */
    u16 length;                 /* 0x0E */
    u8 alongX;                  /* 0x10 */
    u8 alongZ;                  /* 0x11 */
} SwellEntry;

/* (60) changes the power of the waves */
typedef struct WavePowerEntry {
    ObjectEntry common;         /* 0x00 */
    u16 radius;                 /* 0x08 */
    u16 power;                  /* 0x0A  256 is 1 */
    u16 time;                   /* 0x0C  frames it takes */
} WavePowerEntry;

/* (61) */
typedef struct ButterflyEntry {
    ObjectEntry common;         /* 0x00 */
    u16 range;                  /* 0x08 */
    u8 kind;                    /* 0x0A  2: a large one; also its texture */
    u8 scale;                   /* 0x0B  in hundredths */
} ButterflyEntry;

/* (61) */
typedef struct Butterfly {
    Triangle triangles[8];
    Vertex vertices[2][6];
    Texture *texture;
    u8 buffer;                  /* which vertices are drawn */
    u8 state;                   /* 0: it looks for somebody */
    u8 rises;
    Object *target;
    u16 timer;
    s16 turn;
    f32 speed;
} Butterfly;

/* The music's channels in a zone or at a point */
#define MUSIC_CHANNELS 15

/* (71) */
typedef struct MusicFadeEntry {
    ObjectEntry common;         /* 0x00 */
    u8 scale;                   /* 0x08 */
    u8 angle;                   /* 0x09 */
    u8 channels[MUSIC_CHANNELS]; /* 0x0A */
    u8 mfe_19;                  /* 0x19 */
    u8 length;                  /* 0x1A */
    u8 song;                  /* 0x1B */
} MusicFadeEntry;

/* (71) */
typedef struct MusicFade {
    u8 mfd_0;                   /* 0x00 */
    u8 level;                   /* 0x01 */
    u8 length;                  /* 0x02 */
    u8 mfd_3;                   /* 0x03 */
    f32 mfd_4;                  /* 0x04 */
    f32 normalX;                /* 0x08 */
    f32 normalY;                /* 0x0C */
    f32 normalZ;                /* 0x10 */
    f32 distance;               /* 0x14 */
    f32 minX;                   /* 0x18 */
    f32 minY;                   /* 0x1C */
    f32 minZ;                   /* 0x20 */
    f32 maxX;                   /* 0x24 */
    f32 maxY;                   /* 0x28 */
    f32 maxZ;                   /* 0x2C */
    u8 channels[MUSIC_CHANNELS]; /* 0x30 */
    u8 mfd_3F;                  /* 0x3F */
    u8 song;                    /* 0x40 */
} MusicFade;

/* (112) */
typedef struct MusicPointEntry {
    ObjectEntry common;         /* 0x00 */
    u16 innerRadius;            /* 0x08 */
    u16 outerRadius;            /* 0x0A */
    u8 channels[MUSIC_CHANNELS]; /* 0x0C */
    u8 mpe_1B;                  /* 0x1B */
    u8 song;                  /* 0x1C */
} MusicPointEntry;

/* (112) */
typedef struct MusicPoint {
    u16 innerRadius;            /* 0x00 */
    u16 outerRadius;            /* 0x02 */
    f32 innerScale;             /* 0x04 */
    f32 outerScale;             /* 0x08 */
    u8 channels[MUSIC_CHANNELS]; /* 0x0C */
    u8 mpt_1B;                  /* 0x1B */
    u8 song;                  /* 0x1C */
} MusicPoint;

/* (118) */
typedef struct MusicSetEntry {
    ObjectEntry common;         /* 0x00 */
    u16 channels;                  /* 0x08 */
    u8 radius;                   /* 0x0A */
    u8 song;                   /* 0x0B */
} MusicSetEntry;

/* (118) */
typedef struct MusicSet {
    u16 channels;                  /* 0x00 */
    u8 radius;                   /* 0x02 */
    u8 song;                   /* 0x03 */
} MusicSet;

/* (75) */
typedef struct BubblerEntry {
    ObjectEntry common;         /* 0x00 */
    u8 behaviour;               /* 0x08 */
    u8 particle;                /* 0x09 */
    u16 chance;                 /* 0x0A  of 1024 */
    u8 bub_C[4];                /* 0x0C */
} BubblerEntry;

/* (83) the place an actor takes over from the object of a track, in one cutscene */
typedef struct SwapEntry {
    ObjectEntry common;         /* 0x00 */
    s8 key;                     /* 0x08  the track */
    s8 cutscene;                /* 0x09 */
} SwapEntry;

/* (89) the one a map has (map 91) ends before index: see boostInit */
typedef struct BoostEntry {
    ObjectEntry common;         /* 0x00 */
    s8 index;                   /* 0x08 */
} BoostEntry;

/* (105) */
typedef struct NearEmitterEntry {
    ObjectEntry common;         /* 0x00 */
    u16 radius;                 /* 0x08 */
    u16 emitters;               /* 0x0A  a bit for each */
} NearEmitterEntry;

/* (107) a place where a boss drops something */
typedef struct DropPointEntry {
    ObjectEntry common;         /* 0x00 */
    s8 lap;                     /* 0x08  from 1, 0: every lap */
    s8 radius;                  /* 0x09  in fours */
    s8 seconds;                 /* 0x0A  how long the dropped thing stays */
    s8 dpe_B;                   /* 0x0B */
} DropPointEntry;

/* (109) */
typedef struct FrogEntry {
    ObjectEntry common;         /* 0x00 */
    s16 range;                  /* 0x08 */
    u8 isDrumstick;             /* 0x0A */
    u8 frg_B;                   /* 0x0B */
} FrogEntry;

/* (109) */
typedef struct FrogState {
    f32 homeX;                  /* 0x00 */
    f32 homeY;                  /* 0x04 */
    f32 homeZ;                  /* 0x08 */
    f32 range;                  /* 0x0C */
    f32 rangeSquared;           /* 0x10 */
    u8 state;                   /* 0x14 */
    u8 isDrumstick;             /* 0x15 */
    s16 timer;                  /* 0x16 */
    s8 hopTime;                 /* 0x18 */
    s8 safeTime;                /* 0x19  nobody can run it over */
    s16 hopAngle;               /* 0x1A */
    f32 hopSpeed;               /* 0x1C */
    f32 startX;                 /* 0x20 */
    f32 startZ;                 /* 0x24 */
    f32 hopX;                   /* 0x28 */
    f32 hopZ;                   /* 0x2C */
    f32 height;                 /* 0x30  1: as it is, 0.05: run flat */
} FrogState;

/* (117) */
typedef struct LevelNameEntry {
    ObjectEntry common;         /* 0x00 */
    s8 level;                   /* 0x08 */
    s8 radius;                  /* 0x09  in units of 8 */
} LevelNameEntry;

#endif
