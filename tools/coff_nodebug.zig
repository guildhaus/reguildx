//! Copies a COFF archive (a .lib) with its objects' CodeView sections (.debug$S, .debug$T) marked to be removed by
//! the linker: `coff_nodebug <in.lib> <out.lib>`. The build runs it on the DirectX 8.1 SDK's d3dx8.lib, whose VC6
//! CodeView (format 2) lld cannot read and warns about for each object, which fails zig's link step. Only the
//! section headers' flags change: every offset, size and the archive's symbol index stay as they are.

const std = @import("std");

/// IMAGE_SCN_LNK_REMOVE: the section does not become part of the image
const lnk_remove = 0x800;
const machine_i386 = 0x14c;

pub fn main(init: std.process.Init) !void {
    const io = init.io;
    const arena = init.arena.allocator();
    const args = try init.minimal.args.toSlice(arena);
    if (args.len != 3) fatal("usage: coff_nodebug <in.lib> <out.lib>", .{});
    const cwd = std.Io.Dir.cwd();
    const data = cwd.readFileAlloc(io, args[1], arena, .unlimited) catch |err| fatal("cannot read {s}: {t}", .{ args[1], err });
    _ = patch(data) catch |err| fatal("{s}: {t}", .{ args[1], err });
    try cwd.writeFile(io, .{ .sub_path = args[2], .data = data });
}

/// marks the debug sections of every machine_i386 object in the archive in place; returns how many
fn patch(lib: []u8) !usize {
    if (!std.mem.startsWith(u8, lib, "!<arch>\n")) return error.NotAnArchive;
    var marked: usize = 0;
    var at: usize = 8;
    while (at + 60 <= lib.len) {
        const header = lib[at..][0..60];
        const size = std.fmt.parseInt(usize, std.mem.trim(u8, header[48..58], " "), 10) catch return error.BadMemberHeader;
        const start = at + 60;
        if (start + size > lib.len) return error.Truncated;
        marked += markObject(lib[start..][0..size]);
        at = start + size + (size & 1); // members are padded to an even offset
    }
    return marked;
}

fn markObject(obj: []u8) usize {
    if (obj.len < 20 or std.mem.readInt(u16, obj[0..2], .little) != machine_i386) return 0; // linker members, short imports
    const nsections = std.mem.readInt(u16, obj[2..4], .little);
    const optional = std.mem.readInt(u16, obj[16..18], .little);
    var marked: usize = 0;
    for (0..nsections) |i| {
        const at = 20 + @as(usize, optional) + 40 * i;
        if (at + 40 > obj.len) break;
        const name = obj[at..][0..8];
        if (std.mem.eql(u8, name, ".debug$S") or std.mem.eql(u8, name, ".debug$T")) {
            const flags = obj[at + 36 ..][0..4];
            std.mem.writeInt(u32, flags, std.mem.readInt(u32, flags, .little) | lnk_remove, .little);
            marked += 1;
        }
    }
    return marked;
}

fn fatal(comptime fmt: []const u8, args: anytype) noreturn {
    std.log.err(fmt, args);
    std.process.exit(1);
}

test "marks the debug sections of an machine_i386 object in an archive" {
    var lib: [8 + 60 + 20 + 2 * 40]u8 = @splat(0);
    @memcpy(lib[0..8], "!<arch>\n");
    @memset(lib[8..68], ' ');
    @memcpy(lib[8 + 48 ..][0..3], "100");
    const obj = lib[68..];
    std.mem.writeInt(u16, obj[0..2], machine_i386, .little);
    std.mem.writeInt(u16, obj[2..4], 2, .little);
    @memcpy(obj[20..28], ".text\x00\x00\x00");
    @memcpy(obj[60..68], ".debug$S");
    try std.testing.expectEqual(@as(usize, 1), try patch(&lib));
    try std.testing.expectEqual(@as(u32, lnk_remove), std.mem.readInt(u32, obj[60 + 36 ..][0..4], .little));
    try std.testing.expectEqual(@as(u32, 0), std.mem.readInt(u32, obj[20 + 36 ..][0..4], .little));
}
