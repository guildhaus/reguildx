//! A sample World for the tests of the header: its records round-trip through C (sample.c), which sees them by the
//! header the build writes from them (`sample.h`), the C compiler checking every field's offset. The tests run on
//! the game's target where the host can run it, and the World's own tests with them.

const std = @import("std");
const c_header = @import("c_header.zig");
const storage = @import("storage.zig");
const Ref = @import("ref.zig").Ref;

const Kind = enum(u8) {
    pub const c_prefix = "SAMPLE_KIND_";
    none,
    cart,
    feast,
};

pub const Sample = extern struct {
    pub const c_name = "SAMPLE";
    pub const c_anonymous = .{"kind_data"};

    id: i32,
    kind: Kind,
    name: [6]c_char,
    generation: u16,
    ratio: f32,
    total: i64,
    flags: packed struct(u8) { shown: bool, level: u7 },
    partner: Ref(Sample),
    kind_data: extern union {
        cart: extern struct { bld_id: i32, escort: u8 },
        feast: extern struct { food: u8, music: u8 },
        words: [3]u32,
    },
    grid: [2][3]i16,
};

pub const globals = [_]c_header.Global{
    .{ .c_name = "sample_Table", .T = [4]Sample },
    .{ .c_name = "sample_Count", .T = i32 },
};

pub fn writeHeader(w: *std.Io.Writer) std.Io.Writer.Error!void {
    try c_header.write(w, "src/zig/world/sample.zig", &globals);
}

comptime {
    storage.exportAll(&globals);
}

const table = storage.get(globals[0]);
const count = storage.get(globals[1]);

extern fn sample_FillFromC(k: c_int) void;
extern fn sample_CheckFromC(k: c_int) c_int;
extern fn sample_Deref(r: u32) ?*Sample;
extern fn sample_RefOf(k: c_int) u32;
extern fn sample_Retire(k: c_int) void;

test "a record written by C reads back in Zig" {
    sample_FillFromC(2);
    const s = &table[2];
    try std.testing.expectEqual(@as(i32, 42), s.id);
    try std.testing.expectEqual(Kind.feast, s.kind);
    try std.testing.expectEqualStrings("abc", std.mem.sliceTo(@as([*:0]const u8, @ptrCast(&s.name)), 0));
    try std.testing.expectEqual(@as(f32, 1.5), s.ratio);
    try std.testing.expectEqual(@as(i64, -5_000_000_000), s.total);
    try std.testing.expect(s.flags.shown);
    try std.testing.expectEqual(@as(u7, 9), s.flags.level);
    try std.testing.expectEqual(@as(u8, 7), s.kind_data.feast.food);
    try std.testing.expectEqual(@as(u8, 9), s.kind_data.feast.music);
    try std.testing.expectEqual(@as(i16, -3), s.grid[1][2]);
    try std.testing.expectEqual(&table[1], s.partner.get(table).?);
    try std.testing.expectEqual(@as(i32, 4), count.*);
}

test "a record written by Zig reads back in C" {
    table[0] = std.mem.zeroes(Sample);
    table[0].id = -7;
    table[0].kind = .cart;
    table[0].kind_data.cart = .{ .bld_id = 420, .escort = 2 };
    table[0].grid[0][1] = 300;
    table[0].total = 1 << 40;
    try std.testing.expectEqual(@as(c_int, 1), sample_CheckFromC(0));
}

test "a reference made in Zig resolves in C, and none after the record is retired" {
    const r = Ref(Sample).of(table, &table[3]);
    try std.testing.expectEqual(&table[3], sample_Deref(@backingInt(r)).?);
    try std.testing.expectEqual(@backingInt(r), sample_RefOf(3));
    try std.testing.expectEqual(null, sample_Deref(0));
    sample_Retire(3);
    try std.testing.expectEqual(null, sample_Deref(@backingInt(r)));
    try std.testing.expectEqual(null, r.get(table));
}

test {
    _ = @import("world.zig");
}
