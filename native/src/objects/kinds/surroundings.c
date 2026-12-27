/* surroundings.c: what changes the level around it: moving textures, lights, what floats on the
 * waves, the weather and the sun's flare.
 */
#include "gamestate.h"
#include "level.h"
#include "kinds.h"

#define BATCH_TRIANGLE_FIXED 0x80       /* Triangle.vi.s.flags: its texture does not move */
#define RUMBLE_LOG 18
#define LAYOUT_THREE 2                  /* cameraGetLayout: three players and */
#define TT_VIEW 3                       /* the camera beside the track */

/* @implements 0x800400A4 us texScrollInit
   WHAT IT DOES: sets up what moves one of the level's textures
   HOW: keeps the texture's number inside the level's
   WAITS: no
   entry: the object, its entry, whether it was there before; exit: the state */
void texScrollInit(Object *obj, TexScrollEntry *entry, s32 again) {
    TexScroll *scroll;
    LevelModel *level;

    scroll = obj->data.any;
    level = trackGetLevelModel();
    scroll->texture = entry->texture;
    if (scroll->texture < 0) {
        scroll->texture = 0;
    }
    if (scroll->texture >= level->textureCount) {
        scroll->texture = level->textureCount - 1;
    }
    scroll->speedU = entry->speedU;
    scroll->speedV = entry->speedV;
    if (again == 0) {
        scroll->restU = 0;
        scroll->restV = 0;
    }
}

/* @implements 0x80040148 us texScrollUpdate
   WHAT IT DOES: moves a texture over all the triangles of the level that have it
   HOW: adds to their corners; what goes past the texture's size comes back in
   WAITS: no
   entry: the object, the frame's ticks; exit: the level's triangles */
void texScrollUpdate(Object *obj, s32 updateRate) {
    LevelModel *level;
    LevelBlock *blocks;
    TriangleBatch *batch;
    Triangle *triangle;
    TexScroll *scroll;
    Texture *texture;
    s32 width;
    s32 height;
    s32 u;
    s32 v;
    s32 i;
    s32 j;
    s32 k;

    scroll = obj->data.any;
    level = trackGetLevelModel();
    u = scroll->speedU;
    v = scroll->speedV;
    texture = level->textures[scroll->texture].texture;
    width = texture->width << 8;
    height = texture->height << 8;
    u *= updateRate;
    scroll->restU += u;
    v *= updateRate;
    scroll->restV += v;
    u = scroll->restU >> 2;
    scroll->restU &= 3;
    v = scroll->restV >> 2;
    scroll->restV &= 3;
    blocks = level->blocks;
    for (i = 0; i < level->blockCount; i++) {
        batch = blocks[i].batches;
        for (j = 0; j < blocks[i].batchCount; j++) {
            if (batch[j].textureIndex == scroll->texture) {
                for (k = batch[j].triangleStart; k < batch[j + 1].triangleStart; k++) {
                    triangle = &blocks[i].triangles[k];
                    if (!(triangle->vi.s.flags & BATCH_TRIANGLE_FIXED)) {
                        if (triangle->v0 > height) {
                            triangle->v0 -= height;
                            triangle->v1 -= height;
                            triangle->v2 -= height;
                        }
                        if (triangle->v0 < 0) {
                            triangle->v0 += height;
                            triangle->v1 += height;
                            triangle->v2 += height;
                        }
                        if (triangle->u0 > width) {
                            triangle->u0 -= width;
                            triangle->u1 -= width;
                            triangle->u2 -= width;
                        }
                        if (triangle->u0 < 0) {
                            triangle->u0 += width;
                            triangle->u1 += width;
                            triangle->u2 += width;
                        }
                        triangle->v0 += v;
                        triangle->v1 += v;
                        triangle->v2 += v;
                        triangle->u0 += u;
                        triangle->u1 += u;
                        triangle->u2 += u;
                    }
                }
            }
        }
    }
}

/* @implements 0x800403A8 us lightInit
   WHAT IT DOES: makes a light
   HOW: the light code reads the entry
   WAITS: no
   entry: the object, its entry; exit: the object's light */
void lightInit(Object *obj, ObjectEntry *entry, s32 again) {
    obj->data.any = lightAddFromMap(obj, (struct LightMapEntry *) entry);
}

/* @implements 0x800403D8 us buoyInit
   WHAT IT DOES: sets up a buoy
   HOW: finds its place on the waves
   WAITS: no
   entry: the object, its entry; exit: the place */
void buoyInit(Object *obj, ObjectEntry *entry, s32 again) {
    obj->data.any = waveTrackMake(obj->cell, obj->trans.x, obj->trans.z);
    obj->interaction->flags = HIT_PUSHED;
    obj->interaction->type = HIT_BALL;
    obj->interaction->hitboxRadius = 30;
    obj->interaction->weight = 0;
}

/* @implements 0x80040448 us buoyUpdate
   WHAT IT DOES: lets a buoy float on the waves
   HOW: at the height the water has there
   WAITS: no
   entry: the object, the frame's ticks; exit: the object's height */
void buoyUpdate(Object *obj, s32 updateRate) {
    if (dsThingOf(obj) != NULL) {
        dsBuoyUpdate(obj);
    } else if (obj->data.any != NULL) {
        obj->trans.y = waveTrackNext(obj->data.any, updateRate);
    }
    obj->animFrame += updateRate * 8;
}

/* @implements 0x8004049C us logInit
   WHAT IT DOES: sets up a floating log
   HOW: finds its place on the waves; it has solid faces
   WAITS: no
   entry: the object, its entry; exit: the place */
void logInit(Object *obj, LogEntry *entry, s32 again) {
    f32 scale;

    obj->data.any = waveTrackMake(obj->cell, obj->trans.x, obj->trans.z);
    obj->interaction->flags = HIT_PUSHED;
    obj->interaction->type = HIT_FACES;
    obj->interaction->hitboxRadius = 30;
    scale = entry->scale & 0xFF;
    if (scale < 10.0f) {
        scale = 10.0f;
    }
    scale /= 64;
    obj->trans.scale = obj->header->scale * scale;
    obj->modelIndex = entry->model;
    obj->trans.yaw = (entry->angle & 0x3F) << 10;
}

/* @implements 0x80040570 us logUpdate
   WHAT IT DOES: lets a log float; who pushes it turns it and presses it down
   HOW: prop0 is how fast it turns, from the place it was pushed at and the racer's speed along it;
   prop1 how long it was pressed: half a unit deeper each tick
   WAITS: no
   entry: the object, the frame's ticks; exit: the object */
void logUpdate(Object *obj, s32 updateRate) {
    Object *racerObj;
    Racer *racer;
    f32 cosine;
    f32 sine;
    f32 dx;
    f32 dz;

    if (dsThingOf(obj) != NULL) {
        dsLogUpdate(obj, updateRate);
        return;
    }
    if (obj->data.any != NULL) {
        obj->trans.y = waveTrackNext(obj->data.any, updateRate);
    } else {
        obj->trans.y = obj->entry->y;
    }
    if (obj->collision->obj != NULL) {
        obj->prop1.i += updateRate;
        racerObj = obj->collision->obj;
        if (racerObj->behaviorId == KIND_RACER) {
            racer = racerObj->data.racer;
            if (racer->forwardSpeed < -4.0 && racer->finished == 0) {
                rumbleStart(racer->playerIndex, RUMBLE_LOG);
            }
        }
        sine = mathSinf(-obj->trans.yaw);
        cosine = mathCosf(-obj->trans.yaw);
        dx = obj->trans.x - racerObj->trans.x;
        dz = obj->trans.z - racerObj->trans.z;
        dx = dx * cosine + dz * sine;
        dz = racerObj->velX * sine - racerObj->velZ * cosine;
        dx *= dz;
        obj->prop0.i -= (s32) tickStep(dx / 4, updateRate);
        if (obj->prop0.i > 512) {
            obj->prop0.i = 512;
        }
        if (obj->prop0.i < -512) {
            obj->prop0.i = -512;
        }
    } else if (obj->prop1.i > 0) {
        obj->prop1.i -= updateRate;
        if (obj->prop1.i < 0) {
            obj->prop1.i = 0;
        }
    }
    obj->trans.y -= obj->prop1.i * 0.5f;
    if (obj->prop0.i > 0) {
        obj->prop0.i -= updateRate;
        if (obj->prop0.i < 0) {
            obj->prop0.i = 0;
        }
    }
    if (obj->prop0.i < 0) {
        obj->prop0.i += updateRate;
        if (obj->prop0.i > 0) {
            obj->prop0.i = 0;
        }
    }
    obj->trans.yaw += obj->prop0.i * updateRate;
    obj->collision->obj = NULL;
}

/* @implements 0x80040800 us weatherZoneInit
   WHAT IT DOES: keeps the square of the radius in which the weather changes
   HOW: from the entry
   WAITS: no
   entry: the object, its entry; exit: prop0 */
void weatherZoneInit(Object *obj, WeatherEntry *entry) {
    f32 radius;

    radius = entry->radius;
    radius *= radius;
    obj->prop0.f = radius;
}

/* weatherZoneEnter: changes a view's weather to the zone's when a place is in it
   Entry: the object, the view, the place; exit: the weather */
static void weatherZoneEnter(Object *obj, s32 view, const Transform *trans) {
    f32 dx;
    f32 dz;
    WeatherEntry *entry;

    dx = obj->trans.x - trans->x;
    dz = obj->trans.z - trans->z;
    entry = (WeatherEntry *) obj->entry;
    if (dx * dx + dz * dz <= obj->prop0.f) {
        weatherChange(view, entry->velX << 8, entry->velY << 8, entry->velZ << 8, entry->intensity * 257,
                      entry->opacity * 257, entry->time);
    }
}

/* @implements 0x80040820 us weatherZoneUpdate
   WHAT IT DOES: changes the weather of a view whose player is near
   HOW: with one view looks him up among the racers; the last one is taken when none is he. With more
   each player's racer changes his view's, and the camera beside the track its own
   WAITS: no
   entry: the object, the frame's ticks; exit: the weather */
void weatherZoneUpdate(Object *obj, s32 updateRate) {
    s32 layout;
    s32 player;
    s32 count;
    s32 i;
    Object **racers;
    Object *racerObj;
    Racer *racer;

    layout = cameraGetLayout();
    if (layout != 0) {
        for (i = 0; i <= layout; i++) {
            racerObj = racerGetByPlayer(i);
            if (racerObj != NULL) {
                weatherZoneEnter(obj, i, &racerObj->trans);
            }
        }
        if (layout == LAYOUT_THREE) {
            weatherZoneEnter(obj, TT_VIEW, &cameraGetAll()[TT_VIEW].trans);
        }
        return;
    }
    player = cameraGetActive();
    racers = racersGet(&count);
    i = -1;
    if (count != 0) {
        do {
            i++;
            racer = racers[i]->data.racer;
        } while (i < count - 1 && player != racer->playerIndex);
        weatherZoneEnter(obj, 0, &racers[i]->trans);
    }
}

/* @implements 0x8004092C us lensFlareInit
   WHAT IT DOES: makes the object the sun whose flare is drawn
   HOW: the weather code keeps it
   WAITS: no
   entry: the object, its entry; exit: nothing */
void lensFlareInit(Object *obj, ObjectEntry *entry) {
    flareSet(obj);
}

/* @implements 0x8004094C us lensFlareSwitchInit
   WHAT IT DOES: sets up a place where there is no flare
   HOW: the weather code keeps it; its size is the entry's radius over 40
   WAITS: no
   entry: the object, its entry; exit: the object's scale */
void lensFlareSwitchInit(Object *obj, FlareSwitchEntry *entry, s32 again) {
    flareAddBlocker(obj);
    obj->trans.scale = entry->radius;
    obj->trans.scale /= 40.0f;
}

/* @implements 0x800409A4 us waveGeneratorInit
   WHAT IT DOES: makes a place where waves start
   HOW: the wave code keeps it
   WAITS: no
   entry: the object, its entry; exit: nothing */
void waveGeneratorInit(Object *obj, ObjectEntry *entry, s32 again) {
    swellAddObject(obj);
}
