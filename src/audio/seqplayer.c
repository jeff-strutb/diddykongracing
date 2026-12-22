/* seqplayer.c: the compact sequence player, the library's with the game's changes: a channel can be
 * turned off, a channel has a fade on top of its volume, and the number of sounding voices has a
 * limit. The synthesizer calls seqpVoiceHandler whenever the player's next event is due.
 */
#include "alibrary.h"

#define KILL_TIME 50000                 /* microseconds a note gets to die in when the player stops */
#define TREMOLO_RUNS 1
#define VIBRATO_RUNS 2

void alEvtqFlushType(ALEventQueue *evtq, s16 type);                       /* flush a type */
s32 __alCSeqNextDelta(ALCSeq *seq, s32 *deltaTicks);                        /* next delta */
void alCSeqNextEvent(ALCSeq *seq, ALEvent *evt);                          /* next event */

ALVoiceState *seqMapVoice(ALCSPlayer *seqp, u8 key, u8 vel, u8 chan); /* take a voice state */
void seqUnmapVoice(ALCSPlayer *seqp, ALVoice *voice);                   /* give it back */
ALVoiceState *seqLookupVoice(ALCSPlayer *seqp, u8 key, u8 chan);         /* the sounding note */
ALSound *seqLookupSound(ALCSPlayer *seqp, u8 key, u8 vel, u8 chan);      /* the instrument's sound */
s16 seqVoiceVolume(ALVoiceState *vs, ALCSPlayer *seqp);                  /* volume */
ALMicroTime seqVoiceDelta(ALVoiceState *vs, ALMicroTime t);             /* time left in the envelope */
ALPan seqVoicePan(ALVoiceState *vs, ALCSPlayer *seqp);                /* pan */
void seqReleaseVoice(ALCSPlayer *seqp, ALVoice *voice, ALMicroTime delta); /* release */
s32 seqVoiceNeedsNoteKill(ALCSPlayer *seqp, ALVoice *voice, ALMicroTime killTime); /* sounds beyond that */
void seqInitFromBank(ALCSPlayer *seqp, ALBank *bank);                     /* channels from a bank */
void seqSetInstrument(ALCSPlayer *seqp, ALInstrument *inst, s32 chan);     /* channel's instrument */
void seqInitChannels(ALCSPlayer *seqp);                                   /* reset the channels */
void seqStopOscillators(ALCSPlayer *seqp, ALVoiceState *vs);                 /* stop the oscillators */

void bootStartVoice(ALSynth *drvr, ALVoice *voice, ALWaveTable *w, f32 pitch, s16 vol, ALPan pan, u8 fxmix,
                   ALMicroTime t);

ALMicroTime seqpVoiceHandler(void *node);
void seqpPostNextEvent(ALCSPlayer *seqp);
void seqpHandleNextEvent(ALCSPlayer *seqp);
void seqpHandleMidi(ALCSPlayer *seqp, ALEvent *event);
void seqpHandleMeta(ALCSPlayer *seqp, ALEvent *event);
void seqpRepostEvent(ALEventQueue *evtq, ALEventListItem *item);
void seqpSetTempo(ALCSPlayer *seqp, f32 tempo);

/* @implements 0x80062290 us seqpNew
   WHAT IT DOES: sets up a sequence player and hands it to the synthesizer
   HOW: channels, voice states and events come from the configuration's heap; its first event is the
   one that comes round every frame
   WAITS: no
   entry: the player, its configuration; exit: the player stopped, without sequence or bank */
void seqpNew(ALCSPlayer *seqp, ALSeqpConfig *c) {
    s32 i;
    ALEventListItem *items;
    ALVoiceState *vs;
    ALVoiceState *voices;
    ALHeap *hp = c->heap;

    seqp->bank = NULL;
    seqp->target = NULL;
    seqp->drvr = &alGlobals->drvr;
    seqp->chanMask = 0xFFFF;
    seqp->uspt = AL_DEFAULT_USPT;
    seqp->nextDelta = 0;
    seqp->state = AL_STOPPED;
    seqp->vol = 0x7FFF;
    seqp->frameTime = AL_USEC_PER_FRAME;
    seqp->curTime = 0;
    seqp->initOsc = c->initOsc;
    seqp->updateOsc = c->updateOsc;
    seqp->stopOsc = c->stopOsc;
    seqp->voiceCount = 0;
    seqp->voiceLimit = c->voiceLimit;
    seqp->nextEvent.type = AL_SEQP_API_EVT;
    seqp->maxChannels = c->maxChannels;
    seqp->chanState = alHeapAlloc(hp, c->maxChannels, sizeof(ALChanState));
    seqInitChannels(seqp);
    voices = alHeapAlloc(hp, c->maxVoices, sizeof(ALVoiceState));
    seqp->vFreeList = NULL;
    for (i = 0; i < c->maxVoices; i++) {
        vs = &voices[i];
        vs->next = seqp->vFreeList;
        seqp->vFreeList = vs;
    }
    seqp->vAllocHead = NULL;
    seqp->vAllocTail = NULL;
    items = alHeapAlloc(hp, c->maxEvents, sizeof(ALEventListItem));
    alEvtqNew(&seqp->evtq, items, c->maxEvents);
    seqp->node.next = NULL;
    seqp->node.handler = seqpVoiceHandler;
    seqp->node.clientData = seqp;
    alSynAddPlayer(&alGlobals->drvr, &seqp->node);
}

/* @implements 0x80062408 us seqpVoiceHandler
   WHAT IT DOES: the player's turn on the audio thread: does every event that is due
   HOW: takes events off the queue until one lies in the future
   WAITS: no
   entry: the player; exit: microseconds until it wants to be called again */
ALMicroTime seqpVoiceHandler(void *node) {
    ALCSPlayer *seqp = (ALCSPlayer *) node;
    ALEvent evt;
    ALVoice *voice;
    ALMicroTime delta;
    ALVoiceState *vs;
    void *oscState;
    f32 oscValue;
    u8 chan;

    do {
        switch (seqp->nextEvent.type) {
            case AL_SEQ_REF_EVT:
                seqpHandleNextEvent(seqp);
                break;

            case AL_SEQP_API_EVT:
                evt.type = AL_SEQP_API_EVT;
                alEvtqPostEvent(&seqp->evtq, &evt, seqp->frameTime);
                break;

            case AL_NOTE_END_EVT:
                voice = seqp->nextEvent.msg.note.voice;
                alSynStopVoice(seqp->drvr, voice);
                alSynFreeVoice(seqp->drvr, voice);
                vs = (ALVoiceState *) voice->clientPrivate;
                if (vs->flags) {
                    seqStopOscillators(seqp, vs);
                }
                seqUnmapVoice(seqp, voice);
                break;

            case AL_SEQP_ENV_EVT:
                voice = seqp->nextEvent.msg.vol.voice;
                vs = (ALVoiceState *) voice->clientPrivate;
                if (vs->envPhase == AL_PHASE_ATTACK) {
                    vs->envPhase = AL_PHASE_DECAY;
                }
                delta = seqp->nextEvent.msg.vol.delta;
                vs->envEndTime = seqp->curTime + delta;
                vs->envGain = seqp->nextEvent.msg.vol.vol;
                alSynSetVol(seqp->drvr, voice, seqVoiceVolume(vs, seqp), delta);
                break;

            case AL_TREM_OSC_EVT:
                vs = seqp->nextEvent.msg.osc.vs;
                oscState = seqp->nextEvent.msg.osc.oscState;
                delta = (*seqp->updateOsc)(oscState, &oscValue);
                vs->tremelo = (u8) oscValue;
                alSynSetVol(seqp->drvr, &vs->voice, seqVoiceVolume(vs, seqp), seqVoiceDelta(vs, seqp->curTime));
                evt.type = AL_TREM_OSC_EVT;
                evt.msg.osc.vs = vs;
                evt.msg.osc.oscState = oscState;
                alEvtqPostEvent(&seqp->evtq, &evt, delta);
                break;

            case AL_VIB_OSC_EVT:
                vs = seqp->nextEvent.msg.osc.vs;
                oscState = seqp->nextEvent.msg.osc.oscState;
                chan = OSC_CHAN(seqp->nextEvent);
                delta = (*seqp->updateOsc)(oscState, &oscValue);
                vs->vibrato = oscValue;
                alSynSetPitch(seqp->drvr, &vs->voice, vs->pitch * vs->vibrato * seqp->chanState[chan].pitchBend);
                evt.type = AL_VIB_OSC_EVT;
                evt.msg.osc.vs = vs;
                evt.msg.osc.oscState = oscState;
                OSC_CHAN(evt) = chan;
                alEvtqPostEvent(&seqp->evtq, &evt, delta);
                break;

            case AL_SEQP_MIDI_EVT:
            case AL_CSP_NOTEOFF_EVT:
                seqpHandleMidi(seqp, &seqp->nextEvent);
                break;

            case AL_SEQP_META_EVT:
                seqpHandleMeta(seqp, &seqp->nextEvent);
                break;

            case AL_SEQP_VOL_EVT:
                seqp->vol = seqp->nextEvent.msg.spvol.vol;
                for (vs = seqp->vAllocHead; vs != NULL; vs = vs->next) {
                    alSynSetVol(seqp->drvr, &vs->voice, seqVoiceVolume(vs, seqp), seqVoiceDelta(vs, seqp->curTime));
                }
                break;

            case AL_SEQP_PLAY_EVT:
                if (seqp->state != AL_PLAYING) {
                    seqp->state = AL_PLAYING;
                    seqpPostNextEvent(seqp);
                }
                break;

            case AL_SEQP_STOP_EVT:
                if (seqp->state == AL_STOPPING) {
                    seqp->chanMask = 0xFFFF;
                    for (chan = 0; chan < seqp->maxChannels; chan++) {
                        CHAN_VOLUMES(seqp, chan).fade = 127;
                        CHAN_VOLUMES(seqp, chan).vol = CHAN_VOLUMES(seqp, chan).tuneVol;
                    }
                    for (vs = seqp->vAllocHead; vs != NULL; vs = seqp->vAllocHead) {
                        voice = &vs->voice;
                        alSynStopVoice(seqp->drvr, voice);
                        alSynFreeVoice(seqp->drvr, voice);
                        if (vs->flags) {
                            seqStopOscillators(seqp, vs);
                        }
                        seqUnmapVoice(seqp, voice);
                    }
                    seqp->state = AL_STOPPED;
                }
                break;

            case AL_SEQP_STOPPING_EVT:
                if (seqp->state == AL_PLAYING) {
                    alEvtqFlushType(&seqp->evtq, AL_SEQ_REF_EVT);
                    alEvtqFlushType(&seqp->evtq, AL_CSP_NOTEOFF_EVT);
                    alEvtqFlushType(&seqp->evtq, AL_SEQP_MIDI_EVT);
                    for (vs = seqp->vAllocHead; vs != NULL; vs = vs->next) {
                        voice = &vs->voice;
                        if (seqVoiceNeedsNoteKill(seqp, voice, KILL_TIME)) {
                            seqReleaseVoice(seqp, voice, KILL_TIME);
                        }
                    }
                    seqp->state = AL_STOPPING;
                    evt.type = AL_SEQP_STOP_EVT;
                    alEvtqPostEvent(&seqp->evtq, &evt, AL_EVTQ_END);
                }
                break;

            case AL_SEQP_PRIORITY_EVT:
                chan = seqp->nextEvent.msg.sppriority.chan;
                seqp->chanState[chan].priority = seqp->nextEvent.msg.sppriority.priority;
                break;

            case AL_SEQP_SEQ_EVT:
                seqp->target = seqp->nextEvent.msg.spseq.seq;
                if (seqp->bank != NULL) {
                    seqInitFromBank(seqp, seqp->bank);
                }
                break;

            case AL_SEQP_BANK_EVT:
                seqp->bank = seqp->nextEvent.msg.spbank.bank;
                seqInitFromBank(seqp, seqp->bank);
                break;
        }
        seqp->nextDelta = alEvtqNextEvent(&seqp->evtq, &seqp->nextEvent);
    } while (seqp->nextDelta == 0);
    seqp->curTime += seqp->nextDelta;
    return seqp->nextDelta;
}

/* @implements 0x800629CC us seqpPostNextEvent
   WHAT IT DOES: queues the moment of the sequence's next event
   HOW: the ticks until it, times the microseconds of a tick
   WAITS: no
   entry: the player; exit: nothing queued when it does not play or the sequence is at its end */
void seqpPostNextEvent(ALCSPlayer *seqp) {
    ALEvent evt;
    s32 deltaTicks;

    if (seqp->state != AL_PLAYING || seqp->target == NULL) {
        return;
    }
    if (!__alCSeqNextDelta(seqp->target, &deltaTicks)) {
        return;
    }
    evt.type = AL_SEQ_REF_EVT;
    alEvtqPostEvent(&seqp->evtq, &evt, seqp->uspt * deltaTicks);
}

/* @implements 0x80062A3C us seqpHandleNextEvent
   WHAT IT DOES: reads the sequence's next event, does it and queues the one after
   HOW: notes and tempo go to their handlers; the end of the sequence stops the player after
   everything queued
   WAITS: no
   entry: the player; exit: the player */
void seqpHandleNextEvent(ALCSPlayer *seqp) {
    ALEvent evt;

    if (seqp->target == NULL) {
        return;
    }
    alCSeqNextEvent(seqp->target, &evt);
    switch (evt.type) {
        case AL_SEQ_MIDI_EVT:
            seqpHandleMidi(seqp, &evt);
            seqpPostNextEvent(seqp);
            break;

        case AL_TEMPO_EVT:
            seqpHandleMeta(seqp, &evt);
            seqpPostNextEvent(seqp);
            break;

        case AL_SEQ_END_EVT:
            seqp->state = AL_STOPPING;
            evt.type = AL_SEQP_STOP_EVT;
            alEvtqPostEvent(&seqp->evtq, &evt, AL_EVTQ_END);
            break;

        case AL_TRACK_END:
        case AL_CSP_LOOPSTART:
        case AL_CSP_LOOPEND:
            seqpPostNextEvent(seqp);
            break;
    }
}

/* @implements 0x80062B00 us seqpHandleMidi
   WHAT IT DOES: does one MIDI event: notes, pressure, controllers, instrument, pitch bend
   HOW: controllers 106 and 108 turn the channel their value names off and on; on a channel that is
   off only controllers, instruments and pitch bends are heeded. A note with a length queues its
   own end
   WAITS: no
   entry: the player, the event; exit: channel and voices changed */
void seqpHandleMidi(ALCSPlayer *seqp, ALEvent *event) {
    ALVoice *voice;
    ALVoiceState *vs;
    s32 status;
    u8 chan;
    u8 key;
    u8 vel;
    u8 byte1;
    u8 byte2;
    ALMIDIEvent *midi = &event->msg.midi;
    s16 vol;
    ALEvent evt;
    ALMicroTime deltaTime;
    s32 unused;                 /* the frame has a word here that no code uses */
    ALPan pan;
    ALVoiceState *off;          /* a voice of the channel turned off */

    status = midi->status & AL_MIDI_STATUS_MASK;
    chan = midi->status & AL_MIDI_CHANNEL_MASK;
    byte1 = key = midi->byte1;
    byte2 = vel = midi->byte2;

    if (status == AL_MIDI_CONTROL) {
        if (byte1 == AL_MIDI_CHANNEL_OFF_CTRL) {
            seqp->chanMask &= ~(1 << byte2);
            for (off = seqp->vAllocHead; off != NULL; off = off->next) {
                if (off->channel == byte2) {
                    seqReleaseVoice(seqp, &off->voice, off->sound->envelope->releaseTime);
                }
            }
            return;
        } else if (byte1 == AL_MIDI_CHANNEL_ON_CTRL) {
            seqp->chanMask |= 1 << byte2;
            return;
        }
    }
    if (!((1 << chan) & seqp->chanMask) && status != AL_MIDI_PROGRAM && status != AL_MIDI_CONTROL
        && status != AL_MIDI_PITCH_BEND) {
        return;
    }

    switch (status) {
        case AL_MIDI_NOTE_ON:
            if (vel != 0) {
                ALVoiceConfig config;
                ALSound *sound;
                s16 cents;
                f32 pitch;
                f32 oscValue;
                u8 fxmix;
                void *oscState;
                ALInstrument *inst;

                if (seqp->state != AL_PLAYING) {
                    break;
                }
                sound = seqLookupSound(seqp, key, vel, chan);
                if (sound == NULL) {
                    break;
                }
                config.priority = seqp->chanState[chan].priority;
                config.fxBus = 0;
                config.unityPitch = 0;
                vs = seqMapVoice(seqp, key, vel, chan);
                if (vs == NULL) {
                    break;
                }
                voice = &vs->voice;
                if (alSynAllocVoice(seqp->drvr, voice, &config)) {
                    synthSetVoiceBus(seqp->drvr, voice->pvoice, 0);
                }
                vs->sound = sound;
                vs->envPhase = AL_PHASE_ATTACK;
                if (seqp->chanState[chan].sustain > AL_SUSTAIN) {
                    vs->phase = AL_PHASE_SUSTAIN;
                } else {
                    vs->phase = AL_PHASE_NOTEON;
                }
                cents = (key - sound->keyMap->keyBase) * 100 + sound->keyMap->detune;
                vs->pitch = alCents2Ratio(cents);
                vs->envGain = sound->envelope->attackVolume;
                vs->envEndTime = seqp->curTime + sound->envelope->attackTime;
                vs->flags = 0;
                inst = seqp->chanState[chan].instrument;
                oscValue = AL_VOL_FULL;
                if (inst->tremType) {
                    if (seqp->initOsc) {
                        deltaTime = (*seqp->initOsc)(&oscState, &oscValue, inst->tremType, inst->tremRate,
                                                     inst->tremDepth, inst->tremDelay);
                        if (deltaTime) {
                            evt.type = AL_TREM_OSC_EVT;
                            evt.msg.osc.vs = vs;
                            evt.msg.osc.oscState = oscState;
                            alEvtqPostEvent(&seqp->evtq, &evt, deltaTime);
                            vs->flags |= TREMOLO_RUNS;
                        }
                    }
                }
                vs->tremelo = (u8) oscValue;
                oscValue = 1.0f;
                if (inst->vibType) {
                    if (seqp->initOsc) {
                        deltaTime = (*seqp->initOsc)(&oscState, &oscValue, inst->vibType, inst->vibRate,
                                                     inst->vibDepth, inst->vibDelay);
                        if (deltaTime) {
                            evt.type = AL_VIB_OSC_EVT;
                            evt.msg.osc.vs = vs;
                            evt.msg.osc.oscState = oscState;
                            OSC_CHAN(evt) = chan;
                            alEvtqPostEvent(&seqp->evtq, &evt, deltaTime);
                            vs->flags |= VIBRATO_RUNS;
                        }
                    }
                }
                vs->vibrato = oscValue;
                pitch = seqp->chanState[chan].pitchBend * vs->pitch * vs->vibrato;
                fxmix = seqp->chanState[chan].fxmix;
                pan = seqVoicePan(vs, seqp);
                vol = seqVoiceVolume(vs, seqp);
                deltaTime = sound->envelope->attackTime;
                bootStartVoice(seqp->drvr, voice, sound->wavetable, pitch, vol, pan, fxmix, deltaTime);
                evt.type = AL_SEQP_ENV_EVT;
                evt.msg.vol.voice = voice;
                evt.msg.vol.vol = sound->envelope->decayVolume;
                evt.msg.vol.delta = sound->envelope->decayTime;
                alEvtqPostEvent(&seqp->evtq, &evt, deltaTime);
                if (midi->duration) {
                    evt.type = AL_CSP_NOTEOFF_EVT;
                    evt.msg.midi.status = chan | AL_MIDI_NOTE_OFF;
                    evt.msg.midi.byte1 = key;
                    evt.msg.midi.byte2 = 0;
                    deltaTime = seqp->uspt * midi->duration;
                    alEvtqPostEvent(&seqp->evtq, &evt, deltaTime);
                }
                break;
            }
            /* a note on without velocity is a note off */

        case AL_MIDI_NOTE_OFF:
            vs = seqLookupVoice(seqp, key, chan);
            if (vs == NULL) {
                break;
            }
            if (vs->phase == AL_PHASE_SUSTAIN) {
                vs->phase = AL_PHASE_SUSTREL;
            } else {
                vs->phase = AL_PHASE_RELEASE;
                seqReleaseVoice(seqp, &vs->voice, vs->sound->envelope->releaseTime);
            }
            break;

        case AL_MIDI_KEY_PRESSURE:
            vs = seqLookupVoice(seqp, key, chan);
            if (vs == NULL) {
                break;
            }
            vs->velocity = byte2;
            alSynSetVol(seqp->drvr, &vs->voice, seqVoiceVolume(vs, seqp), seqVoiceDelta(vs, seqp->curTime));
            break;

        case AL_MIDI_CHANNEL_PRESSURE:
            for (vs = seqp->vAllocHead; vs != NULL; vs = vs->next) {
                if (vs->channel == chan) {
                    vs->velocity = byte1;
                    alSynSetVol(seqp->drvr, &vs->voice, seqVoiceVolume(vs, seqp), seqVoiceDelta(vs, seqp->curTime));
                }
            }
            break;

        case AL_MIDI_CONTROL:
            switch (byte1) {
                case AL_MIDI_PAN_CTRL:
                    seqp->chanState[chan].pan = byte2;
                    for (vs = seqp->vAllocHead; vs != NULL; vs = vs->next) {
                        if (vs->channel == chan) {
                            pan = seqVoicePan(vs, seqp);
                            synthSetPan(seqp->drvr, &vs->voice, pan);
                        }
                    }
                    break;

                case AL_MIDI_VOLUME_CTRL:
                    CHAN_VOLUMES(seqp, chan).tuneVol = byte2;
                    CHAN_VOLUMES(seqp, chan).vol = (f32) CHAN_VOLUMES(seqp, chan).fade * (f32) byte2 / 127.0f;
                    for (vs = seqp->vAllocHead; vs != NULL; vs = vs->next) {
                        if (vs->channel == chan && vs->envPhase != AL_PHASE_RELEASE) {
                            alSynSetVol(seqp->drvr, &vs->voice, seqVoiceVolume(vs, seqp),
                                        seqVoiceDelta(vs, seqp->curTime));
                        }
                    }
                    break;

                case AL_MIDI_FADE_CTRL:
                    CHAN_VOLUMES(seqp, chan).fade = byte2;
                    CHAN_VOLUMES(seqp, chan).vol =
                        (f32) (CHAN_VOLUMES(seqp, chan).tuneVol * CHAN_VOLUMES(seqp, chan).fade) / 127.0f;
                    for (vs = seqp->vAllocHead; vs != NULL; vs = vs->next) {
                        if (vs->channel == chan && vs->envPhase != AL_PHASE_RELEASE) {
                            alSynSetVol(seqp->drvr, &vs->voice, seqVoiceVolume(vs, seqp),
                                        seqVoiceDelta(vs, seqp->curTime));
                        }
                    }
                    break;

                case AL_MIDI_PRIORITY_CTRL:
                    seqp->chanState[chan].priority = byte2;
                    break;

                case AL_MIDI_SUSTAIN_CTRL:
                    seqp->chanState[chan].sustain = byte2;
                    for (vs = seqp->vAllocHead; vs != NULL; vs = vs->next) {
                        if (vs->channel == chan && vs->phase != AL_PHASE_RELEASE) {
                            if (byte2 > AL_SUSTAIN) {
                                if (vs->phase == AL_PHASE_NOTEON) {
                                    vs->phase = AL_PHASE_SUSTAIN;
                                }
                            } else {
                                if (vs->phase == AL_PHASE_SUSTAIN) {
                                    vs->phase = AL_PHASE_NOTEON;
                                } else if (vs->phase == AL_PHASE_SUSTREL) {
                                    vs->phase = AL_PHASE_RELEASE;
                                    seqReleaseVoice(seqp, &vs->voice, vs->sound->envelope->releaseTime);
                                }
                            }
                        }
                    }
                    break;

                case AL_MIDI_FXMIX_CTRL:
                    seqp->chanState[chan].fxmix = byte2;
                    for (vs = seqp->vAllocHead; vs != NULL; vs = vs->next) {
                        if (vs->channel == chan) {
                            alSynSetFXMix(seqp->drvr, &vs->voice, byte2);
                        }
                    }
                    break;

                case AL_MIDI_LEAST_FXMIX_CTRL: {
                    s32 i;

                    seqp->leastFxMix = byte2;
                    for (i = 0; i < seqp->maxChannels; i++) {
                        if (seqp->chanState[i].fxmix < byte2) {
                            seqp->chanState[i].fxmix = 0;
                            for (vs = seqp->vAllocHead; vs != NULL; vs = vs->next) {
                                if (vs->channel == i) {
                                    alSynSetFXMix(seqp->drvr, &vs->voice, byte2);
                                }
                            }
                        }
                    }
                    break;
                }
            }
            break;

        case AL_MIDI_PROGRAM:
            if (key < seqp->bank->instCount) {
                ALInstrument *inst = seqp->bank->instArray[key];

                seqSetInstrument(seqp, inst, chan);
            }
            break;

        case AL_MIDI_PITCH_BEND: {
            s32 bendVal;
            f32 bendRatio;
            s32 cents;

            bendVal = (byte2 << 7) + byte1 - 8192;
            cents = seqp->chanState[chan].bendRange * bendVal / 8192;
            bendRatio = alCents2Ratio(cents);
            seqp->chanState[chan].pitchBend = bendRatio;
            for (vs = seqp->vAllocHead; vs != NULL; vs = vs->next) {
                if (vs->channel == chan) {
                    alSynSetPitch(seqp->drvr, &vs->voice, vs->pitch * bendRatio * vs->vibrato);
                }
            }
            break;
        }
    }
}

/* @implements 0x800637EC us seqpHandleMeta
   WHAT IT DOES: does a tempo change
   HOW: the ends of the sounding notes are queued in microseconds, so each is taken out, turned
   into ticks at the old tempo and queued again at the new one
   WAITS: no
   entry: the player, the event; exit: the tempo and the queue changed */
void seqpHandleMeta(ALCSPlayer *seqp, ALEvent *event) {
    ALTempoEvent *tevt = &event->msg.tempo;
    s32 tempo;
    s32 oldUspt;
    u32 ticks;
    ALMicroTime tempDelta;
    ALMicroTime curDelta = 0;
    ALEventListItem *thisNode;
    ALEventListItem *nextNode;
    ALEventListItem *firstTemp = NULL;

    if (event->msg.tempo.status == AL_MIDI_META) {
        if (event->msg.tempo.type == AL_MIDI_META_TEMPO) {
            oldUspt = seqp->uspt;
            tempo = (tevt->byte1 << 16) | (tevt->byte2 << 8) | (tevt->byte3 << 0);
            seqpSetTempo(seqp, (f32) tempo);

            thisNode = (ALEventListItem *) seqp->evtq.allocList.next;
            while (thisNode != NULL) {
                curDelta += thisNode->delta;
                nextNode = (ALEventListItem *) thisNode->node.next;
                if (thisNode->evt.type == AL_CSP_NOTEOFF_EVT) {
                    alUnlink((ALLink *) thisNode);
                    if (firstTemp != NULL) {
                        alLink((ALLink *) thisNode, (ALLink *) firstTemp);
                    } else {
                        thisNode->node.next = NULL;
                        thisNode->node.prev = NULL;
                        firstTemp = thisNode;
                    }
                    tempDelta = curDelta;
                    if (nextNode != NULL) {
                        curDelta -= thisNode->delta;
                        nextNode->delta += thisNode->delta;
                    }
                    thisNode->delta = tempDelta;
                }
                thisNode = nextNode;
            }

            thisNode = firstTemp;
            while (thisNode != NULL) {
                nextNode = (ALEventListItem *) thisNode->node.next;
                ticks = thisNode->delta / oldUspt;
                thisNode->delta = seqp->uspt * ticks;
                seqpRepostEvent(&seqp->evtq, thisNode);
                thisNode = nextNode;
            }
        }
    }
}

/* @implements 0x80063984 us seqpRepostEvent
   WHAT IT DOES: puts an event back into the queue at its time
   HOW: each event's time counts from the one before it; interrupts are off meanwhile
   WAITS: no
   entry: the queue, the event with its time from now; exit: the queue */
void seqpRepostEvent(ALEventQueue *evtq, ALEventListItem *item) {
    OSIntMask mask;
    ALLink *node;
    ALEventListItem *nextItem;

    mask = osSetIntMask(1);
    for (node = &evtq->allocList; node != NULL; node = node->next) {
        if (node->next == NULL) {
            alLink((ALLink *) item, node);
            break;
        } else {
            nextItem = (ALEventListItem *) node->next;
            if (item->delta < nextItem->delta) {
                nextItem->delta -= item->delta;
                alLink((ALLink *) item, node);
                break;
            }
            item->delta -= nextItem->delta;
        }
    }
    osSetIntMask(mask);
}

/* @implements 0x80063A34 us seqpSetTempo
   WHAT IT DOES: sets how long a tick is
   HOW: the length of a quarter note over the sequence's ticks in one; without a sequence the default
   WAITS: no
   entry: the player, microseconds of a quarter note; exit: seqp->uspt */
void seqpSetTempo(ALCSPlayer *seqp, f32 tempo) {
    if (seqp->target != NULL) {
        seqp->uspt = (s32) ((f32) tempo * (f32) seqp->target->qnpt);
    } else {
        seqp->uspt = AL_DEFAULT_USPT;
    }
}
