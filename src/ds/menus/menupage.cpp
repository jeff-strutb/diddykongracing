/* menupage.cpp: a menu screen from its beginning to its end: it fades in, its things slide in, it is worked with, the
   things slide out and it fades away. Its state is one of its own functions, called once in a frame. Below it is the
   screen of several pages, which slides or fades from one page to the next. */
#include "ds.h"
#include "nitro.h"
#include "menupage.h"

extern "C" {

#define REG_DISPCNT (*(volatile u32 *) 0x4000000)
#define REG_BG0CNT (*(volatile u16 *) 0x4000008)
#define REG_DISP3DCNT (*(volatile u16 *) 0x4000060)
#define REG_SWAP_BUFFERS (*(volatile u32 *) 0x4000540)
#define REG_VIEWPORT (*(volatile u32 *) 0x4000580)
#define REG_DISPCNT_SUB (*(volatile u32 *) 0x4001000)

typedef struct { u8 pad00[0x11]; u8 height; } MenuFont;

/* A text cut into lines. */
typedef struct { u16 *text; } TextLines;

extern const void *const vtMenuListeners[];                 /* MenuListeners */
extern const void *const vtMenuPage[];                 /* MenuPage */
extern const void *const vtMenuPages[];                 /* MenuPages */
extern const MenuState __ptmf_null;                      /* no state */
extern const MenuState menuPagesToFadeOut;                      /* fadeOut */
extern const MenuState menuPagesToSlideIn;                      /* slideIn */
extern const MenuState menuPagesToPageOut;                      /* pageOut */
extern const MenuState menuPageToFadeIn;                      /* fadeIn */
extern const MenuState menuPageToControl;                      /* control */
extern const MenuState menuPageToFadeOut;                      /* fadeOut */
extern const MenuState menuPageToStart;                      /* start */
extern const MenuState menuPageToSlideIn;                      /* slideIn */
extern const MenuState menuPagesNextSlideIn;                      /* slideIn */
extern const MenuState menuPagesToPageIn;                      /* pageIn */
extern u32 GXi_DmaId;
extern u8 gameOptions;                                   /* the way of blending the sound of the sky */
extern void *gCameras;                                /* the cameras */
extern void *gSprites;                                /* the sprites */
extern void *gObjects;                                /* the objects */
extern void *gSetups;                                /* the particles */
extern s32 gLevel;                                  /* the place */
extern void *gNodes;                                /* who listens to touches */
extern MenuScene *gGround;                           /* the scene */
extern u8 gPad[];                                 /* who reads the pad */

void gameModeBeginPicture(MenuPage *self);
void cameraControlInit(void *cameras);
void cameraControlDestroy(void *cameras);
void cameraControlUpdate(void *cameras, s32 *a, s32 *b, s32 *c, void *d);
void objectKill(void *object);
void spawnerInit(void *particles);
void spawnerDestroy(void *particles);
void objectListInit(void *objects);
void objectListDestroy(void *objects);
void objectListUpdate(void *objects, void *particles);
void *objectListMakeOwn(void *objects, s32 kind, s32 flags, fx32 x, fx32 y, fx32 z);
void objectListEmpty(void *objects);
void spriteListInit(void *sprites);
void spriteListDestroy(void *sprites);
void spriteListDraw(void *sprites);
void spriteListRemoveAll(void *sprites, s32 all);
void spriteListRedraw(void *sprites);
void spriteListSetOrder(void *sprites, Sprite *sprite, s32 depth, s32 layer);
void objSetPriority(s32 a);
void objSwapLists(void);
void objListsInit(s32 a);
void objListsEnd(void);
void objListFinish(void);
void objListFinishSub(void);
BOOL objSharedScreens(void);
void objLoadMain(void);
void objLoadSub(void);
void objLoadSubOnMain(void);
s32 objGetPriority(void);
MenuFont *fontGet(s32 font);
TextLines *gameTextInit(TextLines *self, u16 *text);
void gameTextDestroy(TextLines *self);
BOOL gameTextCut(TextLines *self, s32 width, s32 font, u16 *rest);
s32 gameTextLength(TextLines *self);
u16 *textGet(s32 text, s32 a);
void touchInit(void);
void touchClear(void);
BOOL touchRead(s32 *x, s32 *y);
BOOL touchIsPressed(void);
void vramInit(void);
void vramEnd(void);
void vramSetBanks(s32 use, s32 banks);
void vramMakeHeap(s32 use, s32 a);
void listenerBucketTake(MenuListenerList *self, void *listener);
void padAddUser(void *readers, MenuPad *pad, s32 players);
void padRemoveUser(void *readers, MenuPad *pad);
void padReadUser(void *readers, MenuPad *pad);
void drawBudgetNextFrame(void);
void soundUpdate(void);
void soundRunDriver(void);
void musicInit(s32 a);
void musicStart(s32 music, s32 blend, s32 frames);
void musicStop(s32 frames);
void musicUpdate(void);
BOOL musicIsOver(void);
void soundEffectsInit(void);
void soundEffectsUpdate(void);
void *objectNew(u32 size);
void *arrayNew(u32 size);
void objectFree(void *p);
void arrayFree(void *p);
void gameSetCourse(MenuScene *scene);
void gameSetNextScene(s32 place);
void gameSceneInit(MenuPage *self);
void gameSceneDestroyBase(MenuPage *self);
void gameSceneStartWipe(MenuPage *self, s32 a, s32 b, BOOL c, s32 d);
void gameSceneMoveWipe(MenuPage *self);
BOOL gameSceneIsWiping(MenuPage *self);
BOOL gameSceneIsFading(MenuPage *self);
void gameSceneFade(MenuPage *self);
void gameSceneFadeInSub(MenuPage *self, s32 a);
void gameSceneFadeOutSub(MenuPage *self, s32 a);
void gameSceneFadeInMain(MenuPage *self, s32 a);
void gameSceneFadeOutMain(MenuPage *self, s32 a);
Level *sceneGetData(s32 place);
void placedSetPos(void *self, fx32 x, fx32 y, fx32 z);

BOOL glideStep(Glide *self);
void glideInit(Glide *self);
void menuButtonSetProgress(MenuButton *self, fx32 *progress);
void menuIconSetPicture(MenuIcon *self, s32 frame, s32 palette, s32 screen);
void menuLabelSetText(MenuLabel *self, u16 *text, s32 flags, s32 font);
void slideSet(Slide *self, s32 direction, fx32 start, s32 speed);

MenuPage *menuPageDestroyBase(MenuPage *self);
void menuPageAddTitle(MenuPage *self, s32 text, s32 direction, s32 font);
void menuPageAddTitleAt(MenuPage *self, s32 x, s32 y, s32 text, s32 direction, s32 font);
void menuPageNoteState(MenuPage *self);
void menuPageSetState(MenuPage *self, MenuState state);
void menuPageSlideOut(MenuPage *self);
void menuPageStart(MenuPage *self);
void menuPagesTurn(MenuPages *self);
MenuListeners *menuListenersInit(MenuListeners *self);
MenuListeners *menuListenersDestroy(MenuListeners *self);
MenuListenerList *menuListenerListInit(MenuListenerList *self);
MenuListenerList *menuListenerListDestroy(MenuListenerList *self);
void menuListenerListClear(MenuListenerList *self);

/* @implements main:02044BDC ds menuPageInit */
MenuPage *menuPageInit(MenuPage *self)
{
    gameSceneInit(self);
    *(const void **) self = vtMenuPage;
    spriteListInit(self->sprites);
    objectListInit(self->objects);
    menuListenersInit(&self->listeners);
    spawnerInit(self->particles);
    self->pad.prev = 0;
    self->pad.next = 0;
    self->pad.pressed = 0;
    self->pad.held = 0;
    self->pad.mask = 0x2FFF;
    cameraControlInit(self->cameras);
    glideInit(&self->out);
    self->level = sceneGetData(gLevel);
    self->out.target = 0;
    self->out.value = 0x80000;
    gObjects = self->objects;
    gSetups = self->particles;
    gCameras = self->cameras;
    gNodes = &self->listeners;
    self->title = NULL;
    self->subtitle = NULL;
    self->back = NULL;
    self->waitFrame = self->frameCount;
    self->next = gLevel;
    self->lastState = __ptmf_null;
    menuPageSetState(self, menuPageToStart);
    padAddUser(gPad, &self->pad, 7);
    self->pad.mask = 0x2FFF;
    self->frameCount = 0;
    musicStart(self->level->music, gameOptions, 0x1E);
    soundEffectsInit();
    return self;
}

/* @implements main:02044D14 ds menuPageOpen */
void menuPageOpen(MenuPage *self)
{
    self->start();
}

/* @implements main:02044D20 ds menuPageClose */
void menuPageClose(MenuPage *self)
{
    objectListEmpty(self->objects);
    spriteListRemoveAll(self->sprites, 1);
}

/* @implements main:02044D38 ds menuPageDestroy */
MenuPage *menuPageDestroy(MenuPage *self)
{
    *(const void **) self = vtMenuPage;
    padRemoveUser(gPad, &self->pad);
    touchClear();
    objListsEnd();
    vramEnd();
    gameSetCourse(NULL);
    musicInit(0);
    cameraControlDestroy(self->cameras);
    spawnerDestroy(self->particles);
    menuListenersDestroy(&self->listeners);
    objectListDestroy(self->objects);
    spriteListDestroy(self->sprites);
    gameSceneDestroyBase(self);
    return self;
}

/* @implements main:02044DA4 ds menuPageDelete */
MenuPage *menuPageDelete(MenuPage *self)
{
    *(const void **) self = vtMenuPage;
    padRemoveUser(gPad, &self->pad);
    touchClear();
    objListsEnd();
    vramEnd();
    gameSetCourse(NULL);
    musicInit(0);
    cameraControlDestroy(self->cameras);
    spawnerDestroy(self->particles);
    menuListenersDestroy(&self->listeners);
    objectListDestroy(self->objects);
    spriteListDestroy(self->sprites);
    gameSceneDestroyBase(self);
    objectFree(self);
    return self;
}

/* @implements main:02044E14 ds menuPageDestroyBase */
MenuPage *menuPageDestroyBase(MenuPage *self)
{
    *(const void **) self = vtMenuPage;
    padRemoveUser(gPad, &self->pad);
    touchClear();
    objListsEnd();
    vramEnd();
    gameSetCourse(NULL);
    musicInit(0);
    cameraControlDestroy(self->cameras);
    spawnerDestroy(self->particles);
    menuListenersDestroy(&self->listeners);
    objectListDestroy(self->objects);
    spriteListDestroy(self->sprites);
    gameSceneDestroyBase(self);
    return self;
}

/* G3X_SetShading, G3X_AntiAlias and G3X_AlphaBlend as the SDK has them, as functions: a macro takes its constants in
   another order */
static inline void screenSetShading(s32 mode)
{
    REG_DISP3DCNT = (u16) ((REG_DISP3DCNT & ~0x3002) | (mode << 1));
}

static inline void screenSetAntiAlias(BOOL on)
{
    if (on) {
        REG_DISP3DCNT = (u16) ((REG_DISP3DCNT & ~0x3000) | 0x10);
    } else {
        REG_DISP3DCNT = (u16) (REG_DISP3DCNT & ~0x3010);
    }
}

static inline void screenSetAlphaBlend(BOOL on)
{
    if (on) {
        REG_DISP3DCNT = (u16) ((REG_DISP3DCNT & ~0x3000) | 8);
    } else {
        REG_DISP3DCNT = (u16) (REG_DISP3DCNT & ~0x3008);
    }
}

/* @implements main:02044E80 ds menuPageSetScreens
   Shares out the video memory and sets both screens to their kind of display. */
void menuPageSetScreens(MenuPage *self)
{
    vramInit();
    vramSetBanks(0, 2);
    vramMakeHeap(0, 0xA);
    vramSetBanks(4, 1);
    vramMakeHeap(4, 4);
    vramSetBanks(1, 0x20);
    vramMakeHeap(1, 4);
    vramSetBanks(7, 0x40);
    vramMakeHeap(7, 9);
    vramSetBanks(5, 0x100);
    vramMakeHeap(5, 4);
    objListsInit(1);
    objSetPriority(0);
    GX_SetGraphicsMode(1, 5, 1);
    REG_BG0CNT = (REG_BG0CNT & ~3) | 2;
    REG_DISPCNT = (REG_DISPCNT & ~0x1F00) | 0x1300;
    REG_SWAP_BUFFERS = 2;
    screenSetShading(0);
    screenSetAntiAlias(TRUE);
    screenSetAlphaBlend(TRUE);
    G3X_SetClearColor(0, 0, 0x7FFF, 0x3F, FALSE);
    REG_VIEWPORT = 0xBFFF0000;
    GXS_SetGraphicsMode(5);
    REG_DISPCNT_SUB = (REG_DISPCNT_SUB & ~0x1F00) | 0x1300;
}

/* @implements main:02044F84 ds menuPageVBlank
   What has to be sent to the screens between two pictures. When both screens show the scene they take turns. */
void menuPageVBlank(MenuPage *self)
{
    if (gGround == self->scene && gGround != NULL) {
        self->scene->vblank(self->frameCount);
    }
    if (objSharedScreens()) {
        u32 dma = GXi_DmaId;

        GX_SetDefaultDMA(-1);
        if (self->frameCount & 1) {
            objLoadMain();
        } else {
            objLoadSubOnMain();
        }
        GX_SetDefaultDMA(dma);
    }
    self->frameCount++;
    gameModeBeginPicture(self);
}

/* @implements main:02044FE4 ds menuPageSetScene */
void menuPageSetScene(MenuPage *self, MenuScene *scene)
{
    scene->open(0);
    gameSetCourse(scene);
    self->scene = scene;
}

/* @implements main:02045004 ds menuPageAddTitle */
void menuPageAddTitle(MenuPage *self, s32 text, s32 direction, s32 font)
{
    menuPageAddTitleAt(self, 0x80, 0x60, text, direction, font);
}

/* @implements main:0204501C ds menuPageAddTitleAt
   Puts a title round a point; one that is wider than 0xE6 dots takes two lines. */
void menuPageAddTitleAt(MenuPage *self, s32 x, s32 y, s32 text, s32 direction, s32 font)
{
    MenuFont *letters = fontGet(4);
    TextLines *lines;
    u16 *rest;

    self->title = (MenuLabel *) objectListMakeOwn(self->objects, 0x129, 4, x << 12, y << 12, 0);
    self->title->progress = &self->out.value;
    slideSet(&self->title->slide, direction, 0, 0x2000);
    lines = (TextLines *) objectNew(sizeof(TextLines));
    if (lines != NULL) {
        lines = gameTextInit(lines, textGet(text, 0));
    }
    rest = (u16 *) arrayNew(gameTextLength(lines) * 2);
    if (gameTextCut(lines, 0xE6, 4, rest)) {
        MenuLabel *second;

        y += (u32) letters->height >> 1;
        second = (MenuLabel *) objectListMakeOwn(self->objects, 0x129, 4, x << 12, y << 12, 0);
        slideSet(&second->slide, direction, 0, 0x2000);
        second->align = 0;
        second->progress = &self->out.value;
        menuLabelSetText(second, rest, 4, font);
        self->subtitle = second;
        y -= letters->height;
    }
    placedSetPos(self->title, x << 12, y << 12, 0);
    menuLabelSetText(self->title, lines->text, 4, font);
    arrayFree(rest);
    if (lines != NULL) {
        gameTextDestroy(lines);
        objectFree(lines);
    }
}

/* @implements main:0204512C ds menuPageAddBack
   Puts the button that goes back in the upper right corner. */
void menuPageAddBack(MenuPage *self, s32 screen)
{
    MenuIcon *back = (MenuIcon *) objectListMakeOwn(self->objects, 0x127, 4, 0xF0000, 0x10000, 0);

    back->progress = &self->out.value;
    slideSet(&back->slide, 2, 0, 0x800);
    menuIconSetPicture(back, 0x14A, 0x149, screen);
    self->back = back;
}

/* @implements main:02045188 ds menuPageGetTouch
   Whether the screen is touched or any button has gone down. */
BOOL menuPageGetTouch(MenuPage *self, s32 *x, s32 *y)
{
    if (touchRead(x, y) || (self->pad.pressed & 0x2FFF)) {
        return TRUE;
    }
    return FALSE;
}

/* @implements main:020451B0 ds menuPageIsBack
   Whether the player wants to go back, with the pen or with button B. */
BOOL menuPageIsBack(MenuPage *self, s32 x, s32 y)
{
    MenuIcon *back;

    if ((touchIsPressed() && (back = self->back) != NULL && x > (back->pos.x >> 12) - 12 && x < (back->pos.x >> 12) + 12
         && y > (back->pos.y >> 12) - 10 && y < (back->pos.y >> 12) + 14) || (self->pad.pressed & 2)) {
        return TRUE;
    }
    return FALSE;
}

/* @implements main:02045204 ds menuPageNoteState
   Marks whether this is the first frame of a state. */
void menuPageNoteState(MenuPage *self)
{
    if (self->lastState != self->state) {
        self->entered = TRUE;
        self->lastState = self->state;
    } else {
        self->entered = FALSE;
    }
}

/* @implements main:02045264 ds menuPageFrame
   One picture: waits for the screen, runs the state, the objects and the sound, and draws the scene. */
void menuPageFrame(MenuPage *self)
{
    menuPageNoteState(self);
    if (self->frameCount & 1) {
        OS_WaitVBlankIntr();
    }
    OS_WaitVBlankIntr();
    self->afterVBlank();
    drawBudgetNextFrame();
    self->waitFrame = self->frameCount;
    gameSceneFade(self);
    if (!objSharedScreens()) {
        objLoadMain();
        objLoadSub();
    }
    soundUpdate();
    musicUpdate();
    soundEffectsUpdate();
    padReadUser(gPad, &self->pad);
    (self->*self->state)();
    objectListUpdate(self->objects, self->particles);
    if (objSharedScreens()) {
        spriteListRedraw(self->sprites);
        spriteListDraw(self->sprites);
        objListFinish();
        objListFinishSub();
        objSwapLists();
    } else {
        spriteListDraw(self->sprites);
        objListFinish();
        objListFinishSub();
    }
    if (gGround == self->scene && gGround != NULL) {
        cameraControlUpdate(gCameras, &self->viewA, &self->viewB, &self->viewC, self->viewD);
        self->scene->draw(self->viewA, self->viewB, self->viewC, self->viewD);
    }
    soundRunDriver();
    if (self->frameCount == self->waitFrame) {
        OS_WaitVBlankIntr();
    }
}

/* @implements main:02045398 ds menuPageSetState */
void menuPageSetState(MenuPage *self, MenuState state)
{
    self->state = state;
}

/* @implements main:020453AC ds menuPageStart */
void menuPageStart(MenuPage *self)
{
    self->setScreens();
    gSprites = self->sprites;
    touchInit();
    menuPageSetState(self, menuPageToFadeIn);
}

/* @implements main:020453D8 ds menuPageFadeIn */
void menuPageFadeIn(MenuPage *self)
{
    if (self->entered) {
        if (self->smoothFade) {
            gameSceneFadeInSub(self, 0);
            gameSceneFadeInMain(self, 0);
            return;
        }
        gameSceneStartWipe(self, 1, 1, objSharedScreens(), 0);
        return;
    }
    if (self->smoothFade) {
        gameSceneFade(self);
    } else {
        gameSceneMoveWipe(self);
    }
    if ((self->smoothFade && !gameSceneIsFading(self)) || (!self->smoothFade && !gameSceneIsWiping(self))) {
        menuPageSetState(self, menuPageToSlideIn);
    }
}

/* @implements main:02045468 ds menuPageSlideIn */
void menuPageSlideIn(MenuPage *self)
{
    if (self->entered) {
        self->out.value = 0x80000;
        self->out.target = 0;
    }
    if (glideStep(&self->out)) {
        menuPageSetState(self, menuPageToControl);
    }
}

/* @implements main:020454A4 ds menuPageControl */
void menuPageControl(MenuPage *self)
{
}

/* @implements main:020454A8 ds menuPageAfterVBlank */
void menuPageAfterVBlank(MenuPage *self)
{
}

/* @implements main:020454AC ds menuPageSlideOut */
void menuPageSlideOut(MenuPage *self)
{
    if (self->entered) {
        self->out.target = 0x80000;
    }
    if (glideStep(&self->out) && self->next != gLevel) {
        menuPageSetState(self, menuPageToFadeOut);
    }
}

/* @implements main:020454F4 ds menuPageFadeOut
   Goes on to the next screen when the picture and the music are gone. */
void menuPageFadeOut(MenuPage *self)
{
    if (self->entered) {
        musicStop(0x1E);
        if (self->smoothFade) {
            gameSceneFadeOutSub(self, 0);
            gameSceneFadeOutMain(self, 0);
            return;
        }
        gameSceneStartWipe(self, 1, 0, objSharedScreens(), 0);
        return;
    }
    if (self->smoothFade) {
        gameSceneFade(self);
    } else {
        gameSceneMoveWipe(self);
    }
    if ((self->smoothFade && !gameSceneIsFading(self)) || (!self->smoothFade && !gameSceneIsWiping(self))) {
        if (self->subtitle != NULL) {
            objectKill(self->subtitle);
            self->subtitle = NULL;
        }
        if (self->title != NULL) {
            objectKill(self->title);
            self->title = NULL;
        }
        if (self->back != NULL) {
            objectKill(self->back);
            self->back = NULL;
        }
        if (musicIsOver()) {
            gameSetNextScene(self->next);
        }
    }
}

/* @implements main:020455C0 ds menuPagesInit */
MenuPages *menuPagesInit(MenuPages *self)
{
    menuPageInit(self);
    *(const void **) self = vtMenuPages;
    self->lastPage = self->page = self->nextPage = -1;
    return self;
}

/* @implements main:020455EC ds menuPagesGetTitle
   The text at the head of a page, 0 for a page without one. */
s32 menuPagesGetTitle(MenuPages *self)
{
    switch (self->page) {
    case 1:
        return 0x581;
    case 2:
        return 0x580;
    case 3:
        return 0x584;
    case 4:
        return 0xDF5;
    case 5:
        return 0x5BC;
    case 6:
        return 0x714;
    case 15:
        return 0x81C;
    case 16:
        return 0x81D;
    case 17:
        return 0x113F;
    }
    return 0;
}

/* @implements main:02045670 ds menuPagesAddTitle */
void menuPagesAddTitle(MenuPages *self)
{
    menuPageAddTitle(self, menuPagesGetTitle(self), 3, 0);
}

/* @implements main:02045688 ds menuPagesSetPage
   Says what the present page does and how it is taken down. */
void menuPagesSetPage(MenuPages *self, MenuState control, MenuState leave)
{
    self->pageControl = control;
    self->pageLeave = leave;
}

/* @implements main:020456B0 ds menuPagesBuild */
void menuPagesBuild(MenuPages *self)
{
}

/* @implements main:020456B4 ds menuPagesStart */
void menuPagesStart(MenuPages *self)
{
    menuPageStart(self);
    self->fadePages = FALSE;
    self->build();
    self->cursorMoved = TRUE;
}

/* @implements main:020456D8 ds menuPagesPageIn
   Fades the next page in. */
void menuPagesPageIn(MenuPages *self)
{
    if (self->entered) {
        self->out.value = 0x80000;
        gameSceneFadeInSub(self, 0);
    }
    gameSceneFade(self);
    if (!gameSceneIsFading(self)) {
        menuPageSetState(self, menuPagesToSlideIn);
    }
}

/* @implements main:02045714 ds menuPagesControl */
void menuPagesControl(MenuPages *self)
{
    s32 cursor = self->cursor;

    (self->*self->pageControl)();
    self->cursorMoved = self->cursor != cursor ? TRUE : FALSE;
}

/* @implements main:02045754 ds menuPagesSlideOut */
void menuPagesSlideOut(MenuPages *self)
{
    menuPageSlideOut(self);
    if (self->out.value == self->out.target) {
        if (self->fadePages) {
            menuPageSetState(self, menuPagesToPageOut);
        } else {
            menuPagesTurn(self);
        }
    }
}

/* @implements main:0204578C ds menuPagesPageOut
   Fades the present page out. */
void menuPagesPageOut(MenuPages *self)
{
    if (self->entered) {
        gameSceneFadeOutSub(self, 0);
    }
    gameSceneFade(self);
    if (!gameSceneIsFading(self)) {
        menuPagesTurn(self);
    }
}

/* @implements main:020457B8 ds menuPagesTurn
   Takes the present page down and puts the next one up, or ends the screen when another one is asked for. */
void menuPagesTurn(MenuPages *self)
{
    (self->*self->pageLeave)();
    if (self->subtitle != NULL) {
        objectKill(self->subtitle);
        self->subtitle = NULL;
    }
    if (self->title != NULL) {
        objectKill(self->title);
        self->title = NULL;
    }
    if (self->back != NULL) {
        objectKill(self->back);
        self->back = NULL;
    }
    touchRead(NULL, NULL);
    if (self->next != gLevel) {
        menuPageSetState(self, menuPagesToFadeOut);
        return;
    }
    if (self->nextPage != self->page) {
        self->lastPage = *(s32 *) &self->page;   /* only so are the two compared in the ROM's order */
        self->page = self->nextPage;
        self->build();
        if (self->fadePages) {
            menuPageSetState(self, menuPagesToPageIn);
            return;
        }
        menuPageSetState(self, menuPagesNextSlideIn);
    }
}

/* @implements main:02045888 ds menuPageAddIcon
   Puts up a picture that stands still until it is told how to slide. */
MenuIcon *menuPageAddIcon(MenuPage *self, fx32 x, fx32 y, s32 frame, s16 palette, s32 screen, s32 depth)
{
    MenuIcon *icon = (MenuIcon *) objectListMakeOwn(gObjects, 0x127, 4, x, y, 0);

    menuButtonSetProgress(icon, &self->out.value);
    menuIconSetPicture(icon, frame, palette, screen);
    slideSet(&icon->slide, 0, 0, 0);
    Sprite *sprite = icon->sprite;
    spriteListSetOrder(gSprites, sprite, depth, objGetPriority());
    return icon;
}

/* @implements main:020458FC ds menuPageAddLabel */
MenuLabel *menuPageAddLabel(MenuPage *self, fx32 x, fx32 y, u16 *text, s32 flags, s32 font, s32 depth)
{
    MenuLabel *label = (MenuLabel *) objectListMakeOwn(gObjects, 0x129, 4, x, y, 0);

    menuButtonSetProgress(label, &self->out.value);
    menuLabelSetText(label, text, flags, font);
    slideSet(&label->slide, 0, 0, 0);
    Sprite *sprite = label->text;
    spriteListSetOrder(gSprites, sprite, depth, objGetPriority());
    label->align = 1;
    return label;
}

/* @implements main:02045974 ds menuLabelPointerRelease */
void menuLabelPointerRelease(MenuLabel **self)
{
    if (*self != NULL) {
        objectKill(*self);
        *self = NULL;
    }
}

/* @implements main:02045988 ds menuListenersInit */
MenuListeners *menuListenersInit(MenuListeners *self)
{
    self->vt = vtMenuListeners;
    __cxa_vec_ctor(self->lists, 0x40, sizeof(MenuListenerList), (NitroCtor) menuListenerListInit,
                   (NitroDtor) menuListenerListDestroy);
    self->count = 0x40;
    return self;
}

/* @implements main:020459BC ds menuListenersDestroy */
MenuListeners *menuListenersDestroy(MenuListeners *self)
{
    __cxa_vec_cleanup(self->lists, 0x40, sizeof(MenuListenerList), (NitroDtor) menuListenerListDestroy);
    return self;
}

/* @implements main:020459D4 ds menuListenerListInit */
MenuListenerList *menuListenerListInit(MenuListenerList *self)
{
    self->head = NULL;
    self->tail = NULL;
    return self;
}

/* @implements main:020459DC ds menuListenerListDestroy */
MenuListenerList *menuListenerListDestroy(MenuListenerList *self)
{
    menuListenerListClear(self);
    return self;
}

/* @implements main:020459E8 ds menuListenerListClear */
void menuListenerListClear(MenuListenerList *self)
{
    while (self->head != NULL) {
        listenerBucketTake(self, self->head);
    }
}

/* @implements main:02045A00 ds menuPagesDestroy */
MenuPages *menuPagesDestroy(MenuPages *self)
{
    menuPageDestroyBase(self);
    return self;
}

/* @implements main:02045A0C ds menuPagesDelete */
MenuPages *menuPagesDelete(MenuPages *self)
{
    menuPageDestroyBase(self);
    objectFree(self);
    return self;
}

}
