# What is open

2 functions do not compile to the ROM's own words yet. "Differ" counts the words that are not the
ROM's at the same place, so one word too many or too few makes everything behind it count. "Checked" is
the behaviour check: yes, or how much of the code its runs reached when that is under 90%. It found no
difference in any of them. Numbers such as 2.30 are the ranks the compiler gives a value when it hands
out registers.

## src/objects/objectcollision.c

| Function | Differ | Words | Checked | What is known |
|---|---:|---:|---|---|
| objectCollidePair | 603 | 718 (here 716) | yes | One cause is left. `moveZ` is set directly and `forwardSpeed` is set before `sideSpeed`; with those two and with moveX, moveZ and the three places of `hit` held in memory by hand in a traced compiler, all 718 words are the ROM's. Something that left no code keeps two registers busy from the setting of the moves to the sum of their squares. What was read there is not found, and without it the two statements line up worse, so they are not in the source. |

## src/system/crash.c

| Function | Differ | Words | Checked | What is known |
|---|---:|---:|---|---|
| crashSaveMemory | 75 | 150 | yes | Three more temporaries were taken in the ROM, between the address and the size or after the cause, and left no instruction. Storing the three notes twice does not give them. The last part of the loop, for a number of entries that four does not divide, never runs in the game: objectLogGet always answers 128. The check gives it other numbers. |
