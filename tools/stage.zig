//! Stages the run directory: `zig build stage` runs this as `stage <game dir> <run dir> <built exe>`.
//!
//! The install is never written: its folders are linked (junctions on Windows), its ini / dll / asi files copied
//! once. game.ini is the run's own copy, never rewritten: the game's options menu changes it, the run
//! configuration's FULLSCREEN / DIRECTWINDOW argument overrides its window mode. Delete <run dir>/game.ini for a
//! fresh copy.

const std = @import("std");
const builtin = @import("builtin");
const Io = std.Io;
const Dir = std.Io.Dir;

/// the install's loose files copied into the run directory (once)
const copied = [_][]const u8{ ".ini", ".dll", ".asi", ".as6", ".def", ".sdb", ".info" };

pub fn main(init: std.process.Init) !void {
    const io = init.io;
    const arena = init.arena.allocator();
    const args = try init.minimal.args.toSlice(arena);
    if (args.len != 4) fatal("usage: stage <game dir> <run dir> <exe>", .{});
    const game_path, const run_arg, const exe_path = .{ args[1], args[2], args[3] };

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
            // the install's folders, linked
            .directory => if (!exists(io, run, entry.name)) {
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

    try copyIfDifferent(arena, io, exe_path, run, "GildeGold.exe");

    // current Windows reports 16-bit display modes only under this compatibility layer (else the game exits at
    // start)
    if (builtin.os.tag == .windows) try setCompatLayer(arena, io, try std.fs.path.join(arena, &.{ run_path, "GildeGold.exe" }));
}

fn exists(io: Io, dir: Dir, name: []const u8) bool {
    _ = dir.statFile(io, name, .{ .follow_symlinks = false }) catch return false;
    return true;
}

fn linkDir(arena: std.mem.Allocator, io: Io, target: []const u8, link: []const u8) !void {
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

fn copyIfDifferent(arena: std.mem.Allocator, io: Io, src_path: []const u8, dest_dir: Dir, dest_name: []const u8) !void {
    const cwd = Dir.cwd();
    const src = try cwd.readFileAlloc(io, src_path, arena, .unlimited);
    const same = if (dest_dir.readFileAlloc(io, dest_name, arena, .unlimited)) |dest|
        std.mem.eql(u8, src, dest)
    else |_|
        false;
    if (!same) try Dir.copyFile(cwd, src_path, dest_dir, dest_name, io, .{});
}

fn setCompatLayer(arena: std.mem.Allocator, io: Io, exe_path: []const u8) !void {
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
