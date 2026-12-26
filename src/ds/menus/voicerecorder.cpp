/* voicerecorder.cpp: the screen where a player records a voice of his own: the states of the recorder. Four buttons
   (play, record, save, delete) are pressed with the pen; the sound is drawn as a wave over two canvases of 64 points,
   while it comes in and when it is there already. A recording is 8000 samples a second for two seconds. */
#include "ds.h"
#include "nitro.h"
#include "menuparts.h"
#include "yesno.h"

typedef struct { u8 f00[0x40]; } Canvas;
typedef struct { u8 pad00[4]; s32 rate; s32 size; s8 format; u8 dataAt; u8 pad0E[2]; } VoiceSample;
typedef struct { s16 cell, palette; s32 x, y; } RecorderButton;
typedef struct { u8 pad00[0x50C]; u16 voices[4]; } SaveVoices;
typedef struct { u8 f00[0x20]; } StoredEntry;
typedef struct { u8 pad00[0xC]; StoredEntry *entries; } StoredFile;

enum { BUTTON_PLAY, BUTTON_RECORD, BUTTON_SAVE, BUTTON_DELETE, BUTTONS };
#define NO_VOICE 0xFFFF
#define RECORD_RATE 8000
#define WAVE_COLUMNS 128

struct VoiceRecorder : Actor {
    Actor *hint;                                /* 48 */
    s32 hintTime;                               /* 4C */
    u8 pad50[4];
    Sprite *buttons[BUTTONS];                   /* 54 */
    s32 oldBackground;                          /* 64 */
    Canvas waves[2];                            /* 68 */
    u8 wavesReady;                              /* E8 */
    u8 column;                                  /* E9: of the wave, the next to be drawn */
    u8 padEA[2];
    u64 drawnTo;                                /* EC: address of the sample last drawn, 12 bits of fraction */
    u8 closed;                                  /* F4 */
    u8 leaving;                                 /* F5 */
    u8 save;                                    /* F6 */
    u8 padF7;
    s32 slot;                                   /* F8 */
    s32 sound;                                  /* FC */
    u8 fadingOut;                               /* 100 */
    u8 fadingIn;                                /* 101 */
    u8 pad102[2];
    fx32 volume;                                /* 104 */
    VoiceSample *sample;                        /* 108: what is played */
    VoiceSample *recorded;                      /* 10C: what came from the microphone */
    s32 job;                                    /* 110: writing to the card */
    YesNo *question;                            /* 114 */
};

extern "C" {
extern ActorState recorderReady1, recorderReopen1, recorderReopen2, recorderReopen3, recorderAsk, recorderAskFadeIn,
    recorderDelete, recorderOpening, recorderLeaving, recorderReady2, recorderOpen, recorderToAsk, recorderLeave,
    recorderRecord, recorderPlay, recorderReady3, recorderReopening;
extern const RecorderButton recorderButtons[BUTTONS];
extern u8 gameOptions;                           /* the volume of the music */
extern SaveVoices gameProgress;
extern u16 gVoices[];                        /* gameProgress.voices */

s32 saveChipGetState(void);
void *saveDataGetFile(void *file);
void saveDirFree(void *file);
void *saveFileRead(s32 a, u16 voice, s32 *size);
s32 saveDirFind(StoredFile *file, u16 voice);
void soundMicRecord(s32 rate, s32 size);
void *soundMicGetBuffer(void);
VoiceSample *soundMicTakeRecording(void);
s32 soundRecordingGetSize(VoiceSample *sample);
VoiceSample *soundRecordingUnpack(void *sample);
u8 soundMicIsDone(void);
s32 voiceGetSound(s32 slot);
void canvasTileRelease(Canvas *self);
void canvasTileSetUp(Canvas *self, s32 width, s32 height, s32 a, s32 b);
void canvasTileShow(Canvas *self, s32 x, s32 y, s32 a, SpriteGroup *sprites, s32 cell);
void canvasTileClear(Canvas *self, s32 colour);
void canvasTileUpdate(Canvas *self);
void menuLabelSetText(Actor *self, const u16 *text, s32 a, s32 b);
void voiceRecorderPutButtons(VoiceRecorder *self);
void voiceRecorderDrawColumn(VoiceRecorder *self, s32 canvas, s32 column, s32 height);
s32 savesDelete(StoredEntry *entry);
s32 savesStepDelete(s32 *job);
StoredFile *savesGetDir(s32 file);
YesNo *yesNoInit(YesNo *self);
void yesNoDestroy(YesNo *self);
u8 yesNoUpdate(YesNo *self);
void yesNoSetQuestion(YesNo *self, const u16 *text);

void recorderClearWave(VoiceRecorder *self, s32 a);
void recorderDrawWave(VoiceRecorder *self);
void recorderLoadSaved(VoiceRecorder *self);

static inline s32 magnitude(s32 x)
{
    s32 sign = x >> 31;
    return (x ^ sign) - sign;
}

/* @implements main:02050CB8 ds recorderAddColumn */
void recorderAddColumn(VoiceRecorder *self, s32 sample)
{
    s32 height = (magnitude(sample) * 20) >> 7;
    if (self->column > 63)
        voiceRecorderDrawColumn(self, 1, self->column - 64, height);
    else
        voiceRecorderDrawColumn(self, 0, self->column, height);
    self->column++;
}

/* @implements main:02050CF0 ds recorderClearWave */
void recorderClearWave(VoiceRecorder *self, s32 a)
{
    canvasTileClear(&self->waves[0], 0);
    canvasTileClear(&self->waves[1], 0);
    self->column = 0;
    canvasTileUpdate(&self->waves[0]);
    canvasTileUpdate(&self->waves[1]);
}

/* @implements main:02050D20 ds recorderStateOpen
   the picture behind, the buttons and the wave of the voice there is already; then the fade in */
void recorderStateOpen(VoiceRecorder *self)
{
    struct GameMode *mode = gScene;
    if (objectIsNewState(self)) {
        self->oldBackground = gMainBack->screen;
        bgSetClear(gMainBack);
        bgSetLoadNumber(gMainBack, 0x52, 1);
        bgSetScroll(gMainBack, 0, 0);
        bgSetFlush(gMainBack);
        voiceRecorderPutButtons(self);
        canvasTileSetUp(&self->waves[0], 64, 64, 64, 64);
        canvasTileShow(&self->waves[0], 0x62, 0x3C, 1, gSprites, 0x61E);
        canvasTileSetUp(&self->waves[1], 64, 64, 64, 64);
        canvasTileShow(&self->waves[1], 0xA2, 0x3C, 1, gSprites, 0x61E);
        self->wavesReady = 1;
        if (self->sample == NULL && gVoices[self->slot] != NO_VOICE) {
            recorderLoadSaved(self);
            recorderDrawWave(self);
        } else if (self->sample != NULL) {
            recorderDrawWave(self);
        } else {
            recorderClearWave(self, 1);
        }
        gameSceneFadeInSub(mode, 0);
    }
    gameSceneFade(mode);
    if (gameSceneIsFading(mode) == 0)
        objectSetState(self, recorderReady3);
}

/* @implements main:02050E40 ds recorderDrawWave
   the whole sample in 128 columns, each the value in the middle of its part */
void recorderDrawWave(VoiceRecorder *self)
{
    canvasTileClear(&self->waves[0], 0);
    canvasTileClear(&self->waves[1], 0);
    self->column = 0;
    u64 at = ((u64) (u32) self->sample + self->sample->dataAt) << 12;
    u64 end = at + (u32) (self->sample->size << 12);
    fx32 step = FX_Div(self->sample->size, WAVE_COLUMNS);
    u64 middle = at + (step >> 1);
    for (;;) {
        if ((u64) step >= end - at)
            break;
        recorderAddColumn(self, *(s8 *) (u32) (middle >> 12));
        middle += step;
        at += step;
    }
    canvasTileUpdate(&self->waves[0]);
    canvasTileUpdate(&self->waves[1]);
}

/* @implements main:02050EF8 ds recorderStateReady
   waits for the pen on one of the four buttons */
void recorderStateReady(VoiceRecorder *self)
{
    s32 x, y;
    if (touchIsPressed()) {
        touchGetPlace(&x, &y);
        for (s32 i = 0; i < BUTTONS; i++) {
            if (isNearMiddle(x, y, recorderButtons[i].x, recorderButtons[i].y, 12, 12)) {
                switch (i) {
                case BUTTON_PLAY:
                    objectSetState(self, recorderPlay);
                    break;
                case BUTTON_RECORD:
                    soundMenuMove();
                    objectSetState(self, recorderRecord);
                    break;
                case BUTTON_SAVE:
                    if (self->recorded != NULL) {
                        soundMenuChoose();
                        self->save = 1;
                        objectSetState(self, recorderLeave);
                    } else {
                        soundMenuDenied();
                    }
                    break;
                case BUTTON_DELETE:
                    if (gameProgress.voices[self->slot] != NO_VOICE) {
                        soundMenuChoose();
                        objectSetState(self, recorderToAsk);
                        if (self->hint != NULL) {
                            objectKill(self->hint);
                            self->hint = NULL;
                        }
                    } else if (self->sample == NULL) {
                        soundMenuDenied();
                    } else {
                        soundMenuChoose();
                        recorderClearWave(self, 1);
                        if (self->sample != NULL) {
                            heapFree(self->sample);
                            self->sample = NULL;
                        }
                        if (self->recorded != NULL) {
                            heapFree(self->recorded);
                            self->recorded = NULL;
                        }
                    }
                    break;
                }
            }
        }
    }
}

/* @implements main:02051030 ds recorderStateRecord
   the microphone runs into a buffer and the wave follows it; at the end the recording takes the place of the old
   sample. Nothing heard: the old wave comes back and a hint says so. */
void recorderStateRecord(VoiceRecorder *self)
{
    if (objectIsNewState(self)) {
        if (self->sample != NULL) {
            heapFree(self->sample);
            self->sample = NULL;
        }
        if (self->recorded != NULL) {
            heapFree(self->recorded);
            self->recorded = NULL;
        }
        musicSetVolume(0, 0);
        soundMicRecord(RECORD_RATE, RECORD_RATE * 2);
        self->drawnTo = (u64) (u32) soundMicGetBuffer() << 12;
        spriteSetFrame(self->buttons[BUTTON_RECORD], 1);
        recorderClearWave(self, 0);
    }
    if (soundMicIsDone()) {
        self->recorded = soundMicTakeRecording();
        if (self->recorded != NULL) {
            self->sample = soundRecordingUnpack(self->recorded);
            recorderDrawWave(self);
        } else {
            if (gVoices[self->slot] != NO_VOICE) {
                recorderLoadSaved(self);
                recorderDrawWave(self);
            } else {
                recorderClearWave(self, 1);
            }
            if (self->hint != NULL) {
                objectKill(self->hint);
                self->hint = NULL;
            }
            self->hint = objectListMakeOwn(gObjects, 0x129, 4, 0x80 << 12, 0x94 << 12, 0);
            menuLabelSetText(self->hint, textGet(0x14B2, 0), 2, 1);
            *(s32 *) ((u8 *) self->hint + 0xB8) = 0;
            self->hintTime = 120;
        }
        musicSetVolume(gameOptions, 10);
        spriteSetFrame(self->buttons[BUTTON_RECORD], 0);
        objectSetState(self, recorderReady1);
        return;
    }
    u64 end = (u64) (u32) MIC_GetLastSamplingAddress() << 12;
    fx32 step = FX_Div(RECORD_RATE * 2, WAVE_COLUMNS);
    s64 half = step >> 1;
    for (;;) {
        if ((u64) step >= end - self->drawnTo)
            break;
        recorderAddColumn(self, *(s8 *) (u32) ((self->drawnTo + half) >> 12));
        self->drawnTo += step;
    }
}

/* @implements main:020511F4 ds recorderStatePlay
   plays the recording, the saved voice or, where there is neither, the game's own sound for the slot. The sound of
   slot 2 goes on until it is stopped, so it is faded in and out. */
void recorderStatePlay(VoiceRecorder *self)
{
    if (objectIsNewState(self)) {
        musicSetVolume(0, 0);
        soundStop(self->sound);
        if (self->sample == NULL && gVoices[self->slot] == NO_VOICE) {
            self->sound = soundPlaySimple(voiceGetSound(self->slot), FX_ONE, 3, 0);
            self->volume = 0x19A;
            self->fadingIn = 1;
        } else {
            if (self->sample == NULL)
                recorderLoadSaved(self);
            self->sound = soundPlayRecording(self->sample, FX_ONE, 3);
        }
        spriteSetFrame(self->buttons[BUTTON_PLAY], 1);
    }
    if (!soundIsPlaying(self->sound)) {
        if (self->recorded == NULL && self->sample != NULL) {
            heapFree(self->sample);
            self->sample = NULL;
        }
        musicSetVolume(gameOptions, 30);
        spriteSetFrame(self->buttons[BUTTON_PLAY], 0);
        objectSetState(self, recorderReady2);
    }
    if (self->sound != 0 && (self->sound & 3) == 0 && self->slot == 2) {
        if (self->fadingIn) {
            self->volume = fxStep(self->volume, FX_ONE, 0x148);
            soundSetVolume(self->sound, self->volume);
            if (self->volume == FX_ONE)
                self->fadingIn = 0;
        } else {
            self->volume = fxStep(self->volume, 0, 0x52);
            soundSetVolume(self->sound, self->volume);
            if (self->volume == 0) {
                soundStop(self->sound);
                self->sound = 0;
                self->fadingOut = 1;
            }
        }
    }
}

/* @implements main:02051378 ds recorderLoadSaved */
void recorderLoadSaved(VoiceRecorder *self)
{
    s32 size;
    void *file = saveFileRead(2, gVoices[self->slot], &size);
    self->sample = soundRecordingUnpack(file);
    heapFree(saveDataGetFile(file));
}

/* Is this constant the recorder's state?  The original says "&VoiceRecorder::x == self->state" and the compiler makes a
   constant of its own for each such place; it reads the function through the first constant of the file, the rest at the
   constant itself. */
typedef struct { void *fn; s32 adj; } StateWords;
extern "C" const StateWords recorderStatesBlock[16], recorderStatesBlock2[2];     /* one after the other */

static inline BOOL recorderStateDiffers(const StateWords *inBlock, const ActorState *own, const VoiceRecorder *self)
{
    BOOL differs = TRUE;
    StateWords now = *(const StateWords *) &self->state;
    const StateWords *mine = &now;
    const StateWords *rest = (const StateWords *) own;
    void *fn = inBlock->fn;

    if (fn == now.fn && (rest->adj == mine->adj || fn == NULL))
        differs = FALSE;
    return differs;
}

/* @implements main:020513AC ds recorderIsLeaving */
s32 recorderIsLeaving(VoiceRecorder *self)
{
    return !recorderStateDiffers(&recorderStatesBlock[9], &recorderLeaving, self);
}

/* @implements main:020513F0 ds recorderIsOpening */
s32 recorderIsOpening(VoiceRecorder *self)
{
    return !recorderStateDiffers(&recorderStatesBlock[8], &recorderOpening, self);
}

/* @implements main:02051434 ds recorderIsReopening */
s32 recorderIsReopening(VoiceRecorder *self)
{
    return !recorderStateDiffers(&recorderStatesBlock2[1], &recorderReopening, self);
}

/* @implements main:02051478 ds recorderStateLeave
   fades out and gives the screen its old picture back */
void recorderStateLeave(VoiceRecorder *self)
{
    struct GameMode *mode = gScene;
    if (objectIsNewState(self))
        gameSceneFadeOutSub(mode, 0);
    self->leaving = 1;
    gameSceneFade(mode);
    if (gameSceneIsFading(mode) == 0) {
        for (s32 i = 0; i < BUTTONS; i++) {
            if (self->buttons[i] != NULL) {
                self->buttons[i]->destroy();
                self->buttons[i] = NULL;
            }
        }
        if (self->wavesReady) {
            canvasTileClear(&self->waves[0], 0);
            canvasTileClear(&self->waves[1], 0);
        }
        bgSetClear(gMainBack);
        bgSetLoadNumber(gMainBack, self->oldBackground, 1);
        bgSetScroll(gMainBack, 0, 0);
        bgSetFlush(gMainBack);
        self->closed = 1;
    }
}

/* @implements main:0205151C ds recorderStateToAsk
   fades out to the question whether the voice shall be deleted */
void recorderStateToAsk(VoiceRecorder *self)
{
    struct GameMode *mode = gScene;
    if (objectIsNewState(self))
        gameSceneFadeOutSub(mode, 0);
    gameSceneFade(mode);
    if (gameSceneIsFading(mode) == 0) {
        for (s32 i = 0; i < BUTTONS; i++) {
            if (self->buttons[i] != NULL) {
                self->buttons[i]->destroy();
                self->buttons[i] = NULL;
            }
        }
        canvasTileRelease(&self->waves[0]);
        canvasTileRelease(&self->waves[1]);
        self->wavesReady = 0;
        bgSetClear(gMainBack);
        bgSetLoadNumber(gMainBack, self->oldBackground, 1);
        bgSetScroll(gMainBack, 0, 0);
        bgSetFlush(gMainBack);
        objectSetState(self, recorderAskFadeIn);
    }
}

/* @implements main:020515B8 ds recorderStateAskFadeIn */
void recorderStateAskFadeIn(VoiceRecorder *self)
{
    struct GameMode *mode = gScene;
    if (objectIsNewState(self))
        gameSceneFadeInSub(mode, 0);
    gameSceneFade(mode);
    if (gameSceneIsFading(mode) == 0)
        objectSetState(self, recorderAsk);
}

/* @implements main:020515F4 ds recorderStateReopen
   fades out from the question and opens the recorder again */
void recorderStateReopen(VoiceRecorder *self)
{
    struct GameMode *mode = gScene;
    if (objectIsNewState(self))
        gameSceneFadeOutSub(mode, 0);
    gameSceneFade(mode);
    if (gameSceneIsFading(mode) == 0)
        objectSetState(self, recorderOpen);
}

/* @implements main:02051630 ds recorderStateAsk
   delete the voice of this slot, yes or no */
void recorderStateAsk(VoiceRecorder *self)
{
    if (self->question == NULL) {
        YesNo *question = (YesNo *) objectNew(sizeof(YesNo));
        if (question != NULL)
            question = yesNoInit(question);
        self->question = question;
        yesNoSetQuestion(self->question, textGet(0x149C, 0));
    }
    yesNoUpdate(self->question);
    if (self->question->state == YESNO_GONE) {
        switch (self->question->answer) {
        case 1:
            if (gVoices[self->slot] == NO_VOICE) {
                objectSetState(self, recorderReopen2);
            } else {
                if (self->sample != NULL) {
                    heapFree(self->sample);
                    self->sample = NULL;
                }
                if (self->recorded != NULL) {
                    heapFree(self->recorded);
                    self->recorded = NULL;
                }
                StoredFile *file = savesGetDir(2);
                self->job = savesDelete(&file->entries[saveDirFind(file, gVoices[self->slot])]);
                gVoices[self->slot] = NO_VOICE;
                saveDirFree(file);
                objectSetState(self, recorderDelete);
            }
            break;
        case 2:
            objectSetState(self, recorderReopen3);
            break;
        }
        YesNo *question = self->question;
        if (question != NULL) {
            yesNoDestroy(question);
            objectFree(question);
        }
        self->question = NULL;
    }
}

/* @implements main:0205175C ds recorderStateDelete
   waits until the card is written */
void recorderStateDelete(VoiceRecorder *self)
{
    if (savesStepDelete(&self->job) && saveChipGetState() == 2) {
        self->job = 0;
        objectSetState(self, recorderReopen1);
    }
}

/* @implements main:02051790 ds recorderCopyRecording
   a copy of the new recording for the caller to keep, none when it was not saved */
VoiceSample *recorderCopyRecording(VoiceRecorder *self)
{
    if (self->recorded != NULL && self->save) {
        u32 size = soundRecordingGetSize(self->recorded);
        VoiceSample *copy = (VoiceSample *) heapAlloc(size, 0x11);
        MI_CpuCopy8(self->recorded, copy, size);
        return copy;
    }
    return NULL;
}
}
