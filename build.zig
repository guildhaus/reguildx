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

    // ---- the C half ---------------------------------------------------------------------------------------
    const exe_mod = b.createModule(.{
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
    const c_sources = listCSources(b, "src");
    const c_flags = cFlags(b, debt_warnings);
    // NAME=value, for the build and the compilation database alike
    var c_macros: std.ArrayList([]const u8) = .empty;
    // The game was written against the DirectX 6/7 SDK: DirectInputCreate is gone from the default (8) dinput.h.
    c_macros.append(b.graph.arena, "DIRECTINPUT_VERSION=0x0700") catch @panic("OOM");
    if (fix_16bpp) c_macros.append(b.graph.arena, "REA_FIX_16BPP=1") catch @panic("OOM");
    if (frame_dump) c_macros.append(b.graph.arena, "REA_FRAME_DUMP=1") catch @panic("OOM");

    exe_mod.addIncludePath(b.path("include"));
    exe_mod.addCSourceFiles(.{ .root = b.path("src"), .files = c_sources, .flags = c_flags });
    for (c_macros.items) |m| {
        const eq = std.mem.indexOfScalar(u8, m, '=').?;
        exe_mod.addCMacro(m[0..eq], m[eq + 1 ..]);
    }

    exe_mod.addObject(zig_obj);

    // GUID-only libraries mingw ships as source: zig has their sources but no prebuilt archive.
    exe_mod.addCSourceFiles(.{
        .root = b.graph.path(.zig_lib, "libc/mingw/libsrc"),
        .files = &.{ "dxguid.c", "strmiids.c" },
    });

    // Miles Sound System: no import library ships with it; build one from the definition file.
    const dlltool = b.addSystemCommand(&.{ b.graph.zig_exe, "dlltool", "-m", "i386", "-d" });
    dlltool.addFileArg(b.path("third_party/mss32/mss32.def"));
    dlltool.addArg("-l");
    exe_mod.addObjectFile(dlltool.addOutputFileArg("libmss32.a"));

    for ([_][]const u8{ "ddraw", "dinput", "ole32", "winmm", "ws2_32", "gdi32", "user32", "advapi32", "kernel32" }) |lib|
        exe_mod.linkSystemLibrary(lib, .{});

    const exe = b.addExecutable(.{ .name = "reguildx", .root_module = exe_mod });
    exe.subsystem = .windows;
    // Fixed base like the original (stable addresses for debugging; the code has not been audited for ASLR yet).
    exe.linker_dynamicbase = false;
    b.installArtifact(exe);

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
    for (c_macros.items) |m| cdb_run.addArg(b.fmt("-D{s}", .{m}));
    cdb_run.addArg("--");
    for (c_sources) |f| cdb_run.addArg(b.fmt("src/{s}", .{f}));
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
    stage_run.addDirectoryArg(packed_dir);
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

    // ---- test: the Zig half's unit tests (run on the host, so they cannot call into the C half) ------------
    const test_filters = b.option([]const []const u8, "test-filter", "run only the tests whose name contains this (repeatable)") orelse &.{};
    const tests = b.addTest(.{
        .filters = test_filters,
        .root_module = b.createModule(.{
            .root_source_file = b.path("src/zig/root.zig"),
            .target = b.graph.host,
            .optimize = optimize,
            .link_libc = true, // the thin C layers (zio_c.zig: stdio, malloc)
        }),
    });
    const test_step = b.step("test", "run the Zig half's unit tests, the zio tests and the tools' tests");
    test_step.dependOn(&b.addRunArtifact(tests).step);
    const stage_test = b.addTest(.{ .name = "stage_test", .filters = test_filters, .root_module = stage_mod });
    test_step.dependOn(&b.addRunArtifact(stage_test).step);

    // The zio tests (the compression the game uses): zio.zig with std.testing.allocator (leaks fail), and
    // include/zio.h (zio_c.zig) as the game calls it. On Windows they run as the game's own 32-bit target.
    const zio_target = if (b.graph.host.result.os.tag == .windows) target else b.graph.host;
    const zio_mod = b.createModule(.{
        .root_source_file = b.path("tests/zio_test.zig"),
        .target = zio_target,
        .optimize = optimize,
        .link_libc = true,
    });
    zio_mod.addImport("game", b.createModule(.{ // the Zig half: zio.zig, and zio_c.zig's zio_* exports
        .root_source_file = b.path("src/zig/root.zig"),
        .target = zio_target,
        .optimize = optimize,
        .link_libc = true,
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

/// Every .c file directly in `sub_path`: a C file moved to Zig is simply deleted, no list to keep.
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
            files.append(b.graph.arena, b.dupe(entry.name)) catch @panic("OOM");
    }
    std.mem.sort([]const u8, files.items, {}, struct {
        fn lt(_: void, x: []const u8, y: []const u8) bool {
            return std.mem.lessThan(u8, x, y);
        }
    }.lt);
    return files.items;
}
