/* textureanimator.c: the object that moves the texture of one batch of the level, for waterfalls
 * and conveyor belts.
 */
#include "kinds.h"
#include "level.h"

#define TRIANGLE_NO_TEXTURE 0x80

/* @implements 0x800376E0 us animatorInit
   WHAT IT DOES: finds the batch to move and moves it a first time
   HOW: the level's block the object stands in; the batch's number is kept inside the block's
        A number below 0 stands for a texture of the level, -1 for the first: with the shape of
        the DS cartridge the batches have other numbers (convert/dslevels.c). None of this one's is
   WAITS: no
   entry: the object, its entry, not 0 when it was made before; exit: the animator's data
   bug: the first move is by 0x20000 frames, as if the time were 16.16 fixed */
void animatorInit(Object *obj, AnimatorEntry *entry, s32 again) {
    Animator *animator;
    LevelModel *model;

    animator = obj->data.any;
    model = trackGetLevelModel();
    animator->batch = entry->batch;
    animator->speedU = entry->speedU;
    animator->speedV = entry->speedV;
    animator->block = blockAt(obj->trans.x, obj->trans.y, obj->trans.z);
    if (again == 0) {
        animator->restU = 0;
        animator->restV = 0;
    }
    if (animator->block != -1) {
        if (animator->batch >= model->blocks[animator->block].batchCount) {
            animator->batch = model->blocks[animator->block].batchCount - 1;
        }
    }
    animatorLoop(obj, 0x20000);
}

/* textureAnimatorMove: moves the texture on the triangles of one batch
   Entry: the level, its block, the batch, how far; exit: the triangles' u and v */
static void textureAnimatorMove(LevelModel *model, LevelBlock *block, TriangleBatch *batch, s32 moveU, s32 moveV) {
    s32 width;
    s32 height;
    s32 i;
    Triangle *triangle;
    Texture *texture;

    if (batch->textureIndex == BATCH_NO_TEXTURE) {
        return;
    }
    texture = model->textures[batch->textureIndex].texture;
    width = texture->width << 7;
    height = texture->width << 7;
    for (i = batch->triangleStart; i < batch[1].triangleStart; i++) {
        triangle = &block->triangles[i];
        if (!(triangle->vi.s.flags & TRIANGLE_NO_TEXTURE)) {
            if (triangle->v0 > height * 2) {
                triangle->v0 -= height;
                triangle->v1 -= height;
                triangle->v2 -= height;
            }
            if (triangle->v0 < 0) {
                triangle->v0 += height;
                triangle->v1 += height;
                triangle->v2 += height;
            }
            if (triangle->u0 > width * 2) {
                triangle->u0 -= width;
                triangle->u1 -= width;
                triangle->u2 -= width;
            }
            if (triangle->u0 < 0) {
                triangle->u0 += width;
                triangle->u1 += width;
                triangle->u2 += width;
            }
            triangle->v0 += moveV;
            triangle->v1 += moveV;
            triangle->v2 += moveV;
            triangle->u0 += moveU;
            triangle->u1 += moveU;
            triangle->u2 += moveU;
        }
    }
}

/* @implements 0x800377E4 us animatorLoop
   WHAT IT DOES: moves the texture coordinates of the batch's triangles
   HOW: by whole texels' 32nds, what is left over kept; coordinates past twice the texture's size
   are brought back
   WAITS: no
   entry: the object, frames; exit: the triangles' u and v
   bug: the texture's width stands for its height too */
void animatorLoop(Object *obj, s32 updateRate) {
    Animator *animator;
    LevelModel *model;
    LevelBlock *block;
    s32 moveU;
    s32 moveV;
    s32 i;
    s32 j;

    animator = obj->data.any;
    moveU = animator->speedU;
    moveV = animator->speedV;
    moveU *= updateRate;
    moveV *= updateRate;
    moveU <<= 4;
    moveV <<= 4;
    animator->restU += moveU;
    animator->restV += moveV;
    moveU = animator->restU >> 4;
    animator->restU &= 0xF;
    moveV = animator->restV >> 4;
    animator->restV &= 0xF;
    if (animator->block != -1 || animator->batch < 0) {
        model = trackGetLevelModel();
        if (animator->batch < 0) {      /* every batch with that texture */
            for (i = 0; i < model->blockCount; i++) {
                block = &model->blocks[i];
                for (j = 0; j < block->batchCount; j++) {
                    if (block->batches[j].textureIndex == -1 - animator->batch) {
                        textureAnimatorMove(model, block, &block->batches[j], moveU, moveV);
                    }
                }
            }
        } else {
            block = &model->blocks[animator->block];
            textureAnimatorMove(model, block, &block->batches[animator->batch], moveU, moveV);
        }
    }
}
