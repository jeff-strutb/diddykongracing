# main09: lots main-35 to main-38

Files under `src/ds/`: `racing/` racerWorld, trackSpeed, target, tuning, racerFiles; `system/` stateMachine, sceneKinds, game, freeze,
gameScene; `saves/` records, progress, saveGame, playTime; `drawing/` partSprite, tilePixel; `objects/` noisyProp, guideArrow,
looseBalloon; `effects/` greyPuff, explosion; `tracks/trackTable`; `menus/` savingSign, characterInfo. Headers: `game.h`, `gamescene.h`,
`random.h`. Names of data: `config/ds/symbols.d/main09.csv`.

341 functions, all written: 327 exact, the other 14 EQUAL in `equiv.py`. No known difference in behaviour. Not exact:

- `racerPutBack` (6 halfwords), `spriteBaseSet` (2), `spritePartSet` (49): the ROM's stack is 4, 128 and 112 bytes larger and never used.
- `racerHitWall` (11), `racerRubWall` (5), `tilePixel` (9), `gameDrawCharacters` (3), `saveGameIn` (9): order or registers of a few lines.
- `gameSwapCharacter` (54): the ROM reads the player's character again after the loop. `gameKeepRecords` (86): -1 made on each pass.
- `gameTakeTuning` (103): pointer to the source worked out in place. `gameBeforeSleep` (52): address of the null state taken twice.
- `saveUnpackGame` (20), `savePackGame` (13): the ROM keeps 20C in a register for two offsets.

## Structures

- `game.h`: GameState 8B8 at 020D0C04 (one structure; loops go through its parts by their own names: gameOptions, gameChoices, gameSlots,
  gameNames), GameOptions 20C, Tuning 14, RacerChoice 48, RaceTimes 1C, GameProgress 518 at 020D14BC, Records 400, PlayTime 24.
- `gamescene.h`: GameScene 28, eight virtual functions. SceneMaker 10 (vt_02098BE8), a list at 020D2464; `sceneMake(number)`.
- StateMachine 20 (vt_0209815C), target mark (vt_02098134), NoisyProp (vt_02098174), GreyPuff D8 (vt_02098BF4), GuideArrow 198
  (vt_02098C44), LooseBalloon BC (vt_02098C8C), Explosion A0 (vt_02098CCC), SaveState 4C at 020D2418.

## Facts others need

- `MATH_Rand32` of `nitro.h` with a known limit is 3 halfwords off everywhere. `randomBelow` in `random.h` is exact for a known limit:
  it returns early for 0 and takes `(s64) (r->x >> 32) * (s64) max`.
- A structure with three s16 in a structure of their own (Vec16) is copied with `ldrh / strh`, single s16 fields with `ldrsh`.
- `mov r1, r4 / ldr r0, [r4, 0x20] / adds r1, 0x20 / ldr r0, [r1, 4]`: a local pointer, `const Vec *pos = &racer->pos;`. An inline
  function that is given the address does not give it.
- `now = 0` for a pointer to a member loads `__ptmf_null` (0209313C). An overlay's number is an address: `(u32) overlayBootId`.

## Formats

- Saved files begin with a word 30000 + size. Kind 7, a game (328 bytes, three at most): GameOptions, then the first 28 and the next F0 bytes
  of GameProgress. Kind 8, common (DC8, one): language, Records, DWCUserData with friends. Kind 2: recorded voices.
- Records: u16 totals and laps by track (28), vehicle (3) and way round (2), a holder byte for each.
- Track table 0209873C, 37 rows: world and five scenes (race, coins, third, time trial, race for coins). 0208CF7C: vehicles by track.
