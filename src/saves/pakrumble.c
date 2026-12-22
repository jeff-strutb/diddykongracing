/* pakrumble.c: the rumble pak's motor: on, off, and finding one in a controller. The two serial
 * blocks that switch it are made once a controller when the pak is found.
 */
#include "ultra.h"

#define CMD_WRITE_PAK 3
#define CMD_END 0xFE
#define PAK_BLOCK 32
#define BLOCK_DETECT (0x8000 / PAK_BLOCK)   /* a rumble pak answers here with what was written */
#define BLOCK_MOTOR (0xC000 / PAK_BLOCK)
#define RUMBLE_ID 0x80
#define MOTOR_CRC 0xEB                      /* of 32 bytes of 1 */
#define ERR_NEW_PAK 2
#define ERR_CONTROLLER 4
#define ERR_DEVICE 11

typedef struct {
    s32 status;                 /* 0x00 */
    OSMesgQueue *queue;         /* 0x04 */
    s32 channel;                /* 0x08 */
    u8 padC[0x59];
    u8 activeBank;              /* 0x65 */
    u8 pad66[2];
} PakFile;

/* a write to the pak as the serial interface carries it */
typedef struct {
    u8 dummy;                   /* 0x00 */
    u8 txsize;                  /* 0x01 */
    u8 rxsize;                  /* 0x02 */
    u8 cmd;                     /* 0x03 */
    u16 address;                /* 0x04 */
    u8 data[PAK_BLOCK];         /* 0x06 */
    u8 datacrc;                 /* 0x26 */
} PakWrite;

extern u8 __osContLastCmd;                   /* the last command the serial interface was given */
extern OSPifRam __osPfsPifRam;
extern OSPifRam gRumbleOffBlocks[MAXCONTROLLERS];
extern OSPifRam gRumbleOnBlocks[MAXCONTROLLERS];
extern u8 gRumbleOffData[PAK_BLOCK];
extern u8 gRumbleOnData[PAK_BLOCK];

u8 __osContAddressCrc(u16 address);
s32 __osContRamWrite(OSMesgQueue *queue, int channel, u16 address, u8 *buffer, int force);
s32 __osContRamRead(OSMesgQueue *queue, int channel, u16 address, u8 *buffer);

/* @implements 0x80071D30 us rumbleOff
   WHAT IT DOES: stops the motor
   HOW: writes the ready made block and looks at the checksum that comes back
   WAITS: for the serial interface
   entry: the pak; exit: 0 or an error */
s32 rumbleOff(PakFile *pak) {
    s32 i;
    s32 ret;
    u8 *ptr;
    PakWrite answer;

    __osSiGetAccess();
    __osContLastCmd = CMD_WRITE_PAK;
    __osSiRawStartDma(OS_WRITE, &gRumbleOffBlocks[pak->channel]);
    osRecvMesg(pak->queue, NULL, OS_MESG_BLOCK);
    ret = __osSiRawStartDma(OS_READ, &__osPfsPifRam);
    osRecvMesg(pak->queue, NULL, OS_MESG_BLOCK);
    ptr = (u8 *) &__osPfsPifRam;
    if (pak->channel != 0) {
        for (i = 0; i < pak->channel; i++) {
            ptr++;
        }
    }
    answer = *(PakWrite *) ptr;
    ret = CHNL_ERR(answer);
    if (ret == 0 && answer.datacrc != 0) {
        ret = ERR_CONTROLLER;
    }
    __osSiRelAccess();
    return ret;
}

/* @implements 0x80071E58 us rumbleOn
   WHAT IT DOES: starts the motor
   HOW: writes the ready made block and looks at the checksum that comes back
   WAITS: for the serial interface
   entry: the pak; exit: 0 or an error */
s32 rumbleOn(PakFile *pak) {
    s32 i;
    s32 ret;
    u8 *ptr;
    PakWrite answer;

    __osSiGetAccess();
    __osContLastCmd = CMD_WRITE_PAK;
    __osSiRawStartDma(OS_WRITE, &gRumbleOnBlocks[pak->channel]);
    osRecvMesg(pak->queue, NULL, OS_MESG_BLOCK);
    ret = __osSiRawStartDma(OS_READ, &__osPfsPifRam);
    osRecvMesg(pak->queue, NULL, OS_MESG_BLOCK);
    ptr = (u8 *) &__osPfsPifRam;
    if (pak->channel != 0) {
        for (i = 0; i < pak->channel; i++) {
            ptr++;
        }
    }
    answer = *(PakWrite *) ptr;
    ret = CHNL_ERR(answer);
    if (ret == 0 && answer.datacrc != MOTOR_CRC) {
        ret = ERR_CONTROLLER;
    }
    __osSiRelAccess();
    return ret;
}

/* @implements 0x80071F80 us rumbleMakeBlock
   WHAT IT DOES: makes the serial block that writes 32 bytes to one controller's pak
   HOW: a 0 for each controller before it, then the command, then the end mark
   WAITS: no
   entry: controller, pak block, the 32 bytes; exit: the block */
void rumbleMakeBlock(s32 channel, u16 address, u8 *data, OSPifRam *block) {
    u8 *ptr = (u8 *) block;
    PakWrite request;
    s32 i;

    for (i = 0; i < ARRLEN(block->ramarray); i++) {
        block->ramarray[i] = 0;
    }
    block->pifstatus = CONT_CMD_EXE;
    request.dummy = 0xFF;
    request.txsize = 35;
    request.rxsize = 1;
    request.cmd = CMD_WRITE_PAK;
    request.address = __osContAddressCrc(address) | (address << 5);
    request.datacrc = 0xFF;
    for (i = 0; i < PAK_BLOCK; i++) {
        request.data[i] = *data++;
    }
    if (channel != 0) {
        for (i = 0; i < channel; i++) {
            *ptr++ = 0;
        }
    }
    *(PakWrite *) ptr = request;
    ptr += sizeof(PakWrite);
    ptr[0] = CMD_END;
}

/* @implements 0x800720DC us rumbleFind
   WHAT IT DOES: looks for a rumble pak and makes the blocks that switch its motor
   HOW: writes 0x80 where such a pak answers with it, twice when the pak has just been changed
   WAITS: for the serial interface
   entry: queue, the pak's structure to fill, controller; exit: 0, 11 for another pak, or an error */
s32 rumbleFind(OSMesgQueue *queue, PakFile *pak, s32 channel) {
    s32 i;
    s32 ret;
    u8 data[PAK_BLOCK];

    pak->queue = queue;
    pak->channel = channel;
    pak->status = 0;
    pak->activeBank = RUMBLE_ID;
    for (i = 0; i < PAK_BLOCK; i++) {
        data[i] = RUMBLE_ID;
    }
    ret = __osContRamWrite(queue, channel, BLOCK_DETECT, data, FALSE);
    if (ret == ERR_NEW_PAK) {
        ret = __osContRamWrite(queue, channel, BLOCK_DETECT, data, FALSE);
    }
    if (ret != 0) {
        return ret;
    }
    ret = __osContRamRead(queue, channel, BLOCK_DETECT, data);
    if (ret != 0) {
        return ret;
    }
    if (data[PAK_BLOCK - 1] != RUMBLE_ID) {
        return ERR_DEVICE;
    }
    for (i = 0; i < PAK_BLOCK; i++) {
        gRumbleOnData[i] = 1;
        gRumbleOffData[i] = 0;
    }
    rumbleMakeBlock(channel, BLOCK_MOTOR, gRumbleOnData, &gRumbleOnBlocks[channel]);
    rumbleMakeBlock(channel, BLOCK_MOTOR, gRumbleOffData, &gRumbleOffBlocks[channel]);
    return 0;
}
