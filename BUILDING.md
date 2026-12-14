# Building

The game builds with [Zig](https://ziglang.org) (`build.zig`), targeting 32-bit Windows (`x86-windows-gnu`).
Zig is the whole toolchain: it compiles the Zig and the C, links with its bundled lld, and brings the
mingw-w64 headers, CRT and DirectX import libraries, so no Visual Studio, Windows SDK or DirectX SDK is
needed for the game and the server. It also cross-compiles from Linux or macOS.

## Artifacts

One source tree, two artifacts (upstream's CMake build is not used here):

- `reguildx.exe`, the game (the original's `GildeGold_TL.exe`, the Direct3D 8 build): every `.c` file directly in `src/` but
  the server's own (`lb.c`, `server_main.c`), a file in `src/tl/` in place of its namesake in `src/` (`d8_vesa.c`
  added), without `dd_vesa`, `d3_shade`, `dd_color`, `surf` and `shp_asm`, plus `src/sdl3/` (the window, see
  SDL3 below). `DCP_TARGET_tl`. `src/tl/d8_vesa.c` still stubs a few functions of upstream's DirectDraw layer
  that units not yet reconstructed call. Not named `GildeGold_TL.exe`: GOG's install registers a Windows
  compatibility database ("GOG.com The Guild", `C:\Windows\AppPatch\CustomSDB`) that gives every exe of that
  name (and `GildeGold.exe`) the `IgnoreAltTab` fix, wherever it is, and Alt+Tab would not work.
- `server.dll`, the network game's host: `src/srv/` and some of the game's units (`server_sources` in
  `build.zig`), exports `Init` and `Exit` (`src/server.def`). `DCP_TARGET_server`. Its vfs is the Zig half's, as
  the game's.

Upstream also builds `GildeGold.exe` (DirectDraw / Direct3D 6, `DCP_TARGET_exe`); this build does not. Its code
is still in the tree (the units the TL replaces or drops, the `DCP_TARGET_exe` branches).

The TL has no DirectDraw and no Direct3D 6: it neither links `ddraw` nor sees DirectX 6's headers, and every unit can
include `<d3d8.h>`. Upstream's shared units include `<d3d.h>` and `<ddraw.h>` for both targets; on the TL's include
path `include/dx8/d3d.h` stands for `<d3d8.h>` (the types the game's headers share with Direct3D: `D3DVECTOR`,
`D3DMATRIX`, `D3DCOLOR`, ...) and `include/dx8/ddraw.h` declares nothing, so a DirectDraw name in a TL unit does not
compile. The shared headers keep their DirectDraw and Direct3D 6 declarations to the exe (`#ifndef DCP_TARGET_tl`:
`dd_vesa.h`, `dd_vesa_types.h`, `d3_d3d.h`, `d3_engine.h`, `ts_texture.h`, `surf.h`, `d2.h`'s `d2_GetSurfaceDesc`).

`zig build tl` and `zig build server` build one of them; `zig build` both.

## D3DX

The TL calls D3DX 8, which was a static library of the DirectX 8.1 SDK (`d3dx8.lib`, built with Visual C++ 6) and
is in neither mingw-w64 nor zig. The part the game calls is Zig instead, so the SDK is not needed:

- `include/dx8/d3dx8.h`: that part of D3DX 8, declared as the SDK does (names, types, values, `WINAPI`, the COM
  interfaces' vtable order), on mingw-w64's `d3d8.h`. Only the TL has `include/dx8` on its include path. The C sources call D3DX as
  before.
- `src/zig/d3dx8.zig`: the exports and objects (`ID3DXMesh`, `ID3DXRenderToSurface`, `ID3DXFont`, `ID3DXBuffer`),
  an object of its own linked into the TL only. It sees `d3dx8.h` and `d3d8.h` through the build's translate-c
  (`src/zig/d3dx8_c.h`), and locks the surfaces and buffers for the work in `src/zig/d3dx/`, which does not touch
  Direct3D and is tested on the host (`zig build test`): `math.zig` (matrices, vectors, planes), `image.zig` (the
  pixel formats, D3DX's triangle filter, the colour key, box-filtered mip levels), `dxt.zig` (DXT1/3/5),
  `bmp.zig` (the textures' files) and `mesh.zig` (welding, adjacency, the attribute sort and table).

Compared with the SDK's library on the game's call patterns (its own textures, the shapes' surface copies, the
meshes, render-to-surface; a throwaway harness on a Direct3D 8 device linked against each): the math agrees to
float rounding; uncompressed textures, their scaling and mip levels to 1 of 255; render-to-surface, `DrawSubset`
and the saved screenshot exactly. What differs:

- DXT: another encoder, as close to the source as the SDK's (a mean of 13.4 per pixel against the uncompressed
  image for both on DXT1), closer on the mip levels, which are filtered before compression rather than from the
  compressed level above.
- 16-bit formats are rounded, not dithered (D3DX_FILTER_DITHER, the default filter's, is left out): within one
  step of the SDK's.
- `D3DXWeldVertices` merges every pair of equal vertices (the SDK's only those on faces sharing an edge): fewer
  vertices, the same faces.
- Left out because the game does not use them: other image file formats than BMP, palettes, cube and volume
  textures, `CloneMesh` / `CloneMeshFVF` to another vertex format, point representatives, the font's drawing
  (the game makes a font but never draws with it). They return `E_NOTIMPL`.

## C and Zig

The game is C being moved to Zig a piece at a time:

- `src/*.c`: the C half, compiled by Zig's clang with the MSVC 6 dialect switches below. Every `.c` file
  in `src/` is built (no list to keep).
- `src/zig/root.zig`: the Zig half. Each moved unit is a file next to it (`src/zig/zio.zig`), imported
  from `root.zig`. It compiles to one object linked into the exe.

To move a function or a unit: write it in Zig as an `export fn` with the C name, calling convention and
types (`c_int`, `c_ulong`, `[*c]T`, ...), and delete the C definition in the same commit. The remaining C
callers link to it unchanged, through the same `include/` prototype. Zig code calls C through `extern`
declarations (or `@cImport` of an `include/` header).

A unit with more to it than a few functions gets a Zig API of its own, and its exports become a thin C layer
next to it: `src/zig/vfs.zig` (the virtual file system) is a `Vfs` value with an `Allocator`, returns errors,
uses slices and counts bytes, and calls `src/zig/zio.zig` (the compression, which takes its files from the
caller); `src/zig/vfs_c.zig` is `include/vfs.h`: the game's one `Vfs` with `std.heap.c_allocator`, the C
half's mode strings and return codes, the original's quirks of the C interface, and the messages
(`err_Message`). When the C callers move to Zig they call the Zig API, and the C layer is deleted.

`zig build test` runs the Zig half's unit tests on the host (64-bit, so tests cannot call into the C half;
the vfs's run on Windows only, on a tree they write to a temporary directory under `.zig-cache/tmp`), the zio
tests: `zio.zig` with `std.testing.allocator` (leaks fail), tested for what the game relies on, all in memory
(no files, no install), D3DX's (`src/zig/d3dx/`, on the host, with `std.testing.allocator`), and
`tools/stage.zig`'s tests (the `game.ini` rewrite), in memory too.

The entry point stays the C `WinMain`, which is why the Zig half is an object and not the exe's root module.

## Requirements

- Zig 0.17.1
- SDL3's MinGW development package (`tools\bootstrap.cmd` installs it into `.toolchain/sdl3`)
- the decoders' headers, `pl_mpeg.h` and `dr_mp3.h` (`tools\bootstrap.cmd` downloads them, pinned to a commit and
  checked by SHA-256, into `.toolchain/pl_mpeg` and `.toolchain/dr_mp3`)

On Windows, `tools\bootstrap.cmd` installs the pinned version into `.toolchain/zig` in the repository
(gitignored). It needs no admin rights and changes nothing outside the repository (no `PATH`, no
registry), so it does not conflict with other Zig installs. Re-running the script skips what is installed;
the pinned version and checksum are at the top of `tools/bootstrap.ps1`. Delete `.toolchain/` to remove it.

## Build and run

```bat
tools\bootstrap.cmd
.toolchain\zig\zig build                              :: -> zig-out/bin/reguildx.exe, server.dll (+ .pdb)
.toolchain\zig\zig build stage                        :: and the assets, and stage zig-out/run
.toolchain\zig\zig build run -- DIRECTWINDOW          :: stage, then start the game there (reguildx.exe)
.toolchain\zig\zig build test                         :: the Zig half's unit tests, the zio tests, D3DX's, stage's tests
.toolchain\zig\zig build forms                        :: the install's forms as ZON in zig-out/forms, to read
.toolchain\zig\zig build form -- encode <in.zon> <out.form>   :: the form tool (also decode, unpack, patch, pack)
.toolchain\zig\zig build assets                       :: assets/ applied to the install: zig-out/assets/forms.bin5
```

## Forms

The GUI's windows come from `.form` files in the install's `Resources/forms.bin0` (a zip). `src/zig/form.zig`
reads and writes them and turns them into ZON; `tools/form.zig` is the command line around it. A decoded form
starts with the SHA-256 of the original file, and every window and item carries its index as a comment: the
index the code asks for (`d2_GetWinObj(form, window, item)`). Its tests are in memory, on records built by hand
(`zig build test`).

A change to a form is a patch (`src/zig/form_patch.zig`), not a copy of the form: `.original` is the SHA-256 of
the form it changes, and windows and items are named by index (`.@"13"`). A window's fields replace the
original's, an item is replaced whole, an index one past the end appends.
`zig build form -- patch <original.form> <patch.zon> <out.form>` applies one.

The repository's patches are in `assets/`, a folder per archive: `assets/forms/Menu/OPTIONS_GAME.zon` patches
`Menu/OPTIONS_GAME.form` of `forms.bin*` (the highest-ranking archive that holds it, `.bin5` over `.bin0` over
`.bin`, names ignoring case as the game does). `zig build assets` applies them to the install's archives and
zips the results as `zig-out/assets/forms.bin5` (`src/zig/assets.zig`, `src/zig/zip.zig`), which the game's vfs
prefers to the originals: its entries carry the latest date a zip can hold. It re-runs when a file under
`assets/` changes. Only `forms/` and form patches so far.

| option | default |
|---|---|
| `-Ddebt-warnings` | off: show the ~410 loose-typing warnings (see below) |
| `-Doptimize` | `safe`: the Zig half's mode (`debug`, `safe`, `fast`, `small`). The C half is always `-O2`: helpers declared plain `__inline` in headers (`d3_FtoI`, `d3s_MulShr16`, ...) have no out-of-line definition and link only when inlined, and Zig's safe/debug C modes would add UBSan traps |
| `-Dsdl3-dir` | `.toolchain/sdl3`: SDL3's MinGW development package (its `i686-w64-mingw32` half) |
| `-Dgame-dir` | `C:/Program Files/GOG Galaxy/Games/The Guild Gold` (the install, never written) |
| `-Drun-dir` | `run` under the prefix (`-p`, default `zig-out`) |
| `-Dtest-filter` | none: `zig build test` runs only the tests whose name contains it (repeatable) |

Staging (`tools/stage.zig`) links the install's folders into the run directory (junctions) and copies its
ini / dll / asi files once. `Resources`, the game's asset root and where it writes (saves, screenshots, city
files, `gamedata/ai`), is the run's own folder: the install's archives hard linked (copied where the run
directory is on another volume), its `gamedata` copied once (delete `Resources/gamedata` for a fresh copy), and
the `*.bin5` of `zig build assets` copied in (`stage` builds them). `Resources/.staged` marks the folder as
staging's and lists those `*.bin5`, the only files staging removes. A `Resources` junction left by earlier
stagings is replaced (the link removed, never what it points to); a `Resources` folder without `.staged` is
refused. The built binaries go into the run directory: `reguildx.exe`, `SDL3.dll` and
`server/server.dll` (`server` is the run's own folder the same way, holding only the built dll). The run directory's `game.ini` is its own copy: the options menu's settings are kept, staging only
sets `GfxPath` to `<run>\Resources\`, and the window mode comes from the command line (`DIRECTWINDOW` or
`FULLSCREEN`, which override the ini's `Bildmodus`). Delete the file for a fresh copy of the install's.

Debug info: the C half's DWARF is kept in the exe (GDB), and a PDB is written next to it (Visual
Studio, WinDbg, RemedyBG, RAD Debugger). The Zig half's debug info is in the PDB only (Zig emits CodeView
for Windows), so GDB steps through Zig code without source.

A normal quit exits with 1 (`zig build run` expects it).

## Zed

With the Zig extension (Zed's built-in C support brings clangd). After `tools\bootstrap.cmd`:

```bat
.toolchain\zig\zig build cdb
```

writes the two files that hold this checkout's absolute paths (gitignored; run it again after moving the
checkout, adding or removing C files or changing flags, then editor: restart language server):

- `compile_commands.json`: one clang command per C file, for clangd (its background index, and with it
  project-wide references and symbols, covers the files listed). They are `zig cc`'s commands spelled for a
  plain clang, since clangd cannot ask `zig.exe` for its headers and clang does not parse zig's target
  name: target `i386-unknown-windows-gnu`, zig's system headers (`-nostdinc`, `-isystem`), the macros
  zig's driver adds (`zig cc -###`), then the build's flags and macros. They describe the build without
  options.
- `.zed/settings.json`: ZLS and zig from `.toolchain` (ZLS takes only an absolute `zig_exe_path`, and
  without a pinned binary the extension downloads the latest ZLS), clangd without automatic `#include`
  insertion (include order matters here), and `zig-out` (its run directories link into the game install)
  and `.zig-cache` kept out of the project scan. Generated on every run: change `tools/cdb.zig`, not the
  file.

Committed:

- `.clangd`: clangd's own settings. The MS-style `__asm` blocks of the units the TL build does not compile
  are errors to clangd (it has no x86 assembler): that diagnostic is suppressed, and the error limit is off
  so they do not end the others.
- `.zed/tasks.json`: `zig build`, `run` windowed (`zig-out/play`, `DIRECTWINDOW`) and
  fullscreen (plain, `zig-out/plain`, `FULLSCREEN`), `test` and `cdb` with the bootstrap's zig, from
  task: spawn. The ones tagged `zig-test`, `zig-build-run` and `zig-run` take the place of the Zig
  extension's gutter run buttons, which call a `zig` from `PATH`: a test runs through `zig build test
  -Dtest-filter=<name>`, a tool's `main` through `zig run`, and the game's windowed setup is the build-run.

## Modernization debt

The first port kept the MSVC 6 dialect alive with compiler switches. Removing each of these is a
follow-up step:

- MS-style `__asm` blocks: none in the built units, which compile without `-fms-extensions` (an
  `__asm` block is an error there). The original's inline-asm copy / zero / fill macros are `memset` /
  `memcpy`, its `fistp` conversions `lrintf`. The units the TL build replaces (`dd_vesa.c`, `dd_color.c`,
  `shp_asm.c`, and `d3s.c`, `d3_anim.c`, `d3_d3d.c`, `d3_engine.c`, `d3_fl.c`, `shp.c` outside `src/tl/`)
  keep their asm. Left of the MSVC dialect: `GAPDATA`'s `__declspec(align(1))` (ignored, with a warning:
  1 is a byte array's alignment anyway) and the `i64` suffix of the unused `HE_WALK_BUILDINGS` copies in
  the other `he*.c` units.
- `-Wno-error=incompatible-pointer-types`: 4 COM out-parameters passed as `void **` (`d3_d3d.c`,
  `Dd_vesa.c`).
- `-Wno-error=return-mismatch`: upstream keeps a bare `return;` in an `int` function where it matches the
  original's code (`cm_RunWedding`'s two guards, `@original`).
- Together with `incompatible-function-pointer-types` (232) and `deprecated-non-prototype`
  (175) these are ~410 warnings, hidden unless `REGUILDX_DEBT_WARNINGS=ON`.
- `-fno-strict-aliasing -fwrapv -fno-delete-null-pointer-checks`: type punning and other UB assumed safe.
- `-fno-auto-import`: extern data is addressed directly (no `.refptr` indirection; no data comes from a DLL).
- `--disable-dynamicbase`: fixed image base until the code is known to be ASLR-clean.
- About 230 function-pointer cast macros (`#define f ((type (*)(...))g)`, most marked `@original`) call
  a function through a prototype other than its own. Some depended on MSVC 6 code generation (for
  example `d2_PlaceMainWindow` relied on a tail jump to forward an undeclared argument). Each needs
  checking; it misbehaves silently, not at compile time.
- Asm that reads registers left over by its caller (`d2_ShpDarken16`'s `edx`/`esi`, in `shp_asm.c`, which
  the TL build does not compile).

## SDL3

The game window and its event loop are SDL3's: `src/sdl3/sdl3_platform.c` (`include/sdl3_platform.h`), the first
step of moving the platform layer to SDL3. The window's Win32 handle is `main_Window`, so Direct3D 8
and the game's own window calls use it as the original's window. `main_CreateWindow`
and `main_DestroyWindow` (`main.c`) and `sv_PumpMessages` (`sv.c`) call it. Of the original's window procedure
(`main_WindowProc`) what still matters is reached from SDL3's events: the window closed sets `main_QuitProgram`,
the window's focus gained or lost (the original's `WM_ACTIVATEAPP`: the game window is the program's only one)
calls `main_ActivateApp`, and the sound's posted message
`0x7e7` (an output that did not resume) is taken through SDL's Windows message hook (`sfx_Reacquire`); paint, erase and power messages are
SDL3's. SDL3 pins a window that is not resizable to its own size, which would keep the game's `MoveWindow` /
`SetWindowPos` (the screen mode's client area) from sizing it: the window is subclassed to answer
`WM_GETMINMAXINFO` without those limits. Timing is not SDL3's yet.

Input is SDL3's: `src/sdl3/sdl3_input.c` turns SDL3's keyboard and mouse events into the records DirectInput's
buffered devices gave (`DIK_*` scan codes, `DIMOFS_*` offsets, 0x80 for a key or button down), so `di_input.c`
reads them as before and the game's key codes, `kb_Down` and `kb_Map_tbl` stay. The full screen's mouse is SDL3's
relative mode (the original's exclusive, relative mouse with the game's own pointer); in a window the pointer
follows the system cursor, mapped from the window into the frame. The keyboard is never grabbed, so Alt+Tab
works (the original's exclusive keyboard kept it from the system). `kb_BuildMap` asks SDL3 for the key of each
character (`sdl3_KeyOfChar`, the original's `VkKeyScan`).

The movies (the intro's, the outro) play in the game window, not in DirectShow's full screen window of their own:
`mov.c` keeps the game's calls (`mov_Open` / `mov_Play`) and `src/sdl3/sdl3_movie.c` plays the file.
[pl_mpeg](https://github.com/phoboslab/pl_mpeg) (MIT, one header in `.toolchain/pl_mpeg` from `tools\bootstrap.cmd`,
compiled by `third_party/pl_mpeg/pl_mpeg.c`) decodes the MPEG-1 system stream. The video is drawn with GDI, centred in the
window with its shape kept and black bars around it (the original stretched it over the screen). GDI works
because the intro plays before the Direct3D device exists and the outro while it does, and the device is always
windowed. The audio goes to an SDL3 audio stream. Space or Escape skips the movie, as before.

Sound is SDL3's: `sfx.c` keeps the game's outputs,
samples and streams (`msx.c` plays the music and ambient tracks through it, `sblib.c` the sample banks) and
`src/sdl3/sdl3_sound.c` mixes them. Each output (the samples', the music's, the ambience's) is a mixer on an SDL3
audio stream of the default playback device, in float stereo at its rate, filled by SDL3's callback; SDL3 converts
and mixes the outputs. Volumes and pans are 0..127 (pan 64 centred), a loop count 0 plays
for ever, and the statuses the game tests are 2 done, 4 playing. A sample's file image (a bank entry: WAV, mostly IMA
ADPCM, decoded by SDL3, or MP3) is decoded and converted when it is set; a stream's file (the `msx` MP3s) is
decoded while it plays, with a seek table for `msx`'s resumed tracks.
[dr_mp3](https://github.com/mackron/dr_libs) (public domain or MIT-0, one header in `.toolchain/dr_mp3` from
`tools\bootstrap.cmd`, compiled by `third_party/dr_mp3/dr_mp3.c`) decodes the MP3s. The game inactive pauses the outputs, active resumes them.

`FULLSCREEN` is a borderless window over the display (SDL3's full screen on the desktop's display mode), not the
original's exclusive mode: the Direct3D 8 device is always windowed (`main_OpenScreen`), its back buffer the
screen mode's size in the desktop's format (the original's full screen took a 16-bit mode), and `dd_Flip`
presents it into the largest rectangle of the window that keeps its shape (`sdl3_GetPresentRect`; in a window,
all of the client area). The bars around it are painted black by the window's `WM_PAINT`. A destination
rectangle needs a copied back buffer: the swap chain is `D3DSWAPEFFECT_COPY` with one back buffer (the original's
`DISCARD` with two).

The build links SDL3 dynamically through the package's import library, and `zig build stage` copies `SDL3.dll`
next to the exe. A static SDL3 (built by zig) can replace the package later without changing the code.
