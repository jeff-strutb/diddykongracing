/* soundplayer.c: plays the sound effects. A client of the synthesizer with its own queue of
 * events. An effect may be a chain of the bank's sounds: the key map of each names the next one
 * and how many frames later it starts. A state belongs to each of them, and the effect's owner
 * keeps a pointer to the last.
 */
#include "game.h"
#include "audio.h"
#include "testprint.h"

#define FRAME_TIME 33000
#define RETRY_TIME 33333        /* a frame in microseconds */
#define STEAL_TIME 1000
#define GROUP_FULL 32767
#define GROUP_MASK 0x3F
#define CHAIN_MASK 0xC0
#define VOICES_FULL 256
#define KEY_CENTS 100
#define MIDDLE_C_CENTS 6000
#define ALL_EVENTS 0xFFFF
/* the events meant for one sound of a chain; the others go to all of it */
#define SINGLE_EVENTS (SOUND_EVT_PLAY | SOUND_EVT_PITCH | SOUND_EVT_DECAY | SOUND_EVT_END | SOUND_EVT_CHAIN)

#define MAX(a, b) ((a) > (b) ? (a) : (b))
#define MIN(a, b) ((a) < (b) ? (a) : (b))

/* what the synthesizer gets for a sound: its envelope's, its own and its bank sound's volume, by its group's */
#define SOUND_VOLUME(level) \
    MAX(0, gSoundGroups[keyMap->keyMin & GROUP_MASK] * \
           ((level) * state->volume * sound->sampleVolume / 16129) / 32767 - 1)

extern SoundPlayer *gSoundPlayer;
extern SoundList gSoundList;
extern u32 gSoundMasterVolume;
extern s16 gSoundVoices;                /* how many states have a voice */
extern s16 *gSoundGroups;               /* the volume groups */

void synthSetVoiceBus(ALSynth *s, PVoice *pvoice, s16 bus);
void synthSetPan(ALSynth *s, ALVoice *voice, u8 pan);

ALMicroTime soundPlayerHandler(void *node);
void soundHandleEvent(SoundPlayer *player, SoundEvent *event);
void soundEnd(SoundState *state);
void soundPostSweep(SoundState *state);
void soundRemoveEvents(ALEventQueue *evtq, SoundState *state, u16 types);
u16 soundCountStates(u16 *unused, u16 *used);
SoundState *soundNewState(ALBank *bank, ALSound *sound);
void soundFreeState(SoundState *state);
SoundState *soundStart(ALBank *bank, s16 soundId, SoundState **handle);
SoundState *soundStartChain(ALBank *bank, s16 soundId, u8 priority, SoundState **handle);
void soundStopAll(u8 flags);
void soundSend(SoundState *state, s16 type, u32 value);

/* @implements 0x80003160 us soundSetMasterVolume
   WHAT IT DOES: sets the option's sound volume
   HOW: at most 256; sounds that play keep theirs until their next event
   WAITS: no
   entry: 0 to 256; exit: nothing */
void soundSetMasterVolume(u32 volume) {
    if (volume > VOICES_FULL) {
        volume = VOICES_FULL;
    }
    gSoundMasterVolume = volume;
}

/* @implements 0x8000317C us soundGetMasterVolume
   WHAT IT DOES: gives the option's sound volume
   HOW: from its variable
   WAITS: no
   entry: nothing; exit: 0 to 256 */
s32 soundGetMasterVolume(void) {
    return gSoundMasterVolume;
}

/* @implements 0x8000318C us soundSetVoiceLimit
   WHAT IT DOES: sets how many sounds may have a voice at once
   HOW: at most as many as the player was made with
   WAITS: no
   entry: voices; exit: nothing */
void soundSetVoiceLimit(s32 voices) {
    if (gSoundPlayer->maxVoices >= voices) {
        gSoundPlayer->voiceLimit = voices;
    } else {
        gSoundPlayer->voiceLimit = gSoundPlayer->maxVoices;
    }
}

/* @implements 0x800031C0 us soundPlayerInit
   WHAT IT DOES: makes the sound player
   HOW: states, events and volume groups from the audio heap; joins the synthesizer's clients
   WAITS: no
   entry: the configuration; exit: the player runs */
void soundPlayerInit(SoundPlayerConfig *c) {
    u32 i;
    void *items;
    ALEvent evt;
    SoundState *states;

    gSoundPlayer->maxVoices = c->maxVoices;
    gSoundPlayer->voiceLimit = c->maxVoices;
    gSoundPlayer->target = NULL;
    gSoundPlayer->frameTime = FRAME_TIME;
    gSoundPlayer->states = alHeapAlloc(c->heap, 1, c->maxStates * sizeof(SoundState));
    items = alHeapAlloc(c->heap, 1, c->maxEvents * sizeof(ALEventListItem));
    alEvtqNew(&gSoundPlayer->evtq, items, c->maxEvents);
    gSoundList.free = gSoundPlayer->states;
    for (i = 1; i < c->maxStates; i++) {
        states = gSoundPlayer->states;
        alLink((ALLink *) (i + states), (ALLink *) (i + states - 1));
    }
    gSoundGroups = alHeapAlloc(c->heap, 2, c->groups);
    for (i = 0; i < c->groups; i++) {
        gSoundGroups[i] = GROUP_FULL;
    }
    gSoundPlayer->drvr = &alGlobals->drvr;
    gSoundPlayer->node.next = NULL;
    gSoundPlayer->node.handler = soundPlayerHandler;
    gSoundPlayer->node.clientData = gSoundPlayer;
    alSynAddPlayer(gSoundPlayer->drvr, &gSoundPlayer->node);
    evt.type = SOUND_EVT_FRAME;
    alEvtqPostEvent(&gSoundPlayer->evtq, &evt, gSoundPlayer->frameTime);
    gSoundPlayer->nextDelta = alEvtqNextEvent(&gSoundPlayer->evtq, &gSoundPlayer->nextEvent);
}

/* @implements 0x800033C8 us soundPlayerHandler
   WHAT IT DOES: the synthesizer's call to the sound player: does all events due now
   HOW: the frame event only posts itself again
   WAITS: no
   entry: the player; exit: microseconds to the next event */
ALMicroTime soundPlayerHandler(void *node) {
    SoundPlayer *player;
    SoundEvent evt;

    player = node;
    do {
        if (player->nextEvent.type == SOUND_EVT_FRAME) {
            evt.type = SOUND_EVT_FRAME;
            alEvtqPostEvent(&player->evtq, (ALEvent *) &evt, player->frameTime);
        } else {
            soundHandleEvent(player, (SoundEvent *) &player->nextEvent);
        }
        player->nextDelta = alEvtqNextEvent(&player->evtq, &player->nextEvent);
    } while (player->nextDelta == 0);
    player->curTime += player->nextDelta;
    return player->nextDelta;
}

/* @implements 0x80003470 us soundHandleEvent
   WHAT IT DOES: does one event for a sound, or for its whole chain
   HOW: PLAY finds a voice, waits a frame and tries again, or steals the oldest voice of no higher
        priority; the volume, pan, pitch and effect events go to the voice when there is one
   WAITS: no
   entry: the player, the event; exit: more events may wait */
void soundHandleEvent(SoundPlayer *player, SoundEvent *event) {
    ALVoiceConfig vc;
    ALSound *sound;
    ALKeyMap *keyMap;
    SoundState *state;
    SoundEvent evt;
    SoundEvent nextEvt;
    u8 pan;
    s32 fx;
    s32 volume;
    ALMicroTime delta;                  /* of CHAIN: the sound that was started */
    s32 tooMany;
    s32 bus;
    s32 last;
    s32 gotVoice;
    s32 unusedWord;
    SoundState *next;
    u16 unused;
    u16 used;
    SoundState *victim;
    SoundEvent endEvt;
    s32 single;

    last = TRUE;
    gotVoice = FALSE;
    state = NULL;
    next = NULL;
    bus = 1;
    do {
        if (next != NULL) {
            nextEvt.state = state;
            nextEvt.type = event->type;
            nextEvt.param.i = event->param.i;
            event = &nextEvt;
        }
        state = event->state;
        sound = state->sound;
        if (sound == NULL) {
            soundCountStates(&unused, &used);
            testPrint("Bad soundState: voices =%d, states free =%d, states busy =%d, type %d data %x\n", gSoundVoices, unused, used,
                      event->type, event->param.i);
            return;
        }
        keyMap = sound->keyMap;
        next = state->next;
        switch (event->type) {
            case SOUND_EVT_PLAY:
                if (state->phase == SOUND_PLAYING) {
                    testPrint("playing a playing sound\n");
                }
                if (state->phase != SOUND_NEW && state->phase != SOUND_WAITING) {
                    return;
                }
                vc.fxBus = 0;
                vc.priority = state->priority;
                vc.unityPitch = 0;
                tooMany = gSoundVoices >= player->voiceLimit;
                if (!tooMany || (state->flags & SOUND_CHAINED)) {
                    gotVoice = alSynAllocVoice(player->drvr, &state->voice, &vc);
                }
                if (gotVoice) {
                    synthSetVoiceBus(player->drvr, state->voice.pvoice, bus);
                }
                if (!gotVoice) {
                    if ((state->flags & (SOUND_CHAINED | SOUND_LOOPED)) || state->retries > 0) {
                        state->phase = SOUND_WAITING;
                        state->retries--;
                        alEvtqPostEvent(&player->evtq, (ALEvent *) event, RETRY_TIME);
                        return;
                    }
                    if (tooMany) {
                        victim = gSoundList.tail;
                        do {
                            if (victim->priority <= state->priority && victim->phase != SOUND_STOLEN) {
                                endEvt.type = SOUND_EVT_END;
                                endEvt.state = victim;
                                victim->phase = SOUND_STOLEN;
                                tooMany = FALSE;
                                alEvtqPostEvent(&player->evtq, (ALEvent *) &endEvt, STEAL_TIME);
                                alSynSetVol(player->drvr, &victim->voice, 0, STEAL_TIME);
                            }
                            victim = victim->prev;
                        } while (tooMany && victim != NULL);
                        if (!tooMany) {
                            state->retries = 2;
                            alEvtqPostEvent(&player->evtq, (ALEvent *) event, STEAL_TIME + 1);
                            return;
                        }
                        soundEnd(state);
                        return;
                    }
                    soundEnd(state);
                    return;
                }
                state->flags |= SOUND_VOICED;
                alSynStartVoice(player->drvr, &state->voice, sound->wavetable);
                state->phase = SOUND_PLAYING;
                gSoundVoices++;
                delta = sound->envelope->attackTime / state->pitch / state->basePitch;
                volume = SOUND_VOLUME(sound->envelope->attackVolume);
                volume = (volume * gSoundMasterVolume) >> 8;
                alSynSetVol(player->drvr, &state->voice, 0, 0);
                alSynSetVol(player->drvr, &state->voice, volume, delta);
                pan = MIN(MAX(state->pan + sound->samplePan - AL_PAN_CENTER, 0), 127);
                synthSetPan(player->drvr, &state->voice, pan);
                alSynSetPitch(player->drvr, &state->voice, state->pitch * state->basePitch);
                fx = (state->fxMix + (keyMap->keyMax & 0xF)) * 8;
                fx = MIN(127, MAX(0, fx));
                alSynSetFXMix(player->drvr, &state->voice, fx);
                evt.type = SOUND_EVT_DECAY;
                evt.state = state;
                alEvtqPostEvent(&player->evtq, (ALEvent *) &evt,
                                sound->envelope->attackTime / state->pitch / state->basePitch);
                break;
            case SOUND_EVT_STOP:
            case SOUND_EVT_RELEASE:
            case SOUND_EVT_STOP_LOOPED:
                if (event->type != SOUND_EVT_STOP_LOOPED || (state->flags & SOUND_LOOPED)) {
                    switch (state->phase) {
                        case SOUND_PLAYING:
                            soundRemoveEvents(&player->evtq, state, SOUND_EVT_DECAY);
                            delta = sound->envelope->releaseTime / state->basePitch / state->pitch;
                            alSynSetVol(player->drvr, &state->voice, 0, delta);
                            if (delta != 0) {
                                evt.type = SOUND_EVT_END;
                                evt.state = state;
                                alEvtqPostEvent(&player->evtq, (ALEvent *) &evt, delta);
                                state->phase = SOUND_RELEASING;
                            } else {
                                soundEnd(state);
                            }
                            break;
                        case SOUND_WAITING:
                        case SOUND_NEW:
                            soundEnd(state);
                            break;
                    }
                    if (event->type == SOUND_EVT_STOP) {
                        event->type = SOUND_EVT_STOP_LOOPED;
                    }
                }
                break;
            case SOUND_EVT_PAN:
                state->pan = event->param.i;
                if (state->phase == SOUND_PLAYING) {
                    pan = MIN(MAX(state->pan + sound->samplePan - AL_PAN_CENTER, 0), 127);
                    synthSetPan(player->drvr, &state->voice, pan);
                }
                break;
            case SOUND_EVT_PITCH:
                state->pitch = event->param.f;
                if (state->phase == SOUND_PLAYING) {
                    alSynSetPitch(player->drvr, &state->voice, state->pitch * state->basePitch);
                    if (state->flags & SOUND_SWEEP) {
                        soundPostSweep(state);
                    }
                }
                break;
            case SOUND_EVT_FXMIX:
                state->fxMix = event->param.i;
                if (state->phase == SOUND_PLAYING) {
                    fx = (state->fxMix + (keyMap->keyMax & 0xF)) * 8;
                    fx = MIN(127, MAX(0, fx));
                    alSynSetFXMix(player->drvr, &state->voice, fx);
                }
                break;
            case SOUND_EVT_VOLUME:
                state->volume = event->param.i;
                if (state->phase == SOUND_PLAYING) {
                    volume = SOUND_VOLUME(sound->envelope->decayVolume);
                    volume = (volume * gSoundMasterVolume) >> 8;
                    alSynSetVol(player->drvr, &state->voice, volume, AL_GAIN_CHANGE_TIME);
                }
                break;
            case SOUND_EVT_GROUP:
                if (state->phase == SOUND_PLAYING) {
                    delta = sound->envelope->releaseTime / state->basePitch / state->pitch;
                    volume = SOUND_VOLUME(sound->envelope->decayVolume);
                    volume = (volume * gSoundMasterVolume) >> 8;
                    alSynSetVol(player->drvr, &state->voice, volume, delta);
                }
                break;
            case SOUND_EVT_DECAY:
                if (!(state->flags & SOUND_LOOPED)) {
                    volume = SOUND_VOLUME(sound->envelope->decayVolume);
                    volume = (volume * gSoundMasterVolume) >> 8;
                    delta = sound->envelope->decayTime / state->basePitch / state->pitch;
                    alSynSetVol(player->drvr, &state->voice, volume, delta);
                    evt.type = SOUND_EVT_STOP;
                    evt.state = state;
                    alEvtqPostEvent(&player->evtq, (ALEvent *) &evt, delta);
                    if (state->flags & SOUND_SWEEP) {
                        soundPostSweep(state);
                    }
                }
                break;
            case SOUND_EVT_END:
                soundEnd(state);
                break;
            case SOUND_EVT_CHAIN:
                if (state->flags & SOUND_CHAINED) {
                    delta = (s32) soundStart(event->bank, event->param.i, state->handle);
                    if (delta != 0) {
                        soundSend((SoundState *) delta, SOUND_EVT_VOLUME, state->volume);
                        soundSend((SoundState *) delta, SOUND_EVT_PAN, state->pan);
                        soundSend((SoundState *) delta, SOUND_EVT_FXMIX, state->fxMix);
                        soundSend((SoundState *) delta, SOUND_EVT_PITCH, *(u32 *) &state->pitch);
                    }
                }
                break;
            default:
                testPrint("Nonsense sndp event\n");
                break;
        }
        single = event->type & SINGLE_EVENTS;
        state = next;
        if (state != NULL && !single) {
            last = state->flags & SOUND_FIRST;
        }
    } while (!last && state != NULL && !single);
}

/* @implements 0x8000410C us soundEnd
   WHAT IT DOES: ends a sound
   HOW: gives its voice, its state and its events back
   WAITS: no
   entry: the state; exit: nothing */
void soundEnd(SoundState *state) {
    if (state->flags & SOUND_VOICED) {
        alSynStopVoice(gSoundPlayer->drvr, &state->voice);
        alSynFreeVoice(gSoundPlayer->drvr, &state->voice);
    }
    soundFreeState(state);
    soundRemoveEvents(&gSoundPlayer->evtq, state, ALL_EVENTS);
}

/* @implements 0x8000418C us soundPostSweep
   WHAT IT DOES: lets a sweeping sound change its pitch in the next frame
   HOW: posts a pitch event, the pitch times the key map's detune
   WAITS: no
   entry: the state; exit: nothing */
void soundPostSweep(SoundState *state) {
    SoundEvent evt;
    f32 pitch;

    pitch = alCents2Ratio(state->sound->keyMap->detune) * state->pitch;
    evt.type = SOUND_EVT_PITCH;
    evt.state = state;
    evt.param.i = *(s32 *) &pitch;
    alEvtqPostEvent(&gSoundPlayer->evtq, (ALEvent *) &evt, RETRY_TIME);
}

/* @implements 0x800041FC us soundRemoveEvents
   WHAT IT DOES: takes a sound's events of some kinds out of the queue
   HOW: the time each waited is given to the one after it; interrupts are off
   WAITS: no
   entry: the queue, the state, a bit for each kind; exit: nothing */
void soundRemoveEvents(ALEventQueue *evtq, SoundState *state, u16 types) {
    ALLink *node;
    ALLink *next;
    ALEventListItem *item;
    ALEventListItem *nextItem;
    SoundEvent *evt;
    OSIntMask mask;

    mask = osSetIntMask(1);
    node = evtq->allocList.next;
    while (node != NULL) {
        next = node->next;
        item = (ALEventListItem *) node;
        nextItem = (ALEventListItem *) next;
        evt = (SoundEvent *) &item->evt;
        if (evt->state == state && (evt->type & types)) {
            if (nextItem != NULL) {
                nextItem->delta += item->delta;
            }
            alUnlink(node);
            alLink(node, &evtq->freeList);
        }
        node = next;
    }
    osSetIntMask(mask);
}

/* @implements 0x800042CC us soundCountStates
   WHAT IT DOES: counts the sound states
   HOW: the free ones, the used ones, and the used ones again from the tail
   WAITS: no
   entry: where the first two go; exit: the third */
u16 soundCountStates(u16 *unused, u16 *used) {
    OSIntMask mask;
    u16 usedCount;
    u16 unusedCount;
    u16 backCount;
    SoundState *head;
    SoundState *free;
    SoundState *tail;

    mask = osSetIntMask(1);
    head = gSoundList.head;
    free = gSoundList.free;
    tail = gSoundList.tail;
    for (usedCount = 0; head != NULL; usedCount++) {
        head = head->next;
    }
    for (unusedCount = 0; free != NULL; unusedCount++) {
        free = free->next;
    }
    for (backCount = 0; tail != NULL; backCount++) {
        tail = tail->prev;
    }
    *unused = unusedCount;
    *used = usedCount;
    osSetIntMask(mask);
    return backCount;
}

/* @implements 0x80004384 us soundNewState
   WHAT IT DOES: takes a free state for a sound
   HOW: puts it at the head of the used ones; its priority is 64, one more for a sound that loops
   WAITS: no
   entry: the bank, the sound; exit: the state, or NULL when none is free */
SoundState *soundNewState(ALBank *bank, ALSound *sound) {
    SoundState *state;
    ALKeyMap *keyMap;
    s32 looped;
    OSIntMask mask;

    keyMap = sound->keyMap;
    state = gSoundList.free;
    if (state != NULL) {
        mask = osSetIntMask(1);
        gSoundList.free = state->next;
        alUnlink((ALLink *) state);
        if (gSoundList.head != NULL) {
            state->next = gSoundList.head;
            state->prev = NULL;
            gSoundList.head->prev = state;
            gSoundList.head = state;
        } else {
            state->prev = NULL;
            state->next = NULL;
            gSoundList.head = state;
            gSoundList.tail = state;
        }
        osSetIntMask(mask);
        looped = sound->envelope->decayTime == -1;
        state->priority = looped + 64;
        state->phase = SOUND_NEW;
        state->retries = 2;
        state->sound = sound;
        state->pitch = 1.0f;
        state->flags = keyMap->keyMax & 0xF0;
        state->handle = NULL;
        if (state->flags & SOUND_SWEEP) {
            state->basePitch = alCents2Ratio(keyMap->keyBase * KEY_CENTS - MIDDLE_C_CENTS);
        } else {
            state->basePitch = alCents2Ratio(keyMap->keyBase * KEY_CENTS + keyMap->detune - MIDDLE_C_CENTS);
        }
        if (looped + 64 != 64) {
            state->flags |= SOUND_LOOPED;
        }
        state->fxMix = 0;
        state->pan = AL_PAN_CENTER;
        state->volume = GROUP_FULL;
    }
    return state;
}

/* @implements 0x80004520 us soundFreeState
   WHAT IT DOES: gives a state back
   HOW: into the free ones; the owner's pointer is cleared if it still holds this sound
   WAITS: no
   entry: the state; exit: nothing */
void soundFreeState(SoundState *state) {
    if (state == gSoundList.head) {
        gSoundList.head = state->next;
    }
    if (state == gSoundList.tail) {
        gSoundList.tail = state->prev;
    }
    alUnlink((ALLink *) state);
    if (gSoundList.free != NULL) {
        state->next = gSoundList.free;
        state->prev = NULL;
        gSoundList.free->prev = state;
        gSoundList.free = state;
    } else {
        state->prev = NULL;
        state->next = NULL;
        gSoundList.free = state;
    }
    if (state->flags & SOUND_VOICED) {
        gSoundVoices--;
    }
    state->phase = SOUND_FREE;
    if (state->handle != NULL) {
        if (state == *state->handle) {
            *state->handle = NULL;
        }
        state->handle = NULL;
    }
}

/* @implements 0x80004604 us soundSetPriority
   WHAT IT DOES: sets a sound's priority
   HOW: in its state
   WAITS: no
   entry: the state or NULL, the priority; exit: nothing */
void soundSetPriority(SoundState *state, u8 priority) {
    if (state != NULL) {
        state->priority = priority;
    }
}

/* @implements 0x8000461C us soundGetPhase
   WHAT IT DOES: gives what a sound is doing (unreached)
   HOW: from its state
   WAITS: no
   entry: the state or NULL; exit: a SOUND_ phase, 0 for none */
u8 soundGetPhase(SoundState *state) {
    if (state != NULL) {
        return state->phase;
    }
    return SOUND_FREE;
}

/* @implements 0x80004638 us soundStart
   WHAT IT DOES: starts a sound of the bank with its own priority
   HOW: with soundStartChain
   WAITS: no
   entry: the bank, the sound from 1, the owner's pointer; exit: the state or NULL */
SoundState *soundStart(ALBank *bank, s16 soundId, SoundState **handle) {
    return soundStartChain(bank, soundId, 0, handle);
}

/* @implements 0x80004668 us soundStartChain
   WHAT IT DOES: starts a sound of the bank and all that follow it
   HOW: a state for each, its PLAY event after the time its key map names; a chain with a marked
        sound posts one more event that starts it again from there
   WAITS: no
   entry: the bank, the sound from 1, a priority or 0, the owner's pointer; exit: the last state or NULL */
SoundState *soundStartChain(ALBank *bank, s16 soundId, u8 priority, SoundState **handle) {
    ALKeyMap *keyMap;
    SoundState *state;
    SoundState *last;
    ALSound *sound;
    s16 chainId;
    s32 chainDelay;
    s32 delay;
    s32 total;
    SoundEvent evt;

    last = NULL;
    chainId = 0;
    total = 0;
    if (soundId == 0) {
        return NULL;
    }
    do {
        sound = bank->instArray[0]->soundArray[soundId - 1];
        state = soundNewState(bank, sound);
        if (state != NULL) {
            gSoundPlayer->target = state;
            evt.type = SOUND_EVT_PLAY;
            evt.state = state;
            delay = sound->keyMap->velocityMax * RETRY_TIME;
            if (priority != 0) {
                state->priority = priority;
            }
            if (state->flags & SOUND_CHAINED) {
                state->flags &= ~SOUND_CHAINED;
                alEvtqPostEvent(&gSoundPlayer->evtq, (ALEvent *) &evt, total + 1);
                chainDelay = delay + 1;
                chainId = soundId;
            } else {
                alEvtqPostEvent(&gSoundPlayer->evtq, (ALEvent *) &evt, delay + 1);
            }
            last = state;
        }
        total += delay;
        keyMap = sound->keyMap;
        soundId = keyMap->velocityMin + ((keyMap->keyMin & CHAIN_MASK) << 2);
    } while (soundId != 0 && state != NULL);
    if (last != NULL) {
        last->flags |= SOUND_FIRST;
        last->handle = handle;
        if (chainId != 0) {
            SoundEvent chainEvt;

            last->flags |= SOUND_CHAINED;
            chainEvt.type = SOUND_EVT_CHAIN;
            chainEvt.state = last;
            chainEvt.param.i = chainId;
            chainEvt.bank = bank;
            alEvtqPostEvent(&gSoundPlayer->evtq, (ALEvent *) &chainEvt, chainDelay);
        }
    }
    if (handle != NULL) {
        *handle = last;
    }
    return last;
}

/* @implements 0x8000488C us soundStop
   WHAT IT DOES: lets a sound and its chain end
   HOW: with an event; it does not start again
   WAITS: no
   entry: the state or NULL; exit: nothing */
void soundStop(SoundState *state) {
    SoundEvent evt;

    evt.type = SOUND_EVT_RELEASE;
    evt.state = state;
    if (state != NULL) {
        state->flags &= ~SOUND_CHAINED;
        alEvtqPostEvent(&gSoundPlayer->evtq, (ALEvent *) &evt, 0);
    }
}

/* @implements 0x800048D8 us soundStopAll
   WHAT IT DOES: lets all sounds with some flags end
   HOW: an event for each, with interrupts off
   WAITS: no
   entry: the flags they must all have; exit: nothing */
void soundStopAll(u8 flags) {
    OSIntMask mask;
    SoundEvent evt;
    SoundState *state;

    mask = osSetIntMask(1);
    for (state = gSoundList.head; state != NULL; state = state->next) {
        evt.type = SOUND_EVT_RELEASE;
        evt.state = state;
        if ((state->flags & flags) == flags) {
            state->flags &= ~SOUND_CHAINED;
            alEvtqPostEvent(&gSoundPlayer->evtq, (ALEvent *) &evt, 0);
        }
    }
    osSetIntMask(mask);
}

/* @implements 0x80004998 us soundStopEvery
   WHAT IT DOES: lets every sound end (unreached)
   HOW: with soundStopAll
   WAITS: no
   entry: nothing; exit: nothing */
void soundStopEvery(void) {
    soundStopAll(SOUND_FIRST);
}

/* @implements 0x800049B8 us soundStopChained
   WHAT IT DOES: lets every sound that starts itself again end (unreached)
   HOW: with soundStopAll
   WAITS: no
   entry: nothing; exit: nothing */
void soundStopChained(void) {
    soundStopAll(SOUND_FIRST | SOUND_CHAINED);
}

/* @implements 0x800049D8 us soundStopLooped
   WHAT IT DOES: lets every sound that loops end
   HOW: with soundStopAll
   WAITS: no
   entry: nothing; exit: nothing */
void soundStopLooped(void) {
    soundStopAll(SOUND_FIRST | SOUND_LOOPED);
}

/* @implements 0x800049F8 us soundSend
   WHAT IT DOES: changes a sound
   HOW: posts the event
   WAITS: no
   entry: the state or NULL, the SOUND_EVT_ kind, its value; exit: nothing */
void soundSend(SoundState *state, s16 type, u32 value) {
    SoundEvent evt;

    evt.type = type;
    evt.state = state;
    evt.param.i = value;
    if (state != NULL) {
        alEvtqPostEvent(&gSoundPlayer->evtq, (ALEvent *) &evt, 0);
    }
}

/* @implements 0x80004A3C us soundGetGroupVolume
   WHAT IT DOES: gives the volume of a group of sounds (unreached)
   HOW: from the table
   WAITS: no
   entry: the group; exit: 0 to 32767 */
u16 soundGetGroupVolume(u8 group) {
    return gSoundGroups[group];
}

/* @implements 0x80004A60 us soundSetGroupVolume
   WHAT IT DOES: sets the volume of a group of sounds
   HOW: every sound of the group gets an event; interrupts are off
   WAITS: no
   entry: the group, 0 to 32767; exit: nothing.
   The original's fault: the table was made with one entry, the game sets five. */
void soundSetGroupVolume(u8 group, u16 volume) {
    OSIntMask mask;
    SoundState *state;
    ALKeyMap *keyMap;
    SoundEvent evt;

    mask = osSetIntMask(1);
    state = gSoundList.head;
    gSoundGroups[group] = volume;
    for (; state != NULL; state = state->next) {
        if ((state->sound->keyMap->keyMin & GROUP_MASK) == group) {
            evt.type = SOUND_EVT_GROUP;
            evt.state = state;
            alEvtqPostEvent(&gSoundPlayer->evtq, (ALEvent *) &evt, 0);
        }
    }
    osSetIntMask(mask);
}
