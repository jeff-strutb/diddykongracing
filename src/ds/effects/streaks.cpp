/* streaks.cpp: two emitters. The sparks fly out of one point, fewer of them the farther the view is, and fall.
   The streaks are thin triangles that point back along their speed, each a colour at its base and another at its tip;
   they die by age, so the oldest one is known and makes room for a new one when all are in use. */
#include "ds.h"

extern "C" {
#include "nitro.h"
#include "worldobject.h"

struct Sparks : Emitter {
    s32 frames;                                 /* C8: since it began */
};

struct Streaks : Emitter {
    Vec wind;                                   /* C8: added to each one's speed as it begins */
    Vec *lean;                                  /* D4: taken off each one's tip; may be none */
    fx32 radius;                                /* D8: of the ball they begin in */
    fx32 flatness;                              /* DC: of that ball, 0x1000 a round one */
    fx32 startSpeed;                            /* E0 */
    u16 colour0;                                /* E4: at the base */
    u16 tipColour;                              /* E6 */
    s32 width;                                  /* E8 */
    s32 gravity;                                /* EC */
    u8 alpha;                                   /* F0 */
    u8 onShell;                                 /* F1: they begin on the ball and not in it */
    u16 oldest;                                 /* F2 */
    u8 moves;                                   /* F4: its box goes with it */
};

extern s32 fxClamp(s32 x, s32 low, s32 high);     /* held between */
extern s32 fxWrap(s32 x, s32 low, s32 high);     /* round and round between */
extern void listVtx16(GXDLInfo *info, s16 x, s16 y, s16 z);                 /* a vertex */
extern void mtx43MoveWithin(void *eye, Mtx43 *out, Vec *pos);
extern void vecScale(fx32 by, const Vec *v, Vec *out);

void streaksAge(Streaks *self, u16 i);
void streaksDrawAll(void *eye, GXDLInfo *info, Vec *lean, u16 tipColour, s32 width, u8 alpha, Vec *at, Vec16 *speed,
                    u16 *colour, s32 count);

/* @implements main:02026A78 ds sparksStart */
void sparksStart(Sparks *self)
{
    s32 count = FX_MulFunc(30, drawBudgetPayObject(&gCameras->detail, &self->pos, self->id, 0x7FFFFFFF));

    if (count == 0) {
        objectKill(self);
        return;
    }
    particlesCreate(self, EMIT_OFFSET | EMIT_SPEED | EMIT_DEAD, count);
    particlesSetScale(self, 0x333);
    particlesSetTexture(self, assetGet(0x8D5));
    solidObjectSetBox(self, &self->pos, 0x2000, 0x2000, 0x2000);
    self->frames = 0;
    self->plain = 1;
}

/* @implements main:02026AF8 ds sparksUpdate
   eight more in each of the first thirty frames */
void sparksUpdate(Sparks *self)
{
    self->frames++;
    self->moveAll();
    if (self->frames <= 30)
        particlesEmit(self, 8);
    if (self->frames > 40)
        objectKill(self);
}

/* @implements main:02026B34 ds sparksSpawn */
void sparksSpawn(Sparks *self, u16 i)
{
    particlesSetOffsetIn(self, i, 0xCCD);
    particlesSetSpread(self, i, 0x52, 0x19A, 0x52);
}

/* @implements main:02026B58 ds sparksMove
   gone by chance, one in six a frame */
void sparksMove(Sparks *self, u16 i)
{
    particlesAddRise(self, i, -0x29);
    particlesMoveOffset(self, i);
    if (objectRandom(6) == 0)
        particlesKill(self, i);
}

/* @implements main:02026BA8 ds sparksDestroy */
Sparks *sparksDestroy(Sparks *self)
{
    particlesDestroyBase(self);
    return self;
}

/* @implements main:02026BB4 ds sparksDelete */
Sparks *sparksDelete(Sparks *self)
{
    particlesDestroyBase(self);
    objectFree(self);
    return self;
}

/* @implements main:02026BC8 ds streaksStart
   the values of a small yellow shower; who makes one changes them */
void streaksStart(Streaks *self)
{
    particlesCreate(self, EMIT_POS | EMIT_SPEED | EMIT_COLOUR | EMIT_AGE | EMIT_DEAD, 40);
    solidObjectSetBox(self, &self->pos, 0x1000, 0x1000, 0x1000);
    self->wind.x = 0;
    self->wind.y = 0;
    self->wind.z = 0;
    self->lean = NULL;
    self->radius = 0x333;
    self->startSpeed = 0x19A;
    self->colour0 = 0x7FFF;
    self->tipColour = 0x29D2;
    self->flatness = 0x2000;
    self->width = 0x29;
    self->gravity = -0x14;
    self->alpha = 31;
    self->onShell = 0;
    self->oldest = 0;
    self->moves = 1;
    self->unseen = 0;
}

/* @implements main:02026C70 ds streaksUpdate */
void streaksUpdate(Streaks *self)
{
    self->moveAll();
    if (self->moves)
        solidObjectSetBox(self, &self->pos, 0x1000, 0x1000, 0x1000);
}

/* @implements main:02026C9C ds streaksAdd
   so many more, fewer when far; where there is no room the oldest ones begin anew */
void streaksAdd(Streaks *self, s32 count)
{
    s32 left = fxClamp(FX_MulFunc(count, drawBudgetPayObject(&gCameras->detail, &self->pos, self->id, 0x7FFFFFFF)), 0, self->max);

    while (left > self->max - self->count) {
        if (self->oldest < self->count)
            self->spawn(self->oldest);
        self->oldest = fxWrap(self->oldest + 1, 0, self->count - 1);
        left--;
    }
    if (left > 0)
        particlesEmit(self, left);
}

/* @implements main:02026D38 ds streaksSpawn */
void streaksSpawn(Streaks *self, u16 i)
{
    particlesSetPosIn(self, i, self->radius);
    if (self->onShell) {
        VEC_Normalize(&self->at[i], &self->at[i]);
        vecScale(self->radius, &self->at[i], &self->at[i]);
    }
    if (self->flatness != 0x1000)
        self->at[i].y = FX_MulFunc(self->at[i].y, self->flatness);
    self->at[i].x += self->pos.x;
    self->at[i].y += self->pos.y;
    self->at[i].z += self->pos.z;
    particlesSetVelocityIn(self, i, self->startSpeed);
    self->speed[i].x += self->wind.x;
    self->speed[i].y += self->wind.y;
    self->speed[i].z += self->wind.z;
    self->colour[i] = self->colour0;
    self->age[i] = 0;
}

/* @implements main:02026E44 ds streaksMove */
void streaksMove(Streaks *self, u16 i)
{
    Vec16 *speed;

    particlesAddRise(self, i, self->gravity);
    particlesMove(self, i);
    speed = &self->speed[i];
    speed->x = FX_MulFunc(speed->x, 0xFD7);
    speed->y = FX_MulFunc(speed->y, 0xFD7);
    speed->z = FX_MulFunc(speed->z, 0xFD7);
    streaksAge(self, i);
}

/* @implements main:02026EA0 ds streaksAge
   over after forty frames; the next one is then the oldest */
void streaksAge(Streaks *self, u16 i)
{
    self->age[i]++;
    if (self->age[i] > 40) {
        particlesKill(self, i);
        if (self->count)
            self->oldest = fxWrap(i + 1, 0, self->count - 1);
        else
            self->oldest = 0;
    }
}

/* @implements main:02026EE8 ds streaksDraw */
void streaksDraw(Streaks *self, u8 *view)
{
    if (self->count) {
        GXDLInfo info;

        drawListBegin(&info);
        streaksDrawAll(view + 0xC, &info, self->lean, self->tipColour, self->width, self->alpha, self->at, self->speed,
                       self->colour, self->count);
        drawListEnd(&info);
    }
}

/* @implements main:02026F4C ds streaksDrawAll */
void streaksDrawAll(void *eye, GXDLInfo *info, Vec *lean, u16 tipColour, s32 width, u8 alpha, Vec *at, Vec16 *speed,
                    u16 *colour, s32 count)
{
    Mtx43 matrix;
    Vec none = { 0, 0, 0 };
    s32 i;

    if (!lean)
        lean = &none;
    G3C_TexImageParam(info, 0, 0, 0, 0, 0, 0, 1, 0);
    G3C_PolygonAttr(info, 0, 0, 3, 1, alpha, 0x9000);
    G3C_MtxMode(info, 1);
    G3C_PushMtx(info);
    for (i = 0; i < count; i++) {
        mtx43MoveWithin(eye, &matrix, &at[i]);
        G3C_LoadMtx43(info, &matrix);
        G3C_Begin(info, 0);
        G3C_Color(info, colour[i]);
        listVtx16(info, 0, 0, 0);
        G3C_Color(info, tipColour);
        listVtx16(info, (long) -speed[i].x - lean->x, (long) -speed[i].y - lean->y, (long) -speed[i].z - lean->z);
        G3C_Color(info, colour[i]);
        listVtx16(info, 0, -width, 0);
        G3C_End(info);
    }
    G3C_PopMtx(info, 1);
}

/* @implements main:02027074 ds streaksDestroy */
Streaks *streaksDestroy(Streaks *self)
{
    particlesDestroyBase(self);
    return self;
}

/* @implements main:02027080 ds streaksDelete */
Streaks *streaksDelete(Streaks *self)
{
    particlesDestroyBase(self);
    objectFree(self);
    return self;
}

/* @implements main:02027094 ds streaksPartDraw
   from the drawable part at 0x48 to the whole: the compiler's step */
asm void streaksPartDraw(void)
{
    push {r2}
    ldr r2, =0xFFFFFFB8
    add r0, r2, r0
    pop {r2}
    mov r12, r2
    ldr r2, =streaksDraw
    push {r2}
    mov r2, r12
    pop {pc}
}

}
