/* objshade.s: the light on an object's model, vertex by vertex, from one direction. objshade.c has the
 * same in C.
 * @cflags -O2 -mips3 -32
 */
.set noreorder
.set noat

.text

/* @implements 0x800245F0 us objShadeStill
   WHAT IT DOES: lights an object whose light's direction is known in its own directions already
   HOW: the ambient light times 160, and up to half as much again where a normal looks into the light
   WAITS: no
   entry: a0 the model, a1 the object, a2 the brightness as a float's bits, 1 for full; exit: the colours of
   vertices, all grey */
.globl objShadeStill
.ent objShadeStill
objShadeStill:
    lw      $7,84($5)
    beq     $7,$0,.LstillDone
    nop
    lw      $2,0($7)
    mtc1    $6,$f6
    lui     $1,0x4320
    mtc1    $2,$f4
    mtc1    $1,$f8
    lh      $8,40($4)
    mul.s   $f4,$f4,$f6
    lw      $13,56($4)
    lh      $24,28($7)
    lh      $15,30($7)
    lh      $14,32($7)
    lw      $7,64($4)
    lw      $5,68($5)
    mul.s   $f4,$f4,$f8
    cfc1    $2,$31
    nop
    ori     $3,$2,0x3
    xori    $3,$3,0x2
    ctc1    $3,$31
    sll     $3,$8,2
    cvt.w.s $f4,$f4
    ctc1    $2,$31
    sll     $2,$8,3
    add     $4,$2,$3
    mfc1    $6,$f4
    add     $4,$4,$13
    lbu     $8,6($13)
.LstillBatch:
    lh      $2,2($13)
    lh      $3,14($13)
    addiu   $1,$0,255
    bne     $8,$1,.LstillVertex
    sub     $12,$3,$2
    lw      $9,8($13)
    sll     $2,$12,3
    sll     $3,$12,1
    add     $2,$2,$3
    andi    $9,$9,0x8000
    beq     $9,$0,.LstillNextBatch
    add     $5,$5,$2
    sll     $2,$12,2
    add     $2,$2,$3
    beq     $0,$0,.LstillNextBatch
    add     $7,$7,$2
.LstillVertex:
    lh      $8,0($7)
    mult    $8,$24
    mflo    $25
    lh      $9,2($7)
    addiu   $12,$12,-1
    mult    $9,$15
    mflo    $2
    lh      $10,4($7)
    add     $25,$25,$2
    mult    $10,$14
    mflo    $2
    addiu   $7,$7,6
    add     $25,$25,$2
    sra     $25,$25,11
    bgtz    $25,.LstillLit
    nop
    beq     $0,$0,.LstillStore
    or      $25,$6,$0
.LstillLit:
    mult    $25,$6
    mflo    $25
    srl     $25,$25,16
    add     $25,$25,$6
    slti    $1,$25,256
    bnel    $1,$0,.LstillStoreNow
    sll     $2,$25,8
    addiu   $25,$0,255
.LstillStore:
    sll     $2,$25,8
.LstillStoreNow:
    or      $25,$25,$2
    sh      $25,6($5)
    ori     $25,$25,0xff
    sh      $25,8($5)
    bne     $12,$0,.LstillVertex
    addiu   $5,$5,10
.LstillNextBatch:
    addiu   $13,$13,12
    slt     $1,$13,$4
    bnel    $1,$0,.LstillBatch
    lbu     $8,6($13)
.LstillDone:
    jr      $31
    nop
.end objShadeStill

/* @implements 0x80024744 us objShadeTurning
   WHAT IT DOES: lights an object that turns
   HOW: turns the light's direction, by the camera too when asked, into the object's own directions,
   then as objShadeStill, with an ambient and a direct part of their own
   WAITS: no
   entry: a0 the object, a1 the model, a2 0 for a light fixed in the world and not to the camera, a3 the
   brightness as a float's bits, 1 for full; exit: the colours of vertices, all grey */
.globl objShadeTurning
.ent objShadeTurning
objShadeTurning:
    addiu   $29,$29,-128
    sw      $16,128($29)
    sw      $31,120($29)
    sw      $17,132($29)
    sw      $18,136($29)
    sw      $19,140($29)
    or      $16,$4,$0
    lw      $25,84($16)
    or      $17,$5,$0
    or      $18,$6,$0
    beq     $25,$0,.LturningDone
    or      $19,$7,$0
    lh      $8,28($25)
    lh      $9,30($25)
    lh      $10,32($25)
    sll     $8,$8,2
    sll     $9,$9,2
    sll     $10,$10,2
    mtc1    $8,$f4
    mtc1    $9,$f6
    mtc1    $10,$f8
    cvt.s.w $f4,$f4
    addiu   $24,$29,16
    cvt.s.w $f6,$f6
    swc1    $f4,0($24)
    cvt.s.w $f8,$f8
    swc1    $f6,4($24)
    beq     $6,$0,.LturningObject
    swc1    $f8,8($24)
    jal     cameraGetMatrix
    nop
    addiu   $5,$29,16
    or      $4,$2,$0
    jal     mtxRotateVec
    or      $6,$5,$0
.LturningObject:
    lh      $8,0($16)
    addiu   $24,$29,28
    addiu   $3,$0,0
    sub     $8,$0,$8
    sh      $8,0($24)
    lh      $9,2($16)
    lui     $2,0x3f80
    addiu   $4,$29,52
    sub     $9,$0,$9
    sh      $9,2($24)
    lh      $10,4($16)
    sw      $2,8($24)
    sw      $3,12($24)
    sub     $10,$0,$10
    sh      $10,4($24)
    sw      $3,16($24)
    sw      $3,20($24)
    jal     mtxFromInverse
    or      $5,$24,$0
    addiu   $5,$29,16
    addiu   $4,$29,52
    jal     mtxRotateVec
    or      $6,$5,$0
    lw      $25,84($16)
    mtc1    $19,$f6
    lui     $1,0x437f
    lw      $2,0($25)
    mtc1    $1,$f8
    lw      $3,44($25)
    mtc1    $2,$f4
    lw      $2,40($25)
    addiu   $8,$29,16
    mul.s   $f4,$f4,$f6
    mtc1    $2,$f6
    lw      $6,0($8)
    lw      $7,4($8)
    lw      $14,8($8)
    lh      $8,40($17)
    lw      $13,56($17)
    mul.s   $f4,$f4,$f8
    mtc1    $3,$f8
    lw      $19,68($16)
    lw      $4,64($17)
    mul.s   $f6,$f6,$f4
    nop
    mul.s   $f8,$f8,$f4
    mtc1    $6,$f4
    cfc1    $2,$31
    nop
    ori     $3,$2,0x3
    xori    $3,$3,0x2
    ctc1    $3,$31
    sll     $3,$8,2
    cvt.w.s $f6,$f6
    cvt.w.s $f8,$f8
    mfc1    $24,$f6
    mtc1    $7,$f6
    cvt.w.s $f4,$f4
    mfc1    $15,$f8
    mtc1    $14,$f8
    cvt.w.s $f6,$f6
    mfc1    $6,$f4
    cvt.w.s $f8,$f8
    mfc1    $7,$f6
    ctc1    $2,$31
    sll     $2,$8,3
    add     $18,$2,$3
    mfc1    $14,$f8
    add     $18,$18,$13
    lbu     $8,6($13)
.LturningBatch:
    lh      $2,2($13)
    lh      $3,14($13)
    addiu   $1,$0,255
    bne     $8,$1,.LturningVertex
    sub     $12,$3,$2
    lw      $9,8($13)
    sll     $2,$12,3
    sll     $3,$12,1
    add     $2,$2,$3
    andi    $9,$9,0x8000
    beq     $9,$0,.LturningNextBatch
    add     $19,$19,$2
    sll     $2,$12,2
    add     $2,$2,$3
    beq     $0,$0,.LturningNextBatch
    add     $4,$4,$2
.LturningVertex:
    lh      $8,0($4)
    mult    $8,$6
    mflo    $5
    lh      $9,2($4)
    addiu   $12,$12,-1
    mult    $9,$7
    mflo    $2
    lh      $10,4($4)
    add     $5,$5,$2
    mult    $10,$14
    mflo    $2
    addiu   $4,$4,6
    add     $5,$5,$2
    sra     $5,$5,7
    bgtz    $5,.LturningLit
    nop
    beq     $0,$0,.LturningStore
    or      $5,$24,$0
.LturningLit:
    mult    $5,$15
    mflo    $5
    srl     $5,$5,21
    add     $5,$5,$24
    slti    $1,$5,256
    bnel    $1,$0,.LturningStoreNow
    sll     $2,$5,8
    addiu   $5,$0,255
.LturningStore:
    sll     $2,$5,8
.LturningStoreNow:
    or      $5,$5,$2
    sh      $5,6($19)
    ori     $5,$5,0xff
    sh      $5,8($19)
    bne     $12,$0,.LturningVertex
    addiu   $19,$19,10
.LturningNextBatch:
    addiu   $13,$13,12
    slt     $1,$13,$18
    bnel    $1,$0,.LturningBatch
    lbu     $8,6($13)
.LturningDone:
    lw      $31,120($29)
    lw      $16,128($29)
    lw      $17,132($29)
    lw      $18,136($29)
    lw      $19,140($29)
    jr      $31
    addiu   $29,$29,128
.end objShadeTurning

