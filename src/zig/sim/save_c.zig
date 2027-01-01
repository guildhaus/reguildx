//! The save's walk of the World for ls.c (include/ls.h world_SaveTables, world_LoadTables): the World's globals
//! named, each one block (src/zig/world/save.zig).

const std = @import("std");
const the_world = @import("world");
const save = the_world.save;
const trace = @import("boundary.zig").trace;

const VFSFILE = opaque {};
extern fn vfs_fwrite(buf: *const anyopaque, size: c_int, n: c_int, f: *VFSFILE) callconv(.c) c_uint;
extern fn vfs_fread(buf: *anyopaque, size: c_int, n: c_int, f: *VFSFILE) callconv(.c) c_uint;

/// a save's file, written and read by bytes: vfs counts a memory file's bytes, a disk file's items
const File = struct {
    f: *VFSFILE,

    pub fn write(w: File, bytes: []const u8) bool {
        return bytes.len == 0 or vfs_fwrite(bytes.ptr, 1, @intCast(bytes.len), w.f) == bytes.len;
    }

    pub fn read(r: File, bytes: []u8) bool {
        return bytes.len == 0 or vfs_fread(bytes.ptr, 1, @intCast(bytes.len), r.f) == bytes.len;
    }
};

/// Writes the globals names names (separated by spaces) to f, each a block, in that order: 1, 0 when a write failed
/// or a name is no global of the World.
export fn world_SaveTables(f: *VFSFILE, names: [*:0]const u8) callconv(.c) c_int {
    var it = std.mem.tokenizeScalar(u8, std.mem.span(names), ' ');
    next: while (it.next()) |name| {
        inline for (the_world.globals) |g| if (comptime g.guarded()) {
            if (std.mem.eql(u8, g.c_name, name)) {
                if (!save.writeGlobal(File{ .f = f }, g)) return 0;
                continue :next;
            }
        };
        trace("save: %.*s is no table of the World", @as(c_int, @intCast(name.len)), name.ptr);
        return 0;
    }
    return 1;
}

/// Writes the global named name to f as one block, each record's copy changed by fix first (save.zig Fix): 1, 0
/// when a write failed or name is no global of the World.
export fn world_SaveTableFixed(f: *VFSFILE, name: [*:0]const u8, fix: save.Fix) callconv(.c) c_int {
    const n = std.mem.span(name);
    inline for (the_world.globals) |g| if (comptime g.guarded()) {
        if (std.mem.eql(u8, g.c_name, n)) return @intFromBool(save.writeGlobalFixed(File{ .f = f }, g, fix));
    };
    trace("save: %s is no table of the World", name);
    return 0;
}

/// Reads the blocks of the globals names names (separated by spaces) from f in that order: 1, 0 when one is not
/// there or not laid out as this build's global (traced).
export fn world_LoadTables(f: *VFSFILE, names: [*:0]const u8) callconv(.c) c_int {
    var it = std.mem.tokenizeScalar(u8, std.mem.span(names), ' ');
    next: while (it.next()) |name| {
        var head: save.BlockHead = .{};
        if (!save.readHead(File{ .f = f }, &head)) {
            trace("load: %.*s: the save ends", @as(c_int, @intCast(name.len)), name.ptr);
            return 0;
        }
        inline for (the_world.globals) |g| if (comptime g.guarded()) {
            if (std.mem.eql(u8, g.c_name, name)) {
                if (!save.fits(g, &head)) {
                    const count: c_uint = save.recordCount(g.T);
                    const size: c_uint = @sizeOf(save.Record(g.T));
                    const len: c_int = head.name_len;
                    trace(
                        "load: %s is %u x %u bytes, the save's %.*s %u x %u",
                        g.c_name.ptr,
                        count,
                        size,
                        len,
                        &head.name,
                        head.count,
                        head.size,
                    );
                    return 0;
                }
                if (!save.readRecords(File{ .f = f }, g)) {
                    trace("load: %s: the save ends", g.c_name.ptr);
                    return 0;
                }
                continue :next;
            }
        };
        trace("load: %.*s is no table of the World", @as(c_int, @intCast(name.len)), name.ptr);
        return 0;
    }
    return 1;
}
