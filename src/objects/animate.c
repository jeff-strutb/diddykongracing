/* animate.c: the hand-written function of animate.s in C: a model's vertices for its place in an
 * animation.
 */
#include "game.h"

#define NO_VERTEX -1
#define NO_FRAME -1

/* An animation: a head, the places of the first frame, then for each further frame a head and the
 * way from the frame before, a byte for each number. A head is 12 bytes: big-endian halves, the first
 * three a point, the sixth a tilt, for the character's head */
#define FRAME_HEAD 12
typedef struct ModelAnimation {
    s8 *data;                   /* 0x00 */
    s32 frames;                 /* 0x04 */
} ModelAnimation;

#define HALF(p) (((p)[0] << 8) | *(u8 *) &(p)[1])

extern Vec3s *gAnimationDeltas;

/* @draft 0x80061D30 us objectAnimate
   WHAT IT DOES: gives an object's model the vertices of its animation and frame
   HOW: the model's own copy of the moving vertices is kept at a whole frame and carried on or back
   to the wanted one, frame by frame; a new animation or frame 0 sets it up afresh. The way to the
   next frame, times the 16ths, is added for the picture, which goes to the buffer not shown.
   obj->animFrame counts 16ths of a frame.
   BUG: a modelIndex too high becomes the number of models, not the last one
   WAITS: no
   entry: the object; exit: 1, the vertices, headX to headTilt and vertexBuffer set; 0 when the
   model has no animations or nothing has changed */
s32 objectAnimate(Object *obj) {
    s32 index;
    s32 frame;
    s32 animation;
    s32 last;
    s32 key;
    s32 at;
    s32 part;
    s32 stride;
    s32 x;
    s32 y;
    s32 z;
    s32 tilt;
    ModelInstance *instance;
    ObjectModel *model;
    s16 *map;
    s16 *mapEnd;
    s8 *way;
    s8 *step;
    Vertex *vertex;
    Vec3s *places;
    Vec3s *place;
    Vec3s *end;
    Vec3s *first;

    index = obj->modelIndex;
    if (index < 0) {
        index = 0;
    }
    if (index >= obj->header->numberOfModelIds) {
        index = obj->header->numberOfModelIds;
    }
    instance = obj->models[index];
    model = instance->model;
    if (model->animations == NULL) {
        return 0;
    }
    frame = obj->animFrame;
    animation = obj->animationId;
    if (frame == instance->lastAnimFrame && animation == instance->animationId) {
        return 0;
    }
    if (animation < 0) {
        animation = 0;
    }
    if (animation >= model->numberOfAnimations) {
        animation = model->numberOfAnimations - 1;
    }
    last = 0;
    if (model->numberOfAnimations > 0) {
        last = ((ModelAnimation *) model->animations)[animation].frames - 2;
    }
    key = (u32) frame >> 4;
    if (key < 0) {                      /* never: a frame below 0 is a very high one here */
        frame = last;
        key = (u32) last >> 4;
    }
    if (last < key) {
        frame = 0;
        key = 0;
        instance->animationId = NO_FRAME;
    }
    places = (Vec3s *) instance->vertices[2];
    if (animation == instance->animationId) {
        at = instance->animationFrame;
    } else {
        at = NO_FRAME;
    }
    instance->animationId = animation;
    instance->lastAnimFrame = frame;
    instance->animationFrame = key;
    part = frame & 0xF;

    if (key == 0 || at == NO_FRAME) {
        map = (s16 *) model->movingPlaces;
        first = (Vec3s *) (((ModelAnimation *) model->animations)[animation].data + FRAME_HEAD);
        vertex = model->vertices;
        mapEnd = map + model->numberOfVertices;
        do {
            index = *map;
            if (index != NO_VERTEX) {
                places[index].x = vertex->x + first[index].x;
                places[index].y = vertex->y + first[index].y;
                places[index].z = vertex->z + first[index].z;
            }
            map++;
            vertex++;
        } while (map < mapEnd);
        at = 0;
    }

    stride = model->animatedVertexCount * 3 + FRAME_HEAD;
    if (at < key) {
        way = ((ModelAnimation *) model->animations)[animation].data + stride * (at + 2);
        do {
            step = way;
            place = places;
            way += stride;
            end = place + model->animatedVertexCount;
            do {
                place->x += step[0];
                place->y += step[1];
                place->z += step[2];
                step += 3;
                place++;
            } while (place < end);
            at++;
        } while (at < key);
    }
    if (key < at) {
        way = ((ModelAnimation *) model->animations)[animation].data + stride * (at + 2);
        do {
            way -= stride;
            place = places;
            at--;
            step = way;
            end = place + model->animatedVertexCount;
            do {
                place->x -= step[0];
                place->y -= step[1];
                place->z -= step[2];
                step += 3;
                place++;
            } while (place < end);
        } while (key < at);
    }

    step = ((ModelAnimation *) model->animations)[animation].data + stride * (at + 2);
    place = gAnimationDeltas;
    end = place + model->animatedVertexCount;
    do {
        place->x = (u32) (step[0] * part) >> 4;
        place->y = (u32) (step[1] * part) >> 4;
        place->z = (u32) (step[2] * part) >> 4;
        step += 3;
        place++;
    } while (place < end);

    step = ((ModelAnimation *) model->animations)[animation].data;
    if (key != 0) {
        step += stride * (key + 1) - FRAME_HEAD;
    }
    x = HALF(step);
    y = HALF(step + 2);
    z = HALF(step + 4);
    tilt = HALF(step + 10);
    step += stride;
    if (key == 0) {                     /* the first frame's places are halves, not bytes */
        step += stride - FRAME_HEAD;
    }
    instance->headX = x + ((u32) ((HALF(step) - x) * part) >> 4);
    instance->headY = y + ((u32) ((HALF(step + 2) - y) * part) >> 4);
    instance->headZ = z + ((u32) ((HALF(step + 4) - z) * part) >> 4);
    tilt += (u32) ((HALF(step + 10) - tilt) * part) >> 4;
    instance->headTilt = tilt;

    map = (s16 *) model->movingPlaces;
    mapEnd = map + model->numberOfVertices;
    place = gAnimationDeltas;
    index = instance->vertexBuffer ^ 1;
    instance->vertexBuffer = index;
    vertex = instance->vertices[index];
    do {
        index = *map;
        map++;
        if (index != NO_VERTEX) {
            vertex->x = places[index].x + place[index].x;
            vertex->y = places[index].y + place[index].y;
            vertex->z = places[index].z + place[index].z;
        }
        vertex++;
    } while (map < mapEnd);
    return 1;
}
