/* animatedthings.c: things moved by the map's animation entries, and the sign that shows a level's
 * name to who drives up to it.
 */
#include "objectparts.h"
#include "kinds.h"

#define WINDOW_NAME 4                   /* the text window the name is drawn in */
#define FONT_LARGE 0
#define ALIGN_MIDDLE 12
#define SCREEN_MIDDLE 160

extern s32 osTvType;                  /* the television's kind: 0 is PAL */

s32 actorUpdate(Object *obj, s32 updateRate, Object *camera);
Object *boostObject(s32 index);
void boostShow(Object *obj, s32 index, s32 vehicle, s32 kind, s32 isOn);
Object *racerGetByPlayer(s32 player);
s32 menuIsTracksMode(void);
void objectFree(Object *obj);
char *levelGetName(s32 level);
s32 fontTextWidth(char *text, s32 x, s32 font);
void textWindowSetBox(s32 window, s32 x1, s32 y1, s32 x2, s32 y2);
void textWindowSetFont(s32 window, s32 font);
void textWindowSetFill(s32 window, s32 red, s32 green, s32 blue, s32 alpha);
void textWindowSetColour(s32 window, s32 red, s32 green, s32 blue, s32 alpha, s32 opacity);
void textWindowSetBackColour(s32 window, s32 red, s32 green, s32 blue, s32 alpha);
void textWindowAdd(s32 window, s32 x, s32 y, char *text, s32 number, s32 alignment);
void textWindowClear(s32 window);
void textWindowShow(s32 window);
void textWindowHideSprites(s32 window);

/* @implements 0x80042998 us boostedThingUpdate
   WHAT IT DOES: moves an animated thing that flies with a boost burning behind it
   HOW: takes the last of the boosts and keeps it burning at full size
   WAITS: no
   entry: the object, the frame's ticks; exit: the boost */
void boostedThingUpdate(Object *obj, s32 updateRate) {
    Object *boostObj;
    BoostEffect *boost;

    actorUpdate(obj, updateRate, obj);
    boostObj = boostObject(-1);
    if (boostObj != NULL) {
        boost = boostObj->data.any;
        boostObj->prop0.i = 0;
        if (boost != NULL) {
            boost->phase += updateRate;
            boost->state = 2;
            boost->size = 1.0f;
            boostShow(obj, -1, 2, 1, 1);
        }
    }
}

/* @implements 0x80042A1C us levelNameInit
   WHAT IT DOES: sets up the place where a level's name is shown
   HOW: keeps the square of its radius
   WAITS: no
   entry: the object, its entry; exit: prop0 and prop1 */
void levelNameInit(Object *obj, LevelNameEntry *entry) {
    obj->prop0.f = entry->radius * 8.0f;
    obj->prop0.f = obj->prop0.f * obj->prop0.f;
    obj->prop1.h[0] = entry->level;
    obj->prop1.h[1] = 0;
    if (menuIsTracksMode()) {
        objectFree(obj);
    }
    textWindowHideSprites(WINDOW_NAME);
}

/* @implements 0x80042A90 us levelNameUpdate
   WHAT IT DOES: shows a level's name in a box at the bottom while the first player is near
   HOW: fades it in and out in 16 ticks; the box is as wide as the name
   WAITS: no
   entry: the object, the frame's ticks; exit: the text window */
void levelNameUpdate(Object *obj, s32 updateRate) {
    Object *racerObj;
    s32 x1;
    s32 y1;
    s32 x2;
    s32 y2;
    s32 half;
    LevelNameProps *props;
    f32 dx;
    f32 dz;
    s32 width;
    char *name;

    racerObj = racerGetByPlayer(0);
    if (racerObj != NULL) {
        dx = obj->trans.x - racerObj->trans.x;
        dz = obj->trans.z - racerObj->trans.z;
        props = (LevelNameProps *) &obj->prop0;
        if (dx * dx + dz * dz < props->radiusSquared) {
            props->fade += updateRate * 16;
            if (props->fade > 256) {
                props->fade = 256;
            }
        } else {
            props->fade -= updateRate * 16;
            if (props->fade < 0) {
                props->fade = 0;
            }
        }
        if (props->fade > 0) {
            name = levelGetName(props->level);
            width = fontTextWidth(name, 0, FONT_LARGE) + 24;
            half = width >> 1;
            x1 = SCREEN_MIDDLE - half;
            x2 = half + SCREEN_MIDDLE;
            if (osTvType == 0) {
                y1 = 224;
                y2 = 248;
            } else {
                y1 = 202;
                y2 = 222;
            }
            textWindowClear(WINDOW_NAME);
            textWindowSetBox(WINDOW_NAME, x1, y1, x2, y2);
            textWindowSetFill(WINDOW_NAME, 128, 64, 128, (props->fade * 160) >> 8);
            textWindowSetBackColour(WINDOW_NAME, 0, 0, 0, 0);
            textWindowSetFont(WINDOW_NAME, FONT_LARGE);
            textWindowSetColour(WINDOW_NAME, 255, 255, 255, 0, (props->fade * 255) >> 8);
            textWindowAdd(WINDOW_NAME, (x2 - x1) >> 1, ((y2 - y1) >> 1) + 2, name, 1, ALIGN_MIDDLE);
            textWindowShow(WINDOW_NAME);
        }
    }
}

/* @implements 0x80042CD0 us turningThingUpdate
   WHAT IT DOES: moves an animated thing that turns its frames all the time
   HOW: eight parts of a frame a tick
   WAITS: no
   entry: the object, the frame's ticks; exit: the object */
void turningThingUpdate(Object *obj, s32 updateRate) {
    actorUpdate(obj, updateRate, obj);
    obj->animFrame = (obj->animFrame + updateRate * 8) & 0xFF;
}
