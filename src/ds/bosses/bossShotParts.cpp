/* bossShotParts.cpp: what a boss throws is an object with a third table at 0xA4, that of the things a racer can take.
   Calls through it come here, and go on with the whole object. The functions themselves stand with the shot. */
#include "ds.h"
#include "nitro.h"

extern "C" {

void bossMineTakeHit(void);

/* @implements ov3:020EA800 ds bossShotPartHit */
asm void bossShotPartHit(void)
{
    push {r2}
    ldr r2, =0xFFFFFF5C
    add r0, r2, r0
    pop {r2}
    mov r12, r2
    ldr r2, =bossMineTakeHit
    push {r2}
    mov r2, r12
    pop {pc}
}

void bossMineDraw(void);

/* @implements ov3:020EA81C ds bossShotPartDraw */
asm void bossShotPartDraw(void)
{
    push {r2}
    ldr r2, =0xFFFFFF5C
    add r0, r2, r0
    pop {r2}
    mov r12, r2
    ldr r2, =bossMineDraw
    push {r2}
    mov r2, r12
    pop {pc}
}

void bossMineUpdate(void);

/* @implements ov3:020EA838 ds bossShotPartUpdate */
asm void bossShotPartUpdate(void)
{
    push {r2}
    ldr r2, =0xFFFFFF5C
    add r0, r2, r0
    pop {r2}
    mov r12, r2
    ldr r2, =bossMineUpdate
    push {r2}
    mov r2, r12
    pop {pc}
}

void bossMineStart(void);

/* @implements ov3:020EA854 ds bossShotPartStart */
asm void bossShotPartStart(void)
{
    push {r2}
    ldr r2, =0xFFFFFF5C
    add r0, r2, r0
    pop {r2}
    mov r12, r2
    ldr r2, =bossMineStart
    push {r2}
    mov r2, r12
    pop {pc}
}

void bossMineTouch(void);

/* @implements ov3:020EA870 ds bossShotPartTake */
asm void bossShotPartTake(void)
{
    push {r2}
    ldr r2, =0xFFFFFF5C
    add r0, r2, r0
    pop {r2}
    mov r12, r2
    ldr r2, =bossMineTouch
    push {r2}
    mov r2, r12
    pop {pc}
}

}
