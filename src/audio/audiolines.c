/* audiolines.c: sound with a place. Points that sound (up to 40), lines along which a sound or a
 * jingle is heard (a river, a crowd), and lines that give the sounds near them a reverb. Volume and
 * pan are worked out for every camera and the loudest counts.
 */
#include "game.h"
#include "audio.h"

#define AUDIO_COLOUR 0xFFFFFF
#define POINTS 40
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
#define G_VERTICES 0x04          /* the microcode's command */
#define MARK_NEW 0xE000         /* the object code's record of what was made and freed */
#define MARK_FREE 0x5000
#define MARK_FULL -21931

/* 0x180 bytes */
typedef struct {
    u8 type;                    /* 0x000 */
    Vec3f points[LINE_POINTS];  /* 0x004 */
    s32 soundId;                /* 0x16C */
    s32 range;                  /* 0x170 */
    u8 volume;                  /* 0x174 */
    u8 minVolume;               /* 0x175 */
    u8 pitch;                   /* 0x176  percent */
    SoundState *handle;         /* 0x178 */
    s8 last;                    /* 0x17C  the last point's index, -1 for none */
    u8 squared;                 /* 0x17D */
    u8 priority;                /* 0x17E */
} AudioLine;

/* 0xC0 bytes */
typedef struct {
    u8 reverb;                  /* 0x00  0: not used */
    Vec3f points[REVERB_POINTS]; /* 0x04 */
    s8 last;                    /* 0xB8 */
    f32 length;                 /* 0xBC  worked out when first wanted */
} ReverbLine;

extern SoundDef *gSoundDefs;
extern SoundPoint **gSoundPoints;       /* the ones in use */
extern SoundPoint *gSoundPointPool;
extern u8 gSoundPointsFree;             /* the last free one's index */
extern SoundPoint **gSoundPointsUnused;
extern AudioLine gSoundLines[LINES];
extern ReverbLine gReverbLines[LINES];
extern u8 gLineJinglesOff;
extern u16 gSoundPointCount;

void *memAllocSafe(s32 size, u32 colour);
void objectLogAdd(s16 mark);
s32 cameraGetLayout(void);
s32 cameraSetLayout(s32 layout);
Camera *cameraGetAll(void);
s32 mathAtan2f(f32 x, f32 z);
s32 mathSin(s16 angle);
s32 mathSinCoarse(s16 angle);
s32 menuActiveCodes(void);
s32 blockAt(f32 x, f32 y, f32 z);
s32 blockHeightsAt(s32 cell, f32 x, f32 z, f32 *heights);
void textureSet(Gfx **dList, void *texture, s32 flags);

void jinglePlay(u8 id);
void jingleStop(void);
u8 jingleGetId(void);
void jingleSetVolume(u8 volume);
void jingleSetPan(u8 pan);
void soundPlayRaw(u16 id, SoundState **handle);
void soundGetTable(SoundDef **table, s32 *size, s32 *count);
void soundSetPriority(SoundState *state, u8 priority);
void soundStop(SoundState *state);
void soundSend(SoundState *state, s16 type, u32 value);
void vehicleSoundsUpdate(Object **racers, s32 count, Camera *cameras, u8 cameraCount, s32 ticks);

void audioLinesReset(void);
s32 soundPanAt(f32 dx, f32 dz, s32 yaw);
s32 lineNearest(f32 x, f32 y, f32 z, Vec3f *segment, f32 *nearX, f32 *nearY, f32 *nearZ);
void soundPointAdd(u16 soundId, f32 x, f32 y, f32 z, u8 flags, u8 minVolume, u8 volume, u16 range, u8 squared,
                   u8 pitch, u8 priority, SoundPoint **owner);
s32 audioLineIsWhole(u8 line);
s32 reverbLineIsWhole(u8 line);
void soundSetReverbAt(SoundState *state, f32 x, f32 y, f32 z);
u8 reverbLineLevel(ReverbLine *line, f32 x, f32 y, f32 z);
void soundPointRemove(s32 index);
void lineDraw(Gfx **dList, Vertex **vtx, Triangle **tri, Vec3f *segment, u8 r, u8 g, u8 b);

/* @implements 0x80008040 us audioLinesInit
   WHAT IT DOES: makes the sound points and empties the lines
   HOW: from the main memory
   WAITS: no
   entry: nothing; exit: nothing */
void audioLinesInit(void) {
    s32 i;

    soundGetTable(&gSoundDefs, NULL, NULL);
    gSoundPointPool = memAllocSafe(POINTS * sizeof(SoundPoint), AUDIO_COLOUR);
    gSoundPointsUnused = memAllocSafe(POINTS * sizeof(SoundPoint *), AUDIO_COLOUR);
    gSoundPoints = memAllocSafe(POINTS * sizeof(SoundPoint *), AUDIO_COLOUR);
    gSoundPointCount = 0;
    for (i = 0; i < LINES; i++) {
        gSoundLines[i].handle = NULL;
    }
    for (i = 0; i < POINTS; i++) {
        gSoundPointPool[i].handle = NULL;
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

/* @draft 0x80008174 us audioLinesReset
   WHAT IT DOES: stops and removes all points and lines
   HOW: every point into the free ones, every line's points far away
   WAITS: no
   entry: nothing; exit: nothing */
void audioLinesReset(void) {
    s32 i;
    s32 j;
    SoundPoint *point;

    point = gSoundPointPool;
    for (gSoundPointsFree = 0; gSoundPointsFree < POINTS; gSoundPointsFree++) {
        gSoundPointsUnused[gSoundPointsFree] = point;
        point++;
    }
    gSoundPointsFree--;
    for (i = 0; i < gSoundPointCount; i++) {
        point = gSoundPoints[i];
        point->near = FALSE;
        if (point->handle != NULL) {
            soundStop(point->handle);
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
        for (j = 0; j < LINE_POINTS; j++) {
            gSoundLines[i].points[j].x = FAR_AWAY;
            gSoundLines[i].points[j].y = FAR_AWAY;
            gSoundLines[i].points[j].z = FAR_AWAY;
        }
    }
    for (i = 0; i < LINES; i++) {
        gReverbLines[i].last = -1;
        gReverbLines[i].reverb = 0;
        gReverbLines[i].length = 0.0f;
        for (j = 0; j < REVERB_POINTS; j++) {
            gReverbLines[i].points[j].x = FAR_AWAY;
            gReverbLines[i].points[j].y = FAR_AWAY;
            gReverbLines[i].points[j].z = FAR_AWAY;
        }
    }
    gLineJinglesOff = FALSE;
}

/* @draft 0x80008438 us audioLinesUpdate
   WHAT IT DOES: a frame of all points and lines, then the racers' engines
   HOW: a point is as loud as the camera nearest to it hears it; a line by its nearest place, its
        pan the mean of its pieces' pans by their nearness; the loudest jingle line plays
   WAITS: no
   entry: the racers and their count or 0, the ticks; exit: nothing */
void audioLinesUpdate(Object **racers, s32 count, s32 ticks) {
    f32 ratio;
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
    Vec3f *segment;
    s32 cameraCount;
    Camera *cameras;
    f32 pitch;
    f32 dx;
    f32 dy;
    f32 dz;
    f32 pointPitch;
    f32 closest;
    Camera *camera;

    jingleVolume = 0;
    cameraCount = cameraSetLayout(cameraGetLayout());
    cameras = cameraGetAll();
    for (i = 0; i < gSoundPointCount; i++) {
        point = gSoundPoints[i];
        volume = 0;
        if (point->flags & POINT_ONE_SHOT) {
            if (cameraCount == 1) {
                dx = point->x - cameras->trans.x;
                dy = point->y - cameras->trans.y;
                dz = point->z - cameras->trans.z;
                distance = sqrtf(dx * dx + dy * dy + dz * dz);
                if (distance < point->range && !point->near) {
                    if (point->handle == NULL && (!point->played || !(point->flags & POINT_REMOVED))) {
                        soundPlayRaw(point->soundId, &point->handle);
                        point->played = TRUE;
                    }
                    if (point->handle != NULL) {
                        pitch = point->pitch / 100.0f;
                        soundSend(point->handle, SOUND_EVT_VOLUME, point->volume << 8);
                        soundSend(point->handle, SOUND_EVT_PITCH, *(u32 *) &pitch);
                        pan = soundPanAt(dx, dz, cameras->trans.yaw);
                        if (cameraCount != 1) {
                            pan = AL_PAN_CENTER;
                        }
                        soundSend(point->handle, SOUND_EVT_PAN, pan);
                        soundSetReverbAt(point->handle, point->x, point->y, point->z);
                        soundSetPriority(point->handle, point->priority);
                    }
                    point->near = TRUE;
                } else if (distance > point->range && point->near) {
                    point->near = FALSE;
                }
            }
        } else {
            for (j = 0, camera = cameras; j < cameraCount; j++, camera++) {
                dx = point->x - camera->trans.x;
                dy = point->y - camera->trans.y;
                dz = point->z - camera->trans.z;
                distance = sqrtf(dx * dx + dy * dy + dz * dz);
                if (distance < point->range) {
                    if (!point->squared) {
                        level = (1.0f - (f32) distance / (f32) point->range) * point->volume;
                    } else {
                        ratio = (f32) (point->range - distance) / (f32) point->range;
                        level = ratio * ratio * point->volume;
                    }
                    if (volume < level) {
                        volume = level;
                        pan = soundPanAt(dx, dz, camera->trans.yaw);
                    }
                }
            }
            if (volume < point->minVolume) {
                closest = 999999.0f;
                for (j = 0, camera = cameras; j < cameraCount; j++, camera++) {
                    dx = point->x - camera->trans.x;
                    dy = point->y - camera->trans.y;
                    dz = point->z - camera->trans.z;
                    distance = sqrtf(dx * dx + dy * dy + dz * dz);
                    if (distance < closest) {
                        pan = soundPanAt(dx, dz, camera->trans.yaw);
                        closest = distance;
                    }
                }
                volume = point->minVolume;
            }
            if (volume > QUIETEST) {
                if (point->handle == NULL && (!point->played || !(point->flags & POINT_REMOVED))) {
                    soundPlayRaw(point->soundId, &point->handle);
                    point->played = TRUE;
                }
                if (point->handle != NULL) {
                    pointPitch = point->pitch / 100.0f;
                    soundSend(point->handle, SOUND_EVT_VOLUME, volume << 8);
                    soundSend(point->handle, SOUND_EVT_PITCH, *(u32 *) &pointPitch);
                    if (cameraCount != 1) {
                        pan = AL_PAN_CENTER;
                    }
                    soundSend(point->handle, SOUND_EVT_PAN, pan);
                    soundSetPriority(point->handle, point->priority);
                    soundSetReverbAt(point->handle, point->x, point->y, point->z);
                }
            } else if (point->handle != NULL) {
                soundStop(point->handle);
            } else {
                point->played = TRUE;
            }
            if ((point->flags & POINT_REMOVED) && point->played && point->handle == NULL) {
                soundPointRemove(i);
            }
        }
    }
    for (i = 0; i != LINES; i++) {
        line = &gSoundLines[i];
        if (line->soundId != 0 && audioLineIsWhole(i)) {
            volume = 0;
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
                    segment++;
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
                        pan = 0;
                        for (k = 0; k < line->last; k++) {
                            weights[k] = total - distances[k];
                            weightSum += weights[k];
                        }
                        for (k = 0; k < line->last; k++) {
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
                    if (line->handle == NULL) {
                        soundPlayRaw(line->soundId, &line->handle);
                    }
                    if (line->handle != NULL) {
                        soundSend(line->handle, SOUND_EVT_VOLUME, volume << 8);
                        soundSend(line->handle, SOUND_EVT_PITCH, *(u32 *) &linePitch);
                        if (cameraCount != 1) {
                            pan = AL_PAN_CENTER;
                        }
                        soundSend(line->handle, SOUND_EVT_PAN, pan);
                        soundSetPriority(line->handle, line->priority);
                    }
                } else if (line->handle != NULL) {
                    soundStop(line->handle);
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

/* @draft 0x800092A8 us lineNearest
   WHAT IT DOES: finds the place of a piece of line nearest to a point
   HOW: the point's foot on the line, or the end beyond which it lies
   WAITS: no
   entry: the point, the piece's two ends; exit: the place, and the distance to it */
s32 lineNearest(f32 x, f32 y, f32 z, Vec3f *segment, f32 *nearX, f32 *nearY, f32 *nearZ) {
    f32 fromX;
    f32 fromY;
    f32 fromZ;
    f32 x1;
    f32 y1;
    f32 z1;
    f32 x2;
    f32 y2;
    f32 z2;
    f32 t;
    f32 distance;
    f32 dx;
    f32 dy;
    f32 dz;

    x1 = segment[0].x;
    y1 = segment[0].y;
    z1 = segment[0].z;
    x2 = segment[1].x;
    y2 = segment[1].y;
    z2 = segment[1].z;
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
        fromX = x1 - x;
        fromY = y1 - y;
        fromZ = z1 - z;
        distance = sqrtf(fromX * fromX + fromY * fromY + fromZ * fromZ);
    } else if (t > 1.0f) {
        *nearX = x2;
        *nearY = y2;
        *nearZ = z2;
        fromX = x2 - x;
        fromY = y2 - y;
        fromZ = z2 - z;
        distance = sqrtf(fromX * fromX + fromY * fromY + fromZ * fromZ);
    } else {
        *nearX = t * dx + x1;
        *nearY = t * dy + y1;
        *nearZ = t * dz + z1;
        fromX = *nearX - x;
        fromY = *nearY - y;
        fromZ = *nearZ - z;
        distance = sqrtf(fromX * fromX + fromY * fromY + fromZ * fromZ);
    }
    return distance;
}

/* @implements 0x80009558 us soundPointPlay
   WHAT IT DOES: places a sound of the table in the world
   HOW: a point with the row's volumes, range, pitch and priority
   WAITS: no
   entry: the sound, the place, the point's flags, the owner's pointer or NULL; exit: the pointer is set */
void soundPointPlay(u16 id, f32 x, f32 y, f32 z, u8 flags, SoundPoint **owner) {
    soundPointAdd(gSoundDefs[id].soundId, x, y, z, flags, gSoundDefs[id].minVolume, gSoundDefs[id].volume,
                  gSoundDefs[id].range, FALSE, gSoundDefs[id].pitch, gSoundDefs[id].priority, owner);
}

/* @implements 0x800095E8 us soundPointPlayWide
   WHAT IT DOES: places a sound of the bank in the world, heard everywhere
   HOW: a range of 15000 and never quieter than 100
   WAITS: no
   entry: the bank's sound, the place, flags, volume, pitch in percent, the owner's pointer; exit: the pointer is set */
void soundPointPlayWide(u16 soundId, f32 x, f32 y, f32 z, u8 flags, u8 volume, f32 pitch, SoundPoint **owner) {
    soundPointAdd(soundId, x, y, z, flags, 100, volume, 15000, FALSE, pitch, 63, owner);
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
   HOW: looks for it among all, also those past the count
   WAITS: no
   entry: the point; exit: nothing */
void soundPointStop(SoundPoint *point) {
    s32 i;

    for (i = 0; i != POINTS; i++) {
        if (point == gSoundPoints[i]) {
            soundPointRemove(i);
            break;
        }
    }
}

/* @implements 0x8000974C us soundPointAdd
   WHAT IT DOES: takes a point and fills it
   HOW: the last free one; when all 40 are in use the sound is lost
   WAITS: no
   entry: the point's fields, the owner's pointer or NULL; exit: the pointer is set */
void soundPointAdd(u16 soundId, f32 x, f32 y, f32 z, u8 flags, u8 minVolume, u8 volume, u16 range, u8 squared,
                   u8 pitch, u8 priority, SoundPoint **owner) {
    SoundPoint *point;

    if (owner != NULL) {
        objectLogAdd(soundId | MARK_NEW);
    }
    if (gSoundPointCount == POINTS) {
        if (owner != NULL) {
            *owner = NULL;
        }
        objectLogAdd(MARK_FULL);
        return;
    }
    point = gSoundPointsUnused[gSoundPointsFree--];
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
    point->priority = priority;
    point->played = FALSE;
    point->owner = owner;
    gSoundPoints[gSoundPointCount] = point;
    gSoundPointCount++;
    if (owner != NULL) {
        *owner = point;
    }
}

/* @draft 0x800098A4 us audioLineAdd
   WHAT IT DOES: sets one point of an audio line
   HOW: the first point brings the line's sound along
   WAITS: no
   entry: kind, sound, place, minimum, volume, pitch, priority, range, fall-off, line, point; exit: nothing */
void audioLineAdd(u8 type, u16 soundId, f32 x, f32 y, f32 z, u8 minVolume, u8 volume, u8 pitch, u8 priority,
                  u16 range, u8 squared, u8 line, u8 point) {
    AudioLine *audioLine;

    if (line < LINES && point < LINE_POINTS) {
        audioLine = &gSoundLines[line];
        audioLine->points[point].x = x;
        audioLine->points[point].y = y;
        audioLine->points[point].z = z;
        if (point == 0) {
            audioLine->type = type;
            audioLine->soundId = soundId;
            audioLine->range = range;
            audioLine->squared = squared;
            audioLine->volume = volume;
            audioLine->minVolume = minVolume;
            audioLine->pitch = pitch;
            audioLine->priority = priority;
        }
        if (audioLine->last < point) {
            audioLine->last = point;
        }
    }
}

/* @draft 0x80009968 us reverbLineAdd
   WHAT IT DOES: sets one point of a reverb line
   HOW: the first point brings the reverb along
   WAITS: no
   entry: the place, the reverb, line, point; exit: nothing */
void reverbLineAdd(f32 x, f32 y, f32 z, u8 reverb, u8 line, u8 point) {
    ReverbLine *reverbLine;

    if (line < LINES && point < REVERB_POINTS) {
        reverbLine = &gReverbLines[line];
        reverbLine->points[point].x = x;
        reverbLine->points[point].y = y;
        reverbLine->points[point].z = z;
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
    point = &whichLine->points[0].x;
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
    point = &whichLine->points[0].x;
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
    Vec3f *segment;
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
    f32 heights[10];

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
                segment++;
            }
        }
    }
    if (state != NULL) {
        soundSend(state, SOUND_EVT_FXMIX, best);
    }
}

/* @draft 0x80009D6C us reverbLineLevel
   WHAT IT DOES: gives a reverb line's strength at a place on it
   HOW: full from 300 of its nearer end on, less towards the end; the line's length is worked out once
   WAITS: no
   entry: the line, a place on it; exit: the reverb.
   The original's fault: a place on none of its pieces lets the search run past the points. */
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
    Vec3f *point;
    u8 found;

    if (line->length == 0.0f) {
        point = line->points;
        for (count = 0.0f; count < line->last; count += 1.0f) {
            dx = point[1].x - point[0].x;
            dy = point[1].y - point[0].y;
            dz = point[1].z - point[0].z;
            line->length += sqrtf(dx * dx + dy * dy + dz * dz);
            point++;
        }
    }
    point = line->points;
    along = 0.0f;
    found = FALSE;
    do {
        x1 = point[0].x;
        y1 = point[0].y;
        z1 = point[0].z;
        x2 = point[1].x;
        y2 = point[1].y;
        z2 = point[1].z;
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
            onLine = dy * t + y1;
            offset = (y <= onLine) ? onLine - y : -(onLine - y);
            if (offset < 2.0f) {
                onLine = dz * t + z1;
                offset = (z <= onLine) ? onLine - z : -(onLine - z);
                if (offset < 2.0f) {
                    found = TRUE;
                    along += t * length;
                } else {
                    along += length;
                }
            } else {
                along += length;
            }
        } else {
            along += length;
        }
        point++;
    } while (!found);
    if (line->length / 2 < along) {
        along = line->length - along;
    }
    if (along < 300.0f) {
        return line->reverb * along / 300.0f;
    }
    return line->reverb;
}

/* @draft 0x8000A184 us audioLinesDraw
   WHAT IT DOES: draws all lines, sounds yellow and reverbs purple (unreached)
   HOW: a flat strip for each piece
   WAITS: no
   entry: the display list, the vertices, the triangles; exit: all three moved on */
void audioLinesDraw(Gfx **dList, Vertex **vtx, Triangle **tri) {
    s32 i;
    s32 j;
    Vec3f *segment;

    for (i = 0; i < LINES; i++) {
        if (gSoundLines[i].soundId != 0) {
            segment = gSoundLines[i].points;
            for (j = 0; j < gSoundLines[i].last; j++) {
                lineDraw(dList, vtx, tri, segment, 255, 255, 0);
                segment++;
            }
        }
    }
    for (i = 0; i < LINES; i++) {
        if (gReverbLines[i].reverb != 0) {
            segment = gReverbLines[i].points;
            for (j = 0; j < gReverbLines[i].last; j++) {
                lineDraw(dList, vtx, tri, segment, 255, 0, 255);
                segment++;
            }
        }
    }
}

/* @implements 0x8000A2E8 us soundPointRemove
   WHAT IT DOES: stops and removes a point by its index
   HOW: the last point takes its place
   WAITS: no
   entry: the index; exit: the owner's pointer is cleared */
void soundPointRemove(s32 index) {
    if (gSoundPointCount != 0) {
        if (gSoundPoints[index]->handle != NULL) {
            soundStop(gSoundPoints[index]->handle);
        }
        if (gSoundPoints[index]->owner != NULL) {
            *gSoundPoints[index]->owner = NULL;
            objectLogAdd(gSoundPoints[index]->soundId | MARK_FREE);
        }
        gSoundPointsFree++;
        gSoundPointsUnused[gSoundPointsFree] = gSoundPoints[index];
        gSoundPoints[index] = gSoundPoints[gSoundPointCount - 1];
        gSoundPointCount--;
    }
}

/* @implements 0x8000A414 us lineDraw
   WHAT IT DOES: draws one piece of a line as a strip 10 high
   HOW: its first end in the colour, its second white
   WAITS: no
   entry: the lists, the piece's two ends, the colour; exit: the lists moved on */
void lineDraw(Gfx **dList, Vertex **vtx, Triangle **tri, Vec3f *segment, u8 r, u8 g, u8 b) {
    Gfx *gfx;
    Vertex *v;
    Triangle *t;
    s16 x1;
    s16 y1;
    s16 z1;
    s16 x2;
    s16 y2;
    s16 z2;

    x1 = segment[0].x;
    y1 = segment[0].y;
    z1 = segment[0].z;
    x2 = segment[1].x;
    y2 = segment[1].y;
    z2 = segment[1].z;
    gfx = *dList;
    v = *vtx;
    t = *tri;
    textureSet(&gfx, NULL, 0);
    gDma1p(gfx++, G_VERTICES, OS_K0_TO_PHYSICAL(v), 80, (OS_K0_TO_PHYSICAL(v) & 6) | ((4 - 1) << 3));
    gDma1p(gfx++, G_DMATRI, OS_K0_TO_PHYSICAL(t), 2 * sizeof(Triangle), (2 - 1) << 4);
    v[0].x = x1;
    v[0].y = y1 + 5;
    v[0].z = z1;
    v[0].r = r;
    v[0].g = g;
    v[0].b = b;
    v[0].a = 255;
    v[1].x = x1;
    v[1].y = y1 - 5;
    v[1].z = z1;
    v[1].r = r;
    v[1].g = g;
    v[1].b = b;
    v[1].a = 255;
    v[2].x = x2;
    v[2].y = y2 + 5;
    v[2].z = z2;
    v[2].r = 255;
    v[2].g = 255;
    v[2].b = 255;
    v[2].a = 255;
    v[3].x = x2;
    v[3].y = y2 - 5;
    v[3].z = z2;
    v[3].r = 255;
    v[3].g = 255;
    v[3].b = 255;
    v[3].a = 255;
    v += 4;
    t[0].vi.s.flags = 64;
    t[0].vi.s.vi0 = 2;
    t[0].vi.s.vi1 = 1;
    t[0].vi.s.vi2 = 0;
    t[0].u0 = 992;
    t[0].v0 = 992;
    t[0].u1 = 992;
    t[0].v1 = 0;
    t[0].u2 = 1;
    t[0].v2 = 0;
    t[1].vi.s.flags = 64;
    t[1].vi.s.vi0 = 3;
    t[1].vi.s.vi1 = 2;
    t[1].vi.s.vi2 = 1;
    t[1].u0 = 1;
    t[1].v0 = 992;
    t[1].u1 = 992;
    t[1].v1 = 992;
    t[1].u2 = 1;
    t[1].v2 = 0;
    t += 2;
    *dList = gfx;
    *vtx = v;
    *tri = t;
}
