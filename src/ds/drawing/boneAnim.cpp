/* boneAnim.cpp: from an animation file to the matrices of a model's bones. A frame is place, turn and size of every bone.
   A file keeps its frames in one of three ways: whole (0), as one run of bits with fixed widths (1), or as tables of
   places, turns and sizes with the numbers of the entries packed in bits (2). */
#include "ds.h"

extern "C" {
#include "nitro.h"

typedef struct { Vec pos, turn, scale; } BonePose;              /* 24 */
typedef struct { s32 number; BonePose bone[1]; } BoneFrame;

#define BONEFILE_NO_SCALE 0x8000
typedef struct {
    u16 flags;                                  /* 00: the low three bits: how the frames are packed */
    u8 pad02[0xA];
    s32 boneCount;                              /* 0C */
    s32 parents;                                /* 10: where the numbers of the bones above lie, from the start */
    u8 pad14[0xC];
    s32 frameSize;                              /* 20: in bytes, unpacked */
    s32 frames;                                 /* 24: where they lie */
    u16 frameBits;                              /* 28 */
    u16 posBits;                                /* 2A: of one number of a place; packing 1: the same */
    u16 posIndexBits;                           /* 2C: of the number of an entry; packing 1: bits of a turn's number */
    u16 turnBits;                               /* 2E: packing 1: bits of a size's number */
    u16 turnIndexBits;                          /* 30 */
    u16 scaleBits;                              /* 32 */
    u16 scaleIndexBits;                         /* 34 */
    u16 pad36;
    s32 posTable, turnTable, scaleTable;        /* 38: from the frames on */
} BoneFile;

/* called for a bone when its matrix is ready, to change it */
typedef void (*BoneCallback)(s32 bone, Mtx43 *matrix, void *arg);

typedef struct {
    u16 mode, flags;                            /* 00 */
    u16 loops, frameCount;                      /* 04 */
    fx32 frame;                                 /* 08 */
    fx32 speed;                                 /* 0C */
    BoneFile *file;                             /* 10 */
    BoneCallback callback;                      /* 14 */
    void *arg;                                  /* 18 */
    u32 callbackBones;                          /* 1C: a bit for each that has one */
} BonePlayer;

fx32 animStateWrap(BonePlayer *self, fx32 frame, s32 change);   /* the frame brought into the animation, as its mode has it */
s16 *animFileGetBones(BoneFile *file);                             /* the bones above, -1 none */
void *stackAlloc(u32 size);                                  /* from the scratch memory, and back */
void stackFree(void *p);
u32 wordBitsReadUnsigned(const u32 *data, u32 bit, s32 width);
void wordBitsReadVec(const u32 *data, u32 bit, s32 width, Vec *out);
fx32 angleLerp(fx32 a, fx32 b, fx32 t);
void vecLerp(const Vec *a, const Vec *b, Vec *out, fx32 t);
void mtx43FromParts(Mtx43 *m, const Vec *scale, const Vec *angle, const Vec *pos, s32 order);

#pragma thumb off

/* @implements itcm:01FF8000 ds boneFileGetFrame
   unpacks a frame into the buffer, or gives its place in the file when it lies there whole */
BoneFrame *boneFileGetFrame(BoneFile *self, s32 frame, BoneFrame *buffer) {
    BOOL noScale = self->flags & BONEFILE_NO_SCALE ? TRUE : FALSE;
    u32 i;

    switch (self->flags & 7) {
    case 2: {
        u32 bit = self->frameBits * frame;
        s32 frames = self->frames;
        u8 *data;
        BonePose *bone = buffer->bone;
        s32 posTable = self->posTable;
        s32 turnTable = self->turnTable;
        s32 scaleTable = self->scaleTable;

        data = (u8 *) self + frames;
        for (i = self->boneCount; i--; ) {
            u32 entry = wordBitsReadUnsigned((u32 *) data, bit, self->posIndexBits);
            bit += self->posIndexBits;
            entry = entry * 3 * self->posBits;
            wordBitsReadVec((u32 *) (data + posTable), entry, self->posBits, &bone->pos);
            entry = wordBitsReadUnsigned((u32 *) data, bit, self->turnIndexBits);
            bit += self->turnIndexBits;
            entry = entry * 3 * self->turnBits;
            wordBitsReadVec((u32 *) (data + turnTable), entry, self->turnBits, &bone->turn);
            if (noScale) {
                bone->scale.x = FX_ONE;
                bone->scale.y = FX_ONE;
                bone->scale.z = FX_ONE;
            } else {
                entry = wordBitsReadUnsigned((u32 *) data, bit, self->scaleIndexBits);
                bit += self->scaleIndexBits;
                if (entry == 0) {
                    bone->scale.x = FX_ONE;
                    bone->scale.y = FX_ONE;
                    bone->scale.z = FX_ONE;
                } else {
                    entry = entry * 3 * self->scaleBits;
                    wordBitsReadVec((u32 *) (data + scaleTable), entry, self->scaleBits, &bone->scale);
                }
            }
            bone++;
        }
        break;
    }
    case 1: {
        s32 frames = self->frames;
        u32 bit = self->frameBits * frame;

        for (i = 0; i < (u32) self->boneCount; i++) {
            wordBitsReadVec((u32 *) ((u8 *) self + frames), bit, self->posBits, &buffer->bone[i].pos);
            bit += self->posBits * 3;
            wordBitsReadVec((u32 *) ((u8 *) self + frames), bit, self->posIndexBits, &buffer->bone[i].turn);
            bit += self->posIndexBits * 3;
            wordBitsReadVec((u32 *) ((u8 *) self + frames), bit, self->turnBits, &buffer->bone[i].scale);
            bit += self->turnBits * 3;
        }
        break;
    }
    case 0:
        buffer = (BoneFrame *) ((u8 *) self + self->frames + self->frameSize * frame);
        break;
    }
    return buffer;
}

/* @implements itcm:01FF821C ds bonePlayerGetMatrices
   the matrices of all bones at the player's place in the animation, between two frames where it stands there. A bone comes
   after the one it hangs on. flags: 1 whole frames only, 2 no callback */
void bonePlayerGetMatrices(BonePlayer *self, Mtx43 *matrices, u32 flags) {
    s16 *parents;
    BoneFrame *buffer, *now;
    s32 i, next, frame;
    u32 callbackBones;
    s32 count;
    BonePose *nextPose, *pose;
    fx32 part;
    BoneCallback callback;

    callbackBones = self->callbackBones;
    callback = self->callback;

    if (flags & 2)
        callback = NULL;
    buffer = (BoneFrame *) stackAlloc(self->file->frameSize * 2);
    frame = self->frame >> 12;
    now = boneFileGetFrame(self->file, frame, buffer);
    next = animStateWrap(self, (frame << 12) + FX_ONE, 0) >> 12;
    part = self->frame & 0xFFF;
    if (part != 0 && next != frame && !(flags & 1)) {
        BoneFrame *then = boneFileGetFrame(self->file, next, (BoneFrame *) ((u8 *) buffer + self->file->frameSize));

        parents = animFileGetBones(self->file);
        pose = now->bone;
        nextPose = then->bone;
        count = self->file->boneCount;
        for (i = 0; i < count; i++) {
            Vec scale, turn, pos;
            vecLerp(&pose->scale, &nextPose->scale, &scale, part);
            vecLerp(&pose->pos, &nextPose->pos, &pos, part);
            turn.x = angleLerp(pose->turn.x, nextPose->turn.x, part);
            turn.y = angleLerp(pose->turn.y, nextPose->turn.y, part);
            turn.z = angleLerp(pose->turn.z, nextPose->turn.z, part);
            mtx43FromParts(&matrices[i], &scale, &turn, &pos, 0);
            if (*parents != -1)
                MTX_Concat43(&matrices[i], &matrices[*parents], &matrices[i]);
            if (callback && callbackBones & 1 << i)
                callback(i, &matrices[i], self->arg);
            parents++;
            pose++;
            nextPose++;
        }
    } else {
        parents = animFileGetBones(self->file);
        count = self->file->boneCount;
        pose = now->bone;
        for (i = 0; i < count; i++) {
            mtx43FromParts(&matrices[i], &pose->scale, &pose->turn, &pose->pos, 0);
            if (*parents != -1)
                MTX_Concat43(&matrices[i], &matrices[*parents], &matrices[i]);
            if (callback && callbackBones & 1 << i)
                callback(i, &matrices[i], self->arg);
            parents++;
            pose++;
        }
    }
    stackFree(buffer);
}

#pragma thumb on

}
