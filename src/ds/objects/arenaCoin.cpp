/* arenaCoin.cpp: the coins of the treasure game and of the races for coins. A coin waits at its place, hangs behind the racer that
   took it, flies off when the racer is hit, or goes one after another to the racer's base. In play of several the machine
   that decides says who has taken it. */
#include "ds.h"
#include "nitro.h"
#include "arena.h"

extern "C" {

#define COINS_CARRIED 5                 /* no more behind one racer, and enough to win a race for coins */
#define COIN_LIE_FRAMES 1800
#define COIN_FLY_FRAMES 300
#define COIN_FLY_FRAMES_ONLINE 150

struct CoinThing : PictureThing, Follower {
    s32 shadowLight;                    /* 0C4 */
    Hitbox box;                         /* 0C8 */
    s32 player;                         /* 10C: who has it or had it last, -1 nobody */
    u32 ticks;                          /* 110: in this state */
    u8 pad114[4];
    Vec velocity;                       /* 118 */
    GroundHit hit;                      /* 124 */
    u8 pad168[4];
    fx32 size;                          /* 16C */
    s32 angle;                          /* 170: it is thrown this way */
    fx32 rise;                          /* 174 */
    ThingSetup *base;                   /* 178 */
    u32 dropTime;                       /* 17C */
    u16 refused;                        /* 180: frames until the sound of refusal may be heard again */
    u8 pad182[2];
    Vec lastPos;                        /* 184: where it last bounced */
    fx32 floor;                         /* 190 */
    u8 turn, turns;                     /* 194: it looks for the floor in one frame of eight */
};

extern const MethodBlock coinWait0Block;
extern const MethodBlock coinFly16Block;
extern const Method coinWait0, coinFly1, coinLie2, coinBanked3, coinLie4, coinWait5, coinToBase6, coinFly7, coinFly8, coinTaken9,
    coinToBase10, coinLie11, coinTaken12, coinLie13, coinFly14, coinToBase15;
extern const Method coinFly16, coinTaken17, coinWait18, coinFly19, coinBanked20, coinToBase21, coinTaken22;
extern u8 vtArenaCoin[];
extern u8 vtArenaCoinPart[];
extern u8 vtArenaCoinPart2[];

void vecReflect(const Vec *normal, Vec *velocity, fx32 bounce);
void vecZero(Vec *v);
fx32 trackPartsGetWater(void *track, fx32 x, fx32 z, fx32 from, fx32 to);
void sceneItemHide(void *drawable, BOOL hidden);
void racerPlayHurt(ArenaRacer *self);
void surfaceForArenaCoin(void);

void arenaCoinHitInit(CoinThing *self);
void arenaCoinSetBounds(CoinThing *self);
void arenaCoinThrow(CoinThing *self);
void arenaCoinSetFrom(CoinThing *self);
void arenaCoinSetTo(CoinThing *self);

/* @implements ov0:020EB6C0 ds arenaCoinInit */
void arenaCoinInit(CoinThing *self)
{
    spriteObjectSetAsset(self, 0xE2F);
    self->frame = 0x14;
    arenaCoinSetBounds(self);
    self->shadowLight = (s32) textureUse(0x3DF99785);
    self->player = ARENA_NOBODY;
    self->dropTime = 0;
    self->refused = 0;
    self->floor = ARENA_NO_GROUND;
    self->turn = remainderS32(self->id, 8);
    self->turns = 0;
    objectSetBody(self, &self->box, 0x14, 0x99A);
    colliderSetKind(&self->box, 4);
    colliderSetKind(&self->box, 0xB);
    self->box.flags |= 2;
    colliderListAdd(gColliders, &self->box);
    arenaCoinHitInit(self);
    objectSetState(self, coinWait0);
}

/* @implements ov0:020EB780 ds arenaCoinHitInit */
void arenaCoinHitInit(CoinThing *self)
{
    surfaceHitsInit(&self->hit, 1, (void *) surfaceForArenaCoin);
}

/* @implements ov0:020EB798 ds arenaCoinCanTake
   not while it is held; one that flies not by who lost it, and by nobody in its first frames */
BOOL arenaCoinCanTake(CoinThing *self, s32 player)
{
    BOOL held = TRUE;
    BOOL carried = TRUE;

    if (STATE_DIFFERS(self, coinFly16Block, 6, coinTaken22) && STATE_DIFFERS(self, coinFly16Block, 5, coinToBase21)) {
        carried = FALSE;
    }
    if (!carried && STATE_DIFFERS(self, coinFly16Block, 4, coinBanked20)) {
        held = FALSE;
    }
    if (held) {
        return FALSE;
    }
    if (STATE_IS(self, coinFly16Block, 3, coinFly19) && (player == gRacers[self->player]->id || self->ticks <= 20)) {
        return FALSE;
    }
    return TRUE;
}

/* @implements ov0:020EB8D8 ds arenaCoinTake */
void arenaCoinTake(CoinThing *self, s32 player)
{
    BOOL coinRace = sceneIsCoinRace(gLevel);
    ArenaRacer *racer;
    s32 coins;

    self->player = player;
    self->dropTime = 0;
    racer = gRacers[player];
    coins = racer->coins + 1;
    racer->coins = coins;
    followerTrailAdd(gRacers[player]->trail, self, &gRacers[player]->pos);
    if (player == playersGetLocal()) {
        if (coins == 1) {
            hudSend(0x18, 3, 0);
        }
        hudSend(0x18, 0, coins);
        soundPlaySimple(arenaCheers[randomBelow(&gRandom, 5)], 0x1000, 3, 0);
    } else {
        soundPlayAt(arenaCheers[randomBelow(&gRandom, 5)], 0x1000, 3, &self->pos, 0);
    }
    gRacers[player]->gotTime = gTime;
    if (coinRace) {
        if (STATE_IS(self, coinFly16Block, 2, coinWait18) && playersGetLocalSlot() == netSessionGetFirst()) {
            arenaMakeCoin(gScene);
        }
        hudSendTo(0x1C, player, 5, coins);
    }
    self->box.flags |= 1;
    objectSetState(self, coinTaken17);
}

/* @implements ov0:020EBA80 ds arenaCoinUpdate
   its ball follows it while it moves; the floor under it is looked for once in eight frames; it grows when it is not held */
void arenaCoinUpdate(CoinThing *self)
{
    BOOL is = TRUE;

    if (STATE_DIFFERS(self, coinFly16Block, 0, coinFly16) && STATE_DIFFERS(self, coinWait0Block, 15, coinToBase15)) {
        is = FALSE;
    }
    if (is) {
        arenaCoinSetFrom(self);
    }
    (self->*self->state)();
    is = TRUE;
    if (STATE_DIFFERS(self, coinWait0Block, 14, coinFly14) && STATE_DIFFERS(self, coinWait0Block, 13, coinLie13)) {
        is = FALSE;
    }
    if (is) {
        self->turns++;
        if (self->turns == 8) {
            self->turns = 0;
        }
        if (self->turns == self->turn) {
            self->floor = trackPartsGetWater(gTrack, self->pos.x, self->pos.z, ARENA_NO_GROUND, 0x7FFFFFFF);
        }
    }
    BOOL grows = FALSE;
    if (STATE_DIFFERS(self, coinWait0Block, 12, coinTaken12) && self->size != 0x1000) {
        grows = TRUE;
    }
    if (grows) {
        self->size += 0x29;
        if (self->size > 0x1000) {
            self->size = 0x1000;
        }
    }
    is = TRUE;
    if (STATE_DIFFERS(self, coinWait0Block, 1, coinFly1) && STATE_DIFFERS(self, coinWait0Block, 10, coinToBase10)) {
        is = FALSE;
    }
    if (is) {
        arenaCoinSetTo(self);
    }
    if (self->refused != 0) {
        self->refused--;
    }
}

/* @implements ov0:020EBCF4 ds arenaCoinDestroy */
CoinThing *arenaCoinDestroy(CoinThing *self)
{
    *(void **) self = vtArenaCoin;
    self->vtDrawable = vtArenaCoinPart;
    self->vt = vtArenaCoinPart2;
    colliderListTake(gColliders, &self->box);
    mapRemoveFixed(self);
    spriteObjectDestroy2(self);
    return self;
}

/* @implements ov0:020EBD34 ds arenaCoinDelete */
CoinThing *arenaCoinDelete(CoinThing *self)
{
    *(void **) self = vtArenaCoin;
    self->vtDrawable = vtArenaCoinPart;
    self->vt = vtArenaCoinPart2;
    colliderListTake(gColliders, &self->box);
    mapRemoveFixed(self);
    spriteObjectDestroy2(self);
    objectFree(self);
    return self;
}

/* @implements ov0:020EBD7C ds arenaCoinDraw */
void arenaCoinDraw(CoinThing *self, ArenaEye *view)
{
    ArenaShadow shadow;
    ArenaLight light;
    GXDLInfo list;
    BOOL shaded;

    drawListBegin(&list);
    textureGetState((Texture *) self->light, (TextureState *) &light);
    billboardDrawTurned(&view->eye, &list, &self->pos, FX_MulFunc(self->width, self->size), FX_MulFunc(self->height, self->size), 0,
                  0x1000, self->frame, &light);
    shaded = FALSE;
    if (STATE_DIFFERS(self, coinWait0Block, 9, coinTaken9) && STATE_DIFFERS(self, coinWait0Block, 8, coinFly8)) {
        shaded = TRUE;
    }
    if (shaded) {
        shadowListSize(8);
        textureGetState((Texture *) self->shadowLight, (TextureState *) &light);
        shadow.polygon = 8;
        shadowDraw(gGround->ground, &shadow, 0, &self->pos, 0x800, &light, &list, 0, 0);
    }
    drawListEnd(&list);
}

/* @implements ov0:020EBEB0 ds arenaCoinTouch
   other coins push it away; a racer takes it, and hears when it has its five already */
void arenaCoinTouch(CoinThing *self, Hit *hit)
{
    s32 player;
    BOOL coinRace;

    if (hit->other->kind == 0xB) {
        Vec way;

        VEC_Subtract(&self->pos, &hit->other->from, &way);
        VEC_Normalize(&way, &way);
        vecReflect(&way, &self->velocity, 0xB33);
        VEC_MultAdd(FX_MulFunc(0x10CD, hit->other->radius), &way, &hit->other->from, &self->pos);
        return;
    }
    player = hit->other->owner;
    if (!arenaCoinCanTake(self, player)) {
        return;
    }
    if (gRacers[player]->finished) {
        return;
    }
    coinRace = sceneIsCoinRace(gLevel);
    if ((coinRace && gRacers[player]->coins < COINS_CARRIED) || (!coinRace && gRacers[player]->coins < COINS_CARRIED)) {
        self->box.flags |= 1;
        if (playersGetLocalSlot() == netSessionGetFirst()) {
            MessageTake message;

            arenaCoinTake(self, player);
            messageTakeMake(&message, self->id, player, ARENA_NOBODY);
            NET_SEND(message, NET_EVERYBODY);
        } else {
            MessageTake message;

            messageTakeMake(&message, self->id, player, ARENA_NOBODY);
            NET_SEND(message, 1 << netSessionGetFirst());
        }
    } else if (!coinRace && self->refused == 0) {
        soundPlaySimple(0x1B, 0x1000, 3, 0);
        self->refused = 60;
    }
}

/* @implements ov0:020EC034 ds arenaCoinMessage */
void arenaCoinMessage(CoinThing *self, u8 *message)
{
    BOOL coinRace = sceneIsCoinRace(gLevel);

    switch (*message & MESSAGE_KIND) {
    case 0x10: {
        MessageTake *take = (MessageTake *) message;

        if (playersGetLocalSlot() != netSessionGetFirst() || arenaCoinCanTake(self, bitsRead(take->bits, 0, 3, FALSE))) {
            arenaCoinTake(self, bitsRead(take->bits, 0, 3, FALSE));
            if (playersGetLocalSlot() == netSessionGetFirst()) {
                MessageTake answer;
                s32 id = self->id;

                messageTakeMake(&answer, id, bitsRead(take->bits, 0, 3, FALSE), ARENA_NOBODY);
                NET_SEND(answer, NET_EVERYBODY);
            }
        }
        break;
    }
    case 0x1A: {
        MessageDrop *drop = (MessageDrop *) message;
        BitStream in;

        bitStreamInit(&in, drop->bits);
        bitStreamSeek(&in, 0x20);
        self->pos.x = bitStreamReadFx(&in, 9, 0x14);
        self->pos.z = bitStreamReadFx(&in, 9, 0x14);
        self->pos.y = bitStreamReadFx(&in, 9, 0x14);
        self->angle = (u8) bitsRead(drop->bits, 0x5C, 8, FALSE) << 12;
        self->rise = bitsRead(drop->bits, 0x64, 0xC, FALSE) + 0x266;
        if (sceneIsCoinRace(gLevel)) {
            hudSendTo(0x1C, self->player, 5, gRacers[self->player]->coins - 1);
        }
        gRacers[self->player]->bankTime = bitsRead(drop->bits, 0x70, 0x20, FALSE);
        followerTrailRemove(gRacers[self->player]->trail, self);
        racerPlayHurt(gRacers[self->player]);
        arenaCoinThrow(self);
        break;
    }
    default:
        objectReceive(self, message);
        break;
    }
}

/* @implements ov0:020EC1EC ds arenaCoinSetBounds */
void arenaCoinSetBounds(CoinThing *self)
{
    fx32 width = self->width;

    solidObjectSetBox(self, &self->pos, width, 0x3000, width);
}

/* @implements ov0:020EC204 ds arenaCoinThrow */
void arenaCoinThrow(CoinThing *self)
{
    mapAddFixed(self, 0xE91, 0xE92, 0, 0);
    if (sceneIsCoinRace(gLevel)) {
        gRacers[self->player]->coins--;
    } else {
        gRacers[self->player]->coins = 0;
    }
    self->box.flags &= ~1;
    arenaCoinHitInit(self);
    self->dropTime = gTime;
    objectSetState(self, coinFly7);
}

/* @implements ov0:020EC290 ds arenaCoinDrop
   the racer has lost it: some way off, told to all */
void arenaCoinDrop(CoinThing *self)
{
    MessageDrop message;
    u8 angle = randomBelow(&gRandom, 0x100);
    s32 rise = randomBelow(&gRandom, 0x19A);

    self->angle = angle << 12;
    self->rise = rise + 0x266;
    gRacers[self->player]->bankTime = gTime;
    messageDropMake(&message, self->id, &self->pos, angle, rise, gTime);
    NET_SEND(message, NET_EVERYBODY);
    arenaCoinThrow(self);
}

/* @implements ov0:020EC3A8 ds arenaCoinGoToBase */
void arenaCoinGoToBase(CoinThing *self, ThingSetup *base)
{
    self->base = base;
    objectSetState(self, coinToBase6);
}

/* @implements ov0:020EC3C0 ds arenaCoinReset */
void arenaCoinReset(CoinThing *self)
{
    sceneIsCoinRace(gLevel);
    placedSetPos(self, self->setup->x, self->setup->y, self->setup->z);
    self->player = ARENA_NOBODY;
    objectSetState(self, coinWait5);
}

/* @implements ov0:020EC3F8 ds arenaCoinSetFrom */
void arenaCoinSetFrom(CoinThing *self)
{
    self->box.from.x = self->pos.x;
    self->box.from.y = self->pos.y;
    self->box.from.z = self->pos.z;
}

/* @implements ov0:020EC410 ds arenaCoinSetTo */
void arenaCoinSetTo(CoinThing *self)
{
    self->box.to.x = self->pos.x;
    self->box.to.y = self->pos.y;
    self->box.to.z = self->pos.z;
    arenaCoinSetBounds(self);
}

/* @implements ov0:020EC430 ds arenaCoinWait
   state: at its place */
void arenaCoinWait(CoinThing *self)
{
    if (objectIsNewState(self)) {
        mapAddFixed(self, 0xE91, 0xE92, 0, 0);
        arenaCoinSetBounds(self);
        sceneItemHide(&self->vtDrawable, FALSE);
        self->box.flags &= ~1;
        colliderPlace(&self->box, &self->pos);
    }
}

/* @implements ov0:020EC480 ds arenaCoinLie
   state: where it fell, for a minute; without ground there it goes back to its last bounce or to its place */
void arenaCoinLie(CoinThing *self)
{
    BOOL online = arenaIsOnline();

    if (objectIsNewState(self)) {
        if (self->floor == ARENA_NO_GROUND) {
            Vec at = self->pos;

            at.y += 0x1000;
            if (!areaTreeFindGround(gTrack, &at, &at, 0, 0, 0)) {
                if (online) {
                    if (vecIsZero(&self->lastPos)) {
                        objectKill(self);
                    } else {
                        at.x = self->lastPos.x;
                        at.y = self->lastPos.y;
                        at.z = self->lastPos.z;
                        at.y += 0x800;
                        if (areaTreeFindGround(gTrack, &at, &at, 0, 0, 0)) {
                            self->pos.x = at.x;
                            self->pos.y = at.y;
                            self->pos.z = at.z;
                        } else {
                            objectKill(self);
                        }
                    }
                } else {
                    arenaCoinReset(self);
                }
            } else {
                self->pos.x = at.x;
                self->pos.y = at.y;
                self->pos.z = at.z;
            }
        }
        self->ticks = 0;
        arenaCoinSetFrom(self);
        arenaCoinSetTo(self);
        self->box.flags &= ~1;
    }
    if (self->floor != ARENA_NO_GROUND && self->floor > self->pos.y) {
        self->pos.y += FX_MulFunc(self->floor - self->pos.y, 0xCD);
    }
    self->ticks++;
    if (self->ticks & 1) {
        self->box.flags &= ~1;
    }
    if (self->ticks > COIN_LIE_FRAMES && !online) {
        arenaCoinReset(self);
    }
}

/* @implements ov0:020EC5DC ds arenaCoinTaken
   state: in the row behind its racer; it shrinks a little */
void arenaCoinTaken(CoinThing *self)
{
    if (objectIsNewState(self)) {
        mapRemoveFixed(self);
    }
    if (!gRacers[self->player]->inGame) {
        if (sceneIsCoinRace(gLevel)) {
            objectKill(self);
        } else {
            arenaCoinReset(self);
        }
        return;
    }
    followerGetPos((Follower *) &self->vt, &self->pos);
    arenaCoinSetBounds(self);
    if (self->size > 0x666) {
        self->size -= 0x29;
    } else {
        self->size = 0x666;
    }
}

/* @implements ov0:020EC654 ds arenaCoinFly
   state: thrown; it bounces until it is slow and on level ground */
void arenaCoinFly(CoinThing *self)
{
    BOOL online = arenaIsOnline();
    Vec next;
    BOOL hit;

    if (objectIsNewState(self)) {
        fx32 sine;
        fx32 cosine = fxSinCos(self->angle, &sine);

        self->velocity.x = FX_MulFunc(0x266, sine);
        self->velocity.z = FX_MulFunc(0x266, cosine);
        self->velocity.y = self->rise;
        self->ticks = 0;
        vecZero(&self->lastPos);
    }
    self->velocity.y -= 0x29;
    vecScale(0xFD7, &self->velocity, &self->velocity);
    VEC_Add(&self->velocity, &self->pos, &next);
    hit = areaTreeHitLine(gGround->ground, &self->pos, &next, &self->hit);
    if (self->floor != ARENA_NO_GROUND && next.y < self->floor) {
        objectSetState(self, coinLie11);
    }
    if (hit) {
        Vec normal;
        normal.x = self->hit.normalX;
        normal.y = self->hit.normalY;
        normal.z = self->hit.normalZ;
        Vec up = { 0, 0x1000, 0 };
        if ((vecLengthSquared(&self->velocity) < 8
             || (arenaAbs(VEC_DotProduct(&normal, &self->velocity)) <= 0x14 && vecLengthSquared(&self->velocity) < 0x52))
            && VEC_DotProduct(&normal, &up) > 0x99A) {
            objectSetState(self, coinLie2);
        } else {
            Vec push;
            fx32 bounce;

            vecScale(arenaAbs(VEC_DotProduct(&self->velocity, &normal)), &normal, &push);
            bounce = 0xD48;
            if (self->hit.surface & 0x20080) {
                bounce = 0x333;
            }
            VEC_MultAdd(bounce + 0x1000, &push, &self->velocity, &self->velocity);
            self->lastPos.x = self->pos.x;
            self->lastPos.y = self->pos.y;
            self->lastPos.z = self->pos.z;
        }
    } else {
        self->pos.x = next.x;
        self->pos.y = next.y;
        self->pos.z = next.z;
    }
    self->ticks++;
    if (online) {
        if (self->ticks > COIN_FLY_FRAMES_ONLINE) {
            objectSetState(self, coinLie4);
        }
    } else if (self->ticks > COIN_FLY_FRAMES) {
        arenaCoinReset(self);
    }
}

/* @implements ov0:020EC844 ds arenaCoinToBase
   state: in a high bow to the base, each ten frames after the one before it */
void arenaCoinToBase(CoinThing *self)
{
    if (objectIsNewState(self)) {
        fx32 z = self->base->z - self->pos.z;
        fx32 x = self->base->x - self->pos.x;

        self->velocity.x = divideS32(x, 47);
        self->velocity.y = 0x3D7;
        self->velocity.z = divideS32(z, 47);
        self->ticks = 0;
    }
    self->ticks++;
    if (self->ticks > self->place * 10) {
        self->velocity.y -= 0x29;
        VEC_Add(&self->velocity, &self->pos, &self->pos);
    }
    if (self->velocity.y < -0x3D7) {
        objectSetState(self, coinBanked3);
    }
}

/* @implements ov0:020EC8E4 ds arenaCoinBanked
   state: gone for a minute, then back at its place */
void arenaCoinBanked(CoinThing *self)
{
    if (objectIsNewState(self)) {
        self->ticks = gTime;
        mapRemoveFixed(self);
        sceneItemHide(&self->vtDrawable, TRUE);
    }
    if (gTime - self->ticks > COIN_LIE_FRAMES) {
        arenaCoinReset(self);
        self->ticks = gTime;
    }
}

/* @implements ov0:020EC938 ds arenaCoinPartDraw
   from the part at 0x48 to the whole: the compiler's step */
asm void arenaCoinPartDraw(void)
{
    push {r2}
    ldr r2, =0xFFFFFFB8
    add r0, r2, r0
    pop {r2}
    mov r12, r2
    ldr r2, =arenaCoinDraw
    push {r2}
    mov r2, r12
    pop {pc}
}

/* @implements ov0:020EC954 ds arenaCoinFollowerGoToBase
   from here on: from the part at 0xA4 */
asm void arenaCoinFollowerGoToBase(void)
{
    push {r2}
    ldr r2, =0xFFFFFF5C
    add r0, r2, r0
    pop {r2}
    mov r12, r2
    ldr r2, =arenaCoinGoToBase
    push {r2}
    mov r2, r12
    pop {pc}
}

/* @implements ov0:020EC970 ds arenaCoinFollowerDrop */
asm void arenaCoinFollowerDrop(void)
{
    push {r2}
    ldr r2, =0xFFFFFF5C
    add r0, r2, r0
    pop {r2}
    mov r12, r2
    ldr r2, =arenaCoinDrop
    push {r2}
    mov r2, r12
    pop {pc}
}

}
