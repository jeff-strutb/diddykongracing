/* vehiclesound.c: the engines of the racers. Each frame a racer's own function works out how high
 * and how loud its engine is, by speed for a car and by throttle for a hovercraft or a plane; then
 * all of them are played as the players hear them. The other racers share two places: the loudest
 * two are heard.
 */
#include "game.h"
#include "racer.h"
#include "audio.h"
#include "netrace.h"

#define AUDIO_COLOUR 0xFFFFFF
#define CHARACTERS 10
#define NO_PLAYER -1
#define BUTTON_A 0x8000
#define BUTTON_B 0x4000
#define SOUND_SKID 25
#define SOUND_DIVE 317
#define STEPS 5                 /* an engine sound's table of pitches and volumes */
#define BOOST_MOST 10
#define PLAYERS 4
#define SLOTS 2
#define SLOT_EMPTY 0
#define SLOT_NEW 1              /* waits one of the console's frames for the sound before it to end */
#define SLOT_PLAYING 2
#define SLOT_HOLD 60            /* ticks before a slot is taken from another racer again */
#define HEARD 1500.0f
#define HEARD_SQUARED 2250000.0f
#define ENGINE_OFF 1
#define PITCH_LEAST 0.05

enum {
    VEHICLE_CAR,
    VEHICLE_HOVERCRAFT,
    VEHICLE_PLANE
};

extern VehicleSound *gVehicleSlots[SLOTS];
extern VehicleSound *gVehicleSound;
extern Racer *gVehicleRacer;
extern u8 gVehicleSoundsOn;
extern s32 gVehicleSlotTimer;
static u8 gVehicleSlotWaits[SLOTS];     /* ticks a new one waits */

#define NET_SOUNDS 32
static VehicleSound *gNetSounds[NET_SOUNDS];     /* those a network race made */

/* what bananas add to an engine's pitch, a frame later
   entry: what they add now, how many count, ticks */
static f32 vehicleBoost(f32 now, s32 bananas, s32 ticks) {
    if (now < 0.05 * bananas) {
        return now + 0.05 * bananas / (bananas * 64) * (ticks * 0.5);
    } else if (now > 0.05 * bananas) {
        return 0.05 * bananas;
    }
    return now;
}

/* and as it goes away */
static f32 vehicleBoostFade(f32 now, s32 ticks) {
    return ticks == 2 ? now * 0.95 : now * tickKeep(0.95f, ticks);
}

/* @implements 0x80004B40 us vehicleSoundNew
   WHAT IT DOES: makes a racer's engine sounds
   HOW: from the row for the character and vehicle; the pitches are kept there times 10000
   WAITS: no
   entry: the character, at most 11, the vehicle; exit: the sounds, silent until updated */
VehicleSound *vehicleSoundNew(s32 character, s32 vehicle) {
    static s32 gVehicleSlotsFresh = 1;
    s32 i;
    s32 j;
    f32 ratio;
    static const VehicleSoundDef silent;
    const VehicleSoundTable *table;
    const VehicleSoundDef *def;
    VehicleSound *sound;
    s32 row;
    u16 wanted;
    u16 step;

    if (character >= 11) {
        character = 11;
    }
    if (gVehicleSlotsFresh) {
        for (i = 0; i != SLOTS; i++) {
            gVehicleSlots[i] = NULL;
        }
        gVehicleSlotsFresh = FALSE;
    }
    table = packFile(PACK_SOUND, PACK_SOUND_VEHICLES);
    row = vehicle * CHARACTERS;
    if (row >= 0 && row + character < table->count) {
        def = &table->rows[row + character];
    } else {
        def = &silent;          /* a vehicle that has no row */
    }
    sound = memAllocOutside(sizeof(VehicleSound), AUDIO_COLOUR);
    if (netRaceIsOn()) {
        for (i = 0; i < NET_SOUNDS - 1 && gNetSounds[i] != NULL; i++) {}
        gNetSounds[i] = sound;
    }
    sound->idleSound = def->idleSound;
    sound->idleVolume = def->idleVolume;
    sound->idlePitchSlow = def->idlePitchSlow;
    sound->idlePitchFast = def->idlePitchFast;
    sound->vs_64 = def->vs_3A;
    sound->throttleMax = def->throttleMax / 10000.0f;
    sound->throttleUp = def->throttleUp / 10000.0f;
    sound->throttleDown = def->throttleDown / 10000.0f;
    sound->rollPitch = def->rollPitch / 10000.0f;
    sound->climbPitch = def->climbPitch / 10000.0f;
    sound->slidePitch = def->slidePitch / 10000.0f;
    sound->vs_B8 = def->vs_3B;
    sound->speedPitch = def->speedPitch / 10000.0f;
    sound->diving = FALSE;
    for (i = 0; i < 2; i++) {
        sound->sounds[i] = def->sounds[i];
        for (j = 0; j < STEPS; j++) {
            sound->pitchSpeeds[i][j] = def->pitchSpeeds[i][j];
            sound->pitches[i][j] = def->pitches[i][j];
            sound->volumeSpeeds[i][j] = def->volumeSpeeds[i][j];
            sound->volumes[i][j] = def->volumes[i][j];
        }
    }
    sound->slotState = SLOT_EMPTY;
    sound->lastDistance[0] = 0.0f;
    sound->basePitch = def->basePitch / 100.0f;
    if (row == VEHICLE_CAR * CHARACTERS) {
        sound->volume[0] = sound->volumes[0][0];
        sound->pitch[0] = sound->pitches[0][0] / 10000.0f;
        sound->volume[1] = sound->volumes[1][0];
        sound->pitch[1] = sound->pitches[1][0] / 10000.0f;
    } else {
        sound->pitch[0] = sound->basePitch;
        wanted = sound->basePitch * 10000.0f;
        step = 0;
        while (wanted >= sound->pitches[0][step] && step < 4) {
            step++;
        }
        if (step != 0) {
            step--;
        }
        ratio = (f32) (wanted - sound->pitches[0][step]) / (f32) (sound->pitches[0][step + 1] - sound->pitches[0][step]);
        sound->volume[0] = sound->volumes[0][step] + (sound->volumes[0][step + 1] - sound->volumes[0][step]) * ratio;
    }
    return sound;
}

/* @implements 0x800050D0 us vehicleSoundUpdate
   WHAT IT DOES: a frame of a racer's engine
   HOW: during the start's countdown a player's buttons are read here; then the vehicle's own function
   WAITS: no
   entry: the racer, buttons pressed and held, ticks; exit: the pitch and volume are set, not yet played */
void vehicleSoundUpdate(Object *obj, u32 pressed, u32 held, s32 ticks) {
    if (netRaceIsTicking()) {
        netVehicleNote(obj, pressed, held);
        return;
    }
    if (gVehicleSoundsOn) {
        gVehicleRacer = obj->data.racer;
        gVehicleSound = gVehicleRacer->vehicleSound;
        if (gVehicleSound != NULL) {
            if (raceCountdown() != 0 && gVehicleRacer->playerIndex != NO_PLAYER && !netRaceIsOn()) {
                held = joypadHeld(gVehicleRacer->playerIndex);
                pressed = joypadNew(gVehicleRacer->playerIndex);
            }
            if (gVehicleSound->sounds[0] == 0) {
                gVehicleSound->x = -32000.0f;
                gVehicleSound->y = -32000.0f;
                gVehicleSound->z = -32000.0f;
            } else {
                gVehicleSound->x = obj->trans.x;
                gVehicleSound->y = obj->trans.y;
                gVehicleSound->z = obj->trans.z;
                switch (gVehicleRacer->vehicleBefore) {
                    case VEHICLE_HOVERCRAFT:
                        vehicleSoundHovercraft(obj, pressed, held, ticks);
                        break;
                    case VEHICLE_PLANE:
                        vehicleSoundPlane(obj, pressed, held, ticks);
                        break;
                    default:
                        vehicleSoundCar(obj, pressed, held, ticks);
                        break;
                }
            }
        }
    }
}

/* @draft 0x80005254 us vehicleSoundCar
   WHAT IT DOES: works out a car's engine, and plays its braking
   HOW: pitch and volume from the row's tables by speed, raised by a boost, a jump and the throttle
        held; both go half the way each frame, and tremble for a player
   WAITS: no
   entry: the racer, buttons pressed and held, ticks; exit: gVehicleSound is set.
   The original's fault: its loop over two engine sounds does the first only. */
void vehicleSoundCar(Object *obj, u32 pressed, u32 held, s32 ticks) {
    s32 step;
    s32 percent;
    u32 accelerating;
    f32 speed;
    f32 ratio;
    f32 low;
    f32 high;
    f32 pitch;
    s32 i;
    f32 volumeChange;
    f32 pitchChange;
    f32 skidSpeed;
    f32 skidPitch;
    u8 volume;

    if (gVehicleRacer->hopPause) {
        speed = 12.0f;
    } else {
        speed = gVehicleRacer->forwardSpeed;
    }
    if (speed < 0.0f) {
        speed = -speed;
    }
    percent = (s32) (speed / 16 * 100.0f) + 5;
    if (percent > 100) {
        percent = 100;
    }
    accelerating = held & BUTTON_A;
    for (i = 0; i != 1; i++) {
        if (gVehicleSound->sounds[i] != 0) {
            step = 0;
            while ((percent < gVehicleSound->volumeSpeeds[i][step] || percent > gVehicleSound->volumeSpeeds[i][step + 1])
                   && step < STEPS - 2) {
                step++;
            }
            ratio = (f32) (percent - gVehicleSound->volumeSpeeds[i][step])
                    / (f32) (gVehicleSound->volumeSpeeds[i][step + 1] - gVehicleSound->volumeSpeeds[i][step]);
            volume = gVehicleSound->volumes[i][step]
                     + (gVehicleSound->volumes[i][step + 1] - gVehicleSound->volumes[i][step]) * ratio;
            step = 0;
            while ((percent < gVehicleSound->pitchSpeeds[i][step] || percent > gVehicleSound->pitchSpeeds[i][step + 1])
                   && step < STEPS - 2) {
                step++;
            }
            ratio = (f32) (percent - gVehicleSound->pitchSpeeds[i][step])
                    / (f32) (gVehicleSound->pitchSpeeds[i][step + 1] - gVehicleSound->pitchSpeeds[i][step]);
            low = gVehicleSound->pitches[i][step] / 10000.0f;
            high = gVehicleSound->pitches[i][step + 1] / 10000.0f;
            if (percent > 50 && gVehicleRacer->bananas != 0) {
                if (gVehicleRacer->bananas <= BOOST_MOST) {
                    step = gVehicleRacer->bananas;
                } else {
                    step = BOOST_MOST;
                }
                gVehicleSound->boostPitch = vehicleBoost(gVehicleSound->boostPitch, step, ticks);
                pitch = (high - low) * ratio + low + gVehicleSound->boostPitch;
            } else {
                gVehicleSound->boostPitch = vehicleBoostFade(gVehicleSound->boostPitch, ticks);
                pitch = (high - low) * ratio + low + gVehicleSound->boostPitch;
            }
            if (gVehicleRacer->slideSide) {
                gVehicleSound->jumpPitch += (0.13 - gVehicleSound->jumpPitch) * tickShare(0.125f, ticks);
            } else {
                gVehicleSound->jumpPitch *= tickKeep(0.25f, ticks);
            }
            pitch += gVehicleSound->jumpPitch;
            if (gVehicleRacer->wheelsDown == 0 && gVehicleRacer->playerIndex != NO_PLAYER) {
                pitch += 0.3;
            }
            pitchChange = (pitch - gVehicleSound->pitch[i]) * tickShare(0.5f, ticks);
            volumeChange = (volume - gVehicleSound->volume[i]) * tickShare(0.5f, ticks);
            if (gVehicleRacer->playerIndex != NO_PLAYER) {
                if (gTickWhole && randomRange(0, 10) < 7) {
                    step = randomRange(0, 10);
                    gVehicleSound->jitter += step - 5;
                    if (gVehicleSound->jitter > 5) {
                        gVehicleSound->jitter = 5;
                    } else if (gVehicleSound->jitter < -5) {
                        gVehicleSound->jitter = -5;
                    }
                }
                /* from here on: how strongly it trembles; it goes as far off as with the console's frames */
                speed = gVehicleSound->jitter / 5.0f * (2.0f * tickShare(0.5f, ticks));
                pitchChange += 0.02 * speed;
                volumeChange += 5.0f * speed;
            }
            if (accelerating && gVehicleSound->holdPitch < 0.4) {
                gVehicleSound->holdPitch += (f32) ticks * 0.01;
                if (gVehicleSound->holdPitch > 0.4) {
                    gVehicleSound->holdPitch = 0.4f;
                }
            }
            if (!accelerating && gVehicleSound->holdPitch > 0.0f) {
                gVehicleSound->holdPitch -= (f32) ticks * 0.005;
                if (gVehicleSound->holdPitch < 0.0f) {
                    gVehicleSound->holdPitch = 0.0f;
                }
            }
            gVehicleSound->pitch[i] += pitchChange;
            if (accelerating) {
                gVehicleSound->volume[i] += volumeChange;
            } else {
                gVehicleSound->volume[i] = 35.0f;
            }
        }
    }
    if ((gVehicleRacer->skidSound != NULL || gVehicleRacer->unusedSkidSound != NULL || !(held & BUTTON_B)
         || gVehicleRacer->forwardSpeed > -0.1 || gVehicleRacer->vehicle == 4)
        && gVehicleSound->skid != NULL) {
        soundStop(gVehicleSound->skid);
        gVehicleSound->skid = NULL;
    } else if ((pressed & BUTTON_B) && gVehicleSound->skid == NULL && gVehicleRacer->playerIndex >= 0) {
        if (gVehicleRacer->forwardSpeed < 0.0f) {
            skidSpeed = -gVehicleRacer->forwardSpeed;
        } else {
            skidSpeed = gVehicleRacer->forwardSpeed;
        }
        if (skidSpeed > 12.0f) {
            skidSpeed = 12.0f;
        }
        soundPlayRaw(SOUND_SKID, &gVehicleSound->skid);
        skidPitch = skidSpeed * 0.5 / 12.0 + 0.5;
        if (gVehicleSound->skid != NULL) {
            soundSend(gVehicleSound->skid, SOUND_EVT_PITCH, *(u32 *) &skidPitch);
        }
        gVehicleSound->skidVolume = 110;
        gVehicleSound->skidTime = 0;
    }
    if (gVehicleSound->skid != NULL) {
        if (gVehicleRacer->wheelsDown == 0) {
            gVehicleSound->skidTime += ticks;
        } else {
            gVehicleSound->skidTime = 0;
        }
        if (gVehicleSound->skidTime >= 10) {
            soundSend(gVehicleSound->skid, SOUND_EVT_VOLUME, 0);
        } else {
            soundSend(gVehicleSound->skid, SOUND_EVT_VOLUME, gVehicleSound->skidVolume << 8);
            soundSetReverbAt(gVehicleSound->skid, obj->trans.x, obj->trans.y, obj->trans.z);
        }
    }
    gVehicleSound->speed = percent;
    if (accelerating) {
        gVehicleSound->acceleratedVolume = gVehicleSound->volume[0];
    }
}

/* @implements 0x80005D08 us vehicleSoundHovercraft
   WHAT IT DOES: works out a hovercraft's engine
   HOW: the row's pitch raised by the throttle, the speed, sliding and a boost, an eighth of the way
        each frame; the volume from the row's table by that pitch
   WAITS: no
   entry: the racer, buttons pressed and held, ticks; exit: gVehicleSound is set */
void vehicleSoundHovercraft(Object *obj, u32 pressed, u32 held, s32 ticks) {
    s32 angle;
    f32 speed;
    f32 ratio;
    s32 boost;
    f32 sideways;
    f32 slide;
    f32 pitch;
    u16 wanted;
    u8 step;
    u8 volume;

    if (raceCountdown() == 0) {
        speed = sqrtf(obj->velX * obj->velX + obj->velZ * obj->velZ);
    } else {
        speed = 0.0f;
    }
    pitch = gVehicleSound->basePitch;
    if (held & BUTTON_A) {
        gVehicleSound->throttle += gVehicleSound->throttleUp * ticks;
        if (gVehicleSound->throttle > gVehicleSound->throttleMax) {
            gVehicleSound->throttle = gVehicleSound->throttleMax;
        }
    } else {
        gVehicleSound->throttle -= gVehicleSound->throttleDown * ticks;
    }
    if (gVehicleSound->throttle < 0.0f) {
        gVehicleSound->throttle = 0.0f;
    }
    angle = -gVehicleRacer->cameraYaw - (gVehicleRacer->heading & 0xFFFF) + 0x8000;
    if (angle > 0x8000) {
        angle -= 0xFFFF;
    }
    if (angle < -0x8000) {
        angle += 0xFFFF;
    }
    sideways = mathSinf(angle);
    if (sideways < 0.0f) {
        sideways = -sideways;
    }
    if (cameraInCutscene() == 0 && raceCountdown() == 0) {
        slide = gVehicleSound->slidePitch * sideways * speed / 15.0;
    } else {
        slide = 0.0f;
    }
    if (hudIsInPlace() == 0) {
        gVehicleSound->throttle = 0.0f;
    }
    if (speed > 10.0) {
        speed -= 10.0;
    } else {
        speed = 0.0f;
    }
    if (speed != 0.0 && gVehicleRacer->bananas != 0) {
        boost = (gVehicleRacer->bananas <= BOOST_MOST) ? gVehicleRacer->bananas : BOOST_MOST;
        gVehicleSound->boostPitch = vehicleBoost(gVehicleSound->boostPitch, boost, ticks);
        pitch += gVehicleSound->boostPitch;
    } else {
        gVehicleSound->boostPitch = vehicleBoostFade(gVehicleSound->boostPitch, ticks);
        pitch += gVehicleSound->boostPitch;
    }
    pitch += speed * gVehicleSound->speedPitch + slide + gVehicleSound->throttle;
    if (gVehicleRacer->playerIndex != NO_PLAYER && gVehicleRacer->wheelsDown == 0 && gVehicleRacer->floatTime < 4
        && raceCountdown() == 0) {
        pitch += 0.3;
    }
    gVehicleSound->pitch[0] += (pitch - gVehicleSound->pitch[0]) * tickShare(0.125f, ticks);
    if (gVehicleSound->pitch[0] > 6.5534) {
        gVehicleSound->pitch[0] = 6.5534f;
    }
    wanted = gVehicleSound->pitch[0] * 10000.0f;
    step = 0;
    while (wanted >= gVehicleSound->pitches[0][step] && step < 4) {
        step++;
    }
    if (step == 4) {
        volume = gVehicleSound->volumes[0][step];
    } else {
        if (step != 0) {
            step--;
        }
        ratio = (f32) (wanted - gVehicleSound->pitches[0][step])
                / (f32) (gVehicleSound->pitches[0][step + 1] - gVehicleSound->pitches[0][step]);
        volume = gVehicleSound->volumes[0][step]
                 + (gVehicleSound->volumes[0][step + 1] - gVehicleSound->volumes[0][step]) * ratio;
    }
    gVehicleSound->volume[0] += (volume - gVehicleSound->volume[0]) * tickShare(0.125f, ticks);
    gVehicleSound->pitch[1] = 1.0f;
    gVehicleSound->volume[1] = 0.0f;
}

/* @implements 0x800063EC us vehicleSoundPlane
   WHAT IT DOES: works out a plane's engine
   HOW: as the hovercraft's, with climbing and rolling for the sliding; the dive has its own sound
   WAITS: no
   entry: the racer, buttons pressed and held, ticks; exit: gVehicleSound is set */
void vehicleSoundPlane(Object *obj, u32 pressed, u32 held, s32 ticks) {
    f32 speed;
    f32 pitchSine;
    f32 rollSine;
    f32 ratio;
    u16 wanted;
    u8 step;
    u8 volume;
    f32 pitch;
    s32 boost;
    f32 climb;
    f32 roll;

    if (raceCountdown() == 0) {
        speed = sqrtf(obj->velX * obj->velX + obj->velZ * obj->velZ + obj->velY * obj->velY);
    } else {
        speed = 0.0f;
    }
    if (speed < 2.0f) {
        gVehicleSound->volume[0] += (gVehicleSound->idleVolume - gVehicleSound->volume[0]) * tickShare(0.125f, ticks);
    } else {
        wanted = gVehicleSound->pitch[0] * 10000.0f;
        step = 0;
        while (wanted >= gVehicleSound->pitches[0][step] && step < 4) {
            step++;
        }
        if (step == 4) {
            volume = gVehicleSound->volumes[0][step];
        } else {
            if (step != 0) {
                step--;
            }
            ratio = (f32) (wanted - gVehicleSound->pitches[0][step])
                    / (f32) (gVehicleSound->pitches[0][step + 1] - gVehicleSound->pitches[0][step]);
            volume = gVehicleSound->volumes[0][step]
                     + (gVehicleSound->volumes[0][step + 1] - gVehicleSound->volumes[0][step]) * ratio;
        }
        gVehicleSound->volume[0] += (volume - gVehicleSound->volume[0]) * tickShare(0.125f, ticks);
    }
    pitch = gVehicleSound->basePitch;
    if (held & BUTTON_A) {
        gVehicleSound->throttle += gVehicleSound->throttleUp * ticks;
        if (gVehicleSound->throttle > gVehicleSound->throttleMax) {
            gVehicleSound->throttle = gVehicleSound->throttleMax;
        }
    } else {
        gVehicleSound->throttle -= gVehicleSound->throttleDown * ticks;
    }
    if (gVehicleSound->throttle < 0.0f) {
        gVehicleSound->throttle = 0.0f;
    }
    if (hudIsInPlace() == 0) {
        gVehicleSound->throttle = 0.0f;
    }
    pitch += gVehicleSound->throttle;
    pitchSine = mathSinf(obj->trans.pitch);
    rollSine = mathSinf(obj->trans.roll);
    climb = gVehicleSound->climbPitch * pitchSine;
    roll = gVehicleSound->rollPitch * rollSine;
    if (roll < 0.0f) {
        roll = -roll;
    }
    pitch += climb + roll;
    if (speed > 10.0) {
        speed -= 10.0;
    } else {
        speed = 0.0f;
    }
    pitch += speed * gVehicleSound->speedPitch;
    if (speed != 0.0 && gVehicleRacer->bananas != 0) {
        boost = (gVehicleRacer->bananas <= BOOST_MOST) ? gVehicleRacer->bananas : BOOST_MOST;
        gVehicleSound->boostPitch = vehicleBoost(gVehicleSound->boostPitch, boost, ticks);
        pitch += gVehicleSound->boostPitch;
    } else {
        gVehicleSound->boostPitch = vehicleBoostFade(gVehicleSound->boostPitch, ticks);
        pitch += gVehicleSound->boostPitch;
    }
    gVehicleSound->pitch[0] += (pitch - gVehicleSound->pitch[0]) * tickShare(0.125f, ticks);
    if (gVehicleSound->pitch[0] > 6.5534) {
        gVehicleSound->pitch[0] = 6.5534f;
    }
    gVehicleSound->pitch[1] = 1.0f;
    gVehicleSound->volume[1] = 0.0f;
    if (gVehicleRacer->playerIndex != NO_PLAYER && gVehicleRacer->spins != 0 && !gVehicleSound->diving) {
        gVehicleSound->diving = TRUE;
        soundPlay(SOUND_DIVE, &gVehicleSound->dive);
    } else if (gVehicleRacer->spins == 0) {
        gVehicleSound->diving = FALSE;
        if (gVehicleSound->dive != NULL) {
            soundStop(gVehicleSound->dive);
        }
    }
}

/* @implements 0x80006AC8 us vehicleSoundFree
   WHAT IT DOES: stops and frees a racer's engine sounds
   HOW: also takes them out of the two shared places
   WAITS: no
   entry: the racer; exit: vehicleSound is NULL */
void vehicleSoundFree(Object *obj) {
    s32 i;

    if (netRaceIsTicking()) {
        obj->data.racer->vehicleSound = NULL;       /* (vehicleSoundsFreeAll) */
        return;
    }
    gVehicleSound = obj->data.racer->vehicleSound;
    if (gVehicleSound != NULL) {
        for (i = 0; i != 2; i++) {
            if (gVehicleSound->engines[i] != NULL) {
                soundStop(gVehicleSound->engines[i]);
                gVehicleSound->engines[i] = NULL;
            }
        }
        if (gVehicleSound->idle != NULL) {
            soundStop(gVehicleSound->idle);
            gVehicleSound->idle = NULL;
        }
        if (gVehicleSound->skid != NULL) {
            soundStop(gVehicleSound->skid);
            gVehicleSound->skid = NULL;
        }
        for (i = 0; i != SLOTS; i++) {
            if (gVehicleSlots[i] == gVehicleSound) {
                gVehicleSlots[i] = NULL;
            }
        }
        memFree(gVehicleSound);
        obj->data.racer->vehicleSound = NULL;
    }
}

/* The engines of a network race, whose racers are gone
   entry: nothing; exit: stopped and freed */
void vehicleSoundsFreeAll(void) {
    Object obj;
    Racer racer;
    s32 i;

    memset(&obj, 0, sizeof(obj));
    obj.data.racer = &racer;
    for (i = 0; i < NET_SOUNDS; i++) {
        if (gNetSounds[i] != NULL) {
            racer.vehicleSound = gNetSounds[i];
            vehicleSoundFree(&obj);
            gNetSounds[i] = NULL;
        }
    }
}

/* @implements 0x80006BFC us vehicleSoundDoppler
   WHAT IT DOES: works out how coming and going changes an engine's pitch
   HOW: by the change of the distance between listener and engine, 70 being the speed of sound; without
        a camera the effect is less the faster the listener drives
   WAITS: no
   entry: the listening racer, its place among the players, the cameras or NULL, the sounding racer,
   ticks; exit: its doppler is set */
static void vehicleSoundDoppler(Object *listener, s32 player, Camera *cameras, Object *source, s32 ticks) {
    Racer *racer;
    Racer *sourceRacer;
    f32 x;
    f32 y;
    f32 z;
    f32 speed;
    f32 cents;
    f32 closing;
    f32 distance;
    f32 amount;
    f32 keep;
    f32 way;

    sourceRacer = source->data.racer;
    racer = listener->data.racer;
    gVehicleSound = sourceRacer->vehicleSound;
    if (gVehicleSound != NULL) {
        if (racer->playerIndex >= 0 && racer->playerIndex < PLAYERS) {
            player = racer->playerIndex;
        }
        if (cameras != NULL) {
            x = cameras[player].trans.x;
            y = cameras[player].trans.y;
            z = cameras[player].trans.z;
            amount = 1.0f;
        } else {
            x = listener->trans.x;
            y = listener->trans.y;
            z = listener->trans.z;
            switch (racer->vehicle) {
                case VEHICLE_CAR:
                    speed = (racer->forwardSpeed >= 0.0f) ? racer->forwardSpeed : -racer->forwardSpeed;
                    break;
                case VEHICLE_HOVERCRAFT:
                    speed = sqrtf(listener->velX * listener->velX + listener->velZ * listener->velZ);
                    break;
                default:
                    speed = sqrtf(listener->velX * listener->velX + listener->velZ * listener->velZ
                                  + listener->velY * listener->velY);
                    break;
            }
            if (speed > 15.0f) {
                speed = 15.0f;
            }
            amount = 1.0f - speed / 15.0f;
        }
        distance = sqrtf((source->trans.x - x) * (source->trans.x - x) + (source->trans.y - y) * (source->trans.y - y)
                         + (source->trans.z - z) * (source->trans.z - z));
        closing = (gVehicleSound->lastDistance[player] - distance) / ticks;
        if (closing > 15.0f) {
            closing = 15.0f;
        } else if (closing < -15.0f) {
            closing = -15.0f;
        }
        cents = (s32) (logNatural(gVehicleSound->pitch[0]) * 1731.23404);
        cents = alCents2Ratio((s32) ((70.0f + closing) / (70.0f - closing) * cents));
        way = cents - gVehicleSound->pitch[0];
        if (ticks == 2) {
            gVehicleSound->doppler += (way - gVehicleSound->doppler) / 2;
            gVehicleSound->doppler *= amount;
        } else {
            /* half the way there and then the amount of it, in shares of a frame */
            keep = tickKeep(amount / 2, ticks);
            gVehicleSound->doppler = gVehicleSound->doppler * keep + way * (amount / 2) * (1.0f - keep) / (1.0f - amount / 2);
        }
        if (gVehicleSound->doppler > 0.8) {
            gVehicleSound->doppler = 0.8f;
        } else if (gVehicleSound->doppler < -0.8) {
            gVehicleSound->doppler = -0.8f;
        }
        gVehicleSound->lastDistance[player] = distance;
    }
}

/* @draft 0x80006FC8 us vehicleSoundsUpdate
   WHAT IT DOES: plays the engines of all racers
   HOW: a player's own two and the idling; with one or two players the other racers compete for two
        places by how loud they are, a place changing hands once a second at most
   WAITS: no
   entry: the racers, players first, their count, the cameras and their count, ticks; exit: nothing.
   The original's fault: the other racers' pan is taken from the first camera's direction. */
void vehicleSoundsUpdate(Object **racers, s32 count, Camera *cameras, u8 cameraCount, s32 ticks) {
    f32 dx;
    f32 dy;
    f32 dz;
    f32 near;
    f32 ratio;
    s32 j;
    s32 i;
    s32 k;
    Racer *racer;
    VehicleSound *sound;
    s32 louder;
    s32 best;
    s32 slot;
    u8 volume;
    f32 pitch;
    Racer *other;
    u8 loudness;

    for (i = 0; i < cameraCount; i++) {
        racer = racers[i]->data.racer;
        if (racer != NULL) {
            gVehicleSound = racer->vehicleSound;
        } else {
            gVehicleSound = NULL;
        }
        if (gVehicleSound != NULL && gVehicleSound->sounds[0] != 0) {
            if (racer->finished != 0 || cameraInCutscene() != 0) {
                dx = racers[i]->trans.x - cameras[i].trans.x;
                dy = racers[i]->trans.y - cameras[i].trans.y;
                dz = racers[i]->trans.z - cameras[i].trans.z;
                vehicleSoundDoppler(racers[i], i, cameras, racers[i], ticks);
                gVehicleSound->distance = sqrtf(dx * dx + dy * dy + dz * dz);
                if (gVehicleSound->distance < HEARD) {
                    near = (HEARD_SQUARED - gVehicleSound->distance * gVehicleSound->distance) / HEARD_SQUARED;
                    near = near * near;
                    gVehicleSound->pan = soundPanAt(dx, dz, cameras[i].trans.yaw);
                } else {
                    near = 0.0f;
                }
                if (racer->finished == 0) {
                    near = near * 0.5;
                }
            } else {
                near = 1.0f;
                gVehicleSound->pan = AL_PAN_CENTER;
                gVehicleSound->doppler = 0.0f;
            }
            if (gVehicleSound->speed < 70 && gVehicleSound->idleSound != 0 && cameraCount < 3 && near != 0.0
                && !(gVehicleSound->engineFlags & ENGINE_OFF)) {
                ratio = gVehicleSound->speed / 70.0f;
                volume = (gVehicleSound->idleVolume - gVehicleSound->idleVolume * ratio) * near;
                if (volume >= 16) {
                    if (gVehicleSound->idle == NULL) {
                        soundPlayRaw(gVehicleSound->idleSound, &gVehicleSound->idle);
                    }
                    pitch = gVehicleSound->idlePitchSlow / 100.0f
                            + (gVehicleSound->idlePitchFast / 100.0f - gVehicleSound->idlePitchSlow / 100.0f) * ratio;
                    if (gVehicleSound->idle != NULL) {
                        soundSetReverbAt(gVehicleSound->idle, racers[i]->trans.x, racers[i]->trans.y, racers[i]->trans.z);
                        soundSend(gVehicleSound->idle, SOUND_EVT_VOLUME, volume << 8);
                        soundSend(gVehicleSound->idle, SOUND_EVT_PITCH, *(u32 *) &pitch);
                        soundSetPriority(gVehicleSound->idle, 80);
                        soundSend(gVehicleSound->idle, SOUND_EVT_PAN, gVehicleSound->pan);
                    }
                } else if (gVehicleSound->idle != NULL) {
                    soundStop(gVehicleSound->idle);
                    gVehicleSound->idle = NULL;
                }
            } else if (gVehicleSound->idle != NULL) {
                soundStop(gVehicleSound->idle);
                gVehicleSound->idle = NULL;
            }
            for (j = 0; j < 2 && gVehicleSound->sounds[j] != 0 && near != 0.0; j++) {
                volume = gVehicleSound->volume[j] * near;
                pitch = gVehicleSound->pitch[j] + gVehicleSound->boostPitch + gVehicleSound->holdPitch
                        + gVehicleSound->doppler;
                if (pitch < PITCH_LEAST) {
                    pitch = 0.05f;
                }
                if (j == 0 && (gVehicleSound->engineFlags & ENGINE_OFF)) {
                    if (gVehicleSound->engines[0] != NULL) {
                        soundStop(gVehicleSound->engines[0]);
                        gVehicleSound->engines[0] = NULL;
                    }
                } else if (gVehicleSound->engines[j] != NULL && volume == 0) {
                    soundStop(gVehicleSound->engines[j]);
                    gVehicleSound->engines[j] = NULL;
                } else {
                    if (gVehicleSound->engines[j] == NULL) {
                        soundPlayRaw(gVehicleSound->sounds[j], &gVehicleSound->engines[j]);
                    }
                    if (gVehicleSound->engines[j] != NULL) {
                        soundSetReverbAt(gVehicleSound->engines[j], racers[i]->trans.x, racers[i]->trans.y,
                                         racers[i]->trans.z);
                        soundSend(gVehicleSound->engines[j], SOUND_EVT_VOLUME, volume << 8);
                        soundSend(gVehicleSound->engines[j], SOUND_EVT_PITCH, *(u32 *) &pitch);
                        soundSetPriority(gVehicleSound->engines[j], 80);
                        if (cameraCount != 1) {
                            gVehicleSound->pan = AL_PAN_CENTER;
                        }
                        soundSend(gVehicleSound->engines[j], SOUND_EVT_PAN, gVehicleSound->pan);
                    }
                }
            }
        }
    }
    if (cameraCount >= 3) {
        return;
    }
    for (j = cameraCount; j < count; j++) {
        racer = racers[j]->data.racer;
        if (racer != NULL) {
            gVehicleSound = racer->vehicleSound;
            if (gVehicleSound != NULL) {
                gVehicleSound->otherVolume = 0;
            }
        }
    }
    for (i = 0; i < cameraCount; i++) {
        racer = racers[i]->data.racer;
        for (j = cameraCount; j < count; j++) {
            other = racers[j]->data.racer;
            if (other != NULL) {
                gVehicleSound = other->vehicleSound;
                if (gVehicleSound != NULL) {
                    if (racer->finished != 0) {
                        dx = racers[j]->trans.x - cameras[i].trans.x;
                        dy = racers[j]->trans.y - cameras[i].trans.y;
                        dz = racers[j]->trans.z - cameras[i].trans.z;
                    } else {
                        dx = racers[j]->trans.x - racers[i]->trans.x;
                        dy = racers[j]->trans.y - racers[i]->trans.y;
                        dz = racers[j]->trans.z - racers[i]->trans.z;
                    }
                    gVehicleSound->distance = sqrtf(dx * dx + dy * dy + dz * dz);
                    if (gVehicleSound->distance < HEARD) {
                        near = (HEARD_SQUARED - gVehicleSound->distance * gVehicleSound->distance) / HEARD_SQUARED;
                        loudness = gVehicleSound->volume[0] * near;
                        if (loudness > 127) {
                            loudness = 127;
                        }
                        loudness = loudness * 0.8;
                        if (gVehicleSound->otherVolume < loudness) {
                            gVehicleSound->otherVolume = loudness;
                            gVehicleSound->pan = soundPanAt(dx, dz, cameras->trans.yaw);
                            if (racer->finished != 0) {
                                vehicleSoundDoppler(racers[i], i, cameras, racers[j], ticks);
                            } else {
                                vehicleSoundDoppler(racers[i], i, NULL, racers[j], ticks);
                            }
                            gVehicleSound->otherPitch = gVehicleSound->pitch[0] + gVehicleSound->doppler;
                            if (gVehicleSound->otherPitch < PITCH_LEAST) {
                                gVehicleSound->otherPitch = 0.05f;
                            }
                        }
                    }
                }
            }
        }
    }
    for (k = 0; k != SLOTS; k++) {
        if (gVehicleSlots[k] != NULL && gVehicleSlots[k]->engines[0] != NULL && gVehicleSlots[k]->otherVolume < 8) {
            soundStop(gVehicleSlots[k]->engines[0]);
            gVehicleSlots[k]->engines[0] = NULL;
            gVehicleSlots[k]->slotState = SLOT_EMPTY;
            gVehicleSlots[k] = NULL;
        }
    }
    if (gVehicleSlotTimer > ticks) {
        gVehicleSlotTimer -= ticks;
    } else {
        gVehicleSlotTimer = 0;
    }
    for (j = 1; j < count; j++) {
        if (racers[j]->data.racer != NULL) {
            gVehicleSound = racers[j]->data.racer->vehicleSound;
            if (gVehicleSound != NULL && gVehicleSound->slotState == SLOT_EMPTY && gVehicleSound->sounds[0] != 0) {
                best = 20;
                slot = -1;
                for (k = 0; k != SLOTS; k++) {
                    sound = gVehicleSlots[k];
                    if (sound != NULL) {
                        louder = gVehicleSound->otherVolume - sound->otherVolume;
                        if (best < louder && gVehicleSlotTimer == 0) {
                            slot = k;
                            best = louder;
                        }
                    } else if (gVehicleSound->otherVolume > 8) {
                        slot = k;
                    }
                }
                if (slot != -1) {
                    gVehicleSound->slotState = SLOT_PLAYING;
                    if (gVehicleSlots[slot] != NULL) {
                        if (gVehicleSlots[slot]->engines[0] != NULL) {
                            soundStop(gVehicleSlots[slot]->engines[0]);
                            gVehicleSlots[slot]->engines[0] = NULL;
                            gVehicleSound->slotState = SLOT_NEW;
                            gVehicleSlotWaits[slot] = tickCount(1);
                        }
                        gVehicleSlotTimer = SLOT_HOLD;
                        gVehicleSlots[slot]->slotState = SLOT_EMPTY;
                    }
                    gVehicleSlots[slot] = gVehicleSound;
                }
            }
        }
    }
    if (raceCountdown() <= 0) {
        for (k = 0; k != SLOTS; k++) {
            sound = gVehicleSlots[k];
            if (sound != NULL && sound->sounds[0] != 0) {
                if (sound->slotState == SLOT_NEW) {
                    gVehicleSlotWaits[k]--;
                    if (gVehicleSlotWaits[k] == 0) {
                        sound->slotState = SLOT_PLAYING;
                    }
                } else {
                    if (sound->engines[0] == NULL) {
                        soundPlayRaw(sound->sounds[0], &sound->engines[0]);
                    }
                    if (sound->engines[0] != NULL) {
                        soundSetReverbAt(sound->engines[0], sound->x, sound->y, sound->z);
                        soundSend(sound->engines[0], SOUND_EVT_VOLUME, sound->otherVolume << 8);
                        soundSend(sound->engines[0], SOUND_EVT_PITCH, *(u32 *) &sound->otherPitch);
                        if (cameraCount != 1) {
                            sound->pan = AL_PAN_CENTER;
                        }
                        soundSend(sound->engines[0], SOUND_EVT_PAN, sound->pan);
                        soundSetPriority(sound->engines[0], 70);
                    }
                }
            }
        }
    }
}

/* @implements 0x80007F78 us vehicleSoundsTurnOn
   WHAT IT DOES: lets the engines be updated (unreached)
   HOW: a flag
   WAITS: no
   entry: nothing; exit: nothing */
void vehicleSoundsTurnOn(void) {
    gVehicleSoundsOn = TRUE;
}

/* @implements 0x80007F88 us vehicleSoundsTurnOff
   WHAT IT DOES: keeps the engines as they are (unreached)
   HOW: a flag
   WAITS: no
   entry: nothing; exit: nothing */
void vehicleSoundsTurnOff(void) {
    gVehicleSoundsOn = FALSE;
}

/* @implements 0x80007F94 us vehicleSoundsAreOn
   WHAT IT DOES: says whether the engines are updated (unreached)
   HOW: a flag
   WAITS: no
   entry: nothing; exit: 1 when they are */
u8 vehicleSoundsAreOn(void) {
    return gVehicleSoundsOn;
}

/* @implements 0x80007FA4 us logNatural
   WHAT IT DOES: gives the natural logarithm of a number above 1
   HOW: twice the series of (x - 1) / (x + 1), until a step is no more than 0.001
   WAITS: no
   entry: the number; exit: the logarithm; below 1 the first step only, twice (x - 1) / (x + 1) */
f32 logNatural(f32 x) {
    f32 sum;
    f32 last;
    f32 term;
    f32 square;
    s32 n;

    sum = 0.0f;
    last = -1.0f;
    x = (x - 1.0f) / (1.0f + x);
    n = 1;
    term = x;
    square = x * x;
    while (sum - last > 0.001) {
        last = sum;
        sum += term / n;
        term *= square;
        n += 2;
    }
    return sum * 2;
}
