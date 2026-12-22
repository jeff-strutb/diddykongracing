/* fish.c: a fish that swims a figure of eight round its place, rises now and then, and beats its
 * tail as it moves. It is a mesh of eight triangles of its own.
 */
#include "kinds.h"

#define FISH_TRIANGLES 8
#define FISH_VERTICES 6
#define TAIL_LEFT 4                     /* the vertices that move, and the ones they hang on */
#define TAIL_RIGHT 5
#define BODY_LEFT 2
#define BODY_RIGHT 3

extern Vec3s gFishCorners[FISH_VERTICES];
extern Triangle gFishTriangles[FISH_TRIANGLES];

void objectFree(Object *obj);
void objectMoveAnywhere(void);
s32 objectMove(Object *obj, f32 x, f32 y, f32 z);
s32 cameraGetLayout(void);
s32 randomRange(s32 low, s32 high);
s32 mathAtan2f(f32 x, f32 z);
f32 mathSinf(s16 angle);
f32 mathCosf(s16 angle);
s32 mathSin(s16 angle);
f32 sqrtf(f32 x);

/* @implements 0x80036C30 us fishInit
   WHAT IT DOES: sets a fish up and copies its mesh
   HOW: a new fish starts anywhere on its way; the texture coordinates are quarters of the texture
   WAITS: no
   entry: the object, its entry, not 0 when it was made before; exit: the fish's data and place */
void fishInit(Object *obj, FishEntry *entry, s32 again) {
    Fish *fish;
    s32 i;
    s32 width;
    f32 x;
    f32 z;
    f32 sine;
    f32 cosine;
    f32 side;
    s32 height;
    s32 next;

    fish = obj->data.any;
    fish->speed = entry->speed << 4;
    fish->yaw = entry->yaw << 8;
    fish->radius = entry->radius;
    fish->jumpHeight = entry->jumpHeight;
    fish->x = entry->common.x;
    fish->y = entry->common.y;
    fish->z = entry->common.z;
    if (again == 0) {
        fish->angle = randomRange(0, 0x10000);
        fish->tailAngle = randomRange(0, 0x10000);
        fish->tail = randomRange(0, 0x10000);
        fish->riseTime = 0;
    } else {
        fish->angle = 0x4000;
        obj->trans.yaw = fish->yaw;
    }
    x = mathSinf(fish->angle << 1) * fish->radius;
    z = mathCosf(fish->angle) * fish->radius;
    sine = mathSinf(fish->yaw);
    cosine = mathCosf(fish->yaw);
    side = x;
    x = side * cosine + z * sine;
    z = z * cosine - side * sine;
    obj->trans.x = fish->x;
    obj->trans.z = fish->z;
    objectMoveAnywhere();
    objectMove(obj, x, 0.0f, z);
    if (again == 0) {
        for (i = 0; i < FISH_TRIANGLES; i++) {
            fish->triangles[i].vi.s.flags = gFishTriangles[i].vi.s.flags;
            fish->triangles[i].vi.s.vi0 = gFishTriangles[i].vi.s.vi0;
            fish->triangles[i].vi.s.vi1 = gFishTriangles[i].vi.s.vi1;
            fish->triangles[i].vi.s.vi2 = gFishTriangles[i].vi.s.vi2;
        }
        next = 0;
        for (i = 0; i < FISH_VERTICES; i++) {
            fish->vertices[i].x = ((s16 *) gFishCorners)[next];
            fish->vertices[i].y = ((s16 *) gFishCorners)[next + 1];
            fish->vertices[i].z = ((s16 *) gFishCorners)[next + 2];
            fish->vertices[i].r = 255;
            fish->vertices[i].g = 255;
            fish->vertices[i].b = 255;
            fish->vertices[i].a = 255;
            fish->vertices[i + FISH_VERTICES].x = ((s16 *) gFishCorners)[next];
            fish->vertices[i + FISH_VERTICES].y = ((s16 *) gFishCorners)[next + 1];
            fish->vertices[i + FISH_VERTICES].z = ((s16 *) gFishCorners)[next + 2];
            fish->vertices[i + FISH_VERTICES].r = 255;
            fish->vertices[i + FISH_VERTICES].g = 255;
            fish->vertices[i + FISH_VERTICES].b = 255;
            fish->vertices[i + FISH_VERTICES].a = 255;
            next += 3;
        }
        fish->buffer = 1;
    }
    obj->trans.scale = entry->scale * 0.01f;
    if (entry->modelIndex < obj->header->numberOfModelIds) {
        fish->texture = ((Texture **) obj->models)[entry->modelIndex];
    } else {
        fish->texture = ((Texture **) obj->models)[0];
    }
    if (fish->texture != NULL) {
        width = (fish->texture->width - 1) << 5;
        height = (fish->texture->height - 1) << 5;
    } else {
        width = 0;
        height = 0;
    }
    for (i = 0; i < FISH_TRIANGLES; i++) {
        fish->triangles[i].u0 = (gFishTriangles[i].u0 * width) >> 2;
        fish->triangles[i].v0 = (gFishTriangles[i].v0 * height) >> 2;
        fish->triangles[i].u1 = (gFishTriangles[i].u1 * width) >> 2;
        fish->triangles[i].v1 = (gFishTriangles[i].v1 * height) >> 2;
        fish->triangles[i].u2 = (gFishTriangles[i].u2 * width) >> 2;
        fish->triangles[i].v2 = (gFishTriangles[i].v2 * height) >> 2;
    }
}

/* @implements 0x800370D4 us fishLoop
   WHAT IT DOES: swims a fish on; it goes away when a cutscene or menu camera is on
   HOW: along the figure of eight, one frame in eight choosing to rise or sink to a new height; it
   looks where it goes, and its tail beats faster the further it moved
   WAITS: no
   entry: the object, frames; exit: its place, turn and the buffer of vertices to draw */
void fishLoop(Object *obj, s32 updateRate) {
    f32 x;
    f32 y;
    f32 z;
    f32 dx;
    f32 dy;
    f32 dz;
    f32 flat;
    f32 distance;
    f32 sine;
    f32 cosine;
    f32 side;
    s32 angle;
    s32 up;
    s32 down;
    s32 cosineTail;
    s32 sineTail;
    Fish *fish;
    Vertex *vertices;

    if (cameraGetLayout() > 0) {
        objectFree(obj);
        return;
    }
    fish = obj->data.any;
    y = obj->trans.y;
    if (fish->riseTime != 0) {
        if (fish->riseTime >= updateRate) {
            y += obj->velY * updateRate;
            fish->riseTime -= updateRate;
        } else {
            y += obj->velY * fish->riseTime;
            fish->riseTime = 0;
        }
    } else if (randomRange(0, 7) == 0 && fish->jumpHeight >= 1.0f) {
        fish->riseTime = randomRange(160, 255);
        angle = randomRange(0, (s32) fish->jumpHeight);
        obj->velY = fish->y - obj->trans.y;
        if (obj->trans.y < fish->y) {
            obj->velY += angle;
        } else {
            obj->velY -= angle;
        }
        obj->velY /= fish->riseTime;
    }
    fish->angle += updateRate * fish->speed;
    x = mathSinf(fish->angle << 1) * fish->radius;
    z = mathCosf(fish->angle) * fish->radius;
    sine = mathSinf(fish->yaw);
    cosine = mathCosf(fish->yaw);
    side = x;
    x = side * cosine + z * sine;
    z = z * cosine - side * sine;
    x += fish->x;
    z += fish->z;
    dx = obj->trans.x - x;
    dy = obj->trans.y - y;
    dz = obj->trans.z - z;
    obj->trans.x = obj->trans.y = obj->trans.z = 0.0f;
    objectMoveAnywhere();
    objectMove(obj, x, y, z);
    distance = sqrtf(dy * dy + (dx * dx + dz * dz));
    flat = sqrtf(dx * dx + dz * dz);
    fish->tail += (s32) (distance * 1536.0f);
    obj->trans.yaw = mathAtan2f(dx, dz);
    angle = mathAtan2f(-dy, flat);
    up = (angle - obj->trans.pitch) & 0xFFFF;
    down = (obj->trans.pitch - angle) & 0xFFFF;
    if (up < down) {
        obj->trans.pitch += (up * updateRate) >> 3;
    } else {
        obj->trans.pitch -= (down * updateRate) >> 3;
    }
    fish->buffer = 1 - fish->buffer;
    vertices = &fish->vertices[fish->buffer * FISH_VERTICES];
    angle = mathSin(fish->tail) >> 3;
    cosineTail = mathCosf(angle) * 32.0f;
    sineTail = mathSinf(angle) * 32.0f;
    vertices[TAIL_LEFT].x = vertices[BODY_LEFT].x + sineTail;
    vertices[TAIL_LEFT].z = vertices[BODY_LEFT].z + cosineTail;
    vertices[TAIL_RIGHT].x = vertices[BODY_RIGHT].x + sineTail;
    vertices[TAIL_RIGHT].z = vertices[BODY_RIGHT].z + cosineTail;
}
