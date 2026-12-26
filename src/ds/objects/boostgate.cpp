/* boostgate.cpp: a missile that flies a short way and leaves a gate there, and the gate: it grows, stands for some
   seconds with streaks blowing through it and shrinks away. The first racer to drive through it in its direction gets the
   boost meter. boostMeter.cpp has the unmaking of both and the steps from the gate's other tables. */
#include "homing.h"

#define KIND_GATE 0x14E
#define KIND_FLASH 0x38
#define KIND_STREAKS 0x116

#define GATE_STANDS 500                         /* frames */
#define GATE_SPARED 0xB33                       /* the cosine of 45 degrees */

#define MESSAGE_GATE_TAKEN 0x10
#define MESSAGE_GATE_NEW 0x18

typedef struct { u8 *bits; s32 at; } BitStream;
typedef struct { u8 kind; u8 bits[3]; s32 gate; } GateTakenMessage;     /* bits: the racer's number, two times */
typedef struct { u8 kind; u8 bits[19]; } GateNewMessage;        /* the gate's number and its place and way, x z y */

/* the streaks of streaks.cpp */
struct GateStreaks : Solid {
    u8 pad78[0x50];
    Vec wind;                                   /* C8 */
    Vec *lean;                                  /* D4 */
    fx32 radius;                                /* D8 */
    fx32 flatness;                              /* DC */
    fx32 startSpeed;                            /* E0 */
    u16 colour, tipColour;                      /* E4 */
    s32 width;                                  /* E8 */
    s32 gravity;                                /* EC */
    u8 padF0[4];
    u8 moves;                                   /* F4 */
};

struct BoostGate : Solid {
    u8 pad78[8];
    HitBody body;                               /* 80 */
    u8 padC4[6];
    u8 isShown;                                 /* CA */
    u8 padCB;
    ActorModel model;                           /* CC */
    Vec way;                                    /* F0 */
    Vec lean;                                   /* FC */
    s32 f108;
    GateStreaks *streaks;                       /* 10C */
    fx32 size;                                  /* 110 */
    u32 stands;                                 /* 114: frames */
    u8 upright;                                 /* 118: on the ground, else across its way in the air */
    u8 isOpen;                                  /* 119 */
    s32 sound;                                  /* 11C */
};

/* a racer as a gate sees him */
struct GateRacer : Solid {
    u8 pad078[0x31];
    u8 finished;                                /* 0A9 */
    u8 pad0AA[0x17];
    u8 frozen;                                  /* 0C1 */
    u8 pad0C2[0x73E];
    s32 carried;                                /* 800: not 0 while the racer carries something */
    u8 pad804[0xA8];
    s32 player;                                 /* 8AC */
};

typedef struct { u8 pad00[0x20]; HitBody *other; } GateContact;
typedef struct { void *vt; u8 pad04[0x5C]; } GateMeter;         /* 60 */

extern "C" {

extern const ActorState boostMeterData, arenaMissileStateOpen;         /* both: the function at +48 of the table, arenaMissileOpen */
extern const ActorState gateSteps[5];           /* shrink, shrink, shrink, stand, grow */
extern u8 vtBoostGateTouch[];
extern void *gTrack;                        /* the ground */
extern u8 surfaceForMissile[];

BOOL areaTreeIsClearOf(void *ground, const Vec *from, const Vec *to, const void *filter);
void bitStreamInit(BitStream *self, u8 *bits);
void bitStreamWrite(BitStream *self, u32 value, s32 size);
void bitStreamWriteFx(BitStream *self, fx32 value, s32 whole, s32 size);
void bitsWrite(u8 *bits, s32 at, u32 value, s32 size);
void keyStart(BoostGate *self);
void vecZero(Vec *v);
void streaksAdd(GateStreaks *self, s32 count);
void aimFromAngles(Vec *out, fx32 x, fx32 y, fx32 z);
void *objectNew(u32 size);
void stateMachineInit(GateMeter *self);
void stateMachineBegin(GateMeter *self, s32 player);
void racerSetCarried(GateRacer *racer, GateMeter *meter);
void boostMeterHide(GateMeter *self);
BOOL groundFind(const Vec *pos, fx32 *ground);
void placedSetPos(void *self, fx32 x, fx32 y, fx32 z);

void boostGatePlace(BoostGate *self, const Vec *way, BOOL upright);

static inline void gateSendNew(s32 id, HomingShot *shot)
{
    GateNewMessage message;
    message.kind = MESSAGE_GATE_NEW;
    message.kind |= 0x40;
    message.kind |= 0x80;
    BitStream stream;
    bitStreamInit(&stream, message.bits);
    bitStreamWrite(&stream, id, 32);
    bitStreamWriteFx(&stream, shot->pos.x, 9, 20);
    bitStreamWriteFx(&stream, shot->pos.z, 9, 20);
    bitStreamWriteFx(&stream, shot->pos.y, 9, 20);
    bitStreamWriteFx(&stream, shot->way.x, 9, 20);
    bitStreamWriteFx(&stream, shot->way.z, 9, 20);
    bitStreamWriteFx(&stream, shot->way.y, 9, 20);
    netMessagesPost(gNet, &message, sizeof(message), 0xFFFF);
}

static inline void gateSendTaken(s32 player, s32 gate)
{
    GateTakenMessage message;
    message.kind = MESSAGE_GATE_TAKEN;
    message.kind |= 0x40;
    message.kind |= 0x80;
    bitsWrite(message.bits, 0, player, 3);
    bitsWrite(message.bits, 3, player, 3);
    message.gate = gate;
    netMessagesPost(gNet, &message, sizeof(message), 0xFFFF);
}

static inline GateRacer *gateFindRacer(GateContact *contact)
{
    GateRacer *racer = NULL;
    for (s32 i = 0; i < 8; i++) {
        if (gRacers[i] == NULL)
            continue;
        s32 id = gRacers[i]->id;
        if (id == contact->other->id) {
            racer = (GateRacer *) gRacers[i];
            break;
        }
    }
    return racer;
}

static inline void gateVecSet(Vec *v, fx32 x, fx32 y, fx32 z)
{
    v->x = x;
    v->y = y;
    v->z = z;
}

/* @implements ov0:020E8A20 ds arenaMissileFly
   after twenty frames the gate comes, in the air only where nothing is close ahead */
void arenaMissileFly(HomingShot *self)
{
    shotFly(self);
    if (self->age++ == 20) {
        if (!self->followsGround) {
            Vec ahead;
            VEC_MultAdd(0x5000, &self->way, &self->pos, &ahead);
            if (areaTreeIsClearOf(gTrack, &self->pos, &ahead, surfaceForMissile))
                objectSetState(self, boostMeterData);
        } else {
            objectSetState(self, arenaMissileStateOpen);
        }
    }
}

/* @implements ov0:020E8A94 ds arenaMissileOpen
   a flash; the console that owns the missile makes the gate and tells the others */
void arenaMissileOpen(HomingShot *self)
{
    objectListMakeOwn(gObjects, KIND_FLASH, 4, self->pos.x, self->pos.y, self->pos.z);
    if (self->isOwn) {
        BoostGate *gate = (BoostGate *) objectListMakeOwn(gObjects, KIND_GATE, 4, self->pos.x, self->pos.y, self->pos.z);
        boostGatePlace(gate, &self->way, self->followsGround);
        if (playersAreMany())
            gateSendNew(gate->id, self);
    }
    shotRemoveCollider(self);
    shotEndSmoke(self);
    mapRemove(self);
    objectKill(self);
}

/* @implements ov0:020E8BA0 ds boostGateStart */
void boostGateStart(BoostGate *self)
{
    self->size = 0;
    self->stands = 0;
    self->isOpen = 0;
    self->streaks = NULL;
    keyStart(self);
    placedSetScale(self, 0, 0, 0x1000);
    self->streaks = (GateStreaks *) objectListMakeOwn(gObjects, KIND_STREAKS, 4, self->pos.x, self->pos.y, self->pos.z);
    vecZero(&self->lean);
    self->streaks->lean = &self->lean;
    self->streaks->gravity = 0;
    self->streaks->colour = 0x7FE0;
    self->streaks->tipColour = 0x7C00;
    self->streaks->startSpeed = 0;
    self->streaks->radius = 0x1000;
    self->streaks->flatness = 0x1000;
    self->streaks->moves = 0;
    objectSetState(self, gateSteps[4]);
    self->sound = soundPlayAt(0x37, 0xC00, 2, &self->pos, 2);
}

static inline void gateSetWind(GateStreaks *self, const Vec *wind)
{
    self->wind.x = wind->x;
    self->wind.y = wind->y;
    self->wind.z = wind->z;
}

/* @implements ov0:020E8C6C ds boostGateBlow */
void boostGateBlow(BoostGate *self)
{
    if (self->streaks) {
        Vec wind;
        vecScale(0x800, &self->way, &wind);
        gateSetWind(self->streaks, &wind);
        self->streaks->width = 0x7B;
        streaksAdd(self->streaks, 6);
    }
}

/* @implements ov0:020E8CBC ds boostGateUpdate */
void boostGateUpdate(BoostGate *self)
{
    (self->*self->state)();
    boostGateBlow(self);
}

/* @implements ov0:020E8CE4 ds boostGateGrow */
void boostGateGrow(BoostGate *self)
{
    self->size = fxStep(self->size, 0x1000, 0xCD);
    if (self->size == 0x1000) {
        objectSetState(self, gateSteps[3]);
        self->isOpen = 1;
    }
}

/* @implements ov0:020E8D24 ds boostGateStand */
void boostGateStand(BoostGate *self)
{
    if (self->stands++ > GATE_STANDS) {
        objectSetState(self, gateSteps[2]);
        self->isOpen = 0;
    }
}

/* @implements ov0:020E8D50 ds boostGateShrink */
void boostGateShrink(BoostGate *self)
{
    self->size = fxStep(self->size, 0, 0x666);
    if (self->size == 0) {
        objectKill(self);
        objectKill(self->streaks);
        self->streaks = NULL;
        soundStop(self->sound);
    }
}

/* @implements ov0:020E8D94 ds boostGateTouch
   only the player of this console, and only along the gate's direction */
void boostGateTouch(BoostGate *self, GateContact *contact)
{
    if (!self->isOpen)
        return;
    GateRacer *racer = gateFindRacer(contact);
    if (!racer)
        return;
    s32 player = racer->player;
    if (player != playersGetLocal() || racer->carried || racer->finished)
        return;
    Vec way;
    fx32 x, y, z;
    placedGetRot(racer, &x, &y, &z);
    aimFromAngles(&way, x, y, z);
    if (VEC_DotProduct(&way, &self->way) <= GATE_SPARED)
        return;
    self->isOpen = 0;
    s32 id = racer->id;
    if (id == playersGetLocal()) {
        GateMeter *meter = (GateMeter *) objectNew(sizeof(GateMeter));
        if (meter) {
            stateMachineInit(meter);
            meter->vt = vtBoostGateTouch;
        }
        stateMachineBegin(meter, racer->id);
        racerSetCarried(racer, meter);
        if (racer->frozen)
            boostMeterHide(meter);
    }
    objectSetState(self, gateSteps[1]);
    if (playersAreMany())
        gateSendTaken(racer->id, self->id);
}

/* @implements ov0:020E8ED4 ds boostGateTaken */
void boostGateTaken(BoostGate *self)
{
    objectSetState(self, gateSteps[0]);
}

/* @implements ov0:020E8EE4 ds boostGatePlace
   which way it leads, and whether it stands on the ground; its streaks begin before it */
void boostGatePlace(BoostGate *self, const Vec *way, BOOL upright)
{
    Vec middle, streaks, box;

    self->way.x = way->x;
    self->way.y = way->y;
    self->way.z = way->z;
    if (upright) {
        fx32 heading = FX_MulFunc(FX_Atan2Idx(self->way.x, -self->way.z) << 12, 0x10);
        self->rot.x = 0;
        self->rot.y = -heading;
        self->rot.z = 0;
        fx32 ground;
        if (groundFind(&self->pos, &ground))
            self->pos.y = ground + 0x4CD;
        self->upright = 1;
    } else {
        self->upright = 0;
    }
    if (self->upright)
        gateVecSet(&middle, self->pos.x, self->pos.y + 0x733, self->pos.z);
    else
        gateVecSet(&middle, self->pos.x, self->pos.y - 0x4CD, self->pos.z);
    colliderPlace(&self->body, &middle);
    VEC_MultAdd(0x1800, &self->way, &self->pos, &streaks);
    placedSetPos(self->streaks, streaks.x, streaks.y, streaks.z);
    VEC_MultAdd(0x3800, &self->way, &self->pos, &box);
    solidObjectSetBox(self->streaks, &box, 0x6000, 0x6000, 0x6000);
}

/* @implements ov0:020E8FD8 ds boostGateDraw */
void boostGateDraw(BoostGate *self, void *view)
{
    Mtx43 matrix;
    GXDLInfo list;

    if (!self->isShown)
        return;
    self->scale.x = self->size;
    self->scale.y = self->size;
    if (self->upright)
        placedGetMtx(self, &matrix);
    else
        objectMakeMtx(self, &self->way, &matrix);
    drawListBegin(&list);
    modelBegin(&self->model, &((DrawView *) view)->matrix, &matrix, &list);
    drawListEnd(&list);
    if (self->list == -1) {
        keptListBegin(self->model.listSize, &self->list, &list);
        modelFinish(&self->model, &list);
        keptListEnd(self->list, &list);
    }
    keptListDraw(self->list);
}

}
