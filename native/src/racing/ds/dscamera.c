/* dscamera.c: what the Nintendo DS game's tracks need of its cameras: the flight to the start of a race
 * (../src/ds/racing/raceintro.cpp, math/spline.cpp), and the ball that slides along walls
 * (racing/chasecamera.cpp), which keeps this game's camera out of them there. The camera behind a racer is this
 * game's own, whoever drives. */
#include <math.h>
#include "dsdrive.h"
#include "game.h"
#include "gamestate.h"
#include "kinds.h"
#include "level.h"
#include "racerinput.h"
#include "racers.h"
#include "racertick.h"

#define UNIT 64.0f                      /* to one of this game */
#define BALL 0x70A                      /* what is kept between it and a wall */
#define TRIES 12

/* ---- out of walls ------------------------------------------------------------------------------ */

s32 dsWantCamera(u32 flags) {
    return (flags & 0xD0100) == 0;
}

/* dsCameraSlide: moves a camera from one place to another as a ball that slides along what it hits
 * Entry: the places, the normal of the first wall goes to normal if that is not NULL; exit: whether there was one, the
 * place it comes to: the first one after too many hits */
s32 dsCameraSlide(const DsVec *last, DsVec *place, DsVec *normal) {
    DsHits hits;
    DsVec from;
    DsVec to;
    DsVec wall;
    DsVec slide;
    DsVec move;
    fx32 along;
    s32 count;

    from = *last;
    to = *place;
    count = 0;
    dsHitsInit(&hits, DS_HITS, dsWantCamera);
    while (dsGroundHitBall(&from, &to, BALL, &hits) != 0) {
        count++;
        dsVecSub(&to, &from, &move);
        dsVecSet(&wall, hits.hit[0].normal.x, hits.hit[0].normal.y, hits.hit[0].normal.z);
        dsVecMulAddPart(hits.hit[0].when, &move, &from, &to);
        dsVecMulAdd(0x50, &wall, &to, &to);
        if (normal != NULL && count == 1) {
            *normal = wall;
        }
        dsVecSet(&slide, dsMulPart(move.x, 0x100000000LL - hits.hit[0].when), dsMulPart(move.y, 0x100000000LL - hits.hit[0].when),
                 dsMulPart(move.z, 0x100000000LL - hits.hit[0].when));
        along = -dsMul(0xCCD, dsVecDot(&slide, &wall));
        dsVecMulAdd(along, &wall, &slide, &slide);
        from = to;
        dsVecAdd(&to, &slide, &to);
        if (count > TRIES) {
            to = *last;
            break;
        }
    }
    *place = to;
    return count != 0;
}

/* dsCameraSees: whether nothing stands between two places */
s32 dsCameraSees(const DsVec *from, const DsVec *to) {
    DsHits hits;

    dsHitsInit(&hits, 1, dsWantCamera);
    return dsGroundHitLine(from, to, &hits) == 0;
}

/* a view between two others. The angles go the shorter way */
void dsViewBetween(const DsView *from, const DsView *to, f32 share, DsView *view) {
    view->x = from->x + (to->x - from->x) * share;
    view->y = from->y + (to->y - from->y) * share;
    view->z = from->z + (to->z - from->z) * share;
    view->yaw = from->yaw + (s32) ((s16) (to->yaw - from->yaw) * share);
    view->pitch = from->pitch + (s32) ((s16) (to->pitch - from->pitch) * share);
    view->roll = from->roll + (s32) ((s16) (to->roll - from->roll) * share);
}

/* ---- the flight to the start ------------------------------------------------------------------ */

#define STEPS 15                        /* a part of the way is cut into so many straight ones */
#define FLIGHT_SPEED 0x1C3
#define FLIGHT_DONE 0xF5C               /* of FX_ONE: from there it goes over to the racer's camera, */
#define FLIGHT_BLEND 0xCD               /* by so much of FX_ONE in a frame */
#define FLIGHTS 4

typedef struct Flight {
    s32 runs;                           /* 0 it has not begun, 1 on its way, 2 going over, 3 done */
    fx32 at;                            /* how far it is */
    fx32 part;                          /* of going over */
    fx32 length;
    DsView from, to;                    /* before the frame and after it */
    DsView last;                        /* where going over began */
} Flight;
static Flight sFlights[FLIGHTS];

typedef struct Sample {
    DsVec pos;
    fx32 length;
} Sample;

/* the smooth way between the second and the third of four places */
static fx32 Curve(fx32 t, fx32 a, fx32 b, fx32 c, fx32 d) {
    fx32 t2;
    fx32 t3;

    t2 = t * t >> 12;
    t3 = t2 * t >> 12;
    return (dsMul(-t - t3 + 2 * t2, a) + dsMul(2 * FX_ONE + 3 * t3 - 5 * t2, b) + dsMul(t - 3 * t3 + 4 * t2, c) + dsMul(t3 - t2, d)) >> 1;
}

/* the straight pieces between node and the next, the first of which is so far on the way */
static fx32 SamplesMake(const DsVec *node, fx32 length, Sample *samples) {
    DsVec way;
    fx32 step;
    s32 i;

    step = dsDiv(1, STEPS);
    for (i = 0; i <= STEPS; i++) {
        dsVecSet(&samples[i].pos, Curve(i * step, node[-1].x, node[0].x, node[1].x, node[2].x),
                 Curve(i * step, node[-1].y, node[0].y, node[1].y, node[2].y), Curve(i * step, node[-1].z, node[0].z, node[1].z, node[2].z));
        if (i != 0) {
            dsVecSub(&samples[i].pos, &samples[i - 1].pos, &way);
            length += dsVecLength(&way);
        }
        samples[i].length = length;
    }
    return length;
}

/* dsFlightPlace: a place on the way through the nodes, but for the first and the last: those only bend it
 * Entry: how far on it; exit: the place, the whole length */
fx32 dsFlightPlace(const DsVec *nodes, s32 count, fx32 at, DsVec *pos) {
    Sample samples[STEPS + 1];
    DsVec way;
    fx32 length;
    fx32 rest;
    s32 isFound;
    s32 i;
    s32 j;

    length = 0;
    isFound = FALSE;
    *pos = nodes[1];
    for (i = 1; i < count - 2; i++) {
        length = SamplesMake(&nodes[i], length, samples);
        if (isFound || (at > length && i < count - 3)) {
            continue;
        }
        isFound = TRUE;
        for (j = 0; j < STEPS && MIN(at, length) > samples[j].length; j++) {
        }
        rest = 0;
        if (MIN(at, length) < samples[j].length) {
            j--;
            rest = MIN(at, length) - samples[j].length;
        }
        *pos = samples[j].pos;
        if (rest != 0) {
            dsVecSub(&samples[j + 1].pos, &samples[j].pos, &way);
            dsVecNormalize(&way, &way);
            dsVecSet(pos, pos->x + dsMul(way.x, rest), pos->y + dsMul(way.y, rest), pos->z + dsMul(way.z, rest));
        }
    }
    return length;
}

/* a level begins */
void dsFlightsLoad(void) {
    s32 i;

    for (i = 0; i < FLIGHTS; i++) {
        sFlights[i] = (Flight) { 0 };
    }
}

/* the view from its place to the racer */
static void FlightLook(Flight *flight, const Object *obj) {
    DsVec pos;
    f32 dx;
    f32 dy;
    f32 dz;

    flight->length = dsFlightPlace(gDsGround->flight, gDsGround->flightCount, flight->at, &pos);
    flight->to.x = pos.x / UNIT;
    flight->to.y = pos.y / UNIT;
    flight->to.z = pos.z / UNIT;
    dx = obj->trans.x - flight->to.x;
    dy = obj->trans.y - flight->to.y;
    dz = obj->trans.z - flight->to.z;
    flight->to.yaw = 0x8000 - (mathAtan2f(dx, dz) - 0x8000);
    flight->to.pitch = -mathAtan2f(dy, sqrtf(dx * dx + dz * dz));
    flight->to.roll = 0;
}

/* dsFlightIs: whether a view has that game's flight, in this level */
s32 dsFlightIs(s32 number) {
    return gDsGround != NULL && gDsGround->flightCount != 0 && number < FLIGHTS && racerGetByPlayer(number) != NULL;
}

/* dsFlightUpdate: a tick of the flight at the start of a race
 * Entry: the view; exit: 0 when it is over, else 1 and the cutscene's camera */
s32 dsFlightUpdate(s32 number) {
    Flight *flight;
    const Camera *camera;
    Object *obj;
    DsView behind;
    DsView view;

    obj = racerGetByPlayer(number);
    flight = &sFlights[number];
    if (flight->runs == 3) {
        return FALSE;
    }
    if (flight->runs == 0) {
        FlightLook(flight, obj);
        flight->from = flight->to;
        flight->runs = 1;
    } else if (gTickRate == 2 || gTickWhole) {
        flight->from = flight->to;
        if (flight->runs == 1) {
            flight->at += FLIGHT_SPEED;
            if (dsDiv(MIN(flight->at, flight->length), flight->length) > FLIGHT_DONE) {
                flight->last = flight->to;
                flight->runs = 2;
            } else {
                FlightLook(flight, obj);
            }
        }
        if (flight->runs == 2) {
            camera = &cameraGetPlayers()[number];
            behind = (DsView) { camera->trans.x, camera->trans.y, camera->trans.z, camera->trans.yaw, camera->trans.pitch + camera->pitch,
                                camera->trans.roll };
            dsViewBetween(&flight->last, &behind, (f32) flight->part / FX_ONE, &flight->to);
            flight->part += FLIGHT_BLEND;
            if (flight->part > FX_ONE) {
                flight->runs = 3;
            }
        }
    }
    dsViewBetween(&flight->from, &flight->to, gTickRate != 2 && gTickWhole ? 0.5f : 1.0f, &view);
    cameraPlaceCutscene(number, view.x, view.y, view.z, view.yaw, view.pitch, view.roll);
    return TRUE;
}
