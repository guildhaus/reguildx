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
/// the C units compiled with the World writable (the World's fence in C)
const worldfence = @import("tools/worldfence.zig");

/// Every function of the game keeps its frame pointer, the target's default made explicit: cdb (`zig build stacks`)
/// walks the EBP chain, and lld-link's PDB has no FPO records that would take it past a frame without one.
const omit_frame_pointer = false;

pub fn build(b: *std.Build) void {
    const target = b.resolveTargetQuery(.{ .cpu_arch = .x86, .os_tag = .windows, .abi = .gnu });
    // The game's mode, both halves'. Default safe: the Zig half keeps its safety checks (bounds, overflow) at full
    // speed; the C half is optimized alike, without UBSan (cModule).
    const optimize = b.option(std.builtin.OptimizeMode, "optimize", "the game's optimization mode (default: safe)") orelse .safe;
    // the game's C with UBSan's checks and the stack protector (cModule, docs/testing.md): a build for finding bugs
    const sanitize_help = "the game's C with UBSan and the stack protector (default: off)";
    const sanitize = b.option(bool, "sanitize", sanitize_help) orelse false;

    // SDL3's MinGW development package: build.zig.zon's, or another one
    const sdl3_dir: std.Build.LazyPath = if (b.option([]const u8, "sdl3-dir", "SDL3's MinGW development package (default: build.zig.zon's)")) |dir|
        b.graph.cwdRelativePath(dir)
    else
        b.dependency("sdl3", .{}).path("");
    // the package's 32-bit half: include/, lib/libSDL3.dll.a, bin/SDL3.dll
    const sdl3_arch = sdl3_dir.path(b, "i686-w64-mingw32");
    // SDL3_net's MinGW development package, the game's and the server's networking: the same layout
    const sdl3_net_dir: std.Build.LazyPath = if (b.option([]const u8, "sdl3-net-dir", "SDL3_net's MinGW development package (default: build.zig.zon's)")) |dir|
        b.graph.cwdRelativePath(dir)
    else
        b.dependency("sdl3_net", .{}).path("");
    const sdl3_net_arch = sdl3_net_dir.path(b, "i686-w64-mingw32");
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

    // the World's records as C sees them (src/zig/world/c_header.zig): world.h in this directory
    const world_h = worldHeader(b, "src/zig/world/world.zig", "world.h");

    // ---- the Zig half -------------------------------------------------------------------------------------
    const zig_mod = b.createModule(.{
        .root_source_file = b.path("src/zig/root.zig"),
        .target = target,
        .optimize = optimize,
        .omit_frame_pointer = omit_frame_pointer,
        .link_libc = true,
        // the deterministic math (src/zig/dmath/), the C half's through dmath_c.zig
        .imports = &.{
            .{ .name = "dmath", .module = dmathModule(b, target, optimize) },
            .{ .name = "world", .module = worldModule(b, target, optimize) },
        },
    });
    zig_mod.addIncludePath(b.path("include"));
    zig_mod.addIncludePath(world_h);
    // the patches of assets/, built in: run from the install, the game makes its archives itself (assets_c.zig)
    const asset_patches = assetPatches(b);
    zig_mod.addImport("asset_patches", asset_patches);
    // An object, not the exe's root module: the entry point is the C WinMain, and an exe root module would
    // make zig's start code add its own.
    const zig_obj = b.addObject(.{ .name = "reguildx_zig", .root_module = zig_mod });

    // ---- the C half: reguildx.exe -------------------------------------------------------------------------
    // The game: every .c file directly in src/ (a C file moved to Zig is simply deleted), the original's
    // GildeGold_TL.exe on Direct3D 8. The network game's server is Zig, linked in (below).
    const c_flags = cFlags(b);
    const game_sources = listCSources(b, "src");
    // the window, its event loop, input and sound on SDL3 (src/sdl3/): SDL3's MinGW package, linked to SDL3.dll through
    // its import library (staged next to the exe); the network (net.c, udp.c, the server) on SDL3_net the same way
    const sdl3_sources: []const []const u8 = &.{ "src/sdl3/sdl3_platform.c", "src/sdl3/sdl3_movie.c", "src/sdl3/sdl3_input.c", "src/sdl3/sdl3_sound.c", "src/sdl3/sdl3_time.c", "src/sdl3/sdl3_thread.c", "src/sdl3/sdl3_string.c", "src/sdl3/sdl3_profile.c", "src/sdl3/sdl3_message.c" };
    const sdl3_include = sdl3_arch.path(b, "include");
    const sdl3_lib = sdl3_arch.path(b, "lib/libSDL3.dll.a");
    const sdl3_net_include = sdl3_net_arch.path(b, "include");
    const sdl3_net_lib = sdl3_net_arch.path(b, "lib/libSDL3_net.dll.a");
    // the decoders' headers (pl_mpeg.h, dr_mp3.h): their repositories at a pinned commit, build.zig.zon's
    const decoder_includes = [_]std.Build.LazyPath{ b.dependency("pl_mpeg", .{}).path(""), b.dependency("dr_libs", .{}).path("") };

    // reguildx.exe: Direct3D 8 (mingw's d3d8), and the part of D3DX 8 the game calls in Zig (src/zig/d3dx8.zig, in place
    // of the DirectX 8.1 SDK's static library; include/dx8/d3dx8.h declares it)
    const c_sources = concat(b, &.{ game_sources, sdl3_sources });
    const c_includes = concatOf(b, std.Build.LazyPath, &.{
        &.{ world_h, b.path("include/dx8"), sdl3_include, sdl3_net_include }, &decoder_includes,
    });
    const game_mod = cModule(b, target, optimize, sanitize, c_flags, c_sources);
    for (c_includes) |dir| game_mod.addIncludePath(dir);
    game_mod.addObjectFile(sdl3_lib);
    game_mod.addObjectFile(sdl3_net_lib);
    game_mod.addObject(zig_obj);
    // D3DX: its own object, the game's only (the server has no Direct3D); it sees d3dx8.h and d3d8.h translated
    const d3dx_c = b.addTranslateC(.{ .root_source_file = b.path("src/zig/d3dx8_c.h"), .target = target, .optimize = optimize });
    d3dx_c.addIncludePath(b.path("include/dx8"));
    const d3dx_obj = b.addObject(.{ .name = "reguildx_d3dx8", .root_module = b.createModule(.{
        .root_source_file = b.path("src/zig/d3dx8.zig"),
        .target = target,
        .optimize = optimize,
        .omit_frame_pointer = omit_frame_pointer,
        .link_libc = true,
        .imports = &.{
            .{ .name = "d3dx8_c", .module = d3dx_c.createModule() },
            .{ .name = "dmath", .module = dmathModule(b, target, optimize) },
        },
    }) });
    game_mod.addObject(d3dx_obj);
    // the sim (src/zig/sim/): its own object (the player commands' exports, sim_c.zig); it sees the game's records
    // translated (game_c.h)
    game_mod.addObject(simObject(b, "reguildx_sim", "src/zig/sim/sim_c.zig", target, optimize, world_h));
    // miniupnpc (build.zig.zon), the host's port forwarding by UPnP IGD (src/zig/server/upnp.zig): a third-party
    // library, built here without the game's flags and linked in, so the release carries no DLL of it. It calls
    // Winsock and iphlpapi (the default route's interface) itself.
    const miniupnpc_dir = b.dependency("miniupnpc", .{}).path("");
    const miniupnpc = miniupnpcLibrary(b, target, miniupnpc_dir);
    game_mod.linkLibrary(miniupnpc);
    const miniupnpc_c = b.addTranslateC(.{ .root_source_file = b.path("src/zig/server/miniupnpc_c.h"), .target = target, .optimize = optimize, .link_libc = true });
    miniupnpc_c.addIncludePath(miniupnpc_dir.path(b, "include"));
    miniupnpc_c.defineCMacro("MINIUPNP_STATICLIB", null);
    // the network game's server, which keeps no game (src/zig/server/, docs/network.md): its own object, the session
    // core and its shell on SDL3 and SDL3_net, without libc; the host starts and stops it (include/srv.h), and its frame
    // is the game's message size table (srv_c.zig)
    const server_save = b.addOptions();
    server_save.addOption(u32, "ls_version", lsVersion(b));
    game_mod.addObject(b.addObject(.{ .name = "reguildx_server", .root_module = b.createModule(.{
        .root_source_file = b.path("src/zig/server/srv_c.zig"),
        .target = target,
        .optimize = optimize,
        .omit_frame_pointer = omit_frame_pointer,
        .imports = &.{
            .{ .name = "zio", .module = b.createModule(.{
                .root_source_file = b.path("src/zig/zio.zig"),
                .target = target,
                .optimize = optimize,
                .omit_frame_pointer = omit_frame_pointer,
            }) },
            .{ .name = "miniupnpc", .module = miniupnpc_c.createModule() },
            .{ .name = "save_format", .module = server_save.createModule() },
        },
    }) }));
    // the movies' decoder (MPEG-1 video, MP2 audio, src/sdl3/sdl3_movie.c): a third-party unit, without the game's flags
    game_mod.addCSourceFiles(.{ .root = b.path("third_party/pl_mpeg"), .files = &.{"pl_mpeg.c"}, .flags = &.{"-std=gnu17"} });
    // the sound's MP3 decoder (src/sdl3/sdl3_sound.c): a third-party unit, without the game's flags
    game_mod.addCSourceFiles(.{ .root = b.path("third_party/dr_mp3"), .files = &.{"dr_mp3.c"}, .flags = &.{"-std=gnu17"} });
    addGuidLibs(b, game_mod);
    for ([_][]const u8{ "d3d8", "uuid", "ole32", "gdi32", "user32", "advapi32", "kernel32" }) |lib|
        game_mod.linkSystemLibrary(lib, .{});
    // not named GildeGold_TL.exe: GOG's install registers a compatibility database ("GOG.com The Guild") that gives
    // any GildeGold.exe / GildeGold_TL.exe Windows' IgnoreAltTab fix, which blocks Alt+Tab
    // Its manifest takes SDL3.dll and SDL3_net.dll from the private assembly in the reguildx folder next to it
    // (res/reguildx.manifest): the install gets no file of ours but the exe and that folder.
    const game_exe = b.addExecutable(.{
        .name = "reguildx",
        .root_module = game_mod,
        .win32_manifest = b.path("res/reguildx.exe.manifest"),
    });
    game_exe.subsystem = .windows;
    b.installArtifact(game_exe);
    // The deterministic math's check (tools/mathimports.zig): the linked exe imports none of the C runtime's math but
    // the gamma ramp's pow, whatever unit, C or Zig, called it
    const mathimports_mod = b.createModule(.{
        .root_source_file = b.path("tools/mathimports.zig"),
        .target = b.graph.host,
        .optimize = .debug,
    });
    const mathimports_run = b.addRunArtifact(b.addExecutable(.{ .name = "mathimports", .root_module = mathimports_mod }));
    mathimports_run.setName("check reguildx.exe's math imports");
    mathimports_run.addArtifactArg(game_exe);
    b.getInstallStep().dependOn(&mathimports_run.step);
    // The World's fence in C (tools/worldfence.zig): no unit outside its writers names a World global writably. It
    // reads the units' objects from a library of the same sources, flags and includes, whose objects zig's cache
    // shares with the exe's
    const fence_mod = cModule(b, target, optimize, sanitize, c_flags, c_sources);
    for (c_includes) |dir| fence_mod.addIncludePath(dir);
    const fence_lib = b.addLibrary(.{ .name = "reguildx_c", .linkage = .static, .root_module = fence_mod });
    const worldfence_mod = b.createModule(.{
        .root_source_file = b.path("tools/worldfence.zig"),
        .target = b.graph.host,
        .optimize = .debug,
    });
    const worldfence_run = b.addRunArtifact(b.addExecutable(.{ .name = "worldfence", .root_module = worldfence_mod }));
    worldfence_run.setName("check the C units' writes to the World");
    worldfence_run.addFileArg(fence_lib.getEmittedBin());
    b.getInstallStep().dependOn(&worldfence_run.step);
    // The simulation's read fence (tools/readfence.zig): no simulation unit names an engine or view symbol beyond
    // its listed reads, on the same library
    const readfence_mod = b.createModule(.{
        .root_source_file = b.path("tools/readfence.zig"),
        .target = b.graph.host,
        .optimize = .debug,
    });
    const readfence_run = b.addRunArtifact(b.addExecutable(.{ .name = "readfence", .root_module = readfence_mod }));
    readfence_run.setName("check the simulation units' reads of the engine and the view");
    readfence_run.addFileArg(fence_lib.getEmittedBin());
    b.getInstallStep().dependOn(&readfence_run.step);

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
    cdb_run.addPrefixedDirectoryArg("-I", world_h);
    for ([_]std.Build.LazyPath{ b.path("include/dx8"), sdl3_include, sdl3_net_include } ++ decoder_includes) |dir|
        cdb_run.addPrefixedDirectoryArg("-I", dir);
    cdb_run.addArg("--");
    cdb_run.addArgs(concat(b, &.{ game_sources, sdl3_sources }));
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
    stage_run.addArtifactArg(game_exe);
    stage_run.addDirectoryArg(packed_dir);
    const sdl3_dll = sdl3_arch.path(b, "bin/SDL3.dll");
    stage_run.addFileArg(sdl3_dll);
    const sdl3_net_dll = sdl3_net_arch.path(b, "bin/SDL3_net.dll");
    stage_run.addFileArg(sdl3_net_dll);
    stage_run.addFileArg(b.path(assembly_manifest));
    stage_run.has_side_effects = true;
    const stage = b.step("stage", "build, then stage the run directory (links to the install, its own Resources and game.ini)");
    stage.dependOn(&stage_run.step);
    stage.dependOn(b.getInstallStep());

    // ---- dist: the release zip, <prefix>/dist/reguildx-<version>.zip (tools/dist.zig, README.md) --------------
    // Only the exe, files of ours and the licences of ours, SDL3's, SDL3_net's, miniupnpc's and pl_mpeg's: nothing of
    // the game's, so it builds without the install.
    // Unzipped into the install: reguildx.exe next to GildeGold.exe, and the reguildx folder (its DLLs, the assembly
    // manifest the exe names, the readme); the game makes the rest there itself (main.c main_OwnDir).
    const version = b.option([]const u8, "version", "the release's version, in the zip's name (default: git describe)");
    const dist_mod = b.createModule(.{
        .root_source_file = b.path("tools/dist.zig"),
        .target = b.graph.host,
        .optimize = .debug,
        .imports = &.{.{ .name = "zio", .module = b.createModule(.{ .root_source_file = b.path("src/zig/zio.zig") }) }},
    });
    const dist_run = b.addRunArtifact(b.addExecutable(.{ .name = "dist", .root_module = dist_mod }));
    // git's state is no input the build sees
    dist_run.has_side_effects = true;
    const dist_dir = dist_run.addOutputDirectoryArg("dist");
    dist_run.addArg(version orelse "-");
    // the folder first: an unzip on MSYS takes "reguildx" for an existing reguildx.exe
    for ([_]struct { []const u8, std.Build.LazyPath }{
        .{ "reguildx/reguildx.manifest", b.path(assembly_manifest) },
        .{ "reguildx/SDL3.dll", sdl3_dll },
        .{ "reguildx/SDL3_net.dll", sdl3_net_dll },
        .{ "reguildx/README.txt", b.path("res/dist/README.txt") },
        .{ "reguildx/LICENSE.txt", b.path("LICENSE") },
        .{ "reguildx/SDL3-LICENSE.txt", sdl3_dir.path(b, "LICENSE.txt") },
        .{ "reguildx/SDL3_net-LICENSE.txt", sdl3_net_dir.path(b, "LICENSE.txt") },
        .{ "reguildx/miniupnpc-LICENSE.txt", miniupnpc_dir.path(b, "LICENSE") },
        // pl_mpeg.h names its licence only by SPDX id; the text with the copyright line of its earlier header
        .{ "reguildx/pl_mpeg-LICENSE.txt", b.path("res/dist/pl_mpeg-LICENSE.txt") },
    }) |f| {
        dist_run.addArg(f[0]);
        dist_run.addFileArg(f[1]);
    }
    dist_run.addArg("reguildx.exe");
    dist_run.addArtifactArg(game_exe);
    const dist = b.step("dist", "the release zip: <prefix>/dist/reguildx-<version>.zip (-Dversion=, default: git)");
    const install_dist = b.addInstallDirectory(.{
        .source_dir = dist_dir,
        .install_dir = .prefix,
        .install_subdir = "dist",
    });
    dist.dependOn(&install_dist.step);
    // the release's symbols, not in the zip: a player's crash record (include/crash.h) is read with them, beside its
    // dump (`zig build stacks -- <dump>` looks in the dump's folder first)
    dist.dependOn(&b.addInstallFile(game_exe.getEmittedPdb(), "dist/reguildx.pdb").step);
    dist.dependOn(&mathimports_run.step);
    dist.dependOn(&worldfence_run.step);
    dist.dependOn(&readfence_run.step);

    // ---- upnp: the router checked with the host's port forwarding (src/zig/server/upnp_check.zig) -------------
    const upnp_check_mod = b.createModule(.{
        .root_source_file = b.path("src/zig/server/upnp_check.zig"),
        .target = target,
        .optimize = optimize,
        .link_libc = true,
        .imports = &.{.{ .name = "miniupnpc", .module = miniupnpc_c.createModule() }},
    });
    upnp_check_mod.addObjectFile(sdl3_lib);
    upnp_check_mod.addObjectFile(sdl3_net_lib);
    upnp_check_mod.linkLibrary(miniupnpc);
    // next to SDL3's DLLs, which Windows finds there
    const upnp_check_dir = b.addWriteFiles();
    const upnp_check_exe = b.addExecutable(.{ .name = "upnp_check", .root_module = upnp_check_mod });
    const upnp_check_bin = upnp_check_dir.addCopyFile(upnp_check_exe.getEmittedBin(), "upnp_check.exe");
    _ = upnp_check_dir.addCopyFile(sdl3_dll, "SDL3.dll");
    _ = upnp_check_dir.addCopyFile(sdl3_net_dll, "SDL3_net.dll");
    const upnp_check_run = std.Build.Step.Run.create(b, "run upnp_check");
    upnp_check_run.addFileArg(upnp_check_bin);
    upnp_check_run.addPassthruArgs();
    upnp_check_run.has_side_effects = true;
    b.step("upnp", "check the router: forward a UDP port by UPnP, list it, remove it (`zig build upnp -- [port]`)").dependOn(&upnp_check_run.step);

    // ---- run: stage, then start the staged game in its run directory (`zig build run -- DIRECTWINDOW`) --------
    const game = std.Build.Step.Run.create(b, "run reguildx.exe");
    game.addFileArg(run_dir.path(b, "reguildx.exe"));
    game.addPassthruArgs();
    game.setCwd(run_dir);
    game.expectExitCode(1); // a normal quit exits with 1
    game.has_side_effects = true;
    game.step.dependOn(stage);
    b.step("run", "stage, then start the game (reguildx.exe; arguments after --, e.g. DIRECTWINDOW or FULLSCREEN)").dependOn(&game.step);

    // ---- dump: a full minidump of a running game (tools/dump.zig), 32-bit like the game ---------------------
    const dump_mod = b.createModule(.{
        .root_source_file = b.path("tools/dump.zig"),
        .target = target,
        .optimize = .debug,
    });
    dump_mod.linkSystemLibrary("dbghelp", .{});
    const dump_exe = b.addExecutable(.{ .name = "dump", .root_module = dump_mod });
    const dump_run = b.addRunArtifact(dump_exe);
    dump_run.addPassthruArgs();
    dump_run.has_side_effects = true;
    const dump_step = b.step("dump", "write a full minidump of a running game (`zig build dump -- <pid> [file]`)");
    dump_step.dependOn(&dump_run.step);

    // ---- stacks: a game's threads' stacks by cdb from a dump or a running game (tools/stacks.zig) -------------
    // netsim's --dump-on-stall uses cdb too; reguildx.pdb is installed beside reguildx.exe
    const cdb_path = cdbPath(b);
    const sym_dir = b.graph.path(.install_prefix, "bin");
    const stacks_mod = b.createModule(.{
        .root_source_file = b.path("tools/stacks.zig"),
        .target = b.graph.host,
        .optimize = .debug,
    });
    const stacks_run = b.addRunArtifact(b.addExecutable(.{ .name = "stacks", .root_module = stacks_mod }));
    stacks_run.addArg(cdb_path);
    stacks_run.addDirectoryArg(sym_dir);
    stacks_run.addPassthruArgs();
    stacks_run.has_side_effects = true;
    const stacks_step = b.step("stacks", "a game's threads' stacks by cdb (`zig build stacks -- <dump or pid>`)");
    stacks_step.dependOn(&stacks_run.step);

    // ---- netsim: stage, then a network game on this PC without the menus, its logs compared (tools/netsim.zig) --
    const netsim_mod = b.createModule(.{
        .root_source_file = b.path("tools/netsim.zig"),
        .target = b.graph.host,
        .optimize = .debug,
    });
    // the test player's script format, for the check of its outcomes (tools/testplay_check.zig)
    netsim_mod.addImport("testplay", b.createModule(.{ .root_source_file = b.path("src/zig/testplay.zig") }));
    netsim_mod.addImport("stacks", stacks_mod);
    // the save version the game writes, for the check of the network saves (the tools do not see the C headers)
    const netsim_save = b.addOptions();
    netsim_save.addOption(u32, "ls_version", lsVersion(b));
    netsim_mod.addOptions("save_format", netsim_save);
    const netsim = b.addExecutable(.{ .name = "netsim", .root_module = netsim_mod });
    const netsim_run = b.addRunArtifact(netsim);
    netsim_run.addDirectoryArg(run_dir);
    netsim_run.addFileArg(run_dir.path(b, "reguildx.exe"));
    netsim_run.addArtifactArg(netsum_diff);
    netsim_run.addArtifactArg(dump_exe);
    netsim_run.addArg(cdb_path);
    netsim_run.addDirectoryArg(sym_dir);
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

    // ---- netbisect: stage, then a desynced game's recordings replayed to its first differing step -------------
    const netbisect_mod = b.createModule(.{
        .root_source_file = b.path("tools/netbisect.zig"),
        .target = b.graph.host,
        .optimize = .debug,
    });
    netbisect_mod.addImport("netsum_diff", netsum_diff_mod);
    netbisect_mod.addImport("netreplay", netreplay_mod);
    const netbisect = b.addExecutable(.{ .name = "netbisect", .root_module = netbisect_mod });
    const netbisect_run = b.addRunArtifact(netbisect);
    netbisect_run.addDirectoryArg(run_dir);
    netbisect_run.addFileArg(run_dir.path(b, "reguildx.exe"));
    netbisect_run.addArtifactArg(netsum_diff);
    netbisect_run.addPassthruArgs();
    netbisect_run.has_side_effects = true;
    netbisect_run.step.dependOn(stage);
    const netbisect_step = b.step("netbisect", "stage, then find the step where a recorded game's machines parted");
    netbisect_step.dependOn(&netbisect_run.step);

    // ---- test: the Zig half's unit tests (run on the host, so they cannot call into the C half) ------------
    const test_filters = b.option([]const []const u8, "test-filter", "run only the tests whose name contains this (repeatable)") orelse &.{};
    const tests = b.addTest(.{
        .filters = test_filters,
        .root_module = b.createModule(.{
            .root_source_file = b.path("src/zig/root.zig"),
            .target = b.graph.host,
            .optimize = optimize,
            .link_libc = true, // vfs.zig and vfs_c.zig: stdio, malloc
            .imports = &.{
                .{ .name = "dmath", .module = dmathModule(b, b.graph.host, optimize) },
                .{ .name = "asset_patches", .module = asset_patches },
                .{ .name = "world", .module = worldModule(b, b.graph.host, optimize) },
            },
        }),
    });
    // include/testplay.h translated, for the test that its hand-kept numbers are testplay.zig's (testplay_c.zig)
    const testplay_h = b.addTranslateC(.{ .root_source_file = b.path("include/testplay.h"), .target = b.graph.host, .optimize = optimize });
    tests.root_module.addImport("testplay_h", testplay_h.createModule());
    // include/simrng.h and include/aishared.h translated, for the tests that their numbers are the Zig half's
    // (simrng_c.zig, aishared.zig)
    const simrng_h = b.addTranslateC(.{
        .root_source_file = b.path("include/simrng.h"),
        .target = b.graph.host,
        .optimize = optimize,
    });
    tests.root_module.addImport("simrng_h", simrng_h.createModule());
    const aishared_h = b.addTranslateC(.{
        .root_source_file = b.path("include/aishared.h"),
        .target = b.graph.host,
        .optimize = optimize,
    });
    tests.root_module.addImport("aishared_h", aishared_h.createModule());
    // the Zig files outside the simulation and the World's own, for the test of the World's fence
    // (src/zig/world_rules.zig): listed here, so that a new file cannot be left out
    const view_files = b.addOptions();
    view_files.addOption([]const []const u8, "names", viewFiles(b));
    tests.root_module.addOptions("view_files", view_files);
    const sim_files = b.addOptions();
    sim_files.addOption([]const []const u8, "names", simFiles(b));
    tests.root_module.addOptions("sim_files", sim_files);
    const test_step = b.step("test", "run the Zig half's unit tests, the zio tests, D3DX's and the tools' tests");
    test_step.dependOn(&b.addRunArtifact(tests).step);
    const stage_test = b.addTest(.{ .name = "stage_test", .filters = test_filters, .root_module = stage_mod });
    test_step.dependOn(&b.addRunArtifact(stage_test).step);
    const netsum_diff_test = b.addTest(.{ .name = "netsum_diff_test", .filters = test_filters, .root_module = netsum_diff_mod });
    test_step.dependOn(&b.addRunArtifact(netsum_diff_test).step);
    const netsim_test = b.addTest(.{ .name = "netsim_test", .filters = test_filters, .root_module = netsim_mod });
    test_step.dependOn(&b.addRunArtifact(netsim_test).step);
    const netreplay_test = b.addTest(.{ .name = "netreplay_test", .filters = test_filters, .root_module = netreplay_mod });
    const dist_test = b.addTest(.{ .name = "dist_test", .filters = test_filters, .root_module = dist_mod });
    test_step.dependOn(&b.addRunArtifact(dist_test).step);
    test_step.dependOn(&b.addRunArtifact(netreplay_test).step);
    const netbisect_test = b.addTest(.{
        .name = "netbisect_test",
        .filters = test_filters,
        .root_module = netbisect_mod,
    });
    test_step.dependOn(&b.addRunArtifact(netbisect_test).step);
    const mathimports_test = b.addTest(.{ .name = "mathimports_test", .filters = test_filters, .root_module = mathimports_mod });
    test_step.dependOn(&b.addRunArtifact(mathimports_test).step);
    const worldfence_test = b.addTest(.{
        .name = "worldfence_test",
        .filters = test_filters,
        .root_module = worldfence_mod,
    });
    test_step.dependOn(&b.addRunArtifact(worldfence_test).step);
    const readfence_test = b.addTest(.{
        .name = "readfence_test",
        .filters = test_filters,
        .root_module = readfence_mod,
    });
    test_step.dependOn(&b.addRunArtifact(readfence_test).step);
    // D3DX's work without Direct3D (src/zig/d3dx/): the C layer, d3dx8.zig, is the game's only
    const d3dx_test = b.addTest(.{
        .name = "d3dx_test",
        .filters = test_filters,
        .root_module = b.createModule(.{
            .root_source_file = b.path("src/zig/d3dx/d3dx.zig"),
            .target = b.graph.host,
            .optimize = optimize,
            .imports = &.{.{ .name = "dmath", .module = dmathModule(b, b.graph.host, optimize) }},
        }),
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

    // The deterministic math (src/zig/dmath/): on Windows as the game's 32-bit target, and on the host, whose CPU may
    // have FMA and more; the results the tests pin are the same on both.
    const dmath_targets = [_]std.Build.ResolvedTarget{ zio_target, b.graph.host };
    for (dmath_targets, [_][]const u8{ "dmath_test", "dmath_host_test" }) |t, name| {
        const dmath_mod = dmathModule(b, t, optimize);
        const dmath_test = b.addTest(.{ .name = name, .filters = test_filters, .root_module = dmath_mod });
        test_step.dependOn(&b.addRunArtifact(dmath_test).step);
    }

    // The sim's tests (src/zig/sim/sim.zig, without its exports sim_c.zig): the game state's records translated
    // from include/ (src/zig/sim/game_c.h) and their layouts compared with the C
    // compiler's (src/zig/sim/world_test.c, with the C half's flags). On Windows as the game's own 32-bit target, so
    // the layouts are the game's.
    const sim_mod = b.createModule(.{
        .root_source_file = b.path("src/zig/sim/sim.zig"),
        .target = zio_target,
        .optimize = optimize,
        .link_libc = true,
        .imports = &.{
            .{ .name = "game_c", .module = gameC(b, zio_target, optimize, world_h) },
            .{ .name = "dmath", .module = dmathModule(b, zio_target, optimize) },
            .{ .name = "aishared", .module = aisharedModule(b, zio_target, optimize) },
            .{ .name = "world", .module = worldModule(b, zio_target, optimize) },
        },
    });
    sim_mod.addIncludePath(b.path("include"));
    sim_mod.addIncludePath(world_h);
    sim_mod.addCSourceFiles(.{ .root = b.path("."), .files = &.{"src/zig/sim/world_test.c"}, .flags = c_flags });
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

    // The Zig server's tests (src/zig/server/, docs/network.md): its frame and session core, and their
    // records and defines compared with the C compiler's (layout_test.c), with the C half's flags. As the
    // sim's, on the game's own target.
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
    server_test_mod.addOptions("save_format", server_save);
    server_test_mod.addIncludePath(b.path("include"));
    server_test_mod.addIncludePath(world_h);
    server_test_mod.addCSourceFiles(.{ .root = b.path("."), .files = &.{"src/zig/server/layout_test.c"}, .flags = c_flags });
    const server_test = b.addTest(.{ .name = "server_test", .filters = test_filters, .root_module = server_test_mod });
    test_step.dependOn(&b.addRunArtifact(server_test).step);

    // The World's own tests and its header's: a sample World round-trips through C (src/zig/world/sample.zig), on the
    // game's own target as the sim's.
    const world_test_mod = b.createModule(.{
        .root_source_file = b.path("src/zig/world/sample.zig"),
        .target = zio_target,
        .optimize = optimize,
        .link_libc = true,
    });
    world_test_mod.addIncludePath(b.path("include"));
    world_test_mod.addIncludePath(worldHeader(b, "src/zig/world/sample.zig", "sample.h"));
    world_test_mod.addCSourceFiles(.{ .root = b.path("."), .files = &.{"src/zig/world/sample.c"}, .flags = c_flags });
    const world_test = b.addTest(.{ .name = "world_test", .filters = test_filters, .root_module = world_test_mod });
    test_step.dependOn(&b.addRunArtifact(world_test).step);
}

/// The directory of the C header `name` that tools/world_header.zig writes from the World whose root is `root`.
fn worldHeader(b: *std.Build, root: []const u8, name: []const u8) std.Build.LazyPath {
    const tool = b.addExecutable(.{ .name = "world_header", .root_module = b.createModule(.{
        .root_source_file = b.path("tools/world_header.zig"),
        .target = b.graph.host,
        .optimize = .debug,
        .imports = &.{.{ .name = "world", .module = b.createModule(.{ .root_source_file = b.path(root) }) }},
    }) });
    const run = b.addRunArtifact(tool);
    const dir = run.addOutputDirectoryArg("world");
    run.addArg(name);
    return dir;
}

/// The World's records (src/zig/world/), for t.
fn worldModule(b: *std.Build, t: std.Build.ResolvedTarget, optimize: std.builtin.OptimizeMode) *std.Build.Module {
    return b.createModule(.{
        .root_source_file = b.path("src/zig/world/world.zig"),
        .target = t,
        .optimize = optimize,
        .omit_frame_pointer = omit_frame_pointer,
    });
}

/// The private assembly's manifest (res/reguildx.exe.manifest names it): reguildx\\reguildx.manifest next to the exe.
const assembly_manifest = "res/reguildx.manifest";

/// assets/ as a module: `files`, each patch's name under assets/ (with '/') and its source, embedded.
fn assetPatches(b: *std.Build) *std.Build.Module {
    const wf = b.addWriteFiles();
    var index: std.ArrayList(u8) = .empty;
    index.appendSlice(b.graph.arena, "pub const files = [_]struct { []const u8, [:0]const u8 }{\n") catch @panic("OOM");
    for (listAssets(b, "assets")) |f| {
        const name = std.mem.replaceOwned(u8, b.graph.arena, f["assets/".len..], "\\", "/") catch @panic("OOM");
        _ = wf.addCopyFile(b.path(f), name);
        const line = "    .{{ \"{0f}\", @embedFile(\"{0f}\") }},\n";
        index.print(b.graph.arena, line, .{std.zig.fmtString(name)}) catch @panic("OOM");
    }
    index.appendSlice(b.graph.arena, "};\n") catch @panic("OOM");
    return b.createModule(.{ .root_source_file = wf.add("asset_patches.zig", index.items) });
}

/// The sim's object with the exports of root, which sees the records translated.
fn simObject(b: *std.Build, name: []const u8, root: []const u8, t: std.Build.ResolvedTarget, optimize: std.builtin.OptimizeMode, world_h: std.Build.LazyPath) *std.Build.Step.Compile {
    return b.addObject(.{ .name = name, .root_module = b.createModule(.{
        .root_source_file = b.path(root),
        .target = t,
        .optimize = optimize,
        .omit_frame_pointer = omit_frame_pointer,
        .link_libc = true,
        .imports = &.{
            .{ .name = "game_c", .module = gameC(b, t, optimize, world_h) },
            .{ .name = "dmath", .module = dmathModule(b, t, optimize) },
            .{ .name = "aishared", .module = aisharedModule(b, t, optimize) },
            .{ .name = "world", .module = worldModule(b, t, optimize) },
        },
    }) });
}

/// The shared AI's rules (src/zig/aishared.zig), for t: the sim checks its question kinds against the shared kinds.
fn aisharedModule(b: *std.Build, t: std.Build.ResolvedTarget, optimize: std.builtin.OptimizeMode) *std.Build.Module {
    return b.createModule(.{
        .root_source_file = b.path("src/zig/aishared.zig"),
        .target = t,
        .optimize = optimize,
        .omit_frame_pointer = omit_frame_pointer,
    });
}

/// The deterministic math (src/zig/dmath/dmath.zig), for t.
fn dmathModule(b: *std.Build, t: std.Build.ResolvedTarget, optimize: std.builtin.OptimizeMode) *std.Build.Module {
    const root = b.path("src/zig/dmath/dmath.zig");
    return b.createModule(.{
        .root_source_file = root,
        .target = t,
        .optimize = optimize,
        .omit_frame_pointer = omit_frame_pointer,
    });
}

/// The game's records and messages for the sim (src/zig/sim/game_c.h), translated for t; the World's records only by
/// their tags, as the sim takes them from their Zig types (WORLD_OPAQUE).
fn gameC(
    b: *std.Build,
    t: std.Build.ResolvedTarget,
    optimize: std.builtin.OptimizeMode,
    world_h: std.Build.LazyPath,
) *std.Build.Module {
    const tc = b.addTranslateC(.{ .root_source_file = b.path("src/zig/sim/game_c.h"), .target = t, .optimize = optimize });
    tc.addIncludePath(b.path("include"));
    tc.addIncludePath(world_h);
    tc.defineCMacro("WORLD_OPAQUE", null);
    return tc.createModule();
}

/// The C half's flags: the port's float rules, and dialect crutches inherited from the MSVC 6 original (each one a
/// modernization item).
fn cFlags(b: *std.Build) []const []const u8 {
    var flags: std.ArrayList([]const u8) = .empty;
    flags.appendSlice(b.graph.arena, &.{
        "-std=gnu23",
        // a warning fails the build: zig shows a C unit's diagnostics only when its compile fails
        "-Wall",
        "-Wextra",
        "-Werror",
        // the port's: sin, cos, ... the exe's own, the same on every machine (include/dmath.h); first, so that it
        // includes math.h before anything else does
        "-includedmath.h",
        // the port's: a * b + c rounded twice, never fused, whatever the target's FMA: the same result on every
        // machine (docs/lockstep.md, deterministic math)
        "-ffp-contract=off",
        "-fno-strict-aliasing", // the code type-puns
        "-fwrapv", // and relies on wrapping arithmetic
        "-fno-delete-null-pointer-checks",
        // the port's: a local read before it is set is 0, not what the stack held (the same on every machine and in
        // a replay of a recorded network game: the messages built on the stack carry no leftovers, include/netrec.h)
        "-ftrivial-auto-var-init=zero",
        "-fno-auto-import", // extern data is addressed directly (no .refptr indirection: no data comes from a DLL)
        "-g",
        "-gdwarf",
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

/// include/ls.h's LS_VERSION
fn lsVersion(b: *std.Build) u32 {
    const sub_path = "include/ls.h";
    b.dependOnFileContents(b.path(sub_path));
    const full = b.root.joinString(b.graph.arena, sub_path) catch @panic("OOM");
    const text = std.Io.Dir.cwd().readFileAlloc(b.graph.io, full, b.graph.arena, .unlimited) catch |err|
        std.debug.panic("cannot read {s}: {t}", .{ sub_path, err });
    const define = "#define LS_VERSION ";
    const at = std.mem.indexOf(u8, text, define) orelse std.debug.panic("{s} has no LS_VERSION", .{sub_path});
    const rest = text[at + define.len ..];
    const end = std.mem.indexOfAny(u8, rest, " \t\r\n") orelse rest.len;
    return std.fmt.parseInt(u32, rest[0..end], 0) catch std.debug.panic("{s}'s LS_VERSION is no number", .{sub_path});
}

/// tools/bootstrap's cdb: the one beside the zig that builds (a worktree builds with its first checkout's
/// toolchain, docs/testing.md), else the checkout's own, which need not exist (tools/stacks.zig says so)
fn cdbPath(b: *std.Build) []const u8 {
    const sub_path = "cdb/cdb.exe";
    if (std.fs.path.dirname(b.graph.zig_exe)) |zig_dir| if (std.fs.path.dirname(zig_dir)) |toolchain| {
        const beside = std.fs.path.join(b.graph.arena, &.{ toolchain, sub_path }) catch @panic("OOM");
        if (std.Io.Dir.cwd().access(b.graph.io, beside, .{})) |_| return beside else |_| {}
    };
    return b.root.joinString(b.graph.arena, ".toolchain/" ++ sub_path) catch @panic("OOM");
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

/// miniupnpc's library, static, with the system libraries it calls (Winsock, iphlpapi's GetBestRoute). -O2 in every
/// mode, without UBSan's traps as the C half (cModule): its read of GetAdaptersAddresses' records in a malloc'd
/// buffer is misaligned for their 8-byte fields on x86, which x86 reads, and the trap would end the game.
fn miniupnpcLibrary(b: *std.Build, target: std.Build.ResolvedTarget, dir: std.Build.LazyPath) *std.Build.Step.Compile {
    const mod = b.createModule(.{
        .target = target,
        .optimize = .fast,
        .link_libc = true,
        .sanitize_c = .off,
        .omit_frame_pointer = omit_frame_pointer,
    });
    mod.addCSourceFiles(.{
        .root = dir.path(b, "src"),
        .files = &.{ "addr_is_reserved.c", "connecthostport.c", "igd_desc_parse.c", "minisoap.c", "minissdpc.c", "miniupnpc.c", "miniwget.c", "minixml.c", "portlistingparse.c", "receivedata.c", "upnpcommands.c", "upnpdev.c", "upnperrors.c", "upnpreplyparse.c" },
        .flags = &.{ "-std=gnu17", "-DMINIUPNP_STATICLIB", "-DNDEBUG", "-D_WIN32_WINNT=0x0601" },
    });
    // its strings (the user agent), which its Makefile writes; Windows 7 as the API level: its search takes the
    // default route's interface by Vista's calls
    mod.addIncludePath(b.path("third_party/miniupnpc"));
    mod.addIncludePath(dir.path(b, "include"));
    mod.linkSystemLibrary("ws2_32", .{});
    mod.linkSystemLibrary("iphlpapi", .{});
    return b.addLibrary(.{ .name = "miniupnpc", .linkage = .static, .root_module = mod });
}

fn concat(b: *std.Build, lists: []const []const []const u8) []const []const u8 {
    return concatOf(b, []const u8, lists);
}

fn concatOf(b: *std.Build, comptime T: type, lists: []const []const T) []const T {
    return std.mem.concat(b.graph.arena, T, lists) catch @panic("OOM");
}

/// A C module of the game: the C half's settings and its sources (paths from the project root).
fn cModule(
    b: *std.Build,
    target: std.Build.ResolvedTarget,
    optimize: std.builtin.OptimizeMode,
    sanitize: bool,
    flags: []const []const u8,
    sources: []const []const u8,
) *std.Build.Module {
    const mod = b.createModule(.{
        .target = target,
        .optimize = optimize,
        .link_libc = true,
        .strip = false,
        // zig's safe and debug modes would add UBSan traps, which end the game at the first. -Dsanitize takes zig's
        // runtime mode, whose link drops the clang runtime the objects name, and replaces its handlers (ubsan.c)
        .sanitize_c = if (sanitize) .full else .off,
        .stack_protector = sanitize,
        .omit_frame_pointer = omit_frame_pointer,
    });
    mod.addIncludePath(b.path("include"));
    // Outside Debug as the C half was before it followed the mode: no assert, no mingw fortify, so a player's build
    // does not newly abort on an overflow the decompiled code may have. Debug keeps both to find them.
    const release: []const []const u8 = &.{ "-DNDEBUG", "-U_FORTIFY_SOURCE" };
    const all = if (optimize == .debug) flags else concat(b, &.{ flags, release });
    const unit_flags = if (sanitize) concat(b, &.{ all, ubsan_flags }) else all;
    // the World's fence (docs/world.md): a unit sees the World's globals const, but for tools/worldfence.zig's writers
    var writing: std.ArrayList([]const u8) = .empty;
    var reading: std.ArrayList([]const u8) = .empty;
    for (sources) |f| (if (worldfence.writes(f)) &writing else &reading).append(b.graph.arena, f) catch @panic("OOM");
    mod.addCSourceFiles(.{ .root = b.path("."), .files = writing.items, .flags = unit_flags });
    mod.addCSourceFiles(.{
        .root = b.path("."),
        .files = reading.items,
        .flags = concat(b, &.{ unit_flags, &.{"-DWORLD_READONLY"} }),
    });
    // the checks' handlers: each failed check is logged once and the game goes on (src/sanitize/ubsan.c)
    if (sanitize) mod.addCSourceFiles(.{
        .root = b.path("."),
        .files = &.{"src/sanitize/ubsan.c"},
        .flags = &.{ "-std=gnu23", "-fno-sanitize=all" },
    });
    return mod;
}

/// -Dsanitize's UBSan checks, each reported and gone on from. Not those the C half's flags define (cFlags) or that
/// x86 reads alike: signed overflow (-fwrapv; shift-base goes with it), null (-fno-delete-null-pointer-checks),
/// alignment (x86 reads misaligned data, and the original's records are packed); nor function and vptr, C++'s and
/// this target's none. Nor pointer-overflow: with the array bounds' check LLVM fails on some units ("64-bit offset
/// calculated but target is 32-bit"), and the bounds find more.
const ubsan_flags: []const []const u8 = &.{
    "-fsanitize=undefined",
    "-fno-sanitize=signed-integer-overflow,null,alignment,function,vptr,pointer-overflow",
    "-fsanitize-recover=all",
};

/// GUID-only libraries mingw ships as source: zig has their sources but no prebuilt archive.
fn addGuidLibs(b: *std.Build, mod: *std.Build.Module) void {
    mod.addCSourceFiles(.{
        .root = b.graph.path(.zig_lib, "libc/mingw/libsrc"),
        .files = &.{"dxguid.c"},
    });
}

/// Every .zig file under src/zig but in its folders sim and world (the simulation and the World's own), as paths
/// from src/zig with '/', sorted.
fn viewFiles(b: *std.Build) []const []const u8 {
    return zigFiles(b, false);
}

/// the .zig files of src/zig/sim/ and src/zig/world/, as paths from src/zig, sorted
fn simFiles(b: *std.Build) []const []const u8 {
    return zigFiles(b, true);
}

fn zigFiles(b: *std.Build, sim: bool) []const []const u8 {
    const root = "src/zig";
    var files: std.ArrayList([]const u8) = .empty;
    for (listAssets(b, root)) |path| {
        const rel = std.mem.replaceOwned(u8, b.graph.arena, path[root.len + 1 ..], "\\", "/") catch @panic("OOM");
        if (!std.mem.endsWith(u8, rel, ".zig")) continue;
        if (sim != (std.mem.startsWith(u8, rel, "sim/") or std.mem.startsWith(u8, rel, "world/"))) continue;
        files.append(b.graph.arena, rel) catch @panic("OOM");
    }
    std.mem.sort([]const u8, files.items, {}, struct {
        fn lt(_: void, x: []const u8, y: []const u8) bool {
            return std.mem.lessThan(u8, x, y);
        }
    }.lt);
    return files.items;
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
