/* runRecord.cpp: a row of bytes, one for every frame, kept as pairs of a value and how often it comes: the buttons of a race that a
   ghost drives again. One button may be named that is mostly held for one frame only: a value with its bit set stands alone and
   means once. */
#include "ds.h"
#include "nitro.h"

extern "C" {

#define NO_SINGLE 0xFF

typedef struct {
    u8 *data;                                   /* 00 */
    s32 size;                                   /* 04 */
    s32 writeAt;                                /* 08 */
    s32 readAt;                                 /* 0C */
    s32 readCount;                              /* 10: how often the pair at readAt has been given */
    u8 single;                                  /* 14: the number of that bit, or NO_SINGLE */
} RunRecord;

/* @implements main:020085EC ds runRecordInit */
RunRecord *runRecordInit(RunRecord *self) {
    self->data = NULL;
    self->size = 0;
    self->readAt = 0;
    self->writeAt = 0;
    self->readCount = 0;
    self->single = NO_SINGLE;
    return self;
}

/* @implements main:02008600 ds runRecordSetRoom */
void runRecordSetRoom(RunRecord *self, u8 *data, s32 size) {
    self->data = data;
    self->size = size;
    self->readAt = 0;
    self->writeAt = 0;
    self->readCount = 0;
}

/* @implements main:02008610 ds runRecordSetSingle */
void runRecordSetSingle(RunRecord *self, u8 bit) {
    self->single = bit;
}

/* @implements main:02008614 ds runRecordStartReading */
void runRecordStartReading(RunRecord *self) {
    self->readAt = 0;
    self->readCount = 0;
}

/* @implements main:0200861C ds runRecordStartWriting */
void runRecordStartWriting(RunRecord *self) {
    self->writeAt = 0;
    MI_CpuFill8(self->data, 0, self->size);
}

/* @implements main:0200862C ds runRecordWrite
   FALSE when there is no more room */
BOOL runRecordWrite(RunRecord *self, u8 value) {
    s32 countAt;
    s32 step;
    u8 *data;
    u8 single;
    s32 at = self->writeAt;
    if (self->size - at >= 4) {
        data = self->data;
        countAt = at + 1;
        if (value != data[at] || data[countAt] == 0xFF) {
            if (at < self->size - 1) {
                single = self->single;
                if (single != NO_SINGLE && data[countAt] == 1) {
                    data[at] |= 1 << single;
                    step = 1;
                } else {
                    if (single != NO_SINGLE)
                        data[at] &= ~(1 << single);
                    step = 2;
                }
                self->writeAt += step;
                self->data[countAt + step] = 1;
                self->data[at + step] = value;
            }
        } else {
            data[countAt]++;
        }
        return TRUE;
    }
    return FALSE;
}

/* @implements main:020086A4 ds runRecordRead */
u8 runRecordRead(RunRecord *self) {
    s32 count;
    BOOL once;
    BOOL hasSingle;
    s32 countAt;
    s32 at = self->readAt;
    count = 0;
    countAt = at + 1;
    once = FALSE;
    hasSingle = FALSE;
    if (self->single != NO_SINGLE) {
        hasSingle = TRUE;
        if (self->data[at] & (1 << self->single)) {
            count = 1;
            once = TRUE;
        }
    }
    if (count == 0)
        count = self->data[countAt];
    if (self->readCount < count) {
        self->readCount++;
        return self->data[at];
    }
    s32 step = once ? 1 : 2;
    self->readCount = 1;
    if (self->readAt < self->size - 1)
        self->readAt += step;
    u8 value = self->data[at + step];
    if (hasSingle)
        value &= ~(1 << self->single);
    return value;
}

}
