//! include/vfs.h: vfs.zig for the C half, as the original's interface (0x42eca0..0x4315c0). One Vfs for the
//! game, its root in vfs_Root; the C conventions live here: mode strings ("rbn"), fread/fwrite counting items for
//! plain stdio files and bytes otherwise, (unsigned)-1 and minizip's codes for failures, strcpy into the
//! caller's buffer, the original's vfs_fgets, and the messages the original showed (err_Message). When the C
//! callers move to Zig they use vfs.zig, and this file goes.

const std = @import("std");
const builtin = @import("builtin");
const vfs = @import("vfs.zig");
const zio = @import("zio.zig");
const Dir = vfs.Dir;
const Entry = vfs.Entry;
const File = vfs.File;

/// The tests check for leaks.
const gpa: std.mem.Allocator = if (builtin.is_test) std.testing.allocator else std.heap.c_allocator;

/// The game's tree and open files.
var state: vfs.Vfs = .{ .gpa = gpa };
/// vfs_OpenCount (0x63340c): opened minus closed since vfs_Init, for vfs_Exit's warning.
var open_count: c_int = 0;

/// 0x6333fc: the root of the tree, named with its upper-cased path; the C half passes it everywhere.
export var vfs_Root: ?*Dir = null;

/// 0x431490: builds the tree from root (unk: ignore case, 0 from the game). 1 when the root could be read. A
/// tree from an earlier call is left as it is (the original's too): its directories stay valid.
export fn vfs_Init(root: ?[*:0]const u8, unk: c_char) callconv(.c) c_char {
    return vfs_InitBase(root, null, unk);
}

/// Ours: vfs_Init with a base below the root (vfs.zig), 0 for none.
export fn vfs_InitBase(root: ?[*:0]const u8, base: ?[*:0]const u8, unk: c_char) callconv(.c) c_char {
    open_count = 0;
    state.ignore_case = unk != 0;
    state.root = null;
    vfs_Root = null;
    // (the original formatted the root and the current directory into a message it never showed)
    state.load(std.mem.span(root orelse return 0), if (base) |p| std.mem.span(p) else null) catch {};
    vfs_Root = state.root;
    return @intFromBool(vfs_Root != null);
}

/// 0x431510: frees the tree, warns when warn is set and files are still open, and closes them.
export fn vfs_Exit(warn: c_char) callconv(.c) void {
    if (open_count != 0 and warn != 0) report("{d} vfs_file(s) were left open!", .{open_count});
    state.deinit();
    state = .{ .gpa = gpa };
    vfs_Root = null;
    open_count = 0;
}

/// 0x42ed10, '\\' -> '/'.
export fn vfs_ToSlashes(path: ?[*:0]u8) callconv(.c) void {
    if (path) |p| std.mem.replaceScalar(u8, std.mem.span(p), '\\', '/');
}

/// 0x42f7e0: the directory at path below d (upper-cased, '/' only); d for "", 0 when one is missing.
export fn vfs_FindDir(path: ?[*:0]const u8, d: ?*Dir) callconv(.c) ?*Dir {
    return state.findDir(std.mem.span(path orelse return null), d);
}

/// 0x42f8f0: the file at path below d; *found gets its directory.
export fn vfs_FindFile(path: ?[*:0]const u8, d: ?*Dir, found: ?*?*Dir) callconv(.c) ?*Entry {
    const f = state.findIn(std.mem.span(path orelse return null), d) orelse return null;
    if (found) |out| out.* = f.dir;
    return f.entry;
}

/// As strcpy: out must hold it.
fn copyOut(p: vfs.Path, out: [*]u8) [*:0]u8 {
    const n = p.len();
    return (p.bufPrintZ(out[0 .. n + 1]) catch unreachable).ptr;
}

/// 0x42fbf0: the path of d relative to stop, with its trailing '/' (the root's path in front when stop is 0).
export fn vfs_DirPath(d: ?*Dir, stop: ?*Dir, out: [*]u8) callconv(.c) ?[*:0]u8 {
    return copyOut(vfs.dirPath(d orelse return null, stop), out);
}

/// 0x42fca0: the path of the file name (looked up below d) relative to stop, 0 when it is not found.
export fn vfs_GetPath(name: ?[*:0]const u8, d: ?*Dir, stop: ?*Dir, out: [*]u8) callconv(.c) ?[*:0]u8 {
    const f = state.findIn(std.mem.span(name orelse return null), d) orelse return null;
    return copyOut(vfs.entryPath(f, stop), out);
}

/// Ours: how many files d has (0 for a directory added after the tree was built).
export fn vfs_DirCount(d: ?*Dir) callconv(.c) c_int {
    return @intCast((d orelse return 0).files().len);
}

/// Ours: the name of d's file i, in name order (strcmp of the upper-cased names), 0 past the end.
export fn vfs_DirName(d: ?*Dir, i: c_int) callconv(.c) ?[*:0]const u8 {
    const files = (d orelse return null).files();
    if (i < 0 or i >= files.len) return null;
    return files[@intCast(i)].name.ptr;
}

/// 0x430470: opens a file of the tree. mode: R read (default), W write, B binary (default), T text, Z gzip
/// (default), N plain. A file in an archive reads only in binary mode (else a message); writing a file the
/// tree cannot take gives a message too (vfs.Vfs.openIn).
export fn vfs_Tfopen(name: ?[*:0]const u8, mode: ?[*:0]const u8, dir: ?*Dir) callconv(.c) ?*File {
    const n = std.mem.span(name orelse return null);
    const flags = std.mem.span(mode orelse return null);
    const d = dir orelse return null;
    if (n.len == 0) return null;
    var o: vfs.Vfs.OpenOptions = .{};
    for (flags) |c| switch (std.ascii.toUpper(c)) {
        'B' => o.binary = true,
        'N' => o.gzip = false,
        'R' => o.write = false,
        'T' => o.binary = false,
        'W' => o.write = true,
        'Z' => o.gzip = true,
        else => {},
    };
    const f = state.openIn(n, o, d) catch |err| {
        switch (err) {
            error.TextModeInArchive => report("Unsupported Read-Mode in vfs:Open (textfile inside zip)", .{}),
            error.NotInTree => report("vfs_Tfopen: Could write to \"{s}\"!!", .{n}),
            // (the original formatted a "Could not find" message for a file read, and never showed it)
            error.NotFound, error.CannotOpen, error.CannotCreateDirectory, error.OutOfMemory => {},
        }
        return null;
    };
    open_count += 1;
    return f;
}

/// The port's: `size` bytes of `data` as a gzip image in a malloc'd buffer of *out bytes (the resync's upload,
/// include/desync.h), which a memory file reads back (vfs_MemOpen detects it); null without memory.
export fn vfs_Gzip(data: ?[*]const u8, size: c_uint, out: *c_uint) callconv(.c) ?[*]u8 {
    out.* = 0;
    const d = data orelse return null;
    var sink: GrowSink = .{};
    defer sink.bytes.deinit(gpa);
    const file: zio.File = .{ .ptr = &sink, .vtable = &GrowSink.vtable };
    const gz = zio.Gz.open(gpa, file, .write) catch return null;
    gz.write(d[0..size]) catch {
        gz.close() catch {};
        return null;
    };
    gz.close() catch return null;
    const n = sink.bytes.items.len;
    const buf: [*]u8 = @ptrCast(std.c.malloc(@max(n, 1)) orelse return null);
    @memcpy(buf[0..n], sink.bytes.items);
    out.* = @intCast(n);
    return buf;
}

/// a write-only zio.File that grows in memory
const GrowSink = struct {
    bytes: std.ArrayList(u8) = .empty,

    const vtable: zio.File.VTable = .{ .readAt = readAt, .write = write, .size = size };

    fn readAt(_: *anyopaque, _: u32, _: []u8) error{ReadFailed}!usize {
        return 0;
    }

    fn write(ptr: *anyopaque, bytes: []const u8) error{WriteFailed}!void {
        const s: *GrowSink = @ptrCast(@alignCast(ptr));
        s.bytes.appendSlice(gpa, bytes) catch return error.WriteFailed;
    }

    fn size(ptr: *anyopaque) error{ReadFailed}!u32 {
        const s: *GrowSink = @ptrCast(@alignCast(ptr));
        return @intCast(s.bytes.items.len);
    }
};

/// 0x4311d0: a memory buffer as a file. mode: R read (default), W write, Z deflated, N plain; without Z or N a
/// buffer read is deflated when it starts with the gzip magic (and is longer than its header). Writing needs N.
export fn vfs_MemOpen(buf: ?[*]u8, size: c_uint, mode: ?[*:0]const u8) callconv(.c) ?*File {
    const b = buf orelse return null;
    if (size == 0) return null;
    var o: vfs.Vfs.MemoryOptions = .{};
    for (std.mem.span(mode orelse "")) |c| switch (std.ascii.toUpper(c)) {
        'N' => o.compression = .plain,
        'R' => o.write = false,
        'W' => o.write = true,
        'Z' => o.compression = .deflate,
        else => {},
    };
    const f = state.openMemory(b[0..size], o) catch return null;
    open_count += 1;
    return f;
}

/// 0x430aa0: the bytes written for a plain memory file opened for writing, else 0.
export fn vfs_fclose(f: ?*File) callconv(.c) c_int {
    const file = f orelse return 0;
    const ret: c_int = switch (file.kind) {
        .mem => |m| if (file.access == .write) @bitCast(m.total) else 0,
        else => 0,
    };
    file.close();
    open_count -= 1;
    return ret;
}

/// size * n as the original: an unsigned byte count, wrapping; for a plain memory file at most what is left.
fn byteCount(file: *const File, size: c_int, n: c_int) u32 {
    const len: u32 = @bitCast(size *% n);
    return switch (file.kind) {
        .mem => |m| @min(len, m.avail),
        else => len,
    };
}

/// An int size as the C runtime's size_t.
fn cSize(n: c_int) usize {
    return @as(c_uint, @bitCast(n));
}

const fail: c_uint = std.math.maxInt(c_uint);

/// 0x430bd0: reads size * n bytes. Returns the bytes read (fewer at the end), but for a plain file ('N') the
/// items, as fread; -1 for no file or one opened for writing (and for no buffer), 0 when nothing is asked; a
/// zip entry's read error gives minizip's code (-102 no entry open, -3 damaged data).
export fn vfs_fread(buf: ?*anyopaque, size: c_int, n: c_int, f: ?*File) callconv(.c) c_uint {
    const file = f orelse return fail;
    if (file.access != .read) return fail;
    const len = byteCount(file, size, n);
    if (len == 0) return 0;
    const out: [*]u8 = @ptrCast(buf orelse return fail);
    // (the original noted a gzip file inside an archive in a message it never showed)
    if (file.kind == .stdio) return @truncate(std.c.fread(out, cSize(size), cSize(n), file.kind.stdio));
    const got = file.read(out[0..len]) catch |err| return switch (err) {
        error.NoEntryOpen => @bitCast(@as(c_int, -102)), // UNZ_PARAMERROR
        error.DataError => @bitCast(@as(c_int, -3)), // Z_DATA_ERROR
        error.ReadFailed, error.WriteOnly => fail,
    };
    return @intCast(got);
}

/// 0x430d90: one byte through vfs_fread, sign-extended: a 0xff byte reads as -1, like the end of the file.
fn fgetc(f: ?*File) c_int {
    var c: i8 = undefined;
    if (vfs_fread(&c, 1, 1, f) == 1) return c;
    return -1;
}

/// 0x430dc0: reads a line of up to n bytes (and its terminating 0 after them); 0 at the end of the file. As
/// the original (it is so in GildeGold.exe): the line end, any run of CR and LF, is skipped together with the
/// byte after it, so a following line loses its first byte; a line cut at n bytes loses the byte after them.
export fn vfs_fgets(buf: [*]u8, n: c_int, f: ?*File) callconv(.c) ?[*:0]u8 {
    var c = fgetc(f);
    if (c == -1) return null;
    var i: c_int = 0;
    var p = buf;
    while (c != 13 and c != 10 and c != -1 and i < n) {
        p[0] = @bitCast(@as(i8, @truncate(c)));
        p += 1;
        i += 1;
        c = fgetc(f);
    }
    p[0] = 0;
    while (c == 13 or c == 10) c = fgetc(f);
    return @ptrCast(buf);
}

/// 0x430e30: writes size * n bytes. Returns the bytes written (as many as fit, for a memory file), but for a
/// plain file ('N') the items, as fwrite; -1 for no file or one opened for reading (and for no buffer), 0 when
/// nothing is given, and when a gzip write fails.
export fn vfs_fwrite(buf: ?*const anyopaque, size: c_int, n: c_int, f: ?*File) callconv(.c) c_uint {
    const file = f orelse return fail;
    if (file.access != .write) return fail;
    const len = byteCount(file, size, n);
    if (len == 0) return 0;
    const in: [*]const u8 = @ptrCast(buf orelse return fail);
    if (file.kind == .stdio) return @truncate(std.c.fwrite(in, cSize(size), cSize(n), file.kind.stdio));
    const put = file.write(in[0..len]) catch |err| return switch (err) {
        error.WriteFailed => 0,
        error.ReadOnly => fail,
    };
    return @intCast(put);
}

/// 0x430fa0: 0, or -1. Files read only (else a message); memory files not at all. In an archive's entry only
/// SEEK_SET and a forward SEEK_CUR (others give a message).
export fn vfs_fseek(f: ?*File, offset: c_long, origin: c_int) callconv(.c) c_int {
    const file = f orelse return -1;
    const whence: vfs.Whence = switch (origin) {
        0 => .set,
        1 => .current,
        2 => .end,
        else => {
            // not an origin: what the original did with it (fseek has it for a plain file)
            if (file.kind == .stdio and file.access == .read) return if (fseek(file.kind.stdio, offset, origin) != 0) -1 else 0;
            return seekResult(file, origin, file.seek(offset, .end));
        },
    };
    return seekResult(file, origin, file.seek(offset, whence));
}

fn seekResult(file: *const File, origin: c_int, result: File.SeekError!void) c_int {
    result catch |err| {
        switch (err) {
            error.WriteOnly => report("Seeking only supported in read-only files", .{}),
            error.Unsupported => if (file.kind == .zip) {
                if (origin == 1) report("Unsupported vfs_fseek(inzip,SEEK_CUR)", .{}) else report("Unsupported vfs_fseek(inzip,SEEK_END)", .{});
            },
            error.Unseekable, error.SeekFailed => {},
        }
        return -1;
    };
    return 0;
}

/// 0x431170: the position; -1 for no file, for deflated memory and after an error, -102 (UNZ_PARAMERROR) for an
/// archive's file without an open entry.
export fn vfs_ftell(f: ?*File) callconv(.c) c_long {
    const file = f orelse return -1;
    const pos = file.tell() orelse return if (file.kind == .zip) -102 else -1;
    return switch (file.kind) {
        .mem => @bitCast(pos),
        else => std.math.cast(c_long, pos) orelse -1,
    };
}

extern fn err_Message(msg: [*:0]u8) callconv(.c) void;
extern "c" fn fseek(f: *std.c.FILE, offset: c_long, origin: c_int) c_int;

/// The game's message box (err_Message, 0x4222b0); the tests keep the message instead.
fn report(comptime fmt: []const u8, args: anytype) void {
    var buf: [0x400]u8 = undefined;
    var w: std.Io.Writer = .fixed(buf[0 .. buf.len - 1]);
    w.print(fmt, args) catch {};
    buf[w.end] = 0;
    if (builtin.is_test) {
        reported.count += 1;
        @memcpy(reported.buf[0..w.end], buf[0..w.end]);
        reported.len = w.end;
    } else err_Message(buf[0..w.end :0].ptr);
}

const reported = if (builtin.is_test) struct {
    var buf: [0x400]u8 = undefined;
    var len: usize = 0;
    var count: usize = 0;

    fn last() []const u8 {
        return buf[0..len];
    }
} else struct {};

// ---- tests: the C conventions (the rules themselves are vfs.zig's tests) ------------------------------------

const testing = std.testing;
const expectEqual = testing.expectEqual;
const expectEqualStrings = testing.expectEqualStrings;

test "vfs_c: fread/fwrite count bytes; -1 for no file, no buffer or the wrong direction; 0 for nothing" {
    var buf: [64]u8 = undefined;
    var data = "0123456789".*;
    const r = vfs_MemOpen(&data, data.len, "r").?;
    try expectEqual(4, vfs_fread(&buf, 2, 2, r));
    try expectEqual(6, vfs_fread(&buf, 4, 4, r)); // what is left
    try expectEqual(0, vfs_fread(null, 1, 1, r)); // nothing left: 0 before the buffer is looked at
    try expectEqual(fail, vfs_fwrite("x", 1, 1, r));
    try expectEqual(0, vfs_fclose(r));
    var gz = vfs.hello_gz.*;
    const z = vfs_MemOpen(&gz, gz.len, "").?; // no Z or N: detected
    try expectEqual(13, vfs_fread(&buf, 1, 64, z));
    try expectEqual(-1, vfs_ftell(z));
    _ = vfs_fclose(z);
    const n = vfs_MemOpen(&gz, gz.len, "rN").?;
    try expectEqual(gz.len, vfs_fread(&buf, 1, 64, n));
    _ = vfs_fclose(n);
    var out: [8]u8 = undefined;
    try expectEqual(null, vfs_MemOpen(&out, out.len, "w")); // writing needs N
    const w = vfs_MemOpen(&out, out.len, "wn").?;
    try expectEqual(0, vfs_fwrite("x", 0, 1, w));
    try expectEqual(fail, vfs_fwrite(null, 1, 1, w));
    try expectEqual(fail, vfs_fread(&buf, 1, 1, w));
    try expectEqual(fail, vfs_fread(&buf, 1, 1, null));
    try expectEqual(6, vfs_fwrite("abcdef", 2, 3, w));
    try expectEqual(2, vfs_fwrite("ghij", 1, 4, w)); // what fits
    try expectEqual(8, vfs_fclose(w)); // the bytes written
    var zn: c_uint = 0;
    const zbuf = vfs_Gzip("hello, hello, hello", 19, &zn).?;
    defer std.c.free(zbuf);
    const zr = vfs_MemOpen(zbuf, zn, "r").?;
    try expectEqual(19, vfs_fread(&buf, 1, 19, zr));
    try std.testing.expectEqualStrings("hello, hello, hello", buf[0..19]);
    _ = vfs_fclose(zr);
    try expectEqual(0, open_count);
}

test "vfs_c: vfs_fgets skips a line end with the byte after it, as the original (0x430dc0)" {
    var buf: [64]u8 = undefined;
    var data = "one\r\n\r\ntwo\nabcdef\nxy\xffz".*;
    const f = vfs_MemOpen(&data, data.len, "r").?;
    defer _ = vfs_fclose(f);
    try expectEqualStrings("one", std.mem.span(vfs_fgets(&buf, 64, f).?));
    try expectEqualStrings("wo", std.mem.span(vfs_fgets(&buf, 64, f).?));
    try expectEqualStrings("bcd", std.mem.span(vfs_fgets(&buf, 3, f).?)); // cut at n: the 'e' is lost too
    try expectEqualStrings("f", std.mem.span(vfs_fgets(&buf, 64, f).?));
    try expectEqualStrings("y", std.mem.span(vfs_fgets(&buf, 64, f).?)); // 0xff reads as the end
    try expectEqualStrings("z", std.mem.span(vfs_fgets(&buf, 64, f).?));
    try expectEqual(null, vfs_fgets(&buf, 64, f));
}

test "vfs_c: vfs_Exit warns about the files left open and closes them" {
    var data = "abc".*;
    _ = vfs_MemOpen(&data, data.len, "r").?;
    _ = vfs_MemOpen(&data, data.len, "rn").?;
    const count = reported.count;
    vfs_Exit(0);
    try expectEqual(count, reported.count);
    _ = vfs_MemOpen(&data, data.len, "r").?;
    vfs_Exit(1);
    try expectEqualStrings("1 vfs_file(s) were left open!", reported.last());
    try expectEqual(null, state.files);
    try expectEqual(0, open_count);
}

test "vfs_c: mode strings; a plain file ('N') counts items as fread/fwrite" {
    var tmp = testing.tmpDir(.{});
    defer tmp.cleanup();
    var root: [64]u8 = undefined;
    var path: [0x100]u8 = undefined;
    const r = try std.fmt.bufPrintSentinel(&root, ".zig-cache/tmp/{s}/", .{tmp.sub_path}, 0);
    {
        const f = std.c.fopen(try std.fmt.bufPrintSentinel(&path, "{s}a.txt", .{r}, 0), "wb").?;
        _ = std.c.fwrite("ab\r\ncd\r\n", 1, 8, f);
        _ = std.c.fclose(f);
    }
    try expectEqual(1, vfs_Init(r, 0));
    defer vfs_Exit(0);
    var buf: [64]u8 = undefined;
    const g = vfs_Tfopen("a.txt", "r", vfs_Root).?; // gzip by default: a plain file reads as it is, in bytes
    try expectEqual(6, vfs_fread(&buf, 2, 3, g));
    _ = vfs_fclose(g);
    const b = vfs_Tfopen("a.txt", "rbN", vfs_Root).?;
    try expectEqual(2, vfs_fread(&buf, 3, 3, b)); // 8 bytes: 2 whole items
    _ = vfs_fclose(b);
    const t = vfs_Tfopen("a.txt", "RTn", vfs_Root).?;
    try expectEqual(6, vfs_fread(&buf, 1, 64, t)); // text mode: CR LF read as LF
    _ = vfs_fclose(t);
    const w = vfs_Tfopen("a.txt", "wn", vfs_Root).?;
    try expectEqual(2, vfs_fwrite("abcd", 2, 2, w));
    try expectEqual(-1, vfs_fseek(w, 0, 0));
    try expectEqualStrings("Seeking only supported in read-only files", reported.last());
    _ = vfs_fclose(w);
}
