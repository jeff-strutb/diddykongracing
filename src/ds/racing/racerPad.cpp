/* racerPad.cpp: the pad a racer listens to. It can write down the buttons of every frame, a byte each, and play them
   again: that is how a ghost drives. */
#include "racerbase.h"

extern "C" {

ButtonTape *runRecordInit(ButtonTape *self);
void *objectNew(u32 size);
void runRecordSetRoom(ButtonTape *self, u8 *data, s32 size);
void runRecordSetSingle(ButtonTape *self, s32 a);
void runRecordStartWriting(ButtonTape *self);
void runRecordStartReading(ButtonTape *self);
BOOL runRecordWrite(ButtonTape *self, u8 buttons);
u8 runRecordRead(ButtonTape *self);
void padReadUser(u8 *pads, RacerPad *pad);
BOOL drawIsMirrored(void);

u32 padSwapSides(RacerPad *self, u32 keys);
u32 padSwapHeights(RacerPad *self, u32 keys);
u8 padPack(RacerPad *self, u32 keys, const s16 *map);
u32 padUnpack(RacerPad *self, u32 packed, const s16 *map);

/* @implements main:0203AC14 ds padInit */
RacerPad *padInit(RacerPad *self) {
    self->next = NULL;
    self->prev = NULL;
    self->pressed = 0;
    self->held = 0;
    self->mask = 0x2FFF;
    self->tape = NULL;
    self->recording = FALSE;
    self->playing = FALSE;
    return self;
}

/* @implements main:0203AC3C ds padDestroy */
RacerPad *padDestroy(RacerPad *self) {
    if (self->tape) {
        objectFree(self->tape);
        self->tape = NULL;
    }
    return self;
}

/* @implements main:0203AC54 ds padUpdate
   the buttons of this frame: from the tape, or from the hands and onto the tape */
void padUpdate(RacerPad *self, u8 *pads, s16 *map) {
    if (self->running && self->playing) {
        u16 keys = padUnpack(self, runRecordRead(self->tape), map);
        self->pressed = (self->held ^ keys) & keys;
        self->held = keys;
        return;
    }
    padReadUser(pads, self);
    if (drawIsMirrored()) {
        self->pressed = padSwapSides(self, self->pressed);
        self->held = padSwapSides(self, self->held);
    }
    if (self->upsideDown)
        self->held = padSwapHeights(self, self->held);
    if (self->running)
        self->full = !runRecordWrite(self->tape, padPack(self, self->held, map));
}

/* @implements main:0203ACF0 ds padStartTape
   record or play; it runs from padRunTape on */
void padStartTape(RacerPad *self, u8 record, u8 *data, s32 size) {
    if (!self->tape) {
        ButtonTape *tape = (ButtonTape *) objectNew(0x18);
        if (tape)
            tape = runRecordInit(tape);
        self->tape = tape;
    }
    runRecordSetRoom(self->tape, data, size);
    runRecordSetSingle(self->tape, 7);
    if (record)
        runRecordStartWriting(self->tape);
    else
        runRecordStartReading(self->tape);
    self->recording = record;
    self->playing = !self->recording;
}

/* @implements main:0203AD5C ds padRunTape */
void padRunTape(RacerPad *self) {
    self->running = TRUE;
    self->held = 0;
}

/* @implements main:0203AD6C ds padSwapSides
   left for right on a mirrored track */
u32 padSwapSides(RacerPad *self, u32 keys) {
    u32 was = keys;
    keys &= ~0x30;
    if (was & 0x20)
        keys |= 0x10;
    if (was & 0x10)
        keys |= 0x20;
    return keys;
}

/* @implements main:0203AD8C ds padSwapHeights */
u32 padSwapHeights(RacerPad *self, u32 keys) {
    u32 was = keys;
    keys &= ~0xC0;
    if (was & 0x40)
        keys |= 0x80;
    if (was & 0x80)
        keys |= 0x40;
    return keys;
}

/* @implements main:0203ADAC ds padPack
   the keys of a frame as one byte: up, down, left, right and the three of the map */
u8 padPack(RacerPad *self, u32 keys, const s16 *map) {
    u32 packed = 0;
    if (keys & 0x40)
        packed |= 1;
    if (keys & 0x80)
        packed |= 2;
    if (keys & 0x20)
        packed |= 4;
    if (keys & 0x10)
        packed |= 8;
    if (keys & map[0])
        packed |= 0x10;
    if (keys & map[1])
        packed |= 0x20;
    if (keys & map[2])
        packed |= 0x40;
    return packed;
}

/* @implements main:0203AE00 ds padUnpack */
u32 padUnpack(RacerPad *self, u32 packed, const s16 *map) {
    u32 keys = 0;
    if (packed & 1)
        keys |= 0x40;
    if (packed & 2)
        keys |= 0x80;
    if (packed & 4)
        keys |= 0x20;
    if (packed & 8)
        keys |= 0x10;
    if (packed & 0x10)
        keys |= map[0];
    if (packed & 0x20)
        keys |= map[1];
    if (packed & 0x40)
        keys |= map[2];
    return keys;
}

}
