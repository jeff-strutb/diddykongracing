/* playTime.cpp: how long the parts of the game have been played. Seven clocks run beside each other; when one stops, its
   whole seconds go into the progress of the saved game, the seventh's to the character that was played. */
#include "ds.h"

extern "C" {
#include "nitro.h"
#include "game.h"

#define CLOCKS 7
#define STOPPED (-1)
#define FRAMES 60

s32 divideS32(s32 a, s32 b);
s32 remainderS32(s32 a, s32 b);
s32 playersGetLocal(void);
void progressAddPlayed0(GameProgress *self, s32 seconds);
void progressAddPlayed1(GameProgress *self, s32 seconds);
void progressAddPlayed2(GameProgress *self, s32 seconds);
void progressAddPlayed3(GameProgress *self, s32 seconds);
void progressAddPlayed4(GameProgress *self, s32 seconds);
void progressAddPlayed5(GameProgress *self, s32 seconds);
void progressAddCharacterTime(GameProgress *self, s32 character, s32 seconds);

void playTimePause(PlayTime *self);
void playTimeResume(PlayTime *self);

/* @implements main:02041078 ds playTimeInit */
void playTimeInit(PlayTime *self) {
    for (s32 i = 0; i < CLOCKS; i++)
        self->start[i] = STOPPED;
    self->pausedAt = STOPPED;
    self->now = 1;
}

/* @implements main:02041090 ds playTimeStart */
void playTimeStart(PlayTime *self, s32 clock) {
    if (self->start[clock] == STOPPED)
        self->start[clock] = self->now;
}

/* @implements main:020410A4 ds playTimeStop */
void playTimeStop(PlayTime *self, s32 clock) {
    if (self->start[clock] != STOPPED) {
        s32 seconds = divideS32(self->now - self->start[clock], FRAMES);
        switch (clock) {
        case 0:
            progressAddPlayed0(&gameProgress, seconds);
            break;
        case 1:
            progressAddPlayed1(&gameProgress, seconds);
            break;
        case 2:
            progressAddPlayed2(&gameProgress, seconds);
            break;
        case 3:
            progressAddPlayed3(&gameProgress, seconds);
            break;
        case 4:
            progressAddPlayed4(&gameProgress, seconds);
            break;
        case 5:
            progressAddPlayed5(&gameProgress, seconds);
            break;
        case 6:
            progressAddCharacterTime(&gameProgress, gameState.choices[playersGetLocal()].character, seconds);
            break;
        }
        self->start[clock] = STOPPED;
    }
}

/* @implements main:02041144 ds playTimeKeep
   puts the seconds so far into the progress; the clocks run on with the frames left over */
void playTimeKeep(PlayTime *self) {
    BOOL paused = self->pausedAt != STOPPED ? TRUE : FALSE;

    if (paused)
        playTimeResume(self);
    for (s32 i = 0; i < CLOCKS; i++) {
        if (self->start[i] != STOPPED) {
            s32 rest = remainderS32(self->now - self->start[i], FRAMES);
            playTimeStop(self, i);
            playTimeStart(self, i);
            self->start[i] -= rest;
        }
    }
    if (paused)
        playTimePause(self);
}

/* @implements main:020411B0 ds playTimePause */
void playTimePause(PlayTime *self) {
    if (self->pausedAt == STOPPED)
        self->pausedAt = self->now;
}

/* @implements main:020411C0 ds playTimeResume
   all clocks but the first leave the pause out */
void playTimeResume(PlayTime *self) {
    if (self->pausedAt != STOPPED) {
        s32 pause = self->now - self->pausedAt;
        for (s32 i = 0; i < CLOCKS; i++) {
            if (i != 0 && self->start[i] != STOPPED)
                self->start[i] += pause;
        }
        self->pausedAt = STOPPED;
    }
}

/* @implements main:020411F8 ds playTimeStopAll
   but the first */
void playTimeStopAll(PlayTime *self) {
    playTimeResume(self);
    for (s32 i = 0; i < CLOCKS; i++) {
        if (i != 0 && self->start[i] != STOPPED)
            playTimeStop(self, i);
    }
}

}
