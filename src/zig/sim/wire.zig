//! The pieces of the commands' wire format that more than one command uses: the message's words, the errors of a
//! message that cannot be decoded, a setting that may stay as it is, a building name.

const std = @import("std");
const world = @import("world.zig");
const BuildingName = world.BuildingName;

/// A message as it is sent.
pub const Words = [world.message_args]i32;

pub const DecodeError = error{
    /// fewer words than the command has
    Truncated,
    UnknownCommand,
    /// a setting below 0 other than keep
    BadValue,
    /// a name too long, without its terminating 0, with a byte not allowed, or not 0 after its end
    BadName,
};

/// A setting that stays as it is.
pub const keep: i32 = -1;

/// keep is null, another value below 0 refused, the rest taken into the range
pub fn decodeSetting(comptime T: type, v: i32) DecodeError!?T {
    if (v == keep) return null;
    if (v < 0) return error.BadValue;
    return T.clamp(v);
}

// a name: its bytes 4 to a word, the first in the low byte, then 0 up to the words' end; room for the terminating 0
pub const name_words = (BuildingName.max_len + 1 + 3) / 4;

pub fn encodeName(n: BuildingName, out: *[name_words]i32) void {
    var bytes: [name_words * 4]u8 = @splat(0);
    @memcpy(bytes[0..n.len], n.slice());
    for (out, 0..) |*x, i| x.* = std.mem.readInt(i32, bytes[i * 4 ..][0..4], .little);
}

pub fn decodeName(words: *const [name_words]i32) DecodeError!BuildingName {
    var bytes: [name_words * 4]u8 = undefined;
    for (words, 0..) |x, i| std.mem.writeInt(i32, bytes[i * 4 ..][0..4], x, .little);
    const len = std.mem.indexOfScalar(u8, &bytes, 0) orelse return error.BadName;
    for (bytes[len..]) |b| if (b != 0) return error.BadName;
    return BuildingName.fromBytes(bytes[0..len]) orelse error.BadName;
}
