/* seqvoice.c: the sequence player's voices and channels: which voice plays which note, how loud
 * and where, and what a channel starts with. The library's own code, changed for a second volume on
 * each channel. The library could make a voice tremble; the game never gave it anything to do that
 * with, and it is gone. So is the console's limit on the voices that sound: it left notes out.
 */
#include <stdio.h>
#include <stdlib.h>
#include "game.h"
#include "alibrary.h"

#define DEFAULT_BEND_RANGE 200
#define VOICES 32               /* made at a time */

/* more voices for a player: every note gets one, however many sound */
static void voicesMake(ALCSPlayer *seqp) {
    ALVoiceState *voices;
    s32 i;

    voices = calloc(VOICES, sizeof(ALVoiceState));
    if (voices == NULL) {
        fprintf(stderr, "dkr: no memory for the music's voices\n");
        abort();
    }
    for (i = 0; i < VOICES; i++) {
        voices[i].next = seqp->vFreeList;
        seqp->vFreeList = &voices[i];
    }
}

/* @implements 0x8000A71C us seqMapVoice
   WHAT IT DOES: takes a voice for a note
   HOW: from the free ones to the end of the used ones; when none is free more are made
   WAITS: no
   entry: the player, key, velocity, channel; exit: the voice's state */
ALVoiceState *seqMapVoice(ALCSPlayer *seqp, u8 key, u8 vel, u8 chan) {
    ALVoiceState *vs;

    if (seqp->vFreeList == NULL) {
        voicesMake(seqp);
    }
    vs = seqp->vFreeList;
    seqp->vFreeList = vs->next;
    vs->next = NULL;
    if (seqp->vAllocHead == NULL) {
        seqp->vAllocHead = vs;
    } else {
        seqp->vAllocTail->next = vs;
    }
    seqp->vAllocTail = vs;
    vs->channel = chan;
    vs->key = key;
    vs->velocity = vel;
    vs->voice.clientPrivate = vs;
    return vs;
}

/* @implements 0x8000A7C4 us seqUnmapVoice
   WHAT IT DOES: gives a voice back
   HOW: finds its state among the used ones
   WAITS: no
   entry: the player, the voice; exit: nothing */
void seqUnmapVoice(ALCSPlayer *seqp, ALVoice *voice) {
    ALVoiceState *prev;
    ALVoiceState *vs;

    prev = NULL;
    for (vs = seqp->vAllocHead; vs != NULL; vs = vs->next) {
        if (&vs->voice == voice) {
            if (prev != NULL) {
                prev->next = vs->next;
            } else {
                seqp->vAllocHead = vs->next;
            }
            if (vs == seqp->vAllocTail) {
                seqp->vAllocTail = prev;
            }
            vs->next = seqp->vFreeList;
            seqp->vFreeList = vs;
            return;
        }
        prev = vs;
    }
}

/* @implements 0x8000A84C us seqLookupVoice
   WHAT IT DOES: finds the voice that plays a note
   HOW: one that is not being released
   WAITS: no
   entry: the player, key, channel; exit: the voice's state or NULL */
ALVoiceState *seqLookupVoice(ALCSPlayer *seqp, u8 key, u8 chan) {
    ALVoiceState *vs;

    for (vs = seqp->vAllocHead; vs != NULL; vs = vs->next) {
        if (vs->key == key && vs->channel == chan && vs->phase != AL_PHASE_RELEASE && vs->phase != AL_PHASE_SUSTREL) {
            return vs;
        }
    }
    return NULL;
}

/* @implements 0x8000A8D0 us seqLookupSound
   WHAT IT DOES: finds the sound of a channel's instrument for a key and velocity
   HOW: halves the key maps, which are in order
   WAITS: no
   entry: the player, key, velocity, channel; exit: the sound or NULL */
const ALSound *seqLookupSound(ALCSPlayer *seqp, u8 key, u8 vel, u8 chan) {
    const ALInstrument *inst;
    s32 l;
    s32 r;
    s32 i;
    const ALKeyMap *keyMap;

    inst = seqp->chanState[chan].instrument;
    l = 1;
    r = inst->soundCount;
    while (r >= l) {
        i = (l + r) / 2;
        keyMap = inst->soundArray[i - 1]->keyMap;
        if (key >= keyMap->keyMin && key <= keyMap->keyMax && vel >= keyMap->velocityMin && vel <= keyMap->velocityMax) {
            return inst->soundArray[i - 1];
        } else if (key < keyMap->keyMin || (vel < keyMap->velocityMin && key <= keyMap->keyMax)) {
            r = i - 1;
        } else {
            l = i + 1;
        }
    }
    return NULL;
}

/* @implements 0x8000A9F8 us seqVoiceVolume
   WHAT IT DOES: gives a voice's volume
   HOW: velocity and envelope, times the sound's, the player's and the channel's volume
   WAITS: no
   entry: the voice's state, the player; exit: 0 to 32767 */
s16 seqVoiceVolume(ALVoiceState *vs, ALCSPlayer *seqp) {
    u32 t1;
    u32 t2;

    t1 = (AL_VOL_FULL * vs->velocity * vs->envGain) >> 6;
    t2 = (seqp->chanState[vs->channel].vol * vs->sound->sampleVolume * seqp->vol) >> 14;
    t1 *= t2;
    t1 >>= 15;
    return (s16) t1;
}

/* @implements 0x8000AA88 us seqVoiceDelta
   WHAT IT DOES: gives the time left in a voice's piece of envelope
   HOW: a millisecond when it is over
   WAITS: no
   entry: the voice's state, the time; exit: microseconds */
ALMicroTime seqVoiceDelta(ALVoiceState *vs, ALMicroTime t) {
    s32 delta;

    delta = vs->envEndTime - t;
    if (delta >= 0) {
        return delta;
    }
    return AL_GAIN_CHANGE_TIME;
}

/* @implements 0x8000AAAC us seqVoicePan
   WHAT IT DOES: gives a voice's place between left and right
   HOW: the channel's and the sound's, kept inside 0 to 127
   WAITS: no
   entry: the voice's state, the player; exit: the pan */
ALPan seqVoicePan(ALVoiceState *vs, ALCSPlayer *seqp) {
    s32 pan;

    pan = seqp->chanState[vs->channel].pan + vs->sound->samplePan - AL_PAN_CENTER;
    pan = (pan > 0) ? pan : 0;
    pan = (pan < 127) ? pan : 127;
    return (ALPan) pan;
}

/* @implements 0x8000AB00 us seqReleaseVoice
   WHAT IT DOES: lets a voice fade out
   HOW: takes its envelope events out if it was still in the attack, then posts the note's end
   WAITS: no
   entry: the player, the voice, the time to fade; exit: nothing */
void seqReleaseVoice(ALCSPlayer *seqp, ALVoice *voice, ALMicroTime deltaTime) {
    ALEvent evt;
    ALLink *node;
    ALLink *next;
    ALEventListItem *item;
    ALVoiceState *vs;

    vs = (ALVoiceState *) voice->clientPrivate;
    if (vs->envPhase == AL_PHASE_ATTACK) {
        node = seqp->evtq.allocList.next;
        while (node != NULL) {
            next = node->next;
            item = (ALEventListItem *) node;
            if (item->evt.type == AL_SEQP_ENV_EVT && item->evt.msg.vol.voice == voice) {
                alEvtqRemove(&seqp->evtq, item);
            }
            node = next;
        }
    }
    vs->velocity = 0;
    vs->envPhase = AL_PHASE_RELEASE;
    vs->envGain = 0;
    vs->envEndTime = seqp->curTime + deltaTime;
    alSynSetVol(voice, 0, deltaTime);
    evt.type = AL_NOTE_END_EVT;
    evt.msg.note.voice = voice;
    alEvtqPostEvent(&seqp->evtq, &evt, deltaTime);
}

/* @implements 0x8000AC34 us seqVoiceNeedsNoteKill
   WHAT IT DOES: says whether a voice must be ended earlier than its note's end event
   HOW: takes that event out when it comes after the time
   WAITS: no
   entry: the player, the voice, the time; exit: 0 when an earlier event waits already */
s32 seqVoiceNeedsNoteKill(ALCSPlayer *seqp, ALVoice *voice, ALMicroTime killTime) {
    ALLink *node;
    ALLink *next;
    ALEventListItem *item;
    s32 needsNoteKill;
    ALMicroTime itemTime;

    itemTime = 0;
    needsNoteKill = TRUE;
    node = seqp->evtq.allocList.next;
    while (node != NULL) {
        next = node->next;
        item = (ALEventListItem *) node;
        itemTime += item->delta;
        if (item->evt.type == AL_NOTE_END_EVT) {
            if (item->evt.msg.note.voice == voice) {
                if (itemTime > killTime) {
                    alEvtqRemove(&seqp->evtq, item);
                } else {
                    needsNoteKill = FALSE;
                }
                break;
            }
        }
        node = next;
    }
    return needsNoteKill;
}

/* @implements 0x8000ACE0 us seqInitFromBank
   WHAT IT DOES: gives every channel the bank's first instrument
   HOW: channel by channel
   WAITS: no
   entry: the player, the bank; exit: nothing */
void seqInitFromBank(ALCSPlayer *seqp, const ALBank *bank) {
    s32 i;

    for (i = 0; i < seqp->maxChannels; i++) {
        seqResetChannel(seqp, i);
        seqSetInstrument(seqp, bank->instArray[0], i);
    }
}

/* @implements 0x8000AD98 us seqSetInstrument
   WHAT IT DOES: gives a channel an instrument
   HOW: with its pan, volume, priority and bend range
   WAITS: no
   entry: the player, the instrument, the channel; exit: nothing */
void seqSetInstrument(ALCSPlayer *seqp, const ALInstrument *inst, s32 chan) {
    seqp->chanState[chan].instrument = inst;
    seqp->chanState[chan].pan = inst->pan;
    seqp->chanState[chan].vol = inst->volume;
    seqp->chanState[chan].priority = inst->priority;
    seqp->chanState[chan].bendRange = inst->bendRange;
}

/* @implements 0x8000ADF4 us seqResetChannel
   WHAT IT DOES: puts a channel to what every tune starts with
   HOW: field by field
   WAITS: no
   entry: the player, the channel; exit: nothing */
void seqResetChannel(ALCSPlayer *seqp, s32 chan) {
    seqp->chanState[chan].fxId = 0;
    seqp->chanState[chan].fxmix = 0;
    seqp->chanState[chan].pan = AL_PAN_CENTER;
    seqp->chanState[chan].vol = AL_VOL_FULL;
    seqp->chanState[chan].fade = AL_VOL_FULL;
    seqp->chanState[chan].priority = AL_DEFAULT_PRIORITY;
    seqp->chanState[chan].sustain = 0;
    seqp->chanState[chan].bendRange = DEFAULT_BEND_RANGE;
    seqp->chanState[chan].pitchBend = 1.0f;
}

/* @implements 0x8000AE90 us seqInitChannels
   WHAT IT DOES: puts all channels to what every tune starts with
   HOW: without an instrument
   WAITS: no
   entry: the player; exit: nothing */
void seqInitChannels(ALCSPlayer *seqp) {
    s32 i;

    for (i = 0; i < seqp->maxChannels; i++) {
        seqp->chanState[i].instrument = NULL;
        seqResetChannel(seqp, i);
    }
}
