/* cutsceneactors.cpp: parts of a clip that are more than a model. A clip moves its parts about; one of them can be the
   player's racer, one nothing at all, and three models are drawn in a way of their own. */
#include "ds.h"
#include "cutscene.h"

extern "C" {

typedef struct { u8 pad0[0x24]; Vec pos; } ClipPart;
typedef struct { s32 f0; void *mesh; } Ground;
typedef struct { u8 pad0[0x90]; Ground *ground; } ActorClip;

/* RacerSetup.control of race.h, which knows 0 to 3; 4 is given only here */
enum { CONTROL_LOCAL = 1, CONTROL_SCENE = 4 };

struct SceneRacer {
    virtual void f00(); virtual void f04(); virtual void f08(); virtual void f0C();
    virtual void f10(); virtual void f14(); virtual void f18(); virtual void f1C();
    virtual void f20(); virtual void f24(); virtual void f28(); virtual void f2C();
    virtual void f30(); virtual void f34(); virtual void f38(); virtual void f3C();
    virtual void f40();
    virtual void draw();                            /* +44 */
    u8 pad4[0xB8];
    struct { u8 pad0[0x2C]; s32 control; } *setup;  /* BC: a RacerStart */
};

typedef struct { void *vt; } NoActor;
typedef struct { void *vt; SceneRacer *racer; } RacerActor;
typedef struct { s32 f0, f4, f8, fC; } FilmCount;
typedef struct {
    void *vt;                                       /* 0 */
    u8 pad4[0x24];
    u8 model[0x24];                                 /* 28 */
    void *file;                                     /* 4C */
    void *clip;                                     /* 50 */
    u8 pad54[0x4];
    FilmCount film;                                 /* 58: the picture that is shown */
} FilmActor;                                        /* 68 */
typedef struct {
    u8 f0[0x68];
    _Bool drawn;                                    /* 68 */
    u8 pad69[0x3];
} FlickerActor;                                     /* 6C */

typedef struct {
    s16 kind;                                       /* 0 */
    u8 pad2[0x6];
    Vec pos;                                        /* 8 */
    s32 f14;
    s32 angle;                                      /* 18 */
    u8 pad1C[0x10];
    s32 control;                                    /* 2C: who drives him */
} RacerStart;
typedef struct { u8 pad0[0x14]; s32 key; s32 f18; s32 angle; } PlacedThing;

extern u8 vtNoActor[];
extern u8 vtRacerActor[];
extern u8 vtFlickerActor[];
extern u8 vtFlickerActor2[];
extern u8 vtFilmActor[];
extern RacerStart gameChoices;
extern void *gObjects;                            /* the objects */
extern void *gSetups;                            /* the placed things of the level */

void areaTreeFindGround(void *mesh, Vec *from, Vec *to, s32 a, s32 b, s32 c);
s32 animStateGetPos(FilmCount *self);
void animStateUpdate(FilmCount *self, s32 count, fx32 speed);
PlacedThing *spawnerFindFirst(void *placed, s32 kind);
PlacedThing *spawnerFindNext(void *placed);
SceneRacer *objectListMakeFrom(void *objects, RacerStart *start, s32 a);
s32 modelFlipCount(void *model);
void modelSetFlip(void *model, s32 texture, s32 picture);
void *frameModelPartInit(void *self, void *clip, void *part, void *file);
void frameModelPartDraw(void *self, void *camera);
void racerSetControl(SceneRacer *self, s32 a);
void racerRemove(SceneRacer *self);
s32 racerGetObjectKind(s32 vehicle, s32 a);
void gameTakeTuning(s32 vehicle, s32 racer);

static inline void actorVecSet(Vec *v, fx32 x, fx32 y, fx32 z)
{
    v->x = x;
    v->y = y;
    v->z = z;
}

/* @implements ov4:020E3E0C ds noActorInit */
NoActor *noActorInit(NoActor *self)
{
    self->vt = vtNoActor;
    return self;
}

/* @implements ov4:020E3E18 ds noActorUpdate */
void noActorUpdate(NoActor *self)
{
}

/* @implements ov4:020E3E1C ds noActorDestroy */
NoActor *noActorDestroy(NoActor *self)
{
    return self;
}

/* @implements ov4:020E3E20 ds noActorDelete */
NoActor *noActorDelete(NoActor *self)
{
    objectFree(self);
    return self;
}

/* @implements ov4:020E3E2C ds actorDelete
   of the class the actors are made from */
void *actorDelete(void *self)
{
    objectFree(self);
    return self;
}

/* @implements ov4:020E3E38 ds actorDestroy */
void *actorDestroy(void *self)
{
    return self;
}

/* @implements ov4:020E3E3C ds racerActorInit
   puts the player's racer on the ground under the part of the clip, looking the way of the thing with the key 0x29A;
   the scenes that lie elsewhere turn it by a fixed angle */
RacerActor *racerActorInit(RacerActor *self, ActorClip *clip, ClipPart *part)
{
    Vec pos;
    s32 angle;
    PlacedThing *thing;

    self->vt = vtRacerActor;
    gameChoices.control = CONTROL_LOCAL;
    gameChoices.kind = racerGetObjectKind(gVehicle, 1);
    actorVecSet(&pos, part->pos.x, part->pos.y, part->pos.z);
    if (clip->ground->mesh != NULL) {
        pos.y += 0x800;
        areaTreeFindGround(clip->ground->mesh, &pos, &pos, 0, 0, 0);
    }
    gameChoices.pos.x = pos.x;
    gameChoices.pos.y = pos.y;
    gameChoices.pos.z = pos.z;
    angle = 0;
    thing = spawnerFindFirst(gSetups, 0x24);
    while (thing != NULL) {
        if (thing->key == 0x29A) {
            angle = thing->angle;
            break;
        }
        thing = spawnerFindNext(gSetups);
    }
    switch (gLevel) {
    case 0x92:
        angle += 0x17FAE;
        break;
    case 0x9D:
        angle -= 0xF000;
        break;
    case 0x9E:
        angle -= 0xF000;
        break;
    case 0x9F:
        angle -= 0xF000;
        break;
    case 0xB1:
        angle += 0xF000;
        break;
    }
    gameChoices.angle = angle;
    gameTakeTuning(gVehicle, 0);
    self->racer = objectListMakeFrom(gObjects, &gameChoices, 0);
    if (self->racer != NULL) {
        self->racer->setup->control = CONTROL_SCENE;
    }
    return self;
}

/* @implements ov4:020E3F5C ds racerActorUpdate */
void racerActorUpdate(RacerActor *self)
{
    if (self->racer != NULL) {
        self->racer->draw();
        racerSetControl(self->racer, 1);
    }
}

/* @implements ov4:020E3F78 ds racerActorDestroy */
RacerActor *racerActorDestroy(RacerActor *self)
{
    self->vt = vtRacerActor;
    if (self->racer != NULL) {
        racerRemove(self->racer);
    }
    return self;
}

/* @implements ov4:020E3F94 ds racerActorDelete */
RacerActor *racerActorDelete(RacerActor *self)
{
    self->vt = vtRacerActor;
    if (self->racer != NULL) {
        racerRemove(self->racer);
    }
    objectFree(self);
    return self;
}

/* @implements ov4:020E72F0 ds flickerActorInit
   the model 0x10A1 in two of the scenes with Wizpig in space */
FlickerActor *flickerActorInit(FlickerActor *self, void *clip, void *part, void *file)
{
    frameModelPartInit(self, clip, part, file);
    *(void **) self = vtFlickerActor;
    self->drawn = 0;
    return self;
}

/* @implements ov4:020E730C ds flickerActorDraw
   only every second frame, so that one sees through it */
void flickerActorDraw(FlickerActor *self, void *camera)
{
    self->drawn ^= 1;
    if (self->drawn) {
        frameModelPartDraw(self, camera);
    }
}

/* @implements ov4:020E7334 ds filmActorInit */
FilmActor *filmActorInit(FilmActor *self, void *clip, void *part, void *file)
{
    frameModelPartInit(self, clip, part, file);
    self->vt = vtFilmActor;
    return self;
}

/* @implements ov4:020E7348 ds filmActorUpdate
   its first texture goes round through its three pictures */
void filmActorUpdate(FilmActor *self)
{
    if (modelFlipCount(self->model) > 0) {
        animStateUpdate(&self->film, 3, 0x2000);
        modelSetFlip(self->model, 0, animStateGetPos(&self->film) >> 12);
    }
}

/* @implements ov4:020E737C ds flickerActorInit2
   the same for the model 0xF54 before the first race with Wizpig */
FlickerActor *flickerActorInit2(FlickerActor *self, void *clip, void *part, void *file)
{
    frameModelPartInit(self, clip, part, file);
    *(void **) self = vtFlickerActor2;
    self->drawn = 0;
    return self;
}

/* @implements ov4:020E7398 ds flickerActorDraw2 */
void flickerActorDraw2(FlickerActor *self, void *camera)
{
    self->drawn ^= 1;
    if (self->drawn) {
        frameModelPartDraw(self, camera);
    }
}

}
