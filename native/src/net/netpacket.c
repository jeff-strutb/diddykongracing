/* netpacket.c: writes and reads packets. What comes from the network may be anything: reading past the
 * end gives 0 and marks the packet as bad. */
#include "netpacket.h"

#define MAGIC 0x4E524B44                /* DKRN */

void packetStart(NetPacket *packet, s32 kind) {
    packet->size = 0;
    packetPut32(packet, MAGIC);
    packetPut8(packet, NET_VERSION);
    packetPut8(packet, kind);
}

void packetPut8(NetPacket *packet, u32 value) {
    if (packet->size < NET_PACKET) {
        packet->bytes[packet->size++] = value;
    }
}

void packetPut16(NetPacket *packet, u32 value) {
    packetPut8(packet, value);
    packetPut8(packet, value >> 8);
}

void packetPut32(NetPacket *packet, u32 value) {
    packetPut16(packet, value);
    packetPut16(packet, value >> 16);
}

void packetSend(const NetPacket *packet, NetAddress to) {
    MachineNetSend(to, packet->bytes, packet->size);
}

u32 packetGet8(NetPacket *packet) {
    if (packet->at >= packet->size) {
        packet->bad = TRUE;
        return 0;
    }
    return packet->bytes[packet->at++];
}

u32 packetGet16(NetPacket *packet) {
    u32 low;

    low = packetGet8(packet);
    return low | packetGet8(packet) << 8;
}

u32 packetGet32(NetPacket *packet) {
    u32 low;

    low = packetGet16(packet);
    return low | packetGet16(packet) << 16;
}

/* the next packet of this game's that has come; exit: its kind, -1 when there is none. version: its own,
   for an older or newer program is told so */
s32 packetReceive(NetPacket *packet, NetAddress *from, s32 *version) {
    s32 kind;

    for (;;) {
        packet->size = MachineNetReceive(from, packet->bytes);
        if (packet->size <= 0) {
            return -1;
        }
        packet->at = 0;
        packet->bad = FALSE;
        if (packetGet32(packet) != MAGIC) {
            continue;
        }
        *version = packetGet8(packet);
        kind = packetGet8(packet);
        if (!packet->bad) {
            return kind;
        }
    }
}
