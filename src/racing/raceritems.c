/* raceritems.c: what a racer does with the balloon it carries (shots, traps, boosts, magnets and
 * shields), its voice and horn, the boost off the starting line, and the bananas it loses.
 */
#include "game.h"
#include "racepath.h"

#define NO_ITEM -1
#define SPAWN_LOCAL 8
#define RACE_BATTLE 64

/* a boost of a time in 60 a second and a kind */
#define BOOST(racer, frames, kind) { (racer)->boostTime = ticksForTv(frames); (racer)->boostKind = (kind); }

extern s32 gRacerButtons;                  /* buttons held */
extern s32 gRacerButtonsPressed;                  /* buttons pressed this frame */
extern s32 gRacerButtonsReleased;                  /* buttons let go this frame */
extern s32 gRacerStickX;                  /* the stick across */
extern s32 gRacerCountdown;                  /* frames until the race starts */
extern s32 gRacerPlayer;                  /* the player whose racer is updated, -1: the computer's */
extern s16 gStartBoostMark;
extern Transform gRacerTransform;
extern f32 gMagnetVelX;                  /* how the magnet pulls, x */
extern f32 gMagnetVelZ;                  /* and z */
extern s8 gPlayerStartBoost;

void soundStop(void *sound);
void soundPointStop(void *sound);
void soundPlay(u16 soundId, void **handle);
void soundPlayAt(u16 soundId, f32 x, f32 y, f32 z, void **handle);
void soundPointPlay(u16 soundId, f32 x, f32 y, f32 z, u8 kind, void **handle);
s32 ticksForTv(s32 frames);
Object *objectSpawn(ObjectEntry *entry, s32 flags);
s32 raceCountdownBefore(void);
Object *racerAhead(Racer *racer, s32 place, f32 *distance);
Object **racersGet(s32 *count);
s8 *assetGet(s32 table);
u8 levelGetType(void);
s32 randomRange(s32 low, s32 high);
void mtxFromTransform(MtxF mtx, Transform *trans);
void guMtxXFMF(MtxF mtx, f32 x, f32 y, f32 z, f32 *outX, f32 *outY, f32 *outZ);
void vecRotateShort(Vec3s *angles, Vec3s *vector);
void rumbleStart(s16 player, u8 effect);
s32 menuActiveCodes(void);
void hudSayNot(u16 soundId, s32 player);
f32 sqrtf(f32 x);

void racerHorn(Object *obj, Racer *racer);
Object *racerFindTarget(Object *obj, Racer *racer, f32 *distance);
void racerPlaySound(Object *obj, s32 soundId);
void racerSetNextSound(Object *obj, s32 soundId, s32 delay);
void racerPlayVoice(Object *obj, s32 soundId, s32 range, s32 flags);

/* @implements 0x80055EC0 us racerUseItem
   WHAT IT DOES: throws the thing a racer holds, or uses the balloon it carries
   HOW: the item comes from table 12 by the balloon's kind and level; magnets and homing shots look
   for a target while Z is held and act when it is let go; a new object starts with the racer's speed
   WAITS: no
   entry: the racer, frames; exit: the racer's item fields, a new object, its sound
   bug: a trap or boost keeps a target that was never set */
void racerUseItem(Object *obj, Racer *racer, s32 updateRate) {
    ObjectEntry entry;
    s32 itemId;
    Object *newObj;
    s32 objectId;
    s8 *items;
    Object *target;
    Racer *targetRacer;
    f32 distance;
    f32 holdY;
    f32 holdZ;
    f32 speed;
    Object *held;
    ModelInstance *instance;
    ObjectModel *model;
    WeaponData *weapon;
    f32 range;
    WeaponData *heldWeapon;
    s32 unused;
    u16 soundId;

    soundId = 0;
    if (racer->heldObject != NULL) {
        held = racer->heldObject;
        if ((gRacerButtonsPressed & BUTTON_Z) || racer->finished != 0 || racer->hitKind != 0) {
            instance = obj->models[obj->modelIndex];
            holdY = 0.0f;
            holdZ = holdY;
            if (instance != NULL) {
                model = instance->model;
                if (obj->header->heldAttachPoint >= 0 && obj->header->heldAttachPoint < model->attachPointCount) {
                    if (obj->vertices != NULL) {
                        holdY = obj->vertices[model->attachPoints[obj->header->heldAttachPoint]].y;
                        holdZ = obj->vertices[model->attachPoints[obj->header->heldAttachPoint]].z;
                        holdY *= obj->trans.scale;
                        holdZ *= obj->trans.scale;
                    }
                }
            }
            held->trans.x = obj->trans.x + racer->backX * holdZ + racer->upX * holdY;
            held->trans.y = obj->trans.y + racer->backY * holdZ + racer->upY * holdY;
            held->trans.z = obj->trans.z + racer->backZ * holdZ + racer->upZ * holdY;
            held->cell = obj->cell;
            held->velX = obj->velX * 0.7;
            held->velY = obj->velY - 2.0;
            held->velZ = obj->velZ * 0.7;
            heldWeapon = held->data.any;
            heldWeapon->state = 2;
            racer->heldObject = NULL;
            racer->zUsed = 1;
        }
        return;
    }
    if (gRacerButtonsPressed & BUTTON_Z) {
        racer->zUsed = 0;
    }
    if (racer->zUsed != 0) {
        gRacerButtonsReleased = 0;
        gRacerButtonsPressed &= ~BUTTON_Z;
    }
    if (racer->magnetTime == 0) {
        racer->itemTarget = NULL;
    }
    if (racer->balloonKind == -1) {
        racer->balloonUses = 0;
    }
    if (racer->balloonUses <= 0) {
        if (gRacerButtonsPressed & BUTTON_Z) {
            racerHorn(obj, racer);
        }
        return;
    }
    items = assetGet(12);
    itemId = items[racer->balloonKind * 10 + racer->balloonLevel * 2];
    if (itemId == NO_ITEM) {
        racer->balloonUses = 0;
        return;
    }
    targetRacer = NULL;
    if (gRacerButtonsPressed & BUTTON_Z) {
        hudSayNot(318, racer->playerIndex);
    }
    if (racer->magnetPulled != 0) {
        if (racer->magnetTime != 0) {
            return;
        }
        racer->magnetPulled = 0;
    }
    if ((gRacerButtons & BUTTON_Z) || (gRacerButtonsReleased & BUTTON_Z)) {
        switch (itemId) {
        case 0:
            target = racerFindTarget(obj, racer, &distance);
            racer->magnetTime = 0;
            racer->itemTarget = target;
            break;
        case 5:
        case 6:
        case 7:
            target = racerFindTarget(obj, racer, &distance);
            racer->magnetTime = 0;
            if (itemId == 5) {
                range = 1000.0f;
            } else {
                range = 1500.0f;
            }
            if (distance < range) {
                if (itemId == 6 && target != NULL) {
                    targetRacer = target->data.racer;
                }
                racer->itemTarget = target;
            } else {
                racer->itemTarget = NULL;
                target = NULL;
            }
            break;
        }
    }
    if (gRacerButtonsReleased & BUTTON_Z) {
        objectId = 29;
        speed = 30.0f;
        switch (itemId) {
        case 0:
            objectId = 229;
            distance = -10.0f;
            break;
        case 1:
            distance = -10.0f;
            break;
        case 2:
        case 11:
            distance = 10.0f;
            speed = -2.0f;
            objectId = 14;
            break;
        case 3:
            if (racer->vehicle != 2) {
                objectId = 130;
            } else {
                objectId = 235;
            }
            distance = 10.0f;
            speed = -2.0f;
            break;
        case 10:
            distance = 10.0f;
            speed = -2.0f;
            objectId = 46;
            target = NULL;
            break;
        case 4:
        case 8:
        case 15:
            switch (itemId) {
            case 15:
                BOOST(racer, 75, 2)
                break;
            case 8:
                BOOST(racer, 55, 1)
                break;
            default:
                BOOST(racer, 35, 0)
                break;
            }
            if (racer->aNotHeld != 0) {
                racer->boostKind |= 4;
            }
            if (itemId == 15) {
                racerPlaySound(obj, 562);
                racerSetNextSound(obj, 563, 30);
            } else {
                racerPlaySound(obj, 33);
            }
            racer->balloonUses--;
            if (itemId == 4) {
                if (racer->finished == 0) {
                    rumbleStart(racer->playerIndex, 6);
                }
            } else {
                if (racer->finished == 0) {
                    rumbleStart(racer->playerIndex, 8);
                }
            }
            return;
        case 5:
        case 7:
            racer->balloonUses--;
            if (racer->playerIndex != -1) {
                if (target != NULL) {
                    racer->magnetTime = 90;
                    racer->magnetKind = (itemId - 5) >> 1;
                }
                if (racer->finished == 0) {
                    rumbleStart(racer->playerIndex, 15);
                }
            }
            return;
        case 6:
            racer->balloonUses--;
            racer->itemTarget = NULL;
            if (racer->playerIndex != -1) {
                if (targetRacer != NULL) {
                    targetRacer->magnetPulled = 1;
                    targetRacer->magnetTime = 120;
                    targetRacer->itemTarget = obj;
                    targetRacer->magnetKind = 2;
                }
                if (racer->finished == 0) {
                    rumbleStart(racer->playerIndex, 15);
                }
            }
            return;
        case 12:
            racer->shieldKind = 1;
            racer->shieldTime = 300;
            racer->balloonUses--;
            return;
        case 13:
            racer->shieldKind = 2;
            racer->balloonUses--;
            racer->shieldTime = 600;
            return;
        case 14:
            racer->shieldKind = 3;
            racer->shieldTime = 900;
            racer->balloonUses--;
            return;
        default:
            distance = 0.0f;
            break;
        }
        racerPlayVoice(obj, 354, 8, 0x80 | 1);
        entry.x = obj->trans.x + racer->backX * distance;
        entry.y = obj->trans.y + racer->backY * distance + 10.0f * racer->upY;
        entry.z = obj->trans.z + racer->backZ * distance;
        entry.size = SPAWN_LOCAL;
        entry.objectId = objectId;
        newObj = objectSpawn(&entry, 1);
        if (newObj != NULL) {
            newObj->entry = NULL;
            newObj->velX = obj->velX - racer->backX * speed;
            newObj->velY = obj->velY - racer->backY * speed;
            newObj->velZ = obj->velZ - racer->backZ * speed;
            newObj->trans.yaw = obj->trans.yaw;
            newObj->trans.pitch = obj->trans.pitch;
            if (racer->vehicle == 1 && racer->floatTime != 0) {
                if (newObj->trans.pitch > -0x400 && newObj->trans.pitch < 0x400) {
                    newObj->trans.pitch = 0;
                }
            }
            weapon = newObj->data.any;
            weapon->owner = obj;
            weapon->target = target;
            weapon->checkpoint = racer->nextCheckpoint;
            weapon->speed = racer->forwardSpeed - speed;
            weapon->weaponId = itemId;
            switch (weapon->weaponId) {
            case 0:
                soundId = 308;
                break;
            case 1:
                soundId = 309;
                break;
            case 2:
                soundId = 15;
                break;
            case 3:
                if (racer->vehicle != 2) {
                    newObj->shadow->scale = 0.0f;
                }
                soundId = 337;
                break;
            case 10:
                soundId = 15;
                break;
            case 11:
                newObj->animFrame = 0;
                break;
            }
            if (soundId != 0) {
                if (racer->playerIndex == -1) {
                    soundPointPlay(soundId, obj->trans.x, obj->trans.y, obj->trans.z, 4, NULL);
                } else {
                    if (racer->itemSound != NULL) {
                        soundStop(racer->itemSound);
                    }
                    soundPlayAt(soundId, obj->trans.x, obj->trans.y, obj->trans.z, &racer->itemSound);
                }
            }
        }
        if (racer->balloonUses > 0) {
            racer->balloonUses--;
        } else {
            racer->balloonUses = 0;
        }
    }
}

/* @implements 0x80056930 us racerHorn
   WHAT IT DOES: sounds the horn of a racer that carries nothing
   HOW: a cheat turns the horn into the driver's voice
   WAITS: no
   entry: the racer; exit: nothing */
void racerHorn(Object *obj, Racer *racer) {
    if (menuActiveCodes() & 0x100) {
        racerPlayVoice(obj, 354, 8, 0x80 | 2);
    } else {
        racerPlaySound(obj, racer->characterId + 342);
    }
}

/* @implements 0x8005698C us racerFindTarget
   WHAT IT DOES: finds the racer to shoot at
   HOW: a computer racer takes the one before it; a player the one ahead that is nearest to its line
   WAITS: no
   entry: the racer; exit: the target or NULL, how far ahead it is
   bug: the plane along its line takes the height from the plane ahead */
Object *racerFindTarget(Object *obj, Racer *racer, f32 *outDistance) {
    s32 i;
    Object *other;
    f32 distance;
    f32 dirX;
    Object *best;
    f32 dirY;
    f32 dirZ;
    f32 sideX;
    f32 sideY;
    f32 sideZ;
    f32 aheadD;
    f32 sideD;
    f32 bestDistance;
    f32 bestAside;
    f32 aside;
    f32 asideAbs;
    Racer *otherRacer;
    s32 count;
    Object **racers;
    s32 inChallenge;
    s32 raceType;

    raceType = levelGetType();
    inChallenge = raceType & 0x40;
    if (racer->playerIndex == -1 && !inChallenge) {
        distance = 0.0f;
        best = racerAhead(racer, 1, &distance);
        *outDistance = distance;
        return best;
    }
    dirX = racer->backX;
    dirY = racer->backY;
    dirZ = racer->backZ;
    aheadD = -(obj->trans.x * dirX + obj->trans.y * dirY + obj->trans.z * dirZ);
    sideX = racer->sideX;
    sideY = racer->sideY;
    sideZ = racer->sideZ;
    sideD = -(obj->trans.x * sideX + obj->trans.y * dirY + obj->trans.z * sideZ);
    racers = racersGet(&count);
    best = NULL;
    bestAside = 10000.0f;
    bestDistance = 10000.0f;
    for (i = 0; i < count; i++) {
        if (obj != racers[i]) {
            other = racers[i];
            otherRacer = racers[i]->data.racer;
            if ((!inChallenge || otherRacer->finished == 0) && otherRacer->arenaFloor == racer->arenaFloor) {
                distance = -(other->trans.x * dirX + dirY * other->trans.y + dirZ * other->trans.z + aheadD);
                if (distance > 0.0f) {
                    aside = other->trans.x * sideX + sideY * other->trans.y + sideZ * other->trans.z + sideD;
                    if (aside < 0.0f) {
                        aside = -aside;
                    }
                    if (aside < distance || raceType == 8) {
                        if (aside < bestAside) {
                            bestDistance = distance;
                            bestAside = aside;
                            best = other;
                        }
                    }
                }
            }
        }
    }
    *outDistance = bestDistance;
    return best;
}

/* @implements 0x80056E2C us racerUpdateMagnet
   WHAT IT DOES: pulls a racer toward the one its magnet holds
   HOW: a little faster than the target drives; ends by time, when too near or too far, or at a shield
   WAITS: no
   entry: the racer, frames; exit: the pull in x and z */
void racerUpdateMagnet(Object *obj, Racer *racer, s32 updateRate) {
    f32 dx;
    f32 dz;
    f32 pull;                   /* how far away the other one is; later how fast to go to it */
    Racer *target;

    racer->magnetTime -= updateRate;
    if (racer->magnetTime < 0) {
        racer->magnetTime = 0;
        return;
    }
    if (racer->itemTarget == NULL) {
        racer->magnetTime = 0;
        return;
    }
    dx = racer->itemTarget->trans.x - obj->trans.x;
    dz = racer->itemTarget->trans.z - obj->trans.z;
    pull = sqrtf(dx * dx + dz * dz);
    if (pull > 150.0f && pull < 2000.0f) {
        if (racer->playerIndex != -1) {
            racer->boostTime = 3;
        }
        racer->boostKind = 0;
        if (racer->aNotHeld != 0) {
            racer->boostKind |= 4;
        }
        if (racer->magnetSound == NULL && racer->finished == 0) {
            soundPlay(314, (void **) &racer->magnetSound);
        }
    } else {
        racer->magnetTime = 0;
        return;
    }
    dx /= pull;
    dz /= pull;
    target = racer->itemTarget->data.racer;
    pull = -target->forwardSpeed;
    if (pull < 8.0 && racer->magnetPulled == 0) {
        pull = 8.0f;
    }
    if (pull > 20.0) {
        pull = 20.0f;
    }
    gMagnetVelX = (pull + 5.0f) * dx;
    gMagnetVelZ = (pull + 5.0f) * dz;
    if (target->shieldTime != 0 && racer->magnetPulled == 0) {
        racer->magnetTime = 0;
    }
}

/* @implements 0x80057048 us racerPlaySound
   WHAT IT DOES: plays a sound where a player's racer is
   HOW: not for the computer's racers nor for a ghost
   WAITS: no
   entry: the racer, the sound; exit: nothing */
void racerPlaySound(Object *obj, s32 soundId) {
    Racer *racer;

    racer = obj->data.racer;
    if (gRacerPlayer != -1 && racer->door == 0) {
        soundPlayAt(soundId, obj->trans.x, obj->trans.y, obj->trans.z, NULL);
    }
}

/* @implements 0x800570A4 us racerSetNextSound
   WHAT IT DOES: sets a sound a racer makes after a time
   HOW: the racer's update counts it down
   WAITS: no
   entry: the racer, the sound, frames; exit: nothing */
void racerSetNextSound(Object *obj, s32 soundId, s32 delay) {
    Racer *racer;

    racer = obj->data.racer;
    racer->nextSound = soundId;
    racer->nextSoundDelay = delay;
}

/* @implements 0x800570B8 us racerPlayVoice
   WHAT IT DOES: lets a driver say one of several things
   HOW: each driver has every twelfth sound; not the same one twice; with 2 a new kind cuts off the
   old one, with 3 it is said half of the time, with bit 7 only by players
   WAITS: no
   entry: the racer, the first sound, how many, flags; exit: the voice's handle */
void racerPlayVoice(Object *obj, s32 soundId, s32 range, s32 flags) {
    s32 voice;
    Racer *racer;

    racer = obj->data.racer;
    if (racer->door == 0 && (!(flags & 0x80) || gRacerPlayer != -1)) {
        if (flags == 2) {
            if (racer->voiceSound != NULL && soundId != racer->lastVoiceKind) {
                soundPointStop(racer->voiceSound);
                racer->voiceSound = NULL;
            }
        }
        if (racer->voiceSound == NULL && (flags != 3 || randomRange(0, 1) != 0)) {
            racer->lastVoiceKind = soundId;
            soundId += racer->characterId;
            voice = randomRange(0, range - 1) * 12 + soundId;
            if (range - 1 > 0) {
                while (voice == racer->lastVoice) {
                    voice = randomRange(0, range - 1) * 12 + soundId;
                }
            }
            soundPointPlay(voice, obj->trans.x, obj->trans.y, obj->trans.z, 4, &racer->voiceSound);
            racer->lastVoice = voice;
        }
    }
}

/* @implements 0x80057220 us racerStartBoost
   WHAT IT DOES: gives the boost off the line for A pressed at the right moment, and says how a racer's
   bananas change its speed
   HOW: the nearer to 14 frames before the start, the longer the boost; more than ten bananas count
   only with a cheat, another cheat turns them round
   WAITS: no
   entry: the racer; exit: the factor for its speed */
f32 racerStartBoost(Object *obj, Racer *racer) {
    f32 top;
    s32 late;
    f32 bananas;
    f32 limit;
    s32 frames;
    s32 canRumble;

    top = 1.0f;
    if (gRacerCountdown != 0) {
        top = 0.0f;
    }
    canRumble = raceCountdownBefore();
    if (gRacerCountdown > 0 && gRacerCountdown < 30 && racer->startPressed == 0) {
        late = gRacerCountdown;
        late -= 14;
        if (gRacerButtonsPressed & BUTTON_A) {
            if (late < 0 && canRumble >= 0) {
                late = 0;
            }
            if (late < 0) {
                late = -late;
            }
            if ((gRacerButtons & BUTTON_Z) && late < 2) {
                late = 0;
            }
            frames = 24 - late;
            racer->boostTime = ticksForTv(frames >> 1);
            if (frames == 24) {
                racerPlaySound(obj, 34);
                racer->boostTime = ticksForTv(20);
            }
            if (racer->boostTime < ticksForTv(20)) {
                racer->boostKind = 0;
            } else if (racer->boostTime < ticksForTv(35)) {
                racer->boostKind = 1;
            } else {
                racer->boostKind = 2;
            }
            racer->eventFlags |= 1;
            gStartBoostMark = 7;
            gPlayerStartBoost = racer->boostTime;
        }
        if (racer->playerIndex == -1) {
            if (racer->aiSkill == 0 || (racer->aiSkill == 1 && gPlayerStartBoost != 0)) {
                if (gPlayerStartBoost != 0) {
                    racer->boostTime = gPlayerStartBoost;
                } else {
                    racer->boostTime = ticksForTv(5);
                }
                if (racer->boostTime < ticksForTv(20)) {
                    racer->boostKind = 0;
                } else if (racer->boostTime < ticksForTv(35)) {
                    racer->boostKind = 1;
                } else {
                    racer->boostKind = 2;
                }
            }
        }
    }
    if (racer->boostTime != 0 && gRacerCountdown == 0 && canRumble != 0 && racer->finished == 0) {
        rumbleStart(racer->playerIndex, 6);
    }
    if (gRacerCountdown < 80 && (gRacerButtonsPressed & BUTTON_A)) {
        racer->startPressed = 1;
    }
    if (gRacerCountdown == 0 && (racer->eventFlags & 1)) {
        racer->eventFlags &= ~1;
        racerPlayVoice(obj, 354, 8, 0x80 | 2);
        racerPlaySound(obj, 33);
    }
    if (racer->eventFlags & 2) {
        racer->eventFlags &= ~2;
    }
    bananas = racer->bananas;
    if (racer->playerIndex == -1) {
        bananas = racer->aiSpeed;
    } else {
        if (bananas > 10.0 && !(menuActiveCodes() & 0x4000)) {
            bananas = 10.0f;
        }
        if ((menuActiveCodes() & 0x2000) && bananas > 0.0f) {
            bananas = -bananas;
        }
    }
    limit = 20.0f;
    if (bananas > limit) {
        bananas = limit;
    }
    if (bananas < -limit) {
        bananas = -limit;
    }
    top += bananas * 0.025f;
    return top;
}

/* @implements 0x800575EC us racerSetAxes
   WHAT IT DOES: works out which way is ahead, up and to the side for a racer
   HOW: turns the three axes by its yaw and pitch, without its roll
   WAITS: no
   entry: the racer; exit: its nine axis fields */
void racerSetAxes(Object *obj, Racer *racer) {
    MtxF mtx;

    gRacerTransform.yaw = obj->trans.yaw;
    gRacerTransform.pitch = obj->trans.pitch;
    gRacerTransform.roll = 0;
    gRacerTransform.x = 0.0f;
    gRacerTransform.y = 0.0f;
    gRacerTransform.z = 0.0f;
    gRacerTransform.scale = 1.0f;
    mtxFromTransform(mtx, &gRacerTransform);
    guMtxXFMF(mtx, 0.0f, 0.0f, 1.0f, &racer->backX, &racer->backY, &racer->backZ);
    guMtxXFMF(mtx, 0.0f, 1.0f, 0.0f, &racer->upX, &racer->upY, &racer->upZ);
    guMtxXFMF(mtx, 1.0f, 0.0f, 0.0f, &racer->sideX, &racer->sideY, &racer->sideZ);
}

/* @implements 0x800576E0 us racerDropBananas
   WHAT IT DOES: throws up to two of a racer's bananas out behind it
   HOW: two go to its two sides; none in the battle games of type 64, nor with a cheat
   WAITS: no
   entry: the racer, how many; exit: the bananas as objects, its count */
void racerDropBananas(Object *obj, Racer *racer, s32 number) {
    ObjectEntry entry;
    Object *banana;
    WeaponData *weapon;
    Vec3s angles;
    Vec3s offset;
    s32 dropped;
    f32 side;

    if (menuActiveCodes() & 0x80) {
        return;
    }
    racer->bananasToDrop = 0;
    if (racer->bananas < number) {
        number = racer->bananas;
    }
    if (number > 0 && number < 3) {
        angles.x = racer->groundRoll;
        angles.y = obj->trans.pitch;
        angles.z = racer->heading;
        offset.x = 0;
        offset.y = 8;
        offset.z = 12;
        vecRotateShort(&angles, &offset);
        entry.x = offset.x + (s32) obj->trans.x;
        entry.y = offset.y + (s32) obj->trans.y;
        entry.z = offset.z + (s32) obj->trans.z;
        entry.size = SPAWN_LOCAL;
        entry.objectId = 83;
        dropped = number;
        do {
            if (levelGetType() != RACE_BATTLE) {
                banana = objectSpawn(&entry, 1);
                if (banana != NULL) {
                    banana->entry = NULL;
                    weapon = banana->data.any;
                    weapon->vehicle = racer->vehicle;
                    banana->velX = racer->backX * 2;
                    banana->velY = (0.0f - racer->backY) + 5.0;
                    banana->velZ = racer->backZ * 2;
                    if (dropped == 2) {
                        side = -0.5f;
                        if (number == 1) {
                            side = 0.5f;
                        }
                        banana->velX -= (racer->sideX - racer->backX) * side;
                        banana->velY -= racer->sideY * side;
                        banana->velZ -= (racer->sideZ - racer->backZ) * side;
                    }
                    banana->prop0.i = 1;
                }
            }
            number--;
            racer->bananas--;
        } while (number > 0);
    }
}

/* @implements 0x800579B0 us racerFollowStick
   WHAT IT DOES: moves a racer's steering toward the stick
   HOW: an eighth of the way for each frame, at least by one
   WAITS: no
   entry: the racer, frames, frames; exit: its steering */
void racerFollowStick(Racer *racer, s32 updateRate, f32 updateRateF) {
    s32 difference;
    s32 step;

    difference = gRacerStickX - racer->steering;
    step = difference * updateRateF * 0.125;
    if (difference != 0 && step == 0) {
        if (difference > 0) {
            step = 1;
        }
        if (difference < 0) {
            step = -1;
        }
    }
    racer->steering += step;
}
