# Building

The game builds with [Zig](https://ziglang.org) (`build.zig`), targeting 32-bit Windows (`x86-windows-gnu`).
Zig is the whole toolchain: it compiles the Zig and the C, links with its bundled lld, and brings the
mingw-w64 headers, CRT and DirectX import libraries, so no Visual Studio, Windows SDK or DirectX SDK is
needed. It also cross-compiles from Linux or macOS.

## C and Zig

The game is C being moved to Zig a piece at a time:

- `src/*.c`: the C half, compiled by Zig's clang with the MSVC 6 dialect switches below. Every `.c` file
  in `src/` is built (no list to keep).
- `src/zig/root.zig`: the Zig half. Each moved unit is a file next to it (`src/zig/adler32.zig`), imported
  from `root.zig`. It compiles to one object linked into the exe.

To move a function or a unit: write it in Zig as an `export fn` with the C name, calling convention and
types (`c_int`, `c_ulong`, `[*c]T`, ...), and delete the C definition in the same commit. The remaining C
callers link to it unchanged, through the same `include/` prototype. Zig code calls C through `extern`
declarations (or `@cImport` of an `include/` header). `zig build test` runs the Zig half's unit tests on
the host (64-bit, so tests cannot call into the C half).

The entry point stays the C `WinMain`, which is why the Zig half is an object and not the exe's root module.

## Requirements

- Zig 0.17.1

On Windows, `tools\bootstrap.cmd` installs the pinned version into `.toolchain/zig` in the repository
(gitignored). It needs no admin rights and changes nothing outside the repository (no `PATH`, no
registry), so it does not conflict with other Zig installs. Re-running the script skips what is installed;
the pinned version and checksum are at the top of `tools/bootstrap.ps1`. Delete `.toolchain/` to remove it.

## Build and run

```bat
tools\bootstrap.cmd
.toolchain\zig\zig build                              :: -> zig-out/bin/reguildx.exe (+ .pdb)
.toolchain\zig\zig build stage                        :: and stage zig-out/run
.toolchain\zig\zig build run -- DIRECTWINDOW          :: stage, then start the game there
.toolchain\zig\zig build stage -Dfix-16bpp -Dframe-dump -p zig-out/play   :: the play options, own prefix
.toolchain\zig\zig build test                         :: the Zig half's unit tests
```

| option | default |
|---|---|
| `-Dfix-16bpp` | off: 16-bit back buffer in a window (`REA_FIX_16BPP`) |
| `-Dframe-dump` | off: frame dumps (`REA_FRAME_DUMP`) |
| `-Ddebt-warnings` | off: show the ~410 loose-typing warnings (see below) |
| `-Doptimize` | `safe`: the Zig half's mode (`debug`, `safe`, `fast`, `small`). The C half is always `-O2`: helpers declared plain `__inline` in headers (`d3_FtoI`, `d3s_MulShr16`, ...) have no out-of-line definition and link only when inlined, and Zig's safe/debug C modes would add UBSan traps |
| `-Dgame-dir` | `C:/Program Files/GOG Galaxy/Games/The Guild Gold` (the install, never written) |
| `-Drun-dir` | `run` under the prefix (`-p`, default `zig-out`) |

Staging (`tools/stage.zig`) links the install's folders into the run directory (junctions) and copies its
ini / dll / asi files once. The run directory's `game.ini` is its own copy and is never rewritten: the
options menu's settings are kept, and the window mode comes from the command line (`DIRECTWINDOW` or
`FULLSCREEN`, which override the ini's `Bildmodus`). Delete the file for a fresh copy of the install's. On
current Windows, DirectDraw only reports 16-bit display modes under the `DWM8And16BitMitigation`
compatibility layer, and without it the game exits during start-up. Staging sets it for the staged exe
(HKCU, `reg add`).

Debug info: the C half's DWARF is kept in the exe (GDB), and a PDB is written next to it (Visual
Studio, WinDbg, RemedyBG, RAD Debugger). The Zig half's debug info is in the PDB only (Zig emits CodeView
for Windows), so GDB steps through Zig code without source.

A normal quit exits with 1 (`zig build run` expects it).

## CLion

With the ZigBrains plugin:

- Settings > Languages & Frameworks > Zig: a toolchain at `.toolchain/zig` with ZLS at
  `.toolchain/zls/zls.exe` (the bootstrap installs both, matching versions), selected for this project.
- Settings > Build, Execution, Deployment > Debugger > Zig: GDB. The bundled LLDB does not run the 32-bit game.
- The shared run configurations are in `.run/`: `windowed` (play options, `zig-out/play`, `DIRECTWINDOW`),
  `fullscreen` (plain, `zig-out/plain`, `FULLSCREEN`) and `tests`. Run builds with `zig build run`;
  Debug builds with `zig build stage` and starts the staged exe under GDB.

- C code insight comes from a compilation database. `zig build cdb` writes `compile_commands.json` (one
  `zig cc` command per C file, with the build's flags, macros and an absolute `-I`) and
  `clion-zig-cc.yaml` (both gitignored). CLion does not know `zig cc`, so the YAML describes it: target
  `i386-unknown-windows-gnu`, zig's system headers, and the predefined macros. They are taken without
  `-fms-extensions`, which makes `__stdcall` / `__cdecl` / `__declspec` keywords CLion's engine cannot
  parse; without it they are macros it can expand.
  - Settings > Build, Execution, Deployment > Custom Compiler > Use custom compiler config:
    `clion-zig-cc.yaml`.
  - Open the folder as a compilation database project: on a fresh checkout (no `.idea/`) CLion offers it
    for the folder holding `compile_commands.json`. An existing `.idea/` keeps its old model; there
    `.idea/misc.xml` needs the link CLion's import writes (a `CompDBSettings` component whose
    `externalProjectPath` is `$PROJECT_DIR$`, and `CompDBWorkspace`). Mark `.toolchain`, `zig-out` (its run
    directories link into the game install) and `.zig-cache` as excluded.
  - After adding or removing C files or changing flags: `zig build cdb`, then Reload Compilation Database
    Project. It describes the build without options (`-Dfix-16bpp -Dframe-dump` on `zig build cdb` for the
    play variant).
- Memory: ZigBrains indexes all of `.toolchain/zig/lib` (about 20,000 files) for Zig navigation; CLion's
  default 2 GB heap runs out next to the C project. Help > Change Memory Settings: 6 GB is enough.

## Modernization debt

The first port kept the MSVC 6 dialect alive with compiler switches. Removing each of these is a
follow-up step:

- `-fms-extensions`: `__declspec`, MS-style `__asm { }` blocks and the `i64` literal suffix (`shp.c`,
  `shp_asm.c`, `d2.c` / `d3_engine.c` fill macros, ...). Replacing them with C makes the code portable
  beyond x86.
- `-Wno-error=incompatible-pointer-types`: 4 COM out-parameters passed as `void **` (`d3_d3d.c`,
  `Dd_vesa.c`).
- `-Wno-error=return-mismatch`: upstream keeps a bare `return;` in an `int` function where it matches the
  original's code (`cm_RunWedding`'s two guards, `@original`).
- Together with `incompatible-function-pointer-types` (232) and `deprecated-non-prototype`
  (175) these are ~410 warnings, hidden unless `REGUILDX_DEBT_WARNINGS=ON`.
- `-fno-strict-aliasing -fwrapv -fno-delete-null-pointer-checks`: type punning and other UB assumed safe.
- `-fno-auto-import`: needed because the asm blocks use every register.
- `--disable-dynamicbase`: fixed image base until the code is known to be ASLR-clean.
- About 230 function-pointer cast macros (`#define f ((type (*)(...))g)`, most marked `@original`) call
  a function through a prototype other than its own. Some depended on MSVC 6 code generation (for
  example `d2_PlaceMainWindow` relied on a tail jump to forward an undeclared argument). Each needs
  checking; it misbehaves silently, not at compile time.
- Asm that reads registers left over by its caller (`d2_ShpDarken16`'s `edx`/`esi`).
