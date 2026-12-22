/* entry.s: the program's first instructions. entry.c has the same in C.
 * @cflags -O2 -mips3 -32
 */
.set noreorder
.set noat

.text

/* @implements 0x80000400 us programStart
   WHAT IT DOES: clears .bss and starts the game
   HOW: 8 bytes at a time; then sets the stack pointer to the first stack and jumps, so nothing returns here
   WAITS: no
   entry: nothing; exit: never */
.globl programStart
.ent programStart
programStart:
    lui     $8,%hi(gBssStart)
    lui     $9,0x4
    addiu   $8,$8,%lo(gBssStart)
    ori     $9,$9,0x1490
.Lclear:
    addi    $9,$9,-8
    sw      $0,0($8)
    sw      $0,4($8)
    bne     $9,$0,.Lclear
    addi    $8,$8,8
    lui     $10,%hi(bootMain)
    lui     $29,%hi(gCameras)
    addiu   $10,$10,%lo(bootMain)
    jr      $10
    addiu   $29,$29,%lo(gCameras)
.end programStart

