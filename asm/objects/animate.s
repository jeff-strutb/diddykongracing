/* animate.s: a model's vertices for its place in an animation. animate.c has the same in C.
 * @cflags -O2 -mips3 -32
 */
.set noreorder
.set noat

.text

/* @implements 0x80061D30 us objectAnimate
   WHAT IT DOES: gives an object's model the vertices of its animation and frame
   HOW: the model's own copy of the moving vertices is kept at a whole frame and carried on or back
   to the wanted one, frame by frame; a new animation or frame 0 sets it up afresh. The way to the
   next frame, times the 16ths, is added for the picture, which goes to the buffer not shown.
   obj->animFrame counts 16ths of a frame.
   BUG: a modelIndex too high becomes the number of models, not the last one
   WAITS: no
   entry: a0 the object; exit: v0 1, the vertices, headX to headTilt and vertexBuffer set; v0 0 when the
   model has no animations or nothing has changed */
.globl objectAnimate
.ent objectAnimate
objectAnimate:
    addiu   $29,$29,-8
    sw      $17,4($29)
    sw      $16,0($29)
    lb      $8,58($4)
    bgezl   $8,.LindexLow
    lw      $9,64($4)
    or      $8,$0,$0
    lw      $9,64($4)
.LindexLow:
    lb      $10,85($9)
    slt     $1,$8,$10
    bnel    $1,$0,.LindexHigh
    lw      $9,104($4)
    or      $8,$10,$0
    lw      $9,104($4)
.LindexHigh:
    sll     $8,$8,2
    add     $9,$9,$8
    lw      $5,0($9)
    lw      $6,0($5)
    lw      $8,68($6)
    bnel    $8,$0,.LhasAnimations
    lh      $25,24($4)
    beq     $0,$0,.Lreturn
    or      $2,$0,$0
    lh      $25,24($4)
.LhasAnimations:
    lh      $8,20($5)
    lb      $7,59($4)
    bne     $25,$8,.Lchanged
    nop
    lh      $8,16($5)
    bne     $7,$8,.Lchanged
    nop
    beq     $0,$0,.Lreturn
    or      $2,$0,$0
.Lchanged:
    bgezl   $7,.LanimationLow
    lh      $8,72($6)
    or      $7,$0,$0
    lh      $8,72($6)
.LanimationLow:
    slt     $1,$7,$8
    bne     $1,$0,.LanimationHigh
    nop
    addiu   $7,$8,-1
.LanimationHigh:
    blez    $8,.LsplitFrame
    or      $10,$0,$0
    lw      $9,68($6)
    sll     $2,$7,3
    add     $9,$9,$2
    lw      $10,4($9)
    addi    $10,$10,-2
.LsplitFrame:
    srl     $4,$25,4
    bgezl   $4,.LcheckLast
    slt     $1,$10,$4
    or      $25,$10,$0
    srl     $4,$10,4
    slt     $1,$10,$4
.LcheckLast:
    beql    $1,$0,.LpickStart
    lh      $8,16($5)
    addiu   $8,$0,-1
    or      $25,$0,$0
    or      $4,$0,$0
    sh      $8,16($5)
    lh      $8,16($5)
.LpickStart:
    lw      $17,12($5)
    beql    $7,$8,.LkeepState
    lh      $16,18($5)
    beq     $0,$0,.LkeepState
    addiu   $16,$0,-1
    lh      $16,18($5)
.LkeepState:
    sh      $7,16($5)
    sh      $25,20($5)
    sh      $4,18($5)
    beq     $4,$0,.LsetUp
    andi    $24,$25,0xf
    addiu   $1,$0,-1
    beql    $16,$1,.LsetUpNow
    lw      $2,68($6)
    beq     $0,$0,.Lforward
    lh      $3,74($6)
.LsetUp:
    lw      $2,68($6)
.LsetUpNow:
    sll     $3,$7,3
    lw      $13,76($6)
    add     $2,$2,$3
    lw      $14,0($2)
    lh      $2,36($6)
    lw      $15,4($6)
    addiu   $14,$14,12
    sll     $2,$2,1
    add     $11,$13,$2
.LsetUpVertex:
    lh      $2,0($13)
    addiu   $1,$0,-1
    beql    $2,$1,.LsetUpNext
    addiu   $13,$13,2
    sll     $3,$2,2
    sll     $2,$2,1
    add     $2,$2,$3
    add     $3,$17,$2
    add     $2,$14,$2
    lh      $8,0($15)
    lh      $9,0($2)
    add     $10,$8,$9
    sh      $10,0($3)
    lh      $8,2($15)
    lh      $9,2($2)
    add     $10,$8,$9
    sh      $10,2($3)
    lh      $8,4($15)
    lh      $9,4($2)
    add     $10,$8,$9
    sh      $10,4($3)
    addiu   $13,$13,2
.LsetUpNext:
    slt     $1,$13,$11
    bne     $1,$0,.LsetUpVertex
    addiu   $15,$15,10
    or      $16,$0,$0
    lh      $3,74($6)
.Lforward:
    slt     $1,$16,$4
    add     $2,$3,$3
    add     $12,$2,$3
    beq     $1,$0,.Lbackward
    addiu   $12,$12,12
    lw      $2,68($6)
    sll     $3,$7,3
    add     $2,$2,$3
    addiu   $3,$16,2
    multu   $12,$3
    lw      $10,0($2)
    mflo    $3
    add     $10,$10,$3
    nop
    lh      $2,74($6)
.LforwardFrame:
    or      $14,$10,$0
    or      $13,$17,$0
    sll     $3,$2,2
    sll     $2,$2,1
    add     $2,$2,$3
    add     $10,$10,$12
    add     $11,$13,$2
.LforwardVertex:
    lh      $8,0($13)
    lb      $9,0($14)
    addiu   $13,$13,6
    slt     $1,$13,$11
    add     $8,$8,$9
    sh      $8,-6($13)
    lh      $8,-4($13)
    lb      $9,1($14)
    addiu   $14,$14,3
    add     $8,$8,$9
    sh      $8,-4($13)
    lh      $8,-2($13)
    lb      $9,-1($14)
    add     $8,$8,$9
    bne     $1,$0,.LforwardVertex
    sh      $8,-2($13)
    addiu   $16,$16,1
    slt     $1,$16,$4
    bnel    $1,$0,.LforwardFrame
    lh      $2,74($6)
.Lbackward:
    slt     $1,$4,$16
    beql    $1,$0,.Lway
    lw      $2,68($6)
    lw      $2,68($6)
    sll     $3,$7,3
    add     $2,$2,$3
    addiu   $3,$16,2
    multu   $12,$3
    lw      $10,0($2)
    mflo    $3
    add     $10,$10,$3
    nop
    lh      $2,74($6)
.LbackwardFrame:
    sub     $10,$10,$12
    or      $13,$17,$0
    sll     $3,$2,2
    sll     $2,$2,1
    add     $2,$2,$3
    addiu   $16,$16,-1
    or      $14,$10,$0
    add     $11,$13,$2
.LbackwardVertex:
    lh      $8,0($13)
    lb      $9,0($14)
    addiu   $13,$13,6
    slt     $1,$13,$11
    sub     $8,$8,$9
    sh      $8,-6($13)
    lh      $8,-4($13)
    lb      $9,1($14)
    addiu   $14,$14,3
    sub     $8,$8,$9
    sh      $8,-4($13)
    lh      $8,-2($13)
    lb      $9,-1($14)
    sub     $8,$8,$9
    bne     $1,$0,.LbackwardVertex
    sh      $8,-2($13)
    slt     $1,$4,$16
    bnel    $1,$0,.LbackwardFrame
    lh      $2,74($6)
    lw      $2,68($6)
.Lway:
    sll     $3,$7,3
    lui     $13,%hi(gAnimationDeltas)
    add     $2,$2,$3
    lw      $14,0($2)
    addiu   $2,$16,2
    multu   $12,$2
    lh      $2,74($6)
    lw      $13,%lo(gAnimationDeltas)($13)
    mflo    $3
    add     $14,$14,$3
    sll     $3,$2,2
    sll     $2,$2,1
    add     $2,$2,$3
    add     $11,$13,$2
.LwayVertex:
    lb      $8,0($14)
    addiu   $13,$13,6
    slt     $1,$13,$11
    multu   $8,$24
    addiu   $14,$14,3
    mflo    $8
    srl     $8,$8,4
    sh      $8,-6($13)
    lb      $9,-2($14)
    multu   $9,$24
    mflo    $9
    srl     $9,$9,4
    sh      $9,-4($13)
    lb      $10,-1($14)
    multu   $10,$24
    mflo    $10
    srl     $10,$10,4
    bne     $1,$0,.LwayVertex
    sh      $10,-2($13)
    lw      $2,68($6)
    sll     $3,$7,3
    add     $2,$2,$3
    beq     $4,$0,.Lhead
    lw      $14,0($2)
    addiu   $2,$4,1
    multu   $12,$2
    mflo    $3
    add     $14,$14,$3
    addiu   $14,$14,-12
.Lhead:
    lb      $2,0($14)
    lbu     $3,1($14)
    sll     $2,$2,8
    or      $8,$2,$3
    lb      $2,2($14)
    lbu     $3,3($14)
    sll     $2,$2,8
    or      $9,$2,$3
    lb      $2,4($14)
    lbu     $3,5($14)
    sll     $2,$2,8
    or      $10,$2,$3
    lb      $2,10($14)
    lbu     $3,11($14)
    add     $14,$14,$12
    sll     $2,$2,8
    bne     $4,$0,.LnextHead
    or      $11,$2,$3
    add     $14,$14,$12
    addiu   $14,$14,-12
.LnextHead:
    lb      $2,0($14)
    lbu     $3,1($14)
    lui     $25,%hi(gAnimationDeltas)
    sll     $2,$2,8
    or      $2,$2,$3
    sub     $2,$2,$8
    multu   $2,$24
    mflo    $2
    srl     $2,$2,4
    add     $8,$8,$2
    sh      $8,22($5)
    lb      $2,2($14)
    lbu     $3,3($14)
    sll     $2,$2,8
    or      $2,$2,$3
    sub     $2,$2,$9
    multu   $2,$24
    mflo    $2
    srl     $2,$2,4
    add     $9,$9,$2
    sh      $9,24($5)
    lb      $2,4($14)
    lbu     $3,5($14)
    sll     $2,$2,8
    or      $2,$2,$3
    sub     $2,$2,$10
    multu   $2,$24
    mflo    $2
    srl     $2,$2,4
    add     $10,$10,$2
    sh      $10,26($5)
    lb      $2,10($14)
    lbu     $3,11($14)
    sll     $2,$2,8
    or      $2,$2,$3
    sub     $2,$2,$11
    multu   $2,$24
    addiu   $3,$5,4
    mflo    $2
    srl     $2,$2,4
    add     $11,$11,$2
    lb      $2,31($5)
    sh      $11,28($5)
    xori    $2,$2,0x1
    sb      $2,31($5)
    sll     $2,$2,2
    add     $3,$3,$2
    lh      $2,36($6)
    lw      $13,76($6)
    lw      $14,0($3)
    sll     $2,$2,1
    lw      $25,%lo(gAnimationDeltas)($25)
    add     $11,$13,$2
.LoutVertex:
    lh      $2,0($13)
    addiu   $1,$0,-1
    addi    $13,$13,2
    beql    $2,$1,.LoutNext
    slt     $1,$13,$11
    sll     $3,$2,2
    sll     $2,$2,1
    add     $2,$2,$3
    add     $9,$25,$2
    add     $8,$17,$2
    lh      $2,0($8)
    lh      $3,0($9)
    add     $10,$2,$3
    sh      $10,0($14)
    lh      $2,2($8)
    lh      $3,2($9)
    add     $10,$2,$3
    sh      $10,2($14)
    lh      $2,4($8)
    lh      $3,4($9)
    add     $10,$2,$3
    sh      $10,4($14)
    slt     $1,$13,$11
.LoutNext:
    bne     $1,$0,.LoutVertex
    addi    $14,$14,10
    addiu   $2,$0,1
.Lreturn:
    lw      $16,0($29)
    lw      $17,4($29)
    jr      $31
    addiu   $29,$29,8
.end objectAnimate

