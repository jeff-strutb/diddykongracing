/* animPlayer.cpp: runs a model's animations. An AnimState counts frames in one of four modes; the AnimPlayer holds up to
   three animations in a ring. A new one is put last and fades in; when the fade is through, the first is dropped. */
#include "ds.h"
#include "nitro.h"
#include "anim.h"

extern "C" {

void bonePlayerGetMatrices(AnimTrack *track, Mtx43 *bones, s32 flags);
void mtx43Lerp(Mtx43 *a, Mtx43 *b, Mtx43 *out, fx32 t);
void *assetGet(s32 number);
void *stackAlloc(s32 size);
void stackFree(void *p);
void *heapAlloc(u32 size, u32 align);
void heapFree(void *p);

void animStateSetMode(AnimState *self, s32 mode);
void animStateSetSpeed(AnimState *self, fx32 speed);
fx32 animStateWrap(AnimState *self, fx32 pos, u32 ends);
void animPlayerSetData(AnimPlayer *self, void *each, void *arg);
void animPlayerDrop(AnimPlayer *self, s32 count);
void animTrackInit(AnimTrack *self, AnimFile *file);
void animTrackSetData(AnimTrack *self, void *each, void *arg);
void animBonesBlend(Mtx43 *a, Mtx43 *b, Mtx43 *out, u32 count, fx32 t);

/* a place in the ring of three */
static inline s32 animRing(s32 i) {
    if (i < 0)
        i += 3;
    if (i >= 3)
        i -= 3;
    return i;
}

/* @implements main:02003EC4 ds animStateInit */
void animStateInit(AnimState *self, s32 frames) {
    self->flags = 0;
    self->pos = 0;
    self->speed = 0;
    self->loops = 0;
    self->mode = ANIM_HOLD;
    self->frames = frames;
}

#pragma thumb off

/* @implements main:02003ED8 ds animStateGetPos */
fx32 animStateGetPos(AnimState *self) {
    return self->pos;
}

/* @implements main:02003EE0 ds animStateSetPos */
void animStateSetPos(AnimState *self, fx32 pos) {
    self->pos = pos;
}

/* @implements main:02003EE8 ds animStateGetFrames */
s32 animStateGetFrames(AnimState *self) {
    return self->frames;
}

/* @implements main:02003EF0 ds animStateUpdate */
void animStateUpdate(AnimState *self, s32 mode, fx32 speed) {
    animStateSetMode(self, mode);
    animStateSetSpeed(self, speed);
    self->pos = animStateWrap(self, self->pos + self->speed, 1);
}

/* @implements main:02003F2C ds animStateSetMode */
void animStateSetMode(AnimState *self, s32 mode) {
    if (mode != self->mode) {
        self->mode = mode;
        self->flags &= ~3;
    }
}

/* The two that follow are assembler: they keep to r0 to r5 and leave lr alone. The same in C stands below them. */
#ifndef DS_NO_ASM

/* @implements main:02003F4C ds animStateSetSpeed
   an animation played once that is turned round has not ended any more */
asm void animStateSetSpeed(AnimState *self, fx32 speed) {
    ldrh r2, [r0, #2]
    ldrh r3, [r0]
    tst r2, #1
    rsbne r1, r1, #0
    cmp r3, #2
    ldreq r3, [r0, #12]
    str r1, [r0, #12]
    bxne lr
    eors r3, r3, r1
    bicmi r2, r2, #2
    strh r2, [r0, #2]
    bx lr
}

/* @implements main:02003F7C ds animStateWrap
   the place after an end was passed, by the mode; `ends` is added to the count of ends in the upper half when one was */
asm fx32 animStateWrap(AnimState *self, fx32 pos, u32 ends) {
    stmdb sp!, {r4, r5}
    ldrh r3, [r0, #6]
    ldrh r4, [r0]
    mov r3, r3, lsl #12
    ldrh r5, [r0, #2]
    cmp r4, #3
    beq loop
    cmp r4, #2
    beq once
    cmp r4, #4
    beq bounce
    mov r1, #0
    b out
once:
    cmp r1, r3
    subge r1, r3, #4096
    orrge r2, r2, r2, lsl #16
    cmp r1, #0
    movlt r1, #0
    orrlt r2, r2, r2, lsl #16
    movs r3, r2, lsr #16
    beq out
    tst r5, #2
    moveq r2, #0
    orreq r5, r5, #2
    b store
bounce:
    cmp r1, r3
    subge r4, r3, #4096
    rsbge r1, r1, r4, lsl #1
    orrge r2, r2, r2, lsl #16
    cmp r1, #0
    rsblt r1, r1, #0
    orrlt r2, r2, r2, lsl #16
    movs r3, r2, lsr #16
    eorne r5, r5, #1
    b store
loop:
    cmp r1, r3
    subge r1, r1, r3
    orrge r2, r2, r2, lsl #16
    cmp r1, #0
    addlt r1, r1, r3
    orrlt r2, r2, r2, lsl #16
store:
    strh r5, [r0, #2]
    movs r3, r2, lsr #16
    ldrneh r3, [r0, #4]
    addne r3, r3, #1
    strneh r3, [r0, #4]
out:
    mov r0, r1
    ldmia sp!, {r4, r5}
    bx lr
}

#else

void animStateSetSpeed(AnimState *self, fx32 speed) {
    s32 flags = self->flags;
    s32 mode = self->mode;
    fx32 old;
    if (flags & 1)
        speed = -speed;
    if (mode == ANIM_ONCE)
        old = self->speed;
    self->speed = speed;
    if (mode != ANIM_ONCE)
        return;
    if ((old ^ speed) < 0)
        flags &= ~2;
    self->flags = flags;
}

fx32 animStateWrap(AnimState *self, fx32 pos, u32 ends) {
    s32 end = self->frames << 12;
    u32 flags = self->flags;
    switch (self->mode) {
    case ANIM_ONCE:
        if (pos >= end) {
            pos = end - FX_ONE;
            ends |= ends << 16;
        }
        if (pos < 0) {
            pos = 0;
            ends |= ends << 16;
        }
        if ((ends >> 16) == 0)
            return pos;
        if (!(flags & 2)) {
            flags |= 2;
            ends = 0;
        }
        break;
    case ANIM_BOUNCE:
        if (pos >= end) {
            pos = (end - FX_ONE) * 2 - pos;
            ends |= ends << 16;
        }
        if (pos < 0) {
            pos = -pos;
            ends |= ends << 16;
        }
        if (ends >> 16)
            flags ^= 1;
        break;
    case ANIM_LOOP:
        if (pos >= end) {
            pos -= end;
            ends |= ends << 16;
        }
        if (pos < 0) {
            pos += end;
            ends |= ends << 16;
        }
        break;
    default:
        return 0;
    }
    self->flags = flags;
    if (ends >> 16)
        self->loops++;
    return pos;
}

#endif

#pragma thumb on

/* @implements main:02004040 ds animPlayerInit */
void animPlayerInit(AnimPlayer *self) {
    self->count = 0;
    self->first = 0;
    self->bones = 0;
    animPlayerSetData(self, NULL, NULL);
}

/* @implements main:02004060 ds animPlayerSetData */
void animPlayerSetData(AnimPlayer *self, void *each, void *arg) {
    self->eachBone = each;
    self->eachArg = arg;
    for (s32 i = 0; i < self->count; i++)
        animTrackSetData(&self->slot[animRing(self->first + i)].track, each, arg);
}

/* @implements main:020040A8 ds animPlayerApplyMask */
void animPlayerApplyMask(AnimPlayer *self) {
    for (s32 i = 0; i < self->count; i++)
        self->slot[animRing(self->first + i)].track.bones = self->mask;
}

/* @implements main:020040E4 ds animPlayerAddBone */
void animPlayerAddBone(AnimPlayer *self, s32 bone) {
    self->mask |= 1 << bone;
    animPlayerApplyMask(self);
}

/* @implements main:02004100 ds animPlayerAddAllBones */
void animPlayerAddAllBones(AnimPlayer *self) {
    self->mask = -1;
    animPlayerApplyMask(self);
}

/* @implements main:02004114 ds animPlayerGetLast */
AnimTrack *animPlayerGetLast(AnimPlayer *self) {
    return &self->slot[animRing(self->first + self->count - 1)].track;
}

/* @implements main:02004134 ds animPlayerDropFirst */
void animPlayerDropFirst(AnimPlayer *self) {
    if (self->count > 0) {
        self->first = animRing(self->first + 1);
        self->count--;
    }
}

/* @implements main:02004160 ds animPlayerStart
   puts an animation last; it fades in over `fade` frames after `delay`, and with a fade of 0 it stands alone */
void animPlayerStart(AnimPlayer *self, AnimFile *file, s32 fade, s32 delay, s32 mode, fx32 speed) {
    AnimSlot *slot;
    if (fade > 0)
        FX_DivAsync(FX_ONE, fade);
    if (self->bones == 0)
        self->bones = file->bones;
    if (self->count == 3)
        animPlayerDropFirst(self);
    if (fade == 0)
        animPlayerDrop(self, self->count);
    slot = &self->slot[animRing(self->first + self->count)];
    animTrackInit(&slot->track, file);
    slot->mode = mode;
    slot->speed = speed;
    animTrackSetData(&slot->track, self->eachBone, self->eachArg);
    slot->track.bones = self->mask;
    slot->delay = 0;
    if (self->count)
        slot->delay = delay;
    if (fade > 0) {
        slot->fade = 0;
        slot->fadeStep = FX_GetDivResult();
    }
    self->count++;
}

/* @implements main:0200421C ds animPlayerStartFile
   the same with the number of the animation's file */
void animPlayerStartFile(AnimPlayer *self, s32 file, s32 fade, s32 delay, s32 mode, fx32 speed) {
    animPlayerStart(self, (AnimFile *) assetGet(file), fade, delay, mode, speed);
}

/* @implements main:02004244 ds animPlayerGetBones
   the matrices of all bones as they stand now */
void animPlayerGetBones(AnimPlayer *self, Mtx43 *out, s32 flags) {
    Mtx43 *work = (Mtx43 *) stackAlloc(58 * sizeof(Mtx43));
    AnimSlot *first = &self->slot[animRing(self->first)];
    if (self->count == 1) {
        bonePlayerGetMatrices(&first->track, out, flags);
    } else {
        Mtx43 *a;
        Mtx43 *b;
        AnimSlot *next;
        if (self->bones <= 29) {
            a = work;
            b = work + 29;
        } else {
            a = (Mtx43 *) heapAlloc(self->bones * 2 * sizeof(Mtx43), 6);
            b = a + self->bones;
        }
        bonePlayerGetMatrices(&first->track, a, flags);
        next = &self->slot[animRing(self->first + 1)];
        bonePlayerGetMatrices(&next->track, b, flags);
        animBonesBlend(a, b, out, self->bones, next->fade >> 12);
        if (a != work)
            heapFree(a);
    }
    stackFree(work);
}

/* @implements main:02004318 ds animPlayerUpdate
   sets the mode and speed of the last animation and goes on by a frame */
void animPlayerUpdate(AnimPlayer *self, s32 mode, fx32 speed) {
    AnimSlot *last = &self->slot[animRing(self->first + (self->count - 1))];
    last->mode = mode;
    last->speed = speed;
    for (s32 i = 0; i < self->count; i++) {
        AnimSlot *slot = &self->slot[animRing(self->first + i)];
        if (slot->delay == 0)
            animStateUpdate(&slot->track.state, slot->mode, slot->speed);
    }
    if (self->count > 1) {
        AnimSlot *next = &self->slot[animRing(self->first + 1)];
        if (next->delay > 0) {
            next->delay--;
        } else {
            next->fade += next->fadeStep;
            if (next->fade >= 0x1000000) {
                next->fade = 0x1000000;
                animPlayerDropFirst(self);
            }
        }
    }
}

/* @implements main:020043D0 ds animPlayerUpdateSame */
void animPlayerUpdateSame(AnimPlayer *self) {
    AnimSlot *last = &self->slot[animRing(self->first + (self->count - 1))];
    animPlayerUpdate(self, last->mode, last->speed);
}

/* @implements main:020043F8 ds animPlayerGetLoops */
s32 animPlayerGetLoops(AnimPlayer *self) {
    return self->slot[animRing(self->first + self->count - 1)].track.state.loops;
}

/* @implements main:02004418 ds animPlayerClearLoops */
void animPlayerClearLoops(AnimPlayer *self) {
    self->slot[animRing(self->first + self->count - 1)].track.state.loops = 0;
}

/* @implements main:0200443C ds animPlayerDrop */
void animPlayerDrop(AnimPlayer *self, s32 count) {
    count += self->first;
    for (s32 i = self->first; i < count; i++) {
        self->first = animRing(self->first + 1);
        self->count--;
    }
}

/* @implements main:02004474 ds animSystemInit */
void animSystemInit(void) {
}

/* @implements main:02004478 ds animTrackInit */
void animTrackInit(AnimTrack *self, AnimFile *file) {
    self->file = file;
    animStateInit(&self->state, file->frames);
    animTrackSetData(self, NULL, NULL);
}

/* @implements main:02004490 ds animTrackSetData */
void animTrackSetData(AnimTrack *self, void *each, void *arg) {
    self->eachBone = each;
    self->eachArg = arg;
}

/* @implements main:02004498 ds animBonesBlend */
void animBonesBlend(Mtx43 *a, Mtx43 *b, Mtx43 *out, u32 count, fx32 t) {
    for (u32 left = count; left-- != 0;) {
        mtx43Lerp(a, b, out, t);
        out++;
        b++;
        a++;
    }
}

/* @implements main:020044C8 ds animFileGetBones */
void *animFileGetBones(AnimFile *self) {
    return (u8 *) self + self->bonesAt;
}

}
