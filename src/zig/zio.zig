//! zio on std.compress.flate: the compression the game uses, without zlib. Gzip files (saves; any other file
//! reads as it is), zip archives (Resources/*.bin) and an in-memory inflate (a save received over the
//! network).
//!
//! This is the Zig side: it takes an Allocator and a File (what zio needs of a file: read at an offset, write,
//! size) from its caller, and opens nothing itself. The C side, include/zio.h, is zio_c.zig: it opens the
//! game's files by path and picks the allocator. tests/zio_test.zig checks both.

const std = @import("std");
const Allocator = std.mem.Allocator;
const flate = std.compress.flate;
const Reader = std.Io.Reader;
const Writer = std.Io.Writer;
const Crc32 = std.hash.Crc32;

// ---- File -----------------------------------------------------------------------------------------------------

/// A file as zio needs it, from whoever opened it (as std.mem.Allocator: a pointer and its functions).
/// Offsets and sizes are 32-bit: zip archives without zip64, and the game's files are far smaller.
pub const File = struct {
    ptr: *anyopaque,
    vtable: *const VTable,

    pub const VTable = struct {
        /// Up to buf.len bytes at offset: how many, 0 at the end.
        readAt: *const fn (ptr: *anyopaque, offset: u32, buf: []u8) error{ReadFailed}!usize,
        /// Appends all of bytes (a file written is written from its start).
        write: *const fn (ptr: *anyopaque, bytes: []const u8) error{WriteFailed}!void,
        size: *const fn (ptr: *anyopaque) error{ReadFailed}!u32,
    };

    pub fn readAt(f: File, offset: u32, buf: []u8) error{ReadFailed}!usize {
        return f.vtable.readAt(f.ptr, offset, buf);
    }

    /// All of buf, from offset: error.ReadFailed also when the file ends first.
    pub fn readAll(f: File, offset: u32, buf: []u8) error{ReadFailed}!void {
        var i: usize = 0;
        while (i < buf.len) {
            const n = try f.readAt(offset +% @as(u32, @intCast(i)), buf[i..]);
            if (n == 0) return error.ReadFailed;
            i += n;
        }
    }

    pub fn write(f: File, bytes: []const u8) error{WriteFailed}!void {
        return f.vtable.write(f.ptr, bytes);
    }

    pub fn size(f: File) error{ReadFailed}!u32 {
        return f.vtable.size(f.ptr);
    }
};

/// A Reader over a File, from `offset`, for at most `left` bytes.
const FileIn = struct {
    file: File,
    offset: u32,
    left: u32,
    reader: Reader,

    fn init(file: File, buffer: []u8, offset: u32, left: u32) FileIn {
        return .{ .file = file, .offset = offset, .left = left, .reader = .{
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
        const n = try in.file.readAt(in.offset, dest[0..want]);
        if (n == 0) return error.EndOfStream;
        in.offset +%= @intCast(n);
        in.left -= @intCast(n);
        w.advance(n);
        return n;
    }
};

/// A Writer into a File.
const FileOut = struct {
    file: File,
    writer: Writer,

    fn init(file: File, buffer: []u8) FileOut {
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
        if (bytes.len != 0) try out.file.write(bytes);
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

/// A gzip file, read or written. Read, a file that is not gzip reads as it is. As zlib's gzio, a failure
/// sticks: every call after it fails too.
pub const Gz = struct {
    gpa: Allocator,
    file: File,
    /// the uncompressed position
    pos: u32 = 0,
    failed: bool = false,
    kind: union(enum) {
        /// read as it is (not gzip)
        plain,
        inflate: *Inflate,
        deflate: *Deflate,
    } = .plain,
    in: FileIn = undefined,
    in_buf: [0x4000]u8 = undefined,

    pub const Mode = enum { read, write };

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

    /// Reads (a file that is not gzip as it is), or writes from the file's start.
    pub fn open(gpa: Allocator, file: File, how: Mode) error{ OutOfMemory, ReadFailed, WriteFailed }!*Gz {
        const gz = try gpa.create(Gz);
        gz.* = .{ .gpa = gpa, .file = file };
        errdefer gz.destroy();
        gz.in = .init(file, &gz.in_buf, 0, std.math.maxInt(u32));
        switch (how) {
            .write => {
                const d = try gpa.create(Deflate);
                gz.kind = .{ .deflate = d };
                d.out = .init(file, &d.out_buf);
                d.crc = .init();
                d.size = 0;
                try d.out.writer.writeAll(&gz_header);
                d.comp = try flate.Compress.init(&d.out.writer, &d.window, .raw, .default);
            },
            .read => {
                // gzip by its magic; anything else (a shorter file too) reads as it is
                const magic = gz.in.reader.peek(2) catch |err| switch (err) {
                    error.EndOfStream => return gz,
                    error.ReadFailed => return error.ReadFailed,
                };
                if (magic[0] == gz_header[0] and magic[1] == gz_header[1]) {
                    const inf = try gpa.create(Inflate);
                    gz.kind = .{ .inflate = inf };
                    inf.init(&gz.in.reader);
                }
            },
        }
        return gz;
    }

    pub fn mode(gz: *const Gz) Mode {
        return if (gz.kind == .deflate) .write else .read;
    }

    /// Reads up to buf.len bytes: how many, 0 at the end. As gzio, the read that meets an error returns what
    /// it got (it may be fewer than buf.len before the end), and the error comes with the next one.
    pub fn read(gz: *Gz, buf: []u8) error{ReadFailed}!usize {
        std.debug.assert(gz.mode() == .read);
        if (gz.failed) return error.ReadFailed;
        const n = gz.readSome(buf);
        if (n == 0 and gz.failed) return error.ReadFailed;
        return n;
    }

    pub fn write(gz: *Gz, bytes: []const u8) error{WriteFailed}!void {
        std.debug.assert(gz.mode() == .write);
        if (gz.failed) return error.WriteFailed;
        const d = gz.kind.deflate;
        d.comp.writer.writeAll(bytes) catch {
            gz.failed = true;
            return error.WriteFailed;
        };
        d.crc.update(bytes);
        d.size +%= @truncate(bytes.len);
        gz.pos +%= @truncate(bytes.len);
    }

    /// Moves to an uncompressed position. Reading: anywhere (a backward seek starts over), not past the end;
    /// writing: only forward (zeros are written).
    pub fn seekTo(gz: *Gz, to: u32) error{SeekFailed}!void {
        if (gz.failed) return error.SeekFailed;
        switch (gz.kind) {
            .deflate => {
                if (to < gz.pos) return error.SeekFailed;
                const zeros: [0x1000]u8 = @splat(0);
                while (gz.pos < to) gz.write(zeros[0..@min(zeros.len, to - gz.pos)]) catch return error.SeekFailed;
            },
            .plain => {
                gz.in = .init(gz.file, &gz.in_buf, to, std.math.maxInt(u32));
                gz.pos = to;
            },
            .inflate => { // backward starts over, then the bytes in between are inflated and dropped
                if (to < gz.pos) gz.rewind();
                var skip: [0x1000]u8 = undefined;
                while (gz.pos < to) {
                    const want = @min(skip.len, to - gz.pos);
                    if (gz.readSome(skip[0..want]) < want) return error.SeekFailed;
                }
            },
        }
    }

    /// The uncompressed position; null after a failure.
    pub fn tell(gz: *const Gz) ?u32 {
        return if (gz.failed) null else gz.pos;
    }

    /// Ends the file (a written one gets its trailer) and frees it, also when it fails: then an earlier call
    /// failed, or the end could not be written. The file under it is the caller's to close.
    pub fn close(gz: *Gz) error{ ReadFailed, WriteFailed }!void {
        defer gz.destroy();
        const m = gz.mode();
        if (!gz.failed and m == .write) gz.finish() catch {
            gz.failed = true;
        };
        if (gz.failed) return if (m == .write) error.WriteFailed else error.ReadFailed;
    }

    fn finish(gz: *Gz) Writer.Error!void {
        const d = gz.kind.deflate;
        try d.comp.finish();
        try d.out.writer.writeInt(u32, d.crc.final(), .little);
        try d.out.writer.writeInt(u32, d.size, .little);
        try d.out.writer.flush();
    }

    /// Reads up to buf.len bytes of what the file holds: fewer at its end, or on an error (then `failed`).
    fn readSome(gz: *Gz, buf: []u8) usize {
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
    fn rewind(gz: *Gz) void {
        gz.in = .init(gz.file, &gz.in_buf, 0, std.math.maxInt(u32));
        if (gz.kind == .inflate) gz.kind.inflate.init(&gz.in.reader);
        gz.pos = 0;
        gz.failed = false;
    }

    fn destroy(gz: *Gz) void {
        switch (gz.kind) {
            .plain => {},
            .inflate => |inf| gz.gpa.destroy(inf),
            .deflate => |d| gz.gpa.destroy(d),
        }
        gz.gpa.destroy(gz);
    }
};

// ---- zip archives -------------------------------------------------------------------------------------------

/// A zip archive (one disk, no zip64, stored or deflated entries), with a current entry, which can be opened
/// and read. As minizip's unzip, which the game's file system was written against.
pub const Zip = struct {
    gpa: Allocator,
    file: File,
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
    open_: bool = false,
    entry: ?*Entry = null,

    /// An entry's position in the archive, to make it current again without walking to it.
    pub const Pos = struct { pos: u32, num: u32 };

    /// The current entry.
    pub const Info = struct {
        size: u32,
        /// DOS date and time (date in the high half)
        dos_date: u32,
    };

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

    /// Opens an archive; its first entry is current.
    pub fn open(gpa: Allocator, file: File) error{ OutOfMemory, ReadFailed, NotZip }!*Zip {
        // the end of central directory record, in the last 64K + 22 bytes (it ends with a comment of up to 64K)
        const size = try file.size();
        if (size < 22) return error.NotZip;
        const tail_len = @min(size, 0xffff + 22);
        const tail = try gpa.alloc(u8, tail_len);
        defer gpa.free(tail);
        try file.readAll(size - tail_len, tail);
        var i = tail_len - 22;
        const end = while (true) : (i -= 1) {
            if (std.mem.eql(u8, tail[i..][0..4], "PK\x05\x06")) break tail[i..][0..22];
            if (i == 0) return error.NotZip;
        };
        const end_pos = size - tail_len + @as(u32, @intCast(i));
        const disk = std.mem.readInt(u16, end[4..6], .little);
        const cd_disk = std.mem.readInt(u16, end[6..8], .little);
        const on_disk = std.mem.readInt(u16, end[8..10], .little);
        const count = std.mem.readInt(u16, end[10..12], .little);
        const cd_size = std.mem.readInt(u32, end[12..16], .little);
        const cd_start = std.mem.readInt(u32, end[16..20], .little);
        if (disk != 0 or cd_disk != 0 or on_disk != count) return error.NotZip; // one disk only
        if (@as(u64, cd_start) + cd_size > end_pos) return error.NotZip;

        const zip = try gpa.create(Zip);
        zip.* = .{
            .gpa = gpa,
            .file = file,
            .base = end_pos - (cd_start + cd_size),
            .cd_start = cd_start,
            .count = count,
            .pos = cd_start,
            .num = 0,
        };
        if (count > 0) zip.readCurrent() catch {}; // the first entry; without it, current() is null
        return zip;
    }

    /// Closes the archive and its open entry. The file under it is the caller's to close.
    pub fn close(zip: *Zip) void {
        if (zip.entry) |e| zip.gpa.destroy(e);
        zip.gpa.destroy(zip);
    }

    /// The current entry, null when there is none (an empty archive, or its record could not be read).
    pub fn current(zip: *const Zip) ?Info {
        if (!zip.ok) return null;
        return .{ .size = zip.cur.usize, .dos_date = zip.cur.dos_date };
    }

    /// The current entry's name, cut to buf.len.
    pub fn name(zip: *Zip, buf: []u8) error{ NoEntry, ReadFailed }![]u8 {
        if (!zip.ok) return error.NoEntry;
        const n = @min(zip.cur.name_len, buf.len);
        try zip.file.readAll(zip.base +% zip.pos +% 46, buf[0..n]);
        return buf[0..n];
    }

    /// Makes the next entry current.
    pub fn next(zip: *Zip) error{ EndOfList, ReadFailed, NotZip }!void {
        if (!zip.ok or zip.num + 1 >= zip.count) return error.EndOfList;
        zip.pos +%= 46 + @as(u32, zip.cur.name_len) + zip.cur.extra_len + zip.cur.comment_len;
        zip.num += 1;
        try zip.readCurrent();
    }

    /// The current entry's position, for setPos; null without one, or while an entry is open.
    pub fn getPos(zip: *const Zip) ?Pos {
        if (!zip.ok or zip.open_) return null;
        return .{ .pos = zip.pos, .num = zip.num };
    }

    /// Makes the entry at a position from getPos current (not while an entry is open).
    pub fn setPos(zip: *Zip, p: Pos) error{ EntryOpen, ReadFailed, NotZip }!void {
        if (zip.open_) return error.EntryOpen;
        zip.pos = p.pos;
        zip.num = p.num;
        try zip.readCurrent();
    }

    /// Opens the current entry for reading, from its start (an entry already open is closed first).
    pub fn openEntry(zip: *Zip) error{ NoEntry, Unsupported, NotZip, ReadFailed, OutOfMemory }!void {
        if (!zip.ok) return error.NoEntry;
        if (zip.open_) zip.closeEntry() catch {};
        const c = zip.cur;
        if (c.method != 0 and c.method != 8) return error.Unsupported;
        if (c.flags & 1 != 0) return error.Unsupported; // encrypted
        var h: [30]u8 = undefined;
        try zip.file.readAll(zip.base +% c.local, &h);
        if (!std.mem.eql(u8, h[0..4], "PK\x03\x04")) return error.NotZip;
        const data = zip.base +% c.local +% 30 +% std.mem.readInt(u16, h[26..28], .little) +% std.mem.readInt(u16, h[28..30], .little);

        const e = zip.entry orelse e: {
            const e = try zip.gpa.create(Entry);
            zip.entry = e;
            break :e e;
        };
        e.in = .init(zip.file, &e.in_buf, data, c.csize);
        e.deflated = c.method == 8;
        if (e.deflated) e.dec = .init(&e.in.reader, .raw, &e.window);
        e.crc = .init();
        e.total = 0;
        e.failed = false;
        zip.open_ = true;
    }

    /// Reads up to buf.len bytes of the open entry: how many, 0 at its end. Damaged data, or an archive that
    /// ends early or cannot be read: error.DataError, from then on.
    pub fn read(zip: *Zip, buf: []u8) error{ NoEntryOpen, DataError }!usize {
        if (!zip.open_) return error.NoEntryOpen;
        const e = zip.entry.?;
        if (e.failed) return error.DataError;
        const want = @min(buf.len, zip.cur.usize - e.total);
        if (want == 0) return 0;
        const out = buf[0..want];
        const n = readInto(if (e.deflated) &e.dec.reader else &e.in.reader, out, &e.failed);
        if (n < want) {
            e.failed = true;
            return error.DataError;
        }
        e.crc.update(out);
        e.total += @intCast(n);
        return n;
    }

    /// The position in the open entry; null without one.
    pub fn tell(zip: *const Zip) ?u32 {
        return if (zip.open_) zip.entry.?.total else null;
    }

    /// Closes the open entry. As minizip, the CRC is checked only for an entry read to its end.
    pub fn closeEntry(zip: *Zip) error{ NoEntryOpen, CrcMismatch }!void {
        if (!zip.open_) return error.NoEntryOpen;
        zip.open_ = false;
        const e = zip.entry.?;
        if (e.total == zip.cur.usize and e.crc.final() != zip.cur.crc) return error.CrcMismatch;
    }

    /// Reads the current entry's central record.
    fn readCurrent(zip: *Zip) error{ ReadFailed, NotZip }!void {
        zip.ok = false;
        var h: [46]u8 = undefined;
        try zip.file.readAll(zip.base +% zip.pos, &h);
        if (!std.mem.eql(u8, h[0..4], "PK\x01\x02")) return error.NotZip;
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
    }
};

// ---- in-memory inflate --------------------------------------------------------------------------------------

/// An inflate stream over raw deflate data in memory, which must stay until close.
pub const Mem = struct {
    gpa: Allocator,
    in: Reader,
    window: [flate.max_window_len]u8,
    dec: flate.Decompress,
    failed: bool,

    pub fn open(gpa: Allocator, data: []const u8) error{OutOfMemory}!*Mem {
        const m = try gpa.create(Mem);
        m.gpa = gpa;
        m.in = .fixed(data);
        m.dec = .init(&m.in, .raw, &m.window);
        m.failed = false;
        return m;
    }

    /// Inflates up to buf.len bytes: how many (fewer at the end of the data, or on damaged data).
    pub fn read(m: *Mem, buf: []u8) usize {
        if (m.failed) return 0;
        return readInto(&m.dec.reader, buf, &m.failed);
    }

    pub fn close(m: *Mem) void {
        m.gpa.destroy(m);
    }
};
