/* racerWorld.cpp: how a racer meets the world around it: put back on the course, water and streams under it, the blows
   against walls with their sparks and sounds, its height above the ground, winds, and which way it takes at a fork. */
#include "ds.h"

extern "C" {
#include "nitro.h"
#include "random.h"

#define NO_GROUND ((fx32) 0x90000000)
#define FULL_TURN_MASK 0xFFFFF
#define WALL_NOT_SOLID 8                        /* in the flags of a triangle: no blow, no sparks */

typedef struct Racer Racer;

typedef struct {
    u8 pad00[8];
    Vec pos;                                    /* 08 */
    u8 pad14[4];
    s32 angle;                                  /* 18 */
    u8 pad1C[8];
    s32 character;                              /* 24 */
    u8 pad28[4];
    s32 driver;                                 /* 2C: 2 for one that only follows */
} RacerSetup;

typedef struct { u8 pad00[0x10]; s32 number; } PathPlace;

typedef struct { u8 pad00[4]; Vec pos; } PathSpot;
typedef struct { Vec normal; fx32 distance; } Plane;

/* a fork of the course: a node has a list of the ways that begin there */
typedef struct PathWay {
    struct PathWay *next;                       /* 00 */
    Vec pos;                                    /* 04 */
    u32 number;                                 /* 10 */
} PathWay;
typedef struct { u8 pad00[0x50]; PathWay *ways; u8 pad54[8]; } PathNode;        /* 5C */

/* sparks that fly from one place */
typedef struct {
    u8 pad00[0xC8];
    Vec wind;                                   /* C8: added to the speed of each as it begins */
    u8 padD4[4];
    fx32 radius;                                /* D8: of the ball they begin in */
    fx32 flatness;                              /* DC: of that ball */
    fx32 startSpeed;                            /* E0 */
    u16 colour, tipColour;                      /* E4 */
    s32 width;                                  /* E8 */
} Sparks;

/* the triangle that was touched */
typedef struct { u8 pad00[8]; Vec16 normal; u8 pad0E[0x22]; s32 flags; } Wall;

typedef struct Sounding Sounding;
struct Sounding { virtual void v00(); virtual void v04(); virtual void stop(); };

struct Racer {
    virtual void v00(); virtual void v04(); virtual void v08(); virtual void v0C();
    virtual void v10(); virtual void v14(); virtual void v18(); virtual void v1C();
    virtual void v20(); virtual void v24(); virtual void v28(); virtual void v2C();
    virtual void v30(); virtual void v34(); virtual void v38(); virtual void v3C();
    virtual void v40(); virtual void v44(); virtual void v48(); virtual void v4C();
    virtual void v50(); virtual void v54(); virtual void v58();
    virtual void setState(s32 state);           /* +5C */
    virtual void v60(); virtual void v64(); virtual void v68(); virtual void v6C(); virtual void v70();
    virtual s32 getLane();                      /* +74 */
    virtual void v78(); virtual void v7C(); virtual void v80(); virtual void v84(); virtual void v88();
    virtual void initPath();                    /* +8C */
    u8 pad004[0xC];
    s32 player;                                 /* 010 */
    u8 pad014[0xC];
    Vec pos;                                    /* 020 */
    u8 pad02C[0x5E];
    u16 node;                                   /* 08A */
    u8 pad08C[0x1D];
    u8 finished;                                /* 0A9 */
    u8 pad0AA[0x12];
    RacerSetup *setup;                          /* 0BC */
    u8 pad0C0;
    u8 frozen;                                  /* 0C1 */
    u8 inStream;                                /* 0C2 */
    u8 pad0C3[0x31];
    fx32 speed;                                 /* 0F4 */
    u8 pad0F8[0x60];
    Vec velocity;                               /* 158 */
    fx32 heading, pitch;                        /* 164 */
    u8 pad16C[0x3C];
    s32 turnedBy;                               /* 1A8: how far it is thrown round */
    u8 pad1AC[0x30];
    PathPlace *place;                           /* 1DC */
    u8 pad1E0[4];
    s32 nextNode;                               /* 1E4 */
    u8 pad1E8[0x60];
    Sparks *sparks;                             /* 248 */
    u8 pad24C[0x3C];
    s32 blinkTime;                              /* 288 */
    u8 pad28C[0x2EC];
    fx32 turnLeft;                              /* 578: what a blow has left of turning */
    fx32 pitchLeft;                             /* 57C */
    s8 wheelsOnGround;                          /* 580 */
    s8 wheelsOnWater;                           /* 581 */
    u8 pad582[0xDC];
    s16 magnetAura;                             /* 65E: the item with which it pulls, -1 none */
    s16 aimedItem;                              /* 660: with the racer below, an item under way; -1 none */
    u8 pad662[0xE];
    s32 magnetState;                            /* 670 */
    s32 aimedRacer;                             /* 674 */
    u8 pad678[0x15C];
    u8 hidden;                                  /* 7D4 */
    u8 pad7D5[3];
    s32 scrapeSound;                            /* 7D8 */
    u32 scrapeTime;                             /* 7DC */
    u8 pad7E0[6];
    u8 hasVoice;                                /* 7E6 */
    u8 pad7E7[0x11];
    s32 itemLevel, item;                        /* 7F8 */
    Sounding *volatile carried;                 /* 800: read anew each time */
    u8 pad804[8];
    fx32 boost;                                 /* 80C */
    u8 pad810[0x20];
    s32 thrown;                                 /* 830: 0 to 1 thrown aside, to 2 coming back */
    u8 pad834[0x5C];
    u8 hasBalloon;                              /* 890 */
    u8 pad891[0xB];
    s32 state;                                  /* 89C */
    fx32 blow;                                  /* 8A0 */
};

/* a box of water */
typedef struct { u8 pad00[8]; Vec pos, size; } Water;

typedef struct { u8 pad00[0x24]; Water *water; } Scene;         /* water: -1 before it has been looked for */

typedef struct { Racer *(*getTarget)(void *self); } CameraVt;
typedef struct Camera Camera;
struct Camera { virtual Racer *getTarget(); };
typedef struct { Camera *current; } Cameras;

typedef struct { u8 pad00[4]; void *collision; } Track;

/* where a line meets the ground */
typedef struct {
    void *filter;                               /* 00 */
    u8 pad04[4];
    s64 part;                                   /* 08: of the line */
    u8 pad10[0x38];
} GroundHit;                                    /* 48 */

extern u32 gFrame;                          /* the frame counter */
extern Cameras *gCameras;
extern void *gSetups;                        /* the objects the level was built of */
extern Scene *gScene;
extern s32 gLevel;                          /* the scene */
extern Track *gGround;
extern void *gCoursePath;                        /* the course */
extern void *gTrack;                        /* the ground */
extern Random gRandom;
extern Racer *gRacers[8];

BOOL areaTreeHitLine(void *collision, Vec *from, Vec *to, GroundHit *hit);
void surfaceHitsInit(GroundHit *hit, s32 count, void (*filter)(void));
void vecZero(Vec *v);
fx32 vecToUnit(const Vec *v, Vec *out);
s32 vecLongestAxis(const Vec *v);
fx32 fxSinCos(fx32 angle, fx32 *sin);
fx32 fxAtan2(fx32 y, fx32 x);
BOOL sceneIsTajRace(s32 scene);
void surfaceTestWheel(void);
fx32 trackPartsGetWater(void *ground, fx32 x, fx32 z, fx32 low, fx32 high);
Water *spawnerFindFirst(void *objects, s32 kind);
Water *spawnerGetNextOf(void *objects, Water *after, s32 kind);
fx32 fxClamp(fx32 x, fx32 low, fx32 high);
void rumbleStartHard(s32 strength, s32 kind);
void rumbleStartLight(s32 strength, s32 kind);
void rumbleStartShort(s32 strength, s32 kind);
s32 soundPlaySimple(s16 sound, s32 volume, u8 priority, s32 x);
void soundStop(s32 sound);
fx32 soundGetVolumeFrom(fx32 volume, Vec *from, Camera *camera);
void streaksAdd(Sparks *self, s32 count);
void racerEndShield(Racer *self);
void racerEndAura(Racer *self, s32 item);
void racerPlaceOnGround(Racer *self, fx32 x, fx32 y, fx32 z, s32 angle, s32 how);
void racerResetView(Racer *self);
PathNode *coursePathGetNodes(void *path);
s32 coursePathGetCount(void *path);
s32 coursePathNext(void *path, s32 node);
s32 coursePathPrevious(void *path, s32 node);
PathSpot *coursePathFindItem(void *path, s32 node, s32 lane);
void coursePathPlaneAlong(void *path, s32 from, s32 to, Plane *plane);
void placedSetPos(void *self, fx32 x, fx32 y, fx32 z);
s32 playersGetLocal(void);
void vecMultAdd64(s64 s, const Vec *v, const Vec *add, Vec *out);
void vecScale(fx32 s, const Vec *v, Vec *out);

s32 characterRandomVoice(s32 character, s32 kind);
void racerScrape(Racer *self);

static inline void vecSet(Vec *v, fx32 x, fx32 y, fx32 z) {
    v->x = x;
    v->y = y;
    v->z = z;
}

static inline BOOL playerIsLocal(s32 player) {
    s32 local = playersGetLocal();
    return local == player ? TRUE : FALSE;
}

/* a floor that is touched from below counts as no wall */
static inline BOOL wallIsRoof(const Wall *wall, const Vec *normal) {
    BOOL roof = FALSE;
    if (vecLongestAxis(normal) == 1 && wall->normal.y < 0)
        roof = TRUE;
    return roof;
}

static inline BOOL wallIsSoft(const Wall *wall) {
    return (wall->flags & WALL_NOT_SOLID) ? TRUE : FALSE;
}

static inline void sparksSetWind(Sparks *self, fx32 x, fx32 y, fx32 z) {
    self->wind.x = x;
    self->wind.y = y;
    self->wind.z = z;
}

/* @implements main:0203C3C4 ds racerPutBack
   back on the course at its last node, looking along it; without a course where it started */
void racerPutBack(Racer *self, s32 how) {
    s32 from, to;
    PathSpot *spot;
    Plane way;

    if (coursePathGetCount(gCoursePath) == 0) {
        RacerSetup *setup = self->setup;
        racerPlaceOnGround(self, setup->pos.x, setup->pos.y, setup->pos.z, -(setup->angle & FULL_TURN_MASK), 0);
        return;
    }
    if (sceneIsTajRace(gLevel) && !self->finished) {
        from = coursePathPrevious(gCoursePath, self->nextNode);
        to = self->nextNode;
    } else {
        from = self->node;
        to = coursePathNext(gCoursePath, from);
    }
    spot = coursePathFindItem(gCoursePath, from, self->getLane());
    coursePathPlaneAlong(gCoursePath, from, to, &way);
    vecSet(&way.normal, -way.normal.z, 0, way.normal.x);
    racerPlaceOnGround(self, spot->pos.x, spot->pos.y, spot->pos.z, fxAtan2(way.normal.x, -way.normal.z), how);
    if (self->setup->driver == 2)
        self->initPath();
}

/* @implements main:0203C4B0 ds racerGetStream
   the push of the stream it is in; low in the water it is lifted besides. The softer lift near the surface is worked
   out and not used */
void racerGetStream(Racer *self, Vec *push) {
    Vec stream;

    vecZero(push);
    if (self->inStream) {
        vecSet(&stream, -0x59, 0, 0xFFF);
        vecScale(0x1D0, &stream, &stream);
        if (self->pos.y < 0x1380 && self->velocity.y < 0x2D00) {
            fx32 depth = 0x1380 - self->pos.y;
            if (depth < 0x800)
                FX_MulFunc(0xCCD, FX_Div(depth, 0x800));
            vecSet(push, 0, 0xCCD, 0);
        }
        if (self->pos.y >= 0x300)
            VEC_Add(push, &stream, push);
    }
}

/* @implements main:0203C538 ds racerHitWall
   a hard blow against a wall: a cry, the state of one that was hit, and many sparks */
void racerHitWall(Racer *self, Wall *wall, Vec *velocity, fx32 speed, Vec *at, fx32 depth) {
    Vec normal;
    Vec place;
    fx32 against;
    BOOL roof;
    long soft;

    normal.x = wall->normal.x;
    normal.y = wall->normal.y;
    normal.z = wall->normal.z;
    if (!self->sparks)
        return;
    against = VEC_DotProduct(velocity, &normal);
    if (speed <= 0x2000 || against >= -0xB50 || self->state == 4)
        return;
    if (self->hasVoice && playerIsLocal(self->player)) {
        fx32 volume = soundGetVolumeFrom(0x1000, &self->pos, gCameras->current);
        if (volume > 0)
            soundPlaySimple(characterRandomVoice(self->setup->character, 1), volume, 3, 0);
    }
    self->setState(4);
    self->blow = FX_MulFunc(speed, 0x800);
    roof = vecLongestAxis(&normal) == 1 && wall->normal.y < 0;
    soft = wallIsSoft(wall);
    if (!roof && !soft) {
        s32 count = (s32) ((s64) speed * 0x6000 >> 24);
        if (count > 26)
            count = 26;
        VEC_MultAdd(-(depth >> 1), &normal, at, &place);
        placedSetPos(self->sparks, place.x, place.y + 0x333, place.z);
        self->sparks->colour = 0x17FF;
        self->sparks->tipColour = 0x7FFF;
        sparksSetWind(self->sparks, 0, 0x200, 0);
        self->sparks->radius = 0x333;
        self->sparks->flatness = 0x2800;
        self->sparks->startSpeed = 0x19A;
        self->sparks->width = 0x66;
        streaksAdd(self->sparks, count + 1);
    }
}

/* @implements main:0203C6C8 ds racerRubWall
   along a wall: a few sparks, the rumble after the speed, and the scraping */
void racerRubWall(Racer *self, Wall *wall, fx32 depth, Vec *at) {
    Vec place;
    Vec normal;
    bool roof;
    BOOL soft;
    fx32 speed;
    s32 count, player;

    vecSet(&normal, wall->normal.x, wall->normal.y, wall->normal.z);
    roof = FALSE;
    if (vecLongestAxis(&normal) == 1 && wall->normal.y < 0)
        roof = TRUE;
    soft = (wall->flags & WALL_NOT_SOLID) ? TRUE : FALSE;
    speed = VEC_Mag(&self->velocity);
    count = speed * 0x14CD >> 24;
    if (!soft && count >= 1 && self->sparks && !roof) {
        VEC_MultAdd(-depth, &normal, at, &place);
        placedSetPos(self->sparks, place.x, place.y + 0x333, place.z);
        self->sparks->colour = 0x17FF;
        self->sparks->tipColour = 0x7FFF;
        sparksSetWind(self->sparks, 0, 0x100, 0);
        self->sparks->radius = 0x19A;
        self->sparks->flatness = 0x2800;
        self->sparks->startSpeed = 0xA4;
        self->sparks->width = 0x29;
        streaksAdd(self->sparks, randomBelow(&gRandom, count) + 1);
        player = self->player;
        if (player == playersGetLocal() && self->setup->driver != 2) {
            if (speed > 0x4000)
                rumbleStartHard(0x19A, 1);
            else if (speed > 0x2000)
                rumbleStartLight(0x19A, 2);
            else if (speed > 0x1000)
                rumbleStartShort(0x19A, 3);
        }
    }
    if (!roof && !soft)
        racerScrape(self);
}

/* @implements main:0203C864 ds racerTurnFromBlow
   a fifth of the turning a blow has left goes into the heading and the pitch each frame, and it dies away */
void racerTurnFromBlow(Racer *self) {
    if (self->turnLeft != 0 || self->pitchLeft != 0) {
        if (self->speed > 0x300) {
            fx32 by = FX_MulFunc(self->turnLeft, 0x333);
            self->turnLeft = FX_MulFunc(self->turnLeft, 0xCCD);
            self->heading += by;
            by = FX_MulFunc(self->pitchLeft, 0x333);
            self->pitchLeft = FX_MulFunc(self->pitchLeft, 0xCCD);
            self->pitch += by;
        } else {
            self->turnLeft = 0;
            self->pitchLeft = 0;
        }
    }
}

/* @implements main:0203C8E8 ds racerFindWater
   the surface of the water it is in, the highest if there are more; else of water it is above or below. None while a
   wheel stands on the ground or on water */
BOOL racerFindWater(Racer *self, fx32 *height) {
    Water *water, *first, *best;
    Vec centre, half, low, high;

    if (!self->wheelsOnGround && !self->wheelsOnWater) {
        Scene *scene = gScene;
        best = NULL;
        first = scene->water;
        if (first == (Water *) -1) {
            first = spawnerFindFirst(gSetups, 0xB7);
            scene->water = first;
        }
        *height = 0;
        if (first) {
            for (water = first; water; water = spawnerGetNextOf(gSetups, water, 0xB7)) {
                vecSet(&centre, water->pos.x, water->pos.y, water->pos.z);
                vecSet(&half, FX_MulFunc(water->size.x, 0x800), FX_MulFunc(water->size.y, 0x800), FX_MulFunc(water->size.z, 0x800));
                VEC_Add(&centre, &half, &high);
                VEC_Subtract(&centre, &half, &low);
                if (self->pos.x >= low.x && self->pos.x <= high.x && self->pos.y >= low.y && self->pos.y <= high.y &&
                    self->pos.z >= low.z && self->pos.z <= high.z) {
                    if (!best || high.y > *height) {
                        best = water;
                        *height = high.y;
                    }
                }
            }
        }
        if (best)
            return TRUE;
        if (first) {
            for (; first; first = spawnerGetNextOf(gSetups, first, 0xB7)) {
                vecSet(&centre, first->pos.x, first->pos.y, first->pos.z);
                vecSet(&half, FX_MulFunc(first->size.x, 0x800), FX_MulFunc(first->size.y, 0x800), FX_MulFunc(first->size.z, 0x800));
                VEC_Add(&centre, &half, &high);
                VEC_Subtract(&centre, &half, &low);
                if (self->pos.x >= low.x && self->pos.x <= high.x && self->pos.z >= low.z && self->pos.z <= high.z) {
                    *height = high.y;
                    return TRUE;
                }
            }
        }
    }
    return FALSE;
}

/* @implements main:0203CA68 ds racerGetHeight
   how far it is to the ground below: first along a line, then from the height of the ground; FX32_MAX when there is none */
fx32 racerGetHeight(Racer *self, fx32 down, fx32 up) {
    GroundHit hit;
    Vec from = self->pos;
    Vec to = self->pos;
    Vec at, way;
    fx32 ground;
    BOOL met;

    from.y += up;
    to.y -= down;
    surfaceHitsInit(&hit, 1, surfaceTestWheel);
    met = areaTreeHitLine(gGround->collision, &from, &to, &hit);
    ground = trackPartsGetWater(gTrack, from.x, from.z, NO_GROUND, FX32_MAX);
    if (met) {
        VEC_Subtract(&to, &from, &way);
        vecMultAdd64(hit.part, &way, &from, &at);
        return VEC_Distance(&self->pos, &at);
    }
    if (ground != NO_GROUND) {
        ground = self->pos.y - ground;
        if (ground <= 0)
            return FX32_MAX;
    } else {
        ground = FX32_MAX;
    }
    return ground;
}

/* @implements main:0203CB20 ds racerScrape
   the sound along a wall, for the racer that is steered here: begun anew after 8 frames */
void racerScrape(Racer *self) {
    s32 player = self->player;
    if (player == playersGetLocal()) {
        fx32 volume = FX_MulFunc(soundGetVolumeFrom(0x1000, &self->pos, gCameras->current), 0x548);
        if (self->scrapeSound == 0) {
            if (gFrame - self->scrapeTime > 8) {
                self->scrapeSound = soundPlaySimple(0xCB, volume, 3, 0);
                self->scrapeTime = gFrame;
            }
        } else {
            soundStop(self->scrapeSound);
            self->scrapeSound = 0;
        }
    }
}

/* @implements main:0203CB94 ds racerBlink
   after a hit it is not to be seen for two frames of four */
void racerBlink(Racer *self) {
    if ((self->blinkTime > 0 || self->frozen) && (gFrame & 2) == 2 && !self->frozen)
        self->hidden = TRUE;
    else
        self->hidden = FALSE;
}

/* @implements main:0203CBD8 ds racerDropItem
   what it carries is gone, and is told so */
void racerDropItem(Racer *self) {
    self->item = 0;
    self->itemLevel = 0;
    if (self->carried)
        self->carried->stop();
}

/* @implements main:0203CC04 ds racerClearItems
   ends the three items it has out and the one it aims at another racer, and gives the camera back */
void racerClearItems(Racer *self) {
    for (s32 i = 0; i < 3; i++)
        racerEndAura(self, i);
    if (self->aimedRacer != -1 && self->aimedItem != -1 && gRacers[self->aimedRacer])
        racerEndAura(gRacers[self->aimedRacer], self->aimedItem);
    self->magnetState = 0;
    self->magnetAura = -1;
    racerEndShield(self);
    self->thrown = 0;
    self->turnedBy = 0;
    {
        Camera *camera = gCameras->current;
        if (camera && camera->getTarget() == self)
            racerResetView(self);
    }
}

/* @implements main:0203CC84 ds racerGetPlace
   the number of the piece of the course it is on, -1 without one */
s32 racerGetPlace(Racer *self) {
    if (self->place)
        return self->place->number;
    return -1;
}

/* @implements main:0203CC98 ds racerSetHasBalloon
   a golden balloon was taken: it sounds, above other sounds for the racer that is steered here */
void racerSetHasBalloon(Racer *self, u8 on) {
    if (!self->hasBalloon && on == 1) {
        s32 player, local;
        fx32 volume = soundGetVolumeFrom(0x1000, &self->pos, gCameras->current);
        if (volume) {
            player = self->player;
            local = playersGetLocal();
            soundPlaySimple(0x23, volume, local == player ? 4 : 2, 0);
        }
    }
    self->hasBalloon = on;
}

/* @implements main:0203CCEC ds racerEndBoost
   lets a boost run out in the next frame */
void racerEndBoost(Racer *self) {
    if (self->boost != 0)
        self->boost = 1;
}

/* @implements main:0203CD00 ds racerChooseWay
   of the ways that leave a node of the course, with numbers from low to high, the one most nearly ahead */
PathWay *racerChooseWay(Racer *self, s32 node, u32 low, u32 high) {
    PathWay *ways[8];
    Vec ahead;
    Vec place, way;
    Mtx33 turn;
    fx32 sin;
    s32 best, count;
    fx32 most;
    PathWay *w;
    fx32 cos;

    w = coursePathGetNodes(gCoursePath)[node].ways;
    count = 0;
    for (; w; w = w->next) {
        if (w->number >= low && w->number <= high)
        {
            ways[count] = w;
            count++;
        }
    }
    best = 0;
    most = -0x1000;
    vecSet(&ahead, 0, 0, -0x1000);
    cos = fxSinCos(-self->heading, &sin);
    MTX_RotY33_(&turn, sin, cos);
    MTX_MultVec33(&ahead, &turn, &ahead);
    for (s32 i = 0; i < count; i++) {
        fx32 part;
        vecSet(&place, ways[i]->pos.x, ways[i]->pos.y, ways[i]->pos.z);
        VEC_Subtract(&place, &self->pos, &way);
        vecToUnit(&way, &way);
        part = fxClamp(VEC_DotProduct(&ahead, &way), -0x1000, 0x1000);
        if (part >= most) {
            most = part;
            best = i;
        }
    }
    return ways[best];
}

/* @implements main:0203CDCC ds racerGetWind
   scene 7E alone has winds, in three boxes; a racer with a wheel on water feels the mean of those it stands in */
void racerGetWind(Racer *self, Vec *push) {
    Vec low[10];
    Vec high[10];
    Vec way[10];
    fx32 power[10];
    s32 felt, count;

    felt = 0;
    count = 0;
    vecZero(push);
    for (s32 i = 0; i < 10; i++)
        power[i] = 0x1000;
    if (self->wheelsOnWater) {
        if (gLevel == 0x7E) {
            vecSet(&low[0], -0x4AD05, 0, -0x36ABD);
            vecSet(&high[0], -0x4235A, 0, -0x11735);
            vecSet(&way[0], 0x97, 0, -0x177C);
            vecSet(&low[1], -0x4733F, 0, -0x3A203);
            vecSet(&high[1], 0x2E75C, 0, -0x25260);
            vecSet(&way[1], 0x4CD, 0, -0x15);
            vecSet(&low[2], 0x1793F, 0, -0x37F6C);
            vecSet(&high[2], 0x2E623, 0, -0x25DA9);
            vecSet(&way[2], 0x4CD, 0, -0x15);
            count = 3;
        }
        for (s32 i = 0; i < count; i++) {
            if (self->pos.x > low[i].x && self->pos.x < high[i].x && self->pos.z > low[i].z && self->pos.z < high[i].z) {
                Vec one = way[i];
                vecToUnit(&one, &one);
                vecScale(FX_MulFunc(0x1D0, power[i]), &one, &one);
                VEC_Add(push, &one, push);
                felt++;
            }
        }
        if (felt)
            vecScale(FX_Div(0x1000, felt << 12), push, push);
    }
}

BOOL racerIsVisible(void *self, void *view);

/* @implements main:0203CF38 ds racerPartDraw
   from the part at 0x48 to the whole: the compiler's step */
asm void racerPartDraw(void) {
    push {r2}
    ldr r2, =0xFFFFFFB8
    add r0, r2, r0
    pop {r2}
    mov r12, r2
    ldr r2, =racerIsVisible
    push {r2}
    mov r2, r12
    pop {pc}
}

}
