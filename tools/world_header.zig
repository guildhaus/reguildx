//! Writes the C header of a World (src/zig/world/c_header.zig): `world_header <dir> <name>`, the World the build
//! imports as the module `world`.

const std = @import("std");
const world = @import("world");

pub fn main(init: std.process.Init) !void {
    const arena = init.arena.allocator();
    const args = try init.minimal.args.toSlice(arena);
    if (args.len != 3) {
        std.log.err("usage: world_header <dir> <name>", .{});
        std.process.exit(1);
    }
    var out: std.Io.Writer.Allocating = .init(arena);
    try world.writeHeader(&out.writer);
    const path = try std.fs.path.join(arena, &.{ args[1], args[2] });
    try std.Io.Dir.cwd().writeFile(init.io, .{ .sub_path = path, .data = out.written() });
}
