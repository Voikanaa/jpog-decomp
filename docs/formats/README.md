# File formats

Every file type in the original `Data/` folder, with what is known and where that knowledge comes
from. Statuses:
- **ours:** verified by this project.
- **external:** documented elsewhere but not verified by us yet.
- **partial:** magic or structure seen, not understood.
- **unknown:** nothing beyond the extension.
- **standard:** a public format (DDS, TGA, WAV, Ogg, Bink); no project research needed.

The "Seen in" column lists the original binaries whose strings mention the extension (SimJP.exe
is partly encrypted and `fmod.dll` is UPX-packed, so it can be incomplete). Sources are explained in [CREDITS.md](../../CREDITS.md).

Rules for parsers are in [plan.md](../plan.md): read fields explicitly (never cast bytes onto
structs) and load every matching file in `Data/`.

## ImHex patterns

Structure notes can be backed by [ImHex](https://imhex.werwolv.net/) pattern files in
`docs/formats/patterns/` (created with the first pattern), one `<ext>.hexpat` per format, written
from our own research (other projects' patterns: facts only, never copied). Open a game file in
ImHex with the pattern, or run it headless; the output is JSON:

```
"C:\Program Files\ImHex\imhex.exe" --pl format -i original_game/Data/<file> -p docs/formats/patterns/<ext>.hexpat -o out.json
```

A pattern documents the layout; the C++ parser stays the reference and reads fields explicitly.

## Catalogue

| Ext | Files | Purpose | Header / container | Seen in | Status | Sources | Issue |
|---|---|---|---|---|---|---|---|
| `.tmd` | 360 | Model: scene graph, meshes, LODs, animation | Magic `TMDL`; u32 0; u32 size = file − 12; 8-byte category (`Struct`, `Misc`, `Flora`, `Vehicle`, `People`, dinosaur groups) | SimJP | external | Andres James, equinox-, HENDRIX-ZT2 | #15 |
| `.tml` | 195 | Material library: textures and named materials | Magic `TML1`; u32 0; u32 number of textures | SimJP, TRenderInterface | verified | Andres James, HENDRIX-ZT2, JPOG-Modernize | #15 |
| `.tkl` | 12 | Keyframe library: the keys of skeletal animations, shared by several models | Magic `TPKL`; u32 0; u32 size = file − 12 | SimJP, TRenderInterface | verified | equinox-, HENDRIX-ZT2 | #15 |
| `.fsm` | 129 | Behaviour state machines (text, `machine Name …`) | Text | Units, SimJP | partial | Jurassic Mainframe | #16 |
| `.inx` | 94 | Unit instance definitions (text, `Building{ … }`) | Text | SimJP | partial | — | #16 |
| `.nwt` | 28 | Neural-net weights for dinosaur AI (text, `[NeuralNet]`) | INI-style text | SimJP | partial | Jurassic Mainframe | #16 |
| `.ini` | 188 | Game, GUI and unit settings | INI text ([PPropertyParser](../../src/ppropertyparser/)) | SimJP, TRenderD3D | ours | — | #25 |
| `.mis` | 21 | Mission scripts: `mission`, `.info`, `.systemactive`, `state … action/transition` | Text, `/* */` and `;` comments | SimJP | partial | Jurassic Mods | #38 |
| `.sav` | 19 | Island/save header (`[Header]`, `Name=`…) | INI-style text | SimJP | ours (`src/game/ASaveData`) | — | #17 |
| `.s00` | 19 | Heights of an island or a saved park | Binary, see below | SimJP | ours (`THeightField`) | equinox- (reader) | #17 |
| `.s01` | 19 | What stands on the terrain's cells of 8x8 | Binary, see below | SimJP | ours (tests only) | — | #17 |
| `.s02` | 19 | Fences | Binary, see below | SimJP | ours (`src/game/AWallSaving.cpp`) | — | #17 |
| `.ppm` | 55 | Images from Blue Tongue's Photoshop plugin | `P7` + comment + `w h` + `255`, then raw pixels; *not* standard PAM | SimJPTerrain, TRenderD3D, SimJP | external | HENDRIX-ZT2 (convert-ppm) | #38 |
| `.hm` | 1 | Island heightmap (`Terrain/islanub.hm`) | Headerless; 4 064 256 B = 1008² × 4 (f32?, unverified) | SimJPTerrain | partial | — | #38 |
| `.raw` | 16 | Terrain base textures (`gbase_N_128.raw`) | Headerless; 65 536 B = 128² × 4 | TTerrainShaderD3D | partial | — | #38 |
| `.ttx`, `.tto` | 4 each | 3D cursor meshes (`GUI/3DCursor`) | Magic `MSE2` | — | partial | — | #17 |
| `.gui` | 3 | GUI layouts (`[editor_strings]` …) | INI-style text | SimJP | partial | — | #17 |
| `.txt` | 11 | Localised strings (8 in `GUI/Locales`), the `Locales.txt` index, `Particle/buildpar.txt`, `SaveGame/empty.txt` | Locale strings: UTF-16LE with BOM; the others ANSI text | SimJP | partial | — | #17 |
| `strpool.dat` | 1 | String pool | Binary | SimJP (`data\strpool.dat`) | partial | Jurassic Mainframe | #17 |
| `.dds` | 173 | Textures (DXT, 16-bit variants `_16`) | DirectDraw Surface | SimJP, TTerrainShaderD3D | standard | — | — |
| `.tga` | 66 | Textures | Truevision TGA | TTerrainShaderD3D | standard | — | — |
| `.wav`, `.ogg` | 898 / 30 | Sound effects, music | RIFF WAVE, Ogg Vorbis (FMOD 3) | SimJP | standard | — | — |
| `.bik` | 3 | Videos | Bink 1 (RAD) | SimJP | standard | — | — |

## The game disc

Checked with one PC disc: unpacking it this way gives the same `Data/` as the installer on
Windows, byte for byte (`src/shell/GameImport.cpp`).

- **Disc:** ISO 9660 with Joliet names. The root has the installer, `Jurassic Park Operation Genesis.msi`,
  and `Data1.cab`.
- **Cabinet:** 2,414 files in 169 blocks, LZX with a window of 2 MB, 493 MB unpacked. Each file's name in
  it is its key in the installer's table `File`.
- **Installer:** an MSI database in a compound file. Each table is a stream, stored column by column.
  Stream names hold two characters in one (from 0x3800), with 0x4840 before the name of a table.
  - `_StringPool` and `_StringData`: all text. An entry of the pool is the u16 length and u16 number of
    uses of one string; the first entry is the code page, and its highest bit says that references to
    strings have 3 bytes instead of 2.
  - `_Columns`: table, number, name and type of every column. Numbers have their highest bit flipped.
  - `File.FileName` ("short|long") is the name; `File.Component_` → `Component.Directory_` →
    `Directory.DefaultDir` and its parents are the folder.

## Verified formats

Read with the original's loading code and checked on every file of the game. Little-endian.

**`.tkl`** (`TKeyframeLibrary.cpp`): 12-byte header, char[16] name (undefined after the terminating
zero), then u32 counts of the translation, rotation and scale keys, their sizes (12, 16, 4) and the
size of all keys. The keys follow: translations (3 floats), rotations (quaternions), scales (1 float).

**`.tml`** (`TMaterialLibrary.cpp`): after the header, for each texture a 0x1C-byte record (u32 index,
u32 data size, u16 flags, u16 and u32 unknown, u16 format, u16 width, u16 height, the rest unknown) and
its data. Then u32 number of materials, their names (char[32], sorted without case), and for each
material u32 unknown, u16 flags, u16 number of textures and the u32 texture indices.
- Texture formats (meanings after Andres James, 2003): 0 = RGBA 8888, 2 = RGBA 5551, 6 = a DDS file
  (DXT), 7 = RGBA 4444. Format 9 occurs only in `gui_Japanese.tml`; the engine doesn't support it
  and can't load that file.
- Material flags: 4, 8 and 0x10 select blend mode 1, 4 or 3; the top 4 bits are the kind (0 skin with up
  to 4 textures, 4 sprite with 1).
- `gui_FrontEnd.tml` and `gui_FrontEnd16.tml` have no textures and end after the header.

**`.tmd`: header and skeleton** (read by our `TModel` in `src/toshi/render/`; 358 of the 360 files behave in
it as in the original, bit for bit; the meshes that follow are not covered yet):
- 0x00: `TMDL`, u32 0, u32 size of the rest.
- 0x0C: char[16] keyframe library (`Struct`, `Dc`, ...; the `.tkl` with that name), u32 skeleton size,
  u32 base address, then six i32: the number of translation, rotation and scale keys the model uses of the
  library, and the first of each.
- 0x3C: the skeleton, a memory image whose pointers are relative to the base address: i32 size, i16 bones,
  manual bones, sequences, most animations at a time and instances (0); at +0x38 the pointers to the bones and to
  an array of pointers to the sequences.
- Bone (0xB0 bytes): quaternion, transform and its inverse, name (length byte and 15 characters), i16
  parent (-1: root), u16 flags (1: manual), translation.
- Sequence: name, u16 flags (1: overlay), u32 loop mode (0: loops), u32 bones used, float length in
  seconds, and a pointer for each bone to: u16 flags (1: moves as well as turns, 2: left alone by an overlay),
  u16 key count, and the keys (float time, u16 translation key, u16 rotation key).
- `HuntPlat.tmd` and `STurret.tmd` have another, probably older layout with a list of bone numbers in between.
  Neither the original nor ours reads it.

**Import files of the model exporter** (read by our `TDImp` in `src/toshi/render/`; 400 random files are read like
by the original). None come with the game, and the extension isn't known. All blocks start with a 5-byte name:
- `MSE2`: 3 floats centre, float radius, 2 x u32 number of meshes (they are added up). `MSET` has no centre.
- For each mesh a 5-byte name (`PRMS`? it isn't checked) and a u32 number of LODs (up to 20), and for each LOD
  a `MATL`, a `SMSH` or `SMPX`, and its sub meshes.
- `MATL`: u32 0x80000001 and a `char[32]` library material; or 0x80000000, 5 x u32 (image format, width, height,
  colour format, number of colours) and both arrays; or width, u32 height and 16-bit pixels.
- `SMSH`/`SMPX`: 5 x u32 (type, number of sub meshes, two unknown, number of bones) and the names of the bones.
- `IAUX`: u32 number of indices, u32 number of vertices, 4 x u32 bones, the u16 indices, and the vertices
  (0x30 bytes: 3 floats position, 3 normal, 2 UV, 4 weights). `IAPX` has any number of bones, counted
  by another u32, and adds the numbers of its four bones to every vertex (4 bytes).
- `SKEL`: u32 number of bones, then for each `BONE`: u32 type (0 bone, 1 node, 2 root), its name and its
  parent's, quaternion, 3 floats translation. Names have 15 bytes.
- `SSET`: u32 number of sequences. `ASE2`: name, u16 flags (1 = plays once), u32 number of bones, float length.
  `ASE1` has no flags, `ASEQ` no length either.
- For each bone `SKE2`: name, u32 number of keys, u8 locked, 3 x s16 translation, then `PKEY` or `PQKE` and
  the keys: u16 time (1/32768 of the length), 4 x s16 rotation (1/16384) and, only in `PKEY`, 3 x s16
  translation (1/256). `SKE1` instead has a block for each key (`KEY1`, `QKEY`), and so has `SKEY` (`KEYF`:
  float time, quaternion, 3 floats), without a translation of its own.

## Notes from external sources (unverified)

**`.tmd`** (Andres James; equinox-): a 0x40-byte header is followed by a scene-graph block of
0xB0-byte nodes (rotation quaternion, transform and inverse transform, short name, parent index,
pivot) and then a mesh block. Each mesh names one material (32 chars), lists the nodes it is bound
to, and stores vertices (position, normal, two more float2, UV) and one triangle strip; triangles
with repeated indices are degenerate. equinox-'s reader also covers animation blocks
(channels, keyframes) and discrete LOD levels, which the 2003 page does not.

**Later Toshi games** (Barnyard, de Blob, Nicktoons) pack assets in TRB/TTL containers with
BTEC-compressed textures (AdventureT's tools, OpenBarnyard). JPOG has no TRB files: its formats
come from an earlier engine generation.

**`.s00`** (`THeightField.cpp`): u32 sections in x and z (63 each on the islands), u32 never set by the original (leftover memory, unused); a float base
height for each section; then a signed byte for each unit of the terrain (16 to a section in each direction), its
height above the base in steps of 1/8.

**`.s01`**: 4 bits for each cell of 8x8, with the values of `ASimJPTerrain::s_ui...` (3 is a fence). Each section has two
bytes: first the two cells with the larger z, the one with the smaller x in the low bits. A row of 63 sections is filled
up to 128 bytes.

**`.s02`** (`AWallSaving.cpp`): a byte for each cell with a fence in the `.s01`, by z, then x: bits 0-1 the size (1 to 3), then the
directions in which it goes on (8: larger z, 0x10: larger x, 0x20: smaller z, 0x40: smaller x), 0x80: a section is
missing beside it. Then the health of each section, sorted by x, then z: 2 bits in thirds of the full health, low bits
first. The original loads them as quarters, so damaged fences get weaker with each save. The older version (4 of the
islands) has no health and stores the shape and its direction in bits 2-7.
