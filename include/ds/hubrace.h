/* hubrace.h: a challenge of Taj in the open world: the three races, the candles to put out, the tokens to collect. One
   object runs it; what the five share is in hubchallenge.cpp, the rest is reached through the table. Include hubobjects.h
   first. */
#ifndef HUBRACE_H
#define HUBRACE_H

struct CrossLine : Thing {
    Vec normal;                                 /* 48 */
};

struct StartBoost { u8 pad00[0x24]; };

/* Taj on his carpet. */
struct Rival : Thing {
    u8 pad48[0x40];
    fx32 *lengths;                              /* 88: how far it is from the start to each point of his way */
    s32 points;                                 /* 8C */
    u8 pad90[0x1C];
    fx32 along;                                 /* AC: how far he has come in this lap */
    u8 padB0[0x30];
    Vec velocity;                               /* E0 */
    fx32 speed;                                 /* EC */
    u8 padF0[0x230];
    u8 racing;                                  /* 320 */
    u16 lap;                                    /* 322 */
};

/* A part of the display. */
struct HudPart {
    virtual void v00();
    virtual void v04();
    virtual void v08();
    virtual void v0C();
    virtual void v10();
    virtual void v14();
    virtual void v18();
    virtual void v1C();
    virtual void v20();
    virtual void v24();
    virtual void tell(s32 message, s32 value);  /* +28 */
    u8 pad04[0x6C];
    fx32 size;                                  /* 70 */
};

enum { CHALLENGE_CAR, CHALLENGE_HOVER, CHALLENGE_PLANE, CHALLENGE_CANDLES, CHALLENGE_TOKENS };

struct Challenge : Thing {
    virtual void run();                         /* +20: a frame of it */
    virtual void won();                         /* +24: notes it in the progress */
    virtual BOOL outro(BOOL first);             /* +28: TRUE when it is over */
    virtual void makeHud();                     /* +2C */
    virtual void showHud();                     /* +30 */
    virtual void hideHud();                     /* +34 */
    virtual void removeHud();                   /* +38 */
    virtual void start(s32 which);              /* +3C */
    Player *player;                             /* 48 */
    s32 which;                                  /* 4C */
    Input input;                                /* 50 */
    s32 f60;
    Sprite *title;                              /* 64: ready, go, or lost */
    Rival *rival;                               /* 68 */
    CrossLine *line;                            /* 6C */
    fx32 light;                                 /* 70: of both screens, -16 is black */
    u32 frames;                                 /* 74: since think was set */
    Think lastThink;                            /* 78 */
    StartBoost boost;                           /* 80 */
    s32 sound;                                  /* A4 */
    fx32 volume;                                /* A8 */
    u8 givenUp;                                 /* AC */
    u8 musicPending;                            /* AD: the music of the island is still being loaded */
};

extern "C" {
extern ObjectList *gObjects;
extern void *gAreas;                        /* the triggers of the level */
extern const Think challengeThinkCountdown;
extern const Think challengeThinkIdle;
extern const Think challengeThinkRun;
extern const Think challengeThinkEnded;
extern const Think challengeThinkEnded2;
extern const Think challengeThinkWon;
extern const Think challengeThinkWon2;
extern const Think challengeThinkLost;
extern const Think challengeThinkLost2;
extern const Think challengeThinkLost3;

void challengeUpdate(Challenge *self);
void challengeStart(Challenge *self);
BOOL challengeLineIsCrossed(Challenge *self);
Challenge *challengeEnd(Challenge *self);
BOOL crossLineIsCrossed(CrossLine *self, Vec *pos, Vec *velocity, fx32 radius);

void musicSetTempo(fx32 speed);                 /* of the music */
void *pauseGetMenu(void);                      /* the map */
HudPart *hudAdd(s32 part, s32 x, s32 y, s32 a, s32 how, s32 from, s32 frames, fx32 speed);
HudPart *hudAddUsual(s32 part, s32 x, s32 y, s32 a, s32 how);
void hudDrop(s32 part, s32 a);
void racerPlace(Player *player, fx32 x, fx32 y, fx32 z, s32 yaw);
void racerSetControl(Player *player, s32 control);
void guideArrowPointAt(Thing *arrow, Thing *to);    /* points at it */
void guideArrowEnd(Thing *arrow);               /* fades and goes */
Placement *hubFindStart(World *world, s32 id);
void candleRelight(Thing *candle, BOOL lit);
void candleStartEffects(Thing *candle);
void candleStopEffects(Thing *candle);
void tajEndChallenge(Thing *taj, BOOL won);
void tajBodyToPlace(Thing *taj);
void G2x_SetBlendBrightness_(u32 reg, s32 planes, s32 light);
void G2x_ChangeBlendBrightness_(u32 reg, s32 light);
}

#define BLEND_MAIN 0x04000050
#define BLEND_SUB 0x04001050
#endif
