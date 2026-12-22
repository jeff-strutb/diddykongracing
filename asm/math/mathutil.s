/* mathutil.s: the guard of the interrupts, matrices, random numbers, angles, sines and arctangents.
 * mathutil.c has the same in C. Angles: 0x10000 is a full turn.
 * @cflags -O2 -mips3 -32
 */
.set noreorder
.set noat

.text

/* @implements 0x8006F510 us interruptsOff
   WHAT IT DOES: turns the interrupts off
   HOW: clears bit 0 of the status register, if gInterruptsGuarded says so
   WAITS: no
   entry: nothing; exit: v0 bit 0 as it was, for interruptsRestore; when not guarded, v0 is not touched */
.globl interruptsOff
.ent interruptsOff
interruptsOff:
    lui     $8,%hi(gInterruptsGuarded)
    lb      $8,%lo(gInterruptsGuarded)($8)
    beq     $8,$0,.LoffDone
    mfc0    $8,$12
    addiu   $1,$0,-2
    and     $9,$8,$1
    mtc0    $9,$12
    andi    $2,$8,0x1
    nop
.LoffDone:
    jr      $31
    nop
.end interruptsOff

/* @implements 0x8006F53C us interruptsRestore
   WHAT IT DOES: turns the interrupts on again if they were on
   HOW: ors the mask into the status register, if gInterruptsGuarded says so
   WAITS: no
   entry: a0 what interruptsOff gave; exit: nothing */
.globl interruptsRestore
.ent interruptsRestore
interruptsRestore:
    lui     $8,%hi(gInterruptsGuarded)
    lb      $8,%lo(gInterruptsGuarded)($8)
    beq     $8,$0,.LrestoreDone
    mfc0    $8,$12
    or      $8,$8,$4
    mtc0    $8,$12
    nop
    nop
.LrestoreDone:
    jr      $31
    nop
.end interruptsRestore

/* @implements 0x8006F564 us interruptsSetGuard
   WHAT IT DOES: says whether interruptsOff and interruptsRestore do anything
   HOW: stores a byte
   WAITS: no
   entry: a0 1 or 0; exit: gInterruptsGuarded */
.globl interruptsSetGuard
.ent interruptsSetGuard
interruptsSetGuard:
    lui     $1,%hi(gInterruptsGuarded)
    jr      $31
    sb      $4,%lo(gInterruptsGuarded)($1)
.end interruptsSetGuard

/* @implements 0x8006F570 us interruptsGetGuard
   WHAT IT DOES: whether interruptsOff and interruptsRestore do anything (unreached)
   HOW: loads the byte, unsigned
   WAITS: no
   entry: nothing; exit: v0 gInterruptsGuarded */
.globl interruptsGetGuard
.ent interruptsGetGuard
interruptsGetGuard:
    lui     $2,%hi(gInterruptsGuarded)
    jr      $31
    lbu     $2,%lo(gInterruptsGuarded)($2)
.end interruptsGetGuard

/* @implements 0x8006F57C us mtxFixedToHalves
   WHAT IT DOES: cuts a 16.16 matrix into halves, in the order a vector unit loads them (unreached)
   HOW: from rows 0 and 1, and from the same places in rows 2 and 3, takes one number each: first
   the two high halves, then the two low ones
   WAITS: no
   entry: a0 the matrix, a1 where to; exit: 32 halves */
.globl mtxFixedToHalves
.ent mtxFixedToHalves
mtxFixedToHalves:
    ori     $8,$0,0x4
    lui     $15,0xffff
.LhalvesPair:
    lw      $9,0($4)
    lw      $10,32($4)
    lw      $11,4($4)
    lw      $12,36($4)
    sh      $9,4($5)
    sh      $10,6($5)
    sh      $11,12($5)
    sh      $12,14($5)
    srl     $9,$9,16
    srl     $10,$10,16
    srl     $11,$11,16
    srl     $12,$12,16
    addiu   $4,$4,8
    sh      $9,0($5)
    sh      $10,2($5)
    sh      $11,8($5)
    sh      $12,10($5)
    addi    $5,$5,16
    addiu   $8,$8,-1
    bnel    $8,$0,.LhalvesPair
    nop
    jr      $31
    nop
.end mtxFixedToHalves

/* @implements 0x8006F5E0 us mtxToFixed
   WHAT IT DOES: makes a matrix of floats one of 16.16 numbers
   HOW: times 65536, the fraction dropped
   WAITS: no
   entry: a0 the matrix, a1 where to; exit: 16 words */
.globl mtxToFixed
.ent mtxToFixed
mtxToFixed:
    lui     $1,0x4780
    mtc1    $1,$f12
    ori     $8,$0,0x4
.LtoFixedRow:
    lwc1    $f4,0($4)
    lwc1    $f6,4($4)
    lwc1    $f8,8($4)
    mul.s   $f4,$f4,$f12
    lwc1    $f10,12($4)
    addiu   $4,$4,16
    mul.s   $f6,$f6,$f12
    addiu   $8,$8,-1
    addiu   $5,$5,16
    mul.s   $f8,$f8,$f12
    nop
    mul.s   $f10,$f10,$f12
    trunc.w.s $f4,$f4
    trunc.w.s $f6,$f6
    swc1    $f4,-16($5)
    trunc.w.s $f8,$f8
    swc1    $f6,-12($5)
    trunc.w.s $f10,$f10
    swc1    $f8,-8($5)
    swc1    $f10,-4($5)
    bnel    $8,$0,.LtoFixedRow
    nop
    jr      $31
    nop
.end mtxToFixed

/* @implements 0x8006F64C us guMtxXFMF
   WHAT IT DOES: moves a point by a matrix
   HOW: each result is stored before the next is worked out
   WAITS: no
   entry: a0 the matrix, a1 to a3 x, y, z as floats' bits, 16(sp) to 24(sp) where to put each; exit: the three
   results */
.globl guMtxXFMF
.ent guMtxXFMF
guMtxXFMF:
    mtc1    $5,$f12
    lwc1    $f4,0($4)
    mtc1    $6,$f14
    lwc1    $f8,16($4)
    mul.s   $f6,$f4,$f12
    mtc1    $7,$f16
    lwc1    $f4,32($4)
    mul.s   $f10,$f8,$f14
    lw      $14,16($29)
    mul.s   $f8,$f4,$f16
    add.s   $f18,$f6,$f10
    lwc1    $f10,48($4)
    add.s   $f6,$f18,$f8
    add.s   $f4,$f10,$f6
    swc1    $f4,0($14)
    lwc1    $f18,4($4)
    lwc1    $f10,20($4)
    lw      $15,20($29)
    mul.s   $f8,$f18,$f12
    lwc1    $f18,36($4)
    mul.s   $f6,$f10,$f14
    add.s   $f4,$f8,$f6
    mul.s   $f10,$f18,$f16
    lwc1    $f6,52($4)
    add.s   $f8,$f4,$f10
    add.s   $f18,$f6,$f8
    swc1    $f18,0($15)
    lwc1    $f4,8($4)
    lwc1    $f6,24($4)
    lw      $24,24($29)
    mul.s   $f10,$f4,$f12
    lwc1    $f4,40($4)
    mul.s   $f8,$f6,$f14
    add.s   $f18,$f10,$f8
    mul.s   $f6,$f4,$f16
    lwc1    $f8,56($4)
    add.s   $f10,$f18,$f6
    add.s   $f4,$f8,$f10
    jr      $31
    swc1    $f4,0($24)
.end guMtxXFMF

/* @implements 0x8006F6EC us mtxRotateVec
   WHAT IT DOES: turns a vector by a matrix, without the matrix's movement
   HOW: reads the vector first, so both may be the same
   WAITS: no
   entry: a0 the matrix, a1 the vector, a2 where to; exit: the turned vector. a3 is not touched */
.globl mtxRotateVec
.ent mtxRotateVec
mtxRotateVec:
    lwc1    $f4,0($5)
    lwc1    $f10,0($4)
    lwc1    $f6,4($5)
    lwc1    $f12,16($4)
    mul.s   $f10,$f4,$f10
    lwc1    $f8,8($5)
    lwc1    $f14,32($4)
    mul.s   $f12,$f6,$f12
    add.s   $f12,$f10,$f12
    mul.s   $f14,$f8,$f14
    lwc1    $f10,4($4)
    mul.s   $f10,$f4,$f10
    add.s   $f16,$f12,$f14
    lwc1    $f12,20($4)
    lwc1    $f14,36($4)
    mul.s   $f12,$f6,$f12
    swc1    $f16,0($6)
    mul.s   $f14,$f8,$f14
    add.s   $f12,$f10,$f12
    lwc1    $f10,8($4)
    add.s   $f16,$f12,$f14
    mul.s   $f10,$f4,$f10
    lwc1    $f12,24($4)
    lwc1    $f14,40($4)
    swc1    $f16,4($6)
    mul.s   $f12,$f6,$f12
    add.s   $f12,$f10,$f12
    mul.s   $f14,$f8,$f14
    add.s   $f14,$f12,$f14
    jr      $31
    swc1    $f14,8($6)
.end mtxRotateVec

/* @implements 0x8006F768 us mtxMultiply
   WHAT IT DOES: multiplies two matrices: first a, then b
   HOW: row by row; the middle two products are added, then the outer two, then both sums
   WAITS: no
   entry: a0 a, a1 b, a2 where to, which may be a; exit: the product */
.globl mtxMultiply
.ent mtxMultiply
mtxMultiply:
    addiu   $29,$29,-8
    sdc1    $f2,0($29)
    ori     $8,$0,0x4
.LmultiplyRow:
    lwc1    $f2,0($4)
    lwc1    $f10,0($5)
    lwc1    $f4,4($4)
    lwc1    $f12,16($5)
    mul.s   $f10,$f2,$f10
    lwc1    $f6,8($4)
    lwc1    $f14,32($5)
    mul.s   $f12,$f4,$f12
    lwc1    $f8,12($4)
    lwc1    $f16,48($5)
    mul.s   $f14,$f6,$f14
    addiu   $4,$4,16
    addiu   $6,$6,16
    mul.s   $f16,$f8,$f16
    addiu   $8,$8,-1
    add.s   $f14,$f12,$f14
    lwc1    $f12,20($5)
    add.s   $f16,$f10,$f16
    lwc1    $f10,4($5)
    mul.s   $f10,$f2,$f10
    add.s   $f18,$f14,$f16
    lwc1    $f14,36($5)
    mul.s   $f12,$f4,$f12
    lwc1    $f16,52($5)
    swc1    $f18,-16($6)
    mul.s   $f14,$f6,$f14
    nop
    mul.s   $f16,$f8,$f16
    add.s   $f14,$f12,$f14
    lwc1    $f12,24($5)
    add.s   $f16,$f10,$f16
    lwc1    $f10,8($5)
    mul.s   $f10,$f2,$f10
    add.s   $f18,$f14,$f16
    lwc1    $f14,40($5)
    mul.s   $f12,$f4,$f12
    lwc1    $f16,56($5)
    swc1    $f18,-12($6)
    mul.s   $f14,$f6,$f14
    nop
    mul.s   $f16,$f8,$f16
    add.s   $f14,$f12,$f14
    lwc1    $f12,28($5)
    add.s   $f16,$f10,$f16
    lwc1    $f10,12($5)
    mul.s   $f10,$f2,$f10
    add.s   $f18,$f14,$f16
    lwc1    $f14,44($5)
    mul.s   $f12,$f4,$f12
    lwc1    $f16,60($5)
    swc1    $f18,-8($6)
    mul.s   $f14,$f6,$f14
    nop
    mul.s   $f16,$f8,$f16
    add.s   $f14,$f12,$f14
    add.s   $f16,$f10,$f16
    add.s   $f18,$f14,$f16
    swc1    $f18,-4($6)
    bnel    $8,$0,.LmultiplyRow
    nop
    ldc1    $f2,0($29)
    jr      $31
    addiu   $29,$29,8
.end mtxMultiply

/* @implements 0x8006F870 us mtxToRsp
   WHAT IT DOES: makes a matrix of floats one the graphics microcode takes
   HOW: 16.16 numbers, rounded to the nearest; all high halves first, then all low halves
   WAITS: no
   entry: a0 the matrix, a1 where to; exit: 64 bytes */
.globl mtxToRsp
.ent mtxToRsp
mtxToRsp:
    lui     $1,0x4780
    mtc1    $1,$f12
    ori     $8,$0,0x4
.LtoRspRow:
    lwc1    $f4,0($4)
    lwc1    $f6,4($4)
    lwc1    $f8,8($4)
    mul.s   $f4,$f4,$f12
    lwc1    $f10,12($4)
    addiu   $4,$4,16
    mul.s   $f6,$f6,$f12
    addiu   $5,$5,8
    addiu   $8,$8,-1
    mul.s   $f8,$f8,$f12
    nop
    mul.s   $f10,$f10,$f12
    cvt.w.s $f4,$f4
    cvt.w.s $f6,$f6
    mfc1    $9,$f4
    cvt.w.s $f8,$f8
    mfc1    $10,$f6
    sh      $9,24($5)
    cvt.w.s $f10,$f10
    mfc1    $11,$f8
    sh      $10,26($5)
    srl     $9,$9,16
    mfc1    $12,$f10
    sh      $11,28($5)
    srl     $10,$10,16
    sh      $12,30($5)
    srl     $11,$11,16
    srl     $12,$12,16
    sh      $9,-8($5)
    sh      $10,-6($5)
    sh      $11,-4($5)
    sh      $12,-2($5)
    bnel    $8,$0,.LtoRspRow
    nop
    jr      $31
    nop
.end mtxToRsp

/* @implements 0x8006F90C us randomSetSeed
   WHAT IT DOES: sets the start of the random numbers
   HOW: stores it
   WAITS: no
   entry: a0 the seed; exit: gRandomSeed */
.globl randomSetSeed
.ent randomSetSeed
randomSetSeed:
    lui     $1,%hi(gRandomSeed)
    jr      $31
    sw      $4,%lo(gRandomSeed)($1)
.end randomSetSeed

/* @implements 0x8006F918 us randomSaveSeed
   WHAT IT DOES: puts the seed aside, so that numbers can be drawn from a fixed one
   HOW: one place only, a second call writes over the first
   WAITS: no
   entry: nothing; exit: gRandomSeedSaved */
.globl randomSaveSeed
.ent randomSaveSeed
randomSaveSeed:
    lui     $4,%hi(gRandomSeed)
    lw      $4,%lo(gRandomSeed)($4)
    lui     $1,%hi(gRandomSeedSaved)
    jr      $31
    sw      $4,%lo(gRandomSeedSaved)($1)
.end randomSaveSeed

/* @implements 0x8006F92C us randomRestoreSeed
   WHAT IT DOES: takes back the seed put aside
   HOW: copies it
   WAITS: no
   entry: nothing; exit: gRandomSeed */
.globl randomRestoreSeed
.ent randomRestoreSeed
randomRestoreSeed:
    lui     $4,%hi(gRandomSeedSaved)
    lw      $4,%lo(gRandomSeedSaved)($4)
    lui     $1,%hi(gRandomSeed)
    jr      $31
    sw      $4,%lo(gRandomSeed)($1)
.end randomRestoreSeed

/* @implements 0x8006F940 us randomGetSeed
   WHAT IT DOES: the seed as it is now (unreached)
   HOW: loads it
   WAITS: no
   entry: nothing; exit: v0 gRandomSeed */
.globl randomGetSeed
.ent randomGetSeed
randomGetSeed:
    lui     $2,%hi(gRandomSeed)
    jr      $31
    lw      $2,%lo(gRandomSeed)($2)
.end randomGetSeed

/* @implements 0x8006F94C us randomRange
   WHAT IT DOES: a random whole number from low to high, both possible
   HOW: the next seed is s/2 xor s*4096, with its own top 12 bits xored into the lowest ones. Works in 64
   bits and carries the lowest bit of s along in bit 32, but drops it when it stores the seed. Then the rest
   of a division without sign
   WAITS: no
   entry: a0 low, a1 high; exit: v0 the number, gRandomSeed */
.globl randomRange
.ent randomRange
randomRange:
    lui     $8,%hi(gRandomSeed)
    lw      $8,%lo(gRandomSeed)($8)
    lui     $1,%hi(gRandomSeed)
    sub     $5,$5,$4
    dsll32  $9,$8,31
    dsll    $10,$8,31
    dsrl    $9,$9,31
    dsrl32  $10,$10,0
    dsll32  $11,$8,12
    or      $9,$9,$10
    dsrl32  $11,$11,0
    xor     $9,$9,$11
    dsrl    $11,$9,20
    andi    $11,$11,0xfff
    xor     $8,$11,$9
    sw      $8,%lo(gRandomSeed)($1)
    addi    $5,$5,1
    subu    $8,$8,$4
    divu    $0,$8,$5
    mflo    $8
    mfhi    $2
    add     $2,$2,$4
    bne     $5,$0,.LrandomDone
    nop
    break   7
.LrandomDone:
    jr      $31
    nop
.end randomRange

/* @implements 0x8006F9B8 us vecReflect
   WHAT IT DOES: mirrors a direction at a surface, for the texture that looks like a reflection
   HOW: 2 (d n) n - d, with 0x2000 for 1. BUG: x is taken from the third result where z is meant
   WAITS: no
   entry: a0 the direction, the result behind it; a1 the normal, which may be the result's place;
   exit: the second vector of a0 */
.globl vecReflect
.ent vecReflect
vecReflect:
    lh      $8,0($4)
    lh      $11,0($5)
    lh      $9,2($4)
    lh      $12,2($5)
    mult    $8,$11
    lh      $10,4($4)
    lh      $13,4($5)
    mflo    $14
    nop
    nop
    mult    $9,$12
    mflo    $15
    add     $14,$14,$15
    nop
    mult    $10,$13
    mflo    $24
    add     $14,$14,$24
    sra     $14,$14,12
    mult    $14,$11
    mflo    $11
    sra     $11,$11,13
    sub     $11,$11,$8
    mult    $14,$12
    sh      $11,6($4)
    mflo    $12
    sra     $12,$12,13
    sub     $12,$12,$9
    mult    $14,$13
    sh      $12,8($4)
    mflo    $13
    sra     $13,$13,13
    sub     $13,$13,$8
    jr      $31
    sh      $13,10($4)
.end vecReflect

/* @implements 0x8006FA40 us mtxFromRsp
   WHAT IT DOES: puts the halves of a microcode matrix together again (unreached)
   HOW: the high half and the low one 32 bytes on
   WAITS: no
   entry: a0 the matrix, a1 where to; exit: 16 numbers in 16.16 */
.globl mtxFromRsp
.ent mtxFromRsp
mtxFromRsp:
    ori     $10,$0,0x10
    xor     $11,$11,$11
.LfromRspEntry:
    lh      $8,0($4)
    lhu     $9,32($4)
    addi    $4,$4,2
    sll     $8,$8,16
    or      $8,$8,$9
    sw      $8,0($5)
    addi    $5,$5,4
    addiu   $11,$11,1
    bnel    $11,$10,.LfromRspEntry
    nop
    jr      $31
    nop
.end mtxFromRsp

/* @implements 0x8006FA78 us mtxTransformShort
   WHAT IT DOES: moves a point of whole numbers by a 16.16 matrix (unreached)
   HOW: in place, the fraction cut off
   WAITS: no
   entry: a0 the matrix, a1 the point; exit: the point */
.globl mtxTransformShort
.ent mtxTransformShort
mtxTransformShort:
    lh      $8,0($5)
    lw      $11,0($4)
    lh      $9,2($5)
    lh      $10,4($5)
    mult    $8,$11
    lw      $11,16($4)
    mflo    $12
    nop
    nop
    mult    $9,$11
    lw      $11,32($4)
    mflo    $13
    add     $12,$12,$13
    nop
    mult    $10,$11
    lw      $11,48($4)
    mflo    $14
    add     $12,$12,$14
    add     $12,$12,$11
    sra     $12,$12,16
    sh      $12,0($5)
    lw      $11,4($4)
    mult    $8,$11
    lw      $11,20($4)
    mflo    $12
    nop
    nop
    mult    $9,$11
    lw      $11,36($4)
    mflo    $13
    add     $12,$12,$13
    nop
    mult    $10,$11
    lw      $11,52($4)
    mflo    $14
    add     $12,$12,$14
    add     $12,$12,$11
    sra     $12,$12,16
    sh      $12,2($5)
    lw      $11,8($4)
    mult    $8,$11
    lw      $11,24($4)
    mflo    $12
    nop
    nop
    mult    $9,$11
    lw      $11,40($4)
    mflo    $13
    add     $12,$12,$13
    nop
    mult    $10,$11
    lw      $11,56($4)
    mflo    $14
    add     $12,$12,$14
    add     $12,$12,$11
    sra     $12,$12,16
    jr      $31
    sh      $12,4($5)
.end mtxTransformShort

/* @implements 0x8006FB60 us mtxRotateShort
   WHAT IT DOES: turns a vector of whole numbers by a 16.16 matrix
   HOW: in place, without the matrix's movement, the fraction cut off
   WAITS: no
   entry: a0 the matrix, a1 the vector; exit: the vector */
.globl mtxRotateShort
.ent mtxRotateShort
mtxRotateShort:
    lw      $11,0($4)
    lh      $8,0($5)
    lh      $9,2($5)
    lh      $10,4($5)
    mult    $8,$11
    lw      $11,16($4)
    mflo    $12
    nop
    nop
    mult    $9,$11
    lw      $11,32($4)
    mflo    $13
    add     $12,$12,$13
    nop
    mult    $10,$11
    lw      $11,4($4)
    mflo    $14
    add     $12,$12,$14
    sra     $12,$12,16
    mult    $8,$11
    sh      $12,0($5)
    lw      $11,20($4)
    mflo    $12
    nop
    nop
    mult    $9,$11
    lw      $11,36($4)
    mflo    $13
    add     $12,$12,$13
    nop
    mult    $10,$11
    lw      $11,8($4)
    mflo    $14
    add     $12,$12,$14
    sra     $12,$12,16
    mult    $8,$11
    sh      $12,2($5)
    lw      $11,24($4)
    mflo    $12
    nop
    nop
    mult    $9,$11
    lw      $11,40($4)
    mflo    $13
    add     $12,$12,$13
    nop
    mult    $10,$11
    mflo    $14
    add     $12,$12,$14
    sra     $12,$12,16
    jr      $31
    sh      $12,4($5)
.end mtxRotateShort

/* @implements 0x8006FC30 us mtxFromTransform
   WHAT IT DOES: the matrix that puts a thing where its transform says
   HOW: turns by roll, then pitch, then yaw, grows by the scale, moves
   WAITS: no
   entry: a0 where to, a1 the transform; exit: the matrix, and its address in a3, which mtxScaleY takes */
.globl mtxFromTransform
.ent mtxFromTransform
mtxFromTransform:
    addiu   $29,$29,-8
    lui     $1,0x3780
    sd      $31,0($29)
    or      $7,$4,$0
    mtc1    $1,$f18
    jal     mathSin
    lh      $4,0($5)
    mtc1    $2,$f0
    lh      $4,0($5)
    cvt.s.w $f0,$f0
    mul.s   $f0,$f0,$f18
    jal     mathCos
    nop
    mtc1    $2,$f2
    lh      $4,2($5)
    cvt.s.w $f2,$f2
    mul.s   $f2,$f2,$f18
    jal     mathSin
    nop
    mtc1    $2,$f4
    lh      $4,2($5)
    cvt.s.w $f4,$f4
    mul.s   $f4,$f4,$f18
    jal     mathCos
    nop
    mtc1    $2,$f6
    lh      $4,4($5)
    cvt.s.w $f6,$f6
    mul.s   $f6,$f6,$f18
    jal     mathSin
    nop
    mtc1    $2,$f8
    lh      $4,4($5)
    cvt.s.w $f8,$f8
    mul.s   $f8,$f8,$f18
    jal     mathCos
    nop
    mtc1    $2,$f10
    lw      $10,8($5)
    sw      $0,12($7)
    cvt.s.w $f10,$f10
    sw      $0,28($7)
    sw      $0,44($7)
    lui     $1,0x3f80
    mul.s   $f10,$f10,$f18
    nop
    mul.s   $f16,$f4,$f0
    nop
    mul.s   $f16,$f16,$f8
    nop
    mul.s   $f18,$f10,$f2
    add.s   $f16,$f16,$f18
    mtc1    $10,$f18
    nop
    mul.s   $f16,$f16,$f18
    swc1    $f16,0($7)
    mul.s   $f16,$f8,$f6
    nop
    mul.s   $f16,$f16,$f18
    swc1    $f16,4($7)
    mul.s   $f16,$f4,$f2
    nop
    mul.s   $f16,$f16,$f8
    nop
    mul.s   $f18,$f10,$f0
    sub.s   $f16,$f16,$f18
    mtc1    $10,$f18
    nop
    mul.s   $f16,$f16,$f18
    swc1    $f16,8($7)
    mul.s   $f16,$f4,$f0
    nop
    mul.s   $f16,$f16,$f10
    nop
    mul.s   $f18,$f8,$f2
    sub.s   $f16,$f16,$f18
    mtc1    $10,$f18
    nop
    mul.s   $f16,$f16,$f18
    swc1    $f16,16($7)
    mul.s   $f16,$f10,$f6
    nop
    mul.s   $f16,$f16,$f18
    swc1    $f16,20($7)
    mul.s   $f16,$f4,$f2
    nop
    mul.s   $f16,$f16,$f10
    nop
    mul.s   $f18,$f8,$f0
    add.s   $f16,$f16,$f18
    mtc1    $10,$f18
    nop
    mul.s   $f16,$f16,$f18
    swc1    $f16,24($7)
    mul.s   $f16,$f6,$f0
    nop
    mul.s   $f16,$f16,$f18
    swc1    $f16,32($7)
    mul.s   $f16,$f4,$f18
    neg.s   $f16,$f16
    swc1    $f16,36($7)
    mul.s   $f16,$f6,$f2
    nop
    mul.s   $f16,$f16,$f18
    mtc1    $1,$f18
    swc1    $f16,40($7)
    lw      $8,12($5)
    sw      $8,48($7)
    lw      $8,16($5)
    sw      $8,52($7)
    lw      $8,20($5)
    swc1    $f18,60($7)
    sw      $8,56($7)
    ld      $31,0($29)
    addiu   $29,$29,8
    jr      $31
    nop
.end mtxFromTransform

/* @implements 0x8006FE04 us mtxScaleY
   WHAT IT DOES: makes a thing taller or flatter: grows the matrix's second row
   HOW: BUG: the middle number is read through a3, which is no argument of the callers. It still
   holds the matrix there, because mtxFromTransform ran before and left it
   WAITS: no
   entry: a0 the matrix, a1 the factor as a float's bits, a3 as mtxFromTransform left it; exit: the matrix */
.globl mtxScaleY
.ent mtxScaleY
mtxScaleY:
    mtc1    $5,$f18
    lwc1    $f16,16($4)
    mul.s   $f16,$f16,$f18
    swc1    $f16,16($4)
    lwc1    $f16,20($7)
    mul.s   $f16,$f16,$f18
    swc1    $f16,20($4)
    lwc1    $f16,24($4)
    mul.s   $f16,$f16,$f18
    jr      $31
    swc1    $f16,24($4)
.end mtxScaleY

/* @implements 0x8006FE30 us mtxMoveY
   WHAT IT DOES: moves a thing along its own upward direction
   HOW: adds the second row, times the distance, to the fourth
   WAITS: no
   entry: a0 the matrix, a1 how far as a float's bits; exit: the matrix */
.globl mtxMoveY
.ent mtxMoveY
mtxMoveY:
    mtc1    $5,$f16
    lwc1    $f0,16($4)
    lwc1    $f4,20($4)
    lwc1    $f8,24($4)
    mul.s   $f0,$f0,$f16
    lwc1    $f2,48($4)
    lwc1    $f6,52($4)
    mul.s   $f4,$f4,$f16
    lwc1    $f10,56($4)
    mul.s   $f8,$f8,$f16
    add.s   $f0,$f0,$f2
    add.s   $f4,$f4,$f6
    swc1    $f0,48($4)
    add.s   $f8,$f8,$f10
    swc1    $f4,52($4)
    jr      $31
    swc1    $f8,56($4)
.end mtxMoveY

/* @implements 0x8006FE74 us mtxFromInverse
   WHAT IT DOES: the matrix that takes the world to where a thing is, for a camera: its angles and
   place come in negated
   HOW: moves first, then turns by yaw, pitch and roll; no scale
   WAITS: no
   entry: a0 where to, a1 the negated transform; exit: the matrix */
.globl mtxFromInverse
.ent mtxFromInverse
mtxFromInverse:
    addiu   $29,$29,-8
    lui     $1,0x3780
    sd      $31,0($29)
    or      $7,$4,$0
    mtc1    $1,$f18
    jal     mathSin
    lh      $4,0($5)
    mtc1    $2,$f0
    lh      $4,0($5)
    cvt.s.w $f0,$f0
    mul.s   $f0,$f0,$f18
    jal     mathCos
    nop
    mtc1    $2,$f2
    lh      $4,2($5)
    cvt.s.w $f2,$f2
    mul.s   $f2,$f2,$f18
    jal     mathSin
    nop
    mtc1    $2,$f4
    lh      $4,2($5)
    cvt.s.w $f4,$f4
    mul.s   $f4,$f4,$f18
    jal     mathCos
    nop
    mtc1    $2,$f6
    lh      $4,4($5)
    cvt.s.w $f6,$f6
    mul.s   $f6,$f6,$f18
    jal     mathSin
    nop
    mtc1    $2,$f8
    lh      $4,4($5)
    cvt.s.w $f8,$f8
    mul.s   $f8,$f8,$f18
    jal     mathCos
    nop
    mtc1    $2,$f10
    sw      $0,12($7)
    swc1    $f4,24($7)
    cvt.s.w $f10,$f10
    sw      $0,28($7)
    sw      $0,44($7)
    lui     $1,0x3f80
    mul.s   $f10,$f10,$f18
    nop
    mul.s   $f16,$f4,$f8
    nop
    mul.s   $f16,$f16,$f0
    nop
    mul.s   $f18,$f2,$f10
    sub.s   $f16,$f18,$f16
    swc1    $f16,0($7)
    mul.s   $f16,$f4,$f10
    nop
    mul.s   $f16,$f16,$f0
    nop
    mul.s   $f18,$f2,$f8
    add.s   $f16,$f16,$f18
    swc1    $f16,4($7)
    mul.s   $f16,$f0,$f6
    neg.s   $f16,$f16
    swc1    $f16,8($7)
    mul.s   $f16,$f6,$f8
    neg.s   $f16,$f16
    swc1    $f16,16($7)
    mul.s   $f16,$f6,$f10
    swc1    $f16,20($7)
    mul.s   $f16,$f4,$f8
    nop
    mul.s   $f16,$f16,$f2
    nop
    mul.s   $f18,$f0,$f10
    add.s   $f16,$f16,$f18
    swc1    $f16,32($7)
    mul.s   $f16,$f4,$f10
    nop
    mul.s   $f16,$f16,$f2
    nop
    mul.s   $f18,$f0,$f8
    sub.s   $f16,$f18,$f16
    lwc1    $f18,0($7)
    swc1    $f16,36($7)
    mul.s   $f16,$f2,$f6
    swc1    $f16,40($7)
    lwc1    $f0,12($5)
    lwc1    $f2,16($5)
    lwc1    $f16,16($7)
    mul.s   $f18,$f18,$f0
    lwc1    $f4,20($5)
    mul.s   $f16,$f16,$f2
    add.s   $f16,$f16,$f18
    lwc1    $f18,32($7)
    mul.s   $f18,$f18,$f4
    add.s   $f16,$f16,$f18
    lwc1    $f18,4($7)
    swc1    $f16,48($7)
    mul.s   $f18,$f18,$f0
    lwc1    $f16,20($7)
    mul.s   $f16,$f16,$f2
    add.s   $f16,$f16,$f18
    lwc1    $f18,36($7)
    mul.s   $f18,$f18,$f4
    add.s   $f16,$f16,$f18
    lwc1    $f18,8($7)
    swc1    $f16,52($7)
    mul.s   $f18,$f18,$f0
    lwc1    $f16,24($7)
    mul.s   $f16,$f16,$f2
    add.s   $f16,$f16,$f18
    lwc1    $f18,40($7)
    mul.s   $f18,$f18,$f4
    add.s   $f16,$f16,$f18
    swc1    $f16,56($7)
    mtc1    $1,$f16
    nop
    swc1    $f16,60($7)
    ld      $31,0($29)
    addiu   $29,$29,8
    jr      $31
    nop
.end mtxFromInverse

/* @implements 0x80070058 us mtxStartInverse
   WHAT IT DOES: the beginning of a matrix like mtxFromInverse, given up unfinished (unreached)
   HOW: works out all six sines and three products, but stores only the fourth column
   WAITS: no
   entry: a0 where to, a1 the transform; exit: the fourth column of the matrix */
.globl mtxStartInverse
.ent mtxStartInverse
mtxStartInverse:
    addiu   $29,$29,-8
    lui     $1,0x3780
    sd      $31,0($29)
    or      $7,$4,$0
    mtc1    $1,$f18
    jal     mathSin
    lh      $4,0($5)
    mtc1    $2,$f0
    lh      $4,0($5)
    cvt.s.w $f0,$f0
    mul.s   $f0,$f0,$f18
    jal     mathCos
    nop
    mtc1    $2,$f2
    lh      $4,2($5)
    cvt.s.w $f2,$f2
    mul.s   $f2,$f2,$f18
    jal     mathSin
    nop
    mtc1    $2,$f4
    lh      $4,2($5)
    cvt.s.w $f4,$f4
    mul.s   $f4,$f4,$f18
    jal     mathCos
    nop
    mtc1    $2,$f6
    lh      $4,4($5)
    cvt.s.w $f6,$f6
    mul.s   $f6,$f6,$f18
    jal     mathSin
    nop
    mtc1    $2,$f8
    lh      $4,4($5)
    cvt.s.w $f8,$f8
    mul.s   $f8,$f8,$f18
    jal     mathCos
    nop
    mtc1    $2,$f10
    lui     $1,0x3f80
    sw      $0,12($7)
    cvt.s.w $f10,$f10
    sw      $0,28($7)
    sw      $0,44($7)
    mul.s   $f10,$f10,$f18
    mtc1    $1,$f18
    mul.s   $f12,$f0,$f6
    swc1    $f18,60($7)
    ld      $31,0($29)
    addiu   $29,$29,8
    mul.s   $f14,$f2,$f10
    nop
    mul.s   $f16,$f0,$f8
    jr      $31
    nop
.end mtxStartInverse

/* @implements 0x80070130 us mtxFlatTurn
   WHAT IT DOES: the matrix of a flat picture: turned about the line of sight, grown
   HOW: a turn by one angle; the second row's own number has a factor more, for the shape of pixels
   WAITS: no
   entry: a0 where to, a1 the angle, a2 the size and a3 the factor as floats' bits; exit: the matrix */
.globl mtxFlatTurn
.ent mtxFlatTurn
mtxFlatTurn:
    addiu   $29,$29,-8
    or      $25,$7,$0
    lui     $1,0x3780
    sd      $31,0($29)
    or      $7,$4,$0
    mtc1    $1,$f18
    jal     mathSin
    or      $4,$5,$0
    mtc1    $2,$f8
    or      $4,$5,$0
    cvt.s.w $f8,$f8
    mul.s   $f8,$f8,$f18
    jal     mathCos
    nop
    mtc1    $2,$f10
    mtc1    $6,$f16
    lui     $1,0x3f80
    cvt.s.w $f10,$f10
    swc1    $f16,40($7)
    sw      $0,8($7)
    sw      $0,12($7)
    sw      $0,24($7)
    sw      $0,28($7)
    mul.s   $f10,$f10,$f18
    mtc1    $25,$f18
    sw      $0,32($7)
    sw      $0,36($7)
    sw      $0,44($7)
    sw      $0,48($7)
    sw      $0,52($7)
    mul.s   $f10,$f10,$f16
    sw      $0,56($7)
    mul.s   $f8,$f8,$f16
    mtc1    $1,$f16
    swc1    $f10,0($7)
    mul.s   $f10,$f10,$f18
    swc1    $f16,60($7)
    swc1    $f8,4($7)
    neg.s   $f8,$f8
    swc1    $f8,16($7)
    swc1    $f10,20($7)
    ld      $31,0($29)
    addiu   $29,$29,8
    jr      $31
    nop
.end mtxFlatTurn

/* @implements 0x800701E4 us vecRotateShort
   WHAT IT DOES: turns a vector of whole numbers by three angles
   HOW: about z, x and y in turn, the fraction cut off after each. The angles lie the other way round
   than in a Transform: the first turns about z
   WAITS: no
   entry: a0 the angles, a1 the vector; exit: the vector */
.globl vecRotateShort
.ent vecRotateShort
vecRotateShort:
    addiu   $29,$29,-8
    sd      $31,0($29)
    or      $6,$4,$0
    lh      $11,0($5)
    lh      $12,2($5)
    lh      $13,4($5)
    jal     mathSin
    lh      $4,0($6)
    or      $14,$2,$0
    jal     mathCos
    lh      $4,0($6)
    mult    $11,$14
    or      $15,$2,$0
    lh      $4,2($6)
    mflo    $8
    nop
    nop
    mult    $12,$14
    mflo    $9
    nop
    nop
    mult    $11,$15
    mflo    $11
    sub     $11,$11,$9
    sra     $11,$11,16
    mult    $12,$15
    mflo    $12
    add     $12,$12,$8
    jal     mathSin
    sra     $12,$12,16
    or      $14,$2,$0
    jal     mathCos
    lh      $4,2($6)
    mult    $12,$14
    or      $15,$2,$0
    lh      $4,4($6)
    mflo    $8
    nop
    nop
    mult    $13,$14
    mflo    $9
    nop
    nop
    mult    $12,$15
    mflo    $12
    sub     $12,$12,$9
    sra     $12,$12,16
    mult    $13,$15
    mflo    $13
    add     $13,$13,$8
    jal     mathSin
    sra     $13,$13,16
    or      $14,$2,$0
    jal     mathCos
    lh      $4,4($6)
    mult    $11,$14
    or      $15,$2,$0
    sh      $12,2($5)
    mflo    $8
    nop
    nop
    mult    $13,$14
    mflo    $9
    nop
    nop
    mult    $11,$15
    mflo    $11
    add     $11,$11,$9
    sra     $11,$11,16
    mult    $13,$15
    sh      $11,0($5)
    mflo    $13
    sub     $13,$13,$8
    sra     $13,$13,16
    sh      $13,4($5)
    ld      $31,0($29)
    addiu   $29,$29,8
    jr      $31
    nop
.end vecRotateShort

/* @implements 0x80070320 us vecRotate
   WHAT IT DOES: turns a vector the way a transform is turned
   HOW: by roll, then pitch, then yaw
   WAITS: no
   entry: a0 the transform, of which only the angles are read, a1 the vector; exit: the vector */
.globl vecRotate
.ent vecRotate
vecRotate:
    addiu   $29,$29,-8
    sd      $31,0($29)
    or      $6,$4,$0
    lwc1    $f4,0($5)
    lwc1    $f6,4($5)
    lwc1    $f8,8($5)
    jal     mathSinf
    lh      $4,4($6)
    mul.s   $f10,$f4,$f0
    lh      $4,4($6)
    mul.s   $f12,$f6,$f0
    jal     mathCosf
    nop
    mul.s   $f4,$f4,$f0
    lh      $4,2($6)
    mul.s   $f6,$f6,$f0
    sub.s   $f4,$f4,$f12
    jal     mathSinf
    add.s   $f6,$f6,$f10
    mul.s   $f10,$f6,$f0
    lh      $4,2($6)
    mul.s   $f12,$f8,$f0
    jal     mathCosf
    nop
    mul.s   $f6,$f6,$f0
    lh      $4,0($6)
    mul.s   $f8,$f8,$f0
    sub.s   $f6,$f6,$f12
    jal     mathSinf
    add.s   $f8,$f8,$f10
    mul.s   $f10,$f4,$f0
    lh      $4,0($6)
    mul.s   $f12,$f8,$f0
    jal     mathCosf
    nop
    mul.s   $f4,$f4,$f0
    swc1    $f6,4($5)
    mul.s   $f8,$f8,$f0
    add.s   $f4,$f4,$f12
    sub.s   $f8,$f8,$f10
    swc1    $f4,0($5)
    swc1    $f8,8($5)
    ld      $31,0($29)
    addiu   $29,$29,8
    jr      $31
    nop
.end vecRotate

/* @implements 0x800703D8 us vecRotateInverse
   WHAT IT DOES: turns a vector back: from the world into a thing's own directions, the angles negated
   HOW: as vecRotate in the other order: by yaw, then pitch, then roll
   WAITS: no
   entry: a0 the transform, of which only the angles are read, a1 the vector; exit: the vector */
.globl vecRotateInverse
.ent vecRotateInverse
vecRotateInverse:
    addiu   $29,$29,-8
    sd      $31,0($29)
    or      $6,$4,$0
    lwc1    $f4,0($5)
    lwc1    $f6,4($5)
    lwc1    $f8,8($5)
    jal     mathSinf
    lh      $4,0($6)
    mul.s   $f10,$f4,$f0
    lh      $4,0($6)
    mul.s   $f12,$f8,$f0
    jal     mathCosf
    nop
    mul.s   $f4,$f4,$f0
    lh      $4,2($6)
    mul.s   $f8,$f8,$f0
    add.s   $f4,$f4,$f12
    jal     mathSinf
    sub.s   $f8,$f8,$f10
    mul.s   $f10,$f6,$f0
    lh      $4,2($6)
    mul.s   $f12,$f8,$f0
    jal     mathCosf
    nop
    mul.s   $f6,$f6,$f0
    lh      $4,4($6)
    mul.s   $f8,$f8,$f0
    sub.s   $f6,$f6,$f12
    jal     mathSinf
    add.s   $f8,$f8,$f10
    mul.s   $f10,$f4,$f0
    lh      $4,4($6)
    mul.s   $f12,$f6,$f0
    jal     mathCosf
    nop
    mul.s   $f4,$f4,$f0
    swc1    $f8,8($5)
    mul.s   $f6,$f6,$f0
    sub.s   $f4,$f4,$f12
    add.s   $f6,$f6,$f10
    swc1    $f4,0($5)
    swc1    $f6,4($5)
    ld      $31,0($29)
    addiu   $29,$29,8
    jr      $31
    nop
.end vecRotateInverse

/* @implements 0x80070490 us vecRotateForward
   WHAT IT DOES: turns a vector that points straight ahead: a length into a direction
   HOW: as vecRotate, but only z is read, so roll does nothing
   WAITS: no
   entry: a0 the transform, of which only yaw and pitch are read, a1 the vector; exit: the vector */
.globl vecRotateForward
.ent vecRotateForward
vecRotateForward:
    addiu   $29,$29,-8
    sd      $31,0($29)
    or      $6,$4,$0
    lwc1    $f8,8($5)
    jal     mathSinf
    lh      $4,2($6)
    mul.s   $f6,$f8,$f0
    jal     mathCosf
    lh      $4,2($6)
    mul.s   $f8,$f8,$f0
    neg.s   $f6,$f6
    jal     mathSinf
    lh      $4,0($6)
    mul.s   $f4,$f8,$f0
    jal     mathCosf
    lh      $4,0($6)
    mul.s   $f8,$f8,$f0
    swc1    $f4,0($5)
    swc1    $f6,4($5)
    swc1    $f8,8($5)
    ld      $31,0($29)
    addiu   $29,$29,8
    jr      $31
    nop
.end vecRotateForward

/* @implements 0x800704F0 us pointInTriangle
   WHAT IT DOES: whether a point lies in a triangle, seen from above
   HOW: it does when it is on the same side of all three edges
   WAITS: no
   entry: a0 and a1 the point's x and z, a2, a3 and 16(sp) three corners; exit: v0 1 or 0 */
.globl pointInTriangle
.ent pointInTriangle
pointInTriangle:
    lw      $14,16($29)
    lh      $8,0($6)
    lh      $9,4($6)
    lh      $11,4($7)
    lh      $12,0($14)
    lh      $13,4($14)
    sub     $14,$4,$8
    sub     $15,$11,$9
    multu   $14,$15
    lh      $10,0($7)
    sub     $25,$5,$9
    addiu   $2,$0,0
    sub     $24,$10,$8
    ori     $7,$0,0x1
    mflo    $14
    mflo    $14
    nop
    nop
    multu   $24,$25
    mflo    $15
    mflo    $24
    sub     $14,$14,$15
    bgezl   $14,.LtriangleSide1
    sub     $14,$4,$10
    xor     $7,$7,$7
    sub     $14,$4,$10
.LtriangleSide1:
    sub     $15,$13,$11
    multu   $14,$15
    sub     $24,$12,$10
    sub     $25,$5,$11
    ori     $6,$0,0x1
    mflo    $14
    mflo    $14
    nop
    nop
    multu   $24,$25
    mflo    $15
    mflo    $24
    sub     $14,$14,$15
    bgez    $14,.LtriangleCompare12
    nop
    xor     $6,$6,$6
.LtriangleCompare12:
    bne     $7,$6,.LtriangleDone
    nop
    sub     $14,$4,$12
    sub     $15,$9,$13
    multu   $14,$15
    sub     $24,$8,$12
    sub     $25,$5,$13
    ori     $5,$0,0x1
    mflo    $14
    mflo    $14
    nop
    nop
    multu   $24,$25
    mflo    $15
    mflo    $24
    sub     $14,$14,$15
    bgez    $14,.LtriangleCompare23
    nop
    xor     $5,$5,$5
.LtriangleCompare23:
    bne     $5,$6,.LtriangleDone
    nop
    ori     $2,$0,0x1
.LtriangleDone:
    jr      $31
    nop
.end pointInTriangle

/* @implements 0x800705F8 us mtxTranslation
   WHAT IT DOES: the matrix that only moves
   HOW: clears it, then ones and the way
   WAITS: no
   entry: a0 where to, a1 to a3 x, y, z as floats' bits; exit: the matrix */
.globl mtxTranslation
.ent mtxTranslation
mtxTranslation:
    or      $8,$4,$0
    addiu   $9,$8,64
.LtranslationClear:
    addiu   $8,$8,4
    bne     $9,$8,.LtranslationClear
    sw      $0,-4($8)
    lui     $1,0x3f80
    mtc1    $1,$f18
    nop
    swc1    $f18,0($4)
    swc1    $f18,20($4)
    swc1    $f18,40($4)
    swc1    $f18,60($4)
    sw      $5,48($4)
    sw      $6,52($4)
    jr      $31
    sw      $7,56($4)
.end mtxTranslation

/* @implements 0x80070638 us mtxScaling
   WHAT IT DOES: the matrix that only grows
   HOW: clears it, then the three factors
   WAITS: no
   entry: a0 where to, a1 to a3 x, y, z as floats' bits; exit: the matrix */
.globl mtxScaling
.ent mtxScaling
mtxScaling:
    or      $8,$4,$0
    addiu   $9,$8,64
.LscalingClear:
    addiu   $8,$8,4
    bne     $9,$8,.LscalingClear
    sw      $0,-4($8)
    lui     $1,0x3f80
    mtc1    $1,$f18
    nop
    swc1    $f18,60($4)
    sw      $5,0($4)
    sw      $6,20($4)
    jr      $31
    sw      $7,40($4)
.end mtxScaling

/* @implements 0x8007066C us mathAtan2
   WHAT IT DOES: the angle of a direction: 0 along z, 0x4000 along x
   HOW: brings the direction into the first quarter, divides the smaller by the larger in 64 bits,
   and looks the quotient up in 1024 steps
   WAITS: no
   entry: a0 x, a1 z; exit: v0 the angle, 0 to 0xFFFF; 0 for no direction */
.globl mathAtan2
.ent mathAtan2
mathAtan2:
    or      $8,$4,$5
    bne     $0,$8,.LatanQuarter
    nop
    jr      $31
    addiu   $2,$0,0
.LatanQuarter:
    bltz    $4,.LatanNegativeX
    nop
    bltzl   $5,.LatanNegativeZ
    subu    $5,$0,$5
    j       .LatanDivide
    addiu   $2,$0,0
.LatanNegativeX:
    bltz    $5,.LatanBothNegative
    subu    $4,$0,$4
    j       .LatanSwap
    ori     $2,$0,0xc000
.LatanBothNegative:
    subu    $5,$0,$5
    j       .LatanDivide
    ori     $2,$0,0x8000
    subu    $5,$0,$5
.LatanNegativeZ:
    addiu   $2,$0,16384
.LatanSwap:
    xor     $4,$4,$5
    xor     $5,$4,$5
    xor     $4,$4,$5
.LatanDivide:
    subu    $8,$4,$5
    bltzl   $8,.LatanSmallX
    dsll    $8,$4,11
    dsll    $8,$5,11
    ddivu   $0,$8,$4
    lui     $9,%hi(gArctanTable)
    addiu   $9,$9,%lo(gArctanTable)
    addiu   $2,$2,16384
    bne     $4,$0,.LatanLargeXLookup
    nop
    break   7
.LatanLargeXLookup:
    mflo    $8
    mflo    $8
    andi    $8,$8,0xffe
    addu    $9,$9,$8
    lh      $8,0($9)
    subu    $2,$2,$8
    jr      $31
    andi    $2,$2,0xffff
    dsll    $8,$4,11
.LatanSmallX:
    ddivu   $0,$8,$5
    lui     $9,%hi(gArctanTable)
    addiu   $9,$9,%lo(gArctanTable)
    bne     $5,$0,.LatanSmallXLookup
    nop
    break   7
.LatanSmallXLookup:
    mflo    $8
    mflo    $8
    andi    $8,$8,0xffe
    addu    $9,$9,$8
    lh      $8,0($9)
    addu    $2,$2,$8
    jr      $31
    andi    $2,$2,0xffff
.end mathAtan2

/* @implements 0x80070750 us mathAtan2f
   WHAT IT DOES: mathAtan2 for floats
   HOW: times 255, rounded to the nearest. The eleven instructions behind the jump are reached by nothing:
   the square root of a 16.16 number in a0
   WAITS: no
   entry: f12 x, f14 z; exit: v0 the angle, 0 to 0xFFFF */
.globl mathAtan2f
.ent mathAtan2f
mathAtan2f:
    lui     $1,0x437f
    mtc1    $1,$f0
    nop
    mul.s   $f12,$f12,$f0
    nop
    mul.s   $f14,$f14,$f0
    cvt.w.s $f12,$f12
    cvt.w.s $f14,$f14
    mfc1    $4,$f12
    mfc1    $5,$f14
    j       mathAtan2
    nop
    /* reached by nothing: v0 = the square root of a0, both 16.16 */
    mtc1    $4,$f0
    lui     $1,0x4780
    mtc1    $1,$f2
    cvt.s.w $f0,$f0
    div.s   $f0,$f0,$f2
    sqrt.s  $f0,$f0
    mul.s   $f0,$f0,$f2
    cvt.w.s $f0,$f0
    mfc1    $2,$f0
    jr      $31
    nop
.end mathAtan2f

/* @implements 0x800707AC us mathSqrt
   WHAT IT DOES: the square root of a float (unreached)
   HOW: the float comes in a0 and leaves in v0 as well as f0, as its bits
   WAITS: no
   entry: a0 a float's bits; exit: v0 the root's bits, f0 the root */
.globl mathSqrt
.ent mathSqrt
mathSqrt:
    mtc1    $4,$f0
    nop
    sqrt.s  $f0,$f0
    mfc1    $2,$f0
    jr      $31
    nop
.end mathSqrt

/* @implements 0x800707C4 us mathSinf
   WHAT IT DOES: the sine of an angle as a float
   HOW: mathSin / 65536
   WAITS: no
   entry: a0 the angle; exit: f0 -1 to 1, v0 the same in 16.16 */
.globl mathSinf
.ent mathSinf
mathSinf:
    addiu   $29,$29,-8
    sd      $31,0($29)
    jal     mathSin
    nop
    mtc1    $2,$f0
    lui     $1,0x3780
    mtc1    $1,$f2
    cvt.s.w $f0,$f0
    ld      $31,0($29)
    addiu   $29,$29,8
    mul.s   $f0,$f0,$f2
    jr      $31
    nop
.end mathSinf

/* @implements 0x800707F8 us mathCosf
   WHAT IT DOES: the cosine of an angle as a float
   HOW: mathCos / 65536
   WAITS: no
   entry: a0 the angle; exit: f0 -1 to 1, v0 the same in 16.16 */
.globl mathCosf
.ent mathCosf
mathCosf:
    addiu   $29,$29,-8
    sd      $31,0($29)
    jal     mathCos
    nop
    mtc1    $2,$f0
    lui     $1,0x3780
    mtc1    $1,$f2
    cvt.s.w $f0,$f0
    ld      $31,0($29)
    addiu   $29,$29,8
    mul.s   $f0,$f0,$f2
    jr      $31
    nop
.end mathCosf

/* @implements 0x8007082C us mathCos
   WHAT IT DOES: the cosine of an angle
   HOW: one instruction: adds a quarter turn and runs on into mathSin
   WAITS: no
   entry: a0 the angle; exit: v0 16.16, -1 to 1 */
.globl mathCos
.ent mathCos
mathCos:
    addiu   $4,$4,16384
.end mathCos

/* @implements 0x80070830 us mathSin
   WHAT IT DOES: the sine of an angle
   HOW: a table of a quarter turn in 1024 steps, and a straight line between two entries
   WAITS: no
   entry: a0 the angle; exit: v0 16.16, -1 to 1. Only a0, v0, t1 and t2 are changed, which the matrix
   functions rely on */
.globl mathSin
.ent mathSin
mathSin:
    sll     $2,$4,17
    bgezl   $2,.LsinEntry
    srl     $10,$4,3
    xori    $4,$4,0x7fff
    srl     $10,$4,3
.LsinEntry:
    lui     $2,%hi(gSineTable)
    andi    $10,$10,0x7fe
    addiu   $2,$2,%lo(gSineTable)
    addu    $2,$2,$10
    lhu     $10,2($2)
    lhu     $2,0($2)
    andi    $9,$4,0xf
    sll     $4,$4,16
    subu    $10,$10,$2
    multu   $10,$9
    sll     $2,$2,1
    mflo    $10
    srl     $10,$10,3
    bgez    $4,.LsinDone
    addu    $2,$2,$10
    subu    $2,$0,$2
.LsinDone:
    jr      $31
    nop
.end mathSin

/* @implements 0x8007088C us mathCosCoarse
   WHAT IT DOES: the cosine of an angle, less exact (unreached)
   HOW: one instruction: adds a quarter turn and runs on into mathSinCoarse
   WAITS: no
   entry: a0 the angle; exit: v0 16.16, -1 to 1 */
.globl mathCosCoarse
.ent mathCosCoarse
mathCosCoarse:
    addiu   $4,$4,16384
.end mathCosCoarse

/* @implements 0x80070890 us mathSinCoarse
   WHAT IT DOES: the sine of an angle, less exact
   HOW: the table's entry as it is
   WAITS: no
   entry: a0 the angle; exit: v0 16.16, -1 to 1 */
.globl mathSinCoarse
.ent mathSinCoarse
mathSinCoarse:
    sll     $2,$4,17
    bgezl   $2,.LsinCoarseEntry
    srl     $10,$4,3
    xori    $4,$4,0x7fff
    srl     $10,$4,3
.LsinCoarseEntry:
    lui     $2,%hi(gSineTable)
    andi    $10,$10,0x7fe
    addiu   $2,$2,%lo(gSineTable)
    addu    $2,$2,$10
    lhu     $2,0($2)
    sll     $4,$4,16
    bgez    $4,.LsinCoarseDone
    sll     $2,$2,1
    subu    $2,$0,$2
.LsinCoarseDone:
    jr      $31
    nop
.end mathSinCoarse

/* @implements 0x800708D0 us blockLight
   WHAT IT DOES: lights the vertices of a level's block from one direction (unreached)
   HOW: normalVertices is a second list of vertices with normals for places; their colour is multiplied by
   their a, 128 for 1, to which the light adds. Batches that are not lit are stepped over
   WAITS: no
   entry: a0 the block, a1 the light's direction; exit: r, g, b of the block's vertices */
.globl blockLight
.ent blockLight
blockLight:
    lw      $9,0($5)
    lw      $10,4($5)
    lw      $11,8($5)
    lhu     $8,32($4)
    lw      $6,12($4)
    lw      $5,44($4)
    lw      $4,0($4)
    xor     $2,$2,$2
.LlightBatch:
    lbu     $12,6($6)
    addiu   $12,$12,-255
    beql    $12,$0,.LlightSkip
    lhu     $12,2($6)
    beql    $2,$0,.LlightVertices
    nop
    ori     $12,$0,0xa
    multu   $2,$12
    ori     $13,$0,0xa
    mflo    $12
    addu    $4,$4,$12
    nop
    multu   $2,$13
    xor     $2,$2,$2
    mflo    $13
    addu    $5,$5,$13
    nop
.LlightVertices:
    lhu     $13,2($6)
    lhu     $12,14($6)
    addiu   $6,$6,12
    subu    $12,$12,$13
.LlightVertex:
    lh      $13,0($5)
    lh      $14,2($5)
    lh      $15,4($5)
    mult    $13,$9
    lbu     $24,7($5)
    lbu     $7,6($5)
    lbu     $25,8($5)
    sll     $24,$24,16
    lbu     $3,9($5)
    or      $24,$7,$24
    mflo    $13
    nop
    nop
    mult    $14,$10
    mflo    $14
    add     $13,$13,$14
    nop
    mult    $15,$11
    mflo    $15
    add     $13,$13,$15
    blez    $13,.LlightColour
    nop
    srl     $13,$13,22
    addu    $3,$3,$13
    sltiu   $13,$3,129
    bne     $13,$0,.LlightColour
    nop
    ori     $3,$0,0x80
.LlightColour:
    multu   $3,$24
    addiu   $5,$5,10
    addiu   $12,$12,-1
    addiu   $4,$4,10
    mflo    $24
    srl     $24,$24,7
    sb      $24,-4($4)
    multu   $3,$25
    srl     $24,$24,16
    sb      $24,-3($4)
    mflo    $25
    srl     $25,$25,7
    sb      $25,-2($4)
    bnel    $12,$0,.LlightVertex
    nop
    addiu   $8,$8,-1
    bnel    $8,$0,.LlightBatch
    nop
    jr      $31
    nop
    lhu     $12,2($6)
.LlightSkip:
    lhu     $13,14($6)
    addiu   $6,$6,12
    addiu   $8,$8,-1
    subu    $12,$13,$12
    addu    $2,$2,$12
    bnel    $8,$0,.LlightBatch
    nop
    jr      $31
    nop
.end blockLight

/* @implements 0x80070A2C us triangleArea
   WHAT IT DOES: the area of a triangle, from the places of its corners
   HOW: from the lengths of its sides by Heron's formula; a square below 0 counts as 0
   WAITS: no
   entry: x and z of three corners: f12, f14, a2, a3, 16(sp), 20(sp); exit: f0 the area */
.globl triangleArea
.ent triangleArea
triangleArea:
    mtc1    $6,$f4
    mov.s   $f0,$f12
    mtc1    $7,$f6
    sub.s   $f12,$f4,$f0
    mov.s   $f2,$f14
    lwc1    $f8,16($29)
    sub.s   $f14,$f6,$f2
    mul.s   $f12,$f12,$f12
    lwc1    $f10,20($29)
    sub.s   $f16,$f8,$f4
    mul.s   $f14,$f14,$f14
    lui     $1,0x3f00
    sub.s   $f18,$f10,$f6
    mul.s   $f16,$f16,$f16
    sub.s   $f0,$f0,$f8
    mul.s   $f18,$f18,$f18
    sub.s   $f2,$f2,$f10
    mul.s   $f0,$f0,$f0
    mtc1    $1,$f10
    add.s   $f12,$f12,$f14
    mul.s   $f2,$f2,$f2
    add.s   $f16,$f16,$f18
    sqrt.s  $f12,$f12
    sqrt.s  $f16,$f16
    add.s   $f0,$f0,$f2
    mtc1    $0,$f2
    add.s   $f18,$f12,$f16
    sqrt.s  $f0,$f0
    add.s   $f18,$f18,$f0
    mul.s   $f18,$f10,$f18
    sub.s   $f4,$f18,$f12
    sub.s   $f8,$f18,$f0
    mul.s   $f0,$f4,$f18
    sub.s   $f6,$f18,$f16
    mul.s   $f6,$f6,$f8
    nop
    mul.s   $f0,$f0,$f6
    c.lt.s  $f0,$f2
    bc1fl   .LareaRoot
    nop
    mov.s   $f0,$f2
.LareaRoot:
    jr      $31
    sqrt.s  $f0,$f0
.end triangleArea

/* @implements 0x80070AD8 us debugWatchWrites
   WHAT IT DOES: makes the processor stop at the next write to an address, to find who does it (unreached)
   HOW: puts the address into the watch register, WatchLo, with bit 0 for writes, and 15 into WatchHi
   WAITS: no
   entry: a0 a physical address; exit: nothing */
.globl debugWatchWrites
.ent debugWatchWrites
debugWatchWrites:
    ori     $4,$4,0x1
    mtc0    $4,$18
    addiu   $8,$0,15
    mtc0    $8,$19
    nop
    nop
    nop
    nop
    nop
    jr      $31
    nop
.end debugWatchWrites

/* @implements 0x80070B04 us memCopy16
   WHAT IT DOES: copies memory quickly, for a picture as large as the screen
   HOW: 16 bytes at a time, at least once; the end must be met exactly
   WAITS: no
   entry: a0 from, a1 to, a2 where to stop; exit: the copy */
.globl memCopy16
.ent memCopy16
memCopy16:
.LcopyBlock:
    ld      $8,0($4)
    ld      $9,8($4)
    addi    $5,$5,16
    addi    $4,$4,16
    sd      $8,-16($5)
    bne     $5,$6,.LcopyBlock
    sd      $9,-8($5)
    jr      $31
    nop
.end memCopy16

