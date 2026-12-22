# menuC: after the races, trophies, ghosts, credits, talks, menu state (menu11 to menu16)

111 functions, 0x80092E94 to 0x8009ECD0, all written in full. 87 are byte exact, 24 are not.
Files in src/menus (exact of all): trackvehicle 2/3, pausemenu 3/5, postrace 5/8, racetally 2/4,
nameentry 5/7, trophyrace 4/5, trophyrankings 2/6, ghostmenu 4/6, cutscenemenu 4/4, credits 3/4,
menustate 21/22, menuassets 6/9, dialoguemenus 15/17, menusettings 11/11.
Header: include/menuscreens.h (texts, shared globals, prototypes).

Behaviour check of the 24: EQUAL 23, THIN 1, none DIVERGENT.
- THIN postRaceDraw, 87%. Not run: the compiler's own traps after divisions, and the question
  QUIT GAME from 0x800953DC on, which was compared through the listing: the same but for registers.

Not exact, and why
- One or a few words of order or register: menuNextLevel, postRaceSetMessage, postRaceInit,
  raceTallyLoop, trophyRoundInit, trackVehicleDraw.
- Registers only, same length when last compared: pauseMenuLoop, postRaceDraw, ghostMenuSort.
- creditsLoop: the ROM keeps isLevels and the address of gMenuCounter in registers.
- ghostMenuDraw: the ROM keeps the constant 4 in a register and counts the outline of the name by j.
- pauseMenuDraw: the ROM leaves the width on the stack. menuTextureLoad: it keeps its argument in a3.
- nameTrim: ours copies each letter once more. raceTallyDraw: the ROM loads 1.0 a second time.
- The others: frame size or registers, the causes are not known.
- The .diff files are from the second grading; small corrections came after it and were only checked
  with equiv.py and counted by lots.py tag.

Shared headers changed, sizes kept: MenuSprite 0x1A to 0x1F are bytes (0x1D a model's frame of
animation); the last argument of func_80078AB8 is s32; RacerSetup 0x00 is s32, the points in a trophy race.

Facts for others
- File 18 lists every menu picture: top two bits 11 texture, 10 sprite, 01 object, 00 model.
- func_8009CFEC(n) runs a talk: 0 Taj, 2 TT, 3 the text box, 4 trophy race, 5 boss again.
  Taj answers 0x80 with a vehicle, 0x40 with a challenge, 3 or 4 to go.
- D_800DF4D8, D_800DF4DC, D_800DF4E0 and the array D_800DF4E4 are s8.
- func_8009ABD8 takes a list of cutscenes of three bytes, lists end with -1 and stand one after another.
- D_800E0FE8 is the world of the trophy race, 0 outside one; D_800E0FEC its round, 0 to 3.
- D_800E0624 and D_800E0710 are flat arrays, three entries to a vehicle and to a world.

The game's own bugs, kept
- menuModelDraw compares a batch's texture number, a u8, with -1, so 255 is never taken as none.
- trophyRankingsInit counts three lines and sets two; trophyRankingsLoop can read the place unset.
