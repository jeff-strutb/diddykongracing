/* lensflare.c: the lens flare: pictures along a line through the screen's middle when the camera
 * looks toward the light. A level places one object for it, and others that hide it near them.
 */
#include "weather.h"
#include "testprint.h"

#define MAX_BLOCKERS 16
#define FLARE_SPRITE_FLAGS 0x104
#define FLARE_DISTANCE 256.0f
#define COMBINE_PRIMITIVE_0 0xFFFFFF    /* the colour is the primitive's */
#define COMBINE_PRIMITIVE_1 0xFFFDF6FB

/* A picture of the flare: 16 bytes; a list ends with model 0 */
typedef struct {
    s32 model;                  /* 0x00  which of the object's models */
    u8 r, g, b, a;              /* 0x04 */
    f32 scale;                  /* 0x08 */
    f32 distance;               /* 0x0C  along the line */
} FlarePicture;

typedef struct {
    ObjectEntry common;         /* 0x00 */
    s16 pitch;                  /* 0x08 */
    s16 yaw;                    /* 0x0A */
    u8 nearSet;                 /* 0x0C  1 to 3, else none */
    u8 farSet;                  /* 0x0D */
    u8 middle;                  /* 0x0E */
    u8 fla_F;                   /* 0x0F */
    u8 r, g, b, a;              /* 0x10  what the whole screen is lit with */
} FlareEntry;

typedef struct {
    ObjectEntry common;         /* 0x00 */
    s16 radius;                 /* 0x08 */
} FlareBlockerEntry;

extern Gfx gFlareSetupDL[];
extern FlarePicture gFlareCore[];
extern FlarePicture gFlareSetA[];
extern FlarePicture gFlareSetB[];
extern FlarePicture gFlareSetC[];
extern Object *gFlareObject;
extern s32 gFlareHidden;
extern s32 gFlareBlockerCount;
extern FlarePicture *gFlareNear;
extern FlarePicture *gFlareFar;
extern FlarePicture *gFlareMiddle;
extern Vec3f gFlareDirection;
extern Object *gFlareBlockers[MAX_BLOCKERS];

s32 cameraGetLayout(void);
MtxF *cameraGetMatrix(void);
void mtxRotateVec(MtxF mtx, Vec3f *in, Vec3f *out);
void vecRotateForward(Vec3s *angle, Vec3f *point);
void cameraDrawView(Gfx **dList, Mtx **mtx);
void matrixDrawWorld(Gfx **dList, Mtx **mtx);
void spriteDraw(Gfx **dList, Mtx **mtx, Vertex **vtx, SpritePlace *place, void *sprite, s32 flags);
s32 videoGetSize(void);
void drawReset(Gfx **dList);
f32 sqrtf(f32 x);

/* @implements 0x800AC850 us flareHide
   WHAT IT DOES: hides the lens flare (unreached)
   HOW: sets the flag
   WAITS: no
   entry: nothing; exit: gFlareHidden set */
void flareHide(void) {
    gFlareHidden = TRUE;
}

/* @implements 0x800AC860 us flareShow
   WHAT IT DOES: shows the lens flare again, when there is one (unreached)
   HOW: clears the flag
   WAITS: no
   entry: nothing; exit: gFlareHidden cleared */
void flareShow(void) {
    if (gFlareObject != NULL) {
        gFlareHidden = FALSE;
    }
}

/* @implements 0x800AC880 us flareRemove
   WHAT IT DOES: takes the lens flare away when its object goes
   HOW: only if it is that object's
   WAITS: no
   entry: the object; exit: no flare */
void flareRemove(Object *obj) {
    if (obj == gFlareObject) {
        gFlareObject = NULL;
        gFlareHidden = TRUE;
    }
}

/* @implements 0x800AC8A8 us flareSet
   WHAT IT DOES: makes an object the source of the lens flare
   HOW: its entry chooses the lists of pictures and gives the angle the light comes from
   WAITS: no
   entry: the object; exit: the lists and the direction set */
void flareSet(Object *obj) {
    FlareEntry *entry;
    Vec3s angle;

    gFlareObject = obj;
    gFlareHidden = FALSE;
    entry = (FlareEntry *) gFlareObject->entry;
    switch (entry->nearSet) {
    default:
        gFlareNear = NULL;
        break;
    case 1:
        gFlareNear = gFlareSetA;
        break;
    case 2:
        gFlareNear = gFlareSetB;
        break;
    case 3:
        gFlareNear = gFlareSetC;
        break;
    }
    switch (entry->farSet) {
    default:
        gFlareFar = NULL;
        break;
    case 1:
        gFlareFar = gFlareSetA;
        break;
    case 2:
        gFlareFar = gFlareSetB;
        break;
    case 3:
        gFlareFar = gFlareSetC;
        break;
    }
    if (entry->middle == 1) {
        gFlareMiddle = gFlareCore;
    } else {
        gFlareMiddle = NULL;
    }
    angle.x = entry->yaw;
    angle.y = entry->pitch;
    angle.z = 0;
    gFlareDirection.x = 0.0f;
    gFlareDirection.y = 0.0f;
    gFlareDirection.z = -1.0f;
    vecRotateForward(&angle, &gFlareDirection);
    gFlareDirection.x = -gFlareDirection.x;
    gFlareDirection.y = -gFlareDirection.y;
    gFlareDirection.z = -gFlareDirection.z;
}

/* @implements 0x800ACA20 us flareDraw
   WHAT IT DOES: draws the lens flare and lights the whole screen with its colour
   HOW: by how straight the camera looks at the light. The pictures lie along two lines from the
        light: the light's direction mirrored in the camera's, then that mirrored back
   WAITS: no
   entry: the lists to draw to, the camera; exit: the lists moved on */
void flareDraw(Gfx **dList, Mtx **mtx, Vertex **vtx, Camera *camera) {
    Gfx *gfx;
    s32 i;
    FlarePicture *picture;
    Vec3f line;
    f32 light[3];
    f32 facing;
    f32 facing2;
    f32 facing4;
    SpritePlace place;
    f32 along;
    s32 height;
    FlareEntry *entry;
    s32 width;

    if (gFlareObject != NULL && gFlareHidden == FALSE && cameraGetLayout() == 0) {
        entry = (FlareEntry *) gFlareObject->entry;
        line.x = 0.0f;
        line.y = 0.0f;
        line.z = -1.0f;
        mtxRotateVec(*cameraGetMatrix(), &line, &line);
        facing = line.z * gFlareDirection.z + (gFlareDirection.x * line.x + gFlareDirection.y * line.y);
        if (facing > 0.0f) {
            cameraDrawView(dList, mtx);
            matrixDrawWorld(dList, mtx);
            light[0] = gFlareDirection.x * FLARE_DISTANCE + camera->trans.x;
            light[1] = gFlareDirection.y * FLARE_DISTANCE + camera->trans.y;
            light[2] = gFlareDirection.z * FLARE_DISTANCE + camera->trans.z;
            facing2 = facing * facing;
            facing4 = facing2 * facing2;
            along = 2 * facing;
            line.x = along * line.x - gFlareDirection.x;
            line.y = along * line.y - gFlareDirection.y;
            line.z = along * line.z - gFlareDirection.z;
            place.trans.yaw = 0;
            place.trans.pitch = 0;
            place.trans.roll = 0;
            for (i = 0; i < 3; i++) {
                if (i == 0) {
                    picture = gFlareMiddle;
                } else if (i == 1) {
                    picture = gFlareNear;
                } else {
                    picture = gFlareFar;
                }
                if (picture != NULL) {
                    while (picture->model > 0) {
                        place.trans.x = light[0];
                        place.trans.y = light[1];
                        place.trans.z = light[2];
                        if (i != 0) {
                            place.trans.x += picture->distance * line.x;
                            place.trans.y += picture->distance * line.y;
                            place.trans.z += picture->distance * line.z;
                        }
                        place.trans.scale = picture->scale * facing2;
                        gDPSetPrimColor((*dList)++, 0, 0, picture->r, picture->g, picture->b, (s32) (picture->a * facing4));
                        spriteDraw(dList, mtx, vtx, &place, gFlareObject->models[picture->model], FLARE_SPRITE_FLAGS);
                        picture++;
                    }
                }
                if (i == 1) {
                    along = 2 * (gFlareDirection.z * line.z + (line.x * gFlareDirection.x + line.y * gFlareDirection.y));
                    line.x = along * gFlareDirection.x - line.x;
                    line.y = along * gFlareDirection.y - line.y;
                    line.z = along * gFlareDirection.z - line.z;
                }
            }
            width = videoGetSize();
            height = (width >> 16) & 0xFFFF;
            width &= 0xFFFF;
            gfx = *dList;
            gSPDisplayList(gfx++, gFlareSetupDL);
            gDPSetPrimColor(gfx++, 0, 0, entry->r, entry->g, entry->b, (s32) (entry->a * facing4));
            gDPSetCombine(gfx++, COMBINE_PRIMITIVE_0, COMBINE_PRIMITIVE_1);
            gDPFillRectangle(gfx++, 0, 0, width, height);
            gDPPipeSync(gfx++);
            *dList = gfx;
            drawReset(dList);
        }
    }
}

/* @implements 0x800ACF60 us flareAddBlocker
   WHAT IT DOES: notes an object that hides the flare from a camera near it
   HOW: at the end of the list, up to 16
   WAITS: no
   entry: the object; exit: it is in gFlareBlockers */
void flareAddBlocker(Object *obj) {
    if (gFlareBlockerCount < MAX_BLOCKERS) {
        gFlareBlockers[gFlareBlockerCount] = obj;
        gFlareBlockerCount++;
    } else {
        testPrint("\nMaximum limit of %d lens flare switches, per level, has been exceeded.", MAX_BLOCKERS);
    }
}

/* @implements 0x800ACF98 us flareRemoveBlocker
   WHAT IT DOES: takes an object out of that list
   HOW: finds it and moves the later ones down
   WAITS: no
   entry: the object; exit: it is not in gFlareBlockers */
void flareRemoveBlocker(Object *obj) {
    s32 i;
    s32 found;

    found = FALSE;
    i = 0;
    while (i < gFlareBlockerCount && !found) {
        if (obj == gFlareBlockers[i]) {
            found = TRUE;
        }
        i++;
    }
    if (found) {
        gFlareBlockerCount--;
        for (i--; i < gFlareBlockerCount; i++) {
            gFlareBlockers[i] = gFlareBlockers[i + 1];
        }
    }
}

/* @implements 0x800AD030 us flareCheckBlockers
   WHAT IT DOES: hides the flare while the camera is near one of the objects that hide it
   HOW: compares the distance to each with the radius in its entry
   WAITS: no
   entry: the camera; exit: gFlareHidden */
void flareCheckBlockers(Camera *camera) {
    s32 i;
    f32 x;
    f32 y;
    f32 z;
    FlareBlockerEntry *entry;
    Object *obj;

    gFlareHidden = FALSE;
    if (gFlareBlockerCount > 0 && gFlareObject != NULL) {
        for (i = 0; i < gFlareBlockerCount; i++) {
            obj = gFlareBlockers[i];
            entry = (FlareBlockerEntry *) obj->entry;
            x = camera->trans.x - obj->trans.x;
            y = camera->trans.y - obj->trans.y;
            z = camera->trans.z - obj->trans.z;
            if (sqrtf(x * x + y * y + z * z) < entry->radius) {
                gFlareHidden = TRUE;
            }
        }
    }
}
