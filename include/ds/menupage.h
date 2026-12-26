/* menupage.h: the menu screens: sprites and objects as the menus see them, the buttons and labels that slide in, the
   screen itself with its states, and the screen of several pages. */
#ifndef DS_MENUPAGE_H
#define DS_MENUPAGE_H
#include "ds.h"

/* A picture on the screen. Table of functions somewhere in 02095xxx. */
struct Sprite {
    virtual void f00();                     /* +00 */
    virtual void f04();                     /* +04 */
    virtual void getBox(s32 *x0, s32 *y0, s32 *x1, s32 *y1); /* +08: in dots round the sprite's place */
    virtual void moveTo(fx32 x, fx32 y);    /* +0C */
    virtual void release();                 /* +10 */
    u8 pad4[0x10];
    fx16 scaleX;                    /* 14 */
    fx16 scaleY;                    /* 16 */
    u8 pad18[0x4];
    s8 palette;                     /* 1C */
    u8 pad1D[0xB];
    s32 screen;                     /* 28 */
    u8 pad2C[0x4];
    fx32 x;                         /* 30 */
    fx32 y;                         /* 34 */
    u8 pad38[0x4];
    s32 flags;                      /* 3C: 0x40 hidden */
    u8 pad40[0x14];
    s32 width;                      /* 54 */
    u8 pad58[0x4];
    s32 height;                     /* 5C */
};

struct Object;
typedef void (Object::*ObjectState)();

/* What stands in a list of objects. */
struct Object {
    virtual void start();                   /* +00 */
    virtual void update();                  /* +04 */
    virtual void destroy();                 /* +08 */
    virtual void free();                    /* +0C */
    virtual void f10();                     /* +10 */
    virtual void f14();                     /* +14 */
    virtual void f18();                     /* +18 */
    virtual void f1C();                     /* +1C */
    u8 pad4[0xC];
    s32 id;                         /* 10 */
    u8 pad14[0x4];
    ObjectState state;              /* 18 */
    Vec pos;                        /* 20 */
    Vec scale;                      /* 2C */
    Vec rot;                        /* 38 */
    u8 flags;                       /* 44: 2 the state is new */
    u8 pad45[0x3];
};

/* How a thing of a menu comes in from the side and goes away. */
typedef struct {
    s32 direction;                  /* 0: 1 from below, 2 from above, 3 from the right, 4 from the left */
    fx32 start;                     /* 4: it moves only while the page is further out than this */
    s32 speed;                      /* 8 */
} Slide;

/* A value that runs to its target by eight in a frame. */
typedef struct { fx32 value, target; } Glide;

/* The part of the screen where a touch counts. */
struct TouchArea {
    virtual void f00();                     /* +00 */
    virtual void setRect(s16 x0, s16 y0, s16 x1, s16 y1); /* +04 */
    u8 pad4[0x20];
};

struct MenuButton;

/* Tells a button that its area was touched; vtMenuButton. */
struct ButtonListener {
    virtual void f00();                     /* +00 */
    virtual void touched();                 /* +04 */
    s32 key[3];                     /* 4: what it listens to */
    u8 pad10[0xC];
    MenuButton *button;             /* 1C */
};

/* An object that can be touched and slides with its page; vtMenuButtonPart, size 0xA0. */
struct MenuButton : Object {
    virtual void press();                   /* +20 */
    virtual void setArea();                 /* +24 */
    TouchArea area;                 /* 48 */
    s32 event[3];                   /* 6C: what the area sends */
    ButtonListener listener;        /* 78 */
    u8 pressed;                     /* 98 */
    u8 pad99[0x3];
    fx32 *progress;                 /* 9C: how far the page is out */
};

/* A picture; vtMenuIcon, size 0xB0. */
struct MenuIcon : MenuButton {
    Sprite *sprite;                 /* A0 */
    Slide slide;                    /* A4 */
};

/* Two pictures, the second is the one that is touched; vtMenuIconPair, size 0xC0. */
struct MenuIconPair : MenuIcon {
    Sprite *second;                 /* B0 */
    Slide secondSlide;              /* B4 */
};

/* A line of text with an icon behind it; vtMenuLabel, size 0xC4. */
struct MenuLabel : MenuButton {
    Sprite *text;                   /* A0 */
    Sprite *icon;                   /* A4 */
    s32 iconSpeed;                  /* A8 */
    Slide slide;                    /* AC */
    s32 align;                      /* B8: 0 centre, 1 left, 2 right */
    s32 layer;                      /* BC */
    s32 depth;                      /* C0 */
};

/* A line of text on a plate; vtMenuPlate, size 0xD8. */
struct MenuPlate : MenuLabel {
    Sprite *plate;                  /* C4 */
    Slide plateSlide;               /* C8 */
    s32 unread;                     /* D4: set to 0 */
};

/* The scene behind a menu. */
struct MenuScene {
    virtual void f00();                     /* +00 */
    virtual void f04();                     /* +04 */
    virtual void open(s32 a);               /* +08 */
    virtual void draw(s32 a, s32 b, s32 c, void *d); /* +0C */
    virtual void vblank(u32 frame);         /* +10 */
};

typedef struct { void *head, *tail; } MenuListenerList;

/* Who listens to which touch; vtMenuListeners, size 0x208. */
typedef struct {
    const void *vt;                 /* 0 */
    MenuListenerList lists[64];     /* 4 */
    s32 count;                      /* 204 */
} MenuListeners;

/* The buttons of the pad for one player. */
typedef struct {
    s32 next;                       /* 0 */
    s32 prev;                       /* 4 */
    u16 pressed;                    /* 8: gone down in this frame */
    u16 held;                       /* A */
    u16 fC;                         /* C */
    u16 mask;                       /* E */
    u8 pad10[0x4];
} MenuPad;

struct MenuPage;
struct Level;
typedef void (MenuPage::*MenuState)();

/* A menu screen; vtMenuPage, size 0x3C4. Its state is one of its own functions, run once in each frame. */
struct MenuPage {
    virtual void destroy();                 /* +00 */
    virtual void free();                    /* +04 */
    virtual void open();                    /* +08 */
    virtual void frame();                   /* +0C */
    virtual void close();                   /* +10 */
    virtual void vblank();                  /* +14 */
    virtual void f18();                     /* +18 */
    virtual void f1C();                     /* +1C */
    virtual void setScreens();              /* +20 */
    virtual void start();                   /* +24 */
    virtual void fadeIn();                  /* +28 */
    virtual void slideIn();                 /* +2C */
    virtual void control();                 /* +30 */
    virtual void afterVBlank();             /* +34 */
    virtual void slideOut();                /* +38 */
    virtual void fadeOut();                 /* +3C */
    u8 pad4[0xC];
    u32 frameCount;                 /* 10 */
    u8 pad14[0x14];
    u8 sprites[0xC];                /* 28 */
    MenuLabel *title;               /* 34 */
    MenuLabel *subtitle;            /* 38: the second line of the title */
    u8 objects[0x38];               /* 3C */
    MenuListeners listeners;        /* 74 */
    u8 pad27C[0x14];
    MenuScene *scene;               /* 290 */
    u8 particles[0x40];             /* 294 */
    MenuPad pad;                    /* 2D4 */
    u8 cameras[0x64];               /* 2E8 */
    u8 smoothFade;                  /* 34C */
    u8 pad34D[0x3];
    s32 next;                       /* 350: the screen to open */
    MenuState state;                /* 354 */
    MenuState lastState;            /* 35C */
    s32 entered;                    /* 364: the state is new */
    Glide out;                      /* 368: how far the things of the page are out */
    MenuIcon *back;                 /* 370: the button that goes back */
    u32 waitFrame;                  /* 374: the frame count when the wait for the screen ended */
    s32 viewA;                      /* 378 */
    s32 viewB;                      /* 37C */
    s32 viewC;                      /* 380 */
    u8 pad384[0xC];
    u8 viewD[0x30];                 /* 390 */
    Level *level;            /* 3C0 */
};

/* What is known of a place of the game. */
struct Level {
    u8 pad0[0x8];
    s16 music;                      /* 8 */
};

/* A screen of several pages; vtMenuPages, size 0x3EC. */
struct MenuPages : MenuPage {
    virtual void build();                   /* +40: puts up the present page */
    virtual void pageIn();                  /* +44 */
    virtual void pageOut();                 /* +48 */
    s32 cursor;                     /* 3C4 */
    u8 cursorMoved;                 /* 3C8 */
    u8 pad3C9[0x3];
    s32 page;                       /* 3CC */
    s32 nextPage;                   /* 3D0 */
    s32 lastPage;                   /* 3D4 */
    MenuState pageControl;          /* 3D8: what the present page does */
    MenuState pageLeave;            /* 3E0: and how it is taken down */
    u8 fadePages;                   /* 3E8: pages change with a fade and do not slide */
    u8 pad3E9[0x3];
};

#endif
