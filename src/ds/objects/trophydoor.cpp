/* trophydoor.cpp: the trophy statue of a world: it asks whether the trophy race is to begin, says why not, and shows the medal
   that was won there. */
#include "ds.h"
#include "nitro.h"
#include "hubobjects.h"

#define ASK_NEAR 0x9000                         /* squares of distances */
#define ASK_FAR 0x24000

enum { PAD_A = 1, PAD_B = 2, PAD_UP = 0x40, PAD_DOWN = 0x80 };

/* A medal over the statue: the disc of the world and behind it the metal. */
struct Medal : Modelled {
    Model back;                                 /* 184 */
    Mtx43 backMatrix;                           /* 1A8 */
    u8 ready;                                   /* 1D8 */
};

struct TextWindow : Thing {
    u8 pad48[0x75];
    u8 quick;                                   /* BD */
};

struct TrophyDoor : Talker {
    u8 pad21C[0x48];
    Collider collider;                          /* 264 */
    u8 asking;                                  /* 2A8 */
    u8 locked;                                  /* 2A9 */
    u8 done;                                    /* 2AA: gold is won already */
    u8 opening;                                 /* 2AB */
    u8 newMedal;                                /* 2AC */
    Medal *medal, *nextMedal;                   /* 2B0 */
    u8 choosing;                                /* 2B8: the question is still being written */
    TextWindow *window;                         /* 2BC */
    Input input;                                /* 2C0 */
    s32 f2D0;
    s32 timer;                                  /* 2D4 */
    Sprite *yesButton, *noButton;               /* 2D8 */
    Sprite *yesText, *noText;                   /* 2E0 */
    s32 slideX;                                 /* 2E8 */
    Sprite *leftCursor, *rightCursor;           /* 2EC */
    s32 selection;                              /* 2F4: 0 yes, 1 no */
    u8 yes, no;                                 /* 2F8 */
    u8 near;                                    /* 2FA */
};

extern "C" {
extern u8 vtTrophyDoor[];
extern u8 vtTrophyDoorPart[];
extern u8 vtMedal[];
extern u8 vtMedalPart[];
extern u8 gTrophyRace;                           /* back from a trophy race */

void spriteSetFlags(Sprite *sprite, s32 flags);
void spriteSetPriority(Sprite *sprite, s32 priority);
Sprite *spriteListAdd(Sprites *sprites, s32 frame, s32 palette, s32 screen);
Sprite *spriteListAddText(Sprites *sprites, u16 *text, s32 font, s32 screen);
void textSpriteCentreAt(Sprite *text, s32 x, s32 y);
u16 *textGet(s32 text, s32 a);
BOOL isNearMiddle(s32 x, s32 y, s32 centreX, s32 centreY, s32 halfWidth, s32 halfHeight);
BOOL touchRead(s32 *x, s32 *y);
void touchObjectStart(Talker *self);
void touchObjectMoveMarker(Talker *self);
void gameClearPoints(void);
s32 progressGetWorlds(void *progress);              /* the medals won, four bits to a world */
BOOL progressWorldIsDone(void *progress, s32 world);
void soundMenuMove(void);                       /* the sounds of the menus */
void soundMenuBack(void);
void soundMenuDenied(void);
void soundMenuOpen(void);
s32 trophyBegin(s32 level);                   /* begins the trophy race: its first level */
s32 trophyCupOfPlace(s32 level);
s32 trophyGetVehicle(void);                        /* its vehicle */
void trophySetMedals(s32 medals);
s32 trophyGetMedals(void);
s32 trophyCupMask(s32 world);
void textBoxClose(TextWindow *window);
void textBoxSetText(TextWindow *window, s32 text);
void textBoxLockKeys(TextWindow *window);
BOOL textBoxIsWritten(TextWindow *window);         /* all is written */
void textBoxSetQuick(TextWindow *window);

Medal *trophyDoorMakeMedal(TrophyDoor *self, s32 won);
void trophyDoorAsk(TrophyDoor *self);
void trophyDoorTalk(TrophyDoor *self);
void trophyDoorChoose(TrophyDoor *self);
void trophyDoorRemoveButtons(TrophyDoor *self);
void trophyDoorCloseWindow(TrophyDoor *self);
void medalSetModels(Medal *self, s32 metal, s32 disc, fx32 size);

/* @implements ov1:020EC7E8 ds trophyDoorInit */
void trophyDoorInit(TrophyDoor *self)
{
    self->medal = NULL;
    self->talkBox.x = 0x5000;
    self->talkBox.y = 0x5000;
    self->talkBox.z = 0x5000;
    touchObjectStart(self);
    self->rot.y = self->place->turned.angle;
    self->bubbleRadius = 0x2000;
    self->talkRange = 0x64000;
    modelLoad(&self->model, 0x4E4);
    touchObjectMakeMarker(self);
    self->showBubble(TRUE);
    s32 now = 0;
    s32 shown = 0;
    switch (gLevel) {
    case 0x79:
        now = progressGetWorlds(gameProgress) & 0xF;
        shown = trophyGetMedals() & 0xF;
        break;
    case 0x7A:
        now = progressGetWorlds(gameProgress) & 0xF00;
        shown = trophyGetMedals() & 0xF00;
        break;
    case 0x7B:
        now = progressGetWorlds(gameProgress) & 0xF0;
        shown = trophyGetMedals() & 0xF0;
        break;
    case 0x7C:
        now = progressGetWorlds(gameProgress) & 0xF000;
        shown = trophyGetMedals() & 0xF000;
        break;
    case 0x7D:
        now = progressGetWorlds(gameProgress) & 0xF0000;
        shown = trophyGetMedals() & 0xF0000;
        break;
    }
    if (gTrophyRace) {
        if (now != shown)
            self->newMedal = 1;
        gTrophyRace = 0;
    } else {
        shown = now;
    }
    if (shown)
        self->medal = trophyDoorMakeMedal(self, shown);
    if (now) {
        self->nextMedal = trophyDoorMakeMedal(self, now);
        sceneItemHide(&self->nextMedal->vt2, TRUE);
    }
    self->yesButton = NULL;
    self->noButton = NULL;
    self->yesText = NULL;
    self->noText = NULL;
    self->leftCursor = NULL;
    self->rightCursor = NULL;
    self->yes = 0;
    self->no = 0;
    self->selection = 1;
    s32 gold = trophyCupMask(trophyCupOfPlace(gLevel)) & 0x88888;
    if (progressWorldIs(gameProgress, gold)) {
        self->done = 1;
        self->showBubble(FALSE);
    } else {
        self->done = 0;
    }
    placedGetMtx(self, &self->matrix);
    self->asking = 0;
    self->locked = 0;
    self->opening = 0;
    self->near = 0;
    objectSetBody(self, &self->collider, 0xB, 0x1CCD);
    colliderPlace(&self->collider, &self->pos);
    self->collider.flags &= ~2;
    colliderListAdd(gColliders, &self->collider);
}

/* @implements ov1:020ECA04 ds trophyDoorMakeMedal */
Medal *trophyDoorMakeMedal(TrophyDoor *self, s32 won)
{
    s32 metal, disc;
    fx32 size;

    if (won & 0x88888) {
        metal = 0x685;
        size = 0x1000;
    } else if (won & 0x44444) {
        metal = 0x686;
        size = 0xB33;
    } else if (won & 0x22222) {
        metal = 0x684;
        size = 0x800;
    } else if (won & 0x11111) {
        metal = 0x687;
        size = 0x59A;
    } else {
        return NULL;
    }
    if (won & 0xF)
        disc = 0x681;
    else if (won & 0xF00)
        disc = 0x67F;
    else if (won & 0xF0)
        disc = 0x682;
    else if (won & 0xF000)
        disc = 0x680;
    else if (won & 0xF0000)
        disc = 0x683;
    else
        return NULL;
    Medal *medal = (Medal *) objectListMakeOwn(gObjects, 0x10B, 4, self->pos.x, self->pos.y + 0xD37, self->pos.z);
    medal->rot.y = self->rot.y;
    medalSetModels(medal, metal, disc, size);
    return medal;
}

/* @implements ov1:020ECAEC ds trophyDoorChosen */
void trophyDoorChosen(TrophyDoor *self)
{
    if (!freezeIsOn())
        trophyDoorAsk(self);
}

/* @implements ov1:020ECB00 ds trophyDoorSetBubble */
void trophyDoorSetBubble(TrophyDoor *self)
{
    self->bubbleRadius = 0x2000;
    self->bubbleHeight = 0x4CD;
}

/* @implements ov1:020ECB18 ds trophyDoorAsk
   the trophy race is open when the world is done; then the player is stopped and asked */
void trophyDoorAsk(TrophyDoor *self)
{
    s32 world;
    switch (gLevel) {
    case 0x79:
        world = 0;
        break;
    case 0x7A:
        world = 1;
        break;
    case 0x7B:
        world = 2;
        break;
    case 0x7C:
        world = 3;
        break;
    case 0x7D:
        world = 4;
        break;
    default:
        world = 0;
        break;
    }
    if (!self->asking && !self->locked && !self->window && !self->yes) {
        if (progressWorldIsDone(gameProgress, world)) {
            if (!self->done) {
                self->asking = 1;
                self->selection = 1;
                DRIVER(gRacers)->stop();
                pauseSetEnabled(FALSE);
            } else {
                self->locked = 1;
            }
        } else {
            self->locked = 1;
        }
        self->opening = 1;
        self->near = 1;
        self->showBubble(FALSE);
        if (self->locked)
            soundMenuDenied();
    }
}

/* @implements ov1:020ECBEC ds trophyDoorUpdate
   a medal that was just won replaces the old one after a moment, with a burst of light */
void trophyDoorUpdate(TrophyDoor *self)
{
    if (objectIsNewState(self))
        self->timer = 0;
    self->timer++;
    if (!self->done && !self->window && !self->yes) {
        touchObjectCheck(self, FALSE);
        touchObjectMoveMarker(self);
    } else {
        self->showBubble(FALSE);
    }
    if (self->newMedal && self->timer == 0x46) {
        if (self->medal) {
            objectKill(self->medal);
            self->medal = NULL;
        }
        self->medal = self->nextMedal;
        if (self->medal)
            sceneItemHide(&self->medal->vt2, FALSE);
        self->nextMedal = NULL;
        objectListMakeOwn(gObjects, 0x38, 4, self->pos.x, self->pos.y + 0x1000, self->pos.z);
        soundPlaySimple(0x23, FX_ONE, 3, 0);
    }
    if (vecDistanceSquared(&self->pos, &gRacers->pos) < ASK_NEAR && !self->near)
        trophyDoorAsk(self);
    trophyDoorTalk(self);
}

/* @implements ov1:020ECCF0 ds trophyDoorTalk */
void trophyDoorTalk(TrophyDoor *self)
{
    if (self->asking || self->locked) {
        if (self->opening) {
            self->opening = 0;
            self->choosing = 1;
            self->window = (TextWindow *) objectListMakeOwn(gObjects, 0xEE, 1, 0, 0, 0);
            if (self->asking) {
                padAddUser(gPad, &self->input, 3);
                self->input.mask = 0x2FFE;
                textBoxSetText(self->window, 0xE8F);
                self->window->quick = 1;
                if (self->asking) {
                    self->yesButton = spriteListAdd(gSprites, 0x9C9, 0x9C7, 0);
                    self->noButton = spriteListAdd(gSprites, 0x9C9, 0x9C7, 0);
                    self->yesText = spriteListAddText(gSprites, textGet(0x81F, 0), 2, 0);
                    self->noText = spriteListAddText(gSprites, textGet(0x820, 0), 2, 0);
                    self->slideX = -0x80;
                    self->leftCursor = spriteListAdd(gSprites, 0xD0C, 0xD0A, 0);
                    spriteSetFlags(self->leftCursor, 1);
                    spriteSetPriority(self->leftCursor, 0);
                    self->rightCursor = spriteListAdd(gSprites, 0xD0C, 0xD0A, 0);
                    spriteSetPriority(self->rightCursor, 0);
                    trophyDoorChoose(self);
                }
            } else {
                if (self->done)
                    textBoxSetText(self->window, 0x12A5);
                else
                    textBoxSetText(self->window, 0x5A2);
                textBoxSetQuick(self->window);
                textBoxLockKeys(self->window);
                self->locked = 0;
            }
            G2x_SetBlendAlpha_(0x04000050, 0, 0xF, 8, 8);
            G2x_SetBlendAlpha_(0x04001050, 1, 0x1E, 8, 8);
            return;
        }
        if (self->asking) {
            DRIVER(gRacers)->stop();
            trophyDoorChoose(self);
            if (!self->choosing) {
                if (self->yes) {
                    if (self->asking) {
                        World *world = gScene;
                        s32 level = trophyBegin(gLevel);
                        gameClearPoints();
                        trophySetMedals(progressGetWorlds(gameProgress));
                        gVehicle = trophyGetVehicle();
                        hubLeaveTo(world, level, 0);
                        gTrophyRace = 1;
                    }
                    textBoxClose(self->window);
                    self->asking = 0;
                    pauseSetEnabled(TRUE);
                    trophyDoorRemoveButtons(self);
                    trophyDoorCloseWindow(self);
                } else if (self->no) {
                    self->asking = 0;
                    self->locked = 0;
                    pauseSetEnabled(TRUE);
                    trophyDoorRemoveButtons(self);
                    trophyDoorCloseWindow(self);
                }
            }
        }
        if (!self->window || textBoxIsWritten(self->window)) {
            self->choosing = 0;
            if (self->asking)
                self->input.mask = 0x2FFF;
        }
    } else if (vecDistanceSquared(&self->pos, &gRacers->pos) > ASK_FAR) {
        self->near = 0;
        trophyDoorCloseWindow(self);
    }
}

/* @implements ov1:020ECFD8 ds trophyDoorChoose
   yes and no slide in from the left; the pen or the buttons take one */
void trophyDoorChoose(TrophyDoor *self)
{
    s32 x, y;

    self->yes = 0;
    self->no = 0;
    if (self->slideX < 0x80) {
        self->slideX += 0xA;
        if (self->slideX > 0x80)
            self->slideX = 0x80;
    }
    spriteMoveTo(self->yesButton, self->slideX, 0x4C);
    spriteMoveTo(self->noButton, self->slideX, 0x74);
    textSpriteCentreAt(self->yesText, self->slideX, 0x4E);
    textSpriteCentreAt(self->noText, self->slideX, 0x76);
    s32 row = (self->selection == 0 ? 0x4C : 0x74) + 4;
    spriteMoveTo(self->leftCursor, self->slideX - 0x32, row);
    spriteMoveTo(self->rightCursor, self->slideX + 0x32, row);
    if (touchIsPressed()) {
        touchRead(&x, &y);
        if (isNearMiddle(x, y, self->slideX, 0x4C, 0x20, 0x10)) {
            if (self->selection == 0) {
                soundMenuOpen();
                self->yes = 1;
            } else {
                soundMenuMove();
                self->selection = 0;
            }
        } else if (isNearMiddle(x, y, self->slideX, 0x74, 0x20, 0x10)) {
            if (self->selection == 1) {
                soundMenuBack();
                self->no = 1;
            } else {
                soundMenuMove();
                self->selection = 1;
            }
        }
    }
    padReadUser(gPad, &self->input);
    if (self->input.pressed & PAD_A) {
        if (self->selection == 0) {
            soundMenuOpen();
            self->yes = 1;
        } else {
            soundMenuBack();
            self->no = 1;
        }
    } else if (self->input.pressed & PAD_B) {
        soundMenuBack();
        self->no = 1;
    }
    if ((self->input.pressed & PAD_DOWN) && self->selection == 0) {
        soundMenuMove();
        self->selection = 1;
    }
    if ((self->input.pressed & PAD_UP) && self->selection == 1) {
        soundMenuMove();
        self->selection = 0;
    }
}

/* @implements ov1:020ED1C4 ds trophyDoorRemoveButtons */
void trophyDoorRemoveButtons(TrophyDoor *self)
{
    if (!self->yes && padHasUser(gPad, &self->input))
        padRemoveUser(gPad, &self->input);
    if (self->yesButton) {
        self->yesButton->destroy();
        self->yesButton = NULL;
    }
    if (self->noButton) {
        self->noButton->destroy();
        self->noButton = NULL;
    }
    if (self->yesText) {
        self->yesText->destroy();
        self->yesText = NULL;
    }
    if (self->noText) {
        self->noText->destroy();
        self->noText = NULL;
    }
    if (self->leftCursor) {
        self->leftCursor->destroy();
        self->leftCursor = NULL;
    }
    if (self->rightCursor) {
        self->rightCursor->destroy();
        self->rightCursor = NULL;
    }
}

/* @implements ov1:020ED284 ds trophyDoorCloseWindow */
void trophyDoorCloseWindow(TrophyDoor *self)
{
    if (self->window) {
        objectKill(self->window);
        self->window = NULL;
    }
}

/* @implements ov1:020ED2A0 ds trophyDoorDraw */
void trophyDoorDraw(TrophyDoor *self, void *view)
{
    modelObjectDraw(self, view);
}

/* @implements ov1:020ED2A8 ds trophyDoorDestroy */
TrophyDoor *trophyDoorDestroy(TrophyDoor *self)
{
    *(void **) self = vtTrophyDoor;
    self->vt2 = vtTrophyDoorPart;
    if (self->window) {
        objectKill(self->window);
        self->window = NULL;
    }
    if (padHasUser(gPad, &self->input))
        padRemoveUser(gPad, &self->input);
    colliderListTake(gColliders, &self->collider);
    modelDestroy(&self->model);
    touchObjectDestroy2(self);
    return self;
}

/* @implements ov1:020ED318 ds trophyDoorDelete */
TrophyDoor *trophyDoorDelete(TrophyDoor *self)
{
    *(void **) self = vtTrophyDoor;
    self->vt2 = vtTrophyDoorPart;
    if (self->window) {
        objectKill(self->window);
        self->window = NULL;
    }
    if (padHasUser(gPad, &self->input))
        padRemoveUser(gPad, &self->input);
    colliderListTake(gColliders, &self->collider);
    modelDestroy(&self->model);
    touchObjectDestroy2(self);
    objectFree(self);
    return self;
}

/* @implements ov1:020ED38C ds trophyDoorPartDraw */
asm void trophyDoorPartDraw(void)
{
    push {r2}
    ldr r2, =0xFFFFFFB8
    add r0, r2, r0
    pop {r2}
    mov r12, r2
    ldr r2, =trophyDoorDraw
    push {r2}
    mov r2, r12
    pop {pc}
}

/* @implements ov1:020ED3A8 ds medalInit */
void medalInit(Medal *self)
{
    self->ready = 0;
    placedSetScale(self, 0x19A, 0x19A, 0x19A);
    self->pos.y += 0x466;
    solidObjectSetBox(self, &self->pos, 0x1000, 0x1000, 0x1000);
}

/* @implements ov1:020ED3E4 ds medalSetModels */
void medalSetModels(Medal *self, s32 metal, s32 disc, fx32 size)
{
    modelLoad(&self->back, metal);
    modelLoad(&self->model, disc);
    fx32 old = self->scale.x;
    size = FX_MulFunc(size, old);
    placedSetScale(self, size, size, size);
    placedGetMtx(self, &self->matrix);
    placedSetScale(self, old, old, old);
    placedGetMtx(self, &self->backMatrix);
    self->ready = 1;
}

/* @implements ov1:020ED444 ds medalUpdate */
void medalUpdate(Medal *self)
{
}

/* @implements ov1:020ED448 ds medalDraw */
void medalDraw(Medal *self, void *view)
{
    DrawState state;

    modelObjectDraw(self, view);
    drawListBegin(&state);
    modelBegin(&self->back, (u8 *) view + 0xC, &self->backMatrix, &state);
    modelFinish(&self->back, &state);
    drawListEnd(&state);
}

/* @implements ov1:020ED484 ds medalDestroy */
Medal *medalDestroy(Medal *self)
{
    *(void **) self = vtMedal;
    self->vt2 = vtMedalPart;
    if (self->ready) {
        modelDestroy(&self->model);
        modelDestroy(&self->back);
    }
    solidObjectDestroy2(self);
    return self;
}

/* @implements ov1:020ED4C0 ds medalDelete */
Medal *medalDelete(Medal *self)
{
    *(void **) self = vtMedal;
    self->vt2 = vtMedalPart;
    if (self->ready) {
        modelDestroy(&self->model);
        modelDestroy(&self->back);
    }
    solidObjectDestroy2(self);
    objectFree(self);
    return self;
}

/* @implements ov1:020ED500 ds medalPartDraw */
asm void medalPartDraw(void)
{
    push {r2}
    ldr r2, =0xFFFFFFB8
    add r0, r2, r0
    pop {r2}
    mov r12, r2
    ldr r2, =medalDraw
    push {r2}
    mov r2, r12
    pop {pc}
}
}
