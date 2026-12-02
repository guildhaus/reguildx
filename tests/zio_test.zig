//! zio (include/zio.h), the compression the game uses, tested for what the game relies on:
//!
//! - every disk file the game reads goes through zio_GzOpen (vfs_Tfopen's default), so a file that is not
//!   gzip must read exactly as it is, with seek and tell (bmp, txt, d2, d3_io)
//! - saves are written and read as gzip, in many small pieces, with tell
//! - the install's saves (written by the original) read, and read the same once saved again
//! - every asset is in a zip archive (Resources/*.bin): listed, found again by its saved position, read whole
//!   with its CRC checked, and re-opened to seek backward
//! - a save received over the network is inflated from memory
//!
//! The install's files are at -Dgame-dir; without them those tests are skipped.

const std = @import("std");
const options = @import("options");

comptime {
    _ = @import("game"); // the Zig half's exports the implementation links to (crc32, adler32)
}

/// zutil.c's empty string lives in ch.c, which is not part of the test
export var ch_EmptyName: [1:0]u8 = .{0};

const ZIOGZ = opaque {};
const ZIOZIP = opaque {};
const ZIOMEM = opaque {};

extern fn zio_GzOpen(path: [*:0]const u8, mode: [*:0]const u8) ?*ZIOGZ;
extern fn zio_GzRead(gz: *ZIOGZ, buf: [*]u8, len: c_uint) c_int;
extern fn zio_GzWrite(gz: *ZIOGZ, buf: [*]const u8, len: c_uint) c_int;
extern fn zio_GzSeek(gz: *ZIOGZ, offset: c_long, origin: c_int) c_long;
extern fn zio_GzTell(gz: *ZIOGZ) c_long;
extern fn zio_GzClose(gz: *ZIOGZ) c_int;
extern fn zio_ZipOpen(path: [*:0]const u8) ?*ZIOZIP;
extern fn zio_ZipEntry(zip: *ZIOZIP, name: [*]u8, namesize: c_uint, size: *c_ulong, date: *c_ulong) c_int;
extern fn zio_ZipNext(zip: *ZIOZIP) c_int;
extern fn zio_ZipGetPos(zip: *ZIOZIP, pos: *c_ulong, num: *c_ulong) c_int;
extern fn zio_ZipSetPos(zip: *ZIOZIP, pos: c_ulong, num: c_ulong) c_int;
extern fn zio_ZipOpenEntry(zip: *ZIOZIP) c_int;
extern fn zio_ZipRead(zip: *ZIOZIP, buf: [*]u8, len: c_uint) c_int;
extern fn zio_ZipTell(zip: *ZIOZIP) c_long;
extern fn zio_ZipCloseEntry(zip: *ZIOZIP) c_int;
extern fn zio_ZipClose(zip: *ZIOZIP) void;
extern fn zio_MemOpen(buf: [*]const u8, size: c_uint) ?*ZIOMEM;
extern fn zio_MemRead(mem: *ZIOMEM, buf: [*]u8, len: c_uint) c_uint;
extern fn zio_MemClose(mem: *ZIOMEM) void;

const SEEK_SET = 0;
const SEEK_CUR = 1;

const gpa = std.testing.allocator;
const expect = std.testing.expect;
const expectEqual = std.testing.expectEqual;
const expectEqualSlices = std.testing.expectEqualSlices;

// ---- helpers -------------------------------------------------------------------------------------------------

/// Files in a fresh directory under .zig-cache/tmp.
const Tmp = struct {
    dir: std.testing.TmpDir,
    n: usize = 0,
    buf: [256]u8 = undefined,

    fn init() Tmp {
        return .{ .dir = std.testing.tmpDir(.{}) };
    }
    fn deinit(t: *Tmp) void {
        t.dir.cleanup();
    }
    fn path(t: *Tmp) [:0]const u8 {
        t.n += 1;
        return std.mem.printSentinel(&t.buf, ".zig-cache/tmp/{s}/f{}", .{ &t.dir.sub_path, t.n }, 0) catch unreachable;
    }
};

fn writeFile(path: [:0]const u8, data: []const u8) !void {
    const f = std.c.fopen(path, "wb") orelse return error.CannotWrite;
    defer _ = std.c.fclose(f);
    if (data.len != 0 and std.c.fwrite(data.ptr, 1, data.len, f) != data.len) return error.CannotWrite;
}

/// A file's bytes through the C runtime (mode "rb" or "rt").
fn readFile(path: [:0]const u8, mode: [:0]const u8) ![]u8 {
    const f = std.c.fopen(path, mode) orelse return error.CannotRead;
    defer _ = std.c.fclose(f);
    var out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(gpa);
    var buf: [65536]u8 = undefined;
    while (true) {
        const n = std.c.fread(&buf, 1, buf.len, f);
        if (n == 0) break;
        try out.appendSlice(gpa, buf[0..n]);
    }
    return out.toOwnedSlice(gpa);
}

/// An install file's path, or null without one.
fn gamePath(buf: []u8, rel: []const u8) ?[:0]const u8 {
    const p = std.mem.printSentinel(buf, "{s}/{s}", .{ options.game_dir, rel }, 0) catch return null;
    const f = std.c.fopen(p, "rb") orelse return null;
    _ = std.c.fclose(f);
    return p;
}

/// Everything a gzip file holds, read in pieces of `chunk`; an error if a read fails.
fn gzReadAll(path: [:0]const u8, mode: [:0]const u8, chunk: usize) ![]u8 {
    const gz = zio_GzOpen(path, mode) orelse return error.CannotOpen;
    var out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(gpa);
    const buf = try gpa.alloc(u8, chunk);
    defer gpa.free(buf);
    while (true) {
        const n = zio_GzRead(gz, buf.ptr, @intCast(chunk));
        if (n < 0) return error.ReadFailed;
        if (n == 0) break;
        try out.appendSlice(gpa, buf[0..@intCast(n)]);
        const tell = zio_GzTell(gz);
        if (tell == -1 and zio_GzRead(gz, buf.ptr, @intCast(chunk)) < 0) return error.ReadFailed; // an error
        // found by the last read: tell fails from then on, and so does the next read
        if (tell != out.items.len) return error.WrongTell;
    }
    try expectEqual(0, zio_GzRead(gz, buf.ptr, @intCast(chunk))); // and stays at the end
    if (zio_GzClose(gz) != 0) return error.CloseFailed;
    return out.toOwnedSlice(gpa);
}

/// The uneven piece sizes a save is written in (ls.c: 4-byte ids, single bytes, records, blocks).
const write_pieces = [_]usize{ 4, 1, 14, 2, 0x80, 4, 1000, 7, 0x4000, 3 };

/// Writes data as gzip, in those pieces; tell follows.
fn gzWriteAll(path: [:0]const u8, data: []const u8) !void {
    const gz = zio_GzOpen(path, "wb") orelse return error.CannotOpen;
    var rest = data;
    var i: usize = 0;
    while (rest.len > 0) : (i += 1) {
        const n = @min(rest.len, write_pieces[i % write_pieces.len]);
        try expectEqual(@as(c_int, @intCast(n)), zio_GzWrite(gz, rest.ptr, @intCast(n)));
        rest = rest[n..];
        try expectEqual(@as(c_long, @intCast(data.len - rest.len)), zio_GzTell(gz));
    }
    try expectEqual(0, zio_GzClose(gz));
}

/// Save-like data: records of ids, counters, small values and names.
fn saveLike(len: usize) ![]u8 {
    const data = try gpa.alloc(u8, len);
    var prng: std.Random.DefaultPrng = .init(0x5a7e);
    const rnd = prng.random();
    for (data, 0..) |*b, i| b.* = switch (i % 96) {
        0...3 => @truncate(i / 96),
        4...19 => 0,
        20...27 => rnd.int(u8) & 7,
        28...35 => rnd.int(u8),
        else => "Schmied Bauer Haendler Pfarrer Ratsherr "[i % 40],
    };
    return data;
}

/// The gzip trailer: the CRC-32 and length of what the file holds.
fn expectTrailer(gz_file: []const u8, content: []const u8) !void {
    const t = gz_file[gz_file.len - 8 ..];
    try expectEqual(std.hash.Crc32.hash(content), std.mem.readInt(u32, t[0..4], .little));
    try expectEqual(@as(u32, @truncate(content.len)), std.mem.readInt(u32, t[4..8], .little));
}

// ---- gzip files ----------------------------------------------------------------------------------------------

test "gz: a file that is not gzip reads as it is, with seek and tell" {
    var tmp: Tmp = .init();
    defer tmp.deinit();
    const p = tmp.path();
    // a bmp-like header, text lines with CR LF, a 0x1a, binary after it (the game opens every file binary)
    var data: std.ArrayList(u8) = .empty;
    defer data.deinit(gpa);
    try data.appendSlice(gpa, "BM\x36\x00\x01\x00\x00\x00\x00\x00\x36\x00\x00\x00");
    for (0..3000) |i| try data.print(gpa, "Zeile {}: Rathaus\r\n", .{i});
    try data.appendSlice(gpa, "\x1a");
    for (0..5000) |i| try data.append(gpa, @truncate(i *% 7));
    try writeFile(p, data.items);

    // read whole, in several piece sizes
    for ([_]usize{ 1, 14, 4096, 16384, 100_000 }) |chunk| {
        const got = try gzReadAll(p, "rb", chunk);
        defer gpa.free(got);
        try expectEqualSlices(u8, data.items, got);
    }
    // seek and tell, as bmp.c / txt.c / d3_io use them
    const gz = zio_GzOpen(p, "rb") orelse return error.CannotOpen;
    defer _ = zio_GzClose(gz);
    var buf: [64]u8 = undefined;
    try expectEqual(14, zio_GzRead(gz, &buf, 14));
    try expectEqual(14, zio_GzSeek(gz, 14, SEEK_SET));
    try expectEqual(54, zio_GzSeek(gz, 40, SEEK_CUR));
    try expectEqual(54, zio_GzTell(gz));
    try expectEqual(10, zio_GzRead(gz, &buf, 10));
    try expectEqualSlices(u8, data.items[54..64], buf[0..10]);
    try expectEqual(0, zio_GzSeek(gz, 0, SEEK_SET)); // back to the start
    try expectEqual(64, zio_GzRead(gz, &buf, 64));
    try expectEqualSlices(u8, data.items[0..64], &buf);
    try expectEqual(64, zio_GzTell(gz));
}

test "gz: a save written in pieces and read back, with seek and tell" {
    var tmp: Tmp = .init();
    defer tmp.deinit();
    const p = tmp.path();
    const data = try saveLike(300_000);
    defer gpa.free(data);
    try gzWriteAll(p, data);

    const file = try readFile(p, "rb");
    defer gpa.free(file);
    try expectEqualSlices(u8, "\x1f\x8b\x08", file[0..3]); // gzip, deflate
    try expect(file.len < data.len / 2); // compressed
    try expectTrailer(file, data);

    for ([_]usize{ 4, 0x80, 16384 }) |chunk| {
        const got = try gzReadAll(p, "rb", chunk);
        defer gpa.free(got);
        try expectEqualSlices(u8, data, got);
    }

    const gz = zio_GzOpen(p, "rb") orelse return error.CannotOpen;
    defer _ = zio_GzClose(gz);
    var buf: [100]u8 = undefined;
    try expectEqual(150_000, zio_GzSeek(gz, 150_000, SEEK_SET));
    try expectEqual(100, zio_GzRead(gz, &buf, 100));
    try expectEqualSlices(u8, data[150_000..][0..100], &buf);
    try expectEqual(200_100, zio_GzSeek(gz, 50_000, SEEK_CUR));
    try expectEqual(100, zio_GzRead(gz, &buf, 100));
    try expectEqualSlices(u8, data[200_100..][0..100], &buf);
    try expectEqual(10, zio_GzSeek(gz, 10, SEEK_SET)); // backward
    try expectEqual(100, zio_GzRead(gz, &buf, 100));
    try expectEqualSlices(u8, data[10..110], &buf);
    try expectEqual(110, zio_GzTell(gz));
    try expectEqual(299_990, zio_GzSeek(gz, 299_990, SEEK_SET));
    try expectEqual(10, zio_GzRead(gz, &buf, 100)); // the last 10
    try expectEqual(0, zio_GzRead(gz, &buf, 100));
}

test "gz: an empty save" {
    var tmp: Tmp = .init();
    defer tmp.deinit();
    const p = tmp.path();
    try gzWriteAll(p, "");
    const got = try gzReadAll(p, "rb", 100);
    defer gpa.free(got);
    try expectEqual(0, got.len);
}

test "gz: a damaged save fails to read, it does not crash or hang" {
    var tmp: Tmp = .init();
    defer tmp.deinit();
    const p = tmp.path();
    const data = try saveLike(100_000);
    defer gpa.free(data);
    try gzWriteAll(p, data);
    const file = try readFile(p, "rb");
    defer gpa.free(file);

    // cut short, in the header, the data or the CRC: never all of it (a cut in the length after the CRC
    // reads whole: the data is all there and checked)
    for ([_]usize{ 5, 12, file.len / 2, file.len - 9, file.len - 6 }) |cut| {
        try writeFile(p, file[0..cut]);
        if (gzReadAll(p, "rb", 0x80)) |got| {
            defer gpa.free(got);
            try expect(got.len < data.len);
        } else |_| {}
    }
    // a wrong CRC: the read fails
    const bad = try gpa.dupe(u8, file);
    defer gpa.free(bad);
    bad[bad.len - 6] ^= 0x40;
    try writeFile(p, bad);
    try std.testing.expectError(error.ReadFailed, gzReadAll(p, "rb", 0x80));
}

test "gz: a missing file does not open" {
    try expect(zio_GzOpen("no/such/dir/save.sav", "rb") == null);
}

test "gz: the install's saves read, and read the same once saved again" {
    const saves = [_][]const u8{
        "Resources/gamedata/saves/AUTOSAVE.SAV",
        "Resources/gamedata/saves/autosave.bak",
        "Resources/gamedata/saves/GILDE_SAVEGAME_2.SAV",
        "Resources/gamedata/saves/GILDE_SAVEGAME_3.SAV",
        "Resources/gamedata/network/GILDE_SAVEGAME_-65536.SAV",
    };
    var tmp: Tmp = .init();
    defer tmp.deinit();
    var found: usize = 0;
    for (saves) |rel| {
        var pb: [512]u8 = undefined;
        const p = gamePath(&pb, rel) orelse continue;
        found += 1;
        const file = try readFile(p, "rb");
        defer gpa.free(file);
        const content = try gzReadAll(p, "rb", 0x1000);
        defer gpa.free(content);
        try expectTrailer(file, content);

        const q = tmp.path();
        try gzWriteAll(q, content);
        const again = try gzReadAll(q, "rb", 0x1000);
        defer gpa.free(again);
        try expectEqualSlices(u8, content, again);
    }
    if (found == 0) return error.SkipZigTest;
}

// ---- in-memory inflate ---------------------------------------------------------------------------------------

test "mem: a save received over the network inflates from memory" {
    var tmp: Tmp = .init();
    defer tmp.deinit();
    const p = tmp.path();
    const data = try saveLike(250_000);
    defer gpa.free(data);
    try gzWriteAll(p, data);
    const file = try readFile(p, "rb");
    defer gpa.free(file);

    // as vfs_MemOpen / ls_ReceiveGame: the data after the 10-byte header, read in record sizes
    for ([_]usize{ 4, 0x80, 0x10000 }) |chunk| {
        const m = zio_MemOpen(file.ptr + 10, @intCast(file.len - 10)) orelse return error.CannotOpen;
        defer zio_MemClose(m);
        var got: std.ArrayList(u8) = .empty;
        defer got.deinit(gpa);
        const buf = try gpa.alloc(u8, chunk);
        defer gpa.free(buf);
        while (true) {
            const n = zio_MemRead(m, buf.ptr, @intCast(chunk));
            if (n == 0) break;
            try got.appendSlice(gpa, buf[0..n]);
        }
        try expectEqualSlices(u8, data, got.items);
        try expectEqual(0, zio_MemRead(m, buf.ptr, @intCast(chunk)));
    }
}

// ---- zip archives ----------------------------------------------------------------------------------------------

const Entry = struct { name: []u8, size: c_ulong, date: c_ulong, pos: c_ulong, num: c_ulong };

test "zip: the install's archives list, find again, and read every entry with its CRC checked" {
    const archives = [_][]const u8{
        "Resources/animations.bin", "Resources/groups.bin",         "Resources/objects.bin",
        "Resources/scenes.bin",     "Resources/scripts.bin",        "Resources/textbin_german.bin",
        "Resources/textures.bin",   "webcache.zip",
    };
    var found: usize = 0;
    for (archives) |rel| {
        var pb: [512]u8 = undefined;
        const p = gamePath(&pb, rel) orelse continue;
        found += 1;
        try checkArchive(p);
    }
    if (found == 0) return error.SkipZigTest;
}

fn checkArchive(path: [:0]const u8) !void {
    // list, as vfs_AddZip
    var entries: std.ArrayList(Entry) = .empty;
    defer {
        for (entries.items) |e| gpa.free(e.name);
        entries.deinit(gpa);
    }
    {
        const zip = zio_ZipOpen(path) orelse return error.CannotOpen;
        defer zio_ZipClose(zip);
        var name: [0x100]u8 = undefined;
        while (true) {
            var e: Entry = undefined;
            try expectEqual(0, zio_ZipEntry(zip, &name, name.len, &e.size, &e.date));
            try expectEqual(0, zio_ZipGetPos(zip, &e.pos, &e.num));
            e.name = try gpa.dupe(u8, std.mem.sliceTo(&name, 0));
            try entries.append(gpa, e);
            if (zio_ZipNext(zip) != 0) break;
        }
    }
    try expect(entries.items.len > 0);

    // find each again by its position and read it whole, as vfs_Tfopen / vfs_fread (CRC checked on close)
    const zip = zio_ZipOpen(path) orelse return error.CannotOpen;
    defer zio_ZipClose(zip);
    const buf = try gpa.alloc(u8, 0x10000);
    defer gpa.free(buf);
    var name: [0x100]u8 = undefined;
    for (entries.items, 0..) |e, i| {
        var size: c_ulong = undefined;
        var date: c_ulong = undefined;
        try expectEqual(0, zio_ZipSetPos(zip, e.pos, e.num));
        try expectEqual(0, zio_ZipEntry(zip, &name, name.len, &size, &date));
        try expectEqualSlices(u8, e.name, std.mem.sliceTo(&name, 0));
        try expectEqual(e.size, size);
        try expectEqual(e.date, date);

        try expectEqual(0, zio_ZipOpenEntry(zip));
        var total: usize = 0;
        var first: [64]u8 = undefined;
        while (true) {
            const n = zio_ZipRead(zip, buf.ptr, @intCast(buf.len));
            try expect(n >= 0);
            if (n == 0) break;
            if (total == 0) @memcpy(first[0..@min(64, @as(usize, @intCast(n)))], buf[0..@min(64, @as(usize, @intCast(n)))]);
            total += @intCast(n);
            try expectEqual(@as(c_long, @intCast(total)), zio_ZipTell(zip));
        }
        try expectEqual(@as(usize, e.size), total);
        try expectEqual(0, zio_ZipCloseEntry(zip)); // the CRC matches

        // a backward seek reopens the entry and skips (vfs_fseek): the start reads the same again
        if (i % 50 == 0 and e.size >= 64) {
            try expectEqual(0, zio_ZipOpenEntry(zip));
            try expectEqual(32, zio_ZipRead(zip, buf.ptr, 32));
            try expectEqual(0, zio_ZipCloseEntry(zip)); // not read to its end: no CRC check
            try expectEqual(0, zio_ZipOpenEntry(zip));
            try expectEqual(64, zio_ZipRead(zip, buf.ptr, 64));
            try expectEqualSlices(u8, &first, buf[0..64]);
            try expectEqual(64, zio_ZipTell(zip));
            try expectEqual(0, zio_ZipCloseEntry(zip)); // zio_ZipSetPos needs no entry open
        }
    }
}

test "zip: a file that is not a zip does not open" {
    var tmp: Tmp = .init();
    defer tmp.deinit();
    const p = tmp.path();
    try writeFile(p, "PK\x03\x04 but nothing after it");
    try expect(zio_ZipOpen(p) == null);
    try expect(zio_ZipOpen("no/such/archive.bin") == null);
}
