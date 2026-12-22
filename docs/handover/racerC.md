# racerC: lots racer11 to racer13, boss1 to boss6

52 functions, 0x80055EC0 to 0x8005F310, all written; none is missing or cut short. 28 are exact.

| File | Functions | Exact |
|---|---|---|
| `src/racing/raceritems.c` | 11 | 6 |
| `src/racing/racercamera.c` | 6 | 3 |
| `src/racing/racerpath.c` | 3 | 1 |
| `src/racing/racerghost.c` | 11 | 8 |
| `src/racing/racerai.c` | 8 | 4 |
| `src/racing/bossclimb.c` | 7 | 5 |
| `bosswall.c`, `bosshover.c`, `bossdrop.c`, `bossdive.c`, `bossfinal.c` | 6 | 1 |

Behaviour check on the 24 not exact: 20 EQUAL, 3 THIN, 1 DIVERGENT.

- DIVERGENT racerUpdateComputer (0x8005A6F0), 83%: func_80049794 stores a value it never set as velZ
  (0x8004BC7C), here an old return address, which differs between the ROM and our copy. racerB.md has
  the same case. The checker stops at the first difference, so this function rests on reading too.
- THIN racerUseItem 80%, ghostPlay 85%, bossRaceEnd 80%. The parts not run (the thrown objects' last
  cases, a ghost's ends, the second victory over a boss) were compared again with the listing.

The graded differences left are registers and order, and frame places in racerUpdateComputer.
After the second grade these changed: racer_1FF is made a float before the division by 256
(the check found it), and some variables were joined or split. That took four grades, not two.

Facts for other areas

- Racer: racer_C, 68, 6C, 70, 78, 7C and 80 are f32 (corrected in `include/racer.h`).
- Camera: velX is the height and cam_1C the distance; velY, velZ and cam_2C are the way still to go in
  x, y and z after a change of mode; cam_30 is the shaking, cam_3A its timer.
- `include/racepath.h` has Checkpoint in full, WeaponData, ModelAnimation, the pad bits and
  WRAP_ANGLE. `include/racercar.h` has a shorter Checkpoint and the same macro: keep one of them.
- `include/boss.h` has what the six bosses share. Vehicle kinds: 5 climb, 6 wall, 7 and 8 hover,
  11 drop, 12 dive, 13 final.
- racerUpdateComputer looks for water only with vehicle kind 1; for all others it sets none.
- racerCheckCode adds up the bytes of func_8003B4BC. In a changed build that sum differs from
  D_800DCDD0 and the computer racers' heads turn.
- Bugs kept: two camera modes pass a direction where the height belongs; racerFindTarget mixes two
  axes in one plane; a boss that is hit takes its speed from fourth powers.
