//! The archives of assets/ (assets.zig) made by the game itself, from the install it runs in: a release ships no
//! file derived from the game's data, only the patches, built into the exe (build.zig's asset_patches). The
//! archives go into the port's own Resources folder, which the vfs reads above the install's (vfs.zig's base).

const std = @import("std");
const builtin = @import("builtin");
const assets = @import("assets.zig");
const vfs = @import("vfs.zig");
const Allocator = std.mem.Allocator;

extern "c" fn remove(path: [*:0]const u8) c_int;

/// Writes into `root` the archives `patches` make of `base`'s (both folders' paths end in a separator); a file
/// already holding the bytes is left alone. When a patch does not apply (another release of the game), the
/// archives a patch would make are removed, so that the game runs with the install's: error.Invalid with
/// `message` set (in `arena`).
pub fn write(
    gpa: Allocator,
    arena: Allocator,
    root: []const u8,
    base: []const u8,
    patches: []const assets.Patch,
    message: *[]const u8,
) !void {
    var stems: std.ArrayList([]const u8) = .empty;
    for (patches) |p| {
        const stem = p.name[0 .. std.mem.indexOfScalar(u8, p.name, '/') orelse p.name.len];
        for (stems.items) |s| {
            if (std.ascii.eqlIgnoreCase(s, stem)) break;
        } else try stems.append(arena, stem);
    }
    var originals: std.ArrayList(assets.Archive) = .empty;
    for (stems.items) |stem| for (assets.suffixes[1..]) |suffix| {
        const name = try std.mem.concat(arena, u8, &.{ stem, suffix });
        const path = try std.mem.concatWithSentinel(arena, u8, &.{ base, name }, 0);
        const entries = try vfs.readArchive(gpa, arena, path) orelse continue;
        try originals.append(arena, .{ .name = name, .entries = entries });
    };
    const outputs = assets.pack(gpa, arena, originals.items, patches, message) catch |err| {
        for (stems.items) |stem| {
            const path = try std.mem.concatWithSentinel(arena, u8, &.{ root, stem, assets.suffixes[0] }, 0);
            _ = remove(path);
        }
        return err;
    };
    for (outputs) |o| {
        const path = try std.mem.concatWithSentinel(arena, u8, &.{ root, o.name }, 0);
        if (sameBytes(arena, path, o.data)) continue;
        const f = std.c.fopen(path, "wb") orelse return fail(arena, message, "cannot write {s}", .{path});
        const n = std.c.fwrite(o.data.ptr, 1, o.data.len, f);
        if (std.c.fclose(f) != 0 or n != o.data.len) return fail(arena, message, "cannot write {s}", .{path});
    }
}

fn sameBytes(arena: Allocator, path: [:0]const u8, data: []const u8) bool {
    const f = std.c.fopen(path, "rb") orelse return false;
    defer _ = std.c.fclose(f);
    const buf = arena.alloc(u8, data.len + 1) catch return false;
    return std.c.fread(buf.ptr, 1, buf.len, f) == data.len and std.mem.eql(u8, buf[0..data.len], data);
}

fn fail(arena: Allocator, message: *[]const u8, comptime fmt: []const u8, args: anytype) error{ Invalid, OutOfMemory } {
    message.* = try std.fmt.allocPrint(arena, fmt, args);
    return error.Invalid;
}

/// include/assets.h: the exe's patches applied to the install's Resources `base`, into the port's `root`. 1 when
/// done; 0 with the reason in `msg` (cut to `msg_len`) when not, and the game runs with the install's archives.
fn assetsWrite(root: [*:0]const u8, base: [*:0]const u8, msg: [*]u8, msg_len: c_int) callconv(.c) c_int {
    const built = @import("asset_patches").files;
    var arena_state: std.heap.ArenaAllocator = .init(std.heap.c_allocator);
    defer arena_state.deinit();
    const arena = arena_state.allocator();
    var message: []const u8 = "";
    const ok = ok: {
        var patches: [built.len]assets.Patch = undefined;
        for (&patches, built) |*p, b| p.* = .{ .name = b[0], .path = b[0], .source = b[1] };
        write(std.heap.c_allocator, arena, std.mem.span(root), std.mem.span(base), &patches, &message) catch |err| {
            if (err != error.Invalid) message = @errorName(err);
            break :ok false;
        };
        break :ok true;
    };
    if (msg_len > 0) {
        const n = @min(message.len, @as(usize, @intCast(msg_len)) - 1);
        @memcpy(msg[0..n], message[0..n]);
        msg[n] = 0;
    }
    return @intFromBool(ok);
}

comptime {
    if (!builtin.is_test) @export(&assetsWrite, .{ .name = "assets_Write" });
}

// ---- tests ------------------------------------------------------------------------------------------------------

const testing = std.testing;

fn writeTestFile(path: [:0]const u8, data: []const u8) !void {
    const f = std.c.fopen(path, "wb") orelse return error.CannotWrite;
    defer _ = std.c.fclose(f);
    if (std.c.fwrite(data.ptr, 1, data.len, f) != data.len) return error.CannotWrite;
}

test "assets_c: the patches applied to the base's archive go into the root, unchanged ones left; a stale one removed" {
    const form = assets.form_patch.form;
    var arena_state: std.heap.ArenaAllocator = .init(testing.allocator);
    defer arena_state.deinit();
    const arena = arena_state.allocator();
    var tmp = testing.tmpDir(.{});
    defer tmp.cleanup();
    try tmp.dir.createDirPath(testing.io, "own");
    try tmp.dir.createDirPath(testing.io, "base");
    const root = try std.fmt.allocPrint(arena, ".zig-cache/tmp/{s}/own/", .{tmp.sub_path});
    const base = try std.fmt.allocPrint(arena, ".zig-cache/tmp/{s}/base/", .{tmp.sub_path});

    var diag: form.Diagnostic = .{};
    const original = try form.encode(arena, .{ .windows = &.{.{ .x = 0, .y = 0, .w = 5, .h = 10 }} }, &diag);
    var out: std.Io.Writer.Allocating = .init(arena);
    try assets.zip.write(&out.writer, &.{.{ .name = "Menu\\A.form", .data = original }});
    try writeTestFile(try std.mem.concatWithSentinel(arena, u8, &.{ base, "forms.bin0" }, 0), out.written());

    const fmt = ".{{ .original = \"{s}\", .windows = .{{ .@\"0\" = .{{ .h = 20 }} }} }}";
    const source = try std.fmt.allocPrintSentinel(arena, fmt, .{&form.sha256Hex(original)}, 0);
    const patch: assets.Patch = .{ .name = "forms/Menu/A.zon", .path = "forms/Menu/A.zon", .source = source };
    var message: []const u8 = "";
    try write(testing.allocator, arena, root, base, &.{patch}, &message);
    const bin5 = try std.mem.concatWithSentinel(arena, u8, &.{ root, "forms.bin5" }, 0);
    const entries = (try vfs.readArchive(testing.allocator, arena, bin5)).?;
    try testing.expectEqual(1, entries.len);
    try testing.expectEqualStrings("Menu/A.form", entries[0].name);
    try testing.expectEqual(20, (try form.decode(arena, entries[0].data, &diag)).windows[0].h);
    try write(testing.allocator, arena, root, base, &.{patch}, &message);

    const other: assets.Patch = .{ .name = patch.name, .path = patch.path, .source = ".{ .original = \"00\" }" };
    try testing.expectError(error.Invalid, write(testing.allocator, arena, root, base, &.{other}, &message));
    try testing.expect(std.c.fopen(bin5, "rb") == null);
}
