/* seqvoice.c: the sequence player's voices and channels: which voice plays which note, how loud
 * and where, and what a channel starts with. The library's own code, changed for a limit on the
 * voices that sound and a second volume on each channel.
 */
#include "game.h"
#include "audio.h"

#define PERCUSSION_CHANNEL 9
#define DEFAULT_BEND_RANGE 200

void seqResetChannel(ALCSPlayer *seqp, s32 chan);
void seqSetInstrument(ALCSPlayer *seqp, ALInstrument *inst, s32 chan);

/* @implements 0x8000A710 us seqEmpty
   WHAT IT DOES: nothing (unreached)
   HOW: an empty function
   WAITS: no
   entry: two arguments; exit: nothing */
void seqEmpty(s32 a, s32 b) {
}

/* @implements 0x8000A71C us seqMapVoice
   WHAT IT DOES: takes a voice for a note
   HOW: from the free ones to the end of the used ones, unless more than the limit sound
   WAITS: no
   entry: the player, key, velocity, channel; exit: the voice's state or NULL */
ALVoiceState *seqMapVoice(ALCSPlayer *seqp, u8 key, u8 vel, u8 chan) {
    ALVoiceState *vs;

    vs = seqp->vFreeList;
    if (seqp->voiceLimit < seqp->voiceCount) {
        return NULL;
    }
    if (vs != NULL) {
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
        seqp->voiceCount++;
    }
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
            seqp->voiceCount--;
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
ALSound *seqLookupSound(ALCSPlayer *seqp, u8 key, u8 vel, u8 chan) {
    ALInstrument *inst;
    s32 l;
    s32 r;
    s32 i;
    ALKeyMap *keyMap;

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
   HOW: tremolo, velocity and envelope, times the sound's, the player's and the channel's volume
   WAITS: no
   entry: the voice's state, the player; exit: 0 to 32767 */
s16 seqVoiceVolume(ALVoiceState *vs, ALCSPlayer *seqp) {
    u32 t1;
    u32 t2;

    t1 = (vs->tremelo * vs->velocity * vs->envGain) >> 6;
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
    ALEventListItem *nextItem;
    ALVoiceState *vs;

    vs = (ALVoiceState *) voice->clientPrivate;
    if (vs->envPhase == AL_PHASE_ATTACK) {
        node = seqp->evtq.allocList.next;
        while (node != NULL) {
            next = node->next;
            item = (ALEventListItem *) node;
            nextItem = (ALEventListItem *) next;
            if (item->evt.type == AL_SEQP_ENV_EVT) {
                if (item->evt.msg.vol.voice == voice) {
                    if (nextItem != NULL) {
                        nextItem->delta += item->delta;
                    }
                    alUnlink(node);
                    alLink(node, &seqp->evtq.freeList);
                }
            }
            node = next;
        }
    }
    vs->velocity = 0;
    vs->envPhase = AL_PHASE_RELEASE;
    vs->envGain = 0;
    vs->envEndTime = seqp->curTime + deltaTime;
    alSynSetPriority(seqp->drvr, voice, 0);
    alSynSetVol(seqp->drvr, voice, 0, deltaTime);
    evt.type = AL_NOTE_END_EVT;
    evt.msg.note.voice = voice;
    alEvtqPostEvent(&seqp->evtq, &evt, deltaTime);
}

/* @implements 0x8000AC34 us seqVoiceNeedsNoteKill
   WHAT IT DOES: says whether a voice must be ended earlier than its note's end event
   HOW: takes that event out when it comes after the time
   WAITS: no
   entry: the player, the voice, the time; exit: 0 when an earlier event waits already */
char seqVoiceNeedsNoteKill(ALCSPlayer *seqp, ALVoice *voice, ALMicroTime killTime) {
    ALLink *node;
    ALLink *next;
    ALEventListItem *item;
    ALEventListItem *nextItem;
    char needsNoteKill;
    ALMicroTime itemTime;

    itemTime = 0;
    needsNoteKill = TRUE;
    node = seqp->evtq.allocList.next;
    while (node != NULL) {
        next = node->next;
        item = (ALEventListItem *) node;
        nextItem = (ALEventListItem *) next;
        itemTime += item->delta;
        if (item->evt.type == AL_NOTE_END_EVT) {
            if (item->evt.msg.note.voice == voice) {
                if (itemTime > killTime) {
                    if (nextItem != NULL) {
                        nextItem->delta += item->delta;
                    }
                    alUnlink(node);
                    alLink(node, &seqp->evtq.freeList);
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
   HOW: the percussion goes to channel 10
   WAITS: no
   entry: the player, the bank; exit: nothing.
   The original's fault: for the percussion it resets the channel after the last. */
void seqInitFromBank(ALCSPlayer *seqp, ALBank *bank) {
    s32 i;
    ALInstrument *inst;

    inst = NULL;
    for (i = 0; inst == NULL; i++) {
        inst = bank->instArray[i];
    }
    for (i = 0; i < seqp->maxChannels; i++) {
        seqResetChannel(seqp, i);
        seqSetInstrument(seqp, inst, i);
    }
    if (bank->percussion != NULL) {
        seqResetChannel(seqp, i);
        seqSetInstrument(seqp, bank->percussion, PERCUSSION_CHANNEL);
    }
}

/* @implements 0x8000AD98 us seqSetInstrument
   WHAT IT DOES: gives a channel an instrument
   HOW: with its pan, volume, priority and bend range
   WAITS: no
   entry: the player, the instrument, the channel; exit: nothing */
void seqSetInstrument(ALCSPlayer *seqp, ALInstrument *inst, s32 chan) {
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

/* @implements 0x8000AEFC us seqStopOscillators
   WHAT IT DOES: ends a voice's tremolo and vibrato
   HOW: takes their events out and tells the oscillator's owner
   WAITS: no
   entry: the player, the voice's state; exit: nothing */
void seqStopOscillators(ALCSPlayer *seqp, ALVoiceState *vs) {
    ALLink *node;
    ALLink *next;
    ALEventListItem *item;
    ALEventListItem *nextItem;
    s16 type;

    node = seqp->evtq.allocList.next;
    while (node != NULL) {
        next = node->next;
        item = (ALEventListItem *) node;
        nextItem = (ALEventListItem *) next;
        type = item->evt.type;
        if (type == AL_TREM_OSC_EVT || type == AL_VIB_OSC_EVT) {
            if (item->evt.msg.osc.vs == vs) {
                (*seqp->stopOsc)(item->evt.msg.osc.oscState);
                alUnlink(node);
                if (nextItem != NULL) {
                    nextItem->delta += item->delta;
                }
                alLink(node, &seqp->evtq.freeList);
                if (type == AL_TREM_OSC_EVT) {
                    vs->flags = vs->flags & 0xFE;
                } else {
                    vs->flags = vs->flags & 0xFD;
                }
                if (vs->flags == 0) {
                    return;
                }
            }
        }
        node = next;
    }
}

/* @implements 0x8000B010 us seqPlayerSetVoiceLimit
   WHAT IT DOES: sets how many voices a sequence player may use
   HOW: seqMapVoice looks at it
   WAITS: no
   entry: the player, voices; exit: nothing */
void seqPlayerSetVoiceLimit(ALCSPlayer *seqp, u8 voices) {
    seqp->voiceLimit = voices;
}
