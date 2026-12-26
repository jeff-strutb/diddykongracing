/* bossbar.cpp: the bar on the upper edge of the touch screen in a boss race, from the start to the finish. The heads of
   the player and of the boss go along it as far as the two have come. */
#include "ds.h"
#include "nitro.h"
#include "racecontrol.h"

#define BAR_HEADS 2
#define BAR_LINES 5

typedef struct { s32 x, y; } BarPoint;

typedef struct {
    fx32 progress;                              /* 00: 0 to 1, as it is shown */
    fx32 target;                                /* 04 */
    s32 icon;                                   /* 08: -1 none */
    s32 palette;                                /* 0C */
    s16 order;                                  /* 10 */
    ScreenSprite *sprite;                       /* 14 */
} BossBarHead;                                  /* 18 */

struct BossBar {
    virtual void drawLines();                   /* +00 */
    u8 hidden;                                  /* 04 */
    BossBarHead heads[BAR_HEADS];               /* 08 */
    ScreenSprite *frame[3];                     /* 38: a piece of the line, its two ends */
    u32 count;                                  /* 44: of the heads */
};

extern "C" {

extern const BarPoint bossBarLinePlaces[BAR_LINES];        /* where the pieces of the line are */
extern ScreenSprites *gSprites;               /* those of the touch screen */

ScreenSprite *spriteListAddAt(ScreenSprites *sprites, s32 image, s32 palette, s32 x, s32 y, s32 a);
void spriteDrawAt(ScreenSprite *sprite, s32 x, s32 y, s32 flags);
void spriteSetPriority(ScreenSprite *sprite, s32 priority);
void spriteListSetOrder(ScreenSprites *sprites, ScreenSprite *sprite, s32 order, s32 a);
fx32 fxLerp(fx32 a, fx32 b, fx32 t);
fx32 fxStep(fx32 x, fx32 to, fx32 step);
s32 fxClamp(s32 x, s32 low, s32 high);

void bossBarGetPos(BossBar *self, fx32 progress, s32 *x, s32 *y);

/* @implements ov3:020ECE00 ds bossBarReset */
void bossBarReset(BossBar *self)
{
    self->hidden = 1;
    for (s32 i = 0; i < BAR_HEADS; i++)
        self->heads[i].icon = -1;
}

/* @implements ov3:020ECE14 ds bossBarHide */
void bossBarHide(BossBar *self)
{
    s32 i;                                      /* one counter for both loops, as the registers show */

    if (!self->hidden) {
        self->hidden = 1;
        for (i = 0; i < 3; i++) {
            self->frame[i]->destroy();
            self->frame[i] = NULL;
        }
        for (i = 0; i < self->count; i++) {
            self->heads[i].sprite->destroy();
            self->heads[i].sprite = NULL;
        }
    }
}

/* @implements ov3:020ECE5C ds bossBarShow */
void bossBarShow(BossBar *self)
{
    if (self->hidden) {
        self->hidden = 0;
        self->frame[0] = spriteListAddAt(gSprites, 0x8EC, 0x8E9, 32, 0, 1);
        self->frame[1] = spriteListAddAt(gSprites, 0x8F1, 0x8E9, 0, 0, 1);
        self->frame[2] = spriteListAddAt(gSprites, 0x8F2, 0x8E9, 224, 0, 1);
        for (s32 i = 0; i < 3; i++)
            spriteSetPriority(self->frame[i], 1);
        for (u32 i = 0; i < self->count; i++) {
            s32 x, y;
            bossBarGetPos(self, self->heads[i].progress, &x, &y);
            ScreenSprite *head = spriteListAddAt(gSprites, self->heads[i].icon, self->heads[i].palette, x, y, 1);
            self->heads[i].sprite = head;
            spriteListSetOrder(gSprites, head, self->heads[i].order, 0);
            spriteSetPriority(self->heads[i].sprite, 0);
        }
    }
}

/* @implements ov3:020ECF2C ds bossBarDrawLines
   one sprite drawn five times */
void bossBarDrawLines(BossBar *self)
{
    for (s32 i = 0; i < BAR_LINES; i++)
        spriteDrawAt(self->frame[0], bossBarLinePlaces[i].x, bossBarLinePlaces[i].y, 0);
}

/* @implements ov3:020ECF50 ds bossBarGetPos */
void bossBarGetPos(BossBar *self, fx32 progress, s32 *x, s32 *y)
{
    *x = fxLerp(12 << 12, 244 << 12, progress) >> 12;
    *y = 12;
}

/* @implements ov3:020ECF70 ds bossBarAdd
   one more head; gives its number */
s32 bossBarAdd(BossBar *self, fx32 progress, s32 icon, s32 palette)
{
    self->heads[self->count].target = progress;
    self->heads[self->count].progress = progress;
    self->heads[self->count].icon = icon;
    self->heads[self->count].palette = palette;
    if (!self->hidden) {
        s32 x, y;
        bossBarGetPos(self, progress, &x, &y);
        self->heads[self->count].sprite = spriteListAddAt(gSprites, icon, palette, x, y, 1);
        spriteSetPriority(self->heads[self->count].sprite, 0);
    }
    self->count++;
    return self->count - 1;
}

/* @implements ov3:020ECFF4 ds bossBarRemove */
void bossBarRemove(BossBar *self, s32 head)
{
    if (self->heads[head].sprite)
        self->heads[head].sprite->destroy();
    self->heads[head].sprite = NULL;
}

/* @implements ov3:020ED014 ds bossBarSetProgress
   never back */
void bossBarSetProgress(BossBar *self, s32 head, fx32 progress)
{
    if (progress > self->heads[head].target)
        self->heads[head].target = fxClamp(progress, 0, FX_ONE);
}

/* @implements ov3:020ED038 ds bossBarSetPlace
   the heads of a boss race stay as they are, whoever leads */
void bossBarSetPlace(BossBar *self, s32 head, s32 place)
{
}

/* @implements ov3:020ED03C ds bossBarRaise
   in front of the other */
void bossBarRaise(BossBar *self, s32 head)
{
    self->heads[head].order = 2;
    if (!self->hidden)
        spriteListSetOrder(gSprites, self->heads[head].sprite, 2, 0);
}

/* @implements ov3:020ED064 ds bossBarUpdate */
void bossBarUpdate(BossBar *self)
{
    if (!self->hidden) {
        for (s32 i = 0; i < BAR_HEADS; i++) {
            if (self->heads[i].sprite && self->heads[i].progress != self->heads[i].target) {
                s32 x, y;
                self->heads[i].progress = fxStep(self->heads[i].progress, self->heads[i].target, 3);
                bossBarGetPos(self, self->heads[i].progress, &x, &y);
                self->heads[i].sprite->moveTo(x << 12, y << 12);
            }
        }
        self->drawLines();
    }
}

}
