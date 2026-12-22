/* frog.c: a frog. It hops about its place, away from who comes near, and is run flat by who gets
 * too close. One of them is Drumstick, whom that sets free.
 */
#include "gamestate.h"
#include "kinds.h"

#define STATE_SITS 0
#define STATE_HOPS 1
#define STATE_GOES_FLAT 2
#define STATE_IS_FLAT 3
#define STATE_GETS_UP 4

#define SOUND_FROG_HOP 43
#define SOUND_FROG_FLAT 319
#define SOUND_FROG_UP 320
#define SOUND_DRUMSTICK_FREE 372
#define SOUND_DRUMSTICK_HOP 420

#define HOP_TIME 32
#define HOP_TRIES 4
#define FLAT 0.05f
#define UNLOCKED_DRUMSTICK 2
#define ALL_TROPHIES 0xFF

extern s32 osTvType;                  /* the television's kind: 0 is PAL */

GameState *gameStateGet(void);
s32 racersNear(f32 x, f32 y, f32 z, f32 radius, s32 isFlat, Object **found);
s32 mathAtan2f(f32 x, f32 z);
f32 mathSinf(s16 angle);
f32 mathCosf(s16 angle);
s32 randomRange(s32 low, s32 high);
void soundPointPlay(u16 soundId, f32 x, f32 y, f32 z, u8 kind, void **handle);
s32 menuSettingsSet(u64 flags);
void menuUnlockCodes(s32 flags);
void raceStartScene(void);
void objectFree(Object *obj);
void objectMoveAnywhere(void);
s32 objectMove(Object *obj, f32 x, f32 y, f32 z);
s32 blockHeightsAt(s32 block, f32 x, f32 z, f32 *heights);
s32 menuCodeBit1(void);

/* @implements 0x80042210 us frogInit
   WHAT IT DOES: sets up a frog
   HOW: Drumstick is there only when all trophies are won and he is not free yet
   WAITS: no
   entry: the object, its entry; exit: the state */
void frogInit(Object *obj, FrogEntry *entry) {
    FrogState *frog;

    frog = obj->data.any;
    frog->isDrumstick = entry->isDrumstick;
    frog->homeX = obj->trans.x;
    frog->homeY = obj->trans.y;
    frog->homeZ = obj->trans.z;
    frog->range = entry->range;
    frog->state = STATE_SITS;
    frog->rangeSquared = frog->range * frog->range;
    frog->startX = obj->trans.x;
    frog->startZ = obj->trans.z;
    frog->safeTime = 0;
    frog->height = 1.0f;
    if (frog->isDrumstick) {
        obj->modelIndex = 1;
        if (menuCodeBit1() || (gameStateGet()->trophies & ALL_TROPHIES) != ALL_TROPHIES) {
            objectFree(obj);
        }
    } else {
        obj->modelIndex = 0;
    }
}

/* @implements 0x800422F0 us frogUpdate
   WHAT IT DOES: a frog's frame: sits, hops, or is run flat and gets up again
   HOW: tries four ways for a hop that stays in its range, else hops home; who is within 40 runs
   it over, or sets Drumstick free
   WAITS: no
   entry: the object, the frame's ticks; exit: the object, the unlocked characters */
void frogUpdate(Object *obj, s32 updateRate) {
    f32 updateRateF;
    s32 tries;
    s32 hops;
    s32 isInside;
    f32 dx;
    f32 dy;
    f32 dz;
    f32 arc;
    FrogState *frog;
    f32 heights[32];
    Object *found[10];

    updateRateF = updateRate;
    if (osTvType == 0) {
        updateRateF *= 1.2;
    }
    frog = obj->data.any;
    switch (frog->state) {
        case STATE_SITS:
            hops = FALSE;
            if (frog->safeTime > 0) {
                frog->safeTime -= updateRate;
            }
            if (racersNear(obj->trans.x, obj->trans.y, obj->trans.z, 96.0f, 1, found) > 0) {
                dx = obj->trans.x - found[0]->trans.x;
                dy = obj->trans.y - found[0]->trans.y;
                dz = obj->trans.z - found[0]->trans.z;
                if (frog->safeTime <= 0 && dx * dx + dy * dy + dz * dz < 1600.0f) {
                    if (frog->isDrumstick) {
                        soundPointPlay(SOUND_DRUMSTICK_FREE, obj->trans.x, obj->trans.y, obj->trans.z, 4, NULL);
                        menuSettingsSet(UNLOCKED_DRUMSTICK);
                        menuUnlockCodes(2);
                        raceStartScene();
                        objectFree(obj);
                        return;
                    }
                    frog->state = STATE_GOES_FLAT;
                    soundPointPlay(SOUND_FROG_FLAT, obj->trans.x, obj->trans.y, obj->trans.z, 4, NULL);
                } else {
                    frog->hopSpeed = 72.0f;
                    if (frog->isDrumstick) {
                        frog->hopSpeed *= 1.34f;
                    }
                    frog->hopAngle = mathAtan2f(-dx, -dz) + 0x8000;
                    hops = TRUE;
                }
            } else {
                frog->timer -= updateRate;
                if (frog->timer < 0) {
                    hops = TRUE;
                    frog->hopSpeed = randomRange(40, 72);
                    frog->hopAngle = randomRange(-0x4000, 0x4000) + obj->trans.yaw;
                }
            }
            if (hops) {
                tries = 0;
                isInside = FALSE;
                do {
                    frog->hopX = mathSinf(frog->hopAngle) * frog->hopSpeed;
                    frog->hopZ = mathCosf(frog->hopAngle) * -frog->hopSpeed;
                    dx = obj->trans.x + frog->hopX - frog->homeX;
                    dz = obj->trans.z + frog->hopZ - frog->homeZ;
                    if (dx * dx + dz * dz < frog->rangeSquared) {
                        isInside = TRUE;
                    } else {
                        frog->hopAngle += 0x4000;
                    }
                    tries++;
                } while (tries < HOP_TRIES && !isInside);
                if (!isInside) {
                    dx = frog->homeX - obj->trans.x;
                    dz = frog->homeZ - obj->trans.z;
                    frog->hopAngle = mathAtan2f(dx, dz);
                }
                if (frog->isDrumstick) {
                    soundPointPlay(SOUND_DRUMSTICK_HOP, obj->trans.x, obj->trans.y, obj->trans.z, 4, NULL);
                } else {
                    soundPointPlay(SOUND_FROG_HOP, obj->trans.x, obj->trans.y, obj->trans.z, 4, NULL);
                }
                frog->state = STATE_HOPS;
                frog->startX = obj->trans.x;
                frog->startZ = obj->trans.z;
                frog->hopTime = HOP_TIME;
                obj->trans.yaw = -frog->hopAngle;
            }
            break;
        case STATE_HOPS:
            frog->hopTime -= updateRate;
            if (frog->safeTime > 0) {
                frog->safeTime -= updateRate;
            }
            if (frog->hopTime < 0) {
                frog->state = STATE_SITS;
                frog->timer = randomRange(0, 300);
                frog->hopTime = 0;
            }
            obj->animFrame = ((HOP_TIME - frog->hopTime) << 3) / 3;
            arc = (mathCosf(frog->hopTime << 10) + 1.0f) * 0.5f;
            obj->trans.x = frog->startX;
            obj->trans.z = frog->startZ;
            obj->velX = frog->hopX * arc;
            obj->velZ = frog->hopZ * arc;
            objectMoveAnywhere();
            objectMove(obj, obj->velX, 0.0f, obj->velZ);
            if (blockHeightsAt(obj->cell, obj->trans.x, obj->trans.z, heights)) {
                obj->trans.y = 0.0f;
                objectMoveAnywhere();
                objectMove(obj, 0.0f, heights[0], 0.0f);
            }
            if (frog->safeTime <= 0 && (frog->hopTime < 6 || frog->hopTime >= 27)) {
                if (racersNear(obj->trans.x, obj->trans.y, obj->trans.z, 40.0f, 0, found)) {
                    if (frog->isDrumstick) {
                        soundPointPlay(SOUND_DRUMSTICK_FREE, obj->trans.x, obj->trans.y, obj->trans.z, 4, NULL);
                        menuSettingsSet(UNLOCKED_DRUMSTICK);
                        menuUnlockCodes(2);
                        raceStartScene();
                        objectFree(obj);
                    } else {
                        frog->state = STATE_GOES_FLAT;
                        soundPointPlay(SOUND_FROG_FLAT, obj->trans.x, obj->trans.y, obj->trans.z, 4, NULL);
                    }
                }
            }
            break;
        case STATE_GOES_FLAT:
            frog->height -= 0.15f * updateRateF;
            if (frog->height < FLAT) {
                frog->height = FLAT;
                frog->state = STATE_IS_FLAT;
                frog->timer = 40;
            }
            break;
        case STATE_IS_FLAT:
            frog->timer -= updateRate;
            if (frog->timer < 0) {
                frog->state = STATE_GETS_UP;
                soundPointPlay(SOUND_FROG_UP, obj->trans.x, obj->trans.y, obj->trans.z, 4, NULL);
            }
            break;
        case STATE_GETS_UP:
            if (frog->height > 1.0f) {
                frog->height = 1.0f;
                frog->state = STATE_SITS;
                frog->timer = 0;
                frog->safeTime = 60;
            } else {
                frog->height += 0.15f * updateRateF;
            }
            break;
    }
}
