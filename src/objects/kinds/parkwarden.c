/* parkwarden.c: the genie of the island. He walks along the nodes, comes to the player as the
 * stopwatch man does or appears before him out of smoke, and his menu changes the vehicle.
 */
#include "kinds.h"
#include "level.h"
#include "racepath.h"

#define SOUND_SMOKE 272
#define SOUND_BYE 273
#define SOUND_VANISH 275
#define SOUND_VEHICLE 565               /* and the two after it: one for each vehicle */
#define SOUND_HELLO 271
#define SEQUENCE_TALK 24
#define MUSIC_WARDEN 32
#define MUSIC_ISLAND 11
#define DIALOGUE_WARDEN 0

/* the channels of the island's music that belong to him */
#define CHANNEL_A 10
#define CHANNEL_B 11
#define CHANNEL_C 15
#define CHANNEL_LEAD 14
#define CHANNEL_OTHER 3
#define MUSIC_RANGE 1000.0f

/* what the menu answers */
#define ANSWER_LEAVE 3
#define ANSWER_RACE 4
#define ANSWER_AGAIN 0x40
#define ANSWER_VEHICLE 0x80

#define NEW_BY_SMOKE 0x80               /* in gWardenVehicle: he goes off in smoke after the change */

/* Object.prop0: what he does */
#define WARDEN_WALKS 0
#define WARDEN_COMES 1
#define WARDEN_TURNS 2
#define WARDEN_BOWS 3
#define WARDEN_TALKS 4
#define WARDEN_CASTS 5
#define WARDEN_CHANGES 6
#define WARDEN_LEAVES 7
#define WARDEN_STARTS 8
#define WARDEN_FADES_TO_PLAYER 10
#define WARDEN_APPEARS 11
#define WARDEN_FADES_TO_RACE 15
#define WARDEN_FADES_HOME 20
#define WARDEN_APPEARS_HOME 21
#define WARDEN_AWAY 30
#define WARDEN_CALLED 31

extern s32 osTvType;                  /* the console's television: 0 is PAL */
extern u8 gFadeChanged[];               /* two screen transitions */
extern u8 gFadeWardenGone[];
extern f32 gTalkerHeight;               /* the height of whoever speaks to the player */
extern void *gWardenVoice;              /* his voice */
extern s8 gWardenVehicle;               /* the vehicle he changes to */
extern u16 gWardenGreeting;             /* what he says first */

void musicPlay(u8 sequence);
void musicSetVoiceLimit(u8 voices);
u16 musicGetChannels(void);
void musicSetChannels(u16 instruments);
void musicChannelOff(u8 channel);
void musicChannelOn(u8 channel);
void musicChannelSetPan(u8 channel, u8 pan);
void musicChannelSetFade(u8 channel, u8 volume);
void musicChannelsReset(void);
void soundPlay(u16 soundId, void **handle);
void soundStop(void *sound);
void *vehicleSoundNew(s8 character, s8 vehicle);
void vehicleSoundFree(Object *obj);
void lineJinglesStop(void);
void lineJinglesAllow(void);
s32 soundPanAt(f32 x, f32 z, s16 yaw);
void racerChangeVehicle(Object *obj, s32 vehicle);
s32 objectMove(Object *obj, f32 x, f32 y, f32 z);
Object **racersGet(s32 *count);
Object *racerGet(s32 player);
s32 nodeNearest(f32 x, f32 y, f32 z, s32 kind);
f32 nodePathMove(Walker *walker, Object *obj, f32 rate, f32 speed, s32 kind);
s32 nodeNext(s32 node, s32 last, s32 way);
void challengePrepare(s32 vehicle);
void challengeDropBalloon(s32 block, f32 x, f32 y, f32 z);
Object *kind87FindFarthest(f32 x, f32 z);
s32 blockAt(f32 x, f32 y, f32 z);
s32 surfaceHeightsAt(s32 block, f32 x, f32 z, SurfaceHeight ***surfaces);
void fogGet(s32 player, s16 *near, s16 *far, u8 *r, u8 *g, u8 *b);
void fogChange(s32 player, s32 r, s32 g, s32 b, s32 near, s32 far, s32 time);
void explosionMake(f32 x, f32 y, f32 z, s32 objectId, s32 soundId, f32 scale, s32 flag);
s32 wardenIsCalled(void);
void racerHorn(Object *obj, Racer *racer);
void racersHold(void);
void cameraFlyOut(void);
void objectFixAnimation(Object *obj);
Camera *cameraGetAll(void);
u32 joypadNew(s32 player);
LevelHeader *levelGetHeader(void);
void gameHoldPause(s8 on);
s32 randomRange(s32 low, s32 high);
f32 mathSinf(s16 angle);
f32 mathCosf(s16 angle);
s32 mathAtan2f(f32 x, f32 z);
void dialogueStart(s32 dialogue);
s32 dialogueLoop(s32 dialogue);
void dialogueChangePage(s32 from, s32 to);
void hudHide(s32 kind);
void emittersUpdate(Object *obj, s32 updateRate);
s32 transitionBegin(void *transition);
f32 sqrtf(f32 x);

void wardenSpeak(u16 soundId, s32 stop);

/* @implements 0x800392B8 us wardenInit
   WHAT IT DOES: sets the park warden up
   HOW: a solid ball; he has no node yet, says nothing, and his part of the music is off
   WAITS: no
   entry: the object, its entry; exit: interaction, the walker's data */
void wardenInit(Object *obj, ObjectEntry *entry) {
    Walker *walker;

    obj->interaction->flags = HIT_PUSHED;
    obj->interaction->type = HIT_BALL;
    obj->interaction->hitboxRadius = 30;
    obj->interaction->weight = 0;
    walker = obj->data.any;
    walker->nodes[1] = NO_NODE;
    walker->pathDistance = 0.0f;
    walker->instruments = 0;
    walker->musicTimer = 0;
    walker->musicVolume = 0;
    walker->musicOn = 0;
    gWardenVoice = NULL;
    gWardenGreeting = SOUND_HELLO;
}

/* @implements 0x80039320 us wardenSetGreeting
   WHAT IT DOES: sets what the warden says the next time he meets the player
   HOW: once; after it he says the usual again
   WAITS: no
   entry: the sound; exit: gWardenGreeting */
void wardenSetGreeting(u16 soundId) {
    gWardenGreeting = soundId;
}

/* @implements 0x80039330 us wardenLoop
   WHAT IT DOES: walks the park warden about, runs his talk with the player and his part of the
   island's music
   HOW: by prop0. He comes on foot when the player before him sounds the horn or bumps into him, and
   appears before the racer in smoke when wardenIsCalled asks. While he talks the menu's answers
   change the vehicle (the racer fades out and in as another), end the talk, or start a race, after
   which he is away. When he walks, his channels get louder and are placed by where he is, and
   channel 14 comes and goes every 10 to 15 seconds.
   WAITS: no
   entry: the object, frames; exit: place, turn, animation and opacity, prop0, the music's channels
   bug: a difference of the two angles past half a turn becomes -0xFFFF, then 0xFFFF, where it
   should be brought back */
void wardenLoop(Object *obj, s32 updateRate) {
    f32 rate;
    f32 dx;
    f32 dy;
    f32 dz;
    f32 distance;
    f32 y;
    SurfaceHeight **surfaces;
    Object *racerObj;
    Object *other;
    Walker *walker;
    s32 value;                          /* whether the talk starts; how far he fades or turns; a surface */
    s32 angle;
    s32 answer;
    s32 count;
    s32 volume;
    Racer *racer;
    f32 speed;
    s8 smoke;
    LevelHeader *header;
    s32 buttons;
    f32 near;
    Camera *camera;
    s32 pan;
    Object **racers;

    smoke = FALSE;
    y = obj->trans.y;
    rate = updateRate;
    if (osTvType == 0) {
        rate *= 1.2;
    }
    walker = obj->data.any;
    header = levelGetHeader();
    obj->particleFlags = 0;
    if (obj->animFrame == 0 && walker->frame > 1.0) {
        walker->frame = 0.0f;
    }
    distance = 0.0f;
    obj->velX = 0.0f;
    obj->velZ = 0.0f;
    racerObj = racerGet(0);
    if (racerObj != NULL) {
        racer = racerObj->data.racer;
        dx = racerObj->trans.x - racer->backX * 50.0f - obj->trans.x;
        dz = racerObj->trans.z - racer->backZ * 50.0f - obj->trans.z;
        distance = sqrtf(dx * dx + dz * dz);
    }
    buttons = joypadNew(0);
    value = FALSE;
    if (obj->prop0.i == WARDEN_WALKS && distance < 300.0) {
        if (((obj->interaction->flags & HIT_TOUCHED) && racerObj == obj->interaction->obj) || (buttons & BUTTON_Z)) {
            if (buttons & BUTTON_Z) {
                racerHorn(racerObj, racer);
            }
            angle = mathAtan2f(racerObj->trans.x - obj->trans.x, racerObj->trans.z - obj->trans.z);
            angle -= racerObj->trans.yaw & 0xFFFF;
            if (angle > 0x8000) {
                angle = -0xFFFF;
            }
            if (angle < -0x8000) {
                angle = 0xFFFF;
            }
            if (angle > -0x2000 && angle < 0x2000) {
                value = TRUE;
            }
        }
    }
    obj->interaction->flags = HIT_PUSHED;
    if (wardenIsCalled() || value) {
        if (obj->prop0.i == WARDEN_WALKS || obj->prop0.i == WARDEN_CALLED) {
            musicChannelsReset();
            musicSetVoiceLimit(SEQUENCE_TALK);
            musicPlay(MUSIC_WARDEN);
            if (racerObj != NULL) {
                vehicleSoundFree(racerObj);
                racer->vehicleSound = NULL;
            }
            lineJinglesStop();
            angle = mathAtan2f(racerObj->trans.x - obj->trans.x, racerObj->trans.z - obj->trans.z);
            angle -= racerObj->trans.yaw & 0xFFFF;
            if (angle > 0x8000) {
                angle = -0xFFFF;
            }
            if (angle < -0x8000) {
                angle = 0xFFFF;
            }
            if (value) {
                obj->prop0.i = WARDEN_COMES;
            } else {
                obj->prop0.i = WARDEN_FADES_TO_PLAYER;
                smoke = TRUE;
            }
            fogGet(0, &walker->fogNear, &walker->fogFar, &walker->fogR, &walker->fogG, &walker->fogB);
            fogChange(0, 255, 0, 120, 960, 1100, 240);
            walker->frame = 0.0f;
        }
    }
    if (obj->prop0.i != WARDEN_WALKS && obj->prop0.i != WARDEN_AWAY && obj->prop0.i != WARDEN_FADES_HOME &&
        obj->prop0.i != WARDEN_APPEARS_HOME) {
        racersHold();
        hudHide(3);
    }
    switch (obj->prop0.i) {
        case WARDEN_BOWS:
        case WARDEN_TALKS:
        case WARDEN_CASTS:
        case WARDEN_CHANGES:
            answer = dialogueLoop(DIALOGUE_WARDEN);
            break;
        default:
            dialogueStart(DIALOGUE_WARDEN);
            answer = 0;
            break;
    }
    switch (obj->prop0.i) {
        case WARDEN_COMES:
        case WARDEN_TURNS:
        case WARDEN_BOWS:
        case WARDEN_TALKS:
        case WARDEN_LEAVES:
        case WARDEN_FADES_TO_PLAYER:
        case WARDEN_APPEARS:
        case WARDEN_FADES_TO_RACE:
        case WARDEN_FADES_HOME:
        case WARDEN_APPEARS_HOME:
            gameHoldPause(1);
            break;
    }
    if (obj->prop0.i != WARDEN_WALKS && answer != 0 && obj->prop0.i < WARDEN_TALKS) {
        obj->prop0.i = WARDEN_TALKS;
    }
    switch (obj->prop0.i) {
        case WARDEN_COMES:
            obj->animationId = 0;
            walker->nodes[1] = NO_NODE;
            if (distance < 100.0) {
                cameraFlyOut();
            }
            if (distance > 10.0) {
                angle = mathAtan2f(dx / distance, dz / distance) - (obj->trans.yaw & 0xFFFF) + 0x8000;
                WRAP_ANGLE(angle);
                if (angle > 0 && angle < 16) {
                    angle = 16;
                }
                obj->trans.yaw += angle >> 4;
                speed = -2.0f;
                if (angle > 0x800 || angle < -0x800) {
                    speed = -0.5f;
                }
                walker->speed += (speed - walker->speed) * 0.125;
                obj->velX = mathSinf(obj->trans.yaw) * walker->speed;
                obj->velZ = mathCosf(obj->trans.yaw) * walker->speed;
                walker->frame -= walker->speed * 2 * rate;
            } else {
                obj->prop0.i = WARDEN_TURNS;
            }
            objectMove(obj, obj->velX * rate, obj->velY * rate, obj->velZ * rate);
            break;
        case WARDEN_TURNS:
            cameraFlyOut();
            obj->animationId = 0;
            walker->frame += rate * 2.0;
            angle = racerObj->trans.yaw - (obj->trans.yaw & 0xFFFF) + 0x8000;
            WRAP_ANGLE(angle);
            if (angle > 0 && angle < 16) {
                angle = 16;
            }
            obj->trans.yaw += angle >> 3;
            if (angle < 0x400 && angle > -0x400 && distance < 2.0) {
                obj->prop0.i = WARDEN_BOWS;
                walker->frame = 0.0f;
                wardenSpeak(gWardenGreeting, 1);
                gWardenGreeting = SOUND_HELLO;
            }
            obj->velX = dx * 0.125;
            obj->velY = 0.0f;
            obj->velZ = dz * 0.125;
            objectMove(obj, obj->velX * rate, 0 * rate, obj->velZ * rate);
            break;
        case WARDEN_BOWS:
            obj->animationId = 1;
            walker->speed = 0.0f;
            walker->frame += rate * 1.0;
            if (walker->frame > 77.0) {
                walker->frame = 77.0f;
                walker->unread = -1.0f;      /* nothing reads it */
                obj->prop0.i = WARDEN_TALKS;
            }
            angle = racerObj->trans.yaw - (obj->trans.yaw & 0xFFFF) + 0x8000;
            WRAP_ANGLE(angle);
            if (angle > 0 && angle < 16) {
                angle = 16;
            }
            obj->trans.yaw += angle >> 4;
            cameraFlyOut();
            break;
        case WARDEN_TALKS:
            obj->animationId = 4;
            walker->frame += rate * 1.0;
            cameraFlyOut();
            if (answer == ANSWER_LEAVE || answer == ANSWER_RACE) {
                if (answer == ANSWER_RACE) {
                    obj->prop0.i = WARDEN_STARTS;
                } else {
                    obj->prop0.i = WARDEN_LEAVES;
                }
                walker->frame = 0.1f;
                obj->animationId = 2;
                walker->turnTimer = 0;
                wardenSpeak(SOUND_BYE, 1);
                fogChange(0, walker->fogR, walker->fogG, walker->fogB, walker->fogNear, walker->fogFar, 180);
                musicSetVoiceLimit(header->voiceLimit);
                musicPlay(header->music);
                musicSetChannels(header->instruments);
                lineJinglesAllow();
            }
            if (answer & ANSWER_VEHICLE) {
                gWardenVehicle = answer & 0x7F;
                if (gWardenVehicle != racer->vehicle) {
                    obj->prop0.i = WARDEN_CASTS;
                    walker->frame = 0.0f;
                    wardenSpeak(racer->vehicle + SOUND_VEHICLE, 1);
                } else {
                    dialogueChangePage(98, 2);
                }
            }
            if (answer & ANSWER_AGAIN) {
                gWardenVehicle = answer & 0xF;
                if (gWardenVehicle != racer->vehicle) {
                    gWardenVehicle |= NEW_BY_SMOKE;
                    obj->prop0.i = WARDEN_CASTS;
                    walker->frame = 0.0f;
                    wardenSpeak(racer->vehicle + SOUND_VEHICLE, 1);
                } else {
                    obj->prop0.i = WARDEN_FADES_TO_RACE;
                    transitionBegin(gFadeWardenGone);
                    smoke = TRUE;
                    wardenSpeak(SOUND_SMOKE, 1);
                    walker->frame = 0.0f;
                }
            }
            break;
        case WARDEN_CASTS:
            obj->animationId = 5;
            cameraFlyOut();
            walker->frame += rate * 2.0;
            if (walker->frame > 25.0) {
                obj->particleFlags = 11;
            }
            if (walker->frame > 50.0) {
                obj->particleFlags = 0;
            }
            if (walker->frame > 60.0) {
                walker->frame = 60.0f;
                if (racer->opacity > updateRate * 16) {
                    racer->opacity -= updateRate * 16;
                } else {
                    racer->opacity = 0;
                    racerChangeVehicle(racerObj, gWardenVehicle & 0xF);
                    obj->prop0.i = WARDEN_CHANGES;
                    soundPlay(SOUND_VANISH, NULL);
                    transitionBegin(gFadeChanged);
                }
            }
            break;
        case WARDEN_CHANGES:
            cameraFlyOut();
            if (racerObj != NULL) {
                if (walker->frame != 0.0f) {
                    walker->frame += 8.0;
                }
                value = updateRate;
                if (value > 4) {
                    value = 4;
                }
                value *= 32;
                if (racer->opacity < 255 - value) {
                    racer->opacity += value;
                } else {
                    racer->opacity = 255;
                    if (walker->frame == 0.0) {
                        if (gWardenVehicle & NEW_BY_SMOKE) {
                            transitionBegin(gFadeWardenGone);
                            smoke = TRUE;
                            obj->prop0.i = WARDEN_FADES_TO_RACE;
                            soundPlay(SOUND_SMOKE, NULL);
                            walker->frame = 0.0f;
                        } else {
                            obj->prop0.i = WARDEN_TALKS;
                            dialogueChangePage(98, 2);
                        }
                    }
                }
            }
            break;
        case WARDEN_LEAVES:
        case WARDEN_STARTS:
            if (walker->frame != 0.0) {
                walker->frame += 0.5 * rate;
            }
            if (walker->frame == 0.0f) {
                smoke = TRUE;
                if (obj->prop0.i == WARDEN_STARTS) {
                    challengeDropBalloon(obj->cell, obj->trans.x - racer->backX * 50.0f, obj->trans.y,
                                  obj->trans.z - racer->backZ * 50.0f);
                }
                obj->prop0.i = WARDEN_FADES_HOME;
                soundPlay(SOUND_SMOKE, NULL);
                racer->vehicleSound = vehicleSoundNew(racer->characterId, racer->vehicle);
            }
            break;
        case WARDEN_FADES_TO_PLAYER:
            obj->animationId = 3;
            walker->nodes[1] = NO_NODE;
            walker->speed = 0.0f;
            walker->frame += rate * 2.0;
            if (walker->frame > 79.0f) {
                walker->frame = 79.0f;
            }
            value = updateRate * 8;
            if (walker->frame < 20.0f) {
                value = 0;
            }
            if (obj->opacity > value) {
                obj->opacity -= value;
            } else {
                soundPlay(SOUND_SMOKE, NULL);
                smoke = TRUE;
                obj->opacity = 0;
                obj->prop0.i = WARDEN_APPEARS;
                obj->trans.x = racerObj->trans.x - racer->backX * 150.0f;
                obj->trans.z = racerObj->trans.z - racer->backZ * 150.0f;
                obj->cell = blockAt(obj->trans.x, obj->trans.y, obj->trans.z);
                obj->trans.yaw = racerObj->trans.yaw + 0x8000;
            }
            break;
        case WARDEN_APPEARS:
            obj->animationId = 3;
            walker->frame -= rate * 2.0;
            if (walker->frame < 0.0f) {
                walker->frame = 0.0f;
            }
            if (obj->opacity < 255 - updateRate * 4) {
                obj->opacity += updateRate * 4;
            } else {
                obj->opacity = 255;
                obj->prop0.i = WARDEN_COMES;
            }
            break;
        case WARDEN_FADES_TO_RACE:
            obj->animationId = 3;
            walker->nodes[1] = NO_NODE;
            walker->speed = 0.0f;
            walker->frame += rate * 2.0;
            if (walker->frame > 79.0f) {
                walker->frame = 79.0f;
            }
            value = updateRate * 8;
            if (walker->frame < 20.0f) {
                value = 0;
            }
            if (obj->opacity > value) {
                obj->opacity -= value;
            } else {
                racer->vehicleSound = vehicleSoundNew(racer->characterId, racer->vehicle);
                fogChange(0, walker->fogR, walker->fogG, walker->fogB, walker->fogNear, walker->fogFar, 180);
                musicSetVoiceLimit(header->voiceLimit);
                musicPlay(header->music);
                musicSetChannels(header->instruments);
                challengePrepare(racer->vehicle);
                other = kind87FindFarthest(obj->trans.x, obj->trans.z);
                if (other != NULL) {
                    obj->trans.x = other->trans.x;
                    obj->trans.z = other->trans.z;
                    obj->cell = other->cell;
                    obj->trans.yaw = racerObj->trans.yaw + 0x8000;
                }
                obj->prop0.i = WARDEN_AWAY;
            }
            break;
        case WARDEN_FADES_HOME:
            obj->animationId = 3;
            walker->nodes[1] = NO_NODE;
            walker->speed = 0.0f;
            walker->frame += rate * 2.0;
            if (walker->frame > 79.0f) {
                walker->frame = 79.0f;
            }
            value = updateRate * 8;
            if (walker->frame < 20.0f) {
                value = 0;
            }
            if (obj->opacity > value) {
                obj->opacity -= value;
            } else {
                obj->opacity = 0;
                obj->prop0.i = WARDEN_APPEARS_HOME;
                other = kind87FindFarthest(obj->trans.x, obj->trans.z);
                if (other != NULL) {
                    obj->trans.x = other->trans.x;
                    obj->trans.z = other->trans.z;
                    obj->cell = other->cell;
                    obj->trans.yaw = racerObj->trans.yaw + 0x8000;
                }
            }
            break;
        case WARDEN_APPEARS_HOME:
            obj->animationId = 3;
            walker->frame -= rate * 2.0;
            if (walker->frame < 0.0f) {
                walker->frame = 0.0f;
            }
            if (obj->opacity < 255 - updateRate * 4) {
                obj->opacity += updateRate * 4;
            } else {
                obj->opacity = 255;
                obj->prop0.i = WARDEN_WALKS;
            }
            break;
        case WARDEN_AWAY:
            obj->interaction->flags = 0;
            obj->animationId = 6;
            obj->opacity = 255;
            walker->frame += rate * 1.0;
            break;
        default:
            obj->animationId = 0;
            walker->speed = 0.0f;
            if (walker->nodes[1] == NO_NODE) {
                walker->nodes[1] = nodeNearest(obj->trans.x, obj->trans.y, obj->trans.z, 0);
                if (walker->nodes[1] != NO_NODE) {
                    walker->nodes[2] = nodeNext(walker->nodes[1], -1, 0);
                    walker->nodes[3] = nodeNext(walker->nodes[2], walker->nodes[1], 0);
                    walker->nodes[4] = nodeNext(walker->nodes[3], walker->nodes[2], 0);
                    walker->nodes[0] = walker->nodes[1];
                }
            } else {
                if (distance < 55.0f && walker->turnTimer == 0 && racerObj != NULL) {
                    walker->turnTimer = 240;
                    walker->turnYaw = mathAtan2f(dx / distance, dz / distance) + 0x4000;
                }
                if (walker->turnTimer > 0) {
                    walker->turnTimer -= updateRate;
                } else {
                    walker->turnTimer = 0;
                }
                if (walker->turnTimer < 120) {
                    speed = nodePathMove(walker, obj, rate, 1.0f, 0);
                    walker->frame += speed;
                } else {
                    value = walker->turnYaw - (obj->trans.yaw & 0xFFFF);
                    WRAP_ANGLE(value);
                    obj->trans.yaw += (value * updateRate) >> 4;
                    dx = mathSinf(obj->trans.yaw + 0x8000);
                    dz = mathCosf(obj->trans.yaw + 0x8000);
                    objectMove(obj, updateRate * dx * 1.1, 0.0f, updateRate * dz * 1.1);
                    walker->frame += updateRate * 2.2;
                }
            }
            racers = racersGet(&count);
            if (racers[0] != NULL) {
                other = racers[0];
                dx = other->trans.x - obj->trans.x;
                dy = other->trans.y - obj->trans.y;
                dz = other->trans.z - obj->trans.z;
                near = sqrtf(dx * dx + dy * dy + dz * dz);
                if (near < MUSIC_RANGE) {
                    near = MUSIC_RANGE - near;
                    volume = 127.0f * near / MUSIC_RANGE;
                    camera = cameraGetAll();
                    pan = soundPanAt(obj->trans.x - camera->trans.x, obj->trans.z - camera->trans.z,
                                        camera->trans.yaw);
                    musicChannelSetFade(CHANNEL_A, (u8) volume);
                    musicChannelSetFade(CHANNEL_B, (u8) volume);
                    musicChannelSetFade(CHANNEL_C, (u8) volume);
                    musicChannelSetPan(CHANNEL_A, pan);
                    musicChannelSetPan(CHANNEL_B, pan);
                    musicChannelSetPan(CHANNEL_C, pan);
                    musicChannelOn(CHANNEL_A);
                    musicChannelOn(CHANNEL_B);
                    musicChannelOn(CHANNEL_C);
                    musicChannelSetFade(CHANNEL_OTHER, 127 - volume);
                } else {
                    musicChannelOff(CHANNEL_A);
                    musicChannelOff(CHANNEL_B);
                    musicChannelOff(CHANNEL_C);
                }
            }
            switch (walker->musicOn) {
                case 0:
                    if (walker->musicVolume > updateRate * 128) {
                        walker->musicVolume -= updateRate * 128;
                        musicChannelOn(CHANNEL_LEAD);
                        musicChannelSetFade(CHANNEL_LEAD, walker->musicVolume >> 8);
                        walker->musicTime = 0;
                    } else {
                        walker->musicVolume = 0;
                        musicChannelOff(CHANNEL_LEAD);
                        if (walker->musicTime == 0) {
                            walker->musicTime = randomRange(600, 900);
                            walker->musicTimer = 0;
                        }
                    }
                    if (walker->musicTime != 0 && (musicGetChannels() & ~0x4000) == MUSIC_ISLAND) {
                        walker->musicTimer += updateRate;
                        if (walker->musicTimer > walker->musicTime) {
                            walker->musicOn = 1;
                            walker->musicTimer = randomRange(600, 900);
                        }
                    } else {
                        walker->musicTimer = 0;
                        walker->musicTime = 0;
                    }
                    break;
                case 1:
                    if ((musicGetChannels() & ~0x4000) == MUSIC_ISLAND) {
                        walker->musicVolume += updateRate * 128;
                        if (walker->musicVolume > 0x7F00) {
                            walker->musicVolume = 0x7F00;
                        }
                        walker->musicTimer -= updateRate;
                        if (walker->musicTimer < 0) {
                            walker->musicOn = 0;
                        }
                        musicChannelOn(CHANNEL_LEAD);
                        musicChannelSetFade(CHANNEL_LEAD, walker->musicVolume >> 8);
                    } else {
                        walker->musicOn = 0;
                        walker->musicTimer = 0;
                        walker->musicTime = 0;
                    }
                    break;
            }
            walker->instruments = musicGetChannels() & ~0x4000;
            break;
    }
    obj->trans.y = y;
    value = surfaceHeightsAt(obj->cell, obj->trans.x, obj->trans.z, &surfaces);
    if (value != 0) {
        for (value--; value >= 0; value--) {
            if (surfaces[value]->surface != SURFACE_WATER && surfaces[value]->surface != SURFACE_WATER_BLOCK &&
                surfaces[value]->normalY > 0.0) {
                obj->trans.y = surfaces[value]->y;
            }
        }
    }
    obj->trans.pitch = 0;
    obj->trans.roll = 0;
    if (obj->prop0.i != WARDEN_WALKS) {
        gTalkerHeight = obj->trans.y;
    }
    if (smoke) {
        explosionMake(obj->trans.x, obj->trans.y, obj->trans.z, OBJECT_SMOKE_RING, 0, 1.0f, 0);
    }
    obj->animFrame = walker->frame * 1.0;
    objectFixAnimation(obj);
    emittersUpdate(obj, updateRate);
}

/* @implements 0x8003AC3C us wardenSpeak
   WHAT IT DOES: lets the park warden say something
   HOW: as timekeeperSpeak: bit 0 cuts off what he says now
   WAITS: no
   entry: the sound, whether to cut off; exit: gWardenVoice the sound's handle */
void wardenSpeak(u16 soundId, s32 stop) {
    if (gWardenVoice != NULL && (stop & 1)) {
        soundStop(gWardenVoice);
        gWardenVoice = NULL;
    }
    if (gWardenVoice == NULL) {
        soundPlay(soundId, &gWardenVoice);
    }
}

/* @implements 0x8003ACA0 us goldenWardenLoop
   WHAT IT DOES: nothing (kind 80)
   HOW: the object only stands there
   WAITS: no
   entry: the object, frames; exit: nothing */
void goldenWardenLoop(Object *obj, s32 updateRate) {
}

/* @implements 0x8003ACAC us talkerHeight
   WHAT IT DOES: tells how high the one who speaks to the player stands
   HOW: the stopwatch man and the warden store it while they talk; the camera reads it
   WAITS: no
   entry: nothing; exit: the height */
f32 talkerHeight(void) {
    return gTalkerHeight;
}
