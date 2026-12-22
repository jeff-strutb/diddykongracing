# What is open

77 functions do not compile to the ROM's own words yet. "Differ" counts the words that are not the
ROM's at the same place, so one word too many or too few makes everything behind it count. "Checked" is
the behaviour check: yes, or how much of the code its runs reached when that is under 90%. It found no
difference in any of them. Numbers such as 2.30 are the ranks the compiler gives a value when it hands
out registers.

## src/audio/soundplayer.c

| Function | Differ | Words | Checked | What is known |
|---|---:|---:|---|---|
| soundHandleEvent | 74 | 807 (here 808) | yes | `started` in the CHAIN case must keep s0. The register costs 50.00 and the range saves 50.00; each join of paths adds 0.25. Fewer `else`, a shared `return`, joined tests: no. |

## src/audio/vehiclesound.c

| Function | Differ | Words | Checked | What is known |
|---|---:|---:|---|---|
| vehicleSoundCar | 4 | 685 | yes | Home of `i * 2` is 92(sp), here 96. |
| vehicleSoundsUpdate | 11 | 1004 | yes | Slot must be a0, otherVolume a1, best a2 (here a2, a0, a1). Slot saves 230 over 4 blocks (57.5), the others 210 over 3 (70): slot needs one more use inside the loop, or one block less. No form found that leaves the code alone. |

## src/drawing/font.c

| Function | Differ | Words | Checked | What is known |
|---|---:|---:|---|---|
| fontDrawText | 49 | 511 | yes | `loaded` (1.50) ranks under `width` (1.92), ROM the other way. |
| textPutNumber | 1 | 40 | yes | `bne v0,s1`, ROM `bne s1,v0`; `u8`, `char` and the plain expression add a copy. |

## src/drawing/framecopy.c

| Function | Differ | Words | Checked | What is known |
|---|---:|---:|---|---|
| viewDrawWideBars | 116 | 120 (here 122) | yes | The ROM takes two temporaries for each bar. |

## src/drawing/rcp.c

| Function | Differ | Words | Checked | What is known |
|---|---:|---:|---|---|
| texturesDrawScaled | 27 | 401 | yes | Only the frame: five hidden words fewer between the locals and the spill. |

## src/effects/emitters.c

| Function | Differ | Words | Checked | What is known |
|---|---:|---:|---|---|
| emittersUpdateRacer | 4 | 330 | yes | The 256 at 0x4C8 and the shift at 0x4E0 have t5 and t6 exchanged. |

## src/effects/rain.c

| Function | Differ | Words | Checked | What is known |
|---|---:|---:|---|---|
| rainDrawLayer | 251 | 362 (here 363) | yes | One `lui` too many for `gRainCorners`. The ROM groups it as if rain.c and lensflare.c were one file with the values of the table written in it; tables of ROM values are not kept here. |

## src/effects/weather.c

| Function | Differ | Words | Checked | What is known |
|---|---:|---:|---|---|
| snowMakeSway | 24 | 74 | yes | `move s3,s1`, then narrowed in place. Unsigned turn, unsigned angle and a cast do not give the copy either. |

## src/menus/dialoguemenus.c

| Function | Differ | Words | Checked | What is known |
|---|---:|---:|---|---|
| dialogueTT | 20 | 549 | yes | Right if menuSpritesLoad returned s32, but that breaks trophyRankingsInit. |

## src/menus/fileselect.c

| Function | Differ | Words | Checked | What is known |
|---|---:|---:|---|---|
| fileSelectDraw | 32 | 545 | yes | Order of the loads; `(gFilePanels + i)->x` cures it but splits the panels' address. |

## src/menus/ghostmenu.c

| Function | Differ | Words | Checked | What is known |
|---|---:|---:|---|---|
| ghostMenuDraw | 202 | 594 (here 593) | yes | `rows` keeps v0 at the loop's end, in the ROM only its home. |

## src/menus/menupanel.c

| Function | Differ | Words | Checked | What is known |
|---|---:|---:|---|---|
| menuPanelMake | 13 | 402 | yes | Something holds a0 where the texture products are made; not found. |
| menuDrawBorder | 36 | 226 | yes | `side` (5.46) ranks over `y` (4.62), ROM the other way. |

## src/menus/paklist.c

| Function | Differ | Words | Checked | What is known |
|---|---:|---:|---|---|
| pakCheckInit | 38 | 70 (here 71) | yes | `gTitleLogo[1]` and `[2]` share one `lui` in the ROM; the array has starting values there and is not defined here. |
| pakListDraw | 99 | 477 | yes | Address of "~" used twice, so v0; the ROM uses it once and copies the register. |

## src/menus/paklistinput.c

| Function | Differ | Words | Checked | What is known |
|---|---:|---:|---|---|
| pakListLoop | 243 | 318 (here 319) | yes | Buttons (5.40) under stickX (5.50), ROM the other way; the rest follows. |

## src/menus/pausemenu.c

| Function | Differ | Words | Checked | What is known |
|---|---:|---:|---|---|
| pauseMenuDraw | 77 | 268 | yes | `u32 top` keeps `top` in s1 as the ROM does, but then `&gMenuConfirm` gets no register. |

## src/menus/racehuddraw.c

| Function | Differ | Words | Checked | What is known |
|---|---:|---:|---|---|
| hudDrawAll | 678 | 2014 (here 2012) | yes | `beq 1; nop; b end` at the map test. dialogueLoop has that shape from `return 0`, where the arm holds a statement. |

## src/menus/racehudfinish.c

| Function | Differ | Words | Checked | What is known |
|---|---:|---:|---|---|
| hudDrawFinish | 18 | 728 | yes | `updateRate * 13` (2.33) ranks over `move` (2.25), ROM the other way. |

## src/menus/racehudmodes.c

| Function | Differ | Words | Checked | What is known |
|---|---:|---:|---|---|
| hudDrawBananaChallenge | 106 | 120 (here 116) | yes | Racer in s0, ROM a3 with a home. |

## src/menus/titlescreen.c

| Function | Differ | Words | Checked | What is known |
|---|---:|---:|---|---|
| titleInit | 80 | 144 (here 145) | yes | One `lui` too many: `gTitleLogo` has starting values in the ROM and is not defined here. |

## src/menus/trackselect.c

| Function | Differ | Words | Checked | What is known |
|---|---:|---:|---|---|
| trackSelectInit | 220 | 539 (here 574) | yes | Loop over four tracks unrolled. Two separate tests of the flags stop it, but the ROM has one; `continue`, locals for level and flags do not. |
| trackBackgroundDraw | 4 | 271 | yes | The search for the first strip runs in v0, in the ROM in s0. |
| trackSelectInput | 84 | 368 | yes | The picture's lower edge is t3 in the ROM; every local for it is folded away. |

## src/objects/actorpath.c

| Function | Differ | Words | Checked | What is known |
|---|---:|---:|---|---|
| actorUpdate | 63 | 1819 | yes | s4 and s5 exchanged (`first` 2.267, `count` 2.283), and one spill place. |
| actorPlace | 2 | 976 | yes | The spilled index lies at 84(sp), ROM 76. Two more expressions must be numbered before it. Other orders of the sum, two steps, `index` set later: the same or worse. |

## src/objects/kinds/butterfly.c

| Function | Differ | Words | Checked | What is known |
|---|---:|---:|---|---|
| butterflyUpdate | 8 | 911 | yes | The ROM has the `lui at` of the first 1.6f above the branch. `lift = 0.1f` before the product, and the test on one line, change nothing. |

## src/objects/kinds/goldenballoon.c

| Function | Differ | Words | Checked | What is known |
|---|---:|---:|---|---|
| goldenBalloonUpdate | 74 | 196 | yes | The ROM has state in v0, the bit in a1 and the 1 of KIND_RACER in a2: a block ends between `courseFlags \|= bit` and soundPlayAt, and 1 is used once more. That looks like a test that left no code; no text of the ROM stands for one, so nothing was written. |

## src/objects/kinds/parkwarden.c

| Function | Differ | Words | Checked | What is known |
|---|---:|---:|---|---|
| wardenLoop | 13 | 1603 | yes | `smoke = TRUE` loads its 1 after the next call's arguments; on one line with the call it is worse (17), a u8 local for the volume too (158). |

## src/objects/lights.c

| Function | Differ | Words | Checked | What is known |
|---|---:|---:|---|---|
| lightsInit | 1 | 61 | yes | A typed first pointer is worse (8). |

## src/objects/mapentries.c

| Function | Differ | Words | Checked | What is known |
|---|---:|---:|---|---|
| mapReplaceEntry | 2 | 63 | yes | `beqz` at 0x58, ROM 0x5C behind the `addu` of `to`. `stop = end` before the test gives 5. |

## src/objects/models.c

| Function | Differ | Words | Checked | What is known |
|---|---:|---:|---|---|
| modelMakePlanes | 32 | 485 | yes | next a0, k a1, end a3: next must come before k (1500 and 2050). The first plane in next, first or a local of its own does not do it. |
| modelMakeNormals | 85 | 723 (here 725) | yes | The model stays in t2 from 0xA08 to the store of the normals; here the range is cut at the last loop. |

## src/objects/objectcollision.c

| Function | Differ | Words | Checked | What is known |
|---|---:|---:|---|---|
| objectCollidePair | 604 | 718 (here 715) | yes | moveX and moveZ are only in memory in the ROM. Its float temporaries run f6 f4 f8 f10 from the first line on, here f6 f10 f4 f8. |
| objectHitModels | 221 | 433 (here 435) | yes | j = 0 moves up to the end of the third loop, in the ROM it stops before the test of gRacersJustSpawned. `j = k = 0` and a local for the instance made it 224 and are out again. |
| modelPushCorners | 253 | 279 (here 286) | yes | v0 to a3 and t0 to t5 are the ROM's now, and the differences are worked out where they are set. Left: the distance to the new place must be coloured before the constant 4 (f22, f24), b in f26; the frame is 8 too large, the start places are read from memory at the loop's top. |

## src/objects/objectfree.c

| Function | Differ | Words | Checked | What is known |
|---|---:|---:|---|---|
| objectsFlushFreed | 8 | 88 | yes | `i` and `i * 4` tie; the ROM gives s2 to the second. Eight forms, none turns it. |

## src/objects/objectspawn.c

| Function | Differ | Words | Checked | What is known |
|---|---:|---:|---|---|
| objectInitParts | 63 | 74 (here 73) | yes | The ROM stores the count twice from v0. A second store written out is dropped or brings a load the ROM has not. |

## src/objects/racefinish.c

| Function | Differ | Words | Checked | What is known |
|---|---:|---:|---|---|
| raceUpdatePlaces | 2 | 1012 | 78% | `sh` of the camera's mode at 0xCE0, ROM 0xCE4. A local for the camera puts the store right but moves the spill place of t2 from 68 to 64 (10 words). Line breaks change nothing. |

## src/objects/racerspawn.c

| Function | Differ | Words | Checked | What is known |
|---|---:|---:|---|---|
| racersSpawn | 688 | 1293 (here 1291) | yes | One use of `vehicle` less turns s7 and s8 (shown by reading `racer->vehicle` again: 1293 words, 401 differ), but that adds a load where the ROM uses s8, so it was not kept. `vehicleBefore = racer->vehicle = vehicle` gives a frame 8 too large (713). Also open: raceType in a0 over the loop, the hidden frame word below raceType, `li s1,1` in the delay slot at 0x89C. |

## src/objects/racetimes.c

| Function | Differ | Words | Checked | What is known |
|---|---:|---:|---|---|
| timesUpdateRecords | 7 | 265 | yes | a0 and a1 changed over. A pointer to the record gives 7, 19 or 26. |

## src/racing/car.c

| Function | Differ | Words | Checked | What is known |
|---|---:|---:|---|---|
| carUpdate | 3 | 984 | yes | bodyYaw is in a1 in the ROM, a2 here: a second value made from gRacerSurfaceSound holds a1 in the same block. |
| carDrive | 36 | 1496 | yes | Drag and grip have f14 and f16 swapped, and their stack places with them. Drag ranks 2.30, grip 2.45; the ROM decides drag first. Cause not found. |
| carFly | 2 | 447 | yes | At 0x4C8 the `li t3,1` of `floating = TRUE` stands one place before the ROM's; moving the statement does nothing. |

## src/racing/computerdriver.c

| Function | Differ | Words | Checked | What is known |
|---|---:|---:|---|---|
| racerAiPlan | 655 | 1131 (here 1132) | 88% | 7 must be coloured before the chances (v0, here ra), and the rank must have a3 before `ahead`. One `nop` too many at 0xE14. |
| racerAiBattle | 10 | 811 | 88% | floor (1.67) before the floors of the two entries (2.00). floor used in the random call, for the zone or in the last loop does not raise it. |
| racerAiEggs | 97 | 618 | 89% | racer s5 before obj s6 (9.20 and 9.48); progress v0, score v1; kind = 0 moves up too far, also when it is a local of its own. |
| racerAiRace | 32 | 567 | yes | Shift v0 before the switch's value (2.00 and 2.50). Read only. |

## src/racing/hovercraft.c

| Function | Differ | Words | Checked | What is known |
|---|---:|---:|---|---|
| hoverFloat | 18 | 173 | yes | groundRoll and pitch are in v1 and the angle in a0 in the ROM; seven forms tried in all, none nearer. |

## src/racing/planeupdate.c

| Function | Differ | Words | Checked | What is known |
|---|---:|---:|---|---|
| planeUpdate | 1 | 2627 | yes | 0x82C, `playerIndex == -1`: ROM `bne v1,v0`, here `bne v0,v1`. Only the order of the two is wrong; nine forms tried. |

## src/racing/racerai.c

| Function | Differ | Words | Checked | What is known |
|---|---:|---:|---|---|
| racerSlideAlong | 113 | 657 | yes | The loop over `pass` leaves a block at its exit and pathX, Y, Z are placed there in f0, f14, f16. As `do { } while (pass < 2)` they come into passing registers as in the ROM, but then `wanted` takes f30 from updateRateF and dx, dy change places (415, two words short); put back. |

## src/racing/racerpath.c

| Function | Differ | Words | Checked | What is known |
|---|---:|---:|---|---|
| racerPathPoint | 2 | 98 | yes | nextCheckpoint has a second use in the ROM that left no code. The text test of racerFollowPath makes it exact too, but the ROM has that text only once. A local for it is worse (19). |

## src/saves/controllerpak.c

| Function | Differ | Words | Checked | What is known |
|---|---:|---:|---|---|
| pakInit | 61 | 114 | 68% | -1 and 4 are in s7 and s8, here s5 and `&gPaks`; `while`, `!=` and one chained -1: no. |

## src/saves/savefile.c

| Function | Differ | Words | Checked | What is known |
|---|---:|---:|---|---|
| timesPack | 145 | 234 (here 232) | yes | Branch round a branch at `count >= 48`; `continue`, `else`, test in the `for` header: no. |

## src/system/crash.c

| Function | Differ | Words | Checked | What is known |
|---|---:|---:|---|---|
| crashSaveMemory | 75 | 150 | 84% | The ROM takes three more t registers between `cause` and the loop; a loop over the notes and other orders are worse. |

## src/system/game.c

| Function | Differ | Words | Checked | What is known |
|---|---:|---:|---|---|
| gameStateLoadTimes | 36 | 137 (here 135) | yes | Two dead `addiu a2,24`; a row local or an index local stops the unrolling. |
| buffersMake | 166 | 175 (here 173) | yes | Size and players tie for s0; in the ROM size wins. |

## src/system/joypad.c

| Function | Differ | Words | Checked | What is known |
|---|---:|---:|---|---|
| joypadInit | 10 | 46 | 82% | Pattern in v0, here t6; six more forms tried. |

## src/system/memory.c

| Function | Differ | Words | Checked | What is known |
|---|---:|---:|---|---|
| memInit | 4 | 18 | yes | Place of `addiu a0`; three forms of the size tried. |
| memAllocAt | 11 | 110 | yes | The ROM has slot->data in a0 and a copy in v0 for the subtraction. A local `data` gives the copy but turns the other registers (41 words). |
| memCountColours | 14 | 96 (here 95) | yes | `move v0,zero` before the last loop is missing: its counter is dropped here. |

## src/system/print.c

| Function | Differ | Words | Checked | What is known |
|---|---:|---:|---|---|
| printFormatList | 149 | 1298 | 79% | Length and frame as the ROM; the t row is off from 0x7D0, a0 and a1 exchanged from 0x88C. First other instruction: the '0' at 0x808 is in v0 here, t9 in the ROM. |

## src/system/romload.c

| Function | Differ | Words | Checked | What is known |
|---|---:|---:|---|---|
| romLoadPacked | 17 | 67 (here 68) | yes | `subu a1` straight into the argument, here by v0. The table's entry and the file are one variable. |

## src/system/sched.c

| Function | Differ | Words | Checked | What is known |
|---|---:|---:|---|---|
| schedRspDone | 2 | 134 | yes | Order of `move v0,t1` and `sw t0`. |

## src/tracks/blockplanes.c

| Function | Differ | Words | Checked | What is known |
|---|---:|---:|---|---|
| blockBuildPlanes | 409 | 439 (here 447) | yes | In the ROM a block ends between y2 and z2 of the edge plane, here between x2 and y2, so y0 goes to the stack besides z0. |

## src/tracks/blocks.c

| Function | Differ | Words | Checked | What is known |
|---|---:|---:|---|---|
| blockDraw | 130 | 296 | yes | From 0x1B8 the ROM reads `block` into a temporary (t3), here into a2; all later temporaries are one off. |
| trackObjectInView | 12 | 192 | yes | `past` must stay in f14, here it goes into its use (f4); then b is f14, a f0, c f2, d f12. One variable for `past` and b: 14. |

## src/tracks/heights.c

| Function | Differ | Words | Checked | What is known |
|---|---:|---:|---|---|
| surfaceHeightsAt | 9 | 562 | yes | Constant 10 in s3 and surface in s2, here exchanged. At 0x5FC `addu a3,v0,t0` has the count first; two other forms of the address are worse. |

## src/tracks/sky.c

| Function | Differ | Words | Checked | What is known |
|---|---:|---:|---|---|
| skyDrawPlane | 538 | 602 (here 588) | yes | The ROM holds `along + along` in f16 and has one step in f0 for u and v. `unknown[2]` only fills the frame. |
| skyDrawColours | 53 | 150 | yes | The ROM's first block of the vertices ends before vertex[1].z, here after vertex[1].b: 7 more reads of locals are needed before that. Stepped pointers 58, an index 99, chained assignments 108; put back. |

## src/tracks/trackcamera.c

| Function | Differ | Words | Checked | What is known |
|---|---:|---:|---|---|
| trackCameraBehindWall | 13 | 224 | yes | Facet a0 and camera a1, here exchanged (20 and 40); the camera's z at 92(sp), here 88; `li a3,1` for behind, here a copy of t1. An unsigned behind moves the `li` to turned instead. |

## src/tracks/transitionflags.c

| Function | Differ | Words | Checked | What is known |
|---|---:|---:|---|---|
| transitionActive | 6 | 19 | yes | The ROM keeps the result in v0 to the end and has no last `move v0,v1`. `!= 0` round the whole gives the loads in v0. Local, steps, `return active = ...`: 13. |

## src/tracks/void.c

| Function | Differ | Words | Checked | What is known |
|---|---:|---:|---|---|
| voidAddBlock | 163 | 505 | yes | The ROM holds acrossX, acrossZ and both sums in registers (f0, f14, f2, f12) and reads the sums back from the array. A loop 499, two locals for the sums 280 (three words short), an index 163; put back. |

## src/tracks/waves.c

| Function | Differ | Words | Checked | What is known |
|---|---:|---:|---|---|
| waveHeightAt | 379 | 698 (here 699) | yes | Keeps the address of the last depth over the swell call, the ROM only the index. `gWaveDepths[phase + 1]` gives the ROM's words there but no fewer differences. |

## src/tracks/wavetriangles.c

| Function | Differ | Words | Checked | What is known |
|---|---:|---:|---|---|
| waveTrianglesIn | 2 | 629 | yes | One spill place, 148 for the ROM's 144: one more expression must be met before `far + 1`. |
