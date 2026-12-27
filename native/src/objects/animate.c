/* animate.c: a model's vertices for its place in an animation (written by hand for the console). */
#include "model.h"

#define NO_PLACE -1
#define NO_FRAME -1

/* the part (in 16ths) of a way */
#define PART(way) ((way) * part >> 4)

/* @draft 0x80061D30 us objectAnimate
   WHAT IT DOES: gives an object's model the vertices of its animation and frame
   HOW: the model's own copy of the moving vertices is kept at a whole frame and carried on or back
   to the wanted one, frame by frame; a new animation or frame 0 sets it up afresh. The way to the
   next frame, times the 16ths, is added for the picture, which goes to the buffer not shown.
   obj->animFrame counts 16ths of a frame, or of so many frames as the animation is finer.
   A modelIndex too high is the last model here; the console's game took what lay behind the models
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
    s32 count;
    s32 i;
    ModelInstance *instance;
    ObjectModel *model;
    const MotionData *motion;
    const MotionHead *head;
    const MotionStep *step;
    const s16 *map;
    Vertex *vertex;
    Vec3s *places;

    index = obj->modelIndex;
    if (index >= obj->header->numberOfModelIds) {
        index = obj->header->numberOfModelIds - 1;
    }
    if (index < 0) {
        index = 0;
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
    motion = model->animations[animation].data;
    last = model->animations[animation].frames - 2;
    key = (u32) (frame * motion->finer) >> 4;   /* a frame below 0 is a very high one here */
    if (last < key) {
        frame = 0;
        key = 0;
        instance->animationId = NO_FRAME;
    }
    if (animation == instance->animationId) {
        at = instance->animationFrame;
    } else {
        at = NO_FRAME;
    }
    instance->animationId = animation;
    instance->lastAnimFrame = frame;
    instance->animationFrame = key;
    part = frame * motion->finer & 0xF;
    places = instance->places;
    count = model->animatedVertexCount;
    map = model->movingPlaces;

    if (key == 0 || at == NO_FRAME) {
        vertex = model->vertices;
        for (i = 0; i < model->numberOfVertices; i++, vertex++) {
            index = map[i];
            if (index != NO_PLACE) {
                places[index].x = vertex->x + motion->first[index].x;
                places[index].y = vertex->y + motion->first[index].y;
                places[index].z = vertex->z + motion->first[index].z;
            }
        }
        at = 0;
    }
    for (; at < key; at++) {
        step = motion->steps + at * count;
        for (i = 0; i < count; i++) {
            places[i].x += step[i].x;
            places[i].y += step[i].y;
            places[i].z += step[i].z;
        }
    }
    while (key < at) {
        at--;
        step = motion->steps + at * count;
        for (i = 0; i < count; i++) {
            places[i].x -= step[i].x;
            places[i].y -= step[i].y;
            places[i].z -= step[i].z;
        }
    }

    step = motion->steps + key * count;
    for (i = 0; i < count; i++) {
        gAnimationDeltas[i].x = PART(step[i].x);
        gAnimationDeltas[i].y = PART(step[i].y);
        gAnimationDeltas[i].z = PART(step[i].z);
    }

    head = &motion->heads[key];
    instance->headX = head[0].x + PART(head[1].x - head[0].x);
    instance->headY = head[0].y + PART(head[1].y - head[0].y);
    instance->headZ = head[0].z + PART(head[1].z - head[0].z);
    instance->headTilt = head[0].tilt + PART(head[1].tilt - head[0].tilt);

    instance->vertexBuffer ^= 1;
    vertex = instance->vertices[instance->vertexBuffer];
    for (i = 0; i < model->numberOfVertices; i++, vertex++) {
        index = map[i];
        if (index != NO_PLACE) {
            vertex->x = places[index].x + gAnimationDeltas[index].x;
            vertex->y = places[index].y + gAnimationDeltas[index].y;
            vertex->z = places[index].z + gAnimationDeltas[index].z;
        }
    }
    return 1;
}
