/* dsfilm.c: the film the story begins with on the Nintendo DS cartridge, made into one record of this
 * game's own kind (film.h): its clips with how each bone moves, the models it is played with, and what
 * is said, which that console wrote on its second screen. Its texts are in three languages. */
#include "dsmodel.h"
#include "film.h"
#include "dstrack.h"

/* the film's part of the program, and its tables there */
#define FILM_OVERLAY 4
#define TABLE_CLIPS 0x020E7630          /* cutsceneStoryClips: words, the clips' files */
#define TABLE_LINES 0x020E7618          /* cutsceneStoryLines: halves, numbers of texts */
#define TABLE_WAITS 0x020E7650          /* cutsceneStoryLineTimes: words, in thirtieths of a second */
#define TICKS_A_WAIT 2                  /* ours to one of those */

#define TEXTS_ENGLISH 778
#define TEXTS_FRENCH 779
#define TEXTS_GERMAN 780

#define CLIP_HEAD 32
#define CLIP_PART 8
#define CLIP_PROP 52
#define POSE_NUMBERS 9                  /* place, angle, scale: three each */
#define FX_ONE 4096.0f

#define NONE -1

#define MODELS 32                       /* more than the film has */

typedef struct Made {
    s32 file;
    FilmModel *model;
} Made;

static Made sMade[MODELS];
static s32 sMadeCount;

static s32 le32s(const u8 *p) {
    return (s32) le32(p);
}

static s32 SameCorner(const Vertex *vertex, u8 bone, const Corner *corner) {
    return memcmp(vertex, &corner->vertex, sizeof(Vertex)) == 0 && bone == corner->bone;
}

/* the faces put into batches: those with one texture together, what is clear behind all else */
static void BatchesMake(FilmModel *model, ModelFace *faces, s32 count, s32 joints) {
    ModelFace **order;
    ModelFace *other;
    Vertex *vertices;
    u8 *bones;
    FilmBatch *batches;
    Triangle *triangle;
    s32 vertex;
    s32 batch;
    s32 made;
    s32 used;
    s32 clear;
    s32 i;
    s32 j;
    s32 k;
    s32 m;

    order = dsmodel_room(count + 1, sizeof(ModelFace *));
    vertices = dsmodel_room(count * 3 + 1, sizeof(Vertex));
    bones = dsmodel_room(count * 3 + 1, 1);
    batches = dsmodel_room(count + 1, sizeof(FilmBatch));
    vertex = 0;
    batch = 0;
    made = 0;
    for (clear = 0; clear < 2; clear++) {
        for (i = 0; i < count; i++) {
            if (faces[i].clear != clear || faces[i].batch >= 0) {
                continue;
            }
            used = BATCH_VERTICES;
            for (j = i; j < count; j++) {
                other = &faces[j];
                if (other->clear != clear || other->batch >= 0 || other->texture != faces[i].texture) {
                    continue;
                }
                if (used + 3 > BATCH_VERTICES) {
                    batches[batch].texture = other->texture;
                    batches[batch].clear = clear;
                    batches[batch].vertex = vertex;
                    batches[batch].triangle = made;
                    batch++;
                    used = 0;
                }
                for (k = 0; k < 3; k++) {
                    for (m = 0; m < used && !SameCorner(&vertices[vertex - used + m], bones[vertex - used + m], &other->corners[k]); m++) {
                    }
                    if (m == used) {
                        vertices[vertex] = other->corners[k].vertex;
                        bones[vertex] = other->corners[k].bone;
                        vertex++;
                        used++;
                    }
                    other->at[k] = m;
                }
                other->batch = batch - 1;
                order[made++] = other;
            }
        }
    }
    batches[batch].vertex = vertex;
    batches[batch].triangle = made;

    model->batchCount = batch;
    model->batches = dkr_pack_alloc((batch + 1) * sizeof(FilmBatch));
    memcpy(model->batches, batches, (batch + 1) * sizeof(FilmBatch));
    model->vertexCount = vertex;
    model->vertices = dkr_pack_alloc(vertex * sizeof(Vertex));
    memcpy(model->vertices, vertices, vertex * sizeof(Vertex));
    if (joints != 0) {
        model->bones = dkr_pack_alloc(vertex);
        memcpy(model->bones, bones, vertex);
    }
    model->triangles = dkr_pack_alloc(made * sizeof(Triangle));
    for (i = 0; i < made; i++) {
        triangle = &model->triangles[i];
        triangle->vi.s.vi0 = order[i]->at[0];
        triangle->vi.s.vi1 = order[i]->at[1];
        triangle->vi.s.vi2 = order[i]->at[2];
        triangle->u0 = order[i]->corners[0].u;
        triangle->v0 = order[i]->corners[0].v;
        triangle->u1 = order[i]->corners[1].u;
        triangle->v1 = order[i]->corners[1].v;
        triangle->u2 = order[i]->corners[2].u;
        triangle->v2 = order[i]->corners[2].v;
    }
    free(order);
    free(vertices);
    free(bones);
    free(batches);
}

/* the models' files and textures, made before the film's own record is begun: a texture is one of its own */
static ModelSource sSources[MODELS];
static s32 sSourceCount;

static void SourceRead(s32 number) {
    s32 i;

    for (i = 0; i < sSourceCount; i++) {
        if (sSources[i].file.number == number) {
            return;
        }
    }
    if (sSourceCount == MODELS) {
        conv_stop("the film of the DS cartridge has more than %d models", MODELS);
    }
    dsmodel_read(number, FALSE, &sSources[sSourceCount]);
    if (sSources[sSourceCount].blinks != NULL && sSources[sSourceCount].blinkCount != FILM_BLINKS) {
        conv_stop("file %d of the DS cartridge has eyes of %d pictures", number, sSources[sSourceCount].blinkCount);
    }
    sSourceCount++;
}

static FilmModel *ModelMake(s32 number, s32 *joints) {
    ModelSource *source;
    FilmModel *model;
    ModelFace *faces;
    s32 count;
    s32 i;

    for (source = sSources; source->file.number != number; source++) {
    }
    *joints = MODEL_JOINTS(&source->file);
    for (i = 0; i < sMadeCount; i++) {
        if (sMade[i].file == number) {
            return sMade[i].model;
        }
    }
    if (*joints > 256) {
        conv_stop("file %d of the DS cartridge has %d bones", number, *joints);
    }
    model = dkr_pack_alloc(sizeof(FilmModel));
    model->unit = MODEL_FLAGS(&source->file) & MODEL_BONES ? UNIT_BONES : UNIT_OWN;
    model->textureCount = source->pictureCount;
    model->textures = dkr_pack_alloc(source->pictureCount * sizeof(s16));
    for (i = 0; i < source->pictureCount; i++) {
        model->textures[i] = source->pictures[i].number;
    }
    model->blinkTexture = source->blinkTexture;
    for (i = 0; i < source->blinkCount; i++) {
        model->blinks[i] = source->blinks[i].number;
    }
    faces = dsmodel_faces(source, &count);
    BatchesMake(model, faces, count, *joints);
    free(faces);
    sMade[sMadeCount].file = number;
    sMade[sMadeCount++].model = model;
    return model;
}

/* A clip's file: some have the size before it */
static DsFile ClipRead(s32 number) {
    DsFile file;

    file = ds_file(number, TYPE_PLAIN);
    if (le32(ds_part(&file, 0, 1, 4)) == file.size - 4) {
        file.bytes += 4;
        file.size -= 4;
    }
    ds_part(&file, 0, 1, CLIP_HEAD);
    return file;
}

static s32 ClipParts(const DsFile *file) { return le16(file->bytes); }
static s32 ClipProps(const DsFile *file) { return le16(file->bytes + 8); }

/* How the bones move. The frames lie in pieces, each packed twice; in one, all frames of one number of one
 * bone follow each other, and every other word has its bytes turned about. The first frame of a piece is
 * whole, the others are what they differ by from the one before */
static void PosesMake(FilmClip *clip, const DsFile *file) {
    const u8 *word;
    const u8 *packed;
    f32 *to;
    u8 *bytes;
    s32 *sums;
    u32 at;
    u32 size;
    u32 room;
    u32 n;
    s32 pieceFrames;
    s32 first;
    s32 frames;
    s32 bone;
    s32 number;
    s32 frame;
    s32 value;

    pieceFrames = le16(file->bytes + 12);
    if (pieceFrames < 1) {
        conv_stop("file %d of the DS cartridge has pieces of no frames", file->number);
    }
    at = le32(file->bytes + 24);
    clip->poses = dkr_pack_alloc(clip->frames * clip->bones * sizeof(FilmPose));
    sums = dsmodel_room(clip->bones * POSE_NUMBERS, sizeof(s32));
    for (first = 0; first < clip->frames; first += pieceFrames) {
        frames = MIN(pieceFrames, clip->frames - first);
        packed = ds_part(file, at, 1, 4);
        size = le32(packed);
        ds_part(file, at + 4, size, 1);
        bytes = ds_unpack_twice(file, at + 4, size, &room);
        if (room < (u32) (frames * clip->bones * POSE_NUMBERS) * 4) {
            conv_stop("file %d of the DS cartridge has a piece that is too short", file->number);
        }
        n = 0;
        for (bone = 0; bone < clip->bones; bone++) {
            for (number = 0; number < POSE_NUMBERS; number++) {
                for (frame = 0; frame < frames; frame++, n++) {
                    word = bytes + n * 4;
                    value = n & 1 ? le32s(word) : (s32) be32(word);
                    if (frame == 0) {
                        sums[bone * POSE_NUMBERS + number] = value;
                    } else {
                        sums[bone * POSE_NUMBERS + number] += value;
                    }
                    to = (f32 *) &clip->poses[(first + frame) * clip->bones + bone];
                    to[number] = sums[bone * POSE_NUMBERS + number] / FX_ONE;
                }
            }
        }
        free(bytes);
        at += ((size >> 2) + 1) * 4;
    }
    free(sums);
}

static void ClipMake(FilmClip *clip, s32 number) {
    DsFile file;
    const u8 *from;
    s32 joints;
    s32 i;

    file = ClipRead(number);
    clip->frames = le16(file.bytes + 4);
    clip->bones = le16(file.bytes + 6);
    clip->camera = le16(file.bytes + 10);
    clip->partCount = ClipParts(&file);
    if (ClipProps(&file) != 1 || clip->partCount > FILM_PARTS || clip->camera >= clip->bones || clip->frames < 2 || le16(file.bytes + 2) != 2 * FILM_RATE) {
        conv_stop("file %d of the DS cartridge is no clip as the film's are", number);
    }
    clip->parents = dkr_pack_alloc(clip->bones * sizeof(s16));
    from = ds_part(&file, le32(file.bytes + 28), clip->bones, 2);
    for (i = 0; i < clip->bones; i++) {
        clip->parents[i] = (s16) le16(from + i * 2);
        if (clip->parents[i] >= i || clip->parents[i] < NONE) {
            conv_stop("file %d of the DS cartridge has bone %d before its parent", number, i);
        }
    }
    PosesMake(clip, &file);
    clip->parts = dkr_pack_alloc(clip->partCount * sizeof(FilmPart));
    from = ds_part(&file, le32(file.bytes + 16), clip->partCount, CLIP_PART);
    for (i = 0; i < clip->partCount; i++) {
        clip->parts[i].model = ModelMake(le32s(from + i * CLIP_PART), &joints);
        clip->parts[i].bone = le16(from + i * CLIP_PART + 6);
        if (joints == 0 || clip->parts[i].bone + joints > clip->bones) {
            conv_stop("file %d of the DS cartridge has a model with other bones", number);
        }
    }
    from = ds_part(&file, le32(file.bytes + 20), 1, CLIP_PROP);
    for (i = 0; i < 12; i++) {              /* rows of three, the last is where it stands */
        if (le32s(from + 4 + i * 4) != (i < 9 && i % 4 == 0 ? (s32) FX_ONE : 0)) {
            conv_stop("file %d of the DS cartridge has a scene that is turned", number);
        }
    }
    clip->scene = ModelMake(le32s(from), &joints);
    if (joints != 0) {
        conv_stop("file %d of the DS cartridge has a scene with bones", number);
    }
}

/* a line that is said, all in capitals: they are but for the French letters with marks above them */
static char *LineRead(s32 file, s32 number) {
    char *line;
    s32 i;

    line = ds_text(file, number);
    for (i = 0; line[i] != 0; i++) {
        if (line[i] >= 'a' && line[i] <= 'z') {
            line[i] += 'A' - 'a';
        }
    }
    return line;
}

void conv_dsfilm(void) {
    static const s16 sTexts[FILM_LANGUAGES] = { TEXTS_ENGLISH, TEXTS_GERMAN, TEXTS_FRENCH, TEXTS_ENGLISH };
    /* cutsceneStoryClipStarts: the line each clip begins with */
    static const u8 sStarts[FILM_CLIPS] = { 0, 2, 3, 4, 5, 6, 8, 9 };
    const u8 *clips;
    const u8 *lines;
    const u8 *waits;
    const u8 *from;
    DsFile file;
    Film *film;
    s32 wait;
    s32 i;
    s32 j;

    if (!ds_present()) {
        return;
    }
    clips = ds_overlay(FILM_OVERLAY, TABLE_CLIPS, FILM_CLIPS * 4);
    lines = ds_overlay(FILM_OVERLAY, TABLE_LINES, FILM_LINES * 2);
    waits = ds_overlay(FILM_OVERLAY, TABLE_WAITS, FILM_LINES * 4);
    for (i = 0; i < FILM_CLIPS; i++) {
        file = ClipRead(le32s(clips + i * 4));
        from = ds_part(&file, le32(file.bytes + 16), ClipParts(&file), CLIP_PART);
        for (j = 0; j < ClipParts(&file); j++) {
            SourceRead(le32s(from + j * CLIP_PART));
        }
        from = ds_part(&file, le32(file.bytes + 20), ClipProps(&file), CLIP_PROP);
        for (j = 0; j < ClipProps(&file); j++) {
            SourceRead(le32s(from + j * CLIP_PROP));
        }
    }
    dkr_pack_begin(PACK_ID(PACK_FILM, 0));
    film = dkr_pack_alloc(sizeof(Film));
    film->tune = (u8) (conv_tune_count() + dstrack_count());    /* dstunes.c makes it after the tracks' */
    for (i = 0; i < FILM_CLIPS; i++) {
        ClipMake(&film->clips[i], le32s(clips + i * 4));
        film->clips[i].line = sStarts[i];
    }
    for (i = 0; i < FILM_LINES; i++) {
        wait = le32s(waits + i * 4);
        film->waits[i] = wait < 0 ? NONE : wait * TICKS_A_WAIT;
        for (j = 0; j < FILM_LANGUAGES; j++) {
            film->lines[j][i] = LineRead(sTexts[j], le16(lines + i * 2));
        }
    }
    dkr_pack_end(film);
    for (i = 0; i < sSourceCount; i++) {
        free(sSources[i].pictures);
        free(sSources[i].blinks);
    }
}
