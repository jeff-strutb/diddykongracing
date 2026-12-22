# menuA: the menu system, title, options and save options (menu01 to menu05)

58 functions, 0x8007F900 to 0x80088938, all written in full. 35 are byte exact, 23 are not.
Files in src/menus: menusystem, menupanel, menuelements, titlescreen, optionsscreen, saveoptions,
paklist. Headers: include/menu.h (structures and shared globals), include/menucalls.h (prototypes).

Behaviour check of the 23: EQUAL 18, THIN 3, DIVERGENT 2.
- DIVERGENT audioOptionsDraw and saveOptionsDraw. Both come from menuPanelMake, which is EQUAL
  itself. Every third run makes up the program's tables; the corner numbers at 0x800E1CF0 (0 to 3 in
  the ROM) then index past u[4] and v[4] into the caller's frame. With the ROM's own tables, in a
  separate copy of the checker, both are EQUAL (445 and 604 runs, 98% of the code).
- THIN optionsLoop 73%, saveOptionsListSources 58%, pakListRead 30%. The parts never run were
  compared through the listing only: the same instructions with other registers.

Grading: diff was run twice. The second time an edit had stopped half way, so menupanel, saveoptions
and paklist were graded without their corrections, and their .diff files are out of date. They were
not graded a third time; the exact counts are from lots.py tag.

Not exact, and why
- titleInit, pakCheckInit, menuLoadText: the ROM shares one lui between neighbouring variables, as
  if the data were defined in the same file. Not reached with extern.
- menuInit: the ROM's loop over the four saves is unrolled.
- menuElementsDraw: the ROM keeps the state in a0 and loads it again after each call.
- optionsLoop: the ROM keeps the loop counter in a0 and its home, ours takes s0.
- saveOptionsAddFreeSpace: the ROM's frame is 8 bytes larger.
- The others: registers, frame sizes or order. Their causes are not known.

The game's own bugs, kept
- menuUpdate returns an unset value for a number with no menu; saveOptionsCopy and
  saveOptionsListSources do too on some paths (see their headers).

Facts for others
- MenuElement is 32 bytes and a list ends with content 0; MenuLine, SaveEntry 16; MenuSprite and
  MenuPanel 32; WindowText is what func_800C5168 returns (0x13 is how much of the colour shows).
- gMenuSaves[3] is not a save file: a controller pak's adventure is read into it.
- An error from the pak functions: low byte the code, top two bits the controller. 7 is treated as no
  pak, 2 and 9 lead to func_80075D38, 3 to func_80075DC4.
- D_80126808 and D_80126810 are two words each, not u64: menuOpen clears them word by word.
- gMenuChoice (0x800DF460) is both the options' line and the pak list's.
- D_800DFD94 is set when start is held at power on (func_8006F43C) and opens the pak list.
