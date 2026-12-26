/* touch.cpp: the touch screen, and areas on it that send an event: boxes, circles, and lines the pen has to cross. */
#include "ds.h"
#include "nitro.h"
#include "listener.h"

extern "C" {

struct TouchArea {
    virtual BOOL isHit(s16 oldX, s16 oldY, s16 x, s16 y);
    virtual void set(s16 a, s16 b, s16 c, s16 d);
    EventFilter *event;             /* 4 */
    ListenerTable *listeners;       /* 8 */
    s32 left, top, right, bottom;   /* C: of a box; the middle of a circle; the ends of a line */
    TouchArea *prev, *next;         /* 1C, 20 */
    union {                         /* 24 */
        s32 radiusSquared;          /* of a circle */
        s32 acrossX;                /* a line: the way across it */
    };
    union {                         /* 28 */
        s32 order;                  /* which circle lies on top, low ones first */
        s32 acrossY;
    };
    u8 ready;                       /* 2C: a line's two values above are worked out */
};

typedef struct { TouchArea *first, *last; s16 count; TouchArea *at; } TouchAreaList;

typedef struct TouchNode { struct TouchNode *prev, *next; } TouchNode;
typedef struct { TouchNode *first, *last; s16 count; } TouchNodeList;

typedef struct {
    s32 oldX, oldY;                 /* 0 */
    s32 x, y;                       /* 8 */
    u8 down;                        /* 10 */
    u8 pressed;                     /* 11: in this frame */
    u8 asked;                       /* 12: a reading was asked for ahead */
    TouchAreaList pressAreas;       /* 14 */
    TouchAreaList stackedAreas;     /* 24: only the one on top gets the press */
    TouchAreaList moveAreas;        /* 34: get the pen while it moves */
    TouchNodeList nodes;            /* 44 */
} TouchLists;

extern struct { u32 atExit[3]; TouchLists t; } gTouchLists;
#define pen gTouchLists.t
extern u8 vtTouchArea[], vtTouchBox[], vtTouchCircle[];

void touchAreaSend(TouchArea *self);
TouchArea *touchFirstMoved(void);
TouchArea *touchNextMoved(void);
TouchArea *touchFirstPressed(void);
TouchArea *touchNextPressed(void);
TouchArea *touchTopPressed(void);
void touchNodesTake(TouchNodeList *self, TouchNode *node);
void touchNodesEmpty(TouchNodeList *self);
void moveAreasTake(TouchAreaList *self, TouchArea *area);
void moveAreasEmpty(TouchAreaList *self);
void stackedAreasPush(TouchAreaList *self, TouchArea *area);
void stackedAreasTake(TouchAreaList *self, TouchArea *area);
void stackedAreasEmpty(TouchAreaList *self);
void pressAreasPush(TouchAreaList *self, TouchArea *area);
BOOL pressAreasHas(TouchAreaList *self, TouchArea *area);
void pressAreasTake(TouchAreaList *self, TouchArea *area);
void pressAreasEmpty(TouchAreaList *self);

static inline BOOL areaIsHit(TouchArea *area)
{
    return area->isHit(pen.oldX, pen.oldY, pen.x, pen.y);
}

/* @implements main:0201716C ds touchInit */
void touchInit(void)
{
    TPCalibrateParam param;

    TP_Init();
    TP_GetUserInfo(&param);
    TP_SetCalibrateParam(&param);
    pen.asked = 0;
}

/* @implements main:02017190 ds touchClear */
void touchClear(void)
{
    pressAreasEmpty(&pen.pressAreas);
    stackedAreasEmpty(&pen.stackedAreas);
    moveAreasEmpty(&pen.moveAreas);
    touchNodesEmpty(&pen.nodes);
}

/* @implements main:020171BC ds touchAsk
   starts a reading, for touchRead to take */
void touchAsk(void)
{
    TP_RequestSamplingAsync();
    pen.asked = 1;
}

/* @implements main:020171D0 ds touchRead
   reads the pen and tells the areas under it. TRUE while it is down; either result may be left out */
BOOL touchRead(s32 *x, s32 *y)
{
    TPData data;
    TouchArea *area;

    if (pen.asked) {
        pen.asked = 0;
        while (TP_WaitCalibratedResult(&data))
            ;
    } else {
        do {
            TP_RequestSamplingAsync();
        } while (TP_WaitCalibratedResult(&data));
    }
    pen.pressed = 0;
    if (data.touch && !data.validity) {
        pen.oldX = pen.x;
        pen.oldY = pen.y;
        pen.x = data.x;
        pen.y = data.y;
        if (!pen.down)
            pen.pressed = 1;
        pen.down = 1;
    } else {
        pen.down = 0;
    }
    if (x != NULL)
        *x = data.x;
    if (y != NULL)
        *y = data.y;
    if (pen.down) {
        if (!pen.pressed) {
            for (area = touchFirstMoved(); area != NULL; area = touchNextMoved())
                touchAreaSend(area);
        }
        if (pen.pressed) {
            for (area = touchFirstPressed(); area != NULL; area = touchNextPressed())
                touchAreaSend(area);
            area = touchTopPressed();
            if (area != NULL)
                touchAreaSend(area);
        }
    }
    return pen.down;
}

/* @implements main:020172A8 ds touchIsDown */
BOOL touchIsDown(void)
{
    return pen.down;
}

/* @implements main:020172B4 ds touchIsPressed */
BOOL touchIsPressed(void)
{
    return pen.pressed;
}

/* @implements main:020172C0 ds touchGetMove
   since the frame before; FALSE in the first one */
BOOL touchGetMove(s32 *x, s32 *y)
{
    if (x != NULL)
        *x = 0;
    if (y != NULL)
        *y = 0;
    if (pen.down && !pen.pressed) {
        if (x != NULL)
            *x = pen.x - pen.oldX;
        if (y != NULL)
            *y = pen.y - pen.oldY;
    }
    if (pen.down && !pen.pressed)
        return TRUE;
    return FALSE;
}

/* @implements main:02017314 ds touchGetPlace */
BOOL touchGetPlace(s32 *x, s32 *y)
{
    if (x != NULL)
        *x = 0;
    if (y != NULL)
        *y = 0;
    if (pen.down || pen.pressed) {
        if (x != NULL)
            *x = pen.x;
        if (y != NULL)
            *y = pen.y;
        return TRUE;
    }
    return FALSE;
}

/* @implements main:02017354 ds touchAddArea */
void touchAddArea(TouchArea *area)
{
    pressAreasPush(&pen.pressAreas, area);
}

/* @implements main:02017364 ds touchHasArea */
BOOL touchHasArea(TouchArea *area)
{
    return pressAreasHas(&pen.pressAreas, area);
}

/* @implements main:02017374 ds touchAddStackedArea */
void touchAddStackedArea(TouchArea *area)
{
    stackedAreasPush(&pen.stackedAreas, area);
}

/* @implements main:02017384 ds touchRemoveArea */
void touchRemoveArea(TouchArea *area)
{
    pressAreasTake(&pen.pressAreas, area);
}

/* @implements main:02017394 ds touchRemoveStackedArea */
void touchRemoveStackedArea(TouchArea *area)
{
    stackedAreasTake(&pen.stackedAreas, area);
}

/* @implements main:020173A4 ds touchFirstMoved */
TouchArea *touchFirstMoved(void)
{
    for (pen.moveAreas.at = pen.moveAreas.first; pen.moveAreas.at != NULL; pen.moveAreas.at = pen.moveAreas.at->next) {
        if (areaIsHit(pen.moveAreas.at))
            return pen.moveAreas.at;
    }
    return NULL;
}

/* @implements main:020173EC ds touchNextMoved
   it begins with the one found last: having found one, touchRead never ends. The game puts nothing into this list */
TouchArea *touchNextMoved(void)
{
    for (; pen.moveAreas.at != NULL; pen.moveAreas.at = pen.moveAreas.at->next) {
        if (areaIsHit(pen.moveAreas.at))
            return pen.moveAreas.at;
    }
    return NULL;
}

/* @implements main:02017434 ds touchFirstPressed */
TouchArea *touchFirstPressed(void)
{
    for (pen.pressAreas.at = pen.pressAreas.first; pen.pressAreas.at != NULL; pen.pressAreas.at = pen.pressAreas.at->next) {
        if (areaIsHit(pen.pressAreas.at))
            return pen.pressAreas.at;
    }
    return NULL;
}

/* @implements main:0201747C ds touchNextPressed */
TouchArea *touchNextPressed(void)
{
    if (pen.pressAreas.at == NULL)
        return NULL;
    for (pen.pressAreas.at = pen.pressAreas.at->next; pen.pressAreas.at != NULL;
         pen.pressAreas.at = pen.pressAreas.at->next) {
        if (areaIsHit(pen.pressAreas.at))
            return pen.pressAreas.at;
    }
    return NULL;
}

/* @implements main:020174D0 ds touchIsAreaHit */
BOOL touchIsAreaHit(TouchArea *area)
{
    for (TouchArea *at = touchFirstPressed(); at != NULL; at = touchNextPressed()) {
        if (at == area)
            return TRUE;
    }
    return FALSE;
}

/* @implements main:020174F0 ds touchTopPressed */
TouchArea *touchTopPressed(void)
{
    TouchArea *top = NULL;

    for (pen.stackedAreas.at = pen.stackedAreas.first; pen.stackedAreas.at != NULL;
         pen.stackedAreas.at = pen.stackedAreas.at->next) {
        if (areaIsHit(pen.stackedAreas.at) && (top == NULL || pen.stackedAreas.at->order < top->order))
            top = pen.stackedAreas.at;
    }
    return top;
}

/* @implements main:02017548 ds touchAreaSet */
void touchAreaSet(TouchArea *self, s16 left, s16 top, s16 right, s16 bottom)
{
    self->left = left;
    self->top = top;
    self->right = right;
    self->bottom = bottom;
}

/* @implements main:02017560 ds touchAreaSetEvent */
void touchAreaSetEvent(TouchArea *self, ListenerTable *listeners, EventFilter *event)
{
    self->listeners = listeners;
    self->event = event;
}

/* @implements main:02017568 ds touchAreaSend */
void touchAreaSend(TouchArea *self)
{
    if (self->listeners != NULL && self->event != NULL)
        listenersTell(self->listeners, self->event);
}

/* @implements main:02017580 ds touchLineSet */
void touchLineSet(TouchArea *self, s16 x0, s16 y0, s16 x1, s16 y1)
{
    touchAreaSet(self, x0, y0, x1, y1);
    self->ready = 0;
}

/* @implements main:0201759C ds touchLineIsHit
   the pen went from one side of the line to the other between its ends. The second test takes the right end's x for its y too, the
   game's mistake: it is wrong for most lines */
BOOL touchLineIsHit(TouchArea *self, s16 oldX, s16 oldY, s16 x, s16 y)
{
    s32 acrossX, acrossY;
    BOOL now, before;

    if (!self->ready) {
        self->acrossX = self->bottom - self->top;
        self->acrossY = -(self->right - self->left);
        self->ready = 1;
    }
    now = (x - self->left) * self->acrossX + (y - self->top) * self->acrossY < 0 ? TRUE : FALSE;
    before = (oldX - self->left) * self->acrossX + (oldY - self->top) * self->acrossY < 0 ? TRUE : FALSE;
    if (now == before)
        return FALSE;
    acrossX = y - oldY;
    acrossY = -(x - oldX);
    now = (self->right - oldX) * acrossX + (self->right - oldY) * acrossY < 0 ? TRUE : FALSE;
    before = (self->left - oldX) * acrossX + (self->top - oldY) * acrossY < 0 ? TRUE : FALSE;
    if (now != before)
        return TRUE;
    return FALSE;
}

/* @implements main:02017660 ds touchBoxInit */
TouchArea *touchBoxInit(TouchArea *self)
{
    *(void **) self = vtTouchArea;
    self->next = NULL;
    self->prev = NULL;
    *(void **) self = vtTouchBox;
    return self;
}

/* @implements main:02017678 ds touchBoxSet */
void touchBoxSet(TouchArea *self, s32 left, s32 top, s32 right, s32 bottom)
{
    self->left = left;
    self->top = top;
    self->right = right;
    self->bottom = bottom;
}

/* @implements main:02017684 ds touchBoxIsHit */
BOOL touchBoxIsHit(TouchArea *self, s16 oldX, s16 oldY, s16 x, s16 y)
{
    if (x < self->left || x > self->right)
        return FALSE;
    if (y < self->top || y > self->bottom)
        return FALSE;
    return TRUE;
}

/* @implements main:020176B4 ds touchCircleInit */
TouchArea *touchCircleInit(TouchArea *self)
{
    *(void **) self = vtTouchArea;
    self->next = NULL;
    self->prev = NULL;
    *(void **) self = vtTouchCircle;
    return self;
}

/* @implements main:020176CC ds touchCircleSet */
void touchCircleSet(TouchArea *self, s32 x, s32 y, s32 radius, s32 order)
{
    self->left = x;
    self->top = y;
    self->radiusSquared = radius * radius;
    self->order = order;
}

/* @implements main:020176DC ds touchCircleIsHit */
BOOL touchCircleIsHit(TouchArea *self, s16 oldX, s16 oldY, s16 x, s16 y)
{
    s32 dy = y - self->top;
    s32 dx = x - self->left;

    if (dx * dx + dy * dy < self->radiusSquared)
        return TRUE;
    return FALSE;
}

/* @implements main:02017710 ds touchNodesTake */
void touchNodesTake(TouchNodeList *self, TouchNode *node)
{
    if (self->first == self->last) {
        self->first = NULL;
        self->last = NULL;
    } else if (self->first == node) {
        TouchNode *next = node->next;

        self->first = next;
        next->prev = NULL;
    } else if (self->last == node) {
        TouchNode *prev = node->prev;

        self->last = prev;
        prev->next = NULL;
    } else {
        TouchNode *prev = node->prev;
        TouchNode *next = node->next;

        prev->next = next;
        next->prev = prev;
    }
    node->next = NULL;
    node->prev = NULL;
    self->count--;
}

/* @implements main:02017754 ds touchNodesEmpty */
void touchNodesEmpty(TouchNodeList *self)
{
    while (self->first != NULL)
        touchNodesTake(self, self->first);
}

static inline void areasTake(TouchAreaList *self, TouchArea *area)
{
    if (self->first == self->last) {
        self->first = NULL;
        self->last = NULL;
    } else if (self->first == area) {
        TouchArea *next = area->next;

        self->first = next;
        next->prev = NULL;
    } else if (self->last == area) {
        TouchArea *prev = area->prev;

        self->last = prev;
        prev->next = NULL;
    } else {
        TouchArea *prev = area->prev;
        TouchArea *next = area->next;

        prev->next = next;
        next->prev = prev;
    }
    area->next = NULL;
    area->prev = NULL;
    self->count--;
}

static inline void areasPush(TouchAreaList *self, TouchArea *area)
{
    if (self->first != NULL) {
        area->next = self->first;
        self->first->prev = area;
    } else {
        self->last = area;
    }
    self->first = area;
    self->count++;
}

/* @implements main:0201776C ds moveAreasTake */
void moveAreasTake(TouchAreaList *self, TouchArea *area)
{
    areasTake(self, area);
}

/* @implements main:020177B0 ds moveAreasEmpty */
void moveAreasEmpty(TouchAreaList *self)
{
    while (self->first != NULL)
        moveAreasTake(self, self->first);
}

/* @implements main:020177C8 ds stackedAreasPush */
void stackedAreasPush(TouchAreaList *self, TouchArea *area)
{
    areasPush(self, area);
}

/* @implements main:020177E4 ds stackedAreasTake */
void stackedAreasTake(TouchAreaList *self, TouchArea *area)
{
    areasTake(self, area);
}

/* @implements main:02017828 ds stackedAreasEmpty */
void stackedAreasEmpty(TouchAreaList *self)
{
    while (self->first != NULL)
        stackedAreasTake(self, self->first);
}

/* @implements main:02017840 ds pressAreasPush */
void pressAreasPush(TouchAreaList *self, TouchArea *area)
{
    areasPush(self, area);
}

/* @implements main:0201785C ds pressAreasHas */
BOOL pressAreasHas(TouchAreaList *self, TouchArea *area)
{
    for (TouchArea *at = self->first; at != NULL; at = at->next) {
        if (at == area)
            return TRUE;
    }
    return FALSE;
}

/* @implements main:02017874 ds pressAreasTake */
void pressAreasTake(TouchAreaList *self, TouchArea *area)
{
    areasTake(self, area);
}

/* @implements main:020178B8 ds pressAreasEmpty */
void pressAreasEmpty(TouchAreaList *self)
{
    while (self->first != NULL)
        pressAreasTake(self, self->first);
}

/* @implements main:020178D0 ds touchDestroy */
TouchLists *touchDestroy(TouchLists *self)
{
    touchNodesEmpty(&self->nodes);
    moveAreasEmpty(&self->moveAreas);
    stackedAreasEmpty(&self->stackedAreas);
    pressAreasEmpty(&self->pressAreas);
    return self;
}

}
