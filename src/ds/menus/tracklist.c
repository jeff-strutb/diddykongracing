/* tracklist.c: the list of tracks of the track menu. The list slides under the pen or steps with the pad; the chosen
   track has a cursor, and beside it stand the best race and the best lap of each vehicle that may race there. */
#include "ds.h"
#include "nitro.h"
#include "tracklist.h"

#pragma optimize_for_size on

typedef struct { s16 race, lap, name, nameEnd; } VehicleLabels;

extern const TrackListKind trackListKinds[];            /* the tables of tracks */
extern const VehicleLabels trackTimeLabels[3];
extern const Method trackListLeaveState;
extern const void *const vtTrackMenuMaker[];
extern u8 gCoinRace;                                   /* time trial */
extern u8 gLastListTrack;                                   /* the track chosen last */
extern u8 gLastListKind;                                   /* the table chosen last */
extern u8 gMirroredTracks;                                   /* the second adventure */
extern u8 gameProgress[];                                 /* what the player has reached */
extern u8 gRecords[];                                 /* the best times */
extern s32 gNetGameKind;                                  /* the kind of game */
extern void *gSprites;                                /* the sprites */
extern void *gObjects;                                /* the objects of the menus */

s32 progressGetPlace(void *progress, s32 set, s32 track);
BOOL progressIsUnlocked(void *progress, s32 bits);
BOOL progressHasSeenWorld(void *progress, s32 key);
BOOL progressWorldIsDone(void *progress, s32 boss);
BOOL progressHasTimeBeaten(void *progress, s32 track, s32 vehicle);
BOOL progressHasAllCoins(void *progress, s32 track, s32 set);
BOOL trackHasVehicle(s32 track, s32 vehicle);
s32 trackGetFirstVehicle(s32 track);
s32 recordsGetTotal(void *times, s32 track, s32 vehicle, s32 set);
s32 recordsGetLap(void *times, s32 track, s32 vehicle, s32 set);
void timeToAscii(s32 time, char *text);
char *textGet(s32 id, s32 quiet);
void *objectListMakeOwn(void *objects, s32 kind, s32 flags, fx32 x, fx32 y, fx32 z);
void objectKill(void *object);
void menuButtonSetProgress(Text *self, void *layer);
void menuLabelSetText(Text *self, char *text, s32 align, s32 font);
void menuLabelSetAscii(Text *self, const char *text, s32 align, s32 font);
void slideSet(Vec *v, fx32 x, fx32 y, fx32 z);
Label *menuPageAddIcon(Menu *menu, fx32 x, fx32 y, s32 left, s32 right, s32 screen, s32 depth);
void menuLabelPointerRelease(Text **p);
void menuIconPointerRelease(Label **p);
void spriteRemoveIn(Sprite **p);
void soundMenuMove(void);
void soundMenuBack(void);
void menuIconPlace(Label *self);
void placedSetPos(Label *self, fx32 x, fx32 y, fx32 z);
void spriteDrawAt(Sprite *self, s32 x, s32 y, s32 corner);
void objPaletteRotate(s32 group, s32 a, s32 b, s32 c, s32 screen);
s32 fxClamp(s32 v, s32 low, s32 high);
Sprite *spriteListAdd(void *sprites, s32 frame, s32 palette, s32 screen);
Sprite *spriteListAddFile(void *sprites, char *text, s32 font, s32 x, s32 y, s32 screen);
void spriteSetFlags(Sprite *self, s32 flags);
void spriteSetPriority(Sprite *self, s32 on);
void spriteSetSize(Sprite *self, fx32 scaleX, fx32 scaleY, s32 turn);
void touchRead(s32 *x, s32 *y);
void touchGetPlace(s32 *x, s32 *y);
BOOL touchIsDown(void);
BOOL touchIsPressed(void);
BOOL menuPageIsBack(Menu *menu, s32 x, s32 y);
void menuPageSetState(Menu *menu, Method then);
BOOL isNearMiddle(s32 px, s32 py, s32 x, s32 y, s32 w, s32 h);
BOOL soundIsPlaying(s32 sound);
void soundStop(s32 sound);
s32 soundPlaySimple(s16 id, fx32 volume, s32 group, s32 pan);
BOOL playersAreMany(void);
void *sceneMakerInit(void *self);
void *sceneMakerDestroy(void *self);
void *objectNew(u32 size);
void *trackMenuInit(void *self);
void trackMenuChoose(void);
const TrackListItem *trackListGetItem(TrackList *self, s32 i);
void trackListLoadNames(void *font, s32 track, s32 vehicle, char **names, u16 *letters);

void trackListFindLocked(TrackList *self);
void trackListShowTimes(TrackList *self);
void trackListSelect(TrackList *self, s32 i);
void trackListScroll(TrackList *self, s32 by);

static inline void spriteMoveTo(Sprite *self, s32 x, s32 y)
{
    self->vt->moveTo(self, x << 12, y << 12);
}

/* the list as an object with a function of its own to be called through its table */
#pragma cplusplus on
struct ListChooser { virtual void choose(); };

static inline void listChoose(void *self)
{
    ((ListChooser *) self)->choose();
}
#pragma cplusplus off

/* @implements ov2:020E5878 ds trackListFindLocked
   which tracks of the table may not be chosen yet; in the time trial a track opens with its first medal, and a key,
   a trophy or a boss opens the last ones */
void trackListFindLocked(TrackList *self)
{
    BOOL locked;
    s32 set = 0;
    s32 count;

    if (gMirroredTracks) {
        set = 2;
    }
    count = trackListKinds[self->kind].count;
    if (gCoinRace) {
        s32 golds;

        locked = TRUE;
        golds = 0;
        for (s32 i = 0; i < count; i++) {
            switch (trackListGetItem(self, i)->track) {
            case 0: case 1: case 2: case 3: case 4: case 5: case 6: case 7: case 8: case 9:
            case 10: case 11: case 12: case 13: case 14: case 15: case 16: case 17: case 18: case 19:
                if (progressGetPlace(gameProgress, set, trackListGetItem(self, i)->track) == 2) {
                    golds++;
                }
                break;
            }
        }
        if (golds == 20) {
            locked = FALSE;
        }
        for (s32 i = 0; i < count; i++) {
            switch (trackListGetItem(self, i)->track) {
            case 0: case 1: case 2: case 3: case 4: case 5: case 6: case 7: case 8: case 9:
            case 10: case 11: case 12: case 13: case 14: case 15: case 16: case 17: case 18: case 19:
                if (progressGetPlace(gameProgress, set, trackListGetItem(self, i)->track) == -1) {
                    self->locked[i] = TRUE;
                }
                break;
            case 20:
                self->locked[i] = TRUE;
                if (progressIsUnlocked(gameProgress, 0x4000)) {
                    self->locked[i] = locked;
                }
                break;
            case 21:
                self->locked[i] = TRUE;
                if (progressIsUnlocked(gameProgress, 0x2000)) {
                    self->locked[i] = locked;
                }
                break;
            case 22:
                self->locked[i] = TRUE;
                if (progressIsUnlocked(gameProgress, 0x8000)) {
                    self->locked[i] = locked;
                }
                break;
            case 23:
                self->locked[i] = TRUE;
                if (progressIsUnlocked(gameProgress, 0x10000)) {
                    self->locked[i] = locked;
                }
                break;
            }
        }
    } else {
        BOOL open = FALSE;

        for (s32 i = 0; i < count; i++) {
            switch (self->kind) {
            case 0:
                switch (trackListGetItem(self, i)->track) {
                case 0: case 1: case 2: case 3:
                    self->locked[i] = open;
                    break;
                case 4: case 5: case 6: case 7:
                    self->locked[i] = !progressHasSeenWorld(gameProgress, 0x7B);
                    break;
                case 8: case 9: case 10: case 11:
                    self->locked[i] = !progressHasSeenWorld(gameProgress, 0x7A);
                    break;
                case 12: case 13: case 14: case 15:
                    self->locked[i] = !progressHasSeenWorld(gameProgress, 0x7C);
                    break;
                case 16: case 17: case 18: case 19:
                    self->locked[i] = !progressHasSeenWorld(gameProgress, 0x7D);
                    break;
                case 20:
                    self->locked[i] = !progressIsUnlocked(gameProgress, 0x4000);
                    break;
                case 21:
                    self->locked[i] = !progressIsUnlocked(gameProgress, 0x2000);
                    break;
                case 22:
                    self->locked[i] = !progressIsUnlocked(gameProgress, 0x8000);
                    break;
                case 23:
                    self->locked[i] = !progressIsUnlocked(gameProgress, 0x10000);
                    break;
                default:
                    self->locked[i] = FALSE;
                    break;
                }
                break;
            case 1:
                switch (trackListGetItem(self, i)->track) {
                case 24:
                    self->locked[i] = !progressIsUnlocked(gameProgress, 8);
                    break;
                case 25:
                    self->locked[i] = !progressIsUnlocked(gameProgress, 0x10);
                    break;
                case 26:
                    self->locked[i] = !progressIsUnlocked(gameProgress, 0x20);
                    break;
                case 27:
                    self->locked[i] = !progressIsUnlocked(gameProgress, 0x40);
                    break;
                default:
                    self->locked[i] = FALSE;
                    break;
                }
                break;
            case 2:
                switch (trackListGetItem(self, i)->track) {
                case 0:
                    self->locked[i] = FALSE;
                    break;
                case 4:
                    self->locked[i] = !progressWorldIsDone(gameProgress, 2);
                    break;
                case 8:
                    self->locked[i] = !progressWorldIsDone(gameProgress, 1);
                    break;
                case 14:
                    self->locked[i] = !progressWorldIsDone(gameProgress, 3);
                    break;
                case 16:
                    self->locked[i] = !progressWorldIsDone(gameProgress, 4);
                    break;
                case 20:
                    self->locked[i] = !progressWorldIsDone(gameProgress, 5);
                    break;
                }
                break;
            }
        }
    }
}

/* @implements ov2:020E5CDC ds trackListShowTimes
   the title of the chosen track, its best race and lap with every vehicle that may race there, and who set them */
void trackListShowTimes(TrackList *self)
{
    if (!self->showTimes) {
        return;
    }
    trackListLoadNames(self->font, trackListGetItem(self, self->selected)->track, 3, self->names[0], self->letters);
    menuLabelPointerRelease(&self->title);
    self->title = objectListMakeOwn(gObjects, 0x129, 4, 0x80000, 0x1A000, 0);
    menuButtonSetProgress(self->title, &self->menu->layer);
    if (self->locked[self->selected]) {
        menuLabelSetAscii(self->title, " ", 3, 0);
    } else {
        menuLabelSetText(self->title, textGet(trackListGetItem(self, self->selected)->title, 0), 3, 0);
    }
    slideSet(&self->title->colour, 0, 0, 0x2000);
    for (s32 i = 0; i < sizeof(self->times) / sizeof(Text *); i++) {
        menuLabelPointerRelease(&self->times[0][i]);
    }
    for (s32 i = 0; i < sizeof(self->timeLabels) / sizeof(Label *); i++) {
        menuIconPointerRelease(&self->timeLabels[0][i]);
    }
    for (s32 i = 0; i < COUNT(self->medals); i++) {
        menuIconPointerRelease(&self->medals[i]);
    }
    for (s32 i = 0; i < 3; i++) {
        for (s32 j = 0; j < 2; j++) {
            spriteRemoveIn(&self->nameSprites[i][j]);
        }
    }
    menuIconPointerRelease(&self->trialLabel);
    if (gCoinRace) {
        s32 left = 0x1437;
        s32 right = left + 1;
        fx32 x;

        if (progressHasAllCoins(gameProgress, trackListGetItem(self, self->selected)->track, gMirroredTracks)) {
            left = 0x1436;
            right = left + 7;
        }
        x = 0x80000;
        if (self->mirrorText != NULL) {
            x += (self->mirrorWidth >> 1) + 0x12000;
        }
        self->trialLabel = menuPageAddIcon(self->menu, x, 0xB4000, left, right, 1 - self->screen, 0x96);
    }
    for (s32 i = 0; i < COUNT(self->medals); i++) {
        u32 vehicle = i;
        Text *race, *lap;
        fx32 y;
        s32 left, right;
        s32 row;
        fx32 lapY;

        if (!((!gCoinRace && trackHasVehicle(trackListGetItem(self, self->selected)->track, i))
              || (gCoinRace && i == trackGetFirstVehicle(trackListGetItem(self, self->selected)->track)))) {
            continue;
        }
        row = i * 0x12;
        y = (row + 0x40) << 12;
        if (!self->locked[self->selected] && progressHasTimeBeaten(gameProgress, trackListGetItem(self, self->selected)->track, i)) {
            self->medals[i] = menuPageAddIcon(self->menu, 0xF2000, y - 0x3000, trackTimeLabels[i].name, trackTimeLabels[i].nameEnd,
                                            1 - self->screen, 0x96);
        }
        left = trackTimeLabels[vehicle].race;
        right = trackTimeLabels[vehicle].lap;
        race = objectListMakeOwn(gObjects, 0x129, 4, 0xB4000, y, 0);
        menuButtonSetProgress(race, &self->menu->layer);
        self->timeLabels[i][0] = menuPageAddIcon(self->menu, 0x8A000, y - 0x2000, left, right, 1 - self->screen, 0x96);
        if (!self->locked[self->selected] && self->names[vehicle][0] != NULL) {
            self->nameSprites[vehicle][0] = spriteListAddFile(gSprites, self->names[vehicle][0], 0x61E, 0xDF, (y >> 12) - 2, 1 - self->screen);
            spriteSetSize(self->nameSprites[vehicle][0], 0x666, 0x666, 0);
            spriteSetFlags(self->nameSprites[vehicle][0], 0x400000);
        }
        row += 0x7A;
        lapY = row << 12;
        lap = objectListMakeOwn(gObjects, 0x129, 4, 0xB4000, lapY, 0);
        menuButtonSetProgress(lap, &self->menu->layer);
        self->timeLabels[i][1] = menuPageAddIcon(self->menu, 0x8A000, lapY - 0x2000, left, right, 1 - self->screen, 0x96);
        if (!self->locked[self->selected] && self->names[vehicle][1] != NULL) {
            self->nameSprites[vehicle][1] = spriteListAddFile(gSprites, self->names[vehicle][1], 0x61E, 0xDF, (lapY >> 12) - 2, 1 - self->screen);
            spriteSetSize(self->nameSprites[vehicle][1], 0x666, 0x666, 0);
            spriteSetFlags(self->nameSprites[vehicle][1], 0x400000);
        }
        if (self->locked[self->selected]) {
            menuLabelSetAscii(race, "??:??:??", 2, 0);
            menuLabelSetAscii(lap, "??:??:??", 2, 0);
        } else {
            char text[64];

            timeToAscii(recordsGetTotal(gRecords, trackListGetItem(self, self->selected)->track, i, gMirroredTracks), text);
            menuLabelSetAscii(race, text, 2, 0);
            timeToAscii(recordsGetLap(gRecords, trackListGetItem(self, self->selected)->track, i, gMirroredTracks), text);
            menuLabelSetAscii(lap, text, 2, 0);
        }
        slideSet(&race->colour, 0, 0, 0x2000);
        slideSet(&lap->colour, 0, 0, 0x2000);
        self->times[i][0] = race;
        self->times[i][1] = lap;
    }
}

/* @implements ov2:020E6158 ds trackListSelect
   takes another track; the number of the table is written where the track's own number then goes */
void trackListSelect(TrackList *self, s32 i)
{
    s32 last = self->selected;

    self->selected = i;
    gLastListTrack = self->kind;
    gLastListTrack = trackListGetItem(self, self->selected)->track;
    if (self->selected != last) {
        if (!self->scroller->dragging) {
            self->snap = TRUE;
        }
        trackListShowTimes(self);
        soundMenuMove();
    }
}

/* @implements ov2:020E61B0 ds trackListMoveCursor
   the cursor to the chosen track, and its other three corners */
void trackListMoveCursor(TrackList *self)
{
    Sprite *sprite = self->cursor->sprite;
    s32 i = self->selected;

    placedSetPos(self->cursor, (trackListGetItem(self, i)->x - 0x30) << 12, (self->rows[i].y - 0x30) << 12, 0);
    menuIconPlace(self->cursor);
    spriteDrawAt(sprite, (sprite->x >> 12) + 0x60, sprite->y >> 12, 1);
    spriteDrawAt(sprite, sprite->x >> 12, (sprite->y >> 12) + 0x60, 2);
    spriteDrawAt(sprite, (sprite->x >> 12) + 0x60, (sprite->y >> 12) + 0x60, 3);
    objPaletteRotate(sprite->group, 1, 0xF, 1, self->screen);
}

/* @implements ov2:020E6248 ds trackListSnap
   half the way at a time, and never less than four dots, until the chosen track stands at 96 */
void trackListSnap(TrackList *self)
{
    if (self->snap && self->touches == 0) {
        s32 way = self->rows[self->selected].y - 0x60;
        s32 step = (way * 32 + 0x80) >> 6;

        if (way < 0) {
            if (step > -4) {
                step = -4;
            }
            if (way > -4) {
                trackListScroll(self, -way);
            } else {
                trackListScroll(self, -step);
            }
        } else if (way > 0) {
            if (step < 4) {
                step = 4;
            }
            if (way < 4) {
                trackListScroll(self, -way);
            } else {
                trackListScroll(self, -step);
            }
        }
    }
    self->touches = 0;
}

/* @draft ov2:020E62CC ds trackListScroll
   moves the list within its ends, makes the pictures that come into sight and drops those that leave it */
void trackListScroll(TrackList *self, s32 by)
{
    s32 kind = self->kind;

    self->scroll = fxClamp(self->scroll + by, (-trackListGetItem(self, trackListKinds[kind].count - 1)->y + 0x82) * 4,
                                 trackListKinds[(u32) kind].items->y * 4);
    for (s32 i = 0; i < trackListKinds[self->kind].count; i++) {
        TrackListRow *row = &self->rows[i];
        s32 frame, picture, palette;

        row->y = (self->scroll >> 2) + trackListGetItem(self, i)->y;
        frame = trackListGetItem(self, i)->frame;
        picture = trackListGetItem(self, i)->picture;
        palette = trackListGetItem(self, i)->palette;
        if (self->locked[i]) {
            frame = trackListGetItem(self, i)->lockedFrame;
            picture = trackListGetItem(self, i)->lockedPicture;
            palette = trackListGetItem(self, i)->lockedPalette;
        }
        if (row->y > 0 && row->y < 0xF0) {
            s32 screen = self->screen;

            if (row->frame == NULL) {
                row->frame = spriteListAdd(gSprites, frame, palette, screen);
                spriteSetFlags(row->frame, 0x100000);
            }
            spriteMoveTo(row->frame, trackListGetItem(self, i)->x, row->y);
        } else {
            spriteRemoveIn(&row->frame);
        }
        if (row->y > -0x30 && row->y < 0xC0) {
            if (row->picture == NULL) {
                row->picture = spriteListAdd(gSprites, picture, palette, self->screen);
                spriteSetFlags(row->picture, 0x100000);
                if (!self->showTimes && gNetGameKind != 2 && !self->locked[i]) {
                    if (trackHasVehicle(trackListGetItem(self, i)->track, 0)) {
                        row->vehicles[0] = spriteListAdd(gSprites, 0xE5F, 0xE62, 1);
                        spriteSetPriority(row->vehicles[0], 0);
                    }
                    if (trackHasVehicle(trackListGetItem(self, i)->track, 1)) {
                        row->vehicles[1] = spriteListAdd(gSprites, 0xE60, 0xE63, 1);
                        spriteSetPriority(row->vehicles[1], 0);
                    }
                    if (trackHasVehicle(trackListGetItem(self, i)->track, 2)) {
                        row->vehicles[2] = spriteListAdd(gSprites, 0xE61, 0xE64, 1);
                        spriteSetPriority(row->vehicles[2], 0);
                    }
                }
            }
            spriteMoveTo(row->picture, trackListGetItem(self, i)->x, row->y);
            if (row->vehicles[0] != NULL) {
                spriteMoveTo(row->vehicles[0], trackListGetItem(self, i)->x, row->y + 0x38);
            }
            if (row->vehicles[1] != NULL) {
                spriteMoveTo(row->vehicles[1], trackListGetItem(self, i)->x + 0x10, row->y + 0x38);
            }
            if (row->vehicles[2] != NULL) {
                spriteMoveTo(row->vehicles[2], trackListGetItem(self, i)->x + 0x20, row->y + 0x38);
            }
        } else {
            spriteRemoveIn(&row->picture);
            spriteRemoveIn(&row->vehicles[0]);
            spriteRemoveIn(&row->vehicles[1]);
            spriteRemoveIn(&row->vehicles[2]);
        }
    }
}

/* @implements ov2:020E6564 ds trackListControl
   the pen and the pad: takes, chooses or leaves */
void trackListControl(TrackList *self)
{
    s32 x, y;
    s32 selected = self->selected;

    if (self->showTimes) {
        touchRead(&x, &y);
    } else {
        touchGetPlace(&x, &y);
    }
    if (self->scroller->dragging) {
        self->snap = FALSE;
        while (self->rows[selected].y < 0x40) {
            selected += 2;
        }
        while (self->rows[selected].y > 0x90) {
            selected -= 2;
        }
    } else if (touchIsDown()) {
        if (touchIsPressed()) {
            if (menuPageIsBack(self->menu, x, y)) {
                soundMenuBack();
                self->done = TRUE;
                self->menu->next = 0xE;
                menuPageSetState(self->menu, trackListLeaveState);
            } else {
                s32 i;

                for (i = 0; i < trackListKinds[self->kind].count; i++) {
                    if (isNearMiddle(x, y, trackListGetItem(self, i)->x, self->rows[i].y, 0x30, 0x30)) {
                        break;
                    }
                }
                if (i == self->selected) {
                    if (self->locked[i]) {
                        if (soundIsPlaying(self->deniedSound)) {
                            soundStop(self->deniedSound);
                        }
                        self->deniedSound = soundPlaySimple(0x1B, 0x1000, 3, 0);
                    } else {
                        gLastListTrack = trackListGetItem(self, self->selected)->track;
                        listChoose(self);
                    }
                } else if (i != trackListKinds[self->kind].count) {
                    selected = i;
                }
                self->touches++;
            }
        }
    } else {
        u16 pressed = self->menu->pressed;

        if (pressed & 0x40) {
            if (selected > 1) {
                selected -= 2;
            }
        } else if (pressed & 0x80) {
            if (selected < trackListKinds[self->kind].count - 2) {
                selected += 2;
            }
        } else if (pressed & 0x20) {
            if ((selected & 1) == 1) {
                selected--;
            }
        } else if (pressed & 0x10) {
            if (!(selected & 1)) {
                selected++;
            }
        }
    }
    trackListSelect(self, selected);
    if (!touchIsDown()) {
        if (self->menu->pressed & 1) {
            if (!self->locked[self->selected]) {
                self->snap = FALSE;
                listChoose(self);
            } else {
                if (soundIsPlaying(self->deniedSound)) {
                    soundStop(self->deniedSound);
                }
                self->deniedSound = soundPlaySimple(0x1B, 0x1000, 3, 0);
            }
        }
        if ((self->menu->pressed & 2) && self->active && !playersAreMany()) {
            soundMenuBack();
            self->done = TRUE;
            self->menu->next = 0xE;
            menuPageSetState(self->menu, trackListLeaveState);
        }
    }
}

/* @implements ov2:020E67C4 ds trackListIsLocked */
BOOL trackListIsLocked(TrackList *self, s32 i)
{
    return self->locked[i];
}

/* @implements ov2:020E67CC ds trackListNextScreen
   the screen the chosen track opens */
s32 trackListNextScreen(TrackList *self)
{
    if (gCoinRace) {
        return trackListGetItem(self, self->selected)->trialScreen;
    }
    return trackListGetItem(self, self->selected)->raceScreen;
}

/* @implements ov2:020E67F8 ds trackListKindItem */
const TrackListItem *trackListKindItem(s32 kind, s32 i)
{
    return &trackListKinds[kind].items[i];
}

/* @implements ov2:020E680C ds trackListKindCount */
s32 trackListKindCount(s32 kind)
{
    return trackListKinds[kind].count;
}

/* @implements ov2:020E6818 ds trackListSetKind
   shows another table of tracks, at the track chosen last when it was the same table, at the first when that is locked */
void trackListSetKind(TrackList *self, s32 kind)
{
    self->kind = kind;
    if (gLastListKind != kind) {
        gLastListKind = kind;
        self->selected = 0;
        gLastListTrack = trackListKinds[self->kind].items[self->selected].track;
    } else {
        s32 i;
        s32 track = gLastListTrack;

        for (i = 0; i < trackListKinds[kind].count; i++) {
            if (track == trackListKinds[kind].items[i].track) {
                self->selected = i;
                break;
            }
        }
    }
    trackListFindLocked(self);
    if (self->locked[self->selected]) {
        self->selected = 0;
        gLastListTrack = trackListKinds[self->kind].items[self->selected].track;
    }
    self->scroll = (0x60 - trackListKinds[self->kind].items[self->selected].y) * 4;
}

typedef struct { const void *vt; } TrackMenuMaker;

/* @implements ov2:020E68E4 ds trackMenuMakerInit */
TrackMenuMaker *trackMenuMakerInit(TrackMenuMaker *self)
{
    sceneMakerInit(self);
    self->vt = vtTrackMenuMaker;
    return self;
}

/* @implements ov2:020E68F8 ds trackMenuMakerDestroy */
TrackMenuMaker *trackMenuMakerDestroy(TrackMenuMaker *self)
{
    sceneMakerDestroy(self);
    return self;
}

/* @implements ov2:020E6904 ds trackMenuMake */
void *trackMenuMake(void)
{
    void *menu = objectNew(0x810);

    if (menu != NULL) {
        menu = trackMenuInit(menu);
    }
    return menu;
}

/* @implements ov2:020E6918 ds trackMenuListChoose
   the list inside the menu calls the menu's own function: the compiler's step from the part to the whole */
asm void trackMenuListChoose(void)
{
    push {r2}
    ldr r2, =0xFFFFFC14
    add r0, r2, r0
    pop {r2}
    mov r12, r2
    ldr r2, =trackMenuChoose
    push {r2}
    mov r2, r12
    pop {pc}
}
