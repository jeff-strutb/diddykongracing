/* drawbridge.cpp: the drawbridge: the bell lets it down, and two seconds after it lies it goes up again. The racers can
   drive on it, so all consoles are told of each change. */
#include "actor.h"

#define BRIDGE_DOWN 0x1C000                     /* its angle */
#define BRIDGE_WAITS 60

#define MESSAGE_BRIDGE 0x2B

/* a model with the triangles that racers run into */
typedef struct { ActorModel model; u8 pad24[0x164]; } BridgeMesh;       /* 188 */
typedef struct { u8 *bits; s32 at; } BitStream;
typedef struct { u8 kind; u8 bits[2]; } BridgeMessage;                  /* bits: the object's number 10, down 1 */
typedef struct { BitStream stream; BridgeMessage message; } BridgePacket;

struct Drawbridge : Solid {
    s32 lies;                                   /* 78: frames */
    Vec middle;                                 /* 7C */
    Mtx43 matrix;                               /* 88 */
    BridgeMesh mesh;                            /* B8 */
    s32 sound;                                  /* 240: -1 none */
};

extern "C" {

extern u8 vtDrawbridge[], vtDrawbridgePart[];
extern u8 bridgeIsDown;

void hitMeshSetFresh(BridgeMesh *mesh);
void hitMeshLoad(BridgeMesh *mesh, s32 file);
void hitMeshDestroy(BridgeMesh *mesh);
void hitMeshPlace(BridgeMesh *mesh, Vec *scale, Vec *rot, Vec *pos);
void bitStreamInit(BitStream *self, u8 *bits);
void bitStreamWrite(BitStream *self, u32 value, s32 size);
s32 bitsRead(u8 *bits, s32 at, s32 size, BOOL sign);

void drawbridgeClose(Drawbridge *self);
void drawbridgeDraw(Drawbridge *self, void *view);

static inline void drawbridgeSend(s32 id, BOOL down)
{
    BridgePacket packet;
    packet.message.kind = MESSAGE_BRIDGE;
    packet.message.kind |= 0x40;
    packet.message.kind |= 0x80;
    bitStreamInit(&packet.stream, packet.message.bits);
    bitStreamWrite(&packet.stream, id, 10);
    bitStreamWrite(&packet.stream, down, 1);
    netMessagesPost(gNet, &packet.message, sizeof(packet.message), 0xFFFF);
}

static inline BOOL drawbridgeRead(BridgeMessage *message)
{
    return bitsRead(message->bits, 10, 1, FALSE) ? TRUE : FALSE;
}

/* @implements ov0:020E7C74 ds drawbridgeInit */
Drawbridge *drawbridgeInit(Drawbridge *self)
{
    solidObjectInit(self);
    *(void **) self = vtDrawbridge;
    self->vtDrawn = vtDrawbridgePart;
    hitMeshSetFresh(&self->mesh);
    bridgeIsDown = 0;
    return self;
}

/* @implements ov0:020E7CA4 ds drawbridgeStart */
void drawbridgeStart(Drawbridge *self)
{
    self->order = 3;
    hitMeshLoad(&self->mesh, 0x61C);
    self->middle.x = self->pos.x;
    self->middle.y = self->pos.y;
    self->middle.z = self->pos.z;
    self->middle.x += 0x8000;
    self->middle.z += 0xA000;
    self->rot.y = self->setup[5];
    solidObjectSetBox(self, &self->middle, 0x10000, 0x18000, 0x14000);
    bridgeIsDown = 0;
    self->sound = -1;
}

/* @implements ov0:020E7D1C ds drawbridgeUpdate */
void drawbridgeUpdate(Drawbridge *self)
{
    fx32 angle = fxStep(self->rot.x, bridgeIsDown ? BRIDGE_DOWN : 0, 0x4CD);

    if (angle != self->rot.x) {
        self->rot.x = angle;
        if (self->sound == -1) {
            self->sound = soundPlaySimple(0x21, soundGetVolumeAt(0x1000, &self->pos, &gCameras->camera->pos, 400 << 12, 10),
                                        2, 0);
            self->lies = 0;
        }
    } else {
        if (self->sound != -1) {
            soundStop(self->sound);
            self->sound = -1;
        }
        if (bridgeIsDown && ++self->lies >= BRIDGE_WAITS)
            drawbridgeClose(self);
    }
    hitMeshPlace(&self->mesh, &self->scale, &self->rot, &self->pos);
    placedGetMtx(self, &self->matrix);
}

/* @implements ov0:020E7DE8 ds drawbridgeOpen */
void drawbridgeOpen(Drawbridge *self)
{
    if (!bridgeIsDown && playersAreMany())
        drawbridgeSend(self->id, TRUE);
    bridgeIsDown = 1;
}

/* @implements ov0:020E7E58 ds drawbridgeClose */
void drawbridgeClose(Drawbridge *self)
{
    if (bridgeIsDown && playersAreMany())
        drawbridgeSend(self->id, FALSE);
    bridgeIsDown = 0;
}

/* @implements ov0:020E7EC8 ds drawbridgeDestroy */
Drawbridge *drawbridgeDestroy(Drawbridge *self)
{
    *(void **) self = vtDrawbridge;
    self->vtDrawn = vtDrawbridgePart;
    bridgeIsDown = 0;
    hitMeshDestroy(&self->mesh);
    solidObjectDestroy2(self);
    return self;
}

/* @implements ov0:020E7EF8 ds drawbridgeDelete */
Drawbridge *drawbridgeDelete(Drawbridge *self)
{
    *(void **) self = vtDrawbridge;
    self->vtDrawn = vtDrawbridgePart;
    bridgeIsDown = 0;
    hitMeshDestroy(&self->mesh);
    solidObjectDestroy2(self);
    objectFree(self);
    return self;
}

/* @implements ov0:020E7F30 ds drawbridgeDraw */
void drawbridgeDraw(Drawbridge *self, void *view)
{
    GXDLInfo list;
    GXDLInfo kept;

    drawListBegin(&list);
    modelBegin(&self->mesh.model, &((DrawView *) view)->matrix, &self->matrix, &list);
    drawListEnd(&list);
    if (self->list == -1) {
        keptListBegin(self->mesh.model.listSize, &self->list, &kept);
        modelFinish(&self->mesh.model, &kept);
        keptListEnd(self->list, &kept);
    }
    keptListDraw(self->list);
}

/* @implements ov0:020E7F90 ds drawbridgeReceive */
void drawbridgeReceive(Drawbridge *self, BridgeMessage *message)
{
    if (drawbridgeRead(message))
        bridgeIsDown = 1;
    else
        bridgeIsDown = 0;
}

/* @implements ov0:020E7FC0 ds drawbridgePartDraw
   from the part at 0x48 to the whole: the compiler's step */
asm void drawbridgePartDraw(void)
{
    push {r2}
    ldr r2, =0xFFFFFFB8
    add r0, r2, r0
    pop {r2}
    mov r12, r2
    ldr r2, =drawbridgeDraw
    push {r2}
    mov r2, r12
    pop {pc}
}

}
