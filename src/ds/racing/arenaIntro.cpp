/* arenaIntro.cpp: the moments before the start of a game in the arena: the camera flies over the place, the name and the rule
   of the game stand on the screens, all machines wait for each other, then READY and GO. */
#include "ds.h"
#include "nitro.h"
#include "arena.h"

extern "C" {

#define SIGN_X 0x12C000                 /* where the word GO flies to */
#define SIGN_Y 0x60000
enum { INTRO_TITLE = 1, INTRO_TO_RACE, INTRO_FADE_OUT, INTRO_FADE_IN, INTRO_WAIT, INTRO_COUNT, INTRO_GO, INTRO_DONE };

typedef struct { void *image; } IntroImage;

void cameraControlDropCamera(ArenaCameras *self, void *camera);
void cameraControlChange(ArenaCameras *self, void *camera, s32 how, fx32 speed, s32 a);
fx32 pathCameraGetPart(IntroCamera *self);
IntroCamera *pathObjectCameraInit(void *self, s32 a, s32 b, s32 path, void *setups, ArenaRacer *racer);
IntroCamera *pathPathCameraInit(void *self, s32 path, s32 a, fx32 speed, s32 targetPath, s32 b, fx32 targetSpeed, void *setups);
BOOL netSessionIsHosting(void);
void netBarrierArrive(void *net);
BOOL netBarrierPass(void *net, s32 a);
ArenaSprite *spriteListAddTextAt(void *sprites, void *image, s32 a, s32 x, s32 y, s32 screen);
void textSpriteCentreAt(ArenaSprite *self, s32 x, s32 y);
void boxLoadChars(void *font, s32 a);
IntroImage *gameTextInit(void *self, void *file);
void gameTextDestroy(IntroImage *self);
void gameTextWrap(IntroImage *self, s32 width, s32 a);
void *textGet(s32 text, s32 a);
void padAddUser(void *buttons, InputLink *link, s32 order);
void padRemoveUser(void *buttons, InputLink *link);
BOOL padHasUser(void *buttons, InputLink *link);
void padReadUser(void *buttons, InputLink *link);
s32 trackGetName(s32 track);
s32 trackOfScene(s32 level);
void playTimeStart(void *self, s32 what);
BOOL gameSceneIsFading(Arena *self);
void gameSceneFadeInSub(Arena *self, s32 a);
void gameSceneFadeOutSub(Arena *self, s32 a);
void gameSceneFadeInMain(Arena *self, s32 a);
void gameSceneFadeOutMain(Arena *self, s32 a);
void startBoostInit(StartBoost *self, ArenaRacer *racer);
void startBoostCount(StartBoost *self, s32 left);
void startBoostGive(StartBoost *self);
void startBoostCountLate(StartBoost *self, s32 frames);
void startBoostDestroy(StartBoost *self);
void pauseSetEnabled(s32 a);
void textBoxSetText(ArenaText *self, s32 text);
void textBoxLockKeys(ArenaText *self);
void mapShow(ArenaMap *self);

static inline void arenaFadeOut(Arena *self, s16 speed)
{
    self->fadeSpeed = speed;
    gameSceneFadeOutMain(self, 0);
}
static inline void arenaFadeOutTop(Arena *self, s16 speed)
{
    self->fadeSpeed = speed;
    gameSceneFadeOutSub(self, 0);
}
static inline void arenaFadeIn(Arena *self, s16 speed)
{
    self->fadeSpeed = speed;
    gameSceneFadeInMain(self, 0);
}
static inline void arenaFadeInTop(Arena *self, s16 speed)
{
    self->fadeSpeed = speed;
    gameSceneFadeInSub(self, 0);
}
static inline s32 arenaLevelNumber(const ArenaLevel *self)
{
    return self->number;
}
static inline BOOL camerasMove(const ArenaCameras *self)
{
    return self->moving != 0 ? TRUE : FALSE;
}

/* @implements ov0:020EF8C8 ds arenaIntroInit */
ArenaIntro *arenaIntroInit(ArenaIntro *self)
{
    inputLinkInit(&self->input);
    inputLinkInit(&self->boost.input);
    self->state = INTRO_TITLE;
    padAddUser(gPad, &self->input, 8);
    self->lastState = 0;
    self->text = NULL;
    self->title = NULL;
    self->sign = NULL;
    self->camera = NULL;
    self->slow = 1;
    return self;
}

/* @implements ov0:020EF920 ds arenaIntroDestroy */
ArenaIntro *arenaIntroDestroy(ArenaIntro *self)
{
    if (self->sign != NULL) {
        self->sign->destroy();
        self->sign = NULL;
    }
    if (self->title != NULL) {
        self->title->destroy();
        self->title = NULL;
    }
    if (self->text != NULL) {
        objectKill(self->text);
        self->text = NULL;
    }
    if (padHasUser(gPad, &self->input)) {
        padRemoveUser(gPad, &self->input);
    }
    if (self->camera != NULL) {
        if (gCameras->current == self->camera) {
            cameraControlDropCamera(gCameras, self->raceCamera);
            self->raceCamera = NULL;
        } else {
            cameraControlDropCamera(gCameras, self->camera);
            self->camera = NULL;
        }
    }
    startBoostDestroy(&self->boost);
    return self;
}

/* @implements ov0:020EF9A4 ds arenaIntroUpdate
   TRUE when it is over */
BOOL arenaIntroUpdate(ArenaIntro *self, Arena *scene)
{
    BOOL entered = FALSE;

    if (self->state != self->lastState) {
        self->lastState = self->state;
        self->frames = 0;
        entered = TRUE;
    }
    self->frames++;
    switch (self->state) {
    case INTRO_TITLE:
        if (entered) {
            s32 text, image;
            IntroImage *title;
            ArenaLevel *level;

            if (scene->map != NULL) {
                mapShow(scene->map);
            }
            heapNameNext(0x18);
            self->raceCamera = gCameras->current;
            if (sceneIsCoinRace(gLevel)) {
                void *camera = objectNew(0xD0);

                if (camera != NULL) {
                    camera = pathObjectCameraInit(camera, 0xC8, 0xF, 0x1C3, gSetups, gRacers[playersGetLocal()]);
                }
                self->camera = (IntroCamera *) camera;
            } else {
                void *camera = objectNew(0x108);

                if (camera != NULL) {
                    camera = pathPathCameraInit(camera, 0xC8, 0xF, 0x4CD, 0xC9, 0xF, 0x4CD, gSetups);
                }
                self->camera = (IntroCamera *) camera;
            }
            cameraControlChange(gCameras, self->camera, 0, 0, 14);
            level = scene->level;
            switch (level->number) {
            case LEVEL_EGGS:
                text = 0xCF1;
                image = 0xE8B;
                break;
            case LEVEL_BALLOONS:
                text = 0xD05;
                image = 0xE8D;
                break;
            case LEVEL_BALLOONS2:
                text = 0xD05;
                image = 0xE8C;
                break;
            case LEVEL_TREASURE:
                text = 0xD06;
                image = 0xE8E;
                break;
            default:
                text = 0xE16;
                image = 0;
                break;
            }
            if (image == 0) {
                image = trackGetName(trackOfScene(arenaLevelNumber(level)));
            }
            title = (IntroImage *) objectNew(4);
            if (title != NULL) {
                title = gameTextInit(title, textGet(image, 0));
            }
            gameTextWrap(title, 0xEC, 4);
            self->title = spriteListAddTextAt(gSprites, title->image, 0x204, 0, 0, 0);
            textSpriteCentreAt(self->title, 0x80, 0x73);
            if (title != NULL) {
                gameTextDestroy(title);
                objectFree(title);
            }
            GXS_SetVisiblePlane(0x15);
            G2x_SetBlendAlpha_(0x04001050, 1, 0x14, 9, 7);
            boxLoadChars(gMainBack, 15);
            self->text = (ArenaText *) objectListMakeOwn(gObjects, 0xEE, 1, 0, 0, 0);
            self->text->style = 15;
            textBoxSetText(self->text, text);
            self->text->quick = 1;
            textBoxLockKeys(self->text);
            self->text->font = gMainBack;
        }
        if (sceneIsCoinRace(gLevel) && self->camera != NULL && pathCameraGetPart(self->camera) >= 0x1000) {
            objectKill(self->text);
            self->text = NULL;
            self->title->destroy();
            self->title = NULL;
            self->state = INTRO_TO_RACE;
        }
        padReadUser(gPad, &self->input);
        if ((self->input.pressed & 9) || self->frames > 600 || touchIsPressed()) {
            if (sceneIsCoinRace(gLevel)) {
                objectKill(self->text);
                self->text = NULL;
                self->title->destroy();
                self->title = NULL;
                self->state = INTRO_TO_RACE;
                self->slow = 0;
            } else {
                self->state = INTRO_FADE_OUT;
            }
        }
        break;
    case INTRO_TO_RACE:
        if (entered) {
            cameraControlChange(gCameras, self->raceCamera, self->slow ? 1 : 0, 0x52, 8);
            if (self->camera != NULL) {
                self->camera->free();
            }
            self->camera = NULL;
            GXS_SetVisiblePlane(0x14);
        }
        if (!camerasMove(gCameras)) {
            self->state = playersAreMany() ? INTRO_WAIT : INTRO_COUNT;
        }
        break;
    case INTRO_FADE_OUT:
        if (entered) {
            objectKill(self->text);
            self->text = NULL;
            self->title->destroy();
            self->title = NULL;
            GXS_SetVisiblePlane(0x14);
            arenaFadeOut(scene, 0xCD);
            arenaFadeOutTop(scene, 0xCD);
        }
        if (!gameSceneIsFading(scene)) {
            if (self->camera != NULL) {
                cameraControlChange(gCameras, self->raceCamera, 0, 0, 8);
                if (self->camera != NULL) {
                    self->camera->free();
                }
                self->camera = NULL;
            }
            self->state = INTRO_FADE_IN;
        }
        break;
    case INTRO_FADE_IN:
        if (entered) {
            arenaFadeIn(scene, 0xCD);
            arenaFadeInTop(scene, 0xCD);
        }
        if (!gameSceneIsFading(scene)) {
            self->state = playersAreMany() ? INTRO_WAIT : INTRO_COUNT;
        }
        break;
    case INTRO_WAIT:
        if (entered) {
            netBarrierArrive(gNet);
            self->waitSince = gTime;
        }
        if (self->waitSince != 0xFFFFFFFF && gTime - self->waitSince > 30) {
            hudSend(0x13, 3, 0);
            self->waitSince = 0xFFFFFFFF;
        }
        if (netBarrierPass(gNet, 1)) {
            hudSend(0x13, 4, 0);
            self->state = INTRO_COUNT;
        }
        break;
    case INTRO_COUNT:
        if (entered) {
            for (s32 i = 0; i < ARENA_RACERS; i++) {
                if (gRacers[i] != NULL) {
                    hudSendTo(0x1C, i, 3, 0);
                }
            }
            G2x_SetBlendAlpha_(0x04001050, 2, 0x1D, 9, 7);
            startBoostInit(&self->boost, gRacers[playersGetLocal()]);
            if (sceneIsCoinRace(gLevel) && netSessionIsHosting()) {
                arenaMakeCoin(scene);
            }
        }
        startBoostCount(&self->boost, 100 - self->frames);
        if (self->frames == 20) {
            self->sign = spriteListAddAt(gSprites, 0x8F6, 0x901, 0x78, 0x60, 0);
            spriteSetFlags(self->sign, 4);
            soundPlaySimple(0x64, 0x1000, 0, 0);
        }
        if (self->frames == 100) {
            self->sign->destroy();
            self->sign = spriteListAddAt(gSprites, 0x8F7, 0x902, 0x78, 0x60, 0);
            spriteSetFlags(self->sign, 4);
            for (s32 i = 0; i < ARENA_RACERS; i++) {
                if (gRacers[i] != NULL) {
                    racerSetControl(gRacers[i], 3);
                }
            }
            soundPlaySimple(0x63, 0x1000, 0, 0);
            padRemoveUser(gPad, &self->input);
            startBoostGive(&self->boost);
            playTimeStart(gPlayTime, 1);
            pauseSetEnabled(1);
            self->state = INTRO_GO;
        }
        break;
    case INTRO_GO:
        if (self->sign != NULL) {
            fx32 x = self->sign->x;
            fx32 y = self->sign->y;

            if (x == SIGN_X && y == SIGN_Y) {
                self->sign->destroy();
                self->sign = NULL;
            } else {
                x = fxStep(x, SIGN_X, 0x5000);
                y = fxStep(y, SIGN_Y, 0x5000);
                self->sign->moveTo(x, y);
            }
        }
        startBoostCountLate(&self->boost, self->frames);
        if (self->sign == NULL) {
            self->state = INTRO_DONE;
        }
        break;
    case INTRO_DONE:
        return TRUE;
    default:
        return TRUE;
    }
    return FALSE;
}

}
