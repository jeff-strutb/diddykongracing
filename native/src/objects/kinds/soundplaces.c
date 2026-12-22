/* soundplaces.c: the map's points and lines that sound or echo. Each hands its entry to the audio
 * code once and goes.
 */
#include "kinds.h"

/* @implements 0x8003FD68 us pointSoundInit
   WHAT IT DOES: starts a sound that stays at a place
   HOW: one that never ends is played as kind 9, else as 10. The sound has no owner: the object goes
   at once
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
    if (soundIsLooped(sound->soundId)) {
        soundPointAdd(sound->soundId, entry->common.x, entry->common.y, entry->common.z, 9, sound->minVolume, sound->volume,
                      sound->range, sound->squared, sound->pitch, sound->priority, NULL);
    } else {
        soundPointAdd(sound->soundId, entry->common.x, entry->common.y, entry->common.z, 10, sound->minVolume,
                      sound->volume, sound->range, sound->squared, sound->pitch, sound->priority, NULL);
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
    sound->hearingRange = entry->hearingRange;
    sound->squared = entry->squared;
    sound->pitch = entry->pitch;
    sound->volume = entry->volume;
    sound->minVolume = entry->minVolume;
    sound->priority = entry->priority;
    audioLineAdd(sound->type, sound->soundId, entry->common.x, entry->common.y, entry->common.z, sound->minVolume,
                  sound->volume, sound->pitch, sound->priority, sound->hearingRange, sound->squared,
                  sound->lineIndex, sound->pointIndex);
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
