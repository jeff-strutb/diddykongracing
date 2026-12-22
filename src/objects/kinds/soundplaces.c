/* soundplaces.c: the map's points and lines that sound or echo. Each hands its entry to the audio
 * code once and goes.
 */
#include "kinds.h"

s32 soundIsLooped(u16 soundId);
void soundPointAdd(u16 soundId, f32 x, f32 y, f32 z, u8 kind, u8 minVolume, u8 volume, u16 range, u8 squared,
                   u8 pitch, u8 priority, void **handle);
void audioLineAdd(u8 type, u16 soundId, f32 x, f32 y, f32 z, u8 minVolume, u8 volume, u8 pitch, u8 priority, u16 range,
                  u8 squared, u8 lineIndex, u8 pointIndex);
void reverbLineAdd(f32 x, f32 y, f32 z, u8 amount, u8 line, u8 corner);
void objectFree(Object *obj);

/* @implements 0x8003FD68 us pointSoundInit
   WHAT IT DOES: starts a sound that stays at a place
   HOW: one that never ends is played as kind 9, else as 10
   WAITS: no
   entry: the object, its entry; exit: the sound */
void pointSoundInit(Object *obj, PointSoundEntry *entry) {
    PointSound *sound;

    sound = obj->data.any;
    sound->soundId = entry->soundId;
    sound->range = entry->range;
    sound->squared = entry->squared;
    sound->pitch = entry->pitch;
    sound->volume = entry->volume;
    sound->minVolume = entry->minVolume;
    sound->priority = entry->priority;
    sound->handle = NULL;
    if (soundIsLooped(sound->soundId)) {
        soundPointAdd(sound->soundId, entry->common.x, entry->common.y, entry->common.z, 9, sound->minVolume, sound->volume,
                      sound->range, sound->squared, sound->pitch, sound->priority, &sound->handle);
    } else {
        soundPointAdd(sound->soundId, entry->common.x, entry->common.y, entry->common.z, 10, sound->minVolume,
                      sound->volume, sound->range, sound->squared, sound->pitch, sound->priority, &sound->handle);
    }
    objectFree(obj);
}

/* @implements 0x8003FEF4 us lineSoundInit
   WHAT IT DOES: adds a corner to a line that sounds along its length
   HOW: the entry has the line's number and the corner's
   WAITS: no
   entry: the object, its entry; exit: the line */
void lineSoundInit(Object *obj, LineSoundEntry *entry) {
    LineSound *sound;

    sound = obj->data.any;
    sound->type = entry->type;
    sound->soundId = entry->soundId;
    sound->lineIndex = entry->lineIndex;
    sound->pointIndex = entry->pointIndex;
    sound->unread = 0;
    sound->hearingRange = entry->hearingRange;
    sound->squared = entry->squared;
    sound->pitch = entry->pitch;
    sound->volume = entry->volume;
    sound->minVolume = entry->minVolume;
    sound->priority = entry->priority;
    audioLineAdd(sound->type, sound->soundId, entry->common.x, entry->common.y, entry->common.z, sound->minVolume,
                  sound->volume, sound->pitch, sound->priority, sound->hearingRange, sound->squared, sound->lineIndex, sound->pointIndex);
    objectFree(obj);
}

/* @implements 0x8004001C us reverbInit
   WHAT IT DOES: adds a corner to a line that echoes
   HOW: the entry has the line's number and the corner's
   WAITS: no
   entry: the object, its entry; exit: the line */
void reverbInit(Object *obj, ReverbEntry *entry) {
    ReverbCorner *reverb;

    reverb = obj->data.any;
    reverb->amount = entry->amount;
    reverb->line = entry->line;
    reverb->corner = entry->corner;
    reverbLineAdd(entry->common.x, entry->common.y, entry->common.z, reverb->amount, reverb->line, reverb->corner);
    objectFree(obj);
}
