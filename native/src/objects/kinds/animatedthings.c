/* animatedthings.c: things moved by the map's animation entries, and the sign that shows a level's
 * name to who drives up to it.
 */
#include "objectparts.h"
#include "kinds.h"

#define WINDOW_NAME 4                   /* the text window the name is drawn in */
#define FONT_LARGE 0
#define ALIGN_MIDDLE 12
#define SCREEN_MIDDLE 160
#define NAME_TOP 202
#define NAME_BOTTOM 222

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
        boostObj->prop0.obj = NULL;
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
   entry: the object, its entry; exit: prop0 the square of the radius, prop1 the level and
   how far the name is faded in */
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
    s32 x2;
    s32 half;
    f32 dx;
    f32 dz;
    s32 width;
    const char *name;

    racerObj = racerGetByPlayer(0);
    if (racerObj != NULL) {
        dx = obj->trans.x - racerObj->trans.x;
        dz = obj->trans.z - racerObj->trans.z;
        if (dx * dx + dz * dz < obj->prop0.f) {
            obj->prop1.h[1] += updateRate * 16;
            if (obj->prop1.h[1] > 256) {
                obj->prop1.h[1] = 256;
            }
        } else {
            obj->prop1.h[1] -= updateRate * 16;
            if (obj->prop1.h[1] < 0) {
                obj->prop1.h[1] = 0;
            }
        }
        if (obj->prop1.h[1] > 0) {
            name = levelGetName(obj->prop1.h[0]);
            width = fontTextWidth(name, 0, FONT_LARGE) + 24;
            half = width >> 1;
            x1 = SCREEN_MIDDLE - half;
            x2 = half + SCREEN_MIDDLE;
            textWindowClear(WINDOW_NAME);
            textWindowSetBox(WINDOW_NAME, x1, NAME_TOP, x2, NAME_BOTTOM);
            textWindowSetFill(WINDOW_NAME, 128, 64, 128, (obj->prop1.h[1] * 160) >> 8);
            textWindowSetBackColour(WINDOW_NAME, 0, 0, 0, 0);
            textWindowSetFont(WINDOW_NAME, FONT_LARGE);
            textWindowSetColour(WINDOW_NAME, 255, 255, 255, 0, (obj->prop1.h[1] * 255) >> 8);
            textWindowAdd(WINDOW_NAME, (x2 - x1) >> 1, ((NAME_BOTTOM - NAME_TOP) >> 1) + 2, name, 1, ALIGN_MIDDLE);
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
