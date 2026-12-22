/* seqcommands.c: the game's own orders to a sequence player. Each goes in as a MIDI controller
 * event, so that the player takes it in its turn on the audio thread.
 */
#include "alibrary.h"

/* @implements 0x80063A90 us seqpSetLeastFxMix
   WHAT IT DOES: raises the effect mix of the notes of every channel that has less than this
   HOW: posts controller 95 at once
   WAITS: no
   entry: player, mix 0 to 127; exit: the event queued */
void seqpSetLeastFxMix(ALCSPlayer *seqp, u8 mix) {
    ALEvent evt;

    evt.type = AL_SEQP_MIDI_EVT;
    evt.msg.midi.ticks = 0;
    evt.msg.midi.status = AL_MIDI_CONTROL;
    evt.msg.midi.byte1 = AL_MIDI_LEAST_FXMIX_CTRL;
    evt.msg.midi.byte2 = mix;
    alEvtqPostEvent(&seqp->evtq, &evt, 0);
}

/* @implements 0x80063AF0 us seqpChannelOff
   WHAT IT DOES: silences a channel until it is turned on again
   HOW: posts controller 106 at once, with the channel as its value
   WAITS: no
   entry: player, channel; exit: the event queued */
void seqpChannelOff(ALCSPlayer *seqp, u8 chan) {
    ALEvent evt;

    evt.type = AL_SEQP_MIDI_EVT;
    evt.msg.midi.ticks = 0;
    evt.msg.midi.status = AL_MIDI_CONTROL;
    evt.msg.midi.byte1 = AL_MIDI_CHANNEL_OFF_CTRL;
    evt.msg.midi.byte2 = chan;
    alEvtqPostEvent(&seqp->evtq, &evt, 0);
}

/* @implements 0x80063B44 us seqpChannelOn
   WHAT IT DOES: lets a channel sound again
   HOW: posts controller 108 at once, with the channel as its value
   WAITS: no
   entry: player, channel; exit: the event queued */
void seqpChannelOn(ALCSPlayer *seqp, u8 chan) {
    ALEvent evt;

    evt.type = AL_SEQP_MIDI_EVT;
    evt.msg.midi.ticks = 0;
    evt.msg.midi.status = AL_MIDI_CONTROL;
    evt.msg.midi.byte1 = AL_MIDI_CHANNEL_ON_CTRL;
    evt.msg.midi.byte2 = chan;
    alEvtqPostEvent(&seqp->evtq, &evt, 0);
}

/* @implements 0x80063BA0 us seqpSetChannelFade
   WHAT IT DOES: sets a channel's fade, the game's volume on top of the tune's own
   HOW: posts controller 8 on that channel at once
   WAITS: no
   entry: player, channel, fade 0 to 127; exit: the event queued */
void seqpSetChannelFade(ALCSPlayer *seqp, u8 chan, u8 fade) {
    ALEvent evt;

    evt.type = AL_SEQP_MIDI_EVT;
    evt.msg.midi.ticks = 0;
    evt.msg.midi.status = chan | AL_MIDI_CONTROL;
    evt.msg.midi.byte1 = AL_MIDI_FADE_CTRL;
    evt.msg.midi.byte2 = fade;
    alEvtqPostEvent(&seqp->evtq, &evt, 0);
}

/* @implements 0x80063C00 us seqpGetChannelFade
   WHAT IT DOES: a channel's fade
   HOW: reads it, so an order still queued is not in it
   WAITS: no
   entry: player, channel; exit: 0 to 127 */
u8 seqpGetChannelFade(ALCSPlayer *seqp, u8 chan) {
    return seqp->chanState[chan].fade;
}
