//! The repository's assets/ folder, made into archives the game loads over its own. A folder under assets/ is
//! an archive's base name and holds patches to its entries: assets/forms/Menu/OPTIONS_GAME.zon patches
//! Menu/OPTIONS_GAME.form of forms.bin*. The patched entries go into forms.bin5, which the game's vfs prefers to
//! the originals (src/zig/vfs.zig, zip.dos_date). Only forms/ and its form patches so far.

const std = @import("std");
pub const form_patch = @import("form_patch.zig");
pub const zip = @import("zip.zig");
const Allocator = std.mem.Allocator;

pub const Error = error{ Invalid, OutOfMemory };

/// An archive file of the install, read whole.
pub const Archive = struct {
    /// e.g. "forms.bin0"
    name: []const u8,
    entries: []const zip.Entry,
};

pub const Patch = struct {
    /// under assets/, with forward slashes: "forms/Menu/OPTIONS_GAME.zon"
    name: []const u8,
    /// as messages name the file
    path: []const u8,
    source: [:0]const u8,
};

/// A file to write next to the originals.
pub const Output = struct {
    name: []const u8,
    data: []const u8,
};

/// The archive suffixes, the one the vfs prefers first (vfs_Ext).
pub const suffixes = [_][]const u8{ ".bin5", ".bin4", ".bin3", ".bin2", ".bin1", ".bin0", ".bin" };

/// The archives `patches` make of `originals` (forms.bin5; none without patches), in `arena`. error.Invalid
/// with `message` set (in `arena`) when a patch does not apply.
pub fn pack(gpa: Allocator, arena: Allocator, originals: []const Archive, patches: []const Patch, message: *[]const u8) Error![]Output {
    const entries = try patched(gpa, arena, originals, patches, message);
    if (entries.len == 0) return &.{};
    const name = "forms" ++ suffixes[0];
    var out: std.Io.Writer.Allocating = .init(arena);
    zip.write(&out.writer, entries) catch |err| switch (err) {
        error.WriteFailed => return error.OutOfMemory,
        error.TooBig => return fail(arena, message, "{s}: more than a zip holds", .{name}),
    };
    return arena.dupe(Output, &.{.{ .name = name, .data = out.written() }});
}

/// Each patch applied to its original, named as the original entry is, in the order of the patches' names.
pub fn patched(gpa: Allocator, arena: Allocator, originals: []const Archive, patches: []const Patch, message: *[]const u8) Error![]zip.Entry {
    const sorted = try arena.dupe(Patch, patches);
    std.mem.sort(Patch, sorted, {}, struct {
        fn lt(_: void, a: Patch, b: Patch) bool {
            return std.mem.lessThan(u8, a.name, b.name);
        }
    }.lt);
    const entries = try arena.alloc(zip.Entry, sorted.len);
    for (entries, sorted) |*e, p| {
        const slash = std.mem.indexOfScalar(u8, p.name, '/') orelse p.name.len;
        const base, const rest = .{ p.name[0..slash], p.name[@min(slash + 1, p.name.len)..] };
        if (!std.ascii.eqlIgnoreCase(base, "forms") or rest.len == 0)
            return fail(arena, message, "{s}: only forms/ is patched so far (forms/<entry>.zon patches <entry>.form)", .{p.path});
        if (!std.ascii.endsWithIgnoreCase(rest, ".zon"))
            return fail(arena, message, "{s}: forms/ holds form patches (.zon)", .{p.path});
        const want = try std.mem.concat(arena, u8, &.{ rest[0 .. rest.len - ".zon".len], ".form" });
        const original = find(originals, base, want) orelse
            return fail(arena, message, "{s}: no {s}.bin* archive holds {s}", .{ p.path, base, want });
        e.* = .{ .name = original.name, .data = try form_patch.apply(gpa, arena, original.data, p.source, p.path, message) };
    }
    return entries;
}

/// `name` (ignoring case, as the game's vfs) in the highest-ranking archive of base name `base` that holds it.
fn find(originals: []const Archive, base: []const u8, name: []const u8) ?zip.Entry {
    var best: ?zip.Entry = null;
    var best_rank: usize = suffixes.len;
    for (originals) |a| {
        const r = rank(a.name, base) orelse continue;
        if (r >= best_rank) continue;
        for (a.entries) |e| {
            if (std.ascii.eqlIgnoreCase(e.name, name)) {
                best, best_rank = .{ e, r };
                break;
            }
        }
    }
    return best;
}

/// The index in `suffixes` of archive `name`'s suffix (0 is preferred), if it is `base` with one.
pub fn rank(name: []const u8, base: []const u8) ?usize {
    if (!std.ascii.startsWithIgnoreCase(name, base)) return null;
    for (suffixes, 0..) |s, i| {
        if (std.ascii.eqlIgnoreCase(name[base.len..], s)) return i;
    }
    return null;
}

fn fail(arena: Allocator, message: *[]const u8, comptime fmt: []const u8, args: anytype) Error {
    message.* = try std.fmt.allocPrint(arena, fmt, args);
    return error.Invalid;
}

// ---- tests --------------------------------------------------------------------------------------------------

const testing = std.testing;
const form = form_patch.form;

/// A one-window form, told apart by its width.
fn formOf(arena: Allocator, w: i16) ![]u8 {
    var diag: form.Diagnostic = .{};
    return form.encode(arena, .{ .windows = &.{.{ .x = 0, .y = 0, .w = w, .h = 10 }} }, &diag);
}

/// A patch to `original` setting window 0's height to 20.
fn patchOf(arena: Allocator, name: []const u8, original: []const u8) !Patch {
    const source = try std.fmt.allocPrintSentinel(arena, ".{{ .original = \"{s}\", .windows = .{{ .@\"0\" = .{{ .h = 20 }} }} }}", .{&form.sha256Hex(original)}, 0);
    return .{ .name = name, .path = name, .source = source };
}

fn expectForm(arena: Allocator, want: form.Form, bytes: []const u8) !void {
    var diag: form.Diagnostic = .{};
    try testing.expectEqualDeep(want, try form.decode(arena, bytes, &diag));
}

test "a patch is applied to its original and stored under the original entry's name, found ignoring case" {
    var arena_state: std.heap.ArenaAllocator = .init(testing.allocator);
    defer arena_state.deinit();
    const arena = arena_state.allocator();
    const original = try formOf(arena, 100);
    const originals = [_]Archive{.{ .name = "forms.bin0", .entries = &.{
        .{ .name = "Menu/A.form", .data = "other" },
        .{ .name = "Menu/Options_Game.form", .data = original },
    } }};
    var message: []const u8 = "";
    const entries = try patched(testing.allocator, arena, &originals, &.{try patchOf(arena, "forms/menu/OPTIONS_GAME.zon", original)}, &message);
    try testing.expectEqual(1, entries.len);
    try testing.expectEqualStrings("Menu/Options_Game.form", entries[0].name);
    try expectForm(arena, .{ .windows = &.{.{ .x = 0, .y = 0, .w = 100, .h = 20 }} }, entries[0].data);
}

test "the original comes from the highest-ranking archive of the base name that holds the entry" {
    var arena_state: std.heap.ArenaAllocator = .init(testing.allocator);
    defer arena_state.deinit();
    const arena = arena_state.allocator();
    const ranked = try formOf(arena, 2);
    const entry = struct {
        fn of(a: Allocator, data: []const u8) ![]const zip.Entry {
            return a.dupe(zip.Entry, &.{.{ .name = "a.form", .data = data }});
        }
    }.of;
    // .bin3 lacks the entry, formsx.bin5 is another archive
    const originals = [_]Archive{
        .{ .name = "forms.bin", .entries = try entry(arena, try formOf(arena, 1)) },
        .{ .name = "Forms.BIN2", .entries = try entry(arena, ranked) },
        .{ .name = "forms.bin3", .entries = &.{.{ .name = "b.form", .data = try formOf(arena, 3) }} },
        .{ .name = "formsx.bin5", .entries = try entry(arena, try formOf(arena, 4)) },
        .{ .name = "forms.bin0", .entries = try entry(arena, try formOf(arena, 5)) },
    };
    var message: []const u8 = "";
    const entries = try patched(testing.allocator, arena, &originals, &.{try patchOf(arena, "forms/a.zon", ranked)}, &message);
    try expectForm(arena, .{ .windows = &.{.{ .x = 0, .y = 0, .w = 2, .h = 20 }} }, entries[0].data);
}

test "pack writes forms.bin5: the patched entries zipped, in the order of the patches' names" {
    var arena_state: std.heap.ArenaAllocator = .init(testing.allocator);
    defer arena_state.deinit();
    const arena = arena_state.allocator();
    const a, const b = .{ try formOf(arena, 1), try formOf(arena, 2) };
    const originals = [_]Archive{.{ .name = "forms.bin0", .entries = &.{ .{ .name = "b.form", .data = b }, .{ .name = "a.form", .data = a } } }};
    const patches = [_]Patch{ try patchOf(arena, "forms/b.zon", b), try patchOf(arena, "forms/a.zon", a) };
    var message: []const u8 = "";
    const out = try pack(testing.allocator, arena, &originals, &patches, &message);
    try testing.expectEqual(1, out.len);
    try testing.expectEqualStrings("forms.bin5", out[0].name);
    const entries = try patched(testing.allocator, arena, &originals, &patches, &message);
    try testing.expectEqualStrings("a.form", entries[0].name);
    try testing.expectEqualStrings("b.form", entries[1].name);
    var want: std.Io.Writer.Allocating = .init(arena);
    try zip.write(&want.writer, entries);
    try testing.expectEqualSlices(u8, want.written(), out[0].data);
}

test "no patches, no archive" {
    var message: []const u8 = "";
    try testing.expectEqual(0, (try pack(testing.allocator, testing.allocator, &.{}, &.{}, &message)).len);
}

/// The message `patched` refuses the patch `name` (patching a.form's original) with.
fn expectRefused(name: []const u8, source: ?[:0]const u8, want: []const u8) !void {
    var arena_state: std.heap.ArenaAllocator = .init(testing.allocator);
    defer arena_state.deinit();
    const arena = arena_state.allocator();
    const original = try formOf(arena, 1);
    const originals = [_]Archive{
        .{ .name = "forms.bin0", .entries = &.{.{ .name = "a.form", .data = original }} },
        .{ .name = "music.bin0", .entries = &.{.{ .name = "a.zon", .data = "" }} },
    };
    var p = try patchOf(arena, name, original);
    if (source) |s| p.source = s;
    var message: []const u8 = "";
    try testing.expectError(error.Invalid, patched(testing.allocator, arena, &originals, &.{p}, &message));
    try testing.expectEqualStrings(want, message);
}

test "refused patches say which and why" {
    try expectRefused("music/a.zon", null, "music/a.zon: only forms/ is patched so far (forms/<entry>.zon patches <entry>.form)");
    try expectRefused("readme.txt", null, "readme.txt: only forms/ is patched so far (forms/<entry>.zon patches <entry>.form)");
    try expectRefused("forms/a.form", null, "forms/a.form: forms/ holds form patches (.zon)");
    try expectRefused("forms/Menu/a.zon", null, "forms/Menu/a.zon: no forms.bin* archive holds Menu/a.form");
    var arena: std.heap.ArenaAllocator = .init(testing.allocator);
    defer arena.deinit();
    const other = "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad";
    try expectRefused("forms/a.zon", ".{ .original = \"" ++ other ++ "\" }", try std.fmt.allocPrint(
        arena.allocator(),
        "forms/a.zon: the original is {s}, the patch is for " ++ other,
        .{&form.sha256Hex(try formOf(arena.allocator(), 1))},
    ));
}
