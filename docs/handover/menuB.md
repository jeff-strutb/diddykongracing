# menuB: lots menu06 to menu10

57 functions, 0x800890AC to 0x80092E94, all written, none cut short; 39 are exact. Files in
`src/menus`, shared parts in `include/menuselect.h`, names in `config/us/symbols.d/menuB.csv`.

| File | Functions | Exact | Not exact |
|---|---|---|---|
| paklistinput.c | 2 | 1 | pakListLoop |
| magiccodes.c | 10 | 5 | magicCodesDraw, magicCodesLoop, magicListDraw, magicListLoop, romChecksumPrint |
| characterselect.c | 12 | 10 | selectDraw, selectLoop |
| gameselect.c, menushared.c | 10 | 10 | |
| fileselect.c | 8 | 6 | fileSelectDraw, fileSelectLoop |
| trackselect.c | 10 | 5 | trackSelectInit, trackBackgroundDraw, trackPanelDraw, trackPanelsDraw, trackSelectInput |
| tracksetup.c | 5 | 2 | trackSetUpDraw, trackSetUpInput, trackEntryInit |

Behaviour check on the 18 not exact: 16 EQUAL, 2 THIN, no DIVERGENT. THIN: pakListLoop (84 %) and
romChecksumPrint (82 %); their parts never reached were read again against the listing and agree.
No difference is known.

What keeps the 18 from exact, as of the second grade:
- one compare with its sides swapped: selectDraw (0xE0), trackPanelDraw (0xC4)
- one address made three instructions late: magicListDraw, magicListLoop
- frame 8 bytes too big, nothing else: trackEntryInit (one local too many)
- registers and temporaries: trackSetUpInput, trackSelectInput, trackBackgroundDraw
- selectLoop: order of two loads, and the ROM sets the result 0 on more of the ways out
- romChecksumPrint: the ROM keeps the sum in a register through the inner loop, ours stores each step
- trackSelectInit: ours unrolls the loop that counts a world's won tracks, the ROM does not
- trackPanelsDraw: ours keeps `row + 1` in the frame over the inner loop
- magicCodesDraw, magicCodesLoop, pakListLoop, fileSelectDraw, fileSelectLoop, trackSetUpDraw: frame
  size, which values get saved registers, and a few instructions

Facts for other areas
- func_800C7458 returns s32 (0: nothing to show); `menuscreens.h` declares it void.
- gst_50 of GameState is the player's name, packed; nameUnpack takes it apart.
- gTrackGrid holds a row for each world: four tracks, the trophy race, the challenge; -1 is not open.
- gMenuButtons, gMenuStickNewX and gMenuStickNewY have five entries: four players, then all together.
- gTrackBackBuffer is the half of the track select's background in use; gTrackBuffer is another thing.
- gTrackRaces counts 0, 1, 2 for 2, 4, 6 races; gTrackTimeTrial is for one player only.
