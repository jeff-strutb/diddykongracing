/* inflateblock.s: one block of deflated data. inflateblock.c has the same in C. The bits not used yet stay in
 * a register while a function runs, how many in another and the packed bytes' address in a third.
 * @cflags -O2 -mips3 -32
 */
.set noreorder
.set noat

.text

/* @implements 0x800C68C0 us inflateBlock
   WHAT IT DOES: unpacks the next block
   HOW: one bit says whether it is the last, two its kind; kind 3, which means nothing, counts as stored
   WAITS: no
   entry: the gInflate globals; exit: v0 1 when more blocks follow, 0 after the last */
.globl inflateBlock
.ent inflateBlock
inflateBlock:
    lui     $11,%hi(gInflateBitCount)
    lw      $11,%lo(gInflateBitCount)($11)
    lui     $1,%hi(gInflatePoolUsed)
    sw      $0,%lo(gInflatePoolUsed)($1)
    addiu   $8,$0,1
    addiu   $29,$29,-32
    lui     $12,%hi(gInflateIn)
    lui     $10,%hi(gInflateBits)
    sltu    $1,$11,$8
    sw      $31,28($29)
    sw      $16,24($29)
    lw      $12,%lo(gInflateIn)($12)
    beq     $1,$0,.LblockLast
    lw      $10,%lo(gInflateBits)($10)
.LblockLastByte:
    lbu     $2,0($12)
    addiu   $12,$12,1
    sllv    $2,$2,$11
    addiu   $11,$11,8
    slt     $1,$11,$8
    bne     $1,$0,.LblockLastByte
    or      $10,$10,$2
.LblockLast:
    andi    $16,$10,0x1
    srlv    $10,$10,$8
    sub     $11,$11,$8
    addiu   $8,$0,2
    sltu    $1,$11,$8
    beq     $1,$0,.LblockKind
    nop
.LblockKindByte:
    lbu     $2,0($12)
    addiu   $12,$12,1
    sllv    $2,$2,$11
    addiu   $11,$11,8
    slt     $1,$11,$8
    bne     $1,$0,.LblockKindByte
    or      $10,$10,$2
.LblockKind:
    lui     $1,%hi(gInflateIn)
    andi    $9,$10,0x3
    sw      $12,%lo(gInflateIn)($1)
    srlv    $10,$10,$8
    lui     $1,%hi(gInflateBits)
    sw      $10,%lo(gInflateBits)($1)
    sub     $11,$11,$8
    lui     $1,%hi(gInflateBitCount)
    sw      $11,%lo(gInflateBitCount)($1)
    addiu   $1,$0,2
    beq     $9,$1,.LblockDynamic
    addiu   $1,$0,1
    beq     $9,$1,.LblockFixed
    nop
    jal     inflateStored
    nop
    j       .LblockDone
    nop
.LblockFixed:
    jal     inflateFixed
    nop
    j       .LblockDone
    nop
.LblockDynamic:
    jal     inflateDynamic
    nop
.LblockDone:
    lw      $31,28($29)
    addiu   $2,$0,1
    sub     $2,$2,$16
    lw      $16,24($29)
    jr      $31
    addiu   $29,$29,32
.end inflateBlock

/* @implements 0x800C69C4 us inflateDynamic
   WHAT IT DOES: unpacks a block that brings its own codes
   HOW: reads the lengths of the codes that pack the code lengths, unpacks those with them, makes the
   two tables and decodes. Nothing is checked: a run past the last length writes on without end
   WAITS: no
   entry: the gInflate globals; exit: the unpacked bytes, the globals after the block */
.globl inflateDynamic
.ent inflateDynamic
inflateDynamic:
    addiu   $29,$29,-1344
    sw      $19,40($29)
    lui     $19,%hi(gInflateBitCount)
    lw      $19,%lo(gInflateBitCount)($19)
    sw      $20,44($29)
    sw      $18,36($29)
    addiu   $8,$0,5
    lui     $20,%hi(gInflateIn)
    lui     $18,%hi(gInflateBits)
    sltu    $1,$19,$8
    sw      $31,48($29)
    sw      $17,32($29)
    sw      $16,28($29)
    lw      $20,%lo(gInflateIn)($20)
    beq     $1,$0,.LdynLiterals
    lw      $18,%lo(gInflateBits)($18)
.LdynLiteralsByte:
    lbu     $2,0($20)
    addiu   $20,$20,1
    sllv    $2,$2,$19
    addiu   $19,$19,8
    slt     $1,$19,$8
    bne     $1,$0,.LdynLiteralsByte
    or      $18,$18,$2
.LdynLiterals:
    sub     $19,$19,$8
    andi    $17,$18,0x1f
    sltu    $1,$19,$8
    addiu   $17,$17,257
    beq     $1,$0,.LdynDistances
    srlv    $18,$18,$8
.LdynDistancesByte:
    lbu     $2,0($20)
    addiu   $20,$20,1
    sllv    $2,$2,$19
    addiu   $19,$19,8
    slt     $1,$19,$8
    bne     $1,$0,.LdynDistancesByte
    or      $18,$18,$2
.LdynDistances:
    andi    $16,$18,0x1f
    srlv    $18,$18,$8
    sub     $19,$19,$8
    addiu   $8,$0,4
    sltu    $1,$19,$8
    beq     $1,$0,.LdynGiven
    addiu   $16,$16,1
.LdynGivenByte:
    lbu     $2,0($20)
    addiu   $20,$20,1
    sllv    $2,$2,$19
    addiu   $19,$19,8
    slt     $1,$19,$8
    bne     $1,$0,.LdynGivenByte
    or      $18,$18,$2
.LdynGiven:
    andi    $10,$18,0xf
    addiu   $10,$10,4
    lui     $25,%hi(gInflateOrder)
    srlv    $18,$18,$8
    sub     $19,$19,$8
    or      $9,$0,$10
    addiu   $25,$25,%lo(gInflateOrder)
    beq     $10,$0,.LdynAbsent
    addi    $15,$29,68
.LdynPresent:
    addiu   $8,$0,3
    sltu    $1,$19,$8
    beql    $1,$0,.LdynPresentStore
    lbu     $3,0($25)
.LdynPresentByte:
    lbu     $2,0($20)
    addiu   $20,$20,1
    sllv    $2,$2,$19
    addiu   $19,$19,8
    slt     $1,$19,$8
    bne     $1,$0,.LdynPresentByte
    or      $18,$18,$2
    lbu     $3,0($25)
.LdynPresentStore:
    andi    $2,$18,0x7
    addiu   $10,$10,-1
    sll     $3,$3,2
    addu    $3,$3,$15
    sw      $2,0($3)
    srlv    $18,$18,$8
    sub     $19,$19,$8
    bne     $10,$0,.LdynPresent
    addiu   $25,$25,1
    sltiu   $1,$9,19
    beql    $1,$0,.LdynFirstTable
    addiu   $13,$0,7
.LdynAbsent:
    lbu     $3,0($25)
    addiu   $9,$9,1
    slti    $1,$9,19
    sll     $3,$3,2
    addu    $3,$3,$15
    sw      $0,0($3)
    bne     $1,$0,.LdynAbsent
    addiu   $25,$25,1
    addiu   $13,$0,7
.LdynFirstTable:
    addi    $8,$29,52
    addi    $9,$29,56
    sw      $13,56($29)
    addi    $4,$29,68
    addiu   $5,$0,19
    addiu   $6,$0,19
    addiu   $7,$0,0
    sw      $0,16($29)
    sw      $8,20($29)
    jal     inflateMakeTables
    sw      $9,24($29)
    addi    $9,$29,56
    lw      $13,0($9)
    lui     $2,%hi(gInflateMasks)
    addiu   $2,$2,%lo(gInflateMasks)
    sll     $3,$13,1
    addi    $8,$29,52
    add     $2,$2,$3
    lw      $14,0($8)
    add     $25,$17,$16
    lh      $24,0($2)
    addi    $15,$29,68
    addiu   $10,$0,0
.LdynLength:
    beq     $25,$0,.LdynTables
    sltu    $1,$19,$13
    beql    $1,$0,.LdynLengthCode
    and     $2,$18,$24
.LdynLengthByte:
    lbu     $2,0($20)
    addiu   $20,$20,1
    sllv    $2,$2,$19
    addiu   $19,$19,8
    slt     $1,$19,$13
    bne     $1,$0,.LdynLengthByte
    or      $18,$18,$2
    and     $2,$18,$24
.LdynLengthCode:
    sll     $2,$2,3
    addu    $9,$14,$2
    lhu     $8,4($9)
    lbu     $2,1($9)
    slti    $1,$8,16
    srlv    $18,$18,$2
    bne     $1,$0,.LdynPlain
    sub     $19,$19,$2
    addiu   $1,$0,16
    beq     $8,$1,.LdynRepeat
    addiu   $1,$0,17
    beql    $8,$1,.LdynFewZeros
    addiu   $8,$0,3
    addiu   $8,$0,7
    sltu    $1,$19,$8
    beql    $1,$0,.LdynManyZerosCount
    andi    $9,$18,0x7f
.LdynManyZerosByte:
    lbu     $2,0($20)
    addiu   $20,$20,1
    sllv    $2,$2,$19
    addiu   $19,$19,8
    slt     $1,$19,$8
    bne     $1,$0,.LdynManyZerosByte
    or      $18,$18,$2
    andi    $9,$18,0x7f
.LdynManyZerosCount:
    addiu   $9,$9,11
    srlv    $18,$18,$8
    sub     $19,$19,$8
    subu    $25,$25,$9
.LdynManyZerosStore:
    addiu   $9,$9,-1
    sw      $0,0($15)
    bne     $9,$0,.LdynManyZerosStore
    addiu   $15,$15,4
    j       .LdynLength
    addiu   $10,$0,0
.LdynPlain:
    sw      $8,0($15)
    addiu   $15,$15,4
    addiu   $25,$25,-1
    j       .LdynLength
    or      $10,$0,$8
.LdynRepeat:
    addiu   $8,$0,2
    sltu    $1,$19,$8
    beql    $1,$0,.LdynRepeatCount
    andi    $9,$18,0x3
.LdynRepeatByte:
    lbu     $2,0($20)
    addiu   $20,$20,1
    sllv    $2,$2,$19
    addiu   $19,$19,8
    slt     $1,$19,$8
    bne     $1,$0,.LdynRepeatByte
    or      $18,$18,$2
    andi    $9,$18,0x3
.LdynRepeatCount:
    addi    $9,$9,3
    srlv    $18,$18,$8
    sub     $19,$19,$8
    subu    $25,$25,$9
.LdynRepeatStore:
    addiu   $9,$9,-1
    sw      $10,0($15)
    bne     $9,$0,.LdynRepeatStore
    addiu   $15,$15,4
    j       .LdynLength
    nop
    addiu   $8,$0,3
.LdynFewZeros:
    sltu    $1,$19,$8
    beql    $1,$0,.LdynFewZerosCount
    andi    $9,$18,0x7
.LdynFewZerosByte:
    lbu     $2,0($20)
    addiu   $20,$20,1
    sllv    $2,$2,$19
    addiu   $19,$19,8
    slt     $1,$19,$8
    bne     $1,$0,.LdynFewZerosByte
    or      $18,$18,$2
    andi    $9,$18,0x7
.LdynFewZerosCount:
    addi    $9,$9,3
    srlv    $18,$18,$8
    sub     $19,$19,$8
    subu    $25,$25,$9
.LdynFewZerosStore:
    addiu   $9,$9,-1
    sw      $0,0($15)
    bne     $9,$0,.LdynFewZerosStore
    addiu   $15,$15,4
    j       .LdynLength
    addiu   $10,$0,0
.LdynTables:
    lui     $1,%hi(gInflateIn)
    sw      $20,%lo(gInflateIn)($1)
    lui     $1,%hi(gInflateBits)
    addiu   $8,$0,9
    sw      $18,%lo(gInflateBits)($1)
    sw      $8,56($29)
    lui     $2,%hi(gInflateLengthExtras)
    lui     $1,%hi(gInflateBitCount)
    lui     $7,%hi(gInflateLengthBases)
    addiu   $2,$2,%lo(gInflateLengthExtras)
    addi    $3,$29,52
    addi    $8,$29,56
    sw      $19,%lo(gInflateBitCount)($1)
    addi    $4,$29,68
    or      $5,$0,$17
    addiu   $6,$0,257
    addiu   $7,$7,%lo(gInflateLengthBases)
    sw      $2,16($29)
    sw      $3,20($29)
    jal     inflateMakeTables
    sw      $8,24($29)
    addi    $4,$29,68
    sll     $2,$17,2
    addiu   $8,$0,6
    addu    $4,$4,$2
    sw      $8,64($29)
    lui     $2,%hi(gInflateDistanceExtras)
    lui     $7,%hi(gInflateDistanceBases)
    addiu   $2,$2,%lo(gInflateDistanceExtras)
    addi    $3,$29,60
    addi    $8,$29,64
    or      $5,$0,$16
    addiu   $6,$0,0
    addiu   $7,$7,%lo(gInflateDistanceBases)
    sw      $2,16($29)
    sw      $3,20($29)
    jal     inflateMakeTables
    sw      $8,24($29)
    lw      $4,52($29)
    lw      $5,60($29)
    lw      $6,56($29)
    jal     inflateCodes
    lw      $7,64($29)
    lw      $31,48($29)
    lw      $20,44($29)
    lw      $19,40($29)
    lw      $18,36($29)
    lw      $17,32($29)
    lw      $16,28($29)
    jr      $31
    addiu   $29,$29,1344
.end inflateDynamic

/* @implements 0x800C6DDC us inflateFixed
   WHAT IT DOES: unpacks a block with the codes that are the same for all
   HOW: makes their lengths, the two tables, and decodes.
   BUG: the sizes wanted for the first tables, 7 and 5 bits, are stored in other places of the stack
   than those handed over, so whatever the stack held decides; any size decodes rightly
   WAITS: no
   entry: the gInflate globals; exit: the unpacked bytes, the globals after the block */
.globl inflateFixed
.ent inflateFixed
inflateFixed:
    addiu   $29,$29,-1328
    sw      $31,28($29)
    addi    $11,$29,68
    addiu   $8,$0,36
    addiu   $9,$0,8
.LfixedEights:
    addiu   $8,$8,-1
    sw      $9,0($11)
    sw      $9,4($11)
    sw      $9,8($11)
    sw      $9,12($11)
    bne     $8,$0,.LfixedEights
    addiu   $11,$11,16
    addiu   $8,$0,28
    addiu   $9,$0,9
.LfixedNines:
    addiu   $8,$8,-1
    sw      $9,0($11)
    sw      $9,4($11)
    sw      $9,8($11)
    sw      $9,12($11)
    bne     $8,$0,.LfixedNines
    addiu   $11,$11,16
    addiu   $8,$0,6
    addiu   $9,$0,7
.LfixedSevens:
    addiu   $8,$8,-1
    sw      $9,0($11)
    sw      $9,4($11)
    sw      $9,8($11)
    sw      $9,12($11)
    bne     $8,$0,.LfixedSevens
    addiu   $11,$11,16
    addiu   $9,$0,8
    sw      $9,0($11)
    sw      $9,4($11)
    sw      $9,8($11)
    sw      $9,12($11)
    sw      $9,16($11)
    sw      $9,20($11)
    sw      $9,24($11)
    sw      $9,28($11)
    addiu   $8,$0,7
    sw      $8,56($29)
    lui     $2,%hi(gInflateLengthExtras)
    lui     $7,%hi(gInflateLengthBases)
    addiu   $2,$2,%lo(gInflateLengthExtras)
    addi    $3,$29,32
    addi    $8,$29,36
    addi    $4,$29,68
    addiu   $5,$0,288
    addiu   $6,$0,257
    addiu   $7,$7,%lo(gInflateLengthBases)
    sw      $2,16($29)
    sw      $3,20($29)
    jal     inflateMakeTables
    sw      $8,24($29)
    addi    $11,$29,68
    addiu   $8,$0,10
    addiu   $9,$0,5
.LfixedFives:
    addiu   $8,$8,-1
    sw      $9,0($11)
    sw      $9,4($11)
    sw      $9,8($11)
    bne     $8,$0,.LfixedFives
    addiu   $11,$11,12
    lui     $2,%hi(gInflateDistanceExtras)
    lui     $7,%hi(gInflateDistanceBases)
    addiu   $2,$2,%lo(gInflateDistanceExtras)
    addi    $3,$29,40
    addi    $8,$29,44
    sw      $9,64($29)
    addi    $4,$29,68
    addiu   $5,$0,30
    addiu   $6,$0,0
    addiu   $7,$7,%lo(gInflateDistanceBases)
    sw      $2,16($29)
    sw      $3,20($29)
    jal     inflateMakeTables
    sw      $8,24($29)
    lw      $4,32($29)
    lw      $5,40($29)
    lw      $6,36($29)
    jal     inflateCodes
    lw      $7,44($29)
    lw      $31,28($29)
    addiu   $29,$29,1328
    jr      $31
    nop
.end inflateFixed

/* @implements 0x800C6F34 us inflateStored
   WHAT IT DOES: copies a block that is not packed
   HOW: drops the bits up to the next whole byte, reads the length and, unchecked, its complement; copies
   one to three bytes, then four to a turn. BUG: a block of length 0 would copy without end
   WAITS: no
   entry: the gInflate globals; exit: the bytes, the globals after the block */
.globl inflateStored
.ent inflateStored
inflateStored:
    lui     $13,%hi(gInflateBitCount)
    lw      $13,%lo(gInflateBitCount)($13)
    lui     $12,%hi(gInflateBits)
    lw      $12,%lo(gInflateBits)($12)
    andi    $8,$13,0x7
    sub     $13,$13,$8
    srlv    $12,$12,$8
    addiu   $8,$0,16
    lui     $15,%hi(gInflateIn)
    lui     $14,%hi(gInflateOut)
    sltu    $1,$13,$8
    lw      $15,%lo(gInflateIn)($15)
    beq     $1,$0,.LstoredLength
    lw      $14,%lo(gInflateOut)($14)
.LstoredLengthByte:
    lbu     $2,0($15)
    addiu   $15,$15,1
    sllv    $2,$2,$13
    addiu   $13,$13,8
    slt     $1,$13,$8
    bne     $1,$0,.LstoredLengthByte
    or      $12,$12,$2
.LstoredLength:
    sub     $13,$13,$8
    andi    $9,$12,0xffff
    sltu    $1,$13,$8
    beq     $1,$0,.LstoredCopy
    srlv    $12,$12,$8
.LstoredCheckByte:
    lbu     $2,0($15)
    addiu   $15,$15,1
    sllv    $2,$2,$13
    addiu   $13,$13,8
    slt     $1,$13,$8
    bne     $1,$0,.LstoredCheckByte
    or      $12,$12,$2
.LstoredCopy:
    andi    $2,$9,0x3
    srlv    $12,$12,$8
    beq     $2,$0,.LstoredFour
    sub     $13,$13,$8
    sub     $9,$9,$2
.LstoredOne:
    lbu     $10,0($15)
    addi    $2,$2,-1
    addi    $15,$15,1
    addi    $14,$14,1
    bne     $2,$0,.LstoredOne
    sb      $10,-1($14)
    beq     $9,$0,.LstoredDone
    nop
.LstoredFour:
    lbu     $2,0($15)
    addiu   $9,$9,-4
    addiu   $15,$15,4
    sb      $2,0($14)
    lbu     $3,-3($15)
    addiu   $14,$14,4
    sb      $3,-3($14)
    lbu     $10,-2($15)
    sb      $10,-2($14)
    lbu     $11,-1($15)
    bne     $9,$0,.LstoredFour
    sb      $11,-1($14)
.LstoredDone:
    lui     $1,%hi(gInflateIn)
    sw      $15,%lo(gInflateIn)($1)
    lui     $1,%hi(gInflateOut)
    sw      $14,%lo(gInflateOut)($1)
    lui     $1,%hi(gInflateBits)
    sw      $12,%lo(gInflateBits)($1)
    lui     $1,%hi(gInflateBitCount)
    jr      $31
    sw      $13,%lo(gInflateBitCount)($1)
.end inflateStored

/* @implements 0x800C7040 us inflateCodes
   WHAT IT DOES: decodes until the block ends
   HOW: a code is a byte, the end, or a length; after a length comes the code of a distance, and that
   many bytes are copied from so far back, first one to three, then four to a turn, each byte loaded after the
   one before is stored, so they may overlap. A code longer than the first table's bits is looked up again in
   the table its entry leads to
   WAITS: no
   entry: a0 the table of the lengths, a1 of the distances, a2 and a3 the bits of their first tables; exit:
   the unpacked bytes, the globals after the block. s2 the packed bytes, s1 the unpacked ones, t9 the bits,
   s0 how many */
.globl inflateCodes
.ent inflateCodes
inflateCodes:
    addiu   $29,$29,-16
    lui     $11,%hi(gInflateMasks)
    sw      $18,8($29)
    sw      $17,4($29)
    sw      $16,0($29)
    addiu   $11,$11,%lo(gInflateMasks)
    sll     $2,$6,1
    sll     $8,$7,1
    lui     $18,%hi(gInflateIn)
    lui     $17,%hi(gInflateOut)
    lui     $25,%hi(gInflateBits)
    lui     $16,%hi(gInflateBitCount)
    addu    $3,$11,$2
    addu    $9,$11,$8
    lw      $18,%lo(gInflateIn)($18)
    lw      $17,%lo(gInflateOut)($17)
    lw      $25,%lo(gInflateBits)($25)
    lw      $16,%lo(gInflateBitCount)($16)
    lhu     $13,0($3)
    lhu     $12,0($9)
.LcodesNext:
    sltu    $1,$16,$6
.LcodesNextNow:
    beql    $1,$0,.LcodesLookup
    and     $2,$25,$13
.LcodesByte:
    lbu     $2,0($18)
    addiu   $18,$18,1
    sllv    $2,$2,$16
    addiu   $16,$16,8
    slt     $1,$16,$6
    bne     $1,$0,.LcodesByte
    or      $25,$25,$2
    and     $2,$25,$13
.LcodesLookup:
    sll     $2,$2,3
    addu    $15,$4,$2
    lbu     $24,0($15)
    slti    $1,$24,17
    bnel    $1,$0,.LcodesFound
    lbu     $2,1($15)
    lb      $3,1($15)
.LcodesDeeper:
    addi    $24,$24,-16
    sub     $16,$16,$3
    sltu    $1,$16,$24
    beq     $1,$0,.LcodesDeeperLookup
    srlv    $25,$25,$3
.LcodesDeeperByte:
    lbu     $2,0($18)
    addiu   $18,$18,1
    sllv    $2,$2,$16
    addiu   $16,$16,8
    slt     $1,$16,$24
    bne     $1,$0,.LcodesDeeperByte
    or      $25,$25,$2
.LcodesDeeperLookup:
    sll     $2,$24,1
    addu    $2,$2,$11
    lhu     $9,0($2)
    lw      $8,4($15)
    and     $9,$9,$25
    sll     $9,$9,3
    add     $15,$8,$9
    lbu     $24,0($15)
    sltiu   $1,$24,17
    beql    $1,$0,.LcodesDeeper
    lb      $3,1($15)
    lbu     $2,1($15)
.LcodesFound:
    addiu   $1,$0,16
    srlv    $25,$25,$2
    bne     $24,$1,.LcodesNotByte
    sub     $16,$16,$2
    lhu     $2,4($15)
    addiu   $17,$17,1
    j       .LcodesNext
    sb      $2,-1($17)
.LcodesNotByte:
    addiu   $1,$0,15
    beq     $24,$1,.LcodesDone
    sltu    $1,$16,$24
    beql    $1,$0,.LcodesLength
    sll     $2,$24,1
.LcodesLengthByte:
    lbu     $2,0($18)
    addiu   $18,$18,1
    sllv    $2,$2,$16
    addiu   $16,$16,8
    slt     $1,$16,$24
    bne     $1,$0,.LcodesLengthByte
    or      $25,$25,$2
    sll     $2,$24,1
.LcodesLength:
    addu    $2,$2,$11
    lhu     $9,0($2)
    lhu     $8,4($15)
    sub     $16,$16,$24
    sltu    $1,$16,$7
    and     $9,$9,$25
    srlv    $25,$25,$24
    beq     $1,$0,.LcodesDistance
    addu    $14,$8,$9
.LcodesDistanceByte:
    lbu     $2,0($18)
    addiu   $18,$18,1
    sllv    $2,$2,$16
    addiu   $16,$16,8
    slt     $1,$16,$7
    bne     $1,$0,.LcodesDistanceByte
    or      $25,$25,$2
.LcodesDistance:
    and     $2,$12,$25
    sll     $2,$2,3
    addu    $15,$5,$2
    lbu     $24,0($15)
    slti    $1,$24,17
    bnel    $1,$0,.LcodesDistanceFound
    lbu     $2,1($15)
    lbu     $8,1($15)
.LcodesDistanceDeeper:
    addi    $24,$24,-16
    sub     $16,$16,$8
    sltu    $1,$16,$24
    beq     $1,$0,.LcodesDistanceDeeperLookup
    srlv    $25,$25,$8
.LcodesDistanceDeeperByte:
    lbu     $2,0($18)
    addiu   $18,$18,1
    sllv    $2,$2,$16
    addiu   $16,$16,8
    slt     $1,$16,$24
    bne     $1,$0,.LcodesDistanceDeeperByte
    or      $25,$25,$2
.LcodesDistanceDeeperLookup:
    sll     $2,$24,1
    addu    $2,$2,$11
    lhu     $9,0($2)
    lw      $8,4($15)
    and     $9,$9,$25
    sll     $9,$9,3
    addu    $15,$8,$9
    lbu     $24,0($15)
    sltiu   $1,$24,17
    beql    $1,$0,.LcodesDistanceDeeper
    lbu     $8,1($15)
    lbu     $2,1($15)
.LcodesDistanceFound:
    sub     $16,$16,$2
    sltu    $1,$16,$24
    beq     $1,$0,.LcodesCopy
    srlv    $25,$25,$2
.LcodesExtraByte:
    lbu     $2,0($18)
    addiu   $18,$18,1
    sllv    $2,$2,$16
    addiu   $16,$16,8
    slt     $1,$16,$24
    bne     $1,$0,.LcodesExtraByte
    or      $25,$25,$2
.LcodesCopy:
    sll     $2,$24,1
    addu    $2,$2,$11
    lhu     $9,0($2)
    lhu     $3,4($15)
    andi    $2,$14,0x3
    and     $9,$9,$25
    sub     $8,$17,$3
    sub     $8,$8,$9
    srlv    $25,$25,$24
    beq     $2,$0,.LcodesCopyFour
    sub     $16,$16,$24
    sub     $14,$14,$2
.LcodesCopyOne:
    lbu     $10,0($8)
    addi    $2,$2,-1
    addi    $8,$8,1
    addi    $17,$17,1
    bne     $2,$0,.LcodesCopyOne
    sb      $10,-1($17)
    beql    $14,$0,.LcodesNextNow
    sltu    $1,$16,$6
.LcodesCopyFour:
    lbu     $2,0($8)
    addiu   $14,$14,-4
    addiu   $8,$8,4
    sb      $2,0($17)
    lbu     $3,-3($8)
    addiu   $17,$17,4
    sb      $3,-3($17)
    lbu     $9,-2($8)
    sb      $9,-2($17)
    lbu     $10,-1($8)
    bne     $14,$0,.LcodesCopyFour
    sb      $10,-1($17)
    j       .LcodesNext
    nop
.LcodesDone:
    lui     $1,%hi(gInflateIn)
    sw      $18,%lo(gInflateIn)($1)
    lui     $1,%hi(gInflateOut)
    sw      $17,%lo(gInflateOut)($1)
    lui     $1,%hi(gInflateBits)
    sw      $25,%lo(gInflateBits)($1)
    lui     $1,%hi(gInflateBitCount)
    sw      $16,%lo(gInflateBitCount)($1)
    lw      $18,8($29)
    lw      $17,4($29)
    lw      $16,0($29)
    jr      $31
    addiu   $29,$29,16
.end inflateCodes

