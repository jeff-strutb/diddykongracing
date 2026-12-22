# names1: racing, camera and level placeholders

140 of 145 are named: `config/us/symbols.d/names1.csv` (24) and `config/us/fields.d/names1.csv` (116).

Left, because nothing reads them: `cam_18` (racerInit stores 0) and `cam_3C` to `cam_3F` (racerInit
stores 255 in each).

One field, several uses; the name covers all of them or the main one
- `trickState` (racer_1D4), `trickRest` (racer_1D5): a plane's roll or loop and a hovercraft's spin.
- `airState` (racer_1E0): the plane's trick, the hovercraft's time in the air, the car's landing loudness.
- `markerOrLoopNode` (racer_15C): the marker of the genie's challenge, or the last node in a loop.
- `stickShake` (racer_1D1): when braking and while `stickShakeTime` runs.

Doubtful
- `infoNumber` (lvl_B0, lin_4): no caller of levelGetInfo4, so the meaning is unknown. 3600, given when
  there is no such level, may be a time.
- `gRacerTalkState` (D_8011D582): racersSpawn's file also stores 1 to spawn a racer without a new camera.
- `bossRaceGet` (func_80023568) also answers in the scene for which D_8011AD3C is 2.
- `itemPictureStill` (racer_170), `darkTime` (racer_206): read, but no code found that sets them.
- `gHoverCameraRisesFast` (D_8011D53C): read, but only 0 is stored.
- Stored and never read: `hoverFall`, `skidFrames`, `startVehicle`, `gStartBoostMark`, `gRacerUnusedStat`.
- `wheelY0` to `wheelZ3`, `wheelSurface1` to `3`, `lapTime1`, `lapTime2`: parts of lists that racer.h
  spells out. As arrays (`wheelPlaces`, `wheelSurfaces`, `lapTimes`) they would need no names.

Seen in passing, not changed
- Camera: velX is the height, velY and velZ are the way left in x and y; with `glideZ` they should be
  `height`, `glideX` and `glideY`.
- LevelHeader `vehiclesAllowed` is the one usual vehicle (levelGetVehicle, racerspawn.c); the bits of
  those allowed are `vehicleChoices` (lvl_4E).
- `hdr_4E` (tracks.csv) has the name of another field of ObjectHeader (`drawDistance`, 0x48).
