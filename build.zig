//! The build: `zig build` (see README.md).
//!
//! The game is C (src/*.c) being moved to Zig (src/zig/) a piece at a time. Both are compiled by the same
//! zig and linked into one exe:
//!
//!   src/zig/root.zig   the Zig half, one object: its `export fn`s replace C functions by name (the C file or
//!                      function goes away in the same commit), and it can call C through include/ headers
//!   src/zig/sim/       the sim, the game's state and rules in Zig: an object of its own (sim_c.zig its exports),
//!                      the only Zig code that sees the C records, translated from include/ (world.zig)
//!   src/*.c            the C half, compiled by zig's clang with the MSVC 6 dialect crutches below
//!
//! Target: 32-bit Windows (x86-windows-gnu, zig's bundled mingw-w64), like the original.

const std = @import("std");

pub fn build(b: *std.Build) void {
    const target = b.resolveTargetQuery(.{ .cpu_arch = .x86, .os_tag = .windows, .abi = .gnu });
    // The Zig half's mode. Default safe: it keeps its safety checks (bounds, overflow) at full speed.
    const optimize = b.option(std.builtin.OptimizeMode, "optimize", "the Zig half's optimization mode (default: safe)") orelse .safe;

    const debt_warnings = b.option(bool, "debt-warnings", "show the ~410 loose-typing warnings of the decompilation") orelse false;
    // SDL3's MinGW development package: build.zig.zon's, or another one
    const sdl3_dir: std.Build.LazyPath = if (b.option([]const u8, "sdl3-dir", "SDL3's MinGW development package (default: build.zig.zon's)")) |dir|
        b.graph.cwdRelativePath(dir)
    else
        b.dependency("sdl3", .{}).path("");
    // the package's 32-bit half: include/, lib/libSDL3.dll.a, bin/SDL3.dll
    const sdl3_arch = sdl3_dir.path(b, "i686-w64-mingw32");
    // the game install tools/bootstrap saved (never written); only forms, assets, stage and run need it
    const game_dir_opt = savedGameDir(b);
    const game_dir = game_dir_opt orelse "";
    const no_game_dir: ?*std.Build.Step = if (game_dir_opt == null)
        &b.addFail("no game install: run `tools\\bootstrap.cmd <path to The Guild Gold>`").step
    else
        null;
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

    // ---- the C half: two artifacts, one source tree ------------------------------------------------------
    // reguildx.exe (the original's GildeGold_TL.exe, the game on Direct3D 8: the units in src/, a file in src/tl/ in
    // place of its namesake) and
    // server.dll (the network game's host, which keeps no game: src/server_main.c, src/lb.c, src/srv/ and the error
    // handler and memory units of the game). The sources tell them apart by
    // REGUILD_TARGET_tl / _server, as upstream's build defines them; upstream's third, GildeGold.exe (DirectDraw /
    // Direct3D 6, REGUILD_TARGET_exe), is not built.
    const c_flags = cFlags(b, debt_warnings);
    const tl_sources = tlSources(b, gameSources(b));
    const tl_macros: []const []const u8 = &.{"REGUILD_TARGET_tl=1"};
    // the window, its event loop, input and sound on SDL3 (src/sdl3/): SDL3's MinGW package, linked to SDL3.dll through
    // its import library (staged next to the exe)
    const sdl3_sources: []const []const u8 = &.{ "src/sdl3/sdl3_platform.c", "src/sdl3/sdl3_movie.c", "src/sdl3/sdl3_input.c", "src/sdl3/sdl3_sound.c", "src/sdl3/sdl3_time.c", "src/sdl3/sdl3_thread.c", "src/sdl3/sdl3_string.c", "src/sdl3/sdl3_profile.c", "src/sdl3/sdl3_message.c" };
    const sdl3_include = sdl3_arch.path(b, "include");
    const sdl3_lib = sdl3_arch.path(b, "lib/libSDL3.dll.a");
    // the decoders' headers (pl_mpeg.h, dr_mp3.h): their repositories at a pinned commit, build.zig.zon's
    const decoder_includes = [_]std.Build.LazyPath{ b.dependency("pl_mpeg", .{}).path(""), b.dependency("dr_libs", .{}).path("") };
    const server_macros: []const []const u8 = &.{"REGUILD_TARGET_server=1"};

    // reguildx.exe: Direct3D 8 (mingw's d3d8), and the part of D3DX 8 the game calls in Zig (src/zig/d3dx8.zig, in place
    // of the DirectX 8.1 SDK's static library; include/dx8/d3dx8.h declares it)
    const tl_mod = cModule(b, target, c_flags, concat(b, &.{ tl_sources, sdl3_sources }), tl_macros);
    tl_mod.addIncludePath(b.path("include/dx8"));
    tl_mod.addIncludePath(sdl3_include);
    for (decoder_includes) |dir| tl_mod.addIncludePath(dir);
    tl_mod.addObjectFile(sdl3_lib);
    tl_mod.addObject(zig_obj);
    // D3DX: its own object, the game's only (the server has no Direct3D); it sees d3dx8.h and d3d8.h translated
    const d3dx_c = b.addTranslateC(.{ .root_source_file = b.path("src/zig/d3dx8_c.h"), .target = target, .optimize = optimize });
    d3dx_c.addIncludePath(b.path("include/dx8"));
    const d3dx_obj = b.addObject(.{ .name = "reguildx_d3dx8", .root_module = b.createModule(.{
        .root_source_file = b.path("src/zig/d3dx8.zig"),
        .target = target,
        .optimize = optimize,
        .link_libc = true,
        .imports = &.{.{ .name = "d3dx8_c", .module = d3dx_c.createModule() }},
    }) });
    tl_mod.addObject(d3dx_obj);
    // the sim (src/zig/sim/): its own object (the player commands' exports, sim_c.zig); it sees the game's records
    // translated (game_c.h)
    tl_mod.addObject(simObject(b, "reguildx_sim", "src/zig/sim/sim_c.zig", target, optimize, tl_macros));
    // the movies' decoder (MPEG-1 video, MP2 audio, src/sdl3/sdl3_movie.c): a third-party unit, without the game's flags
    tl_mod.addCSourceFiles(.{ .root = b.path("third_party/pl_mpeg"), .files = &.{"pl_mpeg.c"}, .flags = &.{"-std=gnu17"} });
    // the sound's MP3 decoder (src/sdl3/sdl3_sound.c): a third-party unit, without the game's flags
    tl_mod.addCSourceFiles(.{ .root = b.path("third_party/dr_mp3"), .files = &.{"dr_mp3.c"}, .flags = &.{"-std=gnu17"} });
    addGuidLibs(b, tl_mod);
    for ([_][]const u8{ "d3d8", "uuid", "ole32", "ws2_32", "gdi32", "user32", "advapi32", "kernel32" }) |lib|
        tl_mod.linkSystemLibrary(lib, .{});
    // not named GildeGold_TL.exe: GOG's install registers a compatibility database ("GOG.com The Guild") that gives
    // any GildeGold.exe / GildeGold_TL.exe Windows' IgnoreAltTab fix, which blocks Alt+Tab
    const tl = b.addExecutable(.{ .name = "reguildx", .root_module = tl_mod });
    tl.subsystem = .windows;
    // Fixed base like the original (stable addresses for debugging; the code has not been audited for ASLR yet).
    tl.linker_dynamicbase = false;
    b.installArtifact(tl);

    // server.dll: exports Init and Exit (src/server.def), the C one or the Zig one (docs/zig-server.md, its A/B):
    // whichever -Dserver names is built, installed and staged.
    const ServerKind = enum { c, zig };
    const server_kind = b.option(ServerKind, "server", "which server.dll is built and staged: c (src/server_main.c) or zig (src/zig/server/), default c") orelse .c;
    // The C one: the vfs is the Zig half's, as in the game; SDL3 the game's SDL3.dll (the game loads the server into
    // its own process).
    const server_mod = cModule(b, target, c_flags, concat(b, &.{ &server_sources, &.{ "src/sdl3/sdl3_time.c", "src/sdl3/sdl3_thread.c", "src/sdl3/sdl3_string.c", "src/sdl3/sdl3_profile.c", "src/sdl3/sdl3_message.c" } }), server_macros);
    server_mod.addIncludePath(sdl3_include);
    server_mod.addObjectFile(sdl3_lib);
    server_mod.addObject(zig_obj);
    for ([_][]const u8{ "ws2_32", "user32", "kernel32" }) |lib|
        server_mod.linkSystemLibrary(lib, .{});
    const server_c = b.addLibrary(.{
        .name = "server",
        .linkage = .dynamic,
        .root_module = server_mod,
        .win32_module_definition = b.path("src/server.def"),
    });
    // The Zig one: the session core and its shell on Winsock, without libc or SDL3
    const server_zig = b.addLibrary(.{
        .name = "server",
        .linkage = .dynamic,
        .root_module = b.createModule(.{
            .root_source_file = b.path("src/zig/server/dll.zig"),
            .target = target,
            .optimize = optimize,
            .imports = &.{.{ .name = "zio", .module = b.createModule(.{
                .root_source_file = b.path("src/zig/zio.zig"),
                .target = target,
                .optimize = optimize,
            }) }},
        }),
        .win32_module_definition = b.path("src/server.def"),
    });
    const server = switch (server_kind) {
        .c => server_c,
        .zig => server_zig,
    };
    b.installArtifact(server);

    b.step("tl", "build the game only (zig-out/bin/reguildx.exe)").dependOn(&b.addInstallArtifact(tl, .{}).step);
    b.step("server", "build server.dll only (zig-out/bin/server.dll)").dependOn(&b.addInstallArtifact(server, .{}).step);

    // ---- cdb: compile_commands.json for clangd, and Zed's settings ----------------------------------------------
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
    // build.zig.zon's ZLS for the editor, matching this zig (only fetched on Windows, the package's host)
    if (b.graph.host.result.os.tag == .windows) {
        if (b.lazyDependency("zls", .{})) |zls| cdb_run.addFileArg(zls.path("zls.exe"));
    } else cdb_run.addArg("-");
    cdb_run.addArgs(c_flags);
    cdb_run.addArg("-Iinclude"); // the commands run in the project directory
    // each file once, with the first artifact's macros that compiles it: the TL's, then the server's own
    const cdb_groups = [_]struct { macros: []const []const u8, sources: []const []const u8, includes: []const std.Build.LazyPath }{
        .{ .macros = tl_macros, .sources = concat(b, &.{ tl_sources, sdl3_sources }), .includes = &.{ b.path("include/dx8"), sdl3_include, decoder_includes[0], decoder_includes[1] } },
        .{ .macros = server_macros, .sources = &server_sources, .includes = &.{sdl3_include} },
    };
    for (cdb_groups) |g| {
        cdb_run.addArg("--group");
        for (g.includes) |dir| cdb_run.addPrefixedDirectoryArg("-I", dir);
        for (g.macros) |m| cdb_run.addArg(b.fmt("-D{s}", .{m}));
        cdb_run.addArg("--");
        cdb_run.addArgs(g.sources);
    }
    cdb_run.has_side_effects = true;
    b.step("cdb", "write compile_commands.json and .zed/settings.json (editors)").dependOn(&cdb_run.step);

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
    if (no_game_dir) |fail| forms_run.step.dependOn(fail);
    b.step("forms", "unpack the install's forms as ZON into <prefix>/forms").dependOn(&forms_run.step);

    // ---- assets: the patches in assets/ applied to the install's archives, as <prefix>/assets/forms.bin5 ---------
    const pack_run = b.addRunArtifact(form_tool);
    pack_run.addArgs(&.{ "pack", b.pathJoin(&.{ game_dir, "Resources" }) });
    pack_run.addDirectoryArg(b.path("assets"));
    for (listAssets(b, "assets")) |f| pack_run.addFileInput(b.path(f));
    if (no_game_dir) |fail| pack_run.step.dependOn(fail);
    const packed_dir = pack_run.addOutputDirectoryArg("assets");
    const install_assets = b.addInstallDirectory(.{ .source_dir = packed_dir, .install_dir = .prefix, .install_subdir = "assets" });
    b.step("assets", "apply assets/ to the install's archives: <prefix>/assets/forms.bin5").dependOn(&install_assets.step);

    // ---- netsum-diff: compares the checksum logs of a network game's machines (tools/netsum_diff.zig) ----------
    const netsum_diff_mod = b.createModule(.{
        .root_source_file = b.path("tools/netsum_diff.zig"),
        .target = b.graph.host,
        .optimize = .debug,
    });
    // the log's format and its parsing, the game's (src/zig/netsum.zig)
    netsum_diff_mod.addImport("netsum", b.createModule(.{
        .root_source_file = b.path("src/zig/netsum.zig"),
        .target = b.graph.host,
        .optimize = .debug,
    }));
    const netsum_diff = b.addExecutable(.{ .name = "netsum-diff", .root_module = netsum_diff_mod });
    b.installArtifact(netsum_diff);
    const netsum_diff_run = b.addRunArtifact(netsum_diff);
    netsum_diff_run.addPassthruArgs();
    netsum_diff_run.has_side_effects = true;
    b.step("netsum-diff", "compare checksum logs: `zig build netsum-diff -- zig-out/run/netsum-p0.log zig-out/run/netsum-p1.log`").dependOn(&netsum_diff_run.step);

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
    stage_run.addArtifactArg(tl);
    stage_run.addArtifactArg(server);
    stage_run.addDirectoryArg(packed_dir);
    stage_run.addFileArg(sdl3_arch.path(b, "bin/SDL3.dll"));
    stage_run.has_side_effects = true;
    const stage = b.step("stage", "build, then stage the run directory (links to the install, its own Resources and game.ini)");
    stage.dependOn(&stage_run.step);
    stage.dependOn(b.getInstallStep());

    // ---- run: stage, then start the staged game in its run directory (`zig build run -- DIRECTWINDOW`) --------
    const game = std.Build.Step.Run.create(b, "run reguildx.exe");
    game.addFileArg(run_dir.path(b, "reguildx.exe"));
    game.addPassthruArgs();
    game.setCwd(run_dir);
    game.expectExitCode(1); // a normal quit exits with 1
    game.has_side_effects = true;
    game.step.dependOn(stage);
    b.step("run", "stage, then start the game (reguildx.exe; arguments after --, e.g. DIRECTWINDOW or FULLSCREEN)").dependOn(&game.step);

    // ---- netsim: stage, then a network game on this PC without the menus, its logs compared (tools/netsim.zig) --
    const netsim_mod = b.createModule(.{
        .root_source_file = b.path("tools/netsim.zig"),
        .target = b.graph.host,
        .optimize = .debug,
    });
    // the test player's script format, for the check of its outcomes (tools/testplay_check.zig)
    netsim_mod.addImport("testplay", b.createModule(.{ .root_source_file = b.path("src/zig/testplay.zig") }));
    const netsim = b.addExecutable(.{ .name = "netsim", .root_module = netsim_mod });
    const netsim_run = b.addRunArtifact(netsim);
    netsim_run.addDirectoryArg(run_dir);
    netsim_run.addFileArg(run_dir.path(b, "reguildx.exe"));
    netsim_run.addArtifactArg(netsum_diff);
    netsim_run.addPassthruArgs();
    netsim_run.has_side_effects = true;
    netsim_run.step.dependOn(stage);
    b.step("netsim", "stage, then a network game on this PC (`zig build netsim -- --players 2 --minutes 120`)").dependOn(&netsim_run.step);

    // ---- netreplay: stage, then a recorded network game replayed and its log compared (tools/netreplay.zig) -----
    const netreplay_mod = b.createModule(.{
        .root_source_file = b.path("tools/netreplay.zig"),
        .target = b.graph.host,
        .optimize = .debug,
    });
    const netreplay = b.addExecutable(.{ .name = "netreplay", .root_module = netreplay_mod });
    const netreplay_run = b.addRunArtifact(netreplay);
    netreplay_run.addDirectoryArg(run_dir);
    netreplay_run.addFileArg(run_dir.path(b, "reguildx.exe"));
    netreplay_run.addArtifactArg(netsum_diff);
    netreplay_run.addPassthruArgs();
    netreplay_run.has_side_effects = true;
    netreplay_run.step.dependOn(stage);
    b.step("netreplay", "stage, then replay a recorded network game (`zig build netreplay -- netrec-p1.rec`)").dependOn(&netreplay_run.step);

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
    // include/testplay.h translated, for the test that its hand-kept numbers are testplay.zig's (testplay_c.zig)
    const testplay_h = b.addTranslateC(.{ .root_source_file = b.path("include/testplay.h"), .target = b.graph.host, .optimize = optimize });
    tests.root_module.addImport("testplay_h", testplay_h.createModule());
    const test_step = b.step("test", "run the Zig half's unit tests, the zio tests, D3DX's and the tools' tests");
    test_step.dependOn(&b.addRunArtifact(tests).step);
    const stage_test = b.addTest(.{ .name = "stage_test", .filters = test_filters, .root_module = stage_mod });
    test_step.dependOn(&b.addRunArtifact(stage_test).step);
    const netsum_diff_test = b.addTest(.{ .name = "netsum_diff_test", .filters = test_filters, .root_module = netsum_diff_mod });
    test_step.dependOn(&b.addRunArtifact(netsum_diff_test).step);
    const netsim_test = b.addTest(.{ .name = "netsim_test", .filters = test_filters, .root_module = netsim_mod });
    test_step.dependOn(&b.addRunArtifact(netsim_test).step);
    const netreplay_test = b.addTest(.{ .name = "netreplay_test", .filters = test_filters, .root_module = netreplay_mod });
    test_step.dependOn(&b.addRunArtifact(netreplay_test).step);
    // D3DX's work without Direct3D (src/zig/d3dx/): the C layer, d3dx8.zig, is the game's target only
    const d3dx_test = b.addTest(.{
        .name = "d3dx_test",
        .filters = test_filters,
        .root_module = b.createModule(.{ .root_source_file = b.path("src/zig/d3dx/d3dx.zig"), .target = b.graph.host, .optimize = optimize }),
    });
    test_step.dependOn(&b.addRunArtifact(d3dx_test).step);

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

    // The sim's tests (src/zig/sim/sim.zig, without its exports sim_c.zig): the game state's records translated
    // from include/ (src/zig/sim/game_c.h, with the C half's macros) and their layouts compared with the C
    // compiler's (src/zig/sim/world_test.c, with the C half's flags). On Windows as the game's own 32-bit target, so
    // the layouts are the game's.
    const sim_mod = b.createModule(.{
        .root_source_file = b.path("src/zig/sim/sim.zig"),
        .target = zio_target,
        .optimize = optimize,
        .link_libc = true,
        .imports = &.{.{ .name = "game_c", .module = gameC(b, zio_target, optimize, tl_macros) }},
    });
    sim_mod.addIncludePath(b.path("include"));
    sim_mod.addIncludePath(sdl3_include); // the C half's forced includes (cFlags)
    sim_mod.addCSourceFiles(.{ .root = b.path("."), .files = &.{"src/zig/sim/world_test.c"}, .flags = c_flags });
    for (tl_macros) |m| {
        const eq = std.mem.indexOfScalar(u8, m, '=').?;
        sim_mod.addCMacro(m[0..eq], m[eq + 1 ..]);
    }
    // the files of cmd/ for the test of the commands' rule (src/zig/sim/cmd_rules.zig): listed here, so that a new
    // command's file cannot be left out
    const cmd_files = b.addOptions();
    const cmd_dir = "src/zig/sim/cmd";
    const cmd_paths = listFiles(b, cmd_dir, ".zig");
    const cmd_names = b.graph.arena.alloc([]const u8, cmd_paths.len) catch @panic("OOM");
    for (cmd_paths, cmd_names) |path, *name| name.* = path[cmd_dir.len + 1 ..];
    cmd_files.addOption([]const []const u8, "names", cmd_names);
    sim_mod.addOptions("cmd_files", cmd_files);
    const sim_test = b.addTest(.{ .name = "sim_test", .filters = test_filters, .root_module = sim_mod });
    test_step.dependOn(&b.addRunArtifact(sim_test).step);

    // The Zig server's tests (src/zig/server/, docs/zig-server.md): its frame and session core, and their
    // records, defines and size table compared with the C compiler's (layout_test.c) and the server's
    // cm_MessageSize (src/srv/cm.c), with the server's flags and macros. As the sim's, on the game's own target.
    const server_test_mod = b.createModule(.{
        .root_source_file = b.path("src/zig/server/tests.zig"),
        .target = zio_target,
        .optimize = optimize,
        .link_libc = true,
        .imports = &.{.{ .name = "zio", .module = b.createModule(.{
            .root_source_file = b.path("src/zig/zio.zig"),
            .target = zio_target,
            .optimize = optimize,
        }) }},
    });
    server_test_mod.addIncludePath(b.path("include"));
    server_test_mod.addIncludePath(sdl3_include); // the C half's forced includes (cFlags)
    server_test_mod.addCSourceFiles(.{ .root = b.path("."), .files = &.{ "src/zig/server/layout_test.c", "src/srv/cm.c" }, .flags = c_flags });
    for (server_macros) |m| {
        const eq = std.mem.indexOfScalar(u8, m, '=').?;
        server_test_mod.addCMacro(m[0..eq], m[eq + 1 ..]);
    }
    const server_test = b.addTest(.{ .name = "server_test", .filters = test_filters, .root_module = server_test_mod });
    test_step.dependOn(&b.addRunArtifact(server_test).step);
}

/// The sim's object with the exports of root, which sees the records translated with the artifact's macros.
fn simObject(b: *std.Build, name: []const u8, root: []const u8, t: std.Build.ResolvedTarget, optimize: std.builtin.OptimizeMode, macros: []const []const u8) *std.Build.Step.Compile {
    return b.addObject(.{ .name = name, .root_module = b.createModule(.{
        .root_source_file = b.path(root),
        .target = t,
        .optimize = optimize,
        .link_libc = true,
        .imports = &.{.{ .name = "game_c", .module = gameC(b, t, optimize, macros) }},
    }) });
}

/// The game's records and messages for the sim (src/zig/sim/game_c.h), translated for t with the C half's macros.
fn gameC(b: *std.Build, t: std.Build.ResolvedTarget, optimize: std.builtin.OptimizeMode, macros: []const []const u8) *std.Build.Module {
    const tc = b.addTranslateC(.{ .root_source_file = b.path("src/zig/sim/game_c.h"), .target = t, .optimize = optimize });
    tc.addIncludePath(b.path("include"));
    for (macros) |m| tc.defineCMacroRaw(m);
    return tc.createModule();
}

/// Dialect crutches inherited from the MSVC 6 original; each one is a modernization item.
fn cFlags(b: *std.Build, debt_warnings: bool) []const []const u8 {
    var flags: std.ArrayList([]const u8) = .empty;
    flags.appendSlice(b.graph.arena, &.{
        "-std=gnu17",
        "-includesdl3_time.h", // Win32's clock, sleeps and multimedia timer on SDL3
        "-includesdl3_thread.h", // Win32's threads and critical sections on SDL3
        "-includesdl3_string.h", // the MS C runtime's itoa, stricmp, strupr and wsprintfA
        "-includesdl3_profile.h", // Win32's INI files on C stdio
        "-includesdl3_message.h", // Win32's message box on SDL3
        "-fno-strict-aliasing", // the code type-puns
        "-fwrapv", // and relies on wrapping arithmetic
        "-fno-delete-null-pointer-checks",
        // the port's: a local read before it is set is 0, not what the stack held (the same on every machine and in
        // a replay of a recorded network game: the messages built on the stack carry no leftovers, include/netrec.h)
        "-ftrivial-auto-var-init=zero",
        "-fno-auto-import", // extern data is addressed directly (no .refptr indirection: no data comes from a DLL)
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

/// The game install tools/bootstrap saved in .toolchain/game-dir, if any.
fn savedGameDir(b: *std.Build) ?[]const u8 {
    const sub_path = ".toolchain/game-dir";
    // re-configure when the file comes or goes (a missing file cannot be a dependency itself) or changes
    b.dependOnDirectoryContents(b.path(".toolchain"));
    const full = b.root.joinString(b.graph.arena, sub_path) catch @panic("OOM");
    const text = std.Io.Dir.cwd().readFileAlloc(b.graph.io, full, b.graph.arena, .limited(4096)) catch |err| switch (err) {
        error.FileNotFound => return null,
        else => std.debug.panic("cannot read {s}: {t}", .{ sub_path, err }),
    };
    b.dependOnFileContents(b.path(sub_path));
    const bom = "\xef\xbb\xbf";
    const no_bom = if (std.mem.startsWith(u8, text, bom)) text[bom.len..] else text;
    const dir = std.mem.trim(u8, no_bom, " \t\r\n");
    return if (dir.len == 0) null else dir;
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

/// server.dll's units, in the order of upstream's CMakeLists.txt's SERVER_UNITS: the connections, the lobby, the
/// clock and the relay. The port's server keeps no game (src/zig/sim/README.md), so upstream's units of the server's
/// copy of the game are gone; the vfs (which reads the save game's header) is the Zig half's.
const server_sources = [_][]const u8{
    "src/srv/udp.c", "src/err.c", "src/mem.c", "src/server_main.c", "src/srv/srv_net.c", "src/srv/cm.c", "src/lb.c",
};

/// The server's units directly in src/ that are not the game's.
const server_only = [_][]const u8{ "src/lb.c", "src/server_main.c" };

/// The units directly in src/ the TL does without (upstream's CMakeLists.txt, the TL's units): dd_vesa (src/tl/d8_vesa.c in its
/// place), d3_shade (d3_light's in the TL), dd_color (d8_vesa's), surf and shp_asm (DirectDraw surface scaling and the
/// 8-bit shape blitters: no code, data or caller in the TL).
const tl_dropped = [_][]const u8{ "src/dd_vesa.c", "src/d3_shade.c", "src/dd_color.c", "src/surf.c", "src/shp_asm.c" };

/// The game's units: every .c file directly in src/ but the server's own (a C file moved to Zig is simply deleted);
/// tlSources puts src/tl/'s in place of their namesakes.
fn gameSources(b: *std.Build) []const []const u8 {
    var files: std.ArrayList([]const u8) = .empty;
    for (listCSources(b, "src")) |f| {
        if (!contains(&server_only, f)) files.append(b.graph.arena, f) catch @panic("OOM");
    }
    return files.items;
}

/// GildeGold_TL.exe: the game's units, a file in src/tl/ in place of its namesake in src/ (or added: d8_vesa.c),
/// without tl_dropped.
fn tlSources(b: *std.Build, game_sources: []const []const u8) []const []const u8 {
    const tl_own = listCSources(b, "src/tl");
    var files: std.ArrayList([]const u8) = .empty;
    for (game_sources) |f| {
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
        .files = &.{"dxguid.c"},
    });
}

/// Every .c file directly in `sub_path`, as paths from the project root, sorted.
fn listCSources(b: *std.Build, sub_path: []const u8) []const []const u8 {
    return listFiles(b, sub_path, ".c");
}

/// Every file ending in `ext` directly in `sub_path`, as paths from the project root, sorted.
fn listFiles(b: *std.Build, sub_path: []const u8, ext: []const u8) []const []const u8 {
    // The configuration is cached: without this, a file added or removed (a unit moved to Zig, a new command)
    // keeps the stale list until build.zig itself changes.
    b.dependOnDirectoryContents(b.path(sub_path));
    const io = b.graph.io;
    const full = b.root.joinString(b.graph.arena, sub_path) catch @panic("OOM");
    var dir = std.Io.Dir.cwd().openDir(io, full, .{ .iterate = true }) catch |err|
        std.debug.panic("cannot open {s}: {t}", .{ sub_path, err });
    defer dir.close(io);
    var files: std.ArrayList([]const u8) = .empty;
    var it = dir.iterate();
    while (it.next(io) catch |err| std.debug.panic("cannot list {s}: {t}", .{ sub_path, err })) |entry| {
        if (entry.kind == .file and std.mem.endsWith(u8, entry.name, ext))
            files.append(b.graph.arena, b.fmt("{s}/{s}", .{ sub_path, entry.name })) catch @panic("OOM");
    }
    std.mem.sort([]const u8, files.items, {}, struct {
        fn lt(_: void, x: []const u8, y: []const u8) bool {
            return std.mem.lessThan(u8, x, y);
        }
    }.lt);
    return files.items;
}
