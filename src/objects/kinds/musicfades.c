/* musicfades.c: the zones and points of the map that fade the channels of the music in and out.
 */
#include "kinds.h"

void mtxFromTransform(MtxF m, Transform *trans);
void guMtxXFMF(MtxF m, f32 x, f32 y, f32 z, f32 *ox, f32 *oy, f32 *oz);
f32 mathSinf(s16 angle);
f32 mathCosf(s16 angle);
f32 sqrtf(f32 x);

/* @draft 0x80041A90 us musicFadeInit
   WHAT IT DOES: sets up a zone that fades the music where a racer goes through it
   HOW: the plane it faces, and the box around its model turned and moved to its place; the model's
   first corner is left out
   WAITS: no
   entry: the object, its entry; exit: the state */
void musicFadeInit(Object *obj, MusicFadeEntry *entry) {
    MusicFade *fade;
    Vertex *vertex;
    Transform trans;
    f32 normalX;
    f32 normalY;
    f32 normalZ;
    s32 count;
    s32 i;
    MtxF mtx;
    f32 minX;
    f32 minY;
    f32 minZ;
    f32 maxX;
    f32 maxY;
    f32 maxZ;
    f32 sine;
    f32 cosine;
    f32 value;
    f32 oldX;
    ObjectModel *model;
    Vertex *vertices;
    ModelInstance *instance;

    fade = obj->data.any;
    obj->trans.yaw = (entry->angle & 0x3F) << 10;
    value = entry->scale & 0xFF;
    if (value < 1.0f) {
        value = 1.0f;
    }
    value /= 8;
    obj->trans.scale = obj->header->scale * value;
    trans.yaw = obj->trans.yaw;
    trans.pitch = obj->trans.pitch;
    trans.roll = obj->trans.roll;
    trans.scale = 1.0f;
    trans.x = 0.0f;
    trans.y = 0.0f;
    trans.z = 0.0f;
    mtxFromTransform(mtx, &trans);
    guMtxXFMF(mtx, 0.0f, 0.0f, 1.0f, &normalX, &normalY, &normalZ);
    fade->normalX = normalX;
    fade->normalY = normalY;
    fade->normalZ = normalZ;
    fade->distance = -(obj->trans.x * normalX + obj->trans.y * normalY + obj->trans.z * normalZ);
    fade->length = entry->length;
    fade->song = entry->song;
    for (i = 0; i < MUSIC_CHANNELS; i++) {
        fade->channels[i] = entry->channels[i];
    }
    instance = obj->models[0];
    model = instance->model;
    vertices = model->vertices;
    count = model->numberOfVertices;
    i = 1;
    vertex = &vertices[i];
    minX = vertex->x;
    minY = vertex->y;
    minZ = vertex->z;
    maxX = minX;
    maxY = minY;
    maxZ = minZ;
    for (; i < count; i++) {
        vertex = &vertices[i];
        value = vertex->x;
        if (value < minX) {
            minX = value;
        }
        if (value > maxX) {
            maxX = value;
        }
        value = vertex->y;
        if (value < minY) {
            minY = value;
        }
        if (value > maxY) {
            maxY = value;
        }
        value = vertex->z;
        if (value < minZ) {
            minZ = value;
        }
        if (value > maxZ) {
            maxZ = value;
        }
    }
    cosine = mathCosf(obj->trans.yaw);
    sine = mathSinf(obj->trans.yaw);
    oldX = minX;
    minX = minX * cosine + minZ * sine;
    minZ = minZ * cosine - oldX * sine;
    oldX = maxX;
    maxX = maxX * cosine + maxZ * sine;
    maxZ = maxZ * cosine - oldX * sine;
    if (maxX < minX) {
        value = maxX;
        maxX = minX;
        minX = value;
    }
    if (maxZ < minZ) {
        value = maxZ;
        maxZ = minZ;
        minZ = value;
    }
    fade->minX = obj->trans.scale * minX + obj->trans.x;
    fade->minY = obj->trans.scale * minY + obj->trans.y;
    fade->minZ = obj->trans.scale * minZ + obj->trans.z;
    fade->maxX = obj->trans.scale * maxX + obj->trans.x;
    fade->maxY = obj->trans.scale * maxY + obj->trans.y;
    fade->maxZ = obj->trans.scale * maxZ + obj->trans.z;
    fade->level = 0;
}

/* @implements 0x80041E80 us musicPointInit
   WHAT IT DOES: sets up a point the music fades around
   HOW: between two radii, the outer at least 10 larger when it was given too small; both are also
   kept as scales of its model
   WAITS: no
   entry: the object, its entry; exit: the state */
void musicPointInit(Object *obj, MusicPointEntry *entry) {
    MusicPoint *point;
    ModelInstance *instance;
    ObjectModel *model;
    Vertex *vertex;
    f32 x;
    f32 y;
    f32 z;
    f32 length;
    s32 i;

    point = obj->data.any;
    point->outerRadius = entry->outerRadius;
    point->innerRadius = entry->innerRadius;
    point->song = entry->song;
    if (point->outerRadius < point->innerRadius) {
        point->outerRadius = point->innerRadius + 10;
    }
    obj->trans.roll = 0;
    obj->trans.pitch = 0;
    obj->trans.yaw = 0;
    for (i = 0; i < MUSIC_CHANNELS; i++) {
        point->channels[i] = entry->channels[i];
    }
    instance = obj->models[0];
    model = instance->model;
    vertex = model->vertices;
    vertex++;
    x = vertex->x;
    y = vertex->y;
    z = vertex->z;
    length = sqrtf(x * x + y * y + z * z);
    point->innerScale = entry->innerRadius / length;
    point->outerScale = entry->outerRadius / length;
    obj->trans.scale = point->outerScale;
}

/* @implements 0x80042014 us musicSetInit
   WHAT IT DOES: sets up a point that sets one of the music's channels
   HOW: copies the entry
   WAITS: no
   entry: the object, its entry; exit: the state */
void musicSetInit(Object *obj, MusicSetEntry *entry) {
    MusicSet *set;

    set = obj->data.any;
    set->channels = entry->channels;
    set->radius = entry->radius;
    set->song = entry->song;
}
