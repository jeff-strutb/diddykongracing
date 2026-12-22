# Handover: synth

Files, all 45 functions of the lots seqplayer, seqcommands, sndplayer, reverb and synth:

| File | Functions | Byte exact |
|---|---|---|
| src/audio/seqplayer.c | 8 | 6 |
| src/audio/seqcommands.c | 5 | 5 |
| src/audio/fxpull.c (lot sndplayer) | 10 | 10 |
| src/audio/synthfilters.c (lot reverb) | 8 | 8 |
| src/audio/synthdriver.c | 14 | 14 |

`include/alibrary.h` holds the audio microcode commands, the filters' parameter numbers, the MIDI
numbers and the calls between these files. The compiler flags are the game's usual ones.

## Not byte exact

- 0x80062B00 seqpHandleMidi: 22 of 827 words, all of them the same loads and stores with two
  compiler temporaries exchanged (sp+80 and sp+88: the voice's address and the channel's offset).
  The behaviour check says THIN, 23% of the code run, no difference; the word comparison shows every
  other instruction to be the ROM's.
- 0x80063A34 seqpSetTempo: 1 of 21 words, the two operands of one multiplication exchanged. EQUAL.

## Facts for other areas

- `include/audio.h` lacks two bytes the ROM uses. ALOscEvent has the channel (u8) at 0x08, set for
  vibrato events only. ALChanState has at 0x11 the volume the tune asked for last (u8); `vol` at 0x09
  is that times `fade` / 127. Until they are added there, `alibrary.h` has views of both
  (ALChanOscEvent, ALChanVolumes).
- The game's own controllers: 8 fade, 95 least effect mix (`csp_36`), 106 channel off, 108 channel on.
- Controller 95 looks like a slip of the original: a channel with a lower mix gets its stored mix set
  to 0 while its sounding voices get the new value. Kept.
- The synthesizer has two effect buses, `fxType[2]` and `params[2]` in ALSynConfig. Every voice starts
  on bus 0; synthSetVoiceBus moves it. The effects' memory comes from func_80070C9C, not from the
  audio heap.
- synthNew never sets PVoice.auxBus: it relies on the audio heap being cleared.
- 0x80065BEC and 0x80065C38 (audio/voicestart.c) belong to this code by subject: the pan for the kind of
  output, and the start of a voice with all its parameters (an ALStartParamAlt).
- config/us/symbols.d/synth.csv also names the audio library calls these files make, with the names of
  audio.h.
