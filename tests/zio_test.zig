//! zio (include/zio.h), the compression the game uses, tested for what the game relies on:
//!
//! - every disk file the game reads goes through zio_GzOpen (vfs_Tfopen's default), so a file that is not
//!   gzip must read exactly as it is, with seek and tell (bmp, txt, d2, d3_io)
//! - saves are written and read as gzip, in many small pieces, with tell
//! - the install's saves (written by the original) read, and read the same once saved again
//! - every asset is in a zip archive (Resources/*.bin): listed, found again by its saved position, read whole
//!   with its CRC checked, and re-opened to seek backward
//! - a save received over the network is inflated from memory
//! - read and write errors of the file under it are reported, not crashed on
//!
//! zio opens no files: it reads and writes through the ZIOIO it is given. Here that is a file in memory
//! (MemFile, which can also fail or read short on purpose) or, for the install's files at -Dgame-dir, a
//! std.Io.File (FsFile); without the install those tests are skipped.

const std = @import("std");
const options = @import("options");
const flate = std.compress.flate;
const Crc32 = std.hash.Crc32;

comptime {
    _ = @import("game"); // the Zig half, whose zio.zig exports the zio_* functions under test
}

const ZIOGZ = opaque {};
const ZIOZIP = opaque {};
const ZIOMEM = opaque {};

/// include/zio.h's ZIOIO
const ZIOIO = extern struct {
    read_at: *const fn (ctx: ?*anyopaque, offset: c_ulong, buf: [*]u8, len: c_uint) callconv(.c) c_int,
    write: ?*const fn (ctx: ?*anyopaque, buf: [*]const u8, len: c_uint) callconv(.c) c_int,
    size: ?*const fn (ctx: ?*anyopaque) callconv(.c) c_long,
};

extern fn zio_GzOpen(io: *const ZIOIO, ctx: ?*anyopaque, writing: c_int) ?*ZIOGZ;
extern fn zio_GzRead(gz: *ZIOGZ, buf: [*]u8, len: c_uint) c_int;
extern fn zio_GzWrite(gz: *ZIOGZ, buf: [*]const u8, len: c_uint) c_int;
extern fn zio_GzSeek(gz: *ZIOGZ, offset: c_long, origin: c_int) c_long;
extern fn zio_GzTell(gz: *ZIOGZ) c_long;
extern fn zio_GzClose(gz: *ZIOGZ) c_int;
extern fn zio_ZipOpen(io: *const ZIOIO, ctx: ?*anyopaque) ?*ZIOZIP;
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
const tio = std.testing.io;
const expect = std.testing.expect;
const expectEqual = std.testing.expectEqual;
const expectEqualSlices = std.testing.expectEqualSlices;

// ---- files for zio -------------------------------------------------------------------------------------------

/// A ZIOIO and its ctx.
const Src = struct { io: *const ZIOIO, ctx: *anyopaque };

/// A file in memory. Writes append (a gzip file is written from its start).
const MemFile = struct {
    data: std.ArrayList(u8) = .empty,
    /// reads return at most this many bytes (a file read short)
    max_read: usize = std.math.maxInt(usize),
    /// reads fail from this offset on (a damaged disk): the bytes before it still read
    fail_from: ?usize = null,
    /// writes fail once the file would grow past this (a full disk)
    write_limit: ?usize = null,

    const io: ZIOIO = .{ .read_at = readAt, .write = write, .size = size };

    fn of(bytes: []const u8) !MemFile {
        var m: MemFile = .{};
        try m.data.appendSlice(gpa, bytes);
        return m;
    }
    fn deinit(m: *MemFile) void {
        m.data.deinit(gpa);
    }
    fn src(m: *MemFile) Src {
        return .{ .io = &io, .ctx = m };
    }

    fn readAt(ctx: ?*anyopaque, offset: c_ulong, buf: [*]u8, len: c_uint) callconv(.c) c_int {
        const m: *MemFile = @ptrCast(@alignCast(ctx.?));
        const at: usize = @intCast(offset);
        var end = m.data.items.len;
        if (m.fail_from) |f| {
            if (at >= f) return -1;
            end = @min(end, f);
        }
        if (at >= end) return 0;
        const n = @min(len, end - at, m.max_read);
        @memcpy(buf[0..n], m.data.items[at..][0..n]);
        return @intCast(n);
    }
    fn write(ctx: ?*anyopaque, buf: [*]const u8, len: c_uint) callconv(.c) c_int {
        const m: *MemFile = @ptrCast(@alignCast(ctx.?));
        if (m.write_limit) |l| if (m.data.items.len + len > l) return -1;
        m.data.appendSlice(gpa, buf[0..len]) catch return -1;
        return 0;
    }
    fn size(ctx: ?*anyopaque) callconv(.c) c_long {
        const m: *MemFile = @ptrCast(@alignCast(ctx.?));
        return @intCast(m.data.items.len);
    }
};

/// An install file, read through std.Io.
const FsFile = struct {
    file: std.Io.File,

    const io: ZIOIO = .{ .read_at = readAt, .write = null, .size = size };

    /// The install file at -Dgame-dir/rel, or null without it.
    fn open(rel: []const u8) ?FsFile {
        var buf: [512]u8 = undefined;
        const p = std.fmt.bufPrint(&buf, "{s}/{s}", .{ options.game_dir, rel }) catch return null;
        return .{ .file = std.Io.Dir.cwd().openFile(tio, p, .{}) catch return null };
    }
    fn close(f: *FsFile) void {
        f.file.close(tio);
    }
    fn src(f: *FsFile) Src {
        return .{ .io = &io, .ctx = f };
    }
    /// All of the file's bytes.
    fn readAll(f: *FsFile) ![]u8 {
        const n: usize = @intCast(try f.file.length(tio));
        const b = try gpa.alloc(u8, n);
        errdefer gpa.free(b);
        if (try f.file.readPositionalAll(tio, b, 0) != n) return error.ShortRead;
        return b;
    }

    fn readAt(ctx: ?*anyopaque, offset: c_ulong, buf: [*]u8, len: c_uint) callconv(.c) c_int {
        const f: *FsFile = @ptrCast(@alignCast(ctx.?));
        const n = f.file.readPositional(tio, &[_][]u8{buf[0..len]}, offset) catch return -1;
        return @intCast(n);
    }
    fn size(ctx: ?*anyopaque) callconv(.c) c_long {
        const f: *FsFile = @ptrCast(@alignCast(ctx.?));
        const n = f.file.length(tio) catch return -1;
        return std.math.cast(c_long, n) orelse -1;
    }
};

// ---- helpers -------------------------------------------------------------------------------------------------

/// Everything a gzip file holds, read in pieces of `chunk`; an error if a read fails.
fn gzReadAll(src: Src, chunk: usize) ![]u8 {
    const gz = zio_GzOpen(src.io, src.ctx, 0) orelse return error.CannotOpen;
    var out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(gpa);
    const buf = try gpa.alloc(u8, chunk);
    defer gpa.free(buf);
    while (true) {
        const n = zio_GzRead(gz, buf.ptr, @intCast(chunk));
        if (n < 0) {
            _ = zio_GzClose(gz);
            return error.ReadFailed;
        }
        if (n == 0) break;
        try out.appendSlice(gpa, buf[0..@intCast(n)]);
        const tell = zio_GzTell(gz);
        if (tell == -1 and zio_GzRead(gz, buf.ptr, @intCast(chunk)) < 0) { // an error found by the last
            // read: tell fails from then on, and so does the next read
            _ = zio_GzClose(gz);
            return error.ReadFailed;
        }
        if (tell != out.items.len) return error.WrongTell;
    }
    try expectEqual(0, zio_GzRead(gz, buf.ptr, @intCast(chunk))); // and stays at the end
    if (zio_GzClose(gz) != 0) return error.CloseFailed;
    return out.toOwnedSlice(gpa);
}

/// The uneven piece sizes a save is written in (ls.c: 4-byte ids, single bytes, records, blocks).
const write_pieces = [_]usize{ 4, 1, 14, 2, 0x80, 4, 1000, 7, 0x4000, 3 };

/// Writes data as gzip into m (replacing what it held), in those pieces; tell follows.
fn gzWriteAll(m: *MemFile, data: []const u8) !void {
    m.data.clearRetainingCapacity();
    const gz = zio_GzOpen(&MemFile.io, m, 1) orelse return error.CannotOpen;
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
    try expectEqual(Crc32.hash(content), std.mem.readInt(u32, t[0..4], .little));
    try expectEqual(@as(u32, @truncate(content.len)), std.mem.readInt(u32, t[4..8], .little));
}

// ---- gzip files ----------------------------------------------------------------------------------------------

test "gz: a file that is not gzip reads as it is, with seek and tell" {
    // a bmp-like header, text lines with CR LF, a 0x1a, binary after it (the game opens every file binary)
    var m: MemFile = .{};
    defer m.deinit();
    try m.data.appendSlice(gpa, "BM\x36\x00\x01\x00\x00\x00\x00\x00\x36\x00\x00\x00");
    for (0..3000) |i| try m.data.print(gpa, "Zeile {}: Rathaus\r\n", .{i});
    try m.data.appendSlice(gpa, "\x1a");
    for (0..5000) |i| try m.data.append(gpa, @truncate(i *% 7));
    const data = m.data.items;

    // read whole, in several piece sizes, and from a file that reads short
    for ([_]usize{ 1, 14, 4096, 16384, 100_000 }) |chunk| {
        for ([_]usize{ std.math.maxInt(usize), 1000 }) |max_read| {
            m.max_read = max_read;
            const got = try gzReadAll(m.src(), chunk);
            defer gpa.free(got);
            try expectEqualSlices(u8, data, got);
        }
    }
    m.max_read = std.math.maxInt(usize);
    // seek and tell, as bmp.c / txt.c / d3_io use them
    const gz = zio_GzOpen(&MemFile.io, &m, 0) orelse return error.CannotOpen;
    defer _ = zio_GzClose(gz);
    var buf: [64]u8 = undefined;
    try expectEqual(14, zio_GzRead(gz, &buf, 14));
    try expectEqual(14, zio_GzSeek(gz, 14, SEEK_SET));
    try expectEqual(54, zio_GzSeek(gz, 40, SEEK_CUR));
    try expectEqual(54, zio_GzTell(gz));
    try expectEqual(10, zio_GzRead(gz, &buf, 10));
    try expectEqualSlices(u8, data[54..64], buf[0..10]);
    try expectEqual(0, zio_GzSeek(gz, 0, SEEK_SET)); // back to the start
    try expectEqual(64, zio_GzRead(gz, &buf, 64));
    try expectEqualSlices(u8, data[0..64], &buf);
    try expectEqual(64, zio_GzTell(gz));
}

test "gz: a save written in pieces and read back, with seek and tell" {
    var m: MemFile = .{};
    defer m.deinit();
    const data = try saveLike(300_000);
    defer gpa.free(data);
    try gzWriteAll(&m, data);

    const file = m.data.items;
    try expectEqualSlices(u8, "\x1f\x8b\x08", file[0..3]); // gzip, deflate
    try expect(file.len < data.len / 2); // compressed
    try expectTrailer(file, data);

    for ([_]usize{ 4, 0x80, 16384 }) |chunk| {
        for ([_]usize{ std.math.maxInt(usize), 333 }) |max_read| {
            m.max_read = max_read;
            const got = try gzReadAll(m.src(), chunk);
            defer gpa.free(got);
            try expectEqualSlices(u8, data, got);
        }
    }
    m.max_read = std.math.maxInt(usize);

    const gz = zio_GzOpen(&MemFile.io, &m, 0) orelse return error.CannotOpen;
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
    var m: MemFile = .{};
    defer m.deinit();
    try gzWriteAll(&m, "");
    const got = try gzReadAll(m.src(), 100);
    defer gpa.free(got);
    try expectEqual(0, got.len);
}

test "gz: a damaged save fails to read, it does not crash or hang" {
    var m: MemFile = .{};
    defer m.deinit();
    const data = try saveLike(100_000);
    defer gpa.free(data);
    try gzWriteAll(&m, data);
    const file = try gpa.dupe(u8, m.data.items);
    defer gpa.free(file);

    // cut short, in the header, the data or the CRC: never all of it (a cut in the length after the CRC
    // reads whole: the data is all there and checked)
    for ([_]usize{ 5, 12, file.len / 2, file.len - 9, file.len - 6 }) |cut| {
        var c = try MemFile.of(file[0..cut]);
        defer c.deinit();
        if (gzReadAll(c.src(), 0x80)) |got| {
            defer gpa.free(got);
            try expect(got.len < data.len);
        } else |_| {}
    }
    // a wrong CRC: the read fails
    var bad = try MemFile.of(file);
    defer bad.deinit();
    bad.data.items[file.len - 6] ^= 0x40;
    try std.testing.expectError(error.ReadFailed, gzReadAll(bad.src(), 0x80));
}

test "gz: a read error of the file is reported" {
    var m: MemFile = .{};
    defer m.deinit();
    const data = try saveLike(100_000);
    defer gpa.free(data);
    try gzWriteAll(&m, data);

    m.fail_from = m.data.items.len / 2; // halfway: the reads up to it succeed, then fail
    try std.testing.expectError(error.ReadFailed, gzReadAll(m.src(), 0x80));
    m.fail_from = 0; // at once: it does not open
    try expect(zio_GzOpen(&MemFile.io, &m, 0) == null);
}

test "gz: a write error of the file is reported, by a write or the close" {
    var m: MemFile = .{ .write_limit = 1000 };
    defer m.deinit();
    const data = try saveLike(300_000);
    defer gpa.free(data);
    const gz = zio_GzOpen(&MemFile.io, &m, 1) orelse return error.CannotOpen;
    var ok = true;
    var rest: []const u8 = data;
    while (rest.len > 0) {
        const n = @min(rest.len, 0x1000);
        if (zio_GzWrite(gz, rest.ptr, @intCast(n)) != n) ok = false;
        rest = rest[n..];
    }
    if (zio_GzClose(gz) != 0) ok = false;
    try expect(!ok);
    try expect(m.data.items.len <= 1000);
}

test "gz: the install's saves read, and read the same once saved again" {
    const saves = [_][]const u8{
        "Resources/gamedata/saves/AUTOSAVE.SAV",
        "Resources/gamedata/saves/autosave.bak",
        "Resources/gamedata/saves/GILDE_SAVEGAME_2.SAV",
        "Resources/gamedata/saves/GILDE_SAVEGAME_3.SAV",
        "Resources/gamedata/network/GILDE_SAVEGAME_-65536.SAV",
    };
    var found: usize = 0;
    for (saves) |rel| {
        var f = FsFile.open(rel) orelse continue;
        defer f.close();
        found += 1;
        const file = try f.readAll();
        defer gpa.free(file);
        const content = try gzReadAll(f.src(), 0x1000);
        defer gpa.free(content);
        try expectTrailer(file, content);

        var m: MemFile = .{};
        defer m.deinit();
        try gzWriteAll(&m, content);
        const again = try gzReadAll(m.src(), 0x1000);
        defer gpa.free(again);
        try expectEqualSlices(u8, content, again);
    }
    if (found == 0) return error.SkipZigTest;
}

// ---- in-memory inflate ---------------------------------------------------------------------------------------

test "mem: a save received over the network inflates from memory" {
    var m: MemFile = .{};
    defer m.deinit();
    const data = try saveLike(250_000);
    defer gpa.free(data);
    try gzWriteAll(&m, data);
    const file = m.data.items;

    // as vfs_MemOpen / ls_ReceiveGame: the data after the 10-byte header, read in record sizes
    for ([_]usize{ 4, 0x80, 0x10000 }) |chunk| {
        const z = zio_MemOpen(file.ptr + 10, @intCast(file.len - 10)) orelse return error.CannotOpen;
        defer zio_MemClose(z);
        var got: std.ArrayList(u8) = .empty;
        defer got.deinit(gpa);
        const buf = try gpa.alloc(u8, chunk);
        defer gpa.free(buf);
        while (true) {
            const n = zio_MemRead(z, buf.ptr, @intCast(chunk));
            if (n == 0) break;
            try got.appendSlice(gpa, buf[0..n]);
        }
        try expectEqualSlices(u8, data, got.items);
        try expectEqual(0, zio_MemRead(z, buf.ptr, @intCast(chunk)));
    }
}

// ---- zip archives ----------------------------------------------------------------------------------------------

const Entry = struct { name: []u8, size: c_ulong, date: c_ulong, pos: c_ulong, num: c_ulong };

/// Lists an archive as vfs_AddZip, then finds each entry again by its position and reads it whole, as
/// vfs_Tfopen / vfs_fread (CRC checked on close); every 50th is re-opened to seek backward, as vfs_fseek.
fn checkArchive(src: Src) !void {
    var entries: std.ArrayList(Entry) = .empty;
    defer {
        for (entries.items) |e| gpa.free(e.name);
        entries.deinit(gpa);
    }
    {
        const zip = zio_ZipOpen(src.io, src.ctx) orelse return error.CannotOpen;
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

    const zip = zio_ZipOpen(src.io, src.ctx) orelse return error.CannotOpen;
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

const ZipItem = struct { name: []const u8, data: []const u8, deflate: bool };
/// the DOS time and date every built entry gets (2025-01-01 12:00)
const dos_date: u32 = 0x6000 | (((2025 - 1980) << 9 | 1 << 5 | 1) << 16);

/// A zip archive of items, after `prefix` (data before the archive, as a self-extractor's).
fn buildZip(prefix: []const u8, items: []const ZipItem) ![]u8 {
    var out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(gpa);
    const Put = struct {
        fn int(o: *std.ArrayList(u8), comptime T: type, v: T) !void {
            var b: [@sizeOf(T)]u8 = undefined;
            std.mem.writeInt(T, &b, v, .little);
            try o.appendSlice(gpa, &b);
        }
    };
    try out.appendSlice(gpa, prefix);
    var locals: [8]struct { at: u32, csize: u32 } = undefined;
    for (items, 0..) |it, i| {
        const comp = if (it.deflate) try deflateRaw(it.data) else try gpa.dupe(u8, it.data);
        defer gpa.free(comp);
        locals[i] = .{ .at = @intCast(out.items.len - prefix.len), .csize = @intCast(comp.len) };
        try Put.int(&out, u32, 0x04034b50);
        try Put.int(&out, u16, 20); // version needed
        try Put.int(&out, u16, 0); // flags
        try Put.int(&out, u16, if (it.deflate) 8 else 0);
        try Put.int(&out, u32, dos_date);
        try Put.int(&out, u32, Crc32.hash(it.data));
        try Put.int(&out, u32, @intCast(comp.len));
        try Put.int(&out, u32, @intCast(it.data.len));
        try Put.int(&out, u16, @intCast(it.name.len));
        try Put.int(&out, u16, 0); // extra
        try out.appendSlice(gpa, it.name);
        try out.appendSlice(gpa, comp);
    }
    const cd_start = out.items.len - prefix.len;
    for (items, 0..) |it, i| {
        try Put.int(&out, u32, 0x02014b50);
        try Put.int(&out, u16, 20); // version made by
        try Put.int(&out, u16, 20); // version needed
        try Put.int(&out, u16, 0); // flags
        try Put.int(&out, u16, if (it.deflate) 8 else 0);
        try Put.int(&out, u32, dos_date);
        try Put.int(&out, u32, Crc32.hash(it.data));
        try Put.int(&out, u32, locals[i].csize);
        try Put.int(&out, u32, @intCast(it.data.len));
        try Put.int(&out, u16, @intCast(it.name.len));
        try Put.int(&out, u16, 0); // extra
        try Put.int(&out, u16, 0); // comment
        try Put.int(&out, u16, 0); // disk
        try Put.int(&out, u16, 0); // internal attributes
        try Put.int(&out, u32, 0); // external attributes
        try Put.int(&out, u32, locals[i].at);
        try out.appendSlice(gpa, it.name);
    }
    const cd_size = out.items.len - prefix.len - cd_start;
    try Put.int(&out, u32, 0x06054b50);
    try Put.int(&out, u16, 0); // disk
    try Put.int(&out, u16, 0); // central directory's disk
    try Put.int(&out, u16, @intCast(items.len));
    try Put.int(&out, u16, @intCast(items.len));
    try Put.int(&out, u32, @intCast(cd_size));
    try Put.int(&out, u32, @intCast(cd_start));
    try Put.int(&out, u16, 0); // comment
    return out.toOwnedSlice(gpa);
}

fn deflateRaw(data: []const u8) ![]u8 {
    var aw: std.Io.Writer.Allocating = try .initCapacity(gpa, 0x1000);
    errdefer aw.deinit();
    const window = try gpa.alloc(u8, flate.max_window_len);
    defer gpa.free(window);
    var c = try flate.Compress.init(&aw.writer, window, .raw, .default);
    try c.writer.writeAll(data);
    try c.finish();
    return aw.toOwnedSlice();
}

test "zip: an archive lists, finds again, and reads every entry with its CRC checked" {
    const save = try saveLike(200_000);
    defer gpa.free(save);
    var lines: std.ArrayList(u8) = .empty;
    defer lines.deinit(gpa);
    for (0..200) |i| try lines.print(gpa, "Zeile {}: Rathaus, Kirche, Markt\r\n", .{i});
    const text = lines.items;
    const zip_file = try buildZip("MZ, a self-extractor's stub before the archive", &.{
        .{ .name = "SCRIPTS/README.TXT", .data = text, .deflate = false },
        .{ .name = "gamedata/SAVE.BIN", .data = save, .deflate = true },
        .{ .name = "EMPTY", .data = "", .deflate = false },
    });
    defer gpa.free(zip_file);
    var m = try MemFile.of(zip_file);
    defer m.deinit();
    try checkArchive(m.src());
    m.max_read = 1000; // read short
    try checkArchive(m.src());
    m.max_read = std.math.maxInt(usize);

    // an entry's data damaged: read to its end, its CRC does not match
    const at = std.mem.indexOf(u8, m.data.items, text).?;
    m.data.items[at + 100] ^= 1;
    const zip = zio_ZipOpen(&MemFile.io, &m) orelse return error.CannotOpen;
    defer zio_ZipClose(zip);
    try expectEqual(0, zio_ZipOpenEntry(zip));
    const buf = try gpa.alloc(u8, text.len);
    defer gpa.free(buf);
    try expectEqual(@as(c_int, @intCast(text.len)), zio_ZipRead(zip, buf.ptr, @intCast(buf.len)));
    try expect(zio_ZipCloseEntry(zip) != 0);
}

test "zip: the install's archives list, find again, and read every entry with its CRC checked" {
    const archives = [_][]const u8{
        "Resources/animations.bin", "Resources/groups.bin",         "Resources/objects.bin",
        "Resources/scenes.bin",     "Resources/scripts.bin",        "Resources/textbin_german.bin",
        "Resources/textures.bin",   "webcache.zip",
    };
    var found: usize = 0;
    for (archives) |rel| {
        var f = FsFile.open(rel) orelse continue;
        defer f.close();
        found += 1;
        try checkArchive(f.src());
    }
    if (found == 0) return error.SkipZigTest;
}

test "zip: a file that is not a zip, or cannot be read, does not open" {
    var m = try MemFile.of("PK\x03\x04 but nothing after it");
    defer m.deinit();
    try expect(zio_ZipOpen(&MemFile.io, &m) == null);

    const zip_file = try buildZip("", &.{.{ .name = "A", .data = "abc", .deflate = false }});
    defer gpa.free(zip_file);
    var z = try MemFile.of(zip_file);
    defer z.deinit();
    z.fail_from = 0;
    try expect(zio_ZipOpen(&MemFile.io, &z) == null);
    const no_size: ZIOIO = .{ .read_at = MemFile.readAt, .write = null, .size = null };
    z.fail_from = null;
    try expect(zio_ZipOpen(&no_size, &z) == null);
}
