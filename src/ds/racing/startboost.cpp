/* startboost.cpp: the boost for a racer who presses the throttle just before the start. Counted in frames before the
   green light: pressed in the last 7 frames gives a boost, in the last 3 the perfect one; pressed before that, and less
   than 50 frames before the start, there is none. A last chance is the first 3 frames after the start. */
#include "ds.h"
#include "nitro.h"

#pragma optimize_for_size on

enum { START_BOOST_NONE = 0, START_BOOST_GOOD = 0xB, START_BOOST_PERFECT = 0xC };
#define SOUND_BOOST 0x2E
#define SOUND_PERFECT 0x38

typedef struct {
    u8 pad00[0x20];
    Vec pos;                                    /* 20 */
    u8 pad2C[0x158];
    s16 *throttle;                              /* 184: the button in the player's settings */
} StartRacer;

typedef struct {
    void *next, *prev;                          /* 00: listener for the buttons */
    u16 pressed;                                /* 08 */
    u16 held;                                   /* 0A */
    u16 f0C;
    u16 mask;                                   /* 0E */
    u8 pad10[4];
    StartRacer *racer;                          /* 14 */
    u8 tooEarly;                                /* 18 */
    u8 pad19[3];
    s32 boost;                                  /* 1C */
    u8 done;                                    /* 20 */
    u8 pad21[3];
} StartBoost;

typedef struct { void *view; } BoostCamera;

extern "C" {

extern u8 gPad[];                         /* the pad */
extern BoostCamera *gCameras;

void padAddUser(void *pads, StartBoost *listener, s32 order);
void padRemoveUser(void *pads, StartBoost *listener);
s32 padHasUser(void *pads, StartBoost *listener);
void padReadUser(void *pads, StartBoost *listener);
s32 soundPlaySimple(s16 sound, fx32 volume, s32 a, s32 b);
fx32 soundGetVolumeFrom(fx32 volume, const Vec *place, void *view);
void racerStartBoost(StartRacer *racer, s32 boost);

void startBoostPlaySound(StartBoost *self, s32 perfect);

/* @implements main:0204CC3C ds startBoostInit */
void startBoostInit(StartBoost *self, StartRacer *racer)
{
    self->racer = racer;
    self->tooEarly = FALSE;
    self->boost = START_BOOST_NONE;
    self->done = FALSE;
    padAddUser(gPad, self, 8);
    self->mask = *racer->throttle;
}

/* @implements main:0204CC6C ds startBoostCount
   while the lights run; frames: until the start */
void startBoostCount(StartBoost *self, s32 frames)
{
    s16 button;

    padReadUser(gPad, self);
    button = *self->racer->throttle;
    if ((self->held & button) && !self->tooEarly && self->boost == START_BOOST_NONE) {
        if (frames < 7) {
            if (self->pressed & button) {
                self->boost = START_BOOST_GOOD;
                if (frames < 3) {
                    self->boost = START_BOOST_PERFECT;
                }
            }
        } else if (frames < 50) {
            self->tooEarly = TRUE;
        }
    }
}

/* @implements main:0204CCC0 ds startBoostGive
   at the start */
void startBoostGive(StartBoost *self)
{
    if (self->tooEarly) {
        self->done = TRUE;
        padRemoveUser(gPad, self);
    }
    if (self->boost != START_BOOST_NONE) {
        racerStartBoost(self->racer, self->boost);
        startBoostPlaySound(self, self->boost == START_BOOST_PERFECT ? TRUE : FALSE);
        self->done = TRUE;
        padRemoveUser(gPad, self);
    }
}

/* @implements main:0204CD10 ds startBoostCountLate
   frames: since the start */
void startBoostCountLate(StartBoost *self, s32 frames)
{
    if (!self->done && frames < 3 && !self->tooEarly) {
        padReadUser(gPad, self);
        if (self->pressed & *self->racer->throttle) {
            self->boost = START_BOOST_GOOD;
            startBoostGive(self);
            self->done = TRUE;
            if (padHasUser(gPad, self)) {
                padRemoveUser(gPad, self);
            }
        }
    }
    if (frames == 3) {
        self->done = TRUE;
        if (padHasUser(gPad, self)) {
            padRemoveUser(gPad, self);
        }
    }
}

/* @implements main:0204CD90 ds startBoostDestroy */
StartBoost *startBoostDestroy(StartBoost *self)
{
    if (padHasUser(gPad, self)) {
        padRemoveUser(gPad, self);
    }
    return self;
}

/* @implements main:0204CDB0 ds startBoostPlaySound */
void startBoostPlaySound(StartBoost *self, s32 perfect)
{
    s32 sound = SOUND_BOOST;

    if (perfect) {
        sound = SOUND_PERFECT;
    }
    soundPlaySimple(sound, soundGetVolumeFrom(FX_ONE, &self->racer->pos, gCameras->view), 3, 0);
}

}
