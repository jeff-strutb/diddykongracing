# Second pass, group P04

376 of 378 functions are exact (361 before). Not exact:
- main:0202BDD4 groundFind, 9 of 70, EQUAL: the ROM sets the result before the store and keeps the land height in r1, ours in r0. About 30 forms tried.
- main:0200DB0C assetPackRead, 11 of 176, THIN (78% ran, no run differed): registers and order of the sums for the place of the sizes. What never runs is behind the `bkpt` that stops the game when the files do not fit; the listing is the same there.

All functions in asm are the compiler's 28 byte thunks. No func_, D_ or vt_ name and no field read by its offset is left in the sources.

## To mend in a tool
- equiv.py calls 51 functions of this group DIVERGENT that are exact in grade.py, all in netFriends.cpp, downloadplay.cpp and assets.cpp. These files define gInet, gDownload and gAssetFile themselves, and `target` in `linked` lays such data at a place of its own, not at the ROM's. grade.py has the place in own_tables. With these lines before the `lay(lay_)` for data, a copy of the tool gave EXACT 376, EQUAL 1, THIN 1:
  `w = grade.own_tables(obj, own).get(lay_)`, then `if w and w[0] and not w[2]: return w[1] + y['value'] + add`
- build/ds/equiv/results.csv holds the 51 wrong rows until then.

## Facts
- A global that a source defines itself gives a pool word for each field; as an extern the compiler adds to one base. Define only what the ROM shows so: gAssets and gAssetExtras must stay extern in assets.cpp.
- A global with virtual functions makes its table in that file. A function of its own first in the struct (`virtual s32 getKind();`) stops that (DownloadDriver in downloadplay.cpp).
- The width of a parameter or a local moves spills: s16 in assetExtrasAdd, _Bool in touchObjectCheck, s32 in racerStart.
- `do { if (..) break; ..; x = TRUE; } while (0);` is the ROM's form of the tests in netFriends.cpp (level 2).
- Where a struct is copied whole (NetUser), its last values must be fields and not a u8 gap: the copy goes by them.
- ARM code: `if (p != NULL)` with the longer branch first gives a jump, the other order gives instructions on a condition.
- mapAdd takes s32 for picture and palette (courseobject.h had s16).
- racercore.h called 586 wallWheels: it is a bit for each wheel over water, now waterWheels.
- Names that say only what is seen: cleared, unread, one, lowerSpeed (stats 20, upgrade 0A: worked out, never read).

## Names suggested for shared headers
- racerbase.h, Racer, f20C, eggsInNest, as in arena.h
- racerbase.h, Racer, f234, coins, set from progressGetCoins
- racerbase.h, BoostKind, comment D_02097FA4, gBoostKinds, named in pass2_P04.csv
- actor.h, HitBody, f34, one, set to 1 as the body is made and no reader found
- wireless.h, Download, getKind, declare it in the struct: then downloadplay.cpp needs no DownloadDriver
- loading.cpp, assetExtrasAdd, third parameter, s16 as in assets.cpp
- coin.cpp, Coin, f8C, drawFlags, as in itemBalloon.cpp
