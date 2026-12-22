/* stackpointer.s: the caller's stack pointer, for the crash screen. crash.c has the same in C.
 * @cflags -O2 -mips3 -32
 */
.set noreorder
.set noat

.text

/* @implements 0x800B7D10 us crashStackPointer
   WHAT IT DOES: the caller's stack pointer
   HOW: hands it over; a C function would take a frame of its own first
   WAITS: no
   entry: nothing; exit: the pointer; its caller's return address lies 20 bytes on */
.globl crashStackPointer
.ent crashStackPointer
crashStackPointer:
    jr      $31
    or      $2,$29,$0
.end crashStackPointer
