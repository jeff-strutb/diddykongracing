/* worldChoice.cpp: the menu on the lower screen before a race or boss that is already won: a race with or without the
   silver coins, a boss at one of three speeds. The lines slide in from both sides; the stylus or the buttons choose. */
#include "ds.h"
#include "nitro.h"
#include "hub.h"

#define KEY_A 0x01
#define KEY_UP 0x40
#define KEY_DOWN 0x80

enum { CHOICE_DONE, CHOICE_IN, CHOICE_OUT, CHOICE_OPEN };
enum { CHOOSE_RACE, CHOOSE_SILVER, CHOOSE_BOSS, CHOOSE_BOSS_2, CHOOSE_BOSS_3 };

typedef struct {
    HubSprite *plate;                   /* 00 */
    HubText *text;                      /* 04 */
    s32 y;                              /* 08 */
    s32 choice;                         /* 0C */
} ChoiceLine;                           /* 10 */

/* who listens to the buttons */
typedef struct {
    void *prev, *next;                  /* 00 */
    u16 pressed;                        /* 08 */
    u16 repeated;                       /* 0A */
    u16 f0C;
    u16 mask;                           /* 0E */
} ChoiceKeys;                           /* 10 */

struct WorldChoice {
    void *vt;                           /* 00 */
    u8 pad04[0x44];
    ChoiceKeys keys;                    /* 48 */
    u8 pad58[4];
    u8 upTimer[0x10];                   /* 5C */
    u8 downTimer[0x10];                 /* 6C */
    u8 sprites[0xC];                    /* 7C */
    s32 kind;                           /* 88: 1 a race, 2 a boss */
    s32 stage;                          /* 8C */
    ChoiceLine lines[3];                /* 90 */
    s32 count;                          /* C0 */
    fx32 slide;                         /* C4: 0 in place, 1000 outside */
    s32 chosen;                         /* C8 */
    s32 race;                           /* CC */
    HubReturn *start;                   /* D0 */
    HubSprite *cursor;                  /* D4 */
};                                      /* D8 */

extern "C" {

extern u8 vtWorldChoice[];

void worldChoiceTake(WorldChoice *self);

static inline void spriteMoveTo(HubSprite *sprite, s32 x, s32 y)
{
    sprite->moveTo(x << 12, y << 12);
}

static inline void choiceLinePlace(ChoiceLine *line, s32 x)
{
    spriteMoveTo(line->plate, x, line->y);
    textSpriteCentreAt(line->text, x, line->y + 2);
}

/* @implements ov1:020E5308 ds worldChoiceInit */
WorldChoice *worldChoiceInit(WorldChoice *self)
{
    objectInit(self);
    self->vt = vtWorldChoice;
    self->keys.next = NULL;
    self->keys.prev = NULL;
    self->keys.pressed = 0;
    self->keys.repeated = 0;
    self->keys.mask = 0x2FFF;
    keyRepeatInit(self->upTimer);
    keyRepeatInit(self->downTimer);
    spriteListInit(self->sprites);
    self->stage = CHOICE_DONE;
    self->slide = 0;
    self->chosen = 0;
    self->start = NULL;
    self->race = -1;
    return self;
}

/* @implements ov1:020E5374 ds worldChoiceDestroy */
WorldChoice *worldChoiceDestroy(WorldChoice *self)
{
    self->vt = vtWorldChoice;
    spriteListRemoveAll(self->sprites, 1);
    if (self->start != NULL) {
        objectFree(self->start);
    }
    spriteListDestroy(self->sprites);
    objectDestroy2(self);
    return self;
}

/* @implements ov1:020E53AC ds worldChoiceDelete */
WorldChoice *worldChoiceDelete(WorldChoice *self)
{
    self->vt = vtWorldChoice;
    spriteListRemoveAll(self->sprites, 1);
    if (self->start != NULL) {
        objectFree(self->start);
    }
    spriteListDestroy(self->sprites);
    objectDestroy2(self);
    objectFree(self);
    return self;
}

/* @implements ov1:020E53E8 ds worldChoiceStart
   both screens go darker behind the menu */
void worldChoiceStart(WorldChoice *self)
{
    padAddUser(gPad, &self->keys, 4);
    self->kind = 0;
    self->chosen = 0;
    self->stage = CHOICE_IN;
    self->slide = FX_ONE;
    self->count = 0;
    gameSceneSetFadeStep(gScene, 0x19A);
    gameSceneFadeTo(gScene, 1, -7, TRUE);
    gameSceneFadeTo(gScene, 0, -7, FALSE);
}

static inline void worldChoicePlace(WorldChoice *self)
{
    s32 off = FX_MulFunc(self->slide, 0xE0 << 12) >> 12;

    choiceLinePlace(&self->lines[0], off + 0x80);
    choiceLinePlace(&self->lines[1], 0x80 - off);
    if (self->count > 2) {
        choiceLinePlace(&self->lines[2], off + 0x80);
    }
}

static inline void worldChoiceClose(WorldChoice *self)
{
    soundMenuOpen();
    self->stage = CHOICE_OUT;
    gameSceneSetFadeStep(gScene, 0x19A);
    gameSceneFadeTo(gScene, 1, 0, TRUE);
    gameSceneFadeTo(gScene, 0, 0, FALSE);
    self->cursor->release();
    self->cursor = NULL;
    padRemoveUser(gPad, &self->keys);
}

/* @implements ov1:020E5450 ds worldChoiceUpdate */
void worldChoiceUpdate(WorldChoice *self)
{
    switch (self->stage) {
    case CHOICE_IN:
        self->slide = fxStep(self->slide, 0, 0x333);
        worldChoicePlace(self);
        if (self->slide == 0) {
            self->stage = CHOICE_OPEN;
            self->cursor = spriteListAddAt(self->sprites, 0xD0C, 0xD0A, 0, 0, 0);
            spriteMoveTo(self->cursor, 0xF0, self->lines[self->chosen].y);
        }
        break;
    case CHOICE_OPEN: {
        s32 x, y;
        BOOL up, down;

        touchGetPlace(&x, &y);
        padReadUser(gPad, &self->keys);
        up = keyRepeatUpdate(self->upTimer, (self->keys.repeated & KEY_UP) != 0, 2);
        down = keyRepeatUpdate(self->downTimer, (self->keys.repeated & KEY_DOWN) != 0, 2);
        if (touchIsPressed()) {
            for (s32 i = 0; i < self->count; i++) {
                s32 atX, atY;

                spriteGetPlace(self->lines[i].plate, &atX, &atY);
                if (isNearMiddle(x, y, atX, atY, 0x60, 0x10)) {
                    if (i == self->chosen) {
                        worldChoiceClose(self);
                    } else {
                        soundMenuMove();
                        spriteMoveTo(self->cursor, 0xF0, self->lines[i].y);
                    }
                    self->chosen = i;
                }
            }
        } else {
            if (up && self->chosen > 0) {
                self->chosen--;
                soundMenuMove();
                spriteMoveTo(self->cursor, 0xF0, self->lines[self->chosen].y);
            } else if (down && self->chosen < self->count - 1) {
                self->chosen++;
                soundMenuMove();
                spriteMoveTo(self->cursor, 0xF0, self->lines[self->chosen].y);
            }
            if (self->keys.pressed & KEY_A) {
                worldChoiceClose(self);
            }
        }
        if (self->cursor != NULL) {
            spriteDrawAt(self->cursor, 0x10, self->lines[self->chosen].y, 1);
        }
        break;
    }
    case CHOICE_OUT:
        self->slide = fxStep(self->slide, FX_ONE, 0x333);
        worldChoicePlace(self);
        if (self->slide == FX_ONE) {
            self->stage = CHOICE_DONE;
            worldChoiceTake(self);
            racerSetSoundOn(PLAYER, TRUE);
            objectKill(self);
        }
        break;
    }
    spriteListDraw(self->sprites);
    freezeAdd(1, 0);
}

/* @implements ov1:020E58B0 ds worldChoiceTake
   leaves for what has been chosen; the level before a boss's third race shows once a film */
void worldChoiceTake(WorldChoice *self)
{
    s32 level = 0;
    HubPlayer *player;
    Vec *eye;
    void *camera;
    Vec at;
    Mtx43 view;

    switch (self->lines[self->chosen].choice) {
    case CHOOSE_RACE:
        level = trackGetScene(self->race, 0);
        gVehicle = trackGetFirstVehicle(self->race);
        break;
    case CHOOSE_SILVER:
        level = trackGetScene(self->race, 1);
        break;
    case CHOOSE_BOSS:
        gRaceKind = 1;
        level = worldGetBoss(gLevel);
        break;
    case CHOOSE_BOSS_2:
        gRaceKind = 2;
        level = worldGetBoss(gLevel);
        break;
    case CHOOSE_BOSS_3: {
        u32 seen;

        gRaceKind = 3;
        seen = 0;
        switch (gLevel) {
        case 0x79:
            seen = 0x400;
            break;
        case 0x7B:
            seen = 0x800;
            break;
        case 0x7A:
            seen = 0x1000;
            break;
        case 0x7C:
            seen = 0x2000;
            break;
        }
        if (!progressHasStory(PROGRESS, seen)) {
            switch (gLevel) {
            case 0x79:
                level = 0x9D;
                break;
            case 0x7B:
                level = 0xA0;
                break;
            case 0x7A:
                level = 0xA3;
                break;
            case 0x7C:
                level = 0xA6;
                break;
            }
        } else {
            level = worldGetBoss(gLevel);
        }
        break;
    }
    }
    hubLeaveTo(gScene, level, 0);
    player = PLAYER;
    player->hasVoice = 0;
    racerDriveTo(player, self->start);
    eye = &gCameras->pos;
    camera = objectNewTagged(0x94, 0x18);
    if (camera != NULL) {
        camera = objectCameraInit(camera, player, eye->x, eye->y, eye->z);
    }
    cameraControlChange(gCameras, camera, 2, 4, 0);
    cameraControlUpdate(gCameras, &at.x, &at.y, &at.z, &view);
    levelNameSay(level);
}

/* @implements ov1:020E5A3C ds worldChoiceSetRace */
void worldChoiceSetRace(WorldChoice *self, s32 race)
{
    self->race = race;
}

/* @implements ov1:020E5A44 ds worldChoiceSetStart */
void worldChoiceSetStart(WorldChoice *self, HubReturn *start)
{
    if (start != NULL) {
        if (self->start == NULL) {
            HubReturn *copy = (HubReturn *) objectNewTagged(sizeof(HubReturn), 0x1C);

            if (copy != NULL) {
                copy->next = 0;
            }
            self->start = copy;
        }
        *self->start = *start;
    } else if (self->start != NULL) {
        objectFree(self->start);
        self->start = NULL;
    }
}

/* @implements ov1:020E5AAC ds worldChoiceSetKind
   makes the lines of the menu */
void worldChoiceSetKind(WorldChoice *self, s32 kind)
{
    self->kind = kind;
    switch (self->kind) {
    case 1:
        self->lines[0].choice = CHOOSE_RACE;
        self->lines[0].plate = spriteListAddAt(self->sprites, 0x9CD, 0x9C7, 0, 0, 0);
        self->lines[0].text = spriteListAddTextAt(self->sprites, textGet(0x1346, 0), 2, 0, 0, 0);
        self->lines[0].y = 0x52;
        self->lines[1].choice = CHOOSE_SILVER;
        self->lines[1].plate = spriteListAddAt(self->sprites, 0x9CD, 0x9C7, 0, 0, 0);
        self->lines[1].text = spriteListAddTextAt(self->sprites, textGet(0x1347, 0), 2, 0, 0, 0);
        self->lines[1].y = 0x72;
        break;
    case 2:
        self->lines[0].choice = CHOOSE_BOSS;
        self->lines[0].plate = spriteListAddAt(self->sprites, 0x9CD, 0x9C7, 0, 0, 0);
        self->lines[0].text = spriteListAddTextAt(self->sprites, textGet(0x1348, 0), 2, 0, 0, 0);
        self->lines[0].y = 0x3E;
        self->lines[1].choice = CHOOSE_BOSS_2;
        self->lines[1].plate = spriteListAddAt(self->sprites, 0x9CD, 0x9C7, 0, 0, 0);
        self->lines[1].text = spriteListAddTextAt(self->sprites, textGet(0x1349, 0), 2, 0, 0, 0);
        self->lines[1].y = self->lines[0].y + 0x20;
        self->lines[2].choice = CHOOSE_BOSS_3;
        self->lines[2].plate = spriteListAddAt(self->sprites, 0x9CD, 0x9C7, 0, 0, 0);
        self->lines[2].text = spriteListAddTextAt(self->sprites, textGet(0x14CA, 0), 2, 0, 0, 0);
        self->lines[2].y = self->lines[1].y + 0x20;
        break;
    }
    self->count = 0;
    for (u32 i = 0; i < 3; i++) {
        if (self->lines[i].text != NULL) {
            self->count++;
        }
    }
}

}
