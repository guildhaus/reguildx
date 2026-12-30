//! A reference from one World record to another: the target's slot in its table and the slot's generation, so that a
//! reference outlives neither a freed record nor its slot's next one. The World holds no pointers: every machine's
//! slots and addresses may differ, a reference's meaning may not.
//!
//! The 32 bits: the slot index in the low half, the generation plus one in the high half. The record's `generation`
//! field counts its slot's reuses (0 .. max_generation); a fresh, zeroed table is generation 0 throughout, which a
//! reference stores as 1, so that 0 stays `none`.

const std = @import("std");

pub const max_generation: u16 = 0xfffd;

/// The reference type of the records of type T: T is the element of a World table and has a field
/// `generation: u16`.
pub fn Ref(comptime T: type) type {
    return enum(u32) {
        /// no record
        none = 0,
        /// a record that was freed: kept where a reference must still say that it once named one
        freed = 0xffff_ffff,
        _,

        const Self = @This();
        pub const Target = T;

        pub fn make(index: u16, gen: u16) Self {
            std.debug.assert(gen <= max_generation);
            return @fromBackingInt(@as(u32, gen + 1) << 16 | index);
        }

        pub fn slot(r: Self) u16 {
            return @truncate(@backingInt(r));
        }

        /// the target slot's generation the reference was made at; only for a reference that is neither none nor
        /// freed
        pub fn generation(r: Self) u16 {
            return @as(u16, @truncate(@backingInt(r) >> 16)) - 1;
        }

        /// the record in table, null for none, freed, a slot outside the table or one reused since
        pub fn get(r: Self, table: []T) ?*T {
            if (r == .none or r == .freed or r.slot() >= table.len) return null;
            const p = &table[r.slot()];
            return if (p.generation == r.generation()) p else null;
        }

        /// the reference to p, a record of table
        pub fn of(table: []const T, p: *const T) Self {
            const k = (@intFromPtr(p) - @intFromPtr(table.ptr)) / @sizeOf(T);
            std.debug.assert(k < table.len);
            return make(@intCast(k), p.generation);
        }
    };
}

/// The generation a slot takes when its record is freed: every reference to the old record stops resolving.
pub fn nextGeneration(g: u16) u16 {
    return if (g >= max_generation) 0 else g + 1;
}

/// Whether T is a Ref type.
pub fn isRef(comptime T: type) bool {
    return @typeInfo(T) == .@"enum" and @hasDecl(T, "Target") and T == Ref(T.Target);
}

const Rec = extern struct { id: i32 = 0, generation: u16 = 0 };

test "Ref: none and freed resolve to nothing; a zeroed table's records resolve" {
    var t: [3]Rec = @splat(.{});
    try std.testing.expectEqual(null, Ref(Rec).none.get(&t));
    try std.testing.expectEqual(null, Ref(Rec).freed.get(&t));
    const r = Ref(Rec).of(&t, &t[2]);
    try std.testing.expect(r != .none);
    try std.testing.expectEqual(&t[2], r.get(&t).?);
    try std.testing.expectEqual(@as(u16, 2), r.slot());
    try std.testing.expectEqual(@as(u16, 0), r.generation());
}

test "Ref: a slot reused since does not resolve; one outside the table neither" {
    var t: [3]Rec = @splat(.{});
    const r = Ref(Rec).of(&t, &t[1]);
    t[1].generation = nextGeneration(t[1].generation);
    try std.testing.expectEqual(null, r.get(&t));
    try std.testing.expectEqual(null, Ref(Rec).make(7, 0).get(&t));
    try std.testing.expectEqual(&t[1], Ref(Rec).of(&t, &t[1]).get(&t).?);
}

test "nextGeneration: wraps before the value freed would take" {
    try std.testing.expectEqual(@as(u16, 0), nextGeneration(max_generation));
    try std.testing.expect(Ref(Rec).make(0xffff, max_generation) != .freed);
    try std.testing.expect(isRef(Ref(Rec)));
    try std.testing.expect(!isRef(u32));
}
