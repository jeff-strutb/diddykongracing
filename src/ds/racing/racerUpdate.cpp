/* racerUpdate.cpp: what is done for a racer every frame while it drives: its buttons, the bubble, the chutes, the
   slipstream of another racer, the boost, and what has hit it since the last frame. Racer.hits collects the hits;
   racerUpdateHits turns them into a spin, a bubble or a boost. At the end how a racer is set down on the course. */
#include "racerbase.h"

extern "C" {

static inline void flameSetWay(Flame *flame, const Vec *way) {
    flame->velocity.x = way->x;
    flame->velocity.y = way->y;
    flame->velocity.z = way->z;
}

static inline void windSetWay(Wind *wind, fx32 x, fx32 y, fx32 z) {
    wind->way.x = x;
    wind->way.y = y;
    wind->way.z = z;
}

static inline void flameEnd(Flame *flame) {
    flame->mode = 2;
    flame->puffTime = 0;
}

extern u8 gTajRace;
extern const s32 racerSquashDown[5];                 /* the height while it is flattened */
extern const s32 racerSquashBackHeights[10], racerSquashBackWidths[10];        /* height and width while it springs back */

void racerReadButtons(Racer *self, u16 pressed, u16 held);
void boostMeterHide(Carried *carried);
void boostMeterShow(Carried *carried);
void arenaWatchLater(void *game, s32 frames);
void streaksAdd(Wind *wind, s32 count);
void racerGlowBegin(Flame *flame, s32 kind);
s32 characterRandomVoice(s32 character, s32 a);
void padRemoveUser(u8 *pads, RacerPad *pad);
fx32 trackDrawGetLowest(void *tree);
Racer *cameraControlGetOwner(Views *views);
void surfaceHitsInit(SurfaceHits *hits, s16 max, SurfaceTest wanted);
void areaTreeHitRay(void *tree, const Ray *ray, SurfaceHits *hits);
BOOL areaTreeHitLine(void *tree, const Vec *from, const Vec *to, SurfaceHits *hits);
BOOL surfaceForRacerHead(u32 flags);
BOOL surfaceTestWheel(u32 flags);
BOOL surfaceTestCar(u32 flags);

/* @implements main:0203874C ds racerSteerOtherwise
   nothing; one that does not listen to the pad has its own */
void racerSteerOtherwise(Racer *self) {
}

/* @implements main:02038750 ds racerUpdateMotion
   one frame of the drive, whoever holds the wheel */
void racerUpdateMotion(Racer *self) {
    if (self->slowTime != 0) {
        self->slowTime--;
        if (self->slowTime < 0)
            self->slowTime = 0;
    }
    if (self->spinTime != 0) {
        self->spinTime--;
        if (self->spinTime < 0)
            self->spinTime = 0;
    }
    if (self->setup->control == CONTROL_PLAYER) {
        padUpdate(&self->pad, gPad, self->buttonMap);
        if (self->driveKind == 0)
            racerReadButtons(self, self->pad.pressed, self->pad.held);
        else if (self->driveKind == 1)
            self->steerOtherwise();
    } else if (self->setup->control == CONTROL_COMPUTER)
        racerThink(self);
    if (gRaceTrack == 17 || gRaceTrack == 5)
        racerUpdateChute(self);
    racerUpdateSlide(self);
    racerUpdateButtons(self);
    racerUpdateHits(self);
    if (self->hurtWait > 0)
        self->hurtWait--;
    racerUpdateSquash(self);
    racerUpdateMagnet(self);
    self->updateSpin();
    racerUpdateBubble(self);
    racerUpdateBoost(self);
    racerUpdateSlipstream(self);
    if (self->control != 1) {
        if (!self->moved && self->speed > 0x1000)
            self->moved = TRUE;
        self->drive();
    } else
        MI_CpuFill8(&self->buttons, 0, sizeof(self->buttons));
    self->updateLean();
    placedGetMtx(self, &self->bones);
    racerUpdateShield(self);
    self->updateFlame();
    self->lastPlace = self->place;
    if (self->wheelsOnGround != 0)
        self->landPlace = self->place;
}

/* @implements main:020388C4 ds racerUpdateBubble
   the bubble slows it down and lifts it, but not into a ceiling */
void racerUpdateBubble(Racer *self) {
    if (self->bubbleTime != 0) {
        if (self->bubbleLifts) {
            SurfaceHits hits;
            Vec from = self->pos;
            Vec to = self->pos;
            Vec at;
            Vec way;
            fx32 room, left;
            to.y += 0x4000;
            surfaceHitsInit(&hits, 1, surfaceTestCar);
            if (areaTreeHitLine(gGround->tree, &from, &to, &hits)) {
                VEC_Subtract(&to, &from, &way);
                vecMultAdd64(hits.nearest, &way, &from, &at);
                room = VEC_Distance(&self->pos, &at);
            } else
                room = 0x7FFFFFFF;
            self->wheelsOnGround = 0;
            self->wheelsOnWater = 0;
            self->groundWheels = 0;
            self->waterWheels = 0;
            left = self->bubbleTop - self->pos.y;
            room -= 0x1800;
            if (room > 0 && left > 0) {
                if (self->velocity.y < 0x1200)
                    self->velocity.y += 0x70;
            } else
                self->velocity.y = FX_MUL(self->velocity.y, 0xD9A);
        }
        self->velocity.x = FX_MUL(self->velocity.x, 0xD9A);
        self->velocity.z = FX_MUL(self->velocity.z, 0xD9A);
        self->bubbleTime--;
    }
}

/* @implements main:02038A1C ds racerUpdateSlide
   a stretch of track 18 without a hold for the wheels */
void racerUpdateSlide(Racer *self) {
    if (gRaceTrack == 18) {
        self->noFriction = FALSE;
        if (self->place == 17) {
            self->noFriction = TRUE;
            self->wheelsOnGround = 0;
        }
    }
}

/* @implements main:02038A4C ds racerUpdateChute
   between two places of the tracks 17 and 5 a chute takes hold of it and shoots it along; it can only lean aside */
void racerUpdateChute(Racer *self) {
    u8 was = self->inChute;
    fx32 heading = 0;
    fx32 width;
    BOOL enters;
    self->atChute = FALSE;
    width = 0;
    enters = FALSE;
    if (self->spin != 0)
        self->spin = fxApproach(self->spin, 0, 0x148);
    if (gRaceTrack == 17) {
        if (self->place == 45) {
            width = 0x10000;
            heading = 0xD0C20;
            self->atChute = TRUE;
            if (self->lastPlace == 44)
                enters = TRUE;
        }
        if (self->lastPlace == 45 && self->place == 46)
            self->inChute = FALSE;
        if (self->place == 50) {
            width = 0x10000;
            heading = 0x94749;
            self->atChute = TRUE;
            if (self->lastPlace == 49)
                enters = TRUE;
        }
        if (self->lastPlace == 50 && self->place == 51)
            self->inChute = FALSE;
    }
    if (gRaceTrack == 5) {
        if (self->place == 8) {
            heading = 0x7300;
            width = 0x10000;
            self->atChute = TRUE;
            if (self->lastPlace == 7)
                enters = TRUE;
        }
        if (self->lastPlace == 8 && self->place == 9)
            self->inChute = FALSE;
    }
    if (!self->inChute && enters) {
        self->spin = angleWay(-self->rot.y, heading);
        self->heading = heading;
        Vec v;
        fx32 sin, cos;
        vecSet(&v, 0, 0, -self->speed);
        cos = fxSinCos(-heading, &sin);
        vecTurnY(&v, &v, sin, cos);
        self->velocity.x = v.x;
        self->velocity.y = v.y;
        self->velocity.z = v.z;
        self->inChute = TRUE;
        if (self->carried && self->carried->started == 1)
            boostMeterHide(self->carried);
    }
    if (!was && self->inChute) {
        soundPlaySimple(0x38, soundGetVolumeFrom(0x1000, &self->pos, gCameras->view), 3, 0);
        racerStartBoost(self, 13);
    } else if (was && !self->inChute) {
        self->boost = 1;
        if (self->carried && self->carried->started == 1)
            boostMeterShow(self->carried);
    }
    if (self->inChute) {
        if (self->up.y < 0)
            width = -width;
        if (self->buttons.left)
            heading -= width;
        if (self->buttons.right)
            heading += width;
        self->heading += (heading - self->heading) * 0x1000 >> 15;
    }
}

/* @implements main:02038C7C ds racerUpdateButtons
   the three that have to do with the item */
void racerUpdateButtons(Racer *self) {
    if (!self->atChute && self->buttons.useItem) {
        if (self->notDrifting)
            self->setState(3);
        self->useItem(TRUE, 0);
    }
    if (!sceneIsWorld(gLevel)) {
        if (self->buttons.upgradeItem)
            racerUpgradeItem(self);
        if (self->buttons.dropItem)
            racerLoseItem(self, TRUE);
    }
}

/* @implements main:02038CEC ds racerUpdateSlipstream
   behind another racer it gets faster, and the player sees the wind */
void racerUpdateSlipstream(Racer *self) {
    Racer *ahead;
    self->topSpeedBonus = 0;
    self->powerBonus = 0;
    ahead = self->slipRacer;
    if (ahead) {
        if (self->slipWait != 0) {
            self->slipWait--;
            return;
        }
        self->updateBonus();
        if (racerGetPlayer(self) == playersGetLocal()) {
            if (self->slipShow != 0)
                self->slipShow--;
            if (!(gFrame & 3)) {
                const Vec *pos = &ahead->pos;
                fx32 z = pos->z, y = pos->y, x = pos->x;
                s32 life;
                fx32 wayY, wayZ;
                s32 count;
                fx32 wayX;
                wayZ = self->slipWay.z * 0x280 >> 12;
                wayY = self->slipWay.y * 0x280 >> 12;
                wayX = self->slipWay.x * 0x280 >> 12;
                life = self->slip * 90 >> 12;
                count = (self->slip + 0x800) * 4 >> 12;
                if (count > 4)
                    count = 4;
                placedSetPos(self->wind, x, y + 0x99A, z);
                self->wind->gravity = 0;
                self->wind->colour = 0x7FFF;
                self->wind->tipColour = 0x7FFF;
                self->wind->startSpeed = 0;
                windSetWay(self->wind, wayX, wayY, wayZ);
                self->wind->radius = 0x666;
                self->wind->flatness = 0x1000;
                self->wind->width = life + 4;
                streaksAdd(self->wind, count);
            }
        }
    } else {
        if (self->slipWait < 120)
            self->slipWait++;
        if (self->slipShow != 5)
            self->slipShow++;
    }
}

/* @implements main:02038E54 ds racerPlaceFlame
   at its bone, or on the racer when it has none. The game's mistake: a flame that is off goes to a random place */
void racerPlaceFlame(Racer *self) {
    Vec at;
    if (self->flameBone == -1) {
        at.x = self->pos.x;
        at.y = self->pos.y;
        at.z = self->pos.z;
    } else if (self->flame && self->flame->mode != 0)
        modelGetPointAt(&self->body, self->flameBone, &self->bones, &at);
    placedSetPos(self->flame, at.x, at.y, at.z);
    self->flame->rot.y = self->rot.y;
    self->flame->rot.x = self->rot.x;
}

/* @implements main:02038EBC ds racerUpdateBoost
   one from the course waits until the racer points its way; it lasts longer with the foot down */
void racerUpdateBoost(Racer *self) {
    if (self->boost != 0) {
        fx32 aside;
        if (racerGetPlayer(self) == playersGetLocal())
            rumbleStartShort(0x29, 2);
        aside = racerAbs(angleWay(self->heading, -self->boostWay.y));
        if (!self->boostAside || aside <= 0x8000) {
            self->boostAside = FALSE;
            if (self->buttons.accel)
                self->boost -= self->boostKind->use;
            else
                self->boost -= self->boostKind->idleUse;
            if (self->boost <= 0) {
                self->boost = 0;
                self->setState(8);
                flameEnd(self->flame);
            } else {
                Vec none;
                vecZero(&none);
                flameSetWay(self->flame, &none);
                if (self->flame->mode == 0)
                    racerGlowBegin(self->flame, self->boostKind->flame);
                self->boostSpeed = fxApproach(self->boostSpeed,
                    self->buttons.accel ? self->boostKind->speed : self->boostKind->idleSpeed, self->boostKind->part);
            }
        }
    }
}

/* @implements main:02038FD4 ds racerUpdateHits
   a shield, a chute and the time after the last hit keep all of them off. The game's mistake: a hit with nobody
   behind it, on the player, reads the name of nobody */
void racerUpdateHits(Racer *self) {
    if (self->inChute)
        self->hits &= HIT_BOOST;
    if (self->hits != 0) {
        if ((self->hits & (HIT_SPIN | HIT_SPIN_LONG)) && self->hurtWait <= 0 && !self->inChute && !racerHasShieldInline(self)) {
            if (self->hits & HIT_SPIN_LONG)
                self->spinOut(0x4CD);
            else
                self->spinOut(0);
            racerDropCargo(self);
            racerLoseLife(self, FALSE);
            self->setState(2);
            self->hurtWait = 150;
            if (playersGetLocal() == racerGetPlayer(self))
                soundPlaySimple(8, 0x1000, 4, 0);
        }
        if ((self->hits & HIT_SPIN_KEEP) && self->hurtWait <= 0 && !self->inChute && !racerHasShieldInline(self)) {
            self->spinOut(0);
            self->setState(2);
            self->hurtWait = 150;
            if (playersGetLocal() == racerGetPlayer(self))
                soundPlaySimple(8, 0x1000, 4, 0);
        }
        if ((self->hits & HIT_ROLL) && self->hurtWait <= 0 && !self->inChute && !racerHasShieldInline(self)) {
            s32 group, volume;
            self->turnAround(180, TRUE);
            racerDropCargo(self);
            racerLoseLife(self, FALSE);
            self->setState(2);
            self->hurtWait = 150;
            group = 3;
            if (playersGetLocal() == racerGetPlayer(self)) {
                soundPlaySimple(8, 0x1000, 4, 0);
                group = 4;
            }
            volume = soundGetVolumeFrom(0x1000, &self->pos, gCameras->view);
            if (volume)
                soundPlaySimple(0x32, volume, group, 0);
        }
        if ((self->hits & HIT_BUBBLE) && self->hurtWait <= 0 && !self->inChute && !racerHasShieldInline(self)) {
            s32 group, volume;
            if (sceneIsBoss(gLevel) && gRaceKind == 3)
                racerCatchInBubble(self, 60);
            else
                racerCatchInBubble(self, 120);
            racerDropCargo(self);
            racerLoseLife(self, FALSE);
            self->hurtWait = 150;
            group = 3;
            if (playersGetLocal() == racerGetPlayer(self)) {
                soundPlaySimple(8, 0x1000, 4, 0);
                group = 4;
            }
            volume = soundGetVolumeFrom(0x1000, &self->pos, gCameras->view);
            if (volume)
                soundPlaySimple(0x32, volume, group, 0);
        }
        if (self->bubbleTime == 0 && (self->hits & HIT_BOOST)) {
            s32 kind, sound, volume;
            BOOL fresh;
            if (self->buttons.accel) {
                kind = 1;
                sound = 0x2E;
            } else {
                kind = 2;
                sound = 0x38;
            }
            volume = soundGetVolumeAt(0x1000, &self->pos, &gCameras->view->ear, 0x190000, 10);
            fresh = self->boostTold == 3 || self->boostTold == 4 || self->boostTold == 5;
            if (self->boost < 10 || fresh) {
                if (self->boostSound)
                    soundStop(self->boostSound);
                self->boostSound = soundPlaySimple(sound, volume, 3, 0);
            }
            racerStartBoost(self, kind);
        }
        if (sceneIsRace(gLevel) && !gTajRace
                && (self->hits & (HIT_SPIN | HIT_SPIN_LONG | HIT_ROLL | HIT_BUBBLE))) {
            s32 local = playersGetLocal();
            Racer *by = self->hitBy;
            s32 byPlayer, volume;
            if (by != self && !playersAreMany()) {
                if (by && local == by->player)
                    hudSend(0x1A, 0, 0x20 | self->setup->character);
                else if (local == self->player)
                    hudSend(0x1A, 0, 0x30 | by->setup->character);
            }
            byPlayer = by ? by->player : -1;
            if (local == self->player || byPlayer == local)
                volume = 0x1000;
            else
                volume = soundGetVolumeFrom(0x1000, &self->pos, gCameras->view);
            if (volume > 0)
                soundPlaySimple(characterRandomVoice(self->setup->character, 1), volume, 3, 0);
        }
    }
    self->hits = 0;
}

/* @implements main:020393BC ds racerDoNothing1 */
void racerDoNothing1(Racer *self) {
}

/* @implements main:020393C0 ds racerUpdateSquash
   five frames down, a second flat, ten to spring back */
void racerUpdateSquash(Racer *self) {
    s32 t = self->squashTime;
    if (t >= 0) {
        if (t < 5)
            self->scale.y = racerSquashDown[t];
        else if (t >= 5 && t < 60)
            self->scale.y = 0x19A;
        else if (t < 70) {
            t -= 60;
            self->scale.y = racerSquashBackHeights[t];
            self->scale.z = self->scale.x = racerSquashBackWidths[t];
            if (t == 0) {
                s32 volume = soundGetVolumeAt(0x1000, &self->pos, &gCameras->view->ear, 0x640000, 3);
                if (volume > 0)
                    soundPlaySimple(0xC7, volume, 2, 0);
            }
        } else {
            self->squashTime = -2;
            self->scale.z = self->scale.x = self->scale.y = 0xD9A;
        }
        self->squashTime++;
    }
}

/* @implements main:0203946C ds racerComeBack
   out of lives: a second later it goes up in smoke, and the player watches the others */
void racerComeBack(Racer *self) {
    if ((gLevel == 0x81 || gLevel == 0x82) && self->outTime != -1 && gTime > self->outTime + 60 && self->visible) {
        objectListMakeOwn(gObjects, 0x5C, 4, self->pos.x, self->pos.y, self->pos.z);
        racerHide(self);
        if (racerGetPlayer(self) == playersGetLocal()) {
            padRemoveUser(gPad, &self->pad);
            arenaWatchLater(gScene, 60);
        }
    }
}

/* @implements main:020394F4 ds racerCheckLost
   under the whole track, or, for the player, a while with nothing below: back to the course */
void racerCheckLost(Racer *self) {
    if (self->setup->control != CONTROL_NETWORK) {
        if (self->pos.y < trackDrawGetLowest(gGround->tree) - 0x5000)
            racerPutBack(self, 0);
        if (sceneIsTajRace(gLevel)) {
            if (racerIsLocal(self)) {
                if (self->wheelsOnGround != 0 || self->wheelsOnWater != 0)
                    self->lostTime = 0;
                else if (self->bubbleTime == 0 && racerGetHeight(self, 0xA000, 0) == 0x7FFFFFFF)
                    self->lostTime++;
            } else
                self->lostTime = 0;
            if (self->lostTime >= 2) {
                self->velocity.x = FX_MulFunc(self->velocity.x, 0xE66);
                self->velocity.z = FX_MulFunc(self->velocity.z, 0xE66);
                self->velocity.y -= 0x90;
                if (self->boost > 1)
                    self->boost = 1;
            }
            if (self->lostTime >= 18) {
                racerPutBack(self, 0);
                self->lostTime = 0;
            }
        }
    }
}

/* @implements main:020395F4 ds racerSetNoStats
   nothing; a racer without the car's engine */
void racerSetNoStats(Racer *self, RacerStats *stats, BOOL a) {
}

/* @implements main:020395F8 ds racerSquash
   something heavy came down on it */
void racerSquash(Racer *self) {
    BOOL starts = FALSE;
    if (self->squashTime == -1) {
        self->squashTime = 0;
        starts = TRUE;
    } else if (self->squashTime > 5 && self->squashTime < 60)
        self->squashTime = 5;
    else if (self->squashTime >= 60) {
        self->squashTime = 2;
        starts = TRUE;
    }
    if (starts) {
        s32 volume = soundGetVolumeAt(0x1000, &self->pos, &gCameras->view->ear, 0x640000, 3);
        if (volume > 0)
            soundPlaySimple(0xC8, volume, 2, 0);
        if (racerGetPlayer(self) == playersGetLocal())
            rumbleStartHard(0x4CD, 1);
    }
}

/* @implements main:02039684 ds racerMoveSphereTo
   puts the racer where its body sphere stands at that place */
void racerMoveSphereTo(Racer *self, HitSphere *sphere, const Vec *at) {
    if (sphere == &self->bodySphere)
        VEC_Subtract(at, &self->bodyOffset, &self->pos);
}

/* @implements main:020396A4 ds racerPlaceSpheres
   the game's mistake: the place of the one behind goes to the one in front */
void racerPlaceSpheres(Racer *self) {
    Vec at;
    VEC_Add(&self->pos, &racerFrontPlace, &at);
    colliderPlace(&self->frontSphere, &at);
    VEC_Add(&self->pos, &racerBackPlace, &at);
    colliderPlace(&self->frontSphere, &at);
    colliderPlace(&self->bodySphere, &self->pos);
    self->lastPos.x = self->pos.x;
    self->lastPos.y = self->pos.y;
    self->lastPos.z = self->pos.z;
    self->lastPos2.x = self->pos.x;
    self->lastPos2.y = self->pos.y;
    self->lastPos2.z = self->pos.z;
}

/* @implements main:02039720 ds racerLevel */
void racerLevel(Racer *self) {
    self->roll = 0;
    self->pitch = 0;
    self->heading = 0;
}

/* @implements main:02039734 ds racerPlace
   sets it down there, standing still */
void racerPlace(Racer *self, fx32 x, fx32 y, fx32 z, fx32 heading) {
    u32 i;
    placedSetPos(self, x, y, z);
    racerPlaceSpheres(self);
    racerLevel(self);
    self->rot.y = -(heading & 0xFFFFF);
    self->heading = heading;
    if (cameraControlGetOwner(gCameras) == self)
        racerResetView(self);
    self->stop();
    self->reset();
    for (i = 0; i < 4; i++)
        self->wheelFall[i] = 0;
    if (!sceneIsBoss(gLevel))
        self->initPath();
    self->jumped = TRUE;
}

/* @implements main:020397C0 ds racerPlaceOnGround
   the same on the water there, or on the ground near that height but below what hangs over it */
void racerPlaceOnGround(Racer *self, fx32 x, fx32 y, fx32 z, fx32 heading, fx32 height) {
    fx32 water = trackPartsGetWater(gTrack, x, z, NO_WATER, FX32_MAX);
    if (water == NO_WATER) {
        struct { SurfaceHits hits; SurfaceHit more[4]; } above;
        struct { SurfaceHits hits; SurfaceHit more[4]; } below;
        Ray up;
        Ray down;
        Vec at;
        const SurfaceHits *hits;
        surfaceHitsInit(&above.hits, 5, surfaceForRacerHead);
        raySet(&up, x, y, z, y);
        up.to.y += height + 0xA000;
        VEC_Subtract(&up.to, &up.from, &up.way);
        areaTreeHitRay(gGround->tree, &up, &above.hits);
        hits = &above.hits;
        if (hits->count != 0)
            vecMultAdd64(hits->hit[0].when, &up.way, &up.from, &up.to);
        surfaceHitsInit(&below.hits, 5, surfaceTestWheel);
        down.from.x = up.to.x;
        down.from.y = up.to.y;
        down.from.z = up.to.z;
        down.to.y = up.to.y - (height + 0x14000);
        down.to.x = up.to.x;
        down.to.z = up.to.z;
        VEC_Subtract(&down.to, &down.from, &down.way);
        areaTreeHitRay(gGround->tree, &down, &below.hits);
        hits = &below.hits;
        if (hits->count != 0) {
            vecMultAdd64(hits->hit[0].when, &down.way, &down.from, &at);
            at.y += height;
            if (at.y > up.to.y - 0x1000)
                at.y = up.to.y;
        } else {
            at.x = x;
            at.y = y;
            at.z = z;
        }
        if (gVehicle == VEHICLE_PLANE)
            at.y -= 0x100;
        racerPlace(self, at.x, at.y, at.z, heading);
    } else
        racerPlace(self, x, water, z, heading);
}

}
