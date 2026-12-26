# Second pass, group P08: hubthings.h, the race against a boss, net messages, wireless, things of the hub, Taj

515 functions in 17 sources: 506 byte exact (493 before), 9 `@draft`. equiv.py calls 8 of them EQUAL, one THIN. No address name is left.

## Not exact
- `netMessagesPacketIn` 1 halfword: the first comparison takes `size` from r2, ours from the stack where it was just put.
- `wirelessAddPlayer`, `wirelessRemovePlayer` 3: the two branches of "one more may come" stand the other way round. Twenty spellings, all
  levels of optimization: the same.
- `tajMenu` 7: `ok` and `back` are cleared before the keys are read, ours after it.
- `grassStart` 9: the ROM has `i` at [sp,10] and the angle at [sp,18], ours the angle first.
- `spawnerMeasure` 7: r4 and r6 change places. `itemBalloonStart` 24: r5 and r6. It is THIN: only one part of its cases is run; the rest
  compared by reading.
- `flatPropStart` 179: five instructions at its start in another order, the rest the same but moved.
- `walkerMake` 60: the end of the parts is formed new (0xBA << 2), ours adds 0x88 to their start; all behind it moves.
- `netSessionUpdateOnStack` is assembly: C cannot change the stack. Its C beside it runs on the caller's stack.

## Facts for others
- A random number below a limit, the spelling exact in all 14 places here, also where the ROM keeps a zero on the stack over a loop:
  `u64 x = r->x >> 32; if (max == 0) return (u32) x; return (u32) (x * max >> 32);` (`randomBelow`, hubthings.h). Below 1 it gives a constant 0.
- `-2, -1` in two words can be one s64 -2: that made `ttMake` exact (`BoxMaker.second`).
- `STATE == get(self) || (OTHER == get(self) && more)` straight in the `if`; a flag set in steps gives other code (`itemBalloonTake`).
- Where an index is copied (`into = i`) decides the registers of all stores round it: last, before the `break` (`netPacketsAdd`).
- A structure that is copied: a word made `u8 pad[4]` changes the copy. Keep words as words.
- `const` objects lie in reverse order of definition, but four of Taj's 43 states did not: compile, compare the places, exchange them.
- gameChoices: 1C computer (nobody steers it), 2C control (1: steered on this machine).

## Corrections to older handovers and tables
- ov1C.csv `tajConstants` and main07.csv `gSpinnerSteps` are now single states in pass2_P08.csv; the old rows can go.
- The comment of netsession.h still says D_027E0080: it is `gNetSession`; 027E0084 is `gNetOwnName`.
- `vtMenuThingBMain` (main:02099760) is a second table beside `vtMenuThingB`.

## Names for headers that are not mine
- race.h, HudPart, `f70`, `pictureSpeed`: how fast its pictures change.
- race.h, Placement and RacerSetup, `f04`, `range`; `f06`, `group`; `f14`, `number`; `f18`, `yaw`: as in the file of places.
- race.h, RaceRacer, `f890`, `canUpgrade`: its item can be made stronger; the sign for it is shown only then.
- textbox.h, `unusedBB`, `toldByTaj`: Taj sets it to 1 (taj.cpp:767), so not only 0; nothing found that reads it.
