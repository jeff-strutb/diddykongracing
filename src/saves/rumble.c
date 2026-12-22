/* rumble.c: the rumble pak: what shakes, how strongly and for how long. A strength between the
 * two ends is made by switching the motor on in some frames only.
 */
#include "save.h"

#define RUMBLE_KINDS 19
#define RUMBLE_NONE -1
#define SCAN_FRAMES 120                 /* how often new rumble paks are looked for */
#define LONGEST_RUMBLE 600
#define REST_AFTER_LONGEST -300
#define ALWAYS_ON 490.0
#define ALWAYS_OFF 3.6
#define DUTY_FULL 256

s32 sharedTurn(void);
u8 joypadPlug(s32 player);
s32 osPfsIsPlug(OSMesgQueue *queue, u8 *plugged);
s32 rumbleFind(OSMesgQueue *queue, OSPfs *pfs, s32 channel);
s32 rumbleOff(OSPfs *pfs);
s32 rumbleOn(OSPfs *pfs);

s32 rumbleController(s32 player);
void rumbleSet(s16 player, s16 strength, s16 time);
void rumbleStopAll(void);

/* @implements 0x80072250 us rumbleController
   WHAT IT DOES: which controller a player holds
   HOW: players 1 and 2 are exchanged when the objects' code says so
   WAITS: no
   entry: player; exit: the controller's number */
s32 rumbleController(s32 player) {
    if (player == 0 || player == 1) {
        if (sharedTurn()) {
            player = 1 - player;
        }
    }
    return joypadPlug(player);
}

/* @implements 0x80072298 us rumbleEnable
   WHAT IT DOES: allows rumble or forbids it
   HOW: allowed: looks for paks at the next frame; forbidden: stops every motor
   WAITS: no
   entry: on; exit: gRumbleOn */
void rumbleEnable(u8 on) {
    gRumbleOn = on;
    if (on) {
        gRumbleScanTimer = SCAN_FRAMES + 1;
        gRumbleActive = 15;
    } else {
        rumbleStopAll();
    }
}

/* @implements 0x800722E8 us rumbleHasPak
   WHAT IT DOES: says whether a player has a rumble pak
   HOW: his controller's bit of gRumblePaks
   WAITS: no
   entry: player; exit: not 0 when there is one (unreached) */
s32 rumbleHasPak(s16 player) {
    s32 controller;

    if (player < 0 || player >= CONTROLLERS) {
        return 0;
    }
    controller = rumbleController(player);
    return gRumblePaks & (u8) (1 << controller);
}

/* @draft 0x80072348 us rumbleStart
   WHAT IT DOES: shakes a player's controller in one of the 19 ways
   HOW: the way that runs already is only made longer
   WAITS: no
   entry: player, kind; exit: gRumbles */
void rumbleStart(s16 player, u8 kind) {
    u16 controller;
    Rumble *rumble;

    if (kind < RUMBLE_KINDS && player >= 0 && player < CONTROLLERS) {
        controller = rumbleController(player);
        rumble = &gRumbles[controller];
        if (kind == rumble->kind) {
            if (rumble->age < 0) {
                rumble->age = REST_AFTER_LONGEST;
            }
            rumble->time = RUMBLE_TIME(kind);
        } else {
            rumble->kind = kind;
            if (RUMBLE_STRENGTH(kind) != 0) {
                rumbleSet(player, RUMBLE_STRENGTH(kind), RUMBLE_TIME(kind));
            }
        }
    }
}

/* @draft 0x80072424 us rumbleStartScaled
   WHAT IT DOES: as rumbleStart, with a part of the strength
   HOW: the part is kept between 0 and 1
   WAITS: no
   entry: player, kind, part; exit: gRumbles */
void rumbleStartScaled(s16 player, u8 kind, f32 part) {
    u16 controller;
    Rumble *rumble;

    if (kind < RUMBLE_KINDS && player >= 0 && player < CONTROLLERS) {
        controller = rumbleController(player);
        rumble = &gRumbles[controller];
        if (kind == rumble->kind) {
            if (rumble->age < 0) {
                rumble->age = REST_AFTER_LONGEST;
            }
            rumble->time = RUMBLE_TIME(kind);
        } else {
            if (part < 0.0f) {
                part = 0.0f;
            }
            if (part > 1.0f) {
                part = 1.0f;
            }
            rumble->kind = kind;
            if (RUMBLE_STRENGTH(kind) != 0) {
                rumbleSet(player, RUMBLE_STRENGTH(kind) * part, RUMBLE_TIME(kind));
            }
        }
    }
}

/* @draft 0x80072578 us rumbleSet
   WHAT IT DOES: starts a player's motor with a strength and a time
   HOW: the strength counts squared, by a tenth
   WAITS: no
   entry: player, strength, frames; exit: gRumbles, gRumbleActive */
void rumbleSet(s16 player, s16 strength, s16 time) {
    s16 controller;
    s32 duty;
    Rumble *rumble;

    if (gRumbleOn && player >= 0 && player < CONTROLLERS) {
        controller = rumbleController(player);
        gRumbleActive |= 1 << controller;
        gRumbleMotorOn &= ~(1 << controller);
        duty = strength * strength * 0.1;
        rumble = &gRumbles[controller];
        rumble->time = time;
        rumble->strength = rumble->duty = duty;
    }
}

/* @implements 0x8007267C us rumbleStop
   WHAT IT DOES: ends a player's rumble
   HOW: no time left; the motor is marked as running so that the next tick stops it
   WAITS: no
   entry: player; exit: gRumbles (unreached) */
void rumbleStop(s16 player) {
    s16 controller;
    Rumble *rumble;

    if (player >= 0 && player < CONTROLLERS) {
        controller = rumbleController(player);
        gRumbleMotorOn |= 1 << controller;
        rumble = &gRumbles[controller];
        rumble->time = RUMBLE_NONE;
        rumble->kind = RUMBLE_NONE;
        rumble->age = 0;
    }
}

/* @implements 0x80072708 us rumbleStopAll
   WHAT IT DOES: stops every motor in the next three frames
   HOW: gRumbleReset
   WAITS: no
   entry: nothing; exit: gRumbleReset */
void rumbleStopAll(void) {
    gRumbleReset = 3;
}

/* @draft 0x80072718 us rumbleTick
   WHAT IT DOES: once a frame, runs the motors
   HOW: every 120 frames looks for new rumble paks; then each controller that shakes has its motor on,
   off, or on in the frames in which its duty passes 256
   WAITS: for the serial interface
   entry: frames passed; exit: gRumbles and the bits */
void rumbleTick(s32 ticks) {
    Rumble *rumble;
    s32 failed;
    u8 i;
    u8 bit;
    u8 plugged;

    if (gRumbleActive != 0 || gRumbleReset != 0) {
        gRumbleScanTimer += ticks;
        if (gRumbleScanTimer > SCAN_FRAMES) {
            gRumbleScanTimer = 0;
            osPfsIsPlug(gPakQueue, &plugged);
            for (i = 0, bit = 1; i < CONTROLLERS; i++, bit <<= 1) {
                if ((plugged & bit) && !(~gRumbleActive & gRumblePaks & bit)) {
                    if (rumbleFind(gPakQueue, &gPaks[i], i) != 0) {
                        gRumbleActive &= ~bit;
                        gRumbleMotorOn &= ~bit;
                        gRumblePaks &= ~bit;
                    } else {
                        gRumblePaks |= bit;
                    }
                }
            }
        }
        if (gRumblePaks != 0 || gRumbleReset != 0) {
            failed = 0;
            if (gRumbleReset != 0) {
                osPfsIsPlug(gPakQueue, &plugged);
            }
            for (i = 0, bit = 1, rumble = gRumbles; i < CONTROLLERS; i++, bit <<= 1, rumble++) {
                if (gRumbleReset != 0) {
                    rumble->kind = rumble->duty = rumble->time = RUMBLE_NONE;
                    if (!(plugged & bit)) {
                        continue;
                    }
                    if (rumbleFind(gPakQueue, &gPaks[i], i) == 0) {
                        rumbleOff(&gPaks[i]);
                    }
                    continue;
                }
                if (gRumbleActive & gRumblePaks & bit) {
                    if (rumble->time <= 0) {
                        gRumbleActive &= ~bit;
                        rumble->kind = RUMBLE_NONE;
                        rumble->age = 0;
                        rumbleOff(&gPaks[i]);
                        continue;
                    }
                    rumble->time -= ticks;
                    rumble->age += ticks;
                    if (rumble->age < 0) {
                        continue;
                    }
                    if (rumble->age > LONGEST_RUMBLE) {
                        gRumbleActive &= ~bit;
                        rumble->kind = RUMBLE_NONE;
                        rumble->age = REST_AFTER_LONGEST;
                        rumbleOff(&gPaks[i]);
                        continue;
                    }
                    if (rumble->strength > ALWAYS_ON) {
                        if (!(gRumbleMotorOn & bit)) {
                            failed |= rumbleOn(&gPaks[i]);
                            gRumbleMotorOn |= bit;
                        }
                    } else if (rumble->strength < ALWAYS_OFF) {
                        if (gRumbleMotorOn & bit) {
                            failed |= rumbleOff(&gPaks[i]);
                            gRumbleMotorOn &= ~bit;
                        }
                    } else if (rumble->duty >= DUTY_FULL) {
                        if (!(gRumbleMotorOn & bit)) {
                            failed |= rumbleOn(&gPaks[i]);
                            gRumbleMotorOn |= bit;
                        }
                        rumble->duty -= DUTY_FULL;
                    } else {
                        if (gRumbleMotorOn & bit) {
                            failed |= rumbleOff(&gPaks[i]);
                            gRumbleMotorOn &= ~bit;
                        }
                        rumble->duty = rumble->duty + rumble->strength + 4;
                    }
                }
            }
            if (failed) {
                gRumblePaks = 0;
            }
            if (gRumbleReset != 0) {
                gRumbleReset--;
            }
        }
    }
}
