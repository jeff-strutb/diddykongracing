/* coursemap.cpp: the map of the course on the lower screen. There are two of it: 0 shows the whole course, 1 is a second
   picture with markers that never go away. Two points of the course, given among its objects, tell where they lie on
   each picture; from them come the turn and the scale that bring any place of the world on the map. Markers share
   pictures, follow their objects, and may turn with them, pulse, or stay at the border when their object is outside. */
#include "ds.h"
#include "nitro.h"
#include "coursemap.h"

extern "C" {

struct MapSprite {
    virtual void destroy();
    virtual void del();
    virtual void measure(s32 *x, s32 *y, s32 *width, s32 *height);
    virtual void moveTo(fx32 x, fx32 y);
    virtual void remove();                      /* +10 */
};

/* an object that marks a place of the course and the place on the pictures that belongs to it */
typedef struct { u8 pad00[8]; fx32 x, y, z; MapPoint onMap[2]; } MapPlace;
typedef enum { MAP_WHOLE, MAP_CLOSE } MapWhich;

static inline s32 mapAbs(s32 x)
{
    return (x ^ (x >> 31)) - (x >> 31);
}

#define MAP_LEFT (-20)
#define MAP_RIGHT 276
#define MAP_TOP (-20)
#define MAP_BOTTOM 212
#define EDGE_LEFT 12
#define EDGE_RIGHT 244
#define EDGE_TOP 12
#define EDGE_BOTTOM 180

#define AT_LEAST_0(x) ((x) > 0 ? (x) : 0)
#define RAD_TO_INDEX(a) ((u16) (((s64) (a) * 0x28BE60DB9391LL + 0x80000000000LL) >> 44))

extern CourseMap *courseMap;                   /* the map now */
extern const MapDraw mapDraws[3];             /* at first, and for each map */

fx32 fxStep(fx32 now, fx32 to, fx32 step);
void placedGetRot(MapObject *self, s32 *x, s32 *y, s32 *z);
void bgSetInit(BackdropView *view);
void bgSetDestroy(BackdropView *view);
void bgSetLoad(BackdropView *view, BackdropInfo *info, s32 where);
void bgSetLoadNumber(BackdropView *view, s32 id, s32 where);
void bgSetScroll(BackdropView *view, s32 x, s32 y);
void bgSetClear(BackdropView *view);
void bgSetFlush(BackdropView *view);
MapPlace *spawnerFindFirst(void *objects, s32 type);
MapPlace *spawnerFindNext(void *objects);
fx32 fxWrap(fx32 x, fx32 from, fx32 to);
void spriteSetPriority(struct MapSprite *self, s32 priority);
void spriteDrawSizedAt(struct MapSprite *self, s32 x, s32 y, fx32 scaleX, fx32 scaleY, u16 angle, u32 flags);
void spriteListInit(void *sprites);
void spriteListDestroy(void *sprites);
void spriteListDraw(void *sprites);
void spriteListRemoveAll(void *sprites, s32 how);
struct MapSprite *spriteListAddAt(void *sprites, s32 image, s32 palette, s32 x, s32 y, s32 screen);
void *objectNewTagged(u32 size, s32 tag);
void objectFree(void *p);
void backdropLoad(s32 id, BackdropInfo *out);

void mapPlaceMarker(CourseMap *self, MapMarker *marker);
void mapDrawMarker(CourseMap *self, MapMarker *marker);
void mapHide(CourseMap *self);
void mapStart(CourseMap *self, s32 closeId, BackdropInfo *close, s32 wholeId, s32 where, void *objects);
void mapGetScroll(CourseMap *self, s32 *x, s32 *y);
void mapClear(CourseMap *self);
void mapFollow(CourseMap *self, MapObject *object, BOOL smooth);
void mapSetWhich(CourseMap *self, s32 which);
void mapClearPictures(CourseMap *self);
MapPicture *mapAddPicture(CourseMap *self, s32 image, s32 palette);
void mapRemovePicture(CourseMap *self, MapPicture *picture);
void mapDropUnused(CourseMap *self);
void pictureListAppend(MapPictureList *list, MapPicture *picture);
void pictureListRemove(MapPictureList *list, MapPicture *picture);
void pictureListClear(MapPictureList *list);
void markerListAppend(MapMarkerList *list, MapMarker *marker);
void markerListInsert(MapMarkerList *list, MapMarker *marker, MapMarker *before);
void markerListRemove(MapMarkerList *list, MapMarker *marker);
void markerListClear(MapMarkerList *list);
void markerListPrepend(MapMarkerList *list, MapMarker *marker);

void mapUpdateScroll(CourseMap *self, s32 which);

static inline MapMarker *newMarker(void)
{
    MapMarker *marker = (MapMarker *) objectNewTagged(sizeof(MapMarker), 0x1B);
    if (marker != NULL) {
        marker->next = NULL;
        marker->prev = NULL;
    }
    return marker;
}

static inline MapPicture *newPicture(void)
{
    MapPicture *picture = (MapPicture *) objectNewTagged(sizeof(MapPicture), 0x1B);
    if (picture != NULL)
        picture->next = NULL;
    return picture;
}

/* @implements main:020587BC ds mapInit */
CourseMap *mapInit(CourseMap *self)
{
    spriteListInit(&self->sprites);
    bgSetInit(&self->view);
    self->markers.head = NULL;
    self->markers.tail = NULL;
    self->markers.count = 0;
    self->fixedMarkers.head = NULL;
    self->fixedMarkers.tail = NULL;
    self->fixedMarkers.count = 0;
    self->pictures.head = NULL;
    self->pictures.tail = NULL;
    for (s32 i = 0; i < 2; i++) {
        self->scroll[i].x = 0;
        self->scroll[i].y = 0;
        self->step[i].x = 0;
        self->step[i].y = 0;
    }
    courseMap = self;
    self->at.x = 0;
    self->at.y = 0;
    self->which = 0;
    self->draw = mapDraws[0];
    self->followedBefore = NULL;
    self->followed = NULL;
    self->shown = FALSE;
    self->growing = FALSE;
    self->pulse = FX_ONE;
    self->pulseMost = 0x1266;
    self->pulseLeast = 0xD9A;
    self->pulseStep = 0x19A;
    self->markersShown = TRUE;
    return self;
}

/* @implements main:0205889C ds mapDestroy */
CourseMap *mapDestroy(CourseMap *self)
{
    mapClear(self);
    courseMap = NULL;
    pictureListClear(&self->pictures);
    markerListClear(&self->fixedMarkers);
    markerListClear(&self->markers);
    bgSetDestroy(&self->view);
    spriteListDestroy(&self->sprites);
    return self;
}

/* @implements main:020588D8 ds mapFindMarker
   the marker of an object: in the list 1 or else 0, and there the one held at the border or the other one */
MapMarker *mapFindMarker(CourseMap *self, MapObject *object, s32 list, BOOL atEdge)
{
    MapMarkerList *markers = &self->markers;
    if (list == 1)
        markers = &self->fixedMarkers;
    for (MapMarker *marker = markers->head; marker != NULL; marker = marker->next) {
        if (marker->object == object) {
            if (atEdge && marker->kind == MARKER_AT_EDGE)
                return marker;
            if (!atEdge && marker->kind != MARKER_AT_EDGE)
                return marker;
        }
    }
    return NULL;
}

/* @implements main:02058914 ds mapScreenToMap
   either may be left out */
void mapScreenToMap(CourseMap *self, s32 *x, s32 *y)
{
    if (x != NULL)
        *x += self->scroll[self->which].x;
    if (y != NULL)
        *y += self->scroll[self->which].y;
}

/* @implements main:0205894C ds mapToWorld
   the place in the world of a point of the map, at height 0 */
void mapToWorld(CourseMap *self, s32 x, s32 y, Vec *out)
{
    fx32 across, down, worldX, worldZ;

    y -= self->origin[self->which].y;
    across = FX_Div((x - self->origin[self->which].x) << 12, self->fit[self->which].scaleX);
    FX_DivAsync(y << 12, self->fit[self->which].scaleY);
    worldX = FX_MulFunc(self->fit[self->which].backCos, across);
    worldZ = FX_MulFunc(self->fit[self->which].backSin, across);
    down = FX_GetDivResult();
    worldX -= FX_MulFunc(self->fit[self->which].backSin, down);
    worldZ += FX_MulFunc(self->fit[self->which].backCos, down);
    worldZ += self->worldZ;
    worldX += self->worldX;
    out->x = worldX;
    out->y = 0;
    out->z = worldZ;
}

/* @implements main:02058A14 ds mapFromWorld */
void mapFromWorld(CourseMap *self, Vec *at, s32 *x, s32 *y)
{
    fx32 dx = at->x - self->worldX;
    fx32 dz = at->z - self->worldZ;
    fx32 across = FX_MulFunc(self->fit[self->which].cos, dx) - FX_MulFunc(self->fit[self->which].sin, dz);
    fx32 down = FX_MulFunc(self->fit[self->which].sin, dx) + FX_MulFunc(self->fit[self->which].cos, dz);
    s32 mapX = FX_MulFunc(across, self->fit[self->which].scaleX) >> 12;
    s32 mapY = FX_MulFunc(down, self->fit[self->which].scaleY) >> 12;

    mapY += self->origin[self->which].y;
    mapX += self->origin[self->which].x;
    *x = mapX;
    *y = mapY;
}

/* @implements main:02058AE8 ds mapTurnAngle
   an angle in the world, 4096 to a turn, as an angle on the map; an angle of a turn or more stays as it is, since
   the result of the second call is not taken */
u16 mapTurnAngle(CourseMap *self, fx32 turns)
{
    fx32 at = turns + self->fit[self->which].turns;

    if (at & 0x80000000)
        at = fxWrap(at, -FX_ONE, 0) + FX_ONE;
    else
        fxWrap(at, 0, FX_ONE);
    return FX_MulFunc(at, 0xFFFF000) >> 12;
}

/* @implements main:02058B34 ds mapTurnDegrees */
u16 mapTurnDegrees(CourseMap *self, fx32 degrees)
{
    return mapTurnAngle(self, FX_MulFunc(degrees, 0xB));
}

/* @implements main:02058B4C ds mapTurnHeading
   a heading has 16 times as many steps to a turn, and goes the other way round */
u16 mapTurnHeading(CourseMap *self, s32 heading)
{
    return mapTurnAngle(self, FX_MulFunc(-heading, 0x10));
}

/* @implements main:02058B64 ds mapUpdate */
void mapUpdate(CourseMap *self)
{
    mapUpdateScroll(self, 0);
    if (self->shown) {
        if (self->growing) {
            self->pulse = fxStep(self->pulse, self->pulseMost, self->pulseStep);
            if (self->pulse == self->pulseMost)
                self->growing = FALSE;
        } else {
            self->pulse = fxStep(self->pulse, self->pulseLeast, self->pulseStep);
            if (self->pulse == self->pulseLeast)
                self->growing = TRUE;
        }
        (self->*self->draw)();
        bgSetScroll(&self->view, self->scroll[self->which].x, self->scroll[self->which].y);
    }
    mapDropUnused(self);
    spriteListDraw(&self->sprites);
}

/* @implements main:02058C1C ds mapUpdateScroll
   the map follows its marker once this is more than 8 points off the middle */
void mapUpdateScroll(CourseMap *self, s32 which)
{
    s32 dx, dy;

    self->wasAt.x = self->at.x;
    self->wasAt.y = self->at.y;
    if (self->followed != NULL) {
        s32 kept = self->which;
        self->which = which;
        mapFromWorld(self, &self->followed->object->pos, &self->at.x, &self->at.y);
        self->which = kept;
    }
    dx = self->wasAt.x - self->at.x;
    dy = self->wasAt.y - self->at.y;
    if (dx > 8)
        self->at.x += dx - 8;
    if (dx < -8)
        self->at.x += dx + 8;
    if (dy > 8)
        self->at.y += dy - 8;
    if (dy < -8)
        self->at.y += dy + 8;
    self->step[which].x = self->scroll[which].x;
    self->step[which].y = self->scroll[which].y;
    self->scroll[which].x = AT_LEAST_0(self->at.x - 128);
    self->scroll[which].y = AT_LEAST_0(self->at.y - 96);
    self->step[which].x -= self->scroll[which].x;
    self->step[which].y -= self->scroll[which].y;
}

/* @implements main:02058D30 ds mapDrawFixed
   draws the second map's markers */
void mapDrawFixed(CourseMap *self)
{
    if (self->markersShown) {
        for (MapMarker *marker = self->fixedMarkers.head; marker != NULL; marker = marker->next) {
            mapPlaceMarker(self, marker);
            if (marker->x > MAP_LEFT && marker->x < MAP_RIGHT && marker->y > MAP_TOP && marker->y < MAP_BOTTOM)
                mapDrawMarker(self, marker);
        }
    }
}

/* @implements main:02058D80 ds mapDrawMarkers
   draws the first map's markers */
void mapDrawMarkers(CourseMap *self)
{
    if (self->markersShown) {
        for (MapMarker *marker = self->markers.head; marker != NULL; marker = marker->next) {
            mapPlaceMarker(self, marker);
            if (marker->x > MAP_LEFT && marker->x < MAP_RIGHT && marker->y > MAP_TOP && marker->y < MAP_BOTTOM)
                mapDrawMarker(self, marker);
        }
    }
}

/* @implements main:02058DD0 ds mapPlaceMarker
   where a marker stands on the screen and how it is turned; one held at the border is an arrow that points outwards, and
   is not seen while its object is on the map */
void mapPlaceMarker(CourseMap *self, MapMarker *marker)
{
    if (marker->moves) {
        mapFromWorld(self, &marker->object->pos, &marker->x, &marker->y);
        marker->x -= self->scroll[self->which].x;
        marker->y -= self->scroll[self->which].y;
        if (marker->kind == MARKER_AT_EDGE) {
            if (marker->y < EDGE_TOP) {
                marker->y = EDGE_TOP;
                if (marker->x < EDGE_LEFT) {
                    marker->x = EDGE_LEFT;
                    marker->angle = 0xE000;
                } else if (marker->x > EDGE_RIGHT) {
                    marker->x = EDGE_RIGHT;
                    marker->angle = 0x2000;
                } else {
                    marker->angle = 0;
                }
            } else if (marker->y > EDGE_BOTTOM) {
                marker->y = EDGE_BOTTOM;
                if (marker->x < EDGE_LEFT) {
                    marker->x = EDGE_LEFT;
                    marker->angle = 0xA000;
                } else if (marker->x > EDGE_RIGHT) {
                    marker->x = EDGE_RIGHT;
                    marker->angle = 0x6000;
                } else {
                    marker->angle = 0x8000;
                }
            } else if (marker->x < EDGE_LEFT) {
                marker->x = EDGE_LEFT;
                marker->angle = 0xC000;
            } else if (marker->x > EDGE_RIGHT) {
                marker->x = EDGE_RIGHT;
                marker->angle = 0x4000;
            } else {
                marker->x = -48;
                marker->y = -48;
            }
        }
    } else {
        marker->x += self->step[self->which].x;
        marker->y += self->step[self->which].y;
    }
    if (marker->turns) {
        s32 x, y, z;
        u32 angle;

        placedGetRot(marker->object, &x, &y, &z);
        switch (marker->turnKind) {
        case TURN_NONE:
            break;
        case TURN_HEADING:
            marker->angle = mapTurnHeading(self, y);
            break;
        case TURN_HEADING_BACK:
            angle = mapTurnHeading(self, y) + 0x8000;
            if (angle > 0xFFFF)
                angle -= 0xFFFF;
            marker->angle = angle;
            break;
        case TURN_DEGREES:
            marker->angle = mapTurnDegrees(self, y);
            break;
        case TURN_WHOLE:
            marker->angle = mapTurnAngle(self, y);
            break;
        }
    }
}

/* @implements main:02058F40 ds mapDrawMarker */
void mapDrawMarker(CourseMap *self, MapMarker *marker)
{
    MapPicture *picture = marker->picture;
    fx32 scaleX, scaleY;

    if (picture->sprite == NULL) {
        picture->sprite = spriteListAddAt(&self->sprites, picture->image, picture->palette, -48, -48, 1);
        spriteSetPriority(picture->sprite, 2);
    }
    scaleX = marker->scaleX;
    scaleY = marker->scaleY;
    if (marker->pulses) {
        scaleX = FX_MulFunc(scaleX, self->pulse);
        scaleY = FX_MulFunc(marker->scaleY, self->pulse);
    }
    spriteDrawSizedAt(picture->sprite, marker->x, marker->y, scaleX, scaleY, marker->angle, 0);
    picture->drawn++;
}

/* @implements main:02058FB4 ds mapInsertMarker
   before the first one that lies less deep */
void mapInsertMarker(CourseMap *self, MapMarker *marker, s32 list)
{
    MapMarkerList *markers = &self->markers;
    MapMarker *at;

    if (list == 1)
        markers = &self->fixedMarkers;
    at = markers->head;
    if (at == NULL) {
        markerListAppend(markers, marker);
        return;
    }
    for (; at != NULL; at = at->next) {
        if (at->depth < marker->depth) {
            markerListInsert(markers, marker, at);
            return;
        }
    }
    markerListAppend(markers, marker);
}

/* @implements main:02058FF0 ds mapSortMarkers
   brings the least deep to the front; it never ends for a list without markers */
void mapSortMarkers(CourseMap *self, s32 list)
{
    MapMarkerList *markers = NULL;

    switch (list) {
    case 0:
        markers = &self->markers;
        break;
    case 1:
        markers = &self->fixedMarkers;
        break;
    }
    for (;;) {
        for (MapMarker *marker = markers->head; marker != NULL;) {
            MapMarker *next = marker->next;
            if (next == NULL)
                return;
            if (next->depth < marker->depth) {
                markerListRemove(markers, next);
                markerListInsert(markers, next, marker);
                break;
            }
            marker = next;
        }
    }
}

/* @implements main:0205903C ds mapShow */
void mapShow(CourseMap *self)
{
    if (!self->shown) {
        switch (self->which) {
        case 0:
            bgSetLoadNumber(&self->view, self->wholeId, self->where);
            break;
        case 1:
            bgSetLoad(&self->view, &self->close, self->where);
            break;
        }
        self->shown = TRUE;
    }
}

/* @implements main:02059078 ds mapHide */
void mapHide(CourseMap *self)
{
    if (self->shown) {
        bgSetClear(&self->view);
        self->shown = FALSE;
    }
}

/* @implements main:02059090 ds mapFit
   the turn and scale by which the two known places of the course come to lie on their points of a map */
void mapFit(CourseMap *self, s32 which)
{
    fx32 down;
    fx32 dx = self->cornerX - self->worldX;
    fx32 dz = self->cornerZ - self->worldZ;
    s32 mapDx = self->corner[which].x - self->origin[which].x;
    s32 mapDy = self->corner[which].y - self->origin[which].y;
    fx16 worldAngle = FX_Atan2(dz, dx);
    fx16 mapAngle = FX_Atan2(mapDy << 12, mapDx << 12);
    fx32 across;

    self->fit[which].angle = mapAngle - worldAngle;
    self->fit[which].cos = FX_CosIdx(RAD_TO_INDEX(self->fit[which].angle));
    self->fit[which].sin = FX_SinIdx(RAD_TO_INDEX(self->fit[which].angle));
    self->fit[which].backCos = FX_CosIdx(RAD_TO_INDEX(worldAngle - mapAngle));
    self->fit[which].backSin = FX_SinIdx(RAD_TO_INDEX(worldAngle - mapAngle));
    self->fit[which].turns = FX_Div(self->fit[which].angle, 0x6488);
    across = FX_MulFunc(self->fit[which].cos, dx) - FX_MulFunc(self->fit[which].sin, dz);
    down = FX_MulFunc(self->fit[which].sin, dx) + FX_MulFunc(self->fit[which].cos, dz);
    s32 wideOnMap = mapAbs(mapDx);
    s32 highOnMap = mapAbs(mapDy);
    fx32 wide = mapAbs(across);
    fx32 high = mapAbs(down);
    self->fit[which].scaleX = FX_Div(wideOnMap << 12, wide);
    self->fit[which].scaleY = FX_Div(highOnMap << 12, high);
    if (self->fit[which].scaleX == 0 || self->fit[which].scaleY == 0) {
        self->fit[which].scaleX = 0x8ACD;
        self->fit[which].scaleY = 0x8ACD;
    }
}

/* @implements main:02059250 ds mapStart
   the backgrounds of both maps, 0 where there is none, and the objects of the course with the two known places */
void mapStart(CourseMap *self, s32 closeId, BackdropInfo *close, s32 wholeId, s32 where, void *objects)
{
    MapPlace *place;

    self->closeId = closeId;
    self->wholeId = wholeId;
    self->where = where;
    if (self->closeId != 0) {
        if (close != NULL)
            self->close = *close;
        else
            backdropLoad(self->closeId, &self->close);
    }
    place = spawnerFindFirst(objects, 0x6B);
    self->worldX = place->x;
    self->worldZ = place->z;
    self->origin[0].x = place->onMap[0].x;
    self->origin[0].y = place->onMap[0].y;
    self->origin[1].x = place->onMap[1].x;
    self->origin[1].y = place->onMap[1].y;
    place = spawnerFindNext(objects);
    self->cornerX = place->x;
    self->cornerZ = place->z;
    self->corner[0].x = place->onMap[0].x;
    self->corner[0].y = place->onMap[0].y;
    self->corner[1].x = place->onMap[1].x;
    self->corner[1].y = place->onMap[1].y;
    if (self->wholeId != 0)
        mapFit(self, 0);
    else
        mapSetWhich(self, 1);
    if (self->closeId != 0)
        mapFit(self, 1);
}

/* @implements main:02059318 ds mapStartById */
void mapStartById(CourseMap *self, s32 closeId, s32 wholeId, s32 where, void *objects)
{
    mapStart(self, closeId, NULL, wholeId, where, objects);
}

/* @implements main:02059330 ds mapUpdateBackground
   after a change of the map the other background is loaded */
void mapUpdateBackground(CourseMap *self)
{
    MapWhich before = (MapWhich) self->whichBefore;
    MapWhich which = (MapWhich) self->which;

    if (before != which) {
        self->whichBefore = which;
        if (self->shown) {
            mapHide(self);
            mapShow(self);
        }
    } else if (self->shown) {
        bgSetFlush(&self->view);
    }
}

/* @implements main:02059368 ds mapSetScroll */
void mapSetScroll(CourseMap *self, s32 x, s32 y)
{
    self->scroll[self->which].x = x;
    self->scroll[self->which].y = y;
}

/* @implements main:02059388 ds mapGetScroll */
void mapGetScroll(CourseMap *self, s32 *x, s32 *y)
{
    *x = self->scroll[self->which].x;
    *y = self->scroll[self->which].y;
}

/* @implements main:020593AC ds mapAddMarker
   does nothing when the object has such a marker; the depth goes by the kind, then by the height of the object */
void mapAddMarker(CourseMap *self, MapObject *object, s32 image, s32 palette, s32 turnKind, s32 kind)
{
    MapMarker *marker;
    fx32 depth;

    if (mapFindMarker(self, object, 0, kind == MARKER_AT_EDGE ? TRUE : FALSE) != NULL)
        return;
    marker = newMarker();
    marker->kind = kind;
    marker->object = object;
    marker->picture = mapAddPicture(self, image, palette);
    marker->angle = 0;
    marker->scaleX = FX_ONE;
    marker->scaleY = FX_ONE;
    marker->unread = 0x7FFFFFFF;
    marker->turnKind = turnKind;
    marker->moves = TRUE;
    marker->turns = TRUE;
    if (turnKind == TURN_NONE)
        marker->turns = FALSE;
    depth = object->pos.y + 0x6E000;
    switch (kind) {
    case 0:
    case 1:
        marker->depth = depth;
        break;
    case 2:
        marker->depth = depth + 0x294000;
        break;
    case 3:
        marker->depth = depth + 0xDC000;
        break;
    case MARKER_FOLLOWED:
    default:
        marker->depth = depth + 0x1B8000;
        break;
    }
    mapInsertMarker(self, marker, 0);
}

/* @implements main:02059468 ds mapAddFixedMarker */
void mapAddFixedMarker(CourseMap *self, MapObject *object, s32 image, s32 palette, u32 depth, s32 turnKind)
{
    MapMarker *marker;

    if (mapFindMarker(self, object, 1, FALSE) != NULL)
        return;
    marker = newMarker();
    marker->kind = MARKER_FIXED;
    marker->object = object;
    marker->picture = mapAddPicture(self, image, palette);
    marker->angle = 0;
    marker->scaleX = FX_ONE;
    marker->scaleY = FX_ONE;
    marker->moves = TRUE;
    marker->turns = TRUE;
    if (turnKind == TURN_NONE)
        marker->turns = FALSE;
    marker->turnKind = turnKind;
    marker->unread = 0x7FFFFFFF;
    marker->depth = depth;
    mapInsertMarker(self, marker, 1);
}

/* @implements main:020594D8 ds mapRemoveMarker */
void mapRemoveMarker(CourseMap *self, MapObject *object, BOOL atEdge)
{
    MapMarker *marker = mapFindMarker(self, object, 0, atEdge);

    if (marker != NULL) {
        if (marker == self->followed)
            self->followed = NULL;
        marker->picture->markers--;
        if (marker->picture->markers == 0)
            mapRemovePicture(self, marker->picture);
        markerListRemove(&self->markers, marker);
        objectFree(marker);
    }
}

/* @implements main:02059524 ds mapRemoveFixedMarker */
void mapRemoveFixedMarker(CourseMap *self, MapObject *object)
{
    MapMarker *marker = mapFindMarker(self, object, 1, FALSE);

    if (marker != NULL) {
        marker->picture->markers--;
        if (marker->picture->markers == 0)
            mapRemovePicture(self, marker->picture);
        markerListRemove(&self->fixedMarkers, marker);
        objectFree(marker);
    }
}

/* @implements main:0205955C ds mapClear
   the lists are emptied after their markers are given back, and read those once more */
void mapClear(CourseMap *self)
{
    MapMarker *marker, *old;

    marker = self->markers.head;
    while (marker != NULL) {
        old = marker;
        marker = marker->next;
        objectFree(old);
    }
    markerListClear(&self->markers);
    marker = self->fixedMarkers.head;
    while (marker != NULL) {
        old = marker;
        marker = marker->next;
        objectFree(old);
    }
    markerListClear(&self->fixedMarkers);
    mapClearPictures(self);
}

/* @implements main:020595A4 ds mapFollow
   the map moves with the marker of this object, and at once to it if not smooth */
void mapFollow(CourseMap *self, MapObject *object, BOOL smooth)
{
    self->followedBefore = self->followed;
    if (object != NULL) {
        self->followed = mapFindMarker(self, object, 0, FALSE);
        if (!smooth) {
            mapFromWorld(self, &self->followed->object->pos, &self->at.x, &self->at.y);
            self->wasAt.x = self->at.x;
            self->wasAt.y = self->at.y;
            self->scroll[0].x = AT_LEAST_0(self->at.x - 128);
            self->scroll[0].y = AT_LEAST_0(self->at.y - 96);
            self->step[0].x = 0;
            self->step[0].y = 0;
        }
    }
}

/* @implements main:02059634 ds mapCentre */
void mapCentre(CourseMap *self, s32 which, Vec *at)
{
    mapFromWorld(self, at, &self->at.x, &self->at.y);
    self->wasAt.x = self->at.x;
    self->wasAt.y = self->at.y;
    self->scroll[which].x = AT_LEAST_0(self->at.x - 128);
    self->scroll[which].y = AT_LEAST_0(self->at.y - 96);
    self->step[which].x = 0;
    self->step[which].y = 0;
}

/* @implements main:0205969C ds mapSetWhich
   -1 hides the map; a map without background is not chosen */
void mapSetWhich(CourseMap *self, s32 which)
{
    if (which == -1) {
        mapHide(self);
        return;
    }
    if (which == 0 && self->wholeId == 0)
        return;
    if (which == 1 && self->closeId == 0)
        return;
    self->whichBefore = self->which;
    self->which = which;
    switch (self->which) {
    case 0:
        self->draw = mapDraws[1];
        break;
    case 1:
        self->draw = mapDraws[2];
        break;
    }
}

/* @implements main:02059700 ds mapClearPictures */
void mapClearPictures(CourseMap *self)
{
    MapPicture *picture = self->pictures.head;

    while (picture != NULL) {
        MapPicture *old = picture;
        picture = picture->next;
        objectFree(old);
    }
    pictureListClear(&self->pictures);
    spriteListRemoveAll(&self->sprites, 1);
}

/* @implements main:0205972C ds mapAddPicture
   the one with this image if there is one, whatever its palette */
MapPicture *mapAddPicture(CourseMap *self, s32 image, s32 palette)
{
    MapPicture *picture;

    for (picture = self->pictures.head; picture != NULL; picture = picture->next) {
        if (picture->image == image) {
            picture->markers++;
            return picture;
        }
    }
    picture = newPicture();
    picture->image = image;
    picture->palette = palette;
    picture->sprite = NULL;
    picture->drawn = 0;
    picture->markers = 1;
    pictureListAppend(&self->pictures, picture);
    return picture;
}

/* @implements main:0205977C ds mapRemovePicture */
void mapRemovePicture(CourseMap *self, MapPicture *picture)
{
    if (picture->sprite != NULL)
        picture->sprite->remove();
    pictureListRemove(&self->pictures, picture);
    objectFree(picture);
}

/* @implements main:020597A0 ds mapDropUnused
   gives back the sprites of pictures that were not drawn in this frame */
void mapDropUnused(CourseMap *self)
{
    for (MapPicture *picture = self->pictures.head; picture != NULL; picture = picture->next) {
        if (picture->drawn == 0 && picture->sprite != NULL) {
            picture->sprite->remove();
            picture->sprite = NULL;
        }
        picture->drawn = 0;
    }
}

/* @implements main:020597CC ds mapForgetSprites */
void mapForgetSprites(CourseMap *self)
{
    for (MapPicture *picture = self->pictures.head; picture != NULL; picture = picture->next) {
        picture->drawn = 0;
        picture->sprite = NULL;
    }
    spriteListRemoveAll(&self->sprites, 1);
}

/* @implements main:020597EC ds mapObjectAt
   the first object whose marker lies within a square round a point of the screen */
MapObject *mapObjectAt(CourseMap *self, s32 x, s32 y, s32 reach)
{
    MapMarkerList *markers;

    if (self->which == 0)
        markers = &self->markers;
    else
        markers = &self->fixedMarkers;
    for (MapMarker *marker = markers->head; marker != NULL; marker = marker->next) {
        if (marker->x > MAP_LEFT && marker->x < MAP_RIGHT && marker->y > MAP_TOP && marker->y < MAP_BOTTOM) {
            s32 right = marker->x + reach;
            s32 top = marker->y - reach;
            s32 left = marker->x - reach;
            s32 bottom = marker->y + reach;
            if (x >= left && x <= right && y >= top && y <= bottom)
                return marker->object;
        }
    }
    return NULL;
}

/* @implements main:02059854 ds mapShowMarkers */
void mapShowMarkers(CourseMap *self, BOOL shown)
{
    self->markersShown = shown;
}

/* @implements main:0205985C ds mapAdd
   puts a marker for an object on the map there is; FALSE without a map */
BOOL mapAdd(MapObject *object, s32 image, s32 palette, s32 turnKind, s32 kind)
{
    if (courseMap != NULL) {
        mapAddMarker(courseMap, object, image, palette, turnKind, kind);
        if (kind == MARKER_FOLLOWED)
            mapFollow(courseMap, object, FALSE);
        return TRUE;
    }
    return FALSE;
}

/* @implements main:020598A0 ds mapAddFixed */
BOOL mapAddFixed(MapObject *object, s32 image, s32 palette, u32 depth, s32 turnKind)
{
    if (courseMap != NULL) {
        mapAddFixedMarker(courseMap, object, image, palette, depth, turnKind);
        return TRUE;
    }
    return FALSE;
}

/* @implements main:020598D4 ds mapAddAtEdge */
BOOL mapAddAtEdge(MapObject *object, s32 image, s32 palette)
{
    if (courseMap != NULL) {
        mapAddMarker(courseMap, object, image, palette, TURN_NONE, MARKER_AT_EDGE);
        return TRUE;
    }
    return FALSE;
}

/* @implements main:02059908 ds mapRemove */
BOOL mapRemove(MapObject *object)
{
    if (courseMap != NULL) {
        mapRemoveMarker(courseMap, object, FALSE);
        return TRUE;
    }
    return FALSE;
}

/* @implements main:02059928 ds mapRemoveFixed */
BOOL mapRemoveFixed(MapObject *object)
{
    if (courseMap != NULL) {
        mapRemoveFixedMarker(courseMap, object);
        return TRUE;
    }
    return FALSE;
}

/* @implements main:02059944 ds mapRemoveAtEdge */
BOOL mapRemoveAtEdge(MapObject *object)
{
    if (courseMap != NULL) {
        mapRemoveMarker(courseMap, object, TRUE);
        return TRUE;
    }
    return FALSE;
}

/* @implements main:02059964 ds mapGet */
CourseMap *mapGet(void)
{
    return courseMap;
}

/* @implements main:02059970 ds mapChoose */
void mapChoose(s32 which)
{
    mapSetWhich(courseMap, which);
}

/* @implements main:02059984 ds mapOnScreen
   the point of the screen where a place of the world lies on the map */
void mapOnScreen(Vec *at, MapPoint *out)
{
    s32 x, y;

    mapFromWorld(courseMap, at, &out->x, &out->y);
    mapGetScroll(courseMap, &x, &y);
    out->x -= x;
    out->y -= y;
}

/* @implements main:020599C0 ds pictureListAppend */
void pictureListAppend(MapPictureList *list, MapPicture *picture)
{
    if (list->tail != NULL)
        list->tail->next = picture;
    else
        list->head = picture;
    list->tail = picture;
}

/* @implements main:020599D0 ds pictureListRemove */
void pictureListRemove(MapPictureList *list, MapPicture *picture)
{
    MapPicture *tail = list->tail;
    MapPicture *at = list->head;

    if (at == tail) {
        list->head = NULL;
        list->tail = NULL;
    } else if (at == picture) {
        list->head = picture->next;
    } else if (tail == picture) {
        list->tail = list->head;
        while (list->tail->next != picture)
            list->tail = list->tail->next;
        list->tail->next = NULL;
    } else {
        while (at->next != picture)
            at = at->next;
        at->next = picture->next;
    }
    picture->next = NULL;
}

/* @implements main:02059A20 ds pictureListClear */
void pictureListClear(MapPictureList *list)
{
    while (list->head != NULL)
        pictureListRemove(list, list->head);
}

/* @implements main:02059A38 ds markerListAppend */
void markerListAppend(MapMarkerList *list, MapMarker *marker)
{
    if (list->tail != NULL) {
        marker->prev = list->tail;
        list->tail->next = marker;
    } else {
        list->head = marker;
    }
    list->tail = marker;
    list->count++;
}

/* @implements main:02059A54 ds markerListInsert */
void markerListInsert(MapMarkerList *list, MapMarker *marker, MapMarker *before)
{
    MapMarker *prev;

    if (before == NULL) {
        markerListPrepend(list, marker);
        return;
    }
    prev = before->prev;
    if (prev == NULL) {
        markerListPrepend(list, marker);
        return;
    }
    prev->next = marker;
    before->prev = marker;
    marker->prev = prev;
    marker->next = before;
    list->count++;
}

/* @implements main:02059A80 ds markerListRemove */
void markerListRemove(MapMarkerList *list, MapMarker *marker)
{
    if (list->head == list->tail) {
        list->head = NULL;
        list->tail = NULL;
    } else if (list->head == marker) {
        list->head = marker->next;
        list->head->prev = NULL;
    } else if (list->tail == marker) {
        MapMarker *prev = marker->prev;
        list->tail = prev;
        prev->next = NULL;
    } else {
        MapMarker *prev = marker->prev;
        MapMarker *next = marker->next;
        prev->next = next;
        next->prev = prev;
    }
    marker->next = NULL;
    marker->prev = NULL;
    list->count--;
}

/* @implements main:02059AC4 ds markerListClear */
void markerListClear(MapMarkerList *list)
{
    while (list->head != NULL)
        markerListRemove(list, list->head);
}

/* @implements main:02059ADC ds markerListPrepend */
void markerListPrepend(MapMarkerList *list, MapMarker *marker)
{
    if (list->head != NULL) {
        marker->next = list->head;
        list->head->prev = marker;
    } else {
        list->tail = marker;
    }
    list->head = marker;
    list->count++;
}

}
