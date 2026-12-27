/* bigracer.c: Taj and Wizpig as racers (bigracer.h): how their models move, how they keep their heads under what is
 * low, and the camera that sees past them. They drive as planes do, by planeUpdate; what is here comes after it, once
 * a tick.
 */
#include "bigracer.h"
#include "functions.h"
#include "level.h"
#include "model.h"
#include "racers.h"
#include "tick.h"

/* Taj's animation when he races on his carpet (objects/kinds/parkwarden.c), and the carpet's only one */
#define TAJ_RIDES 6
#define CARPET_WAVES 0

/* those of the Wizpig that runs: the boss with the same model has them so too (racing/bossdive.c) */
#define PIG_STANDS 0
#define PIG_STARTS 1                    /* between standing and running */
#define PIG_RUNS 2
#define PIG_LEAPS 3                     /* between running and flying */
#define PIG_FLIES 4
#define PIG_IS_HIT 5
#define SOUND_STEP 172
#define SOUND_OTHER_STEP 173

#define RACES 1                         /* the behaviour of a racer; its ghost has another */

/* a plane's middle is so high over what its wheels stand on */
#define STANDING 10.0f

/* he takes off when he is so high over the ground, and is down again so low */
#define TAKES_OFF 34.0f
#define TOUCHES_DOWN 22.0f

#define AFLOAT 20.0f                    /* so high over water and lava nothing of him or his carpet dips in */
#define WAVE 25.0f                      /* a wave may be so much higher than he is and still be under him */
#define OVER_HEAD 4.0f                  /* room he leaves there */
#define AHEAD 10.0f                     /* ticks: so far ahead he looks for something low */
#define NEAREST 80.0f                   /* the camera, before it is taken so many times */
#define PLANE_SHIELD 0.4f               /* the scale of a plane's */
#define PLANE_SHIELD_HIGH 12.0f
#define NO_CEILING 100000.0f

#define VEHICLE_LOOP 4                  /* what he is while he goes round a loop */

/* how each is: his height from the ground, how much higher he is drawn than a plane there, the size of the carpet to
 * his own, and the camera: so many times as far away as a plane's, and so much higher */
typedef struct BigRacer {
    f32 height;
    f32 lift;
    f32 carpet;
    f32 cameraFar;
    f32 cameraHigh;
    f32 shield;                         /* its scale, how much higher than wide it is, and its middle */
    f32 shieldStretch;
    f32 shieldHigh;
} BigRacer;
static const BigRacer sTaj = { 65.0f, 4.0f, 0.28f / 0.44f, 1.4f, 40.0f, 0.65f, 1.75f, 35.0f };
static const BigRacer sWizpig = { 110.0f, 4.0f, 0.0f, 1.95f, 90.0f, 0.8f, 2.1f, 45.0f };

/* the object while it is its carpet */
static struct {
    f32 scale;
    s16 animation;
    s16 frame;
} sBody;

s32 characterIsBig(s32 character) {
    return (character == CHARACTER_TAJ || character == CHARACTER_WIZPIG) && character < characterCount();
}

s32 characterVehicle(s32 character, s32 vehicle) {
    return characterIsBig(character) && vehicle >= 0 && vehicle < 3 ? BIG_VEHICLE : vehicle;
}

static const BigRacer *Big(const Object *obj) {
    s32 number;

    number = obj->objectId - OBJECT_NEW_RACERS;
    if (number < 0 || number >= OBJECT_NEW_SELECT - OBJECT_NEW_RACERS) {
        return NULL;
    }
    switch (OLD_RACERS + number % NEW_RACERS) {
        case CHARACTER_TAJ:
            return &sTaj;
        case CHARACTER_WIZPIG:
            return &sWizpig;
        default:
            return NULL;
    }
}

s32 objectIsBigRacer(const Object *obj) {
    return Big(obj) != NULL;
}

/* nobody runs on water and lava */
static s32 IsLiquid(s32 surface) {
    return surface == SURFACE_WATER || surface == SURFACE_WATER_BLOCK || surface == SURFACE_LAVA;
}

/* the ground, water or lava under a place and which kind it is, and what is over it: NO_CEILING when there is
 * nothing */
static f32 Between(const Object *obj, f32 x, f32 z, f32 *ground, s32 *surface) {
    SurfaceHeight **heights;
    f32 ceiling;
    f32 y;
    s32 count;
    s32 i;

    ceiling = NO_CEILING;
    *ground = -NO_CEILING;
    *surface = 0;
    y = obj->trans.y + STANDING;
    count = surfaceHeightsAt(obj->cell, x, z, &heights);
    for (i = 0; i < count; i++) {
        if (heights[i]->y > y && heights[i]->normalY < 0.0f) {
            ceiling = MIN(ceiling, heights[i]->y);
        } else if (heights[i]->normalY > 0.0f && heights[i]->y > *ground
                   && heights[i]->y <= y + (IsLiquid(heights[i]->surface) ? WAVE : 0.0f)) {
            *ground = heights[i]->y;
            *surface = heights[i]->surface;
        }
    }
    return ceiling;
}

/* Under something low he goes as low as his head needs it, but not into the ground: a plane is much lower than he is,
 * and only that hits the ceiling */
static void KeepUnder(Object *obj, Racer *racer, const BigRacer *big, f32 *ground, s32 *surface,
                      s32 ticks) {
    f32 ceiling;
    f32 there;
    f32 down;
    s32 i;

    there = Between(obj, obj->trans.x + obj->velX * AHEAD, obj->trans.z + obj->velZ * AHEAD, ground,
                    surface);
    ceiling = MIN(there, Between(obj, obj->trans.x, obj->trans.z, ground, surface));
    racer->bigRoom = ceiling - obj->trans.y;
    down = obj->trans.y - STANDING + big->height + OVER_HEAD - ceiling;
    down = MIN(down, obj->trans.y - STANDING - *ground);
    if (down <= 0.0f || racer->airState != 0) {
        return;
    }
    down *= tickShare(0.3f, ticks);
    obj->trans.y -= down;
    for (i = 0; i < 4; i++) {
        racer->wheelPlaces[i * 3 + 1] -= down;
    }
    obj->velY = MIN(obj->velY, 0.0f);
}

static f32 Length(const Object *obj, s32 motion) {
    return obj->models[BIG_BODY]->model->animations[motion].frames * 16 - 17;
}

static void Begin(Object *obj, Racer *racer, s32 motion, s32 back) {
    racer->bigMotion = motion;
    obj->animationId = motion;
    racer->bigBack = back;
    racer->bigPlace = back ? Length(obj, motion) : 0.0f;
    obj->models[BIG_BODY]->animationId = -1;
}

/* Wizpig's legs. One animation comes to its end before the next begins, but for a hit */
static void PigMoves(Object *obj, Racer *racer, s32 ticks) {
    f32 length;
    f32 step;
    s32 runs;
    s32 over;

    runs = racer->forwardSpeed < -0.3f || racer->forwardSpeed > 0.3f;
    if (racer->spins != 0 && racer->bigMotion != PIG_IS_HIT) {
        Begin(obj, racer, PIG_IS_HIT, FALSE);
    }
    switch (racer->bigMotion) {
        case PIG_STANDS:
            step = 1.0f;
            break;
        case PIG_RUNS:
            step = -racer->forwardSpeed * 0.6f;
            if (step > -1.0f && step < 1.0f) {
                step = step < 0.0f ? -1.0f : 1.0f;
            }
            break;
        case PIG_LEAPS:
            step = 3.0f;
            break;
        default:
            step = 2.0f;
            break;
    }
    length = Length(obj, racer->bigMotion);
    racer->bigPlace += (racer->bigBack ? -step : step) * ticks;
    over = racer->bigPlace > length || racer->bigPlace < 0.0f;
    if (over) {
        racer->bigPlace += racer->bigPlace < 0.0f ? length : -length;
        obj->models[BIG_BODY]->animationId = -1;
    }
    switch (racer->bigMotion) {
        case PIG_STANDS:
            if (racer->bigFlies || runs) {
                Begin(obj, racer, racer->bigFlies ? PIG_LEAPS : PIG_STARTS, FALSE);
            }
            break;
        case PIG_STARTS:
            if (over) {
                Begin(obj, racer, racer->bigBack ? PIG_STANDS : PIG_RUNS, FALSE);
            }
            break;
        case PIG_RUNS:
            if (racer->bigFlies) {
                Begin(obj, racer, PIG_LEAPS, FALSE);
            } else if (!runs) {
                Begin(obj, racer, PIG_STARTS, TRUE);
            }
            break;
        case PIG_LEAPS:
            if (over) {
                Begin(obj, racer, racer->bigBack ? PIG_RUNS : PIG_FLIES, FALSE);
            }
            break;
        case PIG_FLIES:
            if (!racer->bigFlies) {
                Begin(obj, racer, PIG_LEAPS, TRUE);
            }
            break;
        default:
            if (over && racer->spins == 0) {
                Begin(obj, racer, racer->bigFlies ? PIG_FLIES : PIG_RUNS, FALSE);
            }
            break;
    }
    racer->bigPlace = MAX(0.0f, MIN(racer->bigPlace, Length(obj, racer->bigMotion)));
}

/* His feet on the ground, as loud as the boss's; but the camera behind him does not shake for them */
static void Steps(Object *obj, s16 before) {
    static const u8 frames[2] = { 1, 4 };
    s32 now;
    s32 i;

    now = obj->animFrame >> 4;
    before >>= 4;
    for (i = 0; i < 2; i++) {
        if ((now >= frames[i] && before < frames[i]) || (now <= frames[i] && before > frames[i])) {
            soundPointPlay(i == 0 ? SOUND_STEP : SOUND_OTHER_STEP, obj->trans.x, obj->trans.y, obj->trans.z, 4, NULL);
            return;
        }
    }
}

/* bigRacerUpdate
   WHAT IT DOES: a tick of Taj's or Wizpig's, after the plane's
   HOW: his head stays under the ceiling; near the ground Wizpig runs, over it, over water and over lava
        he flies, and on the ground he is upright
   whatever a plane there does. A ghost of theirs comes here too, and is only animated
   entry: the object, ticks; exit: his place, animation and how he stands */
void bigRacerUpdate(Object *obj, s32 ticks) {
    const BigRacer *big;
    Racer *racer;
    f32 ground;
    f32 high;
    f32 share;
    s32 surface;
    s16 upright;
    s16 before;

    big = Big(obj);
    if (big == NULL) {
        return;
    }
    racer = obj->data.racer;
    if (racer->vehicle == VEHICLE_LOOP) {   /* its top is no ceiling, and he runs on it all the way */
        ground = obj->trans.y - STANDING;
        surface = 0;
        racer->bigRoom = NO_CEILING;
    } else if (obj->behaviorId == RACES) {
        KeepUnder(obj, racer, big, &ground, &surface, ticks);
    } else {
        Between(obj, obj->trans.x, obj->trans.z, &ground, &surface);
        racer->forwardSpeed = -10.0f;
    }
    high = obj->trans.y - STANDING - ground;
    racer->bigFlies = high > (racer->bigFlies ? TOUCHES_DOWN : TAKES_OFF) || IsLiquid(surface);
    share = tickShare(0.25f, ticks);
    racer->bigAfloat += ((IsLiquid(surface) ? MIN(MAX(AFLOAT - high, 0.0f), AFLOAT) : 0.0f) - racer->bigAfloat) * share;
    before = racer->bigPlace;
    if (big == &sTaj) {
        if (racer->bigMotion != TAJ_RIDES) {
            Begin(obj, racer, TAJ_RIDES, FALSE);
        }
        racer->bigPlace += ticks * 0.5f;
        if (racer->bigPlace > Length(obj, TAJ_RIDES)) {
            racer->bigPlace -= Length(obj, TAJ_RIDES);
            obj->models[BIG_BODY]->animationId = -1;
        }
        racer->bigCarpet += ticks * 2.0f;
        if (racer->bigCarpet > obj->models[BIG_CARPET]->model->animations[CARPET_WAVES].frames * 16 - 17) {
            racer->bigCarpet = 0.0f;
        }
    } else {
        PigMoves(obj, racer, ticks);
        upright = racer->bigFlies ? 0x1A00 : racer->vehicle == VEHICLE_LOOP ? 0 : -(s16) (obj->trans.pitch + racer->drawPitch);
        racer->bigPitch += (s16) (upright - racer->bigPitch) * share;
        upright = racer->bigFlies ? 0 : -racer->drawRoll;
        racer->bigRoll += (s16) (upright - racer->bigRoll) * share;
    }
    obj->animationId = racer->bigMotion;
    obj->animFrame = racer->bigPlace;
    if (big == &sWizpig && racer->bigMotion == PIG_RUNS && obj->behaviorId == RACES) {
        Steps(obj, before);
    }
}

void bigRacerCamera(const Object *obj, f32 *distance, f32 *height) {
    const BigRacer *big;
    Racer *racer;

    big = Big(obj);
    if (big == NULL) {
        return;
    }
    racer = obj->data.racer;
    *distance = MAX(*distance, NEAREST) * big->cameraFar;   /* a boost brings a plane's up to it */
    *height += big->cameraHigh;
    *height = MIN(*height, MAX(racer->bigRoom - 10.0f, 30.0f));
}

void bigRacerShield(const Object *obj, Transform *shield, f32 *stretch) {
    const BigRacer *big;

    big = Big(obj);
    if (big != NULL) {
        shield->y += big->shieldHigh - PLANE_SHIELD_HIGH;
        shield->scale = big->shield;
        *stretch = big->shieldStretch;
    }
}

f32 bigRacerMagnet(const Object *obj) {
    const BigRacer *big;

    big = Big(obj);
    return big == NULL ? 1.0f : big->shield / PLANE_SHIELD;
}

void bigRacerPose(Object *obj, s32 on) {
    const BigRacer *big;
    Racer *racer;

    big = Big(obj);
    if (big == NULL) {
        return;
    }
    racer = obj->data.racer;
    obj->trans.y += on ? big->lift + racer->bigAfloat : -(big->lift + racer->bigAfloat);
    obj->trans.pitch += on ? racer->bigPitch : -racer->bigPitch;
    obj->trans.roll += on ? racer->bigRoll : -racer->bigRoll;
}

s32 bigRacerCarpet(Object *obj) {
    const BigRacer *big;

    big = Big(obj);
    if (big == NULL || big->carpet == 0.0f || obj->models[BIG_CARPET] == NULL) {
        return FALSE;
    }
    sBody.scale = obj->trans.scale;
    sBody.animation = obj->animationId;
    sBody.frame = obj->animFrame;
    obj->trans.scale *= big->carpet;
    obj->modelIndex = BIG_CARPET;
    obj->animationId = CARPET_WAVES;
    obj->animFrame = obj->data.racer->bigCarpet;
    return TRUE;
}

void bigRacerCarpetEnd(Object *obj) {
    obj->trans.scale = sBody.scale;
    obj->modelIndex = BIG_BODY;
    obj->animationId = sBody.animation;
    obj->animFrame = sBody.frame;
}
