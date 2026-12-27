/* dsmodel.c: reads the models of the Nintendo DS cartridge and how their bones move. */
#include "dsmodel.h"

#define FX_ONE 4096.0f
#define FX_TURN 1048576.0f              /* an angle's whole turn */
#define MODEL_HEAD 0x30
#define MODEL_PART 16
#define MODEL_FACE 26
#define NONE -1
#define GREY_LEAST 90                   /* a grey that light has done, and that light does again here */

/* a file of moves */
#define MOVES_HEAD 0x44
#define MOVES_WHOLE 0                   /* the frames as they are, */
#define MOVES_PACKED 1                  /* as numbers of a few bits, */
#define MOVES_LISTED 2                  /* or as numbers of the entries of three lists */
#define MOVES_NO_SCALE 0x8000
#define POSE_NUMBERS 9                  /* place, angle, scale: three each */

void *dsmodel_room(size_t count, size_t bytes) {
    void *room;

    room = calloc(count, bytes);
    if (room == NULL) {
        conv_stop("out of memory");
    }
    return room;
}

/* The coordinates of a face along one side of its picture: a picture that repeats is as good one length
 * on, so they are brought near to 0 */
static void CoordinatesOf(const u8 *from, s32 side, s32 repeat, const DsFile *file, s32 *at) {
    s32 least;
    s32 shift;
    s32 i;

    for (i = 0; i < 3; i++) {
        at[i] = Round((s16) le16(from + i * 4) * (side - 1) * COORDINATE_ONE / FX_ONE);
    }
    least = MIN(at[0], MIN(at[1], at[2]));
    repeat *= COORDINATE_ONE;
    shift = repeat == 0 ? 0 : (least >= 0 ? least / repeat : -((repeat - 1 - least) / repeat)) * repeat;
    for (i = 0; i < 3; i++) {
        at[i] -= shift;
        if (at[i] < -0x8000 || at[i] > 0x7FFF) {
            conv_stop("file %d of the DS cartridge has a face with too much of a texture", file->number);
        }
    }
}

ModelFace *dsmodel_faces(const ModelSource *source, s32 *count) {
    const DsFile *file;
    const u8 *part;
    const u8 *face;
    const u8 *vertex;
    const Picture *picture;
    ModelFace *faces;
    ModelFace *to;
    u32 partAt;
    u32 stride;
    u32 colour;
    s32 u[3];
    s32 v[3];
    s32 joints;
    s32 parts;
    s32 vertices;
    s32 pass;
    s32 i;
    s32 j;
    s32 k;

    file = &source->file;
    joints = MODEL_JOINTS(file);
    parts = MODEL_PARTS(file);
    partAt = le32(ds_part(file, 0x1C, 1, 4));
    stride = joints != 0 ? 8 : 6;
    faces = NULL;
    for (pass = 0; pass < 2; pass++) {      /* how many, then they */
        *count = 0;
        for (i = 0; i < parts; i++) {
            part = ds_part(file, partAt + i * MODEL_PART, 1, MODEL_PART);
            if (pass == 0) {
                *count += le16(part + 2);
                continue;
            }
            vertices = le16(part);
            face = ds_part(file, partAt + i * MODEL_PART + le32(part + 8), le16(part + 2), MODEL_FACE);
            for (j = 0; j < le16(part + 2); j++, face += MODEL_FACE) {
                to = &faces[(*count)++];
                to->texture = (s16) le16(face);
                if (to->texture >= source->pictureCount) {
                    conv_stop("file %d of the DS cartridge has a face with texture %d of %d", file->number, to->texture,
                              source->pictureCount);
                }
                picture = to->texture < 0 ? NULL : &source->pictures[to->texture];
                memset(u, 0, sizeof(u));
                memset(v, 0, sizeof(v));
                if (picture != NULL) {
                    CoordinatesOf(face + 14, picture->width, picture->repeatS, file, u);
                    CoordinatesOf(face + 16, picture->height, picture->repeatT, file, v);
                }
                to->clear = (le16(part + 14) & PART_CLEAR) || (picture != NULL && picture->clear);
                to->part = i;
                to->partFlags = le16(part + 14);
                to->batch = NONE;
                for (k = 0; k < 3; k++) {
                    if (le16(face + 2 + k * 2) >= vertices) {
                        conv_stop("file %d of the DS cartridge has a face with vertex %d of %d", file->number,
                                  le16(face + 2 + k * 2), vertices);
                    }
                    vertex = ds_part(file, partAt + i * MODEL_PART + le32(part + 4) + le16(face + 2 + k * 2) * stride, 1, stride);
                    colour = le16(face + 8 + k * 2);
                    to->corners[k].vertex.x = (s16) le16(vertex);
                    to->corners[k].vertex.y = (s16) le16(vertex + 2);
                    to->corners[k].vertex.z = (s16) le16(vertex + 4);
                    to->corners[k].vertex.r = dkr_c5(colour);
                    to->corners[k].vertex.g = dkr_c5(colour >> 5);
                    to->corners[k].vertex.b = dkr_c5(colour >> 10);
                    to->corners[k].vertex.a = 255;
                    to->corners[k].u = u[k];
                    to->corners[k].v = v[k];
                    if (joints != 0) {
                        if (le16(vertex + 6) >= joints) {
                            conv_stop("file %d of the DS cartridge has a vertex of bone %d of %d", file->number,
                                      le16(vertex + 6), joints);
                        }
                        to->corners[k].bone = le16(vertex + 6);
                    }
                }
            }
        }
        if (pass == 0) {
            faces = dsmodel_room(*count + 1, sizeof(ModelFace));
        }
    }
    return faces;
}


void dsmodel_read(s32 number, s32 cut, ModelSource *source) {
    const u8 *flip;
    u32 set;
    u32 flipAt;
    s32 i;

    memset(source, 0, sizeof(*source));
    source->file = ds_file(number, DS_ANY_TYPE);
    if (le32(ds_part(&source->file, 0, 1, 4)) == source->file.size - 4) {   /* some have the size before them, and another type */
        source->file.bytes += 4;
        source->file.size -= 4;
    }
    ds_part(&source->file, 0, 1, MODEL_HEAD);
    set = le32(source->file.bytes + 0x20);
    source->pictures = dsshape_pictures_cut(&source->file, set, cut, &source->pictureCount);
    source->blinkTexture = NONE;
    if (le16(source->file.bytes + 8) != source->pictureCount) {
        conv_stop("file %d of the DS cartridge has %d textures", number, source->pictureCount);
    }
    for (i = 0; i < source->pictureCount; i++) {
        if (dsshape_picture_name(&source->file, set, i) != le32(ds_part(&source->file, le32(source->file.bytes + 0x24) + i * 4, 1, 4))) {
            conv_stop("file %d of the DS cartridge has its textures in another order", number);
        }
    }
    if (le16(source->file.bytes + 0xC) != 0) {
        flipAt = le32(source->file.bytes + 0x2C);
        flip = ds_part(&source->file, flipAt, 1, 8);
        for (i = 0; i < source->pictureCount && dsshape_picture_name(&source->file, set, i) != le32(flip); i++) {
        }
        source->blinks = dsshape_pictures(&source->file, flipAt + le32(flip + 4), &source->blinkCount);
        if (i == source->pictureCount || source->blinkCount == 0) {
            conv_stop("file %d of the DS cartridge has eyes of %d pictures", number, source->blinkCount);
        }
        source->blinkTexture = i;
        source->pictures[i] = source->blinks[0];
        for (i = 0; i < source->blinkCount; i++) {
            if (source->blinks[i].number < 0) {
                conv_stop("file %d of the DS cartridge has an eye without a picture", number);
            }
        }
    }
    for (i = 0; i < source->pictureCount; i++) {
        if (source->pictures[i].number < 0) {
            conv_stop("file %d of the DS cartridge has an empty texture", number);
        }
    }
}

/* ---- how bones move ------------------------------------------------------------------------ */

/* a number of a few bits; the first bit is the lowest of its byte */
static u32 Bits(const u8 *data, u32 bit, u32 width) {
    u32 value;
    u32 i;

    value = 0;
    for (i = 0; i < width; i++, bit++) {
        value |= (u32) (data[bit >> 3] >> (bit & 7) & 1) << i;
    }
    return value;
}

static void BitsOfThree(const u8 *data, u32 bit, u32 width, s32 *to) {
    s32 i;

    for (i = 0; i < 3; i++) {
        to[i] = (s32) (Bits(data, bit + (u32) i * width, width) << (32 - width)) >> (32 - width);
    }
}

DsFile dsmodel_moves(s32 number, s32 *frames, s32 *bones) {
    DsFile file;

    file = ds_file(number, TYPE_MOVES);
    ds_part(&file, 0, 1, MOVES_HEAD);
    *bones = (s32) le32(file.bytes + 0xC);
    *frames = (s32) le32(file.bytes + 0x1C);
    if ((le16(file.bytes) & 7) > MOVES_LISTED || *bones < 1 || *bones > 256 || *frames < 1 || *frames > 0x1000) {
        conv_stop("file %d of the DS cartridge has %d frames of %d bones", number, *frames, *bones);
    }
    ds_part(&file, le32(file.bytes + 0x10), *bones, 2);
    return file;
}

/* an entry of one of the lists: its number comes first, in the frame */
static u32 Listed(const DsFile *file, const u8 *data, u32 *bit, u32 numberBits, u32 table, u32 width, s32 *to) {
    u32 number;

    number = Bits(data, *bit, numberBits);
    *bit += numberBits;
    if (width == 0) {
        memset(to, 0, 3 * sizeof(s32));
        return number;
    }
    ds_part(file, (u32) (data - file->bytes) + table + number * 3 * width / 8, 1, 1);
    BitsOfThree(data + table, number * 3 * width, width, to);
    return number;
}

static void FrameRead(const DsFile *file, s32 frame, s32 (*pose)[POSE_NUMBERS]) {
    const u8 *head;
    const u8 *data;
    const u8 *from;
    u32 bit;
    s32 flags;
    s32 bones;
    s32 bone;
    s32 i;

    head = file->bytes;
    flags = le16(head);
    bones = (s32) le32(head + 0xC);
    data = head + le32(head + 0x24);
    bit = (u32) (le16(head + 0x28) * frame);
    for (bone = 0; bone < bones; bone++) {
        if ((flags & 7) == MOVES_LISTED) {
            Listed(file, data, &bit, le16(head + 0x2C), le32(head + 0x38), le16(head + 0x2A), pose[bone]);
            Listed(file, data, &bit, le16(head + 0x30), le32(head + 0x3C), le16(head + 0x2E), pose[bone] + 3);
            if ((flags & MOVES_NO_SCALE)
                || Listed(file, data, &bit, le16(head + 0x34), le32(head + 0x40), le16(head + 0x32), pose[bone] + 6) == 0) {
                pose[bone][6] = pose[bone][7] = pose[bone][8] = (s32) FX_ONE;
            }
        } else if ((flags & 7) == MOVES_PACKED) {
            for (i = 0; i < 3; i++) {
                BitsOfThree(data, bit, le16(head + 0x2A + i * 2), pose[bone] + i * 3);
                bit += 3 * le16(head + 0x2A + i * 2);
            }
        } else {
            from = ds_part(file, le32(head + 0x24) + le32(head + 0x20) * frame + 4 + bone * POSE_NUMBERS * 4, POSE_NUMBERS, 4);
            for (i = 0; i < POSE_NUMBERS; i++) {
                pose[bone][i] = (s32) le32(from + i * 4);
            }
        }
    }
}

static void MatrixOf(const f32 *pose, BoneMatrix m) {
    f32 s[3];
    f32 c[3];
    s32 i;
    s32 j;

    for (i = 0; i < 3; i++) {
        s[i] = sinf(pose[3 + i] * 2.0f * 3.14159265f / FX_TURN);
        c[i] = cosf(pose[3 + i] * 2.0f * 3.14159265f / FX_TURN);
    }
    m[0][0] = c[1] * c[2];
    m[0][1] = c[1] * s[2];
    m[0][2] = -s[1];
    m[1][0] = s[0] * s[1] * c[2] - c[0] * s[2];
    m[1][1] = s[0] * s[1] * s[2] + c[0] * c[2];
    m[1][2] = s[0] * c[1];
    m[2][0] = c[0] * s[1] * c[2] + s[0] * s[2];
    m[2][1] = c[0] * s[1] * s[2] - s[0] * c[2];
    m[2][2] = c[0] * c[1];
    for (i = 0; i < 3; i++) {
        for (j = 0; j < 3; j++) {
            m[i][j] *= pose[6 + i] / FX_ONE;
        }
        m[3][i] = pose[i];
    }
}

void dsmodel_pose(const DsFile *file, f32 frame, BoneMatrix *bones) {
    static s32 now[256][POSE_NUMBERS];
    static s32 then[256][POSE_NUMBERS];
    const u8 *parents;
    BoneMatrix own;
    f32 pose[POSE_NUMBERS];
    f32 part;
    s32 count;
    s32 frames;
    s32 parent;
    s32 way;
    s32 bone;
    s32 i;
    s32 j;

    count = (s32) le32(file->bytes + 0xC);
    frames = (s32) le32(file->bytes + 0x1C);
    parents = ds_part(file, le32(file->bytes + 0x10), count, 2);
    frame = frame < 0.0f ? 0.0f : frame > (f32) (frames - 1) ? (f32) (frames - 1) : frame;
    FrameRead(file, (s32) frame, now);
    FrameRead(file, MIN((s32) frame + 1, frames - 1), then);
    part = frame - (f32) (s32) frame;
    for (bone = 0; bone < count; bone++) {
        for (i = 0; i < POSE_NUMBERS; i++) {
            way = then[bone][i] - now[bone][i];
            if (i >= 3 && i < 6) {          /* the shorter way round */
                way = (s32) ((u32) way << 12) >> 12;
            }
            pose[i] = (f32) now[bone][i] + (f32) way * part;
        }
        MatrixOf(pose, own);
        parent = (s16) le16(parents + bone * 2);
        if (parent >= bone || parent < NONE) {
            conv_stop("file %d of the DS cartridge has bone %d before its parent", file->number, bone);
        }
        if (parent == NONE) {
            memcpy(bones[bone], own, sizeof(own));
            continue;
        }
        for (i = 0; i < 4; i++) {
            for (j = 0; j < 3; j++) {
                bones[bone][i][j] = own[i][0] * bones[parent][0][j] + own[i][1] * bones[parent][1][j]
                                    + own[i][2] * bones[parent][2][j] + (i == 3 ? bones[parent][3][j] : 0.0f);
            }
        }
    }
}

s32 dsmodel_hangs(const DsFile *file, s32 bone, s32 on) {
    const u8 *parents;

    parents = file->bytes + le32(file->bytes + 0x10);
    while (bone > on) {
        bone = (s16) le16(parents + bone * 2);
    }
    return bone == on;
}

/* The colours of that cartridge's vertices have some of its light in them. What is a grey is that alone and
 * gets its light here; what has a colour, or is black, was meant so */
void dsmodel_colour(const Vertex *vertex, u8 *colour) {
    s32 value[3];
    s32 most;
    s32 least;
    s32 i;

    value[0] = vertex->r;
    value[1] = vertex->g;
    value[2] = vertex->b;
    most = MAX(value[0], MAX(value[1], value[2]));
    least = MIN(value[0], MIN(value[1], value[2]));
    for (i = 0; i < 3; i++) {
        if (least >= GREY_LEAST && most - least <= 16) {
            value[i] = 255;
        }
        colour[i] = value[i];
    }
    colour[3] = 255;
}
