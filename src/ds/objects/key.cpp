/* key.cpp: the four keys that are hidden on courses, one for each world, and the coin that a course has instead. A key
   that was found in an earlier race is not there any more. What is taken is noted in the save at once. */
#include "ds.h"
#include "pickup.h"

typedef struct Key Key;
struct Key : CourseObject {
    virtual void draw(Camera *cam);             /* +34 */
    virtual void take(u16 player);              /* +38 */
    PickupPart part;                            /* 78 */
    Model model;                                /* CC */
};

#define KIND_KEY_1 0xA1
#define KIND_KEY_2 0xA2
#define KIND_KEY_3 0xA3
#define KIND_KEY_4 0xA4
#define KIND_COIN 0x14E

extern "C" {

extern u8 gameProgress[];                         /* the saved game */
extern u8 raceIsOver;
extern const void *vtKey[], *vtKeyPart[], *vtKeyPart2[];

void progressAddKey(void *save, u32 key);
BOOL progressHasKey(void *save, u32 key);

void keyStartAnim(Key *self);

/* @implements main:0202F8B0 ds keyStart */
void keyStart(Key *self) {
    fx32 height = 0;
    fx32 radius = 0x4CD;
    BOOL isCoin = FALSE;
    s32 file;
    pickupPartInit(&self->part);
    file = -1;
    switch (self->kind) {
    case KIND_KEY_1:
        file = 0x75B;
        self->part.animA = 0x74F;
        self->part.animB = 0x7A4;
        self->rot.x = 0xC0000;
        self->pos.y += FX_ONE;
        height = -0xB33;
        if (progressHasKey(gameProgress, 1))
            self->part.wasTaken = TRUE;
        break;
    case KIND_KEY_2:
        file = 0x75A;
        self->part.animA = 0x750;
        self->part.animB = 0x7A0;
        self->rot.x = 0xC0000;
        self->pos.y += FX_ONE;
        height = -0xB33;
        if (progressHasKey(gameProgress, 2))
            self->part.wasTaken = TRUE;
        break;
    case KIND_KEY_3:
        file = 0x75C;
        self->part.animA = 0x752;
        self->part.animB = 0x7A1;
        self->rot.x = 0xC0000;
        self->pos.y += FX_ONE;
        height = -0xB33;
        if (progressHasKey(gameProgress, 4))
            self->part.wasTaken = TRUE;
        break;
    case KIND_KEY_4:
        file = 0x75D;
        self->part.animA = 0x755;
        self->part.animB = 0x7A3;
        self->rot.x = 0xC0000;
        self->pos.y += FX_ONE;
        height = -0xB33;
        if (progressHasKey(gameProgress, 8))
            self->part.wasTaken = TRUE;
        break;
    case KIND_COIN:
        height = 0;
        isCoin = TRUE;
        self->part.hasShadow = FALSE;
        self->part.animA = -1;
        self->part.animB = -1;
        self->pos.y -= 0x333;
        file = 0x691;
        radius = 0xA66;
        break;
    }
    if (self->part.wasTaken) {
        self->part.isThere = FALSE;
        return;
    }
    modelLoad(&self->model, file);
    solidObjectSetBox(self, &self->pos, 0xB33, FX_ONE, 0xB33);
    keyStartAnim(self);
    objectSetBody(self, &self->part.collider, 14, radius);
    {
        Vec at;
        at.x = self->pos.x;
        at.y = self->pos.y;
        at.z = self->pos.z;
        at.y += height;
        colliderPlace(&self->part.collider, &at);
    }
    colliderSetKind(&self->part.collider, 4);
    if (isCoin)
        colliderSetKind(&self->part.collider, 6);
    self->part.collider.flags |= COLLIDER_ON;
    colliderListAdd(gColliders, &self->part.collider);
}

/* @implements main:0202FAD8 ds keyUpdate
   keys turn */
void keyUpdate(Key *self) {
    if (self->kind == KIND_KEY_1 || self->kind == KIND_KEY_2 || self->kind == KIND_KEY_3 || self->kind == KIND_KEY_4)
        self->rot.y += 0x2000;
}

/* @implements main:0202FAEC ds keyDestroy */
void *keyDestroy(Key *self) {
    *(const void **) self = vtKey;
    self->vtDrawable = vtKeyPart;
    self->part.vt = vtKeyPart2;
    if (!self->part.wasTaken)
        modelDestroy(&self->model);
    pickupPartDestroy(&self->part);
    solidObjectDestroy2(self);
    return self;
}

/* @implements main:0202FB2C ds keyDelete */
void *keyDelete(Key *self) {
    *(const void **) self = vtKey;
    self->vtDrawable = vtKeyPart;
    self->part.vt = vtKeyPart2;
    if (!self->part.wasTaken)
        modelDestroy(&self->model);
    pickupPartDestroy(&self->part);
    solidObjectDestroy2(self);
    objectFree(self);
    return self;
}

/* @implements main:0202FB74 ds keyDestroy2 */
void *keyDestroy2(Key *self) {
    *(const void **) self = vtKey;
    self->vtDrawable = vtKeyPart;
    self->part.vt = vtKeyPart2;
    if (!self->part.wasTaken)
        modelDestroy(&self->model);
    pickupPartDestroy(&self->part);
    solidObjectDestroy2(self);
    return self;
}

/* @implements main:0202FBB4 ds keyDraw
   the model, and its shadow on the ground, which stands in the same display list */
void keyDraw(Key *self, Camera *cam) {
    GroundHits8 hits;
    GXDLInfo l;
    Mtx43 m;
    GXDLInfo cached;
    MaterialState state;
    if (self->part.isThere) {
        drawListBegin(&l);
        placedGetMtx(self, &m);
        modelBegin(&self->model, &cam->pos, &m, &l);
        drawListEnd(&l);
        if (self->list == -1) {
            s32 size = self->model.listSize;
            if (self->part.hasShadow) {
                size += shadowListSize(8);
                textureGetState(self->part.material, &state);
                hits.max = 8;
            }
            keptListBegin(size, &self->list, &cached);
            modelFinish(&self->model, &cached);
            if (self->part.hasShadow)
                shadowDraw(gGround->ground, &hits, 0, &self->pos, 0x99A, &state, &cached, 0, 0);
            keptListEnd(self->list, &cached);
        }
        keptListDraw(self->list);
    }
}

/* @implements main:0202FC7C ds keyHit
   only the machine that steers the racer decides, and tells the others */
void keyHit(Key *self, ObjectContact *contact) {
    s32 i;
    for (i = 0; i < 8; i++) {
        PickupRacer *racer = gRacers[i];
        if (racer && racer->id == contact->other->owner) {
            s32 machine = racer->machine;
            if (machine == playersGetLocal()) {
                self->take(i);
                if (playersAreMany() && !self->part.isRemote)
                    pickupSendTaken(self->id, i);
            }
        }
    }
}

/* @implements main:0202FD2C ds keyTake */
void keyTake(Key *self, u16 player) {
    s32 volume;
    if (sceneIsRace(gLevel) && raceIsOver) {
        self->part.collider.flags |= COLLIDER_OFF;
        return;
    }
    mapRemove(self);
    self->part.collider.flags |= COLLIDER_OFF;
    self->part.isThere = FALSE;
    switch (self->kind) {
    case KIND_KEY_1:
        progressAddKey(gameProgress, 1);
        break;
    case KIND_KEY_2:
        progressAddKey(gameProgress, 2);
        break;
    case KIND_KEY_3:
        progressAddKey(gameProgress, 4);
        break;
    case KIND_KEY_4:
        progressAddKey(gameProgress, 8);
        break;
    }
    objectListMakeOwn(gObjects, 0x38, 4, self->pos.x, self->pos.y, self->pos.z);
    volume = soundGetVolumeFrom(FX_ONE, &self->pos, gCameras->listener);
    if (volume)
        soundPlaySimple(0x23, volume, 3, 0);
}

/* @implements main:0202FE08 ds keyMessage */
void keyMessage(Key *self, ObjectMessage *m) {
    if (MESSAGE_KIND(m) == 0x10)
        self->take(bitsRead(&m->player, 0, 3, FALSE));
    else
        objectReceive(self, m);
}

/* @implements main:0202FE38 ds keyStartAnim */
void keyStartAnim(Key *self) {
    if (self->part.animA != -1 && self->part.animB != -1)
        mapAdd(self, self->part.animA, self->part.animB, 0, 0);
}

/* @implements main:020304B8 ds keyDrawFromDrawable
   the same, called through the part that is drawn, 0x48 bytes into the key */
asm void keyDrawFromDrawable(void *drawable, Camera *cam) {
    push {r2}
    ldr r2, =0xFFFFFFB8
    add r0, r2, r0
    pop {r2}
    mov r12, r2
    ldr r2, =keyDraw
    push {r2}
    mov r2, r12
    pop {pc}
}

/* @implements main:020304D4 ds keyHitFromPart
   the same, called through the pickup part, 0x78 bytes into the key */
asm void keyHitFromPart(PickupPart *part, ObjectContact *contact) {
    push {r2}
    ldr r2, =0xFFFFFF88
    add r0, r2, r0
    pop {r2}
    mov r12, r2
    ldr r2, =keyHit
    push {r2}
    mov r2, r12
    pop {pc}
}

/* @implements main:020304F0 ds keyDrawFromPart
   the same, called through the pickup part, 0x78 bytes into the key */
asm void keyDrawFromPart(PickupPart *part, Camera *cam) {
    push {r2}
    ldr r2, =0xFFFFFF88
    add r0, r2, r0
    pop {r2}
    mov r12, r2
    ldr r2, =keyDraw
    push {r2}
    mov r2, r12
    pop {pc}
}

/* @implements main:0203050C ds keyUpdateFromPart
   the same, called through the pickup part, 0x78 bytes into the key */
asm void keyUpdateFromPart(PickupPart *part) {
    push {r2}
    ldr r2, =0xFFFFFF88
    add r0, r2, r0
    pop {r2}
    mov r12, r2
    ldr r2, =keyUpdate
    push {r2}
    mov r2, r12
    pop {pc}
}

/* @implements main:02030528 ds keyStartFromPart
   the same, called through the pickup part, 0x78 bytes into the key */
asm void keyStartFromPart(PickupPart *part) {
    push {r2}
    ldr r2, =0xFFFFFF88
    add r0, r2, r0
    pop {r2}
    mov r12, r2
    ldr r2, =keyStart
    push {r2}
    mov r2, r12
    pop {pc}
}

/* @implements main:02030544 ds keyTakeFromPart
   the same, called through the pickup part, 0x78 bytes into the key */
asm void keyTakeFromPart(PickupPart *part, u16 player) {
    push {r2}
    ldr r2, =0xFFFFFF88
    add r0, r2, r0
    pop {r2}
    mov r12, r2
    ldr r2, =keyTake
    push {r2}
    mov r2, r12
    pop {pc}
}

}
