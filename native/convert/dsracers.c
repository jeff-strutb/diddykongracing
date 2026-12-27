/* dsracers.c: the racers only the Nintendo DS cartridge has: Tiny and Dixie, each in the car, the hovercraft
 * and the plane and as they stand to be chosen. A driver's bones are worked out here for every step of an
 * animation, and what comes of it is an animation as this game's own models have it. Taj and Wizpig, who come
 * with them, are this cartridge's own large models. */
#include "dsmodel.h"
#include "dsracers.h"
#include "model.h"
#include "racers.h"

/* the tables of the program, a row for each of that game's racers: the driver, then how it steers, leans
 * into a boost, is hit, uses what it holds, meets a wall, cheers and looks back */
#define TABLE_CAR 0x0208CC2C            /* driverFilesCar */
#define TABLE_HOVER 0x0208CB5C          /* driverFilesHover */
#define TABLE_PLANE 0x0208CCFC          /* driverFilesPlane */
#define DRIVER_FILES 8
#define TABLE_SELECT 0x02098D04         /* characterInfos */
#define SELECT_ROW 0x34

#define HEAD_BONE 4                     /* of all four, in each vehicle: racerSetUpDriver */
#define UNITS 64.0f                     /* of what is on bones in one of a level's, which the vehicles have */

/* that cartridge's racers are larger than this one's: the places of the tyres on the car there and on those here, as
 * their models have them, are apart as this to 1 */
#define RACER_SCALE 0.6137f
#define OLD_SCALE 0.26f                 /* most vehicles' here: their hulls are alike but for their scale */

#define BONES 256
#define SIGN_BONE 255                   /* one more: what holds the corners of the player's sign */
#define MOTIONS 5                       /* the most a model has here */
#define KEYS 24                         /* the most of one of them */
#define FINER 4                         /* keys where this game's animations have one */
#define KEY_TIME (16 / FINER)           /* between two of them, as the game counts */
#define STEER_MIDDLE 40                 /* where the steering is straight */
#define PLACES 400                      /* the most a driver has */
#define SKINS 64
#define BATCH_SOLID 3
#define BATCH_GLASS 7
#define BATCH_CUT 0x12                  /* solid but for the holes in its picture */
#define BATCH_FLAT 0x807                /* it lies flat on what is solid */
#define BATCH_SKY 0                     /* behind everything, as this cartridge's skies */
#define BATCH_POINTS 0x100              /* hidden: its vertices are where something is held */
#define VEHICLES 3                      /* the car, the hovercraft, the plane */

/* the racers of that game, in the order they have here */
static const s8 sNumbers[NEW_RACERS] = { 4, 7, 11, 12 };

#define OLD_HEADERS 10                  /* of one of this cartridge's vehicles */

/* A vehicle there: its file, the parts of its own and those bolted on to it here, and which of its
 * points hold what the first ones here do: the tyres, the fan, the propeller. It is put where those meet. This
 * cartridge's headers of the vehicles are in one order for all */
typedef struct Vehicle {
    s32 file;
    u32 drivers;
    u32 parts;                          /* a bit for each */
    u32 bolted;
    s32 point;
    s32 points;
    s32 motions;
    s32 headers;                        /* the first of this cartridge's */
} Vehicle;
static const Vehicle sVehicles[VEHICLES] = {
    { 1299, TABLE_CAR, 1 << 13 | 1 << 14 | 1 << 15 | 1 << 16, 1 << 3 | 1 << 6 | 1 << 9, 0, 4, 5, 0 },
    { 1391, TABLE_HOVER, 1 << 0 | 1 << 10, 1 << 2 | 1 << 5, 6, 1, 1, 10 },
    { 1390, TABLE_PLANE, 1 << 14, 1 << 3 | 1 << 12 | 1 << 9, 2, 1, 1, 20 },
};
/* the racer here each is like: its headers are taken, whose numbers go by another order */
static const s8 sLikeHeaders[NEW_RACERS] = { 0, 0, 2, 2 };
static const s16 sLikeSelect[NEW_RACERS] = { 174, 174, 169, 169 };

typedef struct MeshCorner {
    f32 at[3];
    u8 colour[4];
    s16 u;
    s16 v;
    s16 place;                          /* of those that move, -1: it stands still */
    s16 head;
} MeshCorner;

/* in this order they are drawn */
enum { LOOK_SOLID, LOOK_CUT, LOOK_FLAT, LOOK_GLASS, LOOK_SKY, LOOKS };

typedef struct MeshFace {
    MeshCorner corners[3];
    s32 skin;                           /* -1: none */
    s32 look;
    s32 batch;
    u8 at[3];
} MeshFace;

/* what a model is made of, in the units it will have */
typedef struct Mesh {
    MeshFace *faces;
    s32 count;
    ModelSkin skins[SKINS];
    s32 skinCount;
    s32 placeCount;
    f32 places[PLACES][3];              /* on their bones, in that cartridge's units */
    u8 bones[PLACES];
} Mesh;

/* an animation worked out: where each place is at each key */
typedef struct Moves {
    s32 keys;
    s32 loops;
    s32 finer;
    f32 (*at)[PLACES][3];               /* [keys] */
    f32 head[KEYS * 8][3];
} Moves;

/* a level's units into a model's */
typedef struct Fit {
    f32 scale;
    f32 y;
    f32 z;
} Fit;

static void FitPoint(const Fit *fit, const f32 *from, f32 *to) {
    to[0] = from[0] * fit->scale;
    to[1] = from[1] * fit->scale + fit->y;
    to[2] = from[2] * fit->scale + fit->z;
}

static void BonePoint(BoneMatrix m, const f32 *from, f32 *to) {
    s32 i;

    for (i = 0; i < 3; i++) {
        to[i] = (from[0] * m[0][i] + from[1] * m[1][i] + from[2] * m[2][i] + m[3][i]) / UNITS;
    }
}

/* ---- faces --------------------------------------------------------------------------------- */

static s32 SkinsAdd(Mesh *mesh, const ModelSource *source) {
    ModelSkin *skin;
    s32 first;
    s32 i;

    first = mesh->skinCount;
    if (first + source->pictureCount > SKINS) {
        conv_stop("a racer of the DS cartridge has more than %d textures", SKINS);
    }
    for (i = 0; i < source->pictureCount; i++) {
        skin = &mesh->skins[mesh->skinCount++];
        skin->number = source->pictures[i].number;
        skin->width = source->pictures[i].width;
        skin->height = source->pictures[i].height;
        skin->format = source->pictures[i].format;
    }
    return first;
}

static s32 PlaceOf(Mesh *mesh, const Corner *corner) {
    s32 i;

    for (i = 0; i < mesh->placeCount; i++) {
        if (mesh->bones[i] == corner->bone && mesh->places[i][0] == corner->vertex.x && mesh->places[i][1] == corner->vertex.y
            && mesh->places[i][2] == corner->vertex.z) {
            return i;
        }
    }
    if (i == PLACES) {
        conv_stop("a driver of the DS cartridge has more than %d places", PLACES);
    }
    mesh->bones[i] = corner->bone;
    mesh->places[i][0] = corner->vertex.x;
    mesh->places[i][1] = corner->vertex.y;
    mesh->places[i][2] = corner->vertex.z;
    mesh->placeCount++;
    return i;
}

/* the faces of some parts of a file; those of a driver are where the bones of still put them */
static void FacesAdd(Mesh *mesh, const ModelSource *source, u32 parts, const Fit *fit, const DsFile *moves, BoneMatrix *still,
                     s32 head) {
    ModelFace *faces;
    MeshFace *to;
    MeshCorner *corner;
    f32 at[3];
    s32 count;
    s32 skin;
    s32 i;
    s32 j;

    skin = SkinsAdd(mesh, source);
    faces = dsmodel_faces(source, &count);
    mesh->faces = realloc(mesh->faces, (mesh->count + count + 1) * sizeof(MeshFace));
    if (mesh->faces == NULL) {
        conv_stop("out of memory");
    }
    for (i = 0; i < count; i++) {
        if (!(parts >> faces[i].part & 1)) {
            continue;
        }
        to = &mesh->faces[mesh->count++];
        to->skin = faces[i].texture < 0 ? -1 : skin + faces[i].texture;
        if (still != NULL) {            /* a driver has no glass: his eyes can lie flat on his face */
            to->look = faces[i].partFlags & PART_CLEAR ? LOOK_FLAT
                       : faces[i].texture >= 0 && source->pictures[faces[i].texture].clear ? LOOK_CUT : LOOK_SOLID;
        } else {
            to->look = (faces[i].partFlags & PART_CLEAR) || (to->skin >= 0 && mesh->skins[to->skin].format == FORMAT_GLASS)
                           ? LOOK_GLASS : LOOK_SOLID;
        }
        to->batch = -1;
        for (j = 0; j < 3; j++) {
            corner = &to->corners[j];
            corner->u = faces[i].corners[j].u;
            corner->v = faces[i].corners[j].v;
            corner->place = -1;
            corner->head = FALSE;
            dsmodel_colour(&faces[i].corners[j].vertex, corner->colour);
            if (still != NULL) {
                corner->place = PlaceOf(mesh, &faces[i].corners[j]);
                corner->head = head >= 0 && dsmodel_hangs(moves, faces[i].corners[j].bone, head);
                BonePoint(still[faces[i].corners[j].bone], mesh->places[corner->place], at);
            } else {
                at[0] = faces[i].corners[j].vertex.x;
                at[1] = faces[i].corners[j].vertex.y;
                at[2] = faces[i].corners[j].vertex.z;
            }
            FitPoint(fit, at, corner->at);
        }
    }
    free(faces);
}

/* ---- the model ----------------------------------------------------------------------------- */

typedef struct Build {
    MeshCorner *corners;
    ModelBatch *batches;
    MeshFace **order;
    s32 vertexCount;
    s32 batchCount;
    s32 faceCount;
} Build;

static s32 SameCorner(const MeshCorner *a, const MeshCorner *b) {
    return a->place == b->place && a->head == b->head && memcmp(a->at, b->at, sizeof(a->at)) == 0
           && memcmp(a->colour, b->colour, sizeof(a->colour)) == 0;
}

/* the vertices of the last batch: the head's go behind the body's */
static void BatchClose(Build *build) {
    MeshCorner sorted[BATCH_VERTICES];
    ModelBatch *batch;
    u8 number[BATCH_VERTICES];
    s32 count;
    s32 used;
    s32 head;
    s32 i;
    s32 j;

    if (build->batchCount == 0) {
        return;
    }
    batch = &build->batches[build->batchCount - 1];
    count = build->vertexCount - batch->vertexStart;
    used = 0;
    for (head = 0; head < 2; head++) {
        for (i = 0; i < count; i++) {
            if (build->corners[batch->vertexStart + i].head == head) {
                number[i] = used;
                sorted[used++] = build->corners[batch->vertexStart + i];
            }
        }
        if (head == 0) {
            batch->bodyVertexCount = used;
        }
    }
    memcpy(&build->corners[batch->vertexStart], sorted, count * sizeof(MeshCorner));
    for (i = batch->triangleStart; i < build->faceCount; i++) {
        for (j = 0; j < 3; j++) {
            build->order[i]->at[j] = number[build->order[i]->at[j]];
        }
    }
}

static void FacePut(Build *build, MeshFace *face) {
    ModelBatch *batch;
    s32 used;
    s32 i;
    s32 j;

    batch = &build->batches[build->batchCount - 1];
    for (i = 0; i < 3; i++) {
        used = build->vertexCount - batch->vertexStart;
        for (j = 0; j < used && !SameCorner(&build->corners[batch->vertexStart + j], &face->corners[i]); j++) {
        }
        if (j == used) {
            build->corners[build->vertexCount++] = face->corners[i];
        }
        face->at[i] = j;
    }
    face->batch = build->batchCount - 1;
    build->order[build->faceCount++] = face;
}

/* how many of a face's corners a batch does not have yet */
static s32 CornersNew(const Build *build, const MeshFace *face) {
    s32 count;
    s32 i;
    s32 j;

    count = 0;
    for (i = 0; i < 3; i++) {
        for (j = build->batches[build->batchCount - 1].vertexStart;
             j < build->vertexCount && !SameCorner(&build->corners[j], &face->corners[i]); j++) {
        }
        count += j == build->vertexCount;
    }
    return count;
}

/* the faces put into batches: those with one texture together, behind the solid ones what is flat on them, and
 * last what is clear. A batch goes on with the face that has the most corners in it already */
static void BatchesMake(Build *build, Mesh *mesh) {
    static const u32 sFlags[LOOKS] = { BATCH_SOLID, BATCH_CUT, BATCH_FLAT, BATCH_GLASS, BATCH_SKY };
    MeshFace *best;
    ModelBatch *batch;
    s32 look;
    s32 most;
    s32 needs;
    s32 i;
    s32 j;

    for (look = 0; look < LOOKS; look++) {
        for (i = 0; i < mesh->count; i++) {
            while (mesh->faces[i].look == look && mesh->faces[i].batch < 0) {
                BatchClose(build);
                batch = &build->batches[build->batchCount++];
                batch->textureIndex = mesh->faces[i].skin < 0 ? MODEL_NO_TEXTURE : mesh->faces[i].skin;
                batch->vertexStart = build->vertexCount;
                batch->triangleStart = build->faceCount;
                batch->group = 0;
                batch->flags = sFlags[look] | MODEL_BATCH_COLOURED;
                FacePut(build, &mesh->faces[i]);
                do {
                    best = NULL;
                    most = 4;
                    for (j = i + 1; j < mesh->count && most > 0; j++) {
                        if (mesh->faces[j].look != look || mesh->faces[j].batch >= 0 || mesh->faces[j].skin != mesh->faces[i].skin) {
                            continue;
                        }
                        needs = CornersNew(build, &mesh->faces[j]);
                        if (needs < most && build->vertexCount - batch->vertexStart + needs <= BATCH_VERTICES) {
                            most = needs;
                            best = &mesh->faces[j];
                        }
                    }
                    if (best != NULL) {
                        FacePut(build, best);
                    }
                } while (best != NULL);
            }
        }
    }
    BatchClose(build);
}

static MotionData *MotionMake(const Moves *moves, const Build *build, s32 places, const Vec3s *still) {
    MotionData *motion;
    MotionHead *heads;
    MotionStep *steps;
    Vec3s *first;
    s32 now[3];
    s32 before[3];
    s32 key;
    s32 i;
    s32 j;

    motion = dkr_pack_alloc(sizeof(MotionData));
    heads = dkr_pack_alloc(moves->keys * sizeof(MotionHead));
    first = dkr_pack_alloc(places * sizeof(Vec3s));
    steps = dkr_pack_alloc((moves->keys - 1) * places * sizeof(MotionStep));
    motion->heads = heads;
    motion->first = first;
    motion->steps = steps;
    motion->finer = moves->finer;
    motion->loops = moves->loops;
    for (key = 0; key < moves->keys; key++) {
        heads[key].x = Round(moves->head[key][0]);
        heads[key].y = Round(moves->head[key][1]);
        heads[key].z = Round(moves->head[key][2]);
        for (i = 0; i < places; i++) {
            for (j = 0; j < 3; j++) {
                now[j] = Round(moves->at[key][i][j]);
                before[j] = key == 0 ? 0 : Round(moves->at[key - 1][i][j]);
            }
            if (key == 0) {
                first[i].x = now[0] - still[i].x;
                first[i].y = now[1] - still[i].y;
                first[i].z = now[2] - still[i].z;
            } else {
                steps->x = now[0] - before[0];
                steps->y = now[1] - before[1];
                steps->z = now[2] - before[2];
                steps++;
            }
        }
    }
    return motion;
}

static void VertexPut(const MeshCorner *corner, Vertex *vertex) {
    vertex->x = Round(corner->at[0]);
    vertex->y = Round(corner->at[1]);
    vertex->z = Round(corner->at[2]);
    vertex->r = corner->colour[0];
    vertex->g = corner->colour[1];
    vertex->b = corner->colour[2];
    vertex->a = 255;
}

static void TrianglePut(const MeshFace *face, Triangle *triangle) {
    triangle->vi.s.flags = TRIANGLE_BOTH_SIDES;
    triangle->vi.s.vi0 = face->at[0];
    triangle->vi.s.vi1 = face->at[1];
    triangle->vi.s.vi2 = face->at[2];
    triangle->u0 = face->corners[0].u;
    triangle->v0 = face->corners[0].v;
    triangle->u1 = face->corners[1].u;
    triangle->v1 = face->corners[1].v;
    triangle->u2 = face->corners[2].u;
    triangle->v2 = face->corners[2].v;
}

/* room for a mesh's batches and one more: BuildFree */
static void BuildMake(Build *build, Mesh *mesh) {
    memset(build, 0, sizeof(*build));
    build->corners = dsmodel_room(mesh->count * 3 + 1, sizeof(MeshCorner));
    build->batches = dsmodel_room(mesh->count + 3, sizeof(ModelBatch));
    build->order = dsmodel_room(mesh->count + 1, sizeof(MeshFace *));
    BatchesMake(build, mesh);
}

static void BuildFree(Build *build) {
    free(build->corners);
    free(build->batches);
    free(build->order);
}

/* the model, in the pack; where things are held, and the balls others meet, are those of like. Its number
 * comes back */
static s32 ModelMake(Mesh *mesh, const ObjectModel *like, const Moves *moves, s32 motions) {
    Build build;
    ObjectModel *model;
    ModelBatch *batch;
    Vertex *vertex;
    Vec3s *still;
    ModelMotion *animations;
    s32 points;
    s32 held;
    s32 number;
    s32 i;

    held = like->attachPointCount + like->ballsLength / 2;
    still = dsmodel_room(mesh->placeCount + 1, sizeof(Vec3s));
    BuildMake(&build, mesh);
    points = build.vertexCount;
    if (held != 0) {
        batch = &build.batches[build.batchCount++];
        batch->textureIndex = MODEL_NO_TEXTURE;
        batch->bodyVertexCount = held;
        batch->vertexStart = points;
        batch->triangleStart = build.faceCount;
        batch->group = GROUP_NOT_LIT;
        batch->flags = BATCH_POINTS;
    }
    batch = &build.batches[build.batchCount];
    batch->vertexStart = points + held;
    batch->triangleStart = build.faceCount;

    number = packCount(PACK_OBJECT_MODEL);
    dkr_pack_begin(PACK_ID(PACK_OBJECT_MODEL, number));
    model = dkr_pack_alloc(sizeof(ObjectModel));
    model->radius = like->radius;
    model->attachPointCount = like->attachPointCount;
    model->ballsLength = like->ballsLength;
    model->numberOfTextures = mesh->skinCount;
    model->numberOfVertices = points + held;
    model->numberOfTriangles = build.faceCount;
    model->numberOfBatches = build.batchCount;
    model->numberOfAnimations = motions;
    model->animatedVertexCount = mesh->placeCount;
    model->textures = dkr_pack_alloc((mesh->skinCount + 1) * sizeof(ModelSkin));
    memcpy(model->textures, mesh->skins, mesh->skinCount * sizeof(ModelSkin));
    model->batches = dkr_pack_alloc((build.batchCount + 1) * sizeof(ModelBatch));
    memcpy(model->batches, build.batches, (build.batchCount + 1) * sizeof(ModelBatch));
    model->vertices = dkr_pack_alloc((points + held) * sizeof(Vertex));
    model->movingPlaces = dkr_pack_alloc((points + held) * sizeof(s16));
    for (i = 0; i < points; i++) {
        vertex = &model->vertices[i];
        VertexPut(&build.corners[i], vertex);
        model->movingPlaces[i] = build.corners[i].place;
        if (build.corners[i].place >= 0) {
            still[build.corners[i].place].x = vertex->x;
            still[build.corners[i].place].y = vertex->y;
            still[build.corners[i].place].z = vertex->z;
        }
    }
    model->attachPoints = dkr_pack_alloc((like->attachPointCount + 1) * sizeof(s16));
    model->balls = dkr_pack_alloc((like->ballsLength + 1) * sizeof(s16));
    for (i = 0; i < held; i++) {
        model->movingPlaces[points + i] = -1;
        if (i < like->attachPointCount) {
            model->vertices[points + i] = like->vertices[like->attachPoints[i]];
            model->attachPoints[i] = points + i;
        } else {
            model->vertices[points + i] = like->vertices[like->balls[(i - like->attachPointCount) * 2]];
            model->balls[(i - like->attachPointCount) * 2] = points + i;
            model->balls[(i - like->attachPointCount) * 2 + 1] = like->balls[(i - like->attachPointCount) * 2 + 1];
        }
    }
    model->triangles = dkr_pack_alloc((build.faceCount + 1) * sizeof(Triangle));
    for (i = 0; i < build.faceCount; i++) {
        TrianglePut(build.order[i], &model->triangles[i]);
    }
    animations = dkr_pack_alloc(motions * sizeof(ModelMotion));
    for (i = 0; i < motions; i++) {
        animations[i].data = MotionMake(&moves[i], &build, mesh->placeCount, still);
        animations[i].frames = moves[i].keys;
    }
    model->animations = animations;
    dkr_pack_end(model);
    BuildFree(&build);
    free(still);
    return number;
}

/* ---- how they move ------------------------------------------------------------------------- */

static void MovesRoom(Moves *moves, s32 keys) {
    if (keys > KEYS * 8) {
        conv_stop("a racer of the DS cartridge has an animation of %d keys", keys);
    }
    memset(moves, 0, sizeof(*moves));
    moves->keys = keys;
    moves->finer = 1;
    moves->at = dsmodel_room(keys, sizeof(*moves->at));
}

/* one key: the places on the bones where they stand. part of it, the rest is the pose before it: 1 for all */
static void KeyPut(const Mesh *mesh, BoneMatrix *bones, const Fit *fit, const Moves *from, s32 fromKey, f32 part, Moves *to,
                   s32 key) {
    f32 at[3];
    f32 point[3];
    s32 i;
    s32 j;

    for (i = 0; i <= mesh->placeCount; i++) {
        if (i == mesh->placeCount) {
            for (j = 0; j < 3; j++) {
                at[j] = bones[HEAD_BONE][3][j] / UNITS;
            }
        } else {
            BonePoint(bones[mesh->bones[i]], mesh->places[i], at);
        }
        FitPoint(fit, at, point);
        for (j = 0; j < 3; j++) {
            if (i == mesh->placeCount) {
                to->head[key][j] = from == NULL ? point[j] : from->head[fromKey][j] + (point[j] - from->head[fromKey][j]) * part;
            } else {
                to->at[key][i][j] = from == NULL ? point[j]
                                                 : from->at[fromKey][i][j] + (point[j] - from->at[fromKey][i][j]) * part;
            }
        }
    }
}

/* the same as a file of moves has the bones at a frame */
static void KeyMake(const Mesh *mesh, const DsFile *file, f32 frame, const Fit *fit, const Moves *from, s32 fromKey, f32 part,
                    Moves *to, s32 key) {
    BoneMatrix bones[BONES];

    dsmodel_pose(file, frame, bones);
    KeyPut(mesh, bones, fit, from, fromKey, part, to, key);
}

/* The animations of a driver, as long as those of this game are for the vehicles' code. The steering goes with
 * the wheel. The others begin at the driver steering straight and come into their own over their first part;
 * the one of being hit ends there too, the rest are played back again */
typedef struct Part {
    s8 file;                            /* in the driver's row */
    s8 length;                          /* as the game counts */
    s8 into;                            /* so long it takes to come into its own */
    s8 out;                             /* and out of it again at the end */
} Part;
static const Part sSteps[MOTIONS] = {
    { 1, 76, 0, 0 },
    { 7, 80, 24, 0 },
    { 2, 32, 16, 0 },
    { 3, 32, 6, 12 },
    { 4, 48, 12, 0 },
};

static void DriverMoves(const Mesh *mesh, const u8 *row, s32 motions, const Fit *fit, Moves *moves) {
    DsFile file;
    s32 frames;
    s32 bones;
    s32 keys;
    s32 motion;
    s32 key;
    s32 time;
    f32 part;
    f32 frame;

    for (motion = 0; motion < motions; motion++) {
        file = dsmodel_moves((s16) le16(row + sSteps[motion].file * 2), &frames, &bones);
        keys = sSteps[motion].length / KEY_TIME + 2;
        MovesRoom(&moves[motion], keys);
        moves[motion].finer = FINER;
        for (key = 0; key < keys; key++) {
            time = key * KEY_TIME;
            if (motion == 0) {
                frame = (f32) MIN(time, 2 * STEER_MIDDLE) / (2 * STEER_MIDDLE) * (frames - 1);
                KeyMake(mesh, &file, frame, fit, NULL, 0, 1.0f, &moves[0], key);
                continue;
            }
            part = MIN(1.0f, (f32) time / sSteps[motion].into);
            if (sSteps[motion].out != 0) {
                part = MIN(part, (f32) MAX(0, sSteps[motion].length - time) / sSteps[motion].out);
            }
            frame = MIN(1.0f, (f32) time / sSteps[motion].length) * (frames - 1);
            KeyMake(mesh, &file, frame, fit, &moves[0], STEER_MIDDLE / KEY_TIME, part, &moves[motion], key);
        }
    }
}

static void MovesFree(Moves *moves, s32 motions) {
    s32 i;

    for (i = 0; i < motions; i++) {
        free(moves[i].at);
    }
}

/* ---- all of them --------------------------------------------------------------------------- */

static void SourceFree(ModelSource *source) {
    free(source->pictures);
    free(source->blinks);
}

/* a racer of this cartridge: its model for a header of those the vehicles have */
static const ObjectModel *LikeModel(s32 header, f32 *scale) {
    const ObjectHeader *from;

    from = packFile(PACK_OBJECT_HEADER, header);
    *scale = from->scale;
    return packFile(PACK_OBJECT_MODEL, from->modelIds[0]);
}

/* where a vehicle goes, with its points on those of a model of this cartridge */
static void VehicleFit(const Vehicle *vehicle, const ModelSource *body, const ObjectModel *like, f32 scale, Fit *fit) {
    const Vertex *held;
    const u8 *point;
    s32 i;

    fit->scale = RACER_SCALE / scale;
    fit->y = 0.0f;
    fit->z = 0.0f;
    if (like->attachPointCount < vehicle->points || le16(body->file.bytes + 0xA) < vehicle->point + vehicle->points) {
        conv_stop("a vehicle of the DS cartridge has not the points for its parts");
    }
    point = ds_part(&body->file, le32(body->file.bytes + 0x28) + vehicle->point * 6, vehicle->points, 6);
    for (i = 0; i < vehicle->points; i++, point += 6) {
        held = &like->vertices[like->attachPoints[i]];
        fit->y += (held->y - (s16) le16(point + 2) / UNITS * fit->scale) / vehicle->points;
        fit->z += (held->z - (s16) le16(point + 4) / UNITS * fit->scale) / vehicle->points;
    }
}

static void RacerMake(s32 racer, const Vehicle *vehicle) {
    static Mesh mesh;
    static Moves moves[MOTIONS];
    ModelSource body;
    ModelSource driver;
    const ObjectModel *like;
    const u8 *row;
    BoneMatrix still[BONES];
    DsFile steering;
    Fit fit;
    f32 scale;
    s32 header;
    s32 frames;
    s32 bones;
    s32 model;

    header = vehicle->headers + sLikeHeaders[racer];
    like = LikeModel(header, &scale);
    row = ds_program(vehicle->drivers + sNumbers[racer] * DRIVER_FILES * 2, DRIVER_FILES * 2);
    dsmodel_read(vehicle->file, FALSE, &body);
    VehicleFit(vehicle, &body, like, scale, &fit);
    dsmodel_read((s16) le16(row), TRUE, &driver);
    steering = dsmodel_moves((s16) le16(row + 2), &frames, &bones);
    if (bones > SIGN_BONE || MODEL_JOINTS(&driver.file) > bones) {
        conv_stop("driver %d of the DS cartridge has %d bones, its steering %d", driver.file.number, MODEL_JOINTS(&driver.file), bones);
    }
    dsmodel_pose(&steering, (frames - 1) / 2.0f, still);

    memset(&mesh, 0, sizeof(mesh));
    FacesAdd(&mesh, &body, vehicle->parts | vehicle->bolted, &fit, NULL, NULL, -1);
    FacesAdd(&mesh, &driver, ~0u, &fit, &steering, still, HEAD_BONE);
    DriverMoves(&mesh, row, vehicle->motions, &fit, moves);
    model = ModelMake(&mesh, like, moves, vehicle->motions);
    conv_header_like(header, model, 2, scale);
    MovesFree(moves, vehicle->motions);
    free(mesh.faces);
    SourceFree(&body);
    SourceFree(&driver);
}

/* ---- as they stand to be chosen --------------------------------------------------------------- */

/* The sign with a player's number, which this cartridge's characters hold while he stands on them: before a
 * bone of the chest, in a hand each. An arm is a shoulder, an elbow and a hand. In the model's units there */
typedef struct Hold {
    s8 chest;
    s8 arms[2][3];                      /* that to the left as he is seen, the other */
    f32 y;                              /* from the chest */
    f32 z;
    f32 half;                           /* of the sign's width */
    f32 grip;                           /* from its middle to a hand, in halves; and how far behind it that is */
    f32 behind;
    f32 scale;                          /* he is made to stand among this cartridge's as large as he does there */
} Hold;
static const Hold sHolds[NEW_RACERS_FREE] = {
    { 2, { { 6, 12, 17 }, { 9, 14, 19 } }, -6.0f, -10.0f, 8.5f, 1.3f, 0.5f, 0.45f },
    { 2, { { 9, 14, 18 }, { 6, 12, 16 } }, -8.0f, -10.0f, 8.5f, 1.3f, 0.6f, 0.48f },
};
#define SELECT_MOTIONS 2                /* with a player on him, and without */
#define SIGN_SKINS 4                    /* the first textures of those models: the players' signs */
#define SIGN_TEXELS 32
#define SIGN_FACES 10
#define SIGN_ONE 100                    /* from its middle to its side, and to its frame's */
#define SIGN_FRAME 118
#define LOOP_KEYS 20                    /* of a dance that goes round, to two beats of the music */

s32 conv_racer_number(s32 racer) {
    return sNumbers[racer];
}

const u8 *conv_select_row(s32 racer) {
    return ds_program(TABLE_SELECT + sNumbers[racer] * SELECT_ROW, SELECT_ROW);
}

static f32 Length(const f32 *v) {
    return sqrtf(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]);
}

/* v turned as from has to turn to point where to does */
static void Turned(const f32 *from, const f32 *to, const f32 *v, f32 *out) {
    f32 axis[3];
    f32 cross[3];
    f32 both;
    f32 cosine;
    f32 along;
    s32 i;

    both = MAX(Length(from) * Length(to), 0.0001f);
    cosine = (from[0] * to[0] + from[1] * to[1] + from[2] * to[2]) / both;
    for (i = 0; i < 3; i++) {
        axis[i] = (from[(i + 1) % 3] * to[(i + 2) % 3] - from[(i + 2) % 3] * to[(i + 1) % 3]) / both;
    }
    along = (axis[0] * v[0] + axis[1] * v[1] + axis[2] * v[2]) / MAX(1.0f + cosine, 0.0001f);
    for (i = 0; i < 3; i++) {
        cross[i] = axis[(i + 1) % 3] * v[(i + 2) % 3] - axis[(i + 2) % 3] * v[(i + 1) % 3];
    }
    for (i = 0; i < 3; i++) {
        out[i] = v[i] * cosine + cross[i] + axis[i] * along;
    }
}

/* Puts the hand of an arm at a place, or as near as it reaches: the elbow goes where it bends as little as it
 * can from where it is. All that hangs on the arm goes along */
static void ArmReach(BoneMatrix *bones, const DsFile *file, s32 count, const s8 *arm, const f32 *place) {
    f32 way[2][3];
    f32 to[2][3];
    f32 shoulder[3];
    f32 elbow[3];
    f32 side[3];
    f32 reach[3];
    f32 off[3];
    f32 upper;
    f32 lower;
    f32 far;
    f32 along;
    f32 out;
    s32 fore;
    s32 bone;
    s32 row;
    s32 i;

    for (i = 0; i < 3; i++) {
        shoulder[i] = bones[arm[0]][3][i];
        elbow[i] = bones[arm[1]][3][i];
        way[0][i] = elbow[i] - shoulder[i];
        way[1][i] = bones[arm[2]][3][i] - elbow[i];
        reach[i] = place[i] - shoulder[i];
    }
    upper = Length(way[0]);
    lower = Length(way[1]);
    far = Length(reach);
    for (i = 0; i < 3; i++) {
        reach[i] /= MAX(far, 0.0001f);
    }
    far = MAX(MIN(far, (upper + lower) * 0.995f), fabsf(upper - lower) * 1.005f);
    along = (far * far + upper * upper - lower * lower) / (2.0f * far);
    out = sqrtf(MAX(upper * upper - along * along, 0.0f));
    for (i = 0; i < 3; i++) {
        side[i] = way[0][i] - reach[i] * (way[0][0] * reach[0] + way[0][1] * reach[1] + way[0][2] * reach[2]);
    }
    for (i = 0; i < 3; i++) {
        to[0][i] = reach[i] * along + side[i] / MAX(Length(side), 0.0001f) * out;
        to[1][i] = reach[i] * far - to[0][i];
    }
    for (bone = 0; bone < count; bone++) {
        if (!dsmodel_hangs(file, bone, arm[0])) {
            continue;
        }
        fore = dsmodel_hangs(file, bone, arm[1]);
        for (i = 0; i < 3; i++) {
            off[i] = bones[bone][3][i] - (fore ? elbow[i] : shoulder[i]);
        }
        for (row = 0; row < 3; row++) {
            f32 turned[3];

            Turned(way[fore], to[fore], bones[bone][row], turned);
            memcpy(bones[bone][row], turned, sizeof(turned));
        }
        Turned(way[fore], to[fore], off, bones[bone][3]);
        for (i = 0; i < 3; i++) {
            bones[bone][3][i] += shoulder[i] + (fore ? to[0][i] : 0.0f);
        }
    }
}

/* the pose with the sign: held by both hands, or no larger than a point behind the chest */
static void SelectPose(const Hold *hold, const DsFile *file, s32 count, f32 frame, s32 held, BoneMatrix *bones) {
    f32 sign[3];
    f32 place[3];
    f32 half;
    s32 arm;
    s32 i;

    dsmodel_pose(file, frame, bones);
    memset(bones[SIGN_BONE], 0, sizeof(bones[SIGN_BONE]));
    memcpy(sign, bones[hold->chest][3], sizeof(sign));
    if (held) {
        half = hold->half * UNITS;
        sign[1] += hold->y * UNITS;
        sign[2] += hold->z * UNITS;
        for (i = 0; i < 3; i++) {
            bones[SIGN_BONE][i][i] = half / SIGN_ONE;
        }
        for (arm = 0; arm < 2; arm++) {
            place[0] = sign[0] + (arm == 0 ? half : -half) * hold->grip;
            place[1] = sign[1] - half * 0.25f;
            place[2] = sign[2] + half * hold->behind;
            ArmReach(bones, file, count, hold->arms[arm], place);
        }
    }
    memcpy(bones[SIGN_BONE][3], sign, sizeof(sign));
}

/* what the frame round the sign is made of in a model of this cartridge: that batch has the sign's corners too */
static s32 FrameSkin(const ObjectModel *like) {
    const Vertex *corner;
    const ModelBatch *batch;
    s32 found;
    s32 i;
    s32 j;

    corner = &like->vertices[like->batches[0].vertexStart];
    for (batch = like->batches + 1; batch < like->batches + like->numberOfBatches; batch++) {
        found = 0;
        for (i = batch[0].vertexStart; i < batch[1].vertexStart; i++) {
            for (j = 0; j < 4; j++) {
                found += like->vertices[i].x == corner[j].x && like->vertices[i].y == corner[j].y && like->vertices[i].z == corner[j].z;
            }
        }
        if (found == 4 && batch->textureIndex != MODEL_NO_TEXTURE) {
            return batch->textureIndex;
        }
    }
    conv_stop("a character to be chosen has a sign without a frame");
    return 0;
}

/* The sign and its frame: they face where he looks. Corners 0 to 3 are the sign's, 4 to 7 the frame's outer
 * ones, a little behind */
static void SignAdd(Mesh *mesh, const ObjectModel *like) {
    static const s16 at[8][3] = {
        { SIGN_ONE, SIGN_ONE, 0 }, { SIGN_ONE, -SIGN_ONE, 0 }, { -SIGN_ONE, -SIGN_ONE, 0 }, { -SIGN_ONE, SIGN_ONE, 0 },
        { SIGN_FRAME, SIGN_FRAME, 6 }, { SIGN_FRAME, -SIGN_FRAME, 6 }, { -SIGN_FRAME, -SIGN_FRAME, 6 },
        { -SIGN_FRAME, SIGN_FRAME, 6 },
    };
    static const u8 faces[SIGN_FACES][3] = {
        { 0, 1, 2 }, { 0, 2, 3 },
        { 4, 5, 1 }, { 4, 1, 0 }, { 5, 6, 2 }, { 5, 2, 1 }, { 6, 7, 3 }, { 6, 3, 2 }, { 7, 4, 0 }, { 7, 0, 3 },
    };
    MeshFace *face;
    Corner corner;
    const s16 *from;
    s32 i;
    s32 j;

    if (like->numberOfTextures < SIGN_SKINS || like->batches[0].textureIndex != 0) {
        conv_stop("a character to be chosen has no signs for the players");
    }
    memcpy(mesh->skins, like->textures, SIGN_SKINS * sizeof(ModelSkin));
    mesh->skins[SIGN_SKINS] = like->textures[FrameSkin(like)];
    mesh->skinCount = SIGN_SKINS + 1;
    mesh->faces = dsmodel_room(SIGN_FACES, sizeof(MeshFace));
    mesh->count = SIGN_FACES;
    for (i = 0; i < SIGN_FACES; i++) {
        face = &mesh->faces[i];
        face->skin = i < 2 ? 0 : SIGN_SKINS;
        face->batch = -1;
        for (j = 0; j < 3; j++) {
            from = at[faces[i][j]];
            memset(&corner, 0, sizeof(corner));
            corner.vertex.x = from[0];
            corner.vertex.y = from[1];
            corner.vertex.z = from[2];
            corner.bone = SIGN_BONE;
            face->corners[j].place = PlaceOf(mesh, &corner);
            face->corners[j].at[0] = from[0];
            face->corners[j].at[1] = from[1];
            face->corners[j].at[2] = from[2];
            memset(face->corners[j].colour, 255, sizeof(face->corners[j].colour));
            /* he who looks at it has the greater x to his left; these pictures begin below */
            face->corners[j].u = (SIGN_ONE - from[0]) * SIGN_TEXELS * 32 / (2 * SIGN_ONE) - 16;
            face->corners[j].v = (SIGN_ONE + from[1]) * SIGN_TEXELS * 32 / (2 * SIGN_ONE) - 16;
        }
    }
}

static void SelectMake(s32 racer) {
    static Mesh mesh;
    static const s8 sFiles[SELECT_MOTIONS] = { SELECT_CHOSEN, SELECT_IDLE };
    Moves moves[SELECT_MOTIONS];
    BoneMatrix bones[BONES];
    ModelSource source;
    const ObjectModel *like;
    const Hold *hold;
    const u8 *row;
    DsFile file;
    Fit fit;
    f32 scale;
    s32 frames;
    s32 count;
    s32 motion;
    s32 place;
    s32 key;
    s32 i;

    like = LikeModel(sLikeSelect[racer], &scale);
    row = conv_select_row(racer);
    hold = &sHolds[racer];
    fit.scale = hold->scale * le32(row + SELECT_SIZE) / 0x1000 / scale;
    fit.y = 0.0f;
    fit.z = 0.0f;
    dsmodel_read((s16) le16(row + SELECT_MODEL), TRUE, &source);

    memset(&mesh, 0, sizeof(mesh));
    SignAdd(&mesh, like);
    file = dsmodel_moves((s16) le16(row + SELECT_IDLE), &frames, &count);
    if (count > SIGN_BONE || MODEL_JOINTS(&source.file) > count) {
        conv_stop("character %d of the DS cartridge has %d bones, his moves %d", source.file.number, MODEL_JOINTS(&source.file), count);
    }
    SelectPose(hold, &file, count, 0.0f, FALSE, bones);
    FacesAdd(&mesh, &source, ~0u, &fit, &file, bones, -1);
    for (motion = 0; motion < SELECT_MOTIONS; motion++) {
        file = dsmodel_moves((s16) le16(row + sFiles[motion]), &frames, &count);
        MovesRoom(&moves[motion], frames);
        for (key = 0; key < frames; key++) {
            SelectPose(hold, &file, count, key, sFiles[motion] == SELECT_CHOSEN, bones);
            KeyPut(&mesh, bones, &fit, NULL, 0, 1.0f, &moves[motion], key);
        }
        /* one that ends as it began goes round, the others there and back */
        for (place = 0; place < mesh.placeCount; place++) {
            for (i = 0; i < 3; i++) {
                if (fabsf(moves[motion].at[frames - 1][place][i] - moves[motion].at[0][place][i]) > 1.0f / scale) {
                    break;
                }
            }
            if (i < 3) {
                break;
            }
        }
        moves[motion].loops = place < mesh.placeCount ? 0 : MAX(1, (frames + LOOP_KEYS / 2) / LOOP_KEYS);
    }
    conv_header_like(sLikeSelect[racer], ModelMake(&mesh, like, moves, SELECT_MOTIONS), 1, scale);
    MovesFree(moves, SELECT_MOTIONS);
    free(mesh.faces);
    SourceFree(&source);
}

/* Taj and Wizpig are this cartridge's there too, each with two of his own animations, and before them the sign */
typedef struct BigSelect {
    s32 model;
    s8 motions[SELECT_MOTIONS];
    f32 height;                         /* as he stands there */
    f32 sign[2];                        /* the sign's middle, in parts of his height: how high, how far before him */
    f32 half;                           /* of its width */
} BigSelect;
static const BigSelect sBigSelect[NEW_RACERS - NEW_RACERS_FREE] = {
    { 208, { 5, 4 }, 44.0f, { 0.43f, 0.30f }, 0.11f },
    { 213, { 0, 0 }, 62.0f, { 0.36f, 0.33f }, 0.11f },
};

static void BigSelectMake(s32 racer) {
    static Mesh mesh;
    Moves moves[SELECT_MOTIONS];
    const BigSelect *big;
    const ObjectModel *like;
    const ObjectModel *own;
    const ModelMotion *motion;
    const ModelBatch *batch;
    const Triangle *triangle;
    const u8 *vertices;
    MeshFace *face;
    MeshCorner *corner;
    f32 at[3];
    f32 scale;
    f32 low;
    f32 high;
    f32 fit;
    s32 now[PLACES][3];
    s32 still[PLACES][3];
    s32 places;
    s32 vertex;
    s32 skin;
    s32 key;
    s32 i;
    s32 j;
    s32 k;

    big = &sBigSelect[racer - NEW_RACERS_FREE];
    like = LikeModel(sLikeSelect[racer], &scale);
    own = packFile(PACK_OBJECT_MODEL, big->model);
    low = 32767.0f;
    high = -32768.0f;
    for (i = 0; i < own->numberOfVertices; i++) {
        low = MIN(low, own->vertices[i].y);
        high = MAX(high, own->vertices[i].y);
        if (own->movingPlaces[i] >= 0) {
            still[own->movingPlaces[i]][0] = own->vertices[i].x;
            still[own->movingPlaces[i]][1] = own->vertices[i].y;
            still[own->movingPlaces[i]][2] = own->vertices[i].z;
        }
    }
    fit = big->height / (high - low) / scale;

    memset(&mesh, 0, sizeof(mesh));
    SignAdd(&mesh, like);
    skin = mesh.skinCount;
    places = mesh.placeCount;
    if (skin + own->numberOfTextures > SKINS || places + own->animatedVertexCount > PLACES) {
        conv_stop("model %d is too large to be chosen", big->model);
    }
    memcpy(&mesh.skins[skin], own->textures, own->numberOfTextures * sizeof(ModelSkin));
    mesh.skinCount += own->numberOfTextures;
    mesh.placeCount += own->animatedVertexCount;
    mesh.faces = realloc(mesh.faces, (mesh.count + own->numberOfTriangles) * sizeof(MeshFace));
    if (mesh.faces == NULL) {
        conv_stop("out of memory");
    }
    for (i = 0; i < own->numberOfBatches; i++) {
        batch = &own->batches[i];
        for (j = batch[0].triangleStart; j < batch[1].triangleStart; j++) {
            triangle = &own->triangles[j];
            vertices = &triangle->vi.v[1];
            face = &mesh.faces[mesh.count++];
            memset(face, 0, sizeof(*face));
            face->batch = -1;
            face->skin = batch->textureIndex == MODEL_NO_TEXTURE ? -1 : skin + batch->textureIndex;
            face->look = face->skin >= 0 && mesh.skins[face->skin].format == FORMAT_CUT ? LOOK_CUT : LOOK_SOLID;
            for (k = 0; k < 3; k++) {
                corner = &face->corners[k];
                vertex = batch->vertexStart + vertices[k];
                corner->at[0] = own->vertices[vertex].x * fit;
                corner->at[1] = (own->vertices[vertex].y - low) * fit;
                corner->at[2] = own->vertices[vertex].z * fit;
                corner->place = own->movingPlaces[vertex] < 0 ? -1 : places + own->movingPlaces[vertex];
                corner->colour[0] = batch->group == GROUP_NOT_LIT ? own->vertices[vertex].r : 255;
                corner->colour[1] = batch->group == GROUP_NOT_LIT ? own->vertices[vertex].g : 255;
                corner->colour[2] = batch->group == GROUP_NOT_LIT ? own->vertices[vertex].b : 255;
                corner->colour[3] = 255;
            }
            face->corners[0].u = triangle->u0;
            face->corners[0].v = triangle->v0;
            face->corners[1].u = triangle->u1;
            face->corners[1].v = triangle->v1;
            face->corners[2].u = triangle->u2;
            face->corners[2].v = triangle->v2;
        }
    }
    for (i = 0; i < SELECT_MOTIONS; i++) {
        motion = &own->animations[big->motions[i]];
        MovesRoom(&moves[i], motion->frames);
        for (key = 0; key < motion->frames; key++) {
            for (j = 0; j < own->animatedVertexCount; j++) {
                const s16 *way = key == 0 ? &motion->data->first[j].x
                                          : &motion->data->steps[(key - 1) * own->animatedVertexCount + j].x;

                for (k = 0; k < 3; k++) {
                    now[j][k] = (key == 0 ? still[j][k] : now[j][k]) + way[k];
                    moves[i].at[key][places + j][k] = (now[j][k] - (k == 1 ? low : 0.0f)) * fit;
                }
            }
            for (j = 0; j < places; j++) {      /* the sign */
                at[0] = mesh.places[j][0] / SIGN_ONE * big->half;
                at[1] = mesh.places[j][1] / SIGN_ONE * big->half + big->sign[0];
                at[2] = mesh.places[j][2] / SIGN_ONE * big->half - big->sign[1];
                for (k = 0; k < 3; k++) {       /* without a player it is a point inside him */
                    at[k] = i == 0 ? at[k] : k == 1 ? big->sign[0] : 0.0f;
                    moves[i].at[key][j][k] = at[k] * big->height / scale;
                }
            }
        }
    }
    conv_header_like(sLikeSelect[racer], ModelMake(&mesh, like, moves, SELECT_MOTIONS), 1, scale);
    MovesFree(moves, SELECT_MOTIONS);
    free(mesh.faces);
}

/* The scene there has a set of its animations for each lot of characters that can be open. In each all stand
 * anew in two rows, as wide as they are, each turned to the camera, which goes back for it with what is right
 * before it. Taj and Wizpig have to be won, so all sets are there three times: without the two, with Taj, with both */
#define SELECT_KEY 148                  /* the object that is a key of an animation */
#define SELECT_CAMERA 0x97              /* the objects they move: the camera, */
#define SELECT_BACK 20                  /* so far it goes */
#define SELECT_FLOWERS 80               /* from here on all things are before the characters */
#define SELECT_WIDTH 152.0f             /* of the back row; the front row's is less by what it is nearer */
#define SELECT_FRONT_WIDTH 124.0f
static const s16 sSelectObjects[CHARACTERS] = {
    0xA0, 0xA1, 0xA2, 0xC0, 0xA3, 0xA4, 0xA5, 0xA6, 0xF2, 0xFB,
    OBJECT_NEW_SELECT, OBJECT_NEW_SELECT + 1, OBJECT_NEW_SELECT + 2, OBJECT_NEW_SELECT + 3,
};
static const u8 sSelectWidths[CHARACTERS] = { 27, 22, 20, 24, 20, 24, 23, 20, 21, 18, 22, 18, 28, 34 };

static void SelectRow(ActorKey **keys, const s8 *row, f32 width, const ActorKey *camera) {
    f32 all;
    f32 at;
    s32 i;

    all = 0.0f;
    for (i = 0; i < SELECT_ROW_LENGTH; i++) {
        all += keys[row[i]] != NULL ? sSelectWidths[row[i]] : 0;
    }
    /* the middle of the picture, as far off as the third, Diddy and Tiptup, who are always there */
    at = camera->common.x + tanf((s8) -camera->yaw * (3.14159265f / 128.0f)) * (camera->common.z - keys[row[2]]->common.z)
         - width / 2.0f;
    for (i = 0; i < SELECT_ROW_LENGTH; i++) {
        ActorKey *key = keys[row[i]];

        if (key == NULL) {
            continue;
        }
        at += sSelectWidths[row[i]] / all * width / 2.0f;
        key->common.x = Round(at);
        key->yaw = 128 - Round(atan2f(at - camera->common.x, camera->common.z - key->common.z) * (128.0f / 3.14159265f));
        at += sSelectWidths[row[i]] / all * width / 2.0f;
    }
}

void conv_select_places(ObjectMap *map) {
    static const s8 back[SELECT_ROW_LENGTH] = SELECT_BACK_ROW;
    static const s8 front[SELECT_ROW_LENGTH] = SELECT_FRONT_ROW;
    ActorKey *keys[CHARACTERS];
    ActorKey *camera;
    ActorKey *key;
    ObjectEntry *entry;
    u8 *end;
    s32 set;
    s32 like;
    s32 i;

    end = (u8 *) map->entries + map->size;
    for (entry = map->entries; (u8 *) entry < end; entry = mapEntryNext(entry)) {
        if (entry->z >= SELECT_FLOWERS && mapEntryObject(entry) != SELECT_KEY) {
            entry->z += SELECT_BACK;
        }
    }
    for (entry = map->entries; (u8 *) entry < end; entry = mapEntryNext(entry)) {
        key = (ActorKey *) entry;
        if (mapEntryObject(entry) != SELECT_KEY || key->cutscene == KEY_ANY_CUTSCENE) {
            continue;
        }
        if (key->cutscene < 0 || key->cutscene >= SELECT_SETS) {
            conv_stop("the characters to be chosen have a set %d", key->cutscene);
        }
        for (i = 1; i < SELECT_STEPS; i++) {
            key = (ActorKey *) ((u8 *) map->entries + map->size);
            map->size += mapEntrySize(entry);
            memcpy(key, entry, mapEntrySize(entry));
            key->cutscene += i * SELECT_SETS;
        }
    }
    for (set = 0; set < SELECT_STEPS * SELECT_SETS; set++) {
        memset(keys, 0, sizeof(keys));
        camera = NULL;
        end = (u8 *) map->entries + map->size;
        for (entry = map->entries; (u8 *) entry < end; entry = mapEntryNext(entry)) {
            key = (ActorKey *) entry;
            if (mapEntryObject(entry) != SELECT_KEY || key->cutscene != set) {
                continue;
            }
            if (key->objectId == SELECT_CAMERA) {
                camera = key;
            }
            for (i = 0; i < OLD_RACERS; i++) {
                if (key->objectId == sSelectObjects[i]) {
                    keys[i] = key;
                }
            }
        }
        if (camera == NULL || keys[CHARACTER_DIDDY] == NULL || keys[CHARACTER_TIPTUP] == NULL) {
            conv_stop("the characters to be chosen do not stand as they should in set %d", set);
        }
        camera->common.z += SELECT_BACK;
        for (i = OLD_RACERS; i < OLD_RACERS + NEW_RACERS_FREE + set / SELECT_SETS; i++) {
            like = i == CHARACTER_TINY || i == CHARACTER_DIXIE ? CHARACTER_TIPTUP : CHARACTER_DIDDY;
            key = (ActorKey *) ((u8 *) map->entries + map->size);
            map->size += mapEntrySize(&keys[like]->common);
            memcpy(key, keys[like], mapEntrySize(&keys[like]->common));
            key->objectId = sSelectObjects[i];
            key->track = TRACK_NEW_SELECT + i - OLD_RACERS;
            key->scale = 64;
            key->pitch = 0;
            keys[i] = key;
        }
        SelectRow(keys, back, SELECT_WIDTH, camera);
        SelectRow(keys, front, SELECT_FRONT_WIDTH, camera);
    }
}

/* ---- what this cartridge's vehicles get ----------------------------------------------------- */

static struct {
    Mesh mesh;
    Build build;
    const Vehicle *vehicle;
    ModelSource body;
    s32 nearest;                        /* the header's first model: those for far off have no points */
} sParts;

void conv_dsparts_make(s32 model, ModelMore *more) {
    static const Fit same = { 1.0f, 0.0f, 0.0f };
    f32 scale;
    s32 vehicle;
    s32 racer;
    s32 count;
    s32 i;

    if (!ds_present()) {
        return;
    }
    for (vehicle = 0; vehicle < VEHICLES; vehicle++) {
        for (racer = 0; racer < OLD_HEADERS; racer++) {
            i = 0;
            while (conv_header_model(sVehicles[vehicle].headers + racer, i, &scale, &count) != model && i < count) {
                i++;
            }
            if (i < count) {
                break;
            }
        }
        if (racer < OLD_HEADERS) {
            break;
        }
    }
    if (vehicle == VEHICLES) {
        return;
    }
    memset(&sParts.mesh, 0, sizeof(sParts.mesh));
    sParts.vehicle = &sVehicles[vehicle];
    sParts.nearest = conv_header_model(sVehicles[vehicle].headers + racer, 0, &scale, &count);
    dsmodel_read(sParts.vehicle->file, FALSE, &sParts.body);
    FacesAdd(&sParts.mesh, &sParts.body, sParts.vehicle->bolted, &same, NULL, NULL, -1);
    BuildMake(&sParts.build, &sParts.mesh);
    more->textures = sParts.mesh.skinCount;
    more->vertices = sParts.build.vertexCount;
    more->triangles = sParts.build.faceCount;
    more->batches = sParts.build.batchCount;
}

/* The parts go before the first batch that is seen through, for all from there on is drawn later */
void conv_dsparts_add(ObjectModel *model) {
    const ObjectModel *near;
    ModelBatch *batches;
    MeshCorner corner;
    Fit fit;
    s32 vertices;
    s32 triangles;
    s32 place;
    s32 more;
    s32 i;

    near = packFile(PACK_OBJECT_MODEL, sParts.nearest);
    VehicleFit(sParts.vehicle, &sParts.body, near == NULL ? model : near, OLD_SCALE, &fit);
    batches = model->batches;
    for (place = 0; place < model->numberOfBatches && (batches[place].flags & BATCH_GLASS) != BATCH_GLASS; place++) {
    }
    vertices = batches[place].vertexStart;
    triangles = batches[place].triangleStart;

    more = sParts.build.vertexCount;
    memmove(&model->vertices[vertices + more], &model->vertices[vertices], (model->numberOfVertices - vertices) * sizeof(Vertex));
    if (model->movingPlaces != NULL) {
        memmove(&model->movingPlaces[vertices + more], &model->movingPlaces[vertices],
                (model->numberOfVertices - vertices) * sizeof(s16));
    }
    for (i = 0; i < more; i++) {
        corner = sParts.build.corners[i];
        FitPoint(&fit, sParts.build.corners[i].at, corner.at);
        VertexPut(&corner, &model->vertices[vertices + i]);
        if (model->movingPlaces != NULL) {
            model->movingPlaces[vertices + i] = -1;
        }
    }
    for (i = 0; i < model->attachPointCount; i++) {
        model->attachPoints[i] += model->attachPoints[i] >= vertices ? more : 0;
    }
    for (i = 0; i < model->ballsLength; i += 2) {
        model->balls[i] += model->balls[i] >= vertices ? more : 0;
    }

    more = sParts.build.faceCount;
    memmove(&model->triangles[triangles + more], &model->triangles[triangles],
            (model->numberOfTriangles - triangles) * sizeof(Triangle));
    for (i = 0; i < more; i++) {
        TrianglePut(sParts.build.order[i], &model->triangles[triangles + i]);
    }

    more = sParts.build.batchCount;
    memmove(&batches[place + more], &batches[place], (model->numberOfBatches + 1 - place) * sizeof(ModelBatch));
    for (i = place + more; i <= model->numberOfBatches + more; i++) {
        batches[i].vertexStart += sParts.build.vertexCount;
        batches[i].triangleStart += sParts.build.faceCount;
    }
    for (i = 0; i < more; i++) {
        batches[place + i] = sParts.build.batches[i];
        batches[place + i].vertexStart += vertices;
        batches[place + i].triangleStart += triangles;
        if (batches[place + i].textureIndex != MODEL_NO_TEXTURE) {
            batches[place + i].textureIndex += model->numberOfTextures;
        }
    }
    memcpy(&model->textures[model->numberOfTextures], sParts.mesh.skins, sParts.mesh.skinCount * sizeof(ModelSkin));

    model->numberOfTextures += sParts.mesh.skinCount;
    model->numberOfVertices += sParts.build.vertexCount;
    model->numberOfTriangles += sParts.build.faceCount;
    model->numberOfBatches += sParts.build.batchCount;
    BuildFree(&sParts.build);
    free(sParts.mesh.faces);
    SourceFree(&sParts.body);
}

/* ---- a sky ---------------------------------------------------------------------------------- */

s32 conv_dssky(s32 file, s32 like) {
    static Mesh mesh;
    ModelSource source;
    Fit fit = { 1.0f, 0.0f, 0.0f };
    f32 scale;
    s32 model;
    s32 i;

    dsmodel_read(file, FALSE, &source);
    memset(&mesh, 0, sizeof(mesh));
    FacesAdd(&mesh, &source, ~0u, &fit, NULL, NULL, -1);
    for (i = 0; i < mesh.count; i++) {
        mesh.faces[i].look = LOOK_SKY;
    }
    model = ModelMake(&mesh, LikeModel(like, &scale), NULL, 0);
    conv_header_like(like, model, 1, 1.0f);
    free(mesh.faces);
    SourceFree(&source);
    return packCount(PACK_OBJECT_HEADER) - 1;
}

/* ---- Taj and Wizpig ------------------------------------------------------------------------- */

/* This cartridge's own: the Taj of the island with the carpet of his challenges, and the Wizpig of the first race
 * against him. Wizpig is as large as goes through every track: the lowest tunnel, on level 20, is 120 high in its
 * middle and 108 beside it, and this makes him 110. Taj is 65: much larger than a driver, but clearly smaller than
 * Wizpig. The two would be 209 and 89 as they are on the island and in that race */
typedef struct Big {
    s32 header;                         /* of the object he is there */
    s32 models[2];
    s32 count;
    f32 scale;
} Big;
static const Big sBig[NEW_RACERS - NEW_RACERS_FREE] = {
    { 41, { 208, 203 }, 2, 0.44f },
    { 233, { 213, -1 }, 1, 0.526f },
};

static void BigMake(s32 racer) {
    const Big *big;

    big = &sBig[racer - NEW_RACERS_FREE];
    conv_header_big(sVehicles[2].headers + sLikeHeaders[racer], big->header, big->models, big->count, big->scale);
}

/* ---- the four ------------------------------------------------------------------------------- */

void conv_dsracers(void) {
    s32 vehicle;
    s32 racer;

    if (!ds_present()) {
        return;
    }
    for (vehicle = 0; vehicle < VEHICLES; vehicle++) {
        for (racer = 0; racer < NEW_RACERS; racer++) {
            if (racer >= NEW_RACERS_FREE) {
                BigMake(racer);
            } else {
                RacerMake(racer, &sVehicles[vehicle]);
            }
        }
    }
    for (racer = 0; racer < NEW_RACERS; racer++) {
        if (racer >= NEW_RACERS_FREE) {
            BigSelectMake(racer);
        } else {
            SelectMake(racer);
        }
    }
}
