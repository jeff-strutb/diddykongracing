/* collision.s: points against the level's triangles. collision.c has the same in C.
 * @cflags -O2 -mips3 -32
 */
.set noreorder
.set noat

.text

/* @implements 0x80031130 us hitListGather
   WHAT IT DOES: lists the triangles that points could meet on their ways
   HOW: a box round all the ways, 20 wider; the first ten blocks it touches; of each the solid
   batches; of each the triangles in the same eighths of the block as the box.
   BUG: only a triangle that makes the count exactly 500 ends it, a block at that place runs past
   WAITS: no
   entry: a0 how many points, a1 from, a2 to, a3 the kind: -1 leaves out hidden batches, 2 surface 17, any
   but 0 surface 18; exit: gHitList, gHitSurfaces, gHitCount; v0 0 */
.globl hitListGather
.ent hitListGather
hitListGather:
    addiu   $29,$29,-112
    lui     $8,0x1
    lui     $9,0xfffe
    sw      $22,44($29)
    sw      $21,40($29)
    sw      $20,36($29)
    sw      $19,32($29)
    sw      $18,28($29)
    ori     $8,$8,0x86a0
    ori     $9,$9,0x7960
    sw      $31,48($29)
    sw      $17,24($29)
    sw      $16,20($29)
    or      $21,$8,$0
    or      $20,$9,$0
    or      $19,$8,$0
    or      $18,$9,$0
    beq     $4,$0,.Lmargins
    or      $22,$7,$0
    sll     $8,$4,3
    sll     $9,$4,2
    add     $4,$8,$9
    add     $4,$4,$5
.Lpoint:
    lwc1    $f0,0($5)
    lwc1    $f2,8($5)
    lwc1    $f4,0($6)
    trunc.w.s $f0,$f0
    lwc1    $f6,8($6)
    trunc.w.s $f2,$f2
    mfc1    $8,$f0
    trunc.w.s $f4,$f4
    mfc1    $9,$f2
    slt     $1,$20,$8
    trunc.w.s $f6,$f6
    mfc1    $10,$f4
    mfc1    $11,$f6
    beql    $1,$0,.LfromXMin
    slt     $1,$8,$21
    or      $20,$8,$0
    slt     $1,$8,$21
.LfromXMin:
    beql    $1,$0,.LfromZMax
    slt     $1,$18,$9
    or      $21,$8,$0
    slt     $1,$18,$9
.LfromZMax:
    beql    $1,$0,.LfromZMin
    slt     $1,$9,$19
    or      $18,$9,$0
    slt     $1,$9,$19
.LfromZMin:
    beql    $1,$0,.LtoXMax
    slt     $1,$20,$10
    or      $19,$9,$0
    slt     $1,$20,$10
.LtoXMax:
    beql    $1,$0,.LtoXMin
    slt     $1,$10,$21
    or      $20,$10,$0
    slt     $1,$10,$21
.LtoXMin:
    beql    $1,$0,.LtoZMax
    slt     $1,$18,$11
    or      $21,$10,$0
    slt     $1,$18,$11
.LtoZMax:
    beql    $1,$0,.LtoZMin
    slt     $1,$11,$19
    or      $18,$11,$0
    slt     $1,$11,$19
.LtoZMin:
    beql    $1,$0,.LnextPoint
    addiu   $5,$5,12
    or      $19,$11,$0
    addiu   $5,$5,12
.LnextPoint:
    slt     $1,$5,$4
    bne     $1,$0,.Lpoint
    addiu   $6,$6,12
.Lmargins:
    addiu   $21,$21,-20
    addiu   $20,$20,20
    slt     $1,$20,$21
    addiu   $19,$19,-20
    beq     $1,$0,.LorderZ
    addiu   $18,$18,20
    or      $8,$21,$0
    or      $21,$20,$0
    or      $20,$8,$0
.LorderZ:
    slt     $1,$18,$19
    beq     $1,$0,.Lblocks
    nop
    or      $8,$19,$0
    or      $19,$18,$0
    or      $18,$8,$0
.Lblocks:
    lui     $8,%hi(gLevelModel)
    lw      $8,%lo(gLevelModel)($8)
    addi    $17,$29,52
    addi    $16,$29,72
    lh      $15,26($8)
    or      $24,$0,$0
    lw      $4,8($8)
    beq     $15,$0,.Llists
    lw      $14,4($8)
.Lblock:
    lh      $2,6($4)
    lh      $3,0($4)
    addiu   $2,$2,5
    slt     $1,$2,$21
    bne     $1,$0,.LnextBlock
    addiu   $3,$3,-5
    slt     $1,$20,$3
    bnel    $1,$0,.LnextBlockNow
    addiu   $15,$15,-1
    lh      $8,10($4)
    lh      $9,4($4)
    addiu   $8,$8,5
    slt     $1,$8,$19
    bne     $1,$0,.LnextBlock
    addiu   $9,$9,-5
    slt     $1,$18,$9
    bnel    $1,$0,.LnextBlockNow
    addiu   $15,$15,-1
    or      $5,$21,$0
    or      $6,$19,$0
    or      $7,$20,$0
    jal     blockCellMask
    sw      $18,16($29)
    sh      $2,0($17)
    addiu   $24,$24,1
    addiu   $1,$0,10
    sw      $14,0($16)
    addiu   $17,$17,2
    beq     $24,$1,.Llists
    addiu   $16,$16,4
.LnextBlock:
    addiu   $15,$15,-1
.LnextBlockNow:
    addiu   $4,$4,12
    bne     $15,$0,.Lblock
    addiu   $14,$14,68
.Llists:
    beq     $24,$0,.LgatherDone
    or      $19,$0,$0
    lui     $4,%hi(gLevelModel)
    lw      $4,%lo(gLevelModel)($4)
    lui     $18,%hi(gHitList)
    lui     $25,%hi(gHitSurfaces)
    addi    $17,$29,52
    sll     $24,$24,1
    lw      $18,%lo(gHitList)($18)
    lw      $25,%lo(gHitSurfaces)($25)
    addi    $16,$29,72
    add     $24,$17,$24
    lw      $4,0($4)
.LlistBlock:
    lw      $15,0($16)
    lui     $1,0x7fff
    ori     $1,$1,0xffff
    lh      $14,0($17)
    and     $2,$15,$1
    sw      $2,0($18)
    lh      $8,32($15)
    lw      $13,12($15)
    addiu   $19,$19,1
    sll     $2,$8,3
    sll     $3,$8,2
    add     $11,$2,$3
    addiu   $18,$18,4
    addiu   $25,$25,1
    add     $11,$11,$13
    addiu   $12,$13,12
.Lbatch:
    lw      $8,8($13)
    andi    $2,$8,0x200
    bne     $2,$0,.LnextBatch
    addiu   $1,$0,-1
    bnel    $22,$1,.LbatchSurface
    lbu     $3,0($13)
    andi    $2,$8,0x100
    bnel    $2,$0,.LnextBatchNow
    addiu   $13,$13,12
    lbu     $3,0($13)
.LbatchSurface:
    addiu   $1,$0,255
    or      $10,$0,$0
    beql    $3,$1,.LbatchCells
    lh      $8,4($13)
    sll     $3,$3,3
    add     $3,$3,$4
    lb      $10,7($3)
    addiu   $1,$0,11
    beq     $10,$1,.LnextBatch
    addiu   $1,$0,2
    bne     $22,$1,.LbatchKind
    addiu   $1,$0,17
    beql    $10,$1,.LnextBatchNow
    addiu   $13,$13,12
.LbatchKind:
    beq     $22,$0,.LbatchSolid
    addiu   $1,$0,18
    beql    $10,$1,.LnextBatchNow
    addiu   $13,$13,12
.LbatchSolid:
    lh      $8,4($13)
.LbatchCells:
    lh      $9,4($12)
    lw      $6,16($15)
    lw      $7,20($15)
    sll     $9,$9,1
    sll     $2,$8,1
    sll     $3,$8,3
    add     $5,$6,$9
    add     $6,$6,$2
    add     $7,$7,$3
.Lcell:
    lh      $8,0($6)
    and     $8,$8,$14
    andi    $2,$8,0xff
    beq     $2,$0,.LnextCell
    andi    $3,$8,0xff00
    beql    $3,$0,.LnextCellNow
    addiu   $6,$6,2
    sw      $7,0($18)
    addiu   $19,$19,1
    addiu   $1,$0,500
    sb      $10,0($25)
    addiu   $18,$18,4
    beq     $19,$1,.LgatherDone
    addiu   $25,$25,1
.LnextCell:
    addiu   $6,$6,2
.LnextCellNow:
    slt     $1,$6,$5
    bne     $1,$0,.Lcell
    addiu   $7,$7,8
.LnextBatch:
    addiu   $13,$13,12
.LnextBatchNow:
    slt     $1,$13,$11
    bne     $1,$0,.Lbatch
    addiu   $12,$12,12
    addiu   $17,$17,2
    slt     $1,$17,$24
    bne     $1,$0,.LlistBlock
    addiu   $16,$16,4
.LgatherDone:
    lw      $31,48($29)
    lui     $1,%hi(gHitCount)
    sw      $19,%lo(gHitCount)($1)
    lw      $22,44($29)
    lw      $21,40($29)
    lw      $20,36($29)
    lw      $19,32($29)
    lw      $18,28($29)
    lw      $17,24($29)
    lw      $16,20($29)
    or      $2,$0,$0
    jr      $31
    addiu   $29,$29,112
.end hitListGather

/* @implements 0x800314DC us blockCellMask
   WHAT IT DOES: which eighths of a block a box touches, seen from above
   HOW: cuts the box to the block, then a bit for each eighth it overlaps
   WAITS: no
   entry: a0 the block's box or NULL, the box: a1 and a2 least x and z, a3 and 16(sp) greatest x and z;
   exit: v0 bits 0 to 7 for x, bits 8 to 15 for z */
.globl blockCellMask
.ent blockCellMask
blockCellMask:
    beq     $4,$0,.LmaskDone
    or      $2,$0,$0
    lh      $8,0($4)
    lw      $13,16($29)
    lh      $9,4($4)
    slt     $1,$7,$8
    lh      $10,6($4)
    beq     $1,$0,.LmaskXMin
    lh      $11,10($4)
    or      $7,$8,$0
.LmaskXMin:
    slt     $1,$5,$8
    beql    $1,$0,.LmaskZMax
    slt     $1,$13,$9
    or      $5,$8,$0
    slt     $1,$13,$9
.LmaskZMax:
    beql    $1,$0,.LmaskZMin
    slt     $1,$6,$9
    or      $13,$9,$0
    slt     $1,$6,$9
.LmaskZMin:
    beql    $1,$0,.LmaskXMaxHigh
    slt     $1,$10,$7
    or      $6,$9,$0
    slt     $1,$10,$7
.LmaskXMaxHigh:
    beql    $1,$0,.LmaskXMinHigh
    slt     $1,$10,$5
    or      $7,$10,$0
    slt     $1,$10,$5
.LmaskXMinHigh:
    beql    $1,$0,.LmaskZMaxHigh
    slt     $1,$11,$13
    or      $5,$10,$0
    slt     $1,$11,$13
.LmaskZMaxHigh:
    beql    $1,$0,.LmaskZMinHigh
    slt     $1,$11,$6
    or      $13,$11,$0
    slt     $1,$11,$6
.LmaskZMinHigh:
    beql    $1,$0,.LmaskX
    sub     $10,$10,$8
    or      $6,$11,$0
    sub     $10,$10,$8
.LmaskX:
    sra     $10,$10,3
    addiu   $10,$10,1
    addiu   $3,$0,1
    add     $12,$10,$8
.LmaskXCell:
    slt     $1,$12,$5
    bne     $1,$0,.LmaskXNext
    slt     $1,$7,$8
    bnel    $1,$0,.LmaskXNextNow
    sll     $3,$3,1
    or      $2,$2,$3
.LmaskXNext:
    sll     $3,$3,1
.LmaskXNextNow:
    slti    $1,$3,256
    add     $12,$12,$10
    bne     $1,$0,.LmaskXCell
    add     $8,$8,$10
    sub     $10,$11,$9
    sra     $10,$10,3
    addiu   $10,$10,1
    add     $12,$10,$9
    or      $8,$9,$0
.LmaskZCell:
    slt     $1,$12,$6
    bne     $1,$0,.LmaskZNext
    slt     $1,$13,$8
    bnel    $1,$0,.LmaskZNextNow
    sll     $3,$3,1
    or      $2,$2,$3
.LmaskZNext:
    sll     $3,$3,1
.LmaskZNextNow:
    lui     $1,0x1
    slt     $1,$3,$1
    add     $12,$12,$10
    bne     $1,$0,.LmaskZCell
    add     $8,$8,$10
.LmaskDone:
    jr      $31
    nop
.end blockCellMask

/* @implements 0x80031600 us hitListMovePoints
   WHAT IT DOES: moves points, each a ball of its own radius, out of the triangles they went through
   HOW: twice over the list for each point. First the triangles whose plane it was before and is now
   behind, where its way crosses them: out along the normal, or straight up from a floor. After a
   push the list starts again; the eleventh puts the point back where it came from. Then those it is
   just behind now, whichever way it came. Only the first pass counts as a hit.
   gHitNormal is the last plane hit, but once a steep one is met only steep ones replace it.
   The list must begin with a block: until one has come the planes are not known
   WAITS: no
   entry: a0 the old places, a1 the new ones, a2 the radii, a3 the highest surface so far of each point,
   16(sp) how many, 20(sp) where to count the hits; exit: the new places, the surfaces, the count, gHitNormal,
   gHitSteep, and in v0 a bit for each point that hit. The home of a0 at 0(sp) holds that and the next bit */
.globl hitListMovePoints
.ent hitListMovePoints
hitListMovePoints:
    addiu   $8,$0,1
    sb      $8,1($29)
    lui     $8,%hi(gHitCount)
    lw      $8,%lo(gHitCount)($8)
    lui     $1,%hi(gHitSteep)
    sb      $0,0($29)
    beq     $8,$0,.LmoveDone
    sw      $0,%lo(gHitSteep)($1)
.LmovePoint:
    or      $14,$0,$0
.LcrossAgain:
    lui     $13,%hi(gHitSurfaces)
    lui     $9,%hi(gHitList)
    lui     $8,%hi(gHitCount)
    or      $15,$0,$0
    lw      $13,%lo(gHitSurfaces)($13)
    lw      $9,%lo(gHitList)($9)
    lw      $8,%lo(gHitCount)($8)
.LcrossEntry:
    lw      $10,0($9)
    blezl   $10,.LcrossFacet
    lhu     $2,0($10)
    lui     $11,0x8000
    or      $11,$11,$10
    j       .LcrossNext
    lw      $11,24($11)
    lhu     $2,0($10)
.LcrossFacet:
    lwc1    $f8,0($5)
    lwc1    $f10,4($5)
    sll     $2,$2,4
    addu    $2,$2,$11
    lwc1    $f0,0($2)
    lwc1    $f2,4($2)
    lwc1    $f4,8($2)
    mul.s   $f8,$f8,$f0
    lwc1    $f16,8($5)
    lwc1    $f6,12($2)
    mul.s   $f10,$f10,$f2
    lui     $1,%hi(gHitBehindNow)
    mul.s   $f16,$f16,$f4
    add.s   $f8,$f8,$f10
    add.s   $f8,$f8,$f16
    add.s   $f18,$f8,$f6
    lwc1    $f8,0($6)
    sub.s   $f18,$f18,$f8
    lwc1    $f8,%lo(gHitBehindNow)($1)
    c.olt.s $f18,$f8
    bc1fl   .LcrossNextNow
    addiu   $8,$8,-1
    lwc1    $f8,0($4)
    lwc1    $f10,4($4)
    lwc1    $f16,8($4)
    mul.s   $f8,$f8,$f0
    lui     $1,%hi(gHitBehindBefore)
    mul.s   $f10,$f10,$f2
    add.s   $f8,$f8,$f10
    mul.s   $f16,$f16,$f4
    add.s   $f8,$f8,$f16
    add.s   $f16,$f8,$f6
    lwc1    $f8,0($6)
    sub.s   $f16,$f16,$f8
    lwc1    $f8,%lo(gHitBehindBefore)($1)
    c.olt.s $f16,$f8
    bc1tl   .LcrossNextNow
    addiu   $8,$8,-1
    lwc1    $f8,0($4)
    lwc1    $f10,0($5)
    sub.s   $f0,$f10,$f8
    lwc1    $f8,4($4)
    lwc1    $f10,4($5)
    sub.s   $f2,$f10,$f8
    lwc1    $f8,8($4)
    lwc1    $f10,8($5)
    sub.s   $f4,$f10,$f8
    mtc1    $0,$f10
    sub.s   $f8,$f16,$f18
    c.ueq.s $f8,$f10
    bc1t    .LcrossPlace
    nop
    div.s   $f10,$f16,$f8
.LcrossPlace:
    mul.s   $f0,$f0,$f10
    lwc1    $f6,0($4)
    lui     $1,0x4080
    mul.s   $f2,$f2,$f10
    addiu   $12,$0,3
    mul.s   $f4,$f4,$f10
    mtc1    $1,$f10
    add.s   $f0,$f6,$f0
    lwc1    $f6,4($4)
    add.s   $f2,$f6,$f2
    lwc1    $f6,8($4)
    add.s   $f4,$f6,$f4
.LcrossEdge:
    lhu     $3,2($10)
    or      $24,$0,$0
    andi    $25,$3,0x8000
    beql    $25,$0,.LcrossEdgePlane
    sll     $3,$3,4
    andi    $3,$3,0x7fff
    addiu   $24,$0,1
    sll     $3,$3,4
.LcrossEdgePlane:
    addu    $3,$3,$11
    lwc1    $f6,0($3)
    lwc1    $f8,4($3)
    mul.s   $f6,$f0,$f6
    nop
    mul.s   $f8,$f2,$f8
    add.s   $f6,$f6,$f8
    lwc1    $f8,8($3)
    mul.s   $f8,$f4,$f8
    add.s   $f6,$f6,$f8
    lwc1    $f8,12($3)
    beq     $24,$0,.LcrossEdgeSide
    add.s   $f6,$f6,$f8
    neg.s   $f6,$f6
.LcrossEdgeSide:
    c.ole.s $f6,$f10
    bc1fl   .LcrossNextNow
    addiu   $8,$8,-1
    addiu   $12,$12,-1
    bne     $12,$0,.LcrossEdge
    addiu   $10,$10,2
    lui     $1,%hi(gHitFloorY)
    lwc1    $f0,%lo(gHitFloorY)($1)
    lwc1    $f2,4($2)
    lwc1    $f4,8($2)
    c.ult.s $f2,$f0
    lwc1    $f0,0($2)
    bc1t    .LcrossSlope
    nop
    lb      $3,0($13)
    addiu   $1,$0,4
    beq     $3,$1,.LcrossSlope
    nop
    lui     $3,%hi(gHitMode)
    lw      $3,%lo(gHitMode)($3)
    bne     $3,$0,.LcrossSlope
    nop
    lwc1    $f6,0($5)
    mul.s   $f0,$f6,$f0
    lwc1    $f6,8($5)
    mul.s   $f4,$f6,$f4
    lwc1    $f6,12($2)
    add.s   $f0,$f0,$f4
    lwc1    $f4,8($5)
    add.s   $f0,$f0,$f6
    lwc1    $f6,0($6)
    sub.s   $f0,$f6,$f0
    div.s   $f2,$f0,$f2
    j       .LcrossHit
    lwc1    $f0,0($5)
.LcrossSlope:
    lui     $1,%hi(gHitSteepY)
    lwc1    $f10,%lo(gHitSteepY)($1)
    c.olt.s $f2,$f10
    bc1f    .LcrossAlong
    nop
    lui     $3,%hi(gHitMode)
    lw      $3,%lo(gHitMode)($3)
    addiu   $1,$0,2
    beq     $3,$1,.LcrossAlong
    nop
    addiu   $3,$0,1
    lui     $1,%hi(gHitSteep)
    sw      $3,%lo(gHitSteep)($1)
    lwc1    $f6,0($2)
    lui     $1,%hi(gHitNormalX)
    swc1    $f6,%lo(gHitNormalX)($1)
    lwc1    $f6,4($2)
    lui     $1,%hi(gHitNormalY)
    swc1    $f6,%lo(gHitNormalY)($1)
    lwc1    $f6,8($2)
    lui     $1,%hi(gHitNormalZ)
    swc1    $f6,%lo(gHitNormalZ)($1)
.LcrossAlong:
    mul.s   $f0,$f0,$f18
    lwc1    $f6,0($5)
    mul.s   $f2,$f2,$f18
    nop
    mul.s   $f4,$f4,$f18
    sub.s   $f0,$f6,$f0
    lwc1    $f6,4($5)
    sub.s   $f2,$f6,$f2
    lwc1    $f6,8($5)
    sub.s   $f4,$f6,$f4
.LcrossHit:
    lui     $3,%hi(gHitSteep)
    lw      $3,%lo(gHitSteep)($3)
    bnel    $3,$0,.LcrossSurface
    lb      $12,0($13)
    lwc1    $f6,0($2)
    lui     $1,%hi(gHitNormalX)
    swc1    $f6,%lo(gHitNormalX)($1)
    lwc1    $f6,4($2)
    lui     $1,%hi(gHitNormalY)
    swc1    $f6,%lo(gHitNormalY)($1)
    lwc1    $f6,8($2)
    lui     $1,%hi(gHitNormalZ)
    swc1    $f6,%lo(gHitNormalZ)($1)
    lb      $12,0($13)
.LcrossSurface:
    lb      $2,0($7)
    slt     $1,$2,$12
    beql    $1,$0,.LcrossCount
    addiu   $14,$14,1
    sb      $12,0($7)
    addiu   $14,$14,1
.LcrossCount:
    slti    $1,$14,11
    bne     $1,$0,.LcrossStore
    addiu   $15,$0,1
    or      $15,$0,$0
    lwc1    $f0,0($4)
    lwc1    $f2,4($4)
    lwc1    $f4,8($4)
.LcrossStore:
    swc1    $f0,0($5)
    swc1    $f2,4($5)
    j       .LcrossRepeat
    swc1    $f4,8($5)
.LcrossNext:
    addiu   $8,$8,-1
.LcrossNextNow:
    addiu   $13,$13,1
    bne     $8,$0,.LcrossEntry
    addiu   $9,$9,4
.LcrossRepeat:
    bne     $15,$0,.LcrossAgain
    nop
    beq     $14,$0,.LbehindStart
    lbu     $10,1($29)
    lw      $9,20($29)
    lw      $8,0($9)
    addiu   $8,$8,1
    sw      $8,0($9)
    lbu     $8,0($29)
    or      $8,$8,$10
    sb      $8,0($29)
.LbehindStart:
    sll     $10,$10,1
    sb      $10,1($29)
    or      $14,$0,$0
.LbehindAgain:
    lui     $9,%hi(gHitList)
    lui     $8,%hi(gHitCount)
    or      $15,$0,$0
    lw      $9,%lo(gHitList)($9)
    lw      $8,%lo(gHitCount)($8)
.LbehindEntry:
    lw      $10,0($9)
    blezl   $10,.LbehindFacet
    lhu     $2,0($10)
    lui     $11,0x8000
    or      $11,$11,$10
    j       .LbehindNext
    lw      $11,24($11)
    lhu     $2,0($10)
.LbehindFacet:
    lwc1    $f8,0($5)
    lwc1    $f10,4($5)
    sll     $2,$2,4
    addu    $2,$2,$11
    lwc1    $f0,0($2)
    lwc1    $f2,4($2)
    lwc1    $f4,8($2)
    mul.s   $f8,$f8,$f0
    lwc1    $f16,8($5)
    lwc1    $f6,12($2)
    mul.s   $f10,$f10,$f2
    lui     $1,%hi(gHitBehindStill)
    mul.s   $f16,$f16,$f4
    add.s   $f8,$f8,$f10
    add.s   $f8,$f8,$f16
    add.s   $f18,$f8,$f6
    lwc1    $f8,0($6)
    sub.s   $f18,$f18,$f8
    lwc1    $f8,%lo(gHitBehindStill)($1)
    c.olt.s $f18,$f8
    bc1f    .LbehindNext
    lui     $1,0x4040
    mtc1    $1,$f10
    lwc1    $f8,0($6)
    add.s   $f8,$f8,$f10
    neg.s   $f8,$f8
    c.ole.s $f18,$f8
    bc1t    .LbehindNext
    lui     $1,0x4080
    mtc1    $1,$f10
    lwc1    $f0,0($5)
    lwc1    $f2,4($5)
    lwc1    $f4,8($5)
    addiu   $12,$0,3
.LbehindEdge:
    lhu     $3,2($10)
    or      $24,$0,$0
    andi    $25,$3,0x8000
    beql    $25,$0,.LbehindEdgePlane
    sll     $3,$3,4
    andi    $3,$3,0x7fff
    addiu   $24,$0,1
    sll     $3,$3,4
.LbehindEdgePlane:
    addu    $3,$3,$11
    lwc1    $f6,0($3)
    lwc1    $f8,4($3)
    mul.s   $f6,$f0,$f6
    nop
    mul.s   $f8,$f2,$f8
    add.s   $f6,$f6,$f8
    lwc1    $f8,8($3)
    mul.s   $f8,$f4,$f8
    add.s   $f6,$f6,$f8
    lwc1    $f8,12($3)
    beq     $24,$0,.LbehindEdgeSide
    add.s   $f6,$f6,$f8
    neg.s   $f6,$f6
.LbehindEdgeSide:
    c.ole.s $f6,$f10
    bc1fl   .LbehindNextNow
    addiu   $8,$8,-1
    addiu   $12,$12,-1
    bne     $12,$0,.LbehindEdge
    addiu   $10,$10,2
    lwc1    $f0,0($2)
    lwc1    $f2,4($2)
    lwc1    $f6,0($5)
    mul.s   $f0,$f0,$f18
    lwc1    $f4,8($2)
    addiu   $14,$14,1
    mul.s   $f2,$f2,$f18
    slti    $1,$14,11
    addiu   $15,$0,1
    mul.s   $f4,$f4,$f18
    sub.s   $f0,$f6,$f0
    lwc1    $f6,4($5)
    sub.s   $f2,$f6,$f2
    lwc1    $f6,8($5)
    bne     $1,$0,.LbehindStore
    sub.s   $f4,$f6,$f4
    or      $15,$0,$0
    lwc1    $f0,0($4)
    lwc1    $f2,4($4)
    lwc1    $f4,8($4)
.LbehindStore:
    swc1    $f0,0($5)
    swc1    $f2,4($5)
    j       .LbehindRepeat
    swc1    $f4,8($5)
.LbehindNext:
    addiu   $8,$8,-1
.LbehindNextNow:
    bne     $8,$0,.LbehindEntry
    addiu   $9,$9,4
.LbehindRepeat:
    bne     $15,$0,.LbehindAgain
    nop
    lw      $8,16($29)
    addiu   $4,$4,12
    addiu   $5,$5,12
    addiu   $8,$8,-1
    addiu   $6,$6,4
    addiu   $7,$7,1
    bne     $8,$0,.LmovePoint
    sw      $8,16($29)
.LmoveDone:
    jr      $31
    lb      $2,0($29)
.end hitListMovePoints

