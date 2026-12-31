//! The storage of the World's globals: the global's initial value, else a record's fields at their defaults, zero
//! where it has none. Defined in one object of the game only; every other reads them by their names (`get`). In the
//! game the guarded ones are C's (c_header.zig writeStorage), in the World's section.

const std = @import("std");
const c_header = @import("c_header.zig");
const Global = c_header.Global;

pub fn exportAll(comptime globals: []const Global) void {
    inline for (globals) |g| @export(&Storage(g).value, .{ .name = g.c_name });
}

/// exportAll but the guarded globals (Global.guarded), whose storage the game's C defines (world.h WORLD_STORAGE)
pub fn exportUnguarded(comptime globals: []const Global) void {
    inline for (globals) |g| if (comptime !g.guarded()) @export(&Storage(g).value, .{ .name = g.c_name });
}

/// Sets the guarded globals whose start is not zero to it, before anything reads them (main.c WinMain).
pub fn setStarts(comptime globals: []const Global) void {
    inline for (globals) |g| if (comptime g.guarded() and (g.initial != null or !c_header.zeroStart(g.T))) {
        const value = get(g);
        if (g.initial) |v| {
            value.* = @as(*const g.T, @ptrCast(@alignCast(v))).*;
        } else if (@typeInfo(g.T) == .array) {
            const E = @typeInfo(g.T).array.child;
            for (value) |*e| e.* = std.mem.zeroInit(E, .{});
        } else value.* = std.mem.zeroInit(g.T, .{});
    };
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
