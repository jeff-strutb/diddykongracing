/* menuparts.h: what screens and dialogs are built from, as their code sees it: the actor with a state, sprites and
   texts, the listener for the buttons, and the functions that work on them. */
#ifndef DS_MENUPARTS_H
#define DS_MENUPARTS_H
#include "ds.h"

/* An actor does its work in a state, a member function; a new state starts with the flag "entered" set. */
struct Actor;
typedef void (Actor::*ActorState)();
struct Actor {
    virtual void start();                       /* +00 */
    virtual void update();                      /* +04 */
    virtual void destroy();                     /* +08 */
    virtual void free();                        /* +0C: destroy, and give the memory back */
    virtual void v10();
    virtual void touch();                       /* +14 */
    virtual void trigger();                     /* +18: a switch tells the things linked to it */
    virtual void receive(u8 *packet);           /* +1C: from another console */
    Actor *prev;                                /* 04 */
    Actor *next;                                /* 08 */
    s32 f0C;                                    /* 0C */
    s32 id;                                     /* 10 */
    struct LevelObject *object;                 /* 14: its place in the level file */
    ActorState state;                           /* 18 */
    Vec pos;                                    /* 20 */
    u8 pad2C[0x18];
    u8 flags;                                   /* 44: 1 to be removed, 2 state just entered */
    u8 pad45[2];
    u8 isSetUp;                                 /* 47: used by the painter of icons */
};

/* A sprite, a text or a number on one of the screens. */
struct Sprite {
    virtual void v00();
    virtual void v04();
    virtual void v08();
    virtual void moveTo(fx32 x, fx32 y);        /* +0C */
    virtual void destroy();                     /* +10 */
    virtual void v14();
    virtual void v18();
    virtual void finish();                      /* +1C: a text shows all its letters at once */
    virtual s32 isFinished();                   /* +20 */
    u8 pad04[0x18];
    s8 palette;                                 /* 1C */
    u8 pad1D[0x13];
    fx32 x;                                     /* 30 */
    fx32 y;                                     /* 34 */
    u8 pad38[4];
    s32 flags;                                  /* 3C: 40 hidden */
    u8 pad40[4];
    u8 pause[0x10];                             /* 44 */
    s32 width;                                  /* 54 */
    s32 f58;
    s32 height;                                 /* 5C */
    u8 pad60[0x39];
    u8 letterDelay;                             /* 99 */
    u8 lettersLeft;                             /* 9A: 0 when all are written */
};
typedef struct { u8 f0[0xC]; } SpriteGroup;

/* A text broken into lines, on the heap or on the stack. */
typedef struct { u16 *chars; } Message;
typedef struct { u8 pad00[0x10]; u8 width, height; } Font;

typedef struct { u8 pad00[8]; u16 pressed; } KeyPad;
typedef struct KeyListener {
    struct KeyListener *next, *prev;
    u16 pressed;                                /* 8 */
    u16 held;                                   /* A */
    u16 fC;
    u16 mask;                                   /* E: the buttons it wants */
} KeyListener;
typedef struct { u8 f0[0x10]; } KeyRepeat;

#define KEY_A 0x01
#define KEY_B 0x02
#define KEY_START 0x08
#define KEY_RIGHT 0x10
#define KEY_LEFT 0x20
#define KEY_UP 0x40
#define KEY_DOWN 0x80
#define KEYS_ALL 0x2FFF

struct GameMode;
struct Background { s32 screen; };

extern "C" {
extern SpriteGroup *gSprites;                 /* the sprites of the mode that runs */
extern void *gObjects;                        /* the actors */
extern struct GameMode *gScene;             /* the mode that runs */
extern struct Background *gMainBack;
extern KeyPad gPad;

/* memory */
void *objectNew(u32 size);                  /* new */
void *arrayNew(u32 size);                  /* new[] */
void objectFree(void *p);                    /* delete */
void arrayFree(void *p);                    /* delete[] */
void *heapAlloc(u32 size, s32 tag);
void heapFree(void *p);
void heapNameNext(s32 tag);

/* actors */
Actor *objectInit(void *self);
void objectDestroy2(void *self);
s32 objectIsNewState(void *self);                  /* true once after each change of state */
void objectSetState(void *self, ActorState state);
void objectKill(void *self);                 /* to be removed */
Actor *objectListMakeOwn(void *actors, s32 kind, s32 where, fx32 x, fx32 y, fx32 z);

/* sprites and texts */
SpriteGroup *spriteListInit(SpriteGroup *self);
void spriteListDestroy(SpriteGroup *self);
void spriteListDraw(SpriteGroup *self);
void spriteListClean(SpriteGroup *self);
void spriteListRemoveAll(SpriteGroup *self, s32 destroy);
void spriteListSetOrder(SpriteGroup *self, Sprite *sprite, s32 order, s32 a);
Sprite *spriteListAdd(SpriteGroup *self, s32 cell, s32 palette, s32 screen);
Sprite *spriteListAddAt(SpriteGroup *self, s32 cell, s32 palette, s32 x, s32 y, s32 screen);
void spriteListAddSymbol(SpriteGroup *self, Sprite *sprite);
Sprite *spriteListAddText(SpriteGroup *self, const u16 *text, s32 font, s32 screen);
Sprite *spriteListAddTextAt(SpriteGroup *self, const u16 *text, s32 font, s32 x, s32 y, s32 screen);
Sprite *spriteListAddAsciiAt(SpriteGroup *self, const u16 *text, s32 font, s32 x, s32 y, s32 screen);
Sprite *spriteListAddNumberAt(SpriteGroup *self, s32 number, s32 font, s32 x, s32 y, s32 screen);
void spriteGetPlace(Sprite *self, s32 *x, s32 *y);
void spriteSetFlags(Sprite *self, s32 flags);
void spriteSetPriority(Sprite *self, s32 priority);
void spriteSetSize(Sprite *self, fx32 scaleX, fx32 scaleY, u16 angle);
void spriteSetFrame(Sprite *self, s32 frame);
void spritePlay(Sprite *self, fx32 speed);
void spriteDrawAt(Sprite *self, s32 x, s32 y, s32 flags);
void spriteDrawSizedAt(Sprite *self, s32 x, s32 y, fx32 scaleX, fx32 scaleY, s32 a, s32 b);
void objPaletteRotate(s32 palette, s32 a, s32 colour, s32 count, s32 b);
void textSpriteCentreAt(Sprite *self, s32 x, s32 y);
s32 textSpriteWidth(Sprite *self);
s32 textSpriteHeight(Sprite *self);
s32 textFlowAtEnd(void *pause);

/* messages */
const u16 *textGet(s32 message, s32 a);
Font *fontGet(s32 font);
Message *gameTextInit(Message *self, const u16 *text);
Message *gameTextInitInsert(Message *self, const u16 *text, void *insert);
void gameTextDestroy(Message *self);
void gameTextWrap(Message *self, s32 width, s32 font);
void textCopy(const u16 *text, void *to);
s32 textLength(const u16 *text);
void textAppend(const u16 *text, u16 *to, s32 size);
s32 textWidth(const u16 *text, s32 font);
s32 textHeight(const u16 *text, s32 font);
s32 textCountBreaks(const u16 *text);
s32 textAfterBreak(const u16 *text, s32 lines);

/* buttons and the pen */
void padAddUser(KeyPad *self, KeyListener *listener, s32 order);
void padRemoveUser(KeyPad *self, KeyListener *listener);
s32 padHasUser(KeyPad *self, KeyListener *listener);
void padReadUser(KeyPad *self, KeyListener *listener);
void keyRepeatInit(KeyRepeat *self);
void keyRepeatSet(KeyRepeat *self, s32 first, s32 next);
s32 keyRepeatUpdate(KeyRepeat *self, s32 held, s32 a);
s32 touchIsPressed(void);
void touchGetPlace(s32 *x, s32 *y);
s32 isNearMiddle(s32 x, s32 y, s32 centreX, s32 centreY, s32 halfWidth, s32 halfHeight);

/* sound */
void musicSetVolume(s32 volume, s32 frames);
s32 soundPlaySimple(s32 sound, fx32 volume, s32 a, s32 b);
s32 soundPlayRecording(void *sample, fx32 volume, s32 a);
s32 soundIsPlaying(s32 sound);
void soundStop(s32 sound);
void soundSetVolume(s32 sound, fx32 volume);
void soundMenuMove(void);
void soundMenuChoose(void);
void soundMenuBack(void);
void soundMenuDenied(void);
void soundMenuOpen(void);

/* the fade between screens, and the picture behind them */
s32 gameSceneIsWiping(struct GameMode *self);
void gameSceneFade(struct GameMode *self);
s32 gameSceneIsFading(struct GameMode *self);
void gameSceneFadeInSub(struct GameMode *self, s32 a);
void gameSceneFadeOutSub(struct GameMode *self, s32 a);
void bgSetLoadNumber(struct Background *self, s32 screen, s32 a);
void bgSetScroll(struct Background *self, s32 x, s32 y);
void bgSetClear(struct Background *self);
void bgSetFlush(struct Background *self);

s32 fxClamp(s32 value, s32 low, s32 high);
fx32 fxStep(fx32 now, fx32 want, fx32 step);
}

/* sprites are placed in whole points */
static inline void spritePlace(Sprite *self, s32 x, s32 y) { self->moveTo(x << 12, y << 12); }

#define SPRITE_DROP(sprite)                                                                                            \
    if ((sprite) != NULL) {                                                                                            \
        (sprite)->destroy();                                                                                           \
        (sprite) = NULL;                                                                                               \
    }

#endif
