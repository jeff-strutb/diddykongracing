/* tajlamp.cpp: the magic lamp in Taj's tent. Tapped, it fills the view; rubbed six times it shakes, throws out a spark that
   flies at the camera, and the wishes menu opens. Before that the sprites left behind by the rubbing stylus. */
#include "ds.h"
#include "nitro.h"

extern "C" {
#include "hubthings.h"

/* What the stylus leaves on the lamp: a sprite that plays once. */
struct RubSparkle : HubThing {
    ThingList sprites;                          /* 48 */
    HubSprite *sprite;                          /* 54 */
};

/* The spark: a trail of particles behind a point that flies to the camera. */
#define LAMP_SPARKS 64
struct LampSpark : HubEmitter {
    Vec target;                                 /* C8 */
    Vec velocity;                               /* D4 */
    u8 stopped[LAMP_SPARKS];                    /* E0 */
};

struct TajLamp : TapThing {
    ThingList things;                           /* 21C */
    u8 pad228[0x2C];
    ThingKeys keys;                             /* 254 */
    HubPicture *picture;                        /* 268 */
    HubTextBox *box;                            /* 26C */
    LampSpark *spark;                           /* 270 */
    u8 shakeTime;                               /* 274 */
    u8 pad275[3];
    s32 lastX, lastY;                           /* 278: where the stylus last changed sides */
    u8 rubs;                                    /* 280 */
    u8 pad281[3];
    s32 rubSound;                               /* 284 */
    fx32 light;                                 /* 288: 0 to 16 */
};

extern u8 vtRubSparkle[], vtTajLamp[], vtTajLampPart[];
extern const ThingState lampStateTell;
extern const ThingState lampStateIdle;          /* one for each place that sets it */
extern const ThingState lampStateIdleTold;
extern const ThingState lampStateIdleLeft;
extern const ThingState lampStateLook;
extern const ThingState lampStateRub;
extern const ThingState lampStateShake;
extern const ThingState lampStateSpark;
extern const ThingState lampStateFade;
extern const ThingState lampStateWishes;
extern const ThingState lampStateLeave;
extern const ThingState lampPictureLeave;       /* of the picture behind the lower screen's menus */

/* @implements ov1:020EF8A8 ds rubSparkleDestroy */
RubSparkle *rubSparkleDestroy(RubSparkle *self)
{
    *(void **) self = vtRubSparkle;
    spriteListRemoveAll(&self->sprites, 1);
    spriteListDestroy(&self->sprites);
    objectDestroy2(self);
    return self;
}

/* @implements ov1:020EF8D0 ds rubSparkleDelete */
RubSparkle *rubSparkleDelete(RubSparkle *self)
{
    *(void **) self = vtRubSparkle;
    spriteListRemoveAll(&self->sprites, 1);
    spriteListDestroy(&self->sprites);
    objectDestroy2(self);
    objectFree(self);
    return self;
}

/* @implements ov1:020EF900 ds rubSparkleStart */
void rubSparkleStart(RubSparkle *self)
{
    self->sprite = spriteListAddAt(&self->sprites, 7, 0x91F, self->pos.x, self->pos.y, 0);
}

/* @implements ov1:020EF928 ds rubSparkleUpdate */
void rubSparkleUpdate(RubSparkle *self)
{
    spritePlayOnce(self->sprite, 0x800);
    if (self->sprite->done)
        objectKill(self);
    spriteListDraw(&self->sprites);
}

/* @implements ov1:020EF950 ds tajLampDestroy */
TajLamp *tajLampDestroy(TajLamp *self)
{
    *(void **) self = vtTajLamp;
    self->vtDrawn = vtTajLampPart;
    padRemoveUser(gPad, &self->keys);
    objectListEmpty(&self->things);
    if (self->box != NULL) {
        objectKill(self->box);
        self->box = NULL;
    }
    modelDestroy(&self->model);
    objectListDestroy(&self->things);
    touchModelDestroy2(self);
    return self;
}

/* @implements ov1:020EF9B0 ds tajLampDelete */
TajLamp *tajLampDelete(TajLamp *self)
{
    *(void **) self = vtTajLamp;
    self->vtDrawn = vtTajLampPart;
    padRemoveUser(gPad, &self->keys);
    objectListEmpty(&self->things);
    if (self->box != NULL) {
        objectKill(self->box);
        self->box = NULL;
    }
    modelDestroy(&self->model);
    objectListDestroy(&self->things);
    touchModelDestroy2(self);
    objectFree(self);
    return self;
}

/* @implements ov1:020EFA18 ds tajLampStart
   the first time the player comes here the lamp is explained to him before anything else */
void tajLampStart(TajLamp *self)
{
    touchModelStart(self);
    self->iconHeight = 0x3000;
    modelLoad(&self->model, 0x8AD);
    placedSetScale(self, self->record->own.turned.scale, self->record->own.turned.scale, self->record->own.turned.scale);
    placedSetRot(self, 0, self->record->own.turned.yaw, 0);
    solidObjectSetBox(self, &self->pos, 0x5000, 0x5000, 0x5000);
    placedGetMtx(self, &self->matrix);
    padAddUser(gPad, &self->keys, 9);
    self->keys.mask = 0;
    self->tapRange = 0x1F4000;
    touchObjectMakeMarker(self);
    if (progressGetWizpigAmulet(gameProgress) < 3)
        objectSetState(self, lampStateTell);
    else
        objectSetState(self, lampStateIdle);
    self->rubs = 0;
    self->spark = NULL;
}

/* @implements ov1:020EFADC ds tajLampTapped */
void tajLampTapped(TajLamp *self)
{
    if (!freezeIsOn() && touchIsPressed()) {
        self->keys.mask = 0x2FFF;
        self->allowTap(FALSE);
        objectSetState(self, lampStateLook);
    }
}

/* @implements ov1:020EFB18 ds tajLampUpdate */
void tajLampUpdate(TajLamp *self)
{
    padReadUser(gPad, &self->keys);
    touchModelUpdate(self);
    objectListUpdate(&self->things, 0);
    placedGetMtx(self, &self->matrix);
}

/* @implements ov1:020EFB4C ds tajLampRubSound
   louder and higher the faster the stylus moves */
void tajLampRubSound(TajLamp *self, s32 speed)
{
    if (!self->rubSound || !soundIsPlaying(self->rubSound))
        self->rubSound = soundPlaySimple(0x28, 0x1000, 3, 0);
    soundSetPitch(self->rubSound, fxClamp((speed << 5) - 0x1000, -0x1000, 0x10000));
    soundSetVolume(self->rubSound, FX_MulFunc(fxClamp((speed << 10) >> 12, 0, 0x7F) << 12, 0x20));
}

/* @implements ov1:020EFBBC ds tajLampEndRubSound */
BOOL tajLampEndRubSound(TajLamp *self)
{
    if (self->rubSound && soundIsPlaying(self->rubSound)) {
        soundStop(self->rubSound);
        self->rubSound = 0;
        return TRUE;
    }
    return FALSE;
}

/* @implements ov1:020EFBEC ds tajLampCountRubs
   a rub is the stylus going from one side of the lamp to the other, or from top to bottom; TRUE at the sixth */
BOOL tajLampCountRubs(TajLamp *self, s32 x, s32 y)
{
    if ((self->lastX < 0x6E && x > 0x92) || (self->lastX > 0x92 && x < 0x6E)) {
        self->lastX = x;
        if (x > 0x80)
            self->rot.z = randomBelow(0x1000);
        else
            self->rot.z = -randomBelow(0x1000);
        self->rubs++;
    } else if ((self->lastY < 0x4E && y > 0x72) || (self->lastY > 0x72 && y < 0x4E)) {
        self->lastY = y;
        self->rot.z = randomBelow(0x1000) / 2;
        self->rubs++;
    }
    if (self->rubs == 6)
        return TRUE;
    return FALSE;
}

/* @implements ov1:020EFCCC ds tajLampTell */
void tajLampTell(TajLamp *self)
{
    if (objectIsNewState(self)) {
        self->box = (HubTextBox *) objectListMakeOwn(gObjects, 0xEE, 1, 0, 0, 0);
        textBoxSetText(self->box, 0x586);
        G2S_SetBlendAlpha(1, 0x14, 0xA, 6);
    }
    if (self->box->closed) {
        progressSetWizpigAmulet(gameProgress, 3);
        gameSave();
        objectKill(self->box);
        self->box = NULL;
        objectSetState(self, lampStateIdleTold);
    }
}

/* @implements ov1:020EFD58 ds tajLampIdle */
void tajLampIdle(TajLamp *self)
{
    touchObjectCheck(self, 0);
}

/* @implements ov1:020EFD64 ds tajLampLook
   a camera before the lamp, on the side the player stands on */
void tajLampLook(TajLamp *self)
{
    if (objectIsNewState(self)) {
        s32 side = gRacers->pos.z <= self->pos.z ? 1 : 0;
        void *camera = objectNew(0x90);
        if (camera != NULL)
            camera = pointCameraInit(camera, side, gSetups);
        cameraControlChange(gCameras, camera, 2, 0x100, 0);
    }
    if (!touchIsDown())
        objectSetState(self, lampStateRub);
}

/* @implements ov1:020EFDD0 ds tajLampRub */
void tajLampRub(TajLamp *self)
{
    if (objectIsNewState(self)) {
        self->picture = (HubPicture *) objectListMakeOwn(&self->things, 0xEF, 1, 0, 0, 0);
        self->rubSound = 0;
    }
    if (self->picture->left || (self->keys.pressed & PAD_BUTTON_B)) {
        tajLampEndRubSound(self);
        soundPlaySimple(6, 0x1000, 3, 0);
        objectSetState(self->picture, lampPictureLeave);
        objectSetState(self, lampStateLeave);
        return;
    }
    s32 x, y;
    touchGetPlace(&x, &y);
    if (touchIsDown() && x > 0x32 && x < 0xC8 && y > 0x32 && y < 0x96) {
        s32 dx, dy;
        touchGetMove(&dx, &dy);
        tajLampRubSound(self, dx * dx + dy * dy);
        if (touchIsPressed()) {
            self->lastX = 0;
            self->lastY = 0;
        }
        if (distanceOf(dx) != 0 || distanceOf(dy) > 3)
            objectListMakeOwn(&self->things, 0x112, 4, x, y, 0);
        if (tajLampCountRubs(self, x, y)) {
            tajLampEndRubSound(self);
            soundPlaySimple(0xDB, 0x1000, 3, 0);
            objectSetState(self, lampStateShake);
        }
    } else {
        tajLampEndRubSound(self);
        self->rubs = 0;
    }
}

/* @implements ov1:020EFF1C ds tajLampShake */
void tajLampShake(TajLamp *self)
{
    if (objectIsNewState(self)) {
        objectSetState(self->picture, lampPictureLeave);
        self->rubSound = soundPlaySimple(0x18, 0x1000, 3, 0);
        self->shakeTime = 60;
        self->rot.z = 0;
        self->spark = (LampSpark *) objectListMakeOwn(gObjects, 0x42, 4, self->pos.x - 0x3000, self->pos.y + 0x3000, self->pos.z);
    }
    PlaceRecord *record = self->record;
    self->pos.x = record->pos.x;
    self->pos.y = record->pos.y;
    self->pos.z = record->pos.z;
    if (self->shakeTime == 0) {
        soundStop(self->rubSound);
        objectSetState(self, lampStateSpark);
        return;
    }
    self->pos.x += randomBelow(0x100);
    self->pos.y += randomBelow(0x100);
    self->pos.z += randomBelow(0x100);
    self->shakeTime--;
}

void lampSparkAim(LampSpark *self, fx32 x, fx32 y, fx32 z);
BOOL lampSparkFly(LampSpark *self);

/* @implements ov1:020F003C ds tajLampSparkFlies */
void tajLampSparkFlies(TajLamp *self)
{
    if (objectIsNewState(self)) {
        Vec *eye = &gCameras->eye;
        lampSparkAim(self->spark, eye->x, eye->y - 0x199A, eye->z);
    }
    if (lampSparkFly(self->spark))
        objectSetState(self, lampStateFade);
}

/* @implements ov1:020F008C ds tajLampFade */
void tajLampFade(TajLamp *self)
{
    if (objectIsNewState(self)) {
        self->light = 0;
        G2_SetBlendBrightness(0x1F, self->light);
    }
    self->light += 0xB33;
    if (self->light > 0x10000) {
        self->light = 0x10000;
        objectSetState(self, lampStateWishes);
    }
    G2_ChangeBlendBrightness(self->light >> 12);
}

/* @implements ov1:020F00E8 ds tajLampOpenWishes */
void tajLampOpenWishes(TajLamp *self)
{
    if (objectIsNewState(self))
        hubLeaveTo(gScene, 0x11, 1);
}

/* @implements ov1:020F0104 ds tajLampLeave */
void tajLampLeave(TajLamp *self)
{
    if (objectIsNewState(self))
        gRacers->letGo(TRUE);
    self->keys.mask = 0;
    if (!cameraMoves(gCameras) && self->picture->gone) {
        self->allowTap(TRUE);
        objectKill(self->picture);
        objectSetState(self, lampStateIdleLeft);
    }
}

/* @implements ov1:020F0170 ds lampSparkStart */
void lampSparkStart(LampSpark *self)
{
    particlesCreate(self, 0x196, LAMP_SPARKS);
    particlesSetScale(self, 0x99A);
    particlesSetTexture(self, assetGet(0x925));
    solidObjectSetBox(self, &self->pos, 0x3000, 0x5000, 0x3000);
    self->stays = 1;
}

/* @implements ov1:020F01C0 ds lampSparkNewOne */
void lampSparkNewOne(LampSpark *self, u16 i)
{
    particlesSetOffset(self, i, 0, 0, 0);
    particlesSetSpread(self, i, 0x148, 0x52, 0x29);
    particlesSetAnyLife(self, i, 10, 30);
    self->size[i] = 0x99A;
    self->stopped[i] = 0;
}

/* @implements ov1:020F0208 ds lampSparkMoveOne
   up and slowing down, then still; all the while it circles the middle at an ever greater distance */
void lampSparkMoveOne(LampSpark *self, u16 i)
{
    if (randomBelow(20) == 0 || self->speed[i].y <= 0 || self->offset[i].y > 0x4000)
        self->stopped[i] = 1;
    if (!self->stopped[i]) {
        particlesAddRise(self, i, -0x21);
        if (self->speed[i].y < 0x29) {
            self->speed[i].x = 0;
            self->speed[i].y = 0;
            self->speed[i].z = 0;
        }
        particlesMoveOffset(self, i);
    }
    if (self->size[i] < 0x2000)
        particlesGrow(self, i, 0x1029);
    Vec way;
    s32 yaw;
    vecSet(&way, self->offset[i].x, 0, self->offset[i].z);
    fx32 length = FX_MulFunc(VEC_Mag(&way), 0x1052);
    if (length > 0x666)
        length = 0x666;
    vecGetAngles(&way, &yaw, NULL, NULL);
    yaw += randomBelow(0x2000) + 0x4000;
    self->offset[i].x = fxSin(yaw) * length >> 12;
    self->offset[i].z = fxCos(yaw) * length >> 12;
}

/* @implements ov1:020F0374 ds lampSparkAim */
void lampSparkAim(LampSpark *self, fx32 x, fx32 y, fx32 z)
{
    self->target.x = x;
    self->target.y = y;
    self->target.z = z;
    VEC_Subtract(&self->target, &self->pos, &self->velocity);
    VEC_Normalize(&self->velocity, &self->velocity);
    vecScale(0x19A, &self->velocity, &self->velocity);
}

/* @implements ov1:020F03B4 ds lampSparkFly
   TRUE when it has arrived */
BOOL lampSparkFly(LampSpark *self)
{
    VEC_Add(&self->pos, &self->velocity, &self->pos);
    if (vecDistanceSquared(&self->pos, &self->target) < 0x10000)
        return TRUE;
    return FALSE;
}

/* @implements ov1:020F03E0 ds lampSparkDestroy */
LampSpark *lampSparkDestroy(LampSpark *self)
{
    particlesDestroyBase(self);
    return self;
}

/* @implements ov1:020F03EC ds lampSparkDelete */
LampSpark *lampSparkDelete(LampSpark *self)
{
    particlesDestroyBase(self);
    objectFree(self);
    return self;
}
}
