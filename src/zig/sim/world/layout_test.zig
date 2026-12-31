//! The records' layouts and the C defines the sim's names stand for, checked against the C compiler (world_test.c).

const std = @import("std");
const c = @import("game_c");
const aishared = @import("aishared");

const BuildingType = @import("values.zig").BuildingType;
const CharKind = @import("values.zig").CharKind;
const WorkOrder = @import("values.zig").WorkOrder;
const fieldOffset = @import("c_fields.zig").fieldOffset;

/// src/zig/sim/world_test.c: a size ("AICHAR") or a field's offset ("AICHAR.id") as the C compiler has it
const LayoutEntry = extern struct { name: [*:0]const u8, value: c_uint };
extern const sim_layout: LayoutEntry;
extern const sim_layout_count: c_uint;

test "the records' sizes and field offsets are the C compiler's" {
    const entries = @as([*]const LayoutEntry, @ptrCast(&sim_layout))[0..sim_layout_count];
    const records = .{
        .{ "AICHAR", c.AICHAR },   .{ "G17SYSMSG", c.G17SYSMSG },
        .{ "AIBTYPE", c.AIBTYPE }, .{ "AIGOOD", c.AIGOOD },
        .{ "AITIME", c.AITIME },
    } ++ .{ .{ "AIPRODSETTING", c.AIPRODSETTING }, .{ "AIPRODSLOT", c.AIPRODSLOT } } ++
        .{.{ "HEEVENTTAIL", c.HEEVENTTAIL }};
    var checked: usize = 0;
    for (entries) |e| {
        const name = std.mem.span(e.name);
        const dot = std.mem.indexOfScalar(u8, name, '.');
        inline for (records) |r| {
            if (std.mem.eql(u8, name[0 .. dot orelse name.len], r[0])) {
                const zig_value = if (dot) |d| fieldOffset(r[1], name[d + 1 ..]) else @sizeOf(r[1]);
                if (zig_value != e.value) {
                    std.debug.print("{s}: C {d}, Zig {?d}\n", .{ name, e.value, zig_value });
                    return error.LayoutMismatch;
                }
                checked += 1;
            }
        }
    }
    try std.testing.expectEqual(entries.len, checked);
}

test "the character kinds are the AICHAR_* defines" {
    const fields = @typeInfo(CharKind).@"enum".field_names;
    var named: usize = 0;
    inline for (fields) |f| {
        const k = @field(CharKind, f);
        if (comptime k.cName()) |name| {
            try std.testing.expectEqual(@as(c_int, @field(c, name)), @backingInt(k));
            named += 1;
        }
    }
    // every AICHAR_* name but AICHAR_FIRST_SPECIAL (a bound) and AICHAR_IS_HUMAN (a macro) is a kind
    const defines = comptime blk: {
        const decls = @typeInfo(c).@"struct".decl_names;
        @setEvalBranchQuota(decls.len * 8);
        var n = 0;
        for (decls) |d| {
            if (std.mem.startsWith(u8, d, "AICHAR_")) n += 1;
        }
        break :blk n;
    };
    try std.testing.expectEqual(defines, named + 2);
    try std.testing.expectEqual(fields.len, named + 2); // unknown_9, unknown_18
    try std.testing.expect(CharKind.player.isHuman() and CharKind.net_player.isHuman());
    try std.testing.expect(!CharKind.computer.isHuman());
}

test "aishared's party postponement is CMSYS_PARTY_POSTPONE" {
    try std.testing.expectEqual(@as(c_int, c.CMSYS_PARTY_POSTPONE), aishared.sys_party_postpone);
}

test "the work orders: AI_WORK_ORDERS flags, one bit each" {
    const fields = @typeInfo(WorkOrder).@"enum".field_names;
    try std.testing.expectEqual(WorkOrder.count, fields.len);
    var all: u32 = 0;
    inline for (fields) |f| {
        const flag = @field(WorkOrder, f).flag();
        try std.testing.expect(std.math.isPowerOfTwo(flag));
        try std.testing.expectEqual(0, all & flag);
        all |= flag;
    }
}

test "the building types are the gb_* defines" {
    const fields = @typeInfo(BuildingType).@"enum".field_names;
    inline for (fields) |f| {
        const t = @field(BuildingType, f);
        try std.testing.expectEqual(@as(c_int, @field(c, t.cName())), @backingInt(t));
    }
    // every gb_* define but gb_NULL is a type
    const defines = comptime blk: {
        const decls = @typeInfo(c).@"struct".decl_names;
        @setEvalBranchQuota(decls.len * 8);
        var n = 0;
        for (decls) |d| {
            if (std.mem.startsWith(u8, d, "gb_")) n += 1;
        }
        break :blk n;
    };
    try std.testing.expectEqual(defines, fields.len + 1);
    try std.testing.expectEqual(0, c.gb_NULL);
}
