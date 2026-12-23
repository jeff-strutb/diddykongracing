/* menuelements.c: draws the things a menu screen is described by, and moves them in and out. */
#include "menucalls.h"
#include "dkr_touch.h"

#define THING_GO_BACK 999               /* to dkr_touch.h: no menu has as many */
#define TEXT_MIDDLE 12                  /* both ways */

/* the states of a set of elements */
#define ELEMENTS_IN 0
#define ELEMENTS_SHOWN 1
#define ELEMENTS_OUT 2
#define ELEMENTS_DONE 4

/* flags of menuDrawNumber */
#define NUMBER_CENTRE 0x01
#define NUMBER_RIGHT 0x04
#define NUMBER_TOP 0x08
#define NUMBER_BOTTOM 0x10

/* numbers in gMenuSprites */
#define SPRITE_DIGIT 0
#define SPRITE_COLON 1
#define SPRITE_SMALL_DIGIT 2
#define SPRITE_SMALL_COLON 3

extern MenuElement *gElements;
extern s32 gElementsState;
extern s32 gElementsTimer;
extern s32 gElementsFramesIn;
extern s32 gElementsFramesShown;        /* below 0: goes out as soon as it is in */
extern s32 gElementsFramesOut;
extern s32 gElementsOffsetY;            /* for texts and textures */
extern s32 gElementsSpriteOffsetY;      /* for all others */

#define FAR_AWAY 200                    /* a way this long begins or ends off the picture */

/* menuFarX: where a thing that moves in or out of the picture comes from or goes to, across: the
   cartridge's places lie just outside the 320 pixels it shows; in a wider window they lie as much
   further out, so that it comes from beyond the window's own edge in the same time.
   entry: that place, and the one in the picture; exit: the place */
s32 menuFarX(s32 far, s32 near) {
    f32 wide;
    f32 tall;

    if (far - near < FAR_AWAY && near - far < FAR_AWAY) {
        return far;
    }
    MachineView(&wide, &tall);
    return near + (s32) ((far - near) * wide);
}

/* menuFarY: the same up and down */
s32 menuFarY(s32 far, s32 near) {
    f32 wide;
    f32 tall;

    if (far - near < FAR_AWAY && near - far < FAR_AWAY) {
        return far;
    }
    MachineView(&wide, &tall);
    return near + (s32) ((far - near) * tall);
}

/* @implements 0x80081800 us menuDrawTime
   WHAT IT DOES: draws a race time as 00:00:00 with the digit sprites
   HOW: places the one digit sprite and the one colon sprite anew for each character
   WAITS: no
   entry: the time in frames, the middle, y upwards, the colour, large or small digits
   exit: gMenuDlist; the sprite colour white again */
void menuDrawTime(s32 time, s32 x, s32 y, u8 r, u8 g, u8 b, u8 small) {
    s32 minutes;
    s32 seconds;
    s32 hundredths;
    s32 digit;
    s32 colon;
    s32 digitWidth;
    s32 colonWidth;
    s32 gapWidth;

    gMenuSpriteR = r;
    gMenuSpriteG = g;
    gMenuSpriteB = b;
    if (!small) {
        gMenuSprites[SPRITE_DIGIT].trans.y = y;
        gMenuSprites[SPRITE_COLON].trans.y = y - 2;
        digit = SPRITE_DIGIT;
        colon = SPRITE_COLON;
        x -= 39;
        digitWidth = 12;
        colonWidth = 11;
        gapWidth = 10;
    } else {
        gMenuSprites[SPRITE_SMALL_DIGIT].trans.y = y;
        gMenuSprites[SPRITE_SMALL_COLON].trans.y = y - 1;
        digit = SPRITE_SMALL_DIGIT;
        colon = SPRITE_SMALL_COLON;
        x -= 28;
        digitWidth = 9;
        colonWidth = 9;
        gapWidth = 5;
    }
    raceTimeSplit(time, &minutes, &seconds, &hundredths);
    spriteSetFrameDirect(TRUE);
    spriteSetMode(FALSE);
    gMenuSprites[digit].frame = minutes / 10;
    gMenuSprites[digit].trans.x = x;
    menuSpriteDraw(digit);
    x += digitWidth;
    gMenuSprites[digit].frame = minutes % 10;
    gMenuSprites[digit].trans.x = x;
    menuSpriteDraw(digit);
    x += colonWidth;
    gMenuSprites[colon].trans.x = x;
    menuSpriteDraw(colon);
    x += gapWidth;
    gMenuSprites[digit].frame = seconds / 10;
    gMenuSprites[digit].trans.x = x;
    menuSpriteDraw(digit);
    x += digitWidth;
    gMenuSprites[digit].frame = seconds % 10;
    gMenuSprites[digit].trans.x = x;
    menuSpriteDraw(digit);
    x += colonWidth;
    gMenuSprites[colon].trans.x = x;
    menuSpriteDraw(colon);
    x += gapWidth;
    gMenuSprites[digit].frame = hundredths / 10;
    gMenuSprites[digit].trans.x = x;
    menuSpriteDraw(digit);
    x += digitWidth;
    gMenuSprites[digit].frame = hundredths % 10;
    gMenuSprites[digit].trans.x = x;
    menuSpriteDraw(digit);
    spriteSetFrameDirect(FALSE);
    spriteSetMode(TRUE);
    gMenuSpriteR = 255;
    gMenuSpriteG = 255;
    gMenuSpriteB = 255;
}

/* @implements 0x80081C04 us menuDrawNumber
   WHAT IT DOES: draws a number with the digit sprite
   HOW: takes the digits off by falling powers of ten, then places the sprite for each. The font is
        not used
   WAITS: no
   entry: the number, its place, y upwards, colour, NUMBER_ flags; exit: gMenuDlist */
void menuDrawNumber(s32 number, s32 x, s32 y, s32 r, s32 g, s32 b, s32 opacity, s32 font, s32 flags) {
    s32 i;                      /* first the power of ten */
    s32 count;
    s32 unused;
    s32 started;
    s32 digit;
    u8 *next;
    u8 digits[16];

    count = 0;
    i = 1000000000;
    started = FALSE;
    for (next = digits; i >= 10; i /= 10) {
        if (number >= i) {
            count++;
            digit = number / i;
            number -= digit * i;
            *next++ = digit;
            started = TRUE;
        } else if (started) {
            *next = 0;
            count++;
            next++;
        }
    }
    *next = number;
    count++;
    if (flags & NUMBER_RIGHT) {
        x = x - count * 12 + 6;
    } else if (flags & NUMBER_CENTRE) {
        x -= (count * 11) >> 1;
    } else {
        x += 6;
    }
    if (flags & NUMBER_TOP) {
        y += 7;
    } else if (flags & NUMBER_BOTTOM) {
        y -= 7;
    }
    gMenuSpriteR = r;
    gMenuSpriteG = g;
    gMenuSpriteB = b;
    gMenuSpriteOpacity = opacity;
    spriteSetMode(FALSE);
    spriteSetFrameDirect(TRUE);
    gMenuSprites[SPRITE_DIGIT].trans.y = y;
    for (i = 0; i < count; i++) {
        gMenuSprites[SPRITE_DIGIT].trans.x = x;
        gMenuSprites[SPRITE_DIGIT].frame = digits[i];
        menuSpriteDraw(SPRITE_DIGIT);
        x += 12;
    }
    spriteSetMode(TRUE);
    spriteSetFrameDirect(FALSE);
    gMenuSpriteR = 255;
    gMenuSpriteG = 255;
    gMenuSpriteB = 255;
    gMenuSpriteOpacity = 255;
}

/* @implements 0x80081E54 us menuElementsStart
   WHAT IT DOES: starts a set of elements on its way in, with a sound
   HOW: the times are kept in frames of a 60th of a second
   WAITS: no
   entry: the elements, seconds to come in, to stay and to go out, how far down to draw them all
   exit: menuElementsUpdate goes on from there */
void menuElementsStart(MenuElement *elements, f32 secondsIn, f32 secondsShown, f32 secondsOut, s32 offsetY, s32 spriteOffsetY) {
    gElements = elements;
    gElementsState = ELEMENTS_IN;
    gElementsFramesIn = secondsIn * 60.0f;
    gElementsFramesShown = secondsShown * 60.0f;
    gElementsFramesOut = secondsOut * 60.0f;
    gElementsTimer = 0;
    gElementsOffsetY = offsetY;
    gElementsSpriteOffsetY = spriteOffsetY;
    gMenuKeySerial++;
    if (gElementsFramesIn > 0) {
        soundPlay(SOUND_WHOOSH, NULL);
    }
}

/* @implements 0x80081F4C us menuElementsUpdate
   WHAT IT DOES: moves the set on and draws it; A or start goes on to the next state at once
   HOW: time left over from one state counts for the next, so it may pass several in a frame
   WAITS: no
   entry: frames passed; exit: TRUE when the set has gone out */
s32 menuElementsUpdate(s32 updateRate) {
    s32 buttons;
    s32 done;
    s32 i;
    f32 progress;

    done = TRUE;
    buttons = 0;
    progress = -1.0f;
    if (gElementsState != ELEMENTS_DONE) {
        if (!gMenuIgnoreInput) {
            for (i = 0; i < gMenuControllers; i++) {
                buttons |= joypadNew(i);
            }
        }
        gElementsTimer += updateRate;
        do {
            switch (gElementsState) {
                case ELEMENTS_IN:
                    if (buttons & BUTTONS_ACCEPT) {
                        gElementsTimer = 0;
                        gElementsState = ELEMENTS_SHOWN;
                        buttons = 0;
                    } else if (gElementsTimer >= gElementsFramesIn) {
                        gElementsTimer -= gElementsFramesIn;
                        gElementsState = ELEMENTS_SHOWN;
                    } else {
                        progress = (f32) gElementsTimer / (f32) gElementsFramesIn;
                    }
                    break;
                case ELEMENTS_SHOWN:
                    if (gElementsFramesShown < 0) {
                        gElementsTimer = 0;
                    }
                    if (buttons & BUTTONS_ACCEPT) {
                        gElementsTimer = 0;
                        gElementsState = ELEMENTS_OUT;
                        buttons = 0;
                        if (gElementsTimer < gElementsFramesOut) {
                            soundPlay(SOUND_WHOOSH, NULL);
                        }
                    } else if (gElementsTimer >= gElementsFramesShown) {
                        gElementsTimer -= gElementsFramesShown;
                        gElementsState = ELEMENTS_OUT;
                        if (gElementsTimer < gElementsFramesOut) {
                            soundPlay(SOUND_WHOOSH, NULL);
                        }
                    } else {
                        progress = (f32) gElementsTimer / (f32) gElementsFramesShown;
                    }
                    break;
                case ELEMENTS_OUT:
                    if ((buttons & BUTTONS_ACCEPT) || gElementsTimer >= gElementsFramesOut) {
                        gElementsState = ELEMENTS_DONE;
                    } else {
                        progress = (f32) gElementsTimer / (f32) gElementsFramesOut;
                    }
                    break;
            }
        } while (progress < 0.0f && gElementsState != ELEMENTS_DONE);
        if (gElementsState != ELEMENTS_DONE) {
            menuElementsDraw(gElementsState, gElements, progress);
            done = FALSE;
        }
    }
    return done;
}

/* @implements 0x800821EC us menuElementsDraw
   WHAT IT DOES: draws a list of elements, each where its way in or out has brought it
   HOW: textures leave the drawing mode changed; it is set right before the next other element
   WAITS: no
   entry: the state, the elements up to one with content 0, how far through the state: 0 to 1
   exit: gMenuDlist; the sprite colour white again */
void menuElementsDraw(s32 state, MenuElement *elements, f32 progress) {
    s32 drewTexture;
    s32 x;
    s32 y;
    s32 fromX;
    s32 fromY;
    void *content;

    drewTexture = FALSE;
    if (state != ELEMENTS_DONE) {
        cameraDrawFlat(&gMenuDlist, &gMenuMtx);
        for (content = elements->content.any; content != NULL; content = elements->content.any) {
            if (elements->content.any != gElementHidden) {
                gxKey(gMenuDlist++, elements, gMenuKeySerial, MENU_KEY_ELEMENT);
                if (state == ELEMENTS_IN) {
                    fromX = menuFarX(elements->fromX, elements->x);
                    fromY = menuFarY(elements->fromY, elements->y);
                    x = (s32) ((elements->x - fromX) * progress) + fromX;
                    y = (s32) ((elements->y - fromY) * progress) + fromY;
                } else if (state == ELEMENTS_SHOWN) {
                    x = elements->x;
                    y = elements->y;
                } else {
                    x = (s32) ((menuFarX(elements->toX, elements->x) - elements->x) * progress) + elements->x;
                    y = (s32) ((menuFarY(elements->toY, elements->y) - elements->y) * progress) + elements->y;
                }
                switch (elements->type) {
                    case ELEMENT_TEXT:
                        fontSetBackColour(elements->typeValue1, elements->typeValue2, elements->typeValue3, elements->typeValue4);
                        fontSetColour(elements->r, elements->g, elements->b, elements->a, elements->opacity);
                        fontSelect(elements->font);
                        fontDrawAt(&gMenuDlist, x, y + gElementsOffsetY, elements->content.text, elements->align);
                        break;
                    case ELEMENT_TIME:
                        if (drewTexture) {
                            drawReset(&gMenuDlist);
                            drewTexture = FALSE;
                        }
                        gMenuSpriteOpacity = elements->opacity;
                        menuDrawTime(*elements->content.time, x - 160, -y - gElementsSpriteOffsetY + 120, elements->r, elements->g, elements->b, elements->font);
                        break;
                    case ELEMENT_NUMBER:
                        if (drewTexture) {
                            drawReset(&gMenuDlist);
                            drewTexture = FALSE;
                        }
                        menuDrawNumber(*elements->content.number, x - 160, -y - gElementsSpriteOffsetY + 120, elements->r, elements->g, elements->b, elements->opacity, elements->font, elements->align);
                        break;
                    case ELEMENT_TEXTURE:
                        texturesDraw(&gMenuDlist, elements->content.texture, x, y + gElementsOffsetY, elements->r, elements->g, elements->b, elements->opacity);
                        drewTexture = TRUE;
                        break;
                    case ELEMENT_SCALED_TEXTURE:
                        texturesDrawScaled(&gMenuDlist, elements->content.texture, x, y + gElementsOffsetY, elements->typeValue1 / 256.0f, elements->typeValue2 / 256.0f,
                                      (elements->r << 24) | (elements->g << 16) | (elements->b << 8) | elements->opacity, elements->align);
                        drewTexture = TRUE;
                        break;
                    case ELEMENT_SPRITE:
                        if (drewTexture) {
                            drawReset(&gMenuDlist);
                            drewTexture = FALSE;
                        }
                        spriteSetFrameDirect(TRUE);
                        spriteSetMode(FALSE);
                        gMenuSprites[elements->content.sprite].trans.x = x - 160;
                        gMenuSprites[elements->content.sprite].trans.y = -y - gElementsSpriteOffsetY + 120;
                        gMenuSprites[elements->content.sprite].frame = elements->font;
                        gMenuSprites[elements->content.sprite].trans.roll = elements->typeValue1;
                        gMenuSprites[elements->content.sprite].trans.pitch = elements->typeValue2;
                        gMenuSprites[elements->content.sprite].trans.yaw = elements->typeValue3;
                        gMenuSprites[elements->content.sprite].trans.scale = elements->typeValue4 / 256.0f;
                        gMenuSpriteR = elements->r;
                        gMenuSpriteG = elements->g;
                        gMenuSpriteB = elements->b;
                        gMenuSpriteA = elements->a;
                        gMenuSpriteOpacity = elements->opacity;
                        menuSpriteDraw(elements->content.sprite);
                        spriteSetFrameDirect(FALSE);
                        spriteSetMode(TRUE);
                        break;
                    case ELEMENT_BORDER:
                        menuDrawBorder(&gMenuDlist, x, y + gElementsSpriteOffsetY, elements->typeValue1, elements->typeValue2, elements->typeValue3, elements->typeValue4, elements->r, elements->g, elements->b, elements->opacity);
                        break;
                    case ELEMENT_PANEL:
                        menuPanelMake(&gMenuDlist, x, y + gElementsSpriteOffsetY, elements->typeValue1, elements->typeValue2, elements->typeValue3, elements->typeValue4,
                                      (elements->r << 24) | (elements->g << 16) | (elements->b << 8) | elements->opacity, elements->content.any);
                        break;
                }
            }
            elements++;
        }
        menuKey(gMenuDlist++, MENU_KEY_REST);
        if (drewTexture) {
            drawReset(&gMenuDlist);
        }
        gMenuSpriteR = 255;
        gMenuSpriteG = 255;
        gMenuSpriteB = 255;
        gMenuSpriteA = 0;
        gMenuSpriteOpacity = 255;
    }
}

/* menuGrown: a length of a menu's layout: larger for a player who has touch, for a finger is no cursor
   entry: the length as it is with a controller; exit: the length now */
s32 menuGrown(s32 length) {
    return dkr_touch_shown() ? (s32) (length * TOUCH_GROWS) : length;
}

/* menuTouchText: the lines that follow are as much larger, until the next fontSelect
   entry: nothing; exit: the text's size */
void menuTouchText(void) {
    fontSetSize(dkr_touch_shown() ? TOUCH_GROWS : 1.0f);
}

/* menuDrawOk
   WHAT IT DOES: draws the question OK?, and under it a small GO BACK for a player who has touch and so
        no B
   HOW: each is a thing to tap: A and B. The words are the game's own ones for it in its other languages
   entry: the middle of OK?, how far under it GO BACK is (from 26 on there is room between them), OK?'s
   number in this menu; the big font and its colours are set; exit: gMenuDlist; the big font, in white */
void menuDrawOk(s32 x, s32 y, s32 under, s32 thing) {
    static const char *const words[] = { "GO BACK", "ZURUECK", "RETOUR", "GO BACK" };
    const char *back;

    dkr_touch_pick(thing, DKR_THEN_A);
    fontDrawAt(&gMenuDlist, x, y, "OK?", TEXT_MIDDLE);
    if (dkr_touch_shown()) {
        back = words[menuLanguage()];
        fontSelect(0);
        menuTouchText();
        fontSetColour(0, 0, 0, 255, 128);
        fontDrawAt(&gMenuDlist, x + 1, y + under + 1, back, TEXT_MIDDLE);
        fontSetColour(255, 255, 255, 0, 255);
        dkr_touch_pick(THING_GO_BACK, DKR_THEN_B);
        fontDrawAt(&gMenuDlist, x, y + under, back, TEXT_MIDDLE);
        fontSelect(2);
    }
}
