/* bigracer.h: Taj and Wizpig as racers. They have no vehicle of the DS cartridge: they are this cartridge's own large
 * models, Taj on his flying carpet and Wizpig on foot, and both are moved as a plane (objects/bigracer.c). */
#ifndef BIGRACER_H
#define BIGRACER_H
#include "game.h"
#include "racer.h"

#define BIG_VEHICLE 2                   /* the plane */

/* the models of Taj's object; Wizpig's has only the first */
#define BIG_BODY 0
#define BIG_CARPET 1

s32 characterIsBig(s32 character);
s32 objectIsBigRacer(const Object *obj);

/* the vehicle a character races in when this one is chosen */
s32 characterVehicle(s32 character, s32 vehicle);

/* a tick of his, after the plane's */
void bigRacerUpdate(Object *obj, s32 ticks);

/* the camera behind him: how far away and how high for a plane's; and what it has to stay under */
void bigRacerCamera(const Object *obj, f32 *distance, f32 *height);

/* what is around him is larger than a plane's: his shield, whose place is set and how much higher than wide it is, and
 * his magnet, so many times */
void bigRacerShield(const Object *obj, Transform *shield, f32 *stretch);
f32 bigRacerMagnet(const Object *obj);

/* before and after he is drawn: how he stands. And his carpet, which is drawn as the same object: TRUE when he has one,
 * and then the object is the carpet until bigRacerCarpetEnd */
void bigRacerPose(Object *obj, s32 on);
s32 bigRacerCarpet(Object *obj);
void bigRacerCarpetEnd(Object *obj);
#endif
