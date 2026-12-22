/* particle.h: particles and what gives them off. An object kind's header names its emitters; each
 * has a description (EmitterDesc) and gives off particles of one kind (ParticleDesc). The offsets in
 * the descriptions are the cartridge's; a field named by its offset is not explained yet.
 */
#ifndef PARTICLE_H
#define PARTICLE_H

#include "level.h"

/* ParticleDesc.kind and Particle.kind; 0 is a free place */
#define PARTICLE_TRIANGLE 1
#define PARTICLE_QUAD 2
#define PARTICLE_LINE 3                 /* a ribbon behind its owner; it lives as one particle */
#define PARTICLE_TRAIL 4                /* a point of a trail; each is joined to the one before */
#define PARTICLE_SPRITE 128

/* Particle.flags, from ParticleDesc.flags */
#define PARTICLE_ANIM_LOOP 0x1          /* with bit 1: 1 loops, 2 runs once backwards from the end */
#define PARTICLE_ANIM_BOUNCE 0x2
#define PARTICLE_ANIMATED 0x3
#define PARTICLE_ANIM_WRAP 0x4
#define PARTICLE_ANIM_BACK 0x8          /* running backwards now */
#define PARTICLE_SHADED 0x800           /* as bright as its owner */
#define PARTICLE_USE_FLAG_100 0x1000    /* mark it see-through with 0x100, not 0x80 */
#define PARTICLE_IN_TRAIL 0x2000
#define PARTICLE_ALONG_PATH 0x4000      /* a ribbon that stands across the way its owner goes */
#define PARTICLE_DRAW_LATE 0x8000

/* Transform.flags of a particle */
#define PARTICLE_CLEAR_80 0x80
#define PARTICLE_CLEAR_100 0x100
#define PARTICLE_MARK -0x8000           /* tells it from an object */
#define PARTICLE_MARK_BIT 0x8000        /* the same as a test */

/* ParticleEmitter.flags */
#define EMITTER_ON 0x8000
#define EMITTER_LINE 0x4000
#define EMITTER_FRESH 0x2000            /* nothing given off yet */
#define EMITTER_TRAIL 0x400
#define EMITTER_ENDING 0x200
#define EMITTER_OWN_OPACITY 0x100       /* timer is the opacity of what it gives off */

/* EmitterDesc.flags */
#define EMIT_FROM_DISTANCE 0x1
#define EMIT_TURN_SOURCE 0x2
#define EMIT_WITH_SPEED 0x4
#define EMIT_TURN_SPEED 0x8
#define EMIT_ADD_VELOCITY 0x10
#define EMIT_SCALE_VELOCITY 0x40
#define EMIT_HAS_VELOCITY 0x70
#define EMIT_OWN_ANGLE 0x80             /* the particle's angle does not add its owner's */
#define EMIT_KIND_TRAIL 0x400
#define EMIT_RANDOM_FRAME 0x800
#define EMIT_SCALE_BY_SPEED 0x1000
#define EMIT_KIND_LINE 0x4000

#define NO_COLOURS NULL

/* PACK_PARTICLE_SPRITES 0 is a list of s16: the numbers of the sprites to keep loaded, with bit 15, and
 * -1 at the end */

/* What a particle looks like: the pack's PACK_PARTICLE n */
typedef struct ParticleDesc {
    u8 kind;                    /* 0x00 */
    u8 movement;                /* 0x01 */
    u16 flags;                  /* 0x02 */
    s16 textureId;              /* 0x04  a texture's or a sprite's number, -1: none */
    s16 frameStep;              /* 0x06 */
    s16 lifetime;               /* 0x08  for a trail: how many points it may have */
    union {
        s16 lifetimeRandom;
        struct {
            u16 type : 6;       /* a line: 1 upright, 2 along z, else along x */
            u16 dsc_A : 6;
            u16 pad : 4;
        } line;
    } u;                        /* 0x0A */
    u8 opacity;                 /* 0x0C */
    u8 opacityTarget;           /* 0x0D */
    s16 opacityTimer;           /* 0x0E  ticks before the opacity moves to its target */
    f32 scale;                  /* 0x10 */
    u8 r, g, b, a;              /* 0x14 */
} ParticleDesc;

/* How an emitter works: the pack's PACK_EMITTER n. The fields from random on are how far each value may be off;
 * randomFlags says which are used */
typedef struct EmitterDesc {
    s32 flags;                  /* 0x00 */
    f32 x, y, z;                /* 0x04 */
    f32 distance;               /* 0x10  from the emitter's place, along its source angle */
    s16 sourceYaw;              /* 0x14 */
    s16 sourcePitch;            /* 0x16 */
    s16 sourceRoll;             /* 0x18 */
    s16 sourcePeriod;           /* 0x1A  the angle turns after that many particles */
    s16 sourceYawStep;          /* 0x1C */
    s16 sourcePitchStep;        /* 0x1E */
    s16 emd_20;                 /* 0x20 */
    s16 speedYaw;               /* 0x22 */
    s16 speedPitch;             /* 0x24 */
    s16 speedRoll;              /* 0x26 */
    s16 speedPeriod;            /* 0x28 */
    s16 speedYawStep;           /* 0x2A */
    s16 speedPitchStep;         /* 0x2C */
    s16 speedRollStep;          /* 0x2E */
    f32 velX, velY, velZ;       /* 0x30 */
    f32 speed;                  /* 0x3C  along its speed angle */
    s16 interval;               /* 0x40 */
    s16 count;                  /* 0x42  given off each time */
    s16 yaw, pitch, roll;       /* 0x44 */
    s16 spinYaw, spinPitch, spinRoll; /* 0x4A */
    f32 scale;                  /* 0x50 */
    f32 scaleVel;               /* 0x54 */
    f32 forwardSpeed;           /* 0x58 */
    s32 randomFlags;            /* 0x5C */
    s32 distanceRandom;         /* 0x60 */
    s16 sourceYawRandom;        /* 0x64 */
    s16 sourcePitchRandom;      /* 0x66 */
    s16 emd_68;                 /* 0x68 */
    s16 speedYawRandom;         /* 0x6A */
    s16 speedPitchRandom;       /* 0x6C */
    s16 emd_6E;                 /* 0x6E */
    s32 speedRandom;            /* 0x70 */
    s32 velXRandom, velYRandom, velZRandom; /* 0x74 */
    s16 yawRandom, pitchRandom, rollRandom; /* 0x80 */
    s16 spinYawRandom, spinPitchRandom, spinRollRandom; /* 0x86 */
    s32 scaleRandom;            /* 0x8C */
    s32 scaleVelRandom;         /* 0x90 */
    s32 forwardSpeedRandom;     /* 0x94 */
    u8 rRandom, gRandom, bRandom, aRandom; /* 0x98 */
    ColourCycle *colours;       /* 0x9C  taken in turn; NO_COLOURS; a shared asset */
} EmitterDesc;

struct Particle;

/* One of an object's emitters, at Object.particleEmitters */
typedef struct ParticleEmitter {
    const EmitterDesc *desc;
    s16 flags;
    u8 count;                   /* particles since the last turn; points in the trail; or opacity */
    u8 count2;                  /* the same for the speed angle; the most points */
    s16 particleId;
    s16 timer;
    union {
        struct {
            Vec3s source;       /* angles */
            Vec3s speed;
        } angles;
        struct {
            struct Particle **points;
            s16 sourceYaw;
            s16 sourcePitch;
            s16 speedYaw;
            s16 speedPitch;
        } trail;
        Vec3f place;            /* a line: where its middle is now */
    } u;
    s16 x, y, z;                /* from its owner */
    s16 colour;                 /* the last one taken of desc->colours */
} ParticleEmitter;

#define EMITTERS(obj) ((obj)->particleEmitters)

/* A particle's own small model */
typedef struct ParticleModel {
    Texture *texture;
    s16 vertexCount;
    s16 triangleCount;
    Vertex *vertices;
    Triangle *triangles;        /* its own, or the ones all lines or all trails share */
} ParticleModel;

/* A particle. It starts as an Object does and is kept in the same lists: its fields as far as
 * behaviorId lie where the object's do */
typedef struct Particle {
    Transform trans;
    s16 frame;
    s16 frameStep;
    u32 serial;                 /* as Object.serial: objectNewSerial gives it one */
    Vec3f vel;
    f32 scaleVel;
    s16 kind;                   /* 0: free */
    s16 cell;
    f32 ptc_30;
    f32 ptc_34;
    u8 ptc_38;
    u8 movement;
    s16 lifetime;               /* ticks */
    Object *owner;
    s32 flags;
    union {
        ParticleModel *model;
        Sprite *sprite;
    } u;
    s16 behaviorId;             /* -1 */
    s16 brightness;
    Vec3f local;                /* where it is, from its owner */
    union {
        f32 forwardSpeed;
        ParticleEmitter *emitter; /* a line */
    } from;
    s16 opacity;                /* 8.8 fixed */
    s16 opacityVel;
    s16 opacityTimer;
    s16 spinYaw, spinPitch, spinRoll;
    union {
        f32 gravity;
        struct {
            u8 built;           /* how many of its two ends are there */
            s8 type;
        } line;
    } more;
    struct { u8 r, g, b, a; } colour;
} Particle;

#define PARTICLE_AS_OBJECT(a, b) \
    _Static_assert(offsetof(Particle, a) == offsetof(Object, b), "a particle starts as an object does")
PARTICLE_AS_OBJECT(frame, animFrame);
PARTICLE_AS_OBJECT(serial, serial);
PARTICLE_AS_OBJECT(cell, cell);
PARTICLE_AS_OBJECT(ptc_30, cameraDistance);
PARTICLE_AS_OBJECT(ptc_34, radius);
PARTICLE_AS_OBJECT(ptc_38, cutMark);
PARTICLE_AS_OBJECT(owner, owner);
PARTICLE_AS_OBJECT(behaviorId, behaviorId);
#undef PARTICLE_AS_OBJECT

/* A point of a trail */
typedef struct TrailParticle {
    Particle p;
    ParticleEmitter *emitter;   /* NULL once the trail is gone */
    u8 index;                   /* its place in the emitter's points */
    s8 built;                   /* its vertices are made for this tick */
} TrailParticle;

/* The memory of the particles of one kind */
typedef struct ParticlePool {
    u8 *memory;                 /* max of Particle, or of TrailParticle */
    size_t size;                /* of one */
    ParticleModel *models;      /* one for each; NULL for sprites */
    s32 count;                  /* in use */
    s32 max;
} ParticlePool;

extern s32 gParticleSkipOff;            /* only ever 0 */
extern s32 gParticleDescCount;
extern const ParticleDesc **gParticleDescs;
extern s32 gEmitterDescCount;
extern const EmitterDesc **gEmitterDescs;
extern u32 gParticleColour;             /* red in the high byte, then green, blue, alpha; 0: the description's */
extern f32 gParticleGravity[8];
extern s32 gParticleOpacityScale;       /* 256 is as described */
extern Triangle gLineTriangles[5];      /* of all lines; the last is a line's with one end yet */
extern Triangle gTrailTriangles[8];
extern s32 gParticleTexturesTurn;       /* emitters.c: their texture coordinates follow on from the last tick's */

/* one vertex of a line or a trail; its place is cut to a whole number */
static inline void particleVertex(Vertex *vertex, f32 x, f32 y, f32 z, u8 r, u8 g, u8 b, u8 a) {
    vertex->x = (s16) (s32) x;
    vertex->y = (s16) (s32) y;
    vertex->z = (s16) (s32) z;
    vertex->r = r;
    vertex->g = g;
    vertex->b = b;
    vertex->a = a;
}

#endif
