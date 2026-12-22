# names4: the list in build/names/four.txt

167 placeholders: 139 named (`config/us/symbols.d/names4.csv`, `config/us/fields.d/names4.csv`), 28 left.

## Left, because nothing supports a name
- Only ever cleared, never read: `D_800E2C88` (rainFree), `D_8011B0C0` (trackDraw), `D_8011B10C` (trackInit),
  `D_80123526` (exitStart), `gst_A`, `stp_7`, `blk_30`, `vpt_4`, `ptc_34`, `ptc_38`.
- Set to a constant or a random number, never read: `trk_3`, `task_6C`, `flk_C`, `flk_D`, `flk_E`.
- Only copied, the copy is never read: `ext_C` to `ret_6`, `ext_12` to `ret_A`, `ext_16` to `ret_E`, `vs_3A` to `vs_64`,
  `vs_3B` to `vs_B8`, `dsc_A` to `lin_3`.
- `lin_3` stands in two structures (LevelInfo in level.c, a line particle in particle.h): one row would name both.
- `model_C`: an offset made into a pointer that nothing follows.

## Doubtful
- `task_58` to `task_64` (colourA, colourB, levelA, levelB): from the values alone, nothing reads them.
- `func_800C9D54` (debugPrintf): the library has more than one function of this form, so it has a plain name.
- `func_8000E184` (sharedTurnShowsSecond): from what its three callers do with it.
- `gParticleSkipOff`: only its effect at 512 or more is known; it is always 0.
- `gTextureModes...`: the names follow the render modes and combiners in the ROM's tables, not the flag names in textures.c.
- `osViMode...Lpn1` and `Lan1`: from the type byte of each entry.

## For the rename
- `hdr_4E` is `drawDistance` in tracks.csv, but its structure has a `drawDistance` at 0x48 already: here it is `hideDistance`.
- `osEPiRawStartDma` and the other library names agree with the declarations in `include/ultra.h`.
