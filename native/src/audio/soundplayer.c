/* soundplayer.c: plays the sound effects. A client of the synthesizer with its own queue of
 * events. An effect may be a chain of the bank's sounds: the key map of each names the next one
 * and how many frames later it starts. A state belongs to each of them, and the effect's owner
 * keeps a pointer to the last.
 */
#include "game.h"
#include "alibrary.h"
#include "testprint.h"
#include "netrace.h"

#define STATES 128              /* the console had 32 */
#define GROUPS 64
#define FRAME_TIME 33000
#define RETRY_TIME 33333        /* one of the console's frames in microseconds */
#define STEAL_TIME 1000
#define GROUP_FULL 32767
#define GROUP_MASK 0x3F
#define CHAIN_MASK 0xC0
#define VOLUME_FULL 256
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

static SoundPlayer gSoundPlayer;
static SoundState gSoundStates[STATES];
static SoundList gSoundList;
static s16 gSoundVoices;                /* how many states have a voice */
static s16 gSoundGroups[GROUPS];        /* the volume groups */
extern u32 gSoundMasterVolume;

/* @implements 0x80003160 us soundSetMasterVolume
   WHAT IT DOES: sets the option's sound volume
   HOW: at most 256; sounds that play keep theirs until their next event
   WAITS: no
   entry: 0 to 256; exit: nothing */
void soundSetMasterVolume(u32 volume) {
    if (volume > VOLUME_FULL) {
        volume = VOLUME_FULL;
    }
    MachineSoundLock();
    gSoundMasterVolume = volume;
    MachineSoundUnlock();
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
    MachineSoundLock();
    gSoundPlayer.voiceLimit = MIN(voices, gSoundPlayer.maxVoices);
    MachineSoundUnlock();
}

/* @implements 0x800031C0 us soundPlayerInit
   WHAT IT DOES: makes the sound player
   HOW: all states free, all volume groups full; joins the synthesizer's clients
   WAITS: no
   entry: how many sounds may have a voice at once; exit: the player runs */
void soundPlayerInit(s32 voices) {
    s32 i;
    ALEvent evt;

    gSoundPlayer.maxVoices = voices;
    gSoundPlayer.voiceLimit = voices;
    gSoundPlayer.frameTime = FRAME_TIME;
    alEvtqNew(&gSoundPlayer.evtq);
    gSoundList.head = NULL;
    gSoundList.tail = NULL;
    gSoundList.free = &gSoundStates[0];
    for (i = 0; i < STATES - 1; i++) {
        gSoundStates[i].next = &gSoundStates[i + 1];
    }
    gSoundStates[STATES - 1].next = NULL;
    for (i = 0; i < GROUPS; i++) {
        gSoundGroups[i] = GROUP_FULL;
    }
    gSoundPlayer.node.handler = soundPlayerHandler;
    gSoundPlayer.node.clientData = &gSoundPlayer;
    alSynAddPlayer(&gSoundPlayer.node);
    evt.type = SOUND_EVT_FRAME;
    alEvtqPostEvent(&gSoundPlayer.evtq, &evt, gSoundPlayer.frameTime);
    gSoundPlayer.nextDelta = alEvtqNextEvent(&gSoundPlayer.evtq, &gSoundPlayer.nextEvent);
}

/* @implements 0x800033C8 us soundPlayerHandler
   WHAT IT DOES: the synthesizer's call to the sound player: does all events due now
   HOW: the frame event only posts itself again
   WAITS: no
   entry: the player; exit: microseconds to the next event */
ALMicroTime soundPlayerHandler(void *node) {
    SoundPlayer *player;
    ALEvent evt;

    player = node;
    do {
        if (player->nextEvent.type == SOUND_EVT_FRAME) {
            evt.type = SOUND_EVT_FRAME;
            alEvtqPostEvent(&player->evtq, &evt, player->frameTime);
        } else {
            soundHandleEvent(player, &player->nextEvent);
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
void soundHandleEvent(SoundPlayer *player, ALEvent *event) {
    const ALSound *sound;
    const ALKeyMap *keyMap;
    SoundState *state;
    ALEvent evt;
    ALEvent nextEvt;
    u8 pan;
    s32 fx;
    s32 volume;
    ALMicroTime delta;
    s32 tooMany;
    s32 last;
    SoundState *next;
    u16 unused;
    u16 used;
    SoundState *victim;
    SoundState *again;
    ALEvent endEvt;
    s32 single;

    last = TRUE;
    state = NULL;
    next = NULL;
    do {
        if (next != NULL) {
            nextEvt.msg.sound.state = state;
            nextEvt.type = event->type;
            nextEvt.msg.sound.param.i = event->msg.sound.param.i;
            event = &nextEvt;
        }
        state = event->msg.sound.state;
        sound = state->sound;
        if (sound == NULL) {
            soundCountStates(&unused, &used);
            testPrint("Bad soundState: voices =%d, states free =%d, states busy =%d, type %d data %x\n", gSoundVoices, unused, used,
                      event->type, event->msg.sound.param.i);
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
                tooMany = gSoundVoices >= player->voiceLimit;
                if (tooMany && !(state->flags & SOUND_CHAINED)) {
                    if ((state->flags & SOUND_LOOPED) || state->retries > 0) {
                        state->phase = SOUND_WAITING;
                        state->retries--;
                        alEvtqPostEvent(&player->evtq, event, RETRY_TIME);
                        return;
                    }
                    victim = gSoundList.tail;
                    do {
                        if (victim->priority <= state->priority && victim->phase != SOUND_STOLEN) {
                            endEvt.type = SOUND_EVT_END;
                            endEvt.msg.sound.state = victim;
                            victim->phase = SOUND_STOLEN;
                            tooMany = FALSE;
                            alEvtqPostEvent(&player->evtq, &endEvt, STEAL_TIME);
                            alSynSetVol(&victim->voice, 0, STEAL_TIME);
                        }
                        victim = victim->prev;
                    } while (tooMany && victim != NULL);
                    if (!tooMany) {
                        state->retries = 2;
                        alEvtqPostEvent(&player->evtq, event, STEAL_TIME + 1);
                        return;
                    }
                    soundEnd(state);
                    return;
                }
                alSynAllocVoice(&state->voice, 1);
                state->flags |= SOUND_VOICED;
                alSynStartVoice(&state->voice, sound->wavetable);
                state->phase = SOUND_PLAYING;
                gSoundVoices++;
                delta = sound->envelope->attackTime / state->pitch / state->basePitch;
                volume = SOUND_VOLUME(sound->envelope->attackVolume);
                volume = (volume * gSoundMasterVolume) >> 8;
                alSynSetVol(&state->voice, 0, 0);
                alSynSetVol(&state->voice, volume, delta);
                pan = MIN(MAX(state->pan + sound->samplePan - AL_PAN_CENTER, 0), 127);
                synthSetPan(&state->voice, pan);
                alSynSetPitch(&state->voice, state->pitch * state->basePitch);
                fx = (state->fxMix + (keyMap->keyMax & 0xF)) * 8;
                fx = MIN(127, MAX(0, fx));
                alSynSetFXMix(&state->voice, fx);
                evt.type = SOUND_EVT_DECAY;
                evt.msg.sound.state = state;
                alEvtqPostEvent(&player->evtq, &evt,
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
                            alSynSetVol(&state->voice, 0, delta);
                            if (delta != 0) {
                                evt.type = SOUND_EVT_END;
                                evt.msg.sound.state = state;
                                alEvtqPostEvent(&player->evtq, &evt, delta);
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
                state->pan = event->msg.sound.param.i;
                if (state->phase == SOUND_PLAYING) {
                    pan = MIN(MAX(state->pan + sound->samplePan - AL_PAN_CENTER, 0), 127);
                    synthSetPan(&state->voice, pan);
                }
                break;
            case SOUND_EVT_PITCH:
                state->pitch = event->msg.sound.param.f;
                if (state->phase == SOUND_PLAYING) {
                    alSynSetPitch(&state->voice, state->pitch * state->basePitch);
                    if (state->flags & SOUND_SWEEP) {
                        soundPostSweep(state);
                    }
                }
                break;
            case SOUND_EVT_FXMIX:
                state->fxMix = event->msg.sound.param.i;
                if (state->phase == SOUND_PLAYING) {
                    fx = (state->fxMix + (keyMap->keyMax & 0xF)) * 8;
                    fx = MIN(127, MAX(0, fx));
                    alSynSetFXMix(&state->voice, fx);
                }
                break;
            case SOUND_EVT_VOLUME:
                state->volume = event->msg.sound.param.i;
                if (state->phase == SOUND_PLAYING) {
                    volume = SOUND_VOLUME(sound->envelope->decayVolume);
                    volume = (volume * gSoundMasterVolume) >> 8;
                    alSynSetVol(&state->voice, volume, AL_GAIN_CHANGE_TIME);
                }
                break;
            case SOUND_EVT_GROUP:
                if (state->phase == SOUND_PLAYING) {
                    delta = sound->envelope->releaseTime / state->basePitch / state->pitch;
                    volume = SOUND_VOLUME(sound->envelope->decayVolume);
                    volume = (volume * gSoundMasterVolume) >> 8;
                    alSynSetVol(&state->voice, volume, delta);
                }
                break;
            case SOUND_EVT_DECAY:
                if (!(state->flags & SOUND_LOOPED)) {
                    volume = SOUND_VOLUME(sound->envelope->decayVolume);
                    volume = (volume * gSoundMasterVolume) >> 8;
                    delta = sound->envelope->decayTime / state->basePitch / state->pitch;
                    alSynSetVol(&state->voice, volume, delta);
                    evt.type = SOUND_EVT_STOP;
                    evt.msg.sound.state = state;
                    alEvtqPostEvent(&player->evtq, &evt, delta);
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
                    again = soundStart(event->msg.sound.bank, event->msg.sound.param.i, state->handle);
                    if (again != NULL) {
                        soundSend(again, SOUND_EVT_VOLUME, state->volume);
                        soundSend(again, SOUND_EVT_PAN, state->pan);
                        soundSend(again, SOUND_EVT_FXMIX, state->fxMix);
                        soundSend(again, SOUND_EVT_PITCH, *(u32 *) &state->pitch);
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
        alSynStopVoice(&state->voice);
        alSynFreeVoice(&state->voice);
    }
    soundFreeState(state);
    soundRemoveEvents(&gSoundPlayer.evtq, state, ALL_EVENTS);
}

/* @implements 0x8000418C us soundPostSweep
   WHAT IT DOES: lets a sweeping sound change its pitch in the next frame
   HOW: posts a pitch event, the pitch times the key map's detune
   WAITS: no
   entry: the state; exit: nothing */
void soundPostSweep(SoundState *state) {
    ALEvent evt;
    f32 pitch;

    pitch = alCents2Ratio(state->sound->keyMap->detune) * state->pitch;
    evt.type = SOUND_EVT_PITCH;
    evt.msg.sound.state = state;
    evt.msg.sound.param.f = pitch;
    alEvtqPostEvent(&gSoundPlayer.evtq, &evt, RETRY_TIME);
}

/* @implements 0x800041FC us soundRemoveEvents
   WHAT IT DOES: takes a sound's events of some kinds out of the queue
   HOW: the time each waited is given to the one after it
   WAITS: no
   entry: the queue, the state, a bit for each kind; exit: nothing */
void soundRemoveEvents(ALEventQueue *evtq, SoundState *state, u16 types) {
    ALLink *node;
    ALLink *next;
    ALEventListItem *item;

    MachineSoundLock();
    for (node = evtq->allocList.next; node != NULL; node = next) {
        next = node->next;
        item = (ALEventListItem *) node;
        if (item->evt.type != SOUND_EVT_FRAME && item->evt.msg.sound.state == state && (item->evt.type & types)) {
            alEvtqRemove(evtq, item);
        }
    }
    MachineSoundUnlock();
}

/* @implements 0x800042CC us soundCountStates
   WHAT IT DOES: counts the sound states
   HOW: the free ones, the used ones, and the used ones again from the tail
   WAITS: no
   entry: where the first two go; exit: the third */
u16 soundCountStates(u16 *unused, u16 *used) {
    u16 usedCount;
    u16 unusedCount;
    u16 backCount;
    SoundState *head;
    SoundState *free;
    SoundState *tail;

    MachineSoundLock();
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
    MachineSoundUnlock();
    return backCount;
}

/* @implements 0x80004384 us soundNewState
   WHAT IT DOES: takes a free state for a sound
   HOW: puts it at the head of the used ones; its priority is 64, one more for a sound that loops
   WAITS: no
   entry: the sound; exit: the state, or NULL when none is free */
SoundState *soundNewState(const ALSound *sound) {
    SoundState *state;
    const ALKeyMap *keyMap;
    s32 looped;

    keyMap = sound->keyMap;
    MachineSoundLock();
    state = gSoundList.free;
    if (state != NULL) {
        gSoundList.free = state->next;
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
    MachineSoundUnlock();
    return state;
}

/* @implements 0x80004520 us soundFreeState
   WHAT IT DOES: gives a state back
   HOW: into the free ones; the owner's pointer is cleared if it still holds this sound
   WAITS: no
   entry: the state; exit: nothing */
void soundFreeState(SoundState *state) {
    if (state->prev != NULL) {
        state->prev->next = state->next;
    } else {
        gSoundList.head = state->next;
    }
    if (state->next != NULL) {
        state->next->prev = state->prev;
    } else {
        gSoundList.tail = state->prev;
    }
    state->prev = NULL;
    state->next = gSoundList.free;
    gSoundList.free = state;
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

/* Memory of the game's is given back: no sound that plays has its owner there any more, so nothing is
   written to it when the sound ends. The sounds themselves go on
   entry: the memory, its size */
void soundForget(const void *memory, size_t size) {
    const u8 *from;
    const u8 *owner;
    SoundState *state;

    from = memory;
    if (netRaceIsTicking()) {
        netSoundForget(memory, size);
        soundPointsForget(memory, size);
        return;
    }
    MachineSoundLock();
    for (state = gSoundList.head; state != NULL; state = state->next) {
        owner = (const u8 *) state->handle;
        if (owner >= from && owner < from + size) {
            state->handle = NULL;
        }
    }
    MachineSoundUnlock();
    soundForgetDelayed(memory, size);
    soundPointsForget(memory, size);
}

/* @implements 0x80004604 us soundSetPriority
   WHAT IT DOES: sets a sound's priority
   HOW: in its state
   WAITS: no
   entry: the state or NULL, the priority; exit: nothing */
void soundSetPriority(SoundState *state, u8 priority) {
    if (state != NULL && !netRaceIsTicking()) {
        MachineSoundLock();
        state->priority = priority;
        MachineSoundUnlock();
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
SoundState *soundStart(const ALBank *bank, s16 soundId, SoundState **handle) {
    return soundStartChain(bank, soundId, 0, handle);
}

/* @implements 0x80004668 us soundStartChain
   WHAT IT DOES: starts a sound of the bank and all that follow it
   HOW: a state for each, its PLAY event after the time its key map names; a chain with a marked
        sound posts one more event that starts it again from there
   WAITS: no
   entry: the bank, the sound from 1, a priority or 0, the owner's pointer; exit: the last state or NULL */
SoundState *soundStartChain(const ALBank *bank, s16 soundId, u8 priority, SoundState **handle) {
    const ALKeyMap *keyMap;
    SoundState *state;
    SoundState *last;
    const ALSound *sound;
    s16 chainId;
    s32 chainDelay;
    s32 delay;
    s32 total;
    ALEvent evt;

    last = NULL;
    chainId = 0;
    total = 0;
    if (soundId == 0) {
        return NULL;
    }
    MachineSoundLock();
    do {
        sound = bank->instArray[0]->soundArray[soundId - 1];
        state = soundNewState(sound);
        if (state != NULL) {
            evt.type = SOUND_EVT_PLAY;
            evt.msg.sound.state = state;
            delay = sound->keyMap->velocityMax * RETRY_TIME;
            if (priority != 0) {
                state->priority = priority;
            }
            if (state->flags & SOUND_CHAINED) {
                state->flags &= ~SOUND_CHAINED;
                alEvtqPostEvent(&gSoundPlayer.evtq, &evt, total + 1);
                chainDelay = delay + 1;
                chainId = soundId;
            } else {
                alEvtqPostEvent(&gSoundPlayer.evtq, &evt, delay + 1);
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
            ALEvent chainEvt;

            last->flags |= SOUND_CHAINED;
            chainEvt.type = SOUND_EVT_CHAIN;
            chainEvt.msg.sound.state = last;
            chainEvt.msg.sound.param.i = chainId;
            chainEvt.msg.sound.bank = bank;
            alEvtqPostEvent(&gSoundPlayer.evtq, &chainEvt, chainDelay);
        }
    }
    if (handle != NULL) {
        *handle = last;
    }
    MachineSoundUnlock();
    return last;
}

/* @implements 0x8000488C us soundStop
   WHAT IT DOES: lets a sound and its chain end
   HOW: with an event; it does not start again. A sound that ended while its owner looked gets none, or
        the next one in its state would have it
   WAITS: no
   entry: the state or NULL; exit: nothing */
void soundStop(SoundState *state) {
    ALEvent evt;

    if (netRaceIsTicking()) {
        netSoundStop(state);
        return;
    }
    evt.type = SOUND_EVT_RELEASE;
    evt.msg.sound.state = state;
    if (state != NULL) {
        MachineSoundLock();
        if (state->phase != SOUND_FREE) {
            state->flags &= ~SOUND_CHAINED;
            alEvtqPostEvent(&gSoundPlayer.evtq, &evt, 0);
        }
        MachineSoundUnlock();
    }
}

/* @implements 0x800048D8 us soundStopAll
   WHAT IT DOES: lets all sounds with some flags end
   HOW: an event for each
   WAITS: no
   entry: the flags they must all have; exit: nothing */
void soundStopAll(u8 flags) {
    ALEvent evt;
    SoundState *state;

    MachineSoundLock();
    for (state = gSoundList.head; state != NULL; state = state->next) {
        evt.type = SOUND_EVT_RELEASE;
        evt.msg.sound.state = state;
        if ((state->flags & flags) == flags) {
            state->flags &= ~SOUND_CHAINED;
            alEvtqPostEvent(&gSoundPlayer.evtq, &evt, 0);
        }
    }
    MachineSoundUnlock();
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
    if (netRaceIsTicking()) {
        netSoundStopLooped();
        return;
    }
    soundStopAll(SOUND_FIRST | SOUND_LOOPED);
}

/* @implements 0x800049F8 us soundSend
   WHAT IT DOES: changes a sound
   HOW: posts the event, unless the sound has just ended (soundStop)
   WAITS: no
   entry: the state or NULL, the SOUND_EVT_ kind, its value; exit: nothing */
void soundSend(SoundState *state, s16 type, u32 value) {
    ALEvent evt;

    if (netRaceIsTicking()) {
        netSoundSend(state, type, value);
        return;
    }
    evt.type = type;
    evt.msg.sound.state = state;
    evt.msg.sound.param.i = value;
    if (state != NULL) {
        MachineSoundLock();
        if (state->phase != SOUND_FREE) {
            alEvtqPostEvent(&gSoundPlayer.evtq, &evt, 0);
        }
        MachineSoundUnlock();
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
   HOW: every sound of the group gets an event
   WAITS: no
   entry: the group, 0 to 63, 0 to 32767; exit: nothing */
void soundSetGroupVolume(u8 group, u16 volume) {
    SoundState *state;
    ALEvent evt;

    MachineSoundLock();
    state = gSoundList.head;
    gSoundGroups[group] = volume;
    for (; state != NULL; state = state->next) {
        if ((state->sound->keyMap->keyMin & GROUP_MASK) == group) {
            evt.type = SOUND_EVT_GROUP;
            evt.msg.sound.state = state;
            alEvtqPostEvent(&gSoundPlayer.evtq, &evt, 0);
        }
    }
    MachineSoundUnlock();
}
