//! A World record's netsum row (src/zig/netsum.zig Row), walked from its type: every field in order, by its C name
//! (`holder`, `cart.bldId`, an array's elements as `name[i]`; an array in an array's records as `stops.load.good[i]`, i
//! the outer index times the inner array's length plus the inner one). The row is any value with netsum.Row's `put` and
//! `local`, so that the walk needs no netsum.
//!
//! - an integer, a bool or an enum is one value (signed as int, else uint); 64 bits are two, low first;
//! - a float is its bits; a packed struct or union its integer, as hex;
//! - a C char array is a text (its hash; the detail file shows it);
//! - a Ref is its target's stable id (the target type's `stable_id` names the field): slots differ between machines,
//!   the ids do not. -1 for none, -2 for one that names no live record (freed, or its slot reused);
//! - an extern union holds only the variant the record's `netsumVariant(rec, "field")` names (null: none of them),
//!   as its other bytes are no state;
//! - the fields a record, or a struct in it, names in `netsum_local` go to the machine's own hash, not the total;
//! - a field it names in `netsum_hashed` is one value, the hash of its bytes (FNV-1a): a table too long for a row;
//! - a field named `pad…` is no state: the bytes a layout kept for C keeps between two fields.

const std = @import("std");
const c_header = @import("c_header.zig");
const ref = @import("ref.zig");
const storage = @import("storage.zig");

pub const ref_none: u32 = 0xffff_ffff;
pub const ref_dead: u32 = 0xffff_fffe;

/// Puts the record rec of type T into row, its Refs resolved in the tables of globals.
pub fn putRecord(row: anytype, comptime globals: []const c_header.Global, comptime T: type, rec: *const T) void {
    putRecordAs(row, globals, T, rec, "");
}

/// putRecord with each field's name after prefix (`ids.`), for a record that shares its row with others
pub fn putRecordAs(
    row: anytype,
    comptime globals: []const c_header.Global,
    comptime T: type,
    rec: *const T,
    comptime prefix: []const u8,
) void {
    putFields(row, globals, T, rec, T, rec, prefix, false, -1);
}

/// Puts v, a global of type T that is no single record (a number, a table of records), into row by name.
pub fn putValueAs(
    row: anytype,
    comptime globals: []const c_header.Global,
    comptime T: type,
    v: *const T,
    comptime name: []const u8,
) void {
    putValue(row, globals, T, v, name, T, v, name, false, -1);
}

/// the most values the row of a record of type T holds: a union's longest variant
pub fn valueCount(comptime T: type) comptime_int {
    @setEvalBranchQuota(100_000);
    return switch (@typeInfo(T)) {
        .bool => 1,
        .int => |i| if (i.bits == 64) 2 else 1,
        .float => |f| if (f.bits == 64) 2 else 1,
        .@"enum" => 1,
        .array => |a| if (a.child == c_char) 1 else a.len * valueCount(a.child),
        .@"struct" => |s| switch (s.layout) {
            .@"packed" => 1,
            else => blk: {
                var n = 0;
                for (s.field_names, s.field_types) |name, F| {
                    if (isHashed(T, name)) n += 1 else if (!isPad(name)) n += valueCount(F);
                }
                break :blk n;
            },
        },
        .@"union" => |u| switch (u.layout) {
            .@"packed" => 1,
            else => blk: {
                var n = 0;
                for (u.field_types) |F| n = @max(n, valueCount(F));
                break :blk n;
            },
        },
        else => @compileError(@typeName(T) ++ " is no World type"),
    };
}

fn label(comptime name: []const u8) [*:0]const u8 {
    return comptime std.fmt.comptimePrint("{s}", .{name}).ptr;
}

/// the prefix of a struct's or a union's fields: an anonymous one's path is its record's prefix, which ends in a dot
fn subPrefix(comptime path: []const u8) []const u8 {
    return if (path.len == 0 or path[path.len - 1] == '.') path else path ++ ".";
}

fn isPad(comptime name: []const u8) bool {
    return std.mem.startsWith(u8, name, "pad");
}

fn isLocal(comptime T: type, comptime field: []const u8) bool {
    if (!@hasDecl(T, "netsum_local")) return false;
    for (T.netsum_local) |l| if (std.mem.eql(u8, l, field)) return true;
    return false;
}

fn isHashed(comptime T: type, comptime field: []const u8) bool {
    if (!@hasDecl(T, "netsum_hashed")) return false;
    for (T.netsum_hashed) |l| if (std.mem.eql(u8, l, field)) return true;
    return false;
}

fn anonymous(comptime T: type, comptime field: []const u8) bool {
    if (!@hasDecl(T, "c_anonymous")) return false;
    for (T.c_anonymous) |a| if (std.mem.eql(u8, a, field)) return true;
    return false;
}

fn putFields(
    row: anytype,
    comptime globals: []const c_header.Global,
    comptime R: type,
    rec: *const R,
    comptime T: type,
    v: *align(1) const T,
    comptime prefix: []const u8,
    comptime in_array: bool,
    index: i16,
) void {
    const s = @typeInfo(T).@"struct";
    inline for (s.field_names, s.field_types) |name, F| {
        if (comptime isPad(name)) continue;
        const path = comptime if (anonymous(T, name)) prefix else prefix ++ c_header.camel(name);
        const was = row.local;
        if (comptime isLocal(T, name)) row.local = true;
        if (comptime isHashed(T, name))
            row.put(label(path), index, .hex, std.hash.Fnv1a_32.hash(std.mem.asBytes(&@field(v, name))))
        else
            putValue(row, globals, R, rec, name, F, &@field(v, name), path, in_array, index);
        row.local = was;
    }
}

/// v of align(1): a field of a record of C's pack (its c_pack) is below its type's alignment
fn putValue(
    row: anytype,
    comptime globals: []const c_header.Global,
    comptime R: type,
    rec: *const R,
    comptime field: []const u8,
    comptime F: type,
    v: *align(1) const F,
    comptime path: []const u8,
    comptime in_array: bool,
    index: i16,
) void {
    switch (@typeInfo(F)) {
        .bool => row.put(label(path), index, .uint, @intFromBool(v.*)),
        .int => |i| if (i.bits == 64) {
            const w: u64 = @bitCast(v.*);
            row.put(label(path), 0, .hex, @truncate(w));
            row.put(label(path), 1, .hex, @truncate(w >> 32));
        } else if (i.signedness == .signed)
            row.put(label(path), index, .int, @bitCast(@as(i32, v.*)))
        else
            row.put(label(path), index, .uint, v.*),
        .float => |f| if (f.bits == 32)
            row.put(label(path), index, .float, @bitCast(v.*))
        else {
            const w: u64 = @bitCast(v.*);
            row.put(label(path), 0, .hex, @truncate(w));
            row.put(label(path), 1, .hex, @truncate(w >> 32));
        },
        .@"enum" => |e| if (comptime ref.isRef(F))
            row.put(label(path), index, .int, refId(globals, F, v.*))
        else if (@typeInfo(e.tag_type).int.signedness == .signed)
            row.put(label(path), index, .int, @bitCast(@as(i32, @backingInt(v.*))))
        else
            row.put(label(path), index, .uint, @backingInt(v.*)),
        .array => |a| if (a.child == c_char) {
            row.str(label(path), @as(*align(1) const [a.len]u8, @ptrCast(v)));
        } else {
            // an element of an outer array's record: one index over both, the outer element's first
            for (v, 0..) |*e, k| {
                const i: i16 = if (in_array) @intCast(@as(usize, @intCast(index)) * a.len + k) else @intCast(k);
                putValue(row, globals, R, rec, field, a.child, e, path, true, i);
            }
        },
        .@"struct" => |s| switch (s.layout) {
            .@"packed" => row.put(label(path), index, .hex, @as(u32, @backingInt(v.*))),
            else => {
                const sub = comptime subPrefix(path);
                putFields(row, globals, R, rec, F, v, sub, in_array, index);
            },
        },
        .@"union" => |u| switch (u.layout) {
            .@"packed" => row.put(label(path), index, .hex, @as(u32, @backingInt(v.*))),
            else => {
                if (!@hasDecl(R, "netsumVariant"))
                    @compileError(@typeName(R) ++ ": netsumVariant names the variant of its union " ++ field);
                const active = R.netsumVariant(rec, field) orelse return;
                const sub = comptime subPrefix(path);
                inline for (u.field_names, u.field_types) |name, V| {
                    if (std.mem.eql(u8, name, active)) {
                        const p = sub ++ comptime c_header.camel(name);
                        putValue(row, globals, R, rec, name, V, &@field(v, name), p, in_array, index);
                    }
                }
            },
        },
        else => @compileError(@typeName(F) ++ " is no World type"),
    }
}

/// a Ref's target as its stable id
fn refId(comptime globals: []const c_header.Global, comptime F: type, r: F) u32 {
    const T = F.Target;
    if (r == .none) return ref_none;
    const table = comptime for (globals) |g| {
        if (@typeInfo(g.T) == .array and @typeInfo(g.T).array.child == T) break g;
    } else @compileError(@typeName(T) ++ ": no table of the World holds it");
    const target = r.get(storage.get(table)) orelse return ref_dead;
    return @bitCast(@as(i32, @field(target, T.stable_id)));
}

const TestRow = struct {
    local: bool = false,
    n: usize = 0,
    names: [32][]const u8 = undefined,
    index: [32]i16 = undefined,
    v: [32]u32 = undefined,
    loc: [32]bool = undefined,

    fn put(r: *TestRow, name: [*:0]const u8, index: i16, comptime _: enum { int, uint, hex, float, str }, v: u32) void {
        r.names[r.n] = std.mem.span(name);
        r.index[r.n] = index;
        r.v[r.n] = v;
        r.loc[r.n] = r.local;
        r.n += 1;
    }

    fn str(r: *TestRow, name: [*:0]const u8, text: []const u8) void {
        r.put(name, -1, .str, @intCast(std.mem.indexOfScalar(u8, text, 0) orelse text.len));
    }

    fn expect(r: *const TestRow, k: usize, name: []const u8, index: i16, v: u32) !void {
        try std.testing.expectEqualStrings(name, r.names[k]);
        try std.testing.expectEqual(index, r.index[k]);
        try std.testing.expectEqual(v, r.v[k]);
    }
};

const Target = extern struct {
    pub const stable_id = "id";
    id: i32,
    generation: u16,
};

const Rec = extern struct {
    pub const c_anonymous = .{"data"};
    pub const netsum_local = .{"seen"};

    kind: u8,
    holder_id: i32,
    words: [2]i16,
    seen: bool,
    target: ref.Ref(Target),
    data: extern union { cart: extern struct { bld_id: i32 }, feast: extern struct { food: u8 } },

    pub fn netsumVariant(r: *const Rec, comptime field: []const u8) ?[]const u8 {
        comptime std.debug.assert(std.mem.eql(u8, field, "data"));
        return switch (r.kind) {
            1 => "cart",
            2 => "feast",
            else => null,
        };
    }
};

const test_globals = [_]c_header.Global{.{ .c_name = "reflect_test_Targets", .T = [2]Target }};

comptime {
    if (@import("builtin").is_test) storage.exportAll(&test_globals);
}

test "putRecord: the fields in order by their C names; the union's active variant; a local field" {
    const targets = storage.get(test_globals[0]);
    targets[1] = .{ .id = 4711, .generation = 3 };
    var r: TestRow = .{};
    const rec: Rec = .{
        .kind = 1,
        .holder_id = -1,
        .words = .{ 5, -6 },
        .seen = true,
        .target = .of(targets, &targets[1]),
        .data = .{ .cart = .{ .bld_id = 420 } },
    };
    putRecord(&r, &test_globals, Rec, &rec);
    try std.testing.expectEqual(@as(usize, 7), r.n);
    try r.expect(0, "kind", -1, 1);
    try r.expect(1, "holderId", -1, 0xffff_ffff);
    try r.expect(2, "words", 0, 5);
    try r.expect(3, "words", 1, @bitCast(@as(i32, -6)));
    try r.expect(4, "seen", -1, 1);
    try std.testing.expect(r.loc[4] and !r.loc[5]);
    try r.expect(5, "target", -1, 4711);
    try r.expect(6, "cart.bldId", -1, 420);
}

test "valueCount: a record's values as putRecord puts them, a union's longest variant" {
    try std.testing.expectEqual(7, valueCount(Rec));
    try std.testing.expectEqual(2, valueCount(extern struct { a: u64 }));
}

test "putRecord: an array in an array's records by one index" {
    const Inner = extern struct { good: [2]i32 };
    const Outer = extern struct { stops: [3]Inner };
    var o: Outer = undefined;
    for (&o.stops, 0..) |*st, i| st.good = .{ @intCast(10 * i), @intCast(10 * i + 1) };
    var r: TestRow = .{};
    putRecord(&r, &test_globals, Outer, &o);
    try std.testing.expectEqual(@as(usize, 6), r.n);
    try std.testing.expectEqual(valueCount(Outer), r.n);
    try r.expect(3, "stops.good", 3, 11);
    try r.expect(4, "stops.good", 4, 20);
}

test "putRecord: a hashed field is one value, the hash of its bytes" {
    const Cells = extern struct {
        pub const netsum_hashed = .{"cells"};
        cells: [300]u8,
        used: bool,
    };
    var c: Cells = .{ .cells = @splat(7), .used = true };
    var r: TestRow = .{};
    putRecord(&r, &test_globals, Cells, &c);
    try std.testing.expectEqual(2, valueCount(Cells));
    try std.testing.expectEqual(valueCount(Cells), r.n);
    try r.expect(0, "cells", -1, std.hash.Fnv1a_32.hash(&c.cells));
    try r.expect(1, "used", -1, 1);
}

test "putRecord: a Ref none, one to a reused slot; a union without its variant" {
    const targets = storage.get(test_globals[0]);
    targets[0] = .{ .id = 1, .generation = 0 };
    var rec: Rec = .{
        .kind = 0,
        .holder_id = 0,
        .words = .{ 0, 0 },
        .seen = false,
        .target = .none,
        .data = undefined,
    };
    var r: TestRow = .{};
    putRecord(&r, &test_globals, Rec, &rec);
    try std.testing.expectEqual(@as(usize, 6), r.n);
    try r.expect(5, "target", -1, ref_none);
    rec.target = .of(targets, &targets[0]);
    targets[0].generation = ref.nextGeneration(0);
    r = .{};
    putRecord(&r, &test_globals, Rec, &rec);
    try r.expect(5, "target", -1, ref_dead);
}

test "putRecordAs: an anonymous union's variant after the prefix; a local field of a struct in the record" {
    const Inner = extern struct {
        pub const netsum_local = .{"stamp"};
        stamp: i32,
        cells: i32,
    };
    const R = extern struct {
        pub const c_anonymous = .{"data"};
        kind: u8,
        data: extern union { walk: Inner, none: i32 },

        pub fn netsumVariant(_: *const @This(), comptime _: []const u8) ?[]const u8 {
            return "walk";
        }
    };
    const rec: R = .{ .kind = 1, .data = .{ .walk = .{ .stamp = 7, .cells = 3 } } };
    var r: TestRow = .{};
    putRecordAs(&r, &test_globals, R, &rec, "act.");
    try std.testing.expectEqual(@as(usize, 3), r.n);
    try r.expect(0, "act.kind", -1, 1);
    try r.expect(1, "act.walk.stamp", -1, 7);
    try r.expect(2, "act.walk.cells", -1, 3);
    try std.testing.expect(!r.loc[0] and r.loc[1] and !r.loc[2]);
}
