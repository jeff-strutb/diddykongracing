/* voicerecorderopen.cpp: the screen where a player records a voice of his own, first part: how it is made and taken
   down, its frame, and the drawing of one column of the wave. The states are in voicerecorder.cpp. */
#include "ds.h"
#include "nitro.h"
#include "menuparts.h"
#include "yesno.h"

typedef struct { u8 pad00[0x40]; } RecorderCanvas;
typedef struct { s16 cell, palette; s32 x, y; } RecorderButton;
typedef struct { u16 colour[16]; } WaveColours;
typedef struct { u8 pad00[0xB8]; s32 align; } RecorderText;     /* a text of the menus: 0 stands on its middle */

#define NO_VOICE 0xFFFF
#define WAVE_MIDDLE 31

struct VoiceRecorder : Actor {
    void recorderStateDelete();
    void recorderStateLeave();
    void recorderStateReady();
    void recorderStateRecord();
    void recorderStateReopen();
    Actor *hint;                                /* 48 */
    s32 hintTime;                               /* 4C */
    RecorderText *noVoiceText;                  /* 50 */
    Sprite *buttons[4];                         /* 54 */
    s32 oldBackground;                          /* 64 */
    RecorderCanvas waves[2];                    /* 68 */
    u8 wavesReady;                              /* E8 */
    u8 column;                                  /* E9 */
    u8 padEA[2];
    u64 drawnTo;                                /* EC */
    u8 closed;                                  /* F4 */
    u8 leaving;                                 /* F5 */
    u8 save;                                    /* F6 */
    u8 padF7;
    s32 slot;                                   /* F8 */
    s32 sound;                                  /* FC */
    u8 pad100[8];
    void *sample;                               /* 108 */
    void *recorded;                             /* 10C */
    s32 job;                                    /* 110 */
    YesNo *question;                            /* 114 */
};

typedef void (VoiceRecorder::*VoiceRecorderState)();

extern "C" {

extern u8 vtVoiceRecorder[];
extern const ActorState recorderOpenFirst;
extern const VoiceRecorderState recorderReady3, recorderReopening, recorderLeaveAsked, recorderRecordTest1, recorderRecordTest2,
    recorderReopenTest, recorderDeleteTest1, recorderDeleteTest2;
const VoiceRecorderState recorderDeleteTest1 = &VoiceRecorder::recorderStateDelete;
const VoiceRecorderState recorderReopenTest = &VoiceRecorder::recorderStateReopen;
const VoiceRecorderState recorderRecordTest2 = &VoiceRecorder::recorderStateRecord;
const VoiceRecorderState recorderRecordTest1 = &VoiceRecorder::recorderStateRecord;
const VoiceRecorderState recorderLeaveAsked = &VoiceRecorder::recorderStateLeave;
const VoiceRecorderState recorderReopening = &VoiceRecorder::recorderStateReopen;
const VoiceRecorderState recorderReady3 = &VoiceRecorder::recorderStateReady;
const VoiceRecorderState recorderDeleteTest2 = &VoiceRecorder::recorderStateDelete;
extern const RecorderButton recorderButtons[4];
extern const WaveColours recorderWaveColours;            /* from the middle of the wave to its edge */
extern u8 gameOptions;                           /* the volume of the music */
extern u16 gVoices[];                        /* the voice in each slot */

RecorderCanvas *canvasTileInit(RecorderCanvas *self);
RecorderCanvas *canvasTileDestroy(RecorderCanvas *self);
void canvasTileRelease(RecorderCanvas *self);
void canvasTileUpdate(RecorderCanvas *self);
void canvasTileSet(RecorderCanvas *self, s32 x, s32 y, s32 colour);
void soundMicInit(void);
void soundMicFree(void);
void soundMicFinish(void);
void menuLabelSetText(RecorderText *self, const u16 *text, s32 font, s32 screen);
YesNo *yesNoDestroy(YesNo *self);

static inline VoiceRecorderState voiceRecorderGetState(VoiceRecorder *self) { return (VoiceRecorderState) self->state; }

/* @implements main:020507F0 ds voiceRecorderInit */
VoiceRecorder *voiceRecorderInit(VoiceRecorder *self)
{
    objectInit(self);
    *(void **) self = vtVoiceRecorder;
    __cxa_vec_ctor(self->waves, 2, sizeof(RecorderCanvas), (NitroCtor) canvasTileInit, (NitroDtor) canvasTileDestroy);
    self->closed = FALSE;
    self->save = FALSE;
    self->slot = -1;
    self->sound = 0;
    self->sample = NULL;
    self->recorded = NULL;
    self->column = 0;
    self->drawnTo = 0;
    self->question = NULL;
    self->job = 0;
    self->wavesReady = FALSE;
    self->leaving = FALSE;
    return self;
}

#define VOICE_RECORDER_DESTROY(self)                                                                                   \
    *(void **) self = vtVoiceRecorder;                                                                                     \
    if (self->sample != NULL) {                                                                                        \
        heapFree(self->sample);                                                                                   \
        self->sample = NULL;                                                                                           \
    }                                                                                                                  \
    if (self->recorded != NULL) {                                                                                      \
        heapFree(self->recorded);                                                                                 \
        self->recorded = NULL;                                                                                         \
    }                                                                                                                  \
    if (self->wavesReady) {                                                                                            \
        canvasTileRelease(&self->waves[0]);                                                                                \
        canvasTileRelease(&self->waves[1]);                                                                                \
        self->wavesReady = FALSE;                                                                                      \
    }                                                                                                                  \
    if (self->hint != NULL) {                                                                                          \
        objectKill(self->hint);                                                                                     \
        self->hint = NULL;                                                                                             \
    }                                                                                                                  \
    if (self->noVoiceText != NULL) {                                                                                   \
        objectKill(self->noVoiceText);                                                                              \
        self->noVoiceText = NULL;                                                                                      \
    }                                                                                                                  \
    __cxa_vec_cleanup(self->waves, 2, sizeof(RecorderCanvas), (NitroDtor) canvasTileDestroy);                              \
    objectDestroy2(self);

/* @implements main:02050870 ds voiceRecorderDestroy */
VoiceRecorder *voiceRecorderDestroy(VoiceRecorder *self)
{
    VOICE_RECORDER_DESTROY(self)
    return self;
}

/* @implements main:02050904 ds voiceRecorderDelete */
VoiceRecorder *voiceRecorderDelete(VoiceRecorder *self)
{
    VOICE_RECORDER_DESTROY(self)
    objectFree(self);
    return self;
}

/* @implements main:0205099C ds voiceRecorderStart */
void voiceRecorderStart(VoiceRecorder *self)
{
    soundMicInit();
    objectSetState(self, recorderOpenFirst);
}

/* @implements main:020509B4 ds voiceRecorderClose */
void voiceRecorderClose(VoiceRecorder *self)
{
    YesNo *question = self->question;

    if (question != NULL) {
        if (question != NULL) {
            yesNoDestroy(question);
            objectFree(question);
        }
    }
    soundMicFinish();
    soundMicFree();
    musicSetVolume(gameOptions, 10);
    objectKill(self);
}

/* @implements main:020509F0 ds voiceRecorderIsDeleting */
s32 voiceRecorderIsDeleting(VoiceRecorder *self)
{
    if (recorderDeleteTest2 == voiceRecorderGetState(self)) {
        return TRUE;
    }
    return FALSE;
}

/* @implements main:02050A34 ds voiceRecorderUpdate */
void voiceRecorderUpdate(VoiceRecorder *self)
{
    if (self->closed) {
        return;
    }
    (self->*self->state)();
    if (self->hintTime != 0) {
        self->hintTime--;
        if (self->hintTime == 0 && self->hint != NULL) {
            objectKill(self->hint);
            self->hint = NULL;
        }
    }
    if (recorderDeleteTest1 != voiceRecorderGetState(self) && recorderReopenTest != voiceRecorderGetState(self)) {
        if (recorderRecordTest2 != voiceRecorderGetState(self) && (gVoices[self->slot] == NO_VOICE && self->sample == NULL)) {
            if (self->noVoiceText == NULL) {
                self->noVoiceText = (RecorderText *) objectListMakeOwn(gObjects, 0x129, 4, 0x80 << 12, 0x3E << 12, 0);
                menuLabelSetText(self->noVoiceText, textGet(0x14B1, 0), 2, 1);
                self->noVoiceText->align = 0;
            }
        } else {
            if (self->noVoiceText != NULL) {
                objectKill(self->noVoiceText);
                self->noVoiceText = NULL;
            }
            if (recorderRecordTest1 == voiceRecorderGetState(self)) {
                if (self->hint != NULL) {
                    objectKill(self->hint);
                    self->hint = NULL;
                }
            }
        }
    }
}

/* @implements main:02050BCC ds voiceRecorderGoBack */
void voiceRecorderGoBack(VoiceRecorder *self)
{
    if (!self->leaving) {
        objectSetState(self, (ActorState) recorderLeaveAsked);
        soundMenuBack();
    }
}

/* @implements main:02050BEC ds voiceRecorderPutButtons */
void voiceRecorderPutButtons(VoiceRecorder *self)
{
    for (s32 i = 0; i < 4; i++) {
        self->buttons[i] =
            spriteListAddAt(gSprites, recorderButtons[i].cell, recorderButtons[i].palette, recorderButtons[i].x, recorderButtons[i].y, 1);
    }
}

/* @implements main:02050C28 ds voiceRecorderDrawColumn
   the wave goes up and down from the middle, darker to the edge; a height of 0 gives one dot */
void voiceRecorderDrawColumn(VoiceRecorder *self, s32 canvas, s32 column, s32 height)
{
    WaveColours colours = recorderWaveColours;

    if (height == 0) {
        canvasTileSet(&self->waves[canvas], column, WAVE_MIDDLE, 14);
    } else {
        for (s32 i = 0; i < height; i++) {
            u16 colour = colours.colour[(u16) (i >> 1)];

            canvasTileSet(&self->waves[canvas], column, WAVE_MIDDLE - i, colour);
            canvasTileSet(&self->waves[canvas], column, WAVE_MIDDLE + i, colour);
        }
    }
    canvasTileUpdate(&self->waves[canvas]);
}

}
