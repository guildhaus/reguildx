//! A patch to a .form file, in ZON: the original's SHA-256 and what differs from it.
//!
//!   .{
//!       .original = "2c892a04...",
//!       .windows = .{
//!           .@"1" = .{
//!               .h = 380,
//!               .items = .{
//!                   .@"13" = .{ .slider = .{ .x = 208, .y = 328, .pic = "_SLIDER_GOLD_WAAGERECHT", .length = 140, .flags = 2 } },
//!               },
//!           },
//!       },
//!   }
//!
//! Windows and items are addressed by index. A window's fields replace the original's, the ones not named stay;
//! an item is replaced whole. An index one past the end appends (a new window is given whole, its items as a
//! list); an index further on is an error. The result has to be a form `encode` can write.

const std = @import("std");
pub const form = @import("form.zig");
const Allocator = std.mem.Allocator;
const Ast = std.zig.Ast;
const Zoir = std.zig.Zoir;
const Window = form.Window;
const Item = form.Item;

pub const Error = error{ Invalid, OutOfMemory };

/// The original form file with `source` (the patch, named `path` in messages) applied, allocated in `arena`.
/// error.Invalid with `message` set (in `arena`) when the patch does not apply.
pub fn apply(gpa: Allocator, arena: Allocator, original: []const u8, source: [:0]const u8, path: []const u8, message: *[]const u8) Error![]u8 {
    var ast = try Ast.parse(gpa, source, .{ .mode = .zon });
    defer ast.deinit(gpa);
    var zoir = try std.zig.ZonGen.generate(gpa, ast, .{ .parse_str_lits = false });
    defer zoir.deinit(gpa);
    var p: Patcher = .{ .arena = arena, .ast = &ast, .zoir = &zoir, .path = path, .message = message };
    // the syntax errors, reported by std.zon before any value is read
    if (zoir.hasCompileErrors()) _ = try p.parse(struct {}, .root);

    var sha: ?[]const u8 = null;
    var windows_node: ?Zoir.Node.Index = null;
    const root = try p.fields(.root, "a patch");
    for (root.names, 0..) |name, i| {
        const name_str = name.get(&zoir);
        const val = root.vals.at(@intCast(i));
        if (std.mem.eql(u8, name_str, "original")) {
            sha = try p.parse([]const u8, val);
        } else if (std.mem.eql(u8, name_str, "windows")) {
            windows_node = val;
        } else return p.fail(val, "a patch has no field '{s}' (original, windows)", .{name_str});
    }
    const want = sha orelse return p.fail(.root, "the patch names no .original (the SHA-256 of the form it changes)", .{});
    const have = form.sha256Hex(original);
    if (!std.mem.eql(u8, want, &have)) {
        message.* = try std.fmt.allocPrint(arena, "{s}: the original is {s}, the patch is for {s}", .{ path, &have, want });
        return error.Invalid;
    }

    var diag: form.Diagnostic = .{};
    var f = form.decode(arena, original, &diag) catch |err| switch (err) {
        error.Invalid => {
            message.* = try std.fmt.allocPrint(arena, "{s}: the original: {f}", .{ path, diag });
            return error.Invalid;
        },
        else => |e| return e,
    };
    if (windows_node) |node| {
        var windows: std.ArrayList(Window) = .fromOwnedSlice(try arena.dupe(Window, f.windows));
        for (try p.indexed(node, "window")) |e| {
            if (e.index < windows.items.len) {
                try p.applyWindow(&windows.items[e.index], e.node);
            } else if (e.index == windows.items.len) {
                try windows.append(arena, try p.parse(Window, e.node));
            } else return p.fail(e.node, "window {d} is past the end (the form has {d})", .{ e.index, windows.items.len });
        }
        f.windows = windows.items;
    }

    return form.encode(arena, f, &diag) catch |err| switch (err) {
        error.Invalid => {
            message.* = try std.fmt.allocPrint(arena, "{s}: the patched form: {f}", .{ path, diag });
            return error.Invalid;
        },
        else => |e| return e,
    };
}

const Patcher = struct {
    arena: Allocator,
    ast: *const Ast,
    zoir: *const Zoir,
    path: []const u8,
    message: *[]const u8,

    const Fields = @FieldType(Zoir.Node, "struct_literal");
    const Entry = struct { index: usize, node: Zoir.Node.Index };

    fn fail(p: Patcher, node: Zoir.Node.Index, comptime fmt: []const u8, args: anytype) Error {
        const loc = p.ast.tokenLocation(0, p.ast.nodeMainToken(node.getAstNode(p.zoir)));
        p.message.* = try std.fmt.allocPrint(p.arena, "{s}:{d}:{d}: error: " ++ fmt, .{ p.path, loc.line + 1, loc.column + 1 } ++ args);
        return error.Invalid;
    }

    /// The value at `node` as a T, by std.zon (its messages).
    fn parse(p: Patcher, T: type, node: Zoir.Node.Index) Error!T {
        var diag: std.zon.parse.Diagnostics = undefined;
        return std.zon.parse.fromZoir(T, .{ .arena = p.arena, .ast = p.ast, .zoir = p.zoir, .node = node, .diagnostics = &diag }) catch |err| switch (err) {
            error.ParseZon => {
                p.message.* = try std.fmt.allocPrint(p.arena, "{f}", .{diag.fmt(p.path)});
                return error.Invalid;
            },
            else => |e| return e,
        };
    }

    fn fields(p: Patcher, node: Zoir.Node.Index, what: []const u8) Error!Fields {
        return switch (node.get(p.zoir)) {
            .struct_literal => |s| s,
            .empty_literal => .{ .names = &.{}, .vals = .{ .start = node, .len = 0 } },
            else => p.fail(node, "{s} is a struct: .{{ .name = value, ... }}", .{what}),
        };
    }

    /// The `.@"N" = value` fields of `node`, by index.
    fn indexed(p: Patcher, node: Zoir.Node.Index, what: []const u8) Error![]Entry {
        const s = try p.fields(node, "a list of changes");
        const entries = try p.arena.alloc(Entry, s.names.len);
        for (entries, s.names, 0..) |*e, name, i| {
            const val = s.vals.at(@intCast(i));
            const name_str = name.get(p.zoir);
            e.* = .{
                .index = std.fmt.parseUnsigned(usize, name_str, 10) catch
                    return p.fail(val, "a {s} is named by its index (.@\"3\"), not '{s}'", .{ what, name_str }),
                .node = val,
            };
        }
        std.mem.sort(Entry, entries, {}, struct {
            fn lt(_: void, a: Entry, b: Entry) bool {
                return a.index < b.index;
            }
        }.lt);
        return entries;
    }

    fn applyWindow(p: Patcher, win: *Window, node: Zoir.Node.Index) Error!void {
        const s = try p.fields(node, "a window's changes");
        next: for (s.names, 0..) |name, i| {
            const name_str = name.get(p.zoir);
            const val = s.vals.at(@intCast(i));
            if (std.mem.eql(u8, name_str, "items")) {
                try p.applyItems(win, val);
                continue;
            }
            inline for (@typeInfo(Window).@"struct".field_names, @typeInfo(Window).@"struct".field_types) |field, T| {
                if (comptime std.mem.eql(u8, field, "items")) continue;
                if (std.mem.eql(u8, name_str, field)) {
                    @field(win, field) = try p.parse(T, val);
                    continue :next;
                }
            }
            return p.fail(val, "a window has no field '{s}'", .{name_str});
        }
    }

    fn applyItems(p: Patcher, win: *Window, node: Zoir.Node.Index) Error!void {
        var items: std.ArrayList(Item) = .fromOwnedSlice(try p.arena.dupe(Item, win.items));
        for (try p.indexed(node, "item")) |e| {
            const item = try p.parse(Item, e.node);
            if (e.index < items.items.len) {
                items.items[e.index] = item;
            } else if (e.index == items.items.len) {
                try items.append(p.arena, item);
            } else return p.fail(e.node, "item {d} is past the end (the window has {d})", .{ e.index, items.items.len });
        }
        win.items = items.items;
    }
};

// ---- tests --------------------------------------------------------------------------------------------------

const testing = std.testing;

const slider: Item = .{ .slider = .{ .x = 208, .y = 8, .pic = "_SLIDER", .length = 140, .flags = 2 } };
const line: Item = .{ .picture = .{ .x = 72, .y = 56, .pic = "_LINE", .type = 5, .kind = 1 } };

/// A top window with a child of two items.
const base: form.Form = .{ .windows = &.{
    .{ .x = 104, .y = 120, .w = 575, .h = 449, .flags = 0x11, .font = "_FONT" },
    .{ .x = 136, .y = 168, .w = 508, .h = 344, .flags = 0x10, .parent = 0, .font = "_FONT", .items = &.{ slider, line } },
} };

const Patched = struct {
    arena: std.heap.ArenaAllocator,
    form: form.Form,

    fn deinit(r: *Patched) void {
        r.arena.deinit();
    }
};

/// `base` with the patch applied, decoded again. `{sha}` in the patch is base's SHA-256.
fn patchBase(comptime patch: []const u8) !Patched {
    var r: Patched = .{ .arena = .init(testing.allocator), .form = undefined };
    errdefer r.arena.deinit();
    const arena = r.arena.allocator();
    var diag: form.Diagnostic = .{};
    const original = try form.encode(arena, base, &diag);
    const sha = form.sha256Hex(original);
    const source = try std.mem.replaceOwned(u8, arena, patch, "{sha}", &sha);
    var message: []const u8 = "";
    const bytes = apply(testing.allocator, arena, original, try arena.dupeSentinel(u8, source, 0), "test.zon", &message) catch |err| {
        std.debug.print("{s}\n", .{message});
        return err;
    };
    r.form = try form.decode(arena, bytes, &diag);
    return r;
}

/// The message `apply` refuses the patch with.
fn expectRefused(comptime patch: []const u8, want: []const u8) !void {
    var arena: std.heap.ArenaAllocator = .init(testing.allocator);
    defer arena.deinit();
    var diag: form.Diagnostic = .{};
    const original = try form.encode(arena.allocator(), base, &diag);
    const sha = form.sha256Hex(original);
    const source = try std.mem.replaceOwned(u8, arena.allocator(), patch, "{sha}", &sha);
    var message: []const u8 = "";
    try testing.expectError(error.Invalid, apply(testing.allocator, arena.allocator(), original, try arena.allocator().dupeSentinel(u8, source, 0), "test.zon", &message));
    try testing.expectEqualStrings(want, message);
}

test "a window's fields replace the original's, the others stay" {
    var r = try patchBase(
        \\.{ .original = "{sha}", .windows = .{ .@"1" = .{ .h = 380, .pic = "_TIP" } } }
    );
    defer r.deinit();
    var want = base.windows[1];
    want.h = 380;
    want.pic = "_TIP";
    try testing.expectEqualDeep(form.Form{ .windows = &.{ base.windows[0], want } }, r.form);
}

test "an item at the next index is appended" {
    var r = try patchBase(
        \\.{ .original = "{sha}", .windows = .{ .@"1" = .{ .items = .{
        \\    .@"2" = .{ .slider = .{ .x = 208, .y = 328, .pic = "_SLIDER", .length = 140, .flags = 2 } },
        \\} } } }
    );
    defer r.deinit();
    try testing.expectEqualDeep(&[_]Item{ slider, line, .{ .slider = .{ .x = 208, .y = 328, .pic = "_SLIDER", .length = 140, .flags = 2 } } }, r.form.windows[1].items);
}

test "items at the next indices are appended in index order, whatever their order in the patch" {
    var r = try patchBase(
        \\.{ .original = "{sha}", .windows = .{ .@"1" = .{ .items = .{
        \\    .@"3" = .{ .anchor = .{ .x = 3, .y = 3, .window = 1 } },
        \\    .@"2" = .{ .anchor = .{ .x = 2, .y = 2, .window = 1 } },
        \\} } } }
    );
    defer r.deinit();
    try testing.expectEqualDeep(&[_]Item{ slider, line, .{ .anchor = .{ .x = 2, .y = 2, .window = 1 } }, .{ .anchor = .{ .x = 3, .y = 3, .window = 1 } } }, r.form.windows[1].items);
}

test "an item at an existing index is replaced whole" {
    var r = try patchBase(
        \\.{ .original = "{sha}", .windows = .{ .@"1" = .{ .items = .{
        \\    .@"0" = .{ .picture = .{ .x = 1, .y = 2, .pic = "_DOT", .type = 5 } },
        \\} } } }
    );
    defer r.deinit();
    try testing.expectEqualDeep(&[_]Item{ .{ .picture = .{ .x = 1, .y = 2, .pic = "_DOT", .type = 5 } }, line }, r.form.windows[1].items);
}

test "a window at the next index is appended whole, its items as a list" {
    var r = try patchBase(
        \\.{ .original = "{sha}", .windows = .{ .@"2" = .{
        \\    .x = 128, .y = 512, .w = 524, .h = 41, .parent = 0,
        \\    .items = .{ .{ .anchor = .{ .x = 1, .y = 1, .window = 2 } } },
        \\} } }
    );
    defer r.deinit();
    try testing.expectEqual(@as(usize, 3), r.form.windows.len);
    try testing.expectEqualDeep(Window{ .x = 128, .y = 512, .w = 524, .h = 41, .parent = 0, .items = &.{.{ .anchor = .{ .x = 1, .y = 1, .window = 2 } }} }, r.form.windows[2]);
}

test "a patch without windows gives the original back" {
    var r = try patchBase(
        \\.{ .original = "{sha}" }
    );
    defer r.deinit();
    try testing.expectEqualDeep(base, r.form);
}

test "the patch is for one original: another SHA-256 is refused" {
    var arena: std.heap.ArenaAllocator = .init(testing.allocator);
    defer arena.deinit();
    var diag: form.Diagnostic = .{};
    const original = try form.encode(arena.allocator(), base, &diag);
    var message: []const u8 = "";
    const other = "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad";
    try testing.expectError(error.Invalid, apply(testing.allocator, arena.allocator(), original, ".{ .original = \"" ++ other ++ "\" }", "test.zon", &message));
    const want = try std.fmt.allocPrint(arena.allocator(), "test.zon: the original is {s}, the patch is for {s}", .{ &form.sha256Hex(original), other });
    try testing.expectEqualStrings(want, message);
}

test "refused patches say where" {
    try expectRefused(
        \\.{ .windows = .{} }
    , "test.zon:1:2: error: the patch names no .original (the SHA-256 of the form it changes)");
    try expectRefused(
        \\.{ .original = "{sha}", .window = .{} }
    , "test.zon:1:95: error: a patch has no field 'window' (original, windows)");
    try expectRefused(
        \\.{ .original = "{sha}", .windows = .{ .@"3" = .{ .x = 0, .y = 0, .w = 1, .h = 1 } } }
    , "test.zon:1:107: error: window 3 is past the end (the form has 2)");
    try expectRefused(
        \\.{ .original = "{sha}", .windows = .{ .@"1" = .{ .items = .{ .@"5" = .{ .anchor = .{ .x = 0, .y = 0, .window = 1 } } } } } }
    , "test.zon:1:130: error: item 5 is past the end (the window has 2)");
    try expectRefused(
        \\.{ .original = "{sha}", .windows = .{ .first = .{} } }
    , "test.zon:1:108: error: a window is named by its index (.@\"3\"), not 'first'");
    try expectRefused(
        \\.{ .original = "{sha}", .windows = .{ .@"1" = .{ .colour = 3 } } }
    , "test.zon:1:119: error: a window has no field 'colour'");
}

test "a value of the wrong type and a syntax error get std.zon's messages" {
    try expectRefused(
        \\.{ .original = "{sha}", .windows = .{ .@"1" = .{ .h = "tall" } } }
    , "test.zon:1:114: error: expected type 'i16'");
    try expectRefused(
        \\.{ .original = "{sha}", .windows = .{ .@"1" = .{ .h = 380 } }
    , "test.zon:1:121: error: expected ',' after initializer");
}

test "the patched form must be one the file can hold" {
    try expectRefused(
        \\.{ .original = "{sha}", .windows = .{ .@"1" = .{ .parent = 1 } } }
    , "test.zon: the patched form: window 1: parent is not an earlier window");
}
