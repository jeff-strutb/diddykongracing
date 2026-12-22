# What is open

16 functions do not compile to the ROM's own words yet. "Differ" counts the words that are not the
ROM's at the same place, so one word too many or too few makes everything behind it count. "Checked" is
the behaviour check: yes, or how much of the code its runs reached when that is under 90%. It found no
difference in any of them. Numbers such as 2.30 are the ranks the compiler gives a value when it hands
out registers.

## src/audio/vehiclesound.c

| Function | Differ | Words | Checked | What is known |
|---|---:|---:|---|---|
| vehicleSoundCar | 4 | 685 | yes | The home of `i * 2` is 92(sp), here 96. Spill places are given out in the order in which expressions are first met; which one the ROM met earlier is not found. |

## src/menus/menupanel.c

| Function | Differ | Words | Checked | What is known |
|---|---:|---:|---|---|
| menuPanelMake | 13 | 402 | yes | `&u` is read once more at the end of the block of the texture products and `&v` in the block after it. The two forms written for that give a0 to a2 right, but put the addresses of gPanels and gPanelBuffer in registers. |

## src/menus/racehuddraw.c

| Function | Differ | Words | Checked | What is known |
|---|---:|---:|---|---|
| hudDrawAll | 678 | 2014 (here 2012) | yes | Two words short, all else is equal when lined up but one `addiu` out of place. The map test is `beq; nop; b end` in the ROM, `bne` here; no form of `if` or `switch` tried gives it. |

## src/menus/racehudfinish.c

| Function | Differ | Words | Checked | What is known |
|---|---:|---:|---|---|
| hudDrawFinish | 5 | 728 | yes | The product is worked out in t7 and copied to v1 and a0 in the ROM; here it goes into v1 at once. `step` must stay a variable of its own. |

## src/menus/racehudmodes.c

| Function | Differ | Words | Checked | What is known |
|---|---:|---:|---|---|
| hudDrawBananaChallenge | 75 | 120 | yes | The racer must live through the loop of case 1 and be split there, with its pieces in a3. Two tests bring the length right; with two more reads it splits, but into v0. |

## src/objects/actorpath.c

| Function | Differ | Words | Checked | What is known |
|---|---:|---:|---|---|
| actorUpdate | 60 | 1819 | yes | s4 and s5 exchanged: `count` ranks 2.283 and `first` 2.267. One block more where only the frames live, or one read more of `first`, would turn them. |

## src/objects/kinds/butterfly.c

| Function | Differ | Words | Checked | What is known |
|---|---:|---:|---|---|
| butterflyUpdate | 8 | 911 | yes | The assembler makes 11 tries at lifting an instruction over a branch. Here they are used up one block before the arm with 1.6f. |

## src/objects/kinds/parkwarden.c

| Function | Differ | Words | Checked | What is known |
|---|---:|---:|---|---|
| wardenLoop | 7 | 1603 | yes | At 0xA64, 0xC68 and 0xE1C the ROM starts on the arguments of the next call before it sets a flag, here after. In the first two the flag is `smoke`. |

## src/objects/objectcollision.c

| Function | Differ | Words | Checked | What is known |
|---|---:|---:|---|---|
| objectCollidePair | 603 | 718 (here 716) | yes | moveX and moveZ stay in memory in the ROM; here they have registers up to the sum of squares, which moves f4 to f10 throughout. |
| modelPushCorners | 235 | 279 (here 281) | yes | The ROM works out `oldDist` ahead of `newDist`, here it is done at the `if` after them. |

## src/objects/racerspawn.c

| Function | Differ | Words | Checked | What is known |
|---|---:|---:|---|---|
| racersSpawn | 765 | 1293 (here 1292) | yes | 1261 words are equal when lined up. raceType has its home at 108(sp), in the ROM 104, with the hidden word of the switch below it. `li s1,1` for the flags is lifted too early, which is the missing word. |

## src/system/crash.c

| Function | Differ | Words | Checked | What is known |
|---|---:|---:|---|---|
| crashSaveMemory | 75 | 150 | 84% | The notes are probably stored after the cause, with three t registers taken between address and size. What took them is not known. |

## src/system/memory.c

| Function | Differ | Words | Checked | What is known |
|---|---:|---:|---|---|
| memAllocAt | 11 | 110 | yes | `slot->data` must rank between 10.5 and 10.0, so be alive in three blocks more. Five empty tests turn a0 to a2 right and t0 and t1 wrong, and are not kept. |

## src/tracks/blocks.c

| Function | Differ | Words | Checked | What is known |
|---|---:|---:|---|---|
| blockDraw | 130 | 296 | yes | `textureFlags` must hold a2 in the block at 0x1B8, where the ROM reads `block` into a temporary. An empty test of it makes it worse. |

## src/tracks/sky.c

| Function | Differ | Words | Checked | What is known |
|---|---:|---:|---|---|
| skyDrawPlane | 538 | 602 (here 588) | yes | `-(across + across)` has a word of its own at 44(sp) in the ROM, so it was read a second time. The ROM holds `along + along` in f16. |

## src/tracks/trackcamera.c

| Function | Differ | Words | Checked | What is known |
|---|---:|---:|---|---|
| trackCameraBehindWall | 13 | 224 | yes | The word for gHitList must get its register before the camera; it saves 20, the camera 40. |
