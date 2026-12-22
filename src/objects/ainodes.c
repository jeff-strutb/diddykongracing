/* ainodes.c: the net of points that the computer's racers and other things find their way by where
 * there is no track. Each point knows up to four neighbours. The level is cut by height into zones.
 */
#include "game.h"

#define BEHAVIOR_NODE 16
#define NODES 128
#define NEIGHBOURS 4
#define NO_NODE 255
#define ZONES 4
#define NODE_FLYING 3                   /* NodeEntry.kind */
#define FIND_BY_NUMBER 0x100

/* A point as the level's map places it */
typedef struct NodeEntry {
    ObjectEntry base;           /* 0x00 */
    u8 kind;                    /* 0x08 */
    u8 number;                  /* 0x09 */
    u8 next[NEIGHBOURS];        /* 0x0A  numbers of its neighbours, 255: none */
    s8 zone;                    /* 0x0E */
} NodeEntry;

typedef struct NodeData {
    Object *next[NEIGHBOURS];   /* 0x00 */
    s16 distance[NEIGHBOURS];   /* 0x10 */
    s8 last[NEIGHBOURS];        /* 0x18  the way taken last, for each of four kinds of user */
} NodeData;

/* Something on its way from point to point */
typedef struct NodePath {
    f32 t;                      /* 0x00  between the second and the third point */
    f32 pth_4;                  /* 0x04 */
    f32 step;                   /* 0x08  of t, for a speed of 1 */
    u8 nodes[5];                /* 0x0C */
} NodePath;

extern s32 osTvType;                  /* 0: PAL */
extern Object **gObjects;             /* all objects */
extern s32 gObjectCount;
extern Object **gNodes;             /* the points by their numbers */
extern s32 gNodesTouched[2];            /* the last two points someone was at */
extern s32 gNodesChanged;
extern f32 gNodeZoneHeights[5];

s32 objectMove(Object *obj, f32 x, f32 y, f32 z);
f32 curveAt(f32 *points, s32 index, f32 t);
s32 mathAtan2f(f32 x, f32 z);
f32 mathSinf(s16 angle);
f32 mathCosf(s16 angle);
f32 sqrtf(f32 x);

s32 nodeNext(s32 number, s32 from, s32 user);
Object *nodeGet(s32 number);

/* @implements 0x8001BF20 us nodesInit
   WHAT IT DOES: makes the net of points from the objects of the level
   HOW: when gNodesChanged says so: puts each into the table by its number, joins the neighbours and
   measures the ways, then sorts all by height and puts the border of two zones half way between the
   last point of the one and the first of the next
   WAITS: no
   entry: the object list; exit: the table, each point's data, the heights of the zones */
void nodesInit(void) {
    s32 i;
    s32 j;                      /* then whether the list is in order */
    s16 count;
    s8 zone;
    s8 temp;
    s16 *found;                 /* how many points there are */
    f32 dx;
    f32 dy;
    f32 dz;
    Object *obj;
    Object *other;
    NodeEntry *entry;
    NodeData *data;
    s8 numbers[NODES];
    s8 zones[NODES];

    if (gNodesChanged) {
        gNodesChanged = FALSE;
        for (i = 0; i < NODES; i++) {
            gNodes[i] = NULL;
        }
        count = 0;
        found = &count;
        for (i = 0; i < gObjectCount; i++) {
            obj = gObjects[i];
            if (!(obj->trans.flags & 0x8000) && obj->behaviorId == BEHAVIOR_NODE) {
                entry = (NodeEntry *) obj->entry;
                if (!(entry->number & 0x80)) {
                    gNodes[entry->number] = obj;
                    numbers[count] = entry->number;
                    zones[count] = entry->zone & 3;
                    count++;
                }
            }
        }
        if (*found != 0) {
            for (i = 0; i < NODES; i++) {
                obj = gNodes[i];
                if (obj != NULL) {
                    data = (NodeData *) obj->data.any;
                    entry = (NodeEntry *) obj->entry;
                    for (j = 0; j < NEIGHBOURS; j++) {
                        if (!(entry->next[j] & 0x80)) {
                            other = gNodes[entry->next[j]];
                            data->next[j] = other;
                            if (other == NULL) {
                                entry->next[j] = NO_NODE;
                            } else {
                                dx = obj->trans.x - other->trans.x;
                                dy = obj->trans.y - other->trans.y;
                                dz = obj->trans.z - other->trans.z;
                                data->distance[j] = sqrtf(dx * dx + dy * dy + dz * dz);
                            }
                        }
                    }
                }
            }
            do {
                j = TRUE;
                for (i = 0; i < count - 1; i++) {
                    if (gNodes[numbers[i]]->trans.y > gNodes[numbers[i + 1]]->trans.y) {
                        temp = numbers[i];
                        numbers[i] = numbers[i + 1];
                        numbers[i + 1] = temp;
                        temp = zones[i];
                        zones[i] = zones[i + 1];
                        zones[i + 1] = temp;
                        j = FALSE;
                    }
                }
            } while (!j);
            for (i = 0; i < 5; i++) {
                gNodeZoneHeights[i] = -20000.0f;
            }
            zone = zones[0];
            i = 0;
            while (i < count - 1) {
                while (i < count - 1 && zone >= zones[i]) {
                    i++;
                }
                if (zone < zones[i]) {
                    zone = zones[i];
                    gNodeZoneHeights[zone] =
                        (gNodes[numbers[i]]->trans.y + gNodes[numbers[i - 1]]->trans.y) * 0.5;
                } else {
                    i = count;
                }
            }
            gNodeZoneHeights[0] = -10000.0f;
            gNodeZoneHeights[4] = -gNodeZoneHeights[0];
        }
    }
}

/* @implements 0x8001C418 us nodeZoneAt
   WHAT IT DOES: which zone a height is in
   HOW: the last whose border is below it; -20000 marks one that is not used
   WAITS: no
   entry: the height; exit: 0 to 3 */
s32 nodeZoneAt(f32 y) {
    s16 i;
    s16 zone;

    i = 0;
    zone = 0;
    while (i < ZONES) {
        if (gNodeZoneHeights[i] != -20000.0f && gNodeZoneHeights[i] < y) {
            zone = i;
        }
        i++;
    }
    return zone;
}

/* @implements 0x8001C48C us nodeAdd
   WHAT IT DOES: puts a point into the first free place of the table
   HOW: its place becomes its number
   WAITS: no
   entry: the object; exit: the number, -1 when the table is full */
s32 nodeAdd(Object *obj) {
    s32 i;

    for (i = 0; i < NODES; i++) {
        if (gNodes[i] == NULL) {
            gNodes[i] = obj;
            return i;
        }
    }
    return -1;
}

/* @implements 0x8001C524 us nodeNearest
   WHAT IT DOES: finds the nearest point
   HOW: 0: of all; 1: only in the zone of the height; 2: also only those of kind 3
   WAITS: no
   entry: the place, which; exit: the number, 255: none */
s32 nodeNearest(f32 x, f32 y, f32 z, s32 mode) {
    f32 dx;
    f32 dy;
    f32 dz;
    f32 dist;
    s32 i;
    s32 nearest;
    s32 zone;
    s32 usable;
    f32 best;
    Object *obj;
    NodeEntry *entry;

    if (mode) {
        zone = nodeZoneAt(y);
    }
    nearest = NO_NODE;
    best = 50000.0f;
    for (i = 0; i < NODES; i++) {
        obj = gNodes[i];
        if (obj != NULL) {
            entry = (NodeEntry *) obj->entry;
            usable = TRUE;
            if (mode && zone != entry->zone) {
                usable = FALSE;
            }
            if (mode == 2 && entry->kind != NODE_FLYING) {
                usable = FALSE;
            }
            if (usable) {
                dx = obj->trans.x - x;
                dy = obj->trans.y - y;
                dz = obj->trans.z - z;
                dist = sqrtf(dx * dx + dy * dy + dz * dz);
                if (dist < best) {
                    best = dist;
                    nearest = i;
                }
            }
        }
    }
    return nearest;
}

/* @implements 0x8001C6C4 us nodePathMove
   WHAT IT DOES: moves an object on along the smooth curve through its five points and turns it that way
   HOW: goes a step along the curve, sets the step so that the next one is as long as wanted, then
   steers for the place it found; its height is the curve's. When it is past a point the five move up
   and the next is chosen
   WAITS: no
   entry: the path, the object, the frames as a number, the way for one, who asks (for nodeNext);
   exit: 0 when a point is missing, else twice the way it went */
f32 nodePathMove(NodePath *path, Object *obj, f32 speed, f32 distance, s32 user) {
    f32 pointsX[5];
    f32 pointsY[5];
    f32 pointsZ[5];
    f32 px;
    f32 py;
    f32 pz;
    f32 x;
    f32 y;
    f32 z;
    f32 t;
    f32 length;
    f32 newY;
    s32 next;
    s32 j;
    s32 i;
    s32 turn;
    Object *node;
    f32 unused;

    if (osTvType == 0) {
        speed *= 1.2;
    }
    for (j = 0; j < 5; j++) {
        if (path->nodes[j] == NO_NODE) {
            return 0.0f;
        }
        node = nodeGet(path->nodes[j]);
        if (node == NULL) {
            return 0.0f;
        }
        pointsX[j] = node->trans.x;
        pointsY[j] = node->trans.y;
        pointsZ[j] = node->trans.z;
    }
    px = curveAt(pointsX, 0, path->t);
    py = curveAt(pointsY, 0, path->t);
    pz = curveAt(pointsZ, 0, path->t);
    if (path->step == 0.0f) {
        path->step = 0.01f;
    }
    next = 0;
    for (i = 0; i < 2; i++) {
        t = path->t + path->step * speed;
        if (t >= 1.0) {
            t -= 1.0;
            next = 1;
        }
        x = curveAt(pointsX, next, t);
        y = curveAt(pointsY, next, t);
        z = curveAt(pointsZ, next, t);
        x -= px;
        y -= py;
        z -= pz;
        if (i == 0) {
            next = 0;
            length = sqrtf(x * x + y * y + z * z) / speed;
            if (length != 0.0f) {
                path->step *= distance / length;
            }
        }
    }
    path->t = t;
    px = x + px;
    py = y + py;
    pz = z + pz;
    newY = py;
    x = px - obj->trans.x;
    y = py - obj->trans.y;
    z = pz - obj->trans.z;
    px = x;
    py = y;
    pz = z;
    length = sqrtf(x * x + y * y + z * z);
    if (length != 0.0f) {
        length = 255.0 / length;
        x *= length;
        y *= length;
        z *= length;
    }
    length = sqrtf(px * px + py * py + pz * pz) / 16;
    if (distance < length) {
        length = distance;
    }
    if (length >= 1.0) {
        turn = mathAtan2f(x, z) - (u16) obj->trans.yaw - 0x8000;
        if (turn > 0x8000) {
            turn -= 0xFFFF;
        }
        if (turn < -0x8000) {
            turn += 0xFFFF;
        }
        obj->trans.yaw += (turn * (s32) speed) >> 4;
        turn = mathAtan2f(y, 255.0f) - (u16) obj->trans.pitch;
        if (turn > 0x8000) {
            turn -= 0xFFFF;
        }
        if (turn < -0x8000) {
            turn += 0xFFFF;
        }
        obj->trans.pitch += (turn * (s32) speed) >> 4;
    }
    obj->trans.roll = 0;
    x = mathSinf(obj->trans.yaw + 0x8000) * length;
    z = mathCosf(obj->trans.yaw + 0x8000) * length;
    objectMove(obj, x * speed, 0.0f, z * speed);
    obj->trans.y = newY;
    length = length * speed * 2;
    if (next) {
        path->nodes[0] = path->nodes[1];
        path->nodes[1] = path->nodes[2];
        path->nodes[2] = path->nodes[3];
        path->nodes[3] = path->nodes[4];
        path->nodes[4] = nodeNext(path->nodes[3], path->nodes[2], user);
    }
    return length;
}

/* @implements 0x8001CC48 us nodeNext
   WHAT IT DOES: chooses the next point after one, each time another neighbour
   HOW: goes round from the way taken last by this kind of user, but not back where it came from
   WAITS: no
   entry: the point, the one before, the kind of user; exit: the next one's number, 255: none */
s32 nodeNext(s32 number, s32 from, s32 user) {
    s32 i;
    s32 way;
    s32 found;
    Object *obj;
    NodeData *data;
    NodeEntry *entry;

    if (number < -1 || number >= NODES) {
        return NO_NODE;
    }
    obj = gNodes[number];
    if (obj == NULL) {
        return NO_NODE;
    }
    entry = (NodeEntry *) obj->entry;
    data = (NodeData *) obj->data.any;
    user &= 3;
    found = 0;
    way = data->last[user];
    way = (way + 1) & 3;
    for (i = 0; i < NEIGHBOURS; i++) {
        if (entry->next[way] != NO_NODE && from != entry->next[way]) {
            data->last[user] = way;
            i = NEIGHBOURS;
            found++;
        }
        way = (way + 1) & 3;
    }
    if (found == 0) {
        return NO_NODE;
    }
    return entry->next[data->last[user]];
}

/* @implements 0x8001CD28 us nodeFindWay
   WHAT IT DOES: finds the shortest way through the net and gives the first point on it
   HOW: keeps a list of points to look at, the farthest first, and takes the nearest from its end;
   each remembers by which neighbour of the start it was reached. The way back to where one came
   from is not used the first time it is met
   WAITS: no
   entry: the start, a point's number with FIND_BY_NUMBER or a kind, the point one came from, the kind of
   user; exit: the neighbour to go to, also kept in the start's data; 255: none */
s32 nodeFindWay(s32 start, s32 target, s32 from, s32 user) {
    s32 other;
    s32 distance;
    s16 i;
    s16 k;
    s16 count;
    s16 result;
    s32 base;
    s8 first;
    s8 seen;
    s8 way;
    s8 usable;                  /* 2: not in the list yet; also what changes places */
    Object *obj;
    NodeEntry *entry;
    NodeData *data;
    s32 costs[NODES];
    s8 queue[NODES];
    s8 via[NODES];

    i = 0;
    while (i < NODES) {
        costs[i] = 0;
        i++;
    }
    obj = gNodes[start];
    data = (NodeData *) obj->data.any;
    entry = (NodeEntry *) obj->entry;
    count = 0;
    base = 0;
    result = NO_NODE;
    way = 0;
    first = TRUE;
    seen = 0;
    do {
        for (i = 0; i < NEIGHBOURS; i++) {
            if (data->next[i] != NULL) {
                other = entry->next[i];
                usable = 1;
                if ((start == entry->number && other == from) || (from == entry->number && other == start)) {
                    usable = 0;
                    if (seen) {
                        usable = 1;
                    }
                    seen++;
                }
                if (usable) {
                    k = 0;
                    usable = 0;
                    for (; k < count && other != queue[k]; k++) {
                    }
                    distance = data->distance[i] + base;
                    if (k == count) {
                        usable = 2;
                    } else if (distance < costs[other]) {
                        usable = 1;
                    }
                }
                if (usable) {
                    for (; k < count - 1; k++) {
                        queue[k] = queue[k + 1];
                        via[k] = via[k + 1];
                    }
                    if (usable == 2) {
                        count++;
                    }
                    costs[other] = distance;
                    k = count - 1;
                    if (first) {
                        via[k] = entry->next[i];
                    } else {
                        via[k] = way;
                    }
                    queue[k] = entry->next[i];
                    while (k > 0 && costs[queue[k - 1]] < costs[queue[k]]) {
                        usable = via[k];
                        via[k] = via[k - 1];
                        via[k - 1] = usable;
                        usable = queue[k];
                        queue[k] = queue[k - 1];
                        queue[k - 1] = usable;
                        k--;
                    }
                }
            }
        }
        if (count > 0) {
            count--;
            obj = gNodes[queue[count]];
            entry = (NodeEntry *) obj->entry;
            data = (NodeData *) obj->data.any;
            way = via[count];
            base = costs[entry->number];
            first = FALSE;
            if (target & FIND_BY_NUMBER) {
                if (queue[count] == (target & 0x7F)) {
                    result = way;
                }
            } else if (target == entry->kind) {
                result = way;
            }
            if (count == 0 && result == NO_NODE) {
                result = way;
            }
        }
    } while (result == NO_NODE && count > 0);
    if (result != NO_NODE) {
        obj = gNodes[start];
        entry = (NodeEntry *) obj->entry;
        data = (NodeData *) obj->data.any;
        for (i = 0; i < NEIGHBOURS && result != entry->next[i]; i++) {
        }
        if (i < NEIGHBOURS) {
            data->last[user] = i;
        }
    }
    return result;
}

/* @implements 0x8001D1AC us nodesMarkChanged
   WHAT IT DOES: has the net made anew by the next nodesInit
   HOW: sets gNodesChanged
   WAITS: no
   entry: nothing; exit: the mark */
void nodesMarkChanged(void) {
    gNodesChanged = TRUE;
}

/* @implements 0x8001D1BC us nodeTouch
   WHAT IT DOES: notes the point someone is at and keeps the one before
   HOW: only when it is another
   WAITS: no
   entry: the number; exit: gNodesTouched */
void nodeTouch(s32 number) {
    if (number != gNodesTouched[0]) {
        gNodesTouched[1] = gNodesTouched[0];
        gNodesTouched[0] = number;
    }
}

/* @implements 0x8001D1E4 us nodeGetTouchedBefore
   WHAT IT DOES: gives the last but one point noted by nodeTouch (unreached)
   HOW: from the table
   WAITS: no
   entry: room for the number; exit: the object, the number */
Object *nodeGetTouchedBefore(s32 *number) {
    *number = gNodesTouched[1];
    return gNodes[gNodesTouched[1]];
}

/* @implements 0x8001D214 us nodeGet
   WHAT IT DOES: gives a point by its number
   HOW: tests the number
   WAITS: no
   entry: the number; exit: the object or NULL */
Object *nodeGet(s32 number) {
    if (number >= 0 && number < NODES) {
        return gNodes[number];
    }
    return NULL;
}

/* @implements 0x8001D248 us nodesNothing
   WHAT IT DOES: nothing (unreached)
   HOW: empty; it still takes three values
   WAITS: no
   entry: ignored; exit: nothing */
void nodesNothing(s32 a, s32 b, s32 c) {
}
