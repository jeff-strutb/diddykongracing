/* particles.cpp: the swarm of particles that smoke, sparks and trails are built on. The swarm keeps one list for each
   thing its particles have (place, speed, angle, size, colour, life), all in one piece of memory, and only those the
   kind asks for. A particle that is over is marked, and after each step the last ones move into the places of the
   marked. The kinds give their own spawn and step; the ones here are a fountain. */
#include "particles.h"

extern const u8 vtParticlesWhole[];                   /* the table of the swarm itself, and the one of its drawn part */
extern u8 vtParticles[];
extern Random16 gRandom16;

extern "C" {

void *modelFileParts(void *file);
void modelPartVertices(void *part);
void *modelFileTextureSet(void *file);
u32 *modelFileTextureNames(void *file);
void textureSetAdd(void *palettes, s32 a);
void *heapAlloc(s32 size, s32 tag);
void heapFree(void *p);

void particlesFree(Particles *self);
void particlesAlloc(Particles *self, u32 parts);
void particlesResetAngle(Particles *self, s32 i);
void particlesCompact(Particles *self);

/* @implements main:020202C0 ds particlesInit */
Particles *particlesInit(Particles *self)
{
    solidObjectInit(self);
    *(const void **) self = vtParticlesWhole;
    self->vtDrawn = vtParticles;
    self->memory = NULL;
    self->offset = NULL;
    self->velocity = NULL;
    self->size = NULL;
    self->cosine = NULL;
    self->sine = NULL;
    self->life = NULL;
    self->colour = NULL;
    self->dead = NULL;
    self->plain = 0;
    self->opaque = 0;
    self->unseenToo = 1;
    self->drawColour = 0x7FFF;
    self->drawScale = FX_ONE;
    self->max = 0;
    self->count = 0;
    self->drawFlags = 0;
    return self;
}

/* @implements main:02020350 ds particlesDestroy */
Particles *particlesDestroy(Particles *self)
{
    *(const void **) self = vtParticlesWhole;
    self->vtDrawn = vtParticles;
    particlesFree(self);
    solidObjectDestroy2(self);
    return self;
}

/* @implements main:02020374 ds particlesDelete */
Particles *particlesDelete(Particles *self)
{
    *(const void **) self = vtParticlesWhole;
    self->vtDrawn = vtParticles;
    particlesFree(self);
    solidObjectDestroy2(self);
    objectFree(self);
    return self;
}

/* @implements main:0202039C ds particlesDestroyBase */
Particles *particlesDestroyBase(Particles *self)
{
    *(const void **) self = vtParticlesWhole;
    self->vtDrawn = vtParticles;
    particlesFree(self);
    solidObjectDestroy2(self);
    return self;
}

/* @implements main:020203C0 ds particlesUpdate
   one new particle a frame while there is room */
void particlesUpdate(Particles *self)
{
    self->stepAll();
    if (self->max - self->count > 0)
        particlesEmit(self, 1);
}

/* @implements main:020203E8 ds particlesCreate */
void particlesCreate(Particles *self, u32 parts, s32 max)
{
    self->max = max;
    particlesAlloc(self, parts);
}

#define PARTICLE_ALIGN(n) (((n) + 3) & ~3)

/* @implements main:020203F8 ds particlesAlloc
   one piece of memory for the lists that are asked for; the marks of the dead are always there */
void particlesAlloc(Particles *self, u32 parts)
{
    s32 total;
    u16 at, offset, velocity, angle, cosine, sine, size, colour, age, dead, life;

    parts |= PARTICLE_DEAD;
    self->parts = parts;
    total = 0;
    if (parts & PARTICLE_POS) {
        at = total;
        total += PARTICLE_ALIGN(self->max * 12);
    }
    if (parts & PARTICLE_OFFSET) {
        offset = total;
        total += PARTICLE_ALIGN(self->max * 6);
    }
    if (parts & PARTICLE_VELOCITY) {
        velocity = total;
        total += PARTICLE_ALIGN(self->max * 6);
    }
    if (parts & PARTICLE_ANGLE) {
        angle = total;
        total += PARTICLE_ALIGN(self->max * 2);
        cosine = total;
        total += PARTICLE_ALIGN(self->max * 2);
        sine = total;
        total += PARTICLE_ALIGN(self->max * 2);
    }
    if (parts & PARTICLE_SIZE) {
        size = total;
        total += PARTICLE_ALIGN(self->max * 2);
    }
    if (parts & PARTICLE_COLOUR) {
        colour = total;
        total += PARTICLE_ALIGN(self->max * 2);
    }
    if (parts & PARTICLE_AGE) {
        age = total;
        total += PARTICLE_ALIGN(self->max * 2);
    }
    if (parts & PARTICLE_DEAD) {
        dead = total;
        total += PARTICLE_ALIGN(self->max);
    }
    if (parts & PARTICLE_LIFE) {
        life = total;
        total += PARTICLE_ALIGN(self->max);
    }
    particlesFree(self);
    self->memory = (u8 *) heapAlloc(total, 0x1F);
    if (parts & PARTICLE_POS) {
        self->at = (Vec *) (self->memory + at);
        self->drawFlags |= 4;
    }
    if (parts & PARTICLE_OFFSET)
        self->offset = (Vec16 *) (self->memory + offset);
    if (parts & PARTICLE_VELOCITY)
        self->velocity = (Vec16 *) (self->memory + velocity);
    if (parts & PARTICLE_ANGLE) {
        self->angle = (u16 *) (self->memory + angle);
        self->cosine = (s16 *) (self->memory + cosine);
        self->sine = (s16 *) (self->memory + sine);
    }
    if (parts & PARTICLE_SIZE)
        self->size = (s16 *) (self->memory + size);
    if (parts & PARTICLE_COLOUR)
        self->colour = (u16 *) (self->memory + colour);
    if (parts & PARTICLE_AGE)
        self->age = (u16 *) (self->memory + age);
    if (parts & PARTICLE_DEAD)
        self->dead = self->memory + dead;
    if (parts & PARTICLE_LIFE)
        self->life = self->memory + life;
}

/* @implements main:02020638 ds particlesFree */
void particlesFree(Particles *self)
{
    if (self->memory) {
        heapFree(self->memory);
        self->memory = NULL;
    }
}

/* @implements main:02020650 ds particlesSetMax */
void particlesSetMax(Particles *self, u16 max)
{
    self->max = max;
}

/* @implements main:02020658 ds particlesSetTexture
   the first texture of a file */
void particlesSetTexture(Particles *self, void *file)
{
    void *palettes;

    modelPartVertices(modelFileParts(file));
    self->textureFile = file;
    palettes = modelFileTextureSet(file);
    if (palettes)
        textureSetAdd(palettes, 0);
    self->texture = textureUse(*modelFileTextureNames(file), 0);
}

/* @implements main:02020690 ds particlesSpawn
   upward, a little to the side */
void particlesSpawn(Particles *self, u16 i)
{
    particlesSetOffset(self, i, 0, 0, 0);
    particlesSetSpread(self, i, 0x800, 0x19A, 0x19A);
    particlesResetAngle(self, i);
    self->size[i] = FX_ONE;
}

/* @implements main:020206CC ds particlesStep
   falls, and begins anew when it is below the swarm */
void particlesStep(Particles *self, u16 i)
{
    particlesAddRise(self, i, -20);
    particlesMoveOffset(self, i);
    if (self->offset[i].y < 0)
        self->spawn(i);
}

/* @implements main:02020704 ds particlesEmit
   n new ones, as many as there is room for */
void particlesEmit(Particles *self, u16 n)
{
    s32 i, room;

    if (self->unseenToo || (self->seen & 3)) {
        i = self->count;
        room = self->max - i;
        if (n > room)
            n = room;
        if (n) {
            for (; i < self->count + n; i++)
                self->spawn(i);
            self->count += n;
        }
    }
}

/* @implements main:02020768 ds particlesStepAll */
void particlesStepAll(Particles *self)
{
    s32 i;
    for (i = 0; i < self->count; i++)
        self->step(i);
    particlesCompact(self);
}

/* @implements main:02020798 ds particlesCompact
   the last one that lives goes into the first place that is free, and so on. The count goes down by the moved ones only:
   dead ones at the end come back for one more step, and one is always left when the first is the last. */
void particlesCompact(Particles *self)
{
    s32 last, i;

    i = 0;
    last = self->count - 1;

    while (last >= i) {
        while (self->dead[last] && last >= 0) {
            self->dead[last] = 0;
            last--;
        }
        if (last <= 0) {
            if (last == 0) {
                self->count = 1;
                return;
            }
            if (last < 0) {
                self->count = 0;
                return;
            }
        }
        while (!self->dead[i] && i <= last)
            i++;
        if (i > last)
            break;
        self->copy(i, last);
        last--;
        i++;
        self->count--;
    }
}

/* @implements main:02020814 ds particlesKill */
void particlesKill(Particles *self, s32 i)
{
    self->dead[i] = 1;
}

/* @implements main:02020820 ds particlesCopy */
void particlesCopy(Particles *self, u16 to, u16 from)
{
    if (self->parts & PARTICLE_POS) {
        self->at[to] = self->at[from];
    }
    if (self->parts & PARTICLE_OFFSET) {
        self->offset[to] = self->offset[from];
    }
    if (self->parts & PARTICLE_VELOCITY) {
        self->velocity[to] = self->velocity[from];
    }
    if (self->parts & PARTICLE_ANGLE) {
        self->angle[to] = self->angle[from];
        self->cosine[to] = self->cosine[from];
        self->sine[to] = self->sine[from];
    }
    if (self->parts & PARTICLE_SIZE)
        self->size[to] = self->size[from];
    if (self->parts & PARTICLE_COLOUR)
        self->colour[to] = self->colour[from];
    if (self->parts & PARTICLE_AGE)
        self->age[to] = self->age[from];
    if (self->parts & PARTICLE_DEAD)
        self->dead[to] = self->dead[from];
    if (self->parts & PARTICLE_LIFE)
        self->life[to] = self->life[from];
}

/* @implements main:02020958 ds particlesSetScale */
void particlesSetScale(Particles *self, s16 scale)
{
    self->drawScale = scale;
}

/* @implements main:02020960 ds particlesSetColour */
void particlesSetColour(Particles *self, u16 colour)
{
    self->drawColour = colour;
}

/* @implements main:02020968 ds particlesSetOffset */
void particlesSetOffset(Particles *self, s32 i, s16 x, s16 y, s16 z)
{
    Vec16 *v = &self->offset[i];
    v->x = x;
    v->y = y;
    v->z = z;
}

/* @implements main:0202098C ds particlesSetPos */
void particlesSetPos(Particles *self, s32 i, fx32 x, fx32 y, fx32 z)
{
    Vec *v = &self->at[i];
    v->x = x;
    v->y = y;
    v->z = z;
}


/* @implements main:020209A4 ds particlesSetOffsetIn
   anywhere in a ball; its radius is meant to be squared for the test but is taken three times */
void particlesSetOffsetIn(Particles *self, s32 i, fx32 radius)
{

    if (radius == 0) {
        Vec16 *v = &self->offset[i];
        v->x = 0;
        v->y = 0;
        v->z = 0;
        return;
    }
    fx32 limit = FX_MulFunc(radius, FX_MulFunc(radius, radius));
    s16 wide = FX_MulFunc(radius, 0x2000);
    Vec16 *v = &self->offset[i];
    do {
        v->x = MATH_Rand16(&gRandom16, wide) - radius;
        v->y = MATH_Rand16(&gRandom16, wide) - radius;
        v->z = MATH_Rand16(&gRandom16, wide) - radius;
    } while (FX_MulFunc(v->x, v->x) + FX_MulFunc(v->y, v->y) + FX_MulFunc(v->z, v->z) > limit);
}

/* @implements main:02020AA4 ds particlesSetPosIn
   anywhere in a ball around the origin of the world */
void particlesSetPosIn(Particles *self, s32 i, fx32 radius)
{
    fx32 limit = FX_MUL(radius, radius);
    Vec *v = &self->at[i];
    do {
        v->x = actorRand(radius * 2) - radius;
        v->y = actorRand(radius * 2) - radius;
        v->z = actorRand(radius * 2) - radius;
    } while (FX_MulFunc(v->x, v->x) + FX_MulFunc(v->y, v->y) + FX_MulFunc(v->z, v->z) > limit);
}

/* @implements main:02020BB4 ds particlesSetVelocity */
void particlesSetVelocity(Particles *self, s32 i, s16 x, s16 y, s16 z)
{
    Vec16 *v = &self->velocity[i];
    v->x = x;
    v->y = y;
    v->z = z;
}

/* @implements main:02020BD8 ds particlesSetSpread
   a speed in a cone around the way up. With loose the speed up is doubled first and then changed by up to that much. */
void particlesSetSpread(Particles *self, s32 i, s16 up, s16 wide, s16 loose)
{
    fx32 limit = (s16) FX_MulFunc(wide, wide);
    s16 range = FX_MulFunc(wide, 0x2000);
    Vec16 *v = &self->velocity[i];

    do {
        v->x = MATH_Rand16(&gRandom16, range) - wide;
        v->z = MATH_Rand16(&gRandom16, range) - wide;
    } while (FX_MulFunc(v->x, v->x) + FX_MulFunc(v->z, v->z) > limit);
    if (loose)
        up += up + (long) MATH_Rand16(&gRandom16, FX_MulFunc(loose, 0x2000)) - loose;
    v->y = up;
    VEC_Fx16Normalize(v, v);
    v->x = up * v->x >> 12;
    v->y = up * v->y >> 12;
    v->z = up * v->z >> 12;
}

static inline fx32 particlesSquareInline(fx32 x, fx32 y, fx32 z)
{
    return FX_MUL(x, x) + FX_MUL(y, y) + FX_MUL(z, z);
}

/* @implements main:02020D00 ds particlesSetVelocityIn
   any way, no faster than this */
void particlesSetVelocityIn(Particles *self, s32 i, s16 speed)
{
    fx32 limit;
    Vec16 *v;

    if (speed == 0) {
        v = &self->velocity[i];
        v->x = 0;
        v->y = 0;
        v->z = 0;
        return;
    }
    limit = FX_MUL(speed, speed);
    v = &self->velocity[i];
    do {
        v->x = actorRand(speed * 2) - speed;
        v->y = actorRand(speed * 2) - speed;
        v->z = actorRand(speed * 2) - speed;
    } while (particlesSquareInline(v->x, v->y, v->z) > limit);
}

/* @implements main:02020E90 ds particlesResetAngle */
void particlesResetAngle(Particles *self, s32 i)
{
    self->angle[i] = 0;
    self->cosine[i] = FX_ONE;
    self->sine[i] = 0;
}

/* @implements main:02020EB4 ds particlesSetAnyAngle */
void particlesSetAnyAngle(Particles *self, s32 i)
{
    fx32 sine;
    fx32 angle = actorRand(0x100000);
    self->angle[i] = angle >> 4;
    self->cosine[i] = fxSinCos(angle, &sine);
    self->sine[i] = sine;
}

/* @implements main:02020F08 ds particlesSetAngle */
void particlesSetAngle(Particles *self, s32 i, fx32 angle)
{
    fx32 sine;
    self->angle[i] = angle >> 4;
    self->cosine[i] = fxSinCos(angle, &sine);
    self->sine[i] = sine;
}

/* @implements main:02020F30 ds particlesSetAnyLife */
void particlesSetAnyLife(Particles *self, s32 i, s32 least, s32 most)
{
    self->life[i] = least + actorRand(most - least);
}

/* @implements main:02020F7C ds particlesAddRise */
void particlesAddRise(Particles *self, s32 i, s32 add)
{
    self->velocity[i].y += add;
}

/* @implements main:02020F94 ds particlesMoveOffset */
void particlesMoveOffset(Particles *self, s32 i)
{
    Vec16 *v = &self->offset[i];
    Vec16 *by = &self->velocity[i];
    v->x += by->x;
    v->y += by->y;
    v->z += by->z;
}

/* @implements main:02020FCC ds particlesMove */
void particlesMove(Particles *self, s32 i)
{
    Vec *v = &self->at[i];
    Vec16 *by = &self->velocity[i];
    v->x += by->x;
    v->y += by->y;
    v->z += by->z;
}

/* @implements main:02021008 ds particlesGrow */
void particlesGrow(Particles *self, s32 i, fx32 by)
{
    self->size[i] = FX_MulFunc(self->size[i], by);
}

/* @implements main:02021024 ds particlesFade
   down to 1, the last trace: the kinds end a particle there */
void particlesFade(Particles *self, s32 i)
{
    s32 life = self->life[i] - 1;
    if (life < 1)
        life = 1;
    self->life[i] = life;
}

/* @implements main:02021038 ds particlesDraw */
void particlesDraw(Particles *self, u8 *view)
{
    GXDLInfo list;
    Texture texture;

    if (self->count == 0)
        return;
    drawListBegin(&list);
    textureGetState(self->texture, &texture);
    if (self->plain) {
        billboardsDraw(view + 0xC, &list, &self->pos, self->drawScale, self->drawColour, self->offset, self->size,
                      self->count, self->drawFlags, &texture);
    } else {
        u8 *life = self->life;
        if (self->opaque)
            life = NULL;
        if (self->drawFlags & 4) {
            Vec none = { 0, 0, 0 };
            billboardsDrawEach(view + 0xC, &list, &none, self->drawScale, self->drawColour, self->at, self->size, self->sine,
                          self->cosine, self->life, self->colour, self->count, self->drawFlags, &texture);
        } else {
            billboardsDrawEach(view + 0xC, &list, &self->pos, self->drawScale, self->drawColour, self->offset, self->size,
                          self->sine, self->cosine, life, self->colour, self->count, self->drawFlags, &texture);
        }
    }
    drawListEnd(&list);
}

/* @implements main:02021188 ds particlesDrawFromList
   from the drawn part to the whole */
asm void particlesDrawFromList(void)
{
    push {r2}
    ldr r2, =0xFFFFFFB8
    add r0, r2, r0
    pop {r2}
    mov r12, r2
    ldr r2, =particlesDraw
    push {r2}
    mov r2, r12
    pop {pc}
}

}
