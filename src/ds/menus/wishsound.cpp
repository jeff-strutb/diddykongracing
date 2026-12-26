/* wishsound.cpp: the mode of the wish shop where a sound of the player is recorded, and the saving of it: the wave is
   copied into a block of the size the card wants and written, with the sign that the game is saving. */
#include "ds.h"
#include "nitro.h"
#include "wishshop.h"

/* The steps of the mode. */
#define SOUND_RECORD 0
#define SOUND_SAVING 1
#define SOUND_SAVE 2
#define SOUND_MANAGE 3
#define SOUND_FULL 4                            /* no step leads here */
#define SOUND_WAIT 5
#define SOUND_LEAVE 6

#define CARD_SOUNDS 2                           /* the kind of file on the card */

extern "C" {
extern u16 gVoices[];                        /* slots of the player's sounds */

void menuPagesTurn(void *menu);
u32 soundRecordingGetSize(void *wave);                  /* its size */
u32 saveKindSize(s32 kind);                    /* size of a file of the kind */
void gameTextInit(Message *self, const u16 *text);
void gameTextDestroy(Message *self);
void gameTextWrap(Message *self, s32 width, s32 font);                 /* breaks it into lines */
BOOL voiceRecorderIsDeleting(SoundRecorder *self);        /* it asks something */
BOOL recorderIsLeaving(SoundRecorder *self);        /* it plays */
BOOL recorderIsOpening(SoundRecorder *self);
BOOL recorderIsReopening(SoundRecorder *self);        /* it records */
void voiceRecorderGoBack(SoundRecorder *self);        /* the player wants to leave */
void *recorderCopyRecording(SoundRecorder *self);       /* the wave to be kept, NULL if it is the old one */

/* @implements ov7:02104D58 ds wishSoundStart
   Starts the recorder for the sound chosen on the page before. */
void wishSoundStart(WishShop *self)
{
    menuPageAddBack(self, 1);
    self->help = 0x59D;
    self->recorder = (SoundRecorder *) objectListMakeOwn(gObjects, 0xF3, 1, 0, 0, 0);
    self->recorder->sound = self->chosen;
    self->soundStep = SOUND_RECORD;
    self->savingPicture = NULL;
}

/* @implements ov7:02104DA8 ds wishSoundUpdate
   A frame of the mode: the recorder works until the player leaves it; a new sound is then written to the card. The steps
   that ask whether to look after the saved data are there, but nothing leads to them. */
void wishSoundUpdate(WishShop *self)
{
    s32 x, y;
    menuPageGetTouch(self, &x, &y);
    wishShopUpdateModels(self);
    hudUpdate();
    switch (self->soundStep) {
    case SOUND_RECORD:
        if (self->recorder->busy == 0 && !voiceRecorderIsDeleting(self->recorder)) {
            if (!recorderIsLeaving(self->recorder) && !recorderIsOpening(self->recorder) && !recorderIsReopening(self->recorder)
                    && menuPageIsBack(self, x, y))
                voiceRecorderGoBack(self->recorder);
            if (self->recorder->save) {
                if (self->backButton) {
                    objectKill(self->backButton);
                    self->backButton = NULL;
                }
                gameSceneFadeInSub(gScene, 0);
                self->wave = recorderCopyRecording(self->recorder);
                if (self->wave)
                    self->soundStep = SOUND_SAVE;
                else
                    self->soundStep = SOUND_LEAVE;
                self->recorder->close();
            }
        }
        break;
    case SOUND_SAVE: {
        u32 size = soundRecordingGetSize(self->wave);
        void *file = heapAlloc(saveKindSize(CARD_SOUNDS), 0x14);
        MI_CpuCopy8(self->wave, file, size);
        heapFree(self->wave);
        self->wave = NULL;
        gVoices[self->chosen] = saveBeginFile(CARD_SOUNDS, file, saveKindSize(CARD_SOUNDS), self->chosen, 0);
        self->soundStep = SOUND_SAVING;
        break;
    }
    case SOUND_SAVING:
        if (!self->savingText)
            wishSavingShow(self);
        if (saveIsBusy()) {
            spritePlay(self->savingPicture, FX_ONE);
        } else {
            saveCommon();
            self->soundStep = SOUND_WAIT;
            spritePlay(self->savingPicture, FX_ONE);
        }
        break;
    case SOUND_WAIT:
        if (saveIsBusy()) {
            spritePlay(self->savingPicture, FX_ONE);
        } else {
            self->soundStep = SOUND_LEAVE;
            wishSavingHide(self);
        }
        break;
    case SOUND_FULL:
        if (!self->yesLabel) {
            Message text;
            self->yesLabel = (WishLabel *) objectListMakeOwn(gObjects, 0x129, 4, 0x28000, 0x8C000, 0);
            slideSet(&self->yesLabel->scale, 0, 0, FX_ONE);
            menuLabelSetText(self->yesLabel, textGet(0x81F, 0), 5, 1);
            self->yesLabel->align = 0;
            self->noLabel = (WishLabel *) objectListMakeOwn(gObjects, 0x129, 4, 0xD8000, 0x8C000, 0);
            slideSet(&self->noLabel->scale, 0, 0, FX_ONE);
            menuLabelSetText(self->noLabel, textGet(0x820, 0), 5, 1);
            self->noLabel->align = 0;
            gameTextInit(&text, textGet(0x112F, 0));
            gameTextWrap(&text, 0xA0, 2);
            self->question = menuPageAddLabel(self, 0x80000, 0x50000, text.chars, 2, 1, 0);
            self->question->align = 0;
            slideSet(&self->question->scale, 2, 0, 0x2000);
            gameTextDestroy(&text);
        }
        if (touchIsPressed()) {
            if (wishLabelTouched(self->yesLabel, x, y)) {
                soundPlaySimple(0x2C, FX_ONE, 3, 0);
                SaveManager *manager = (SaveManager *) objectNew(sizeof(SaveManager));
                if (manager)
                    manager = (SaveManager *) savedViewerInit(manager, 1, 0, &self->slide);
                self->manager = manager;
                self->soundStep = SOUND_MANAGE;
                menuPageAddBack(self, 1);
            } else if (wishLabelTouched(self->noLabel, x, y)) {
                soundMenuBack();
                self->soundStep = SOUND_RECORD;
            }
        }
        if (self->soundStep != SOUND_FULL) {
            objectKill(self->yesLabel);
            objectKill(self->noLabel);
            objectKill(self->question);
            self->yesLabel = NULL;
            self->noLabel = NULL;
            self->question = NULL;
        }
        break;
    case SOUND_MANAGE:
        if (menuPageIsBack(self, x, y) && !savedViewerIsBusy(self->manager)) {
            soundPlaySimple(6, FX_ONE, 3, 0);
            wishManagerDelete(self);
            self->listStep = LIST_SAVE;
            wishListSay(self);
            if (self->backButton) {
                objectKill(self->backButton);
                self->backButton = NULL;
            }
        }
        if (self->manager)
            savedViewerUpdate(self->manager, x, y);
        break;
    case SOUND_LEAVE:
        wishShopSetNextMode(self, MODE_PAGES, FALSE);
        self->slide = 0x80000;
        menuPagesTurn(self);
        wishShopSetPage(self, PAGE_SOUNDS);
        break;
    }
}

/* @implements ov7:02105278 ds wishSoundEnd
   Frees a wave that has not been written. */
void wishSoundEnd(WishShop *self)
{
    if (self->wave) {
        heapFree(self->wave);
        self->wave = NULL;
    }
}
}
