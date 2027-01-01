//! The save's walk of the World (docs/saves.md): a global is one block, its C name (a length byte and the bytes), its
//! record's size and its count (u32 each; a global that is no table is one record), then the records' bytes.
//!
//! A record's bytes are its layout with what is no state zeroed, as netsum's reflection sees it (reflect.zig): a
//! field named `pad…`, the gaps between fields, a union's variants other than the one the record's
//! `netsumVariant(rec, "field")` names (a record without one has its unions' bytes written whole). A slot's
//! generation is written: a new game and a load start them alike, so the saved ones name the same records after a
//! load. The reader takes the bytes as they are: a pool keeps its slots, a Ref its slot and generation.

const std = @import("std");
const c_header = @import("c_header.zig");
const storage = @import("storage.zig");

/// the record of a global of type T: a table's element, else T
pub fn Record(comptime T: type) type {
    return if (@typeInfo(T) == .array) @typeInfo(T).array.child else T;
}

pub fn recordCount(comptime T: type) u32 {
    return if (@typeInfo(T) == .array) @typeInfo(T).array.len else 1;
}

fn isPad(comptime name: []const u8) bool {
    return std.mem.startsWith(u8, name, "pad");
}

/// whether every byte of a T is state: its bytes are written as they are
fn plain(comptime T: type) bool {
    @setEvalBranchQuota(100_000);
    return switch (@typeInfo(T)) {
        .bool, .int, .float, .@"enum" => true,
        .array => |a| plain(a.child),
        .@"struct" => |s| switch (s.layout) {
            .@"packed" => true,
            else => blk: {
                var size = 0;
                for (s.field_names, s.field_types) |name, F| {
                    if (isPad(name) or !plain(F)) break :blk false;
                    size += @sizeOf(F);
                }
                break :blk size == @sizeOf(T);
            },
        },
        .@"union" => |u| u.layout == .@"packed",
        else => @compileError(@typeName(T) ++ " is no World type"),
    };
}

/// The state of rec into out: its bytes, what is no state zero.
pub fn stateBytes(comptime R: type, rec: *const R, out: *[@sizeOf(R)]u8) void {
    @memset(out, 0);
    copyState(R, rec, "", R, @ptrCast(rec), out);
}

/// src's bytes of a value of type F, a part of the record rec (named field, which its union's variant asks for), into
/// the same bytes of out
fn copyState(
    comptime R: type,
    rec: *const R,
    comptime field: []const u8,
    comptime F: type,
    src: [*]const u8,
    out: []u8,
) void {
    if (comptime plain(F)) {
        @memcpy(out[0..@sizeOf(F)], src[0..@sizeOf(F)]);
        return;
    }
    switch (@typeInfo(F)) {
        .array => |a| for (0..a.len) |k| {
            const at = k * @sizeOf(a.child);
            copyState(R, rec, field, a.child, src + at, out[at..]);
        },
        .@"struct" => |s| inline for (s.field_names, s.field_types) |name, V| {
            if (comptime isPad(name)) continue;
            const at = @offsetOf(F, name);
            copyState(R, rec, name, V, src + at, out[at..]);
        },
        .@"union" => |u| {
            if (!@hasDecl(R, "netsumVariant")) {
                @memcpy(out[0..@sizeOf(F)], src[0..@sizeOf(F)]);
                return;
            }
            const active = R.netsumVariant(rec, field) orelse return;
            inline for (u.field_names, u.field_types) |name, V| {
                if (std.mem.eql(u8, name, active)) copyState(R, rec, name, V, src, out);
            }
        },
        else => unreachable,
    }
}

/// a block's name, the size of its record and its count
pub const BlockHead = struct {
    name: [255]u8 = undefined,
    name_len: u8 = 0,
    size: u32 = 0,
    count: u32 = 0,

    pub fn nameSlice(h: *const BlockHead) []const u8 {
        return h.name[0..h.name_len];
    }
};

/// Writes global g as a block to w (`write([]const u8) bool`, false on a failed write): false when a write failed.
pub fn writeGlobal(w: anytype, comptime g: c_header.Global) bool {
    return writeGlobalFixed(w, g, null);
}

/// Changes a copy of record i of a global before the save writes it: what the record holds that is a machine's own
/// (an event's slot) in the form every machine writes alike.
pub const Fix = *const fn (rec: *anyopaque, i: c_int) callconv(.c) void;

/// writeGlobal with each record's copy changed by fix first (none: the records as they are)
pub fn writeGlobalFixed(w: anytype, comptime g: c_header.Global, fix: ?Fix) bool {
    const R = Record(g.T);
    const value = storage.get(g);
    const recs: []const R = if (@typeInfo(g.T) == .array) value[0..] else @as(*const [1]R, value)[0..];
    var head: [9]u8 = undefined;
    head[0] = @intCast(g.c_name.len);
    std.mem.writeInt(u32, head[1..5], @sizeOf(R), .little);
    std.mem.writeInt(u32, head[5..9], recordCount(g.T), .little);
    if (!w.write(head[0..1]) or !w.write(g.c_name) or !w.write(head[1..])) return false;
    if (comptime plain(R)) if (fix == null) return w.write(std.mem.sliceAsBytes(recs));
    var buf: [@sizeOf(R)]u8 = undefined;
    for (recs, 0..) |*r, i| {
        if (fix) |f| {
            var copy = r.*;
            f(&copy, @intCast(i));
            stateBytes(R, &copy, &buf);
        } else stateBytes(R, r, &buf);
        if (!w.write(&buf)) return false;
    }
    return true;
}

/// Reads a block's head from r (`read([]u8) bool`, false when the bytes are not there).
pub fn readHead(r: anytype, head: *BlockHead) bool {
    var n: [1]u8 = undefined;
    var words: [8]u8 = undefined;
    if (!r.read(&n)) return false;
    head.name_len = n[0];
    if (!r.read(head.name[0..head.name_len]) or !r.read(&words)) return false;
    head.size = std.mem.readInt(u32, words[0..4], .little);
    head.count = std.mem.readInt(u32, words[4..8], .little);
    return true;
}

/// whether a block of head holds global g as this build lays it out
pub fn fits(comptime g: c_header.Global, head: *const BlockHead) bool {
    return std.mem.eql(u8, head.nameSlice(), g.c_name) and head.size == @sizeOf(Record(g.T)) and
        head.count == recordCount(g.T);
}

/// Reads the records of global g, whose block's head fits it, from r: false when the bytes are not there.
pub fn readRecords(r: anytype, comptime g: c_header.Global) bool {
    return r.read(std.mem.asBytes(storage.get(g)));
}

const Variant = extern struct {
    kind: u8,
    pad01: [3]u8,
    data: extern union { a: extern struct { x: i32, b: u8 }, c: [8]u8 },

    pub fn netsumVariant(v: *const Variant, comptime _: []const u8) ?[]const u8 {
        return switch (v.kind) {
            1 => "a",
            2 => "c",
            else => null,
        };
    }
};

const test_globals = [_]c_header.Global{
    .{ .c_name = "save_test_Variants", .T = [2]Variant },
    .{ .c_name = "save_test_Word", .T = i32 },
};

comptime {
    if (@import("builtin").is_test) storage.exportAll(&test_globals);
}

test "stateBytes: pads, gaps and the union's other bytes zero" {
    var v: Variant = undefined;
    @memset(std.mem.asBytes(&v), 0xaa);
    v.kind = 1;
    v.data.a.x = 7;
    v.data.a.b = 9;
    var out: [@sizeOf(Variant)]u8 = undefined;
    stateBytes(Variant, &v, &out);
    try std.testing.expectEqualSlices(u8, &.{ 1, 0, 0, 0, 7, 0, 0, 0, 9, 0, 0, 0 }, &out);
    v.kind = 0;
    stateBytes(Variant, &v, &out);
    const zero: [12]u8 = @splat(0);
    try std.testing.expectEqualSlices(u8, &zero, &out);
}

const Buffer = struct {
    bytes: [256]u8 = undefined,
    len: usize = 0,
    at: usize = 0,

    fn write(b: *Buffer, s: []const u8) bool {
        if (b.len + s.len > b.bytes.len) return false;
        @memcpy(b.bytes[b.len..][0..s.len], s);
        b.len += s.len;
        return true;
    }

    fn read(b: *Buffer, s: []u8) bool {
        if (b.at + s.len > b.len) return false;
        @memcpy(s, b.bytes[b.at..][0..s.len]);
        b.at += s.len;
        return true;
    }
};

fn fixTest(rec: *anyopaque, i: c_int) callconv(.c) void {
    const v: *Variant = @ptrCast(@alignCast(rec));
    if (i == 1) v.data.a.x = 99;
}

test "writeGlobalFixed: the copy is changed and written, the record stays" {
    const table = storage.get(test_globals[0]);
    table.* = .{
        .{ .kind = 1, .pad01 = .{ 0, 0, 0 }, .data = .{ .a = .{ .x = 5, .b = 1 } } },
        .{ .kind = 1, .pad01 = .{ 0, 0, 0 }, .data = .{ .a = .{ .x = 6, .b = 2 } } },
    };
    var b: Buffer = .{};
    try std.testing.expect(writeGlobalFixed(&b, test_globals[0], fixTest));
    try std.testing.expectEqual(@as(i32, 6), table[1].data.a.x);
    var head: BlockHead = .{};
    try std.testing.expect(readHead(&b, &head) and readRecords(&b, test_globals[0]));
    try std.testing.expectEqual(@as(i32, 5), table[0].data.a.x);
    try std.testing.expectEqual(@as(i32, 99), table[1].data.a.x);
}

test "writeGlobal, readHead, readRecords: a table and a word come back; a block of another layout does not fit" {
    const table = storage.get(test_globals[0]);
    const word = storage.get(test_globals[1]);
    table.* = .{
        .{ .kind = 2, .pad01 = .{ 0, 0, 0 }, .data = .{ .c = .{ 1, 2, 3, 4, 5, 6, 7, 8 } } },
        .{ .kind = 1, .pad01 = .{ 0, 0, 0 }, .data = .{ .a = .{ .x = -1, .b = 4 } } },
    };
    word.* = 4711;
    var b: Buffer = .{};
    try std.testing.expect(writeGlobal(&b, test_globals[0]) and writeGlobal(&b, test_globals[1]));
    const saved = table.*;
    table.* = undefined;
    word.* = 0;
    var head: BlockHead = .{};
    try std.testing.expect(readHead(&b, &head) and fits(test_globals[0], &head));
    try std.testing.expect(!fits(test_globals[1], &head));
    try std.testing.expect(readRecords(&b, test_globals[0]));
    try std.testing.expectEqualSlices(u8, std.mem.asBytes(&saved[0])[0..12], std.mem.asBytes(&table[0])[0..12]);
    try std.testing.expectEqual(@as(i32, -1), table[1].data.a.x);
    try std.testing.expect(readHead(&b, &head) and fits(test_globals[1], &head));
    try std.testing.expectEqual(@as(u32, 4), head.size);
    try std.testing.expect(readRecords(&b, test_globals[1]));
    try std.testing.expectEqual(@as(i32, 4711), word.*);
    try std.testing.expect(!readHead(&b, &head));
}
