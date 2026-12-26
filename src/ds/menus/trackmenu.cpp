/* trackmenu.cpp: the menu in which one player chooses a track (page 0x12, then the vehicle on page 0x13), and the making
   and taking down of the list in it. What the list does while it is used stands in tracklist.c. */
#include "ds.h"
#include "nitro.h"
#include "tracklist.h"

extern "C" {

typedef struct { u8 bytes[0x1C]; } Backdrop;

struct TrackMenu;
typedef struct { fx32 value, target; } MenuGlide;
typedef void (TrackMenu::*TrackMenuState)();

/* A menu of several pages (MenuPages of menupage.h) with a list of tracks. vtTrackMenu, size 0x7A0. */
struct TrackMenu {
    virtual void destroy();                     /* +00 */
    virtual void free();                        /* +04 */
    virtual void open();                        /* +08 */
    virtual void frame();                       /* +0C */
    virtual void close();                       /* +10 */
    virtual void vblank();                      /* +14 */
    virtual void f18();                         /* +18 */
    virtual void f1C();                         /* +1C */
    virtual void setScreens();                  /* +20 */
    virtual void start();                       /* +24 */
    virtual void fadeIn();                      /* +28 */
    virtual void slideIn();                     /* +2C */
    virtual void control();                     /* +30 */
    virtual void afterVBlank();                 /* +34 */
    virtual void slideOut();                    /* +38 */
    virtual void fadeOut();                     /* +3C */
    virtual void build();                       /* +40 */
    virtual void pageIn();                      /* +44 */
    virtual void pageOut();                     /* +48 */
    virtual void choose();                      /* +4C */
    u8 pad4[0x34C];
    s32 next;                                   /* 350: the screen to open */
    u8 pad354[0x14];
    MenuGlide out;                              /* 368 */
    u8 pad370[0x5C];
    s32 page;                                   /* 3CC: PAGE_ */
    s32 nextPage;                               /* 3D0 */
    u8 pad3D4[0x14];
    u8 fadePages;                               /* 3E8 */
    u8 pad3E9[0x3];
    TrackList list;                             /* 3EC */
    Backdrop pictures[2];                       /* 768 */
};

enum { PAGE_TRACK = 0x12, PAGE_VEHICLE = 0x13 };

/* the arrows above and below the list, which can also be pulled */
typedef struct {
    u8 pad0[0x54];
    Sprite *arrows[2];                          /* 54 */
    s32 speed;                                  /* 5C */
} ListScroller;

extern u8 vtTrackList[];                    /* TrackList */
extern u8 vtTrackMenu[];                    /* TrackMenu */
extern u8 vtTrackMenuPart[];                    /* its list */
extern TrackListKind trackListKinds[];    /* the tables of tracks */
/* What the menu does next, members of the pages: 0 leaving the page of the vehicle, 1 pageOut, 2 leaving the page of the
   tracks, 3 the page of the vehicle, 4 to 6 fadeOut, 7 the page of the tracks. */
extern const TrackMenuState trackMenuStates[8];         /* ov2:020FF44C */

extern u8 gCoinRace;                           /* time trial */
extern u8 gLastListTrack;                           /* the track chosen last */
extern u8 gRecords[];                         /* the best times */
extern u8 gMirroredTracks;                           /* the second adventure: mirrored */
extern void *gObjects;                        /* the objects of the menus */
extern s32 gVehicle;
extern Backdrop *gMainBack;                    /* what stands behind the lower screen */
extern Backdrop *gSubBack;                    /* and the upper one */

void *assetGet(s16 file);
void *objectListMakeOwn(void *objects, s32 kind, s32 flags, fx32 x, fx32 y, fx32 z);
void objectKill(void *object);
void saveDirFree(void *archive);              /* closes it */
s32 saveDirFind(void *archive, s32 id);       /* its place in the archive or -1 */
void *saveDataGetFile(void *data);                /* the block it lies in */
void *savesGetDir(s32 archive);               /* opens it */
u8 *savesReadFile(void *archive, s32 n, u32 *size);
void *heapAlloc(u32 size, s32 tag);
void heapFree(void *p);
void objectFree(void *p);
void *bgSetInit(Backdrop *self);
void *bgSetDestroy(Backdrop *self);
void bgSetLoadNumber(Backdrop *self, s32 file, s32 screen);
void bgSetScroll(Backdrop *self, s32 x, s32 y);
void bgSetClear(Backdrop *self);
void bgSetFlush(Backdrop *self);
void spriteSetFlags(Sprite *self, s32 flags);
void spriteRemoveIn(Sprite **p);
void objSetPriority(s32 a);
void objListsInit(s32 a);
char *textGet(s32 id, s32 quiet);
void touchRead(s32 *x, s32 *y);
void vramInit(void);
void vramSetLayout(s32 mode);
s32 soundPlaySimple(s16 id, fx32 volume, s32 group, s32 pan);
s32 recordsGetTotalLetterFrom(void *times, s32 track, s32 vehicle, s32 set, u16 *letters);     /* who holds the record of the race */
s32 recordsGetLapLetterFrom(void *times, s32 track, s32 vehicle, s32 set, u16 *letters);     /* and of the lap */
void saveReadInitials(u16 *letters);
s32 trackGetFirstVehicle(s32 track);
void menuButtonSetProgress(Text *self, void *out);
void menuIconPointerRelease(Label **p);
void menuLabelSetText(Text *self, char *text, s32 font, s32 screen);
s32 menuLabelGetWidth(Text *self);
void slideSet(Vec *slide, s32 direction, fx32 start, s32 speed);
BOOL glideStep(MenuGlide *self);
void menuPageDestroyBase(TrackMenu *self);
void menuPageAddBack(Menu *self, s32 screen);
void menuPageSetState(TrackMenu *self, TrackMenuState state);
void menuPageFadeIn(TrackMenu *self);
void menuPageSlideIn(TrackMenu *self);
void menuPageSlideOut(TrackMenu *self);
void menuPageFadeOut(TrackMenu *self);
void menuPagesInit(void *self);
void menuPagesSetPage(TrackMenu *self, TrackMenuState control, TrackMenuState leave);
void menuPagesStart(TrackMenu *self);
void menuPagesPageIn(TrackMenu *self);
void menuPagesPageOut(TrackMenu *self);
Label *menuPageAddIcon(Menu *menu, fx32 x, fx32 y, s32 frame, s32 palette, s32 screen, s32 depth);
void menuLabelPointerRelease(Text **p);
s16 *backdropFind(s32 file);                   /* what else belongs to a picture: its palettes */
void vehiclePageStart(TrackMenu *self);
BOOL playersAreMany(void);

void trackListControl(TrackList *self);
void trackListMoveCursor(TrackList *self);
s32 trackListNextScreen(TrackList *self);
void trackListScroll(TrackList *self, s32 by);
void trackListSetKind(TrackList *self, s32 kind);
void trackListShowTimes(TrackList *self);
void trackListSnap(TrackList *self);

TrackList *trackListInit(TrackList *self);
TrackList *trackListDestroy(TrackList *self);
void trackListStart(TrackList *self, Menu *menu, s32 screen, _Bool showTimes);
void trackListUpdate(TrackList *self);
void trackListEmpty(TrackList *self);
const TrackListItem *trackListGetItem(TrackList *self, s32 i);
void trackMenuLoadPictures(TrackMenu *self);
void trackListLoadNames(void *archive, s32 track, s32 vehicle, char *names[][2], u16 *letters);

/* @implements ov2:020E4E10 ds trackMenuInit */
TrackMenu *trackMenuInit(TrackMenu *self)
{
    menuPagesInit(self);
    trackListInit(&self->list);
    *(void **) self = vtTrackMenu;
    *(void **) &self->list = vtTrackMenuPart;
    __cxa_vec_ctor(self->pictures, 2, sizeof(Backdrop), (NitroCtor) bgSetInit, (NitroDtor) bgSetDestroy);
    return self;
}

/* @implements ov2:020E4E5C ds trackMenuDestroy */
TrackMenu *trackMenuDestroy(TrackMenu *self)
{
    *(void **) self = vtTrackMenu;
    *(void **) &self->list = vtTrackMenuPart;
    bgSetClear(&self->pictures[0]);
    bgSetClear(&self->pictures[1]);
    __cxa_vec_cleanup(self->pictures, 2, sizeof(Backdrop), (NitroDtor) bgSetDestroy);
    trackListDestroy(&self->list);
    menuPageDestroyBase(self);
    return self;
}

/* @implements ov2:020E4EB4 ds trackMenuDelete */
TrackMenu *trackMenuDelete(TrackMenu *self)
{
    *(void **) self = vtTrackMenu;
    *(void **) &self->list = vtTrackMenuPart;
    bgSetClear(&self->pictures[0]);
    bgSetClear(&self->pictures[1]);
    __cxa_vec_cleanup(self->pictures, 2, sizeof(Backdrop), (NitroDtor) bgSetDestroy);
    trackListDestroy(&self->list);
    menuPageDestroyBase(self);
    objectFree(self);
    return self;
}

/* @implements ov2:020E4F10 ds trackMenuSetScreens
   background mode 0, background 0 and the sprites shown */
void trackMenuSetScreens(TrackMenu *self)
{
    vramInit();
    vramSetLayout(2);
    objListsInit(0);
    objSetPriority(1);
    GX_DispOn();
    GX_SetGraphicsMode(1, 0, 0);
    reg_GX_DISPCNT = (reg_GX_DISPCNT & ~0x1F00) | 0x1100;
    reg_GXS_DB_DISPCNT |= 0x10000;
    GXS_SetGraphicsMode(0);
    reg_GXS_DB_DISPCNT = (reg_GXS_DB_DISPCNT & ~0x1F00) | 0x1100;
}

/* @implements ov2:020E4F74 ds trackMenuLoadPictures */
void trackMenuLoadPictures(TrackMenu *self)
{
    void *palette = assetGet(backdropFind(0x4F)[1]);
    bgSetLoadNumber(&self->pictures[0], 0x4F, 0);
    GX_LoadBGPltt(palette, 0, 0x200);
    gSubBack = &self->pictures[0];
    bgSetLoadNumber(&self->pictures[1], 0x4F, 1);
    GXS_LoadBGPltt(palette, 0, 0x200);
    gMainBack = &self->pictures[1];
}

/* @implements ov2:020E4FDC ds trackMenuStart */
void trackMenuStart(TrackMenu *self)
{
    self->page = PAGE_TRACK;
    menuPagesStart(self);
    trackMenuLoadPictures(self);
}

#pragma optimize_for_size on

/* @implements ov2:020E4FF4 ds trackMenuBuild */
void trackMenuBuild(TrackMenu *self)
{
    switch (self->page) {
    case PAGE_TRACK:
        trackListStart(&self->list, (Menu *) self, 1, TRUE);
        menuPagesSetPage(self, trackMenuStates[7], trackMenuStates[2]);
        break;
    case PAGE_VEHICLE:
        vehiclePageStart(self);
        menuPagesSetPage(self, trackMenuStates[3], trackMenuStates[0]);
        break;
    }
}

/* @implements ov2:020E5064 ds trackMenuFadeIn
   in every state the page goes on moving */
void trackMenuFadeIn(TrackMenu *self)
{
    menuPageFadeIn(self);
    self->control();
}

/* @implements ov2:020E5078 ds trackMenuSlideIn
   the list takes the pen and the pad when the screen has nearly come to rest */
void trackMenuSlideIn(TrackMenu *self)
{
    menuPageSlideIn(self);
    self->control();
    if (!glideStep(&self->out)) {
        touchRead(NULL, NULL);
        self->list.active = TRUE;
    }
}

/* @implements ov2:020E50AC ds trackMenuPageIn */
void trackMenuPageIn(TrackMenu *self)
{
    menuPagesPageIn(self);
    self->control();
}

/* @implements ov2:020E50C0 ds trackMenuShowPictures */
void trackMenuShowPictures(TrackMenu *self)
{
    bgSetFlush(&self->pictures[0]);
    bgSetFlush(&self->pictures[1]);
}

/* @implements ov2:020E50E0 ds trackMenuPageOut */
void trackMenuPageOut(TrackMenu *self)
{
    menuPagesPageOut(self);
    self->control();
}

/* @implements ov2:020E50F4 ds trackMenuSlideOut */
void trackMenuSlideOut(TrackMenu *self)
{
    menuPageSlideOut(self);
    self->control();
}

/* @implements ov2:020E5108 ds trackMenuFadeOut */
void trackMenuFadeOut(TrackMenu *self)
{
    menuPageFadeOut(self);
    self->control();
}

/* @implements ov2:020E511C ds trackMenuUpdateTracks */
void trackMenuUpdateTracks(TrackMenu *self)
{
    trackListUpdate(&self->list);
    bgSetScroll(&self->pictures[0], 0, 0);
    bgSetScroll(&self->pictures[1], 0, 0);
}

/* @implements ov2:020E514C ds trackMenuLeaveTracks */
void trackMenuLeaveTracks(TrackMenu *self)
{
    trackListEmpty(&self->list);
}

/* @implements ov2:020E515C ds trackMenuChoose
   a track is taken: its name is said; a race goes on to the vehicle, a time trial and the list without times to the
   next screen */
void trackMenuChoose(TrackMenu *self)
{
    if (!self->list.locked[gLastListTrack]) {
        soundPlaySimple(trackListGetItem(&self->list, gLastListTrack)->sound, 0x1000, 3, 0);
        self->list.done = TRUE;
        if (self->list.showTimes) {
            if (!gCoinRace) {
                self->fadePages = TRUE;
                self->nextPage = PAGE_VEHICLE;
                menuPageSetState(self, trackMenuStates[1]);
            } else {
                gVehicle = trackGetFirstVehicle(gLastListTrack);
                self->next = trackListNextScreen(&self->list);
                menuPageSetState(self, trackMenuStates[4]);
            }
        } else {
            self->fadePages = FALSE;
            self->next = trackListNextScreen(&self->list);
            menuPageSetState(self, trackMenuStates[6]);
        }
    }
}

/* @implements ov2:020E521C ds trackListGetItem */
const TrackListItem *trackListGetItem(TrackList *self, s32 i)
{
    return &trackListKinds[self->kind].items[i];
}

/* @implements ov2:020E5230 ds trackListChoose
   what a list does with a chosen track when no menu does more */
void trackListChoose(TrackList *self)
{
    self->done = TRUE;
}

/* @implements ov2:020E5238 ds trackListCopyName
   the name of one who holds a record, from the archive, in memory of its own; nothing when it is not there */
char *trackListCopyName(void *archive, s32 id)
{
    u32 size;
    s32 n = saveDirFind(archive, id);
    u8 *data = NULL;
    char *copy;
    if (n != -1)
        data = savesReadFile(archive, n, &size);
    if (!data)
        return NULL;
    copy = (char *) heapAlloc(size, 0x2E);
    MI_CpuCopy8(data, copy, size);
    heapFree(saveDataGetFile(data));
    return copy;
}

/* @implements ov2:020E5280 ds trackListLoadNamesPlain */
void trackListLoadNamesPlain(void *archive, s32 track, s32 vehicle, char *names[][2])
{
    trackListLoadNames(archive, track, vehicle, names, NULL);
}

/* @implements ov2:020E5290 ds trackListLoadNames
   for each vehicle, or for one (3 is all), who holds the record of the race and of the lap */
void trackListLoadNames(void *archive, s32 track, s32 vehicle, char *names[][2], u16 *letters)
{
    for (s32 i = 0; i < 3; i++) {
        if (i == vehicle || vehicle == 3) {
            s32 race = recordsGetTotalLetterFrom(gRecords, track, i, gMirroredTracks, letters);
            s32 lap = recordsGetLapLetterFrom(gRecords, track, i, gMirroredTracks, letters);
            if (race != 0xFFFF)
                names[i][0] = trackListCopyName(archive, race);
            else
                names[i][0] = NULL;
            if (lap != 0xFFFF)
                names[i][1] = trackListCopyName(archive, lap);
            else
                names[i][1] = NULL;
        } else {
            names[i][0] = NULL;
            names[i][1] = NULL;
        }
    }
}

static inline void trackListReset(TrackList *self)
{
    s32 time;

    *(void **) self = vtTrackList;
    self->font = savesGetDir(1);
    for (s32 i = 0; i < 28; i++) {
        self->rows[i].frame = NULL;
        self->rows[i].picture = NULL;
        self->rows[i].vehicles[0] = NULL;
        self->rows[i].vehicles[1] = NULL;
        self->rows[i].vehicles[2] = NULL;
    }
    for (s32 i = 0; i < 2; i++) {
        for (s32 j = 0; j < 3; j++)
            self->names[j][i] = NULL;
    }
    self->title = NULL;
    for (time = 0; time < sizeof(self->times) / sizeof(self->times[0][0]); time++)
        (&self->times[0][0])[time] = NULL;
    self->captions[0] = NULL;
    self->captions[1] = NULL;
    self->scroll = 0;
    self->touches = 0;
    self->done = FALSE;
    self->snap = TRUE;
    self->selected = 0;
    if (!playersAreMany())
        trackListSetKind(self, 0);
}

/* @implements ov2:020E5328 ds trackListInit */
TrackList *trackListInit(TrackList *self)
{
    trackListReset(self);
    return self;
}

/* @implements ov2:020E53D0 ds trackListInit2 */
TrackList *trackListInit2(TrackList *self)
{
    trackListReset(self);
    return self;
}

/* @implements ov2:020E5478 ds trackListDestroy2 */
TrackList *trackListDestroy2(TrackList *self)
{
    *(void **) self = vtTrackList;
    saveDirFree(self->font);
    trackListEmpty(self);
    return self;
}

/* @implements ov2:020E5494 ds trackListDestroy */
TrackList *trackListDestroy(TrackList *self)
{
    *(void **) self = vtTrackList;
    saveDirFree(self->font);
    trackListEmpty(self);
    return self;
}

/* @implements ov2:020E54B0 ds trackListStart
   the frame round the chosen track, the rows, and with showTimes the words for the times on the other screen */
void trackListStart(TrackList *self, Menu *menu, s32 screen, _Bool showTimes)
{
    Text *text;
    self->menu = menu;
    self->screen = screen;
    self->showTimes = showTimes;
    self->active = FALSE;
    self->done = FALSE;
    if (showTimes)
        menuPageAddBack(self->menu, 1);
    self->scroller = (Scroller *) objectListMakeOwn(gObjects, 0xF5, 1, 0, 0, 0);
    self->cursor = menuPageAddIcon(self->menu, trackListKinds[self->kind].items[0].x << 12, trackListKinds[(u32) self->kind].items[0].y << 12, 0x786, 0x788, self->screen, 0x50);
    if (showTimes)
        self->plate = menuPageAddIcon(self->menu, 0x80000, 0x2C000, 0xE5B, 0xE5C, 1 - self->screen, 0x96);
    for (s32 i = 0; i < 28; i++) {
        self->rows[i].frame = NULL;
        self->rows[i].picture = NULL;
        self->rows[i].vehicles[0] = NULL;
        self->rows[i].vehicles[1] = NULL;
        self->rows[i].vehicles[2] = NULL;
    }
    self->scroll = (0x60 - trackListGetItem(self, self->selected)->y) << 2;
    trackListScroll(self, 0);
    if (showTimes) {
        text = (Text *) objectListMakeOwn(gObjects, 0x129, 4, 0x32000, 0x40000, 0);
        menuButtonSetProgress(text, &self->menu->layer);
        menuLabelSetText(text, textGet(0x98F, 0), 2, 0);
        slideSet(&text->colour, 0, 0, 0);
        self->captions[0] = text;

        text = (Text *) objectListMakeOwn(gObjects, 0x129, 4, 0x32000, 0x7A000, 0);
        menuButtonSetProgress(text, &self->menu->layer);
        menuLabelSetText(text, textGet(0x990, 0), 2, 0);
        slideSet(&text->colour, 0, 0, 0);
        self->captions[1] = text;

        self->mirrorWidth = 0;
        if (gMirroredTracks) {
            text = (Text *) objectListMakeOwn(gObjects, 0x129, 4, 0x80000, 0xB4000, 0);
            menuButtonSetProgress(text, &self->menu->layer);
            menuLabelSetText(text, textGet(0x10CF, 0), 2, 0);
            slideSet(&text->colour, 0, 0, 0);
            self->mirrorText = text;
            self->mirrorWidth = menuLabelGetWidth(text) << 12;
        }
        saveReadInitials(self->letters);
    }
    trackListShowTimes(self);
}

/* @implements ov2:020E56BC ds trackListUpdate */
void trackListUpdate(TrackList *self)
{
    if (self->active && !self->done)
        trackListControl(self);
    trackListScroll(self, -(((ListScroller *) self->scroller)->speed * 0x500) >> 10);
    trackListSnap(self);
    trackListMoveCursor(self);
}

/* @implements ov2:020E5700 ds trackListUpdateShared
   the same for the menu of several players, where the list stays up after the choice, without its arrows */
void trackListUpdateShared(TrackList *self)
{
    if (self->active && !self->done)
        trackListControl(self);
    if (!self->done) {
        trackListScroll(self, -(((ListScroller *) self->scroller)->speed * 0x500) >> 10);
        if (self->cursor) {
            trackListSnap(self);
            trackListMoveCursor(self);
        }
    } else if (self->scroller) {
        spriteSetFlags(((ListScroller *) self->scroller)->arrows[0], 0x40);
        spriteSetFlags(((ListScroller *) self->scroller)->arrows[1], 0x40);
    }
}

/* @implements ov2:020E5778 ds trackListEmpty */
void trackListEmpty(TrackList *self)
{
    menuIconPointerRelease(&self->plate);
    menuIconPointerRelease(&self->cursor);
    menuLabelPointerRelease(&self->captions[1]);
    menuLabelPointerRelease(&self->captions[0]);
    for (s32 i = 0; i < sizeof(self->times) / sizeof(self->times[0][0]); i++)
        menuLabelPointerRelease(&(&self->times[0][0])[i]);
    for (s32 i = 0; i < sizeof(self->timeLabels) / sizeof(self->timeLabels[0][0]); i++)
        menuIconPointerRelease(&(&self->timeLabels[0][0])[i]);
    for (s32 i = 0; i < sizeof(self->medals) / sizeof(self->medals[0]); i++)
        menuIconPointerRelease(&self->medals[i]);
    for (s32 i = 0; i < 3; i++) {
        for (s32 j = 0; j < 2; j++)
            spriteRemoveIn(&self->nameSprites[i][j]);
    }
    menuLabelPointerRelease(&self->title);
    if (self->scroller) {
        objectKill(self->scroller);
        self->scroller = NULL;
    }
    for (s32 i = 0; i < 28; i++) {
        spriteRemoveIn(&self->rows[i].frame);
        spriteRemoveIn(&self->rows[i].picture);
        spriteRemoveIn(&self->rows[i].vehicles[0]);
        spriteRemoveIn(&self->rows[i].vehicles[1]);
        spriteRemoveIn(&self->rows[i].vehicles[2]);
    }
}

#pragma optimize_for_size off

}
