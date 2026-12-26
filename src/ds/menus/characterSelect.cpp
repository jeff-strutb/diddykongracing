/* characterSelect.cpp: the characters that stand in a grid to be chosen, four in a row and three rows. Each one shows its
   own animation, blinks, can be touched, and is small unless the cursor is on it. Those that have to be won first are
   a question mark, and the cursor goes round them. */
#include "ds.h"

extern "C" {
#include "nitro.h"
#include "worldobject.h"

enum { CHARACTER_COUNT = 12 };                  /* numbered from 1 */
#define SIZE_BIG 0x1000
#define SIZE_SMALL 0x666
#define KEY_RIGHT 0x10
#define KEY_LEFT 0x20
#define KEY_UP 0x40
#define KEY_DOWN 0x80
#define KEYS_CROSS 0xF0

/* walks through the frames of a picture and counts how often it went round */
typedef struct {
    u16 running;                                /* 00 */
    u16 flags;
    u16 rounds;                                 /* 04 */
    u16 count;                                  /* 06 */
    fx32 frame;                                 /* 08 */
    fx32 speed;                                 /* 0C */
} FrameWalker;

struct MenuCharacter;
typedef struct { const void *vt; u8 pad04[0x20]; } CharacterArea;                       /* the screen it takes a touch from */
typedef struct {
    const void *vt;                             /* 00 */
    s32 key[3];                                 /* 04 */
    u8 pad10[0xC];
    MenuCharacter *owner;                       /* 1C */
} CharacterListener;

/* vtMenuCharacterPart, the second table vtMenuCharacterPart2; size 0x200 */
struct MenuCharacter : VisibleObject {
    ObjectModel model;                          /* 78 */
    u8 anim[0xB8];                              /* 9C */
    u8 pad154[0x34];
    CharacterArea area;                         /* 188 */
    CharacterListener listener;                 /* 1AC */
    s32 event[3];                               /* 1CC: what the area sends */
    u8 touched;                                 /* 1D8 */
    u8 wasTouched;                              /* 1D9: until it rests again; nothing reads it */
    u8 rest;                                    /* 1DA: back to the first animation when this one is over */
    u8 linked;                                  /* 1DB */
    s32 loops;                                  /* 1DC: of the animation */
    fx32 size;                                  /* 1E0 */
    u8 big;                                     /* 1E4 */
    s32 blinkWait;                              /* 1E8: frames until it blinks, below 0 */
    FrameWalker blink;                          /* 1EC */
    s32 character;                              /* 1FC */
};

/* what the main program knows of a character */
typedef struct {
    s16 model;                                  /* 0: files */
    s16 idle;                                   /* 2 */
    s16 chosen;                                 /* 4 */
    fx32 idleSpeed;                             /* 8 */
    fx32 chosenSpeed;                           /* C */
    u8 pad10[0xC];
    u8 chosenOnce;                              /* 1C */
    Vec scale;                                  /* 20 */
    u8 pad2C[8];
} CharacterLook;                                /* 0x34 */

/* a place of the grid; the last one is for the character that can only be met */
typedef struct {
    s32 character;                              /* 0 */
    s32 kind;                                   /* 4: of the object */
    s16 x, y;                                   /* 8 */
    fx32 z;                                     /* C */
    s16 left, top;                              /* 10: where it is touched */
    u8 width, height;                           /* 14 */
    s8 stars[3];                                /* 16: speed, acceleration, handling; see charselect.cpp */
    u8 pad19[3];
} GridPlace;                                    /* 0x1C */
extern const GridPlace characterGrid[CHARACTER_COUNT + 1];

typedef struct { u8 pad00[0xB8]; s32 align; } LockLabel;

extern u8 vtMenuCharacter[], vtMenuCharacterPart[], vtMenuCharacterPart2[];
extern u8 gameProgress[];                         /* the progress of the game */
extern void *gNodes;                        /* who listens to touches */

void animStateInit(FrameWalker *self, s32 count);
void animStateUpdate(FrameWalker *self, s32 frames, fx32 speed);
fx32 animStateGetPos(FrameWalker *self);
void animPlayerInit(void *anim);
void animPlayerStartFile(void *anim, s32 file, s32 blend, s32 a, s32 how, fx32 speed);
void animPlayerUpdateSame(void *anim);
s32 animPlayerGetLoops(void *anim);                  /* how often it has played */
void screenModelInit(void *self);
void modelInit(ObjectModel *model, s32 file);
s32 modelFlipCount(ObjectModel *model);          /* pictures that move */
s32 modelFlipFrames(ObjectModel *model, s32 picture);
void modelSetFlip(ObjectModel *model, s32 picture, s32 frame);
void modelSetColour(ObjectModel *model, s16 red, s16 green, s16 blue);
void textFromAscii(const char *text, u16 *to);
void touchAddArea(CharacterArea *area);        /* to be touched, */
void touchRemoveArea(CharacterArea *area);        /* no more */
void touchAreaSetEvent(CharacterArea *area, void *listeners, s32 *event);
void touchBoxInit(CharacterArea *area);
void touchBoxSet(CharacterArea *area, s32 left, s32 top, s32 right, s32 bottom);
void listenersAdd(void *listeners, CharacterListener *listener);
void listenersRemove(void *listeners, CharacterListener *listener);
void eventFilterSet(s32 *event, s32 what, s32 kind, s32 id);
void eventInit2(s32 *event);
void listenerInit(CharacterListener *listener);
BOOL progressIsUnlocked(void *progress, u32 won);
CharacterLook *characterGetInfo(s32 character);
void menuLabelSetText(void *label, const u16 *text, s32 font, s32 screen);

void menuCharacterMakeModel(MenuCharacter *self);
void menuCharacterLink(MenuCharacter *self);
void menuCharacterUnlink(MenuCharacter *self);
void menuCharacterPlaceArea(MenuCharacter *self);
void menuCharacterTouch(MenuCharacter *self);
const GridPlace *characterGridFind(s32 character);
void characterGridStep(s32 keys, s32 *character);

static inline u32 characterRandom(u32 limit) {
    gRandom.x = gRandom.add + (s64) gRandom.mul * (s64) gRandom.x;
    return (s64) (gRandom.x >> 32) * limit >> 32;
}

static inline fx32 characterMin(fx32 a, fx32 b) { return a > b ? b : a; }
static inline fx32 characterMax(fx32 a, fx32 b) { return a < b ? b : a; }
static inline s32 characterBlinks(FrameWalker *walker) { return walker->rounds; }

/* @implements ov2:020FE200 ds characterListenerTouched */
void characterListenerTouched(CharacterListener *self) {
    menuCharacterTouch(self->owner);
}

/* @implements ov2:020FE20C ds menuCharacterInit */
MenuCharacter *menuCharacterInit(MenuCharacter *self, s32 character) {
    screenModelInit(self);
    *(void **) self = vtMenuCharacterPart;
    self->vtDrawable = vtMenuCharacterPart2;
    touchBoxInit(&self->area);
    listenerInit(&self->listener);
    self->listener.vt = vtMenuCharacter;
    eventInit2(self->event);
    self->character = character;
    self->big = TRUE;
    self->size = SIZE_BIG;
    return self;
}

/* @implements ov2:020FE268 ds menuCharacterStart */
void menuCharacterStart(MenuCharacter *self) {
    self->touched = FALSE;
    menuCharacterMakeModel(self);
    menuCharacterLink(self);
    if (modelFlipCount(&self->model) > 0)
        animStateInit(&self->blink, modelFlipFrames(&self->model, 0));
}

/* @implements ov2:020FE2A4 ds menuCharacterUpdate */
void menuCharacterUpdate(MenuCharacter *self) {
    animPlayerUpdateSame(self->anim);
    if (self->loops != animPlayerGetLoops(self->anim)) {
        self->loops = animPlayerGetLoops(self->anim);
        if (self->rest) {
            CharacterLook *look = characterGetInfo(self->character);
            animPlayerStartFile(self->anim, look->idle, 0, 0, 4, look->idleSpeed);
        }
        self->rest = FALSE;
    }
    if (self->big && self->size < SIZE_BIG) {
        self->size = characterMin(self->size + 0xCD, SIZE_BIG);
    } else if (!self->big && self->size > SIZE_SMALL) {
        self->size = characterMax(self->size - 0xCD, SIZE_SMALL);
    }
    modelSetColour(&self->model, self->size, self->size, self->size);
    if (modelFlipCount(&self->model) > 0) {
        if (self->blinkWait < 0) {
            self->blinkWait++;
        } else {
            animStateUpdate(&self->blink, 4, 0x800);
            modelSetFlip(&self->model, 0, animStateGetPos(&self->blink) >> 12);
            if (characterBlinks(&self->blink) >= 2) {
                self->blink.rounds = 0;
                self->blinkWait = -characterRandom(110);
            }
        }
    }
}

/* @implements ov2:020FE3E8 ds menuCharacterDestroy */
MenuCharacter *menuCharacterDestroy(MenuCharacter *self) {
    *(void **) self = vtMenuCharacterPart;
    self->vtDrawable = vtMenuCharacterPart2;
    menuCharacterUnlink(self);
    modelDestroy(&self->model);
    solidObjectDestroy2(self);
    return self;
}

/* @implements ov2:020FE414 ds menuCharacterDelete */
MenuCharacter *menuCharacterDelete(MenuCharacter *self) {
    *(void **) self = vtMenuCharacterPart;
    self->vtDrawable = vtMenuCharacterPart2;
    menuCharacterUnlink(self);
    modelDestroy(&self->model);
    solidObjectDestroy2(self);
    objectFree(self);
    return self;
}

/* @implements ov2:020FE444 ds menuCharacterMakeModel
   two of them lean, and one is made smaller than it is */
void menuCharacterMakeModel(MenuCharacter *self) {
    CharacterLook *look = characterGetInfo(self->character);
    modelInit(&self->model, assetGet(look->model));
    animPlayerInit(self->anim);
    animPlayerStartFile(self->anim, look->idle, 0, 0, 4, look->idleSpeed);
    self->rot.y = 0x80000;
    if (self->kind == 0x130 || self->kind == 0x131)
        self->rot.x = -0x10000;
    placedSetScale(self, look->scale.x, look->scale.y, look->scale.z);
    if (self->kind == 0x139) {
        fx32 scale = FX_MulFunc(self->scale.x, 0x59A);
        placedSetScale(self, scale, scale, scale);
    }
}

/* @implements ov2:020FE4D8 ds menuCharacterLink
   a touch of its area is told to it */
void menuCharacterLink(MenuCharacter *self) {
    menuCharacterPlaceArea(self);
    self->listener.owner = self;
    eventFilterSet(self->listener.key, 2, self->kind, self->id);
    listenersAdd(gNodes, &self->listener);
    self->linked = TRUE;
}

/* @implements ov2:020FE514 ds menuCharacterUnlink */
void menuCharacterUnlink(MenuCharacter *self) {
    if (self->linked) {
        listenersRemove(gNodes, &self->listener);
        touchRemoveArea(&self->area);
        self->linked = FALSE;
    }
}

/* @implements ov2:020FE548 ds characterGridFind */
const GridPlace *characterGridFind(s32 character) {
    s32 i;
    for (i = 0; i < CHARACTER_COUNT + 1; i++) {
        if (character == characterGrid[i].character)
            break;
    }
    return &characterGrid[i];
}

/* @implements ov2:020FE568 ds menuCharacterPlaceArea */
void menuCharacterPlaceArea(MenuCharacter *self) {
    const GridPlace *place = characterGridFind(self->character);
    s32 top = place->top;
    s32 left = place->left;
    touchBoxSet(&self->area, left - 4, top - 4, left + place->width + 4, top + place->height + 4);
    eventFilterSet(self->event, 2, self->kind, self->id);
    touchAreaSetEvent(&self->area, gNodes, self->event);
    touchAddArea(&self->area);
}

/* @implements ov2:020FE5D0 ds menuCharacterTouch */
void menuCharacterTouch(MenuCharacter *self) {
    self->touched = TRUE;
    self->wasTouched = TRUE;
    self->rest = FALSE;
}

/* @implements ov2:020FE5E4 ds menuCharacterPlayChosen */
void menuCharacterPlayChosen(MenuCharacter *self) {
    CharacterLook *look = characterGetInfo(self->character);
    animPlayerStartFile(self->anim, look->chosen, 7, 0, look->chosenOnce ? 3 : 4, look->chosenSpeed);
}

/* @implements ov2:020FE61C ds menuCharacterTakeTouch
   was it touched since the last call */
BOOL menuCharacterTakeTouch(MenuCharacter *self) {
    u8 touched = self->touched;
    self->touched = FALSE;
    return touched;
}

/* @implements ov2:020FE62C ds menuCharacterRest */
void menuCharacterRest(MenuCharacter *self) {
    self->wasTouched = FALSE;
    self->rest = TRUE;
}

/* @implements ov2:020FE640 ds menuCharacterSetBig */
void menuCharacterSetBig(MenuCharacter *self, BOOL big, BOOL atOnce) {
    self->big = big;
    if (atOnce) {
        if (big)
            self->size = SIZE_BIG;
        else
            self->size = SIZE_SMALL;
    }
}

/* @implements ov2:020FE664 ds characterGridMove
   moves the cursor to the next character that is there. Beside the outer columns, where the ones to be won stand, a
   step up or down goes aslant, or it would never come out */
void characterGridMove(MenuCharacter **characters, u16 *pressed, s32 *cursor) {
    s32 keys = *pressed;
    for (;;) {
        s32 at = *cursor;
        if (at == 7) {
            if (!characters[11] && (keys & KEY_DOWN))
                keys = (keys & ~KEYS_CROSS) | (KEY_DOWN | KEY_LEFT);
            if (!characters[12] && (keys & KEY_UP))
                keys = (keys & ~KEYS_CROSS) | (KEY_UP | KEY_LEFT);
        }
        if (at == 11 && !characters[12] && (keys & KEY_DOWN))
            keys = (keys & ~KEYS_CROSS) | (KEY_DOWN | KEY_LEFT);
        if (at == 12 && !characters[11] && (keys & KEY_UP))
            keys = (keys & ~KEYS_CROSS) | (KEY_UP | KEY_LEFT);
        if (at == 2) {
            if (!characters[9] && (keys & KEY_DOWN))
                keys = (keys & ~KEYS_CROSS) | (KEY_DOWN | KEY_RIGHT);
            if (!characters[10] && (keys & KEY_UP))
                keys = (keys & ~KEYS_CROSS) | (KEY_UP | KEY_RIGHT);
        }
        if (at == 9 && !characters[10] && (keys & KEY_DOWN))
            keys = (keys & ~KEYS_CROSS) | (KEY_DOWN | KEY_RIGHT);
        if (at == 10 && !characters[9] && (keys & KEY_UP))
            keys = (keys & ~KEYS_CROSS) | (KEY_UP | KEY_RIGHT);
        characterGridStep(keys, cursor);
        for (s32 i = 1; i < CHARACTER_COUNT + 1; i++) {
            if (characters[i] && *cursor == characters[i]->character)
                goto found;
        }
    }
found:
    *pressed = keys;
}

/* @implements ov2:020FE758 ds characterGridStep
   one place on, round the edges */
void characterGridStep(s32 keys, s32 *character) {
    s32 i;
    for (i = 0; i < CHARACTER_COUNT; i++) {
        if (*character == characterGrid[i].character)
            break;
    }
    s32 column = i & 3;
    s32 row = i & ~3;
    if (keys & KEY_LEFT)
        column--;
    else if (keys & KEY_RIGHT)
        column++;
    if (keys & KEY_UP)
        row -= 4;
    else if (keys & KEY_DOWN)
        row += 4;
    if (row < 0)
        row += CHARACTER_COUNT;
    else if (row >= CHARACTER_COUNT)
        row -= CHARACTER_COUNT;
    *character = characterGrid[(column & 3) + row].character;
}

/* @implements ov2:020FE7C4 ds characterGridMake
   makes all that are there, and a question mark in the place of the others */
void characterGridMake(MenuCharacter **characters, LockLabel **locks) {
    for (s32 i = 1; i < CHARACTER_COUNT + 1; i++) {
        const GridPlace *place = characterGridFind(i);
        if ((place->character == 9 && !progressIsUnlocked(gameProgress, 0x80))
            || (place->character == 10 && !progressIsUnlocked(gameProgress, 0x100))
            || (place->character == 11 && !progressIsUnlocked(gameProgress, 0x200))
            || (place->character == 12 && !progressIsUnlocked(gameProgress, 0x400))) {
            u16 text[2];
            characters[i] = NULL;
            textFromAscii("?", text);
            locks[i] = (LockLabel *) objectListMakeOwn(gObjects, 0x129, 4, (place->left + (place->width >> 1) + 1) << 12,
                                                   (place->top + (place->height >> 1) + 3) << 12, 0);
            locks[i]->align = 0;
            menuLabelSetText(locks[i], text, 4, 0);
        } else {
            characters[i] = (MenuCharacter *) objectListMakeOwn(gObjects, place->kind, 4, place->x << 12, place->y << 12,
                                                            place->z);
            if (i == 2)
                placedSetScale(characters[i], 0x1600, 0x1600, 0x1600);
        }
    }
}
}
