/* seqcommands.c: the orders to a sequence player, the library's and the game's own. Each goes in as an
 * event, so that the player takes it in its turn on the mixer's thread.
 */
#include "game.h"
#include "alibrary.h"

/* The library's: a player is given a tune to play */
void alCSPSetSeq(ALCSPlayer *seqp, ALCSeq *seq) {
    ALEvent evt;

    evt.type = AL_SEQP_SEQ_EVT;
    evt.msg.spseq.seq = seq;
    alEvtqPostEvent(&seqp->evtq, &evt, 0);
}

/* The library's: a player is given its instruments */
void alCSPSetBank(ALCSPlayer *seqp, const ALBank *bank) {
    ALEvent evt;

    evt.type = AL_SEQP_BANK_EVT;
    evt.msg.spbank.bank = bank;
    alEvtqPostEvent(&seqp->evtq, &evt, 0);
}

/* The library's: a player sets out */
void alCSPPlay(ALCSPlayer *seqp) {
    ALEvent evt;

    evt.type = AL_SEQP_PLAY_EVT;
    alEvtqPostEvent(&seqp->evtq, &evt, 0);
}

/* The library's: a player lets its notes go and stops */
void alCSPStop(ALCSPlayer *seqp) {
    ALEvent evt;

    evt.type = AL_SEQP_STOPPING_EVT;
    alEvtqPostEvent(&seqp->evtq, &evt, 0);
}

/* The library's: AL_STOPPED, AL_PLAYING or AL_STOPPING */
s32 alCSPGetState(ALCSPlayer *seqp) {
    return seqp->state;
}

/* The library's: sets a player's volume, 0 to 32767 */
void alCSPSetVol(ALCSPlayer *seqp, s16 vol) {
    ALEvent evt;

    evt.type = AL_SEQP_VOL_EVT;
    evt.msg.spvol.vol = vol;
    alEvtqPostEvent(&seqp->evtq, &evt, 0);
}

/* The library's: microseconds of a quarter note, 0 without a tune */
s32 alCSPGetTempo(ALCSPlayer *seqp) {
    s32 tempo;

    MachineSoundLock();
    tempo = seqp->target != NULL ? (s32) ((f32) seqp->uspt / seqp->target->qnpt) : 0;
    MachineSoundUnlock();
    return tempo;
}

/* The library's: sets the microseconds of a quarter note, by the event a tune does it with */
void alCSPSetTempo(ALCSPlayer *seqp, s32 tempo) {
    ALEvent evt;

    evt.type = AL_SEQP_META_EVT;
    evt.msg.tempo.ticks = 0;
    evt.msg.tempo.status = AL_MIDI_META;
    evt.msg.tempo.type = AL_MIDI_META_TEMPO;
    evt.msg.tempo.byte1 = tempo >> 16;
    evt.msg.tempo.byte2 = tempo >> 8;
    evt.msg.tempo.byte3 = tempo;
    alEvtqPostEvent(&seqp->evtq, &evt, 0);
}

/* a controller of a channel, at once */
static void controlPost(ALCSPlayer *seqp, u8 chan, u8 control, u8 value) {
    ALEvent evt;

    evt.type = AL_SEQP_MIDI_EVT;
    evt.msg.midi.ticks = 0;
    evt.msg.midi.status = chan | AL_MIDI_CONTROL;
    evt.msg.midi.byte1 = control;
    evt.msg.midi.byte2 = value;
    evt.msg.midi.duration = 0;
    alEvtqPostEvent(&seqp->evtq, &evt, 0);
}

/* The library's: sets the place of a channel between left and right, 0 to 127 */
void alCSPSetChlPan(ALCSPlayer *seqp, u8 chan, u8 pan) {
    controlPost(seqp, chan, AL_MIDI_PAN_CTRL, pan);
}

/* The library's: sets a channel's volume, 0 to 127 */
void alCSPSetChlVol(ALCSPlayer *seqp, u8 chan, u8 vol) {
    controlPost(seqp, chan, AL_MIDI_VOLUME_CTRL, vol);
}

/* The library's: a channel's volume; an order still queued is not in it */
u8 alCSPGetChlVol(ALCSPlayer *seqp, u8 chan) {
    return seqp->chanState[chan].vol;
}

/* The library's: a channel's effect mix */
u8 alCSPGetChlFXMix(ALCSPlayer *seqp, u8 chan) {
    return seqp->chanState[chan].fxmix;
}

/* @implements 0x80063A90 us seqpSetLeastFxMix
   WHAT IT DOES: raises the effect mix of the notes of every channel that has less than this
   HOW: posts controller 95 at once
   WAITS: no
   entry: player, mix 0 to 127; exit: the event queued */
void seqpSetLeastFxMix(ALCSPlayer *seqp, u8 mix) {
    controlPost(seqp, 0, AL_MIDI_LEAST_FXMIX_CTRL, mix);
}

/* @implements 0x80063AF0 us seqpChannelOff
   WHAT IT DOES: silences a channel until it is turned on again
   HOW: posts controller 106 at once, with the channel as its value
   WAITS: no
   entry: player, channel; exit: the event queued */
void seqpChannelOff(ALCSPlayer *seqp, u8 chan) {
    controlPost(seqp, 0, AL_MIDI_CHANNEL_OFF_CTRL, chan);
}

/* @implements 0x80063B44 us seqpChannelOn
   WHAT IT DOES: lets a channel sound again
   HOW: posts controller 108 at once, with the channel as its value
   WAITS: no
   entry: player, channel; exit: the event queued */
void seqpChannelOn(ALCSPlayer *seqp, u8 chan) {
    controlPost(seqp, 0, AL_MIDI_CHANNEL_ON_CTRL, chan);
}

/* @implements 0x80063BA0 us seqpSetChannelFade
   WHAT IT DOES: sets a channel's fade, the game's volume on top of the tune's own
   HOW: posts controller 8 on that channel at once
   WAITS: no
   entry: player, channel, fade 0 to 127; exit: the event queued */
void seqpSetChannelFade(ALCSPlayer *seqp, u8 chan, u8 fade) {
    controlPost(seqp, chan, AL_MIDI_FADE_CTRL, fade);
}

/* @implements 0x80063C00 us seqpGetChannelFade
   WHAT IT DOES: a channel's fade
   HOW: reads it, so an order still queued is not in it
   WAITS: no
   entry: player, channel; exit: 0 to 127 */
u8 seqpGetChannelFade(ALCSPlayer *seqp, u8 chan) {
    return seqp->chanState[chan].fade;
}
