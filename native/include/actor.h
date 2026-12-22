/* actor.h: the objects that move by keys (behaviour 49) in cutscenes and in the background. A track
 * is a row of keys with one number; the first makes the object, the actor, and the actor runs
 * through all of them on a curve. src/objects/actorpath.c moves them.
 */
#ifndef ACTOR_H
#define ACTOR_H

#include "game.h"

#define KEY_ANY_CUTSCENE 20

/* ActorKey.place: where the key is, if not where the map has it */
#define KEY_AT_CAMERA 1                 /* where the camera is now */
#define KEY_SET_TO_CAMERA 18            /* the actor's first key is moved to the camera */
#define KEY_SET_TO_RACER 10             /* and 7 above: moved to a racer */

/* ActorKey.loopMode: what the animation does at its end */
#define ACTOR_LOOP 0
#define ACTOR_LOOP_BACK 1
#define ACTOR_STOP 2
#define ACTOR_ONCE_BACK 3

/* ActorKey.turnMode */
#define TURN_SPIN 1
#define TURN_ALONG_PATH 2
#define TURN_TO_TARGET 3

/* ActorKey.fadeFlags */
#define ACTOR_FADE_OUT 1
#define ACTOR_FADE_FROM_END 2

/* A key as the level's map places it */
typedef struct ActorKey {
    ObjectEntry common;         /* 0x00 */
    u8 roll;                    /* 0x08  a turn is 256 */
    u8 pitch;                   /* 0x09 */
    u8 yaw;                     /* 0x0A */
    u8 scale;                   /* 0x0B  64: as the object's kind has it */
    s16 objectId;               /* 0x0C  -1: none */
    s16 delay;                  /* 0x0E  ticks before it starts, below 0: waits to be started */
    s8 track;                   /* 0x10 */
    s8 order;                   /* 0x11  0 is the first */
    s8 animationId;             /* 0x12  below 0: goes on with the one it has */
    s8 particleFlags;           /* 0x13 */
    s8 speed;                   /* 0x14  in tenths, below 0: as before */
    s8 startsTrack;             /* 0x15 */
    u8 animFrame;               /* 0x16 */
    s8 animSpeed;               /* 0x17 */
    u8 loopMode;                /* 0x18 */
    u8 turnMode;                /* 0x19 */
    s8 spinYaw;                 /* 0x1A */
    s8 spinPitch;               /* 0x1B */
    s8 spinRoll;                /* 0x1C */
    s8 loopTo;                  /* 0x1D  the key to go on with after the last, below 0: stops */
    u8 sound;                   /* 0x1E  0: none, 255: stops the one that plays */
    s8 music;                   /* 0x1F  -2: stops it */
    s8 buttons;                 /* 0x20  bits: A, B and Start start it */
    s8 cutscene;                /* 0x21 */
    s8 place;                   /* 0x22 */
    s8 key_23;                  /* 0x23 */
    s16 pause;                  /* 0x24 */
    s8 hideWhenDone;            /* 0x26 */
    u8 text;                    /* 0x27  255: none */
    s8 signal;                  /* 0x28  below 0: none */
    s8 effect;                  /* 0x29 */
    s8 nextCutscene;            /* 0x2A  below 0: none */
    s8 effectTime;              /* 0x2B */
    s8 target;                  /* 0x2C  the track of the object it looks at */
    s8 straight;                /* 0x2D  lines between the keys, not curves */
    s8 effectColour;            /* 0x2E */
    s8 fadeFlags;               /* 0x2F */
    s8 musicFade;               /* 0x30 */
} ActorKey;

/* What an object that is moved by keys keeps (Object.data), of whatever kind it is: all of them have
 * this, and what the kinds add for themselves is here too */
typedef struct ActorState {
    f32 along;                  /* between key and the next, 0 to 1 */
    f32 step;                   /* what is added to it in a tick */
    f32 speed;
    f32 baseSpeed;              /* the last speed a key gave */
    f32 animFrame;
    f32 animSpeed;
    struct SoundState *sound;   /* the one a key started */
    Object *key;                /* the first key's object */
    struct SoundPoint *movingSound; /* of the solid kinds that are heard while they move (96, 97, 101, 102) */
    s16 soundId;                /* a sound of its own is chosen elsewhere */
    s16 keyIndex;               /* in its track */
    s16 track;                  /* also the character, of those that can be chosen */
    s16 delay;                  /* ticks until it starts, below 0: waits to be started */
    u8 loopMode;
    u8 animBackwards;
    u8 turnMode;
    s8 particleFlags;
    s8 view;                    /* the camera it belongs to */
    s8 spinYaw;
    s8 spinPitch;
    s8 spinRoll;
    u8 buttons;
    s8 act_35;
    s16 pause;
    s8 nextSound;
    s8 music;
    s8 hideWhenDone;
    u8 effect;                  /* 127, 255: none; bit 7: does not stay */
    u8 effectTime;
    s8 cutscene;
    s8 target;
    s8 straight;
    s8 effectColour;
    s8 fadeFlags;
    u8 opacity;
    s8 musicFade;
    s8 priority;                /* of a camera (kind 51), the latest is the highest */
    s8 started;
} ActorState;

#endif
