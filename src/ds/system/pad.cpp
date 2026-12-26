/* pad.cpp: the keys. Several may read them, in order: each gets only the keys that none before him claims. And a held key that
   repeats itself. */
#include "ds.h"
#include "nitro.h"

extern "C" {

typedef struct PadUser {
    struct PadUser *prev, *next;    /* 0, 4 */
    u16 pressed, held;              /* 8, A */
    u16 order;                      /* C: low ones first */
    u16 mask;                       /* E: the keys it claims */
} PadUser;

typedef struct { PadUser *first, *last; s16 count; } PadUserList;

typedef struct {
    PadUser keys;                   /* 0: of the whole pad */
    u8 pad10[0x4];
    PadUserList users;              /* 14 */
} Pad;

typedef struct {
    s32 state;                      /* 0: 0 no key, 1 waits, 2 repeats */
    s32 time;                       /* 4 */
    s32 delay, again;               /* 8, C */
} KeyRepeat;

void padUserListAppend(PadUserList *self, PadUser *user);
void padUserListPutBefore(PadUserList *self, PadUser *user, PadUser *at);
BOOL padUserListHas(PadUserList *self, PadUser *user);
void padUserListTake(PadUserList *self, PadUser *user);
void padUserListPush(PadUserList *self, PadUser *user);
void keyRepeatSet(KeyRepeat *self, s32 delay, s32 again);

/* @implements main:020181E4 ds padReaderInit */
Pad *padReaderInit(Pad *self)
{
    self->keys.next = NULL;
    self->keys.prev = NULL;
    self->keys.pressed = 0;
    self->keys.held = 0;
    self->keys.mask = 0x2FFF;
    self->users.first = NULL;
    self->users.last = NULL;
    self->users.count = 0;
    return self;
}

/* @implements main:02018200 ds padRead */
void padRead(Pad *self)
{
    u16 old = self->keys.held;

    self->keys.held = PAD_Read();
    self->keys.pressed = (old ^ self->keys.held) & self->keys.held;
}

/* @implements main:0201822C ds padAddUser */
void padAddUser(Pad *self, PadUser *user, s32 order)
{
    PadUser *at = self->users.first;

    user->order = order;
    for (; at != NULL; at = at->next) {
        if (at->order >= user->order)
            break;
    }
    if (at != NULL)
        padUserListPutBefore(&self->users, user, at);
    else
        padUserListAppend(&self->users, user);
}

/* @implements main:0201825C ds padRemoveUser */
void padRemoveUser(Pad *self, PadUser *user)
{
    padUserListTake(&self->users, user);
}

/* @implements main:02018268 ds padHasUser */
BOOL padHasUser(Pad *self, PadUser *user)
{
    return padUserListHas(&self->users, user);
}

/* @implements main:02018274 ds padSetUserOrder */
void padSetUserOrder(Pad *self, PadUser *user, s32 order)
{
    if (padUserListHas(&self->users, user)) {
        padRemoveUser(self, user);
        padAddUser(self, user, order);
    }
}

/* @implements main:0201829C ds padReadUser
   FALSE when all his keys are claimed by others */
BOOL padReadUser(Pad *self, PadUser *user)
{
    PadUser *at = self->users.first;
    u16 mask = user->mask;

    while (at != NULL && mask != 0) {
        if (at->order == user->order)
            break;
        mask &= ~at->mask;
        at = at->next;
    }
    user->pressed = self->keys.pressed & mask;
    user->held = self->keys.held & mask;
    if (mask != 0)
        return TRUE;
    return FALSE;
}

/* @implements main:020182DC ds padUserListAppend */
void padUserListAppend(PadUserList *self, PadUser *user)
{
    if (self->last != NULL) {
        user->prev = self->last;
        self->last->next = user;
    } else {
        self->first = user;
    }
    self->last = user;
    self->count++;
}

/* @implements main:020182F8 ds padUserListPutBefore */
void padUserListPutBefore(PadUserList *self, PadUser *user, PadUser *at)
{
    PadUser *prev;

    if (at == NULL) {
        padUserListPush(self, user);
        return;
    }
    prev = at->prev;
    if (prev == NULL) {
        padUserListPush(self, user);
        return;
    }
    prev->next = user;
    at->prev = user;
    user->prev = prev;
    user->next = at;
    self->count++;
}

/* @implements main:02018324 ds padUserListHas */
BOOL padUserListHas(PadUserList *self, PadUser *user)
{
    for (PadUser *at = self->first; at != NULL; at = at->next) {
        if (at == user)
            return TRUE;
    }
    return FALSE;
}

/* @implements main:0201833C ds padUserListTake */
void padUserListTake(PadUserList *self, PadUser *user)
{
    if (self->first == self->last) {
        self->first = NULL;
        self->last = NULL;
    } else if (self->first == user) {
        PadUser *next = user->next;

        self->first = next;
        next->prev = NULL;
    } else if (self->last == user) {
        PadUser *prev = user->prev;

        self->last = prev;
        prev->next = NULL;
    } else {
        PadUser *prev = user->prev;
        PadUser *next = user->next;

        prev->next = next;
        next->prev = prev;
    }
    user->next = NULL;
    user->prev = NULL;
    self->count--;
}

/* @implements main:02018380 ds padUserListEmpty */
void padUserListEmpty(PadUserList *self)
{
    while (self->first != NULL)
        padUserListTake(self, self->first);
}

/* @implements main:02018398 ds padUserListPush */
void padUserListPush(PadUserList *self, PadUser *user)
{
    if (self->first != NULL) {
        user->next = self->first;
        self->first->prev = user;
    } else {
        self->last = user;
    }
    self->first = user;
    self->count++;
}

/* @implements main:020183B4 ds keyRepeatInit */
KeyRepeat *keyRepeatInit(KeyRepeat *self)
{
    keyRepeatSet(self, 20, 4);
    return self;
}

/* @implements main:020183C4 ds keyRepeatSet */
void keyRepeatSet(KeyRepeat *self, s32 delay, s32 again)
{
    self->state = 0;
    self->time = 0;
    self->delay = delay;
    self->again = again;
}

/* @implements main:020183D0 ds keyRepeatUpdate
   passes the keys on in the frames that count: the first one, and then again and again */
u32 keyRepeatUpdate(KeyRepeat *self, u32 keys, s32 frames)
{
    if (keys == 0) {
        self->state = 0;
        self->time = 0;
    } else {
        switch (self->state) {
        case 0:
            self->state = 1;
            break;
        case 1:
            self->time += frames;
            if (self->time >= self->delay) {
                self->state = 2;
                self->time = 0;
            } else {
                keys = 0;
            }
            break;
        case 2:
            self->time += frames;
            if (self->time >= self->again)
                self->time = 0;
            else
                keys = 0;
            break;
        }
    }
    return keys;
}

}
