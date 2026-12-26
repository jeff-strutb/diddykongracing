/* weapon.cpp: how a racer uses the balloon he carries: missiles fired by the level of the balloon, and things dropped
   behind him. */
#include "ds.h"
#include "racercore.h"
#include "pickup.h"
#include "shot.h"

/* the objects by their number */
#define MISSILE 0x143
#define MISSILE_HOMING 0x144
#define MISSILE_SWARM 0x14C
#define MISSILE_SILENT 0x14F

extern "C" {

void placedGetRot(void *self, fx32 *x, fx32 *y, fx32 *z);
void ringSetOwner(CourseObject *swarm, s32 owner, fx32 speed, BOOL followsGround, fx32 angle, fx32 a, fx32 b);
BOOL trapWayIsFree(const Vec *from, const Vec *to, fx32 radius);
void missileSetSteer(Shot *self, fx32 x);
void missileSetCone(Shot *self, fx32 x);
void pathMissileSetPlace(Shot *self);
void aimFromAngles(Vec *out, fx32 rx, fx32 ry, fx32 rz);
void hudSend(s32 widget, s32 what, s32 value);
void hudDrop(s32 widget, s32 x);

/* @implements main:0203536C ds racerFireShot */
Shot *racerFireShot(RacerCore *self, s32 kind, fx32 speed, bool followsGround, s32 id) {
    Vec pos;
    fx32 ry, rx, rz;
    fx32 ahead;                                 /* 0 for each kind of vehicle there is */
    bool isAnimated;
    Shot *shot;
    placedGetPos(self, &pos.x, &pos.y, &pos.z);
    placedGetRot(self, &rx, &ry, &rz);
    rx = self->pitch;
    switch (self->kind) {
    case 0xF7:
    case 0xF8:
    case 0xF9:
    case 0xFA:
    case 0xFB:
    case 0xFC:
    case 0xFD:
    case 0xFE:
    case 0xFF:
        ahead = 0;
        break;
    }
    shot = (Shot *) objectListMake(gObjects, kind, 4, pos.x, pos.y, pos.z, id);
    isAnimated = TRUE;
    if (kind == MISSILE_SILENT)
        isAnimated = FALSE;
    shot->launch(self->id, rx, ry, rz, speed, followsGround, ahead, isAnimated);
    shot->shooter = self;
    return shot;
}

/* @implements main:02035410 ds racerDropPickup
   puts it behind him if there is no wall between; otherwise it can sound that this does not go */
Pickup *racerDropPickup(RacerCore *self, s32 kind, fx32 up, fx32 behind, s32 id, bool isChecked, bool sounds) {
    Vec pos;
    placedGetPos(self, &pos.x, &pos.y, &pos.z);
    Vec from = pos;
    if (behind) {
        Vec way;
        fx32 rx, ry, rz;
        placedGetRot(self, &rx, &ry, &rz);
        aimFromAngles(&way, rx, ry, rz);
        VEC_MultAdd(behind, &way, &pos, &pos);
    }
    pos.y += up;
    if (!isChecked || trapWayIsFree(&from, &pos, 0x2E1)) {
        Pickup *pickup = (Pickup *) objectListMake(gObjects, kind, 4, pos.x, pos.y, pos.z, id);
        pickup->owner = self;
        return pickup;
    }
    if (sounds)
        soundPlaySimple(0x1B, FX_ONE, 3, 0);
    return NULL;
}

/* @implements main:020354C0 ds racerFireMissile
   without a number the shot is this machine's own and gets the next one. The balloon's level gives one missile, one of
   several, one that seeks, or a swarm */
BOOL racerFireMissile(RacerCore *self, s32 id) {
    bool isOurs = FALSE;
    bool followsGround;
    Shot *shot;
    if (id == 0) {
        id = objectNewId(self->id);
        isOurs = TRUE;
        self->itemId = id;
    }
    followsGround = TRUE;
    if (self->kind == 0xF9 || self->kind == 0xFF)
        followsGround = FALSE;
    switch (self->itemLevel) {
    case 0:
        shot = racerFireShot(self, MISSILE, 0x119A, followsGround, id);
        missileSetSteer(shot, 0);
        missileSetCone(shot, FX_ONE);
        shot->isOurs = isOurs;
        self->itemShots = 0;
        if (playersGetLocal() == objectGetId(self))
            progressCountItem(gameProgress, 1);
        break;
    case 1:
        shot = racerFireShot(self, MISSILE, 0x119A, followsGround, id);
        missileSetSteer(shot, FX_ONE);
        missileSetCone(shot, 0xF9A);
        shot->isOurs = isOurs;
        self->itemShots--;
        if (playersGetLocal() == objectGetId(self)) {
            if (self->itemShots)
                hudSend(0x15, 0, self->itemShots);
            else
                hudDrop(0x15, -1);
        }
        if (playersGetLocal() == objectGetId(self))
            progressCountItem(gameProgress, 2);
        break;
    case 2:
        if (sceneIsArena(gLevel) || sceneIsCoinRace(gLevel) || sceneIsBoss(gLevel)) {
            shot = racerFireShot(self, MISSILE, 0x119A, followsGround, id);
            missileSetSteer(shot, FX_ONE);
            missileSetCone(shot, 0x333);
            shot->isOurs = isOurs;
        } else {
            shot = racerFireShot(self, MISSILE_HOMING, 0x119A, followsGround, id);
            missileSetSteer(shot, FX_ONE);
            missileSetCone(shot, 0x333);
            pathMissileSetPlace(shot);
            shot->isOurs = isOurs;
        }
        if (playersGetLocal() == objectGetId(self))
            progressCountItem(gameProgress, 3);
        self->itemShots = 0;
        break;
    case 3:
        ringSetOwner(objectListMakeOwn(gObjects, MISSILE_SWARM, 4, self->pos.x, self->pos.y, self->pos.z), self->id, 0x119A,
                      followsGround, 0x14000, 0x666, 0xF33);
        if (playersGetLocal() == objectGetId(self))
            progressCountItem(gameProgress, 4);
        self->itemShots = 0;
        break;
    }
    return TRUE;
}

}
