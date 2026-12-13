//! Stages the run directory: `zig build stage` runs this as `stage <game dir> <run dir> <built exe> <built TL exe> <built server.dll> <assets dir> [file...]`.
//!
//! The install is never written: its folders are linked (junctions on Windows), its ini / dll / asi files copied
//! once. Resources is the run's own folder, the game's asset root (GfxPath): the install's archives hard linked
//! (copied where that fails), its gamedata copied once (the game writes saves, screenshots, city files and
//! gamedata/ai there), and the assets output's *.bin5 copied in. game.ini is the run's own copy: the game's options
//! menu changes it, the run configuration's FULLSCREEN / DIRECTWINDOW argument overrides its window mode, and
//! staging rewrites only its GfxPath (to <run dir>\Resources\). server is the run's own folder too, with the built
//! server.dll (the install's holds nothing else). Delete <run dir>/game.ini for a fresh copy,
//! <run dir>/Resources/gamedata for a fresh gamedata. Files after the assets dir (SDL3.dll for -Dsdl3) are copied
//! next to the exes.

const std = @import("std");
const builtin = @import("builtin");
const Io = std.Io;
const Dir = std.Io.Dir;
const Allocator = std.mem.Allocator;

/// the install's loose files copied into the run directory (once)
const copied = [_][]const u8{ ".ini", ".dll", ".asi", ".as6", ".def", ".sdb", ".info" };

/// in <run dir>/Resources: marks the folder as staged (a real Resources without it is refused) and lists the
/// *.bin5 files staging copied from the assets output, the only ones it removes
const marker = ".staged";
const marker_header = "# made by tools/stage.zig; the *.bin5 files below are copied from the assets output\n";

pub fn main(init: std.process.Init) !void {
    const io = init.io;
    const arena = init.arena.allocator();
    const args = try init.minimal.args.toSlice(arena);
    if (args.len < 7) fatal("usage: stage <game dir> <run dir> <exe> <TL exe> <server.dll> <assets dir> [file...]", .{});
    const game_path, const run_arg, const exe_path, const tl_path, const server_path, const assets_path = .{ args[1], args[2], args[3], args[4], args[5], args[6] };

    const cwd = Dir.cwd();
    var game = cwd.openDir(io, game_path, .{ .iterate = true }) catch |err|
        fatal("cannot open the game install '{s}' ({t}): pass -Dgame-dir=<install>", .{ game_path, err });
    defer game.close(io);
    game.access(io, "GildeGold.exe", .{}) catch fatal("no GildeGold.exe in '{s}' (pass -Dgame-dir=<install>)", .{game_path});

    var run = try cwd.createDirPathOpen(io, run_arg, .{});
    defer run.close(io);
    // absolute: the compatibility layer is keyed by the exe's full path
    const run_path = try cwd.realPathFileAlloc(io, run_arg, arena);

    var it = game.iterate();
    while (try it.next(io)) |entry| {
        switch (entry.kind) {
            // the install's folders, linked (Resources and server are the run's own, below)
            .directory => if (!contains(&.{ "Resources", "server" }, entry.name) and !exists(io, run, entry.name)) {
                const target = try std.fs.path.join(arena, &.{ game_path, entry.name });
                const link = try std.fs.path.join(arena, &.{ run_path, entry.name });
                try linkDir(arena, io, target, link);
            },
            // its loose files, copied once (the run keeps its own game.ini)
            .file => for (copied) |ext| {
                if (std.ascii.endsWithIgnoreCase(entry.name, ext) and !exists(io, run, entry.name)) {
                    try Dir.copyFile(game, entry.name, run, entry.name, io, .{});
                    break;
                }
            },
            else => {},
        }
    }

    try stageResources(arena, io, game, run, run_path, assets_path);

    try copyIfDifferent(arena, io, exe_path, run, "GildeGold.exe");
    try copyIfDifferent(arena, io, tl_path, run, "GildeGold_TL.exe");
    for (args[7..]) |extra| try copyIfDifferent(arena, io, extra, run, std.fs.path.basename(extra));
    {
        var server = try openOwnDir(io, run, "server", try std.fs.path.join(arena, &.{ run_path, "server" }));
        defer server.close(io);
        try copyIfDifferent(arena, io, server_path, server, "server.dll");
    }

    // the game's asset root, and where it writes through the vfs
    const gfx_path = try std.mem.concat(arena, u8, &.{ try std.mem.replaceOwned(u8, arena, run_path, "/", "\\"), "\\Resources\\" });
    for (gfx_path) |c| if (c >= 0x80) std.log.warn("GfxPath {s} is not ASCII: the game reads game.ini as ANSI", .{gfx_path});
    const ini = run.readFileAlloc(io, "game.ini", arena, .unlimited) catch |err| switch (err) {
        error.FileNotFound => "",
        else => |e| return e,
    };
    const new_ini = try setIniValue(arena, ini, "General", "GfxPath", gfx_path);
    if (!std.mem.eql(u8, ini, new_ini)) try run.writeFile(io, .{ .sub_path = "game.ini", .data = new_ini });

    // current Windows reports 16-bit display modes only under this compatibility layer (else the game exits at
    // start)
    if (builtin.os.tag == .windows) try setCompatLayer(arena, io, try std.fs.path.join(arena, &.{ run_path, "GildeGold.exe" }));
}

/// <run>/Resources as a real folder: the install's archives linked, its folders (gamedata) copied once, the
/// assets output's *.bin5 copied over them.
fn stageResources(arena: Allocator, io: Io, game: Dir, run: Dir, run_path: []const u8, assets_path: []const u8) !void {
    var game_res = game.openDir(io, "Resources", .{ .iterate = true }) catch |err|
        fatal("cannot open the install's Resources ({t})", .{err});
    defer game_res.close(io);
    const game_res_path = try game.realPathFileAlloc(io, "Resources", arena);
    const res_path = try std.fs.path.join(arena, &.{ run_path, "Resources" });

    var res = try openOwnDir(io, run, "Resources", res_path);
    defer res.close(io);

    var assets = Dir.cwd().openDir(io, assets_path, .{ .iterate = true }) catch |err|
        fatal("cannot open the assets output '{s}' ({t})", .{ assets_path, err });
    defer assets.close(io);
    var bin5: std.ArrayList([]const u8) = .empty;
    var ait = assets.iterate();
    while (try ait.next(io)) |entry| {
        if (entry.kind == .file and isBin5(entry.name)) try bin5.append(arena, try arena.dupe(u8, entry.name));
    }

    // the *.bin5 staging put there before and the assets output no longer has
    const old = try res.readFileAlloc(io, marker, arena, .unlimited);
    var lines = std.mem.tokenizeAny(u8, old, "\r\n");
    while (lines.next()) |name| {
        if (!isBin5(name) or contains(bin5.items, name)) continue;
        res.deleteFile(io, name) catch |err| switch (err) {
            error.FileNotFound => {},
            else => |e| return e,
        };
        std.log.info("removed {s} (no longer in the assets output)", .{name});
    }

    var git = game_res.iterate();
    while (try git.next(io)) |entry| {
        if (contains(bin5.items, entry.name) or exists(io, res, entry.name)) continue;
        switch (entry.kind) {
            .file => {
                const src = try std.fs.path.join(arena, &.{ game_res_path, entry.name });
                const dest = try std.fs.path.join(arena, &.{ res_path, entry.name });
                if (hardLink(arena, io, game_res, src, res, dest, entry.name)) {
                    std.log.info("Resources/{s}: hard link", .{entry.name});
                } else |err| {
                    try Dir.copyFile(game_res, entry.name, res, entry.name, io, .{});
                    std.log.warn("Resources/{s}: copied (no hard link: {t})", .{ entry.name, err });
                }
            },
            // copied, not linked: the game writes into gamedata (saves, screenshots, city files, ai)
            .directory => {
                copyTree(arena, io, game_res, res, entry.name) catch |err|
                    fatal("copying Resources/{s} failed ({t}): delete {s}/{s} and stage again", .{ entry.name, err, res_path, entry.name });
                std.log.info("Resources/{s}: copied from the install (once)", .{entry.name});
            },
            else => {},
        }
    }

    var list: std.ArrayList(u8) = .empty;
    try list.appendSlice(arena, marker_header);
    for (bin5.items) |name| {
        try copyIfDifferent(arena, io, try std.fs.path.join(arena, &.{ assets_path, name }), res, name);
        try list.print(arena, "{s}\n", .{name});
    }
    if (!std.mem.eql(u8, old, list.items)) try res.writeFile(io, .{ .sub_path = marker, .data = list.items });
}

/// Opens <run>/<name> (Resources, server), made a real folder with the marker. Earlier stagings linked it to the
/// install: that link is removed as a link, never by deleting through it (which would delete the install's files).
fn openOwnDir(io: Io, run: Dir, name: []const u8, res_path: []const u8) !Dir {
    if (run.statFile(io, name, .{ .follow_symlinks = false })) |st| switch (st.kind) {
        .sym_link => {
            var buf: [Dir.max_path_bytes]u8 = undefined;
            const n = run.readLink(io, name, &buf) catch |err|
                fatal("{s} is a reparse point but not a link ({t}): remove it by hand", .{ res_path, err });
            // a directory link is removed as a directory, which removes the link itself (never recursive)
            if (builtin.os.tag == .windows) try run.deleteDir(io, name) else try run.deleteFile(io, name);
            std.log.info("removed the link {s} -> {s}", .{ res_path, buf[0..n] });
        },
        .directory => {
            var dir = try run.openDir(io, name, .{ .iterate = true });
            errdefer dir.close(io);
            dir.access(io, marker, .{}) catch
                fatal("{s} is a folder staging did not make (no {s}): move it away", .{ res_path, marker });
            return dir;
        },
        else => fatal("{s} is not a folder: move it away", .{res_path}),
    } else |err| switch (err) {
        error.FileNotFound => {},
        else => |e| return e,
    }
    try run.createDir(io, name, .default_dir);
    var res = try run.openDir(io, name, .{ .iterate = true });
    errdefer res.close(io);
    try res.writeFile(io, .{ .sub_path = marker, .data = marker_header });
    return res;
}

extern "kernel32" fn CreateHardLinkW(new: [*:0]const u16, existing: [*:0]const u16, sa: ?*anyopaque) callconv(.winapi) c_int;

/// A second name for the install's file (same volume only): no copy, and the content is shared, so nothing may
/// write it in place (copyFile replaces a file by renaming, which leaves the install's alone).
fn hardLink(arena: Allocator, io: Io, src_dir: Dir, src: []const u8, dest_dir: Dir, dest: []const u8, name: []const u8) !void {
    if (builtin.os.tag == .windows) {
        // std.Io has no hard links on Windows yet
        const new = try std.unicode.wtf8ToWtf16LeAllocZ(arena, dest);
        const existing = try std.unicode.wtf8ToWtf16LeAllocZ(arena, src);
        if (CreateHardLinkW(new, existing, null) == 0) return switch (std.os.windows.GetLastError()) {
            .NOT_SAME_DEVICE => error.NotSameDevice,
            .ACCESS_DENIED => error.AccessDenied,
            else => error.Unexpected,
        };
    } else {
        try Dir.hardLink(src_dir, name, dest_dir, name, io, .{});
    }
}

/// `src_dir/name` copied to `dest_dir/name`, unless that exists.
fn copyTree(arena: Allocator, io: Io, src_dir: Dir, dest_dir: Dir, name: []const u8) !void {
    var src = try src_dir.openDir(io, name, .{ .iterate = true });
    defer src.close(io);
    try dest_dir.createDir(io, name, .default_dir);
    var dest = try dest_dir.openDir(io, name, .{});
    defer dest.close(io);
    var walker = try src.walk(arena);
    defer walker.deinit();
    while (try walker.next(io)) |entry| switch (entry.kind) {
        .directory => try dest.createDirPath(io, entry.path),
        .file => try Dir.copyFile(src, entry.path, dest, entry.path, io, .{}),
        else => {},
    };
}

fn isBin5(name: []const u8) bool {
    return std.ascii.endsWithIgnoreCase(name, ".bin5") and std.mem.indexOfAny(u8, name, "/\\:") == null;
}

fn contains(names: []const []const u8, name: []const u8) bool {
    for (names) |n| if (std.ascii.eqlIgnoreCase(n, name)) return true;
    return false;
}

/// `ini` with `key` in `[section]` set to `value`, as GetPrivateProfileString finds it (names ignoring case, the
/// first one): only that line changes, its line ending kept. A missing key goes right after the section's header,
/// a missing section at the end.
fn setIniValue(arena: Allocator, ini: []const u8, section: []const u8, key: []const u8, value: []const u8) ![]u8 {
    const nl: []const u8 = if (std.mem.indexOf(u8, ini, "\r\n") != null) "\r\n" else "\n";
    var header_end: ?usize = null;
    var in_section = false;
    var start: usize = 0;
    while (start < ini.len) {
        const end = if (std.mem.indexOfScalarPos(u8, ini, start, '\n')) |i| i + 1 else ini.len;
        const content_end = start + std.mem.trimEnd(u8, ini[start..end], "\r\n").len;
        const line = std.mem.trim(u8, ini[start..content_end], " \t");
        if (std.mem.startsWith(u8, line, "[")) {
            const close = std.mem.indexOfScalar(u8, line, ']') orelse line.len;
            in_section = std.ascii.eqlIgnoreCase(std.mem.trim(u8, line[1..close], " \t"), section);
            if (in_section and header_end == null) header_end = end;
        } else if (in_section) {
            if (std.mem.indexOfScalar(u8, ini[start..content_end], '=')) |eq| {
                if (std.ascii.eqlIgnoreCase(std.mem.trim(u8, ini[start..][0..eq], " \t"), key))
                    return std.mem.concat(arena, u8, &.{ ini[0 .. start + eq + 1], value, ini[content_end..] });
            }
        }
        start = end;
    }
    const entry = try std.mem.concat(arena, u8, &.{ key, "=", value, nl });
    if (header_end) |h| {
        const sep: []const u8 = if (ini[h - 1] == '\n') "" else nl;
        return std.mem.concat(arena, u8, &.{ ini[0..h], sep, entry, ini[h..] });
    }
    const sep: []const u8 = if (ini.len > 0 and ini[ini.len - 1] != '\n') nl else "";
    return std.mem.concat(arena, u8, &.{ ini, sep, "[", section, "]", nl, entry });
}

fn exists(io: Io, dir: Dir, name: []const u8) bool {
    _ = dir.statFile(io, name, .{ .follow_symlinks = false }) catch return false;
    return true;
}

fn linkDir(arena: Allocator, io: Io, target: []const u8, link: []const u8) !void {
    if (builtin.os.tag == .windows) {
        // a junction: unlike a symbolic link it needs neither admin rights nor developer mode
        const native_link = try std.mem.replaceOwned(u8, arena, link, "/", "\\");
        const native_target = try std.mem.replaceOwned(u8, arena, target, "/", "\\");
        const r = try std.process.run(arena, io, .{ .argv = &.{ "cmd", "/c", "mklink", "/J", native_link, native_target } });
        if (!r.term.success()) fatal("cannot link {s}: {s}", .{ link, r.stderr });
    } else {
        try Dir.symLinkAbsolute(io, target, link, .{ .is_directory = true });
    }
}

fn copyIfDifferent(arena: Allocator, io: Io, src_path: []const u8, dest_dir: Dir, dest_name: []const u8) !void {
    const cwd = Dir.cwd();
    const src = try cwd.readFileAlloc(io, src_path, arena, .unlimited);
    const same = if (dest_dir.readFileAlloc(io, dest_name, arena, .unlimited)) |dest|
        std.mem.eql(u8, src, dest)
    else |_|
        false;
    if (!same) try Dir.copyFile(cwd, src_path, dest_dir, dest_name, io, .{});
}

fn setCompatLayer(arena: Allocator, io: Io, exe_path: []const u8) !void {
    const key = "HKCU\\Software\\Microsoft\\Windows NT\\CurrentVersion\\AppCompatFlags\\Layers";
    const layers = "DWM8And16BitMitigation HIGHDPIAWARE";
    const exe = try std.mem.replaceOwned(u8, arena, exe_path, "/", "\\");
    const q = try std.process.run(arena, io, .{ .argv = &.{ "reg", "query", key, "/v", exe } });
    if (q.term.success() and std.mem.indexOf(u8, q.stdout, layers) != null) return;
    const r = try std.process.run(arena, io, .{ .argv = &.{ "reg", "add", key, "/v", exe, "/t", "REG_SZ", "/d", layers, "/f" } });
    if (r.term.success())
        std.log.info("compatibility layer set: {s} -> {s}", .{ exe, layers })
    else
        std.log.warn("could not set the compatibility layer for {s}", .{exe});
}

fn fatal(comptime fmt: []const u8, args: anytype) noreturn {
    std.log.err(fmt, args);
    std.process.exit(1);
}

test "setIniValue replaces only the key in its section" {
    var arena: std.heap.ArenaAllocator = .init(std.testing.allocator);
    defer arena.deinit();
    const ini = "; comment\r\n[General]\r\nBildmodus=FULLSCREEN\r\ngfxpath = C:\\old\\\r\nGamePath=C:\\game\\\r\n\r\n" ++
        "[Gfx]\r\nGfxPath=other\r\n";
    const out = try setIniValue(arena.allocator(), ini, "General", "GfxPath", "D:\\run\\Resources\\");
    try std.testing.expectEqualStrings("; comment\r\n[General]\r\nBildmodus=FULLSCREEN\r\ngfxpath =D:\\run\\Resources\\\r\n" ++
        "GamePath=C:\\game\\\r\n\r\n[Gfx]\r\nGfxPath=other\r\n", out);
}

test "setIniValue keeps an unchanged file byte for byte" {
    var arena: std.heap.ArenaAllocator = .init(std.testing.allocator);
    defer arena.deinit();
    const ini = "[General]\nGfxPath=X\\\nlanguage=german";
    try std.testing.expectEqualStrings(ini, try setIniValue(arena.allocator(), ini, "General", "GfxPath", "X\\"));
}

test "setIniValue adds a missing key after the section header" {
    var arena: std.heap.ArenaAllocator = .init(std.testing.allocator);
    defer arena.deinit();
    const a = arena.allocator();
    try std.testing.expectEqualStrings("[Game]\r\nspeed=80\r\n[ general ]\r\nGfxPath=R\\\r\n;GfxPath=old\r\n", try setIniValue(a, "[Game]\r\nspeed=80\r\n[ general ]\r\n;GfxPath=old\r\n", "General", "GfxPath", "R\\"));
    try std.testing.expectEqualStrings("[General]\nGfxPath=R\\\n", try setIniValue(a, "[General]", "General", "GfxPath", "R\\"));
}

test "setIniValue adds a missing section at the end" {
    var arena: std.heap.ArenaAllocator = .init(std.testing.allocator);
    defer arena.deinit();
    const a = arena.allocator();
    try std.testing.expectEqualStrings("[General]\nGfxPath=R\\\n", try setIniValue(a, "", "General", "GfxPath", "R\\"));
    try std.testing.expectEqualStrings("[Game]\r\nspeed=80\r\n[General]\r\nGfxPath=R\\\r\n", try setIniValue(a, "[Game]\r\nspeed=80", "General", "GfxPath", "R\\"));
}

test "isBin5 takes plain *.bin5 names only" {
    try std.testing.expect(isBin5("forms.bin5"));
    try std.testing.expect(isBin5("FORMS.BIN5"));
    try std.testing.expect(!isBin5("forms.bin0"));
    try std.testing.expect(!isBin5("# made by tools/stage.zig"));
    try std.testing.expect(!isBin5("../forms.bin5"));
    try std.testing.expect(!isBin5("gamedata\\x.bin5"));
}
