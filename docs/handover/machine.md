# Handover: machine (start, controllers, ROM files, scheduler, video, RCP, crash, print, memory)

Files: `src/system/` boot, joypad, romload, sched, stackcheck, inflate, crash, print, memory;
`src/drawing/` video, framecopy, rcp, screens; `src/saves/pakrumble.c`; `include/sched.h`.
All 155 functions are written in full; 124 are byte exact.
Behaviour check of the other 31: EQUAL 25, THIN 3, NORUN 2, DIVERGENT 1.

## Behaviour
- `inflateMakeTables` DIVERGENT in one kind of made-up run. Compared line by line with the ROM the
  code does the same; the likely cause is lengths that are no valid code, where the search for the
  table above goes past the first one and reads the stack, which is laid out differently. Not proved.
- `bootIdle`, `crashSaveFault` NORUN: neither ever returns. Checked by reading only.
- `joypadInit`, `crashSaveMemory`, `printFormatList` THIN: nothing differed; parts not run were read
  (`printFormatList`: 79% ran; not all of `%e`, padding and precision).

## Not exact, and why
- `joypadResetMap`, `schedYield`, `schedRetrace` (one word): the ROM uses one `lui` for neighbouring
  bytes or both halves of a u64. That probably needs the variable defined in the same file.
- `inflateMakeTables`, `printFormatList`, `texturesDrawScaled`, `viewDrawBars`, `viewDrawWideBars`,
  `memPoolAlloc`, `memAllocAt`, `memReleaseSlot`: registers and stack homes.
- `crashPrint`: ours keeps the saved thread's address in s5, the ROM names each word.
  `crashSaveFault`, `crashSaveMemory`: how the history is indexed in the dump.
- `crashStackPointer`: the ROM's two words (`jr ra; move v0,sp`) look written by hand; ours has 4.
- `bootPan`, `videoMakeBuffer`, `schedRspDone`, `backgroundDrawTextures`, `backgroundDrawChecker`:
  2 or 3 words, order or register. The rest: one local or one register apart.

## Facts for others
- `gbi.h`: `G_RDPHALF_1` is now 0xb3 and `G_RDPHALF_2` 0xb2, as the ROM's texture rectangles have them.
  `gSPTextureRectangle` gives the right words; nothing used the two before.
- `include/sched.h`: `SchedTask` is 0x70 bytes, `Scheduler` 0x288; `schedAddClient` kind 1 hears every
  second retrace (sound), kind 2 each.
- `videoGetSize()` (0x8007A520): height << 16 | width, u32. Segment 1 is the frame buffer, 2 the depth
  buffer. A list that runs over ten retraces is given up: `rcpWait` gives 8, the buffers are not swapped.
- ROM files: table at ROM 0xECB60 (count, starts, end), files from 0xECC30. Packed files begin with
  the unpacked size, lowest byte first, then one byte, then deflate blocks.
- `joypadRead` bits: 0-1 load records, 2 load file (number in bits 8-9), 3 load all, 4-5 write records,
  6 write file, 7 erase file (number in bits 10-11), 8 load options, 9 write options.
- The original's bugs kept: `%g` takes no value; second row of background textures at 4 times the
  screen's size; `rcpStart2` goes round 3 tasks of 2; `crashPrint` page 3 reads 64 bytes too far.
