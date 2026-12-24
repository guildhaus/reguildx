//! include/netsumfmt.h: the checksum log's rows, hashes and format (netsum.zig) for src/netsum.c, which reads the
//! game's state into the row and opens the files. One row, one minute's sums and the detail file's previous values,
//! the game thread's.

const std = @import("std");
const netsum = @import("netsum.zig");
const Writer = std.Io.Writer;
const FILE = std.c.FILE;

/// a row (netsum.Row) as the C half sees it
const NSROW = opaque {};

fn rowOf(r: *NSROW) *netsum.Row {
    return @ptrCast(@alignCast(r));
}

var row: netsum.Row = .{};
var sums: netsum.Sums = .{};
var when_buf: [32]u8 = undefined;
var when: []const u8 = "";
/// per table, its entries' previous values (the detail file)
var prev: [netsum.table_count][]netsum.Prev = @splat(&.{});

/// the row, emptied (one row: in use until the next call)
export fn ns_RowStart() callconv(.c) *NSROW {
    row.clear();
    return @ptrCast(&row);
}

/// the values put from now on are local (on != 0) or shared
export fn ns_Local(r: *NSROW, on: c_int) callconv(.c) void {
    rowOf(r).local = on != 0;
}

export fn ns_Int(r: *NSROW, name: [*:0]const u8, v: c_int) callconv(.c) void {
    rowOf(r).int(name, v);
}

export fn ns_Uint(r: *NSROW, name: [*:0]const u8, v: c_uint) callconv(.c) void {
    rowOf(r).uint(name, v);
}

export fn ns_Hex(r: *NSROW, name: [*:0]const u8, v: c_uint) callconv(.c) void {
    rowOf(r).hex(name, v);
}

/// a float by its bits; index -1 for a scalar, else an array element
export fn ns_Float(r: *NSROW, name: [*:0]const u8, index: c_int, f: f32) callconv(.c) void {
    rowOf(r).float(name, @intCast(index), f);
}

export fn ns_Ints(r: *NSROW, name: [*:0]const u8, a: [*]const c_int, n: c_int) callconv(.c) void {
    rowOf(r).ints(name, a[0..@intCast(n)]);
}

export fn ns_IntsAt(r: *NSROW, name: [*:0]const u8, first: c_int, a: [*]const c_int, n: c_int) callconv(.c) void {
    rowOf(r).intsAt(name, @intCast(first), a[0..@intCast(n)]);
}

export fn ns_Bytes(r: *NSROW, name: [*:0]const u8, a: [*]const u8, n: c_int) callconv(.c) void {
    rowOf(r).bytes(name, a[0..@intCast(n)]);
}

export fn ns_Floats(r: *NSROW, name: [*:0]const u8, a: [*]const f32, n: c_int) callconv(.c) void {
    rowOf(r).floats(name, a[0..@intCast(n)]);
}

/// a text field of at most n bytes (to its terminating 0); the row keeps the pointer
export fn ns_Str(r: *NSROW, name: [*:0]const u8, s: [*]const u8, n: c_int) callconv(.c) void {
    rowOf(r).str(name, s[0..@intCast(n)]);
}

/// 32-bit FNV-1a of n bytes
export fn ns_Fnv32(p: [*]const u8, n: c_int) callconv(.c) c_uint {
    return netsum.fnv32(p[0..@intCast(n)]);
}

/// 64-bit FNV-1a, one 32-bit value (its 4 bytes, low first)
export fn ns_Mix(h: c_ulonglong, v: c_uint) callconv(.c) c_ulonglong {
    return netsum.mix(h, v);
}

/// a new game minute: its line start, the sums started
export fn ns_MinuteStart(year: c_int, hour: c_uint, minute: c_int) callconv(.c) void {
    when = netsum.formatWhen(&when_buf, year, hour, minute);
    sums = .{};
}

/// entry i of table t (netsum.Table), in use, into the minute's sums
export fn ns_SumRow(t: c_int, i: c_int, r: *NSROW) callconv(.c) void {
    sums.add(@fromBackingInt(@intCast(t)), @intCast(i), rowOf(r));
}

/// entry i of table t, which only this machine has by design: into loc only
export fn ns_SumLocal(t: c_int, i: c_int, r: *NSROW) callconv(.c) void {
    sums.addLocal(@fromBackingInt(@intCast(t)), @intCast(i), rowOf(r));
}

/// the minute's total: the hash of the parts every machine must agree on
export fn ns_Total() callconv(.c) c_ulonglong {
    return sums.total();
}

/// the minute's summary line to f
export fn ns_WriteSummary(f: *FILE, rnd: c_uint, srnd: c_uint) callconv(.c) void {
    var buf: [512]u8 = undefined;
    var fw: FileWriter = .init(f, &buf);
    netsum.writeSummary(&fw.writer, when, &sums, rnd, srnd) catch return;
    fw.writer.flush() catch {};
}

/// the detail file's previous values of table t's count entries; 0 without the memory
export fn ns_DetailInit(t: c_int, count: c_int) callconv(.c) c_int {
    const p = std.heap.c_allocator.alloc(netsum.Prev, @intCast(count)) catch return 0;
    @memset(p, .{});
    prev[@intCast(t)] = p;
    return 1;
}

/// the detail file's line for the entry at place i of table t, named key, to f (r 0: the place holds none)
export fn ns_WriteDetail(f: *FILE, t: c_int, i: c_int, key: c_int, r: ?*NSROW) callconv(.c) void {
    var buf: [4096]u8 = undefined;
    var fw: FileWriter = .init(f, &buf);
    const table: netsum.Table = @fromBackingInt(@intCast(t));
    const p = &prev[@intCast(t)][@intCast(i)];
    netsum.writeDetail(&fw.writer, when, table, @bitCast(key), if (r) |x| rowOf(x) else null, p) catch return;
    fw.writer.flush() catch {};
}

/// reads the NETSUM flags of the command line: 0 when it has none, else 1, *detail NETSUMDETAIL, and the prefix
/// copied to prefix (size bytes) when it has one that fits
export fn ns_Command(cmd: [*:0]const u8, detail: *c_int, prefix: [*]u8, size: c_int) callconv(.c) c_int {
    const c = netsum.parseCommand(std.mem.span(cmd));
    if (!c.on) return 0;
    detail.* = @intFromBool(c.detail);
    if (c.prefix) |p| {
        if (p.len > 0 and p.len < size) {
            @memcpy(prefix[0..p.len], p);
            prefix[p.len] = 0;
        }
    }
    return 1;
}

/// a writer to a C stream
const FileWriter = struct {
    file: *FILE,
    writer: Writer,

    fn init(f: *FILE, buf: []u8) FileWriter {
        return .{ .file = f, .writer = .{ .buffer = buf, .vtable = &.{ .drain = drain } } };
    }

    fn put(f: *FILE, b: []const u8) Writer.Error!void {
        if (b.len > 0 and std.c.fwrite(b.ptr, 1, b.len, f) != b.len) return error.WriteFailed;
    }

    fn drain(w: *Writer, data: []const []const u8, splat: usize) Writer.Error!usize {
        const fw: *FileWriter = @alignCast(@fieldParentPtr("writer", w));
        try put(fw.file, w.buffered());
        w.end = 0;
        var n: usize = 0;
        for (data[0 .. data.len - 1]) |d| {
            try put(fw.file, d);
            n += d.len;
        }
        const pattern = data[data.len - 1];
        for (0..splat) |_| try put(fw.file, pattern);
        return n + pattern.len * splat;
    }
};

test "the C layer reads the command line" {
    var detail: c_int = 0;
    var prefix: [8]u8 = "netsum\x00\x00".*;
    try std.testing.expectEqual(@as(c_int, 0), ns_Command("MULTI", &detail, &prefix, prefix.len));
    const long = "NETSUMDETAIL NETSUM=TOOLONGPREFIX";
    try std.testing.expectEqual(@as(c_int, 1), ns_Command(long, &detail, &prefix, prefix.len));
    try std.testing.expectEqual(@as(c_int, 1), detail);
    try std.testing.expectEqualStrings("netsum", std.mem.sliceTo(&prefix, 0));
    try std.testing.expectEqual(@as(c_int, 1), ns_Command("NETSUM=\"RUN\"", &detail, &prefix, prefix.len));
    try std.testing.expectEqual(@as(c_int, 0), detail);
    try std.testing.expectEqualStrings("RUN", std.mem.sliceTo(&prefix, 0));
}

test "the C layer fills the row" {
    const r = ns_RowStart();
    ns_Int(r, "a", -2);
    ns_Local(r, 1);
    const a = [_]c_int{ 1, 2 };
    ns_Ints(r, "b", &a, 2);
    ns_Str(r, "s", "ab\x00c", 4);
    try std.testing.expectEqual(@as(u32, 4), row.n);
    try std.testing.expect(!row.loc[0] and row.loc[3]);
    try std.testing.expectEqualStrings("ab", row.text[3]);
    try std.testing.expectEqual(netsum.mix(netsum.fnv64_basis, 5), ns_Mix(netsum.fnv64_basis, 5));
}
