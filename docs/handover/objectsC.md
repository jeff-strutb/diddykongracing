# objectsC: actors, genie race, kinds, lights, models (lots objects11 to objects13, lights, models)

All 68 functions are written: 42 byte exact (`@implements`), 26 `@draft`. Nothing is left unwritten.
Behaviour check of the 26: EQUAL 24, THIN 2, DIVERGENT 0; no difference known.

Files in `src/objects/`, exact of all: actorpath 12/21, tajchallenge 6/10, kindtable 7/7, lights 12/17,
models 5/13. Headers: `actor.h`, `light.h`, `model.h`. No shared header was changed.

## The two THIN lines

- lightFadeColour (80032248), 89%: only the traps of the divisions (by 0, by -1) are not reached.
- objectSetLights (80032C7C), 70%: not reached are the light at the object's own place, the choice of
  the two brightest and the call of lightsMix. Read against the listing: the same.

## Not exact, and why

- One to three words: modelNew (a spilled value 4 bytes too high: one local fewer above the size read),
  modelNewInstance (the vertex count shares the size's register), kind87FindFarthest (two inits swapped).
- Registers only: actorFinish, challengeStart, challengeEnd, lightsInit, lightUpdate (the time left is
  copied before the last step), edgeIsSame, modelLoadMotions, modelFindNeighbours.
- 1 to 3 words off: lineAt, lineAtWithSlope, actorSetUp, lightAddFromMap, lightFadeColour,
  racerPutAtLastCheckpoint (ours keeps the checkpoint in s2), objectSetLights.
- curveAt and its two sisters: 8 to 11 words long; ours reads the points again after each store.
- actorUpdate, actorPlace: 2 to 3 words off. actorUpdate has a local `unused` to keep the stack places.
- modelMakePlanes, modelFindEdge, modelMakeNormals: 3 to 11 words off.

## Bugs of the game, kept

- lightUpdate sets the step index back only when it is past the count, so the word after the last
  step of a colour cycle is read as one more step.
- lightAddFromMap sets the time of the pitch to 0 straight after 0xFFFF: such lights turn, never tip.
- actorMake never ends when a camera's further views cannot be made; modelNew loses a failed slot.
- challengeEnd writes through a local never set when no object of kind 62 is there.

## Facts for others

- ActorState (72 bytes) is the data of all kinds that func_800235DC gives 72; ActorKey is the map entry
  of kind 49. `kinds.h` has other views of both (AnimationEntry, AnimatedData).
- kindtable.c has size, init, parts and update of each behaviorId.
- ObjectModel: mdl_C is ModelFacet[mdl_32], mdl_10 four f32 for each plane; see `model.h`.
