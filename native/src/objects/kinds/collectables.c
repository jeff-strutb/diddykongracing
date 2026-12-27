/* collectables.c: what a racer picks up: the silver coins, the worlds' keys and the balloons with
 * weapons.
 */
#include "gamestate.h"
#include "kinds.h"
#include "netrace.h"

#define COIN_WAITS 0                    /* prop0 of a silver coin; else a bit for each who has it */
#define COIN_ABSENT 3
#define COIN_FLAGS 0x600                /* hidden for the first and the second player */

#define TUNE_KEY 54
#define TUNE_SILVER_COIN 43             /* and how many he has */

#define SOUND_BALLOON 14
#define SOUND_BALLOON_LEVEL 160         /* and the weapon's level */
#define SOUND_BALLOON_WORDS 318

#define CHEAT_NO_WEAPONS 0x800
#define CHEAT_ALL_RED 0x8000
#define CHEAT_ALL_GREEN 0x10000
#define CHEAT_ALL_BLUE 0x20000
#define CHEAT_ALL_YELLOW 0x40000
#define CHEAT_ALL_RAINBOW 0x80000
#define CHEAT_FULL_LEVEL 0x100000

#define BALLOON_COLOURS 6
#define BALLOON_GROW_TIME 90
#define CHALLENGE 0x40                  /* a bit of the level's race type */
#define ASSET_BALLOON_WEAPONS 12        /* for each colour five levels of a weapon and its number */

/* @implements 0x8003DBA0 us silverCoinInit2
   WHAT IT DOES: sets up a silver coin of the second adventure
   HOW: there only in a race for the coins of that adventure
   WAITS: no
   entry: the object, its entry; exit: prop0 */
void silverCoinInit2(Object *obj, ObjectEntry *entry) {
    obj->interaction->flags = HIT_NEAR;
    obj->interaction->type = HIT_BALL;
    obj->interaction->hitboxRadius = 30;
    obj->prop0.i = COIN_ABSENT;
    obj->prop1.i = 16;
    if (menuIsTracksMode() == 0) {
        if (silverCoinsAreOut() && menuIsAdventureTwo()) {
            obj->prop0.i = COIN_WAITS;
        } else {
            obj->prop0.i = COIN_ABSENT;
        }
    }
    if (obj->prop0.i == COIN_ABSENT) {
        obj->trans.flags |= COIN_FLAGS;
        objectFree(obj);
    }
}

/* @implements 0x8003DC5C us silverCoinInit
   WHAT IT DOES: sets up a silver coin of the first adventure
   HOW: there only in a race for the coins of that adventure
   WAITS: no
   entry: the object, its entry; exit: prop0 */
void silverCoinInit(Object *obj, ObjectEntry *entry) {
    obj->interaction->flags = HIT_NEAR;
    obj->interaction->type = HIT_BALL;
    obj->interaction->hitboxRadius = 30;
    obj->prop0.i = COIN_ABSENT;
    obj->prop1.i = 0;
    if (menuIsTracksMode() == 0) {
        if (silverCoinsAreOut() && menuIsAdventureTwo() == 0) {
            obj->prop0.i = COIN_WAITS;
        } else {
            obj->prop0.i = COIN_ABSENT;
        }
    }
    if (obj->prop0.i == COIN_ABSENT) {
        obj->trans.flags |= COIN_FLAGS;
        objectFree(obj);
    }
}

/* @implements 0x8003DD14 us silverCoinUpdate
   WHAT IT DOES: gives the coin to each player who comes near, and hides it from him
   HOW: prop0 has a bit for each; with two players it stays for the other, prop1 is its sparkle
   WAITS: no
   entry: the object, the frame's ticks; exit: the racer's coins */
void silverCoinUpdate(Object *obj, s32 updateRate) {
    s32 isTwoPlayer;
    Racer *racer;
    Object *taker;
    const DsThingEntry *thing;

    thing = dsThingOf(obj);
    taker = thing != NULL ? dsThingTaker(obj, thing) : obj->interaction->distance < 80 ? obj->interaction->obj : NULL;
    isTwoPlayer = levelIsTimeTrial();
    if ((isTwoPlayer != 0 && obj->prop0.i != COIN_ABSENT) || (isTwoPlayer == 0 && obj->prop0.i == COIN_WAITS)) {
        if (taker != NULL) {
            if (taker->header->behaviorId == KIND_RACER) {
                racer = taker->data.racer;
                if (racer->playerIndex != -1 && racer->finished == 0) {
                    if (!(obj->prop0.i & (1 << racer->playerIndex))) {
                        obj->prop0.i |= 1 << racer->playerIndex;
                        obj->prop1.i = 16;
                        obj->trans.flags |= 0x200 << racer->playerIndex;
                        jinglePlayLocked(racer->silverCoins + TUNE_SILVER_COIN);
                        racer->silverCoins++;
                    }
                }
            }
        }
        obj->animFrame += updateRate * 8;
    }
    if (obj->prop1.i > 0) {
        obj->prop1.i -= updateRate;
        obj->particleFlags = 1;
        emittersUpdate(obj, updateRate);
    }
}

/* @implements 0x8003DE74 us worldKeyInit
   WHAT IT DOES: sets up a world's key, or takes it away when the player has it
   HOW: by the world's bit in the game's state
   WAITS: no
   entry: the object, its entry; exit: prop0 is the world */
void worldKeyInit(Object *obj, WorldKeyEntry *entry) {
    GameState *state;

    obj->interaction->flags = HIT_NEAR;
    obj->interaction->type = HIT_BALL;
    obj->interaction->hitboxRadius = 30;
    entry->world &= 0xF;
    obj->prop0.i = entry->world;
    state = gameStateGet();
    if (menuIsTracksMode() || (state->keys & (1 << obj->prop0.i))) {
        objectFree(obj);
    }
}

/* @implements 0x8003DF08 us worldKeyUpdate
   WHAT IT DOES: turns the key, and gives it to the player who comes near
   HOW: sets the world's bit in the game's state
   WAITS: no
   entry: the object, the frame's ticks; exit: the game's keys */
void worldKeyUpdate(Object *obj, s32 updateRate) {
    Object *racerObj;
    Racer *racer;

    if (obj->interaction->distance < 50) {
        racerObj = obj->interaction->obj;
        if (racerObj != NULL && racerObj->header->behaviorId == KIND_RACER) {
            racer = racerObj->data.racer;
            if (racer->playerIndex != -1) {
                jinglePlayLocked(TUNE_KEY);
                gameStateGet()->keys |= 1 << obj->prop0.i;
                objectFree(obj);
            }
        }
    }
    obj->trans.yaw += updateRate << 8;
}

/* @implements 0x8003DFCC us weaponBalloonInit
   WHAT IT DOES: sets up a balloon with a weapon
   HOW: a cheat can make all of them one colour, or take them away
   WAITS: no
   entry: the object, its entry; exit: prop0 is the colour */
void weaponBalloonInit(Object *obj, WeaponBalloonEntry *entry) {
    WeaponBalloonState *balloon;
    s32 cheats;
    f32 scale;

    obj->interaction->flags = HIT_NEAR;
    obj->interaction->type = HIT_FLAT_BALL;
    obj->interaction->hitboxRadius = 20;
    cheats = menuActiveCodes();
    if (cheats & CHEAT_ALL_BLUE) {
        entry->colour = 0;
    } else if (cheats & CHEAT_ALL_RED) {
        entry->colour = 1;
    } else if (cheats & CHEAT_ALL_GREEN) {
        entry->colour = 2;
    } else if (cheats & CHEAT_ALL_YELLOW) {
        entry->colour = 3;
    } else if (cheats & CHEAT_ALL_RAINBOW) {
        entry->colour = 4;
    }
    if (entry->colourChecked >= BALLOON_COLOURS) {
        entry->colourChecked = 0;
    }
    if (obj->modelIndex >= obj->header->numberOfModelIds) {
        obj->modelIndex = 0;
    }
    obj->modelIndex = entry->colour;
    obj->prop0.i = obj->modelIndex;
    scale = entry->scale & 0xFF;
    if (scale < 10.0f) {
        scale = 10.0f;
    }
    scale /= 64;
    obj->trans.scale = obj->header->scale * scale;
    balloon = obj->data.any;
    balloon->scale = obj->trans.scale;
    balloon->growTime = 0;
    obj->prop1.i = 0;
    if (menuActiveCodes() & CHEAT_NO_WEAPONS) {
        objectFree(obj);
    }
}

/* @implements 0x8003E140 us weaponBalloonUpdate
   WHAT IT DOES: gives the balloon's weapon to a racer who comes near, and grows a new balloon
   HOW: the same colour again raises the weapon's level up to 2; asset 12 has the weapon and how
   many of it for each level
   WAITS: no
   entry: the object, the frame's ticks; exit: the racer's weapon */
void weaponBalloonUpdate(Object *obj, s32 updateRate) {
    const s8 *weapons;
    Racer *racer;
    WeaponBalloonState *balloon;
    Object *racerObj;
    s8 oldColour;
    s8 value;
    s8 fullLevel;
    const DsThingEntry *thing;
    s32 isThere;

    balloon = obj->data.any;
    thing = dsThingOf(obj);
    isThere = TRUE;
    if (thing != NULL) {
        obj->trans.scale = balloon->scale * dsBalloonGrown(DS_BALLOON_TIME - balloon->growTime, &isThere);
    } else {
        obj->trans.scale = balloon->scale * (1.0 - balloon->growTime / 90.0f);
    }
    if (obj->trans.scale < 0.001) {
        obj->trans.scale = 0.001f;
    }
    if (obj->trans.scale < 0.1) {
        obj->trans.flags |= OBJECT_HIDDEN;
    } else {
        obj->trans.flags &= ~OBJECT_HIDDEN;
    }
    if (obj->prop1.i > 0) {
        obj->particleFlags = 1;
        emittersUpdate(obj, updateRate);
        obj->prop1.i -= updateRate;
    }
    if (thing != NULL) {
        balloon->growTime = MAX(balloon->growTime - updateRate, 0);
        if (!isThere) {
            return;
        }
    } else if (balloon->growTime != 0) {
        if (balloon->growTime != BALLOON_GROW_TIME || obj->interaction->distance >= 45) {
            balloon->growTime = balloon->growTime - updateRate - updateRate;
        }
        if (balloon->growTime < 0) {
            balloon->growTime = 0;
        }
        return;
    }
    if (thing != NULL || obj->interaction->distance < 45) {
        racerObj = thing != NULL ? dsThingTaker(obj, thing) : obj->interaction->obj;
        if (racerObj != NULL && racerObj->header->behaviorId == KIND_RACER) {
            racer = racerObj->data.racer;
            if (racer->vehicle < 5 || racer->playerIndex != -1) {
                oldColour = racer->balloonKind;
                racer->balloonKind = obj->prop0.i;
                if (oldColour == racer->balloonKind && racer->balloonUses != 0) {
                    racer->balloonLevel++;
                } else {
                    racer->balloonLevel = 0;
                }
                if (levelGetType() & CHALLENGE) {
                    if (racer->balloonLevel > 1) {
                        racer->balloonLevel = 1;
                    }
                    if (racer->balloonKind == 2) {
                        racer->balloonLevel = 1;
                    }
                }
                fullLevel = 3;
                if (menuActiveCodes() & CHEAT_FULL_LEVEL) {
                    racer->balloonLevel = 2;
                }
                if (racer->balloonLevel >= 3) {
                    racer->balloonLevel = 2;
                    fullLevel = 2;
                }
                weapons = assetGet(ASSET_BALLOON_WEAPONS);
                value = racer->balloonUses;
                racer->balloonUses = weapons[racer->balloonKind * 10 + racer->balloonLevel * 2 + 1];
                racer->aiFlags |= 1;
                if (menuViewerCount() < 2) {
                    obj->prop1.i = 16;
                }
                netSoundOwner(racer->racerIndex);
                if (racer->playerIndex == -1) {
                    soundPointPlay(SOUND_BALLOON, obj->trans.x, obj->trans.y, obj->trans.z, 4, NULL);
                } else if (fullLevel == racer->balloonLevel) {
                    if (racer->finished == 0) {
                        if (value != racer->balloonUses) {
                            hudSayLater(SOUND_BALLOON_WORDS, 1.0f, racer->playerIndex);
                            value = racer->balloonLevel;
                            if (value >= 3) {
                                value = 2;
                            }
                            soundPlay(value + SOUND_BALLOON_LEVEL, NULL);
                        } else {
                            soundPointPlay(SOUND_BALLOON, obj->trans.x, obj->trans.y, obj->trans.z, 4, NULL);
                        }
                    }
                } else if (racer->finished == 0) {
                    if (racer->balloonLevel > 0) {
                        hudSayLater(SOUND_BALLOON_WORDS, 1.0f, racer->playerIndex);
                    }
                    soundPlay(racer->balloonLevel + SOUND_BALLOON_LEVEL, NULL);
                }
                netSoundOwner(-1);
                obj->particleFlags = 1;
                emittersUpdate(obj, updateRate);
                balloon->growTime = thing != NULL ? DS_BALLOON_TIME : BALLOON_GROW_TIME;
            }
        }
    }
}

/* @implements 0x8003E5B0 us kind23Init
   WHAT IT DOES: nothing
   HOW: the kind has no state
   WAITS: no
   entry: the object, its entry; exit: nothing */
void kind23Init(Object *obj, ObjectEntry *entry) {
}

/* @implements 0x8003E5BC us kind23Update
   WHAT IT DOES: nothing
   HOW: the kind does not move
   WAITS: no
   entry: the object, the frame's ticks; exit: nothing */
void kind23Update(Object *obj, s32 updateRate) {
}
