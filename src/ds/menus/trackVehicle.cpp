/* trackVehicle.cpp: the second page of the menu in which one player chooses a track: the vehicle, the mirrored track, the
   best times with that vehicle and START GAME. The first page and the menu itself are in trackmenu.cpp. */
#include "ds.h"
#include "nitro.h"
#include "frontscreen.h"

extern "C" {

#define PAGE_TRACK 0x12
#define FRAMES_TO_WAIT 5
#define PEN_LARGE 0x18
#define PEN_SMALL 0xC

enum { VEHICLE_CHOOSE = 2, VEHICLE_LEAVE };
enum { BUTTON_MIRROR, BUTTON_LEFT, BUTTON_RIGHT, BUTTONS };

typedef struct {
    const void *vt;                             /* 00 */
    void *font;                                 /* 04 */
    s32 kind;                                   /* 08 */
    u8 pad0C[0xC2];
    u8 snap;                                    /* CE: the list slides until the chosen track stands in the middle */
} TrackList;

typedef struct { u8 pad00[0x10]; s16 title; } TrackListItem;
typedef struct { void *race, *lap; } RecordNames;       /* pictures with the names of those who hold the records */
typedef struct { Sprite *race, *lap; } RecordSprites;

struct TrackMenu : Frontend {
    s32 vehicleState;                           /* 3C4 */
    u8 pad3C8[8];
    s32 nextPage;                               /* 3D0 */
    u8 pad3D4[0x18];
    TrackList list;                             /* 3EC */
    u8 pad4BC[0x2E4];
    Sprite *buttons[BUTTONS];                   /* 7A0 */
    s32 oldBack;                                /* 7AC: the file behind the page of the tracks */
    Sprite *vehicle;                            /* 7B0 */
    Sprite *startText;                          /* 7B4 */
    Sprite *startPlate;                         /* 7B8 */
    Sprite *raceText;                           /* 7BC */
    Sprite *lapText;                            /* 7C0 */
    Sprite *raceTime;                           /* 7C4 */
    Sprite *lapTime;                            /* 7C8 */
    u8 ready;                                   /* 7CC: the pad and the pen are heard */
    u8 pad7CD[3];
    s32 frames;                                 /* 7D0 */
    s32 shownVehicle;                           /* 7D4: the times and names are for this one */
    s16 flashes[2];                             /* 7D8: frames an arrow looks pressed */
    s32 sound;                                  /* 7DC */
    RecordNames names[3];                       /* 7E0 */
    RecordSprites nameSprites[3];               /* 7F8 */
};
#define MENU_NEXT(self) (*(s32 *) ((u8 *) (self) + 0x350))

static inline s16 spriteGetCell(Sprite *self) { return *(s16 *) ((u8 *) self + 0x2C); }
typedef struct { s16 cell, palette; s32 x, y; } PageButton;
extern const s16 gVehiclePagePictures[3][2];           /* the picture of each vehicle: cell and palette */
extern const PageButton gVehiclePageButtons[BUTTONS];
extern const Method gVehiclePageLeaveByPad, gVehiclePageLeaveByPen;     /* the way out: by the pad, by the pen */

extern u8 gLastListTrack;                           /* the track */
extern u8 gRecords[];                         /* the best times */
extern u8 gMirroredTracks;                           /* the second adventure */
extern u8 gTajRace;                           /* the track is mirrored */
extern s32 gVehicle;                          /* the vehicle: 0 the car, 1 the hovercraft, 2 the plane */
extern Background *gMainBack;

const TrackListItem *trackListKindItem(s32 kind, s32 i);
s32 trackListNextScreen(TrackList *self);
void trackListSetKind(TrackList *self, s32 kind);
void trackListLoadNamesPlain(void *font, s32 track, s32 vehicle, RecordNames *names);
s32 fxWrap(s32 value, s32 low, s32 high);        /* brought back to the other end when it runs over */
void spritePlayOnce(Sprite *self, fx32 step);            /* turns its pictures over */
Sprite *spriteListAddTextAt(void *sprites, const u16 *text, s32 font, s32 x, s32 y, s32 screen);
Sprite *spriteListAddAsciiAt(void *sprites, const u16 *text, s32 font, s32 x, s32 y, s32 screen);
void timeToAscii(u32 time, u16 *text);
BOOL soundIsPlaying(s32 sound);                  /* it plays */
void soundStop(s32 sound);
u32 recordsGetTotal(void *records, s32 track, s32 vehicle, s32 mirrored);
u32 recordsGetLap(void *records, s32 track, s32 vehicle, s32 mirrored);
BOOL trackHasVehicle(s32 track, s32 vehicle);     /* may this one be driven on it */
s32 trackGetFirstVehicle(s32 track);                   /* the first that may */
void gameSceneFade(Frontend *self);
void menuPageAddTitle(Frontend *self, s32 title, s32 a, s32 b);
void menuPagesTurn(Frontend *self);

void vehiclePageMakeButtons(TrackMenu *self);
BOOL vehiclePageIsTouched(TrackMenu *self, s32 x, s32 y, s32 button);
void vehiclePageTurnMirror(TrackMenu *self);
void vehiclePageShowVehicle(TrackMenu *self);
void vehiclePageShowTimes(TrackMenu *self);

/* @implements ov2:020EEB54 ds vehiclePageStart */
void vehiclePageStart(TrackMenu *self)
{
    Sprite *text;

    menuPageAddTitle(self, trackListKindItem(self->list.kind, gLastListTrack)->title, 0, 0);
    menuPageAddBack(self, TRUE);
    gVehicle = trackGetFirstVehicle(gLastListTrack);
    self->oldBack = gMainBack->screen;
    bgSetClear(gMainBack);
    bgSetLoadNumber(gMainBack, 0x53, 1);
    bgSetScroll(gMainBack, 0, 0);
    bgSetFlush(gMainBack);
    vehiclePageMakeButtons(self);
    text = spriteListAddTextAt(gSprites, textGet(0xC42, 0), 2, 0x80, 0xAD, 1);
    text->moveTo((0x80 - (text->width >> 1)) << 12, (0xAF - (text->height >> 1)) << 12);
    spriteSetPriority(text, 0);
    self->startText = text;
    self->startPlate = spriteListAddAt(gSprites, plateFrameForWidth(text->width, 0), 0x9C7, 0x80, 0xAD, 1);
    self->raceText = spriteListAddTextAt(gSprites, textGet(0x98F, 0), 2, 0x34, 0x61, 1);
    self->lapText = spriteListAddTextAt(gSprites, textGet(0x990, 0), 2, 0x34, 0x7D, 1);
    self->vehicle = NULL;
    self->raceTime = NULL;
    self->lapTime = NULL;
    self->shownVehicle = gVehicle;
    self->vehicleState = VEHICLE_CHOOSE;
    self->ready = 0;
    self->frames = 0;
}

/* @implements ov2:020EECD0 ds vehiclePageUpdate */
void vehiclePageUpdate(TrackMenu *self)
{
    s32 x, y;

    if (!gameSceneIsFading(self)) {
        self->frames++;
        if (self->frames == FRAMES_TO_WAIT) {
            self->ready = 1;
        }
        switch (self->vehicleState) {
        case VEHICLE_CHOOSE:
            if (self->ready && menuPageGetTouch(self, &x, &y)) {
                if (menuPageIsBack(self, x, y) || (self->pressed & KEY_B)) {
                    soundMenuBack();
                    gameSceneFadeOutSub(self, 0);
                    self->vehicleState = VEHICLE_LEAVE;
                } else if (touchIsPressed() || self->pressed) {
                    s32 direction = 0;

                    if (isNearMiddle(x, y, 0x80, 0xAD, 0x2F, 0x10)) {
                        soundMenuChoose();
                        MENU_NEXT(self) = trackListNextScreen(&self->list);
                        menuPageSetState(self, gVehiclePageLeaveByPen);
                        self->ready = 0;
                    } else if ((self->pressed & (KEY_UP | KEY_DOWN))
                               || vehiclePageIsTouched(self, x, y, BUTTON_MIRROR)) {
                        gTajRace = !gTajRace;
                        if (soundIsPlaying(self->sound)) {
                            soundStop(self->sound);
                        }
                        if (gTajRace) {
                            self->sound = soundPlaySimple(0x4D, FX_ONE, 3, 0);
                        } else {
                            self->sound = soundPlaySimple(0x4E, FX_ONE, 3, 0);
                        }
                    } else if ((self->pressed & KEY_LEFT) || vehiclePageIsTouched(self, x, y, BUTTON_LEFT)) {
                        direction = -1;
                        self->flashes[0] = 3;
                    } else if ((self->pressed & KEY_RIGHT) || vehiclePageIsTouched(self, x, y, BUTTON_RIGHT)) {
                        direction = 1;
                        self->flashes[1] = 3;
                    }
                    if (direction) {
                        s32 i;
                        s32 vehicle = gVehicle;
                        BOOL found = FALSE;

                        for (i = 0; i < 2; i++) {
                            vehicle = fxWrap(vehicle + direction, 0, 2);
                            if (trackHasVehicle(gLastListTrack, vehicle)) {
                                found = TRUE;
                                break;
                            }
                        }
                        if (found) {
                            soundMenuMove();
                            gVehicle = vehicle;
                        } else {
                            soundMenuDenied();
                        }
                    }
                }
                if (self->pressed & KEY_A) {
                    soundMenuChoose();
                    MENU_NEXT(self) = trackListNextScreen(&self->list);
                    menuPageSetState(self, gVehiclePageLeaveByPad);
                    self->ready = 0;
                }
            }
            vehiclePageTurnMirror(self);
            vehiclePageShowVehicle(self);
            vehiclePageShowTimes(self);
            break;
        case VEHICLE_LEAVE:
            gameSceneFade(self);
            if (!gameSceneIsFading(self)) {
                bgSetClear(gMainBack);
                bgSetLoadNumber(gMainBack, self->oldBack, 1);
                bgSetScroll(gMainBack, 0, 0);
                bgSetFlush(gMainBack);
                self->nextPage = PAGE_TRACK;
                menuPagesTurn(self);
                self->list.snap = 1;
                if (!playersAreMany()) {
                    trackListSetKind(&self->list, 0);
                }
            }
            break;
        }
    }
    if (self->buttons[BUTTON_LEFT]) {
        if (self->flashes[0]) {
            self->flashes[0]--;
            spriteSetFrame(self->buttons[BUTTON_LEFT], 0);
        } else {
            spriteSetFrame(self->buttons[BUTTON_LEFT], 1);
        }
    }
    if (self->buttons[BUTTON_RIGHT]) {
        if (self->flashes[1]) {
            self->flashes[1]--;
            spriteSetFrame(self->buttons[BUTTON_RIGHT], 0);
        } else {
            spriteSetFrame(self->buttons[BUTTON_RIGHT], 1);
        }
    }
}

/* @implements ov2:020EEFEC ds vehiclePageEnd */
void vehiclePageEnd(TrackMenu *self)
{
    for (s32 i = 0; i < BUTTONS; i++) {
        spriteRemoveIn(&self->buttons[i]);
    }
    spriteRemoveIn(&self->vehicle);
    textSymbolRemove(&self->lapTime);
    textSymbolRemove(&self->raceTime);
    textSymbolRemove(&self->lapText);
    textSymbolRemove(&self->raceText);
    spriteRemoveIn(&self->startPlate);
    textSymbolRemove(&self->startText);
    spriteRemoveIn(&self->nameSprites[gVehicle].race);
    spriteRemoveIn(&self->nameSprites[gVehicle].lap);
}

/* @implements ov2:020EF084 ds vehiclePageMakeButtons */
void vehiclePageMakeButtons(TrackMenu *self)
{
    for (s32 i = 0; i < BUTTONS; i++) {
        if (gVehiclePageButtons[i].cell != -1) {
            self->buttons[i] = spriteListAddAt(gSprites, gVehiclePageButtons[i].cell, gVehiclePageButtons[i].palette,
                                             gVehiclePageButtons[i].x, gVehiclePageButtons[i].y, 1);
        }
    }
    spriteSetFlags(self->buttons[BUTTON_RIGHT], SPRITE_FLIP_X);
}

/* @implements ov2:020EF0DC ds vehiclePageIsTouched */
BOOL vehiclePageIsTouched(TrackMenu *self, s32 x, s32 y, s32 button)
{
    const PageButton *place = &gVehiclePageButtons[button];

    if (button == BUTTON_MIRROR) {
        return isNearMiddle(x, y, place->x, place->y + 4, PEN_LARGE, PEN_LARGE);
    }
    return isNearMiddle(x, y, place->x, place->y, PEN_SMALL, PEN_SMALL);
}

/* @implements ov2:020EF120 ds vehiclePageTurnMirror
   the sign turns over to the side that is chosen */
void vehiclePageTurnMirror(TrackMenu *self)
{
    if (gTajRace) {
        spritePlayOnce(self->buttons[BUTTON_MIRROR], FX_ONE);
    } else {
        spritePlayOnce(self->buttons[BUTTON_MIRROR], -FX_ONE);
    }
}

/* @implements ov2:020EF150 ds vehiclePageShowVehicle */
void vehiclePageShowVehicle(TrackMenu *self)
{
    if (!self->vehicle || gVehiclePagePictures[gVehicle][0] != spriteGetCell(self->vehicle)) {
        spriteRemoveIn(&self->vehicle);
        self->vehicle = spriteListAddAt(gSprites, gVehiclePagePictures[gVehicle][0], gVehiclePagePictures[gVehicle][1],
                                      0xAF, 0x27, 1);
    }
}

/* @implements ov2:020EF1B8 ds vehiclePageShowTimes
   the best race and the best lap with this vehicle, and who drove them */
void vehiclePageShowTimes(TrackMenu *self)
{
    if (!self->raceTime) {
        u16 text[8];

        timeToAscii(recordsGetTotal(gRecords, gLastListTrack, gVehicle, gMirroredTracks), text);
        self->raceTime = spriteListAddAsciiAt(gSprites, text, 2, 0x86, 0x61, 1);
        timeToAscii(recordsGetLap(gRecords, gLastListTrack, gVehicle, gMirroredTracks), text);
        self->lapTime = spriteListAddAsciiAt(gSprites, text, 2, 0x86, 0x7D, 1);
        trackListLoadNamesPlain(self->list.font, gLastListTrack, gVehicle, self->names);
        if (self->names[gVehicle].race) {
            self->nameSprites[gVehicle].race =
                spriteListAddFile(gSprites, self->names[gVehicle].race, 0x61E, 0xCC, 0x66, 1);
            spriteSetSize(self->nameSprites[gVehicle].race, 0x666, 0x666, 0);
            spriteSetFlags(self->nameSprites[gVehicle].race, 0x400000);
        }
        if (self->names[gVehicle].lap) {
            self->nameSprites[gVehicle].lap =
                spriteListAddFile(gSprites, self->names[gVehicle].lap, 0x61E, 0xCC, 0x82, 1);
            spriteSetSize(self->nameSprites[gVehicle].lap, 0x666, 0x666, 0);
            spriteSetFlags(self->nameSprites[gVehicle].lap, 0x400000);
        }
        self->shownVehicle = gVehicle;
    }
    if (self->shownVehicle != gVehicle) {
        textSymbolRemove(&self->raceTime);
        textSymbolRemove(&self->lapTime);
        spriteRemoveIn(&self->nameSprites[self->shownVehicle].race);
        spriteRemoveIn(&self->nameSprites[self->shownVehicle].lap);
    }
}

}
