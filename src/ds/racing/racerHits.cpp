/* racerHits.cpp: what happens to a racer when one of its spheres meets something, and what it loses by a hit: the eggs
   and other things that trail behind it, one of its lives. After that its look in one frame: the dust, the weight, the
   speeds along and across, the shadow, the parts of its kit. */
#include "racerbase.h"

extern "C" {

/* what a sphere met; line and the sphere's way are in the time of one frame */
typedef struct {
    u8 pad00[0x24];
    fx32 weight;                                /* 24 */
    u8 pad28[4];
    s32 owner;                                  /* 2C: a player, or the number of an object */
    u32 kind;                                   /* 30 */
    s32 shape;                                  /* 34: 2 a pole, its height does not count */
} HitThing;
typedef struct { u8 pad00[0xC]; s16 radius; } HitShape;
typedef struct {
    Vec *other, *own;                           /* 00: where both stand */
    Vec from, to;                               /* 08, 14 */
    HitThing *thing;                            /* 20 */
    u8 pad24[8];
    s64 when;                                   /* 2C */
    HitShape *ownShape, *otherShape;            /* 34, 38 */
} RacerHit;
typedef struct { u8 pad000[0x608]; fx32 pathLength; } GameState;
typedef struct { u8 head; u8 bits[8]; } LifeMessage;            /* 0x1E */
typedef struct { u8 pad00[0x24]; } ShadowTexture;

void *objectListFindId(void *objects, s32 id);
void racerVecToFine(const Vec *in, Vec *out);
void followerTrailAdd(Cargo *cargo, void *thing, const Vec *at);
void followerTrailUpdate(Cargo *cargo);
s32 soundPlayAt(s16 sound, s32 volume, s32 a, const Vec *pos, u8 b);
void bossDustSetKind(Trail *dust, s32 kind);
void bossDustSetMax(Trail *dust, s32 a);
void bossDustSetLight(Trail *dust, fx32 light);
void bossDustEmit(Trail *dust, s16 speed, BOOL dry);
void racerBlink(Racer *self);
void solidObjectSetBox(void *self, const Vec *pos, fx32 x, fx32 y, fx32 z);
void animPlayerUpdateSame(void *anim);
s32 divideSmall(s32 a, s32 n);
void twinTrailEmit(Trail *trail, u16 colour, fx32 a, fx32 b, s32 c);
BOOL modelGetBrightness(RacerModel *m);
void modelSetBrightness(RacerModel *m, s16 light);
fx32 trackPartsGetSpeed(void *areas, u32 surface, BOOL a, fx32 b, fx32 c);
void surfaceHitsInit(SurfaceHits *hits, s16 max, SurfaceTest wanted);
void areaTreeHitRay(void *tree, const Ray *ray, SurfaceHits *hits);
BOOL surfaceForRacerHead(u32 flags);
void modelSetColour(RacerModel *m, s16 body, s16 texture, s16 anim);
void modelShowPart(RacerModel *m, s32 part);
void modelHidePart(RacerModel *m, s32 part);
void modelMeasure(RacerModel *m);
s32 driverGetHead(s32 vehicle, s32 kit);
void mapRemoveFixed(Racer *self);
void mapRemove(Racer *self);
void nameTagsRemove(Racer *self);
void textureGetState(s32 light, ShadowTexture *out);
void shadowDraw(void *tree, SurfaceHits *hits, const Vec *rot, const Vec *pos, fx32 size, ShadowTexture *texture, s32 a, u8 *shade, u8 *list);

static inline void lifeMessageSet(LifeMessage *m, u8 player, u8 lives, u32 time) {
    messageStart(&m->head, 0x1E);
    bitsWrite(m->bits, 0, player, 3);
    bitsWrite(m->bits, 3, lives, 5);
    bitsWrite(m->bits, 8, time, 32);
}

/* @implements main:02039908 ds racerHandleHit
   it is pushed off what it met, by the weight of both; a boost and a trap only leave a mark in hits */
void racerHandleHit(Racer *self, RacerHit *hit) {
    Vec at;
    Vec way;
    Vec push;
    Vec next;
    Vec between;
    Vec centre;
    Vec dir;
    switch (hit->thing->kind) {
    case 0xD:                                   /* something that falls */
        if (vecDistanceSquared(hit->own, hit->other) < 0x4000 && !racerHasShieldInline(self) && self->hurtWait <= 0 && !self->inChute)
            racerSquash(self);
        break;
    case 0xB: {                                 /* something that stands */
        fx32 weight, dot, room, part;
        centre = *hit->other;
        room = hit->ownShape->radius + hit->otherShape->radius;
        VEC_Subtract(hit->other, hit->own, &between);
        if (hit->thing->shape == 2)
            between.y = 0;
        dot = VEC_Mag(&between);
        room = room * 16 + 0x18;
        if (dot <= room) {
            VEC_Subtract(&centre, hit->own, &push);
            if (hit->thing->shape == 2)
                push.y = 0;
            VEC_Normalize(&push, &push);
            VEC_MultAdd(room, &push, hit->own, &centre);
            centre.y = hit->other->y;
        }
        weight = self->bodySphere.weight;
        VEC_Subtract(&hit->to, &hit->from, &way);
        VEC_Subtract(hit->own, &centre, &push);
        if (hit->thing->shape == 2)
            push.y = 0;
        VEC_Normalize(&push, &push);
        dot = VEC_DotProduct(&way, &push);
        if (racerGetPlayer(self) == playersGetLocal() && self->setup->control != CONTROL_COMPUTER) {
            fx32 hard = racerAbs(dot);
            if (hard < 0x333)
                rumbleStartShort(0x19A, 2);
            else if (hard >= 0x333 && hard < 0x47B)
                rumbleStartLight(0x19A, 2);
            else if (hard >= 0x47B)
                rumbleStartHard(0x19A, 1);
        }
        part = FX_Div((weight >> 4) * (weight >> 4), weight * 2) >> 4;
        vecScale(FX_Div(dot * part >> 12, weight) << 1, &push, &push);
        VEC_Add(&hit->from, &push, &next);
        vecMultAdd64(hit->when, &next, &centre, &at);
        racerVecToFine(&next, &self->velocity);
        self->bodySphere.to.x = at.x;
        self->bodySphere.to.y = at.y;
        self->bodySphere.to.z = at.z;
        VEC_Subtract(&at, hit->own, &between);
        VEC_Mag(&between);
        break;
    }
    case 9:                                     /* a boost with a way of its own */
        if (self->bubbleTime == 0) {
            Placed *pad = (Placed *) objectListFindId(gObjects, hit->thing->owner);
            fx32 aside;
            const Vec *rot = &pad->rot;
            self->boostWay.x = rot->x;
            self->boostWay.y = rot->y;
            self->boostWay.z = rot->z;
            self->boostAside = FALSE;
            aside = racerAbs(angleWay(self->heading, -self->boostWay.y));
            racerAbs(angleWay(self->pitch, self->boostWay.x));
            if (aside > 0x12000)
                self->boostAside = TRUE;
            self->hits |= HIT_BOOST;
        }
        break;
    case 8:
    case 0xA:
        if (self->bubbleTime == 0) {
            self->boostAside = FALSE;
            self->hits |= HIT_BOOST;
        }
        break;
    case 7: {                                   /* another racer */
        fx32 weight, other, dot, part, hard;
        Racer *racer;
        weight = self->bodySphere.weight;
        other = hit->thing->weight;
        centre = *hit->other;
        VEC_Subtract(&hit->to, &hit->from, &way);
        if (vecToUnit(&way, &dir) < 0x250)
            vecScale(0x250, &dir, &way);
        VEC_Subtract(hit->own, &centre, &push);
        VEC_Normalize(&push, &push);
        dot = VEC_DotProduct(&way, &push);
        part = FX_Div((weight >> 4) * (other >> 4), weight + other) >> 4;
        part = FX_Div(dot * part >> 12, weight);
        vecScale(part, &push, &push);
        VEC_Add(&hit->from, &push, &next);
        vecMultAdd64(hit->when, &next, &centre, &at);
        racerVecToFine(&next, &self->velocity);
        self->bodySphere.to.x = at.x;
        self->bodySphere.to.y = at.y;
        self->bodySphere.to.z = at.z;
        racer = gRacers[hit->thing->owner];
        if (racerHasShieldInline(racer) && self->hurtWait <= 0 && !self->inChute) {
            racerThrowAside(self, 0x1000, TRUE);
            racerDropCargo(self);
            racerLoseLife(self, FALSE);
            self->hurtWait = 150;
            self->setState(2);
        }
        if (racerGetPlayer(self) == playersGetLocal()) {
            hard = racerAbs(part);
            if (hard >= 0x7B && hard < 0x333)
                rumbleStartShort(0xCD, 3);
            else if (hard >= 0x333 && hard < 0x47B)
                rumbleStartLight(0x19A, 2);
            else if (hard >= 0x47B)
                rumbleStartHard(0x19A, 1);
        }
        break;
    }
    case 0x10:
        self->stop();
        break;
    case 0xC:                                   /* these do nothing to it */
    case 0xE:
    case 0xF:
    case 0x11:
    case 0x12:
    case 0x13:
    case 0x14:
        break;
    case 0x1B:
        if (!racerHasShieldInline(self) && self->hurtWait <= 0 && !self->inChute) {
            racerThrowAside(self, 0x1000, TRUE);
            if (racerIsLocal(self))
                rumbleStartHard(0x333, 0);
            self->setState(2);
            self->hurtWait = 150;
        }
        break;
    }
}

/* @implements main:02039DD0 ds racerDropCargo
   the player loses all it pulls, or one of it, or the egg, as the game goes */
void racerDropCargo(Racer *self) {
    if (racerGetPlayer(self) == playersGetLocal()) {
        if (gLevel == 0x83) {
            followerTrailDropAll(self->cargoList);
            hudSend(0x18, 0, 0);
            hudSend(0x18, 4, 0);
            racerPlayHurt(self);
        }
        if (sceneIsCoinRace(gLevel)) {
            if (self->cargo > 0 && self->cargo < 5) {
                s32 left = self->cargo - 1;
                followerTrailDropLast(self->cargoList);
                hudSend(0x18, 0, left);
                if (left == 0)
                    hudSend(0x18, 4, 0);
                hudSendTo(0x1C, self->player, 5, left);
            }
            racerPlayHurt(self);
        }
        if (gLevel == 0x80 && self->egg) {
            placedSetPos(self->egg, self->pos.x, self->pos.y - 0x333, self->pos.z);
            arenaEggDrop(self->egg);
            if (playersAreMany()) {
                EggMessage m;
                eggMessageSet(&m, self->player, &self->egg->pos);
                netMessagesPost(gNet, &m, 0x13, 0xFFFF);
            }
        }
    }
}

/* @implements main:02039F28 ds racerPullCargo
   one thing more trails behind it */
void racerPullCargo(Racer *self, void *thing) {
    Vec at;
    Vec way;
    way.x = fxSin(self->rot.y);
    way.y = 0x4CD;
    way.z = fxCos(self->rot.y);
    VEC_MultAdd(self->cargoList->count << 11, &way, &self->pos, &at);
    at.y += 0x800;
    followerTrailAdd(self->cargoList, thing, &at);
}

/* @implements main:02039F7C ds racerLoseLife
   in the two games with lives, at most once a second; always: another player's machine says so */
void racerLoseLife(Racer *self, BOOL always) {
    if (((gLevel == 0x81 || gLevel == 0x82) && racerGetPlayer(self) == playersGetLocal() && gTime - self->lifeTime > 60)
            || always) {
        self->lives--;
        self->lifeTime = gTime;
        if (self->lives < 0) {
            self->lives = 0;
            return;
        }
        if (racerGetPlayer(self) == playersGetLocal() && playersAreMany()) {
            LifeMessage m;
            lifeMessageSet(&m, self->player, self->lives, gTime);
            netMessagesPost(gNet, &m, 9, 0xFFFF);
        }
        followerTrailDropLast(self->cargoList);
        hudSendTo(0x1C, self->player, 5, self->lives);
        if (racerGetPlayer(self) == playersGetLocal()) {
            hudSend(0x19, 0, self->lives);
            if (self->lives == 0)
                hudSend(0x19, 4, 0);
        }
        if (self->lives == 0) {
            s32 i;
            self->outTime = gTime;
            hudSendTo(0x1C, self->player, 9, 1);
            for (i = 0; i < 3; i++)
                racerEndAura(self, i);
            self->magnetState = 0;
            racerEndShield(self);
        }
    }
}

/* @implements main:0203A0D8 ds racerPlayHurt
   not while the last one still sounds */
void racerPlayHurt(Racer *self) {
    if (self->cargoSound) {
        if (soundIsPlaying(self->cargoSound))
            return;
        self->cargoSound = 0;
    }
    if (racerIsLocal(self))
        self->cargoSound = soundPlaySimple(0x22, 0x1000, 3, 0);
    else
        self->cargoSound = soundPlayAt(0x22, 0x1000, 3, &self->pos, 0);
}

/* @implements main:0203A13C ds racerUpdateDust
   behind both back wheels, one for each ground that gives dust */
void racerUpdateDust(Racer *self) {
    if ((self->flags & 3) && self->trail) {
        Vec left;
        Vec right;
        VEC_Subtract(&self->trail->left, &self->pos, &left);
        VEC_Subtract(&self->trail->right, &self->pos, &right);
        racerSetDust(self, &self->dust[0], 1, &left, &right);
        racerSetDust(self, &self->dust[1], 2, &left, &right);
        racerSetDust(self, &self->dust[2], 3, &left, &right);
    }
}

/* @implements main:0203A1B4 ds racerSetDust
   made when a wheel first stands on that ground */
void racerSetDust(Racer *self, Trail **dust, s32 which, const Vec *left, const Vec *right) {
    u32 surface = self->surface & 0xF800;
    BOOL local = racerIsLocal(self);
    BOOL on;
    bool dry;
    on = dry = FALSE;
    if (self->groundWheels) {
        switch (which) {
        case 1:
            if (surface & 0x1000) {
                on = TRUE;
                if (!(surface & 0x800))
                    dry = TRUE;
            }
            break;
        case 2:
            if (surface & 0x2000) {
                on = TRUE;
                if (!(surface & 0x800))
                    dry = TRUE;
            }
            break;
        case 3:
            if (surface & 0x4000) {
                on = TRUE;
                if (!(surface & 0x800))
                    dry = TRUE;
            }
            break;
        }
    }
    if (on) {
        if (!*dust) {
            *dust = (Trail *) objectListMakeOwn(gObjects, 0x118, 4, self->pos.x, self->pos.y, self->pos.z);
            bossDustSetKind(*dust, which);
            bossDustSetMax(*dust, local ? 8 : 4);
        }
        if (left) {
            (*dust)->left = *left;
        }
        if (right) {
            (*dust)->right = *right;
        }
        placedSetPos(*dust, self->pos.x, self->pos.y, self->pos.z);
        (*dust)->rot.y = self->rot.y;
        bossDustSetLight(*dust, self->light);
        if (self->speed > 0x19A)
            bossDustEmit(*dust, self->speed >> 2, dry);
    }
}

/* @implements main:0203A2FC ds racerUpdate
   the frame of one that can be seen: it drives, then its look and its three spheres follow */
void racerUpdate(Racer *self) {
    if (self->visible) {
        Mtx33 m;
        Vec angle;
        Vec front;
        Vec back;
        fx32 x, y, z;
        MI_CpuFill8(&self->buttons, 0, sizeof(self->buttons));
        racerCheckLost(self);
        self->bodySphere.from.x = self->pos.x;
        self->bodySphere.from.y = self->pos.y;
        self->bodySphere.from.z = self->pos.z;
        self->frontSphere.from.x = self->pos.x;
        self->frontSphere.from.y = self->pos.y;
        self->frontSphere.from.z = self->pos.z;
        self->backSphere.from.x = self->pos.x;
        self->backSphere.from.y = self->pos.y;
        self->backSphere.from.z = self->pos.z;
        self->updateMotion();
        if (self->face)
            self->face->camera = gCameras->view->camera;
        self->updateSpeeds();
        self->updateState();
        self->updateTrail();
        self->updateDust();
        self->updateSound();
        racerUpdateTune(self);
        racerUpdateCarried(self);
        racerComeBack(self);
        self->updateWeight();
        if (self->cargoList)
            followerTrailUpdate(self->cargoList);
        racerBlink(self);
        self->getScale(&x, &y, &z);
        solidObjectSetBox(self, &self->pos, x, y, z);
        angle.x = self->pitch;
        angle.y = -self->heading;
        angle.z = self->roll;
        mtx33FromAngles(&m, &angle);
        MTX_MultVec33(&racerBodyPlace, &m, &self->bodyOffset);
        VEC_Add(&self->bodyOffset, &self->pos, &self->bodySphere.to);
        VEC_Add(&self->bodyOffset, &self->bodySphere.from, &self->bodySphere.from);
        MTX_MultVec33(&racerFrontPlace, &m, &front);
        VEC_Add(&front, &self->pos, &self->frontSphere.to);
        VEC_Add(&front, &self->frontSphere.from, &self->frontSphere.from);
        MTX_MultVec33(&racerBackPlace, &m, &back);
        VEC_Add(&back, &self->pos, &self->backSphere.to);
        VEC_Add(&back, &self->backSphere.from, &self->backSphere.from);
        animPlayerUpdateSame(self->anim);
        self->frames++;
    }
}

/* @implements main:0203A4D4 ds racerDoNothing2 */
void racerDoNothing2(Racer *self) {
}

/* @implements main:0203A4D8 ds racerGetTimeLeft
   from the way still to go and what its engine can do */
fx32 racerGetTimeLeft(Racer *self) {
    fx32 way = FX_MulFunc(0x4000 - self->progress, ((GameState *) gScene)->pathLength);
    fx32 pull = FX_Div(self->stats->topSpeed, self->stats->weight) >> 1;
    return FX_MulFunc(divideS32(way, pull), 0x1333);
}

/* @implements main:0203A51C ds racerUpdateTune
   with eight bananas a tune swells up once and dies away */
void racerUpdateTune(Racer *self) {
    if (!self->tuneDone) {
        if (self->bananas == 8 && self->tune == 0) {
            self->tune = soundPlaySimple(0xCD, self->tuneVolume, 3, 1);
            self->tuneVolume = 0x19A;
            self->tuneRises = TRUE;
        }
        if (self->tune != 0) {
            if (self->tuneRises) {
                self->tuneVolume = fxStep(self->tuneVolume, 0x1000, 0x19A);
                soundSetVolume(self->tune, self->tuneVolume);
                if (self->tuneVolume == 0x1000)
                    self->tuneRises = FALSE;
            } else {
                self->tuneVolume = fxStep(self->tuneVolume, 0, 0x1D);
                soundSetVolume(self->tune, self->tuneVolume);
                if (self->tuneVolume == 0) {
                    soundStop(self->tune);
                    self->tune = 0;
                    self->tuneDone = TRUE;
                }
            }
        }
    }
}

/* @implements main:0203A5E0 ds racerUpdateWeight
   above its top speed it pushes harder */
void racerUpdateWeight(Racer *self) {
    fx32 weight = self->stats->weight;
    s32 top = self->stats->topSpeed;
    fx32 over = self->speed - top;
    if (over > 0)
        weight += (0x9000 - weight) * FX_Div(over, 0x9000 - top) >> 12;
    self->bodySphere.weight = weight;
}

/* @implements main:0203A618 ds racerUpdateSpeeds
   the speed, and its share along the way the front wheels point and across it */
void racerUpdateSpeeds(Racer *self) {
    Vec side;
    Vec way;
    Vec ahead;
    Mtx33 m;
    fx32 sin, cos;
    cos = fxSinCos(-self->steerAngle, &sin);
    MTX_RotAxis33(&m, &self->up, sin, cos);
    MTX_MultVec33(&self->forward, &m, &ahead);
    self->speed = vecToUnit(&self->velocity, &way);
    self->forwardSpeed = FX_MulFunc(self->speed, VEC_DotProduct(&ahead, &way));
    cos = fxSinCos(0x40000 - (self->steerAngle >> 1), &sin);
    MTX_RotAxis33(&m, &self->up, sin, cos);
    MTX_MultVec33(&self->forward, &m, &side);
    self->sideSpeed = VEC_DotProduct(&side, &way);
}

static inline void trailStop(Trail *trail) {
    trail->velocity.x = 0;
    trail->velocity.y = 0;
    trail->velocity.z = 0;
}

/* @implements main:0203A6B8 ds racerUpdateTrail
   when it lands and when it slides the back wheels throw up what lies there; the colours of several grounds are mixed */
void racerUpdateTrail(Racer *self) {
    if ((self->flags & 3) && self->leftBone >= 0 && self->rightBone >= 0) {
        BOOL on;
        s32 i;
        modelGetPointAt(&self->body, self->leftBone, &self->bones, &self->trail->left);
        modelGetPointAt(&self->body, self->rightBone, &self->bones, &self->trail->right);
        self->trail->rot.y = self->rot.y;
        trailStop(self->trail);
        on = FALSE;
        if (self->groundWheels) {
            u32 side;
            if (!self->lastGroundWheels)
                on = TRUE;
            side = racerAbs(self->sideSpeed);
            if (side > 0x400 && racerAbs(self->speed > 0xC00)) {
                self->trailTime += side * 0x800 >> 12;
                if (self->trailTime > 0x1000) {
                    on = TRUE;
                    self->trailTime -= 0x1000;
                }
            }
        }
        for (i = 0; i < 4; i++) {
            if (self->wheelWater[i] != NO_WATER) {
                on = FALSE;
                break;
            }
        }
        if (on) {
            s32 red, green, blue, count;
            u32 surface = self->surface & 0xF800;
            count = 0;
            red = 0;
            green = 0;
            blue = 0;
            if (surface == 0x800) {
                const SurfaceKind *kind = &surfaceKinds[1];
                red += kind->red;
                green += kind->green;
                blue += kind->blue;
                count++;
            } else {
                if (surface & 0x1000) {
                    const SurfaceKind *kind = &surfaceKinds[2];
                    red += kind->red;
                    green += kind->green;
                    blue += kind->blue;
                    count++;
                }
                if (surface & 0x2000) {
                    const SurfaceKind *kind = &surfaceKinds[3];
                    red += kind->red;
                    green += kind->green;
                    blue += kind->blue;
                    count++;
                }
                if (surface & 0x4000) {
                    const SurfaceKind *kind = &surfaceKinds[4];
                    red += kind->red;
                    green += kind->green;
                    blue += kind->blue;
                    count++;
                }
                if (sceneIsBoss(gLevel) && (surface & 0x8000)) {
                    const SurfaceKind *kind = &surfaceKinds[3];
                    count++;
                    red = kind->red;
                    green = kind->green;
                    blue = kind->blue;
                }
            }
            if (count > 1) {
                fx32 part = divideSmall(0x1000, count);
                red = red * part >> 12;
                green = green * part >> 12;
                blue = blue * part >> 12;
            }
            twinTrailEmit(self->trail, red | green << 5 | blue << 10, 0x19A, 0x1666, 0x1F);
        }
    }
}

/* @implements main:0203A8B8 ds racerUpdateLight
   body and driver as bright as the ground there */
void racerUpdateLight(Racer *self) {
    fx32 light = trackPartsGetSpeed(gTrack, self->surface, modelGetBrightness(&self->driver), 0xCCD, 0x333);
    modelSetBrightness(&self->driver, light);
    modelSetBrightness(&self->body, light);
    self->light = light;
}

/* @implements main:0203A914 ds racerGetScale
   the box that must be in view for it to be drawn */
void racerGetScale(Racer *self, fx32 *x, fx32 *y, fx32 *z) {
    *x = 0x1000;
    *y = 0x1800;
    *z = 0xE66;
}

/* @implements main:0203A92C ds racerHasRoomAbove
   on the way back along that line: nothing hangs lower than that height */
BOOL racerHasRoomAbove(Racer *self, const Ray *line, fx32 height) {
    struct { SurfaceHits hits; SurfaceHit more[1]; } above;
    Vec at;
    Ray back;
    const SurfaceHits *hits;
    surfaceHitsInit(&above.hits, 2, surfaceForRacerHead);
    back.from.x = line->to.x;
    back.from.y = line->to.y;
    back.from.z = line->to.z;
    back.to.x = line->from.x;
    back.to.y = line->from.y;
    back.to.z = line->from.z;
    VEC_Subtract(&back.to, &back.from, &back.way);
    areaTreeHitRay(gGround->tree, &back, &above.hits);
    hits = &above.hits;
    if (hits->count != 0) {
        vecMultAdd64(hits->hit[0].when, &back.way, &back.from, &at);
        if (at.y - 0x50 >= height)
            return TRUE;
        return FALSE;
    }
    return TRUE;
}

/* @implements main:0203A9AC ds racerGetTilt
   how it lies on ground with that upward way when it points there */
void racerGetTilt(Racer *self, const Vec *up, fx32 heading, fx32 *pitch, fx32 *roll) {
    Vec v;
    fx32 sin, cos;
    cos = fxSinCos(heading, &sin);
    vecTurnY(up, &v, sin, cos);
    *pitch = fxAtan2(v.z, v.y);
    cos = fxSinCos(-*pitch, &sin);
    vecTurnX(&v, &v, sin, cos);
    *roll = -fxAtan2(v.x, v.y);
}

/* @implements main:0203A9F8 ds racerGetHopSpeed */
fx32 racerGetHopSpeed(Racer *self) {
    return 0x429;
}

/* @implements main:0203AA00 ds racerGetDragOf
   of one kind of ground at that speed; 0 to 0x1000, times 0x1000 */
s32 racerGetDragOf(Racer *self, s32 kind, fx32 speed) {
    const SurfaceKind *surface = &surfaceKinds[kind];
    return (surface->low << 12) + speed * (surface->high - surface->low);
}

/* @implements main:0203AA1C ds racerGetDrag
   the mean of all the grounds it stands on; FALSE on the road */
BOOL racerGetDrag(Racer *self, s32 *drag, fx32 speed) {
    s32 count = 0;
    u32 surface;
    *drag = 0;
    surface = self->surface & 0xF800;
    if (!(surface & 0x800)) {
        if (surface & 0x1000) {
            *drag += racerGetDragOf(self, 2, speed);
            count++;
        }
        if (surface & 0x2000) {
            *drag += racerGetDragOf(self, 3, speed);
            count++;
        }
        if (surface & 0x4000) {
            *drag += racerGetDragOf(self, 4, speed);
            count++;
        }
        *drag >>= 12;
        if (count != 0) {
            *drag = divideSmall(*drag, count);
            return TRUE;
        }
    }
    return FALSE;
}

/* @implements main:0203AAA8 ds racerSetKit
   its body, and of the parts that can be bolted on only the one that is; the first one of the plane stays below the
   twelfth */
void racerSetKit(Racer *self, const RacerKit *kit, s32 vehicle) {
    s32 i;
    modelSetColour(&self->body, (s16) kit->red, (s16) kit->green, (s16) kit->blue);
    for (i = 0; i < 14; i++) {
        s32 part = driverGetHead(vehicle, i);
        if (part >= 0) {
            BOOL stays = FALSE;
            if (vehicle == VEHICLE_PLANE && i == 0 && kit->parts <= 11)
                stays = TRUE;
            if (i == kit->parts || stays)
                modelShowPart(&self->body, part);
            else
                modelHidePart(&self->body, part);
        }
    }
    modelMeasure(&self->body);
}

/* @implements main:0203AB18 ds racerIsVisible */
BOOL racerIsVisible(Racer *self) {
    return self->visible;
}

/* @implements main:0203AB24 ds racerHide
   out of the race: nothing can hit it any more */
void racerHide(Racer *self) {
    self->bodySphere.flags |= 1;
    self->frontSphere.flags |= 1;
    self->backSphere.flags |= 1;
    if (self->skid)
        self->skid->on = FALSE;
    mapRemoveFixed(self);
    mapRemove(self);
    if (playersAreMany() && racerGetPlayer(self) != playersGetLocal())
        nameTagsRemove(self);
    self->visible = FALSE;
}

/* @implements main:0203AB94 ds racerResetView */
void racerResetView(Racer *self) {
    self->makeCamera(FALSE);
}

/* @implements main:0203ABA0 ds racerDrawShadow
   not over water */
void racerDrawShadow(Racer *self, s32 a) {
    if (self->lightKind != 0 && self->wheelsOnWater == 0) {
        struct { SurfaceHits hits; SurfaceHit more[19]; } ground;
        ShadowTexture texture;
        textureGetState(self->lightKind, &texture);
        ground.hits.max = 20;
        shadowDraw(gGround->tree, &ground.hits, &self->rot, &self->shadePos, self->scale.x * 0xCA4 >> 12, &texture, a,
            self->shade, self->shadeList);
    }
}

}
