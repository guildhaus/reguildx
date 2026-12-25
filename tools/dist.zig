//! Packs the release zip: `zig build dist` runs this as `dist <out dir> <version> <name> <file> [<name> <file>...]`,
//! which writes <out dir>/reguildx-<version>.zip with each file stored under its name (with '/'). Version "-" is
//! `git describe --tags --always --dirty` (run in the current directory, the repository). The entries are
//! deflated where that is smaller and all carry the last commit's date, so that the same build gives the same zip.

const std = @import("std");
const Allocator = std.mem.Allocator;
const Writer = std.Io.Writer;
const Crc32 = std.hash.Crc32;
const flate = std.compress.flate;
const epoch = std.time.epoch;

pub const Entry = struct { name: []const u8, data: []const u8 };

pub fn main(init: std.process.Init) !void {
    const io = init.io;
    const arena = init.arena.allocator();
    const args = try init.minimal.args.toSlice(arena);
    if (args.len < 5 or (args.len - 3) % 2 != 0) fatal("usage: dist <out dir> <version> <name> <file> ...", .{});
    const version = if (std.mem.eql(u8, args[2], "-"))
        git(arena, io, &.{ "describe", "--tags", "--always", "--dirty" }) orelse "dev"
    else
        args[2];
    const commit_time = git(arena, io, &.{ "log", "-1", "--format=%ct" }) orelse "0";
    const time = std.fmt.parseInt(i64, commit_time, 10) catch fatal("not a unix time: {s}", .{commit_time});
    const cwd = std.Io.Dir.cwd();
    var entries: std.ArrayList(Entry) = .empty;
    var i: usize = 3;
    while (i < args.len) : (i += 2) {
        const data = cwd.readFileAlloc(io, args[i + 1], arena, .unlimited) catch |err|
            fatal("cannot read {s}: {t}", .{ args[i + 1], err });
        try entries.append(arena, .{ .name = args[i], .data = data });
    }
    var out: Writer.Allocating = .init(arena);
    write(arena, &out.writer, entries.items, dosDateTime(time)) catch |err| fatal("cannot pack: {t}", .{err});
    const zip_path = try std.fmt.allocPrint(arena, "{s}/reguildx-{s}.zip", .{ args[1], version });
    cwd.writeFile(io, .{ .sub_path = zip_path, .data = out.written() }) catch |err|
        fatal("cannot write {s}: {t}", .{ zip_path, err });
}

/// git's output, trimmed; null when it fails (no git, no repository).
fn git(arena: Allocator, io: std.Io, args: []const []const u8) ?[]const u8 {
    const argv = std.mem.concat(arena, []const u8, &.{ &.{"git"}, args }) catch return null;
    const r = std.process.run(arena, io, .{ .argv = argv }) catch return null;
    if (!r.term.success()) return null;
    const out = std.mem.trim(u8, r.stdout, " \t\r\n");
    return if (out.len == 0) null else out;
}

const Method = enum(u16) { stored = 0, deflated = 8 };
/// zip 2.0, the first with deflate
const zip_version = 20;
const local_sig = "PK\x03\x04";
const central_sig = "PK\x01\x02";
const end_sig = "PK\x05\x06";
const local_len = 30;
const central_len = 46;

/// The archive of `entries` in their order, each dated `date` (DOS time in the low half, date in the high).
/// error.TooBig past what a zip without zip64 holds.
pub fn write(arena: Allocator, w: *Writer, entries: []const Entry, date: u32) !void {
    if (entries.len > std.math.maxInt(u16)) return error.TooBig;
    const Packed = struct { e: Entry, method: Method, data: []const u8, crc: u32, offset: u32 };
    const all = try arena.alloc(Packed, entries.len);
    var pos: u64 = 0;
    for (entries, all) |e, *p| {
        if (e.name.len > std.math.maxInt(u16)) return error.TooBig;
        const deflated = try deflate(arena, e.data);
        const smaller = deflated.len < e.data.len;
        p.* = .{
            .e = e,
            .method = if (smaller) .deflated else .stored,
            .data = if (smaller) deflated else e.data,
            .crc = Crc32.hash(e.data),
            .offset = try offset(pos),
        };
        try header(w, local_sig, p.e, p.method, p.data.len, p.crc, date, null);
        try w.writeAll(p.data);
        pos += local_len + e.name.len + p.data.len;
    }
    const cd_start = try offset(pos);
    for (all) |p| {
        try header(w, central_sig, p.e, p.method, p.data.len, p.crc, date, p.offset);
        pos += central_len + p.e.name.len;
    }
    try w.writeAll(end_sig);
    try w.writeInt(u16, 0, .little); // this disk
    try w.writeInt(u16, 0, .little); // the central directory's disk
    try w.writeInt(u16, @intCast(entries.len), .little); // on this disk
    try w.writeInt(u16, @intCast(entries.len), .little);
    try w.writeInt(u32, try offset(pos - cd_start), .little);
    try w.writeInt(u32, cd_start, .little);
    try w.writeInt(u16, 0, .little); // comment
}

fn deflate(arena: Allocator, data: []const u8) ![]const u8 {
    // Compress asserts room for its header in the output's buffer
    var out: Writer.Allocating = try .initCapacity(arena, data.len + flate.max_window_len);
    const window = try arena.alloc(u8, flate.max_window_len);
    var c: flate.Compress = try .init(&out.writer, window, .raw, .default);
    try c.writer.writeAll(data);
    try c.finish();
    return out.written();
}

fn offset(pos: u64) error{TooBig}!u32 {
    return std.math.cast(u32, pos) orelse error.TooBig;
}

/// A local header, or with `local` (its offset) a central record.
fn header(
    w: *Writer,
    sig: *const [4]u8,
    e: Entry,
    method: Method,
    csize: usize,
    crc: u32,
    date: u32,
    local: ?u32,
) !void {
    try w.writeAll(sig);
    if (local != null) try w.writeInt(u16, zip_version, .little); // made by: MS-DOS
    try w.writeInt(u16, zip_version, .little); // needed
    try w.writeInt(u16, 0, .little); // flags
    try w.writeInt(u16, @backingInt(method), .little);
    try w.writeInt(u32, date, .little);
    try w.writeInt(u32, crc, .little);
    try w.writeInt(u32, try offset(csize), .little);
    try w.writeInt(u32, try offset(e.data.len), .little);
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

/// The earliest time a DOS date holds: 1980-01-01 00:00:00 UTC.
const dos_epoch_year = 1980;
const dos_epoch_unix = 315532800;

/// `time` (unix seconds, UTC) as a zip's DOS time and date; before 1980 it is 1980-01-01.
pub fn dosDateTime(time: i64) u32 {
    const secs: epoch.EpochSeconds = .{ .secs = @intCast(@max(time, dos_epoch_unix)) };
    const yd = secs.getEpochDay().calculateYearDay();
    const md = yd.calculateMonthDay();
    const ds = secs.getDaySeconds();
    const date: u32 = (@as(u32, yd.year - dos_epoch_year) << 9) | (@as(u32, @backingInt(md.month)) << 5) |
        (md.day_index + 1);
    const tod: u32 = (@as(u32, ds.getHoursIntoDay()) << 11) | (@as(u32, ds.getMinutesIntoHour()) << 5) |
        (ds.getSecondsIntoMinute() / 2);
    return date << 16 | tod;
}

fn fatal(comptime fmt: []const u8, args: anytype) noreturn {
    std.log.err(fmt, args);
    std.process.exit(1);
}

// ---- tests ------------------------------------------------------------------------------------------------------

const testing = std.testing;
const zio = @import("zio");

/// Bytes in memory as a zio.File (read only).
const MemFile = struct {
    bytes: []const u8,

    fn file(m: *MemFile) zio.File {
        return .{ .ptr = m, .vtable = &.{ .readAt = readAt, .write = writeNone, .size = size } };
    }

    fn readAt(ptr: *anyopaque, at: u32, buf: []u8) error{ReadFailed}!usize {
        const m: *MemFile = @ptrCast(@alignCast(ptr));
        if (at >= m.bytes.len) return 0;
        const n = @min(buf.len, m.bytes.len - at);
        @memcpy(buf[0..n], m.bytes[at..][0..n]);
        return n;
    }

    fn writeNone(_: *anyopaque, _: []const u8) error{WriteFailed}!void {
        return error.WriteFailed;
    }

    fn size(ptr: *anyopaque) error{ReadFailed}!u32 {
        const m: *MemFile = @ptrCast(@alignCast(ptr));
        return @intCast(m.bytes.len);
    }
};

test "the zip reads back with its names, bytes and date; what deflate cannot shrink is stored" {
    var arena_state: std.heap.ArenaAllocator = .init(testing.allocator);
    defer arena_state.deinit();
    const arena = arena_state.allocator();
    const entries = [_]Entry{
        .{ .name = "reguildx.exe", .data = &@as([5000]u8, @splat('x')) },
        .{ .name = "reguildx/README.txt", .data = "abc" },
    };
    const date = dosDateTime(1735128000); // 2024-12-25 12:00:00 UTC
    try testing.expectEqual((@as(u32, 2024 - 1980) << 9 | 12 << 5 | 25) << 16 | 12 << 11, date);
    var out: Writer.Allocating = .init(arena);
    try write(arena, &out.writer, &entries, date);
    try testing.expect(out.written().len < entries[0].data.len);

    var m: MemFile = .{ .bytes = out.written() };
    const z = try zio.Zip.open(testing.allocator, m.file());
    defer z.close();
    for (entries, 0..) |e, i| {
        if (i > 0) try z.next();
        var name_buf: [64]u8 = undefined;
        try testing.expectEqualStrings(e.name, try z.name(&name_buf));
        try testing.expectEqual(date, z.current().?.dos_date);
        try z.openEntry();
        const data = try arena.alloc(u8, e.data.len);
        try testing.expectEqual(e.data.len, try z.read(data));
        try testing.expectEqualStrings(e.data, data);
        try z.closeEntry();
    }
    try testing.expectError(error.EndOfList, z.next());
}

test "a time before 1980 is the DOS date's first day" {
    try testing.expectEqual((1 << 5 | 1) << 16, dosDateTime(0));
}
