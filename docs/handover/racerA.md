# racerA: lots racer01 to racer05

13 functions, 0x80042D20 to 0x8004C0A0 of racing/racer.c, all written in full, none cut short; 3 are
exact. Shared globals and macros are in `include/racerinput.h`.

| File | Functions | Exact |
|---|---|---|
| computerdriver.c | 8 | 2 |
| hovercraft.c | 4 | 1 |
| planeupdate.c | 1 | 0 |

Behaviour check on the 10 not exact: 6 EQUAL, 4 THIN, 0 DIVERGENT. No difference is known. THIN are
racerAiPlan (86%), racerAiUpdate (85%), racerAiBattle (87%) and racerAiEggs (89%); the blocks never
reached were read against the listing and agree.

What keeps the 10 from exact, as of the second grade (a few lines changed after it):
- racerAiLearn: ours keeps the addresses of its three counters in registers
- racerAiUpdate: racer, race type and ticks sit in other registers
- racerAiBattle, hoverFloat, hoverUpdateCamera: homes in the frame and temporaries
- racerAiEggs, racerAiPlan: frame and registers
- racerAiRace: the ROM keeps `at` in f20, ours in memory
- hoverUpdate: the ROM's frame is 24 bytes larger, so every home differs; registers
- planeUpdate: the ROM keeps `lift` in f20 for the whole function, ours in f16 and memory

Facts for other areas
- 0x800494E0 (hoverFloat) returns f32, the share of the tilt it takes over; its callers ignore it (car.c says void).
- racer.h: racer_14C and racer_158 are objects; racer_198 and racer_19C are two s16 each.
- AiTuning in computerdriver.c is what func_8006C18C returns: two speeds, then pairs of chances for the
  last and the first of the computer's racers, each followed by the step it grows by in the race.
- The computer's lane is racer_1CA, 0 to 3. In the challenges racer_154 is the node or object it goes
  to and racer_158 the node after it. racer_1CF is whom it hunts in a battle.
- racer_1E0 is the time in the air for a hovercraft and the roll or loop for a plane.
- BoostFlame (misc table 20) is the row racercar.h calls BoostRow.
- An int divisor or factor (`x / 2`, `x * 2`) keeps the division or multiplication; `2.0f` does not.
- racerinput.h and racercar.h both define WRAP_ANGLE: include only one of them.

Bugs kept
- racerAiBattle sets the angle to its target to the end of the range instead of wrapping it.
- planeUpdate gives the R button back by a flag that rolls, loops and tumbles never set; while
  racer_1D2 runs its velocity comes from what the move left behind.
