# What is open

1 function does not compile to the ROM's own words yet. "Differ" counts the words that are not the
ROM's at the same place, so one word too many or too few makes everything behind it count. "Checked" is
the behaviour check: yes, or how much of the code its runs reached when that is under 90%. It found no
difference in it. Numbers such as 2.30 are the ranks the compiler gives a value when it hands
out registers.

## src/objects/objectcollision.c

| Function | Differ | Words | Checked | What is known |
|---|---:|---:|---|---|
| objectCollidePair | 603 | 718 (here 716) | yes | One cause is left. `moveZ` is set directly and `forwardSpeed` is set before `sideSpeed`; with those two and with moveX, moveZ and the three places of `hit` held in memory by hand in a traced compiler, all 718 words are the ROM's. So f2 and f18 must both be held in the block that works out the sum of the squares, by something that left no code. `along` can hold f2. What holds f18 is not found: px, py and pz are one value too many for `moveY` to stay in its register, and `other->trans.x` is loaded only after the branch. Without it the two statements line up worse, so they are not in the source. |
