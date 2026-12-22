/* synthdriver.c: the synthesizer: makes the chain of filters, lets its players run up to the frame's
 * end and has the chain write the frame's audio commands. The game gave it two effect buses and lets
 * a voice move from one to the other.
 */
#include "alibrary.h"

s32 bootPan(s32 pan);     /* the pan for the kind of output chosen */

ALParam *synthAllocParam(void);
void synthFreeParam(ALParam *param);
void synthCollectVoices(ALSynth *drvr);
void synthRetireVoice(ALSynth *drvr, PVoice *pvoice);
s32 synthTimeToSamplesRaw(ALSynth *drvr, s32 micros);
s32 synthTimeToSamples(ALSynth *drvr, s32 micros);
s32 synthNextPlayer(ALSynth *drvr, ALPlayer **client);

/* @implements 0x80065130 us synthNew
   WHAT IT DOES: makes the synthesizer
   HOW: every voice is a decoder, a resampler and an envelope mixer in a row; all feed the first
   effect bus, the buses feed the main bus, that the save filter
   WAITS: no
   entry: the synthesizer, its configuration; exit: the synthesizer, its voices free */
void synthNew(ALSynth *drvr, ALSynConfig *c) {
    s32 i;
    PVoice *pv;
    PVoice *pvoices;
    ALHeap *hp = c->heap;
    ALSave *save;
    ALFilter **sources;
    ALParam *params;
    ALParam *paramPtr;

    drvr->head = NULL;
    drvr->numPVoices = c->maxPVoices;
    drvr->curSamples = 0;
    drvr->paramSamples = 0;
    drvr->outputRate = c->outputRate;
    drvr->maxOutSamples = AL_MAX_RSP_SAMPLES;
    drvr->dma = (ALDMANew) c->dmaproc;

    save = alHeapAlloc(hp, 1, sizeof(ALSave));
    synthSaveNew(save);
    drvr->outputFilter = (ALFilter *) save;

    drvr->auxBus = alHeapAlloc(hp, AUX_BUSES, sizeof(ALAuxBus));
    drvr->maxAuxBusses = AUX_BUSES;
    sources = alHeapAlloc(hp, c->maxPVoices, sizeof(ALFilter *));
    synthAuxBusNew(&drvr->auxBus[0], sources, c->maxPVoices);
    sources = alHeapAlloc(hp, c->maxPVoices, sizeof(ALFilter *));
    synthAuxBusNew(&drvr->auxBus[1], sources, c->maxPVoices);

    drvr->mainBus = alHeapAlloc(hp, 1, sizeof(ALMainBus));
    sources = alHeapAlloc(hp, c->maxPVoices, sizeof(ALFilter *));
    synthMainBusNew(drvr->mainBus, sources, c->maxPVoices);

    for (i = 0; i < AUX_BUSES; i++) {
        if (c->fxType[i] != AL_FX_NONE) {
            synthAllocFx(drvr, i, c, hp);
        } else {
            alMainBusParam(drvr->mainBus, AL_FILTER_ADD_SOURCE, &drvr->auxBus[i]);
        }
    }

    drvr->pFreeList.next = NULL;
    drvr->pFreeList.prev = NULL;
    drvr->pLameList.next = NULL;
    drvr->pLameList.prev = NULL;
    drvr->pAllocList.next = NULL;
    drvr->pAllocList.prev = NULL;

    pvoices = alHeapAlloc(hp, c->maxPVoices, sizeof(PVoice));
    for (i = 0; i < c->maxPVoices; i++) {
        pv = &pvoices[i];
        alLink((ALLink *) pv, &drvr->pFreeList);
        pv->vvoice = NULL;
        synthLoadNew(&pv->decoder, drvr->dma, hp);
        alLoadParam(&pv->decoder, AL_FILTER_SET_SOURCE, NULL);
        synthResampleNew(&pv->resampler, hp);
        alResampleParam(&pv->resampler, AL_FILTER_SET_SOURCE, &pv->decoder);
        synthEnvMixerNew(&pv->envmixer, hp);
        alEnvmixerParam(&pv->envmixer, AL_FILTER_SET_SOURCE, &pv->resampler);
        synthAuxBusParam(drvr->auxBus, AL_FILTER_ADD_SOURCE, &pv->envmixer);
        pv->channelKnob = (ALFilter *) &pv->envmixer;
    }
    alSaveParam(save, AL_FILTER_SET_SOURCE, drvr->mainBus);

    params = alHeapAlloc(hp, c->maxUpdates, sizeof(ALParam));
    drvr->paramList = NULL;
    for (i = 0; i < c->maxUpdates; i++) {
        paramPtr = &params[i];
        paramPtr->next = drvr->paramList;
        drvr->paramList = paramPtr;
    }
    drvr->heap = hp;
}

/* @implements 0x80065494 us synthFrame
   WHAT IT DOES: writes the audio commands that make the next samples
   HOW: first every player whose turn falls in this frame runs, the earliest first; then the chain
   of filters is asked for the samples, 160 at most at a time
   WAITS: no
   entry: the list, where its length goes, the samples' place, how many; exit: the list's end */
Acmd *synthFrame(Acmd *cmdList, s32 *cmdLen, s16 *outBuf, s32 outLen) {
    ALPlayer *client;
    ALFilter *output;
    ALSynth *drvr = &alGlobals->drvr;
    s16 tmp = 0;
    Acmd *cmdlEnd = cmdList;
    Acmd *cmdPtr;
    s32 nOut;
    s16 *lOutBuf = outBuf;

    if (drvr->head == NULL) {
        *cmdLen = 0;
        return cmdList;
    }

    for (drvr->paramSamples = synthNextPlayer(drvr, &client); drvr->paramSamples - drvr->curSamples < outLen;
         drvr->paramSamples = synthNextPlayer(drvr, &client)) {
        drvr->paramSamples &= ~0xF;
        client->samplesLeft += synthTimeToSamplesRaw(drvr, (*client->handler)(client));
    }
    drvr->paramSamples &= ~0xF;

    while (outLen > 0) {
        nOut = MIN(drvr->maxOutSamples, outLen);
        cmdPtr = cmdlEnd;
        aSegment(cmdPtr++, 0, 0);
        output = drvr->outputFilter;
        (*output->setParam)(output, AL_FILTER_SET_DRAM, lOutBuf);
        cmdlEnd = (*output->handler)(output, &tmp, nOut, drvr->curSamples, cmdPtr);
        outLen -= nOut;
        lOutBuf += nOut << 1;
        drvr->curSamples += nOut;
    }
    *cmdLen = (s32) (cmdlEnd - cmdList);
    synthCollectVoices(drvr);
    return cmdlEnd;
}

/* @implements 0x80065668 us synthAllocParam
   WHAT IT DOES: takes a free update
   HOW: the first of the list
   WAITS: no
   entry: nothing; exit: the update or NULL */
ALParam *synthAllocParam(void) {
    ALParam *update = NULL;
    ALSynth *drvr = &alGlobals->drvr;

    if (drvr->paramList != NULL) {
        update = drvr->paramList;
        drvr->paramList = drvr->paramList->next;
        update->next = NULL;
    }
    return update;
}

/* @implements 0x8006569C us synthFreeParam
   WHAT IT DOES: gives an update back
   HOW: in front of the list
   WAITS: no
   entry: the update; exit: the list */
void synthFreeParam(ALParam *param) {
    ALSynth *drvr = &alGlobals->drvr;

    param->next = drvr->paramList;
    drvr->paramList = param;
}

/* @implements 0x800656BC us synthCollectVoices
   WHAT IT DOES: frees the voices given back during the frame
   HOW: moves each from the list of the retired to that of the free
   WAITS: no
   entry: the synthesizer; exit: its lists */
void synthCollectVoices(ALSynth *drvr) {
    ALLink *dl;

    while ((dl = drvr->pLameList.next) != NULL) {
        alUnlink(dl);
        alLink(dl, &drvr->pFreeList);
    }
}

/* @implements 0x8006571C us synthRetireVoice
   WHAT IT DOES: takes a voice out of use; it is free after the frame
   HOW: into the list of the retired
   WAITS: no
   entry: the synthesizer, the voice; exit: its lists */
void synthRetireVoice(ALSynth *drvr, PVoice *pvoice) {
    alUnlink((ALLink *) pvoice);
    alLink((ALLink *) pvoice, &drvr->pLameList);
}

/* @implements 0x80065754 us synthTimeToSamplesRaw
   WHAT IT DOES: microseconds as samples
   HOW: by the output rate, to the nearest
   WAITS: no
   entry: the synthesizer, microseconds; exit: samples */
s32 synthTimeToSamplesRaw(ALSynth *drvr, s32 micros) {
    f32 tmp;

    tmp = (f32) micros * drvr->outputRate / 1000000.0 + 0.5;
    return (s32) tmp;
}

/* @implements 0x800657C4 us synthTimeToSamples
   WHAT IT DOES: microseconds as samples, in the microcode's steps
   HOW: down to a multiple of 16
   WAITS: no
   entry: the synthesizer, microseconds; exit: samples */
s32 synthTimeToSamples(ALSynth *drvr, s32 micros) {
    return synthTimeToSamplesRaw(drvr, micros) & ~0xF;
}

/* @implements 0x800657EC us synthNextPlayer
   WHAT IT DOES: finds the player whose turn comes first
   HOW: the least samples from now; with no player at all it would read address 16
   WAITS: no
   entry: the synthesizer, where the player goes; exit: the sample of its turn */
s32 synthNextPlayer(ALSynth *drvr, ALPlayer **client) {
    ALMicroTime delta = 0x7FFFFFFF;
    ALPlayer *cl;

    *client = NULL;
    for (cl = drvr->head; cl != NULL; cl = cl->next) {
        if (cl->samplesLeft - drvr->curSamples < delta) {
            *client = cl;
            delta = cl->samplesLeft - drvr->curSamples;
        }
    }
    return (*client)->samplesLeft;
}

/* @implements 0x80065860 us synthAllocFx
   WHAT IT DOES: puts an effect between an effect bus and the main bus
   HOW: the bus feeds the effect, the effect the main bus
   WAITS: no
   entry: the synthesizer, the bus, its configuration, the heap; exit: the effect */
void *synthAllocFx(ALSynth *drvr, s16 bus, ALSynConfig *c, ALHeap *hp) {
    fxNew(&drvr->auxBus[bus].fx[0], c, bus, hp);
    fxParam(&drvr->auxBus[bus].fx[0], AL_FILTER_SET_SOURCE, &drvr->auxBus[bus]);
    alMainBusParam(drvr->mainBus, AL_FILTER_ADD_SOURCE, &drvr->auxBus[bus].fx[0]);
    return &drvr->auxBus[bus].fx[0];
}

/* @implements 0x80065900 us synthAuxBusPull
   WHAT IT DOES: makes the audio commands of one effect bus
   HOW: clears the bus's two sides, then every voice that feeds it adds itself
   WAITS: no
   entry: the bus, output, samples, their number so far, the list; exit: the list's end */
Acmd *synthAuxBusPull(void *filter, s16 *outp, s32 outCount, s32 sampleOffset, Acmd *p) {
    Acmd *ptr = p;
    ALAuxBus *m = (ALAuxBus *) filter;
    ALFilter **sources = m->sources;
    s32 i;

    aClearBuffer(ptr++, AL_AUX_L_OUT, outCount << 1);
    aClearBuffer(ptr++, AL_AUX_R_OUT, outCount << 1);
    for (i = 0; i < m->sourceCount; i++) {
        ptr = (*sources[i]->handler)(sources[i], outp, outCount, sampleOffset, ptr);
    }
    return ptr;
}

/* @implements 0x800659D4 us synthAuxBusParam
   WHAT IT DOES: adds a filter to those that feed an effect bus, or takes one out
   HOW: taking out is the game's own: the last one moves into the gap
   WAITS: no
   entry: the bus, AL_FILTER_ADD_SOURCE or AL_FILTER_REMOVE_SOURCE, the filter; exit: 0 */
s32 synthAuxBusParam(void *filter, s32 paramID, void *param) {
    ALAuxBus *m = (ALAuxBus *) filter;
    ALFilter **sources = m->sources;
    s32 i;

    switch (paramID) {
        case AL_FILTER_ADD_SOURCE:
            sources[m->sourceCount] = (ALFilter *) param;
            m->sourceCount++;
            break;
        case AL_FILTER_REMOVE_SOURCE:
            for (i = 0; i < m->sourceCount; i++) {
                if ((ALFilter *) param == sources[i]) {
                    m->sourceCount--;
                    sources[i] = sources[m->sourceCount];
                }
            }
            break;
    }
    return 0;
}

/* @implements 0x80065A80 us synthSetVoiceBus
   WHAT IT DOES: moves a voice to an effect bus
   HOW: its envelope mixer leaves one bus's sources and joins the other's
   WAITS: no
   entry: the synthesizer, the voice, the bus; exit: the buses' sources */
void synthSetVoiceBus(ALSynth *drvr, PVoice *pvoice, s16 bus) {
    if (bus != pvoice->auxBus) {
        synthAuxBusParam(&drvr->auxBus[pvoice->auxBus], AL_FILTER_REMOVE_SOURCE, &pvoice->envmixer);
        synthAuxBusParam(&drvr->auxBus[bus], AL_FILTER_ADD_SOURCE, &pvoice->envmixer);
        pvoice->auxBus = bus;
    }
}

/* @implements 0x80065B20 us synthSetPan
   WHAT IT DOES: sets a voice's pan
   HOW: an update for its envelope mixer, with the pan made fit for the kind of output; nothing
   happens without a physical voice or a free update
   WAITS: no
   entry: the synthesizer, the voice, pan 0 to 127; exit: the update queued */
void synthSetPan(ALSynth *drvr, ALVoice *voice, u8 pan) {
    ALParam *update;

    if (voice->pvoice != NULL) {
        update = synthAllocParam();
        if (update != NULL) {
            update->delta = drvr->paramSamples + voice->pvoice->offset;
            update->type = AL_FILTER_SET_PAN;
            update->data.i = bootPan(pan);
            update->next = NULL;
            (*voice->pvoice->channelKnob->setParam)(voice->pvoice->channelKnob, AL_FILTER_ADD_UPDATE, update);
        }
    }
}
