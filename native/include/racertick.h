/* racertick.h: the vehicles' driving at 60 ticks a second, beside tick.h. A vehicle's speeds are
 * worked out from themselves every frame (drag from the speed, thrust from a table by the speed), so
 * half of each amount twice is not quite the frame's change. What these give is: at the console's step
 * the game's own value, bit for bit; at 60 ticks such parts that two of them make its frame.
 * A frame here is one of the console's, two ticks.
 */
#ifndef RACERTICK_H
#define RACERTICK_H

#include "tick.h"

/* As tickStep, tickKeep and tickShare, for the amounts the game writes as doubles */
static inline f64 racerStep(f64 amount) {
    return gTickRate == 2 ? amount : amount * 0.5;
}

static inline f64 racerKeep(f64 keep) {
    return gTickRate == 2 ? keep : sqrt(keep);
}

static inline f64 racerShare(f64 share) {
    return gTickRate == 2 ? share : 1.0 - sqrt(1.0 - share);
}

/* The part of a frame's whole change that one tick makes, when the change was worked out from the
 * tick's own start and leaves `keep` of what a speed differs from its end value by: x += change * part.
 * Twice that gives the frame's own result for any change of the form a - b * x, and the same end value */
static inline f32 racerPart(f32 keep) {
    if (gTickRate == 2) {
        return 1.0f;
    }
    if (keep < 0.0f) {
        keep = 0.0f;
    }
    if (keep > 1.0f) {
        keep = 1.0f;
    }
    return 1.0f / (1.0f + sqrtf(keep));
}

/* A speed after this tick, when a whole frame would have taken it from `from` to `to`. What a frame
 * brings to a stop has stopped when the frame has gone by */
static inline f32 racerSpeed(f32 from, f32 to, f32 keep) {
    if (gTickRate == 2 || (to == 0.0f && !gTickWhole)) {
        return to;
    }
    return from + (to - from) * racerPart(keep);
}

/* A speed that each frame gets a push and then keeps a part of the sum, x = (x + push) * keep */
static inline f32 racerPushed(f32 speed, f32 push, f32 keep) {
    f32 root;

    if (gTickRate == 2) {
        return (speed + push) * keep;
    }
    root = sqrtf(keep);
    return speed * root + push * keep / (1.0f + root);
}

/* What something in the air goes down by in a tick on top of its speed, from its speed upwards before
 * its weight and the air's drag (0.025 of it a tick) changed it. The console did both for a frame and
 * then moved by the new speed for two ticks. Half of it before each tick alone lets it rise higher and
 * fly longer; moved by half of the tick's change more, it is where the console had it after every two.
 * The speed to add to the move and to take off again when the speed is measured by the way it went */
static inline f32 racerFall(f32 *speed, f32 before, f32 updateRateF) {
    f32 change;

    if (gTickRate == 2) {
        return 0.0f;
    }
    change = (*speed - before) * 2.0f * racerPart(1.0f - 0.05f * updateRateF);
    *speed = before + change;
    return change * 0.5f;
}

/* As racerFall for a vehicle on its wheels, from the change of its speed and the wheels that stand. The
 * ground takes the speed away every step, so half of the weight twice pressed the wheels down half as
 * far as the console's frame: on a slope the ground pushed it on less, and on some of its wheels it
 * stayed tilted. The tick's change goes on top once more. Only the first three wheels turn a racer. On
 * the fourth alone it rights itself when it hangs so low that another one touches, and it hangs as low
 * as the console had it with three times the change */
#define FOURTH_WHEEL 8
static inline f32 racerPress(f32 change, s32 wheels) {
    if (gTickRate == 2 || wheels == 0) {
        return 0.0f;
    }
    return wheels == FOURTH_WHEEL ? change * 3.0f : change;
}

/* What a speed is off another by, over half a unit */
static inline f64 racerOff(f32 speed, f32 other) {
    f32 off;

    off = speed - other;
    return off > 0.5 ? off - 0.5 : off < -0.5 ? off + 0.5 : 0.0;
}

/* A speed brought to within half a unit of the measured one. `level` is that one without the car's tilt:
 * the console lost once in a frame what lies between the two, so a tick loses half of it */
static inline f32 racerFollow(f32 speed, f32 measured, f32 level) {
    if (gTickRate == 2) {
        return speed - racerOff(speed, measured);
    }
    return speed - (racerOff(speed, measured) + racerOff(speed, level)) * 0.5;
}

/* The limit of a push that is given each frame to a speed below it. The push that reaches the limit goes past
 * it, by anything up to the whole of itself; half pushes go past by half as much. A quarter of the push
 * more brings them to the console's speed on the average */
static inline f64 racerLimit(f64 limit, f64 push) {
    return gTickRate == 2 ? limit : limit + push * 0.25;
}

/* A time in ticks that something runs for in whole frames: an odd one lasted to its last frame's end */
static inline s32 racerTicks(s32 ticks) {
    return gTickRate == 2 ? ticks : (ticks + 1) & ~1;
}

/* n / d, rounded down */
static inline s32 racerFloor(s32 n, s32 d) {
    return n >= 0 ? n / d : -((d - 1 - n) / d);
}

/* An angle that goes a part of the way each frame, x += way * updateRate >> shift. The frame's second
 * tick finds the first one's half gone already and allows for it, so both add up to the frame's number */
static inline s32 racerEase(s32 way, s32 updateRate, s32 shift) {
    if (gTickRate == 2) {
        return way * updateRate >> shift;
    }
    return tickSplit(gTickWhole ? way * 2 >> shift : racerFloor(way * 2, (1 << shift) - 1));
}

/* As racerEase for x += (way >> shift) * updateRate: gives the number before it is multiplied */
static inline s32 racerReach(s32 way, s32 shift) {
    return gTickRate == 2 || gTickWhole ? way >> shift : racerFloor(way, (1 << shift) - 1);
}

/* The steering's way to the stick, way * updateRateF / slowness, by at least one each frame */
static inline s32 racerSteer(s32 way, f32 updateRateF, f32 slowness) {
    f32 step;
    s32 value;

    step = way * updateRateF / slowness;
    if (gTickRate != 2) {
        step *= 2.0f;
        if (!gTickWhole) {
            step /= 1.0f - updateRateF / slowness;
        }
    }
    value = step;
    if (way != 0 && value == 0) {
        value = way > 0 ? 1 : -1;
    }
    return tickSplit(value);
}

#endif
