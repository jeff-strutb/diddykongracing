/* particle.h: particles and what gives them off. An object kind's header names its emitters; each
 * has a description (EmitterDesc) and gives off particles of one kind (ParticleDesc). Offsets are
 * the ROM's, read from src/effects; a field named by its offset is not explained yet.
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

#define NO_COLOURS ((ColourCycle *) -1)

/* What a particle looks like: 24 bytes */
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
            u16 unreadBits : 6; /* copied into the ribbon, never read there */
            u16 pad : 4;
        } line;
    } u;                        /* 0x0A */
    u8 opacity;                 /* 0x0C */
    u8 opacityTarget;           /* 0x0D */
    s16 opacityTimer;           /* 0x0E  ticks before the opacity moves to its target */
    f32 scale;                  /* 0x10 */
    u8 r, g, b, a;              /* 0x14 */
} ParticleDesc;

/* How an emitter works: 0xA0 bytes. The fields from random on are how far each value may be off;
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
    ColourCycle *colours;       /* 0x9C  taken in turn; NO_COLOURS; an asset's number until loaded */
} EmitterDesc;

struct Particle;

/* One of an object's emitters: 0x20 bytes, at Object.particleEmitters */
typedef struct ParticleEmitter {
    EmitterDesc *desc;          /* 0x00 */
    s16 flags;                  /* 0x04 */
    u8 count;                   /* 0x06  particles since the last turn; points in the trail; or opacity */
    u8 count2;                  /* 0x07  the same for the speed angle; the most points */
    s16 particleId;             /* 0x08 */
    s16 timer;                  /* 0x0A */
    union {
        struct {
            Vec3s source;       /* 0x0C  angles */
            Vec3s speed;        /* 0x12 */
        } angles;
        struct {
            struct Particle **points; /* 0x0C */
            s16 sourceYaw;      /* 0x10 */
            s16 sourcePitch;    /* 0x12 */
            s16 speedYaw;       /* 0x14 */
            s16 speedPitch;     /* 0x16 */
        } trail;
        Vec3f place;            /* 0x0C  a line: where its middle is now */
    } u;
    s16 x, y, z;                /* 0x18  from its owner */
    s16 colour;                 /* 0x1E  the last one taken of desc->colours */
} ParticleEmitter;

#define EMITTERS(obj) ((ParticleEmitter *) (obj)->particleEmitters)

/* A particle's own small model: 16 bytes */
typedef struct ParticleModel {
    Texture *texture;           /* 0x00 */
    s16 vertexCount;            /* 0x04 */
    s16 triangleCount;          /* 0x06 */
    Vertex *vertices;           /* 0x08 */
    Triangle *triangles;        /* 0x0C */
} ParticleModel;

/* A particle: 0x70 bytes. It starts as an Object does and is kept in the same lists */
typedef struct Particle {
    Transform trans;            /* 0x00 */
    s16 frame;                  /* 0x18 */
    s16 frameStep;              /* 0x1A */
    Vec3f vel;                  /* 0x1C */
    f32 scaleVel;               /* 0x28 */
    s16 kind;                   /* 0x2C  0: free */
    s16 cell;                   /* 0x2E */
    f32 ptc_30;                 /* 0x30 */
    f32 unreadValue;            /* 0x34  cleared, never read */
    u8 unreadFlag;              /* 0x38  cleared, never read */
    u8 movement;                /* 0x39 */
    s16 lifetime;               /* 0x3A */
    Object *owner;              /* 0x3C */
    s32 flags;                  /* 0x40 */
    union {
        ParticleModel *model;
        Sprite *sprite;
    } u;                        /* 0x44 */
    s16 behaviorId;             /* 0x48  -1 */
    s16 brightness;             /* 0x4A */
    Vec3f local;                /* 0x4C  where it is, from its owner */
    union {
        f32 forwardSpeed;
        ParticleEmitter *emitter; /* a line */
    } from;                     /* 0x58 */
    s16 opacity;                /* 0x5C  8.8 fixed */
    s16 opacityVel;             /* 0x5E */
    s16 opacityTimer;           /* 0x60 */
    s16 spinYaw, spinPitch, spinRoll; /* 0x62 */
    union {
        f32 gravity;
        struct {
            u8 built;           /* how many of its two ends are there */
            u8 pad;
            s8 type;
            s8 unread;          /* set, never read */
        } line;
    } more;                     /* 0x68 */
    union {
        u32 word;
        struct { u8 r, g, b, a; } c;
    } colour;                   /* 0x6C */
} Particle;

/* A point of a trail: 0x78 bytes */
typedef struct TrailParticle {
    Particle p;                 /* 0x00 */
    ParticleEmitter *emitter;   /* 0x70 */
    u8 index;                   /* 0x74  its place in the emitter's points */
    u8 buffer;                  /* 0x75  which eight of its sixteen vertices */
    u8 type;                    /* 0x76 */
    s8 built;                   /* 0x77  its vertices are made for this frame */
} TrailParticle;

extern s32 gTriParticleCount;           /* 0x800E2CA0 */
extern s32 gTriParticlesFull;
extern Particle *gTriParticles;
extern s32 gQuadParticleCount;
extern s32 gQuadParticlesFull;
extern Particle *gQuadParticles;
extern s32 gSpriteParticleCount;
extern s32 gSpriteParticlesFull;
extern Particle *gSpriteParticles;
extern s32 gLineParticleCount;
extern s32 gLineParticlesFull;
extern Particle *gLineParticles;
extern s32 gTrailParticleCount;
extern s32 gTrailParticlesFull;
extern TrailParticle *gTrailParticles;
extern s32 gParticleSkipOff;                  /* only ever 0 */
extern Vertex *gParticleVertices;
extern Triangle *gParticleTriangles;
extern s32 gParticleDescCount;
extern s32 *gParticleDescData;
extern ParticleDesc **gParticleDescs;
extern s32 gEmitterDescCount;
extern s32 *gEmitterDescData;
extern EmitterDesc **gEmitterDescs;
extern s32 gParticleColour;
extern f32 gParticleGravity[8];
extern s32 gTriParticleMax;
extern s32 gQuadParticleMax;
extern s32 gSpriteParticleMax;
extern s32 gLineParticleMax;
extern s32 gTrailParticleMax;
extern s32 gParticleOpacityScale;
extern s32 gParticleRate;               /* 0x80127C80 */

/* src/effects/particlesetup.c */
void particlesFree(void);
void particlesFreeAll(void);
void particleFreeSprites(void);
void particleFreePools(void);
void particleFreeMeshes(void);
void emittersFree(void);
void emittersInit(void);
void particlesInit(s32 triangles, s32 quads, s32 sprites, s32 lines, s32 trails);
void particleMakeTriangle(ParticleModel *model, Vertex **vertex, Triangle **triangle);
void particleMakeQuad(ParticleModel *model, Vertex **vertex, Triangle **triangle);
void particleMakeLine(ParticleModel *model, Vertex **vertex, Triangle **triangle);
void particleMakeTrail(ParticleModel *model, Vertex **vertex, Triangle **triangle);
void particleFitTriangle(Particle *p);
void particleFitQuad(Particle *p);

/* src/effects/emitters.c */
void emitterChange(ParticleEmitter *emitter, s32 descId, s32 particleId, s16 x, s16 y, s16 z);
void emitterSetDefault(ParticleEmitter *emitter, s32 descId, s32 particleId);
void emitterSet(ParticleEmitter *emitter, s32 descId, s32 particleId, s16 x, s16 y, s16 z);
void emittersScrollTextures(s32 updateRate);
void emitterStart(Object *obj, s32 index);
void emitterStop(Object *obj, s32 index);
void emittersUpdateRacer(Object *obj, s32 updateRate);
void emittersUpdate(Object *obj, s32 updateRate);
void emitterEmit(Object *obj, ParticleEmitter *emitter);

/* src/effects/particlemake.c */
void particleSetVelocity(Particle *p, Object *obj, ParticleEmitter *emitter, EmitterDesc *desc);
void particleSetPlace(Particle *p, Object *obj, ParticleEmitter *emitter, EmitterDesc *desc);
Particle *particleMakePoint(Object *obj, ParticleEmitter *emitter);
Particle *particleMakeRibbon(Object *obj, ParticleEmitter *emitter);
Particle *particleMake(Object *obj, ParticleEmitter *emitter);
Particle *particleAlloc(s32 kind);
void particleFree(Particle *p);
void emitterFreeTrail(ParticleEmitter *emitter);

/* src/effects/particlemotion.c */
void particleUpdate(Particle *p, s32 updateRate);
void particleLeaveTrail(TrailParticle *p);
void particleUpdateLine(Particle *p);
void particleAnimate(Particle *p);
void particleMoveFromOwner(Particle *p);
void particleMoveAtArm(Particle *p);
void particleMovePushed(Particle *p);
void particleMoveFree(Particle *p);
void particleMoveForward(Particle *p);

/* src/effects/particledraw.c */
void particlesDrawLate(Gfx **dList, Mtx **mtx, Vertex **vtx);
void particleDraw(Particle *p, Gfx **dList, Mtx **mtx, Vertex **vtx, s32 skipFlags);
void particleBuildTrail(TrailParticle *p);

#endif
