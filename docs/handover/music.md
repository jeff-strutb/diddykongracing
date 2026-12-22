# music: the game's sound, from the audio thread to the engines of the racers

Files: `src/audio/music.c` (71 functions, 66 byte exact), `audiomgr.c` (9, 5), `soundplayer.c` (24, 20),
`audiolines.c` (21, 14), `seqvoice.c` (16, 16), `vehiclesound.c` (12, 7): 153 written, 128 byte exact. Also
`include/audio.h`, `config/us/symbols.d/music.csv`, `config/us/fields.d/music.csv`.
## Not byte exact, and why

- Same code in other registers, or a few words in another order: `musicSetVolume`, `musicSetMasterVolume`,
  `soundSetAllGroupVolumes`, `soundPlay`, `soundPlayerInit`, `soundNewState`, `soundSetGroupVolume`,
  `vehicleSoundPlane`, `logNatural`. In `audioDma` two locals are swapped on the stack; `vehicleSoundCar` has a frame
  16 bytes too large.
- `soundSetVolumeOf`: one word short. `audioFrameDone`: the ROM forms the address of a global twice.
- `audioManagerInit`, `soundHandleEvent`, `audioLinesReset`, `audioLinesUpdate`, `audioLinesDraw`, `audioLineAdd`,
  `reverbLineAdd`, `reverbLineLevel`, `vehicleSoundNew`, `vehicleSoundsUpdate`: same steps, other length; the compiler
  keeps other values in registers.
- `audioBuildFrame`, `lineNearest`: changed after the last diff, still not exact; what is left was not looked at.
## The checker

The 25 that are not exact: EQUAL 23, THIN 1, NORUN 1, DIVERGENT 0.
- `soundSetVolumeOf` (THIN, 84%): the rest is the conversion of a byte below zero, which cannot be.
- `reverbLineLevel` (NORUN): on made-up memory the search never ends. Run from 300 lines made to hold together, in
  a copy outside the repository that only adds the inputs, it is EQUAL (300 runs, 91%).
## The original's faults, kept

- `audioDma` with no free buffer gives an old one, whatever it holds. `audioLineIsWhole` and `reverbLineIsWhole`
  compare x, x + 1 and x + 2, not x, y and z. `reverbLineLevel` runs past the points when the place is on no piece.
- One loop in `vehiclesound.c` that is meant for two engine sounds does the first only; the other racers' pan is
  taken from the first camera's direction. More are named in the headers ("The original's fault").
## Facts for others

- `include/audio.h` has the library's types and the game's. Not as in the usual library: `ALChanState` is 20 bytes,
  with `fade` at 0x10 and `tuneVol` at 0x11 (vol = tuneVol * fade / 127), and `ALOscEvent` has `chan` at 0x08. The views
  `ALChanOscEvent` and `ALChanVolumes` in `alibrary.h` say the same and could go.
- `Racer.racer_118` is the racer's `VehicleSound`, from `vehicleSoundNew`; `vehicleSoundFree` clears it.
- `racer_185` is the boost's time; the engines use at most 10 of it. The volume and pitch curves of an engine have
  five steps, read from the asset by vehicle and character.
- Sound numbers are places in `gSoundTable`, tunes in `gMusicTable`; the number the library gets is `soundId` in there.
- The handle a caller passes to `soundPlay` is cleared when the sound ends: it must live as long as the sound.
- The compiler turns `x / 8.0f` into a multiplication but leaves `x / 8` alone: where the ROM divides, write the integer.
