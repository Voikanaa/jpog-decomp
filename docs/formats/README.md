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
| `.sav` | 19 | Island/save header (`[Header]`, `Name=`…) | INI-style text | SimJP | partial | — | #17 |
| `.s00` | 19 | Island/save main data (~1 MB) | Binary | SimJP | partial | equinox- (reader) | #17 |
| `.s01`, `.s02` | 19 each | Island/save extra layers (small, run-length-like) | Binary | SimJP | unknown | — | #17 |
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
