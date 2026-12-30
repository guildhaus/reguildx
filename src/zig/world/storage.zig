//! The storage of the World's globals, zeroed as C's would be. Defined in one object of the game only; every other
//! reads them by their names (`get`).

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
        var value: g.T = std.mem.zeroes(g.T);
    };
}
