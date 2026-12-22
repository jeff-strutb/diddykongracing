/* hubplaces.c: places of the island between the levels that answer the player: the trophy cabinet, a
 * place that opens when the horn is sounded before it, and one that sends him to another level.
 */
#include "kinds.h"
#include "gamestate.h"
#include "level.h"
#include "racepath.h"

#define SOUND_CABINET_OPEN 303
#define SOUND_WARP 48
#define SEQUENCE_WARP 298
#define BALLOONS_FOR_BOSS 8
#define CONTACT(obj) ((ObjectContact *) (obj)->collision)

void jingleSetVoiceLimit(u8 volume);
void musicFade(s32 step);
void soundPlayDelayed(u16 soundId, void *handle, f32 seconds);
void jinglePlayLocked(u8 sequence);
s32 jingleGetLocked(void);
void soundPlay(u16 soundId, void **handle);
Object *objectSpawn(ObjectEntry *entry, s32 flags);
Object *racerGet(s32 player);
void racersHold(void);
u32 joypadNew(s32 player);
LevelHeader *levelGetHeader(void);
GameState *gameStateGet(void);
void exitStartRankings(void);
void exitStartStarScene(void);
void exitStartLevel(s32 level);
void dialogueStart(s32 kind);
s32 dialogueLoop(s32 kind);
void hudRestNeedle(void);
void hudHideNow(s32 kind);
void hudSetOn(s32 off);
void textboxShow(s32 textId);
s32 textboxState(void);
f32 sqrtf(f32 x);

/* @implements 0x80034E70 us trophyCabinetInit
   WHAT IT DOES: sets the trophy cabinet up
   HOW: a solid model, turned by the entry
   WAITS: no
   entry: the object, its entry; exit: interaction and yaw */
void trophyCabinetInit(Object *obj, YawEntry *entry) {
    obj->interaction->flags = HIT_PUSHED;
    obj->interaction->type = HIT_FACES;
    obj->trans.yaw = (entry->yaw & 0xFF) << 10;
}

/* @implements 0x80034E9C us trophyCabinetLoop
   WHAT IT DOES: shows the world's trophy and lets the player start its trophy race
   HOW: puts the trophy in once. Driving against it with 8 balloons and the boss's second race won
   opens the menu (prop0 1), else shows a text and lowers the music for 140 frames
   WAITS: no
   entry: the object, frames; exit: prop0 the state (2: the race was chosen), prop1 1
   bug: the player's distance is worked out and not used */
void trophyCabinetLoop(Object *obj, s32 updateRate) {
    GameState *state;
    TrophyCabinet *cabinet;
    Object *other;
    ObjectEntry entry;
    LevelHeader *header;
    f32 dx;
    f32 dz;
    s32 choice;
    f32 distance;
    s32 bosses;
    s32 open;

    state = gameStateGet();
    header = levelGetHeader();
    cabinet = obj->data.any;
    if (obj->prop1.i == 0 && header->raceType != 7 && header->raceType != 6) {
        obj->prop1.i = 1;
        if ((state->trophies >> ((state->world - 1) << 1)) & 3) {
            entry.objectId = OBJECT_TROPHY;
            entry.x = obj->entry->x;
            entry.y = obj->entry->y;
            entry.z = obj->entry->z;
            entry.size = sizeof(ObjectEntry);
            other = objectSpawn(&entry, 1);
            if (other != NULL) {
                other->entry = NULL;
                other->trans.yaw = obj->trans.yaw;
            }
        }
    }
    obj->shading->directLight = 0.612f;
    obj->shading->ambientLight = 0.0f;
    other = racerGet(0);
    if (other != NULL) {
        dx = obj->trans.x - other->trans.x;
        dz = obj->trans.z - other->trans.z;
        distance = sqrtf(dx * dx + dz * dz);
        bosses = state->bosses;
        bosses |= 0x800;
        open = state->balloons[state->world] >= BALLOONS_FOR_BOSS;
        if (open) {
            open = ((1 << (state->world + 6)) & bosses) != 0;
        }
        if (obj->prop0.i == 0 && textboxState() == 0 && CONTACT(obj)->obj != NULL && cabinet->textTimer == 0) {
            if (open) {
                obj->prop0.i = 1;
                soundPlay(SOUND_CABINET_OPEN, NULL);
                hudRestNeedle();
            } else {
                textboxShow(4);
                cabinet->textTimer = 180;
                cabinet->musicTimer = 140;
                jingleSetVoiceLimit(16);
                musicFade(-8);
                jinglePlayLocked(17);
            }
        }
        if (cabinet->musicTimer != 0 && jingleGetLocked() == 0) {
            if (updateRate < cabinet->musicTimer) {
                cabinet->musicTimer -= updateRate;
            } else {
                cabinet->musicTimer = 0;
                musicFade(8);
                jingleSetVoiceLimit(6);
            }
        }
        if (CONTACT(obj)->obj != NULL || textboxState() != 0) {
            cabinet->textTimer = 180;
        }
        if (cabinet->textTimer > 0) {
            cabinet->textTimer -= updateRate;
        } else {
            cabinet->textTimer = 0;
        }
        if (obj->prop0.i == 1) {
            hudHideNow(3);
            hudSetOn(0);
            choice = dialogueLoop(4);
            if (choice != 0) {
                obj->prop0.i = 0;
                dialogueStart(4);
                if (choice == 1) {
                    exitStartRankings();
                    obj->prop0.i = 2;
                } else {
                    hudSetOn(1);
                }
            }
            racersHold();
        }
        CONTACT(obj)->obj = NULL;
        if (open) {
            obj->shading->ambientLight = 0.552f;
        }
    }
}

/* @implements 0x8003572C us hornPlaceInit
   WHAT IT DOES: sets a solid model of the island up (kinds 99 and 100)
   HOW: size, turn and model from the entry
   WAITS: no
   entry: the object, its entry; exit: transform and interaction set */
void hornPlaceInit(Object *obj, SceneryEntry *entry) {
    f32 scale;

    scale = entry->scale & 0xFF;
    if (scale < 10) {
        scale = 10;
    }
    scale /= 64;
    obj->trans.scale = obj->header->scale * scale;
    obj->trans.yaw = (entry->yaw & 0xFF) << 10;
    if (obj->modelIndex >= obj->header->numberOfModelIds) {
        obj->modelIndex = 0;
    }
    obj->interaction->flags = HIT_PUSHED;
    obj->interaction->type = HIT_FACES;
    obj->interaction->hitboxRadius = 20;
    obj->interaction->weight = 0;
}

/* @implements 0x800357D4 us hornPlaceLoop
   WHAT IT DOES: opens the way when the player sounds his horn near it or touches it
   HOW: exitStartStarScene tests whether he has all he needs
   WAITS: no
   entry: the object, frames; exit: the distance set back to far */
void hornPlaceLoop(Object *obj, s32 updateRate) {
    Object *racerObj;

    racerObj = racerGet(0);
    if (racerObj != NULL && obj->interaction->distance < 200 && racerObj == obj->interaction->obj) {
        if ((joypadNew(0) & BUTTON_Z) || racerObj == CONTACT(obj)->obj) {
            exitStartStarScene();
        }
    }
    obj->interaction->distance = 255;
}

/* @implements 0x80038D58 us warpInit
   WHAT IT DOES: sets a place that sends the player away up
   HOW: it works only when bit 0 of the adventure's cutscene flags is set
   WAITS: no
   entry: the object, its entry; exit: prop0 1 when it works */
void warpInit(Object *obj, ByteEntry *entry) {
    obj->interaction->flags = HIT_NEAR;
    obj->interaction->type = HIT_BALL;
    obj->interaction->hitboxRadius = 15;
    obj->interaction->weight = 0;
    if (gameStateGet()->cutsceneFlags & 1) {
        obj->prop0.i = 1;
    }
}

/* @implements 0x80038DC4 us warpLoop
   WHAT IT DOES: sends the player to the entry's level when somebody comes near
   HOW: once
   WAITS: no
   entry: the object, frames; exit: prop0 0, the next level set */
void warpLoop(Object *obj, s32 updateRate) {
    ByteEntry *entry;

    if (obj->prop0.i != 0) {
        entry = (ByteEntry *) obj->entry;
        if (obj->interaction->distance < 120) {
            exitStartLevel(entry->value);
            obj->prop0.i = 0;
            soundPlay(SOUND_WARP, NULL);
            soundPlayDelayed(SEQUENCE_WARP, NULL, 1.0f);
        }
    }
}
