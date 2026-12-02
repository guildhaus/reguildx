//! include/zio.h: zio.zig for the C half (vfs.c), and nothing else. It opens the game's files by path with
//! the C runtime's stdio (the paths are in the ANSI code page, which std.Io would read as WTF-8), allocates
//! with the C runtime's heap, and turns zio's errors into the codes the C half tests (gzio's -1, minizip's
//! UNZ_*). When vfs.c moves to Zig it calls zio.zig directly, and this file goes.

const std = @import("std");
const zio = @import("zio.zig");

const gpa = std.heap.c_allocator;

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

// ---- a C FILE as zio.File ---------------------------------------------------------------------------------------

fn stdioFile(f: *FILE) zio.File {
    return .{ .ptr = f, .vtable = &.{ .readAt = readAt, .write = write, .size = size } };
}

fn fileOf(file: zio.File) *FILE {
    return @ptrCast(@alignCast(file.ptr));
}

fn readAt(ptr: *anyopaque, offset: u32, buf: []u8) error{ReadFailed}!usize {
    const f: *FILE = @ptrCast(@alignCast(ptr));
    if (offset > std.math.maxInt(c_long) or fseek(f, @intCast(offset), SEEK_SET) != 0) return error.ReadFailed;
    const n = fread(buf.ptr, 1, buf.len, f);
    if (n < buf.len and ferror(f) != 0) return error.ReadFailed;
    return n;
}

fn write(ptr: *anyopaque, bytes: []const u8) error{WriteFailed}!void {
    const f: *FILE = @ptrCast(@alignCast(ptr));
    if (fwrite(bytes.ptr, 1, bytes.len, f) != bytes.len) return error.WriteFailed;
}

fn size(ptr: *anyopaque) error{ReadFailed}!u32 {
    const f: *FILE = @ptrCast(@alignCast(ptr));
    if (fseek(f, 0, SEEK_END) != 0) return error.ReadFailed;
    const n = ftell(f);
    return if (n < 0) error.ReadFailed else @intCast(n);
}

// ---- gzip files ---------------------------------------------------------------------------------------------

export fn zio_GzOpen(path: [*:0]const u8, mode: [*:0]const u8) callconv(.c) ?*zio.Gz {
    const m = std.mem.span(mode);
    const writing = std.mem.indexOfScalar(u8, m, 'w') != null;
    if (!writing and std.mem.indexOfScalar(u8, m, 'r') == null) return null;
    const f = fopen(path, if (writing) "wb" else "rb") orelse return null;
    return zio.Gz.open(gpa, stdioFile(f), if (writing) .write else .read) catch {
        _ = fclose(f);
        return null;
    };
}

export fn zio_GzRead(gz: *zio.Gz, buf: [*]u8, len: c_uint) callconv(.c) c_int {
    if (gz.mode() != .read) return -1;
    const n = gz.read(buf[0..len]) catch return -1;
    return @intCast(n);
}

export fn zio_GzWrite(gz: *zio.Gz, buf: [*]const u8, len: c_uint) callconv(.c) c_int {
    if (gz.mode() != .write) return 0;
    gz.write(buf[0..len]) catch return 0;
    return @intCast(len);
}

export fn zio_GzSeek(gz: *zio.Gz, offset: c_long, origin: c_int) callconv(.c) c_long {
    const pos = gz.tell() orelse return -1;
    const target: i64 = switch (origin) {
        SEEK_SET => offset,
        SEEK_CUR => @as(i64, pos) + offset,
        else => return -1,
    };
    if (target < 0 or target > std.math.maxInt(c_long)) return -1;
    gz.seekTo(@intCast(target)) catch return -1;
    return @intCast(target);
}

export fn zio_GzTell(gz: *zio.Gz) callconv(.c) c_long {
    return if (gz.tell()) |pos| @intCast(pos) else -1;
}

export fn zio_GzClose(gz: *zio.Gz) callconv(.c) c_int {
    const f = fileOf(gz.file);
    var ok = true;
    gz.close() catch {
        ok = false;
    };
    if (fclose(f) != 0) ok = false;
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

fn unzCode(err: anyerror) c_int {
    return switch (err) {
        error.EndOfList => UNZ_END_OF_LIST_OF_FILE,
        error.NoEntry, error.EntryOpen, error.NoEntryOpen => UNZ_PARAMERROR,
        error.NotZip, error.Unsupported => UNZ_BADZIPFILE,
        error.CrcMismatch => UNZ_CRCERROR,
        error.DataError => Z_DATA_ERROR,
        else => UNZ_ERRNO, // ReadFailed, OutOfMemory
    };
}

export fn zio_ZipOpen(path: [*:0]const u8) callconv(.c) ?*zio.Zip {
    const f = fopen(path, "rb") orelse return null;
    return zio.Zip.open(gpa, stdioFile(f)) catch {
        _ = fclose(f);
        return null;
    };
}

export fn zio_ZipEntry(zip: *zio.Zip, name: [*]u8, namesize: c_uint, size_out: *c_ulong, date: *c_ulong) callconv(.c) c_int {
    const info = zip.current() orelse return UNZ_PARAMERROR;
    if (namesize > 0) {
        const n = zip.name(name[0 .. namesize - 1]) catch |err| return unzCode(err);
        name[n.len] = 0;
    }
    size_out.* = info.size;
    date.* = info.dos_date;
    return 0;
}

export fn zio_ZipNext(zip: *zio.Zip) callconv(.c) c_int {
    zip.next() catch |err| return unzCode(err);
    return 0;
}

export fn zio_ZipGetPos(zip: *zio.Zip, pos: *c_ulong, num: *c_ulong) callconv(.c) c_int {
    const p = zip.getPos() orelse {
        pos.* = 0;
        num.* = 0;
        return UNZ_PARAMERROR;
    };
    pos.* = p.pos;
    num.* = p.num;
    return 0;
}

export fn zio_ZipSetPos(zip: *zio.Zip, pos: c_ulong, num: c_ulong) callconv(.c) c_int {
    if (pos == 0) return UNZ_PARAMERROR; // as minizip: 0 is no position
    zip.setPos(.{ .pos = @intCast(pos), .num = @intCast(num) }) catch |err| return unzCode(err);
    return 0;
}

export fn zio_ZipOpenEntry(zip: *zio.Zip) callconv(.c) c_int {
    zip.openEntry() catch |err| return unzCode(err);
    return 0;
}

export fn zio_ZipRead(zip: *zio.Zip, buf: [*]u8, len: c_uint) callconv(.c) c_int {
    const n = zip.read(buf[0..len]) catch |err| return unzCode(err);
    return @intCast(n);
}

export fn zio_ZipTell(zip: *zio.Zip) callconv(.c) c_long {
    return if (zip.tell()) |pos| @intCast(pos) else UNZ_PARAMERROR;
}

export fn zio_ZipCloseEntry(zip: *zio.Zip) callconv(.c) c_int {
    zip.closeEntry() catch |err| return unzCode(err);
    return 0;
}

export fn zio_ZipClose(zip: *zio.Zip) callconv(.c) void {
    const f = fileOf(zip.file);
    zip.close();
    _ = fclose(f);
}

// ---- in-memory inflate --------------------------------------------------------------------------------------

export fn zio_MemOpen(buf: [*]const u8, size_in: c_uint) callconv(.c) ?*zio.Mem {
    return zio.Mem.open(gpa, buf[0..size_in]) catch null;
}

export fn zio_MemRead(mem: *zio.Mem, buf: [*]u8, len: c_uint) callconv(.c) c_uint {
    return @intCast(mem.read(buf[0..len]));
}

export fn zio_MemClose(mem: *zio.Mem) callconv(.c) void {
    mem.close();
}
