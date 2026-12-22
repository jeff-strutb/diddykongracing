/* seqplayer.c: the compact sequence player, the library's with the game's changes: a channel can be
 * turned off, a channel has a fade on top of its volume, and the number of sounding voices has a
 * limit. The synthesizer calls seqpVoiceHandler whenever the player's next event is due.
 */
#include "game.h"
#include "alibrary.h"

#define KILL_TIME 50000                 /* microseconds a note gets to die in when the player stops */

/* @implements 0x80062290 us seqpNew
   WHAT IT DOES: sets up a sequence player and hands it to the synthesizer
   HOW: its first event is the one that comes round every frame
   WAITS: no
   entry: the player, room for its voices, how many; exit: the player stopped, without sequence or bank */
void seqpNew(ALCSPlayer *seqp, ALVoiceState *voices, s32 count) {
    s32 i;
    ALVoiceState *vs;

    seqp->bank = NULL;
    seqp->target = NULL;
    seqp->chanMask = 0xFFFF;
    seqp->uspt = AL_DEFAULT_USPT;
    seqp->nextDelta = 0;
    seqp->state = AL_STOPPED;
    seqp->vol = 0x7FFF;
    seqp->frameTime = AL_USEC_PER_FRAME;
    seqp->curTime = 0;
    seqp->voiceCount = 0;
    seqp->voiceLimit = count;
    seqp->nextEvent.type = AL_SEQP_API_EVT;
    seqp->maxChannels = AL_CHANNELS;
    seqInitChannels(seqp);
    seqp->vFreeList = NULL;
    for (i = 0; i < count; i++) {
        vs = &voices[i];
        vs->next = seqp->vFreeList;
        seqp->vFreeList = vs;
    }
    seqp->vAllocHead = NULL;
    seqp->vAllocTail = NULL;
    alEvtqNew(&seqp->evtq);
    seqp->node.handler = seqpVoiceHandler;
    seqp->node.clientData = seqp;
    alSynAddPlayer(&seqp->node);
}

/* @implements 0x80062408 us seqpVoiceHandler
   WHAT IT DOES: the player's turn on the mixer's thread: does every event that is due
   HOW: takes events off the queue until one lies in the future
   WAITS: no
   entry: the player; exit: microseconds until it wants to be called again */
ALMicroTime seqpVoiceHandler(void *node) {
    ALCSPlayer *seqp = (ALCSPlayer *) node;
    ALEvent evt;
    ALVoice *voice;
    ALMicroTime delta;
    ALVoiceState *vs;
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
                alSynStopVoice(voice);
                alSynFreeVoice(voice);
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
                alSynSetVol(voice, seqVoiceVolume(vs, seqp), delta);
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
                    alSynSetVol(&vs->voice, seqVoiceVolume(vs, seqp), seqVoiceDelta(vs, seqp->curTime));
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
                        seqp->chanState[chan].fade = 127;
                        seqp->chanState[chan].vol = seqp->chanState[chan].tuneVol;
                    }
                    for (vs = seqp->vAllocHead; vs != NULL; vs = seqp->vAllocHead) {
                        voice = &vs->voice;
                        alSynStopVoice(voice);
                        alSynFreeVoice(voice);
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
    if (!alCSeqNextDelta(seqp->target, &deltaTicks)) {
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
    s16 vol;
    ALEvent evt;
    ALMicroTime deltaTime;
    ALPan pan;
    ALVoiceState *off;          /* a voice of the channel turned off */

    status = event->msg.midi.status & AL_MIDI_STATUS_MASK;
    chan = event->msg.midi.status & AL_MIDI_CHANNEL_MASK;
    byte1 = key = event->msg.midi.byte1;
    byte2 = vel = event->msg.midi.byte2;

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
                const ALSound *sound;
                s16 cents;
                f32 pitch;
                u8 fxmix;

                if (seqp->state != AL_PLAYING) {
                    break;
                }
                sound = seqLookupSound(seqp, key, vel, chan);
                if (sound == NULL) {
                    break;
                }
                vs = seqMapVoice(seqp, key, vel, chan);
                if (vs == NULL) {
                    break;
                }
                voice = &vs->voice;
                alSynAllocVoice(voice, 0);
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
                pitch = seqp->chanState[chan].pitchBend * vs->pitch;
                fxmix = seqp->chanState[chan].fxmix;
                pan = seqVoicePan(vs, seqp);
                vol = seqVoiceVolume(vs, seqp);
                deltaTime = sound->envelope->attackTime;
                bootStartVoice(voice, sound->wavetable, pitch, vol, pan, fxmix, deltaTime);
                evt.type = AL_SEQP_ENV_EVT;
                evt.msg.vol.voice = voice;
                evt.msg.vol.vol = sound->envelope->decayVolume;
                evt.msg.vol.delta = sound->envelope->decayTime;
                alEvtqPostEvent(&seqp->evtq, &evt, deltaTime);
                if (event->msg.midi.duration) {
                    evt.type = AL_CSP_NOTEOFF_EVT;
                    evt.msg.midi.status = chan | AL_MIDI_NOTE_OFF;
                    evt.msg.midi.byte1 = key;
                    evt.msg.midi.byte2 = 0;
                    deltaTime = seqp->uspt * event->msg.midi.duration;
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
            alSynSetVol(&vs->voice, seqVoiceVolume(vs, seqp), seqVoiceDelta(vs, seqp->curTime));
            break;

        case AL_MIDI_CHANNEL_PRESSURE:
            for (vs = seqp->vAllocHead; vs != NULL; vs = vs->next) {
                if (vs->channel == chan) {
                    vs->velocity = byte1;
                    alSynSetVol(&vs->voice, seqVoiceVolume(vs, seqp), seqVoiceDelta(vs, seqp->curTime));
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
                            synthSetPan(&vs->voice, pan);
                        }
                    }
                    break;

                case AL_MIDI_VOLUME_CTRL:
                    seqp->chanState[chan].tuneVol = byte2;
                    seqp->chanState[chan].vol = (f32) seqp->chanState[chan].fade * (f32) byte2 / 127.0f;
                    for (vs = seqp->vAllocHead; vs != NULL; vs = vs->next) {
                        if (vs->channel == chan && vs->envPhase != AL_PHASE_RELEASE) {
                            alSynSetVol(&vs->voice, seqVoiceVolume(vs, seqp),
                                        seqVoiceDelta(vs, seqp->curTime));
                        }
                    }
                    break;

                case AL_MIDI_FADE_CTRL:
                    seqp->chanState[chan].fade = byte2;
                    seqp->chanState[chan].vol =
                        (f32) (seqp->chanState[chan].tuneVol * seqp->chanState[chan].fade) / 127.0f;
                    for (vs = seqp->vAllocHead; vs != NULL; vs = vs->next) {
                        if (vs->channel == chan && vs->envPhase != AL_PHASE_RELEASE) {
                            alSynSetVol(&vs->voice, seqVoiceVolume(vs, seqp),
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
                            alSynSetFXMix(&vs->voice, byte2);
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
                                    alSynSetFXMix(&vs->voice, byte2);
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
                seqSetInstrument(seqp, seqp->bank->instArray[key], chan);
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
                    alSynSetPitch(&vs->voice, vs->pitch * bendRatio);
                }
            }
            break;
        }
    }
}

/* @implements 0x800637EC us seqpHandleMeta
   WHAT IT DOES: does a tempo change
   HOW: the ends of the sounding notes are queued in microseconds, so each is turned into ticks at the
   old tempo and queued again at the new one
   WAITS: no
   entry: the player, the event; exit: the tempo and the queue changed */
void seqpHandleMeta(ALCSPlayer *seqp, ALEvent *event) {
    s32 tempo;
    s32 oldUspt;

    if (event->msg.tempo.status == AL_MIDI_META && event->msg.tempo.type == AL_MIDI_META_TEMPO) {
        oldUspt = seqp->uspt;
        tempo = (event->msg.tempo.byte1 << 16) | (event->msg.tempo.byte2 << 8) | event->msg.tempo.byte3;
        seqpSetTempo(seqp, (f32) tempo);
        alEvtqRescale(&seqp->evtq, AL_CSP_NOTEOFF_EVT, oldUspt, seqp->uspt);
    }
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
