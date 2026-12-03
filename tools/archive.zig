//! The game's .bin archives (plain zips, see vfs_AddZip in src/vfs.c), read whole into memory.

const std = @import("std");
const Io = std.Io;
const Allocator = std.mem.Allocator;

pub const Entry = struct {
    /// as stored, with forward slashes (e.g. "Menu/OPTIONS_GAME.form")
    name: []const u8,
    data: []const u8,
};

/// Every file of the archive at `path`, in the archive's order; allocated in `arena`.
pub fn readAll(io: Io, arena: Allocator, dir: Io.Dir, path: []const u8) ![]Entry {
    const file = try dir.openFile(io, path, .{});
    defer file.close(io);
    var buf: [4096]u8 = undefined;
    var reader = file.reader(io, &buf);
    var it = try std.zip.Iterator.init(&reader);
    var entries: std.ArrayList(Entry) = .empty;
    var name_buf: [std.fs.max_path_bytes]u8 = undefined;
    while (try it.next()) |e| {
        const name = try e.getFilename(&reader, &name_buf, .{ .allow_backslashes = true });
        if (name.len == 0 or name[name.len - 1] == '/') continue; // a directory
        var out: Io.Writer.Allocating = .init(arena);
        try e.extractTo(&reader, &out.writer);
        try entries.append(arena, .{ .name = try arena.dupe(u8, name), .data = out.written() });
    }
    return entries.items;
}

/// The entry named `name`, ignoring case like the game's vfs (vfs_IgnoreCase).
pub fn find(entries: []const Entry, name: []const u8) ?Entry {
    for (entries) |e| {
        if (std.ascii.eqlIgnoreCase(e.name, name)) return e;
    }
    return null;
}
