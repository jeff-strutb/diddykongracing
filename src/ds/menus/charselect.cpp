/* charselect.cpp: the screen where the character is chosen: twelve portraits with a frame round the one chosen, and
   above them the name with a row of stars for each of three qualities. */
#include "ds.h"
#include "nitro.h"
#include "wishshop.h"

#define CHARACTERS 13                           /* they are numbered from 1; 0 is nobody */
#define STARS 5
#define GAME_ADVENTURE 0                        /* the kinds of game */
#define GAME_1 1
#define GAME_FAVOURITE 2                        /* the player's own character is chosen */
#define GAME_3 3

struct Portrait : WishObject {
    u8 pad02C[0x1D0];
    s32 character;                              /* 1FC */
};

/* The frame round the portrait chosen. */
typedef struct { u16 frame; Sprite *corners[4]; } ChoiceFrame;          /* 14 */

/* A character as this screen shows it. */
typedef struct {
    s32 id;                                     /* 00 */
    u8 pad04[0xC];
    s16 x, y;                                   /* 10: its portrait */
    u8 width, height;                           /* 14 */
    s8 stars[3];                                /* 16: speed, acceleration, handling */
} CharacterSpot;                                /* 1C */
typedef struct { u8 pad00[0x18]; s32 voice; u8 pad1C[0x18]; } CharacterSounds;  /* 34 */

/* One player of the race to come. */
typedef struct { u8 pad00[0x24]; s32 character; u8 pad28[0x20]; } RacePlayer;   /* 48 */

struct CharSelect : FrontMenu {
    SceneAbove scene;                           /* 3C4 */
    u8 leaving;                                 /* 464 */
    Portrait *portraits[CHARACTERS];            /* 468: NULL while the character is locked */
    Backdrop backMain;                          /* 49C */
    Backdrop backSub;                           /* 4B8 */
    s32 firstCharacter;                         /* 4D4 */
    s32 character;                              /* 4D8 */
    ChoiceFrame frame;                          /* 4DC */
    Sprite *header;                             /* 4F0 */
    Sprite *stars[3][STARS];                    /* 4F4 */
    WishLabel *names[CHARACTERS];               /* 530 */
    WishLabel *name;                            /* 564 */
    s32 sound;                                  /* 568 */
    s32 delay;                                  /* 56C: until the screen changes after the choice */
};                                              /* 570 */

typedef struct ScreenMaker {
    const void *vt;
    struct ScreenMaker *prev, *next;
    const void *description;
} ScreenMaker;
typedef struct { NitroDtorLink link; ScreenMaker maker; } ScreenMakerRecord;

extern "C" {
extern RacePlayer gameChoices[8];
extern s32 gameKind;                          /* the kind of game: GAME_... */
/* both the function slideOut of the table, the way out of every screen */
extern const MenuState charSelectBackOut, charSelectChosenOut;
extern u8 vtCharSelect[];
extern u8 vtCharSelectMakerInitGlobal[];
extern u8 charSelectInfo[];                     /* the screen 0xE and its level */
extern ScreenMakerRecord charSelectMakerStatics;
extern NitroDtorLink charSelectMakerLink;            /* the start of it */
extern ScreenMaker charSelectMaker;

void *menuPageInit(void *self);
void menuPageAddTitleAt(void *menu, s32 x, s32 y, s32 text, s32 font, s32 a);
void menuPageFrame(void *menu);
void menuPageAfterVBlank(void *menu);
void *bgSetGet(Backdrop *self, s32 plane);
void bgSetOffset(void *plane, s32 x, s32 y);
s32 objGetPriority(Sprite *self);
void spriteListSetOrder(void *sprites, Sprite *sprite, s32 a, s32 b);
void gameInitChoices(void);
s32 characterGetName(s32 character);               /* message with its name */
void gameDrawCharacters(void);
void gameKeepCharacters(void);
void gameSwapCharacter(s32 character);
void progressClearAdventure(void *save);
void progressOpenAll(void *save);
BOOL progressIsComplete(void *save);
const CharacterSounds *characterGetInfo(s32 character);
BOOL soundIsPlaying(s32 sound);
void soundStop(s32 sound);
const CharacterSpot *characterGridFind(s32 character);
void menuCharacterPlayChosen(Portrait *self);
BOOL menuCharacterTakeTouch(Portrait *self);         /* it has been touched */
void menuCharacterRest(Portrait *self);
void menuCharacterSetBig(Portrait *self, s32 lit, s32 a);
void characterGridMove(Portrait **portraits, u16 *pressed, s32 *character);
void characterGridMake(Portrait **portraits, WishLabel **names);
void cornerCursorInitTop(ChoiceFrame *self);
void cornerCursorDestroy(ChoiceFrame *self);
void cornerCursorUpdate(ChoiceFrame *self, s32 x, s32 y, s32 width, s32 height);

void charSelectOpenBackdrops(CharSelect *self);
void charSelectShowStats(CharSelect *self);

/* What the two destructors share. */
static inline void takeApart(CharSelect *self)
{
    *(void **) self = vtCharSelect;
    for (s32 i = 1; i < CHARACTERS; i++) {
        if (self->portraits[i]) {
            objectKill(self->portraits[i]);
            self->portraits[i] = NULL;
        }
        menuLabelPointerRelease(&self->names[i]);
    }
    if (self->name) {
        objectKill(self->name);
        self->name = NULL;
    }
    spriteRemoveIn(&self->header);
    cornerCursorDestroy(&self->frame);
    bgSetDestroy(&self->backSub);
    bgSetDestroy(&self->backMain);
    mainSceneDestroy(&self->scene);
    menuPageDestroyBase(self);
}

/* @implements ov7:0210640C ds charSelectInit
   Sets the screen up; character 3 is offered first. */
CharSelect *charSelectInit(CharSelect *self)
{
    menuPageInit(self);
    *(void **) self = vtCharSelect;
    mainSceneInit(&self->scene);
    bgSetInit(&self->backMain);
    bgSetInit(&self->backSub);
    self->leaving = FALSE;
    self->character = 3;
    self->firstCharacter = self->character;
    return self;
}

/* @implements ov7:02106460 ds charSelectDestroy
   Takes the screen apart: portraits, names, frame, backdrops and the scene above. */
CharSelect *charSelectDestroy(CharSelect *self)
{
    takeApart(self);
    return self;
}

/* @implements ov7:021064F8 ds charSelectDelete
   The same, and gives the memory back. */
CharSelect *charSelectDelete(CharSelect *self)
{
    takeApart(self);
    objectFree(self);
    return self;
}

/* @implements ov7:02106594 ds charSelectStart
   Starts the screen: heading, portraits, the stars of the character offered and the frame round it. */
void charSelectStart(CharSelect *self)
{
    menuPageStart(self);
    menuPageAddBack(self, 0);
    menuPageAddTitleAt(self, 0x80, 0x44, 0x90B, 3, 1);
    gameInitChoices();
    menuPageSetScene(self, &self->scene);
    characterGridMake(self->portraits, self->names);
    Sprite *header = spriteListAddAt(gSprites, 0x1299, 0x1297, 0, 0, 1);
    self->header = header;
    spriteListSetOrder(gSprites, self->header, 0x50, objGetPriority(header));
    self->header->moveTo(0x80000, 0x98000);
    charSelectShowStats(self);
    charSelectOpenBackdrops(self);
    bgSetOffset(bgSetGet(&self->backMain, 2), 0, 0xC0);
    cornerCursorInitTop(&self->frame);
    const CharacterSpot *spot = characterGridFind(self->character);
    cornerCursorUpdate(&self->frame, spot->x, spot->y, spot->width, spot->height);
}

/* @implements ov7:02106680 ds charSelectOpenBackdrops
   Loads the backdrops of both screens and makes them the ones the game draws on. */
void charSelectOpenBackdrops(CharSelect *self)
{
    bgSetLoadNumber(&self->backMain, 0xA, 0);
    bgSetScroll(&self->backMain, 0, 0);
    gSubBack = &self->backMain;
    bgSetLoadNumber(&self->backSub, 0xA, 1);
    bgSetScroll(&self->backSub, 0, 0);
    gMainBack = &self->backSub;
}

/* @implements ov7:021066D8 ds charSelectSetScreens
   Gives out the video memory and sets both screens; the 3D engine draws on the lower one. */
void charSelectSetScreens(CharSelect *self)
{
    vramEnd();
    vramInit();
    vramSetBanks(0, 3);
    vramMakeHeap(0, 0xA);
    vramSetBanks(3, 4);
    vramMakeHeap(3, 5);
    vramSetBanks(2, 8);
    vramMakeHeap(2, 5);
    vramSetBanks(1, 0x10);
    vramMakeHeap(1, 4);
    vramSetBanks(7, 0x20);
    vramMakeHeap(7, 9);
    vramSetBanks(4, 0x40);
    vramMakeHeap(4, 4);
    vramSetBanks(5, 0x100);
    vramMakeHeap(5, 4);
    objSetPriority(0);
    objListsInit(0);
    GX_SetDispSelect(0);
    reg_G3X_DISP3DCNT &= ~0x3002;
    reg_G3X_DISP3DCNT = (reg_G3X_DISP3DCNT & ~0x3000) | 0x10;
    reg_G3X_DISP3DCNT = (reg_G3X_DISP3DCNT & ~0x3000) | 8;
    G3X_SetClearColor(0, 0, 0x7FFF, 0x3F, FALSE);
    reg_G3_VIEWPORT = 0xBFFF0000;
    GX_DispOn();
    GX_SetGraphicsMode(1, 0, 1);
    GX_SetVisiblePlane(0x15);
    G2_SetBGPriority(reg_G2_BG0CNT, 2);
    GXS_DispOn();
    GXS_SetGraphicsMode(0);
    GXS_SetVisiblePlane(0x14);
}

/* @implements ov7:02106810 ds charSelectDraw
   Draws the backdrops. */
void charSelectDraw(CharSelect *self)
{
    menuPageAfterVBlank(self);
    bgSetFlush(&self->backSub);
    bgSetFlush(&self->backMain);
}

/* @implements ov7:02106834 ds charSelectUpdate
   A frame of the screen: pen and buttons choose the character, A or a touch of the one chosen takes it, a locked place
   only makes a sound. A moment later the choice is noted, for the race or as the player's own character, and the screen
   that the kind of game asks for follows. */
void charSelectUpdate(CharSelect *self)
{
    s32 x, y;
    s32 taken = 0;
    menuPageFrame(self);
    if (!self->leaving) {
        if (menuPageGetTouch(self, &x, &y)) {
            if ((touchIsPressed() && menuPageIsBack(self, x, y)) || (self->pressed & KEY_B)) {
                soundMenuBack();
                self->leaving = TRUE;
                if ((gameKind == GAME_ADVENTURE && progressGetWizpigAmulet(gameProgress) != 0)
                        || (gameKind == GAME_FAVOURITE && progressIsComplete(gameProgress)))
                    self->nextScreen = 0x11;
                else
                    self->nextScreen = 9;
                menuPageSetState(self, charSelectBackOut);
            }
            for (s32 i = 1; i < CHARACTERS; i++) {
                if (!self->portraits[i]) {
                    const CharacterSpot *spot = characterGridFind(i);
                    if (touchIsPressed() && x > spot->x && x < spot->x + spot->width && y > spot->y
                            && y < spot->y + spot->height) {
                        if (soundIsPlaying(self->sound))
                            soundStop(self->sound);
                        self->sound = soundPlaySimple(0x1B, FX_ONE, 3, 0);
                    }
                }
            }
        }
        s32 before = self->character;
        characterGridMove(self->portraits, &self->pressed, &self->character);
        for (s32 i = 1; i < CHARACTERS; i++) {
            if (self->portraits[i] && menuCharacterTakeTouch(self->portraits[i])) {
                if (self->character == self->portraits[i]->character)
                    taken = i;
                else
                    self->character = i;
                break;
            }
        }
        if (self->pressed & KEY_A)
            taken = self->character;
        if (before != self->character) {
            charSelectShowStats(self);
            soundMenuMove();
        }
        const CharacterSpot *spot = characterGridFind(self->character);
        cornerCursorUpdate(&self->frame, spot->x, spot->y, spot->width, spot->height);
        if (taken != 0) {
            menuCharacterPlayChosen(self->portraits[self->character]);
            soundPlaySimple(characterGetInfo(self->character)->voice, FX_ONE, 3, 0);
            self->leaving = TRUE;
            self->delay = 45;
            for (s32 i = 1; i < CHARACTERS; i++) {
                if (self->portraits[i] && self->character != self->portraits[i]->character)
                    menuCharacterSetBig(self->portraits[i], 0, 0);
            }
        }
    } else if (self->delay) {
        self->delay--;
        if (self->delay == 0) {
            if (gameKind == GAME_1 || (gameKind == GAME_ADVENTURE && progressGetWizpigAmulet(gameProgress) == 0)) {
                gameChoices[0].character = self->character;
                gameDrawCharacters();
            } else {
                gameSwapCharacter(self->character);
            }
            if (gameKind == GAME_ADVENTURE) {
                gameKeepCharacters();
            } else if (gameKind == GAME_FAVOURITE) {
                gameOptions.character = self->character;
                if (!progressIsComplete(gameProgress)) {
                    progressClearAdventure(gameProgress);
                    progressOpenAll(gameProgress);
                }
            }
            if (gameKind == GAME_1)
                self->nextScreen = 0x12;
            else if (gameKind == GAME_3)
                self->nextScreen = 0x8A;
            else if (progressGetWizpigAmulet(gameProgress) == 0)
                self->nextScreen = 0x91;
            else
                self->nextScreen = 0x7F;
            for (s32 i = 1; i < CHARACTERS; i++) {
                if (self->portraits[i] && i != self->character)
                    menuCharacterRest(self->portraits[i]);
            }
            menuPageSetState(self, charSelectChosenOut);
        }
    }
}

/* One row of stars: makes those that are missing and takes away those too many. */
#define SHOW_STARS(row, y)                                                      \
    for (i = 0; i < spot->stars[row]; i++) {                                    \
        if (!self->stars[row][i]) {                                             \
            Sprite *star = spriteListAddAt(gSprites, 0x129A, 0x1297, 0, 0, 1);  \
            self->stars[row][i] = star;                                         \
            spriteListSetOrder(gSprites, self->stars[row][i], 0x50, objGetPriority(star));      \
            self->stars[row][i]->moveTo((0xD4 + i * 8) << 12, y << 12);         \
        }                                                                       \
    }                                                                           \
    for (; i < STARS; i++) {                                                    \
        if (self->stars[row][i]) {                                              \
            self->stars[row][i]->destroy();                                     \
            self->stars[row][i] = NULL;                                         \
        }                                                                       \
    }

/* @implements ov7:02106B40 ds charSelectShowStats
   Shows the name of the character and its three rows of stars. */
void charSelectShowStats(CharSelect *self)
{
    if (self->name) {
        objectKill(self->name);
        self->name = NULL;
    }
    s32 name = characterGetName(self->character);
    self->name = (WishLabel *) objectListMakeOwn(self->objects, 0x129, 4, 0x54000, 0x98000, 0);
    self->name->align = 0;
    menuLabelSetText(self->name, textGet(name, 0), 5, 1);
    const CharacterSpot *spot = characterGridFind(self->character);
    s32 i;
    SHOW_STARS(0, 0x82)
    SHOW_STARS(1, 0x98)
    SHOW_STARS(2, 0xAE)
}

/* @implements ov7:02106D70 ds charSelectMakerDestroy
   Takes the maker of the screen out of the list of screens. */
ScreenMaker *charSelectMakerDestroy(ScreenMaker *self)
{
    sceneMakerDestroy(self);
    return self;
}

/* @implements ov7:02106D7C ds charSelectMake
   Makes the screen. */
CharSelect *charSelectMake(void)
{
    CharSelect *self = (CharSelect *) objectNew(sizeof(CharSelect));
    if (self)
        self = charSelectInit(self);
    return self;
}

/* @implements ov7:02108C40 ds charSelectMakerInitGlobal
   Before the game starts: enters the screen in the list of screens as number 0xE. */
void charSelectMakerInitGlobal(void)
{
    sceneMakerInit(&charSelectMaker, charSelectInfo);
    charSelectMakerStatics.maker.vt = vtCharSelectMakerInitGlobal;
    __register_global_object(&charSelectMaker, (NitroDtor) charSelectMakerDestroy, &charSelectMakerLink);
}
}
