/* nametags.cpp: the names over the other racers in a race with friends. Up to eight tags follow the racers on the upper
   screen; only the two nearest that can be seen are shown, each beside its racer, with a line from one to the other.
   The lines are drawn by an item of the scene of their own. */
#include "ds.h"
#include "nitro.h"
#include "menuparts.h"
#include "scene.h"

#define NAME_TAGS 8
#define NAME_TAGS_SHOWN 2
#define NAME_TAG_DELAY 30                       /* frames it must be in sight before it comes */
#define NAME_TAG_PLACES 6

typedef struct { u8 pad00[0x20]; Vec pos; } TagRacer;

typedef struct {
    const u16 *name;                            /* 00 */
    u8 used;                                    /* 04 */
    u8 onScreen;                                /* 05 */
    u8 closed;                                  /* 06 */
    u8 visible;                                 /* 07: nothing of the track stands between */
    Sprite *text;                               /* 08 */
    Sprite *icon;                               /* 0C */
    s16 iconCell;                               /* 10 */
    s16 wait;                                   /* 12 */
    TagRacer *racer;                            /* 14 */
    fx32 height;                                /* 18: of the point over the racer */
    s32 x, y;                                   /* 1C: that point on the screen */
    fx32 depth;                                 /* 24 */
    s32 textX, textY;                           /* 28 */
    s32 onLeft;                                 /* 30 */
    s32 place;                                  /* 34: in nameTagPlaces, 0 none yet */
} NameTag;                                      /* 38 */

typedef struct { u8 hidden, count; u8 pad02[14]; SceneItem lines; } NameTagState;
typedef struct { s32 x, y; } NameTagPlace;
typedef struct { u8 pad00[0x28]; Vec eye; } TagCamera;

extern "C" {

extern NameTagState gNameTagState;
extern NameTag gNameTags[NAME_TAGS];
extern const u8 nameTagsAreUsed;
extern NameTagPlace nameTagPlaces[NAME_TAG_PLACES + 1];
extern u32 gFrame;                          /* frames */
extern TagCamera *gCameras;
extern Scene *gGround;
extern void *gTrack;                        /* the ground of the track */

s32 assetFind(s32 asset);
s32 spansMeet(s32 left, s32 top, s32 right, s32 bottom, s32 left2, s32 top2, s32 right2, s32 bottom2);
s32 projectToScreen(const Mtx43 *view, const Mtx44 *projection, const Vec *point, s32 *screen, s32 a, s32 b);
void sceneAdd(Scene *scene, SceneItem *item, s32 priority);
void sceneRemove(Scene *scene, SceneItem *item);
void looseListVtx16(GXDLInfo *list, fx16 x, fx16 y, fx16 z);
void looseListVtxXY(GXDLInfo *list, fx16 x, fx16 y);
void drawListBegin(GXDLInfo *list);
void drawListEnd(GXDLInfo *list);
s32 areaTreeIsClear(void *tree, const Vec *from, const Vec *to);

/* @implements main:0204E8D0 ds nameTagInit */
NameTag *nameTagInit(NameTag *self)
{
    self->used = FALSE;
    self->text = NULL;
    self->icon = NULL;
    self->closed = FALSE;
    self->visible = TRUE;
    self->wait = 0;
    return self;
}

/* @implements main:0204E8E4 ds nameTagDestroy */
NameTag *nameTagDestroy(NameTag *self)
{
    return self;
}

/* @implements main:0204E8E8 ds nameTagOpen */
void nameTagOpen(NameTag *self, const u16 *name, TagRacer *racer, s32 icon, fx32 height)
{
    self->used = TRUE;
    self->text = NULL;
    self->icon = NULL;
    self->name = name;
    self->racer = racer;
    self->height = height;
    self->place = 0;
    self->closed = FALSE;
    self->visible = TRUE;
    self->closed = FALSE;
    if (icon != 0 && assetFind(icon)) {
        self->iconCell = icon;
    } else {
        self->iconCell = 0;
    }
}

/* @implements main:0204E928 ds nameTagClose */
void nameTagClose(NameTag *self)
{
    SPRITE_DROP(self->text)
    SPRITE_DROP(self->icon)
    self->closed = TRUE;
    self->used = FALSE;
}

/* @implements main:0204E958 ds nameTagHide
   or show it, once it was called for NAME_TAG_DELAY frames */
void nameTagHide(NameTag *self, s32 hide)
{
    if (hide) {
        self->wait = 0;
        SPRITE_DROP(self->text)
        SPRITE_DROP(self->icon)
        self->place = 0;
        self->visible = FALSE;
    } else if (self->text == NULL) {
        self->wait++;
        if (self->wait >= NAME_TAG_DELAY) {
            self->wait = NAME_TAG_DELAY;
            self->text = spriteListAddText(gSprites, self->name, 0, 0);
            spriteListSetOrder(gSprites, self->text, 0x96, 0);
            if (self->iconCell != 0) {
                self->icon = spriteListAdd(gSprites, self->iconCell, 0x61E, 0);
                spriteListSetOrder(gSprites, self->icon, 0x96, 0);
                spriteSetSize(self->icon, 0x800, 0x800, 0);
            }
        }
    }
}

/* @implements main:0204EA00 ds nameTagProject */
void nameTagProject(NameTag *self)
{
    Vec point;

    point = self->racer->pos;
    point.y += self->height;
    self->onScreen = projectToScreen(&gGround->view.matrix, gGround->projection, &point, &self->x, 0, 0);
    if (self->onScreen && !isNearMiddle(self->x, self->y, 0x80, 0x60, 0xB2, 0x74)) {
        self->onScreen = FALSE;
    }
}

static inline BOOL nameTagIsOpen(NameTag *self) { return self->text != NULL && !self->closed; }
static inline BOOL nameTagIsShown(NameTag *self) { return nameTagIsOpen(self) && self->visible == TRUE; }

/* @implements main:0204EA64 ds nameTagsOverlap */
s32 nameTagsOverlap(NameTag *a, NameTag *b)
{
    if (!nameTagIsShown(a) || !nameTagIsShown(b)) {
        return FALSE;
    }
    return spansMeet(a->textX, a->textY - 2, a->textX + a->text->width, a->textY + 15, b->textX, b->textY - 2,
                         b->textX + b->text->width, b->textY + 15);
}

/* @implements main:0204EADC ds nameTagMoveTo */
void nameTagMoveTo(NameTag *self, s32 x, s32 y)
{
    self->textX = x;
    self->textY = y;
}

/* @implements main:0204EAE4 ds nameTagSetPlace */
void nameTagSetPlace(NameTag *self, s32 place)
{
    self->onLeft = nameTagPlaces[place].x < 0 ? TRUE : FALSE;
    nameTagMoveTo(self, self->x + nameTagPlaces[place].x, self->y + nameTagPlaces[place].y);
}

/* @implements main:0204EB14 ds nameTagPlaceSprites */
void nameTagPlaceSprites(NameTag *self)
{
    if (self->text != NULL) {
        s32 width = self->text->width;
        s32 textX = 0;
        s32 iconX = width + 10;

        if (self->onLeft == TRUE) {
            textX = -width;
            iconX = -10 - width;
        }
        self->text->moveTo((self->textX + textX) << 12, (self->textY - 9) << 12);
        if (self->icon != NULL) {
            self->icon->moveTo((self->textX + iconX) << 12, (self->textY - 1) << 12);
        }
    }
}

/* @implements main:0204EB60 ds nameTagDrawLine
   from the racer to the name, and on under it */
void nameTagDrawLine(NameTag *self, GXDLInfo *list)
{
    if (self->used && nameTagIsShown(self)) {
        s32 end;
        s32 back;

        if (self->textX - self->x < 0) {
            end = -1 - self->text->width;
            back = 1;
        } else {
            end = self->text->width + 1;
            back = -1;
        }
        looseListVtx16(list, self->textX, self->textY, -0x6000);
        looseListVtxXY(list, self->x, self->y);
        looseListVtxXY(list, self->textX, self->textY);
        looseListVtxXY(list, self->textX + back, self->textY);
        looseListVtxXY(list, self->textX + end, self->textY);
        looseListVtxXY(list, self->textX + back, self->textY);
    }
}

/* @implements main:0204EC24 ds nameTagsInit */
void nameTagsInit(void)
{
    gNameTagState.count = 0;
    gNameTagState.hidden = FALSE;
    sceneAdd(gGround, &gNameTagState.lines, 4);
    gNameTagState.lines.flags |= 8;
}

/* @implements main:0204EC58 ds nameTagsDestroy */
void nameTagsDestroy(void)
{
    for (s32 i = 0; i < NAME_TAGS; i++) {
        if (gNameTags[i].used) {
            nameTagClose(&gNameTags[i]);
        }
    }
    sceneRemove(gGround, &gNameTagState.lines);
}

/* @implements main:0204EC8C ds nameTagsAdd */
void nameTagsAdd(const u16 *name, TagRacer *racer, s32 icon, fx32 height)
{
    for (s32 i = 0; i < NAME_TAGS; i++) {
        if (!gNameTags[i].used) {
            nameTagOpen(&gNameTags[i], name, racer, icon, height);
            gNameTagState.count++;
            return;
        }
    }
}

/* @implements main:0204ECD4 ds nameTagsRemove */
void nameTagsRemove(TagRacer *racer)
{
    if (gNameTagState.count != 0) {
        s32 i;
        s32 found = FALSE;

        for (i = 0; i < NAME_TAGS; i++) {
            if (gNameTags[i].used && gNameTags[i].racer == racer) {
                found = TRUE;
                break;
            }
        }
        if (found) {
            nameTagClose(&gNameTags[i]);
            gNameTagState.count--;
        }
    }
}

/* @implements main:0204ED20 ds nameTagsUpdate
   whether a racer can be seen is worked out for one of them in each frame. The third tag and those after it would look
   for a place that is free, but only two are ever shown */
void nameTagsUpdate(void)
{
    NameTag *shown[NAME_TAGS];
    s32 turn;
    s32 count;
    NameTag **next;

    if (gNameTagState.hidden || gNameTagState.count == 0) {
        return;
    }
    turn = gFrame & 7;
    s32 i = 0;
    count = 0;
    next = shown;
    for (; i < NAME_TAGS; i++) {
        NameTag *tag = &gNameTags[i];

        if (tag->used) {
            nameTagProject(tag);
            if (tag->onScreen && tag->depth > 0x4000 && tag->depth < 0x19000) {
                s32 visible;

                if (i == turn) {
                    Vec point = tag->racer->pos;

                    point.y += 0x666;
                    visible = areaTreeIsClear(gTrack, &gCameras->eye, &point);
                    tag->visible = visible;
                } else {
                    visible = tag->visible;
                }
                if (visible) {
                    *next++ = tag;
                    count++;
                } else {
                    nameTagHide(tag, TRUE);
                }
            } else {
                nameTagHide(tag, TRUE);
            }
        }
    }
    for (s32 i = 0; i < count - 1; i++) {
        s32 nearest = i;

        for (s32 j = i; j < count; j++) {
            if (shown[j]->depth < shown[nearest]->depth) {
                nearest = j;
            }
        }
        if (i != nearest) {
            NameTag *other = shown[i];

            shown[i] = shown[nearest];
            shown[nearest] = other;
        }
    }
    if (count > NAME_TAGS_SHOWN) {
        for (s32 i = NAME_TAGS_SHOWN; i < count; i++) {
            nameTagHide(shown[i], TRUE);
        }
        count = NAME_TAGS_SHOWN;
    }
    for (s32 i = 0; i < count; i++) {
        s32 full;
        s32 place;
        s32 hit;
        s32 placed = FALSE;

        full = FALSE;

        if (i < NAME_TAGS_SHOWN) {
            place = 1;
            if (count > 1) {
                s32 other = 0;

                if (i == 0) {
                    other = 1;
                }
                if (shown[i]->textX < shown[other]->textX) {
                    place = 2;
                }
            }
            placed = TRUE;
            nameTagSetPlace(shown[i], place);
        } else {
            place = shown[i]->place;
            while (!placed && !full) {
                if (place == 0) {
                    place = 1;
                } else if (shown[i]->place == 0) {
                    place++;
                }
                nameTagSetPlace(shown[i], place);
                hit = FALSE;
                for (s32 j = 0; j < i; j++) {
                    if (nameTagsOverlap(shown[i], shown[j])) {
                        if (place + 1 <= NAME_TAG_PLACES) {
                            hit = TRUE;
                            break;
                        }
                        full = TRUE;
                    }
                }
                if (hit) {
                    if (place == shown[i]->place) {
                        place = 1;
                        shown[i]->place = 0;
                    }
                } else if (!full) {
                    placed = TRUE;
                }
            }
        }
        if (placed) {
            shown[i]->place = place;
            nameTagHide(shown[i], FALSE);
            nameTagPlaceSprites(shown[i]);
        } else {
            shown[i]->place = 0;
            nameTagHide(shown[i], TRUE);
        }
    }
}

/* @implements main:0204EF74 ds nameTagsHide */
void nameTagsHide(void)
{
    gNameTagState.hidden = TRUE;
    for (s32 i = 0; i < gNameTagState.count; i++) {
        if (gNameTags[i].used) {
            nameTagHide(&gNameTags[i], TRUE);
        }
    }
}

/* @implements main:0204EFAC ds nameTagsShow */
void nameTagsShow(void)
{
    if (nameTagsAreUsed) {
        gNameTagState.hidden = FALSE;
    }
}

/* @implements main:0204EFC4 ds nameTagLinesDraw */
void nameTagLinesDraw(SceneItem *self, SceneView *view)
{
    GXDLInfo list;
    Mtx43 identity;
    Mtx44 screen;

    if (gNameTagState.count == 0) {
        return;
    }
    MTX_Identity43_(&identity);
    G3i_OrthoW_(0, 0xC0, 0, 0x100, 0x2000, 0x14000, FX_ONE, FALSE, &screen);
    drawListBegin(&list);
    G3B_MtxMode(&list, 2);
    G3B_PushMtx(&list);
    G3B_LoadMtx43(&list, &identity);
    G3B_MtxMode(&list, 0);
    G3B_PushMtx(&list);
    G3B_LoadMtx44(&list, &screen);
    G3B_PolygonAttr(&list, 0, 0, 3, 0, 0, 0x2000);
    G3B_Color(&list, 0x7FFF);
    G3B_Begin(&list, 0);
    G3B_TexImageParam(&list, 0, 0, 0, 0, 0, 0, 1, 0);
    for (s32 i = 0; i < NAME_TAGS; i++) {
        nameTagDrawLine(&gNameTags[i], &list);
    }
    G3B_MtxMode(&list, 0);
    G3B_PopMtx(&list, 1);
    G3B_MtxMode(&list, 2);
    G3B_PopMtx(&list, 1);
    drawListEnd(&list);
}

/* @implements main:0204F0B8 ds nameTagLinesGetRooms */
s32 nameTagLinesGetRooms(SceneItem *self, void *rooms, const s16 **list)
{
    return 0;
}

/* @implements main:0204F0BC ds nameTagsDestroyAll
   when the program ends */
void nameTagsDestroyAll(void)
{
    __cxa_vec_cleanup(gNameTags, NAME_TAGS, sizeof(NameTag), (NitroDtor) nameTagDestroy);
}

}
