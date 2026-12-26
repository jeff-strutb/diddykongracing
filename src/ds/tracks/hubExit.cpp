/* hubExit.cpp: how the player leaves a level of the island: the voice that says a level's name, the exits, the exits
   that let the player choose how to play what is already won, and an area that only shows a text. */
#include "ds.h"
#include "nitro.h"
#include "hub.h"

typedef struct {
    HubTrigger base;
    TextArea *area;                     /* 10 */
} TextTrigger;                          /* 14 */

struct TextArea {
    void *vt;                           /* 00 */
    u8 pad04[0x24];
    TextTrigger *trigger;               /* 28 */
    void *sign;                         /* 2C: the text that is shown */
    s32 text;                           /* 30: its number */
};                                      /* 34 */

extern "C" {

extern u8 vtExitTrigger[];
extern u8 vtTextArea[];
extern u8 vtTextAreaPart[];
extern s32 levelNameVoice;              /* the voice */

void textAreaShow(TextArea *self);
void textAreaHide(TextArea *self);

/* @implements ov1:020E4F08 ds levelNameSay */
void levelNameSay(s32 level)
{
    s16 name = -1;

    if (sceneIsWorld(level)) {
        switch (level) {
        case 0x79:
            name = 0x11C;
            break;
        case 0x7A:
            name = 0x118;
            break;
        case 0x7B:
            name = 0x117;
            break;
        case 0x7C:
            name = 0x11A;
            break;
        case 0x7D:
            name = 0x119;
            break;
        }
    } else {
        switch (trackOfScene(level)) {
        case 0:
            name = 0x71;
            break;
        case 1:
            name = 0x66;
            break;
        case 2:
            name = 0x5B;
            break;
        case 3:
            name = 0x5E;
            break;
        case 6:
            name = 0x52;
            break;
        case 4:
            name = 0x6A;
            break;
        case 5:
            name = 0x4A;
            break;
        case 7:
            name = 0x65;
            break;
        case 8:
            name = 0x49;
            break;
        case 10:
            name = 0x55;
            break;
        case 9:
            name = 0x6F;
            break;
        case 11:
            name = 0x4C;
            break;
        case 14:
            name = 0x70;
            break;
        case 13:
            name = 0x61;
            break;
        case 12:
            name = 0x73;
            break;
        case 15:
            name = 0x60;
            break;
        case 18:
            name = 0x50;
            break;
        case 17:
            name = 0x6E;
            break;
        case 16:
            name = 0x51;
            break;
        case 19:
            name = 0x4F;
            break;
        }
    }
    levelNameVoice = 0;
    if (name != -1) {
        levelNameVoice = soundPlaySimple(name, FX_ONE, 4, 0);
    }
}

/* @implements ov1:020E5008 ds levelNameIsSaid */
BOOL levelNameIsSaid(void)
{
    if (!soundIsPlaying(levelNameVoice)) {
        levelNameVoice = 0;
        return FALSE;
    }
    return TRUE;
}

/* @implements ov1:020E5028 ds exitTriggerInit2 */
ExitTrigger *exitTriggerInit2(ExitTrigger *self)
{
    triggerActionInit(self);
    self->base.vt = vtExitTrigger;
    self->level = 0;
    self->start = NULL;
    return self;
}

/* @implements ov1:020E5044 ds exitTriggerInit */
ExitTrigger *exitTriggerInit(ExitTrigger *self)
{
    triggerActionInit(self);
    self->base.vt = vtExitTrigger;
    self->level = 0;
    self->start = NULL;
    return self;
}

/* @implements ov1:020E5060 ds exitTriggerDestroy */
ExitTrigger *exitTriggerDestroy(ExitTrigger *self)
{
    self->base.vt = vtExitTrigger;
    if (self->start != NULL) {
        objectFree(self->start);
    }
    triggerActionDestroy2(self);
    return self;
}

/* @implements ov1:020E5080 ds exitTriggerDelete */
ExitTrigger *exitTriggerDelete(ExitTrigger *self)
{
    self->base.vt = vtExitTrigger;
    if (self->start != NULL) {
        objectFree(self->start);
    }
    triggerActionDestroy2(self);
    objectFree(self);
    return self;
}

/* @implements ov1:020E50A8 ds exitTriggerDestroy2 */
ExitTrigger *exitTriggerDestroy2(ExitTrigger *self)
{
    self->base.vt = vtExitTrigger;
    if (self->start != NULL) {
        objectFree(self->start);
    }
    triggerActionDestroy2(self);
    return self;
}

/* @implements ov1:020E50C8 ds exitTriggerSetLevel */
void exitTriggerSetLevel(ExitTrigger *self, s32 level)
{
    self->level = level;
}

/* @implements ov1:020E50CC ds exitTriggerSetStart
   where the vehicle drives on from while the picture fades */
void exitTriggerSetStart(ExitTrigger *self, HubPlace *start)
{
    if (start != NULL) {
        if (self->start == NULL) {
            HubReturn *copy = (HubReturn *) objectNewTagged(sizeof(HubReturn), 0x1C);

            if (copy != NULL) {
                copy->next = 0;
            }
            self->start = copy;
        }
        self->start->x = start->x;
        self->start->y = start->y;
        self->start->z = start->z;
        self->start->size = start->size;
        self->start->way = start->way;
        self->start->choice = start->choice;
    } else if (self->start != NULL) {
        objectFree(self->start);
        self->start = NULL;
    }
}

/* @implements ov1:020E5120 ds exitTriggerEnter
   to the level; the vehicle it is played with and what the saved game keeps of it; the camera stays and looks after the
   player */
void exitTriggerEnter(ExitTrigger *self)
{
    Hub *hub = gScene;
    HubPlayer *player;
    Vec *eye;
    void *camera;

    hubLeaveTo(hub, self->level, 0);
    pauseMenuSetEnabled(objectListFindKind(hub->screenObjects, 0xEC), FALSE);
    gRaceKind = 0;
    if (sceneIsRace(self->level)) {
        gVehicle = trackGetFirstVehicle(trackOfScene(self->level));
    } else if (sceneIsWorld(self->level)) {
        progressSetLastWorld(PROGRESS, gameKind, self->level);
        if (self->level != LEVEL_ISLAND && self->level != LEVEL_CAVE) {
            progressSeeWorld(PROGRESS, self->level);
        }
        gameState = 1;
        gLastLevel = gLevel;
    }
    if (gLevel == LEVEL_ISLAND) {
        progressSetLastVehicle(PROGRESS, gameKind, gVehicle);
        gameState = 1;
        gVehicle = 0;
    }
    if (self->level == LEVEL_ISLAND) {
        gVehicle = progressGetLastVehicle(PROGRESS, gameKind);
    }
    if (self->level == LEVEL_WORLD_2) {
        gVehicle = 1;
    }
    player = PLAYER;
    triggerSetRemoveVisitor(gAreas, player);
    player->hasVoice = 0;
    if (self->start != NULL) {
        racerDriveTo(player, self->start);
    } else {
        player->touched();
    }
    eye = &gCameras->pos;
    camera = objectNewTagged(0x94, 0x18);
    if (camera != NULL) {
        camera = objectCameraInit(camera, player, eye->x, eye->y, eye->z);
    }
    cameraControlChange(gCameras, camera, 2, 4, 0);
    levelNameSay(self->level);
}

/* @implements ov1:020E5270 ds worldExitEnter
   stops the player and opens the menu: a won race again with or without silver coins, a boss at three speeds */
void worldExitEnter(ExitTrigger *self)
{
    u8 *objects = gScene->screenObjects;
    WorldChoice *menu;

    pauseMenuSetEnabled(objectListFindKind(objects, 0xEC), FALSE);
    triggerSetRemoveVisitor(gAreas, PLAYER);
    racerSetSoundOn(PLAYER, FALSE);
    soundStopAll();
    menu = (WorldChoice *) objectListMakeOwn(objects, 0x10D, 4, 0, 0, 0);
    gRaceKind = 0;
    if (sceneIsBoss(self->level)) {
        worldChoiceSetKind(menu, 2);
    } else {
        worldChoiceSetKind(menu, 1);
        worldChoiceSetRace(menu, trackOfScene(self->level));
    }
    worldChoiceSetStart(menu, self->start);
}

/* @implements ov1:020E5C7C ds worldExitDestroy */
ExitTrigger *worldExitDestroy(ExitTrigger *self)
{
    exitTriggerDestroy2(self);
    return self;
}

/* @implements ov1:020E5C88 ds worldExitDelete */
ExitTrigger *worldExitDelete(ExitTrigger *self)
{
    exitTriggerDestroy2(self);
    objectFree(self);
    return self;
}

/* @implements ov1:020E5C9C ds textTriggerEnter */
void textTriggerEnter(TextTrigger *self)
{
    textAreaShow(self->area);
}

/* @implements ov1:020E5CA8 ds textTriggerLeave */
void textTriggerLeave(TextTrigger *self)
{
    textAreaHide(self->area);
}

/* @implements ov1:020E5CB4 ds textAreaInit */
TextArea *textAreaInit(TextArea *self)
{
    TextTrigger *trigger;

    triggerZoneInit(self);
    self->vt = vtTextArea;
    trigger = (TextTrigger *) objectNewTagged(sizeof(TextTrigger), 0x1C);
    if (trigger != NULL) {
        triggerActionInit(trigger);
        trigger->base.vt = vtTextAreaPart;
    }
    self->trigger = trigger;
    trigger->area = self;
    self->sign = NULL;
    self->text = -1;
    triggerZoneAddAction(self, self->trigger);
    return self;
}

/* @implements ov1:020E5CF4 ds textAreaDestroy */
TextArea *textAreaDestroy(TextArea *self)
{
    self->vt = vtTextArea;
    textAreaHide(self);
    triggerZoneDestroy2(self);
    return self;
}

/* @implements ov1:020E5D10 ds textAreaDelete */
TextArea *textAreaDelete(TextArea *self)
{
    self->vt = vtTextArea;
    textAreaHide(self);
    triggerZoneDestroy2(self);
    objectFree(self);
    return self;
}

/* @implements ov1:020E5D30 ds textAreaSetText */
void textAreaSetText(TextArea *self, s32 text)
{
    self->text = text;
}

/* @implements ov1:020E5D34 ds textAreaShow */
void textAreaShow(TextArea *self)
{
    if (self->sign == NULL) {
        self->sign = objectListMakeOwn(gObjects, 0xEE, 4, 0, 0, 0);
        textBoxOpen(self->sign, self->text);
        textBoxLockKeys(self->sign);
        textBoxSetQuick(self->sign);
        textBoxDimBehind(self->sign);
    }
}

/* @implements ov1:020E5D74 ds textAreaHide */
void textAreaHide(TextArea *self)
{
    if (self->sign != NULL) {
        objectKill(self->sign);
        self->sign = NULL;
    }
}

/* @implements ov1:020E5D88 ds textTriggerDestroy */
TextTrigger *textTriggerDestroy(TextTrigger *self)
{
    triggerActionDestroy2(self);
    return self;
}

/* @implements ov1:020E5D94 ds textTriggerDelete */
TextTrigger *textTriggerDelete(TextTrigger *self)
{
    triggerActionDestroy2(self);
    objectFree(self);
    return self;
}

}
