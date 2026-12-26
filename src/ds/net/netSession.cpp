/* netSession.cpp: the one door to a game of more than one machine. The session under way answers itself, by its table; who asks
   does not know whether it goes through the air or over the internet. */
#include "ds.h"
#include "nitro.h"
#include "netsession.h"

extern "C" {

extern NetSession *gNetSession;                 /* the session under way */
extern u16 gNetOwnName[11];                     /* the player's own name */

BOOL playersAreMany(void);
void textCopy(const u16 *from, u16 *to);

/* @implements main:02009308 ds netSessionSet */
void netSessionSet(NetSession *session) {
    gNetSession = session;
}

/* @implements main:02009314 ds netSessionGet */
NetSession *netSessionGet(void) {
    return gNetSession;
}

/* @implements main:02009320 ds netSessionGetKind
   0 without a session */
s32 netSessionGetKind(void) {
    if (gNetSession)
        return gNetSession->getKind();
    return 0;
}

/* @implements main:0200933C ds netSessionClose */
void netSessionClose(void) {
    gNetSession->close();
}

/* @implements main:02009350 ds netSessionUpdate */
BOOL netSessionUpdate(void) {
    return gNetSession->update();
}

#ifndef DS_NO_ASM

/* @implements main:02009364 ds netSessionUpdateOnStack
   with the stack at another place, which C cannot say */
asm BOOL netSessionUpdateOnStack(void *stack) {
    push {r4, lr}
    mov r4, sp
    mov sp, r0
    bl netSessionUpdate
    mov sp, r4
    pop {r4, pc}
}

#else

/* the same on the stack it is called with */
BOOL netSessionUpdateOnStack(void *stack) {
    return netSessionUpdate();
}

#endif

/* @implements main:02009374 ds netSessionReset */
void netSessionReset(void) {
    gNetSession->reset();
}

/* @implements main:02009388 ds netSessionIsIdle */
BOOL netSessionIsIdle(void) {
    if (playersAreMany())
        return gNetSession->isIdle();
    return FALSE;
}

/* @implements main:020093A8 ds netSessionIsHosting */
BOOL netSessionIsHosting(void) {
    if (playersAreMany())
        return gNetSession->isHosting();
    return FALSE;
}

/* @implements main:020093C8 ds netSessionIsJoined */
BOOL netSessionIsJoined(void) {
    if (playersAreMany())
        return gNetSession->isJoined();
    return FALSE;
}

/* @implements main:020093E8 ds netSessionGetConnected */
u16 netSessionGetConnected(void) {
    return gNetSession->getConnected();
}

/* @implements main:020093FC ds netSessionAreAll
   is every player among these? */
BOOL netSessionAreAll(u16 players) {
    u32 all = gNetSession->getConnected();
    u32 here = gNetSession->getConnected() & players;
    if (here == all)
        return TRUE;
    return FALSE;
}

/* @implements main:02009428 ds netSessionGetFirst
   the lowest slot in use */
s32 netSessionGetFirst(void) {
    u16 players = gNetSession->getConnected();
    s32 slot = 0;
    if (players == 0)
        return slot;
    while (TRUE) {
        if (players & 1)
            return slot;
        players >>= 1;
        slot++;
    }
}

/* @implements main:02009458 ds netSessionAddPlayer */
void netSessionAddPlayer(s32 slot, u16 *name) {
    gNetSession->addPlayer(slot, name);
}

/* @implements main:02009470 ds netSessionRemovePlayer */
void netSessionRemovePlayer(s32 slot) {
    gNetSession->removePlayer(slot);
}

/* @implements main:02009484 ds netSessionCountOthers */
s32 netSessionCountOthers(void) {
    return gNetSession->countOthers();
}

/* @implements main:02009498 ds netSessionSetOwnName */
void netSessionSetOwnName(const u16 *name) {
    textCopy(name, gNetOwnName);
}

/* @implements main:020094A8 ds netSessionGetOwnName */
void netSessionGetOwnName(u16 *out) {
    textCopy(gNetOwnName, out);
}

/* @implements main:020094B8 ds netSessionGetName */
void netSessionGetName(s32 slot, u16 *out) {
    gNetSession->getName(slot, out);
}

/* @implements main:020094D0 ds netSessionIsConnected */
BOOL netSessionIsConnected(s32 slot) {
    return gNetSession->isConnected(slot);
}

/* @implements main:020094E4 ds netSessionSend */
BOOL netSessionSend(u32 to, void *data, u32 size, BOOL reliable) {
    return gNetSession->send(to, data, size, reliable);
}

/* @implements main:02009508 ds netSessionSetSent */
void netSessionSetSent(void *fn) {
    gNetSession->setSent(fn);
}

/* @implements main:0200951C ds netSessionSetReceived */
void netSessionSetReceived(void *fn) {
    gNetSession->setReceived(fn);
}

/* @implements main:02009530 ds netSessionSetLeft */
void netSessionSetLeft(void *fn) {
    gNetSession->setLeft(fn);
}

/* @implements main:02009544 ds netSessionOpen */
void netSessionOpen(NetUser *user) {
    gNetSession->open(user);
}

/* @implements main:02009558 ds netSessionCloseEntry */
void netSessionCloseEntry(void) {
    gNetSession->closeEntry();
}

/* @implements main:0200956C ds netSessionCountRooms */
s32 netSessionCountRooms(void) {
    return gNetSession->countRooms();
}

/* @implements main:02009580 ds netSessionGetRoom */
void *netSessionGetRoom(s32 n) {
    return gNetSession->getRoom(n);
}

/* @implements main:02009594 ds netSessionRoomsDiffer */
BOOL netSessionRoomsDiffer(void *a, void *b) {
    return gNetSession->roomsDiffer(a, b);
}

/* @implements main:020095AC ds netSessionJoin */
void netSessionJoin(void *room) {
    gNetSession->join(room);
}

/* @implements main:020095C0 ds netSessionIsRoomOpen */
BOOL netSessionIsRoomOpen(void *room) {
    return gNetSession->isRoomOpen(room);
}

/* @implements main:020095D4 ds netSessionGetStrength */
s32 netSessionGetStrength(void) {
    if (playersAreMany())
        return gNetSession->getStrength();
    return FALSE;
}

}
