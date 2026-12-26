/* camera.h: the cameras of the game, and the control that holds the one in use and leads over to the next. */
#ifndef CAMERA_H
#define CAMERA_H
#include "ds.h"

struct Camera;
struct CameraControl;
typedef void (Camera::*CameraView)(Vec *eye, Vec *target);      /* makes the matrix */
typedef void (CameraControl::*CameraBlend)();                   /* one step from the old camera to the new */

/* Camera.setKind: what `target` holds */
enum { CAMERA_LOOKS_AT, CAMERA_TURNS };                         /* a place; three angles */

struct Camera {
    virtual void *getOwner();                   /* +00: the racer it belongs to, or NULL */
    virtual void update();                      /* +04 */
    virtual Camera *destroy();                  /* +08 */
    virtual Camera *del();                      /* +0C */
    Vec moved;                                  /* 04: by how much in the last frame */
    Vec eye;                                    /* 10 */
    Vec target;                                 /* 1C */
    Vec up;                                     /* 28 */
    Mtx43 matrix;                               /* 34 */
    Vec back;                                   /* 64: from the target to the eye, length 1 */
    Vec right;                                  /* 70 */
    Vec top;                                    /* 7C */
    CameraView view;                            /* 88 */

    void cameraViewLookingAt(Vec *eye, Vec *target);
    void cameraViewTurned(Vec *eye, Vec *target);
};                                              /* 90 */

/* cameraControlChange: what is led over from the old camera */
enum {
    CAMERA_TARGET_AT_ONCE = 1, CAMERA_EYE_AT_ONCE = 2,
    CAMERA_TARGET_FROM_EYE = 4,                 /* the way from the eye to the target is led over, not the target */
    CAMERA_KEEP_OLD = 8                         /* the old camera is not deleted */
};
enum { BLEND_NONE, BLEND_LINEAR, BLEND_SINE, BLEND_ROUND, BLEND_APPROACH, BLEND_APPROACH_FASTER };

struct CameraControl {
    Camera *camera;                             /* 00 */
    u32 flags;                                  /* 04 */
    Vec fromEye;                                /* 08 */
    Vec fromTarget;                             /* 14 */
    fx32 part;                                  /* 20: how far it is led over, 0 to 1 */
    fx32 step;                                  /* 24 */
    Vec eye;                                    /* 28: what is shown while it is led over */
    Vec target;                                 /* 34 */
    union { Vec now; struct { fx32 from, to; } distance; } eyeWay;      /* 40 */
    union { Vec now; struct { fx32 from, to; } angle; } targetWay;      /* 4C */
    _Bool locked;                               /* 58: the camera stays */
    CameraBlend blend;                          /* 5C: NULL while none is led over */

    void cameraBlendLinear();
    void cameraBlendSine();
    void cameraBlendRound();
    void cameraBlendApproach();
    void cameraBlendApproachFaster();
};

/* a line of points that something moves along */
typedef struct {
    u8 pad00[0x10];
    fx32 *starts;                               /* 10: the length up to each point */
    s32 count;                                  /* 14 */
    u8 pad18[0x1C];
} CameraPath;                                   /* 34 */

/* behind a racer; the base of it is in chaseCamera */
struct ChaseCamera : Camera {
    virtual void aim();                         /* +10 */
    virtual void setAngles();                   /* +14 */
    fx32 pitch, yaw, roll;                      /* 90 */
    u8 pad9C[0x10];
    fx32 distance;                              /* AC */
    fx32 distanceWant;                          /* B0 */
    fx32 distanceUsual;                         /* B4 */
    u8 padB8[0x18];
    Vec focus;                                  /* D0 */
    Vec offset;                                 /* DC: of the focus from the racer */
    u8 padE8[0x20];
    struct Racer *racer;                        /* 108 */
    fx32 lean;                                  /* 10C: yaw added by the steering */
};

/* round an object */
struct OrbitCamera : Camera {
    struct Placed *object;                      /* 90 */
    fx32 distance;                              /* 94 */
    fx32 sine, cosine;                          /* 98: of the angle from straight above */
    s32 angle;                                  /* A0: 0x100000 to a turn */
    s16 speed;                                  /* A4 */
    Vec way;                                    /* A8 */
    void *track;                                /* B4: it does not go through its walls */
};

/* along a path; the angles stay */
struct PathCamera : Camera {
    CameraPath path;                            /* 90 */
    fx32 at;                                    /* C4 */
    fx32 speed;                                 /* C8 */
};                                              /* CC */
struct PathTurnCamera : PathCamera { Mtx33 matrixThere; };                      /* CC: how the path runs where it is */
struct PathObjectCamera : PathCamera { struct Placed *object; };                /* CC: looks at it */
struct PathPathCamera : PathCamera { CameraPath path2; fx32 at2, speed2; };     /* CC: looks at what goes along another path */

/* stands still and looks at an object */
struct ObjectCamera : Camera { struct Placed *object; };                        /* 90 */

/* a point of a course with a number, as designers set them for cameras */
typedef struct { u8 pad00[8]; Vec pos; s32 id; Vec rot; } CameraPoint;

#endif
