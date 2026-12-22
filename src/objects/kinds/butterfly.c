/* butterfly.c: a butterfly, drawn as two wings of four triangles each. It flies around its place,
 * goes to a racer who comes near and flutters about him.
 */
#include "kinds.h"

#define TRIANGLES 8
#define CORNERS 6
#define KIND_LARGE 2

#define STATE_LOOKS 0
#define STATE_HOME_LOOKING 1
#define STATE_HOME 2                    /* flies home and looks for nobody */
#define STATE_FOLLOWS 3
#define STATE_FLUTTERS 4

#define TURN_SLOW 384
#define TURN_FAST 1152
#define SEEN_MAX 8

extern Triangle gButterflyTriangles[TRIANGLES];
extern Vec3s gButterflyCorners[CORNERS];

s32 racersNear(f32 x, f32 y, f32 z, f32 radius, s32 isFlat, Object **found);
Object *objectFindKind85(f32 x, f32 y, f32 z, f32 radius, s32 isFlat);
s32 mathAtan2f(f32 x, f32 z);
f32 mathSinf(s16 angle);
f32 mathCosf(s16 angle);
s32 mathCos(s16 angle);
s32 mathSin(s16 angle);
f32 sqrtf(f32 x);
s32 randomRange(s32 low, s32 high);
void objectMoveAnywhere(void);
s32 objectMove(Object *obj, f32 x, f32 y, f32 z);

/* @implements 0x800409C8 us butterflyInit
   WHAT IT DOES: builds a butterfly's triangles and its two sets of corners
   HOW: copies the ones all have; the texture's size cuts the corners' places in it
   WAITS: no
   entry: the object, its entry, whether it was there before; exit: the state */
void butterflyInit(Object *obj, ButterflyEntry *entry, s32 again) {
    Butterfly *fly;
    s32 i;
    s32 maskU;                          /* also the place in the list of corners */
    s32 maskV;

    fly = obj->data.any;
    if (again == 0) {
        obj->velY = 0.0f;
        fly->rises = FALSE;
        fly->target = NULL;
        fly->timer = 0;
        fly->state = STATE_LOOKS;
        fly->turn = TURN_SLOW;
        fly->speed = 0.0f;
        for (i = 0; i < TRIANGLES; i++) {
            fly->triangles[i].vi.v[0] = gButterflyTriangles[i].vi.v[0];
            fly->triangles[i].vi.v[1] = gButterflyTriangles[i].vi.v[1];
            fly->triangles[i].vi.v[2] = gButterflyTriangles[i].vi.v[2];
            fly->triangles[i].vi.v[3] = gButterflyTriangles[i].vi.v[3];
        }
        maskU = 0;
        for (i = 0; i < CORNERS; i++) {
            fly->vertices[0][i].x = ((s16 *) gButterflyCorners)[maskU];
            fly->vertices[0][i].y = ((s16 *) gButterflyCorners)[maskU + 1];
            fly->vertices[0][i].z = ((s16 *) gButterflyCorners)[maskU + 2];
            fly->vertices[0][i].r = 255;
            fly->vertices[0][i].g = 255;
            fly->vertices[0][i].b = 255;
            fly->vertices[0][i].a = 255;
            fly->vertices[1][i].x = ((s16 *) gButterflyCorners)[maskU];
            fly->vertices[1][i].y = ((s16 *) gButterflyCorners)[maskU + 1];
            fly->vertices[1][i].z = ((s16 *) gButterflyCorners)[maskU + 2];
            fly->vertices[1][i].r = 255;
            fly->vertices[1][i].g = 255;
            fly->vertices[1][i].b = 255;
            fly->vertices[1][i].a = 255;
            maskU += 3;
        }
        fly->buffer = 1;
    }
    obj->trans.scale = entry->scale * 0.01f;
    if (entry->kind < obj->header->numberOfModelIds) {
        fly->texture = (Texture *) obj->models[entry->kind];
    } else {
        fly->texture = (Texture *) obj->models[0];
    }
    if (fly->texture != NULL) {
        maskU = fly->texture->width - 1;
        maskV = fly->texture->height - 1;
        maskU <<= 5;
        maskV <<= 5;
    } else {
        maskU = 0;
        maskV = 0;
    }
    for (i = 0; i < TRIANGLES; i++) {
        fly->triangles[i].u0 = gButterflyTriangles[i].u0 & maskU;
        fly->triangles[i].v0 = gButterflyTriangles[i].v0 & maskV;
        fly->triangles[i].u1 = gButterflyTriangles[i].u1 & maskU;
        fly->triangles[i].v1 = gButterflyTriangles[i].v1 & maskV;
        fly->triangles[i].u2 = gButterflyTriangles[i].u2 & maskU;
        fly->triangles[i].v2 = gButterflyTriangles[i].v2 & maskV;
    }
}

/* @implements 0x80040C54 us butterflyUpdate
   WHAT IT DOES: flies a butterfly and beats its wings
   HOW: looks for a racer, flies to him (faster and turning faster), flutters about him with chance
   turns, and goes home when he is gone or too far away. The wings' tips go by animFrame; the two
   sets of corners are used in turn
   WAITS: no
   entry: the object, the frame's ticks; exit: the object, its corners */
void butterflyUpdate(Object *obj, s32 updateRate) {
    f32 dx;
    f32 dy;
    f32 dz;
    f32 toX;
    f32 range;
    f32 toZ;
    f32 lift;
    f32 maxSpeed;
    s16 count;
    s16 diff;
    s16 turn;
    s32 side;
    s32 up;
    s32 isLarge;
    Object *seen[SEEN_MAX];
    Vertex *corners;
    Butterfly *fly;
    ButterflyEntry *entry;

    entry = (ButterflyEntry *) obj->entry;
    fly = obj->data.any;
    isLarge = entry->kind == KIND_LARGE;
    turn = fly->turn;
    if (turn < 0) {
        turn = -turn;
    }
    turn *= updateRate;
    lift = 0.1f;
    if (isLarge) {
        lift *= 1.6f;
    }
    maxSpeed = 3.0f;
    if (isLarge) {
        maxSpeed *= 1.6f;
    }
    switch (fly->state) {
        case STATE_LOOKS:
            fly->speed = 0.0f;
            range = entry->range;
            count = racersNear(entry->common.x, 0.0f, entry->common.z, range, 1, seen);
            if (count > 0) {
                fly->target = seen[0];
                fly->timer = 240;
                fly->state = STATE_FOLLOWS;
            } else {
                fly->target = objectFindKind85(entry->common.x, 0.0f, entry->common.z, range, 1);
                if (fly->target != NULL) {
                    fly->timer = 240;
                    fly->state = STATE_FOLLOWS;
                }
            }
            obj->animFrame = (obj->animFrame + updateRate) & 0xFF;
            if (isLarge) {
                obj->animFrame = 120;
            }
            break;
        case STATE_HOME_LOOKING:
        case STATE_HOME:
            if (fly->turn < TURN_FAST) {
                fly->turn += updateRate * 16;
                if (fly->turn > TURN_FAST) {
                    fly->turn = TURN_FAST;
                }
            }
            dx = obj->trans.x - entry->common.x;
            dz = obj->trans.z - entry->common.z;
            diff = mathAtan2f(dx, dz);
            diff -= obj->trans.yaw;
            if (diff < 0) {
                if (-turn < diff) {
                    obj->trans.yaw += diff;
                } else {
                    obj->trans.yaw -= turn;
                }
            } else if (diff > 0) {
                if (diff < turn) {
                    obj->trans.yaw += diff;
                } else {
                    obj->trans.yaw += turn;
                }
            }
            range = entry->common.y - obj->trans.y;
            if (range < 0.0f) {
                obj->velY -= lift * updateRate;
                if (obj->velY < range) {
                    obj->velY = range;
                }
            } else if (range > 0.0f) {
                obj->velY += lift * updateRate;
                if (obj->velY > range) {
                    obj->velY = range;
                }
            } else {
                obj->velY = 0.0f;
            }
            if (fly->state == STATE_HOME_LOOKING) {
                range = entry->range;
                count = racersNear(entry->common.x, 0.0f, entry->common.z, range, 1, seen);
                if (count > 0) {
                    fly->target = seen[0];
                    fly->timer = 120;
                    fly->state = STATE_FOLLOWS;
                } else {
                    fly->target = objectFindKind85(entry->common.x, 0.0f, entry->common.z, range, 1);
                    if (fly->target != NULL) {
                        fly->timer = 240;
                        fly->state = STATE_FOLLOWS;
                    }
                }
            }
            if (fly->state != STATE_FOLLOWS) {
                dy = obj->trans.y - entry->common.y;
                if (sqrtf(dx * dx + dy * dy + dz * dz) < 4.0f) {
                    objectMoveAnywhere();
                    objectMove(obj, -dx, -dy, -dz);
                    obj->velY = 0.0f;
                    fly->state = STATE_LOOKS;
                    fly->speed = 0.0f;
                }
            }
            obj->animFrame = (obj->animFrame + updateRate * 16) & 0xFF;
            break;
        case STATE_FOLLOWS:
            if (fly->turn < TURN_FAST) {
                fly->turn += updateRate * 16;
                if (fly->turn > TURN_FAST) {
                    fly->turn = TURN_FAST;
                }
            }
            toX = fly->target->trans.x - entry->common.x;
            toZ = fly->target->trans.z - entry->common.z;
            range = entry->range << 1;
            range *= range;
            if (toX * toX + toZ * toZ > range) {
                fly->target = NULL;
                range = entry->range;
                count = racersNear(entry->common.x, 0.0f, entry->common.z, range, 1, seen);
                if (count > 0) {
                    fly->target = seen[0];
                    fly->timer = 240;
                } else {
                    fly->target = objectFindKind85(entry->common.x, 0.0f, entry->common.z, range, 1);
                    if (fly->target != NULL) {
                        fly->timer = 240;
                    }
                }
            }
            if (fly->target != NULL) {
                dx = obj->trans.x - fly->target->trans.x;
                dz = obj->trans.z - fly->target->trans.z;
                diff = mathAtan2f(dx, dz);
                diff -= obj->trans.yaw;
                if (diff < 0) {
                    if (-turn < diff) {
                        obj->trans.yaw += diff;
                    } else {
                        obj->trans.yaw -= turn;
                    }
                } else if (diff > 0) {
                    if (diff < turn) {
                        obj->trans.yaw += diff;
                    } else {
                        obj->trans.yaw += turn;
                    }
                }
                range = fly->target->trans.y + 16.0f - obj->trans.y;
                if (range < 0.0f) {
                    obj->velY -= lift * updateRate;
                    if (obj->velY < range) {
                        obj->velY = range;
                    }
                } else if (range > 0.0f) {
                    obj->velY += lift * updateRate;
                    if (obj->velY > range) {
                        obj->velY = range;
                    }
                }
                if (dx * dx + dz * dz < 256.0f) {
                    fly->state = STATE_FLUTTERS;
                }
            } else {
                fly->state = STATE_HOME_LOOKING;
            }
            obj->animFrame = (obj->animFrame + updateRate * 16) & 0xFF;
            break;
        case STATE_FLUTTERS:
            if (fly->turn > TURN_SLOW) {
                fly->turn -= updateRate * 16;
                if (fly->turn < TURN_SLOW) {
                    fly->turn = TURN_SLOW;
                }
            }
            toX = obj->trans.x - entry->common.x;
            toZ = obj->trans.z - entry->common.z;
            range = entry->range << 1;
            range *= range;
            if (toX * toX + toZ * toZ > range) {
                fly->state = STATE_HOME;
            } else {
                if (updateRate < fly->timer) {
                    fly->timer -= updateRate;
                } else {
                    fly->timer = 0;
                    count = racersNear(obj->trans.x, 0.0f, obj->trans.z, 150.0f, 1, seen);
                    if (count == 0) {
                        fly->target = NULL;
                        fly->state = STATE_HOME_LOOKING;
                    } else {
                        if (count >= 2) {
                            count = randomRange(1, count);
                        }
                        count--;
                        fly->target = seen[count];
                        fly->timer = 240;
                    }
                }
                if (fly->state == STATE_FLUTTERS) {
                    dx = obj->trans.x - fly->target->trans.x;
                    dz = obj->trans.z - fly->target->trans.z;
                    if (dx * dx + dz * dz > 22500.0f) {
                        fly->state = STATE_FOLLOWS;
                    } else {
                        if (randomRange(0, 100) >= 99) {
                            fly->turn = -fly->turn;
                        }
                        obj->trans.yaw += updateRate * fly->turn;
                        if (obj->trans.y > fly->target->trans.y + 64.0f) {
                            fly->rises = FALSE;
                        } else if (obj->trans.y < fly->target->trans.y + 8.0f) {
                            fly->rises = TRUE;
                        }
                        if (fly->rises) {
                            obj->velY += lift * updateRate;
                        } else {
                            obj->velY -= lift * updateRate;
                        }
                        obj->trans.yaw += fly->turn;
                    }
                }
            }
            obj->animFrame = (obj->animFrame + updateRate * 16) & 0xFF;
            break;
    }
    if (fly->state != STATE_LOOKS && fly->speed < maxSpeed) {
        fly->speed += 0.25f * updateRate;
        if (fly->speed > maxSpeed) {
            fly->speed = maxSpeed;
        }
    }
    if (fly->speed != 0.0f) {
        if (fly->state != STATE_FLUTTERS) {
            range = 1.2f;
        } else {
            range = 1.6f;
        }
        if (isLarge) {
            range *= 1.6f;
        }
        if (obj->velY < -range) {
            obj->velY = -range;
        }
        if (obj->velY > range) {
            obj->velY = range;
        }
        if (fly->speed != 0.0f) {
            obj->velX = mathSinf(obj->trans.yaw) * -fly->speed;
            obj->velZ = mathCosf(obj->trans.yaw) * -fly->speed;
            objectMove(obj, obj->velX, obj->velY, obj->velZ);
        }
    }
    fly->buffer = 1 - fly->buffer;
    corners = &fly->vertices[0][fly->buffer * CORNERS];
    if (!isLarge) {
        count = 7;
    } else {
        count = 8;
    }
    side = mathSin(obj->animFrame << count) >> 10;
    up = mathCos(obj->animFrame << count) >> 10;
    if (side < 0) {
        side = -side;
    }
    if (!isLarge && up < 0) {
        up = -up;
    }
    corners[0].x = -side;
    corners[0].y = up;
    corners[1].x = -side;
    corners[1].y = up;
    corners[4].x = side;
    corners[4].y = up;
    corners[5].x = side;
    corners[5].y = up;
}
