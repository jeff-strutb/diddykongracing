/* pickup.cpp: what lies on a course and is taken by touching it: the balloons that give weapons, and as their base
   everything racers drop. A pickup is a picture, a sphere that racers run into, an animation and a round shadow. */
#include "ds.h"
#include "pickup.h"

extern "C" {

extern const void *vtPickupPart[];

void racerSetHasBalloon(PickupRacer *racer, u8 has);

static inline void pickupPlaceCollider(Pickup *self, const Vec *at, fx32 height) {
    fx32 x = at->x;
    fx32 z = at->z;
    fx32 y = at->y + height;
    vecSet(&self->part.collider.from, x, y, z);
    vecSet(&self->part.collider.to, x, y, z);
}

/* @implements main:0202F844 ds pickupPartInit */
void pickupPartInit(PickupPart *self) {
    self->isThere = TRUE;
    self->animA = -1;
    self->animB = -1;
    self->wasTaken = FALSE;
    self->hasShadow = TRUE;
    self->material = textureUse(0x3DF99785, 0);
}

/* @implements main:0202F87C ds pickupPartUpdate */
void pickupPartUpdate(PickupPart *self) {
}

/* @implements main:0202F880 ds pickupPartDestroy */
void *pickupPartDestroy(PickupPart *self) {
    self->vt = vtPickupPart;
    if (!self->wasTaken)
        colliderListTake(gColliders, &self->collider);
    return self;
}

/* @implements main:0202F8AC ds pickupPartStart */
void pickupPartStart(PickupPart *self) {
}

/* @implements main:0202FE58 ds pickupStart
   picture, animation, shadow and sphere by the kind; the kinds without a sphere here make their own */
void pickupStart(Pickup *self) {
    fx32 radius = 0x4CD;
    s32 file = -1;
    BOOL hasCollider = FALSE;
    BOOL setsFlags = TRUE;
    self->colliderHeight = 0;
    pickupPartInit(&self->part);
    switch (self->kind) {
    case 0x94:
    case 0x95:
    case 0x96:
    case 0x97:
    case 0x98:
    case 0x99:
        file = 0xE6B;
        self->part.animA = 0xF06;
        self->part.animB = 0xF07;
        self->colliderHeight = 0x4CD;
        hasCollider = TRUE;
        break;
    case 0x147:
        self->part.animA = 0x978;
        self->part.animB = 0xB9D;
        file = 0x70E;
        self->colliderHeight = 0x4CD;
        setsFlags = FALSE;
        hasCollider = TRUE;
        break;
    case 0x156:
        self->part.animA = 0x978;
        self->part.animB = 0xB9D;
        file = 0x70E;
        self->colliderHeight = 0x4CD;
        setsFlags = FALSE;
        break;
    case 0x157:
        self->part.animA = 0x10BD;
        self->part.animB = 0x10BE;
        file = 0xFB3;
        self->colliderHeight = 0x4CD;
        setsFlags = FALSE;
        break;
    case 0x145:
        self->part.animA = 0x97A;
        self->part.animB = 0x1283;
        self->colliderHeight = 0;
        file = 0x70D;
        self->part.hasShadow = FALSE;
        setsFlags = FALSE;
        break;
    case 0x146:
        self->part.animA = 0x97F;
        self->part.animB = 0xB9D;
        self->colliderHeight = 0;
        file = 0x112A;
        self->part.hasShadow = FALSE;
        setsFlags = FALSE;
        break;
    case 0x148:
        self->part.animA = 0x979;
        self->part.animB = 0x1283;
        self->colliderHeight = 0;
        file = 0x70F;
        radius = 0x800;
        self->part.hasShadow = FALSE;
        hasCollider = TRUE;
        setsFlags = FALSE;
        break;
    case 0x15A:
        self->part.animA = 0x979;
        self->part.animB = 0x1283;
        self->colliderHeight = 0;
        file = 0x70F;
        self->part.hasShadow = FALSE;
        hasCollider = TRUE;
        setsFlags = FALSE;
        break;
    case 0x149:
        self->part.animA = 0x74E;
        self->part.animB = 0x79E;
        self->colliderHeight = 0x4CD;
        file = 0x618;
        hasCollider = TRUE;
        self->part.hasShadow = TRUE;
        setsFlags = FALSE;
        break;
    }
    spriteObjectSetAsset(self, file);
    if (setsFlags)
        self->drawFlags = 20;
    solidObjectSetBox(self, &self->centre, self->width, 0x3000, self->width);
    pickupStartAnim(self);
    if (hasCollider) {
        objectSetBody(self, &self->part.collider, 14, radius);
        pickupPlaceCollider(self, &self->pos, self->colliderHeight);
        colliderSetKind(&self->part.collider, 4);
        colliderSetKind(&self->part.collider, 6);
        self->part.collider.flags |= COLLIDER_ON;
        colliderListAdd(gColliders, &self->part.collider);
    }
}

/* @implements main:02030118 ds pickupUpdate */
void pickupUpdate(Pickup *self) {
    Vec at = self->pos;
    at.y += self->colliderHeight;
    self->part.collider.from = at;
    self->part.collider.to = at;
}

/* @implements main:02030168 ds pickupDraw */
void pickupDraw(Pickup *self, Camera *cam) {
    if (self->part.isThere)
        spriteObjectDraw(self, cam);
    if (self->part.hasShadow && self->part.isThere) {
        if (self->list == -1) {
            GroundHits8 hits;
            GXDLInfo l;
            MaterialState state;
            keptListBegin(shadowListSize(8), &self->list, &l);
            textureGetState(self->part.material, &state);
            hits.max = 8;
            shadowDraw(gGround->ground, &hits, 0, &self->pos, 0x99A, &state, &l, 0, 0);
            keptListEnd(self->list, &l);
        }
        keptListDraw(self->list);
    }
}

/* @implements main:02030200 ds pickupInitCollider */
void pickupInitCollider(Pickup *self, s32 kind, fx32 height, fx32 radius) {
    objectSetBody(self, &self->part.collider, kind, radius);
    pickupPlaceCollider(self, &self->pos, height);
    colliderSetKind(&self->part.collider, 4);
    colliderSetKind(&self->part.collider, 6);
    self->part.collider.flags |= COLLIDER_ON;
    colliderListAdd(gColliders, &self->part.collider);
}

/* @implements main:02030274 ds pickupMoveCollider */
void pickupMoveCollider(Pickup *self, Vec *to) {
    self->part.collider.from.x = to->x;
    self->part.collider.from.y = to->y;
    self->part.collider.from.z = to->z;
    self->part.collider.to.x = to->x;
    self->part.collider.to.y = to->y;
    self->part.collider.to.z = to->z;
}

/* @implements main:020302A4 ds pickupHit
   only the machine that steers the racer decides, and tells the others */
void pickupHit(Pickup *self, ObjectContact *contact) {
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

static inline BOOL pickupIsBalloon(Pickup *self) {
    BOOL isBalloon = FALSE;
    switch (self->kind) {
    case 0x94:
    case 0x95:
    case 0x96:
    case 0x97:
    case 0x98:
    case 0x99:
        isBalloon = TRUE;
        break;
    }
    return isBalloon;
}

/* @implements main:02030354 ds pickupTake
   a racer who has a balloon already leaves the next one where it is */
void pickupTake(Pickup *self, u16 player) {
    if (pickupIsBalloon(self)) {
        s32 i;
        for (i = 0; i < 8; i++) {
            if (gRacers[i] && player == gRacers[i]->id) {
                PickupRacer *racer = gRacers[i];
                if (racer->hasBalloon == 1)
                    return;
                racerSetHasBalloon(racer, TRUE);
                break;
            }
        }
    }
    mapRemove(self);
    self->part.collider.flags |= COLLIDER_OFF;
    self->part.isThere = FALSE;
    if (self->inView & 3)
        objectListMakeOwn(gObjects, 0x38, 4, self->pos.x, self->pos.y, self->pos.z);
}

/* @implements main:02030400 ds pickupMessage */
void pickupMessage(Pickup *self, ObjectMessage *m) {
    if (MESSAGE_KIND(m) == 0x10) {
        if (gRacers[bitsRead(&m->player, 0, 3, FALSE)])
            self->take(bitsRead(&m->player, 0, 3, FALSE));
    } else
        objectReceive(self, m);
}

/* @implements main:0203044C ds pickupStartAnim */
void pickupStartAnim(Pickup *self) {
    if (self->part.animA != -1 && self->part.animB != -1)
        mapAdd(self, self->part.animA, self->part.animB, 0, 0);
}

/* @implements main:0203046C ds pickupStopAnim */
void pickupStopAnim(Pickup *self) {
    if (self->part.animA != -1 && self->part.animB != -1)
        mapRemove(self);
}

/* @implements main:02030488 ds pickupDestroy */
void *pickupDestroy(Pickup *self) {
    pickupPartDestroy(&self->part);
    spriteObjectDestroy2(self);
    return self;
}

/* @implements main:0203049C ds pickupDelete */
void *pickupDelete(Pickup *self) {
    pickupPartDestroy(&self->part);
    spriteObjectDestroy2(self);
    objectFree(self);
    return self;
}

}
