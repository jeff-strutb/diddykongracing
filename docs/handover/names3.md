# names3: names for the menus, the paks and the loading of scenes

197 placeholders in build/names/three.txt, 196 named: 182 in config/us/symbols.d/names3.csv and
14 in config/us/fields.d/names3.csv.

Left: `gho_3` of GhostHeader. ghostPack writes 0 there and nothing reads it.

How the lists were read: the texts are file 8 of the ROM, the pictures file 18 and file 4. Both were
unpacked, so a sign or a message is named after what it says or shows.

Written, never read, so named only by where they are: gSelectUnused, gMenuUnused, gMenuUnusedValue,
gMenuUnusedByte, gCastUnused, gCreditsUnused, gTextboxUnused, random1 to random3 and inUse.

Doubtful
- gTrackUnusedWidth, gTrackUnusedHeight: 64 and 32 are the size of a piece of a track's frame, nothing more.
- gMenuObjectsKeepFrame, gMenuSpriteDrawFlags: nothing sets them; named by what a value would do.
- typeValue1 to typeValue4 of MenuElement: their meaning changes with the element's type. A union would be better.
- gPortraitKrunch and the others: the face is from the picture, the name from the texts of gCastNames.
- gGhostPanelWorld1 to 5: by their place in gGhostPanels.

Not variables of their own: D_801267E8 is gMenuButtons[4], D_80126838 is gMenuStickNewY[4] and
D_80126810 is gMenuVoices[2] and [3]. The names say so (All, Last). Using the arrays would be better.

SDK names are given where the calls, arguments and serial commands show the function: osPfs, osEeprom,
the two pak block calls, the address checksum, bcmp, and the two variables they share.
