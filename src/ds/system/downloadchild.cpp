/* downloadchild.cpp: the start of the program on a console without the card: it goes on with the radio to the parent that
   sent it, and waits for the message with the rules of the game. Before it the end of everything when the radio
   fails. */
#include "ds.h"
#include "nitro.h"

extern "C" {

#define NET_GAME_RULES 0x20
#define WM_ERRCODE_OPERATING 2
#define PXI_FIFO_TAG_CARTRIDGE 14

typedef union { WMBssDesc desc; u32 align; } ParentDesc;
typedef struct { u8 head; u8 rules[4]; u8 pad05[3]; s32 unlocked; s32 gameKind; } GameRulesMessage;

extern volatile u8 radioIsStopping;                  /* the radio is still being turned off */
extern volatile u8 downloadChildHasRules;                  /* the rules have come */
extern void *gNet;                        /* the messages of the net */
extern u8 gIsDownloaded;                           /* this console has no card */
extern s32 gNetGameKind, gNetSeed;
extern u8 gGameRules[4];
extern u8 gameProgress[];                         /* the progress */

s32 netSessionClose(void);
void netSessionUpdate(void);
BOOL netSessionIsIdle(void);
BOOL netSessionIsJoined(void);
void netSessionSetOwnName(const u16 *name);
void netSessionJoin(WMBssDesc *parent);
void netTransferOpen(void);
s32 netTransferCountFinished(void);
void netTransferSetReceived(s32 channel, void (*received)(void));
void netTransferSetAllocate(s32 channel, void *(*getRoom)(void));
void wirelessStart(void);
void wirelessShowErrors(BOOL show);
void *netMessagesInit(void *self);
void netMessagesReceive(void *self);
void netMessagesSend(void *self);
BOOL netMessagesListen(void *self, s32 kind, void (*fn)(void *owner, GameRulesMessage *m), void *owner);
BOOL netMessagesUnlisten(void *self, s32 kind, void (*fn)(void *owner, GameRulesMessage *m));
void assetsShareReceived(void);
void *assetsGetShareRoom(void);
void errorPrint(const char *text, s32 x, s32 y, u16 colour);
void errorClear(u16 colour);
void errorOpenScreen(void);
u16 letterUpper(u16 letter);
void heapKeep(void *p);
void *objectNew(u32 size);
void progressSetUnlocked(void *progress, u32 unlocked);

void downloadChildTakeRules(void *owner, GameRulesMessage *message);

/* @implements main:0205D894 ds radioIsOff */
void radioIsOff(void *arg)
{
    radioIsStopping = FALSE;
}

/* @implements main:0205D8A0 ds radioFailed
   "Communications Error", "Please power off your DS": it never comes back */
void radioFailed(BOOL failed)
{
    radioIsStopping = TRUE;
    if (WM_Disable(radioIsOff) != WM_ERRCODE_OPERATING)
        radioIsStopping = FALSE;
    while (radioIsStopping)
        ;
    errorOpenScreen();
    errorClear(0);
    errorPrint("Communications Error", 36, 82, 0x7FFF);
    errorPrint("Please power off your DS", 20, 102, 0x7FFF);
    while (PXI_SendWordByFifo(PXI_FIFO_TAG_CARTRIDGE, 1, FALSE) != 0)
        SVC_WaitByLoop(1);
    OS_Terminate();
}

#pragma optimize_for_size on

/* @implements main:0205D928 ds downloadChildStart
   the owner's name, in capitals, is what the others will see */
void downloadChildStart(void)
{
    ParentDesc parent;
    OSOwnerInfo owner;
    u16 name[11];
    void *memory;
    u16 *nickName;
    s32 i;

    MB_ReadMultiBootParentBssDesc(&parent.desc, 0x1E0, 0x18, FALSE, FALSE);
    memory = objectNew(0x4540);
    if (memory != NULL)
        memory = netMessagesInit(memory);
    gNet = memory;
    heapKeep(gNet);
    netMessagesListen(gNet, NET_GAME_RULES, downloadChildTakeRules, NULL);
    parent.desc.gameInfo.tgid++;
    gIsDownloaded = TRUE;
    OS_GetOwnerInfo(&owner);
    for (i = 0, nickName = owner.nickName; i < owner.nickNameLength; i++)
        name[(u32) i] = letterUpper(nickName[i]);
    name[owner.nickNameLength] = 0;
    netSessionSetOwnName(name);
    wirelessStart();
    wirelessShowErrors(TRUE);
    while (!netSessionIsIdle()) {
        netMessagesReceive(gNet);
        netMessagesSend(gNet);
        netSessionUpdate();
        OS_WaitVBlankIntr();
    }
    netSessionJoin(&parent.desc);
    while (!netSessionIsJoined()) {
        netMessagesReceive(gNet);
        netMessagesSend(gNet);
        netSessionUpdate();
        OS_WaitVBlankIntr();
    }
    netTransferOpen();
    netTransferSetAllocate(1, assetsGetShareRoom);
    netTransferSetAllocate(3, assetsGetShareRoom);
    netTransferSetReceived(1, assetsShareReceived);
    netTransferSetReceived(3, assetsShareReceived);
    while (netTransferCountFinished() < 2 || !downloadChildHasRules) {
        netMessagesReceive(gNet);
        netMessagesSend(gNet);
        netSessionUpdate();
        OS_WaitVBlankIntr();
    }
    netSessionClose();
    netMessagesUnlisten(gNet, NET_GAME_RULES, downloadChildTakeRules);
}

#pragma optimize_for_size off

/* @implements main:0205DA70 ds downloadChildTakeRules */
void downloadChildTakeRules(void *owner, GameRulesMessage *message)
{
    downloadChildHasRules = TRUE;
    gNetGameKind = message->gameKind;
    gGameRules[0] = message->rules[0];
    gGameRules[1] = message->rules[1];
    gGameRules[2] = message->rules[2];
    gGameRules[3] = message->rules[3];
    gNetSeed = 0xABCD1234;
    progressSetUnlocked(gameProgress, message->unlocked);
}

}
