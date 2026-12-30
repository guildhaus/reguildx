//! The game target's layout of the World's types (x86-windows, the C ABI of 32-bit Windows), computed from the types
//! alone: the header generator runs on the build's host, whose own layout may differ. The World allows only the types
//! below; a pointer, usize or a C long fails at compile time, as their size is the machine's.

const std = @import("std");

pub fn sizeOf(comptime T: type) comptime_int {
    if (T == usize or T == isize or T == c_long or T == c_ulong)
        @compileError(@typeName(T) ++ ": its size is the machine's, not the World's");
    return switch (@typeInfo(T)) {
        .bool => 1,
        .int => |i| intBytes(i.bits),
        .float => |f| switch (f.bits) {
            32 => 4,
            64 => 8,
            else => @compileError("the World has no float of " ++ std.fmt.comptimePrint("{d}", .{f.bits}) ++ " bits"),
        },
        .@"enum" => |e| sizeOf(e.tag_type),
        .array => |a| a.len * sizeOf(a.child),
        .@"struct" => |s| switch (s.layout) {
            .@"packed" => sizeOf(s.backing_integer.?),
            .@"extern" => structLayout(T).size,
            .auto => @compileError(@typeName(T) ++ ": a World record is extern"),
        },
        .@"union" => |u| switch (u.layout) {
            .@"packed" => sizeOf(u.backing_integer.?),
            .@"extern" => unionSize(T),
            .auto => @compileError(@typeName(T) ++ ": a World union is extern"),
        },
        else => @compileError(@typeName(T) ++ " is no World type"),
    };
}

pub fn alignOf(comptime T: type) comptime_int {
    return switch (@typeInfo(T)) {
        .bool => 1,
        .int, .float => sizeOf(T),
        .@"enum" => |e| alignOf(e.tag_type),
        .array => |a| alignOf(a.child),
        .@"struct" => |s| switch (s.layout) {
            .@"packed" => alignOf(s.backing_integer.?),
            else => structLayout(T).alignment,
        },
        .@"union" => |u| switch (u.layout) {
            .@"packed" => alignOf(u.backing_integer.?),
            else => blk: {
                var a = 1;
                for (u.field_types) |F| a = @max(a, alignOf(F));
                break :blk a;
            },
        },
        else => @compileError(@typeName(T) ++ " is no World type"),
    };
}

/// the offset of T's field `name` (an extern struct's; 0 in an extern union)
pub fn offsetOf(comptime T: type, comptime name: []const u8) comptime_int {
    @setEvalBranchQuota(eval_quota);
    return switch (@typeInfo(T)) {
        .@"struct" => |s| for (s.field_names, 0..) |f, i| {
            if (std.mem.eql(u8, f, name)) break structLayout(T).offsets[i];
        } else @compileError(@typeName(T) ++ " has no field " ++ name),
        .@"union" => 0,
        else => @compileError(@typeName(T) ++ " has no fields"),
    };
}

/// a big record's fields, each with its nested ones
const eval_quota = 1_000_000;

fn intBytes(bits: u16) comptime_int {
    return switch (bits) {
        8, 16, 32, 64 => bits / 8,
        else => @compileError("the World's integers are of 8, 16, 32 or 64 bits"),
    };
}

fn alignUp(n: comptime_int, a: comptime_int) comptime_int {
    return (n + a - 1) / a * a;
}

fn StructLayout(comptime n: usize) type {
    return struct { offsets: [n]comptime_int, size: comptime_int, alignment: comptime_int };
}

fn structLayout(comptime T: type) StructLayout(@typeInfo(T).@"struct".field_types.len) {
    @setEvalBranchQuota(eval_quota);
    const s = @typeInfo(T).@"struct";
    var l: StructLayout(s.field_types.len) = .{ .offsets = undefined, .size = 0, .alignment = 1 };
    for (s.field_types, s.field_attrs, 0..) |F, attrs, i| {
        const a = fieldAlign(T, F);
        if (attrs.@"align" != (if (a < alignOf(F)) a else null))
            @compileError(@typeName(T) ++ ": a field of a World record is aligned as its type, or as its c_pack");
        l.offsets[i] = alignUp(l.size, a);
        l.size = l.offsets[i] + sizeOf(F);
        l.alignment = @max(l.alignment, a);
    }
    l.size = alignUp(l.size, l.alignment);
    return l;
}

/// A record that declares `c_pack` has C's `#pragma pack(c_pack)` layout: no field aligned beyond it. Its Zig fields
/// say so with their own `align`, as Zig has no packing of an extern struct.
fn fieldAlign(comptime T: type, comptime F: type) comptime_int {
    return if (@hasDecl(T, "c_pack")) @min(alignOf(F), T.c_pack) else alignOf(F);
}

fn unionSize(comptime T: type) comptime_int {
    var n = 0;
    for (@typeInfo(T).@"union".field_types) |F| n = @max(n, sizeOf(F));
    return alignUp(n, alignOf(T));
}

/// Fails the compilation where the compiler's own layout of T, for the target it compiles for, is not the one above:
/// the records are compiled for the game's target and the host's alike.
pub fn check(comptime T: type) void {
    comptime {
        @setEvalBranchQuota(eval_quota);
        if (@sizeOf(T) != sizeOf(T) or @alignOf(T) != alignOf(T))
            @compileError(@typeName(T) ++ ": the compiler's size or alignment is not the target's");
        switch (@typeInfo(T)) {
            .@"struct" => |s| if (s.layout == .@"extern") for (s.field_names, s.field_types) |f, F| {
                if (@offsetOf(T, f) != offsetOf(T, f))
                    @compileError(@typeName(T) ++ "." ++ f ++ ": not the target's offset");
                check(F);
            },
            .@"union" => |u| if (u.layout == .@"extern") for (u.field_types) |F| check(F),
            .array => |a| check(a.child),
            else => {},
        }
    }
}

test "layout: the x86 C ABI's padding and alignment" {
    const S = extern struct { a: u8, b: i32, c: u8, d: [3]u16, e: f64, f: extern union { x: u8, y: [5]u8 } };
    try std.testing.expectEqual(0, offsetOf(S, "a"));
    try std.testing.expectEqual(4, offsetOf(S, "b"));
    try std.testing.expectEqual(8, offsetOf(S, "c"));
    try std.testing.expectEqual(10, offsetOf(S, "d"));
    try std.testing.expectEqual(16, offsetOf(S, "e"));
    try std.testing.expectEqual(24, offsetOf(S, "f"));
    try std.testing.expectEqual(32, sizeOf(S));
    try std.testing.expectEqual(8, alignOf(S));
    check(S);
}

test "layout: a record of C's pack(2)" {
    const S = extern struct {
        pub const c_pack = 2;
        a: i32 align(2),
        b: u16,
        c: i32 align(2),
        d: u8,
    };
    try std.testing.expectEqual(6, offsetOf(S, "c"));
    try std.testing.expectEqual(12, sizeOf(S));
    try std.testing.expectEqual(2, alignOf(S));
    check(S);
}

test "layout: enums and packed structs by their integers" {
    const E = enum(u16) { a, b };
    const P = packed struct(u8) { a: u4, b: u4 };
    const S = extern struct { e: E, p: P, b: bool, n: u32 };
    try std.testing.expectEqual(2, offsetOf(S, "p"));
    try std.testing.expectEqual(3, offsetOf(S, "b"));
    try std.testing.expectEqual(8, sizeOf(S));
    check(S);
}
