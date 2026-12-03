//! Writes a zip archive as the game reads them (zio.zig's Zip): one disk, no zip64, entries stored.

const std = @import("std");
const Writer = std.Io.Writer;
const Crc32 = std.hash.Crc32;

pub const Entry = struct {
    /// as stored, with forward slashes (e.g. "Menu/OPTIONS_GAME.form")
    name: []const u8,
    data: []const u8,
};

/// Every entry's date: 2107-12-31 23:59:58, the latest a DOS date can hold. The game's vfs keeps, of two entries
/// with one name, the newer one, and the higher-ranking archive (.bin5 over .bin0) only when the dates do not
/// decide; with this date no original is newer, whichever archive the vfs scans first. Fixed, so the same
/// entries give the same bytes.
pub const dos_date: u32 = @as(u32, dosDate(2107, 12, 31)) << 16 | dosTime(23, 59, 58);

fn dosDate(year: u16, month: u16, day: u16) u16 {
    return (year - 1980) << 9 | month << 5 | day;
}

fn dosTime(hour: u16, minute: u16, second: u16) u16 {
    return hour << 11 | minute << 5 | second / 2;
}

pub const Error = Writer.Error || error{TooBig};

/// The archive of `entries`, in their order. error.TooBig past what a zip without zip64 holds (65535 entries,
/// 4 GiB).
pub fn write(w: *Writer, entries: []const Entry) Error!void {
    if (entries.len > 0xffff) return error.TooBig;
    var pos: u64 = 0;
    for (entries) |e| {
        if (e.name.len > 0xffff) return error.TooBig;
        try header(w, local_sig, e, null);
        try w.writeAll(e.data);
        pos += 30 + e.name.len + e.data.len;
    }
    const cd_start = try offset(pos);
    var local: u64 = 0;
    for (entries) |e| {
        try header(w, central_sig, e, try offset(local));
        local += 30 + e.name.len + e.data.len;
        pos += 46 + e.name.len;
    }
    const cd_size = try offset(pos - cd_start);
    try w.writeAll("PK\x05\x06");
    try w.writeInt(u16, 0, .little); // this disk
    try w.writeInt(u16, 0, .little); // the central directory's disk
    try w.writeInt(u16, @intCast(entries.len), .little); // on this disk
    try w.writeInt(u16, @intCast(entries.len), .little);
    try w.writeInt(u32, cd_size, .little);
    try w.writeInt(u32, cd_start, .little);
    try w.writeInt(u16, 0, .little); // comment
}

const local_sig = "PK\x03\x04";
const central_sig = "PK\x01\x02";

fn offset(pos: u64) error{TooBig}!u32 {
    return std.math.cast(u32, pos) orelse error.TooBig;
}

/// A local header, or with `local` (its offset) a central record.
fn header(w: *Writer, sig: *const [4]u8, e: Entry, local: ?u32) Error!void {
    const size = try offset(e.data.len);
    try w.writeAll(sig);
    if (local != null) try w.writeInt(u16, 20, .little); // made by: MS-DOS, zip 2.0
    try w.writeInt(u16, 10, .little); // needed: 1.0, stored
    try w.writeInt(u16, 0, .little); // flags
    try w.writeInt(u16, 0, .little); // stored
    try w.writeInt(u32, dos_date, .little); // time, then date
    try w.writeInt(u32, Crc32.hash(e.data), .little);
    try w.writeInt(u32, size, .little); // compressed
    try w.writeInt(u32, size, .little);
    try w.writeInt(u16, @intCast(e.name.len), .little);
    try w.writeInt(u16, 0, .little); // extra
    if (local) |at| {
        try w.writeInt(u16, 0, .little); // comment
        try w.writeInt(u16, 0, .little); // disk
        try w.writeInt(u16, 0, .little); // internal attributes
        try w.writeInt(u32, 0, .little); // external attributes
        try w.writeInt(u32, at, .little);
    }
    try w.writeAll(e.name);
}

// ---- tests --------------------------------------------------------------------------------------------------

const testing = std.testing;
const zio = @import("zio.zig");

/// Bytes in memory as a zio.File (read only).
const MemFile = struct {
    bytes: []const u8,

    fn file(m: *MemFile) zio.File {
        return .{ .ptr = m, .vtable = &.{ .readAt = readAt, .write = write_, .size = size } };
    }

    fn readAt(ptr: *anyopaque, at: u32, buf: []u8) error{ReadFailed}!usize {
        const m: *MemFile = @ptrCast(@alignCast(ptr));
        if (at >= m.bytes.len) return 0;
        const n = @min(buf.len, m.bytes.len - at);
        @memcpy(buf[0..n], m.bytes[at..][0..n]);
        return n;
    }

    fn write_(_: *anyopaque, _: []const u8) error{WriteFailed}!void {
        return error.WriteFailed;
    }

    fn size(ptr: *anyopaque) error{ReadFailed}!u32 {
        const m: *MemFile = @ptrCast(@alignCast(ptr));
        return @intCast(m.bytes.len);
    }
};

fn writeAlloc(entries: []const Entry) ![]u8 {
    var out: Writer.Allocating = .init(testing.allocator);
    defer out.deinit();
    try write(&out.writer, entries);
    return out.toOwnedSlice();
}

test "the archive reads back through zio with the same names, bytes and order, each at the fixed date" {
    const entries = [_]Entry{
        .{ .name = "Menu/OPTIONS_GAME.form", .data = "FRM2 and the rest" },
        .{ .name = "empty", .data = "" },
        .{ .name = "Menu/b.form", .data = &@as([300]u8, @splat(0xa5)) },
    };
    const bytes = try writeAlloc(&entries);
    defer testing.allocator.free(bytes);
    var m: MemFile = .{ .bytes = bytes };
    const zip = try zio.Zip.open(testing.allocator, m.file());
    defer zip.close();
    for (entries, 0..) |e, i| {
        if (i > 0) try zip.next();
        var name_buf: [64]u8 = undefined;
        try testing.expectEqualStrings(e.name, try zip.name(&name_buf));
        try testing.expectEqual(zio.Zip.Info{ .size = @intCast(e.data.len), .dos_date = dos_date }, zip.current().?);
        try zip.openEntry();
        var data: [400]u8 = undefined;
        var n: usize = 0;
        while (true) {
            const got = try zip.read(data[n..]);
            if (got == 0) break;
            n += got;
        }
        try testing.expectEqualSlices(u8, e.data, data[0..n]);
        try zip.closeEntry(); // checks the CRC
    }
    try testing.expectError(error.EndOfList, zip.next());
}

test "the date is the fixed 2107-12-31 23:59:58" {
    try testing.expectEqual(@as(u32, 0xff9f_bf7d), dos_date);
}

test "an empty archive is just the end record" {
    const bytes = try writeAlloc(&.{});
    defer testing.allocator.free(bytes);
    try testing.expectEqualSlices(u8, "PK\x05\x06" ++ @as([18]u8, @splat(0)), bytes);
}
