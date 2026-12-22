/* netrace.h: a race over the network, as the rest of the game sees it (src/net). */
#ifndef NETRACE_H
#define NETRACE_H
#include "types.h"

struct Object;
struct SoundState;
struct SoundPoint;
struct SoundPointReal;

/* What a tick of a race tells the player: each is told once, however often the tick is run */
enum { TELLS_MUSIC, TELLS_FADE, TELLS_RUMBLE, TELLS_WORDS, TELLS_TEXT, TELLS_CUT };

s32 netRaceIsOn(void);          /* a race over the network is run */
s32 netRaceIsTicking(void);     /* and one of its ticks, or its loading */
s32 netRaceIsAgain(void);       /* a tick that was run before */
s32 netRaceIsShowing(void);     /* and it is being drawn: what is changed now is put back */
s32 netRaceLocal(void);         /* the player at this machine; 0 without a race over the network */
s32 netRaceViews(s32 layout);   /* the views a race is drawn in, less one */
s32 netRaceTells(s32 kind, s32 value);
s32 netRaceTick(void);
s32 netRaceRacers(void);
s32 netRaceHudIsInPlace(void);
void netRaceKeepStart(void);
s32 netRaceFrame(void);
void netRaceShown(void);

/* netgame.c */
void netGameRace(void);

/* netsound.c */
void netSoundOwner(s32 racer);
void netSoundPlay(u16 id, s32 raw, s32 placed, f32 x, f32 y, f32 z, struct SoundState **handle);
void netSoundStop(struct SoundState *state);
void netSoundStopLooped(void);
void netSoundSend(struct SoundState *state, s16 type, u32 value);
void netSoundForget(const void *memory, size_t size);
s32 netSoundLength(u16 soundId, f32 pitch);
struct SoundPointReal *netSoundPoint(struct SoundPoint *point);
void netVehicleNote(struct Object *obj, u32 pressed, u32 held);

#endif
