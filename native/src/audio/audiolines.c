/* audiolines.c: sound with a place. Points that sound (up to 40), lines along which a sound or a
 * jingle is heard (a river, a crowd), and lines that give the sounds near them a reverb. Volume and
 * pan are worked out for every camera and the loudest counts.
 */
#include "game.h"
#include "audio.h"
#include "level.h"
#include "netrace.h"

#define AUDIO_COLOUR 0xFFFFFF
#define POINTS 40               /* made at a time: the console had these and no more */
#define LINES 7
#define LINE_POINTS 30
#define REVERB_POINTS 15
#define FAR_AWAY -100000.0f     /* a coordinate not set */
#define NOT_SET -100000.0
#define QUIETEST 10             /* below this a sound is not played */
#define POINT_ONE_SHOT 2
#define POINT_REMOVED 4
#define LINE_SOUND 0
#define LINE_JINGLE 1
#define CHEAT_MIRRORED 4

/* how far apart two numbers are */
#define GAP(a, b) (((b) <= (a)) ? (a) - (b) : -((a) - (b)))

typedef struct AudioLine {
    u8 type;
    f32 points[LINE_POINTS * 3]; /* x, y, z of each */
    s32 soundId;
    s32 range;
    u8 volume;
    u8 minVolume;
    u8 pitch;                   /* percent */
    SoundState *handle;
    s8 last;                    /* the last point's index, -1 for none */
    u8 squared;
} AudioLine;

typedef struct ReverbLine {
    u8 reverb;                  /* 0: not used */
    f32 points[REVERB_POINTS * 3];
    s8 last;
    f32 length;                 /* worked out when first wanted */
} ReverbLine;

extern const SoundDef *gSoundDefs;
extern SoundPoint **gSoundPoints;       /* the ones in use */
static SoundPoint **gSoundPointsMade;   /* all there are */
static SoundPoint **gSoundPointsUnused;
static s32 gSoundPointRoom;             /* how many there are, and how many each of the lists holds */
static s32 gSoundPointsFree;            /* how many are unused */
extern AudioLine gSoundLines[LINES];
extern ReverbLine gReverbLines[LINES];
extern u8 gLineJinglesOff;
extern u16 gSoundPointCount;
static u32 gSoundPointSerial;           /* of the last one that was placed */
OUTSIDE_RACE static SoundState *gLinesHeard[LINES] = { NULL };    /* a network race's */

/* a longer list of points with what was in the old one */
static SoundPoint **pointsLonger(SoundPoint **old, s32 count, s32 room) {
    SoundPoint **list;

    list = memAllocSafe(room * sizeof(SoundPoint *), AUDIO_COLOUR);
    if (old != NULL) {
        memcpy(list, old, count * sizeof(SoundPoint *));
        memFree(old);
    }
    return list;
}

/* more points: none is lost for want of one. They are the race's state, as all that is allocated in it */
static void pointsMake(void) {
    SoundPoint *points;
    s32 room;
    s32 i;

    room = gSoundPointRoom + POINTS;
    gSoundPointsMade = pointsLonger(gSoundPointsMade, gSoundPointRoom, room);
    gSoundPointsUnused = pointsLonger(gSoundPointsUnused, gSoundPointsFree, room);
    gSoundPoints = pointsLonger(gSoundPoints, gSoundPointCount, room);
    points = memAllocSafe(POINTS * sizeof(SoundPoint), AUDIO_COLOUR);
    for (i = 0; i < POINTS; i++) {
        gSoundPointsMade[gSoundPointRoom + i] = &points[i];
        gSoundPointsUnused[gSoundPointsFree++] = &points[i];
    }
    gSoundPointRoom = room;
}

/* @implements 0x80008040 us audioLinesInit
   WHAT IT DOES: makes the sound points and empties the lines
   HOW: from the main memory
   WAITS: no
   entry: nothing; exit: nothing */
void audioLinesInit(void) {
    s32 i;

    soundGetTable(&gSoundDefs, NULL, NULL);
    gSoundPointRoom = 0;
    gSoundPointsFree = 0;
    gSoundPointsMade = NULL;
    gSoundPointsUnused = NULL;
    gSoundPoints = NULL;
    gSoundPointCount = 0;
    pointsMake();
    for (i = 0; i < LINES; i++) {
        gSoundLines[i].handle = NULL;
    }
    audioLinesReset();
}

/* @implements 0x80008140 us lineJinglesStop
   WHAT IT DOES: stops the jingles of the lines and keeps them off
   HOW: a flag
   WAITS: no
   entry: nothing; exit: nothing */
void lineJinglesStop(void) {
    jingleStop();
    gLineJinglesOff = TRUE;
}

/* @implements 0x80008168 us lineJinglesAllow
   WHAT IT DOES: lets the lines play their jingles again
   HOW: a flag
   WAITS: no
   entry: nothing; exit: nothing */
void lineJinglesAllow(void) {
    gLineJinglesOff = FALSE;
}

/* @implements 0x80008174 us audioLinesReset
   WHAT IT DOES: stops and removes all points and lines
   HOW: every point into the free ones, every line's points far away
   WAITS: no
   entry: nothing; exit: nothing */
void audioLinesReset(void) {
    s32 i;
    s32 j;
    SoundPoint *point;
    f32 *place;

    memcpy(gSoundPointsUnused, gSoundPointsMade, gSoundPointRoom * sizeof(SoundPoint *));
    gSoundPointsFree = gSoundPointRoom;
    for (i = 0; i < gSoundPointCount; i++) {
        point = gSoundPoints[i];
        point->real.near = FALSE;
        if (point->real.handle != NULL) {
            soundStop(point->real.handle);
        }
    }
    gSoundPointCount = 0;
    for (i = 0; i < LINES; i++) {
        gSoundLines[i].soundId = 0;
        if (gSoundLines[i].handle != NULL) {
            if (gSoundLines[i].type == LINE_SOUND) {
                soundStop(gSoundLines[i].handle);
            } else if (gSoundLines[i].type == LINE_JINGLE) {
                jingleStop();
            }
            gSoundLines[i].handle = NULL;
        }
        gSoundLines[i].last = -1;
        place = gSoundLines[i].points;
        for (j = 0; j < LINE_POINTS; j++) {
            *place++ = FAR_AWAY;
            *place++ = FAR_AWAY;
            *place++ = FAR_AWAY;
        }
    }
    for (i = 0; i < LINES; i++) {
        gReverbLines[i].last = -1;
        gReverbLines[i].reverb = 0;
        gReverbLines[i].length = 0.0f;
        place = gReverbLines[i].points;
        for (j = 0; j < REVERB_POINTS; j++) {
            *place++ = FAR_AWAY;
            *place++ = FAR_AWAY;
            *place++ = FAR_AWAY;
        }
    }
    gLineJinglesOff = FALSE;
}

/* A tick of the points in a network race: whoever hears them, each is there as long as it lasts
   entry: nothing; exit: those that are over are removed, and one is free for what is placed as the race is
   drawn (soundPointAdd) */
static void soundPointsTick(void) {
    s32 i;

    if (gSoundPointsFree == 0) {
        pointsMake();
    }
    for (i = gSoundPointCount - 1; i >= 0; i--) {
        if ((gSoundPoints[i]->flags & POINT_REMOVED) && gSoundPoints[i]->length >= 0 &&
            netRaceTick() - gSoundPoints[i]->born >= gSoundPoints[i]->length) {
            soundPointRemove(i);
        }
    }
}

/* The lines of a network race are heard no more */
void linesHeardStop(void) {
    s32 i;

    for (i = 0; i < LINES; i++) {
        if (gLinesHeard[i] != NULL) {
            soundStop(gLinesHeard[i]);
        }
    }
    jingleStop();
}

/* @implements 0x80008438 us audioLinesUpdate
   WHAT IT DOES: a frame of all points and lines, then the racers' engines
   HOW: a point is as loud as the camera nearest to it hears it; a line by its nearest place, its
        pan the mean of its pieces' pans by their nearness; the loudest jingle line plays
   WAITS: no
   entry: the racers and their count or 0, the ticks; exit: nothing */
void audioLinesUpdate(Object **racers, s32 count, s32 ticks) {
    s32 side;
    s32 i;
    s32 j;
    s32 k;
    s32 volume;
    s32 pan;
    s32 jingleVolume;
    s32 jinglePan;
    s32 jingleId;
    s32 level;
    s32 distance;
    s32 nearest;
    s32 total;
    s32 weightSum;
    f32 nearX;
    f32 nearY;
    f32 nearZ;
    AudioLine *line;
    s32 distances[LINE_POINTS];
    SoundPoint *point;
    s32 pans[LINE_POINTS];
    s32 weights[LINE_POINTS - 1];
    f32 *segment;
    s32 cameraCount;
    Camera *cameras;
    f32 pitch;
    f32 dx;
    f32 ratio;                          /* also how far a point is in y */
    f32 dz;
    f32 pointPitch;
    f32 closest;
    s32 started;
    SoundPointReal *real;
    SoundState **lineHandle;

    if (netRaceIsTicking()) {
        soundPointsTick();
        return;
    }
    MachineSoundLock();
    jingleVolume = 0;
    jinglePan = AL_PAN_CENTER;
    jingleId = 0;
    cameraCount = cameraSetLayout(cameraGetLayout());
    cameras = cameraGetAll();
    for (i = 0; i < gSoundPointCount; i++) {
        point = gSoundPoints[i];
        real = netRaceIsShowing() ? netSoundPoint(point) : &point->real;
        volume = 0;
        pan = AL_PAN_CENTER;
        if (point->flags & POINT_ONE_SHOT) {
            if (cameraCount == 1) {
                dx = point->x - cameras->trans.x;
                ratio = point->y - cameras->trans.y;
                dz = point->z - cameras->trans.z;
                distance = sqrtf(dx * dx + ratio * ratio + dz * dz);
                if (distance < point->range && !real->near) {
                    if (real->handle == NULL && (!real->played || !(point->flags & POINT_REMOVED))) {
                        soundPlayRaw(point->soundId, &real->handle);
                        real->played = TRUE;
                    }
                    if (real->handle != NULL) {
                        pitch = point->pitch / 100.0f;
                        soundSend(real->handle, SOUND_EVT_VOLUME, point->volume << 8);
                        soundSend(real->handle, SOUND_EVT_PITCH, *(u32 *) &pitch);
                        side = soundPanAt(dx, dz, cameras->trans.yaw);
                        if (cameraCount != 1) {
                            side = AL_PAN_CENTER;
                        }
                        soundSend(real->handle, SOUND_EVT_PAN, side);
                        soundSetReverbAt(real->handle, point->x, point->y, point->z);
                    }
                    real->near = TRUE;
                } else if (distance > point->range && real->near) {
                    real->near = FALSE;
                }
            }
        } else {
            for (j = 0; j < cameraCount; j++) {
                dx = point->x - cameras[j].trans.x;
                ratio = point->y - cameras[j].trans.y;
                dz = point->z - cameras[j].trans.z;
                distance = sqrtf(dx * dx + ratio * ratio + dz * dz);
                if (distance < point->range) {
                    if (!point->squared) {
                        level = (1.0f - (f32) distance / (f32) point->range) * point->volume;
                    } else {
                        ratio = (f32) (point->range - distance) / (f32) point->range;
                        level = ratio * ratio * point->volume;
                    }
                    if (volume < level) {
                        volume = level;
                        pan = soundPanAt(dx, dz, cameras[j].trans.yaw);
                    }
                }
            }
            if (volume < point->minVolume) {
                closest = 999999.0f;
                for (j = 0; j < cameraCount; j++) {
                    dx = point->x - cameras[j].trans.x;
                    ratio = point->y - cameras[j].trans.y;
                    dz = point->z - cameras[j].trans.z;
                    distance = sqrtf(dx * dx + ratio * ratio + dz * dz);
                    if (distance < closest) {
                        pan = soundPanAt(dx, dz, cameras[j].trans.yaw);
                        closest = distance;
                    }
                }
                volume = point->minVolume;
            }
            if (volume > QUIETEST) {
                started = FALSE;
                if (real->handle == NULL && (!real->played || !(point->flags & POINT_REMOVED))) {
                    soundPlayRaw(point->soundId, &real->handle);
                    real->played = TRUE;
                    started = TRUE;
                }
                if (real->handle != NULL) {
                    pointPitch = point->pitch / 100.0f;
                    soundSend(real->handle, SOUND_EVT_VOLUME, volume << 8);
                    /* a sound whose pitch sweeps goes a step on with each of these */
                    if (started || gTickWhole) {
                        soundSend(real->handle, SOUND_EVT_PITCH, *(u32 *) &pointPitch);
                    }
                    if (cameraCount != 1) {
                        pan = AL_PAN_CENTER;
                    }
                    soundSend(real->handle, SOUND_EVT_PAN, pan);
                    soundSetReverbAt(real->handle, point->x, point->y, point->z);
                }
            } else if (real->handle != NULL) {
                soundStop(real->handle);
            } else {
                real->played = TRUE;
            }
            if ((point->flags & POINT_REMOVED) && real->played && real->handle == NULL && !netRaceIsShowing()) {
                soundPointRemove(i);
            }
        }
    }
    for (i = 0; i != LINES; i++) {
        line = &gSoundLines[i];
        lineHandle = netRaceIsShowing() ? &gLinesHeard[i] : &line->handle;
        if (line->soundId != 0 && audioLineIsWhole(i)) {
            volume = 0;
            pan = AL_PAN_CENTER;
            for (j = 0; j < cameraCount; j++) {
                segment = line->points;
                nearest = line->range;
                total = 0;
                for (k = 0; k < line->last; k++) {
                    distances[k] = lineNearest(cameras[j].trans.x, cameras[j].trans.y, cameras[j].trans.z, segment,
                                               &nearX, &nearY, &nearZ);
                    pans[k] = soundPanAt(nearX - cameras[j].trans.x, nearZ - cameras[j].trans.z, cameras[j].trans.yaw);
                    if (distances[k] < nearest) {
                        nearest = distances[k];
                    }
                    segment += 3;
                    total += distances[k];
                }
                if (!line->squared) {
                    level = (1.0f - (f32) nearest / (f32) line->range) * line->volume;
                } else {
                    ratio = (f32) (line->range - nearest) / (f32) line->range;
                    level = ratio * ratio * line->volume;
                }
                if (level >= volume) {
                    volume = level;
                    if (line->last == 1) {
                        pan = pans[0];
                    } else {
                        weightSum = 0;
                        for (k = 0, pan = 0; k < line->last; k++) {
                            weights[k] = total - distances[k];
                            weightSum += weights[k];
                        }
                        for (k = 0; k < line->last && weightSum != 0; k++) {
                            pan += ((f32) weights[k] / (f32) weightSum) * (f32) pans[k];
                        }
                    }
                    if (nearest < 400) {
                        pan = (pan - AL_PAN_CENTER) * (nearest / 400.0f) + 64.0f;
                    }
                }
            }
            if (line->type == LINE_SOUND) {
                if (volume < line->minVolume) {
                    volume = line->minVolume;
                }
                if (volume > QUIETEST) {
                    f32 linePitch;

                    linePitch = line->pitch / 100.0f;
                    started = FALSE;
                    if ((*lineHandle) == NULL) {
                        soundPlayRaw(line->soundId, lineHandle);
                        started = TRUE;
                    }
                    if ((*lineHandle) != NULL) {
                        soundSend((*lineHandle), SOUND_EVT_VOLUME, volume << 8);
                        if (started || gTickWhole) {
                            soundSend((*lineHandle), SOUND_EVT_PITCH, *(u32 *) &linePitch);
                        }
                        if (cameraCount != 1) {
                            pan = AL_PAN_CENTER;
                        }
                        soundSend((*lineHandle), SOUND_EVT_PAN, pan);
                    }
                } else if ((*lineHandle) != NULL) {
                    soundStop((*lineHandle));
                }
            } else if (line->type == LINE_JINGLE) {
                if (jingleVolume < volume) {
                    jingleVolume = volume;
                    jinglePan = pan;
                    jingleId = line->soundId;
                }
            }
        }
    }
    if (jingleVolume > QUIETEST && !gLineJinglesOff) {
        if (jingleId != jingleGetId()) {
            jinglePlay(jingleId);
        }
        jingleSetVolume(jingleVolume);
        jingleSetPan(jinglePan);
    } else {
        jingleStop();
    }
    if (count != 0) {
        vehicleSoundsUpdate(racers, count, cameras, cameraCount, ticks);
    }
    MachineSoundUnlock();
}

/* @implements 0x800090C0 us soundPanAt
   WHAT IT DOES: gives where between left and right something is heard
   HOW: by the sine of its direction from the camera's; mirrored with the mirrored tracks
   WAITS: no
   entry: from the camera to the thing in x and z, the camera's yaw; exit: 0 to 128, 64 ahead */
s32 soundPanAt(f32 dx, f32 dz, s32 yaw) {
    s32 angle;
    s32 pan;
    f32 distance;

    distance = sqrtf(dx * dx + dz * dz);
    angle = 0xFFFF - mathAtan2f(dx, dz);
    if (angle < yaw) {
        if (distance <= 1.0f) {
            pan = 64.0f - (mathSin(yaw - angle) / 1024) * (distance * 1);
        } else {
            pan = 64 - mathSinCoarse(yaw - angle) / 1024;
        }
    } else {
        if (distance <= 1.0f) {
            pan = (mathSin(angle - yaw) / 1024) * (distance * 1) + 64.0f;
        } else {
            pan = mathSinCoarse(angle - yaw) / 1024 + 64;
        }
    }
    if (menuActiveCodes() & CHEAT_MIRRORED) {
        pan = 128 - pan;
    }
    return pan;
}

/* @implements 0x800092A8 us lineNearest
   WHAT IT DOES: finds the place of a piece of line nearest to a point
   HOW: the point's foot on the line, or the end beyond which it lies
   WAITS: no
   entry: the point, the piece's two ends; exit: the place, and the distance to it */
s32 lineNearest(f32 x, f32 y, f32 z, f32 *segment, f32 *nearX, f32 *nearY, f32 *nearZ) {
    f32 dx;
    f32 dy;
    f32 dz;
    f32 x1;
    f32 y1;
    f32 z1;
    f32 x2;
    f32 y2;
    f32 z2;
    f32 t;
    f32 distance;

    x1 = segment[0];
    y1 = segment[1];
    z1 = segment[2];
    x2 = segment[3];
    y2 = segment[4];
    z2 = segment[5];
    dx = x2 - x1;
    dy = y2 - y1;
    dz = z2 - z1;
    if (dx == 0.0 && dy == 0.0 && dz == 0.0) {
        t = 0.0f;
    } else {
        t = ((x - x1) * dx + (y - y1) * dy + (z - z1) * dz)
            / (dx * dx + dy * dy + dz * dz);
    }
    if (t < 0.0f) {
        *nearX = x1;
        *nearY = y1;
        *nearZ = z1;
        distance = sqrtf((x1 - x) * (x1 - x) + (y1 - y) * (y1 - y)
                         + (z1 - z) * (z1 - z));
    } else if (t > 1.0f) {
        *nearX = x2;
        *nearY = y2;
        *nearZ = z2;
        distance = sqrtf((x2 - x) * (x2 - x) + (y2 - y) * (y2 - y)
                         + (z2 - z) * (z2 - z));
    } else {
        *nearX = t * dx + x1;
        *nearY = t * dy + y1;
        *nearZ = t * dz + z1;
        distance = sqrtf((*nearX - x) * (*nearX - x) + (*nearY - y) * (*nearY - y)
                         + (*nearZ - z) * (*nearZ - z));
    }
    return distance;
}

/* @implements 0x80009558 us soundPointPlay
   WHAT IT DOES: places a sound of the table in the world
   HOW: a point with the row's volumes, range and pitch
   WAITS: no
   entry: the sound, the place, the point's flags, the owner's pointer or NULL; exit: the pointer is set */
void soundPointPlay(u16 id, f32 x, f32 y, f32 z, u8 flags, SoundPoint **owner) {
    soundPointAdd(gSoundDefs[id].soundId, x, y, z, flags, gSoundDefs[id].minVolume, gSoundDefs[id].volume,
                  gSoundDefs[id].range, FALSE, gSoundDefs[id].pitch, owner);
}

/* @implements 0x800095E8 us soundPointPlayWide
   WHAT IT DOES: places a sound of the bank in the world, heard everywhere
   HOW: a range of 15000 and never quieter than 100
   WAITS: no
   entry: the bank's sound, the place, flags, volume, pitch in percent, the owner's pointer; exit: the pointer is set */
void soundPointPlayWide(u16 soundId, f32 x, f32 y, f32 z, u8 flags, u8 volume, f32 pitch, SoundPoint **owner) {
    soundPointAdd(soundId, x, y, z, flags, 100, volume, 15000, FALSE, pitch, owner);
}

/* @implements 0x800096D8 us soundPointMove
   WHAT IT DOES: moves a point
   HOW: sets its place
   WAITS: no
   entry: the point, the place; exit: nothing */
void soundPointMove(SoundPoint *point, f32 x, f32 y, f32 z) {
    point->x = x;
    point->y = y;
    point->z = z;
}

/* @implements 0x800096F8 us soundPointStop
   WHAT IT DOES: stops and removes a point
   HOW: looks for it among those in use
   WAITS: no
   entry: the point; exit: nothing */
void soundPointStop(SoundPoint *point) {
    s32 i;

    for (i = 0; i < gSoundPointCount; i++) {
        if (point == gSoundPoints[i]) {
            soundPointRemove(i);
            break;
        }
    }
}

/* @implements 0x8000974C us soundPointAdd
   WHAT IT DOES: takes a point and fills it
   HOW: the last free one; when all are in use more are made. Not while a network race is only drawn (the
   rain), for what is allocated then is not of its state: the owner asks again, and the next tick has made some
   WAITS: no
   entry: the point's fields, the owner's pointer or NULL; exit: the pointer is set */
void soundPointAdd(u16 soundId, f32 x, f32 y, f32 z, u8 flags, u8 minVolume, u8 volume, u16 range, u8 squared,
                   u8 pitch, SoundPoint **owner) {
    SoundPoint *point;

    if (gSoundPointsFree == 0) {
        if (netRaceIsShowing()) {
            if (owner != NULL) {
                *owner = NULL;
            }
            return;
        }
        pointsMake();
    }
    point = gSoundPointsUnused[--gSoundPointsFree];
    point->x = x;
    point->y = y;
    point->z = z;
    point->soundId = soundId;
    point->flags = flags;
    point->minVolume = minVolume;
    point->volume = volume;
    point->pitch = pitch;
    point->range = range;
    point->squared = squared;
    point->real.played = FALSE;
    point->serial = ++gSoundPointSerial;
    point->born = netRaceTick();
    point->length = netRaceIsTicking() ? netSoundLength(soundId, pitch / 100.0f) : 0;
    point->owner = owner;
    gSoundPoints[gSoundPointCount] = point;
    gSoundPointCount++;
    if (owner != NULL) {
        *owner = point;
    }
}

/* @implements 0x800098A4 us audioLineAdd
   WHAT IT DOES: sets one point of an audio line
   HOW: the first point brings the line's sound along
   WAITS: no
   entry: kind, sound, place, minimum, volume, pitch, range, fall-off, line, point; exit: nothing */
void audioLineAdd(u8 type, u16 soundId, f32 x, f32 y, f32 z, u8 minVolume, u8 volume, u8 pitch,
                  u16 range, u8 squared, u8 line, u8 point) {
    AudioLine *audioLine;

    if (line < LINES && point < LINE_POINTS) {
        audioLine = &gSoundLines[line];
        audioLine->points[point * 3] = x;
        audioLine->points[point * 3 + 1] = y;
        audioLine->points[point * 3 + 2] = z;
        if (point == 0) {
            audioLine->type = type;
            audioLine->soundId = soundId;
            audioLine->range = range;
            audioLine->squared = squared;
            audioLine->volume = volume;
            audioLine->minVolume = minVolume;
            audioLine->pitch = pitch;
        }
        if (audioLine->last < point) {
            audioLine->last = point;
        }
    }
}

/* @implements 0x80009968 us reverbLineAdd
   WHAT IT DOES: sets one point of a reverb line
   HOW: the first point brings the reverb along
   WAITS: no
   entry: the place, the reverb, line, point; exit: nothing */
void reverbLineAdd(f32 x, f32 y, f32 z, u8 reverb, u8 line, u8 point) {
    ReverbLine *reverbLine;

    if (line < LINES && point < REVERB_POINTS) {
        reverbLine = &gReverbLines[line];
        reverbLine->points[point * 3] = x;
        reverbLine->points[point * 3 + 1] = y;
        reverbLine->points[point * 3 + 2] = z;
        if (point == 0) {
            reverbLine->reverb = reverb;
        }
        if (reverbLine->last < point) {
            reverbLine->last = point;
        }
    }
}

/* @implements 0x800099EC us audioLineIsWhole
   WHAT IT DOES: says whether all points of an audio line have been set
   HOW: looks for a coordinate still far away
   WAITS: no
   entry: the line; exit: 1 when they are.
   The original's fault: x, x + 1 and x + 2 are compared, not x, y and z. */
s32 audioLineIsWhole(u8 line) {
    s32 whole;
    s32 i;
    f32 *point;
    AudioLine *whichLine;

    whole = TRUE;
    whichLine = &gSoundLines[line];
    point = whichLine->points;
    if (whichLine->last <= 0) {
        return FALSE;
    }
    for (i = 0; i < whichLine->last; i++) {
        if (*point == NOT_SET || *point + 1 == NOT_SET || *point + 2 == NOT_SET) {
            whole = FALSE;
        }
        point += 3;
    }
    return whole;
}

/* @implements 0x80009AB4 us reverbLineIsWhole
   WHAT IT DOES: says whether all points of a reverb line have been set
   HOW: looks for a coordinate still far away
   WAITS: no
   entry: the line; exit: 1 when they are.
   The original's fault: as in audioLineIsWhole. */
s32 reverbLineIsWhole(u8 line) {
    s32 whole;
    s32 i;
    f32 *point;
    ReverbLine *whichLine;

    whole = TRUE;
    whichLine = &gReverbLines[line];
    point = whichLine->points;
    if (whichLine->last <= 0) {
        return FALSE;
    }
    for (i = 0; i < whichLine->last; i++) {
        if (*point == NOT_SET || *point + 1 == NOT_SET || *point + 2 == NOT_SET) {
            whole = FALSE;
        }
        point += 3;
    }
    return whole;
}

/* @implements 0x80009B7C us soundSetReverbAt
   WHAT IT DOES: gives a sound the reverb of its place
   HOW: the strongest of the lines within 400, when there is a roof over the place
   WAITS: no
   entry: the state or NULL, the place; exit: nothing */
void soundSetReverbAt(SoundState *state, f32 x, f32 y, f32 z) {
    s32 i;
    s32 k;
    ReverbLine *line;
    f32 *segment;
    f32 nearX;
    f32 nearY;
    f32 nearZ;
    s32 distance;
    s32 surfaces;
    s32 cell;
    s32 nearest;
    u8 best;
    u8 level;
    s32 j;
    f32 heights[BLOCK_HEIGHTS];

    if (netRaceIsTicking()) {
        return;
    }
    cell = blockAt(x, y, z);
    best = 0;
    nearest = 400;
    for (i = 0; i != LINES; i++) {
        line = &gReverbLines[i];
        if (line->reverb != 0 && reverbLineIsWhole(i)) {
            segment = line->points;
            for (k = 0; k < line->last; k++) {
                distance = lineNearest(x, y, z, segment, &nearX, &nearY, &nearZ);
                if (distance < nearest) {
                    surfaces = blockHeightsAt(cell, x, z, heights);
                    for (j = 0; j < surfaces; j++) {
                        if (y < heights[j]) {
                            nearest = distance;
                            level = reverbLineLevel(line, nearX, nearY, nearZ);
                            if (best < level) {
                                best = level;
                            }
                        }
                    }
                }
                segment += 3;
            }
        }
    }
    if (state != NULL) {
        soundSend(state, SOUND_EVT_FXMIX, best);
    }
}

/* @implements 0x80009D6C us reverbLineLevel
   WHAT IT DOES: gives a reverb line's strength at a place on it
   HOW: full from 300 of its nearer end on, less towards the end; the line's length is worked out once
   WAITS: no
   entry: the line, a place on it; exit: the reverb; none for a place on none of its pieces */
u8 reverbLineLevel(ReverbLine *line, f32 x, f32 y, f32 z) {
    f32 count;
    f32 t;
    f32 onLine;
    f32 offset;
    f32 x1;
    f32 y1;
    f32 z1;
    f32 x2;
    f32 y2;
    f32 z2;
    f32 dx;
    f32 dy;
    f32 dz;
    f32 length;
    f32 along;
    f32 *point;
    s32 i;
    u8 found;

    if (line->length == 0.0f) {
        point = line->points;
        for (count = 0.0f; count < line->last; count += 1.0f) {
            dx = point[3] - point[0];
            dy = point[4] - point[1];
            dz = point[5] - point[2];
            line->length += sqrtf(dx * dx + dy * dy + dz * dz);
            point += 3;
        }
    }
    point = line->points;
    along = 0.0f;
    found = FALSE;
    for (i = 0; i < line->last && !found; i++) {
        x1 = point[0];
        y1 = point[1];
        z1 = point[2];
        x2 = point[3];
        y2 = point[4];
        z2 = point[5];
        dx = x2 - x1;
        dy = y2 - y1;
        dz = z2 - z1;
        length = sqrtf(dx * dx + dy * dy + dz * dz);
        if ((x1 <= x && x <= x2) || (x2 <= x && x <= x1)) {
            if (dx != 0.0f) {
                t = (x - x1) / dx;
            } else if (dy != 0.0f) {
                t = (y - y1) / dy;
            } else if (dz != 0.0f) {
                t = (z - z1) / dz;
            } else {
                t = 0.0f;
            }
            if (GAP(dy * t + y1, y) < 2.0f && GAP(dz * t + z1, z) < 2.0f) {
                found = TRUE;
                along += t * length;
            } else {
                along += length;
            }
        } else {
            along += length;
        }
        point += 3;
    }
    if (line->length / 2 < along) {
        along = line->length - along;
    }
    if (along < 300.0f) {
        return line->reverb * along / 300.0f;
    }
    return line->reverb;
}

/* @implements 0x8000A2E8 us soundPointRemove
   WHAT IT DOES: stops and removes a point by its index
   HOW: the last point takes its place
   WAITS: no
   entry: the index; exit: the owner's pointer is cleared */
void soundPointRemove(s32 index) {
    if (gSoundPointCount != 0) {
        if (gSoundPoints[index]->real.handle != NULL) {
            soundStop(gSoundPoints[index]->real.handle);
        }
        if (gSoundPoints[index]->owner != NULL) {
            *gSoundPoints[index]->owner = NULL;
        }
        gSoundPointsUnused[gSoundPointsFree++] = gSoundPoints[index];
        gSoundPoints[index] = gSoundPoints[gSoundPointCount - 1];
        gSoundPointCount--;
    }
}

/* Memory of the game's is given back: no point has its owner there any more
   entry: the memory, its size */
void soundPointsForget(const void *memory, size_t size) {
    const u8 *from;
    const u8 *owner;
    s32 i;

    from = memory;
    for (i = 0; i < gSoundPointCount; i++) {
        owner = (const u8 *) gSoundPoints[i]->owner;
        if (owner >= from && owner < from + size) {
            gSoundPoints[i]->owner = NULL;
        }
    }
}
