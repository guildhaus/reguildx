//! zio (include/zio.h) on std.compress.flate: the compression the game uses, without zlib. Gzip files
//! (saves; any other file reads as it is), zip archives (Resources/*.bin) and an in-memory inflate (a save
//! received over the network). tests/zio_test.zig checks what the game relies on.
//!
//! Files go through the C runtime's stdio (fopen and friends), as with zlib: the game's paths are in the
//! ANSI code page, which std.Io would read as WTF-8.

const std = @import("std");
const flate = std.compress.flate;
const Reader = std.Io.Reader;
const Writer = std.Io.Writer;
const Crc32 = std.hash.Crc32;

const FILE = std.c.FILE;
const fopen = std.c.fopen;
const fclose = std.c.fclose;
const fread = std.c.fread;
const fwrite = std.c.fwrite;
extern "c" fn fseek(f: *FILE, offset: c_long, origin: c_int) c_int;
extern "c" fn ftell(f: *FILE) c_long;
extern "c" fn ferror(f: *FILE) c_int;

const SEEK_SET = 0;
const SEEK_CUR = 1;
const SEEK_END = 2;

const gpa = std.heap.c_allocator;

// ---- stdio as std.Io ----------------------------------------------------------------------------------------

/// A Reader over a C FILE, from its current position, for at most `left` bytes.
const FileIn = struct {
    file: *FILE,
    left: u32,
    reader: Reader,

    fn init(file: *FILE, buffer: []u8, left: u32) FileIn {
        return .{ .file = file, .left = left, .reader = .{
            .vtable = &.{ .stream = stream },
            .buffer = buffer,
            .seek = 0,
            .end = 0,
        } };
    }

    fn stream(r: *Reader, w: *Writer, limit: std.Io.Limit) Reader.StreamError!usize {
        const in: *FileIn = @alignCast(@fieldParentPtr("reader", r));
        if (in.left == 0) return error.EndOfStream;
        const dest = limit.slice(try w.writableSliceGreedy(1));
        const want = @min(dest.len, in.left);
        if (want == 0) return 0;
        const n = fread(dest.ptr, 1, want, in.file);
        if (n == 0) return if (ferror(in.file) != 0) error.ReadFailed else error.EndOfStream;
        in.left -= @intCast(n);
        w.advance(n);
        return n;
    }
};

/// A Writer into a C FILE.
const FileOut = struct {
    file: *FILE,
    writer: Writer,

    fn init(file: *FILE, buffer: []u8) FileOut {
        return .{ .file = file, .writer = .{ .vtable = &.{ .drain = drain }, .buffer = buffer } };
    }

    fn drain(w: *Writer, data: []const []const u8, splat: usize) Writer.Error!usize {
        const out: *FileOut = @alignCast(@fieldParentPtr("writer", w));
        try out.put(w.buffer[0..w.end]);
        w.end = 0;
        var n: usize = 0;
        for (data[0 .. data.len - 1]) |d| {
            try out.put(d);
            n += d.len;
        }
        const last = data[data.len - 1];
        for (0..splat) |_| try out.put(last);
        return n + last.len * splat;
    }

    fn put(out: *FileOut, bytes: []const u8) Writer.Error!void {
        if (bytes.len != 0 and fwrite(bytes.ptr, 1, bytes.len, out.file) != bytes.len) return error.WriteFailed;
    }
};

/// Reads up to buf.len bytes: fewer at the end of the stream, or on an error (then `failed` is set).
fn readInto(r: *Reader, buf: []u8, failed: *bool) usize {
    var i: usize = 0;
    while (i < buf.len) {
        if (r.bufferedLen() == 0) r.fillMore() catch |err| {
            if (err == error.ReadFailed) failed.* = true;
            break;
        };
        const b = r.buffered();
        const n = @min(b.len, buf.len - i);
        @memcpy(buf[i..][0..n], b[0..n]);
        r.toss(n);
        i += n;
    }
    return i;
}

// ---- gzip files ---------------------------------------------------------------------------------------------

/// zlib's gzip header (gzio.c): no flags, no time, OS 0x0b (Win32), as the original wrote its saves
const gz_header = [10]u8{ 0x1f, 0x8b, 8, 0, 0, 0, 0, 0, 0, 0x0b };

const ZIOGZ = struct {
    file: *FILE,
    /// the uncompressed position
    pos: u32 = 0,
    /// a read or write failed: every call fails from then on (as gzio's z_err)
    failed: bool = false,
    kind: union(enum) {
        /// read as it is (not gzip)
        plain,
        inflate: *Inflate,
        deflate: *Deflate,
    } = .plain,
    in: FileIn = undefined,
    in_buf: [0x4000]u8 = undefined,

    const Inflate = struct {
        window: [flate.max_window_len]u8,
        dec: flate.Decompress,
        /// of what was inflated, for the trailer (Decompress reads it, but does not check it)
        crc: Crc32,
        size: u32,

        fn init(inf: *Inflate, in: *Reader) void {
            inf.dec = .init(in, .gzip, &inf.window);
            inf.crc = .init();
            inf.size = 0;
        }
    };

    const Deflate = struct {
        out: FileOut,
        out_buf: [0x4000]u8,
        window: [flate.max_window_len]u8,
        comp: flate.Compress,
        crc: Crc32,
        size: u32,
    };

    /// Reads up to buf.len bytes of what the file holds: fewer at its end, or on an error (then `failed`).
    fn read(gz: *ZIOGZ, buf: []u8) usize {
        const n = switch (gz.kind) {
            .plain => readInto(&gz.in.reader, buf, &gz.failed),
            .inflate => |inf| n: {
                const n = readInto(&inf.dec.reader, buf, &gz.failed);
                inf.crc.update(buf[0..n]);
                inf.size +%= @intCast(n);
                if (n < buf.len and !gz.failed) { // the end: the trailer must match
                    const t = inf.dec.container_metadata.gzip;
                    if (t.crc != inf.crc.final() or t.count != inf.size) gz.failed = true;
                }
                break :n n;
            },
            .deflate => unreachable,
        };
        gz.pos +%= @intCast(n);
        return n;
    }

    /// Back to the start of a file read.
    fn rewind(gz: *ZIOGZ) bool {
        if (fseek(gz.file, 0, SEEK_SET) != 0) return false;
        gz.in = .init(gz.file, &gz.in_buf, std.math.maxInt(u32));
        if (gz.kind == .inflate) gz.kind.inflate.init(&gz.in.reader);
        gz.pos = 0;
        gz.failed = false;
        return true;
    }

    fn write(gz: *ZIOGZ, bytes: []const u8) bool {
        const d = gz.kind.deflate;
        d.comp.writer.writeAll(bytes) catch {
            gz.failed = true;
            return false;
        };
        d.crc.update(bytes);
        d.size +%= @truncate(bytes.len);
        gz.pos +%= @truncate(bytes.len);
        return true;
    }

    fn destroy(gz: *ZIOGZ) void {
        switch (gz.kind) {
            .plain => {},
            .inflate => |inf| gpa.destroy(inf),
            .deflate => |d| gpa.destroy(d),
        }
        gpa.destroy(gz);
    }
};

export fn zio_GzOpen(path: [*:0]const u8, mode: [*:0]const u8) callconv(.c) ?*ZIOGZ {
    const m = std.mem.span(mode);
    const writing = std.mem.indexOfScalar(u8, m, 'w') != null;
    if (!writing and std.mem.indexOfScalar(u8, m, 'r') == null) return null;
    const gz = gpa.create(ZIOGZ) catch return null;
    gz.* = .{ .file = fopen(path, if (writing) "wb" else "rb") orelse {
        gpa.destroy(gz);
        return null;
    } };
    gz.in = .init(gz.file, &gz.in_buf, std.math.maxInt(u32));
    if (writing) {
        const d = gpa.create(ZIOGZ.Deflate) catch return failOpen(gz);
        gz.kind = .{ .deflate = d };
        d.out = .init(gz.file, &d.out_buf);
        d.crc = .init();
        d.size = 0;
        d.out.writer.writeAll(&gz_header) catch return failOpen(gz);
        d.comp = flate.Compress.init(&d.out.writer, &d.window, .raw, .default) catch return failOpen(gz);
    } else {
        // gzip by its magic; anything else (a shorter file too) reads as it is
        const magic = gz.in.reader.peek(2) catch |err| switch (err) {
            error.EndOfStream => return gz,
            error.ReadFailed => return failOpen(gz),
        };
        if (magic[0] == gz_header[0] and magic[1] == gz_header[1]) {
            const inf = gpa.create(ZIOGZ.Inflate) catch return failOpen(gz);
            gz.kind = .{ .inflate = inf };
            inf.init(&gz.in.reader);
        }
    }
    return gz;
}

fn failOpen(gz: *ZIOGZ) ?*ZIOGZ {
    _ = fclose(gz.file);
    gz.destroy();
    return null;
}

export fn zio_GzRead(gz: *ZIOGZ, buf: [*]u8, len: c_uint) callconv(.c) c_int {
    if (gz.kind == .deflate or gz.failed) return -1;
    // as gzio: the read that meets an error returns what it got, the ones after it -1
    const n = gz.read(buf[0..len]);
    if (n == 0 and gz.failed) return -1;
    return @intCast(n);
}

export fn zio_GzWrite(gz: *ZIOGZ, buf: [*]const u8, len: c_uint) callconv(.c) c_int {
    if (gz.kind != .deflate or gz.failed) return 0;
    return if (gz.write(buf[0..len])) @intCast(len) else 0;
}

export fn zio_GzSeek(gz: *ZIOGZ, offset: c_long, origin: c_int) callconv(.c) c_long {
    if (gz.failed) return -1;
    const target: i64 = switch (origin) {
        SEEK_SET => offset,
        SEEK_CUR => @as(i64, gz.pos) + offset,
        else => return -1,
    };
    if (target < 0 or target > std.math.maxInt(c_long)) return -1;
    const to: u32 = @intCast(target);
    switch (gz.kind) {
        .deflate => { // forward only, with zeros
            if (to < gz.pos) return -1;
            const zeros: [0x1000]u8 = @splat(0);
            while (gz.pos < to) {
                if (!gz.write(zeros[0..@min(zeros.len, to - gz.pos)])) return -1;
            }
        },
        .plain => {
            if (fseek(gz.file, @intCast(to), SEEK_SET) != 0) return -1;
            gz.in = .init(gz.file, &gz.in_buf, std.math.maxInt(u32));
            gz.pos = to;
        },
        .inflate => { // backward starts over, then the bytes in between are inflated and dropped
            if (to < gz.pos and !gz.rewind()) return -1;
            var skip: [0x1000]u8 = undefined;
            while (gz.pos < to) {
                const want = @min(skip.len, to - gz.pos);
                if (gz.read(skip[0..want]) < want) return -1;
            }
        },
    }
    return @intCast(gz.pos);
}

export fn zio_GzTell(gz: *ZIOGZ) callconv(.c) c_long {
    return zio_GzSeek(gz, 0, SEEK_CUR);
}

export fn zio_GzClose(gz: *ZIOGZ) callconv(.c) c_int {
    var ok = !gz.failed;
    if (gz.kind == .deflate and ok) {
        const d = gz.kind.deflate;
        d.comp.finish() catch {
            ok = false;
        };
        if (ok) {
            d.out.writer.writeInt(u32, d.crc.final(), .little) catch {
                ok = false;
            };
            d.out.writer.writeInt(u32, d.size, .little) catch {
                ok = false;
            };
            d.out.writer.flush() catch {
                ok = false;
            };
        }
    }
    if (fclose(gz.file) != 0) ok = false;
    gz.destroy();
    return if (ok) 0 else -1;
}

// ---- zip archives -------------------------------------------------------------------------------------------

// minizip's error codes (unzip.h), which vfs.c only tests against 0
const UNZ_END_OF_LIST_OF_FILE: c_int = -100;
const UNZ_ERRNO: c_int = -1;
const UNZ_PARAMERROR: c_int = -102;
const UNZ_BADZIPFILE: c_int = -103;
const UNZ_CRCERROR: c_int = -105;
const Z_DATA_ERROR: c_int = -3;

const ZIOZIP = struct {
    file: *FILE,
    /// what is before the archive in the file (central directory offsets do not count it)
    base: u32,
    /// the central directory: where (without base) and how many entries
    cd_start: u32,
    count: u32,
    /// the current entry: its central record's position (without base) and index, and the record
    pos: u32,
    num: u32,
    ok: bool = false,
    cur: Central = undefined,
    /// the open entry, if any (the buffers stay for the next one)
    open: bool = false,
    entry: ?*Entry = null,

    const Central = struct {
        flags: u16,
        method: u16,
        dos_date: u32,
        crc: u32,
        csize: u32,
        usize: u32,
        name_len: u16,
        extra_len: u16,
        comment_len: u16,
        local: u32,
    };

    const Entry = struct {
        in: FileIn,
        in_buf: [0x4000]u8,
        window: [flate.max_window_len]u8,
        dec: flate.Decompress,
        deflated: bool,
        crc: Crc32,
        total: u32,
        failed: bool,
    };

    fn readAt(zip: *ZIOZIP, offset: u32, buf: []u8) bool {
        return fseek(zip.file, @bitCast(offset), SEEK_SET) == 0 and fread(buf.ptr, 1, buf.len, zip.file) == buf.len;
    }

    /// Reads the current entry's central record.
    fn readCurrent(zip: *ZIOZIP) c_int {
        zip.ok = false;
        var h: [46]u8 = undefined;
        if (!zip.readAt(zip.base +% zip.pos, &h)) return UNZ_ERRNO;
        if (!std.mem.eql(u8, h[0..4], "PK\x01\x02")) return UNZ_BADZIPFILE;
        const u16le = struct {
            fn f(b: []const u8, at: usize) u16 {
                return std.mem.readInt(u16, b[at..][0..2], .little);
            }
        }.f;
        const u32le = struct {
            fn f(b: []const u8, at: usize) u32 {
                return std.mem.readInt(u32, b[at..][0..4], .little);
            }
        }.f;
        zip.cur = .{
            .flags = u16le(&h, 8),
            .method = u16le(&h, 10),
            .dos_date = u32le(&h, 12),
            .crc = u32le(&h, 16),
            .csize = u32le(&h, 20),
            .usize = u32le(&h, 24),
            .name_len = u16le(&h, 28),
            .extra_len = u16le(&h, 30),
            .comment_len = u16le(&h, 32),
            .local = u32le(&h, 42),
        };
        zip.ok = true;
        return 0;
    }
};

export fn zio_ZipOpen(path: [*:0]const u8) callconv(.c) ?*ZIOZIP {
    const file = fopen(path, "rb") orelse return null;
    const zip = openZip(file) orelse {
        _ = fclose(file);
        return null;
    };
    return zip;
}

fn openZip(file: *FILE) ?*ZIOZIP {
    // the end of central directory record, in the last 64K + 22 bytes (it ends with a comment of up to 64K)
    if (fseek(file, 0, SEEK_END) != 0) return null;
    const size: u32 = @bitCast(ftell(file));
    if (size < 22 or size > std.math.maxInt(c_long)) return null;
    const tail_len = @min(size, 0xffff + 22);
    const tail = gpa.alloc(u8, tail_len) catch return null;
    defer gpa.free(tail);
    if (fseek(file, @intCast(size - tail_len), SEEK_SET) != 0 or fread(tail.ptr, 1, tail_len, file) != tail_len) return null;
    var i = tail_len - 22;
    const end = while (true) : (i -= 1) {
        if (std.mem.eql(u8, tail[i..][0..4], "PK\x05\x06")) break tail[i..][0..22];
        if (i == 0) return null;
    };
    const end_pos = size - tail_len + @as(u32, @intCast(i));
    const disk = std.mem.readInt(u16, end[4..6], .little);
    const cd_disk = std.mem.readInt(u16, end[6..8], .little);
    const on_disk = std.mem.readInt(u16, end[8..10], .little);
    const count = std.mem.readInt(u16, end[10..12], .little);
    const cd_size = std.mem.readInt(u32, end[12..16], .little);
    const cd_start = std.mem.readInt(u32, end[16..20], .little);
    if (disk != 0 or cd_disk != 0 or on_disk != count) return null; // one disk only
    if (@as(u64, cd_start) + cd_size > end_pos) return null;

    const zip = gpa.create(ZIOZIP) catch return null;
    zip.* = .{
        .file = file,
        .base = end_pos - (cd_start + cd_size),
        .cd_start = cd_start,
        .count = count,
        .pos = cd_start,
        .num = 0,
    };
    if (count > 0) _ = zip.readCurrent(); // the first entry
    return zip;
}

export fn zio_ZipEntry(zip: *ZIOZIP, name: [*]u8, namesize: c_uint, size: *c_ulong, date: *c_ulong) callconv(.c) c_int {
    if (!zip.ok) return UNZ_PARAMERROR;
    if (namesize > 0) {
        const n = @min(zip.cur.name_len, namesize - 1);
        if (!zip.readAt(zip.base +% zip.pos +% 46, name[0..n])) return UNZ_ERRNO;
        name[n] = 0;
    }
    size.* = zip.cur.usize;
    date.* = zip.cur.dos_date;
    return 0;
}

export fn zio_ZipNext(zip: *ZIOZIP) callconv(.c) c_int {
    if (!zip.ok or zip.num + 1 >= zip.count) return UNZ_END_OF_LIST_OF_FILE;
    zip.pos +%= 46 + @as(u32, zip.cur.name_len) + zip.cur.extra_len + zip.cur.comment_len;
    zip.num += 1;
    return zip.readCurrent();
}

export fn zio_ZipGetPos(zip: *ZIOZIP, pos: *c_ulong, num: *c_ulong) callconv(.c) c_int {
    pos.* = 0;
    num.* = 0;
    if (!zip.ok or zip.open) return UNZ_PARAMERROR;
    pos.* = zip.pos;
    num.* = zip.num;
    return 0;
}

export fn zio_ZipSetPos(zip: *ZIOZIP, pos: c_ulong, num: c_ulong) callconv(.c) c_int {
    if (pos == 0 or zip.open) return UNZ_PARAMERROR;
    zip.pos = @intCast(pos);
    zip.num = @intCast(num);
    return zip.readCurrent();
}

export fn zio_ZipOpenEntry(zip: *ZIOZIP) callconv(.c) c_int {
    if (!zip.ok) return UNZ_PARAMERROR;
    if (zip.open) _ = zio_ZipCloseEntry(zip);
    const c = zip.cur;
    if (c.method != 0 and c.method != 8) return UNZ_BADZIPFILE;
    if (c.flags & 1 != 0) return UNZ_BADZIPFILE; // encrypted
    var h: [30]u8 = undefined;
    if (!zip.readAt(zip.base +% c.local, &h)) return UNZ_ERRNO;
    if (!std.mem.eql(u8, h[0..4], "PK\x03\x04")) return UNZ_BADZIPFILE;
    const data = zip.base +% c.local +% 30 +% std.mem.readInt(u16, h[26..28], .little) +% std.mem.readInt(u16, h[28..30], .little);
    if (fseek(zip.file, @bitCast(data), SEEK_SET) != 0) return UNZ_ERRNO;

    const e = zip.entry orelse blk: {
        const e = gpa.create(ZIOZIP.Entry) catch return UNZ_ERRNO;
        zip.entry = e;
        break :blk e;
    };
    e.in = .init(zip.file, &e.in_buf, c.csize);
    e.deflated = c.method == 8;
    if (e.deflated) e.dec = .init(&e.in.reader, .raw, &e.window);
    e.crc = .init();
    e.total = 0;
    e.failed = false;
    zip.open = true;
    return 0;
}

export fn zio_ZipRead(zip: *ZIOZIP, buf: [*]u8, len: c_uint) callconv(.c) c_int {
    if (!zip.open) return UNZ_PARAMERROR;
    const e = zip.entry.?;
    if (e.failed) return Z_DATA_ERROR;
    const want = @min(len, zip.cur.usize - e.total);
    if (want == 0) return 0;
    const out = buf[0..want];
    const n = readInto(if (e.deflated) &e.dec.reader else &e.in.reader, out, &e.failed);
    if (n < want) { // damaged, or the archive ends early
        e.failed = true;
        return Z_DATA_ERROR;
    }
    e.crc.update(out);
    e.total += @intCast(n);
    return @intCast(n);
}

export fn zio_ZipTell(zip: *ZIOZIP) callconv(.c) c_long {
    if (!zip.open) return UNZ_PARAMERROR;
    return @intCast(zip.entry.?.total);
}

export fn zio_ZipCloseEntry(zip: *ZIOZIP) callconv(.c) c_int {
    if (!zip.open) return UNZ_PARAMERROR;
    zip.open = false;
    const e = zip.entry.?;
    // as minizip: the CRC is checked only for an entry read to its end
    if (e.total == zip.cur.usize and e.crc.final() != zip.cur.crc) return UNZ_CRCERROR;
    return 0;
}

export fn zio_ZipClose(zip: *ZIOZIP) callconv(.c) void {
    _ = fclose(zip.file);
    if (zip.entry) |e| gpa.destroy(e);
    gpa.destroy(zip);
}

// ---- in-memory inflate --------------------------------------------------------------------------------------

const ZIOMEM = struct {
    in: Reader,
    window: [flate.max_window_len]u8,
    dec: flate.Decompress,
    failed: bool,
};

export fn zio_MemOpen(buf: [*]const u8, size: c_uint) callconv(.c) ?*ZIOMEM {
    const m = gpa.create(ZIOMEM) catch return null;
    m.in = .fixed(buf[0..size]);
    m.dec = .init(&m.in, .raw, &m.window);
    m.failed = false;
    return m;
}

export fn zio_MemRead(mem: *ZIOMEM, buf: [*]u8, len: c_uint) callconv(.c) c_uint {
    if (mem.failed) return 0;
    return @intCast(readInto(&mem.dec.reader, buf[0..len], &mem.failed));
}

export fn zio_MemClose(mem: *ZIOMEM) callconv(.c) void {
    gpa.destroy(mem);
}
