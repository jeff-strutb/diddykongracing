/* coursebar.cpp: the bar along the four edges of the touch screen, from the start back to the middle of the upper edge.
   A head for each racer goes along it as far as the racer has come; the own one is in front of the others and grows and
   shrinks. */
#include "ds.h"
#include "nitro.h"
#include "race.h"

#define BAR_CORNERS 6
#define BAR_EDGES 5
#define BAR_LINES 16
#define BAR_LINES_ACROSS 9

typedef struct { s32 x, y; } BarPoint;

extern "C" {

extern const BarPoint barLines[BAR_LINES];      /* where the pieces of the lines are: across, then upright */
extern const fx32 barEdgeEnds[BAR_EDGES];       /* the progress at the end of each edge */
extern const fx32 barEdgeScales[BAR_EDGES];     /* 1 over its share of the whole */
extern const BarPoint barCorners[BAR_CORNERS];

void spriteDrawAt(RaceSprite *self, s32 x, s32 y, s32 flags);
void spriteSetPriority(RaceSprite *self, s32 priority);
void spriteSetSize(RaceSprite *self, fx32 scaleX, fx32 scaleY, u16 angle);
void spriteListSetOrder(RaceSprites *self, RaceSprite *sprite, s32 order, s32 a);
fx32 fxLerp(fx32 a, fx32 b, fx32 t);
fx32 fxStep(fx32 x, fx32 to, fx32 step);
s32 fxClamp(s32 x, s32 low, s32 high);

s32 courseBarFindEdge(CourseBar *self, fx32 progress);
void courseBarGetPos(CourseBar *self, fx32 progress, s32 *x, s32 *y);

/* @implements ov0:020E7290 ds courseBarReset */
void courseBarReset(CourseBar *self)
{
    self->hidden = 1;
    self->own = -1;
    self->size = FX_ONE;
    self->shrinks = 0;
    for (s32 i = 0; i < RACERS; i++)
        self->heads[i].icon = -1;
}

/* @implements ov0:020E72B8 ds courseBarHide */
void courseBarHide(CourseBar *self)
{
    if (!self->hidden) {
        self->hidden = 1;
        for (s32 i = 0; i < 8; i++) {
            self->frame[i]->destroy();
            self->frame[i] = NULL;
        }
        for (u32 i = 0; i < self->count; i++) {
            self->heads[i].sprite->destroy();
            self->heads[i].sprite = NULL;
        }
        spriteListClean(&self->sprites);
    }
}

/* @implements ov0:020E7318 ds courseBarShow */
void courseBarShow(CourseBar *self)
{
    if (self->hidden) {
        self->hidden = 0;
        self->frame[0] = spriteListAddAt(&self->sprites, 0x8EA, 0x8E9, 0, 0, 1);
        self->frame[1] = spriteListAddAt(&self->sprites, 0x8EE, 0x8E9, 224, 0, 1);
        self->frame[2] = spriteListAddAt(&self->sprites, 0x8EF, 0x8E9, 0, 160, 1);
        self->frame[3] = spriteListAddAt(&self->sprites, 0x8F0, 0x8E9, 224, 160, 1);
        self->frame[4] = spriteListAddAt(&self->sprites, 0x8EB, 0x8E9, 0, 32, 1);
        self->frame[5] = spriteListAddAt(&self->sprites, 0x8EC, 0x8E9, 32, 0, 1);
        self->frame[6] = spriteListAddAt(&self->sprites, 0x8F1, 0x8E9, 128, 0, 1);
        self->frame[7] = spriteListAddAt(&self->sprites, 0x8F2, 0x8E9, 96, 0, 1);
        for (s32 i = 0; i < 8; i++)
            spriteSetPriority(self->frame[i], 1);
        for (u32 i = 0; i < self->count; i++) {
            s32 x, y;
            courseBarGetPos(self, self->heads[i].progress, &x, &y);
            RaceSprite *head = spriteListAddAt(&self->sprites, self->heads[i].icon, self->heads[i].palette, x, y, 1);
            self->heads[i].sprite = head;
            spriteListSetOrder(&self->sprites, head, self->heads[i].order, 0);
            spriteSetPriority(self->heads[i].sprite, 0);
        }
    }
}

/* @implements ov0:020E74A0 ds courseBarDrawLines
   one sprite drawn many times for the lines across, another for the upright ones */
void courseBarDrawLines(CourseBar *self)
{
    for (s32 i = 0; i < BAR_LINES_ACROSS; i++)
        spriteDrawAt(self->frame[5], barLines[i].x, barLines[i].y, 0);
    for (s32 i = BAR_LINES_ACROSS; i < BAR_LINES; i++)
        spriteDrawAt(self->frame[4], barLines[i].x, barLines[i].y, 0);
}

/* @implements ov0:020E74EC ds courseBarFindEdge */
s32 courseBarFindEdge(CourseBar *self, fx32 progress)
{
    for (s32 i = 0; i < BAR_EDGES; i++)
        if (progress <= barEdgeEnds[i])
            return i;
    return 0;
}

/* @implements ov0:020E7508 ds courseBarGetPos */
void courseBarGetPos(CourseBar *self, fx32 progress, s32 *x, s32 *y)
{
    s32 edge = courseBarFindEdge(self, progress);
    if (edge != 0)
        progress -= (barEdgeEnds - 1)[edge];
    fx32 part = FX_MulFunc(progress, barEdgeScales[edge]);
    fx32 px = fxLerp(barCorners[edge].x << 12, (barCorners + 1)[edge].x << 12, part);
    fx32 py = fxLerp(barCorners[edge].y << 12, (barCorners + 1)[edge].y << 12, part);
    *x = px >> 12;
    *y = py >> 12;
}

/* @implements ov0:020E757C ds courseBarAdd
   one more head; gives its number */
s32 courseBarAdd(CourseBar *self, fx32 progress, s32 icon, s32 palette)
{
    self->heads[self->count].target = progress;
    self->heads[self->count].progress = progress;
    self->heads[self->count].icon = icon;
    self->heads[self->count].palette = palette;
    if (!self->hidden) {
        s32 x, y;
        courseBarGetPos(self, progress, &x, &y);
        self->heads[self->count].sprite = spriteListAddAt(&self->sprites, icon, palette, x, y, 1);
        spriteSetPriority(self->heads[self->count].sprite, 0);
    }
    self->count++;
    return self->count - 1;
}

/* @implements ov0:020E7620 ds courseBarRemove */
void courseBarRemove(CourseBar *self, s32 head)
{
    if (self->heads[head].sprite)
        self->heads[head].sprite->destroy();
    self->heads[head].sprite = NULL;
}

/* @implements ov0:020E7640 ds courseBarSetProgress
   never back */
void courseBarSetProgress(CourseBar *self, s32 head, fx32 progress)
{
    if (progress > self->heads[head].target)
        self->heads[head].target = fxClamp(progress, 0, FX_ONE);
}

/* @implements ov0:020E7664 ds courseBarSetPlace */
void courseBarSetPlace(CourseBar *self, s32 head, s32 place)
{
    if (head != self->own) {
        self->heads[head].order = place + 1;
        if (!self->hidden)
            spriteListSetOrder(&self->sprites, self->heads[head].sprite, place + 1, 0);
    }
}

/* @implements ov0:020E768C ds courseBarSetOwn */
void courseBarSetOwn(CourseBar *self, s32 head)
{
    self->own = head;
    self->heads[head].order = 0;
    if (!self->hidden)
        spriteListSetOrder(&self->sprites, self->heads[head].sprite, 0, 0);
}

/* @implements ov0:020E76B4 ds courseBarUpdate */
void courseBarUpdate(CourseBar *self)
{
    if (self->shrinks) {
        self->size = fxStep(self->size, 0xD9A, 0x19A);
        if (self->size == 0xD9A)
            self->shrinks = 0;
    } else {
        self->size = fxStep(self->size, 0x1266, 0x19A);
        if (self->size == 0x1266)
            self->shrinks = 1;
    }
    if (self->heads[self->own].sprite)
        spriteSetSize(self->heads[self->own].sprite, self->size, self->size, 0);
    for (s32 i = 0; i < RACERS; i++)
        self->heads[i].progress = fxStep(self->heads[i].progress, self->heads[i].target, 3);
    if (!self->hidden) {
        for (s32 i = 0; i < RACERS; i++) {
            if (self->heads[i].sprite) {
                s32 x, y;
                courseBarGetPos(self, self->heads[i].progress, &x, &y);
                self->heads[i].sprite->moveTo(x << 12, y << 12);
            }
        }
        self->drawLines();
        spriteListDraw(&self->sprites);
    }
}

}
