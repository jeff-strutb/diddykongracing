/* scene.cpp: a scene and the ways it is drawn. A scene keeps a list of what stands in it, sorted by priority, a matrix
   and a projection. It leaves out what its rooms or its boxes say cannot be seen. A main scene fills one screen; a tall
   scene fills both, one half in each frame, and catches the other half in a picture. */
#include "ds.h"
#include "nitro.h"
#include "scene.h"

extern "C" {

extern u8 vtScene[];
extern u8 vtTallScene[];
extern u8 vtMainScene[];

/* A picture to lay on polygons: what the hardware is told about it. */
typedef struct {
    s32 format;                     /* 00 */
    s32 sizeS;                      /* 04 */
    s32 sizeT;                      /* 08 */
    s32 repeat;                     /* 0C */
    s32 width;                      /* 10 */
    s32 height;                     /* 14 */
    u32 address;                    /* 18 */
    u32 palette;                    /* 1C */
} Picture;

BOOL roomIsSeen(void *rooms, u32 *seen, u32 room);
fx32 fxSinCos(s32 angle, fx32 *sine);                          /* returns the cosine */
void listVtx16(GXDLInfo *info, fx16 x, fx16 y, fx16 z);         /* a corner */
void listVtxXY(GXDLInfo *info, fx16 x, fx16 y);                 /* a corner with the last z */
void listTexCoord(GXDLInfo *info, fx32 s, fx32 t);                 /* a place in the picture */
void drawListBegin(GXDLInfo *info);                                 /* a list of commands begins, and ends */
void drawListEnd(GXDLInfo *info);
void keptListForget(s32 polygon);
void drawListsSetRows(s32 halves);
BOOL drawListsSend(s32 halves);
BOOL drawListsOpen(void);
void drawListsClose(void);
void mainSceneFindSeen(MainScene *self, SceneItem **items, s32 *count);
BOOL drawIsMirrored(void);                                           /* the picture is mirrored */
u32 *trackDrawFindSeen(void *rooms, fx32 x, fx32 z);
void mtx44MoveMiddle(const Mtx44 *from, Mtx44 *to, s32 x, s32 y);
void mtx44Mul(const Mtx44 *a, const Mtx44 *b, Mtx44 *ab);
void texturesSetMatrix(GXDLInfo *info);
void frameListsInit(void);
void keptListsSetHeap(s32 kind);
void frameListsReset(void);
void *stackAlloc(u32 size);                                      /* memory for a moment, and back */
void stackFree(void *memory);
void objectFree(void *memory);

void sceneListAppend(SceneList *self, SceneItem *item);
void sceneListInsert(SceneList *self, SceneItem *item, SceneItem *before);
void sceneListRemove(SceneList *self, SceneItem *item);
void sceneListClear(SceneList *self);
void sceneListPrepend(SceneList *self, SceneItem *item);

/* @implements main:02018700 ds sceneInit */
Scene *sceneInit(Scene *self)
{
    *(void **) self = vtScene;
    self->items.head = NULL;
    self->items.tail = NULL;
    self->items.count = 0;
    MTX_Identity43_(&self->view.matrix);
    G3X_SetFog(FALSE, 0, 0, 0);
    self->angle = 0x2AA8F;
    self->seenRooms = NULL;
    return self;
}

/* @implements main:0201873C ds sceneSetRooms */
void sceneSetRooms(Scene *self, void *rooms)
{
    self->rooms = rooms;
}

/* @implements main:02018740 ds sceneSetAngle */
void sceneSetAngle(Scene *self, s32 angle)
{
    if (angle != self->angle) {
        self->angle = angle;
        self->makeProjection();
    }
}

/* @implements main:02018754 ds sceneMakeNoProjection */
void sceneMakeNoProjection(Scene *self)
{
}

/* @implements main:02018758 ds sceneAdd
   in front of the first with a priority that is not lower */
void sceneAdd(Scene *self, SceneItem *item, s32 priority)
{
    SceneItem *at;

    item->priority = priority;
    for (at = self->items.head; at != NULL; at = at->next) {
        if (item->priority <= at->priority) {
            break;
        }
    }
    if (at != NULL) {
        sceneListInsert(&self->items, item, at);
    } else {
        sceneListAppend(&self->items, item);
    }
    item->polygon = -1;
}

/* @implements main:0201879C ds sceneRemove */
void sceneRemove(Scene *self, SceneItem *item)
{
    if (item->polygon != -1) {
        keptListForget(item->polygon);
        item->polygon = -1;
    }
    sceneListRemove(&self->items, item);
}

#pragma thumb off

/* @implements main:020187C4 ds sceneIsRoomHidden
   whether an item stands in rooms and none of them is seen */
BOOL sceneIsRoomHidden(Scene *self, SceneItem *item, u32 *seen)
{
    const s16 *list;
    s32 count = item->getRooms(self->rooms, &list);

    if (count > 0) {
        for (s32 i = 0; i < count; i++) {
            if (roomIsSeen(self->rooms, seen, list[i])) {
                return FALSE;
            }
        }
        return TRUE;
    }
    return FALSE;
}

#pragma thumb on

/* @implements main:02018840 ds sceneDelete */
Scene *sceneDelete(Scene *self)
{
    sceneListClear(&self->items);
    objectFree(self);
    return self;
}

/* @implements main:02018854 ds sceneDestroy */
Scene *sceneDestroy(Scene *self)
{
    sceneListClear(&self->items);
    return self;
}

/* @implements main:02018864 ds sceneListAppend */
void sceneListAppend(SceneList *self, SceneItem *item)
{
    if (self->tail != NULL) {
        item->prev = self->tail;
        self->tail->next = item;
    } else {
        self->head = item;
    }
    self->tail = item;
    self->count++;
}

/* @implements main:02018880 ds sceneListInsert */
void sceneListInsert(SceneList *self, SceneItem *item, SceneItem *before)
{
    SceneItem *prev;

    if (before == NULL) {
        sceneListPrepend(self, item);
        return;
    }
    prev = before->prev;
    if (prev == NULL) {
        sceneListPrepend(self, item);
        return;
    }
    prev->next = item;
    before->prev = item;
    item->prev = prev;
    item->next = before;
    self->count++;
}

/* @implements main:020188AC ds sceneListRemove */
void sceneListRemove(SceneList *self, SceneItem *item)
{
    SceneItem *tail = self->tail;
    SceneItem *head = self->head;

    if (head == tail) {
        self->head = NULL;
        self->tail = NULL;
    } else if (head == item) {
        SceneItem *next = item->next;

        self->head = next;
        next->prev = NULL;
    } else if (tail == item) {
        SceneItem *prev = item->prev;

        self->tail = prev;
        prev->next = NULL;
    } else {
        SceneItem *prev = item->prev;
        SceneItem *next = item->next;

        prev->next = next;
        next->prev = prev;
    }
    item->next = NULL;
    item->prev = NULL;
    self->count--;
}

/* @implements main:020188F0 ds sceneListClear */
void sceneListClear(SceneList *self)
{
    while (self->head != NULL) {
        sceneListRemove(self, self->head);
    }
}

/* @implements main:02018908 ds sceneListPrepend */
void sceneListPrepend(SceneList *self, SceneItem *item)
{
    if (self->head != NULL) {
        item->next = self->head;
        self->head->prev = item;
    } else {
        self->tail = item;
    }
    self->head = item;
    self->count++;
}

/* @implements main:02018924 ds tallSceneInit */
TallScene *tallSceneInit(TallScene *self)
{
    sceneInit(self);
    *(void **) self = vtTallScene;
    return self;
}

/* @implements main:02018938 ds tallSceneDestroy */
TallScene *tallSceneDestroy(TallScene *self)
{
    *(void **) self = vtTallScene;
    frameListsReset();
    sceneListClear(&self->items);
    return self;
}

/* @implements main:02018954 ds tallSceneDelete */
TallScene *tallSceneDelete(TallScene *self)
{
    *(void **) self = vtTallScene;
    frameListsReset();
    sceneListClear(&self->items);
    objectFree(self);
    return self;
}

/* @implements main:02018978 ds tallSceneBegin */
void tallSceneBegin(TallScene *self, s32 kind)
{
    frameListsInit();
    keptListsSetHeap(kind);
    sceneSetAngle(self, 0x1C70A);
}

/* @implements main:02018998 ds tallSceneMakeProjection
   one projection for each half, 192 lines apart */
void tallSceneMakeProjection(TallScene *self)
{
    fx32 sine;
    fx32 cosine = fxSinCos(self->angle >> 1, &sine);

    G3i_PerspectiveW_(sine, cosine, 0x1555, 0x333, 0x2BC000, FX_ONE, FALSE, &self->matrix);
    mtx44MoveMiddle(&self->matrix, &self->upper, self->centreX, self->centreY);
    mtx44MoveMiddle(&self->matrix, &self->lower, self->centreX, self->centreY - 192);
    self->matrix = self->lower;
    self->projection = &self->matrix;
}

/* @implements main:02018A10 ds tallSceneSetCentre */
void tallSceneSetCentre(TallScene *self, s32 x, s32 y)
{
    self->centreX = x;
    self->centreY = y;
    self->makeProjection();
}

/* @implements main:02018A20 ds tallSceneFindSeen
   marks each item with the halves it is drawn in. The matrix is worked out and not used */
void tallSceneFindSeen(TallScene *self)
{
    Mtx44 view;
    Mtx44 whole;
    SceneItem *item;

    MTX_Copy43To44_(&self->view.matrix, &view);
    mtx44Mul(&view, &self->matrix, &whole);
    for (item = self->items.head; item != NULL; item = item->next) {
        item->flags &= ~3;
        if (!(item->flags & 0x10)) {
            if (item->flags & 4) {
                item->flags |= 1;
            }
            if (item->flags & 8) {
                item->flags |= 2;
            }
            if (!(item->flags & 0xC)) {
                item->flags |= 3;
            }
        }
    }
}

/* @implements main:02018AB4 ds tallSceneDraw
   the height of the eye is kept where its x belongs and the y is never set, a mistake of the game */
void tallSceneDraw(TallScene *self, fx32 x, fx32 y, fx32 z, const Mtx43 *matrix)
{
    GXDLInfo info;
    SceneItem *item;

    if (!drawListsOpen()) {
        return;
    }
    if (self->rooms != NULL) {
        u32 *seen = trackDrawFindSeen(self->rooms, x, z);

        if (seen != NULL) {
            self->seenRooms = seen;
        }
    }
    self->view.matrix = *matrix;
    self->view.eye.x = y;
    self->view.eye.z = z;
    tallSceneFindSeen(self);

    drawListsSetRows(1);
    drawListBegin(&info);
    texturesSetMatrix(&info);
    G3B_MtxMode(&info, 2);
    G3B_LoadMtx43(&info, matrix);
    G3B_MtxMode(&info, 0);
    G3B_LoadMtx44(&info, &self->upper);
    G3B_MtxMode(&info, 2);
    G3B_LightColor(&info, 3, 0x7FFF);
    drawListEnd(&info);

    drawListsSetRows(2);
    drawListBegin(&info);
    G3B_MtxMode(&info, 2);
    G3B_LoadMtx43(&info, matrix);
    G3B_MtxMode(&info, 0);
    G3B_LoadMtx44(&info, &self->lower);
    G3B_MtxMode(&info, 2);
    drawListEnd(&info);

    self->drawing = TRUE;
    for (item = self->items.head; item != NULL; item = item->next) {
        if (item->flags & 3) {
            s32 halves = 0;

            if (item->flags & 1) {
                halves |= 1;
            }
            if (item->flags & 2) {
                halves |= 2;
            }
            drawListsSetRows(halves);
            item->draw(&self->view);
        }
    }
    self->drawing = FALSE;
    drawListsSetRows(3);
    drawListBegin(&info);
    G3B_SwapBuffers(&info, 0, 1);
    drawListEnd(&info);
    drawListsClose();
}

/* @implements main:02018C00 ds tallSceneEnd
   the half just drawn goes to its screen and into a picture; the other screen shows the picture of the frame before,
   in one frame as a background and in the next as objects */
void tallSceneEnd(TallScene *self, s32 frame)
{
    if (!(frame & 1)) {
        reg_GX_POWCNT &= ~0x8000;
        GX_SetVisiblePlane(0x11);
        REG32(0x04001000) = (REG32(0x04001000) & ~0x1F00) | 0x1800;
        GX_ResetBankForSubOBJ();
        GX_SetBankForSubBG(4);
        REG16(0x0400100E) = (REG16(0x0400100E) & 0x43) | 0x4084;
        reg_GX_DISPCAPCNT = 0x80330010;
        drawListsSend(1);
    } else {
        reg_GX_POWCNT |= 0x8000;
        GX_ResetBankForSubBG();
        GX_SetBankForSubOBJ(8);
        GX_SetVisiblePlane(0x11);
        REG32(0x04001000) = (REG32(0x04001000) & ~0x1F00) | 0x1000;
        reg_GX_DISPCAPCNT = 0x80320010;
        drawListsSend(2);
    }
}

/* @implements main:02018CBC ds mainSceneDestroy */
MainScene *mainSceneDestroy(MainScene *self)
{
    *(void **) self = vtMainScene;
    frameListsReset();
    sceneListClear(&self->items);
    return self;
}

/* @implements main:02018CD8 ds mainSceneDelete */
MainScene *mainSceneDelete(MainScene *self)
{
    *(void **) self = vtMainScene;
    frameListsReset();
    sceneListClear(&self->items);
    objectFree(self);
    return self;
}

/* @implements main:02018CFC ds mainSceneInit */
MainScene *mainSceneInit(MainScene *self)
{
    sceneInit(self);
    *(void **) self = vtMainScene;
    return self;
}

/* @implements main:02018D10 ds mainSceneBegin */
void mainSceneBegin(MainScene *self, s32 kind)
{
    G3X_SetDisp1DotDepth(0x96000);
    frameListsInit();
    keptListsSetHeap(kind);
    sceneSetAngle(self, 0x2AA8F);
    self->makeProjection();
}

/* @implements main:02018D40 ds mainSceneMakeProjection */
void mainSceneMakeProjection(MainScene *self)
{
    fx32 sine;
    fx32 cosine = fxSinCos(self->angle >> 1, &sine);

    G3i_PerspectiveW_(sine, cosine, 0x1555, 0x800, 0x258000, FX_ONE, FALSE, &self->matrix);
    if (drawIsMirrored()) {
        self->matrix.m[0][0] = -self->matrix.m[0][0];
    }
    self->projection = &self->matrix;
}

/* @implements main:02018D90 ds mainSceneDrawItems */
void mainSceneDrawItems(MainScene *self, SceneItem **items, s32 count)
{
    self->drawing = TRUE;
    for (s32 i = 0; i < count; i++) {
        items[i]->draw(&self->view);
    }
    self->drawing = FALSE;
}

/* @implements main:02018DC8 ds mainSceneDraw */
void mainSceneDraw(MainScene *self, fx32 x, fx32 y, fx32 z, const Mtx43 *matrix)
{
    GXDLInfo info;
    s32 count;
    SceneItem **items;

    if (!drawListsOpen()) {
        return;
    }
    if (self->rooms != NULL) {
        u32 *seen = trackDrawFindSeen(self->rooms, x, z);

        if (seen != NULL) {
            self->seenRooms = seen;
        }
    }
    self->view.matrix = *matrix;
    self->view.eye.x = x;
    self->view.eye.y = y;
    self->view.eye.z = z;
    items = (SceneItem **) stackAlloc(180 * sizeof(SceneItem *));
    mainSceneFindSeen(self, items, &count);

    drawListsSetRows(1);
    drawListBegin(&info);
    texturesSetMatrix(&info);
    G3B_MtxMode(&info, 2);
    G3B_LoadMtx43(&info, matrix);
    G3B_MtxMode(&info, 0);
    G3B_LoadMtx44(&info, &self->matrix);
    G3B_MtxMode(&info, 2);
    G3B_LightColor(&info, 3, 0x7FFF);
    drawListEnd(&info);

    mainSceneDrawItems(self, items, count);
    stackFree(items);
    drawListBegin(&info);
    G3B_SwapBuffers(&info, 0, 1);
    drawListEnd(&info);
    drawListsClose();
}

/* @implements main:02018E9C ds mainSceneEnd */
void mainSceneEnd(MainScene *self, s32 frame)
{
    if (!(frame & 1)) {
        drawListsSend(3);
    }
}

/* @implements main:02018EAC ds sceneItemSetBox */
void sceneItemSetBox(SceneItem *self, const Vec *centre, fx32 x, fx32 y, fx32 z)
{
    self->corner.x = centre->x - (x >> 1);
    self->corner.y = centre->y - (y >> 1);
    self->corner.z = centre->z - (z >> 1);
    self->size.x = x;
    self->size.y = y;
    self->size.z = z;
}

/* @implements main:02018ED4 ds sceneItemHide */
void sceneItemHide(SceneItem *self, BOOL hide)
{
    if (hide == TRUE) {
        self->flags |= 0x10;
    } else {
        self->flags &= ~0x10;
    }
}

/* @implements main:02018EF8 ds sceneResetHardware
   runs the drawing hardware empty and starts it again */
void sceneResetHardware(void)
{
    G3X_SetClearColor(0, 0, 0x7FFF, 0x3F, TRUE);
    OS_WaitVBlankIntr();
    OS_SpinWait(1000);
    G3X_ClearFifo();
    reg_G3_SWAP_BUFFERS = 2;
    OS_WaitVBlankIntr();
    OS_SpinWait(1000);
    G3X_ClearFifo();
    reg_G3_SWAP_BUFFERS = 2;
    OS_WaitVBlankIntr();
    OS_WaitVBlankIntr();
    G3X_Reset();
}

/* @implements main:02018F4C ds pictureDrawSquare
   a picture on a square of two by two; it is taken from the second turn of the picture, which is mirrored */
void pictureDrawSquare(const Mtx43 *matrix, GXDLInfo *info, const Picture *picture, u16 colour)
{
    fx32 left, top, right, bottom;

    G3C_TexImageParam(info, picture->format, 0, picture->sizeS, picture->sizeT, picture->repeat, 3, 1, picture->address);
    if (picture->format != 0 && picture->format != 7) {
        G3C_TexPlttBase(info, picture->palette, picture->format);
    }
    left = picture->width << 12;
    top = picture->height << 12;
    right = left * 2;
    bottom = top * 2;
    G3C_PushMtx(info);
    G3C_LoadMtx43(info, matrix);
    G3C_PolygonAttr(info, 0, 0, 3, 1, 0x1F, 0x9000);
    G3C_Color(info, colour);
    G3C_Begin(info, 1);
    listTexCoord(info, left, top);
    listVtx16(info, -FX_ONE, FX_ONE, 0);
    listTexCoord(info, left, bottom);
    listVtxXY(info, -FX_ONE, -FX_ONE);
    listTexCoord(info, right, bottom);
    listVtxXY(info, FX_ONE, -FX_ONE);
    listTexCoord(info, right, top);
    listVtxXY(info, FX_ONE, FX_ONE);
    G3C_End(info);
    G3C_PopMtx(info, 1);
}

}
