# Asset formats

Every kind of file the game reads from the disc or the memory card: which function loads it, which C structure describes it, which words are offsets that the loader turns into pointers, and which values a little-endian port must swap.

- [file_descriptor_tables.md](file_descriptor_tables.md) lists the tables that name each file. `config/GYQE01/assets.txt` lists the files with the names used here.
- [text.md](text.md) covers the strings in the text banks, and [sounds.md](sounds.md) the sound groups and ids.
- [platform/common/asset_swap.c](../platform/common/asset_swap.c) converts every kind of file here, except movies, to the host's byte order. See [Rules for a port](#rules-for-a-port).
- [tools/check_layouts.py](../tools/check_layouts.py) checks the structures on this page for a target you choose.

All values are for the US release (`GYQE01`). The demos differ in places, see [demo_differences.md](demo_differences.md).

## How sure this is

The layouts come from the code. A parser outside the repository then read the real files with them. It followed every offset and checked that arrays end inside the file, that indices are in range, and that counts agree.

| Files | Parsed | Left over |
|---|---|---|
| Entries of `assets.txt` | 1,567 of 1,567 unpacked: 1,490 compressed, 74 stored, 3 movies. Every compressed stream used exactly its `disc_size` | |
| Files other than movies | 1,562 of 1,564 | `char/shared/handpose_event_set_29.dat` and `tex/debug_menu_icons_5.dat`, see their sections |
| Movies | 3 of 3, every block and packet header | the video and audio data were not decoded |
| The three RELs in `aaaa.dat` | 3 of 3, unpacked equal to the extracted RELs | |

| Structure | Count, all parsed |
|---|---|
| Texture files, textures | 530, 10,358 |
| Actor layouts (ACT), bones | 1,156, 12,902 |
| Geometry (GEO), objects, display lists, vertices | 1,156, 2,382, 14,192, 1,850,883 |
| Animation banks (ANM), sequences, tracks, keys | 750, 11,496, 296,012, 4,228,616 |
| Skins (SKN) | 258 |
| Morph files, track files, tracks | 908, 792, 12,579 |
| UI layouts, elements, records | 68, 2,104, 27,004 |
| Collision tables, triangle groups | 47, 2,604 |
| Camera motions, keys | 315, 9,114 |
| Audio files, songs, text banks | 48, 20, 6 |

`tests/headless/test_asset_swap.py` converts all 1,564 files with `asset_swap.c` and compares them with a second description, `tests/headless/asset_view.py`. All bytes agree. Of the data that is not 0, only file names and 42,542 other bytes have no known type: 41,312 after the last texture of `tex/hand_and_glove_textures_vssituations.dat`, 602 in each ball archive in front of some object layouts, and 13 at the end of two debug textures. No offset that the formats describe leads to them.

The counts include the same kind of data inside containers. Not checked: that decoded pictures, sounds or movies look or sound right, and the save data, which was read from the code only.

## Rules for a port

**Byte order.** Everything multi-byte in the files is big-endian. There is no tag that says what a file is: the code that asks for a file knows. Swap by type, once, after the file is unpacked and before the loader's relocation runs. `assetToHost` in `platform/common/asset_swap.c` does this in place. It takes the type from `asset_types.inc`, a table by disc offset that `tools/gen_asset_types.py` writes from the names in `assets.txt`.

These parts stay big-endian, and the code that reads them has to swap:

- Texture pixels and palettes: 16-bit texels, palette entries, and the two colours of each CMPR block.
- Display lists: vertex counts and 16-bit indices. The vertex arrays they point into are converted, because skinning and morphs work on them.
- MusyX data behind the header of a sound file, and movies.

**Offsets become pointers in place.** Loaders do `field = (T*)((u32)field + (u32)base)`. The tables below mark such a field with **P** and say what it is relative to. On a 64-bit target the 4-byte field cannot hold the pointer, and the C structure around it has another size, so it does not even lie over the file. Either keep all game memory and pointer fields at 32 bits, or convert each file into native structures. `python3 tools/check_layouts.py --target x86_64-unknown-linux-gnu` lists the structures affected: 43 of the 63 it knows.

**Zero offsets.** Some loaders test for 0 before adding the base and some do not. After a loader without the test, an absent item points at the start of the file, not at `NULL`.

**Do not relocate or swap twice.** The loaders do not mark a file as done. Files that stay in memory keep their pointers. Camera motions are the exception: the game copies one out of the file and relocates the copy, so swap the file once, not the copy.

**Shared data.** Two owners can point at the same bytes, and swapping them twice undoes the swap. Animation keys do it often, within a track and between tracks: a sample of 274 banks had 186,411 repeated settings. Remember which addresses are done, or convert into new memory. Skinned normals lie inside the position array.

**Bit-fields.** The compiler places the first bit-field at the top bit on the console and at the bottom bit on little-endian targets. Swapping bytes does not fix that. `AssetLoadInstructions` already declares its fields in reverse on a little-endian CPU. It still affects `UIKeyframe`, `UIAnimRecord`, `ActMorphRecord`, `ActMorphEntry`, `ActorBindTrack` and `MorphKey` here, and more structures that never come from a file. `asset_swap.c` moves these bits to where Clang puts them when the fields keep their order in the source, so the declarations need no change. Do not also reverse them. Two places read the same bits in another way and need a change on a little-endian CPU: `UIRecordFlags` in `ui_draw.c` (a `u16` whose top bit is `chained`), and `getHandTrackFlags` in `morph_tracks.c`, which reads a `MorphKey` as a `u32`.

**Alignment.** Textures and display lists must keep their 32-byte alignment if the port still hands them to a GX replacement that expects it.

**Data that is not a structure.** Vertex arrays, display lists, key payloads and palettes need a swap that follows their own description, as the sections say. Texture pixels are GX tiles. Leave them alone if your texture decoder reads big-endian tiles.

## Archives and descriptors

| Disc file | Holds |
|---|---|
| `ZZZZ.dat` | Almost every asset |
| `aaaa.dat` | The three RELs, compressed |
| `snd/my_snd_h/*.adp` | 17 streamed songs |
| `opening.bnr` | The console's banner |

The archives have no header and no directory. A descriptor in the executable gives the place of each file. `PrepFilesToBeLoaded` (`src/main/system/main.c`) finds both archives.

`AssetLoadInstructions` (`include/main/file/disk_read.h`), size 0x10. `MatchFileDescriptor` is the same record.

| Offset | Type | Field | Meaning |
|---|---|---|---|
| 0x0 | u32 | `compressionConstants` | `repeatBits << 8 \| lookbackBits` |
| 0x4 | u32 | `flagsAndSize` | Bits 30-31 `compressionFlag` (1 = compressed), bits 28-29 unused, bits 0-27 size after unpacking |
| 0x8 | u32 | `diskLocation` | Byte offset in the archive |
| 0xC | u32 | `compressedSize` | Bytes to read |

Descriptors are compiled into the program, so they need no swap. But the tables fill `flagsAndSize` as one `u32`, while `SetReadParameters` and `ARAMTransfer` read `compressionFlag` and `originalDiskSize`. On a little-endian target those read the wrong bits. Reverse the bit-fields or use shifts.

`ARAMTransfer(file, dest, mode, aram)` in `src/main/file/dvdsys.c` starts a load:

| `mode` | Action |
|---|---|
| 0 | Disc to memory, unpacked |
| 1 | Disc to memory, as is |
| 2 | Disc to ARAM, as is |
| 3 | ARAM to memory, unpacked |
| 4 | ARAM to memory, as is |

It reads chunks of 0x8000 bytes into a ring of 0x20000 and rounds the size up to 32. `ReadDataFromDisk` (`src/main/file/disk_read.c`) unpacks on its own thread.

**The ARAM pack.** `initAramCharacterFileCache` copies 0x4D6600 bytes at 0x1A15E800 of `ZZZZ.dat` into ARAM as they are. The files `aram/...` in `assets.txt` lie inside it. Their descriptors hold offsets from the start of the pack.

**RELs.** `relFileTable` in `src/main/system/rel_loader.c` describes them. They are standard Dolphin REL files. A port links the modules statically and does not need them.

### Compression

LZSS, in `DecompressDiskData`, `ReadBits` and `SetReadParameters`. There is no header in the stream. 1,489 files use 11 look-back bits and 4 length bits. `tex/menu_font_pages.dat` uses 14 and 5.

```
while output is shorter than originalDiskSize:
    if bits(1) == 1:
        put byte bits(8)
    else:
        distance = bits(lookbackBits) + 1
        length   = bits(repeatBits) + 2
        copy length bytes from `distance` bytes back, one at a time
```

The copy may overlap its own output, so do not use `memcpy`.

`bits(n)` reads the input as big-endian `u32` words and takes bits from the **low** end of a word. When a value crosses into the next word, the bits left in the old word are its **high** part and the low bits of the new word its low part:

```
if have >= n:
    value = word & mask(n);  word >>= n;  have -= n
else:
    need  = n - have
    value = word << need          # the bits that were left
    word  = next big-endian u32;  have = 32
    value |= word & mask(need);   word >>= need;  have -= need
```

A little-endian port must swap each input word. The output bytes need nothing.

## Containers

Most files are a table of offsets from the start of the file, followed by the parts. There is no count and no type. The loader knows the order. Every entry is a `u32` to swap, and becomes a pointer or is added to the base when used.

| Files | Entries | Loader |
|---|---|---|
| `char/*/model.dat`, `model_lod.dat` | TEX, ACT, GEO, SKN, MORPH. Ends at the first 0 (75 have a morph, 66 do not) | `setupCharacterModel`, `src/main/model/model.c` |
| `aram/char/*` model packs | The same. A variant is only a texture file that is loaded over the textures of the base character | `queueModelVariantPart`, `src/main/file/character_files.c` |
| `char/*/hand_*`, `glove_*` and the ARAM copies | ACT, GEO, MORPH, TRACKS. In 130 of 328 the last is 0, and the tracks are a file of their own | `queueHandItemSecondPart`, same file, stores the second file in entry 3 |
| `prop/captain_select/*`, `prop/challenge_map/*` characters | 15: TEX, ACT, GEO, SKN, ANM, then ACT, GEO, ACT, GEO for the two hands, MORPH, MORPH, TRACKS, TRACKS, and one more MORPH, TRACKS. Later entries can be 0 | `captainSelectLoad_setupModel`, `src/menus/captain_select/captain_model_load.c`; `mapModels_setupActor`, `src/menus/challenge/challenge_map_models.c` |
| `prop/challenge_map/ground.dat` | 19 times ACT, GEO, TEX, then 16 ANM | `mapModels_unpackMap`, same file |
| `prop/ball.dat`, `prop/toy_ball.dat` | `BallModelArchive`, 0x140: 24 times ACT, GEO, TEX, ANM at 0x120, an ANM and 2 TEX at 0x124 that the game does not use, 2 times MORPH, TRACKS at 0x130. Model 11 uses the textures of model 10 | `initBallModels`, `model.c` |
| `prop/coin.dat` | ACT, GEO, TEX | |
| `prop/mushroom_cup.dat` | 4 times ACT, GEO, TEX | |
| `prop/pitching_machine.dat` | ACT, GEO, TEX, MORPH, TRACKS | `practiceModel_setup`, `src/game/practice/practice_model_load.c` |
| `prop/ball_shadow.dat` | 27 times ACT, GEO, TEX, then MORPH, TRACKS, SKN (for the only skinned model), 3 ANM, 3 TEX | `mm_ParseCommonArchive`, `src/game/minigame/minigame_models.c` |
| `prop/team_star.dat` | TEX, UI layout, UI textures, TEX, ACT, GEO, TEX | `sceneFx_initEffectFile`, `src/game/animation/scene_effects.c` |
| `prop/contact_words.dat` | 44: groups of TEX, ACT, GEO, ANM at 0, 8, 18, 24, 30, 36, and the morphs and tracks between them | |
| `stadium/*.dat` | See [Stadiums](#stadiums) | `initStadiumFile` |
| `stadium/props/*.dat` | One list for each stadium, in `src/game/stadium/sta_c0.c` to `sta_c6.c` | `processStadiumFileObjects`, `stadium_framework.c` |
| `prop/skin_test/*` | TEX, GEO, ACT, SKN, ANM (GEO comes before ACT here) | `src/debug/skin_test.c` |
| `hand/debug_viewer/*` | 4 times ACT, GEO, then a varying number of MORPH and TRACKS | debug only |
| `prop/chain.dat` | ACT, GEO | no loader found |
| `char/*/anim_*.dat` | No table: the file is one ANM | |

`aram/char/monty_mole/glove_r.dat` is a track file, not a glove. Its name in `assets.txt` is misleading.

`processStadiumFileObjects` takes a list of types: 1 TEX, 2 model (ACT, GEO), 3 model with SKN, 4 model with ANM, 5 model with both, 6 collision, 7 ANM, 8 MORPH, 9 TRACKS. An entry of type 0 is kept as an offset for the stadium's own code. Peach Garden, Wario Palace and Bowser's Castle have a UI layout there, after its textures.

A morph file and a track file can be told apart by the word at 0xC: 1 to 15 in a track file, 0 or an offset in a morph file. `asset_swap.c` uses this.

## Textures (TEX)

Loader: `convertTextureHeader`, `src/main/graphics/texture_header.c`. Structures: `TextureHeader`, `TextureRecord` in `include/main/ui/ui_records.h`. Offsets are relative to the start of the header.

The file starts with a `u16` count. Record `i` starts at `0x20 * i`, so the count and the first record share their first bytes.

| Offset | Type | Field | |
|---|---|---|---|
| 0x00 | u16 | `index` | In record 0 this is the count. The loader writes `i` into the slot after each record, so it also writes past the last record |
| 0x02 | u16 | `unk2` | Unknown. 0 in all but 3 records |
| 0x04 | u32 | `pixels` | **P** |
| 0x08 | u32 | `tlut` | **P** palette, 0 = none |
| 0x0C | u16 | `height` | |
| 0x0E | u16 | `width` | |
| 0x10 | u8[4] | `wrapS`, `wrapT`, `minFilter`, `magFilter` | GX values |
| 0x14 | f32 | `lodBias` | |
| 0x18 | u8 | `unk18` | Always 0 |
| 0x19 | u8[2] | `minLOD`, `maxLOD` | `maxLOD` is above 0 in 75 textures |
| 0x1B | u8 | `gxFormat` | See below |
| 0x1C | u16 | `tlutEntries` | 16 or 256 |
| 0x1E | u8 | `tlutFormat` | 0 IA8, 1 RGB565, 2 RGB5A3. All three occur |
| 0x1F | u8 | `_1F` | Always 0 |

Formats found: CMPR (14), C4 (8), C8 (9), and a few I4 (0), RGBA8 (6), RGB5A3 (5), IA4 (2), IA8 (3). A palette entry is a big-endian `u16`. A CMPR block starts with two big-endian `u16` colours.

`DOTexGet` can read a texture through the `index` that the loader wrote. Keep those writes.

`tex/menu_font_pages.dat` is four offsets, each to a texture file (`initFontTextureBanks`, `src/main/model/model.c`).

## Character Pipeline (C3) formats

These are the SDK's formats with changes. The version word is not checked by the game: `8092000` for ACT and ANM, `6012001` for GEO, and 0 in the stadium models of Toy Field and Wario Palace. `userDataSize` is 0 in every file.

### Actor layout (ACT)

Structures: `ActorLayout`, `ActorBone` in `libs/C3/include/C3/actor.h`. Loaders in `libs/C3/src/actor/act.c`: `LoadActorLayout` for characters and `AdjustActorPointers` for stadiums. Offsets are relative to the start of the layout.

`ActorLayout`, 0x20:

| Offset | Type | Field | |
|---|---|---|---|
| 0x00 | u32 | `versionNumber` | |
| 0x04 | u16 | `actorID` | |
| 0x06 | u16 | `totalBones` | |
| 0x08 | u32 | `hierarchy.Offset` | Always 0xC, but a stray value in the two files with version 0. Not a file offset, although `AdjustActorPointers` adds the base to it |
| 0x0C | u32 | `hierarchy.Root` | **P**, always 0x20 |
| 0x10 | u32 | `geoPaletteName` | **P** string. `haveActLayoutPointToGeoHeader` later stores the GEO pointer here |
| 0x14 | u16 | `skinFileID` | |
| 0x18 | u32 | `userDataSize` | |
| 0x1C | u32 | `userData` | **P** |

`totalBones` `ActorBone` records of 0x1C follow:

| Offset | Type | Field | |
|---|---|---|---|
| 0x00 | u32 | `orientationCtrl` | **P**, 0 = none |
| 0x04 | u32[4] | `branch` Prev, Next, Parent, Children | **P** to the start of a bone, 0 = none. `AdjustActorPointers` does not relocate these |
| 0x14 | u16 | `geoFileID` | Index into the GEO, 0xFFFF = none |
| 0x16 | u16 | `boneID` | |
| 0x18 | u8 | `inheritanceFlag` | Always 1 |
| 0x19 | u8 | `drawingPriority` | |
| 0x1A | u16 | `drawFlags` | `ACT_BONE_DRAW_FLAG`: 0, 1 or 8 |

A `Control` in the file is a `u8` type, 3 bytes of padding and 12 `f32`, 0x34 in all. With `CTRL_SCALE_QUAT` there are 14 `f32`, 0x3C in all. The C structure is 0x44 long. Do not copy `sizeof(Control)` from the file. The type is a set of `CTRL_` bits (`C3/control.h`) that says which floats are used.

### Geometry (GEO)

Structures: `libs/C3/include/C3/geoPalette.h`, `unktypes.h`. Loaders in `libs/C3/src/geoPalette/geoPalette.c`: `LoadGeoPalette` through `convertGeometryAndSknHeader` for characters, and `AdjustGEOPalettePointers` for stadiums and props. The second one also allocates a `DODisplayObj` for each object, and the descriptor's `layout` then points at that instead.

`DODisplayData`, 0x14: `u32` version, `u32` userDataSize, `u32` userData **P**, `u32` numDescriptors, `u32` descriptorArray **P**. For a skinned character, the loader then overwrites the version word with a pointer to the vertex array.

`DODescriptor`, 8: `u32` layout **P**, `u32` name **P**. Both relative to the file.

`DODisplayLayout`, 0x34. From here on, offsets are relative to **this layout**, not to the file:

| Offset | Type | Field | |
|---|---|---|---|
| 0x00 | u32 | `positionData` | **P** |
| 0x04 | u32 | `colorData` | **P**, 0 = none |
| 0x08 | u32 | `textureData` | **P** to an array, one for each channel, 0 = none |
| 0x0C | u32 | `lightingData` | **P**, 0 = none |
| 0x10 | u32 | `displayData` | **P** |
| 0x14 | u8 | `numTextureChannels` | 0 to 4, and 8 once |
| 0x15 | u8 | `sphereMapIntensity` | |
| 0x18 | u32 | `unk18` | Always 0 |
| 0x1C | f32[6] | `minX`, `maxX`, `minY`, `maxY`, `minZ`, `maxZ` | Declared as bytes, but they are floats: swap them. 12 of 2,382 boxes have a minimum above the maximum |

| Structure | Size | Fields |
|---|---|---|
| `PositionData` | 8 | u32 array **P**, u16 count, u8 `quantizeInfo`, u8 `compCount` |
| `ColorData` | 8 | The same |
| `TextureData` | 0x10 | The same, then u32 name **P**, u32 palette (0 in the file, set by `UpdateTexturePalettePointers`) |
| `LightingData` | 0xC | The same (normals), then f32 `ambientPercentage` |
| `DisplayData` | 0xC | u32 `primitiveBank` **P**, u32 `displayStateList` **P**, u16 `numStateEntries`, u16 padding |
| `DisplayStateList` | 0x10 | u8 id, u8, u16, u32 setting, u32 `primitiveList` **P** (0 = none), u32 `listSize` |

`quantizeInfo` is the GX component type in the high 4 bits (3 = s16, 4 = f32) and the fraction bits in the low 4. How to swap each array:

| Array | Found in the files | Swap |
|---|---|---|
| Positions | 3 × s16, or 6 × s16 when skinned (position and normal together). A few f32 | by component |
| Normals | The same. With 6 components it is the position array, 6 bytes further on | by component, but not twice |
| Colours | type 3 with 4 components (RGBA4), type 0 with 3 (RGB565) | u16 |
| Texture coordinates | 2 × s16 | u16 |

Display state ids: 1 texture, 2 vertex description, 3 TEV mode, 4 matrix (never in a file).

- Texture setting: bits 0-12 texture index, 13-15 channel, 16-19 `wrapS`, 20-23 `wrapT`, 24-31 filters.
- Vertex description setting: 2 bits (GX attribute type) for each attribute from bit 0: matrix index, position, normal, colour 0, colour 1, texture 0 to 7. Bits 26-27 are for normals with tangents.

A display list is a byte stream for the graphics chip, padded with zeros to 32 bytes. It holds primitives (0x80 quads, 0x90 triangles, 0x98 strips, 0xA0 fans, with the vertex format in the low 3 bits), each with a big-endian `u16` vertex count, and register writes (0x61 and 4 bytes, to the registers 0x00, 0x40, 0x41 and 0xFE). Indices are 1 or 2 bytes, as the last vertex description says. A 2-byte index is big-endian and unaligned.

### Animation (ANM)

Structures: `libs/C3/include/C3/anim.h`, `unktypes.h`. Loader: `ANIMGet`, `libs/C3/src/anim/animBank.c`. All offsets are relative to the bank.

| Structure | Size | Fields |
|---|---|---|
| `ANIMBank` | 0x18 | u32 version, u32 `animSequences` **P** (always 0x18), u16 `bankID`, u16 `numSequences`, u16 `numTracks`, u16 `numKeyFrames`, u32 `userDataSize`, u32 `userData` **P** |
| `ANIMSequences` | 0xC | u32 name **P**, u32 `trackArray` **P**, u16 `totalTracks`, u16 padding |
| `ANIMAnimTrack` | 0x10 | f32 `animTime`, u32 `keyFrames` **P**, u16 `totalFrames`, u16 `trackID` (a bone), u8 `quantizeInfo`, u8 `animType`, u8 `interpolationType`, u8 `replaceHierarchyCtrl` |
| `KeyFrame` | 0xC | f32 time, u32 setting **P**, u32 interpolation **P** (0 = none) |

`numTracks` and `numKeyFrames` are totals for the bank. They match the sums in all 750 banks.

The key's setting holds the values in the order of this table. `quantizeInfo` has the same form as in GEO, and its type is s16 in every file, so every value below is an s16 in the files.

| Bit of `animType` | Setting | Interpolation data |
|---|---|---|
| 0x02 scale | 3, and with bit 0x20 also a quaternion (4) for the scale axes | Bézier 6, Hermite 6 + 2 |
| 0x04 Euler rotation | 3 | Bézier 6, Hermite 6 + 2 |
| 0x08 quaternion rotation | 4, always s16 | Squad 8, Squad with ease 8 + 2 |
| 0x01 translation | 3 | Bézier 6, Hermite 6 + 2 |

`interpolationType` has the method for translation in bits 0-1, for scale in bits 2-3 and for rotation in bits 4-6: 0 hold, 1 linear, 2 Bézier, 3 Hermite, 4 Squad, 5 Squad with ease, 6 Slerp. The other methods have no interpolation data. The code is in `libs/C3/src/anim/animPipe.c`.

### Skin (SKN)

Structures: `libs/C3/include/C3/skinning.h`. Loader: `SKNLoadFile`, `libs/C3/src/skinning/SKNControl.c`. Offsets are relative to the file.

`sHdr`, 0x24:

| Offset | Type | Field | |
|---|---|---|---|
| 0x00 | u16[3] | `numSk1List`, `numSk2List`, `numSkAccList` | |
| 0x06 | u8 | `posNrmShift` | |
| 0x08 | u32[3] | `sk1ListArray`, `sk2ListArray`, `skAccListArray` | **P** |
| 0x14 | u32 | `skBzeroBase` | Offset into the vertex array |
| 0x18 | u32 | `skBzeroSize` | Bytes to clear before accumulating |
| 0x1C | u32 | `flushIndices` | **P** |
| 0x20 | u32 | `flushCount` | |

| List | Size | Fields |
|---|---|---|
| `SK1List`, 1 bone | 0x40 | f32[12] matrix, u32 `vertSrc` **P**, u32 `vertDst`, u16 bone, u16 count, u8 `vertSrcOffset` |
| `SK2List`, 2 bones | 0x74 | f32[24] matrices, u32 `vertSrc` **P**, u32 `weights` **P**, u32 `vertDst`, u16 bone 0, u16 bone 1, u16 count, u8 `vertSrcOffset` |
| `SKAccList`, more bones | 0x44 | f32[12] matrix, u32 `vertSrc` **P**, u32 `vertIndices` **P**, u32 `vertDst`, u32 `weights` **P**, u16 bone, u16 count |

`vertDst` stays an offset into the GEO's vertex array. Source vertices are 6 × s16 (position, normal), or 6 × f32 in 5 test models. `vertIndices` and `flushIndices` are arrays of u16. Weights are bytes.

### Texture palette (TPL)

`TEXPalette` in `libs/C3/include/charPipeline/texPalette.h`. **No file on the disc uses it.** It is only the form of the memory card icon and banner, which are compiled into the program (`sCardIcon`, `sCardBanner`) and unpacked by `UnpackTexPalette` in `src/main/mcard/mcard.c`. They are byte arrays, so a little-endian port has to swap them all the same.

## Morphs and tracks

These two formats belong to the game. They change vertices, normals, colours or texture coordinates of a model: faces, hands, stadium props.

### Morph file

Loaders: `relocateMorphFile`, `bindMorphFile`, `src/main/model/morph_tracks.c`. Structures in `include/main/model/morph_tracks.h`, twice: `RelocFile` and its parts for loading, `ActMorphSet` and its parts for use. Offsets are relative to the file.

| Offset | Type | Field | |
|---|---|---|---|
| 0x00 | u16 | `unk00` | 0, 3 or 4. Unknown |
| 0x02 | u16 | `groupCount` | |
| 0x04 | u16 | `entryCount` | |
| 0x06 | u16 | `unk06` | 0, 20 or 40. Unknown |
| 0x08 | u32 | `groups` | **P**, 0 = none, even when `groupCount` is 1 (38 empty files) |
| 0x0C | u32 | `entries` | **P**, 0 = none |
| 0x10 | u32 | | The loader clears it. Later the actor pointer |

| Structure | Size | Fields |
|---|---|---|
| `ActMorphGroup` | 0xC | u16 `linkCount` (key slots), u16 `recordCount`, u32 `recordStride`, u32 `records` **P** |
| `ActMorphRecord` | 0xC + 4 × `linkCount` | u8[4] unknown, u8 id, u8 `gated`:1 `kind`:7, u8 components, u8 bytes in each, u32 `spans` **P**, u32 `keyData[linkCount]` **P** |
| `ActMorphSpan` | 4 | u16 start, u16 count. Ends at a count of 0 |
| `ActMorphEntry` = `ActorBindTrack` | 0x10 | u16 index, u8 `select`:1 `kind`:7, u8 `comps`:4 `compSize`:4, u32 0 and u32 0 (set at run time), u32 `buf[1]` **P** |

`kind` says what is changed (`BIND_TARGET`, `bindMorphTracksToActor`):

| `kind` | Array |
|---|---|
| 0 | Source vertices of `SKAccList` number `index` in the skin |
| 1 | Positions of GEO object `index`. With 6 components: source vertices of the skin's first `SK1List`, or `SK2List` if it has no first kind |
| 2 | Normals of object `index` |
| 3 | Colours of object `index` (RGBA4) |
| 4 to 7 | Texture coordinates of channel `kind - 4` of object `index` |

A record goes with the entry of the same id and kind. Each `keyData` array has as many elements as the spans have in total. The elements are s16 components. Only colours differ: 2 bytes each, which hold four 4-bit channels.

`buf[1]` of an entry is a full copy of the vertex array, for the second draw buffer. It is also s16 components or 16-bit colours, and has to be swapped. Its size is not in the file. The copies are the last data in a morph file. In 22 cases in the captain-select and map models the copy fits no model in the same file.

### Track file

Loader and structures: the same source files. `MorphFileHeader`, 0x10: `u32` trackCount, `u32` tracks **P**, `u32` categories **P**, `u32` categoryCount (6, or 1 in 24 files). Then follow `categoryCount` `u32`, the lengths of the categories, which nothing reads. `tracks` and `categories` are arrays of `u32` **P**. All offsets are relative to the file.

- `EffectTrack`: `u16` duration, `u16` keyCount, then keys of 4 bytes.
- `MorphKey`: a `u16` with `hasWeight` (0x8000), `hold` (0x4000), `override` (0x2000), an unknown bit (0x1000) and `time` (0x0FFF), then `u8` weight in percent and `u8` slot. Times never go down.
- A category is a list of `s8` track numbers.

`char/shared/handpose_event_set_29.dat` has another layout that looks older. The game never asks for it.

## User interface

Most files in `tex/`, and `stadium/previews.dat`. Loader: `loadUIContainer`, `src/main/ui/spani_default.c`. `registerUIContainer` takes the two parts from elsewhere.

The container is two `u32`: offset of a texture file, offset of a layout (0 = no layout, in one file). Files that hold textures only have no such header and start with the texture count.

The layout is relocated by `relocateUILayout` (`src/main/ui/ui_keyframe.c`). Structures: `include/main/ui/ui_draw.h`, `ui_keyframe.h` and `src/main/ui/ui_draw.c`.

`UILayout`, 0x10:

| Offset | Type | Field | |
|---|---|---|---|
| 0x0 | u16[2] | `width`, `height` | 640 × 448 |
| 0x4 | u8 | `_4` | 60. **Guess:** frames per second |
| 0x5 | u8 | `recordWords` | Size of a full `UIKeyframe` in words: 20, or 0 for format 0 |
| 0x6 | u16 | `format` | 0: `UIAnimRecord` records, 1: `UIKeyframe` records |
| 0x8 | u32 | `elementTable` | **P** relative to the layout |
| 0xC | u32 | `colorTable` | **P** relative to the layout, in format 0 only. Another small number in format 1 |

The element table and each element have the form of `UIPointerTable`: `u32` count, `u32` unknown (not 0), then `u32` entries **P**, relative to the **table they are in**. In an element, bit 31 of the count is a flag (do not draw, run callbacks only). Mask it before using the count.

- Entry 0 of an element is its `UITimeline`: `u16` count, `u16` 0, then keys of 0xC: `u16` time, `u16` end action, 8 bytes that depend on the action (halfwords, see `UITimelineKey`).
- The other entries are parts: `u16` count, `u16` subSize, then the records. The last frame comes first.

In format 0 a record is a `UIAnimRecord` of 0x28 bytes. In format 1 the records are packed. Each starts with a `u16` type (bits 0-14; bit 15 joins it to the same frame as its neighbour) and a `u16` time:

| Type | Content | Step to the next |
|---|---|---|
| 0 | The first `subSize` bytes of a `UIKeyframe` | `subSize` rounded down to 4 |
| 1 | A full `UIKeyframe` | `recordWords` × 4 |
| 2 | Changed words: u16 at 4 count, u16 at 6 length in words, u16 word numbers from 8, u32 values at the end | length × 4 |
| 3 | Changed bytes: u16 at 4 count, u16 at 6 length in words, then count pairs of u16 offset and u16 length, then the bytes | length × 4 |

Types 2 and 3 are changes to the first record of the part. In all files they cover whole fields, never a part of one, although type 3 could. So each changed value can be swapped in place, by the type of the field it belongs to, and the game's code then puts a correct record together. The fields from 0x1C differ between a disc (mode 2) and the other modes. In all files one of the two holds for the whole part.

`tex/debug_menu_icons_5.dat` has format 96 and shorter headers in its delta records. It looks like an older version of the format. Only the 2D viewer in `src/debug` names it.

## Text banks

`text/*.dat`. Loader: `relocateTextBank`, `src/main/model/model.c`. `TextBank` (`include/main/text/text.h`): `u16` count, `u16` unknown (0x131 in five, 0x132 in one), then `u32` offsets **P** relative to the file. Strings are `u16` glyph codes. Swap every code up to and including the end code 0x4000. Control codes can take arguments that are also `u16`. See [text.md](text.md).

## Stadiums

`StadiumFileHeader` in `src/game/stadium/stadium_draw.c`, loader `initStadiumFile`. Offsets are relative to the file. The header stays as it is, and the parts are relocated.

| Offset | Part |
|---|---|
| 0x00 | ACT of the stadium |
| 0x04 | ACT of the sky |
| 0x08 | Collision |
| 0x0C | GEO of the stadium |
| 0x10 | GEO of the sky |
| 0x14 | TEX, for both |
| 0x18 | Two ACT and two GEO that the loader does not use |
| 0x28 | TEX of the sun |
| 0x2C | Boxes that hide the sun, in the form of a collision table, 0 = none |
| 0x30 | TEX of a ramp, 0 = none |

### Collision

`rebaseStadiumPointerTable`. `u16` count, `u16` padding (not 0), then `count + 1` `u32` **P** relative to the table.

- Entry 0 is `count` boxes of 0x18: f32 minimum x, y, z, then maximum x, y, z.
- Entry `i` is the triangles in box `i - 1`: a run of groups, ended by a zero word.

A group is `u8` 0, `u8` kind, `u16` n, then vertices of 0x10: f32 x, y, z, `u16` surface type, `u16` padding. Kind 0 is a list of n triangles (3 × n vertices). Any other kind is a strip of n triangles (n + 2 vertices).

## Camera motions

`data/camera_data_sets.dat`, `src/game/camera/camera_script.c`. The file starts with `u32` offsets, ended by 0 (`camMotionTable_count`, `camMotionTable_getEntry`), one for each of the 315 motions.

The game copies 0x8000 bytes from the start of a motion into a buffer and calls `camMotion_relocate` on the copy. For the last motions this reads past the end of the file.

| Structure | Fields |
|---|---|
| `CamMotionHdr` | u8[4] always 1, 1, 0, 0, u16 length in frames, s16 `numTracks`, then `numTracks + 1` u32 **P** relative to the motion |
| Stream 0, `CamTimeTable` | u16 count, u16 0, then pairs of u16 frame, u16 value |
| Other streams, `CamChannel` | s16 parent, u16, u16 count, u8 type, u8 flags, s32 target, then the keys |

A `CamTrackKey` is `u16` frame, `u16`, then `f32`: 0x34 bytes for type 0 (object), 0x38 for type 1 (camera), 0x30 for type 2 (camera with a target).

## Character stats and teams

`data/character_stats_and_lineups.dat`, 0x46E0 bytes, not compressed. `menu_boot.c` loads it straight over `Static_Stats_Tables`. No offsets.

| Offset | Content |
|---|---|
| 0x0000 | 54 `CharacterStats` of 0xA0 (`include/game/character_stats.h`), in the order of `CHAR_ID` |
| 0x21C0 | Zeros |
| 0x4380 | 12 `ChallengeRoster` of 0x48, bytes only |

In `CharacterStats` only `FieldingStats` (u32 at 0x20), `CharID` (s16 at 0x24) and the 22 `u16` from 0x74 (all 0) need a swap. `StatTable` is packed to 0x3B bytes.

## Sound

The game does not read the sound data itself. It hands these pieces to MusyX, whose formats are big-endian too.

**Sound groups**, `audio/*.dat`. `relocateAudioGroup` in `src/main/sound/sound_setup.c`:

| Offset | Field | |
|---|---|---|
| 0x00, 0x04 | project | **P**, size |
| 0x08, 0x0C | sample directory | **P**, size |
| 0x10, 0x14 | pool | **P**, size |
| 0x18, 0x1C | samples | **P**, size |

`AudioGroupHeader` ends at 0x1C, so it leaves out the last size. The pointers go to `sndPushGroup`. The samples are last in all 48 files. After the upload to ARAM the game cuts them off and frees that memory. Two files hold two groups.

**Songs.** A list of `u32` offsets **P** to MusyX arrangements (`sound_relocateSoundTables`, `src/game/sound/m_sound.c`), which go to `sndSeqPlayEx`. One file has 20 entries, one of them empty, and the practice file has 1.

**Streams.** `snd/my_snd_h/*.adp` are played by the disc drive's own audio streaming (`src/main/sound/jukebox.c`). The game never sees the data. It is the console's DTK ADPCM format, which a port has to decode itself.

## Movies

`movie/movie1.dat` to `movie3.dat` are HVQM4 1.3 files, not compressed. Reader: `src/main/movie/movie.c`. Decoder: `libs/HVQM4`. `movie_open` reads the header straight into `MovieDecoder` (`include/main/movie/movie.h`).

| Offset | Type | Field | Value in the three files |
|---|---|---|---|
| 0x00 | char[16] | `signature` | `HVQM4 1.3` |
| 0x14 | u32 | | File size minus 0x44. Not used |
| 0x18 | u32 | `blockCount` | 468, 25, 155 |
| 0x1C | u32 | `frameCount` | 5605, 300, 1857 |
| 0x24 | u32 | `frameInterval` | 33333 microseconds |
| 0x28 | u32 | `videoCapacity` | Largest video packet |
| 0x30 | u32 | `audioCapacity` | 0x434, largest audio packet |
| 0x34 | u8[8] | `videoHeader` | u16 width, u16 height, u8 and u8 sampling (2, 2), 2 bytes. `HVQM4InitSeqObj` reads it |
| 0x3C | u8 | `channels` | 2 |
| 0x40 | u32 | `sampleRate` | 32028 |

Blocks follow. A block header is five `u32`: size of the previous block, size of this block's packets, number of video packets, number of audio packets, and 0x01000000 (unknown). A packet is `u16` type (0 audio, 1 video), `u16` format, `u32` size, then the data. Video formats: 0x10 I, 0x20 P, 0x30 B frame. Audio formats: 1 for the first packet of a block, then 2. After the last block come 16 bytes that the reader does not use.

Packet data is a byte stream for the decoder. Look at how `libs/HVQM4` reads words from it before you swap anything.

## Memory card

One card file, `MarioBaseball`. Card functions: `src/main/mcard/mcard.c`. Contents: `src/main/mcard/save_data.c`, `include/main/mcard/save.h`. This section describes the release versions. The demos order the save differently and have no block checksums.

`mcardBuildHeader` builds the file in memory:

1. Banner, 96 × 32: C8 pixels (0xC00) and a palette (0x200).
2. Icons, 32 × 32 C8 (0x400 each), then one shared palette (0x200).
3. `SaveImage`, 0x10000 bytes. `CARDStat.commentAddr` points here, because the image starts with the two comment strings.

If the game gave no banner or title, the code would take them from `opening.bnr` (`OpeningBnr`, 0x1960: magic, RGB5A3 pixels at 0x20, strings from 0x1820).

`SaveImage`:

| Offset | Content | Swap |
|---|---|---|
| 0x0000 | Two comment strings of 0x20 | |
| 0x0040 | u16 checksum of everything from 0x44 to the end | yes |
| 0x0044 | `SaveBlockHeader`: u16 crc, u16 size | yes |
| 0x0048 | `SaveOptions`, 0x5B0 | u32 at 0x5AC of the block, and the minigame records at 0x148 (0x454 bytes) |
| 0x05F8 | 3 `SaveChallengeSlot` of 0x450C: a `SaveBlockHeader` and a `ChallengeState` | by structure |
| 0xD51C | Bytes of 0xEE | |

**Checksums.** All are CRC-16 with polynomial 0x1021, highest bit first, start value 0xFFFF, result inverted.

- The outer one at 0x40 is for `mcardWriteTask` and `mcardReadTask`. This release tells both to leave it out (`flags` in the request), so its two bytes are whatever was there.
- Each block has its own over the block without its header, by `mcardCrc16`. `stampSaveDataCrc` writes them and `checkSaveDataCrc` tests them, so one damaged slot does not lose the others. `size` is the block's size plus 4.

The checksums run over the bytes as they are on the card. `platform/common/save_swap.c` converts the save in place on a little-endian machine. `SAVE_TO_CARD` and `SAVE_TO_HOST` in `include/main/mcard/save.h` call it around each checksum and before the copy that is written.

**Pointers in the save.** `ChallengeState` is written as it is in memory:

- `ChallengeTrackingStruct.scoutFlagPointer`, 108 of them. `challenge_linkScoutFlagTables` (`src/menus/challenge/challenge_common.c`) sets the 54 of `characters` again.
- `handler`, a function pointer, in each `MapActor` and `MapObject`. The code sets it from a state table before it calls it.

Saved addresses mean nothing in another build, so never follow one. The console follows the 54 of `carriedCharacters`, so `save_swap.c` writes the address that `scoutFlagTables` has in GYQE01. For a `handler` it writes 0x80000000 or NULL, because the game sets it again before each call. On a 64-bit target they also change the size: `ChallengeState` grows from 0x4508 to 0x47A0, and the image no longer fits its 0x10000 bytes.

`validateChallengeSave` tests ranges after loading. It is no protection against a wrong byte order in every field.

## Checking structures

```sh
python3 tools/check_layouts.py                                      # wasm32
python3 tools/check_layouts.py --target x86_64-unknown-linux-gnu
python3 tools/check_layouts.py --disc-only
```

The tool compares the structures above with the sizes and offsets of the files, and every structure in the game's code with the console's layout. It needs only Clang. Results when this page was written:

| Target | File structures right | Structures in the code that differ |
|---|---|---|
| `wasm32`, `armv7` | 63 of 63 | 0 of 1,242 |
| `i686` (Linux) | 63 of 63 | 13, all because `u64` and `f64` are aligned to 4. None is in a file |
| `x86_64`, `aarch64` | 20 of 63 | 472 |

It cannot see byte order. A structure can pass and still hold swapped values.
