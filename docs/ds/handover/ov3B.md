# ov3B: races driven with the pen, and what bosses and courses throw (ov3 020EA800 to 020EF7F8)

252 functions, 248 exact, 4 equal in behaviour (`equiv.py`), none divergent. All of it is speed setting.

- `src/ds/racing/penracers.cpp` (57): the car, hovercraft and airplane that ask a control object where to go.
- `src/ds/racing/racecontrols.cpp` (75): those controls: ink line on the map with a wheel to rub, steering wheel, none.
- `src/ds/bosses/`: `bossShotParts` (5), `bossbar` (11), `bossFire` (14), `bossBubble` (18), `bossBreath` (13).
- `src/ds/objects/`: `tapSnowball` (17), `snowShot` (17), `icicle` (17), `shockBox` (8).

Not exact:
- `snowShotTapped` (020EDA88), `bossBubbleUpdate` (020EEB30): `state != someState`. The ROM reads the first word of the constant
  through the start of the file's tables and the second through its own address; the tables were in the same file.
- `bossBarHide` (020ECE14): r4 and r5 changed round. `penControlUpdateTrail` (020EC028): one load comes six instructions later.

## Structures

- `include/ds/racecontrol.h`: `RaceControl` (48, table of 21 functions), `PenControl` 3D4, `WheelControl` A8, `NoControl` 88, and
  a view of the racer: control at 880, `LINE_` state at 884, `courseNode` 8A, hits 284, bubble time 840.
- `include/ds/tapobject.h`: `TapObject` (21C) and `TapFigure` (25C), what the pen can tap on a course; `func_0200FADC` makes one.
  Its second table goes on in the first: +40 place the zone, +44 tapped, +48 zone on or off.
- `BossBar` 48 is the `CourseBar` of ov0 with two heads and one edge. `BossBreath` 154 is an `Emitter`.

## Facts for others

- Kinds: 0xB2 snowball (tappable where `objectMake` picks this one), 0xC2 icicle, 0xDB shock zone, 0xE1 thrown snowball, 0x152 and
  0x153 pen control, 0x156 shot to flick, 0x157 shot to tap, 0x158 fire, 0x15A bubble, 0x15B breath, 0xFD to 0xFF the pen's racers.
- `propBodyMeet`, `propBodyHit`, `propBodyMeetObject` (020EDF54 on) stand in the snowball's file; the icicle's body uses them too.
- `bossFireStateSlide` reckons with the distance in its own empty list of hits, not in the one the line was tested with: the game's
  own slip, kept.
- `cond ? 0 : 1` always tests as `beq` with the 1 first. `cmp / bne / movs 0 / b / movs 1` came from a `switch` with `case 0`.
- `random.h` in place of `MATH_Rand32` gives the ROM's code when the limit is a known number.
- An inline with the array store, called in both branches, gives a shifted index in each branch and one common store.

## Formats

- Level records: thrown snowball: s32 at 14 is not 0 when it hops. Shock zone: height at 14, radius at 18. Rolling snowball: s16 at
  1C is the number of its path.
- Files: 0x36B rolling snowball, 0x1441 its two pictures (whole, burst), 0x113E white ball, 0x116D icicle, 0x11A2 and 0x1199 fire,
  0xBB4 smoke ring, 0x1457 glow. 0x8E9 to 0x8F2 the course bar.
