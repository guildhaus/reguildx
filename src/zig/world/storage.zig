//! The storage of the World's globals: the global's initial value, else a record's fields at their defaults, zero
//! where it has none. Defined in one object of the game only; every other reads them by their names (`get`).

const std = @import("std");
const Global = @import("c_header.zig").Global;

pub fn exportAll(comptime globals: []const Global) void {
    inline for (globals) |g| @export(&Storage(g).value, .{ .name = g.c_name });
}

pub fn get(comptime g: Global) *g.T {
    return @extern(*g.T, .{ .name = g.c_name });
}

fn Storage(comptime g: Global) type {
    return struct {
        var value: g.T = if (g.initial) |v|
            @as(*const g.T, @ptrCast(@alignCast(v))).*
        else if (@typeInfo(g.T) == .@"struct")
            std.mem.zeroInit(g.T, .{})
        else
            std.mem.zeroes(g.T);
    };
}
