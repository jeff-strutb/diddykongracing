/* arenaEgg.cpp: the eggs of Fire Mountain. An egg waits at its place until a racer takes it; it hangs behind the racer, falls
   when it lets go, lies in the nest for thirty seconds if it was dropped there, and hatches. The egg that hatches makes
   a new one. In play of several the machine that decides says who has taken it. */
#include "ds.h"
#include "nitro.h"
#include "arena.h"

extern "C" {

#define EGG_BROODS 900                  /* frames in the nest */
enum { EGG_LOOSE, EGG_IN_NEST, EGG_HATCHED };

struct EggThing : PictureThing {
    s32 shadowLight;                    /* 0A4 */
    Hitbox box;                         /* 0A8 */
    s32 player;                         /* 0EC: who carries it or carried it last, -1 nobody */
    u32 waited;                         /* 0F0 */
    fx32 follow;                        /* 0F4: how fast it comes behind its racer */
    fx32 fall;                          /* 0F8 */
    fx32 floor;                         /* 0FC */
    u8 pad100[8];
    fx32 size;                          /* 108 */
    u8 texture[0xC];                    /* 10C */
    s32 stage;                          /* 118 */
    u32 laidTime;                       /* 11C */
};

extern const MethodBlock arenaEggHatched0Block;
extern const Method arenaEggHatched0, arenaEggInNest1, arenaEggCarried2, arenaEggInNest3, arenaEggHatched4, arenaEggCarried5,
    arenaEggWait6, arenaEggFall7, arenaEggInNest8, arenaEggHatched9, arenaEggHatched10, arenaEggFall11, arenaEggCarried12,
    arenaEggCarried13, arenaEggFall14, arenaEggCarried15, arenaEggWait16;
extern u8 vtArenaEgg[];
extern u8 vtArenaEggPart[];

void texFlipDestroy(void *texture);


void arenaEggSetBounds(EggThing *self);
void arenaEggDrop(EggThing *self);
void arenaEggMakeNext(EggThing *self, s32 id);
void arenaEggReset(EggThing *self, BOOL atPlace);
BOOL arenaEggCanTake(EggThing *self, s32 player);
void arenaEggGive(EggThing *self, s32 player, s32 from);

/* @implements ov0:020EA430 ds arenaEggInit */
void arenaEggInit(EggThing *self)
{
    spriteObjectSetAsset(self, 0x875);
    self->frame = 0x14;
    arenaEggSetBounds(self);
    self->shadowLight = (s32) textureUse(0x3DF99785);
    mapAddFixed(self, 0x87D, 0x87E, 0, 0);
    self->player = ARENA_NOBODY;
    texFlipInit((TexFlip *) self->texture, (TextureSet *) assetGet(0xE59), 0);
    objectSetBody(self, &self->box, 0x13, 0x1666);
    colliderSetKind(&self->box, 4);
    self->box.flags |= 2;
    colliderListAdd(gColliders, &self->box);
    objectSetState(self, arenaEggWait16);
}

/* @implements ov0:020EA4E4 ds arenaEggUpdate
   its ball follows it only while it moves; it grows to its full size when it is not carried */
void arenaEggUpdate(EggThing *self)
{
    BOOL moves = TRUE;
    BOOL grows;

    if (STATE_DIFFERS(self, arenaEggHatched0Block, 15, arenaEggCarried15) && STATE_DIFFERS(self, arenaEggHatched0Block, 14, arenaEggFall14)) {
        moves = FALSE;
    }
    if (moves) {
        self->box.from.x = self->pos.x;
        self->box.from.y = self->pos.y;
        self->box.from.z = self->pos.z;
    }
    grows = FALSE;
    if (STATE_DIFFERS(self, arenaEggHatched0Block, 13, arenaEggCarried13) && self->size != 0x1000) {
        grows = TRUE;
    }
    if (grows) {
        self->size += 0x29;
        if (self->size > 0x1000) {
            self->size = 0x1000;
        }
    }
    (self->*self->state)();
    moves = TRUE;
    if (STATE_DIFFERS(self, arenaEggHatched0Block, 12, arenaEggCarried12) && STATE_DIFFERS(self, arenaEggHatched0Block, 11, arenaEggFall11)) {
        moves = FALSE;
    }
    if (moves) {
        self->box.to.x = self->pos.x;
        self->box.to.y = self->pos.y;
        self->box.to.z = self->pos.z;
        arenaEggSetBounds(self);
    }
}

/* @implements ov0:020EA6AC ds arenaEggDestroy */
EggThing *arenaEggDestroy(EggThing *self)
{
    *(void **) self = vtArenaEgg;
    self->vtDrawable = vtArenaEggPart;
    colliderListTake(gColliders, &self->box);
    mapRemoveFixed(self);
    texFlipDestroy(self->texture);
    spriteObjectDestroy2(self);
    return self;
}

/* @implements ov0:020EA6EC ds arenaEggDelete */
EggThing *arenaEggDelete(EggThing *self)
{
    *(void **) self = vtArenaEgg;
    self->vtDrawable = vtArenaEggPart;
    colliderListTake(gColliders, &self->box);
    mapRemoveFixed(self);
    texFlipDestroy(self->texture);
    spriteObjectDestroy2(self);
    objectFree(self);
    return self;
}

/* @implements ov0:020EA730 ds arenaEggDraw */
void arenaEggDraw(EggThing *self, ArenaEye *view)
{
    ArenaShadow shadow;
    ArenaLight light;
    GXDLInfo list;

    drawListBegin(&list);
    texFlipSetFrame((TexFlip *) self->texture, (TextureState *) &light, self->stage);
    billboardDrawTurned(&view->eye, &list, &self->pos, FX_MulFunc(self->width, self->size), FX_MulFunc(self->height, self->size), 0,
                  0x1000, self->frame, &light);
    shadowListSize(8);
    textureGetState((Texture *) self->shadowLight, (TextureState *) &light);
    shadow.polygon = 8;
    shadowDraw(gGround->ground, &shadow, 0, &self->pos, 0x666, &light, &list, 0, 0);
    drawListEnd(&list);
}

/* @implements ov0:020EA7E8 ds arenaEggTouch
   the machine that decides gives it to the racer and tells the others; any other machine asks it */
void arenaEggTouch(EggThing *self, Hit *hit)
{
    s32 player = hit->other->owner;

    if (arenaEggCanTake(self, player)) {
        self->box.flags |= 1;
        if (playersGetLocalSlot() == netSessionGetFirst()) {
            s32 from = self->player;
            MessageTake message;

            arenaEggGive(self, player, from);
            messageTakeMake(&message, self->id, player, from);
            NET_SEND(message, NET_EVERYBODY);
        } else {
            MessageTake message;

            messageTakeMake(&message, self->id, player, ARENA_NOBODY);
            NET_SEND(message, 1 << netSessionGetFirst());
        }
    }
}

/* @implements ov0:020EA8D4 ds arenaEggMessage */
void arenaEggMessage(EggThing *self, u8 *message)
{
    switch (*message & MESSAGE_KIND) {
    case 0x1B:
        arenaEggMakeNext(self, bitsRead(((MessageNew *) message)->bits, 0x20, 0x20, FALSE));
        break;
    case 0x1C: {
        MessageNest *nest = (MessageNest *) message;

        if (nest->hatched) {
            if (STATE_DIFFERS(self, arenaEggHatched0Block, 10, arenaEggHatched10)) {
                objectSetState(self, arenaEggHatched9);
            }
        } else {
            self->laidTime = nest->time;
            objectSetState(self, arenaEggInNest8);
        }
        break;
    }
    case 0x10: {
        MessageTake *take = (MessageTake *) message;

        if (playersGetLocalSlot() != netSessionGetFirst() || arenaEggCanTake(self, bitsRead(take->bits, 0, 3, FALSE))) {
            if (playersGetLocalSlot() == netSessionGetFirst()) {
                s32 from = self->player;
                MessageTake answer;
                s32 id;

                arenaEggGive(self, bitsRead(take->bits, 0, 3, FALSE), from);
                id = self->id;
                messageTakeMake(&answer, id, bitsRead(take->bits, 0, 3, FALSE), from);
                NET_SEND(answer, NET_EVERYBODY);
            } else {
                s32 from = bitsRead(take->bits, 3, 3, FALSE);

                arenaEggGive(self, bitsRead(take->bits, 0, 3, FALSE), from);
            }
        }
        break;
    }
    default:
        objectReceive(self, message);
        break;
    }
}

/* @implements ov0:020EAA64 ds arenaEggSetBounds */
void arenaEggSetBounds(EggThing *self)
{
    fx32 width = self->width;

    solidObjectSetBox(self, &self->pos, width, 0x7FFFFFFF, width);
}

/* @implements ov0:020EAA80 ds arenaEggDrop */
void arenaEggDrop(EggThing *self)
{
    objectSetState(self, arenaEggFall7);
}

/* @implements ov0:020EAA90 ds arenaEggMakeNext */
void arenaEggMakeNext(EggThing *self, s32 id)
{
    objectListMakeFrom(gObjects, self->setup, id);
}

/* @implements ov0:020EAAA8 ds arenaEggReset */
void arenaEggReset(EggThing *self, BOOL atPlace)
{
    if (atPlace) {
        placedSetPos(self, self->setup->x, self->setup->y, self->setup->z);
        arenaEggSetBounds(self);
    }
    self->player = ARENA_NOBODY;
    objectSetState(self, arenaEggWait6);
}

/* @implements ov0:020EAADC ds arenaEggCanTake
   not while it is carried or hatched, not out of the own nest, and not by one who has an egg */
BOOL arenaEggCanTake(EggThing *self, s32 player)
{
    BOOL held = TRUE;

    if (STATE_DIFFERS(self, arenaEggHatched0Block, 5, arenaEggCarried5) && STATE_DIFFERS(self, arenaEggHatched0Block, 4, arenaEggHatched4)) {
        held = FALSE;
    }
    if (held) {
        return FALSE;
    }
    if (STATE_IS(self, arenaEggHatched0Block, 3, arenaEggInNest3) && player == gRacers[self->player]->id) {
        return FALSE;
    }
    if (gRacers[player]->egg != NULL) {
        return FALSE;
    }
    return TRUE;
}

/* @implements ov0:020EABE8 ds arenaEggGive
   to a racer; `from` is the one out of whose nest it comes */
void arenaEggGive(EggThing *self, s32 player, s32 from)
{
    if (from != ARENA_NOBODY && from != player) {
        ArenaRacer *racer = gRacers[from];

        s32 eggs = racer->eggsInNest - 1;

        racer->eggsInNest = eggs;
        hudSendTo(0x1C, from, 6, eggs);
    }
    self->player = player;
    objectSetState(self, arenaEggCarried2);
    gRacers[player]->egg = self;
    if (self->player == playersGetLocal()) {
        soundPlaySimple(arenaCheers[randomBelow(&gRandom, 5)], 0x1000, 3, 0);
    }
    gRacers[player]->gotTime = gTime;
    self->box.flags |= 1;
}

/* @implements ov0:020EACB0 ds arenaEggWait
   state: at its place; it can be taken after a second */
void arenaEggWait(EggThing *self)
{
    if (objectIsNewState(self)) {
        self->stage = EGG_LOOSE;
        self->box.flags |= 1;
        self->waited = 0;
    }
    self->waited++;
    if (self->waited > 30) {
        colliderPlace(&self->box, &self->pos);
        self->box.flags &= ~1;
    }
}

/* @implements ov0:020EAD10 ds arenaEggCarried
   state: behind its racer, softly at first; it shrinks a little */
void arenaEggCarried(EggThing *self)
{
    if (objectIsNewState(self)) {
        self->follow = 0;
    }
    if (!gRacers[self->player]->inGame) {
        arenaEggDrop(self);
        return;
    }
    self->follow += 0x44;
    self->follow = fxClamp(self->follow, 0, 0xB33);
    ArenaRacer *racer = gRacers[self->player];
    Vec goal = racer->pos;
    Vec back;
    back.x = -fxSin(racer->heading);
    back.z = -fxCos(racer->heading);
    back.y = 0;
    vecScale(0xA66, &back, &back);
    VEC_Subtract(&goal, &back, &goal);
    if (self->follow < 0xB33) {
        self->pos.x = fxEaseOut(self->pos.x, goal.x, self->follow);
        self->pos.y = fxEaseOut(self->pos.y, goal.y, self->follow);
        self->pos.z = fxEaseOut(self->pos.z, goal.z, self->follow);
    } else {
        self->pos.x = fxLerp(self->pos.x, goal.x, 0xE66);
        self->pos.y = fxLerp(self->pos.y, goal.y, 0xE66);
        self->pos.z = fxLerp(self->pos.z, goal.z, 0xE66);
    }
    if (self->size > 0x99A) {
        self->size -= 0x29;
    } else {
        self->size = 0x99A;
    }
}

/* @implements ov0:020EAE38 ds arenaEggFall
   state: down to the ground; in the own nest it stays, anywhere else it goes back to its place */
void arenaEggFall(EggThing *self)
{
    if (objectIsNewState(self)) {
        Vec at;

        soundPlaySimple(0xD2, soundGetVolumeFrom(0x1000, &self->pos, gCameras->current), 3, 0);
        gRacers[self->player]->egg = NULL;
        self->fall = 0;
        at.x = self->pos.x;
        at.y = self->pos.y;
        at.z = self->pos.z;
        at.y += 0x1000;
        while (TRUE) {
            if (areaTreeFindGround(gGround->ground, &at, &at, 0, 0, 0)) {
                break;
            }
            at.y -= 0x5000;
        }
        self->floor = at.y;
    }
    self->fall += 0x14;
    self->pos.y -= self->fall;
    if (self->pos.y < self->floor || self->fall > 0xBB8) {
        s32 player;
        ThingSetup *base;
        fx32 x, z, radius;

        self->pos.y = self->floor;
        player = self->player;
        base = gScene->bases[gameChoices[player].slot];
        z = self->pos.z - base->z;
        x = self->pos.x - base->x;
        radius = base->value;
        if (FX_MUL(x, x) + FX_MUL(z, z) < FX_MUL(radius, radius) && self->floor > 0x6000
            && gRacers[player]->inGame) {
            if (self->player == playersGetLocal()) {
                MessageNest message;

                self->laidTime = gTime;
                messageNestMake(&message, self->id, self->laidTime, FALSE);
                NET_SEND(message, NET_EVERYBODY);
                objectSetState(self, arenaEggInNest1);
            }
        } else {
            arenaEggReset(self, TRUE);
        }
    }
}

/* @implements ov0:020EB044 ds arenaEggInNest
   state: can be stolen until it hatches; the owner's machine says when */
void arenaEggInNest(EggThing *self)
{
    if (objectIsNewState(self)) {
        self->pos.y += 0x1000;
        areaTreeFindGround(gGround->ground, &self->pos, &self->pos, 0, 0, 0);
        self->stage = EGG_IN_NEST;
        if (gRacers[self->player]->egg == self) {
            gRacers[self->player]->egg = NULL;
        }
        ArenaRacer *racer = gRacers[self->player];
        s32 eggs = racer->eggsInNest + 1;

        racer->eggsInNest = eggs;
        hudSendTo(0x1C, self->player, 6, eggs);
        colliderPlace(&self->box, &self->pos);
        self->box.flags &= ~1;
    }
    u32 now = gTime;
    Arena *scene = gScene;

    if (now - EGG_BROODS > self->laidTime && !scene->over && self->player == playersGetLocal()) {
        MessageNest message;

        messageNestMake(&message, self->id, 0, TRUE);
        NET_SEND(message, NET_EVERYBODY);
        objectSetState(self, arenaEggHatched0);
    }
}

/* @implements ov0:020EB164 ds arenaEggHatched
   state: counts for its racer, whose machine makes the next egg */
void arenaEggHatched(EggThing *self)
{
    if (objectIsNewState(self)) {
        self->stage = EGG_HATCHED;
        soundPlaySimple(0xD0, soundGetVolumeFrom(0x1000, &self->pos, gCameras->current), 3, 0);
        if (gRacers[self->player] != NULL) {
            gRacers[self->player]->score++;
            ArenaRacer *racer = gRacers[self->player];
            s32 eggs = racer->eggsInNest - 1;

            racer->eggsInNest = eggs;
            hudSendTo(0x1C, self->player, 6, eggs);
            hudSendTo(0x1C, self->player, 5, gRacers[self->player]->score);
            self->box.flags |= 1;
            if (self->player == playersGetLocal()) {
                MessageNew message;
                s32 id = objectNewId(playersGetLocal());

                arenaEggMakeNext(self, id);
                messageNewMake(&message, self->id, id);
                NET_SEND(message, NET_EVERYBODY);
            }
        }
    }
}

/* @implements ov0:020EB274 ds arenaEggPartDraw
   from the part at 0x48 to the whole: the compiler's step */
asm void arenaEggPartDraw(void)
{
    push {r2}
    ldr r2, =0xFFFFFFB8
    add r0, r2, r0
    pop {r2}
    mov r12, r2
    ldr r2, =arenaEggDraw
    push {r2}
    mov r2, r12
    pop {pc}
}

}
