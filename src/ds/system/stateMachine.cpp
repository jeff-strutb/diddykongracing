/* stateMachine.cpp: an object that is always in one state: a function that runs each frame. The state for the next frame is
   set beside it, so that a new state can tell its first frame. */
#include "ds.h"

extern "C" {
#include "nitro.h"

typedef struct StateMachine StateMachine;
typedef void (StateMachine::*State)();          /* two words: the function, and what leads to its part of the object */

struct StateMachine {
    virtual void begin();                       /* +00 */
    State now, next;                            /* 04, 0C */
    u8 entered;                                 /* 14: the first frame of a state */
    u8 running;                                 /* 15 */
    u8 pad16[2];
    s32 started;                                /* 18: 0 when made; the meter of the gate sets it to 1 */
    s32 owner;                                  /* 1C: -1 none */
};

extern u8 vtStateMachine[];

/* @implements main:0203CBFC ds stateMachineStop */
void stateMachineStop(StateMachine *self) {
    self->running = FALSE;
}

/* @implements main:0203DA84 ds stateMachineInit */
StateMachine *stateMachineInit(StateMachine *self) {
    *(void **) self = vtStateMachine;
    self->owner = -1;
    self->now = 0;
    self->next = 0;
    self->entered = TRUE;
    self->running = FALSE;
    self->started = 0;
    return self;
}

/* @implements main:0203DAB4 ds stateMachineBegin */
void stateMachineBegin(StateMachine *self, s32 owner) {
    self->owner = owner;
    self->begin();
}

/* @implements main:0203DAC0 ds stateMachineUpdate */
void stateMachineUpdate(StateMachine *self) {
    if (self->running) {
        if (self->now != self->next) {
            self->now = self->next;
            self->entered = TRUE;
        } else {
            self->entered = FALSE;
        }
        (self->*self->now)();
    }
}

}
