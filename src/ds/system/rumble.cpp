/* rumble.cpp: the shaking of the Rumble Pak. One pattern of pulses runs at a time; one with a lower or the same number
   of priority takes its place. The count of frames goes down in the update, and the pulses stop at its end. */
#include "ds.h"
#include "nitro.h"

extern "C" {

typedef struct {
    u8 on;                          /* 00 */
    s32 frames;                     /* 04: left of the pattern */
    s32 lastFrames;                 /* 08: left at the last update */
    VIBPulseState pulse;            /* 0C */
    s32 priority;                   /* 48 */
} Rumble;

extern Rumble gRumble;
extern const VIBPulseState gRumblePatternWeak;
extern const VIBPulseState gRumblePatternLight;
extern const VIBPulseState gRumblePatternHard;
extern const VIBPulseState gRumblePatternShort;

fx32 FX_MulFunc(fx32 a, fx32 b);

void rumbleSwitchOn(void);
void rumbleSwitchOff(void);
void rumbleStop(void);

/* @implements main:02019AA4 ds rumbleInit */
void rumbleInit(void)
{
    rumbleSwitchOff();
    gRumble.priority = 0x7FFFFFFF;
    if (VIB_IsExist()) {
        OS_InitTick();
        OS_InitAlarm();
        if (VIB_Init()) {
            rumbleSwitchOn();
            return;
        }
        OS_EndAlarm();
    }
}

/* @implements main:02019ADC ds rumbleUpdate */
void rumbleUpdate(void)
{
    if (gRumble.on) {
        if (gRumble.frames != 0) {
            if (gRumble.lastFrames == 0) {
                VIB_StartPulse(&gRumble.pulse);
            }
            gRumble.frames--;
        } else {
            gRumble.priority = 0x7FFFFFFF;
            VIB_StopPulse();
        }
        gRumble.lastFrames = gRumble.frames;
    }
}

/* @implements main:02019B20 ds rumbleSwitchOn */
void rumbleSwitchOn(void)
{
    rumbleStop();
    gRumble.on = TRUE;
}

/* @implements main:02019B34 ds rumbleSwitchOff */
void rumbleSwitchOff(void)
{
    rumbleStop();
    gRumble.on = FALSE;
}

/* @implements main:02019B48 ds rumbleIsOn */
BOOL rumbleIsOn(void)
{
    return gRumble.on ? TRUE : FALSE;
}

/* @implements main:02019B5C ds rumbleStop */
void rumbleStop(void)
{
    if (gRumble.on) {
        gRumble.frames = 0;
        VIB_StopPulse();
    }
}

/* @implements main:02019B74 ds rumbleStart */
void rumbleStart(const VIBPulseState *pattern, fx32 seconds, s32 priority)
{
    if (gRumble.on && priority <= gRumble.priority) {
        gRumble.pulse = *pattern;
        gRumble.frames = FX_MulFunc(seconds, 60);
        gRumble.lastFrames = 0;
        gRumble.priority = priority;
    }
}

/* @implements main:02019BDC ds rumbleStartHard */
void rumbleStartHard(fx32 seconds, s32 priority)
{
    rumbleStart(&gRumblePatternHard, seconds, priority);
}

/* @implements main:02019BF0 ds rumbleStartLight */
void rumbleStartLight(fx32 seconds, s32 priority)
{
    rumbleStart(&gRumblePatternLight, seconds, priority);
}

/* @implements main:02019C04 ds rumbleStartShort */
void rumbleStartShort(fx32 seconds, s32 priority)
{
    rumbleStart(&gRumblePatternShort, seconds, priority);
}

/* @implements main:02019C18 ds rumbleStartWeak */
void rumbleStartWeak(fx32 seconds, s32 priority)
{
    rumbleStart(&gRumblePatternWeak, seconds, priority);
}

}
