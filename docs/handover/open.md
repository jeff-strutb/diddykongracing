# What is open

60 functions do not compile to the ROM's own words yet. "Differ" counts the words that are not the ROM's
at the same place, so one word too many or too few makes everything behind it count. "Checked" is the
behaviour check: yes, or how much of the code its runs reached when that is under 90%. It found no
difference in any of them. "Later" is what was tried last, with the words that differed then. Numbers
such as 2.30 are the ranks the compiler gives a value when it hands out registers.

## src/audio/vehiclesound.c

| Function | Differ | Words | Checked | What is known |
|---|---:|---:|---|---|
| vehicleSoundCar | 4 | 685 | yes | Home of `i * 2` is 92(sp), here 96. Later: A local for the random number (once, or both times) puts `i * 2` right against the frame, which is then 8 too large: 33. |
| vehicleSoundsUpdate | 11 | 1004 | yes | Slot must be a0, otherVolume a1, best a2 (here a2, a0, a1). Slot saves 230 over 4 blocks (57.5), the others 210 over 3 (70): slot needs one more use inside the loop, or one block less. No form found that leaves the code alone. Later: Nested tests 11; slot set in the `for` header 12; `louder -=` 11. |

## src/drawing/font.c

| Function | Differ | Words | Checked | What is known |
|---|---:|---:|---|---|
| fontDrawText | 49 | 511 | yes | `loaded` (1.50) ranks under `width` (1.92), ROM the other way. Later: Loaded is decided after width, the ROM the other way; page pointers v1 for a1. |

## src/drawing/framecopy.c

| Function | Differ | Words | Checked | What is known |
|---|---:|---:|---|---|
| viewDrawWideBars | 116 | 120 (here 122) | yes | The ROM takes two temporaries for each bar. Later: Two moves too many. `<< 2 & 0xFFFF` lines up 115 words, but has two `andi` for the moves (115). |

## src/drawing/rcp.c

| Function | Differ | Words | Checked | What is known |
|---|---:|---:|---|---|
| texturesDrawScaled | 27 | 401 | yes | Only the frame: five hidden words fewer between the locals and the spill. Later: Frame 192, ROM 176; two t registers too many before the screen's width. |

## src/effects/rain.c

| Function | Differ | Words | Checked | What is known |
|---|---:|---:|---|---|
| rainDrawLayer | 251 | 362 (here 363) | yes | One `lui` too many for `gRainCorners`. The ROM groups it as if rain.c and lensflare.c were one file with the values of the table written in it; tables of ROM values are not kept here. |

## src/menus/fileselect.c

| Function | Differ | Words | Checked | What is known |
|---|---:|---:|---|---|
| fileSelectDraw | 32 | 545 | yes | Order of the loads; `(gFilePanels + i)->x` cures it but splits the panels' address. Later: Frame 8 too large, layout and panel loaded in the other order. Turning the sums round changes nothing; leaving out `text` or `colour` makes the code too short. |

## src/menus/ghostmenu.c

| Function | Differ | Words | Checked | What is known |
|---|---:|---:|---|---|
| ghostMenuDraw | 202 | 594 (here 593) | yes | `rows` keeps v0 at the loop's end, in the ROM only its home. Later: `rows` gets v0 at the end of the loop; the ROM leaves it on the stack. |

## src/menus/menupanel.c

| Function | Differ | Words | Checked | What is known |
|---|---:|---:|---|---|
| menuPanelMake | 13 | 402 | yes | Something holds a0 where the texture products are made; not found. Later: The ROM has &u in a0 already in the block of the products. |
| menuDrawBorder | 36 | 226 | yes | `side` (5.46) ranks over `y` (4.62), ROM the other way. Later: `side` ranks above `y` (71 to 60, over 13 blocks). `uly += height; uly--;` lifts y to 70, but is one word short. |

## src/menus/paklist.c

| Function | Differ | Words | Checked | What is known |
|---|---:|---:|---|---|
| pakCheckInit | 38 | 70 (here 71) | yes | `gTitleLogo[1]` and `[2]` share one `lui` in the ROM; the array has starting values there and is not defined here. |

## src/menus/paklistinput.c

| Function | Differ | Words | Checked | What is known |
|---|---:|---:|---|---|
| pakListLoop | 243 | 318 (here 319) | yes | Buttons (5.40) under stickX (5.50), ROM the other way; the rest follows. Later: stickX ranks above buttons (5.50 to 5.40); one more use of buttons would turn it. |

## src/menus/racehuddraw.c

| Function | Differ | Words | Checked | What is known |
|---|---:|---:|---|---|
| hudDrawAll | 678 | 2014 (here 2012) | yes | 1999 words are equal when lined up. The map test is `beq; nop; b end` in the ROM, `bne` here; `switch` in every order was tried. One `addiu` out of place. |

## src/menus/racehudfinish.c

| Function | Differ | Words | Checked | What is known |
|---|---:|---:|---|---|
| hudDrawFinish | 18 | 728 | yes | `updateRate * 13` (2.33) ranks over `move` (2.25), ROM the other way. Later: Product in t7, copied to a0 and v1. Nine forms, none better. |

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
| trackBackgroundDraw | 4 | 271 | yes | The search for the first strip runs in v0, in the ROM in s0. |

## src/objects/actorpath.c

| Function | Differ | Words | Checked | What is known |
|---|---:|---:|---|---|
| actorUpdate | 62 | 1819 | yes | s4 and s5 exchanged, and one spill place. |
| actorPlace | 2 | 976 | yes | The spilled index lies at 84(sp), ROM 76. Two more expressions must be numbered before it. Other orders of the sum, two steps, `index` set later: the same or worse. Later: Indices written out (800 and more), `first + (count - 1)` (3), `loopTo + (i - count)` (2). |

## src/objects/kinds/butterfly.c

| Function | Differ | Words | Checked | What is known |
|---|---:|---:|---|---|
| butterflyUpdate | 8 | 911 | yes | The ROM has the `lui at` of the first 1.6f above the branch. `lift = 0.1f` before the product, and the test on one line, change nothing. Later: One line for test and body, for all three, `lift = lift * 1.6f`: no change; `?:` for the turn 901. |

## src/objects/kinds/goldenballoon.c

| Function | Differ | Words | Checked | What is known |
|---|---:|---:|---|---|
| goldenBalloonUpdate | 74 | 196 | yes | The ROM has state in v0, the bit in a1 and the 1 of KIND_RACER in a2: a block ends between `courseFlags \|= bit` and soundPlayAt, and 1 is used once more. That looks like a test that left no code; no text of the ROM stands for one, so nothing was written. Later: Flags and counts written out, `switch` on playerIndex, u8 isCopy: no change. |

## src/objects/kinds/parkwarden.c

| Function | Differ | Words | Checked | What is known |
|---|---:|---:|---|---|
| wardenLoop | 13 | 1603 | yes | `smoke = TRUE` loads its 1 after the next call's arguments; on one line with the call it is worse (17), a u8 local for the volume too (158). Later: Volume without cast 13, u8 smoke 14, one line for the second smoke 15, `near` changed in place 43. |

## src/objects/mapentries.c

| Function | Differ | Words | Checked | What is known |
|---|---:|---:|---|---|
| mapReplaceEntry | 2 | 63 | yes | `beqz` at 0x58, ROM 0x5C behind the `addu` of `to`. `stop = end` before the test gives 5. |

## src/objects/models.c

| Function | Differ | Words | Checked | What is known |
|---|---:|---:|---|---|
| modelMakePlanes | 32 | 485 | yes | next a0, k a1, end a3: next must come before k (1500 and 2050). The first plane in next, first or a local of its own does not do it. Later: One counter for the first loop and the edges gives 107 (k) or 50 (next). |
| modelMakeNormals | 85 | 723 (here 725) | yes | The model stays in t2 from 0xA08 to the store of the normals; here the range is cut at the last loop. |

## src/objects/objectcollision.c

| Function | Differ | Words | Checked | What is known |
|---|---:|---:|---|---|
| objectCollidePair | 603 | 718 (here 716) | yes | moveX and moveZ are only in memory in the ROM. Its float temporaries run f6 f4 f8 f10 from the first line on, here f6 f10 f4 f8. |
| objectHitModels | 203 | 433 (here 434) | yes | The push's answer goes through j. Left: hits must be a2, not s1; j = 0 belongs before the test of gRacersJustSpawned. |
| modelPushCorners | 235 | 279 (here 281) | yes | The frame is the ROM's (t and the plane number stand before radius), newDist is f22, 4.0 f24. Left: the ROM does not colour a, c, d, a*x, c*z in the first block. |

## src/objects/objectfree.c

| Function | Differ | Words | Checked | What is known |
|---|---:|---:|---|---|
| objectsFlushFreed | 8 | 88 | yes | `i` and `i * 4` tie; the ROM gives s2 to the second. Eight forms, none turns it. Later: Inner loop as `while` 8, `?:` for found 45. |

## src/objects/objectspawn.c

| Function | Differ | Words | Checked | What is known |
|---|---:|---:|---|---|
| objectInitParts | 63 | 74 (here 73) | yes | The ROM stores the count twice from v0. A second store written out is dropped or brings a load the ROM has not. Later: Only the loop as `while`: same. No new idea for the second store. |

## src/objects/racefinish.c

| Function | Differ | Words | Checked | What is known |
|---|---:|---:|---|---|
| raceUpdatePlaces | 2 | 1012 | yes | `sh` of the camera's mode at 0xCE0, ROM 0xCE4. A local for the camera puts the store right but moves the spill place of t2 from 68 to 64 (10 words). Line breaks change nothing. |

## src/objects/racerspawn.c

| Function | Differ | Words | Checked | What is known |
|---|---:|---:|---|---|
| racersSpawn | 749 | 1293 (here 1289) | yes | 1124 words are equal when the listings are lined up. raceType must be in a0 and the 5 of RACE_TIME_TRIAL in v0, here the other way (0.403 and 0.400): one block or one use decides. The ROM loads raceType again at both ends of the switch. |

## src/objects/racetimes.c

| Function | Differ | Words | Checked | What is known |
|---|---:|---:|---|---|
| timesUpdateRecords | 7 | 265 | yes | a0 and a1 changed over. A pointer to the record gives 7, 19 or 26. Later: Sum of pointers, compare turned: 7; pointer to the row: 112, one word longer. |

## src/racing/computerdriver.c

| Function | Differ | Words | Checked | What is known |
|---|---:|---:|---|---|
| racerAiPlan | 655 | 1131 (here 1132) | yes | The 7 of `total - leading == 7` must not be shared with the 7 `total` starts with: spelled `7U` 234 words differ, but nothing else speaks for that spelling. Then one `nop` too many at 0xE14 is left, where the ROM loads `back` again. |
| racerAiBattle | 10 | 811 | yes | floor (1.67) before the floors of the two entries (2.00). floor used in the random call, for the zone or in the last loop does not raise it. |
| racerAiEggs | 81 | 618 | yes | racer and obj exchanged (9.20, 9.48); `kind = 0` moves up; aiState wants a copy in a0 at 0x634. |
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
| racerSlideAlong | 113 | 657 | yes | The loop over `pass` leaves a block at its exit and pathX, Y, Z are placed there in f0, f14, f16. As `do { } while (pass < 2)` they come into passing registers as in the ROM, but then `wanted` takes f30 from updateRateF and dx, dy change places (415, two words short); put back. Later: Tried: `do { } while (pass < 2)` with the early speed in `step`: 495, 661 words; put back. 0.0f goes to f20, the early speed to f18 (ROM f12). |

## src/racing/racerpath.c

| Function | Differ | Words | Checked | What is known |
|---|---:|---:|---|---|
| racerPathPoint | 2 | 98 | yes | nextCheckpoint has a second use in the ROM that left no code. The text test of racerFollowPath makes it exact too, but the ROM has that text only once. A local for it is worse (19). |

## src/saves/controllerpak.c

| Function | Differ | Words | Checked | What is known |
|---|---:|---:|---|---|
| pakInit | 61 | 114 | yes | -1 and 4 are in s7 and s8, here s5 and `&gPaks`; `while`, `!=` and one chained -1: no. |

## src/saves/savefile.c

| Function | Differ | Words | Checked | What is known |
|---|---:|---:|---|---|
| timesPack | 145 | 234 (here 232) | yes | Branch round a branch at `count >= 48`; `continue`, `else`, test in the `for` header: no. Later: `i = levels; break;`, `count = 48; break;`, empty arm with `else break`, `continue` on the race type: all 145. |

## src/system/crash.c

| Function | Differ | Words | Checked | What is known |
|---|---:|---:|---|---|
| crashSaveMemory | 75 | 150 | 84% | The ROM takes three more t registers between `cause` and the loop; a loop over the notes and other orders are worse. |

## src/system/game.c

| Function | Differ | Words | Checked | What is known |
|---|---:|---:|---|---|
| gameStateLoadTimes | 36 | 137 (here 135) | yes | Two dead `addiu a2,24`; a row local or an index local stops the unrolling. Later: Address with the offset inside 36; `while` 36; address as u32 is not unrolled, 126. |

## src/system/joypad.c

| Function | Differ | Words | Checked | What is known |
|---|---:|---:|---|---|
| joypadInit | 10 | 46 | yes | Pattern in v0, here t6; six more forms tried. Later: One variable for answer and result 16; -1 set first 18; `found = -1; return found;` 10. |

## src/system/memory.c

| Function | Differ | Words | Checked | What is known |
|---|---:|---:|---|---|
| memAllocAt | 11 | 110 | yes | The ROM has slot->data in a0 and a copy in v0 for the subtraction. A local `data` gives the copy but turns the other registers (41 words). Later: `data` for the last use only 41; the subtraction in u32 39, in s32 11; tests without casts 11. |
| memCountColours | 14 | 96 (here 95) | yes | `move v0,zero` before the last loop is missing: its counter is dropped here. Later: Test of n and lost after the loop: right length, 5 by position, but fewer equal words lined up; lost tested before the loop 14, there also as the counter 14. |

## src/system/print.c

| Function | Differ | Words | Checked | What is known |
|---|---:|---:|---|---|
| printFormatList | 128 | 1298 | yes | From 0x7D0 on the t registers are one off: the `0` of the loop at 0x808 is loaded inside the loop in the ROM, in front of it here. The hundreds digit of the exponent has v0 in the ROM. |

## src/system/sched.c

| Function | Differ | Words | Checked | What is known |
|---|---:|---:|---|---|
| schedRspDone | 2 | 134 | yes | Order of `move v0,t1` and `sw t0`. Later: The kind in `state` 2; constant first in the first test 2; a cast in either test 43. |

## src/tracks/blockplanes.c

| Function | Differ | Words | Checked | What is known |
|---|---:|---:|---|---|
| blockBuildPlanes | 401 | 439 (here 442) | yes | In the ROM a block ends between y2 and z2 of the edge plane, here between x2 and y2, so y0 goes to the stack besides z0. |

## src/tracks/blocks.c

| Function | Differ | Words | Checked | What is known |
|---|---:|---:|---|---|
| blockDraw | 130 | 296 | yes | From 0x1B8 the ROM reads `block` into a temporary (t3), here into a2; all later temporaries are one off. |
| trackObjectInView | 8 | 192 | yes | `past` must stay in f14, here it goes into its use (f4); then b is f14, a f0, c f2, d f12. One variable for `past` and b: 14. |

## src/tracks/heights.c

| Function | Differ | Words | Checked | What is known |
|---|---:|---:|---|---|
| surfaceHeightsAt | 9 | 562 | yes | Constant 10 in s3 and surface in s2, here exchanged. At 0x5FC `addu a3,v0,t0` has the count first; two other forms of the address are worse. |

## src/tracks/sky.c

| Function | Differ | Words | Checked | What is known |
|---|---:|---:|---|---|
| skyDrawPlane | 538 | 602 (here 588) | yes | The ROM holds `along + along` in f16 and has one step in f0 for u and v. `unknown[2]` only fills the frame. |

## src/tracks/trackcamera.c

| Function | Differ | Words | Checked | What is known |
|---|---:|---:|---|---|
| trackCameraBehindWall | 13 | 224 | yes | Facet a0 and camera a1, here exchanged (20 and 40); the camera's z at 92(sp), here 88; `li a3,1` for behind, here a copy of t1. An unsigned behind moves the `li` to turned instead. Later: Eight texts, 13 to 178. |

## src/tracks/transitionflags.c

| Function | Differ | Words | Checked | What is known |
|---|---:|---:|---|---|
| transitionActive | 6 | 19 | yes | The ROM keeps the result in v0 to the end and has no last `move v0,v1`. `!= 0` round the whole gives the loads in v0. Local, steps, `return active = ...`: 13. Later: Eleven texts, 13 to 20. |

## src/tracks/void.c

| Function | Differ | Words | Checked | What is known |
|---|---:|---:|---|---|
| voidAddBlock | 127 | 505 | yes | The ROM holds acrossX, acrossZ and both sums in registers (f0, f14, f2, f12) and reads the sums back from the array. A loop 499, two locals for the sums 280 (three words short), an index 163; put back. Later: crossX first in the products. Left: acrossX f0 and acrossZ f14 must be picked before the constant 300 (save 50 against 61.5). |

## src/tracks/waves.c

| Function | Differ | Words | Checked | What is known |
|---|---:|---:|---|---|
| waveHeightAt | 379 | 698 (here 699) | yes | Keeps the address of the last depth over the swell call, the ROM only the index. `gWaveDepths[phase + 1]` gives the ROM's words there but no fewer differences. |

## src/tracks/wavetriangles.c

| Function | Differ | Words | Checked | What is known |
|---|---:|---:|---|---|
| waveTrianglesIn | 2 | 629 | yes | One spill place, 148 for the ROM's 144: one more expression must be met before `far + 1`. |
