//! The build: `zig build` (see BUILDING.md).
//!
//! The game is C (src/*.c) being moved to Zig (src/zig/) a piece at a time. Both are compiled by the same
//! zig and linked into one exe:
//!
//!   src/zig/root.zig   the Zig half, one object: its `export fn`s replace C functions by name (the C file or
//!                      function goes away in the same commit), and it can call C through include/ headers
//!   src/*.c            the C half, compiled by zig's clang with the MSVC 6 dialect crutches below
//!
//! Target: 32-bit Windows (x86-windows-gnu, zig's bundled mingw-w64), like the original.

const std = @import("std");

pub fn build(b: *std.Build) void {
    const target = b.resolveTargetQuery(.{ .cpu_arch = .x86, .os_tag = .windows, .abi = .gnu });
    // The Zig half's mode. Default safe: it keeps its safety checks (bounds, overflow) at full speed.
    const optimize = b.option(std.builtin.OptimizeMode, "optimize", "the Zig half's optimization mode (default: safe)") orelse .safe;

    const fix_16bpp = b.option(bool, "fix-16bpp", "16-bit back buffer in a window (dd_vesa)") orelse false;
    const frame_dump = b.option(bool, "frame-dump", "frame dumps (dd_vesa, d3_d3d, shp, gfx, d2)") orelse false;
    const debt_warnings = b.option(bool, "debt-warnings", "show the ~410 loose-typing warnings of the decompilation") orelse false;
    const dxsdk81 = b.option([]const u8, "dxsdk81", "the DirectX 8.1 SDK (the TL links its d3dx8.lib)") orelse "C:/Tools/DXSDK81";
    const sdl3 = b.option(bool, "sdl3", "the TL's window and message loop on SDL3 (REA_SDL3, src/sdl3/)") orelse false;
    const sdl3_dir = b.option([]const u8, "sdl3-dir", "SDL3's MinGW development package (default: .toolchain/sdl3, tools/bootstrap)") orelse
        (b.root.joinString(b.graph.arena, ".toolchain/sdl3") catch @panic("OOM"));
    // the package's 32-bit half: include/, lib/libSDL3.dll.a, bin/SDL3.dll
    const sdl3_arch = b.pathJoin(&.{ sdl3_dir, "i686-w64-mingw32" });
    const game_dir = b.option([]const u8, "game-dir", "the game install (never written)") orelse
        "C:/Program Files/GOG Galaxy/Games/The Guild Gold";
    const run_dir: std.Build.LazyPath = if (b.option([]const u8, "run-dir", "the run directory staged by `zig build stage` (default: <prefix>/run)")) |dir|
        b.graph.cwdRelativePath(dir)
    else
        b.graph.path(.install_prefix, "run");

    // ---- the Zig half -------------------------------------------------------------------------------------
    const zig_mod = b.createModule(.{
        .root_source_file = b.path("src/zig/root.zig"),
        .target = target,
        .optimize = optimize,
        .link_libc = true,
    });
    zig_mod.addIncludePath(b.path("include"));
    // An object, not the exe's root module: the entry point is the C WinMain, and an exe root module would
    // make zig's start code add its own.
    const zig_obj = b.addObject(.{ .name = "reguildx_zig", .root_module = zig_mod });

    // ---- the C half: three artifacts, one source tree ----------------------------------------------------
    // GildeGold.exe (DirectDraw / Direct3D 6), GildeGold_TL.exe (the same game on Direct3D 8: src/tl/ replaces
    // some of the exe's units) and server.dll (the network game's host: src/srv/ and some of the exe's units). The
    // sources tell them apart by DCP_TARGET_exe / _tl / _server, as upstream's build defines them.
    const c_flags = cFlags(b, debt_warnings);
    var rea_macros: std.ArrayList([]const u8) = .empty;
    if (fix_16bpp) rea_macros.append(b.graph.arena, "REA_FIX_16BPP=1") catch @panic("OOM");
    if (frame_dump) rea_macros.append(b.graph.arena, "REA_FRAME_DUMP=1") catch @panic("OOM");

    const exe_sources = exeSources(b);
    const tl_sources = tlSources(b, exe_sources);
    const exe_macros = concat(b, &.{
        // The exe was written against the DirectX 6/7 SDK: DirectInputCreate is gone from the default (8) dinput.h.
        // (The TL's di_input.c asks for 8 itself.)
        &.{ "DCP_TARGET_exe=1", "DIRECTINPUT_VERSION=0x0700" },
        rea_macros.items,
    });
    const tl_macros = concat(b, &.{ &.{"DCP_TARGET_tl=1"}, rea_macros.items, if (sdl3) &.{"REA_SDL3=1"} else &.{} });
    const tl_sdl3_sources: []const []const u8 = if (sdl3) &.{"src/sdl3/sdl3_platform.c"} else &.{};
    const server_macros: []const []const u8 = &.{"DCP_TARGET_server=1"};

    // Miles Sound System: no import library ships with it; build one from the definition file.
    const dlltool = b.addSystemCommand(&.{ b.graph.zig_exe, "dlltool", "-m", "i386", "-d" });
    dlltool.addFileArg(b.path("third_party/mss32/mss32.def"));
    dlltool.addArg("-l");
    const mss32_lib = dlltool.addOutputFileArg("libmss32.a");

    // GildeGold.exe
    const exe_mod = cModule(b, target, c_flags, exe_sources, exe_macros);
    exe_mod.addObject(zig_obj);
    addGuidLibs(b, exe_mod);
    exe_mod.addObjectFile(mss32_lib);
    for ([_][]const u8{ "ddraw", "dinput", "ole32", "winmm", "ws2_32", "gdi32", "user32", "advapi32", "kernel32" }) |lib|
        exe_mod.linkSystemLibrary(lib, .{});
    const exe = b.addExecutable(.{ .name = "reguildx", .root_module = exe_mod });
    exe.subsystem = .windows;
    // Fixed base like the original (stable addresses for debugging; the code has not been audited for ASLR yet).
    exe.linker_dynamicbase = false;
    b.installArtifact(exe);

    // GildeGold_TL.exe: Direct3D 8 (mingw's d3d8 / dinput8) and D3DX 8, a static library of the DirectX 8.1 SDK
    // (-Ddxsdk81: its lib/d3dx8.lib; include/dx8/d3dx8.h declares the part the TL uses)
    const tl_mod = cModule(b, target, c_flags, concat(b, &.{ tl_sources, tl_sdl3_sources }), tl_macros);
    tl_mod.addIncludePath(b.path("include/dx8"));
    // -Dsdl3: the window and the message loop on SDL3 (src/sdl3/), linked to SDL3.dll through the package's import
    // library (staged next to the exe)
    if (sdl3) {
        tl_mod.addIncludePath(.{ .cwd_relative = b.pathJoin(&.{ sdl3_arch, "include" }) });
        tl_mod.addObjectFile(.{ .cwd_relative = b.pathJoin(&.{ sdl3_arch, "lib", "libSDL3.dll.a" }) });
    }
    tl_mod.addObject(zig_obj);
    // a copy with the VC6 CodeView sections marked for removal (tools/coff_nodebug.zig: lld cannot read them)
    const coff_nodebug = b.addExecutable(.{
        .name = "coff_nodebug",
        .root_module = b.createModule(.{ .root_source_file = b.path("tools/coff_nodebug.zig"), .target = b.graph.host, .optimize = .debug }),
    });
    const nodebug_run = b.addRunArtifact(coff_nodebug);
    nodebug_run.addFileArg(.{ .cwd_relative = b.pathJoin(&.{ dxsdk81, "lib", "d3dx8.lib" }) });
    tl_mod.addObjectFile(nodebug_run.addOutputFileArg("d3dx8.lib"));
    // the VC6 runtime pieces d3dx8.lib needs that mingw-w64 has not
    tl_mod.addCSourceFiles(.{ .root = b.path("third_party/d3dx8"), .files = &.{"vc6_crt.c"}, .flags = &.{"-std=gnu17"} });
    // d3dx8.lib's objects name uuid.lib (zig links mingw's uuid already) and VC6's libci.lib (iostreams, nothing of
    // it used) as default libraries: empty archives under those names satisfy the linker's search
    const no_libs = b.addWriteFiles();
    _ = no_libs.add("libuuid.a", "!<arch>\n");
    _ = no_libs.add("liblibci.a", "!<arch>\n");
    tl_mod.addLibraryPath(no_libs.getDirectory());
    addGuidLibs(b, tl_mod);
    tl_mod.addObjectFile(mss32_lib);
    for ([_][]const u8{ "d3d8", "dinput8", "ddraw", "uuid", "ole32", "winmm", "ws2_32", "gdi32", "user32", "advapi32", "kernel32" }) |lib|
        tl_mod.linkSystemLibrary(lib, .{});
    const tl = b.addExecutable(.{ .name = "reguildx_tl", .root_module = tl_mod });
    tl.subsystem = .windows;
    tl.linker_dynamicbase = false;
    b.installArtifact(tl);

    // server.dll: exports Init and Exit (src/server.def). The vfs is the Zig half's, as in the exe.
    const server_mod = cModule(b, target, c_flags, &server_sources, server_macros);
    server_mod.addObject(zig_obj);
    for ([_][]const u8{ "ws2_32", "winmm", "user32", "kernel32" }) |lib|
        server_mod.linkSystemLibrary(lib, .{});
    const server = b.addLibrary(.{
        .name = "server",
        .linkage = .dynamic,
        .root_module = server_mod,
        .win32_module_definition = b.path("src/server.def"),
    });
    b.installArtifact(server);

    b.step("exe", "build GildeGold.exe only (zig-out/bin/reguildx.exe)").dependOn(&b.addInstallArtifact(exe, .{}).step);
    b.step("tl", "build GildeGold_TL.exe only (zig-out/bin/reguildx_tl.exe)").dependOn(&b.addInstallArtifact(tl, .{}).step);
    b.step("server", "build server.dll only (zig-out/bin/server.dll)").dependOn(&b.addInstallArtifact(server, .{}).step);

    // ---- cdb: compile_commands.json for clangd, and Zed's settings (BUILDING.md) ------------------------------
    const cdb_tool = b.addExecutable(.{
        .name = "cdb",
        .root_module = b.createModule(.{
            .root_source_file = b.path("tools/cdb.zig"),
            .target = b.graph.host,
            .optimize = .debug,
        }),
    });
    const cdb_run = b.addRunArtifact(cdb_tool);
    cdb_run.addArg(b.graph.zig_exe);
    cdb_run.addDirectoryArg(b.path("."));
    cdb_run.addArgs(c_flags);
    cdb_run.addArg("-Iinclude"); // the commands run in the project directory
    // each file once, with the first artifact's macros that compiles it: the exe's, then the TL's and the server's own
    const cdb_groups = [_]struct { macros: []const []const u8, sources: []const []const u8, includes: []const []const u8 }{
        .{ .macros = exe_macros, .sources = exe_sources, .includes = &.{} },
        .{ .macros = tl_macros, .sources = concat(b, &.{ tl_sources, tl_sdl3_sources }), .includes = if (sdl3)
            concat(b, &.{ &.{"-Iinclude/dx8"}, &.{b.fmt("-I{s}", .{b.pathJoin(&.{ sdl3_arch, "include" })})} })
        else
            &.{"-Iinclude/dx8"} },
        .{ .macros = server_macros, .sources = &server_sources, .includes = &.{} },
    };
    for (cdb_groups) |g| {
        cdb_run.addArg("--group");
        cdb_run.addArgs(g.includes);
        for (g.macros) |m| cdb_run.addArg(b.fmt("-D{s}", .{m}));
        cdb_run.addArg("--");
        cdb_run.addArgs(g.sources);
    }
    cdb_run.has_side_effects = true;
    b.step("cdb", "write compile_commands.json and .zed/settings.json (editors; BUILDING.md)").dependOn(&cdb_run.step);

    // ---- form: the .form files as ZON (tools/form.zig) ----------------------------------------------------------
    // assets.zig with form_patch.zig, form.zig and zip.zig, from the Zig half (the game will patch at start too)
    const assets_mod = b.createModule(.{ .root_source_file = b.path("src/zig/assets.zig"), .target = b.graph.host, .optimize = .debug });
    const form_tool = b.addExecutable(.{
        .name = "form",
        .root_module = b.createModule(.{
            .root_source_file = b.path("tools/form.zig"),
            .target = b.graph.host,
            .optimize = .debug,
            .imports = &.{.{ .name = "assets", .module = assets_mod }},
        }),
    });
    const form_run = b.addRunArtifact(form_tool);
    form_run.addPassthruArgs();
    b.step("form", "the form tool: `zig build form -- decode|unpack|encode|patch ...`").dependOn(&form_run.step);

    // every original form as ZON in <prefix>/forms, to read (not used by the build)
    const forms_run = b.addRunArtifact(form_tool);
    forms_run.addArgs(&.{ "unpack", b.pathJoin(&.{ game_dir, "Resources", "forms.bin0" }) });
    forms_run.addDirectoryArg(b.graph.path(.install_prefix, "forms"));
    forms_run.has_side_effects = true;
    b.step("forms", "unpack the install's forms as ZON into <prefix>/forms").dependOn(&forms_run.step);

    // ---- assets: the patches in assets/ applied to the install's archives, as <prefix>/assets/forms.bin5 ---------
    const pack_run = b.addRunArtifact(form_tool);
    pack_run.addArgs(&.{ "pack", b.pathJoin(&.{ game_dir, "Resources" }) });
    pack_run.addDirectoryArg(b.path("assets"));
    for (listAssets(b, "assets")) |f| pack_run.addFileInput(b.path(f));
    const packed_dir = pack_run.addOutputDirectoryArg("assets");
    const install_assets = b.addInstallDirectory(.{ .source_dir = packed_dir, .install_dir = .prefix, .install_subdir = "assets" });
    b.step("assets", "apply assets/ to the install's archives: <prefix>/assets/forms.bin5").dependOn(&install_assets.step);

    // ---- stage: the run directory against the game install, with the assets ---------------------------------
    const stage_mod = b.createModule(.{
        .root_source_file = b.path("tools/stage.zig"),
        .target = b.graph.host,
        .optimize = .debug,
    });
    const stager = b.addExecutable(.{ .name = "stage", .root_module = stage_mod });
    const stage_run = b.addRunArtifact(stager);
    stage_run.addArg(game_dir);
    stage_run.addDirectoryArg(run_dir);
    stage_run.addArtifactArg(exe);
    stage_run.addArtifactArg(tl);
    stage_run.addArtifactArg(server);
    stage_run.addDirectoryArg(packed_dir);
    if (sdl3) stage_run.addFileArg(.{ .cwd_relative = b.pathJoin(&.{ sdl3_arch, "bin", "SDL3.dll" }) });
    stage_run.has_side_effects = true;
    const stage = b.step("stage", "build, then stage the run directory (links to the install, its own Resources and game.ini)");
    stage.dependOn(&stage_run.step);
    stage.dependOn(b.getInstallStep());

    // ---- run: stage, then start the staged game in its run directory (`zig build run -- DIRECTWINDOW`) --------
    const game = std.Build.Step.Run.create(b, "run GildeGold.exe");
    game.addFileArg(run_dir.path(b, "GildeGold.exe"));
    game.addPassthruArgs();
    game.setCwd(run_dir);
    game.expectExitCode(1); // a normal quit exits with 1
    game.has_side_effects = true;
    game.step.dependOn(stage);
    b.step("run", "stage, then start the game (arguments after --, e.g. DIRECTWINDOW or FULLSCREEN)").dependOn(&game.step);

    const game_tl = std.Build.Step.Run.create(b, "run GildeGold_TL.exe");
    game_tl.addFileArg(run_dir.path(b, "GildeGold_TL.exe"));
    game_tl.addPassthruArgs();
    game_tl.setCwd(run_dir);
    game_tl.has_side_effects = true;
    game_tl.step.dependOn(stage);
    b.step("run-tl", "stage, then start the TL game (GildeGold_TL.exe; arguments after --)").dependOn(&game_tl.step);

    // ---- test: the Zig half's unit tests (run on the host, so they cannot call into the C half) ------------
    const test_filters = b.option([]const []const u8, "test-filter", "run only the tests whose name contains this (repeatable)") orelse &.{};
    const tests = b.addTest(.{
        .filters = test_filters,
        .root_module = b.createModule(.{
            .root_source_file = b.path("src/zig/root.zig"),
            .target = b.graph.host,
            .optimize = optimize,
            .link_libc = true, // vfs.zig and vfs_c.zig: stdio, malloc
        }),
    });
    const test_step = b.step("test", "run the Zig half's unit tests, the zio tests and the tools' tests");
    test_step.dependOn(&b.addRunArtifact(tests).step);
    const stage_test = b.addTest(.{ .name = "stage_test", .filters = test_filters, .root_module = stage_mod });
    test_step.dependOn(&b.addRunArtifact(stage_test).step);
    const coff_test = b.addTest(.{ .name = "coff_nodebug_test", .filters = test_filters, .root_module = coff_nodebug.root_module });
    test_step.dependOn(&b.addRunArtifact(coff_test).step);

    // The zio tests (the compression the game uses): zio.zig with std.testing.allocator (leaks fail). On Windows
    // they run as the game's own 32-bit target.
    const zio_target = if (b.graph.host.result.os.tag == .windows) target else b.graph.host;
    const zio_mod = b.createModule(.{
        .root_source_file = b.path("tests/zio_test.zig"),
        .target = zio_target,
        .optimize = optimize,
    });
    zio_mod.addImport("zio", b.createModule(.{
        .root_source_file = b.path("src/zig/zio.zig"),
        .target = zio_target,
        .optimize = optimize,
    }));
    const zio_test = b.addTest(.{ .name = "zio_test", .filters = test_filters, .root_module = zio_mod });
    test_step.dependOn(&b.addRunArtifact(zio_test).step);
}

/// Dialect crutches inherited from the MSVC 6 original; each one is a modernization item (BUILDING.md).
fn cFlags(b: *std.Build, debt_warnings: bool) []const []const u8 {
    var flags: std.ArrayList([]const u8) = .empty;
    flags.appendSlice(b.graph.arena, &.{
        "-std=gnu17",
        "-fms-extensions", // __declspec, MS-style __asm { } blocks, the i64 literal suffix
        "-fno-strict-aliasing", // the code type-puns
        "-fwrapv", // and relies on wrapping arithmetic
        "-fno-delete-null-pointer-checks",
        "-fno-auto-import", // extern data is addressed directly (the asm blocks need every register)
        // Loose typing MSVC 6 accepted with a warning; modern clang rejects it by default.
        "-Wno-error=incompatible-pointer-types",
        "-Wno-error=return-mismatch",
        "-g",
        "-gdwarf",
    }) catch @panic("OOM");
    if (!debt_warnings) flags.appendSlice(b.graph.arena, &.{
        "-Wno-deprecated-non-prototype",
        "-Wno-incompatible-pointer-types",
        "-Wno-incompatible-function-pointer-types",
    }) catch @panic("OOM");
    return flags.items;
}

/// Every file under `sub_path` (a directory argument alone is not hashed: each file is an input of its own).
fn listAssets(b: *std.Build, sub_path: []const u8) []const []const u8 {
    const io = b.graph.io;
    const full = b.root.joinString(b.graph.arena, sub_path) catch @panic("OOM");
    var dir = std.Io.Dir.cwd().openDir(io, full, .{ .iterate = true }) catch |err|
        std.debug.panic("cannot open {s}: {t}", .{ sub_path, err });
    defer dir.close(io);
    // as listCSources: a file added or removed in any folder re-runs the configuration
    b.dependOnDirectoryContents(b.path(sub_path));
    var files: std.ArrayList([]const u8) = .empty;
    var walker = dir.walk(b.graph.arena) catch @panic("OOM");
    while (walker.next(io) catch |err| std.debug.panic("cannot list {s}: {t}", .{ sub_path, err })) |entry| {
        const path = b.pathJoin(&.{ sub_path, entry.path });
        switch (entry.kind) {
            .directory => b.dependOnDirectoryContents(b.path(path)),
            .file => files.append(b.graph.arena, path) catch @panic("OOM"),
            else => {},
        }
    }
    return files.items;
}

/// server.dll's units (upstream's CMakeLists.txt's SERVER_UNITS, in its order), but for those the Zig half replaces
/// (vfs.c and zlib: the vfs is src/zig/vfs.zig, the compression src/zig/zio.zig) and src/srv/compress.c (zlib's
/// compress2, kept upstream for the byte match: nothing calls it).
const server_sources = [_][]const u8{
    "src/srv/udp.c",     "src/err.c",         "src/mem.c",         "src/net.c",    "src/tr.c",
    "src/server_main.c", "src/srv/srv_net.c", "src/srv/amt.c",     "src/srv/ai.c", "src/srv/ahm.c",
    "src/ahm_net.c",     "src/srv/gv.c",      "src/srv/cmfight.c", "src/srv/cm.c", "src/srv/grave.c",
    "src/srv/gs.c",      "src/srv/hmt.c",     "src/srv/ls.c",      "src/lb.c",     "src/rd.c",
    "src/srv/f3gm.c",    "src/srv/f3gmt.c",
};

/// The server's units directly in src/ that are not the exe's.
const server_only = [_][]const u8{ "src/lb.c", "src/server_main.c" };

/// The exe's units the TL does without (upstream's CMakeLists.txt, the TL's units): dd_vesa (src/tl/d8_vesa.c in its
/// place), d3_shade (d3_light's in the TL), dd_color (d8_vesa's), surf and shp_asm (DirectDraw surface scaling and the
/// 8-bit shape blitters: no code, data or caller in the TL).
const tl_dropped = [_][]const u8{ "src/dd_vesa.c", "src/d3_shade.c", "src/dd_color.c", "src/shp_asm.c" };

/// GildeGold.exe: every .c file directly in src/ but the server's own (a C file moved to Zig is simply deleted).
fn exeSources(b: *std.Build) []const []const u8 {
    var files: std.ArrayList([]const u8) = .empty;
    for (listCSources(b, "src")) |f| {
        if (!contains(&server_only, f)) files.append(b.graph.arena, f) catch @panic("OOM");
    }
    return files.items;
}

/// GildeGold_TL.exe: the exe's units, a file in src/tl/ in place of its namesake in src/ (or added: d8_vesa.c),
/// without tl_dropped.
fn tlSources(b: *std.Build, exe_sources: []const []const u8) []const []const u8 {
    const tl_own = listCSources(b, "src/tl");
    var files: std.ArrayList([]const u8) = .empty;
    for (exe_sources) |f| {
        if (contains(&tl_dropped, f)) continue;
        const name = std.fs.path.basename(f);
        const replaced = for (tl_own) |t| {
            if (std.mem.eql(u8, std.fs.path.basename(t), name)) break t;
        } else f;
        files.append(b.graph.arena, replaced) catch @panic("OOM");
    }
    for (tl_own) |t| {
        if (!contains(files.items, t)) files.append(b.graph.arena, t) catch @panic("OOM");
    }
    return files.items;
}

fn contains(list: []const []const u8, s: []const u8) bool {
    for (list) |x| if (std.mem.eql(u8, x, s)) return true;
    return false;
}

fn concat(b: *std.Build, lists: []const []const []const u8) []const []const u8 {
    return std.mem.concat(b.graph.arena, []const u8, lists) catch @panic("OOM");
}

/// A C module of the game: the C half's settings, its sources (paths from the project root) and macros (NAME=value).
fn cModule(b: *std.Build, target: std.Build.ResolvedTarget, flags: []const []const u8, sources: []const []const u8, macros: []const []const u8) *std.Build.Module {
    const mod = b.createModule(.{
        .target = target,
        // C is always -O2, whatever the Zig half's mode: helpers declared plain `__inline` in a header (d3_FtoI,
        // d3s_MulShr16, ...) have no out-of-line definition, so they link only when every call is inlined. And
        // zig's safe/debug modes would add UBSan traps, which decompiled C trips.
        .optimize = .fast,
        .link_libc = true,
        .strip = false,
        .sanitize_c = .off,
        .stack_protector = false,
    });
    mod.addIncludePath(b.path("include"));
    mod.addCSourceFiles(.{ .root = b.path("."), .files = sources, .flags = flags });
    for (macros) |m| {
        const eq = std.mem.indexOfScalar(u8, m, '=').?;
        mod.addCMacro(m[0..eq], m[eq + 1 ..]);
    }
    return mod;
}

/// GUID-only libraries mingw ships as source: zig has their sources but no prebuilt archive.
fn addGuidLibs(b: *std.Build, mod: *std.Build.Module) void {
    mod.addCSourceFiles(.{
        .root = b.graph.path(.zig_lib, "libc/mingw/libsrc"),
        .files = &.{ "dxguid.c", "strmiids.c" },
    });
}

/// Every .c file directly in `sub_path`, as paths from the project root, sorted.
fn listCSources(b: *std.Build, sub_path: []const u8) []const []const u8 {
    // The configuration is cached: without this, a .c file added or removed (a unit moved to Zig) keeps the
    // stale list until build.zig itself changes.
    b.dependOnDirectoryContents(b.path(sub_path));
    const io = b.graph.io;
    const full = b.root.joinString(b.graph.arena, sub_path) catch @panic("OOM");
    var dir = std.Io.Dir.cwd().openDir(io, full, .{ .iterate = true }) catch |err|
        std.debug.panic("cannot open {s}: {t}", .{ sub_path, err });
    defer dir.close(io);
    var files: std.ArrayList([]const u8) = .empty;
    var it = dir.iterate();
    while (it.next(io) catch |err| std.debug.panic("cannot list {s}: {t}", .{ sub_path, err })) |entry| {
        if (entry.kind == .file and std.mem.endsWith(u8, entry.name, ".c"))
            files.append(b.graph.arena, b.fmt("{s}/{s}", .{ sub_path, entry.name })) catch @panic("OOM");
    }
    std.mem.sort([]const u8, files.items, {}, struct {
        fn lt(_: void, x: []const u8, y: []const u8) bool {
            return std.mem.lessThan(u8, x, y);
        }
    }.lt);
    return files.items;
}
