# raceui: the displays during a race (raceui01 to raceui06)

54 functions, 0x8009ECF0 to 0x800AB1D4, all written in full. 40 are byte exact, 14 are not.
Files in src/menus: racehud (loading, places, the view's frame, held sounds), racehudmodes (by kind of
race, challenges), racehudtrial (time trial, stopwatch, speed, start, bananas), racehudfinish (coins,
winner, position, laps, wrong way, finish), racehuditems (balloons, weapon, magnet, race time, writing
a time), racehuddraw (over all views, the map, one element). Header: include/racehud.h.

Behaviour check of the 14: EQUAL 12, THIN 2, DIVERGENT 0.
- THIN hudDrawStart 82%, hudDrawAll 89%. The parts never run were compared through the .diff only: the
  same instructions with other registers and stack places. No difference in behaviour is known.

Not exact, and why
- hudDrawStart, hudDrawLives, hudDrawPosition, hudDrawBalloons, hudDrawModel, hudDrawBananas, hudReset:
  the ROM has one to four more locals (or the same in another order); in hudDrawBananas and
  hudDrawModel registers differ with it. hudReset also tests the ends of two table loops otherwise.
- hudUpdateSounds, hudDrawFinish: two registers exchanged.
- hudDrawSpeed: 2 words. hudDrawTimeTrial: one instruction short, registers. Cause not known.
- hudDrawBananaChallenge: the ROM keeps the racer in its home, ours in s0.
- hudDrawAll: 16 bytes of locals too few; the test for the map ends in a branch over a branch.
- hudDrawElement: locals of the inner blocks in another order.

Structures (include/racehud.h)
- HudElement, 32 bytes: a Transform whose flags are the picture's number, the frame, and four bytes
  each element uses in its own way (union u). A view has 59; HUD_ names them.
- A picture's number (asset file 17): 0xC000 a texture, 0x8000 a sprite, 0x4000 an object, else a model.
- HudSound, HudPlaceTwo, HudPlaceFour.

Facts for others
- Changed in shared headers: racer.h racer_170 and racer_171 are one s16 racer_170; level.h model_24 is
  a u16 (and model_26), model_30 two s16 (and model_32). Nobody used them.
- hudHide(1 slide, 2 fade) must be called each frame; hudHideNow puts the displays away at once.
- hudIsInPlace is 0 until the displays have come in at the start.
- racer_193 is the lap, and in the egg and banana challenges what has been brought home.
- D_80000300 is 0 on PAL: heights are made 1.2 times as large, faces 1.1.
- hudNothing, hudSay and hudRestart have no caller.
