/* racer.h: what a racer keeps beside its object (Object.data.racer). A boss is a racer too.
 */
#ifndef RACER_H
#define RACER_H

struct SoundPoint;
struct SoundState;
struct VehicleSound;

typedef struct Racer {
    s16 playerIndex;                /* 0 to 3 for a player, -1 for the computer */
    s8 racerIndex;
    s8 characterId;
    f32 cameraSpeedZoom;
    f32 animationPlace;
    struct SoundState *skidSound;
    struct SoundState *unusedSkidSound;
    struct SoundState *surfaceSound;
    struct SoundState *unusedCarSound;
    struct SoundState *squashSound;
    struct SoundPoint *voiceSound;
    u16 lastVoice;
    u16 lastVoiceKind;
    f32 forwardSpeed;               /* along the way it faces, below 0 is ahead */
    f32 sideSpeed;
    f32 upSpeed;
    f32 backX;
    f32 backY;
    f32 backZ;
    f32 upX;
    f32 upY;
    f32 upZ;
    f32 sideX;
    f32 sideY;
    f32 sideZ;
    f32 prevX;
    f32 prevY;
    f32 prevZ;
    f32 pathX;
    f32 pathY;
    f32 pathZ;
    f32 cameraHeightLag;
    f32 drawX;
    f32 drawY;
    f32 drawZ;
    f32 boxPushX;
    f32 boxPushZ;
    f32 stretch;
    f32 stretchWanted;
    f32 cameraAhead;
    f32 downZ;
    f32 downX;
    f32 downY;
    f32 wayLeft;                    /* of the way to the next checkpoint: 1 at the last one, 0 at the next */
    f32 pathStep;
    f32 wheelTurn;
    f32 throttle;
    f32 brake;
    f32 waterDepth;
    f32 buoyancy;
    f32 cameraSwing;
    f32 drawLift;
    f32 hoverFall;
    f32 wheelPlaces[12];            /* x, y and z of each of the four in the world */
    struct Object *door;            /* the exit it drives into, NULL: none */
    s32 slideYaw;
    s32 lastTurnYaw;
    struct VehicleSound *vehicleSound;
    f32 bouncePushX;
    f32 bouncePushZ;
    f32 aiSpeed;
    s32 lapTimes[6];                /* in sixtieths of a second */
    struct Object *itemTarget;
    struct Object *heldObject;
    struct Object *holder;          /* who holds it still */
    struct Object *airZipper;
    struct Object *positionArrow;
    struct Object *carrier;
    struct Object *loopNode;
    struct Object *markerOrLoopNode;
    s16 drawYaw;
    s16 drawPitch;
    s16 drawRoll;
    s16 drawPitchWanted;
    s16 moveYaw;
    s16 headYaw;
    s16 headYawWanted;
    s16 counterSteerTime;
    s16 itemPictureStill;
    s8 balloonKind;
    s8 balloonUses;
    s8 balloonLevel;
    s8 magnetTime;
    struct SoundState *magnetSound;
    struct SoundPoint *shieldSound;
    struct SoundPoint *bananaSound;
    s8 magnetKind;
    s8 bananas;
    s8 hitKind;
    s8 bananasToDrop;
    s8 shieldKind;
    s16 stickShakeTime;
    s16 hitTime;
    s16 shieldTime;
    s16 checkpointsPassed;
    s8 nextCheckpoint;
    s8 lap;
    s8 lapShown;
    s8 magnetPulled;
    s16 cameraYaw;
    s16 gateYaw;
    s16 loopTime;
    s16 bounceTurn;
    s16 cameraYawLag;
    s16 heading;
    s16 bodyYaw;
    s16 groundRoll;
    s16 lean;
    s16 checkpointDistance;
    s16 racePlace;
    s16 finishPlace;
    s16 place;
    s16 placeSteadyCount;
    s16 placeChangeTime;
    s16 pathSide;
    s16 pathHeight;
    s16 pathYaw;
    s16 pathPitch;
    s16 pathYawBefore;
    s16 pathPitchBefore;
    s16 aiTime;
    u8 onBranch;
    u8 aiWant;
    s8 pathIndex;
    s8 startVehicle;
    s8 aiSkill;
    u8 aiState;
    u8 aiLastNode;
    s8 eggsInNest;
    s8 cameraPoint;
    s8 stickShake;
    s8 bounceTime;
    s8 boostTime;                   /* ticks */
    s8 trickState;
    s8 trickRest;
    s8 vehicle;                     /* 0: car, 1: hovercraft, 2: plane, from 3 on the others */
    s8 vehicleBefore;
    s8 finished;
    s8 finishedTime;
    s8 spins;
    u8 wheelSurfaces[4];            /* what each wheel is on, 255: nothing */
    s8 airState;
    s8 steering;
    s8 wheelsDown;
    s8 wheelBits;
    s8 objectWheelBits;
    s8 floatTime;
    s8 slideSide;
    s8 frameCount;
    s8 steeringY;
    s8 doubleTapTime;
    s8 trickWanted;
    s8 squashTime;
    u8 skidFrames;
    u8 eventFlags;
    u8 thrownBack;
    u8 tumbling;
    u8 animationState;
    u8 animationFlags;
    u8 startPressed;
    u8 airZipperHit;
    s8 bumpPause;
    u8 opacity;
    s8 turnSign;
    s8 turnSignTime;
    s8 turnRoundSide;
    s8 hopPause;
    u8 wrongWayTime;
    s8 ttCamNode;
    u8 boxEffect;
    u8 boxStrength;
    s8 doorTime;
    s8 fullUpdateTime;
    s8 silverCoins;
    s8 boostKind;
    s16 slowTime;
    s16 darkTime;
    u8 aiFlags;
    u8 lamps;                       /* the brake lamps: how far they are lit in the low 4 bits, B held in bit 7 */
    u8 aiLastPlace;
    u8 aNotHeld;
    u16 nextSound;
    u8 nextSoundDelay;
    s8 zUsed;
    s8 arenaFloor;
    s8 stuckTime;
    s8 backOutTime;
    s8 backOutPause;
    struct SoundState *itemSound;
    struct SoundState *landSound;
    struct SoundState *bumpSound;
    f32 bigPlace;                   /* of Taj and Wizpig (objects/bigracer.c): where their animation is */
    f32 bigCarpet;                  /* and the carpet's */
    f32 bigRoom;                    /* from him to what is over him */
    f32 bigAfloat;                  /* how much higher he is drawn over water and lava */
    s16 bigPitch;                   /* how he is drawn, on top of drawPitch and drawRoll */
    s16 bigRoll;
    s8 bigMotion;                   /* his animation: the plane's code has numbers of its own for it */
    s8 bigFlies;
    s8 bigBack;                     /* his animation goes backwards */
} Racer;

/* Racer.positionArrow: as deep as this in the view it has the scale 1, and farther away a larger one; over a
 * racer that is nearer than the second there is none */
#define ARROW_DEPTH 265.0f
#define ARROW_NEAREST 1500.0f

#endif
