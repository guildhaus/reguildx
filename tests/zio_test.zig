//! zio, the compression the game uses, tested for what the game relies on:
//!
//! - every disk file the game reads goes through the gzip reader (vfs_Tfopen's default), so a file that is
//!   not gzip must read exactly as it is, with seek and tell (bmp, txt, d2, d3_io)
//! - saves are written and read as gzip, in many small pieces, with tell
//! - the install's saves (written by the original) read, and read the same once saved again
//! - every asset is in a zip archive (Resources/*.bin): listed, found again by its saved position, read whole
//!   with its CRC checked, and re-opened to seek backward
//! - a save received over the network is inflated from memory
//! - errors of the file under it, damaged data and running out of memory are reported, and nothing leaks
//!
//! Two parts. zio.zig, the Zig API: with std.testing.allocator (a leak fails the test) and files in memory
//! (MemFile, which can also fail or read short on purpose) or, for the install's files at -Dgame-dir,
//! std.Io.File (FsFile); without the install those tests are skipped. Then include/zio.h (zio_c.zig) as
//! vfs.c calls it: by path, with the codes the C half tests.

const std = @import("std");
const options = @import("options");
const zio = @import("game").zio; // the Zig half; its zio_c.zig exports the zio_* functions of the C part
const flate = std.compress.flate;
const Crc32 = std.hash.Crc32;

const gpa = std.testing.allocator;
const tio = std.testing.io;
const expect = std.testing.expect;
const expectEqual = std.testing.expectEqual;
const expectEqualSlices = std.testing.expectEqualSlices;
const expectError = std.testing.expectError;

// ---- files for zio -------------------------------------------------------------------------------------------

/// A file in memory. Writes append (a gzip file is written from its start).
const MemFile = struct {
    data: std.ArrayList(u8) = .empty,
    /// reads return at most this many bytes (a file read short)
    max_read: usize = std.math.maxInt(usize),
    /// reads fail from this offset on (a damaged disk): the bytes before it still read
    fail_from: ?usize = null,
    /// writes fail once the file would grow past this (a full disk)
    write_limit: ?usize = null,

    fn of(bytes: []const u8) !MemFile {
        var m: MemFile = .{};
        try m.data.appendSlice(gpa, bytes);
        return m;
    }
    fn deinit(m: *MemFile) void {
        m.data.deinit(gpa);
    }
    fn file(m: *MemFile) zio.File {
        return .{ .ptr = m, .vtable = &.{ .readAt = readAt, .write = write, .size = size } };
    }

    fn readAt(ptr: *anyopaque, offset: u32, buf: []u8) error{ReadFailed}!usize {
        const m: *MemFile = @ptrCast(@alignCast(ptr));
        var end = m.data.items.len;
        if (m.fail_from) |f| {
            if (offset >= f) return error.ReadFailed;
            end = @min(end, f);
        }
        if (offset >= end) return 0;
        const n = @min(buf.len, end - offset, m.max_read);
        @memcpy(buf[0..n], m.data.items[offset..][0..n]);
        return n;
    }
    fn write(ptr: *anyopaque, bytes: []const u8) error{WriteFailed}!void {
        const m: *MemFile = @ptrCast(@alignCast(ptr));
        if (m.write_limit) |l| if (m.data.items.len + bytes.len > l) return error.WriteFailed;
        m.data.appendSlice(gpa, bytes) catch return error.WriteFailed;
    }
    fn size(ptr: *anyopaque) error{ReadFailed}!u32 {
        const m: *MemFile = @ptrCast(@alignCast(ptr));
        return @intCast(m.data.items.len);
    }
};

/// An install file, read through std.Io.
const FsFile = struct {
    f: std.Io.File,

    /// The install file at -Dgame-dir/rel, or null without it.
    fn open(rel: []const u8) ?FsFile {
        var buf: [512]u8 = undefined;
        const p = std.fmt.bufPrint(&buf, "{s}/{s}", .{ options.game_dir, rel }) catch return null;
        return .{ .f = std.Io.Dir.cwd().openFile(tio, p, .{}) catch return null };
    }
    fn close(fs: *FsFile) void {
        fs.f.close(tio);
    }
    fn file(fs: *FsFile) zio.File {
        return .{ .ptr = fs, .vtable = &.{ .readAt = readAt, .write = write, .size = size } };
    }
    /// All of the file's bytes.
    fn readAll(fs: *FsFile) ![]u8 {
        const n: usize = @intCast(try fs.f.length(tio));
        const b = try gpa.alloc(u8, n);
        errdefer gpa.free(b);
        if (try fs.f.readPositionalAll(tio, b, 0) != n) return error.ShortRead;
        return b;
    }

    fn readAt(ptr: *anyopaque, offset: u32, buf: []u8) error{ReadFailed}!usize {
        const fs: *FsFile = @ptrCast(@alignCast(ptr));
        return fs.f.readPositional(tio, &[_][]u8{buf}, offset) catch error.ReadFailed;
    }
    fn write(_: *anyopaque, _: []const u8) error{WriteFailed}!void {
        return error.WriteFailed; // the install is never written
    }
    fn size(ptr: *anyopaque) error{ReadFailed}!u32 {
        const fs: *FsFile = @ptrCast(@alignCast(ptr));
        const n = fs.f.length(tio) catch return error.ReadFailed;
        return std.math.cast(u32, n) orelse error.ReadFailed;
    }
};

// ---- helpers -------------------------------------------------------------------------------------------------

/// Everything a gzip file holds, read in pieces of `chunk`, with tell following; error.ReadFailed if a read
/// fails.
fn gzReadAll(file: zio.File, chunk: usize) ![]u8 {
    const gz = try zio.Gz.open(gpa, file, .read);
    var closed = false;
    defer if (!closed) gz.close() catch {};
    var out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(gpa);
    const buf = try gpa.alloc(u8, chunk);
    defer gpa.free(buf);
    while (true) {
        const n = try gz.read(buf);
        if (n == 0) break;
        try out.appendSlice(gpa, buf[0..n]);
        // an error met by this read: tell fails from then on, and so does the next read
        const tell = gz.tell() orelse {
            _ = try gz.read(buf);
            return error.WrongTell;
        };
        if (tell != out.items.len) return error.WrongTell;
    }
    try expectEqual(0, try gz.read(buf)); // and stays at the end
    closed = true;
    try gz.close();
    return out.toOwnedSlice(gpa);
}

/// The uneven piece sizes a save is written in (ls.c: 4-byte ids, single bytes, records, blocks).
const write_pieces = [_]usize{ 4, 1, 14, 2, 0x80, 4, 1000, 7, 0x4000, 3 };

/// Writes data as gzip into m (replacing what it held), in those pieces; tell follows.
fn gzWriteAll(m: *MemFile, data: []const u8) !void {
    m.data.clearRetainingCapacity();
    const gz = try zio.Gz.open(gpa, m.file(), .write);
    var closed = false;
    defer if (!closed) gz.close() catch {};
    var rest = data;
    var i: usize = 0;
    while (rest.len > 0) : (i += 1) {
        const n = @min(rest.len, write_pieces[i % write_pieces.len]);
        try gz.write(rest[0..n]);
        rest = rest[n..];
        try expectEqual(@as(?u32, @intCast(data.len - rest.len)), gz.tell());
    }
    closed = true;
    try gz.close();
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

/// A bmp-like header, text lines with CR LF, a 0x1a, binary after it (the game opens every file binary).
fn plainLike(m: *MemFile) !void {
    try m.data.appendSlice(gpa, "BM\x36\x00\x01\x00\x00\x00\x00\x00\x36\x00\x00\x00");
    for (0..3000) |i| try m.data.print(gpa, "Zeile {}: Rathaus\r\n", .{i});
    try m.data.appendSlice(gpa, "\x1a");
    for (0..5000) |i| try m.data.append(gpa, @truncate(i *% 7));
}

// ---- gzip files ----------------------------------------------------------------------------------------------

test "gz: a file that is not gzip reads as it is, with seek and tell" {
    var m: MemFile = .{};
    defer m.deinit();
    try plainLike(&m);
    const data = m.data.items;

    // read whole, in several piece sizes, and from a file that reads short
    for ([_]usize{ 1, 14, 4096, 16384, 100_000 }) |chunk| {
        for ([_]usize{ std.math.maxInt(usize), 1000 }) |max_read| {
            m.max_read = max_read;
            const got = try gzReadAll(m.file(), chunk);
            defer gpa.free(got);
            try expectEqualSlices(u8, data, got);
        }
    }
    m.max_read = std.math.maxInt(usize);
    // seek and tell, as bmp.c / txt.c / d3_io use them
    const gz = try zio.Gz.open(gpa, m.file(), .read);
    defer gz.close() catch {};
    var buf: [64]u8 = undefined;
    try expectEqual(14, try gz.read(buf[0..14]));
    try gz.seekTo(54);
    try expectEqual(54, gz.tell());
    try expectEqual(10, try gz.read(buf[0..10]));
    try expectEqualSlices(u8, data[54..64], buf[0..10]);
    try gz.seekTo(0); // back to the start
    try expectEqual(64, try gz.read(&buf));
    try expectEqualSlices(u8, data[0..64], &buf);
    try expectEqual(64, gz.tell());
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
            const got = try gzReadAll(m.file(), chunk);
            defer gpa.free(got);
            try expectEqualSlices(u8, data, got);
        }
    }
    m.max_read = std.math.maxInt(usize);

    const gz = try zio.Gz.open(gpa, m.file(), .read);
    defer gz.close() catch {};
    var buf: [100]u8 = undefined;
    try gz.seekTo(150_000);
    try expectEqual(100, try gz.read(&buf));
    try expectEqualSlices(u8, data[150_000..][0..100], &buf);
    try gz.seekTo(200_100);
    try expectEqual(100, try gz.read(&buf));
    try expectEqualSlices(u8, data[200_100..][0..100], &buf);
    try gz.seekTo(10); // backward
    try expectEqual(100, try gz.read(&buf));
    try expectEqualSlices(u8, data[10..110], &buf);
    try expectEqual(110, gz.tell());
    try gz.seekTo(299_990);
    try expectEqual(10, try gz.read(&buf)); // the last 10
    try expectEqual(0, try gz.read(&buf));
    try expectError(error.SeekFailed, gz.seekTo(300_001)); // past the end
}

test "gz: a save is written forward only, a seek writes zeros" {
    var m: MemFile = .{};
    defer m.deinit();
    const gz = try zio.Gz.open(gpa, m.file(), .write);
    try gz.write("abc");
    try gz.seekTo(10);
    try gz.write("z");
    try expectError(error.SeekFailed, gz.seekTo(5));
    try gz.close();
    const got = try gzReadAll(m.file(), 100);
    defer gpa.free(got);
    try expectEqualSlices(u8, "abc\x00\x00\x00\x00\x00\x00\x00z", got);
}

test "gz: an empty save" {
    var m: MemFile = .{};
    defer m.deinit();
    try gzWriteAll(&m, "");
    const got = try gzReadAll(m.file(), 100);
    defer gpa.free(got);
    try expectEqual(0, got.len);
}

test "gz: a damaged save fails to read, it does not crash or hang" {
    var m: MemFile = .{};
    defer m.deinit();
    const data = try saveLike(100_000);
    defer gpa.free(data);
    try gzWriteAll(&m, data);
    const file = m.data.items;

    // cut short, in the header, the data or the CRC: never all of it (a cut in the length after the CRC
    // reads whole: the data is all there and checked)
    for ([_]usize{ 5, 12, file.len / 2, file.len - 9, file.len - 6 }) |cut| {
        var c = try MemFile.of(file[0..cut]);
        defer c.deinit();
        if (gzReadAll(c.file(), 0x80)) |got| {
            defer gpa.free(got);
            try expect(got.len < data.len);
        } else |_| {}
    }
    // a wrong CRC: the read fails
    var bad = try MemFile.of(file);
    defer bad.deinit();
    bad.data.items[file.len - 6] ^= 0x40;
    try expectError(error.ReadFailed, gzReadAll(bad.file(), 0x80));
}

test "gz: a read error of the file is reported" {
    var m: MemFile = .{};
    defer m.deinit();
    const data = try saveLike(100_000);
    defer gpa.free(data);
    try gzWriteAll(&m, data);

    m.fail_from = m.data.items.len / 2; // halfway: the reads up to it succeed, then fail
    try expectError(error.ReadFailed, gzReadAll(m.file(), 0x80));
    m.fail_from = 0; // at once: it does not open
    try expectError(error.ReadFailed, zio.Gz.open(gpa, m.file(), .read));
}

test "gz: a write error of the file is reported, by a write or the close" {
    var m: MemFile = .{ .write_limit = 1000 };
    defer m.deinit();
    const data = try saveLike(300_000);
    defer gpa.free(data);
    const gz = try zio.Gz.open(gpa, m.file(), .write);
    var ok = true;
    var rest: []const u8 = data;
    while (rest.len > 0) {
        const n = @min(rest.len, 0x1000);
        gz.write(rest[0..n]) catch {
            ok = false;
        };
        rest = rest[n..];
    }
    gz.close() catch {
        ok = false;
    };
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
        var fs = FsFile.open(rel) orelse continue;
        defer fs.close();
        found += 1;
        const file = try fs.readAll();
        defer gpa.free(file);
        const content = try gzReadAll(fs.file(), 0x1000);
        defer gpa.free(content);
        try expectTrailer(file, content);

        var m: MemFile = .{};
        defer m.deinit();
        try gzWriteAll(&m, content);
        const again = try gzReadAll(m.file(), 0x1000);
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
        const z = try zio.Mem.open(gpa, file[10..]);
        defer z.close();
        var got: std.ArrayList(u8) = .empty;
        defer got.deinit(gpa);
        const buf = try gpa.alloc(u8, chunk);
        defer gpa.free(buf);
        while (true) {
            const n = z.read(buf);
            if (n == 0) break;
            try got.appendSlice(gpa, buf[0..n]);
        }
        try expectEqualSlices(u8, data, got.items);
        try expectEqual(0, z.read(buf));
    }
}

// ---- zip archives ----------------------------------------------------------------------------------------------

const Entry = struct { name: []u8, info: zio.Zip.Info, pos: zio.Zip.Pos };

/// Lists an archive as vfs_AddZip, then finds each entry again by its position and reads it whole, as
/// vfs_Tfopen / vfs_fread (CRC checked on close); every 50th is re-opened to seek backward, as vfs_fseek.
fn checkArchive(file: zio.File) !void {
    var entries: std.ArrayList(Entry) = .empty;
    defer {
        for (entries.items) |e| gpa.free(e.name);
        entries.deinit(gpa);
    }
    var name_buf: [0x100]u8 = undefined;
    {
        const zip = try zio.Zip.open(gpa, file);
        defer zip.close();
        while (true) {
            try entries.ensureUnusedCapacity(gpa, 1);
            entries.appendAssumeCapacity(.{
                .name = try gpa.dupe(u8, try zip.name(&name_buf)),
                .info = zip.current().?,
                .pos = zip.getPos().?,
            });
            zip.next() catch |err| switch (err) {
                error.EndOfList => break,
                else => return err,
            };
        }
    }
    try expect(entries.items.len > 0);

    const zip = try zio.Zip.open(gpa, file);
    defer zip.close();
    const buf = try gpa.alloc(u8, 0x10000);
    defer gpa.free(buf);
    for (entries.items, 0..) |e, i| {
        try zip.setPos(e.pos);
        try expectEqualSlices(u8, e.name, try zip.name(&name_buf));
        try expectEqual(e.info, zip.current().?);

        try zip.openEntry();
        var total: usize = 0;
        var first: [64]u8 = undefined;
        while (true) {
            const n = try zip.read(buf);
            if (n == 0) break;
            if (total == 0) @memcpy(first[0..@min(64, n)], buf[0..@min(64, n)]);
            total += n;
            try expectEqual(@as(?u32, @intCast(total)), zip.tell());
        }
        try expectEqual(@as(usize, e.info.size), total);
        try zip.closeEntry(); // the CRC matches

        if (i % 50 == 0 and e.info.size >= 64) {
            try zip.openEntry();
            try expectEqual(32, try zip.read(buf[0..32]));
            try zip.closeEntry(); // not read to its end: no CRC check
            try zip.openEntry();
            try expectEqual(64, try zip.read(buf[0..64]));
            try expectEqualSlices(u8, &first, buf[0..64]);
            try expectEqual(64, zip.tell());
            try zip.closeEntry(); // setPos needs no entry open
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

/// A small archive with each kind of entry, after a stub; `text` is its stored entry's data.
fn testZip(text: *std.ArrayList(u8), save: []const u8) ![]u8 {
    for (0..200) |i| try text.print(gpa, "Zeile {}: Rathaus, Kirche, Markt\r\n", .{i});
    return buildZip("MZ, a self-extractor's stub before the archive", &.{
        .{ .name = "SCRIPTS/README.TXT", .data = text.items, .deflate = false },
        .{ .name = "gamedata/SAVE.BIN", .data = save, .deflate = true },
        .{ .name = "EMPTY", .data = "", .deflate = false },
    });
}

test "zip: an archive lists, finds again, and reads every entry with its CRC checked" {
    const save = try saveLike(200_000);
    defer gpa.free(save);
    var text: std.ArrayList(u8) = .empty;
    defer text.deinit(gpa);
    const zip_file = try testZip(&text, save);
    defer gpa.free(zip_file);
    var m = try MemFile.of(zip_file);
    defer m.deinit();
    try checkArchive(m.file());
    m.max_read = 1000; // read short
    try checkArchive(m.file());
    m.max_read = std.math.maxInt(usize);

    // an entry's data damaged: read to its end, its CRC does not match
    const at = std.mem.indexOf(u8, m.data.items, text.items).?;
    m.data.items[at + 100] ^= 1;
    const zip = try zio.Zip.open(gpa, m.file());
    defer zip.close();
    try zip.openEntry();
    const buf = try gpa.alloc(u8, text.items.len);
    defer gpa.free(buf);
    try expectEqual(text.items.len, try zip.read(buf));
    try expectError(error.CrcMismatch, zip.closeEntry());
}

test "zip: the install's archives list, find again, and read every entry with its CRC checked" {
    const archives = [_][]const u8{
        "Resources/animations.bin", "Resources/groups.bin",         "Resources/objects.bin",
        "Resources/scenes.bin",     "Resources/scripts.bin",        "Resources/textbin_german.bin",
        "Resources/textures.bin",   "webcache.zip",
    };
    var found: usize = 0;
    for (archives) |rel| {
        var fs = FsFile.open(rel) orelse continue;
        defer fs.close();
        found += 1;
        try checkArchive(fs.file());
    }
    if (found == 0) return error.SkipZigTest;
}

test "zip: a file that is not a zip, or cannot be read, does not open" {
    var m = try MemFile.of("PK\x03\x04 but nothing after it");
    defer m.deinit();
    try expectError(error.NotZip, zio.Zip.open(gpa, m.file()));

    const zip_file = try buildZip("", &.{.{ .name = "A", .data = "abc", .deflate = false }});
    defer gpa.free(zip_file);
    var z = try MemFile.of(zip_file);
    defer z.deinit();
    z.fail_from = 0;
    try expectError(error.ReadFailed, zio.Zip.open(gpa, z.file()));
}

// ---- out of memory -------------------------------------------------------------------------------------------

test "out of memory: every allocation can fail, and nothing leaks" {
    var m: MemFile = .{};
    defer m.deinit();
    const data = try saveLike(10_000);
    defer gpa.free(data);
    try gzWriteAll(&m, data);
    const zip_file = try buildZip("", &.{.{ .name = "A", .data = data, .deflate = true }});
    defer gpa.free(zip_file);
    var z = try MemFile.of(zip_file);
    defer z.deinit();

    try std.testing.checkAllAllocationFailures(gpa, struct {
        fn f(a: std.mem.Allocator, save: *MemFile, archive: *MemFile, want: []const u8) !void {
            var buf: [10_000]u8 = undefined;
            {
                const gz = try zio.Gz.open(a, save.file(), .read);
                defer gz.close() catch {};
                try expectEqual(want.len, try gz.read(&buf));
            }
            {
                var out: MemFile = .{};
                defer out.deinit();
                const gz = try zio.Gz.open(a, out.file(), .write);
                defer gz.close() catch {};
                try gz.write(want);
            }
            {
                const zip = try zio.Zip.open(a, archive.file());
                defer zip.close();
                try zip.openEntry();
                try expectEqual(want.len, try zip.read(&buf));
            }
            {
                const mem = try zio.Mem.open(a, save.data.items[10..]);
                defer mem.close();
                try expectEqual(want.len, mem.read(&buf));
            }
        }
    }.f, .{ &m, &z, data });
}

// ---- include/zio.h, as vfs.c calls it ---------------------------------------------------------------------------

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
const SEEK_END = 2;

/// Files in a fresh directory under .zig-cache/tmp, by the relative path the C runtime opens.
const Tmp = struct {
    dir: std.testing.TmpDir,
    buf: [256]u8 = undefined,

    fn init() Tmp {
        return .{ .dir = std.testing.tmpDir(.{}) };
    }
    fn deinit(t: *Tmp) void {
        t.dir.cleanup();
    }
    fn path(t: *Tmp, name: []const u8) [:0]const u8 {
        return std.fmt.bufPrintSentinel(&t.buf, ".zig-cache/tmp/{s}/{s}", .{ &t.dir.sub_path, name }, 0) catch unreachable;
    }
    fn write(t: *Tmp, name: []const u8, data: []const u8) !void {
        try t.dir.dir.writeFile(tio, .{ .sub_path = name, .data = data });
    }
    fn read(t: *Tmp, name: []const u8) ![]u8 {
        return t.dir.dir.readFileAlloc(tio, name, gpa, .unlimited);
    }
};

test "C: a save written and read back by path, with seek and tell" {
    var tmp: Tmp = .init();
    defer tmp.deinit();
    const data = try saveLike(100_000);
    defer gpa.free(data);

    const w = zio_GzOpen(tmp.path("s.sav"), "wb") orelse return error.CannotOpen;
    try expectEqual(-1, zio_GzRead(w, @constCast(data.ptr), 10)); // not for reading
    try expectEqual(40_000, zio_GzWrite(w, data.ptr, 40_000));
    try expectEqual(60_000, zio_GzWrite(w, data.ptr + 40_000, 60_000));
    try expectEqual(100_000, zio_GzTell(w));
    try expectEqual(0, zio_GzClose(w));
    const file = try tmp.read("s.sav");
    defer gpa.free(file);
    try expectTrailer(file, data);

    const r = zio_GzOpen(tmp.path("s.sav"), "rb") orelse return error.CannotOpen;
    var buf: [100]u8 = undefined;
    try expectEqual(0, zio_GzWrite(r, &buf, 10)); // not for writing
    try expectEqual(50_000, zio_GzSeek(r, 50_000, SEEK_SET));
    try expectEqual(60_000, zio_GzSeek(r, 10_000, SEEK_CUR));
    try expectEqual(-1, zio_GzSeek(r, 0, SEEK_END)); // not supported
    try expectEqual(100, zio_GzRead(r, &buf, 100));
    try expectEqualSlices(u8, data[60_000..][0..100], &buf);
    try expectEqual(60_100, zio_GzTell(r));
    try expectEqual(-1, zio_GzSeek(r, -1, SEEK_SET));
    try expectEqual(0, zio_GzClose(r));
}

test "C: a plain file reads as it is, a damaged save fails with -1, a missing file does not open" {
    var tmp: Tmp = .init();
    defer tmp.deinit();
    var m: MemFile = .{};
    defer m.deinit();
    try plainLike(&m);
    try tmp.write("plain.txt", m.data.items);
    {
        const gz = zio_GzOpen(tmp.path("plain.txt"), "rt") orelse return error.CannotOpen; // text: still binary
        defer _ = zio_GzClose(gz);
        const buf = try gpa.alloc(u8, m.data.items.len + 10);
        defer gpa.free(buf);
        try expectEqual(@as(c_int, @intCast(m.data.items.len)), zio_GzRead(gz, buf.ptr, @intCast(buf.len)));
        try expectEqualSlices(u8, m.data.items, buf[0..m.data.items.len]);
        try expectEqual(0, zio_GzRead(gz, buf.ptr, 10));
    }

    // a wrong CRC: the read that meets it returns what it got, the next one -1, and so does the close
    const data = try saveLike(50_000);
    defer gpa.free(data);
    var s: MemFile = .{};
    defer s.deinit();
    try gzWriteAll(&s, data);
    s.data.items[s.data.items.len - 6] ^= 0x40;
    try tmp.write("bad.sav", s.data.items);
    {
        const gz = zio_GzOpen(tmp.path("bad.sav"), "rb") orelse return error.CannotOpen;
        const buf = try gpa.alloc(u8, 60_000);
        defer gpa.free(buf);
        try expectEqual(50_000, zio_GzRead(gz, buf.ptr, 60_000));
        try expectEqual(-1, zio_GzTell(gz));
        try expectEqual(-1, zio_GzRead(gz, buf.ptr, 60_000));
        try expect(zio_GzClose(gz) != 0);
    }

    try expect(zio_GzOpen("no/such/dir/save.sav", "rb") == null);
    try expect(zio_GzOpen(tmp.path("plain.txt"), "a") == null); // neither read nor write
}

test "C: a zip archive by path, with minizip's codes" {
    var tmp: Tmp = .init();
    defer tmp.deinit();
    const save = try saveLike(20_000);
    defer gpa.free(save);
    var text: std.ArrayList(u8) = .empty;
    defer text.deinit(gpa);
    const zip_file = try testZip(&text, save);
    defer gpa.free(zip_file);
    try tmp.write("a.bin", zip_file);

    const zip = zio_ZipOpen(tmp.path("a.bin")) orelse return error.CannotOpen;
    defer zio_ZipClose(zip);
    var name: [0x100]u8 = undefined;
    var size: c_ulong = undefined;
    var date: c_ulong = undefined;
    var pos: c_ulong = undefined;
    var num: c_ulong = undefined;
    try expectEqual(0, zio_ZipNext(zip));
    try expectEqual(0, zio_ZipEntry(zip, &name, name.len, &size, &date));
    try expectEqualSlices(u8, "gamedata/SAVE.BIN", std.mem.sliceTo(&name, 0));
    try expectEqual(save.len, size);
    try expectEqual(dos_date, date);
    try expectEqual(0, zio_ZipEntry(zip, &name, 5, &size, &date)); // the name cut, terminated
    try expectEqualSlices(u8, "game", std.mem.sliceTo(&name, 0));
    try expectEqual(0, zio_ZipGetPos(zip, &pos, &num));
    try expectEqual(0, zio_ZipNext(zip));
    try expectEqual(-100, zio_ZipNext(zip)); // UNZ_END_OF_LIST_OF_FILE
    try expectEqual(-102, zio_ZipSetPos(zip, 0, 0)); // UNZ_PARAMERROR
    try expectEqual(0, zio_ZipSetPos(zip, pos, num));

    var buf: [0x1000]u8 = undefined;
    try expectEqual(-102, zio_ZipRead(zip, &buf, buf.len)); // no entry open
    try expectEqual(-102, zio_ZipTell(zip));
    try expectEqual(0, zio_ZipOpenEntry(zip));
    try expectEqual(-102, zio_ZipGetPos(zip, &pos, &num)); // not while open
    var total: usize = 0;
    while (true) {
        const n = zio_ZipRead(zip, &buf, buf.len);
        try expect(n >= 0);
        if (n == 0) break;
        try expectEqualSlices(u8, save[total..][0..@intCast(n)], buf[0..@intCast(n)]);
        total += @intCast(n);
    }
    try expectEqual(save.len, total);
    try expectEqual(@as(c_long, @intCast(save.len)), zio_ZipTell(zip));
    try expectEqual(0, zio_ZipCloseEntry(zip));
    try expectEqual(-102, zio_ZipCloseEntry(zip));

    // damaged: the CRC
    const bad = try gpa.dupe(u8, zip_file);
    defer gpa.free(bad);
    bad[std.mem.indexOf(u8, bad, text.items).? + 7] ^= 1;
    try tmp.write("bad.bin", bad);
    const z2 = zio_ZipOpen(tmp.path("bad.bin")) orelse return error.CannotOpen;
    defer zio_ZipClose(z2);
    try expectEqual(0, zio_ZipOpenEntry(z2));
    while (zio_ZipRead(z2, &buf, buf.len) > 0) {}
    try expectEqual(-105, zio_ZipCloseEntry(z2)); // UNZ_CRCERROR

    try tmp.write("not.bin", "PK\x03\x04 but nothing after it");
    try expect(zio_ZipOpen(tmp.path("not.bin")) == null);
    try expect(zio_ZipOpen("no/such/archive.bin") == null);
}

test "C: the install's archives open by path" {
    var pb: [512]u8 = undefined;
    const p = std.fmt.bufPrintSentinel(&pb, "{s}/Resources/scripts.bin", .{options.game_dir}, 0) catch unreachable;
    const zip = zio_ZipOpen(p) orelse return error.SkipZigTest;
    defer zio_ZipClose(zip);
    var buf: [0x10000]u8 = undefined;
    var entries: usize = 0;
    while (true) {
        try expectEqual(0, zio_ZipOpenEntry(zip));
        while (true) {
            const n = zio_ZipRead(zip, &buf, buf.len);
            try expect(n >= 0);
            if (n == 0) break;
        }
        try expectEqual(0, zio_ZipCloseEntry(zip));
        entries += 1;
        if (zio_ZipNext(zip) != 0) break;
    }
    try expect(entries > 0);
}

test "C: a save received over the network inflates from memory" {
    const data = try saveLike(30_000);
    defer gpa.free(data);
    var m: MemFile = .{};
    defer m.deinit();
    try gzWriteAll(&m, data);
    const z = zio_MemOpen(m.data.items.ptr + 10, @intCast(m.data.items.len - 10)) orelse return error.CannotOpen;
    defer zio_MemClose(z);
    const buf = try gpa.alloc(u8, 40_000);
    defer gpa.free(buf);
    try expectEqual(30_000, zio_MemRead(z, buf.ptr, 40_000));
    try expectEqualSlices(u8, data, buf[0..30_000]);
}
