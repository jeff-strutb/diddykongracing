/* tuning.cpp: the tuning of a vehicle as it is before anything is changed. */
#include "ds.h"

extern "C" {
#include "nitro.h"
#include "game.h"

void tuningClear(Tuning *self);

/* @implements main:02041284 ds tuningInit */
Tuning *tuningInit(Tuning *self) {
    tuningClear(self);
    return self;
}

/* @implements main:02041290 ds tuningClear */
void tuningClear(Tuning *self) {
    self->factor.x = 0x1000;
    self->factor.y = 0x1000;
    self->factor.z = 0x1000;
    self->body = 0;
    self->colourSet = 0;
    self->engine = 0;
}

}
