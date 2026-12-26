/* tapobject.h: objects of a course that can be tapped with the pen: they have a zone on the touch screen that follows
   them. Include it inside extern "C", after worldobject.h. */
#ifndef DS_TAPOBJECT_H
#define DS_TAPOBJECT_H

struct TapObject : VisibleObject {
    virtual void v34(); virtual void v38(); virtual void v3C();
    virtual BOOL placeZone(fx32 distance);      /* +40: where it is on the screen; FALSE when it is not on it */
    virtual void tapped();                      /* +44 */
    virtual void showZone(BOOL on);             /* +48 */
    u8 pad078[0x110];
    u8 touchId[0x2C];                           /* 188: what the pen's zones know it by */
    u8 zone[0x2C];                              /* 1B4 */
    u8 zoneOn;                                  /* 1E0 */
    u8 pad1E1[0xF];
    fx32 seenRange;                             /* 1F0: the square of the distance from where it can be tapped */
    fx32 boxX, boxY, boxZ;                      /* 1F4 */
    s32 screenX, screenY;                       /* 200 */
    u8 pad208[4];
    s32 screenSize;                             /* 20C */
    fx32 zoneSize;                              /* 210 */
    fx32 zoneUp;                                /* 214: how far its middle is over the place */
    u8 pad218[4];
};                                              /* 21C */

typedef struct { u8 pad00[0xC]; fx32 width, height; s32 colour; } TapPicture;            /* 18 */

/* one that is a flat picture */
struct TapFigure : TapObject {
    u8 shown;                                   /* 21C */
    TapPicture picture;                         /* 220 */
    s32 asset;                                  /* 238 */
    u8 pad23C[0x20];
};                                              /* 25C */

/* the numbers of a flip book's present picture */
typedef struct { s16 frame, image, palette; u16 param; void *set; } TapFlip;           /* 0C */

/* the flags of a body: 1 off, 2 the way of the frame is tried and not the place alone */
#define BODY_FLAGS(b) (*(u32 *) &(b)->pad24[4])

extern void *gColliders;                        /* all bodies */
extern void *gNodes;                        /* all zones of the pen */

extern BOOL touchIsDown(void);                                /* the pen is down */
extern BOOL touchIsPressed(void);                                /* it has just come down */
extern void *touchPictureInit(void *self);
extern void *touchPictureDestroy2(void *self);
extern void touchPictureStart(void *self);
extern void touchObjectStart(void *self);
extern void touchObjectCheck(void *self, s32 hidden);              /* puts the zone where the object is */
extern void *touchModelDestroy2(void *self);
extern void touchModelUpdate(void *self);
extern void colliderInit(ObjectBody *body);
extern void colliderListTake(void *bodies, ObjectBody *body);
extern BOOL areaTreeFindGround(void *ground, Vec *from, Vec *to, s32 a, s32 b, s32 c);       /* down to the ground */
extern void texFlipInit(TapFlip *flip, s32 file, s32 a);
extern void texFlipSetFrame(TapFlip *flip, ObjectLight *out, s32 frame);
extern void texFlipDestroy(TapFlip *flip);
extern void billboardDraw(void *eye, GXDLInfo *info, Vec *at, fx32 width, fx32 height, s32 colour, ObjectLight *picture);
extern const void *vtShot[];               /* a body's */

static inline void vecSet(Vec *v, fx32 x, fx32 y, fx32 z)
{
    v->x = x;
    v->y = y;
    v->z = z;
}

/* it stands so far over its object's place */
static inline void bodyStandAt(ObjectBody *body, const Vec *pos, fx32 up)
{
    fx32 x = pos->x;
    fx32 y = pos->y;
    fx32 z = pos->z;
    y += up;
    vecSet(&body->from, x, y, z);
    vecSet(&body->to, x, y, z);
}

#endif
