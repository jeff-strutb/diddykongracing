/* racerItems.cpp: what a racer carries and what is done to it. A balloon gives an item (missile, boost, trap, shield,
   magnet) of level 0 to 3; the same balloon again raises the level. Using it takes one of its shots and tells the
   other players. A shield and a magnet are drawn as auras, objects of which a racer holds up to three. The second half
   holds what throws a racer off its way: the spin, the blow from the side, the bubble; and the pull of the magnet. */
#include "racerbase.h"

extern "C" {

typedef struct { Vec way; fx32 plane; fx32 narrow, range; s32 which; } RacerSearch;
typedef struct { u8 head; u8 bits[0x11]; } UseMessage;          /* 0x12 */
typedef struct { u8 head; u8 bits[1]; } PullMessage;            /* 0x17 */

extern struct { u8 pad00[0x24]; s32 character; } gameChoices;

s32 objectNewId(s32 player);
void progressCountItem(void *done, s32 what);
LastShot *racerFireShot(Racer *self, s32 kind, fx32 speed, BOOL a, s32 id);
Trap *racerDropPickup(Racer *self, s32 kind, fx32 y, fx32 z, s32 id, BOOL a, BOOL b);
BOOL racerFireMissile(Racer *self, s32 id);
void trapPutDown(Trap *trap, fx32 height);
void bubbleSetHeight(Trap *trap, BOOL inAir);
void pathMissileSetPlace(LastShot *magnet);
void *objectListFindKind(void *objects, s32 kind);
void *objectListFindNext(void *objects);
s32 ringGetOwnerId(void *missile);
void objectReceive(Racer *self, u8 *message);
void objectKill(Aura *aura);
s32 *racerGetUpgrade(Racer *self, s32 parts);
void racerSetControl(Racer *self, s32 control);
void racerSetButtons(Racer *self, s32 a);
void *hudAddUsual(s32 widget, s32 x, s32 y, s32 a, s32 b);
void hudWidgetSetPriority(void *widget, s32 a);
void colliderUnsetKind(HitSphere *s, s32 a);
void colliderClearMask(HitSphere *s);
void colliderSetKind(HitSphere *s, s32 a);
s32 trackOfScene(s32 mode);
void textCopy(const u16 *from, u16 *to);
fx32 fxWrap(fx32 x, fx32 low, fx32 high);
void shieldShow(Aura *aura, s32 kind, BOOL local);
void shieldPlace(Aura *aura, const Vec *pos, const Vec *rot);
void shieldEnd(Aura *aura);
BOOL shieldIsAlive(Aura *aura);
BOOL shieldShrinks(Aura *aura);
BOOL shieldGrows(Aura *aura);
void sceneItemHide(void *drawable, BOOL on);
void planeSet(RacerSearch *search, const Vec *at, const Vec *way);
fx32 aimAtObjectOnSide(Racer *self, Racer *other, RacerSearch *search);
void aimPastSide(Racer *self, Racer *other, const Vec *way, Vec *out);
void aimFromAngles(Vec *way, fx32 x, fx32 y, fx32 z);
Racer *aimFindRacer(Racer *self, fx32 (*judge)(Racer *, Racer *, RacerSearch *), RacerSearch *search);

/* the item read once more, and not as the test before it read it */
static inline u32 racerReadItem(Racer *self) {
    return *(u32 *) &self->item;
}

static inline void useMessageSet(UseMessage *m, s32 player, s32 item, u32 level, const Vec *pos, const Vec *rot, s32 id) {
    BitStream s;
    messageStart(&m->head, 0x12);
    bitStreamInit(&s, m->bits);
    bitStreamWrite(&s, player, 3);
    bitStreamWrite(&s, item, 3);
    bitStreamWrite(&s, level, 2);
    bitStreamWriteFx(&s, pos->x, 9, 20);
    bitStreamWriteFx(&s, pos->z, 9, 20);
    bitStreamWriteFx(&s, pos->y, 7, 17);
    bitStreamWrite(&s, rot->y >> 8, 12);
    bitStreamWrite(&s, rot->x >> 8, 12);
    bitStreamWrite(&s, rot->z >> 8, 12);
    bitStreamWrite(&s, id, 32);
}

static inline void pullMessageSet(PullMessage *m, u8 player, u8 target, u8 level) {
    messageStart(&m->head, 0x17);
    bitsWrite(m->bits, 0, player, 3);
    bitsWrite(m->bits, 3, target, 3);
    bitsWrite(m->bits, 6, level, 2);
}

/* @implements main:020356C0 ds racerUseBoost
   the best one also leaves an object behind */
BOOL racerUseBoost(Racer *self, s32 id) {
    s32 boost, sound;
    if (id == 0 && self->itemLevel == 3) {
        id = objectNewId(self->player);
        self->itemId = id;
    }
    switch (self->itemLevel) {
    case 0:
        boost = 3;
        sound = 0x2E;
        if (playersGetLocal() == racerGetPlayer(self))
            progressCountItem(gameProgress, 5);
        break;
    case 1:
        boost = 4;
        sound = 0x2E;
        if (playersGetLocal() == racerGetPlayer(self))
            progressCountItem(gameProgress, 6);
        break;
    case 2:
        boost = 5;
        sound = 0x38;
        if (playersGetLocal() == racerGetPlayer(self))
            progressCountItem(gameProgress, 7);
        break;
    case 3: {
        LastShot *o = racerFireShot(self, 0x14D, 0x1800, gVehicle != VEHICLE_PLANE, id);
        o->isOwn = self->setup->control != CONTROL_NETWORK;
        if (playersGetLocal() == racerGetPlayer(self))
            progressCountItem(gameProgress, 8);
        break;
    }
    }
    if (self->itemLevel != 3) {
        racerStartBoost(self, boost);
        soundPlaySimple(sound, soundGetVolumeFrom(0x1000, &self->pos, gCameras->view), 3, 0);
    }
    self->itemShots = 0;
    return TRUE;
}

/* @implements main:020357DC ds racerDropTrap
   what is dropped depends on the level; a shot is only spent when there was room for it */
BOOL racerDropTrap(Racer *self, s32 id) {
    Trap *trap;
    if (id == 0) {
        id = objectNewId(self->player);
        self->itemId = id;
    }
    switch (self->itemLevel) {
    case 0:
        if (gVehicle != VEHICLE_CAR) {
            trap = racerDropPickup(self, 0x146, 0, -0x1000, id, TRUE, TRUE);
            if (trap) {
                trap->staysUp = 1;
                trapPutDown(trap, 0);
                self->itemShots = 0;
            }
        } else if (self->wheelsOnWater == 0) {
            trap = racerDropPickup(self, 0x145, 0, -0x1000, id, TRUE, TRUE);
            if (trap)
                self->itemShots = 0;
        }
        if (self->itemShots == 0 && playersGetLocal() == racerGetPlayer(self))
            progressCountItem(gameProgress, 9);
        break;
    case 1:
        trap = racerDropPickup(self, 0x147, 0, -0x1000, id, TRUE, TRUE);
        if (trap) {
            if (gVehicle == VEHICLE_PLANE) {
                trap->staysUp = 1;
                trapPutDown(trap, 0x1000);
            }
            if (playersGetLocal() == racerGetPlayer(self))
                progressCountItem(gameProgress, 10);
            self->itemShots = 0;
        }
        break;
    case 2:
        trap = racerDropPickup(self, 0x148, 0, -0x333, id, TRUE, TRUE);
        if (trap) {
            bubbleSetHeight(trap, gVehicle == VEHICLE_PLANE);
            if (playersGetLocal() == racerGetPlayer(self))
                progressCountItem(gameProgress, 11);
            self->itemShots = 0;
        }
        break;
    case 3:
        trap = racerDropPickup(self, 0x149, 0, -0xC00, id, TRUE, TRUE);
        if (trap) {
            if (self->kind != 0xF9) {
                trap->staysUp = 1;
                trapPutDown(trap, 0);
            }
            self->itemShots--;
            if (playersGetLocal() == racerGetPlayer(self)) {
                if (self->itemShots != 0)
                    hudSend(0x15, 0, self->itemShots);
                else
                    hudDrop(0x15, -1);
            }
            if (playersGetLocal() == racerGetPlayer(self))
                progressCountItem(gameProgress, 12);
        }
        break;
    }
    return TRUE;
}

/* @implements main:020359BC ds racerUseShield
   not while another one still stands */
BOOL racerUseShield(Racer *self) {
    BOOL has = racerHasShieldInline(self);
    if (!has) {
        switch (self->itemLevel) {
        case 0:
            racerStartShield(self, 1, 210);
            if (playersGetLocal() == racerGetPlayer(self))
                progressCountItem(gameProgress, 13);
            break;
        case 1:
            racerStartShield(self, 2, 330);
            if (playersGetLocal() == racerGetPlayer(self))
                progressCountItem(gameProgress, 14);
            break;
        case 2:
            racerStartShield(self, 3, 450);
            if (playersGetLocal() == racerGetPlayer(self))
                progressCountItem(gameProgress, 15);
            break;
        case 3:
            racerStartShield(self, 4, 450);
            if (playersGetLocal() == racerGetPlayer(self))
                progressCountItem(gameProgress, 16);
            break;
        }
        self->itemShots = 0;
    }
    if (!has)
        return TRUE;
    return FALSE;
}

/* @implements main:02035A9C ds racerUseMagnet
   the best one flies off on its own */
BOOL racerUseMagnet(Racer *self, s32 id) {
    if (id == 0 && self->itemLevel == 3) {
        id = objectNewId(self->player);
        self->itemId = id;
    }
    switch (self->itemLevel) {
    case 0:
        racerPullOut(self, 30, 15, 0xE1000);
        self->magnetAura = racerAddAura(self, 5);
        if (playersGetLocal() == racerGetPlayer(self)) {
            progressCountItem(gameProgress, 17);
            rumbleStartShort(0x333, 1);
        }
        break;
    case 1:
        racerPullOut(self, 45, 60, 0x190000);
        self->magnetAura = racerAddAura(self, 6);
        if (playersGetLocal() == racerGetPlayer(self)) {
            progressCountItem(gameProgress, 18);
            rumbleStartShort(0x333, 1);
        }
        break;
    case 2:
        racerPullOut(self, 60, 90, 0x384000);
        self->magnetAura = racerAddAura(self, 7);
        if (playersGetLocal() == racerGetPlayer(self)) {
            progressCountItem(gameProgress, 19);
            rumbleStartShort(0x333, 1);
        }
        break;
    case 3: {
        LastShot *o = racerFireShot(self, 0x14F, 0xB33, FALSE, id);
        self->itemShots = 0;
        pathMissileSetPlace(o);
        if (playersGetLocal() == racerGetPlayer(self))
            progressCountItem(gameProgress, 20);
        break;
    }
    }
    self->itemShots = 0;
    return TRUE;
}

/* @implements main:02035BCC ds racerGetItemNumber
   1 to 20 for item and level, the traps last but two; 0 without one */
s32 racerGetItemNumber(Racer *self) {
    switch (self->item) {
    case ITEM_MISSILE:
        switch (self->itemLevel) {
        case 0: return 1;
        case 1: return 2;
        case 2: return 3;
        case 3: return 4;
        }
        break;
    case ITEM_TRAP:
        switch (self->itemLevel) {
        case 0: return 9;
        case 1: return 10;
        case 2: return 11;
        case 3: return 12;
        }
        break;
    case ITEM_BOOST:
        switch (self->itemLevel) {
        case 0: return 5;
        case 1: return 6;
        case 2: return 7;
        case 3: return 8;
        }
        break;
    case ITEM_SHIELD:
        switch (self->itemLevel) {
        case 0: return 13;
        case 1: return 14;
        case 2: return 15;
        case 3: return 16;
        }
        break;
    case ITEM_MAGNET:
        switch (self->itemLevel) {
        case 0: return 17;
        case 1: return 18;
        case 2: return 19;
        case 3: return 20;
        }
        break;
    case ITEM_NONE:
        break;
    }
    return 0;
}

/* @implements main:02035CD0 ds racerGiveItem
   a balloon was taken: a new item, or the next level of the same one */
void racerGiveItem(Racer *self, s32 item) {
    BOOL better = FALSE;
    BOOL chime = TRUE;
    s32 volume;
    if (self->item == ITEM_NONE) {
        if (sceneIsBoss(gLevel) && gRaceKind == 3 && item == ITEM_MISSILE) {
            self->itemLevel = 2;
            better = TRUE;
            chime = FALSE;
        } else
            self->itemLevel = 0;
        self->item = item;
        self->itemShots = 1;
        self->itemWait = -1;
        self->itemTries = 0;
    } else if (self->item == item && self->itemLevel < 2) {
        better = TRUE;
        racerHideItemSign(self);
        self->itemLevel++;
        self->itemShots = 1;
        if (racerGetItemNumber(self) == 2) {
            self->itemShots = 5;
            racerShowItemShots(self, self->itemShots);
        }
    }
    volume = soundGetVolumeFrom(0x1000, &self->pos, gCameras->view);
    if (self->item == item) {
        switch (self->itemLevel) {
        case 0:
            soundPlaySimple(0x29, volume, 3, 0);
            break;
        case 1:
            soundPlaySimple(0x2A, volume, 3, 0);
            if (playersGetLocal() == racerGetPlayer(self) && !self->finished)
                soundPlaySimple(0x54, 0x1000, 4, 0);
            break;
        case 2:
            if (better) {
                soundPlaySimple(0x2B, volume, 3, 0);
                if (playersGetLocal() == racerGetPlayer(self) && !self->finished && chime)
                    soundPlaySimple(0x54, 0x1000, 4, 0);
            } else
                soundPlaySimple(0x35, volume, 3, 0);
            break;
        case 3:
            soundPlaySimple(0x35, volume, 3, 0);
            break;
        }
        if ((sceneIsRace(gLevel) || sceneIsTajRace(gLevel)) && self->finished != 1)
            hudSendTo(0x1B, self->player, 7, self->item);
    } else
        soundPlaySimple(0x35, volume, 3, 0);
}

/* @implements main:02035E74 ds racerUpgradeItem
   straight to the best level, once each time it is allowed */
void racerUpgradeItem(Racer *self) {
    if (self->item != ITEM_NONE && self->itemLevel != 3 && self->canUpgrade) {
        self->itemLevel = 3;
        self->itemShots = 1;
        racerHideItemSign(self);
        if (racerGetItemNumber(self) == 12) {
            self->itemShots = 5;
            racerShowItemShots(self, self->itemShots);
        }
        if (playersGetLocal() == racerGetPlayer(self) && !self->finished)
            soundPlaySimple(0x54, 0x1000, 4, 0);
        self->canUpgrade = 0;
    } else if (playersGetLocal() == racerGetPlayer(self) && !self->finished)
        soundPlaySimple(0x1B, 0x1000, 4, 0);
}

/* @implements main:02035F10 ds racerUseItem
   one shot of what it carries; tell: the others hear of it. In the race for the eggs it puts down the egg instead */
void racerUseItem(Racer *self, BOOL tell, s32 id) {
    BOOL used;
    if (gLevel == 0x80 && self->egg) {
        placedSetPos(self->egg, self->pos.x, self->pos.y - 0x333, self->pos.z);
        arenaEggDrop(self->egg);
        if (playersAreMany()) {
            EggMessage m;
            eggMessageSet(&m, self->player, &self->egg->pos);
            netMessagesPost(gNet, &m, 0x13, 0xFFFF);
        }
        return;
    }
    used = FALSE;
    if (!racerIsHelpless(self) && !self->inChute && !self->noFriction && self->squashTime < 0) {
        switch (self->item) {
        case ITEM_MISSILE:
            if (self->itemLevel == 3) {
                void *o;
                for (o = objectListFindKind(gObjects, 0x14C); o; o = objectListFindNext(gObjects)) {
                    s32 player = self->player;
                    if (player == ringGetOwnerId(o))
                        break;
                }
                if (!o)
                    used = racerFireMissile(self, id);
            } else
                used = racerFireMissile(self, id);
            break;
        case ITEM_BOOST:
            if (self->itemLevel == 3) {
                if (!self->carried)
                    used = racerUseBoost(self, id);
            } else
                used = racerUseBoost(self, id);
            break;
        case ITEM_TRAP:
            used = racerDropTrap(self, id);
            break;
        case ITEM_SHIELD:
            if (!racerHasShieldInline(self))
                used = racerUseShield(self);
            break;
        case ITEM_MAGNET:
            if (self->itemLevel == 3) {
                if (!self->carried)
                    used = racerUseMagnet(self, id);
            } else if (self->magnetAura == -1)
                used = racerUseMagnet(self, id);
            break;
        case ITEM_NONE:
            used = FALSE;
            break;
        }
    }
    if (used == TRUE) {
        if (tell && playersAreMany()) {
            if (self->item == ITEM_TRAP || (self->item == ITEM_BOOST && self->itemLevel == 3)
                    || (self->item == ITEM_MAGNET && self->itemLevel == 3) || self->item == ITEM_MISSILE) {
                UseMessage m;
                useMessageSet(&m, racerGetPlayer(self), racerReadItem(self), racerGetItemLevel(self), &self->pos, &self->rot, self->itemId);
                netMessagesPost(gNet, &m, 0x12, 0xFFFF);
            } else {
                ItemMessage m;
                itemMessageSet(&m, racerGetPlayer(self), racerReadItem(self), racerGetItemLevel(self));
                netMessagesPost(gNet, &m, 2, 0xFFFF);
            }
        }
        if (self->itemShots == 0) {
            racerHideItemSign(self);
            self->item = ITEM_NONE;
            if ((sceneIsRace(gLevel) || sceneIsTajRace(gLevel)) && self->finished != 1)
                hudSendTo(0x1B, self->player, 7, 0);
        }
        if (playersGetLocal() == racerGetPlayer(self))
            soundPlaySimple(7, 0x1000, 4, 0);
    } else {
        s32 volume;
        if (tell && playersAreMany()) {
            ItemMessage m;
            itemMessageSet(&m, self->player, 0, 0);
            netMessagesPost(gNet, &m, 2, 0xFFFF);
        }
        volume = soundGetVolumeFrom(0x1000, &self->pos, gCameras->view);
        if (volume)
            soundPlaySimple(0xDF, volume, 4, 0);
    }
}

/* @implements main:02036370 ds racerLoseItem */
void racerLoseItem(Racer *self, BOOL tell) {
    if (self->item != ITEM_NONE) {
        self->item = ITEM_NONE;
        self->itemLevel = 0;
        self->itemShots = 0;
        if (racerGetPlayer(self) == playersGetLocal())
            soundPlaySimple(6, 0x1000, 3, 0);
        racerHideItemSign(self);
        if ((sceneIsRace(gLevel) || sceneIsTajRace(gLevel)) && self->finished != 1)
            hudSendTo(0x1B, self->player, 7, 0);
        if (playersAreMany() && tell) {
            ItemMessage m;
            itemMessageSet(&m, playersGetLocalSlot(), 0, 2);
            netMessagesPost(gNet, &m, 2, 0xFFFF);
        }
    }
}

/* @implements main:0203644C ds racerStartShield
   in place of the one there is */
void racerStartShield(Racer *self, s32 kind, s32 frames) {
    if (self->shieldAura != -1) {
        racerEndAura(self, self->shieldAura);
        self->shieldAura = -1;
    }
    self->shieldTime = frames;
    self->shieldAura = racerAddAura(self, kind);
    self->blinkTime = 0;
    self->blinkOn = 1;
}

/* @implements main:02036494 ds racerEndShield */
void racerEndShield(Racer *self) {
    if (self->shieldTime != 0)
        self->shieldTime = 0;
}

/* @implements main:020364A8 ds racerUpdateShield */
void racerUpdateShield(Racer *self) {
    if (self->shieldAura != -1) {
        self->shieldTime--;
        if (self->shieldTime < 0) {
            racerEndAura(self, self->shieldAura);
            self->shieldAura = -1;
        }
    }
    racerUpdateAuras(self);
}

/* @implements main:020364E4 ds racerReceive
   what another player's machine says about this racer */
void racerReceive(Racer *self, u8 *message) {
    switch (message[0] & 0x3F) {
    case 0x13:                                  /* it is through the finish */
        self->raceTime = bitsRead(message + 1, 6, 26, TRUE);
        self->finalRank = bitsRead(message + 1, 3, 3, FALSE);
        self->finishKind = bitsRead(message + 1, 0x55, 2, FALSE);
        self->finished = TRUE;
        self->finishTold = TRUE;
        self->lapTimes[0] = bitsRead(message + 1, 0x20, 26, TRUE);
        self->lapTimes[1] = bitsRead(message + 1, 0x3A, 26, TRUE);
        self->lapTimes[2] = bitsRead(message + 1, 0x54, 26, TRUE);
        break;
    case 0x11:                                  /* it used or lost its item */
        if (bitsRead(message + 1, 3, 3, FALSE) == 0 && bitsRead(message + 1, 6, 2, FALSE) == 2) {
            racerLoseItem(self, FALSE);
            break;
        }
        if (bitsRead(message + 1, 6, 2, FALSE) == 3 && self->itemLevel != 3)
            racerUpgradeItem(self);
        self->item = bitsRead(message + 1, 3, 3, FALSE);
        self->itemLevel = bitsRead(message + 1, 6, 2, FALSE);
        self->useItem(FALSE, 0);
        self->setState(3);
        break;
    case 0x12: {                                /* the same, and where it stood */
        Vec pos = self->pos;
        Vec rot = self->rot;
        BitStream places;
        BitStream turns;
        bitStreamInit(&places, message + 1);
        bitStreamSeek(&places, 8);
        self->pos.x = bitStreamReadFx(&places, 9, 20);
        self->pos.z = bitStreamReadFx(&places, 9, 20);
        self->pos.y = bitStreamReadFx(&places, 7, 17);
        bitStreamInit(&turns, message + 1);
        bitStreamSeek(&turns, 0x41);
        self->rot.y = bitStreamRead(&turns, 12, FALSE) << 8;
        self->rot.x = bitStreamRead(&turns, 12, FALSE) << 8;
        self->rot.z = bitStreamRead(&turns, 12, FALSE) << 8;
        if (bitsRead(message + 1, 6, 2, FALSE) == 3 && self->itemLevel != 3)
            racerUpgradeItem(self);
        self->item = bitsRead(message + 1, 3, 3, FALSE);
        self->itemLevel = bitsRead(message + 1, 6, 2, FALSE);
        self->useItem(FALSE, bitsRead(message + 1, 0x65, 32, FALSE));
        self->pos.x = pos.x;
        self->pos.y = pos.y;
        self->pos.z = pos.z;
        self->rot.x = rot.x;
        self->rot.y = rot.y;
        self->rot.z = rot.z;
        if (self->notDrifting)
            self->setState(3);
        break;
    }
    case 0x17: {                                /* its magnet has caught someone */
        u8 level = bitsRead(message + 1, 6, 2, FALSE);
        u8 target = bitsRead(message + 1, 3, 3, FALSE);
        racerPullAt(self, target, (u8) (level + 5));
        break;
    }
    case 0x2C: {                                /* it took a gift */
        s32 volume = soundGetVolumeFrom(0x1000, &self->pos, gCameras->view);
        switch ((u32) bitsRead(message + 1, 3, 3, FALSE)) {
        case 0:
            racerStartBoost(self, 6);
            racerStartShield(self, 1, 999);
            break;
        case 1:
            racerStartBoost(self, 7);
            break;
        case 2:
            racerStartBoost(self, 8);
            break;
        case 3:
            racerStartBoost(self, 9);
            break;
        case 4:
            racerEndShield(self);
            volume = 0;
            break;
        }
        if (volume)
            soundPlaySimple(0x2E, volume, 3, 0);
        break;
    }
    case 0x1A: {                                /* it put down the egg */
        BitStream s;
        fx32 x, y, z;
        bitStreamInit(&s, message + 1);
        bitStreamSeek(&s, 0x20);
        x = bitStreamReadFx(&s, 9, 20);
        z = bitStreamReadFx(&s, 9, 20);
        y = bitStreamReadFx(&s, 9, 20);
        if (self->egg) {
            placedSetPos(self->egg, x, y, z);
            arenaEggDrop(self->egg);
        }
        break;
    }
    case 0x1E:
        racerLoseLife(self, TRUE);
        break;
    default:
        objectReceive(self, message);
        break;
    }
}

/* @implements main:02036874 ds racerGiveToComputer
   the computer drives on; for good: it counts as one of its racers from now on */
void racerGiveToComputer(Racer *self, BOOL forGood) {
    self->setup->control = CONTROL_COMPUTER;
    if (forGood)
        self->setup->isComputer = TRUE;
    if (!sceneIsArena(gLevel) && !sceneIsCoinRace(gLevel) && !sceneIsWorld(gLevel) && !sceneIsBoss(gLevel))
        self->initPath();
    self->setStats((RacerStats *) racerGetUpgrade(self, self->setup->kit.parts), TRUE);
}

/* @implements main:020368E8 ds racerGiveToPlayer */
void racerGiveToPlayer(Racer *self) {
    self->setup->control = CONTROL_PLAYER;
    self->setStats((RacerStats *) racerGetUpgrade(self, self->setup->kit.parts), FALSE);
}

/* @implements main:02036910 ds racerLetGo */
void racerLetGo(Racer *self) {
    racerGiveToComputer(self, FALSE);
}

/* @implements main:0203691C ds racerTakeBack
   unless the race is over for it */
void racerTakeBack(Racer *self) {
    if (self->finished != 1)
        racerGiveToPlayer(self);
}

/* @implements main:02036930 ds racerDriveOut
   the race is done: the computer drives it on */
void racerDriveOut(Racer *self) {
    racerGiveToComputer(self, FALSE);
    if (gLevel == 0x83) {
        self->leaving = 0;
        racerSetControl(self, 5);
    } else
        racerSetControl(self, 4);
}

/* @implements main:02036964 ds racerDriveTo */
void racerDriveTo(Racer *self, PathNode *to) {
    racerGiveToComputer(self, TRUE);
    self->pathNode = to;
    racerSetControl(self, 6);
}

/* @implements main:02036980 ds racerSetDriver
   something else than the pad steers it */
void racerSetDriver(Racer *self, s32 driver) {
    self->steeredBy = driver;
    self->driveKind = 1;
}

/* @implements main:02036990 ds racerUpdateCarried */
void racerUpdateCarried(Racer *self) {
    if (self->carried) {
        self->carried->update();
        if (!self->carried->alive) {
            objectFree(self->carried);
            self->carried = NULL;
        }
    }
}

/* @implements main:020369C0 ds racerSetCarried */
void racerSetCarried(Racer *self, Carried *carried) {
    self->carried = carried;
}

/* @implements main:020369C8 ds racerShowItemSign
   the number of shots beside the item */
void racerShowItemSign(Racer *self) {
    if (playersGetLocal() == racerGetPlayer(self) && !self->itemSign) {
        hudWidgetSetPriority(hudAddUsual(0x15, 40, 175, 0, 0), 0);
        self->itemSign = TRUE;
    }
}

/* @implements main:02036A00 ds racerHideItemSign */
void racerHideItemSign(Racer *self) {
    if (playersGetLocal() == racerGetPlayer(self) && self->itemSign) {
        hudDrop(0x15, -1);
        self->itemSign = FALSE;
    }
}

/* @implements main:02036A2C ds racerShowItemShots */
void racerShowItemShots(Racer *self, s32 shots) {
    if (playersGetLocal() == racerGetPlayer(self)) {
        if (!self->itemSign)
            racerShowItemSign(self);
        if (!self->finished) {
            hudSend(0x15, 0, shots);
            hudSend(0x15, 3, 0);
        }
    }
}

/* @implements main:02036A6C ds racerRecordGhost */
void racerRecordGhost(Racer *self, Ghost *ghost) {
    self->ghost = ghost;
    padStartTape(&self->pad, TRUE, ghost->buttons, sizeof(ghost->buttons));
    ghost->buttonSetting = self->setup->buttonSetting;
    colliderUnsetKind(&self->bodySphere, 7);
}

static inline void kitCopy(RacerKit *to, const RacerKit *from) {
    to->red = from->red;
    to->green = from->green;
    to->blue = from->blue;
    to->parts = from->parts;
    to->choiceA = from->choiceA;
    to->choiceB = from->choiceB;
}

/* @implements main:02036AA4 ds racerFinishGhost
   writes who drove; FALSE when the race was too long to keep */
BOOL racerFinishGhost(Racer *self) {
    if (self->pad.full)
        return FALSE;
    self->ghost->character = gameChoices.character;
    self->ghost->track = trackOfScene(gLevel);
    self->ghost->vehicle = gVehicle;
    kitCopy(&self->ghost->kit, &self->setup->kit);
    textCopy(gameNames[0], self->ghost->name);
    return TRUE;
}

/* @implements main:02036B20 ds racerMakeGhost
   this racer is a ghost: it touches nobody and has a colour of its own */
void racerMakeGhost(Racer *self, Ghost *ghost) {
    self->isGhost = TRUE;
    if (ghost) {
        self->ghost = ghost;
        padStartTape(&self->pad, FALSE, ghost->buttons, sizeof(ghost->buttons));
        racerSetButtons(self, ghost->buttonSetting);
    }
    colliderClearMask(&self->bodySphere);
    colliderClearMask(&self->frontSphere);
    colliderClearMask(&self->backSphere);
    colliderSetKind(&self->frontSphere, 8);
    colliderSetKind(&self->frontSphere, 9);
    colliderSetKind(&self->frontSphere, 10);
    colliderSetKind(&self->backSphere, 8);
    colliderSetKind(&self->backSphere, 9);
    colliderSetKind(&self->backSphere, 10);
    colliderSetKind(&self->bodySphere, 11);
    modelSetAlpha(&self->body, 0x59A);
    self->bodyList = -1;
    modelSetAlpha(&self->driver, 0x59A);
    self->driverList = -1;
}

/* @implements main:02036BF4 ds racerSpinOut
   thrown into the air and a little to either side. The game's mistake: the way of one that stands still is a number
   below 256, where a full turn is 1 << 20 */
void racerSpinOut(Racer *self, s32 amount) {
    fx32 way, side;
    if (self->velocity.x == 0 && self->velocity.z == 0)
        way = randomBelow(&self->random, 0x100);
    else
        way = FX_Atan2(self->velocity.z, self->velocity.x);
    side = (s32) randomBelow(&gRandom, 0x3340) - 0x19A0;
    self->velocity.x = FX_MulFunc(side, fxSin(way));
    self->velocity.z = FX_MulFunc(side, fxCos(way));
    self->velocity.y = 0x7330;
    self->spinFall = 0x1000;
    self->spinTime = 20;
    self->spinning = TRUE;
    if (!self->setup->isComputer)
        racerThrowAside(self, randomBetween(&self->random, -amount, amount), TRUE);
    if (playersGetLocal() == racerGetPlayer(self))
        rumbleStartHard(0x4CD, 1);
}

/* @implements main:02036D1C ds racerUpdateSpin */
void racerUpdateSpin(Racer *self) {
    if (self->spinFall != 0) {
        self->spinTime = 20;
        self->spinFall -= 0x8000;
        self->velocity.x = FX_MulFunc(self->velocity.x, 0xF5C);
        self->velocity.z = FX_MulFunc(self->velocity.z, 0xF5C);
        if (racerAbs(self->spinFall) >= 0x100000) {
            self->spinFall = 0;
            self->spinTime = 0;
            self->spinning = FALSE;
        }
    }
}

/* @implements main:02036D84 ds racerSlowDown */
void racerSlowDown(Racer *self, s32 frames) {
    self->slowTotal = frames;
    self->slowTime = frames;
}

/* @implements main:02036D94 ds racerThrowAside
   a blow turns it by this much, to be steered out of */
void racerThrowAside(Racer *self, fx32 by, BOOL a) {
    if (self->thrown == 0) {
        if (by > 0)
            self->thrown = 1;
        else if (by < 0)
            self->thrown = -1;
        else
            self->thrown = 0;
        if (self->thrown != 0) {
            self->thrownBy = by;
            self->thrownRate = FX_Div(0x1000, by);
        }
    }
    if (racerGetPlayer(self) == playersGetLocal())
        rumbleStartWeak(0x1000, 5);
}

/* @implements main:02036DF0 ds racerUpdateThrown */
void racerUpdateThrown(Racer *self) {
    if (self->thrown != 0 && self->thrown < 0x1000) {
        fx32 turn = self->turnedBy;
        self->thrown += FX_MulFunc(0x52, self->thrownRate);
        if (self->thrown >= 0x1000)
            self->thrown = 0x1000;
        else if (self->thrown <= -0x1000)
            self->thrown = -0x1000;
        self->turnedBy = fxEaseOut(0, self->thrownBy << 8, racerAbs(self->thrown));
        turn = self->turnedBy - turn;
        self->heading += turn;
        vecScale(0xF33, &self->velocity, &self->velocity);
        if (self->thrown == 0x1000 || self->thrown == -0x1000) {
            self->thrown = 0x1000;
            self->thrownBy = fxWrap(self->turnedBy, -0x80000, 0x80000);
        }
    }
    if (self->thrown >= 0x1000) {
        self->thrown += 0xCD;
        if (self->thrown > 0x2000) {
            self->thrown = 0;
            self->turnedBy = 0;
        } else
            self->turnedBy = fxEaseOut(self->thrownBy, 0, self->thrown - 0x1000);
    }
}

/* @implements main:02036EEC ds racerCatchInBubble
   it is lifted at once when it stands on water or on ground, or close above them */
void racerCatchInBubble(Racer *self, s32 frames) {
    BOOL wet, dry;
    self->bubbleTime = frames;
    self->bubbleTop = self->pos.y + 0x2800;
    wet = TRUE;
    if (self->wheelsOnWater == 0
            && racerAbs(trackPartsGetWater(gTrack, self->pos.x, self->pos.z, NO_WATER, FX32_MAX) - self->pos.y) >= 0x1000)
        wet = FALSE;
    dry = self->wheelsOnGround != 0 || racerGetHeight(self, 0x1000, 0x4CD) < 0x1000;
    self->bubbleLifts = wet || dry;
    if (self->boost != 0)
        self->boost = 1;
    if (racerIsLocal(self))
        rumbleStartShort(0x19A, 2);
}

/* @implements main:02036FAC ds racerPullOut
   its magnet looks for someone within the range */
void racerPullOut(Racer *self, s32 wait, s32 frames, fx32 range) {
    self->magnetTime = frames;
    self->magnetWait = wait;
    self->magnetDone = 0;
    self->magnetState = 1;
    self->magnetTarget = -1;
    self->pull = 0;
    self->pullSpeed = 0;
    self->magnetRange = range;
}

/* @implements main:02036FE8 ds racerPullBy
   another one's magnet pulls it */
void racerPullBy(Racer *self, s32 frames, fx32 range, s32 player) {
    self->magnetTime = frames;
    self->magnetWait = 0;
    self->magnetDone = 1;
    self->magnetState = 3;
    self->magnetTarget = player;
    self->pull = 0;
    self->pullSpeed = 0;
    self->magnetRange = range;
}

/* @implements main:02037024 ds racerAddAura
   its number, -1 when all are in use */
s32 racerAddAura(Racer *self, s32 kind) {
    s32 i;
    for (i = 0; i < 3; i++) {
        if (!self->auras[i].object) {
            self->auras[i].kind = kind;
            self->auras[i].object = (Aura *) objectListMakeOwn(gObjects, 0x14A, 4, self->pos.x, self->pos.y, self->pos.z);
            shieldShow(self->auras[i].object, kind, racerIsLocal(self));
            shieldPlace(self->auras[i].object, &self->pos, &self->rot);
            return i;
        }
    }
    return -1;
}

/* @implements main:020370AC ds racerEndAura */
void racerEndAura(Racer *self, s32 aura) {
    if (aura >= 0 && aura < 3 && self->auras[aura].object)
        shieldEnd(self->auras[aura].object);
}

/* @implements main:020370CC ds racerUpdateAuras
   they follow it until they are over; under the best shield the racer flickers */
void racerUpdateAuras(Racer *self) {
    s32 i;
    for (i = 0; i < 3; i++) {
        if (self->auras[i].object) {
            if (shieldIsAlive(self->auras[i].object)) {
                shieldPlace(self->auras[i].object, &self->pos, &self->rot);
                if (self->auras[i].kind == 4) {
                    if (shieldGrows(self->auras[i].object) || shieldShrinks(self->auras[i].object)) {
                        self->blinkTime++;
                        if (!(self->blinkTime & 3)) {
                            sceneItemHide(self->drawable, self->blinkOn);
                            if (self->blinkOn == 1)
                                self->blinkOn = 0;
                            else
                                self->blinkOn = 1;
                            self->blinkTime = 0;
                        }
                    } else
                        sceneItemHide(self->drawable, TRUE);
                }
            } else {
                if (self->auras[i].kind == 4)
                    sceneItemHide(self->drawable, FALSE);
                objectKill(self->auras[i].object);
                self->auras[i].object = NULL;
                self->auras[i].kind = 0;
            }
        }
    }
}

/* @implements main:020371AC ds racerUpdateMagnet
   0 off, 1 the aura appears, 2 looks for someone ahead, 3 pulls, 4 lets go */
void racerUpdateMagnet(Racer *self) {
    RacerSearch search;
    search.narrow = 0xCCD;
    search.range = self->magnetRange;
    if (self->magnetDone == 0)
        search.which = 2;
    else
        search.which = 1;
    switch (self->magnetState) {
    case 0:
        self->pull = 0;
        self->pullSpeed = 0;
        self->magnetTarget = -1;
        break;
    case 1:
        if (!shieldGrows(self->auras[self->magnetAura].object))
            self->magnetState = 2;
        break;
    case 2: {
        Vec way;
        Racer *found;
        s32 kind;
        self->magnetWait--;
        if (self->magnetWait < 0) {
            self->magnetState = 0;
            racerEndAura(self, self->magnetAura);
            self->magnetAura = -1;
            break;
        }
        if (self->setup->control == CONTROL_NETWORK)
            break;
        aimFromAngles(&way, self->rot.x, self->rot.y, self->rot.z);
        planeSet(&search, &self->pos, &way);
        found = aimFindRacer(self, aimAtObjectOnSide, &search);
        if (found && !found->inChute) {
            kind = self->auras[self->magnetAura].kind;
            if (playersAreMany()) {
                PullMessage m;
                pullMessageSet(&m, self->player, found->player, kind - 5);
                netMessagesPost(gNet, &m, 2, 0xFFFF);
            }
            racerPullAt(self, found->player, kind);
        }
        break;
    }
    case 3: {
        Vec way, to;
        Racer *target = NULL;
        fx32 far;
        s32 i;
        for (i = 0; i < RACERS; i++) {
            if (gRacers[i] && self->magnetTarget == gRacers[i]->player) {
                target = gRacers[i];
                break;
            }
        }
        self->magnetTime--;
        if (self->magnetTime < 0) {
            self->magnetState = 4;
            if (self->magnetDone != 1) {
                racerEndAura(target, self->targetAura);
                self->targetAura = -1;
                racerEndAura(self, self->magnetAura);
                self->magnetAura = -1;
            }
            break;
        }
        aimFromAngles(&way, self->rot.x, self->rot.y, self->rot.z);
        planeSet(&search, &self->pos, &way);
        search.narrow = 0;
        far = aimAtObjectOnSide(self, target, &search);
        if (far > 0) {
            if (far < 0x4000) {
                self->magnetState = 4;
                if (self->magnetDone != 1) {
                    racerEndAura(target, self->targetAura);
                    self->targetAura = -1;
                    racerEndAura(self, self->magnetAura);
                    self->magnetAura = -1;
                }
                break;
            }
            aimPastSide(self, target, &way, &to);
            self->pullSpeed = FX_MulFunc(0x6E1, 0x1000 - FX_Div(far, search.range)) + 0x11F;
            self->pullWay.x = to.x;
            self->pullWay.y = to.y;
            self->pullWay.z = to.z;
            self->pull = fxStep(self->pull, 0x1000, 0x333);
        } else {
            self->pull = fxStep(self->pull, 0, 0x19A);
            if (self->pull == 0) {
                self->magnetState = 0;
                if (self->magnetDone != 1) {
                    racerEndAura(target, self->targetAura);
                    self->targetAura = -1;
                    racerEndAura(self, self->magnetAura);
                    self->magnetAura = -1;
                }
            }
        }
        break;
    }
    case 4:
        self->pull = fxStep(self->pull, 0, 0x19A);
        if (self->pull == 0)
            self->magnetState = 0;
        break;
    }
    if (self->pull != 0 && self->pullSpeed != 0)
        VEC_MultAdd(FX_MulFunc(self->pullSpeed, self->pull), &self->pullWay, &self->pos, &self->pos);
}

/* @implements main:02037510 ds racerPullAt
   the best magnet pulls both together */
void racerPullAt(Racer *self, s32 player, s32 kind) {
    self->magnetTarget = player;
    self->magnetState = 3;
    self->targetAura = racerAddAura(gRacers[player], kind);
    if (player == playersGetLocal())
        rumbleStartShort(0x19A, 3);
    if (kind == 7)
        racerPullBy(gRacers[player], self->magnetTime, self->magnetRange, self->player);
}

}
