/* musiczones.c: places of a level that change its music: instruments come and go by the distance to
 * a point or when the player goes through a gate, or another tune starts near a point.
 */
#include "game.h"

#define BEHAVIOR_62 62
#define BEHAVIOR_MUSIC_GATE 71
#define BEHAVIOR_MUSIC_FADE 112
#define BEHAVIOR_MUSIC_CHANGE 118
#define CHANNELS 16
#define FADE_DONE 254

/* Kind 112: channels that depend on the distance */
typedef struct MusicFade {
    u16 near;                   /* 0x00  full effect inside */
    u16 far;                    /* 0x02  none outside */
    u8 mfd_4[8];                /* 0x04 */
    u8 channels[CHANNELS];      /* 0x0C  1: silent near the point, 2: loud away from it */
    u8 song;                    /* 0x1C */
} MusicFade;

/* Kind 71: a gate; what happens to each channel depends on the way one goes through it */
typedef struct MusicGate {
    s8 side;                    /* 0x00  1 or -1: the way it was passed */
    u8 level;                   /* 0x01  how far the change is, 254: done */
    u8 length;                  /* 0x02  in seconds */
    u8 mgt_3;                   /* 0x03 */
    u16 time;                   /* 0x04 */
    f32 a, b, c, d;             /* 0x08  its plane */
    f32 minX, minY, minZ;       /* 0x18 */
    f32 maxX, maxY, maxZ;       /* 0x24 */
    s8 channels[CHANNELS];      /* 0x30  bits 0 and 1 for the one way, 2 and 3 for the other */
    u8 song;                    /* 0x40 */
} MusicGate;

/* Kind 118 */
typedef struct MusicChange {
    u16 channels;               /* 0x00  a bit for each that plays */
    u8 radius;                  /* 0x02  in units of 4 */
    u8 song;                    /* 0x03 */
} MusicChange;

extern Object **gObjects;             /* all objects */
extern s32 gObjectCount;
extern s32 gFirstTickedObject;                  /* the first that is not a particle or the like */
extern MusicGate *gMusicGate;           /* the gate whose change runs */
extern s32 gVideoRefreshRate;                  /* frames in a second */

u16 musicGetChannels(void);
void musicSetChannels(u16 channels);
void musicChannelOff(u8 channel);
s32 musicChannelIsOff(s32 channel);
void musicChannelOn(u8 channel);
void musicChannelSetFade(u8 channel, u8 volume);
s32 musicChannelGetFade(u8 channel);
u8 musicGetPlaying(void);
s32 cameraGetLayout(void);
f32 sqrtf(f32 x);

/* @implements 0x80018C6C us objectFindKind62
   WHAT IT DOES: finds the level's object of behaviour 62
   HOW: the first in the list
   WAITS: no
   entry: nothing; exit: the object or NULL */
Object *objectFindKind62(void) {
    s32 i;
    Object *obj;

    for (i = gFirstTickedObject; i < gObjectCount; i++) {
        obj = gObjects[i];
        if (!(obj->trans.flags & 0x8000) && obj->behaviorId == BEHAVIOR_62) {
            return obj;
        }
    }
    return NULL;
}

/* @implements 0x80018CE0 us musicZonesUpdate
   WHAT IT DOES: changes the music by where the only player's racer is
   HOW: near a fade point sets channels by the distance; notes a gate when the racer's way of this
   frame goes through its plane inside its box; near a change point sets which channels play. Then
   goes on with the last gate's change
   WAITS: no
   entry: the racer's object, where it was, frames; exit: the music's channels, gMusicGate */
void musicZonesUpdate(Object *obj, f32 oldX, f32 oldY, f32 oldZ, s32 updateRate) {
    s32 j;
    s32 level;
    s32 i;
    s32 fade;
    s8 side;
    s8 mode;
    u8 volume;
    u16 length;
    f32 dx;
    f32 dy;
    f32 dz;
    f32 before;
    f32 after;
    f32 t;
    f32 place;
    f32 range;
    Object *other;
    f32 dist;
    MusicFade *zone;
    MusicGate *gate;
    MusicChange *change;
    Racer *racer;
    u8 radius;
    f32 unused[3];

    racer = obj->data.racer;
    if (racer->playerIndex != 0) {
        return;
    }
    if (cameraGetLayout() != 0) {
        return;
    }
    for (i = gFirstTickedObject; i < gObjectCount; i++) {
        other = gObjects[i];
        if (!(other->trans.flags & 0x8000)) {
            if (other->behaviorId == BEHAVIOR_MUSIC_FADE) {
                dx = obj->trans.x - other->trans.x;
                dy = obj->trans.y - other->trans.y;
                dz = obj->trans.z - other->trans.z;
                dist = sqrtf(dx * dx + dy * dy + dz * dz);
                zone = (MusicFade *) other->data.any;
                if (dist < zone->far) {
                    if (musicGetPlaying() == zone->song) {
                        if (dist <= zone->near) {
                            level = 0;
                        } else {
                            dist -= zone->near;
                            range = zone->far - zone->near;
                            level = 127.0f * dist / range;
                        }
                        for (j = 0; j < CHANNELS; j++) {
                            switch (zone->channels[j]) {
                                case 1:
                                    if (level > 122) {
                                        musicChannelOff(j);
                                    } else {
                                        volume = 127 - level;
                                        musicChannelSetFade(j, volume);
                                        musicChannelOn(j);
                                    }
                                    break;
                                case 2:
                                    if (musicChannelGetFade(j) > 0 && musicChannelIsOff(j) == 0) {
                                        musicChannelSetFade(j, level);
                                    }
                                    break;
                            }
                        }
                    }
                }
            } else if (other->behaviorId == BEHAVIOR_MUSIC_GATE) {
                gate = (MusicGate *) other->data.any;
                before = gate->a * oldX + gate->b * oldY + gate->c * oldZ + gate->d;
                after = gate->a * obj->trans.x + gate->b * obj->trans.y + gate->c * obj->trans.z + gate->d;
                if (before > 0.0f && after <= 0.0f) {
                    side = 1;
                } else if (after > 0.0f && before <= 0.0f) {
                    side = -1;
                } else {
                    side = 0;
                }
                if (side != 0) {
                    dx = obj->trans.x - oldX;
                    dy = obj->trans.y - oldY;
                    dz = obj->trans.z - oldZ;
                    t = (-gate->a * oldX - gate->b * oldY - gate->c * oldZ - gate->d)
                        / (gate->a * dx + gate->b * dy + gate->c * dz);
                    place = t * dx + oldX;
                    if (gate->minX <= place && place <= gate->maxX) {
                        place = t * dy + oldY;
                        if (gate->minY <= place && place <= gate->maxY) {
                            place = t * dz + oldZ;
                            if (gate->minZ <= place && place <= gate->maxZ) {
                                gate->side = side;
                                gate->level = 0;
                                gate->time = 0;
                                gMusicGate = gate;
                            }
                        }
                    }
                }
            } else if (other->behaviorId == BEHAVIOR_MUSIC_CHANGE) {
                dx = obj->trans.x - other->trans.x;
                dy = obj->trans.y - other->trans.y;
                dz = obj->trans.z - other->trans.z;
                change = (MusicChange *) other->data.any;
                dist = sqrtf(dx * dx + dy * dy + dz * dz);
                radius = change->radius;
                if (dist < radius * 4) {
                    if (change->channels != musicGetChannels()) {
                        if (musicGetPlaying() == change->song) {
                            musicSetChannels(change->channels);
                        }
                    }
                }
            }
        }
    }
    if (gMusicGate != NULL) {
        if (gMusicGate->song == musicGetPlaying()) {
            gMusicGate->time += updateRate;
            length = gMusicGate->length * gVideoRefreshRate;
            if (gMusicGate->time > length) {
                gMusicGate->time = length;
            }
            fade = gMusicGate->time * 254.0f / length;
            if (fade < FADE_DONE) {
                gMusicGate->level = fade;
            } else {
                gMusicGate->level = FADE_DONE;
            }
            for (j = 0; j < CHANNELS; j++) {
                mode = gMusicGate->channels[j];
                if (gMusicGate->side == -1) {
                    mode >>= 2;
                }
                mode &= 3;
                switch (mode) {
                    case 1:
                        musicChannelOn(j);
                        musicChannelSetFade(j, 127);
                        break;
                    case 0:
                        musicChannelOff(j);
                        break;
                    case 3:
                        if (gMusicGate->level > 127) {
                            volume = gMusicGate->level - 127;
                            musicChannelOn(j);
                            if (musicChannelGetFade(j) < volume) {
                                musicChannelSetFade(j, volume);
                            }
                        }
                        break;
                    case 2:
                        if (gMusicGate->level < 127) {
                            volume = 127 - gMusicGate->level;
                            if (volume < musicChannelGetFade(j)) {
                                musicChannelSetFade(j, volume);
                            }
                        } else {
                            musicChannelOff(j);
                        }
                        break;
                }
            }
        }
        if (gMusicGate->level == FADE_DONE && gMusicGate->song == musicGetPlaying()) {
            gMusicGate = NULL;
        }
    }
}
