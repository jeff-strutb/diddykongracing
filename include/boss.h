/* boss.h: what the updates of the bosses share. A boss is a racer with a vehicle kind of its own; its
 * update lets the car's or the hovercraft's drive it and then sets its animation.
 */
#ifndef BOSS_H
#define BOSS_H

#include "game.h"
#include "racepath.h"

#define TIMER_OFF 100                   /* the start timer's value before a race is set up */

void soundPlay(u16 soundId, void **handle);
void soundPointPlay(u16 soundId, f32 x, f32 y, f32 z, u8 kind, void **handle);
void objectStepNoise(Object *obj, s32 kind, s32 oldFrame, s32 soundA, s32 soundB);
Checkpoint *checkpointGet(s32 index, s32 otherWay);
Object *racerGet(s32 player);
void actorStartTrack(s32 cutscene);
s32 bossRaceGet(void);
void planeUpdate(s32 updateRate, f32 updateRateF, Object *obj, Racer *racer);
void carUpdate(s32 updateRate, f32 updateRateF, Object *obj, Racer *racer);
void cameraShakeAll(f32 strength);
s32 mathAtan2f(f32 x, f32 z);
void emittersUpdateRacer(Object *obj, s32 updateRate);
void emittersUpdate(Object *obj, s32 updateRate);
f32 sqrtf(f32 x);

void bossSetSounds(u16 *sounds);
void bossPlaySound(s32 kind);
void bossRaceEnd(Racer *racer, s8 *stage);
void bossFadeInFront(Object *obj, Racer *racer, s32 margin);
void bossDropObstacles(Object *obj, Racer *racer, f32 ahead, s32 objectId, s32 soundId);

#endif
