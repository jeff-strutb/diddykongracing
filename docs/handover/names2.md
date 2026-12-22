# names2: names for the list build/names/two.txt (objects)

169 of 176 are named, in `config/us/symbols.d/names2.csv` and `config/us/fields.d/names2.csv`.

## Left, because nothing reads them

- `D_8011AD5C`, `D_8011AD60`: only objectsReset writes them, with 0.
- `D_8011AE88`: only objectsReset and objectsFlushFreed write it, with 0.
- `bna_0`, `mag_0`, `sln_8`: only set to 0. `wlk_18`: only set to -1 when the warden starts to talk.

## Doubtful

- `gBossRace` (`D_8011AD3C`) is also 2 while racersSpawn makes the six racers of a scene.
- `wardenIsCalled`, `wardenCallSet`: the value is also 1 ("leave camera and opacity as they are").
- `gSharedSecondView`: the effect (view 1 is drawn) is clear, the reason is read from raceUpdatePlaces.
- `colourChecked` (`wbe_8`): tested against the number of colours but the balloon takes another field.
- `gVehicleChangeRacer`, `balloonsCopy` (`door_11`) and `zeros` (`map_4`) are written and never read.
- The empty functions are called `...Nothing` as in the menus; what they were is not known.

## Wrong in the sources, not changed

- `kinds.h`, LineSound and LineSoundEntry: audioLineAdd takes `soundId` as the type, `range` as the sound,
  `corner` as the least volume and `line` as the volume. So the true ones are named `lineIndex`,
  `pointIndex` and `hearingRange`; better `line`, `point`, `range` once the others are put right.
- shadingSet, shadingSetLevel: the parameters `yaw` and `roll` have each other's names.
- `hdr_4E` is the true draw distance (trackObjectInView). The member now called `drawDistance`, at 0x48,
  is the highest place of the water effect (shadows.c) and stands in the way of that name.
- tajchallenge.c: the flag at 0x8011ADD5 is read by the doors, not by "the music kind". racerspawn.c, 0x8000E1CC:
  the test is that the level allows any vehicle at all, not that its vehicle is not the car.
- RacerEntry is declared twice, in `objectparts.h` and `racercar.h`, with different member names.
