/* raceoutro.cpp: after the finish. First the music of the finish and the cheers, with most of the picture's parts gone;
   then the racers still on their way can be watched, from cameras at the track or from behind, until a button or, with
   several consoles, the end for all leads to the results. */
#include "ds.h"
#include "nitro.h"
#include "race.h"

#define OUTRO_MUSIC 1
#define OUTRO_WATCH 2
#define OUTRO_DONE 3

#define KEY_START_OR_A 0x09
#define KEY_RIGHT 0x10
#define KEY_LEFT 0x20
#define KEY_UP 0x40
#define KEY_DOWN 0x80

#define MESSAGE_RACE 7
#define MESSAGE_WATCH 0x25

typedef struct { u8 kind, player; s8 shown; } WatchMessage;     /* who watches whom */
typedef struct { u8 kind, what; } RaceMessage;

extern "C" {

s32 rumbleIsOn(void);
void rumbleSwitchOff(void);
void rumbleSwitchOn(void);
void cameraControlDropCamera(RaceCamera *self, void *camera);
void cameraControlChange(RaceCamera *self, void *camera, s32 a, s32 b, s32 c);
void padReadUser(void *pads, RaceKeys *keys);
void hudWidgetPlace(HudPart *part, s32 x, s32 y, s32 z);
void musicPlay(s16 tune, u8 volume, s32 a, s32 frames);
void musicStop(s32 frames);
BOOL musicIsRequested(void);
BOOL musicIsOver(void);
s16 voiceGetSound(s32 which);
s32 fxWrap(s32 x, s32 low, s32 high);
void netMessagesPost(void *net, void *message, s32 size, u16 to);
s32 saveIsBusy(void);
void *spawnerFindFirst(Placements *self, s32 kind);
void *tracksideCameraInit(void *self, void *path, Placements *placements, RaceRacer *racer);

void raceOutroFollow(RaceOutro *self, s32 player);
void raceOutroFollowBehind(RaceOutro *self, s32 player);

static inline void outroStopCheer(RaceOutro *self)
{
    soundStop(self->cheer);
    self->cheer = 0;
}

static inline void outroFillWatch(WatchMessage *message, s32 shown)
{
    s32 slot = playersGetLocalSlot();
    message->kind = MESSAGE_WATCH;
    message->kind |= 0x40;
    message->kind |= 0x80;
    message->player = slot;
    message->shown = shown;
}

/* to the console of one racer's player */
static inline void outroSendWatch(WatchMessage *message, s32 player)
{
    netMessagesPost(gNet, message, sizeof(*message), 1 << gRacers[player]->netSlot);
}

static inline BOOL outroViewDiffers(RaceOutro *self, s32 follow, s32 fromRacer)
{
    BOOL differs = TRUE;
    if (fromRacer == self->fromRacer && follow == self->follow)
        differs = FALSE;
    return differs;
}

/* @implements ov0:020E6420 ds raceOutroInit */
RaceOutro *raceOutroInit(RaceOutro *self, Race *race)
{
    self->keys.prev = NULL;
    self->keys.next = NULL;
    self->keys.pressed = 0;
    self->keys.held = 0;
    self->keys.mask = 0x2FFF;
    self->keys.mask = KEY_START_OR_A | KEY_RIGHT | KEY_LEFT | KEY_UP | KEY_DOWN;
    padAddUser(gPad, &self->keys, 6);
    self->fromRacer = 0;
    self->camera = NULL;
    self->cheerFrames = 0;
    self->cheer = -1;
    self->rumbleWasOn = rumbleIsOn();
    rumbleSwitchOff();
    raceShowCountdown(race, 0);
    if (playersAreMany())
        self->follow = playersGetLocal();
    self->state = OUTRO_MUSIC;
    return self;
}

/* @implements ov0:020E6488 ds raceOutroDestroy */
RaceOutro *raceOutroDestroy(RaceOutro *self)
{
    padRemoveUser(gPad, &self->keys);
    if (self->camera) {
        cameraControlDropCamera(gCameras, self->camera);
        self->camera = NULL;
    }
    if (self->cheer)
        outroStopCheer(self);
    if (self->rumbleWasOn)
        rumbleSwitchOn();
    return self;
}

/* @implements ov0:020E64D0 ds raceOutroUpdate
   TRUE when it is time for the results */
BOOL raceOutroUpdate(RaceOutro *self, Race *race)
{
    if (self->state == OUTRO_DONE)
        return TRUE;
    BOOL fresh = FALSE;
    if (self->state != self->lastState) {
        self->lastState = self->state;
        self->count = 0;
        fresh = TRUE;
    }
    padReadUser(gPad, &self->keys);
    if (race->allFinishedAt == -1 && race->firstFinish != -1 &&
        (gTime - race->firstFinish > 30 * 60 || raceAllFinished(race, FALSE)))
        race->allFinishedAt = gTime;

    switch (self->state) {
    case OUTRO_MUSIC:
        if (fresh) {
            HudPart *place = hudFind(0x0D, -1);
            if (place)
                hudWidgetPlace(place, 112, 140, place->screen);
            hudSend(0x08, 4, 0);
            hudSend(0x0A, 4, 0);
            hudSend(0x09, 4, 0);
            hudSend(0x10, 4, 0);
            hudSend(0x0E, 0, 0);
            hudSend(0x17, 4, 0);
            hudSend(0x15, 4, 0);
            hudSend(0x1A, 4, 0);
            hudSend(0x1A, 4, 0);
            if (gCoinRace)
                hudSend(0x0F, 4, 0);
            if (race->level->finishMusic > 0) {
                musicPlay(race->level->finishMusic, gameOptions.musicVolume, 0, 15);
            } else {
                musicStop(30);
                self->state = OUTRO_WATCH;
            }
            self->since = gTime;
            if (gRacers[playersGetLocal()]->place == 0) {
                self->cheerVolume = 0xC00;
                self->cheer = soundPlaySimple(voiceGetSound(2), self->cheerVolume, 4, 0);
                self->cheerFrames = 0;
            } else {
                soundPlaySimple(voiceGetSound(3), 0x1000, 4, 0);
            }
        }
        if ((!musicIsRequested() && musicIsOver()) || gTime - self->since > 260)
            self->state = OUTRO_WATCH;
        break;
    case OUTRO_WATCH: {
        if (fresh) {
            self->follow = playersGetLocal();
            if (!sceneIsTajRace(gLevel))
                raceOutroFollow(self, self->follow);
            else
                self->fromRacer = 1;
            if (race->level->watchMusic > 0)
                musicPlay(race->level->watchMusic, gameOptions.musicVolume, 0, 15);
        }
        if (self->cheer && soundIsPlaying(self->cheer)) {
            if (++self->cheerFrames > 60) {
                self->cheerVolume = FX_MulFunc(self->cheerVolume, 0xFAE);
                soundSetVolume(self->cheer, self->cheerVolume);
                if (self->cheerVolume == 0 || self->cheerVolume < 0x40)
                    outroStopCheer(self);
            }
        }
        s32 lastFollow = self->follow;
        s32 lastFromRacer = self->fromRacer;
        s32 step = 0;
        if (self->keys.pressed & KEY_UP) {
            self->fromRacer = 1;
        } else if (self->keys.pressed & KEY_DOWN) {
            if (!sceneIsTajRace(gLevel))
                self->fromRacer = 0;
        } else if (self->count > 90 && (self->keys.pressed & KEY_LEFT)) {
            step = 1;
        } else if (self->count > 90 && (self->keys.pressed & KEY_RIGHT)) {
            step = -1;
        }
        if (step != 0) {
            for (s32 i = 0; i < RACERS; i++) {
                self->follow = fxWrap(self->follow + step, 0, RACERS - 1);
                if (gRacers[self->follow])
                    break;
            }
        }
        if (self->follow != lastFollow || lastFromRacer != self->fromRacer) {
            if (outroViewDiffers(self, lastFollow, lastFromRacer)) {
                if (self->fromRacer)
                    raceOutroFollowBehind(self, self->follow);
                else
                    raceOutroFollow(self, self->follow);
                if (playersAreMany()) {
                    WatchMessage gone, here;
                    outroFillWatch(&gone, -1);
                    outroSendWatch(&gone, lastFollow);
                    outroFillWatch(&here, self->follow);
                    outroSendWatch(&here, self->follow);
                }
            }
        }
        if (!playersAreMany() && (self->keys.pressed & KEY_START_OR_A)) {
            raceFinishRest(race);
            if (self->cheer)
                outroStopCheer(self);
            self->state = OUTRO_DONE;
        }
        break;
    }
    }

    self->count++;
    if (playersAreMany()) {
        BOOL allReady = TRUE;
        for (s32 i = 0; i < RACERS; i++)
            if (gRacers[i] && !gRacers[i]->finishTold)
                allReady = FALSE;
        if (race->allFinishedAt != -1 && allReady) {
            u32 since = gTime - race->allFinishedAt;
            if (since > 480 || (since != 0 && (self->keys.pressed & KEY_START_OR_A))) {
                race->stopped = 1;
                RaceMessage message;
                message.kind = MESSAGE_RACE;
                message.kind |= 0x40;
                message.what = 5;
                netMessagesPost(gNet, &message, sizeof(message), 0xFFFF);
            }
        }
    }
    if (!saveIsBusy() && race->stopped)
        self->state = OUTRO_DONE;
    return FALSE;
}

/* @implements ov0:020E6940 ds raceOutroFollow
   shows a racer from the cameras at the track, or from behind where the course has none */
void raceOutroFollow(RaceOutro *self, s32 player)
{
    if (!spawnerFindFirst(gSetups, 0x6A)) {
        raceOutroFollowBehind(self, player);
        return;
    }
    void *camera = objectNewTagged(0xA0, 0x18);
    if (camera)
        camera = tracksideCameraInit(camera, gCoursePath, gSetups, gRacers[player]);
    self->camera = camera;
    cameraControlChange(gCameras, self->camera, 0, 0, 6);
}

/* @implements ov0:020E69A4 ds raceOutroFollowBehind */
void raceOutroFollowBehind(RaceOutro *self, s32 player)
{
    self->camera = NULL;
    gRacers[player]->takeCamera(0);
}

}
