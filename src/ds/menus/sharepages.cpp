/* sharepages.cpp: two pages of the front menu. Page 0xF manages the things kept from friends, by a SharePanel alone.
   Page 0x11 trades them with a friend over the air: one console sends and waits, the other lists the consoles it hears
   and picks one, then a SharePanel does the rest. That page runs in steps, `lobby`: a step ends when its texts have slid
   away (lobbySlide). */
#include "ds.h"
#include "nitro.h"
#include "frontmenu.h"
#include "netsession.h"

extern "C" {

/* What the panel is made for. */
enum { PANEL_MANAGE = 1, PANEL_SEND = 2, PANEL_RECEIVE = 3 };

extern u8 vtHostRow[];                    /* HostRow */
extern u8 vtHostRowPart[];                    /* its base: only the two ways to destroy it */
extern const MenuState shareStateLeave;          /* slideOut */
extern u16 gOwnName[];                        /* the player's name */
extern u8 gSharing;
extern void *gSprites;                        /* the sprites of the menu that runs */
extern void *gObjects;                        /* and its objects */
extern void *gNet;                        /* the connection: 0x4540 bytes */

/* the panel */
SharePanel *savedViewerInit(SharePanel *self, s32 kind, s32 a, Glide *out);
void savedViewerDestroy(SharePanel *self);
void savedViewerUpdate(SharePanel *self, s32 x, s32 y);
BOOL savedViewerIsBusy(SharePanel *self);
void savedViewerSetAsking(SharePanel *self, s32 a);

/* an area that the pen can press */
void touchAddArea(TouchArea *self);
void touchRemoveArea(TouchArea *self);
BOOL touchIsAreaHit(TouchArea *self);
void touchBoxInit(TouchArea *self);

/* the radio */
void netSessionClose(void);
void netSessionUpdate(void);
void netSessionReset(void);
BOOL netSessionIsIdle(void);                       /* it does nothing */
BOOL netSessionIsHosting(void);                       /* this console offers the game */
BOOL netSessionIsJoined(void);                       /* it has joined one */
s32 netSessionCountOthers(void);                        /* how many have come */
void netSessionSetOwnName(u16 *name);
void netSessionGetOwnName(NetUser *user);
void netSessionOpen(NetUser *user);
void netSessionCloseEntry(void);
s32 netSessionCountRooms(void);                        /* consoles heard */
HostInfo *netSessionGetRoom(s32 n);
void netSessionJoin(HostInfo *host);
BOOL netSessionIsRoomOpen(HostInfo *host);
s32 netSessionGetStrength(void);                        /* 0 to 3 */
void wirelessStart(void);
void wirelessScan(BOOL (*wanted)(NetUser *user));
BOOL wirelessIsScanning(void);                       /* still looking */
void *netMessagesInit(void *self);
void netMessagesDestroy(void *self);
void netBarrierSet(void *self, s32 a);
void netBarrierArrive(void *self);
BOOL netBarrierPass(void *self, s32 a);

BOOL joinRowIs(HostRow *self, HostInfo *info);  /* the row is this console's */
void joinRowSetInfo(HostRow *self, HostInfo *info);  /* takes over what is new */

typedef struct { u32 w[0x20]; } OfferWords;     /* HostInfo.offer, to be copied at once */
HostRow *hostRowInit(HostRow *self, HostInfo *info, s32 number);
void shareSetNext(FrontMenu *self, s32 step);
void shareSet(FrontMenu *self, s32 step);
BOOL shareTextIsAt(FrontMenu *self, MenuPlate *text, s32 x, s32 y);
void shareMakeTexts(FrontMenu *self);
void shareDropHosts(FrontMenu *self);
void shareRefreshHosts(FrontMenu *self);
BOOL shareIsWanted(NetUser *user);

/* @implements ov2:020E2DA0 ds manageEnter */
void manageEnter(FrontMenu *self)
{
    SharePanel *panel;
    menuPagesAddTitle(self);
    menuPageAddBack(self, 1);
    panel = (SharePanel *) objectNew(sizeof(SharePanel));
    if (panel)
        panel = savedViewerInit(panel, PANEL_MANAGE, 0, &self->out);
    self->panel = panel;
}

/* @implements ov2:020E2DD4 ds manageUpdate
   back goes to the first page, or only takes away the question the panel asks */
void manageUpdate(FrontMenu *self)
{
    s32 x, y;
    menuPageGetTouch(self, &x, &y);
    savedViewerUpdate(self->panel, x, y);
    if (!self->panel->asking) {
        if (menuPageIsBack(self, x, y) && !savedViewerIsBusy(self->panel)) {
            soundMenuBack();
            if (self->panel->data) {
                soundStop(self->panel->sound);
                heapFree(self->panel->data);
            }
            frontMenuLeavePage(self);
        }
    } else {
        if (menuPageIsBack(self, x, y) && !savedViewerIsBusy(self->panel)) {
            soundMenuBack();
            savedViewerSetAsking(self->panel, 0);
        }
    }
}

/* @implements ov2:020E2E6C ds manageLeave */
void manageLeave(FrontMenu *self)
{
    SharePanel *panel = self->panel;
    if (panel) {
        savedViewerDestroy(panel);
        objectFree(panel);
    }
    self->panel = NULL;
}

/* @implements ov2:020E2E90 ds hostRowInit
   one line of the list of consoles that offer something, number 1 to 3 from the top, with the name of the player */
HostRow *hostRowInit(HostRow *self, HostInfo *info, s32 number)
{
    s32 y;
    *(void **) self = vtHostRowPart;
    self->info.length = info->length;
    self->info.strength = info->strength;
    self->info.address[0] = info->address[0];
    self->info.address[1] = info->address[1];
    self->info.address[2] = info->address[2];
    self->info.address[3] = info->address[3];
    self->info.address[4] = info->address[4];
    self->info.address[5] = info->address[5];
    self->info.ssidLength = info->ssidLength;
    self->info.ssid = info->ssid;
    self->info.capaInfo = info->capaInfo;
    self->info.rateBasic = info->rateBasic;
    self->info.rateSupport = info->rateSupport;
    self->info.beaconPeriod = info->beaconPeriod;
    self->info.dtimPeriod = info->dtimPeriod;
    self->info.channel = info->channel;
    self->info.cfpPeriod = info->cfpPeriod;
    self->info.cfpMaxDuration = info->cfpMaxDuration;
    self->info.gameInfoLength = info->gameInfoLength;
    self->info.otherElementCount = info->otherElementCount;
    *(OfferWords *) &self->info.offer = *(const OfferWords *) &info->offer;
    self->number = number;
    *(void **) self = vtHostRow;
    touchBoxInit(&self->area);
    y = (number - 1) * 0x38 + 0x20;
    self->name = (MenuPlate *) objectListMakeOwn(gObjects, MENU_PLATE, 4, 0x80000, y << 12, 0);
    menuLabelSetText(self->name, info->offer.name, 5, 1);
    menuPlateSetPicture(self->name, 0x1139, 0x128, 1);
    self->area.setRect(0x2A, y - 0x18, 0xD6, y + 0x18);
    touchAddArea(&self->area);
    return self;
}

/* @implements ov2:020E2FB4 ds hostRowDestroy */
HostRow *hostRowDestroy(HostRow *self)
{
    *(void **) self = vtHostRow;
    touchRemoveArea(&self->area);
    menuPlatePointerRelease(&self->name);
    spriteRemoveIn(&self->silentMark);
    return self;
}

/* @implements ov2:020E2FDC ds hostRowDelete */
HostRow *hostRowDelete(HostRow *self)
{
    *(void **) self = vtHostRow;
    touchRemoveArea(&self->area);
    menuPlatePointerRelease(&self->name);
    spriteRemoveIn(&self->silentMark);
    objectFree(self);
    return self;
}

/* @implements ov2:020E300C ds shareEnter */
void shareEnter(FrontMenu *self)
{
    void *connection;
    menuPagesAddTitle(self);
    menuPageAddBack(self, 1);
    self->lobbyLast = SHARE_NONE;
    self->lobby = SHARE_CHOOSE;
    self->lobbyNext = SHARE_CHOOSE;
    self->lobbySlide = 0;
    shareMakeTexts(self);
    cornerCursorInit(&self->cursorFrame, 1);
    cornerCursorHide(&self->cursorFrame);
    self->helpChanged = TRUE;
    netSessionSetOwnName(gOwnName);
    connection = objectNew(0x4540);
    if (connection)
        connection = netMessagesInit(connection);
    gNet = connection;
    netBarrierSet(gNet, 8);
}

/* @implements ov2:020E3084 ds shareSet
   the step begins now */
void shareSet(FrontMenu *self, s32 step)
{
    self->lobbyNext = step;
    self->lobby = step;
}

/* @implements ov2:020E3094 ds shareSetNext
   the step begins when the texts of this one have gone */
void shareSetNext(FrontMenu *self, s32 step)
{
    self->lobbyNext = step;
}

static inline void shareSeeStep(s32 *last, const s32 *now) { *last = *now; }
static inline BOOL shareStepIsNew(FrontMenu *self) { return self->lobby != self->lobbyLast ? TRUE : FALSE; }

/* @implements ov2:020E30A0 ds shareUpdate */
void shareUpdate(FrontMenu *self)
{
    NetUser user;
    s32 x, y;
    BOOL entered;

    if (self->lostFrames) {
        self->lostFrames--;
        if (self->lostFrames == 0 && self->lostText) {
            objectKill(self->lostText);
            self->lostText = NULL;
        }
    }
    menuPageGetTouch(self, &x, &y);
    cornerCursorHide(&self->cursorFrame);
    spriteClearFlags(self->back->sprite, 0x40);

    if (playersAreMany()) {
        netSessionUpdate();
        if (!self->signal) {
            self->signal = spriteListAdd(gSprites, 0x832, 0x830, screensAreSwapped());
            self->signal->moveTo(0xF6000, 0xB6000);
        }
        if (self->signal)
            spriteSetFrame(self->signal, 3 - netSessionGetStrength());
    }

    switch (self->lobbySlide) {
    case 1:
        if (glideStep(&self->out))
            self->lobbySlide = 0;
        break;
    case 2:
        if (glideStep(&self->out)) {
            shareMakeTexts(self);
            self->lobbySlide = 1;
            self->out.value = 0x80000;
            self->out.target = 0;
        }
        break;
    case 0:
        if (self->lobby != self->lobbyNext) {
            self->lobbySlide = 2;
            self->lobby = self->lobbyNext;
        }
        break;
    }
    if (self->lobbySlide == 0) {
        entered = shareStepIsNew(self);
        shareSeeStep(&self->lobbyLast, &self->lobby);
        switch (self->lobby) {
        case SHARE_CHOOSE: {
            u8 receive;
            BOOL pressed;
            MenuPlate *text;
            s32 help, width, height;
            if (entered) {
                if (!playersAreMany())
                    wirelessStart();
                else
                    netSessionReset();
            }
            if (!netSessionIsIdle())
                break;
            receive = self->receive;
            pressed = FALSE;
            if (self->pad.pressed & MENU_KEY_A)
                pressed = TRUE;
            if (touchIsPressed() || pressed) {
                if (shareTextIsAt(self, self->sendText, x, y) || (!self->receive && pressed)) {
                    if (!self->receive) {
                        soundMenuChoose();
                        shareSetNext(self, SHARE_SEND);
                    } else {
                        self->receive = FALSE;
                        if (soundIsPlaying(self->moveSound))
                            soundStop(self->moveSound);
                        self->moveSound = soundPlaySimple(0x11D, 0x1000, 3, 0);
                    }
                } else if (shareTextIsAt(self, self->receiveText, x, y) || (self->receive && pressed)) {
                    if (self->receive) {
                        soundMenuChoose();
                        shareSetNext(self, SHARE_RECEIVE);
                    } else {
                        self->receive = TRUE;
                        if (soundIsPlaying(self->moveSound))
                            soundStop(self->moveSound);
                        self->moveSound = soundPlaySimple(0x11D, 0x1000, 3, 0);
                    }
                }
            }
            if (menuPageIsBack(self, x, y)) {
                soundMenuBack();
                shareSet(self, SHARE_LEAVE);
            }
            cornerCursorShow(&self->cursorFrame);
            if (self->pad.pressed & (MENU_KEY_UP | MENU_KEY_DOWN)) {
                self->receive = !self->receive;
                if (soundIsPlaying(self->moveSound))
                    soundStop(self->moveSound);
                self->moveSound = soundPlaySimple(0x11D, 0x1000, 3, 0);
            }
            text = self->sendText;
            help = 0x14AC;
            if (self->receive) {
                text = self->receiveText;
                help = 0x14AD;
            }
            width = menuLabelGetWidth(text);
            height = menuLabelGetHeight(text);
            cornerCursorUpdate(&self->cursorFrame, (text->pos.x >> 12) - (width >> 1) - (width & 1),
                              (text->pos.y >> 12) - (height >> 1) - (height & 1) - 1, width, height + 1);
            if (self->helpChanged || receive != self->receive) {
                frontMenuMakeHelp(self);
                menuLabelSetText(self->help, textGet(help, NULL), 5, 0);
                self->helpChanged = FALSE;
            }
            break;
        }
        case SHARE_SEND:
            if (entered) {
                self->lobbyStep = 1;
                self->lobbyLastStep = 0;
            }
            self->lobbyLastStep = self->lobbyStep;
            switch (self->lobbyStep) {
            case 1:
                if (netSessionIsIdle()) {
                    netSessionGetOwnName(&user);
                    user.mode = 3;
                    user.max = 2;
                    netSessionOpen(&user);
                    self->lobbyStep = 2;
                }
                break;
            case 2:
                if (netSessionCountOthers() > 0) {
                    netSessionCloseEntry();
                    shareSet(self, SHARE_MEET);
                }
                break;
            }
            if (menuPageIsBack(self, x, y)) {
                netSessionReset();
                soundMenuBack();
                shareSetNext(self, SHARE_CHOOSE);
            }
            break;
        case SHARE_RECEIVE:
            if (entered) {
                self->lobbyStep = 1;
                self->lobbyLastStep = 0;
                shareDropHosts(self);
            }
            self->lobbyLastStep = self->lobbyStep;
            switch (self->lobbyStep) {
            case 1:
                if (netSessionIsIdle()) {
                    self->lobbyStep = 3;
                    wirelessScan(shareIsWanted);
                }
                break;
            case 3:
                if (!wirelessIsScanning()) {
                    shareRefreshHosts(self);
                    wirelessScan(shareIsWanted);
                }
                break;
            }
            if (menuPageIsBack(self, x, y)) {
                shareDropHosts(self);
                netSessionReset();
                soundMenuBack();
                shareSetNext(self, SHARE_CHOOSE);
                break;
            }
            for (u32 i = 0; i < 3; i++) {
                HostRow *row = self->hosts[i];
                if (row && touchIsPressed() && touchIsAreaHit(&row->area)) {
                    self->chosenHost = i;
                    soundMenuChoose();
                    shareSet(self, SHARE_JOIN);
                }
            }
            break;
        case SHARE_JOIN:
            if (entered) {
                self->lobbyStep = 1;
                self->lobbyLastStep = 0;
            }
            self->lobbyLastStep = self->lobbyStep;
            switch (self->lobbyStep) {
            case 1:
                if (wirelessIsScanning())
                    netSessionReset();
                self->lobbyStep = 4;
                break;
            case 4:
                if (netSessionIsIdle()) {
                    netSessionJoin(&self->hosts[self->chosenHost]->info);
                    self->lobbyStep = 5;
                }
                break;
            case 5:
                if (netSessionIsIdle())
                    shareSet(self, SHARE_RECEIVE);
                else if (netSessionIsJoined())
                    shareSet(self, SHARE_MEET);
                break;
            }
            break;
        case SHARE_MEET:
            if (entered)
                netBarrierArrive(gNet);
            if (netBarrierPass(gNet, 1))
                shareSetNext(self, SHARE_TRADE);
            break;
        case SHARE_TRADE:
            if (entered) {
                SharePanel *panel;
                shareDropHosts(self);
                panel = (SharePanel *) objectNew(sizeof(SharePanel));
                if (panel)
                    panel = savedViewerInit(panel, netSessionIsHosting() ? PANEL_SEND : PANEL_RECEIVE, 0, &self->out);
                self->panel = panel;
            }
            savedViewerUpdate(self->panel, x, y);
            if (netSessionIsIdle() || (netSessionIsHosting() && !netSessionCountOthers())
                || (menuPageIsBack(self, x, y) && !savedViewerIsBusy(self->panel))) {
                SharePanel *panel;
                if (menuPageIsBack(self, x, y))
                    soundMenuBack();
                if (netSessionIsIdle() || (netSessionIsHosting() && !netSessionCountOthers())) {
                    self->lostText = (MenuLabel *) objectListMakeOwn(&self->objects, MENU_LABEL, 4, 0x80000, 0xA0000, 0);
                    menuButtonSetProgress(self->lostText, &self->out);
                    menuLabelSetText(self->lostText, textGet(0x147C, NULL), 0, 1);
                    slideSet(&self->lostText->slide, 0, 0, 0x1000);
                    self->lostFrames = 100;
                }
                panel = self->panel;
                if (panel) {
                    savedViewerDestroy(panel);
                    objectFree(panel);
                }
                self->panel = NULL;
                shareSetNext(self, SHARE_CHOOSE);
            }
            if (self->panel && (self->panel->state == 6 || self->panel->state == 7))
                spriteSetFlags(self->back->sprite, 0x40);
            break;
        case SHARE_LEAVE:
            if (entered && !netSessionIsIdle())
                netSessionReset();
            if (playersAreMany() && netSessionIsIdle())
                netSessionClose();
            if (!playersAreMany()) {
                self->nextPage = 0;
                menuPageSetState(self, shareStateLeave);
            }
            break;
        }
    }
}

/* @implements ov2:020E37E8 ds shareTextIsAt
   the pen is on the text, or not more than four dots from it */
BOOL shareTextIsAt(FrontMenu *self, MenuPlate *text, s32 x, s32 y)
{
    s32 width = menuLabelGetWidth(text);
    s32 height = menuLabelGetHeight(text);
    s32 centreX = text->pos.x >> 12;
    s32 centreY = text->pos.y >> 12;
    if (text && isNearMiddle(x, y, centreX, centreY, (width >> 1) + 4, (height >> 1) + 4))
        return TRUE;
    return FALSE;
}

/* @implements ov2:020E3830 ds shareMakeTexts
   SEND and RECEIVE, or the line that says for whom one waits */
void shareMakeTexts(FrontMenu *self)
{
    menuPlatePointerRelease(&self->sendText);
    menuPlatePointerRelease(&self->receiveText);
    menuLabelPointerRelease(&self->waitText);
    switch (self->lobby) {
    case SHARE_NONE:
        break;
    case SHARE_CHOOSE:
        self->sendText = (MenuPlate *) objectListMakeOwn(&self->objects, MENU_PLATE, 4, 0x80000, 0x41000, 0);
        menuButtonSetProgress(self->sendText, &self->out);
        menuLabelSetText(self->sendText, textGet(0x1140, NULL), 5, 1);
        slideSet(&self->sendText->slide, SLIDE_LEFT, 0, 0x1000);
        self->receiveText = (MenuPlate *) objectListMakeOwn(&self->objects, MENU_PLATE, 4, 0x80000, 0x78000, 0);
        menuButtonSetProgress(self->receiveText, &self->out);
        menuLabelSetText(self->receiveText, textGet(0x1141, NULL), 5, 1);
        slideSet(&self->receiveText->slide, SLIDE_RIGHT, 0, 0x1000);
        break;
    case SHARE_SEND:
        self->waitText = (MenuLabel *) objectListMakeOwn(&self->objects, MENU_LABEL, 4, 0x80000, 0x60000, 0);
        menuButtonSetProgress(self->waitText, &self->out);
        menuLabelSetText(self->waitText, textGet(0x1143, NULL), 0, 1);
        slideSet(&self->waitText->slide, SLIDE_LEFT, 0, 0x1000);
        break;
    case SHARE_RECEIVE:
        self->waitText = (MenuLabel *) objectListMakeOwn(&self->objects, MENU_LABEL, 4, 0x80000, 0xB0000, 0);
        menuButtonSetProgress(self->waitText, &self->out);
        menuLabelSetText(self->waitText, textGet(0x1144, NULL), 0, 1);
        slideSet(&self->waitText->slide, SLIDE_LEFT, 0, 0x1000);
        break;
    }
}

/* @implements ov2:020E39DC ds shareDropHosts */
void shareDropHosts(FrontMenu *self)
{
    for (u32 i = 0; i < 3; i++) {
        HostRow *row = self->hosts[i];
        if (row) {
            if (row)
                row->free();
            self->hosts[i] = NULL;
        }
    }
    self->hostCount = 0;
}

/* @implements ov2:020E3A14 ds shareRefreshHosts
   consoles that have gone lose their row, new ones get a free one, and one that is not to be reached gets a mark */
void shareRefreshHosts(FrontMenu *self)
{
    for (u32 i = 0; i < 3; i++) {
        if (self->hosts[i]) {
            BOOL found = FALSE;
            for (s32 j = 0; j < netSessionCountRooms(); j++) {
                if (joinRowIs(self->hosts[i], netSessionGetRoom(j)) && netSessionIsRoomOpen(&self->hosts[i]->info)) {
                    found = TRUE;
                    break;
                }
            }
            if (!found) {
                if (self->hosts[i])
                    self->hosts[i]->free();
                self->hosts[i] = NULL;
                self->hostCount--;
            }
        }
    }
    for (s32 n = 0; n < netSessionCountRooms(); n++) {
        HostInfo *info = netSessionGetRoom(n);
        s32 place = -1;
        for (u32 i = 0; i < 3; i++) {
            if (!self->hosts[i]) {
                if (place == -1)
                    place = i;
            } else if (joinRowIs(self->hosts[i], info)) {
                place = -1;
                break;
            }
        }
        if (place != -1 && netSessionIsRoomOpen(info)) {
            HostRow *row = (HostRow *) objectNew(sizeof(HostRow));
            if (row)
                row = hostRowInit(row, info, place + 1);
            self->hosts[place] = row;
            self->hostCount++;
        }
    }
    for (u32 i = 0; i < 3; i++) {
        if (self->hosts[i]) {
            for (s32 j = 0; j < netSessionCountRooms(); j++) {
                HostInfo *info = netSessionGetRoom(j);
                if (joinRowIs(self->hosts[i], info)) {
                    joinRowSetInfo(self->hosts[i], info);
                    break;
                }
            }
        }
    }
    for (u32 i = 0; i < 3; i++) {
        if (self->hosts[i]) {
            for (s32 j = 0; j < netSessionCountRooms(); j++) {
                if (joinRowIs(self->hosts[i], netSessionGetRoom(j))) {
                    if (!netSessionIsRoomOpen(&self->hosts[i]->info)) {
                        if (!self->hosts[i]->silentMark) {
                            s32 width = menuLabelGetWidth(self->hosts[i]->name);
                            s32 left = 0x80 - (width >> 1);
                            s32 y = i * 0x38 + 0x20;
                            self->hosts[i]->silentMark = spriteListAddAt(gSprites, 0x886, 0x887, 0, 0, 1);
                            self->hosts[i]->silentMark->moveTo((left - 0x10) << 12, y << 12);
                        }
                    } else if (self->hosts[i]->silentMark) {
                        spriteRemoveIn(&self->hosts[i]->silentMark);
                    }
                    break;
                }
            }
        }
    }
}

/* @implements ov2:020E3C44 ds shareIsWanted
   only consoles on this page are listed, not those that offer a race */
BOOL shareIsWanted(NetUser *user)
{
    if (user->mode == 3)
        return TRUE;
    return FALSE;
}

/* @implements ov2:020E3C54 ds shareLeave */
void shareLeave(FrontMenu *self)
{
    spriteRemoveIn(&self->signal);
    {
        void *connection = gNet;
        if (connection) {
            if (connection) {
                netMessagesDestroy(connection);
                objectFree(connection);
            }
            gNet = NULL;
        }
    }
    shareSeeStep(&self->lobbyLast, &self->lobby);
    self->lobby = SHARE_NONE;
    shareMakeTexts(self);
    {
        SharePanel *panel = self->panel;
        if (panel) {
            if (panel) {
                savedViewerDestroy(panel);
                objectFree(panel);
            }
            self->panel = NULL;
        }
    }
    if (self->lostText) {
        objectKill(self->lostText);
        self->lostText = NULL;
    }
    cornerCursorDestroy(&self->cursorFrame);
    gSharing = FALSE;
}

/* @implements ov2:020E3CE8 ds hostRowBaseDelete */
void *hostRowBaseDelete(void *self)
{
    objectFree(self);
    return self;
}

/* @implements ov2:020E3CF4 ds hostRowBaseDestroy */
void *hostRowBaseDestroy(void *self)
{
    return self;
}

}
