const std = @import("std");
const zio = @import("game").zio;

const gpa = std.testing.allocator;
const expect = std.testing.expect;
const expectEqual = std.testing.expectEqual;
const expectEqualSlices = std.testing.expectEqualSlices;
const expectError = std.testing.expectError;

const MemFile = struct {
    data: std.ArrayList(u8) = .empty,
    max_read: usize = std.math.maxInt(usize),
    fail_from: ?usize = null,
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

/// "hello, world\n" as a standard gzip file, not written by zio.
const hello_gz = "\x1f\x8b\x08\x00\x00\x00\x00\x00\x02\xff\xcb\x48\xcd\xc9\xc9\xd7\x51\x28\xcf\x2f\xca\x49\xe1\x02" ++
    "\x00\x53\x74\x24\xf4\x0d\x00\x00\x00";

/// zip_archive's entries, zipped by zlib, after a stub that its offsets do not count (as a self-extractor's).
const zip_entries = [_]struct { name: []const u8, data: []const u8 }{
    .{ .name = "a.txt", .data = "hello, world\n" }, // stored
    .{ .name = "dir/b.txt", .data = hello20 }, // deflated
    .{ .name = "empty", .data = "" }, // stored
};
const hello20 = blk: {
    var s: [13 * 20]u8 = undefined;
    for (0..20) |i| s[i * 13 ..][0..13].* = "hello, world\n".*;
    const final = s;
    break :blk &final;
};
const zip_dos_date: u32 = 0x5a21_6000; // 2025-01-01 12:00
const zip_archive = "stub before the archive" ++
    "\x50\x4b\x03\x04\x14\x00\x00\x00\x00\x00\x00\x60\x21\x5a\x53\x74\x24\xf4\x0d\x00\x00\x00\x0d\x00" ++
    "\x00\x00\x05\x00\x00\x00\x61\x2e\x74\x78\x74\x68\x65\x6c\x6c\x6f\x2c\x20\x77\x6f\x72\x6c\x64\x0a" ++
    "\x50\x4b\x03\x04\x14\x00\x00\x00\x08\x00\x00\x60\x21\x5a\xfd\x8a\x81\xf8\x12\x00\x00\x00\x04\x01" ++
    "\x00\x00\x09\x00\x00\x00\x64\x69\x72\x2f\x62\x2e\x74\x78\x74\xcb\x48\xcd\xc9\xc9\xd7\x51\x28\xcf" ++
    "\x2f\xca\x49\xe1\xca\x18\x99\x1c\x00\x50\x4b\x03\x04\x14\x00\x00\x00\x00\x00\x00\x60\x21\x5a\x00" ++
    "\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x05\x00\x00\x00\x65\x6d\x70\x74\x79\x50\x4b\x01\x02" ++
    "\x14\x00\x14\x00\x00\x00\x00\x00\x00\x60\x21\x5a\x53\x74\x24\xf4\x0d\x00\x00\x00\x0d\x00\x00\x00" ++
    "\x05\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x80\x01\x00\x00\x00\x00\x61\x2e\x74\x78\x74\x50" ++
    "\x4b\x01\x02\x14\x00\x14\x00\x00\x00\x08\x00\x00\x60\x21\x5a\xfd\x8a\x81\xf8\x12\x00\x00\x00\x04" ++
    "\x01\x00\x00\x09\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x80\x01\x30\x00\x00\x00\x64\x69\x72" ++
    "\x2f\x62\x2e\x74\x78\x74\x50\x4b\x01\x02\x14\x00\x14\x00\x00\x00\x00\x00\x00\x60\x21\x5a\x00\x00" ++
    "\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x05\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x80\x01" ++
    "\x69\x00\x00\x00\x65\x6d\x70\x74\x79\x50\x4b\x05\x06\x00\x00\x00\x00\x03\x00\x03\x00\x9d\x00\x00" ++
    "\x00\x8c\x00\x00\x00\x00\x00";

/// Compressible, and long enough to cross zio's 16K buffers and the 32K deflate window.
fn testData(len: usize) ![]u8 {
    const data = try gpa.alloc(u8, len);
    var prng: std.Random.DefaultPrng = .init(1);
    for (data, 0..) |*b, i| b.* = if (i % 4 == 0) prng.random().int(u8) else @truncate(i / 64);
    return data;
}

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
        // after an error, tell is null and the next read returns the error
        const tell = gz.tell() orelse {
            _ = try gz.read(buf);
            return error.WrongTell;
        };
        if (tell != out.items.len) return error.WrongTell;
    }
    try expectEqual(0, try gz.read(buf));
    closed = true;
    try gz.close();
    return out.toOwnedSlice(gpa);
}

const write_pieces = [_]usize{ 4, 1, 14, 2, 0x80, 4, 1000, 7, 0x4000, 3 };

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

test "gz: a gzip file zio did not write reads" {
    var m = try MemFile.of(hello_gz);
    defer m.deinit();
    m.max_read = 1;

    const gz = try zio.Gz.open(gpa, m.file(), .read);
    var buf: [20]u8 = undefined;
    try expectEqual(13, try gz.read(&buf));
    try expectEqualSlices(u8, "hello, world\n", buf[0..13]);
    try expectEqual(13, gz.tell());
    try expectEqual(0, try gz.read(&buf));
    try gz.close();
}

test "gz: what is written in pieces reads back the same, with seek and tell" {
    var m: MemFile = .{};
    defer m.deinit();
    const data = try testData(300_000);
    defer gpa.free(data);
    try gzWriteAll(&m, data);
    // data stored as it is would read back the same too
    try expectEqualSlices(u8, "\x1f\x8b", m.data.items[0..2]);
    try expect(m.data.items.len < data.len);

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
    try gz.seekTo(10);
    try expectEqual(100, try gz.read(&buf));
    try expectEqualSlices(u8, data[10..110], &buf);
    try expectEqual(110, gz.tell());
    try gz.seekTo(299_990);
    try expectEqual(10, try gz.read(&buf));
    try expectEqual(0, try gz.read(&buf));
    try expectError(error.SeekFailed, gz.seekTo(300_001));
}

test "gz: a file that is not gzip reads as it is, with seek and tell" {
    const data = try testData(100_000);
    defer gpa.free(data);
    var m = try MemFile.of("not gzip ");
    defer m.deinit();
    try m.data.appendSlice(gpa, data);
    const all = m.data.items;

    for ([_]usize{ 1, 14, 16384, 200_000 }) |chunk| {
        for ([_]usize{ std.math.maxInt(usize), 1000 }) |max_read| {
            m.max_read = max_read;
            const got = try gzReadAll(m.file(), chunk);
            defer gpa.free(got);
            try expectEqualSlices(u8, all, got);
        }
    }
    m.max_read = std.math.maxInt(usize);

    const gz = try zio.Gz.open(gpa, m.file(), .read);
    defer gz.close() catch {};
    var buf: [64]u8 = undefined;
    try expectEqual(14, try gz.read(buf[0..14]));
    try gz.seekTo(54_000);
    try expectEqual(54_000, gz.tell());
    try expectEqual(10, try gz.read(buf[0..10]));
    try expectEqualSlices(u8, all[54_000..][0..10], buf[0..10]);
    try gz.seekTo(0);
    try expectEqual(64, try gz.read(&buf));
    try expectEqualSlices(u8, all[0..64], &buf);
    try expectEqual(64, gz.tell());

    for ([_][]const u8{ "x", "" }) |short| {
        var s = try MemFile.of(short);
        defer s.deinit();
        const got = try gzReadAll(s.file(), 10);
        defer gpa.free(got);
        try expectEqualSlices(u8, short, got);
    }
}

test "gz: writing is forward only, a seek writes zeros" {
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

test "gz: an empty file written reads back empty" {
    var m: MemFile = .{};
    defer m.deinit();
    try gzWriteAll(&m, "");
    try expectEqualSlices(u8, "\x1f\x8b", m.data.items[0..2]);
    const got = try gzReadAll(m.file(), 100);
    defer gpa.free(got);
    try expectEqual(0, got.len);
}

test "gz: damaged data fails to read, it does not crash or hang" {
    var m: MemFile = .{};
    defer m.deinit();
    const data = try testData(100_000);
    defer gpa.free(data);
    try gzWriteAll(&m, data);
    const file = m.data.items;

    // not cut in the trailing length: the data is all there and its CRC checked, so it reads whole
    for ([_]usize{ 5, 12, file.len / 2, file.len - 9, file.len - 6 }) |cut| {
        var c = try MemFile.of(file[0..cut]);
        defer c.deinit();
        if (gzReadAll(c.file(), 0x80)) |got| {
            defer gpa.free(got);
            try expect(got.len < data.len);
        } else |_| {}
    }
    var bad = try MemFile.of(file);
    defer bad.deinit();
    bad.data.items[file.len - 6] ^= 0x40;
    try expectError(error.ReadFailed, gzReadAll(bad.file(), 0x80));
}

test "gz: a read error of the file is reported" {
    var m: MemFile = .{};
    defer m.deinit();
    const data = try testData(100_000);
    defer gpa.free(data);
    try gzWriteAll(&m, data);

    m.fail_from = m.data.items.len / 2;
    try expectError(error.ReadFailed, gzReadAll(m.file(), 0x80));
    m.fail_from = 0;
    try expectError(error.ReadFailed, zio.Gz.open(gpa, m.file(), .read));
}

test "gz: a write error of the file is reported, by a write or the close" {
    var m: MemFile = .{ .write_limit = 1000 };
    defer m.deinit();
    const data = try testData(300_000);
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

test "mem: deflate data in memory inflates" {
    // a gzip file after its 10-byte header, as ls_ReceiveGame passes it
    {
        const z = try zio.Mem.open(gpa, hello_gz[10..]);
        defer z.close();
        var buf: [20]u8 = undefined;
        try expectEqual(13, z.read(&buf));
        try expectEqualSlices(u8, "hello, world\n", buf[0..13]);
    }
    var m: MemFile = .{};
    defer m.deinit();
    const data = try testData(250_000);
    defer gpa.free(data);
    try gzWriteAll(&m, data);
    for ([_]usize{ 4, 0x80, 0x10000 }) |chunk| {
        const z = try zio.Mem.open(gpa, m.data.items[10..]);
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

fn zipReadAll(zip: *zio.Zip) ![]u8 {
    var out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(gpa);
    var buf: [7]u8 = undefined;
    while (true) {
        const n = try zip.read(&buf);
        if (n == 0) break;
        try out.appendSlice(gpa, buf[0..n]);
        try expectEqual(@as(?u32, @intCast(out.items.len)), zip.tell());
    }
    return out.toOwnedSlice(gpa);
}

test "zip: an archive lists, finds each entry again by its position, and reads it" {
    var m = try MemFile.of(zip_archive);
    defer m.deinit();
    for ([_]usize{ std.math.maxInt(usize), 1 }) |max_read| {
        m.max_read = max_read;
        const zip = try zio.Zip.open(gpa, m.file());
        defer zip.close();
        var name: [0x100]u8 = undefined;

        var pos: [zip_entries.len]zio.Zip.Pos = undefined;
        for (zip_entries, 0..) |e, i| {
            if (i > 0) try zip.next();
            try expectEqualSlices(u8, e.name, try zip.name(&name));
            try expectEqual(zio.Zip.Info{ .size = @intCast(e.data.len), .dos_date = zip_dos_date }, zip.current().?);
            pos[i] = zip.getPos().?;
        }
        try expectError(error.EndOfList, zip.next());

        var i: usize = zip_entries.len;
        while (i > 0) {
            i -= 1;
            const e = zip_entries[i];
            try zip.setPos(pos[i]);
            try expectEqualSlices(u8, e.name, try zip.name(&name));
            try zip.openEntry();
            const got = try zipReadAll(zip);
            defer gpa.free(got);
            try expectEqualSlices(u8, e.data, got);
            try zip.closeEntry();
        }

        try zip.setPos(pos[1]);
        try zip.openEntry();
        var buf: [5]u8 = undefined;
        try expectEqual(5, try zip.read(&buf));
        try zip.openEntry();
        try expectEqual(0, zip.tell());
        const got = try zipReadAll(zip);
        defer gpa.free(got);
        try expectEqualSlices(u8, zip_entries[1].data, got);
        try zip.closeEntry();
    }
}

test "zip: a wrong CRC is reported for an entry read to its end" {
    var m = try MemFile.of(zip_archive);
    defer m.deinit();
    m.data.items[std.mem.indexOf(u8, zip_archive, "hello, world\n").?] ^= 1; // a.txt
    const zip = try zio.Zip.open(gpa, m.file());
    defer zip.close();

    try zip.openEntry();
    var buf: [5]u8 = undefined;
    try expectEqual(5, try zip.read(&buf));
    try zip.closeEntry(); // as minizip: not checked before the end

    try zip.openEntry();
    const got = try zipReadAll(zip);
    defer gpa.free(got);
    try expectError(error.CrcMismatch, zip.closeEntry());
}

test "zip: a file that is not a zip, or cannot be read, does not open" {
    var m = try MemFile.of("PK\x03\x04 but nothing after it");
    defer m.deinit();
    try expectError(error.NotZip, zio.Zip.open(gpa, m.file()));

    var z = try MemFile.of(zip_archive);
    defer z.deinit();
    z.fail_from = 0;
    try expectError(error.ReadFailed, zio.Zip.open(gpa, z.file()));
}

test "out of memory: every allocation can fail, and nothing leaks" {
    var gz_file = try MemFile.of(hello_gz);
    defer gz_file.deinit();
    var zip_file = try MemFile.of(zip_archive);
    defer zip_file.deinit();

    try std.testing.checkAllAllocationFailures(gpa, struct {
        fn f(a: std.mem.Allocator, gzf: *MemFile, zipf: *MemFile) !void {
            var buf: [0x200]u8 = undefined;
            {
                const gz = try zio.Gz.open(a, gzf.file(), .read);
                defer gz.close() catch {};
                try expectEqual(13, try gz.read(&buf));
            }
            {
                var out: MemFile = .{};
                defer out.deinit();
                const gz = try zio.Gz.open(a, out.file(), .write);
                defer gz.close() catch {};
                try gz.write("hello, world\n");
            }
            {
                const zip = try zio.Zip.open(a, zipf.file());
                defer zip.close();
                try zip.next(); // the deflated entry
                try zip.openEntry();
                try expectEqual(zip_entries[1].data.len, try zip.read(&buf));
            }
            {
                const mem = try zio.Mem.open(a, hello_gz[10..]);
                defer mem.close();
                try expectEqual(13, mem.read(&buf));
            }
        }
    }.f, .{ &gz_file, &zip_file });
}

// include/zio.h, on handles opened with the Zig API: zio_*Open and zio_*Close are the file access by path.
extern fn zio_GzRead(gz: *zio.Gz, buf: [*]u8, len: c_uint) c_int;
extern fn zio_GzWrite(gz: *zio.Gz, buf: [*]const u8, len: c_uint) c_int;
extern fn zio_GzSeek(gz: *zio.Gz, offset: c_long, origin: c_int) c_long;
extern fn zio_GzTell(gz: *zio.Gz) c_long;
extern fn zio_ZipEntry(zip: *zio.Zip, name: [*]u8, namesize: c_uint, size: *c_ulong, date: *c_ulong) c_int;
extern fn zio_ZipNext(zip: *zio.Zip) c_int;
extern fn zio_ZipGetPos(zip: *zio.Zip, pos: *c_ulong, num: *c_ulong) c_int;
extern fn zio_ZipSetPos(zip: *zio.Zip, pos: c_ulong, num: c_ulong) c_int;
extern fn zio_ZipOpenEntry(zip: *zio.Zip) c_int;
extern fn zio_ZipRead(zip: *zio.Zip, buf: [*]u8, len: c_uint) c_int;
extern fn zio_ZipTell(zip: *zio.Zip) c_long;
extern fn zio_ZipCloseEntry(zip: *zio.Zip) c_int;
extern fn zio_MemOpen(buf: [*]const u8, size: c_uint) ?*zio.Mem;
extern fn zio_MemRead(mem: *zio.Mem, buf: [*]u8, len: c_uint) c_uint;
extern fn zio_MemClose(mem: *zio.Mem) void;

const SEEK_SET = 0;
const SEEK_CUR = 1;
const SEEK_END = 2;

test "C: gzip, written and read back, with seek, tell and gzio's codes" {
    var m: MemFile = .{};
    defer m.deinit();
    const data = try testData(100_000);
    defer gpa.free(data);

    const w = try zio.Gz.open(gpa, m.file(), .write);
    try expectEqual(-1, zio_GzRead(w, @constCast(data.ptr), 10));
    try expectEqual(40_000, zio_GzWrite(w, data.ptr, 40_000));
    try expectEqual(60_000, zio_GzWrite(w, data.ptr + 40_000, 60_000));
    try expectEqual(100_000, zio_GzTell(w));
    try w.close();

    const r = try zio.Gz.open(gpa, m.file(), .read);
    defer r.close() catch {};
    var buf: [100]u8 = undefined;
    try expectEqual(0, zio_GzWrite(r, &buf, 10));
    try expectEqual(50_000, zio_GzSeek(r, 50_000, SEEK_SET));
    try expectEqual(60_000, zio_GzSeek(r, 10_000, SEEK_CUR));
    try expectEqual(-1, zio_GzSeek(r, 0, SEEK_END));
    try expectEqual(100, zio_GzRead(r, &buf, 100));
    try expectEqualSlices(u8, data[60_000..][0..100], &buf);
    try expectEqual(60_100, zio_GzTell(r));
    try expectEqual(-1, zio_GzSeek(r, -1, SEEK_SET));
}

test "C: gzip, a wrong CRC fails with -1" {
    var m = try MemFile.of(hello_gz);
    defer m.deinit();
    m.data.items[m.data.items.len - 6] ^= 0x40;
    const gz = try zio.Gz.open(gpa, m.file(), .read);
    var buf: [100]u8 = undefined;
    try expectEqual(13, zio_GzRead(gz, &buf, 100));
    try expectEqual(-1, zio_GzTell(gz));
    try expectEqual(-1, zio_GzRead(gz, &buf, 100));
    if (gz.close()) |_| return error.TestExpectedError else |_| {}
}

test "C: zip, with minizip's codes" {
    var m = try MemFile.of(zip_archive);
    defer m.deinit();
    const zip = try zio.Zip.open(gpa, m.file());
    defer zip.close();
    const b = zip_entries[1];
    var name: [0x100]u8 = undefined;
    var size: c_ulong = undefined;
    var date: c_ulong = undefined;
    var pos: c_ulong = undefined;
    var num: c_ulong = undefined;
    try expectEqual(0, zio_ZipNext(zip));
    try expectEqual(0, zio_ZipEntry(zip, &name, name.len, &size, &date));
    try expectEqualSlices(u8, b.name, std.mem.sliceTo(&name, 0));
    try expectEqual(b.data.len, size);
    try expectEqual(zip_dos_date, date);
    try expectEqual(0, zio_ZipEntry(zip, &name, 5, &size, &date));
    try expectEqualSlices(u8, b.name[0..4], std.mem.sliceTo(&name, 0));
    try expectEqual(0, zio_ZipGetPos(zip, &pos, &num));
    try expectEqual(0, zio_ZipNext(zip));
    try expectEqual(-100, zio_ZipNext(zip)); // UNZ_END_OF_LIST_OF_FILE
    try expectEqual(-102, zio_ZipSetPos(zip, 0, 0)); // UNZ_PARAMERROR
    try expectEqual(0, zio_ZipSetPos(zip, pos, num));

    var buf: [0x100]u8 = undefined;
    try expectEqual(-102, zio_ZipRead(zip, &buf, buf.len));
    try expectEqual(-102, zio_ZipTell(zip));
    try expectEqual(0, zio_ZipOpenEntry(zip));
    try expectEqual(-102, zio_ZipGetPos(zip, &pos, &num));
    var total: usize = 0;
    while (true) {
        const n = zio_ZipRead(zip, &buf, 7);
        try expect(n >= 0);
        if (n == 0) break;
        try expectEqualSlices(u8, b.data[total..][0..@intCast(n)], buf[0..@intCast(n)]);
        total += @intCast(n);
    }
    try expectEqual(b.data.len, total);
    try expectEqual(@as(c_long, @intCast(b.data.len)), zio_ZipTell(zip));
    try expectEqual(0, zio_ZipCloseEntry(zip));
    try expectEqual(-102, zio_ZipCloseEntry(zip));

    var bad = try MemFile.of(zip_archive);
    defer bad.deinit();
    bad.data.items[std.mem.indexOf(u8, zip_archive, "hello, world\n").?] ^= 1; // a.txt
    const z2 = try zio.Zip.open(gpa, bad.file());
    defer z2.close();
    try expectEqual(0, zio_ZipOpenEntry(z2));
    while (zio_ZipRead(z2, &buf, buf.len) > 0) {}
    try expectEqual(-105, zio_ZipCloseEntry(z2)); // UNZ_CRCERROR
}

test "C: deflate data in memory inflates" {
    const z = zio_MemOpen(hello_gz[10..].ptr, hello_gz.len - 10) orelse return error.CannotOpen;
    defer zio_MemClose(z);
    var buf: [20]u8 = undefined;
    try expectEqual(13, zio_MemRead(z, &buf, buf.len));
    try expectEqualSlices(u8, "hello, world\n", buf[0..13]);
}
