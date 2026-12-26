/* boss.c: what all bosses share: their making and unmaking, the start of a race, the drawing, and the call each has to
   give a little after it is hit. */
#include "ds.h"
#include "nitro.h"
#include "bossrace.h"

extern const BossVt vtBoss;
extern const void *const vtBossPart[];
extern const BossMethod bossSetOffRun;
extern const BossMethod bossHaltWait;
extern struct { s32 pad0; void *ground; } *gGround;        /* the ground of the track */
extern void *gCoursePath;                                /* the path of the course */
extern void *gTrack;

/* The drawing of one model: the colours are taken from the ground under it. */
typedef struct { u8 pad0[0x14]; u32 colour; u16 alpha; u8 pad1A[0x352]; } DrawState;
typedef struct { u8 pad0[0x24]; } LightState;

void *surfaceHitsFlags(void *hit);
fx32 fxAtan2(fx32 y, fx32 x);
void drawListBegin(DrawState *self);
void drawListEnd(DrawState *self);
void keptListBegin(void *model, s16 *polygon, DrawState *state);
void keptListDraw(s32 polygon);
void keptListEnd(s32 polygon, DrawState *state);
void shadowDraw(void *ground, u32 *colour, s32 a, Vec *at, fx32 scale, LightState *light, DrawState *state, s32 b, s32 c);
s32 trackPartsGetSpeed(void *self, void *want, s32 now, fx32 up, fx32 down);
void objectSetState(Boss *self, BossMethod next);
void solidObjectInit(Boss *self);
void solidObjectDestroy2(Boss *self);
void solidObjectGetAreas(void);
void modelSetBrightness(BossModel *self, s16 tilt);
s32 modelGetBrightness(BossModel *self);
void modelFinish(BossModel *self, DrawState *state);
void modelPose(BossModel *self, void *anim, void *camera, Mtx43 *matrix, DrawState *state, s32 a);
void textureGetState(s32 light, LightState *state);
BOOL soundIsPlaying(s32 sound);
void soundStop(s32 sound);
void splineInit(void *self);
void splineDestroy(void *self);
void splineGetMatrix(void *self, s32 *angle, Vec *pos, Vec *velocity, Mtx43 *matrix);
void objectFree(void *p);
s32 coursePathFind(void *path, Vec *at);
void mapRemove(Boss *self);

/* @implements ov3:020E4D20 ds bossInit */
Boss *bossInit(Boss *self)
{
    solidObjectInit(self);
    self->vt = &vtBoss;
    self->vt2 = vtBossPart;
    splineInit(&self->body);
    self->barIcon = -1;
    self->difficulty = 0;
    return self;
}

/* @implements ov3:020E4D54 ds bossDestroy */
Boss *bossDestroy(Boss *self)
{
    self->vt = &vtBoss;
    self->vt2 = vtBossPart;
    mapRemove(self);
    splineDestroy(&self->body);
    solidObjectDestroy2(self);
    return self;
}

/* @implements ov3:020E4D80 ds bossDelete */
Boss *bossDelete(Boss *self)
{
    self->vt = &vtBoss;
    self->vt2 = vtBossPart;
    mapRemove(self);
    splineDestroy(&self->body);
    solidObjectDestroy2(self);
    objectFree(self);
    return self;
}

/* @implements ov3:020E4DB0 ds bossDestroyBase */
Boss *bossDestroyBase(Boss *self)
{
    self->vt = &vtBoss;
    self->vt2 = vtBossPart;
    mapRemove(self);
    splineDestroy(&self->body);
    solidObjectDestroy2(self);
    return self;
}

/* @implements ov3:020E4DDC ds bossStart
   finds the first point of the course and clears laps and times */
void bossStart(Boss *self)
{
    self->node = 0;
    self->node = coursePathFind(gCoursePath, &self->pos);
    self->progress = 0;
    self->lapTimes[0] = 0;
    self->lap = 0;
    self->best = 0;
    self->finished = 0;
    self->behind = 1;
    self->turnCount = 0;
    self->voice = 0;
}

/* @implements ov3:020E4E2C ds bossNothing */
void bossNothing(Boss *self)
{
}

/* @implements ov3:020E4E30 ds bossSetDifficulty */
void bossSetDifficulty(Boss *self, s32 difficulty)
{
    self->difficulty = difficulty;
}

/* @implements ov3:020E4E38 ds bossTell
   1 wait at the line, 2 get ready, 3 go */
void bossTell(Boss *self, s32 what)
{
    switch (what) {
    case 1:
        self->vt->idle(self);
        break;
    case 2:
        self->vt->ready(self);
        break;
    case 3:
        self->vt->go(self);
        break;
    }
}

/* @implements ov3:020E4E60 ds bossHalt
   it stands at the line; a boss may have one of its own */
void bossHalt(Boss *self)
{
    objectSetState(self, bossHaltWait);
}

/* @implements ov3:020E4E70 ds bossNothing2 */
void bossNothing2(Boss *self)
{
}

/* @implements ov3:020E4E74 ds bossSetOff
   the race begins */
void bossSetOff(Boss *self)
{
    objectSetState(self, bossSetOffRun);
}

/* @implements ov3:020E4E84 ds bossCallSoon */
void bossCallSoon(Boss *self)
{
    self->turnCount = 8;
}

/* @implements ov3:020E4E8C ds bossStopCall */
void bossStopCall(Boss *self)
{
    self->turnCount = 8;
}

/* @implements ov3:020E4E94 ds bossMoveBody */
void bossMoveBody(Boss *self)
{
    splineGetMatrix(&self->body, &self->bodyAngle, &self->pos, &self->velocity, &self->matrix);
}

/* @implements ov3:020E4EB4 ds bossFaceWay
   the angle from the way it looks; a quarter turn is 0x40000 */
void bossFaceWay(Boss *self)
{
    self->angle = 0x40000 - fxAtan2(self->matrix.m[2][2], self->matrix.m[2][0]);
}

/* @implements ov3:020E4ED0 ds bossTiltWithGround */
s32 bossTiltWithGround(Boss *self, void *hit)
{
    void *want = surfaceHitsFlags(hit);
    s32 tilt = trackPartsGetSpeed(gTrack, want, modelGetBrightness(&self->model), 0xCCD, 0x333);

    modelSetBrightness(&self->model, tilt);
    return tilt;
}

/* @implements ov3:020E4F14 ds bossStopVoice */
void bossStopVoice(Boss *self)
{
    if (self->voice != 0 && soundIsPlaying(self->voice)) {
        soundStop(self->voice);
        self->voice = 0;
    }
}

/* @implements ov3:020E4F40 ds bossUpdate
   gives the call once its wait is over */
void bossUpdate(Boss *self)
{
    if (self->turnCount != 0) {
        self->turnCount--;
        if (self->turnCount == 0) {
            if (self->behind == 0) {
                self->vt->say(self, 0);
            } else {
                self->vt->say(self, 1);
            }
        }
    }
}

/* @implements ov3:020E4F70 ds bossDraw */
void bossDraw(Boss *self, u8 *view)
{
    DrawState state;
    LightState light;

    drawListBegin(&state);
    textureGetState(self->light, &light);
    state.alpha = 0xF;
    shadowDraw(gGround->ground, &state.colour, 0, &self->pos, self->shadowScale, &light, &state, 0, 0);
    modelPose(&self->model, &self->anim, view + 0xC, &self->matrix, &state, 0);
    drawListEnd(&state);
    if (self->polygon == -1) {
        keptListBegin(self->model.listSize, &self->polygon, &state);
        modelFinish(&self->model, &state);
        keptListEnd(self->polygon, &state);
    }
    keptListDraw(self->polygon);
}

/* @implements ov3:020E501C ds bossPartDestroy
   from the part at 0x48 to the whole: the compiler's step */
asm void bossPartDestroy(void)
{
    push {r2}
    ldr r2, =0xFFFFFFB8
    add r0, r2, r0
    pop {r2}
    mov r12, r2
    ldr r2, =solidObjectGetAreas
    push {r2}
    mov r2, r12
    pop {pc}
}

/* @implements ov3:020E5038 ds bossPartDraw */
asm void bossPartDraw(void)
{
    push {r2}
    ldr r2, =0xFFFFFFB8
    add r0, r2, r0
    pop {r2}
    mov r12, r2
    ldr r2, =bossDraw
    push {r2}
    mov r2, r12
    pop {pc}
}
