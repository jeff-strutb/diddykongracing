/* racefield.cpp: the racers in the race. Who is where on the course, the laps and their times, who is driven by whom,
   where each starts, the order at the end; the clock, the wake behind a fast racer, and what the picture in front of the
   race shows of all that. */
#include "ds.h"
#include "nitro.h"
#include "random.h"
#include "race.h"

#define HUD_LAP 0x08
#define HUD_TIME 0x0A
#define HUD_COINS 0x0B
#define HUD_WRONG_WAY 0x0C
#define HUD_PLACE 0x0D
#define HUD_ITEM 0x0E
#define HUD_SILVER_COINS 0x0F
#define HUD_COUNT 0x12
#define HUD_MESSAGE 0x16
#define HUD_FACES 0x1A
#define HUD_RACERS 0x1B
/* what a part of it is told */
#define HUD_SET 0
#define HUD_COME 3
#define HUD_GO 4

/* as long as the others have after the first one is done */
#define LAST_SECONDS 30

extern "C" {

typedef struct { s32 place[RACERS]; } StartOrder;
extern const StartOrder startOrder;             /* 0 to 7 */
extern u32 gNetSeed;                          /* the random numbers all consoles share */

typedef struct { u8 pad00[0x10]; s32 place; u8 pad14[0x24]; u8 hidden; } CourseMark;
typedef struct { u8 pad00[4]; s32 character; u8 pad08[0x30]; RacerTuning tuning; } GhostFile;

s32 coursePathNext(void *path, s32 node);
s32 coursePathPrevious(void *path, s32 node);
s32 coursePathSide(void *path, s32 node, const Vec *pos);
fx32 coursePathPart(void *path, const Vec *pos, s32 node);
s32 fxClamp(s32 x, s32 low, s32 high);
fx32 recordsFirstLap(s32 track, s32 vehicle);
BOOL racerIsComputer(RaceRacer *racer);
BOOL racerIsMine(RaceRacer *racer);
BOOL racerGetSoundOn(RaceRacer *racer);
void racerSetSoundOn(RaceRacer *racer, s32 full);
s32 trackSpeedAt(s32 help);
TouchView *mapGet(void);
CourseMark *mapFindMarker(TouchView *view, RaceRacer *racer, s32 a, s32 b);
void mapSortMarkers(TouchView *view, s32 x);
s32 characterRandomVoice(s32 character, s32 what);
RaceRacer *cameraControlGetOwner(RaceCamera *camera);
fx32 vecLengthSquared(const Vec *v);
void hudCreate(void);
void hudSetSlide(s32 a, s32 b, s32 c);
HudPart *hudAddUsual(s32 part, s32 x, s32 y, s32 z, s32 a);
HudPart *hudAdd(s32 part, s32 x, s32 y, s32 z, s32 a, s32 b, s32 c, s32 d);
HudPart *hudAddFor(s32 part, s32 which, s32 x, u16 y, s32 a, s32 b, s32 c, s32 d, s32 e);
void hudWidgetSetFlipped(HudPart *part, s32 x);
void hudWidgetSetSpin(HudPart *part, s32 x);
void hudWidgetSetPriority(HudPart *part, s32 x);
void hudWidgetSetRunning(HudPart *part, s32 on);
void hudNumberSet(HudPart *part, s32 x);
void hudRacerSetName(HudPart *part, const u16 *name);
void hudRacerSetFace(HudPart *part, s32 file, s32 cell, s32 drawn);
void hudRacerSetPlace(HudPart *part, s32 place);
s32 racerPictureFile(s32 player);
s32 recordPictureFile(s32 friendNumber);
void characterGetPicture(s32 character, s32 *file, s32 *cell);
void nameTagsInit(void);
void nameTagsAdd(const u16 *name, RaceRacer *racer, s16 file, fx32 size);
void nameTagsUpdate(void);
BOOL netSessionIsConnected(s32 player);
s32 netSessionCountOthers(void);
BOOL netSessionIsHosting(void);
void musicSetTempo(fx32 speed);
s32 racerGetItemNumber(RaceRacer *racer);
const HudText *netRaceNextLeft(void *self);
void gameDrawCharacters(void);
void gameSwapCharacter(s32 character);
BOOL progressHasWon(void *save, s32 course);
s16 racerGetObjectKind(s32 vehicle, s32 control);
void gameTakeTuning(s32 vehicle, s32 number);
RaceRacer *objectListMakeFrom(void *objects, RacerSetup *setup, s32 number);
void triggerSetAddVisitor(void *self, RaceRacer *racer);
void racerRecordGhost(RaceRacer *racer, GhostRecording *ghost);
void racerMakeGhost(RaceRacer *racer, GhostFile *ghost);
s32 racerGetTimeLeft(RaceRacer *racer);
void pauseMenuSetEnabled(RaceObject *self, s32 on);
void waterPlacesStir(void *self);
void waterPlacesUpdate(void *self);

/* the drivers by their number; read as one, the number is loaded where the ROM has it */
typedef enum { CHARACTER_FIRST = 0, CHARACTER_LAST = 12 } Character;
static inline Character racerGetCharacter(const RaceRacer *racer)
{
    return (Character) racer->setup->character;
}

/* @implements ov0:020E3D60 ds raceUpdateStandings
   each racer's way along the path, its laps and their times; the order of all; how much the computer's racers are helped;
   what the screen says when a place is won; and which racers near the camera are drawn in full */
void raceUpdateStandings(Race *self)
{
    for (s32 i = 0; i < RACERS; i++) {
        if (gRacers[i] == NULL)
            continue;
        u16 node = gRacers[i]->node;
        s32 next = coursePathNext(gCoursePath, node);
        s32 beforeNext = coursePathSide(gCoursePath, next, &gRacers[i]->pos);
        s32 beforeThis = coursePathSide(gCoursePath, node, &gRacers[i]->pos);
        if (beforeNext != 1) {
            gRacers[i]->node = next;
            if (next == 0) {
                if (gRacers[i]->lap < RACE_LAPS + 1)
                    gRacers[i]->lap++;
                if (gRacers[i]->linesBack == 0) {
                    s32 last = gRacers[i]->lap - 2;
                    s32 now = gRacers[i]->lap - 1;
                    if (!gRacers[i]->finished) {
                        if (last >= 0) {
                            u32 began = gRacers[i]->lapTimes[last];
                            gRacers[i]->lapTimes[last] = raceClockGet(&self->clock) - began;
                        }
                        if (now < RACE_LAPS)
                            gRacers[i]->lapTimes[now] = raceClockGet(&self->clock);
                    }
                    if (i == self->me)
                        self->lapTimeBlink = 40;
                }
                if (gRacers[i]->lap > RACE_LAPS && !playersAreMany()) {
                    gRacers[i]->totalTime = 0;
                    for (s32 lap = 0; lap < RACE_LAPS; lap++)
                        gRacers[i]->totalTime += gRacers[i]->lapTimes[lap];
                    gRacers[i]->finished = 1;
                }
                gRacers[i]->linesBack = 0;
            }
        } else if (beforeThis == 1) {
            gRacers[i]->node = coursePathPrevious(gCoursePath, node);
            if (node == 0) {
                if (gRacers[i]->linesBack == 0)
                    gRacers[i]->lap--;
                gRacers[i]->linesBack++;
            }
        }
        if (gRacers[i]->frozen)
            gRacers[i]->lapPart++;
        else
            gRacers[i]->lapPart = coursePathPart(self->path, &gRacers[i]->pos, gRacers[i]->node);
        gRacers[i]->progress = gRacers[i]->lapPart + (gRacers[i]->lap << 12);
        if (gRacers[i]->progress > gRacers[i]->bestProgress)
            gRacers[i]->bestProgress = gRacers[i]->progress;
        fx32 part = fxClamp(FX_MulFunc(gRacers[i]->bestProgress - FX_ONE, FX_ONE / RACE_LAPS), 0, FX_ONE);
        CourseBar *bar = &self->bar;
        bar->setProgress(gRacers[i]->barIcon, part);
    }

    s32 wasFirst = gNetPlaces[0];
    playersGetLocal();
    BOOL changed = FALSE;
    for (u32 pass = 1; pass < gNetRacerCount; pass++) {
        BOOL swapped = FALSE;
        for (u32 i = 0; i < gNetRacerCount - 1; i++) {
            if (raceIsAhead(gNetPlaces[i + 1], gNetPlaces[i])) {
                s32 behind = gNetPlaces[i];
                gNetPlaces[i] = gNetPlaces[i + 1];
                gNetPlaces[i + 1] = behind;
                changed = TRUE;
                swapped = TRUE;
            }
        }
        if (!swapped)
            break;
    }

    if (!gTajRace && (changed || !(gFrame & 0x1F))) {
        fx32 speed = FX_Div(recordsFirstLap(gRaceTrack, gVehicle), 60);
        if (speed == 0)
            speed = FX_Div(recordsFirstLap(0, gVehicle), 60);
        fx32 second = FX_Div(FX_ONE, speed);
        fx32 closest = FX_MulFunc(second, 0x19A);
        fx32 close = FX_MulFunc(second, 0x4CD);
        fx32 far = FX_MulFunc(second, 0x2000);
        fx32 farther = FX_MulFunc(second, 0x2C00);
        fx32 farthest = FX_MulFunc(second, 0x3800);
        s32 skipped = 0;
        for (u32 i = 0; i < gNetRacerCount; i++) {
            RaceRacer *racer = gRacers[gNetPlaces[i]];
            s32 help = 0;
            if (racerIsComputer(racer)) {
                if (i != 0) {
                    fx32 mine = racer->progress;
                    fx32 ahead = gRacers[gNetPlaces[i - 1]]->progress;
                    if (ahead > mine) {
                        fx32 gap = ahead - mine;
                        if (gap > far) {
                            if (gap > farthest)
                                help += 7;
                            else if (gap > farther)
                                help += 3;
                            else
                                help += 2;
                        } else if (gap < close) {
                            if (gap < closest)
                                help -= 2;
                            else
                                help -= 1;
                        }
                    }
                }
                racer->setHelp(trackSpeedAt(fxClamp(i - skipped - help, 0, 8)));
            } else {
                skipped = 1;
            }
        }
    }

    RaceRacer *racer = gRacers[self->me];
    if (racer->progress < racer->lastProgress) {
        racer->wrongWay++;
        self->forward = 0;
    } else {
        if (racer->progress > racer->lastProgress)
            self->forward++;
        if (self->forward > 5)
            gRacers[self->me]->wrongWay = 0;
    }

    TouchView *view = mapGet();
    for (u32 i = 0; i < gNetRacerCount; i++) {
        s32 at = gNetPlaces[i];
        gRacers[at]->place = i;
        gRacers[at]->lastProgress = gRacers[at]->progress;
        CourseBar *bar = &self->bar;
        bar->setPlace(gRacers[at]->barIcon, i);
        if (view && self->viewNow == VIEW_FACES) {
            CourseMark *mark = mapFindMarker(view, gRacers[at], 1, 0);
            mark->place = mark->hidden ? 0 : i + 1;
        }
    }
    if (view && self->viewNow == VIEW_FACES)
        mapSortMarkers(view, 1);

    if (!playersAreMany() && !gTajRace) {
        s32 local = playersGetLocal();
        RaceRacer *me = gRacers[local];
        if (me->place == 0 && !me->finished && wasFirst != local) {
            if (me->speed > gRacers[wasFirst]->speed + FX_ONE) {
                hudSend(HUD_FACES, HUD_SET, 0x10 | racerGetCharacter(gRacers[wasFirst]));
                soundPlaySimple(characterRandomVoice(gRacers[playersGetLocal()]->setup->character, 2), 0x1000, 3, 0);
                soundPlaySimple(0xB, 0x1000, 4, 0);
            }
        }
        if (gNetRacerCount >= 2) {
            RaceRacer *first = gRacers[gNetPlaces[0]];
            RaceRacer *second = gRacers[gNetPlaces[1]];
            fx32 a = first->progress;
            fx32 b;
            if (a >= 0x3800 && a < 0x4000 && (b = second->progress) >= 0x3800 && b < 0x4000) {
                fx32 gap = a - b;
                s32 sign = gap >> 31;
                if ((gap ^ sign) - sign < 0x52)
                    hudSend(HUD_FACES, HUD_SET,
                                  0x40 | first->setup->character | second->setup->character << 8);
            }
        }
    }
    if (mapGet()->which == 1)
        raceSwapFaces(self);

    s32 full = gVehicle == 1 ? 1 : 2;
    RaceRacer *followed = cameraControlGetOwner(gCameras);
    if (followed == NULL)
        return;
    s32 who;
    for (who = 0; who < RACERS; who++)
        if (followed == gRacers[who])
            break;
    struct { s32 who; fx32 distance; } near[2];
    for (s32 i = 0; i < full; i++) {
        near[i].who = NOBODY;
        near[i].distance = 0x100000;
    }
    s32 other;
    Vec *pos = &gRacers[who]->pos;
    for (u32 i = 0; i < gNetRacerCount; i++) {
        other = gNetPlaces[i];
        if (gRacers[other]) {
            Vec *at = &gRacers[other]->pos;
            if (other != who) {
                Vec way;
                VEC_Subtract(at, pos, &way);
                fx32 distance = vecLengthSquared(&way);
                for (s32 k = 0; k < full; k++) {
                    if (distance < near[k].distance) {
                        if (k == 0) {
                            near[1].who = near[k].who;
                            near[1].distance = near[k].distance;
                        }
                        near[k].who = other;
                        near[k].distance = distance;
                        break;
                    }
                }
            }
        }
    }
    for (s32 i = 0; i < RACERS; i++) {
        if (gRacers[i] == NULL)
            continue;
        if (i == who) {
            if (!racerGetSoundOn(gRacers[i])) {
                gRacers[i]->chooseEngine();
                racerSetSoundOn(gRacers[i], 1);
            }
        } else {
            s32 k;
            for (k = 0; k < full; k++)
                if (i == near[k].who)
                    break;
            if (k == full && racerGetSoundOn(gRacers[i])) {
                gRacers[i]->drawPlain();
                racerSetSoundOn(gRacers[i], 0);
            }
        }
    }
    for (s32 k = 0; k < full; k++) {
        if (near[k].who != NOBODY && !racerGetSoundOn(gRacers[near[k].who])) {
            gRacers[near[k].who]->chooseEngine();
            racerSetSoundOn(gRacers[near[k].who], 1);
        }
    }
}

/* @implements ov0:020E4484 ds raceSwapFaces
   the faces on the touch screen change places as the racers do. When nobody has the place that is looked for, the entry
   after the last one is used, which is the number of the racer on the screen: the game's own mistake */
void raceSwapFaces(Race *self)
{
    s32 j;
    for (s32 i = 0; i < RACERS - 1; i++) {
        if (gRacers[i] == NULL)
            continue;
        while (self->lastPlaces[i] != gRacers[i]->place) {
            s32 place = gRacers[i]->place;
            for (j = i + 1; j < RACERS; j++)
                if (gRacers[j] && place == self->lastPlaces[j])
                    break;
            hudSendTo(HUD_RACERS, i, 10, j);
            s32 old = self->lastPlaces[i];
            self->lastPlaces[i] = place;
            self->lastPlaces[j] = old;
            hudSendTo(HUD_RACERS, i, 8, place + 1);
            hudSendTo(HUD_RACERS, j, 8, old + 1);
        }
    }
}

/* @implements ov0:020E4550 ds raceStopRacers */
void raceStopRacers(Race *self)
{
    for (s32 i = 0; i < RACERS; i++) {
        if (gRacers[i]) {
            RaceRacer *racer = gRacers[i];
            racerSetSoundOn(racer, 0);
            racer->updateSound();
        }
    }
}

/* @implements ov0:020E4580 ds raceReceive
   a message from another console: 5 is the end of the race for all */
void raceReceive(Race *self, u8 *message)
{
    if (message[1] == 5)
        self->stopped = 1;
}

/* @implements ov0:020E4598 ds raceAllFinished */
BOOL raceAllFinished(Race *self, BOOL computersToo)
{
    for (s32 i = 0; i < RACERS; i++)
        if (gRacers[i] && (computersToo || !gameChoices[i].computer) && !gRacers[i]->finished)
            return FALSE;
    return TRUE;
}

/* @implements ov0:020E45D8 ds raceAnyFinished */
BOOL raceAnyFinished(Race *self, BOOL computersToo)
{
    for (s32 i = 0; i < RACERS; i++)
        if (gRacers[i] && (computersToo || !gameChoices[i].computer) && gRacers[i]->finished)
            return TRUE;
    return FALSE;
}

/* @implements ov0:020E4618 ds raceHudInit
   makes all parts of the picture before the race, the faces on the touch screen, and the names over the others' heads */
void raceHudInit(Race *self)
{
    HudPart *part;

    self->lapShown = 1;
    self->placeShown = -1;
    self->wrongWayShown = 0;
    self->wrongWaySound = 0;
    self->coinsShown = gRacers[self->me]->coins;
    self->silverCoinsShown = gRacers[self->me]->silverCoins;
    self->lapTimeBlink = 0;
    self->balloonShown = 0;
    hudCreate();
    hudSetSlide(3, 0, 0xCD);
    part = hudAddUsual(0x17, 55, 18, 0, 1);
    hudWidgetSetFlipped(part, 1);
    hudWidgetSetPriority(part, 1);
    part->playSpeed = 0xC00;
    part = hudAddUsual(HUD_LAP, 42, 10, 0, 1);
    hudWidgetSetFlipped(part, 1);
    hudWidgetSetPriority(part, 0);
    part->setNumbers(0, RACE_LAPS);
    hudNumberSet(part, self->lapShown);
    part = hudAddUsual(9, 12, 10, 0, 1);
    hudWidgetSetFlipped(part, 1);
    hudTextSet(part, textGet(0xFBF, 0));
    hudWidgetSetFlipped(hudAdd(HUD_COINS, 64, 162, 0, 1, 0, 30, 0xCD), 1);
    hudWidgetSetFlipped(hudAddUsual(HUD_TIME, 190, 10, 0, 1), 1);
    hudWidgetSetFlipped(hudAddUsual(HUD_PLACE, 110, 14, 0, 1), 1);
    hudWidgetSetFlipped(hudAddUsual(HUD_WRONG_WAY, 128, 96, 0, 3), 1);
    hudWidgetSetFlipped(hudAdd(0x11, 128, 96, 0, 1, 3, 20, 0xCD), 1);
    hudWidgetSetFlipped(hudAdd(0x14, 128, 96, 0, 1, 3, 20, 0xCD), 1);
    part = hudAdd(HUD_ITEM, 28, 164, 0, 2, 3, 0, 0x333);
    hudWidgetSetFlipped(part, 1);
    hudWidgetSetSpin(part, 1);
    hudWidgetSetPriority(part, 1);
    if (!sceneIsTajRace(gLevel)) {
        part = hudAdd(0x10, 11, 179, 0, 3, 3, 0, 0x666);
        hudWidgetSetFlipped(part, 1);
        hudWidgetSetPriority(part, 0);
    }
    hudWidgetSetFlipped(hudAddUsual(HUD_COUNT, 10, 80, 0, 3), 1);
    part = hudAdd(HUD_MESSAGE, 10, 60, 0, 1, 3, 60, 0xCD);
    hudWidgetSetFlipped(part, 1);
    hudTextSet(part, (const HudText *) L"");
    part = hudAdd(0x13, 10, 20, 0, 4, 1, 0, 0xCD);
    hudWidgetSetFlipped(part, 1);
    hudTextSet(part, textGet(0xFBE, 0));
    if (!playersAreMany() && !gTajRace)
        hudWidgetSetFlipped(hudAdd(HUD_FACES, 230, 166, 0, 1, 2, 40, 0x333), 1);
    if (gCoinRace)
        hudAddUsual(HUD_SILVER_COINS, 26, 100, 0, 3);

    s32 gap = divideS32(192 - 24 * gNetRacerCount, gNetRacerCount + 1);
    s32 place = 0;
    u8 hasPicture[RACERS];
    for (s32 i = 0; i < RACERS; i++) {
        if (gRacers[i]) {
            s32 file, cell;
            HudPart *face = hudAddFor(HUD_RACERS, i, 0, gap + place * (gap + 24), 1, 4, 3, 0, 0);
            hudRacerSetName(face, gameNames[i]);
            file = racerPictureFile(i);
            s32 drawn = 0;
            if ((playersAreMany() && ((gameSlots[i] == -1 && i != playersGetLocal()) || !netSessionIsConnected(i))) ||
                (!playersAreMany() && i != playersGetLocal()) || !assetFind(file)) {
                hasPicture[i] = 0;
                characterGetPicture(gameChoices[i].character, &file, &cell);
            } else {
                hasPicture[i] = 1;
                cell = 0x61E;
                drawn = 1;
            }
            hudRacerSetFace(face, file, cell, drawn);
            hudRacerSetPlace(face, place + 1);
            place++;
        }
    }
    nameTagsInit();
    if (playersAreMany() || gTajRace) {
        for (s32 i = 0; i < RACERS; i++) {
            if (gRacers[i] && i != playersGetLocal() && !gRacers[i]->hasNoName) {
                s32 file = 0;
                if (hasPicture[i])
                    file = racerPictureFile(i);
                nameTagsAdd(gameNames[i], gRacers[i], file, 0x4CD);
            }
        }
    }
}

/* @implements ov0:020E4A90 ds raceHudUpdate
   tells the parts of the picture what has changed: lap, coins, time, item, place; the wrong way, and the seconds the last
   ones have. After the finish only the place of the racer on the screen */
void raceHudUpdate(Race *self, BOOL over)
{
    if (self->me < 0)
        return;
    if (!over) {
        s32 lap = gRacers[self->me]->lap;
        if (self->lapShown < lap) {
            self->lapShown = lap;
            switch (gRacers[self->me]->lap) {
            case 2:
                soundPlaySimple(0x59, 0x1000, 4, 0);
                hudSend(0x14, HUD_COME, 0);
                break;
            case 3:
                soundPlaySimple(0x69, 0x1000, 4, 0);
                musicSetTempo(0x1333);
                hudSend(0x11, HUD_COME, 0);
                hudSend(0x17, HUD_COME, 0);
                break;
            case 4:
                soundPlaySimple(0x68, 0x1000, 0, 0);
                break;
            }
            hudSend(HUD_LAP, HUD_SET, self->lapShown);
        }
        s32 coins = gRacers[self->me]->coins;
        if (self->coinsShown != coins) {
            self->coinsShown = coins;
            hudSend(HUD_COINS, HUD_SET, self->coinsShown);
            hudSend(HUD_COINS, HUD_COME, 0);
        }
        if (gCoinRace) {
            s32 silver = gRacers[self->me]->silverCoins;
            if (self->silverCoinsShown != silver) {
                self->silverCoinsShown = silver;
                hudSend(HUD_SILVER_COINS, HUD_SET, self->silverCoinsShown);
            }
        }
        if (self->lapTimeBlink) {
            self->lapTimeBlink--;
            if (!(self->lapTimeBlink & 3)) {
                HudPart *part = hudFind(HUD_TIME, -1);
                if (part) {
                    if (self->lapTimeBlink == 0) {
                        self->blinkOn = 1;
                        hudWidgetSetRunning(part, self->blinkOn);
                    } else if (self->blinkOn) {
                        self->blinkOn = 0;
                        hudWidgetSetRunning(part, self->blinkOn);
                    } else {
                        self->blinkOn = 1;
                        hudWidgetSetRunning(part, self->blinkOn);
                    }
                }
            }
            RaceRacer *racer = gRacers[self->me];
            hudSend(HUD_TIME, HUD_SET, racer->lapTimes[racer->lap - 2]);
        } else if (playersAreMany() && gRacers[self->me]->finished) {
            hudSend(HUD_TIME, HUD_SET, gRacers[self->me]->totalTime);
        } else {
            hudSend(HUD_TIME, HUD_SET, raceClockGet(&self->clock));
        }
        s32 item = racerGetItemNumber(gRacers[self->me]);
        if (item != self->itemShown) {
            self->itemShown = item;
            hudSend(HUD_ITEM, HUD_SET, item);
        }
        u8 now = gRacers[self->me]->canUpgrade;
        if (self->balloonShown != now && self->intro == NULL) {
            self->balloonShown = now;
            if (now == 1)
                hudSend(0x10, HUD_COME, 0);
            else
                hudSend(0x10, HUD_GO, 0);
        }
        if (self->placeShown == gRacers[self->me]->place) {
            self->placeWait = 0;
        } else if (++self->placeWait >= 8) {
            self->placeShown = gRacers[self->me]->place;
            hudSend(HUD_PLACE, HUD_SET, self->placeShown + 1);
        }
    } else {
        if (playersAreMany())
            self->placeShown = gRacers[self->outro->follow]->place;
        else
            self->placeShown = gRacers[playersGetLocal()]->place;
        hudSend(HUD_PLACE, HUD_SET, self->placeShown + 1);
    }

    RaceRacer *racer = gRacers[self->me];
    if (racer->wrongWay > 60 && !racer->finished) {
        racer->wrongWay = 61;
        if (!self->wrongWayShown) {
            s32 sound;
            if (self->wrongWaySound == 0) {
                soundPlaySimple(0x58, 0x1000, 4, 0);
                sound = 1;
            } else {
                soundPlaySimple(0x57, 0x1000, 4, 0);
                sound = 0;
            }
            self->wrongWaySound = sound;
            hudSend(HUD_WRONG_WAY, HUD_COME, 0);
            self->wrongWayShown = 1;
        }
    } else if (self->wrongWayShown == 1) {
        hudSend(HUD_WRONG_WAY, HUD_GO, 0);
        self->wrongWayShown = 0;
    }

    if (self->firstFinish != -1) {
        s32 seconds = divideS32(gTime - self->firstFinish, 60);
        if (self->countShown == -1) {
            hudSend(HUD_COUNT, HUD_COME, LAST_SECONDS);
            hudSend(HUD_COUNT, HUD_SET, LAST_SECONDS);
        } else {
            s32 before = self->countShown - self->firstFinish;
            if ((u32) before > LAST_SECONDS * 60 || self->allFinishedAt != -1)
                hudSend(HUD_COUNT, HUD_GO, 0);
            else if (seconds != divideS32(before, 60) || self->countShown == -1)
                hudSend(HUD_COUNT, HUD_SET, LAST_SECONDS - seconds);
        }
        self->countShown = gTime;
    }
    HudPart *message = hudFind(HUD_MESSAGE, -1);
    if (message && !message->unread) {
        const HudText *text = netRaceNextLeft(&self->ending);
        if (text) {
            hudTextSet(message, text);
            hudSend(HUD_MESSAGE, HUD_COME, 0);
        }
    }
    nameTagsUpdate();
}

/* @implements ov0:020E4ED0 ds racePickCharacters
   nobody drives yet; against the clock the characters of the ghosts, in a race alone those of the computer's racers */
void racePickCharacters(void)
{
    for (s32 i = 0; i < RACERS; i++)
        gameChoices[i].control = CONTROL_NONE;
    if (gTajRace) {
        for (s32 i = 1; i < RACERS; i++)
            gameChoices[i].character = 0;
        GhostFile *ghost = (GhostFile *) assetExtraGet(0x1118);
        if (ghost)
            gameChoices[1].character = ghost->character;
        gameChoices[2].character = CHARACTER_TAJ;
        for (s32 j = 3, i = 0; i < 5 && j < RACERS; i++, j++) {
            GhostFile *file = (GhostFile *) assetExtraGet(recordPictureFile(i));
            if (file)
                gameChoices[j].character = file->character;
        }
    } else if (gameKind == 1 && !playersAreMany()) {
        s32 mine = gameChoices[0].character;
        gameDrawCharacters();
        gameSwapCharacter(mine);
    }
}

/* @implements ov0:020E4F78 ds raceUpgradeComputers
   the further the adventure is, the more of the computer's racers have better vehicles, each by a random step of 1 to 13 */
void raceUpgradeComputers(Race *self)
{
    s32 count;
    if (gameKind == 0) {
        count = 1;
        if (progressHasWon(gameProgress, 0x10))
            count = 7;
        else if (progressHasWon(gameProgress, 0xC))
            count = 6;
        else if (progressHasWon(gameProgress, 0xE))
            count = 5;
        else if (progressHasWon(gameProgress, 0xA))
            count = 4;
        else if (progressHasWon(gameProgress, 7))
            count = 3;
        else if (progressHasWon(gameProgress, 4))
            count = 2;
        else
            progressHasWon(gameProgress, count);
    } else if (gameKind == 2) {
        count = 7;
    } else if (gameKind == 1) {
        count = 7;
    } else {
        count = 0;
    }
    if (!playersAreMany()) {
        for (s32 i = 0; i < RACERS; i++) {
            if (count == 0)
                break;
            if (i != playersGetLocal()) {
                s32 step = randomBelow(&gRandom, 13) + 1;
                gameOptions.upgrades[0][i][0] = step;
                gameOptions.upgrades[1][i][0] = step;
                gameOptions.upgrades[2][i][0] = step;
                count--;
            }
        }
    }
}

static inline void setupStartAt(RacerSetup *setup, const Placement *place)
{
    setup->kind = place->kind;
    setup->links = place->links;
    setup->range = place->range;
    setup->group = place->group;
    setup->pos.x = place->pos.x;
    setup->pos.y = place->pos.y;
    setup->pos.z = place->pos.z;
    setup->number = place->number;
    setup->heading = place->heading;
}

/* @implements ov0:020E5074 ds raceMakeRacers
   who drives which racer, where it stands on the grid (by lot when there are several players), and with which strength;
   then makes them, and the ghosts' recordings */
void raceMakeRacers(Race *self)
{
    s32 count, i;
    if (gTajRace) {
        count = 1;
    } else if (playersAreMany() && !gGameRules[1]) {
        count = netSessionCountOthers() + 1;
    } else {
        count = 8;
        if (playersAreMany() && gOverInternet)
            count = 6;
        gRacerCount = count;
    }

    if (gTajRace) {
        for (i = 0; i < RACERS; i++) {
            if (gameChoices[i].character != 0) {
                setupStartAt(&gameChoices[i], raceFindStart(self, 1));
                gameChoices[i].control = CONTROL_LOCAL;
                gameChoices[i].kind = racerGetObjectKind(gVehicle, CONTROL_LOCAL);
                gameChoices[i].computer = 0;
            } else {
                gameChoices[i].control = CONTROL_NONE;
            }
        }
    } else if (sceneIsTajRace(gLevel) && !playersAreMany()) {
        setupStartAt(&gameChoices[0], raceFindStart(self, 0));
        gameChoices[0].control = CONTROL_LOCAL;
        gameChoices[0].kind = racerGetObjectKind(gVehicle, CONTROL_LOCAL);
        gameChoices[1].character = CHARACTER_TAJ;
        setupStartAt(&gameChoices[1], raceFindStart(self, 1));
        gameChoices[1].control = CONTROL_COMPUTER;
        gameChoices[1].kind = racerGetObjectKind(gVehicle, CONTROL_COMPUTER);
    } else {
        for (i = 0; i < RACERS; i++) {
            if (i == playersGetLocal()) {
                gameChoices[i].control = CONTROL_LOCAL;
                gameChoices[i].computer = 0;
            } else if (!playersAreMany() && i < count) {
                gameChoices[i].control = CONTROL_COMPUTER;
                gameChoices[i].computer = 1;
            } else if (playersAreMany() && netSessionIsConnected(i) && i != playersGetLocalSlot()) {
                gameChoices[i].control = CONTROL_REMOTE;
            } else if (playersAreMany() && gGameRules[1] && i < count) {
                if (netSessionIsHosting())
                    gameChoices[i].control = CONTROL_COMPUTER;
                else
                    gameChoices[i].control = CONTROL_REMOTE;
            }
        }
        s32 racers = 0;
        for (i = 0; i < RACERS; i++)
            if (gameChoices[i].control != CONTROL_NONE)
                racers++;
        StartOrder order = startOrder;
        if (playersAreMany()) {
            Random16 random;
            random.x = gNetSeed;
            random.mul = 0x5D588B65;
            random.add = 0x269EC3;
            u32 high = MATH_Rand16(&random, 0);
            u32 low = MATH_Rand16(&random, 0);
            gNetSeed = high << 16 | low;
            for (i = 0; i < racers; i++) {
                s32 a = MATH_Rand16(&random, racers);
                s32 b = MATH_Rand16(&random, racers);
                s32 other = order.place[a];
                order.place[a] = order.place[b];
                order.place[b] = other;
            }
        }
        s32 next = 0;
        for (i = 0; i < RACERS; i++) {
            if (gameChoices[i].control != CONTROL_NONE) {
                setupStartAt(&gameChoices[i], raceFindStart(self, order.place[next]));
                next++;
            }
        }
    }

    GhostFile *ghosts[RACERS];
    for (i = 0; i < RACERS; i++) {
        ghosts[i] = NULL;
        if (gTajRace && i != 0) {
            if (i == 1) {
                ghosts[i] = (GhostFile *) assetFind(0x1118);
            } else if (i == 2) {
                s32 file = 0;
                if (gVehicle == 0)
                    file = self->level->ghosts[0];
                else if (gVehicle == 1)
                    file = self->level->ghosts[2];
                else if (gVehicle == 2)
                    file = self->level->ghosts[1];
                ghosts[i] = (GhostFile *) assetFind(file);
            } else {
                ghosts[i] = (GhostFile *) assetFind(recordPictureFile(i - 3));
            }
        }
    }
    for (i = 0; i < RACERS; i++) {
        if (ghosts[i]) {
            gameChoices[i].tuning = ghosts[i]->tuning;
        } else {
            gameTakeTuning(gVehicle, i);
        }
    }
    for (s32 k = 0; k < RACERS; k++) {
        gRacers[k] = NULL;
        if (gameChoices[k].control != CONTROL_NONE) {
            gameChoices[k].kind = racerGetObjectKind(gVehicle, gameChoices[k].control);
            gRacers[k] = objectListMakeFrom(self->objects, &gameChoices[k], k);
            triggerSetAddVisitor(self->triggers, gRacers[k]);
        }
        self->lastPlaces[k] = gRacers[k] ? gRacers[k]->place : NOBODY;
    }
    self->me = playersGetLocal();
    gCourseBar->setOwn(gRacers[playersGetLocal()]->barIcon);

    if (gTajRace) {
        self->ghost = (GhostRecording *) heapAlloc(0x4FC, 0x33);
        racerRecordGhost(gRacers[0], self->ghost);
        for (s32 k = 1; k < RACERS; k++) {
            if (gRacers[k]) {
                racerMakeGhost(gRacers[k], ghosts[k]);
                if (k == 2)
                    gRacers[k]->hasNoName = 1;
            }
        }
    }
}

/* @implements ov0:020E5528 ds raceFinishRest
   gives the racers still on their way the time they would have had */
void raceFinishRest(Race *self)
{
    for (s32 i = 0; i < RACERS; i++) {
        if (gRacers[i] && !gRacers[i]->finished) {
            if (!gRacers[i]->isGhost) {
                s32 left = racerGetTimeLeft(gRacers[i]);
                gRacers[i]->totalTime = left + raceClockGet(&self->clock);
            } else {
                gRacers[i]->totalTime = gRacers[i]->ghost->time;
            }
            gRacers[i]->finished = 1;
        }
    }
}

/* @implements ov0:020E5584 ds raceRankResults
   writes the results down and sorts them */
void raceRankResults(Race *self)
{
    s32 order[RACERS];
    s32 i;
    for (i = 0; i < RACERS; i++) {
        if (gRacers[i]) {
            if (!playersAreMany() || racerIsComputer(gRacers[i]))
                gRacers[i]->finalPlace = gRacers[i]->place;
            gRaceTimes[i].place = gRacers[i]->finalPlace;
            gRaceTimes[i].character = gameChoices[i].character;
            gRaceTimes[i].total = gRacers[i]->totalTime;
            for (s32 lap = 0; lap < RACE_LAPS; lap++)
                gRaceTimes[i].laps[lap] = gRacers[i]->lapTimes[lap];
        } else {
            gRaceTimes[i].place = NOBODY;
        }
        order[i] = i;
    }
    for (i = 0; i < RACERS; i++) {
        s32 best = i;
        for (s32 j = i + 1; j < RACERS; j++)
            if (raceResultIsBetter(order[j], order[best]))
                best = j;
        s32 other = order[best];
        order[best] = order[i];
        order[i] = other;
    }
    for (s32 place = 0; place < RACERS; place++) {
        if (gRacers[order[place]])
            gRaceTimes[order[place]].place = place;
        else
            gRaceTimes[order[place]].place = NOBODY;
    }
}

/* @implements ov0:020E569C ds raceShowCountdown */
void raceShowCountdown(Race *self, s32 on)
{
    RaceObject *countdown = objectListFindKind(self->hudObjects, 0xEC);
    if (countdown)
        pauseMenuSetEnabled(countdown, on);
}

/* @implements ov0:020E56B4 ds raceHideTitle
   takes the title and the words before the start away */
void raceHideTitle(Race *self)
{
    if (self->intro) {
        if (self->intro->getReady) {
            self->intro->getReady->destroy();
            self->intro->getReady = NULL;
        }
        if (self->intro->title) {
            self->intro->title->destroy();
            self->intro->title = NULL;
        }
        if (self->intro->cupTitle) {
            self->intro->cupTitle->destroy();
            self->intro->cupTitle = NULL;
        }
        if (self->intro->cupPlace) {
            self->intro->cupPlace->destroy();
            self->intro->cupPlace = NULL;
        }
    }
}

/* @implements ov0:020E5730 ds raceGetCountdown */
RaceObject *raceGetCountdown(Race *self)
{
    return objectListFindKind(self->hudObjects, 0xEC);
}

/* @implements ov0:020E69C0 ds raceUpdateEffects */
void raceUpdateEffects(Race *self)
{
    waterPlacesStir(self->waterPlaces);
    waterPlacesUpdate(self->waterPlaces);
}

/* @implements ov0:020E69DC ds raceResultIsBetter
   is a's result before b's? By time, by place, by number; one without a time comes last */
BOOL raceResultIsBetter(s32 a, s32 b)
{
    RaceResult *first = &gRaceTimes[a];
    RaceResult *second = &gRaceTimes[b];
    if (first->place == NOBODY)
        return FALSE;
    if (second->place == NOBODY)
        return TRUE;
    if (first->total != -1 && second->total != -1) {
        if (first->total == second->total) {
            if (first->place < second->place)
                return TRUE;
            return FALSE;
        }
        if (first->total < second->total)
            return TRUE;
        return FALSE;
    }
    if (first->total != -1)
        return TRUE;
    if (second->total != -1)
        return FALSE;
    if (first->place != second->place) {
        if (first->place < second->place)
            return TRUE;
        return FALSE;
    }
    if (a < b)
        return TRUE;
    return FALSE;
}

/* @implements ov0:020E6A88 ds raceIsAhead
   is racer a before racer b? Those who are done by their time, the others by their way */
BOOL raceIsAhead(s32 a, s32 b)
{
    RaceRacer *first = gRacers[a];
    RaceRacer *second = gRacers[b];
    if (first == NULL)
        return FALSE;
    if (second == NULL)
        return TRUE;
    if (first->finished && second->finished) {
        if (first->totalTime != -1 && second->totalTime != -1) {
            if (first->totalTime < second->totalTime)
                return TRUE;
            return FALSE;
        }
        if (first->totalTime != -1)
            return TRUE;
        if (second->totalTime != -1)
            return FALSE;
        if (first->finalPlace != second->finalPlace) {
            if (first->finalPlace < second->finalPlace)
                return TRUE;
            return FALSE;
        }
        if (a < b)
            return TRUE;
        return FALSE;
    }
    if (first->finished)
        return TRUE;
    if (second->finished)
        return FALSE;
    if (first->progress != second->progress) {
        if (first->progress > second->progress)
            return TRUE;
        return FALSE;
    }
    if (a < b)
        return TRUE;
    return FALSE;
}

/* @implements ov0:020E6B78 ds raceClockInit */
RaceClock *raceClockInit(RaceClock *self)
{
    raceClockStart(self);
    return self;
}

/* @implements ov0:020E6B84 ds raceClockStart */
void raceClockStart(RaceClock *self)
{
    self->start = gTime;
    self->pausedAt = 0;
    self->pausedTotal = 0;
    self->paused = 0;
}

/* @implements ov0:020E6B98 ds raceClockPause */
void raceClockPause(RaceClock *self)
{
    if (!self->paused) {
        self->pausedAt = gTime;
        self->paused = 1;
    }
}

/* @implements ov0:020E6BB0 ds raceClockResume */
void raceClockResume(RaceClock *self)
{
    if (self->paused == 1) {
        self->pausedTotal += gTime - self->pausedAt;
        self->paused = 0;
    }
}

/* @implements ov0:020E6BD0 ds raceClockGet
   frames since the start, without the pauses */
u32 raceClockGet(RaceClock *self)
{
    if (self->paused)
        return self->pausedAt - self->start - self->pausedTotal;
    return gTime - self->start - self->pausedTotal;
}

/* 7 across, in 1/4096 squared */
#define SLIP_REACH 0x31000000

/* @implements ov0:020E6BF4 ds raceUpdateSlipstream
   a racer close behind another fast one, that is with the other's way straight before it, is drawn along: the more, the
   nearer, the straighter and the faster. The strongest wake counts */
void raceUpdateSlipstream(Race *self)
{
    RaceRacer *racer;
    s32 j, i;
    RaceRacer *target;
    fx32 strongest;
    Vec drawn;                                  /* the way of that one */

    if (gTajRace)
        return;
    for (i = 0; i < RACERS; i++) {
        target = NULL;
        strongest = 0;
        racer = gRacers[i];
        if (racer == NULL || !racerIsMine(racer))
            continue;
        racer->slipTarget = NULL;
        racer->slipStrength = 0;
        for (j = 0; j < RACERS; j++) {
            if (i == j)
                continue;
            RaceRacer *other = gRacers[j];
            if (other == NULL || other->isGhost || other->hasNoName)
                continue;
            Vec way, direction, towards;
            VEC_Subtract(&other->pos, &racer->pos, &way);
            s64 square = (s64) way.x * way.x + (s64) way.y * way.y + (s64) way.z * way.z;
            if (square < SLIP_REACH && other->speed > 0x1800) {
                VEC_Normalize(&other->velocity, &direction);
                VEC_Normalize(&way, &towards);
                fx32 straight = VEC_DotProduct(&direction, &towards);
                if (straight > 0xF00) {
                    reg_CP_DIVCNT = 2;
                    reg_CP_DIV_NUMER = square << 12;
                    reg_CP_DIV_DENOM = SLIP_REACH;
                    while (reg_CP_DIVCNT & 0x8000)
                        ;
                    fx32 distance = *(volatile fx32 *) &reg_CP_DIV_RESULT;
                    fx32 share = FX_ONE - FX_Div(FX_ONE - straight, 0x100);
                    share = (fx32) ((s64) share * (FX_ONE - distance) >> 12);
                    fx32 strength = (share * FX_Div(other->speed, other->stats->topSpeed) >> 12) << 12 >> 12;
                    if (strength > strongest) {
                        strongest = strength;
                        target = other;
                        drawn = other->velocity;
                    }
                }
            }
        }
        if (strongest != 0) {
            racer->slipStrength = strongest;
            racer->slipTarget = target;
            racer->push.x = -drawn.x;
            racer->push.y = -drawn.y;
            racer->push.z = -drawn.z;
        }
    }
}

}
