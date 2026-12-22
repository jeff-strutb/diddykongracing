/* compactseq.c: reads a tune in the compact form, as the audio library did: 16 tracks, each a stream of
 * times and MIDI events. A part of a track that repeats an earlier one is told by how far back it
 * began and its length.
 */
#include "game.h"
#include "alibrary.h"

#define REPEAT 0xFE             /* a part heard before follows: its distance back and length; twice, the byte itself */
#define FOR_EVER 0xFF

/* a track's next byte */
static u8 trackByte(ALCSeq *seq, s32 track) {
    u8 byte;
    u8 *at;
    s32 back;

    if (seq->curBULen[track] == 0) {
        at = seq->curLoc[track];
        byte = *at++;
        if (byte != REPEAT) {
            seq->curLoc[track] = at;
            return byte;
        }
        if (*at == REPEAT) {
            seq->curLoc[track] = at + 1;
            return byte;
        }
        back = (at[0] << 8) + at[1];
        seq->curBULen[track] = at[2];
        seq->curLoc[track] = at + 3;
        seq->curBUPtr[track] = at - 1 - back;
    }
    byte = *seq->curBUPtr[track]++;
    seq->curBULen[track]--;
    return byte;
}

/* a number of as many bytes as it needs, 7 bits in each, the first the highest */
static u32 trackNumber(ALCSeq *seq, s32 track) {
    u32 number;
    u8 byte;

    number = 0;
    do {
        byte = trackByte(seq, track);
        number = (number << 7) + (byte & 0x7F);
    } while (byte & 0x80);
    return number;
}

/* The library's: makes a tune ready to be read from its start
   entry: the reader, the tune as the pack has it, the copy of its bytes that is to be read */
void alCSeqNew(ALCSeq *seq, const ALSequence *tune, u8 *bytes) {
    s32 i;

    seq->validTracks = 0;
    seq->lastDeltaTicks = 0;
    seq->lastTicks = 0;
    seq->deltaFlag = TRUE;
    for (i = 0; i < AL_CHANNELS; i++) {
        seq->lastStatus[i] = 0;
        seq->curBUPtr[i] = NULL;
        seq->curBULen[i] = 0;
        if (tune->trackOffset[i] != 0) {
            seq->validTracks |= 1 << i;
            seq->curLoc[i] = bytes + tune->trackOffset[i];
            seq->evtDeltaTicks[i] = trackNumber(seq, i);
        } else {
            seq->curLoc[i] = NULL;
        }
    }
    seq->qnpt = 1.0 / (f32) tune->division;
}

/* the track whose event comes first, all times counted from the last event read; -1 when all ended */
static s32 trackNext(ALCSeq *seq) {
    s32 i;
    s32 track;
    u32 first;

    track = -1;
    first = 0xFFFFFFFF;
    for (i = 0; i < AL_CHANNELS; i++) {
        if (seq->validTracks & (1 << i)) {
            if (seq->deltaFlag) {
                seq->evtDeltaTicks[i] -= seq->lastDeltaTicks;
            }
            if (seq->evtDeltaTicks[i] < first) {
                first = seq->evtDeltaTicks[i];
                track = i;
            }
        }
    }
    seq->deltaFlag = FALSE;
    return track;
}

/* The library's: gives the ticks until the tune's next event
   exit: 0 when it has ended */
s32 alCSeqNextDelta(ALCSeq *seq, s32 *deltaTicks) {
    s32 track;

    track = trackNext(seq);
    if (track < 0) {
        return FALSE;
    }
    *deltaTicks = seq->evtDeltaTicks[track];
    return TRUE;
}

/* The library's: reads the tune's next event. A loop counts its turns down in the tune itself
   entry: the reader, where the event goes */
void alCSeqNextEvent(ALCSeq *seq, ALEvent *evt) {
    s32 track;
    u32 ticks;
    u8 status;
    u8 type;
    u8 *at;

    track = trackNext(seq);
    if (track < 0) {
        evt->type = AL_SEQ_END_EVT;
        return;
    }
    ticks = seq->evtDeltaTicks[track];
    status = trackByte(seq, track);
    if (status == AL_MIDI_META) {
        type = trackByte(seq, track);
        switch (type) {
            case AL_MIDI_META_TEMPO:
                evt->type = AL_TEMPO_EVT;
                evt->msg.tempo.ticks = ticks;
                evt->msg.tempo.status = status;
                evt->msg.tempo.type = type;
                evt->msg.tempo.byte1 = trackByte(seq, track);
                evt->msg.tempo.byte2 = trackByte(seq, track);
                evt->msg.tempo.byte3 = trackByte(seq, track);
                seq->lastStatus[track] = 0;
                break;
            case AL_MIDI_META_TRACK_END:
                seq->validTracks ^= 1 << track;
                evt->type = seq->validTracks != 0 ? AL_TRACK_END : AL_SEQ_END_EVT;
                break;
            case AL_MIDI_META_LOOP_END:
                /* its turns, those left of them, and in four bytes how far back it goes */
                evt->type = AL_CSP_LOOPEND;
                at = seq->curLoc[track];
                seq->curLoc[track] = at + 6;
                if (at[1] == 0) {
                    at[1] = at[0];
                } else {
                    if (at[1] != FOR_EVER) {
                        at[1]--;
                    }
                    seq->curLoc[track] -= at[2] << 24 | at[3] << 16 | at[4] << 8 | at[5];
                }
                seq->lastStatus[track] = 0;
                break;
            case AL_MIDI_META_LOOP_START:
                trackByte(seq, track);
                trackByte(seq, track);
                seq->lastStatus[track] = 0;
                evt->type = AL_CSP_LOOPSTART;
                break;
            default:
                evt->type = AL_CSP_LOOPSTART;   /* nothing to do either */
                break;
        }
    } else {
        evt->type = AL_SEQ_MIDI_EVT;
        evt->msg.midi.ticks = ticks;
        evt->msg.midi.byte2 = 0;
        evt->msg.midi.duration = 0;
        if (status & 0x80) {
            evt->msg.midi.status = status;
            evt->msg.midi.byte1 = trackByte(seq, track);
            seq->lastStatus[track] = status;
        } else {
            /* the last status goes on */
            evt->msg.midi.status = seq->lastStatus[track];
            evt->msg.midi.byte1 = status;
        }
        type = evt->msg.midi.status & AL_MIDI_STATUS_MASK;
        if (type != AL_MIDI_PROGRAM && type != AL_MIDI_CHANNEL_PRESSURE) {
            evt->msg.midi.byte2 = trackByte(seq, track);
            if (type == AL_MIDI_NOTE_ON) {
                evt->msg.midi.duration = trackNumber(seq, track);
            }
        }
    }
    seq->lastTicks += ticks;
    seq->lastDeltaTicks = ticks;
    if (seq->validTracks & (1 << track)) {
        seq->evtDeltaTicks[track] += trackNumber(seq, track);
    }
    seq->deltaFlag = TRUE;
}
