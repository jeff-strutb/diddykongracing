/* kinds.h: what the kinds of object read from the level's map (the entries) and what each keeps
 * for itself (Object.data). Offsets are the ROM's, read from the init and loop functions of the
 * kinds; a field named by its offset is not explained yet.
 */
#ifndef KINDS_H
#define KINDS_H

#include "game.h"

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
#define HIT_BALL 0
#define HIT_CYLINDER 1
#define HIT_FACES 2
#define HIT_MODEL_BALLS 3

/* numbers of objects the kinds make (ObjectEntry.objectId) */
#define OBJECT_SMOKE_RING 12
#define OBJECT_EXPLOSION 44
#define OBJECT_EGG 52
#define OBJECT_TROPHY 128
#define OBJECT_LASER_BOLT 198
#define OBJECT_SHOT_ON_GROUND 298

#define NO_NODE 255

/* An object's model that others can stand on (Object.collision) */
typedef struct ObjectContact {
    MtxF matrices[4];           /* 0x000 */
    Object *obj;                /* 0x100  who touched it */
} ObjectContact;

typedef struct SceneryEntry {
    ObjectEntry common;         /* 0x00 */
    u8 modelIndex;              /* 0x08 */
    u8 scale;                   /* 0x09  64 is 1 */
    u8 yaw;                     /* 0x0A */
    u8 height;                  /* 0x0B  of what one can bump into, 0: nothing */
} SceneryEntry;

/* From Object.prop0 on */
typedef struct SceneryState {
    Object *bumpedBy;           /* 0x00 */
    s16 timer;                  /* 0x04 */
    s16 swing;                  /* 0x06  how far it leans */
} SceneryState;

typedef struct ShotData {
    u8 shot_0[0x1C];            /* 0x00 */
    void *sound;                /* 0x1C */
} ShotData;

typedef struct LaserGunEntry {
    ObjectEntry common;         /* 0x00 */
    u8 yaw;                     /* 0x08 */
    u8 pitch;                   /* 0x09 */
    s8 aims;                    /* 0x0A */
    s8 delay;                   /* 0x0B */
    u8 boltTime;                /* 0x0C */
    u8 range;                   /* 0x0D */
} LaserGunEntry;

typedef struct LaserGun {
    u8 gun_0[0xC];              /* 0x00 */
    s16 timer;                  /* 0x0C  frames until the next bolt */
    s8 aims;                    /* 0x0E  it turns to the racer */
    s8 delay;                   /* 0x0F */
    u8 boltTime;                /* 0x10 */
    u8 range;                   /* 0x11 */
} LaserGun;

typedef struct TorchEntry {
    ObjectEntry common;         /* 0x00 */
    u8 speed;                   /* 0x08 */
    u8 scale;                   /* 0x09 */
} TorchEntry;

/* A box that gives the racers in it an effect */
typedef struct EffectBoxEntry {
    ObjectEntry common;         /* 0x00 */
    u8 sizeX;                   /* 0x08  half the box: units of 3 */
    u8 sizeY;                   /* 0x09 */
    u8 sizeZ;                   /* 0x0A */
    u8 yaw;                     /* 0x0B */
    u8 effect;                  /* 0x0C */
    u8 strength;                /* 0x0D */
} EffectBoxEntry;

typedef struct YawEntry {
    ObjectEntry common;         /* 0x00 */
    u8 yaw;                     /* 0x08 */
} YawEntry;

typedef struct TrophyCabinet {
    s32 musicTimer;             /* 0x00 */
    s16 textTimer;              /* 0x04 */
} TrophyCabinet;

/* the states of an egg */
#define EGG_FREE 0
#define EGG_CARRIED 1
#define EGG_FALLING 2
#define EGG_IN_NEST 3
#define EGG_HATCHED 4

typedef struct Egg {
    s32 egg_0;                  /* 0x00 */
    Object *creator;            /* 0x04 */
    s16 timer;                  /* 0x08 */
    s8 nest;                    /* 0x0A  the racer whose nest it lies in */
    s8 state;                   /* 0x0B */
} Egg;

typedef struct FlagEntry {
    ObjectEntry common;         /* 0x00 */
    s16 flag_8;                 /* 0x08 */
    s16 scale;                  /* 0x0A */
    s16 yaw;                    /* 0x0C */
    s16 racerIndex;             /* 0x0E */
} FlagEntry;

/* A triangle written as words: the corners, then u and v of each */
typedef struct WordTriangle {
    u32 corners;                /* 0x00 */
    u32 uv[3];                  /* 0x04 */
} WordTriangle;

typedef struct CharacterFlag {
    WordTriangle triangles[2];  /* 0x00 */
    Vertex *vertices;           /* 0x20 */
    Texture *texture;           /* 0x24 */
} CharacterFlag;

typedef struct FishEntry {
    ObjectEntry common;         /* 0x00 */
    u16 radius;                 /* 0x08 */
    u8 jumpHeight;              /* 0x0A */
    u8 modelIndex;              /* 0x0B */
    u8 scale;                   /* 0x0C  in hundredths */
    u8 fent_D;                  /* 0x0D */
    u8 speed;                   /* 0x0E */
    u8 yaw;                     /* 0x0F */
} FishEntry;

typedef struct Fish {
    Triangle triangles[8];      /* 0x000 */
    Vertex vertices[12];        /* 0x080  two times six, used in turn */
    Texture *texture;           /* 0x0F8 */
    u8 buffer;                  /* 0x0FC */
    u8 riseTime;                /* 0x0FD */
    s16 angle;                  /* 0x0FE  how far round its figure of eight */
    s16 speed;                  /* 0x100 */
    s16 tailAngle;              /* 0x102 */
    s16 yaw;                    /* 0x104 */
    s16 tail;                   /* 0x106  moves on by the way it swims */
    f32 x;                      /* 0x108 */
    f32 y;                      /* 0x10C */
    f32 z;                      /* 0x110 */
    f32 radius;                 /* 0x114 */
    f32 jumpHeight;             /* 0x118 */
} Fish;

typedef struct TimedEntry {
    ObjectEntry common;         /* 0x00 */
    u8 delay;                   /* 0x08 */
    u8 firstDelay;              /* 0x09 */
} TimedEntry;

/* What moves the texture of one batch of the level */
typedef struct AnimatorEntry {
    ObjectEntry common;         /* 0x00 */
    s8 batch;                   /* 0x08 */
    s8 speedU;                  /* 0x09 */
    s8 speedV;                  /* 0x0A */
} AnimatorEntry;

typedef struct Animator {
    s16 block;                  /* 0x00 */
    s16 batch;                  /* 0x02 */
    s16 speedU;                 /* 0x04 */
    s16 speedV;                 /* 0x06 */
    s16 restU;                  /* 0x08  sixteenths left over */
    s16 restV;                  /* 0x0A */
} Animator;

/* One who walks along the nodes and speaks to the player: the clock man and the park warden */
typedef struct Walker {
    f32 pathDistance;           /* 0x00 */
    f32 frame;                  /* 0x04  of its animation */
    f32 wlk_8;                  /* 0x08 */
    u8 nodes[5];                /* 0x0C  the way it takes; nodes[1] is NO_NODE when lost */
    u8 fogR;                    /* 0x11  the fog before the talk */
    u8 fogG;                    /* 0x12 */
    u8 fogB;                    /* 0x13 */
    f32 speed;                  /* 0x14 */
    f32 unread;                 /* 0x18  set to -1 when the bow ends, never read */
    s16 turnTimer;              /* 0x1C */
    s16 turnYaw;                /* 0x1E */
    s16 fogNear;                /* 0x20 */
    s16 fogFar;                 /* 0x22 */
    s32 wlk_24;                 /* 0x24 */
    s16 instruments;            /* 0x28 */
    s32 musicTimer;             /* 0x2C */
    s32 musicTime;              /* 0x30 */
    u16 musicVolume;            /* 0x34 */
    s8 musicOn;                 /* 0x36 */
} Walker;

typedef struct AnimationEntry {
    ObjectEntry common;         /* 0x00 */
    u8 roll;                    /* 0x08 */
    u8 pitch;                   /* 0x09 */
    u8 yaw;                     /* 0x0A */
    u8 scale;                   /* 0x0B */
    s16 objectId;               /* 0x0C */
    s16 aent_E;                 /* 0x0E */
    s8 channel;                 /* 0x10 */
    s8 order;                   /* 0x11 */
    s8 aent_12[15];             /* 0x12 */
    s8 cutscene;                /* 0x21 */
} AnimationEntry;

#define CUTSCENE_ALWAYS 20

/* What an object moved by animation entries keeps */
typedef struct AnimatedData {
    u8 anm_0[0x20];             /* 0x00 */
    void *sound;                /* 0x20 */
    s16 soundId;                /* 0x24 */
    s16 anm_26;                 /* 0x26 */
    s16 characterId;            /* 0x28 */
    s16 delay;                 /* 0x2A */
    u8 loopMode;                  /* 0x2C  1: its animation keeps time with the music */
    u8 anm_2D[3];               /* 0x2D */
    s8 camera;                  /* 0x30 */
    s8 anm_31[7];               /* 0x31 */
    s8 nextSoundId;             /* 0x38 */
    s8 anm_39[11];              /* 0x39 */
    s8 priority;                /* 0x44 */
} AnimatedData;

typedef struct InfoPointEntry {
    ObjectEntry common;         /* 0x00 */
    u8 textId;                  /* 0x08 */
    u8 visible;                 /* 0x09 */
    u8 radius;                  /* 0x0A */
    u8 yaw;                     /* 0x0B */
} InfoPointEntry;

typedef struct ByteEntry {
    ObjectEntry common;         /* 0x00 */
    s8 value;                   /* 0x08 */
} ByteEntry;

typedef struct SetupPointEntry {
    ObjectEntry common;         /* 0x00 */
    u8 index;                   /* 0x08 */
    u8 entrance;                /* 0x09 */
    u8 yaw;                     /* 0x0A */
} SetupPointEntry;

typedef struct ExitEntry {
    ObjectEntry common;         /* 0x00 */
    u8 exit_8[8];               /* 0x08 */
    u8 radius;                  /* 0x10 */
    u8 yaw;                     /* 0x11 */
    u8 exit_12[6];              /* 0x12 */
    s8 kind;                    /* 0x18 */
} ExitEntry;

/* the entry of kinds 30 and 41 */
typedef struct GateEntry {
    ObjectEntry common;         /* 0x00 */
    u8 radius;                  /* 0x08 */
    u8 yaw;                     /* 0x09 */
    u8 kind;                    /* 0x0A */
} GateEntry;

/* A round gate: kinds 7 (exit), 30 (another vehicle) and 41. A racer in the radius has gone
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

typedef struct CheckpointEntry {
    ObjectEntry common;         /* 0x00 */
    u8 scale;                   /* 0x08 */
    u8 cent_9;                  /* 0x09 */
    u8 yaw;                     /* 0x0A */
} CheckpointEntry;

/* The kinds from the golden balloon on; the number in brackets is Object.behaviorId */

/* (77) */
typedef struct GoldenBalloonEntry {
    ObjectEntry common;         /* 0x00 */
    s8 number;                  /* 0x08  its bit in the level's flags, -1: the next free one */
    u8 scale;                   /* 0x09  64: as the model */
    s8 cutscene;                /* 0x0A  0: always there, else the world whose bit must be set */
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
} TTDoorEntry;

/* What both doors keep */
typedef struct DoorState {
    f32 y;                      /* 0x00  where it is when shut */
    void *sound;                /* 0x04  while it moves */
    s32 musicTimer;             /* 0x08  until the music is loud again */
    s16 textTimer;              /* 0x0C  until the text may come again */
    s8 number;                  /* 0x0E */
    u8 flags;                   /* 0x0F  bit 0: only opens near a racer, bit 1: goes up; the other door: which half */
    u8 balloons;                /* 0x10 */
    u8 balloonsCopy;                 /* 0x11 */
    u8 radius;                  /* 0x12 */
    s8 text;                    /* 0x13 */
    s8 key;                     /* 0x14 */
    s8 moving;                  /* 0x15  1: opens, -1: shuts, 0: stands */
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

typedef struct BridgeState {
    f32 y;                      /* 0x00 */
    void *sound;                /* 0x04 */
} BridgeState;

/* (39) */
typedef struct SwitchEntry {
    ObjectEntry common;         /* 0x00 */
    u8 switchId;                /* 0x08 */
} SwitchEntry;

/* (15) */
typedef struct CameraNodeEntry {
    ObjectEntry common;         /* 0x00 */
    u8 radius;                  /* 0x08  in units of 8 */
} CameraNodeEntry;

/* (26) */
typedef struct SkyControlEntry {
    ObjectEntry common;         /* 0x00 */
    u8 on;                      /* 0x08 */
    u8 radius;                  /* 0x09 */
} SkyControlEntry;

/* (16) */
typedef struct NodeEntry {
    ObjectEntry common;         /* 0x00 */
    u8 nde_8;                   /* 0x08 */
    u8 index;                   /* 0x09  255: the next free one */
} NodeEntry;

/* (66) */
typedef struct BananaThiefEntry {
    ObjectEntry common;         /* 0x00 */
    s8 player;                  /* 0x08  from 1 */
} BananaThiefEntry;

/* (32) */
typedef struct BananaState {
    s32 unread;                 /* 0x00  cleared, never read */
    Object *spawner;            /* 0x04  the object that makes the next one, or NULL */
    s8 timer;                   /* 0x08 */
    s8 vehicle;                 /* 0x09  of who dropped it; 2: a plane, it hangs in the air */
} BananaState;

/* What a banana keeps in Object.prop0 and prop1 */
typedef struct BananaProps {
    s32 state;                  /* 0x00  -1: taken, 0: lies, 1: falls */
    s16 waitTime;               /* 0x04  until it can be taken */
    s16 fadeTime;               /* 0x06 */
} BananaProps;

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
} WeaponBalloonEntry;

typedef struct WeaponBalloonState {
    f32 scale;                  /* 0x00 */
    s16 growTime;               /* 0x04  from 90 down to 0 after it was taken */
} WeaponBalloonState;

/* A weapon on its way or lying on the track (5 and 18). Object.prop0 is the time it has left */
typedef struct WeaponState {
    Object *target;             /* 0x00 */
    Object *owner;              /* 0x04 */
    Object *homingOn;           /* 0x08  flies straight to it */
    f32 across;                 /* 0x0C  its place across the path when it passed the checkpoint */
    f32 speed;                  /* 0x10 */
    s16 offsetX;                /* 0x14 */
    s16 offsetY;                /* 0x16 */
    u8 type;                    /* 0x18 */
    s8 checkpoint;              /* 0x19  -1: none */
    u8 wps_1A[2];               /* 0x1A */
    void *sound;                /* 0x1C */
} WeaponState;

#define WEAPON_ROCKET_HOMING 0
#define WEAPON_ROCKET 1
#define WEAPON_TRIPMINE 2
#define WEAPON_OIL_SLICK 3
#define WEAPON_ROCKET_THROUGH 6         /* no walls stop it */
#define WEAPON_BUBBLE 10

/* What a trap keeps in Object.prop0 and prop1 */
typedef struct TrapProps {
    s32 time;                   /* 0x00  how long it lies */
    u8 state;                   /* 0x04  0: falls, 1: lies, 2: caught somebody, 3: bursts */
    u8 count;                   /* 0x05  a bubble's time around a racer; 1 for a slick on water */
    s16 size;                   /* 0x06 */
} TrapProps;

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

typedef struct PointSound {
    u16 soundId;                /* 0x00 */
    u16 range;                  /* 0x02 */
    u8 volume;                   /* 0x04 */
    u8 minVolume;                   /* 0x05 */
    u8 pitch;                   /* 0x06 */
    void *handle;               /* 0x08 */
    u8 squared;                   /* 0x0C */
    u8 priority;                  /* 0x0D */
} PointSound;

/* (9 and 19) a corner of a line that sounds along its length */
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

typedef struct LineSound {
    u8 type;                    /* 0x00 */
    u16 soundId;                /* 0x02 */
    u16 hearingRange;                  /* 0x04 */
    s32 unread;                 /* 0x08  cleared, never read */
    u8 lineIndex;                   /* 0x0C */
    u8 pointIndex;                   /* 0x0D */
    u8 volume;                  /* 0x0E */
    u8 minVolume;               /* 0x0F */
    u8 pitch;                  /* 0x10 */
    u8 squared;                  /* 0x11 */
    u8 priority;                  /* 0x12 */
} LineSound;

/* (27) a corner of a line that echoes */
typedef struct ReverbEntry {
    ObjectEntry common;         /* 0x00 */
    u8 amount;                  /* 0x08 */
    u8 line;                    /* 0x09 */
    u8 corner;                  /* 0x0A */
} ReverbEntry;

typedef struct ReverbCorner {
    u8 rev_0[2];                /* 0x00 */
    s16 amount;                 /* 0x02 */
    u8 line;                    /* 0x04 */
    u8 corner;                  /* 0x05 */
} ReverbCorner;

/* (29) */
typedef struct TexScrollEntry {
    ObjectEntry common;         /* 0x00 */
    s16 texture;                /* 0x08  of the level's textures */
    s8 speedU;                  /* 0x0A */
    s8 speedV;                  /* 0x0B */
} TexScrollEntry;

typedef struct TexScroll {
    s16 texture;                /* 0x00 */
    s16 scr_2;                  /* 0x02 */
    s16 speedU;                 /* 0x04  quarters of a texture unit in a frame */
    s16 speedV;                 /* 0x06 */
    s16 restU;                  /* 0x08  the quarters not moved yet */
    s16 restV;                  /* 0x0A */
} TexScroll;

/* (67) */
typedef struct LogEntry {
    ObjectEntry common;         /* 0x00 */
    u8 model;                   /* 0x08 */
    u8 scale;                   /* 0x09 */
    u8 angle;                   /* 0x0A */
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

/* (44) */
typedef struct FlareSwitchEntry {
    ObjectEntry common;         /* 0x00 */
    s16 radius;                 /* 0x08 */
} FlareSwitchEntry;

/* (61) */
typedef struct ButterflyEntry {
    ObjectEntry common;         /* 0x00 */
    u16 range;                  /* 0x08 */
    u8 kind;                    /* 0x0A  2: a large one; also its texture */
    u8 scale;                   /* 0x0B  in hundredths */
} ButterflyEntry;

typedef struct Butterfly {
    Triangle triangles[8];      /* 0x000 */
    Vertex vertices[2][6];      /* 0x080 */
    Texture *texture;           /* 0x0F8 */
    u8 buffer;                  /* 0x0FC  which vertices are drawn */
    u8 state;                   /* 0x0FD */
    u8 rises;                   /* 0x0FE */
    Object *target;             /* 0x100 */
    u16 timer;                  /* 0x104 */
    s16 turn;                   /* 0x106 */
    f32 speed;                  /* 0x108 */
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

typedef struct MusicFade {
    u8 mfd_0;                   /* 0x00 */
    u8 level;                   /* 0x01 */
    u8 length;                   /* 0x02 */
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
    u8 song;                  /* 0x40 */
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
} BubblerEntry;

/* (89) */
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

/* (109) */
typedef struct FrogEntry {
    ObjectEntry common;         /* 0x00 */
    s16 range;                  /* 0x08 */
    u8 isDrumstick;             /* 0x0A */
} FrogEntry;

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

/* What the sign keeps in Object.prop0 and prop1 */
typedef struct LevelNameProps {
    f32 radiusSquared;          /* 0x00 */
    s16 level;                  /* 0x04 */
    s16 fade;                   /* 0x06  0 to 256 */
} LevelNameProps;

/* objects/kinds/weapons.c: puts an explosion there; the sound is left out when it is 0 */
void explosionMake(f32 x, f32 y, f32 z, s32 objectId, s32 soundId, f32 scale, s32 setting);

#endif
