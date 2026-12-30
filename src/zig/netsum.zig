//! The checksum log's rows, hashes and format (include/netsum.h has its use; src/netsum.c reads the game's state
//! into the rows, netsum_c.zig is the C layer, tools/netsum_diff.zig reads the logs with the parsing below).
//!
//! A row is an entry's flat list of named 32-bit values (floats by their bits, strings as the FNV-32 of their text):
//! it drives the hashes (the summary line, one per game minute) and the detail file (the values that changed). The
//! row keeps pointers to its names and strings; they are only read while the row is in use.
//!
//! The summary line: "year <y> <hh>:<mm> total=<16 hex> time= chars= bld= obj= off= plr= glob= pos= party= evt=
//! errand= sevt= mkt= fight= loc= rnd= srnd= nchars= nbld= nobj= nevt= nfight=".
//! A detail line: "year <y> <hh>:<mm> <table> <key> name=value ...", a local field as ~name=value, an array element
//! as name[i]=value, a string in quotes with \xhh for '"', '\' and the bytes outside 0x20..0x7e, "-" for an entry
//! no longer in use. The key is the entry's index, an object's objId or an event's id (obj, evt, errand, sevt); an
//! object's slot and a shared kind's event's are values of its row (`slot`), the other events' slots differ between
//! machines.

const std = @import("std");
const Writer = std.Io.Writer;

/// the most values of a row (a character has ~150, the global row ~280, a forest's plants ~450)
pub const max_values = 512;

pub const Kind = enum(u8) { int, uint, hex, float, str };

pub const Row = struct {
    n: u32 = 0,
    /// the values put now are local (may differ between machines by design: hashed into loc, not the total)
    local: bool = false,
    v: [max_values]u32 = undefined,
    kind: [max_values]Kind = undefined,
    loc: [max_values]bool = undefined,
    /// the array index, -1: a scalar
    index: [max_values]i16 = undefined,
    name: [max_values][*:0]const u8 = undefined,
    /// .str: the text (in the entry)
    text: [max_values][]const u8 = undefined,

    pub fn clear(r: *Row) void {
        r.n = 0;
        r.local = false;
    }

    /// a value past max_values is a panic: a value left out of the hash would hide a desync
    pub fn put(r: *Row, name: [*:0]const u8, index: i16, kind: Kind, v: u32) void {
        if (r.n >= max_values) std.debug.panic("netsum: a row has more than {d} values, at {s}", .{ max_values, name });
        r.v[r.n] = v;
        r.kind[r.n] = kind;
        r.loc[r.n] = r.local;
        r.index[r.n] = index;
        r.name[r.n] = name;
        r.text[r.n] = "";
        r.n += 1;
    }

    pub fn int(r: *Row, name: [*:0]const u8, v: i32) void {
        r.put(name, -1, .int, @bitCast(v));
    }

    pub fn uint(r: *Row, name: [*:0]const u8, v: u32) void {
        r.put(name, -1, .uint, v);
    }

    pub fn hex(r: *Row, name: [*:0]const u8, v: u32) void {
        r.put(name, -1, .hex, v);
    }

    /// a float by its bits; index -1 for a scalar
    pub fn float(r: *Row, name: [*:0]const u8, index: i16, f: f32) void {
        r.put(name, index, .float, @bitCast(f));
    }

    pub fn ints(r: *Row, name: [*:0]const u8, a: []const i32) void {
        r.intsAt(name, 0, a);
    }

    /// the elements of an array from its element first on
    pub fn intsAt(r: *Row, name: [*:0]const u8, first: i16, a: []const i32) void {
        for (a, 0..) |x, i| r.put(name, first + @as(i16, @intCast(i)), .int, @bitCast(x));
    }

    pub fn bytes(r: *Row, name: [*:0]const u8, a: []const u8) void {
        for (a, 0..) |x, i| r.put(name, @intCast(i), .uint, x);
    }

    pub fn floats(r: *Row, name: [*:0]const u8, a: []const f32) void {
        for (a, 0..) |x, i| r.float(name, @intCast(i), x);
    }

    /// a text field: its bytes to the first 0 (or all of it)
    pub fn str(r: *Row, name: [*:0]const u8, field: []const u8) void {
        const text = field[0 .. std.mem.indexOfScalar(u8, field, 0) orelse field.len];
        const k = r.n;
        r.put(name, -1, .str, fnv32(text));
        if (k < r.n) r.text[k] = text;
    }

    /// the row's two hashes: of its shared values and of its local ones
    pub fn hash(r: *const Row) struct { shared: u64, local: u64 } {
        var shared: u64 = fnv64_basis;
        var local: u64 = fnv64_basis;
        for (r.v[0..r.n], r.loc[0..r.n]) |v, loc| {
            if (loc) local = mix(local, v) else shared = mix(shared, v);
        }
        return .{ .shared = shared, .local = local };
    }
};

// ---- hashing --------------------------------------------------------------------------------------------------------

/// 32-bit FNV-1a
pub fn fnv32(b: []const u8) u32 {
    var h: u32 = 0x811c9dc5;
    for (b) |c| h = (h ^ c) *% 0x01000193;
    return h;
}

pub const fnv64_basis: u64 = 0xcbf29ce484222325;

/// 64-bit FNV-1a, one 32-bit value (its 4 bytes, low first)
pub fn mix(h: u64, v: u32) u64 {
    var x = h;
    var w = v;
    for (0..4) |_| {
        x = (x ^ (w & 0xff)) *% 0x100000001b3;
        w >>= 8;
    }
    return x;
}

pub fn mix64(h: u64, v: u64) u64 {
    return mix(mix(h, @truncate(v)), @truncate(v >> 32));
}

// ---- the tables -----------------------------------------------------------------------------------------------------

/// the tables of entries, in the summary line's order (src/netsum.c's NS_T_*); the names are the parts of the line
pub const Table = enum(u8) {
    time,
    chars,
    bld,
    /// the objects the characters' inventories and the buildings' lists hold, by objId: each one's fields and its
    /// place (its container, the object holding it, the next of its list), which the containers' first objects and
    /// these links make the lists' structure and order
    obj,
    off,
    plr,
    glob,
    pos,
    party,
    /// the events (he_Evts) of the kinds that are not shared, by their id: each machine's display, its news boxes
    /// made where their human plays (include/he.h HE_OPT_TARGET_ONLY), only in loc (Sums.addLocal)
    evt,
    /// the AI's errands (include/he_errand.h: the work orders, trainings and crimes the AI gives itself, one record
    /// of a shared kind on every machine), out of evt and sevt by their kind, in the same row and in the total. Their
    /// group's members (ids, the rank counts w14[0..1]) are local where the business has no owner (src/netsum.c
    /// ns_EvtRow), as its workers' job states are: only an owned business's masters run, on every machine
    errand,
    /// the events of the shared kinds (include/he.h he_KindShared): one record on every machine, without copies,
    /// run alike in the events' region; out of evt by their kind, in the same row and in the total
    sevt,
    /// the markets: the town markets (gm_Markets) and their goods records with the prices
    mkt,
    /// the fights (cmfight.c): each one's simulation and its fighters' copies, which every machine runs, and the
    /// outcomes by party record
    fight,
    /// the forests' plant maps (gm_PlantMaps), by slot
    plant,
    /// the residences' alchemist records (ahm_Alchemists), by slot
    alch,
    /// the carts' routes (rt_Routes), by slot
    route,

    /// the table's tag in the detail file
    pub fn tag(t: Table) []const u8 {
        return switch (t) {
            .time => "time",
            .chars => "c",
            .bld => "b",
            .obj => "obj",
            .off => "o",
            .plr => "p",
            .glob => "g",
            .pos => "pos",
            .party => "party",
            .evt => "e",
            .errand => "er",
            .sevt => "se",
            .mkt => "m",
            .fight => "f",
            .plant => "pl",
            .alch => "al",
            .route => "rt",
        };
    }

    /// the most values of the table's rows: glob's has the World's single records
    pub fn rowValues(t: Table) usize {
        return switch (t) {
            .glob, .plant => max_values,
            else => 192,
        };
    }

    /// the field that names what an entry is, shown with it where it differs (an event's kind, a market record's goods)
    pub fn labelField(t: Table) ?[]const u8 {
        return switch (t) {
            .obj, .evt, .errand, .sevt => "kind",
            .mkt => "item",
            else => null,
        };
    }
};

pub const table_count = @typeInfo(Table).@"enum".field_names.len;

/// the event row's word arrays (src/netsum.c ns_EvtRow) and where they start in the record (include/ai_types.h
/// AIJOB), for naming a word's place
pub const evt_words = [_]struct { name: []const u8, offset: u32 }{
    .{ .name = "w14", .offset = 0x14 },
    .{ .name = "ids", .offset = 0x8c },
    .{ .name = "tail", .offset = 0xac },
};

/// the place in AIJOB of an event row's array element ("tail[3]", "~tail[3]"), null for another field
pub fn evtWordOffset(field: []const u8) ?u32 {
    const name = if (field.len > 0 and field[0] == '~') field[1..] else field;
    const open = std.mem.indexOfScalar(u8, name, '[') orelse return null;
    if (name[name.len - 1] != ']') return null;
    const k = std.fmt.parseInt(u32, name[open + 1 .. name.len - 1], 10) catch return null;
    for (evt_words) |w| {
        if (std.mem.eql(u8, w.name, name[0..open])) return w.offset + k * @sizeOf(u32);
    }
    return null;
}

/// the parts of the summary line, in its order
pub const part_names: [table_count][]const u8 = blk: {
    var names: [table_count][]const u8 = undefined;
    for (&names, 0..) |*n, i| n.* = @tagName(@as(Table, @fromBackingInt(@intCast(i))));
    break :blk names;
};

/// a minute's hashes: per table of the shared values (the parts of the total), of all local values (loc), and the
/// entries in use
pub const Sums = struct {
    part: [table_count]u64 = @splat(fnv64_basis),
    local: u64 = fnv64_basis,
    used: [table_count]u32 = @splat(0),

    /// entry i of table t, in use
    pub fn add(s: *Sums, t: Table, i: u32, r: *const Row) void {
        const h = r.hash();
        const k = @backingInt(t);
        s.used[k] += 1;
        s.part[k] = mix64(mix(s.part[k], i), h.shared);
        s.local = mix64(mix(mix(s.local, k), i), h.local);
    }

    /// entry i of table t, which only this machine has by design: all of it into loc, none into the part
    pub fn addLocal(s: *Sums, t: Table, i: u32, r: *const Row) void {
        const h = r.hash();
        const k = @backingInt(t);
        s.used[k] += 1;
        s.local = mix64(mix64(mix(mix(s.local, k), i), h.local), h.shared);
    }

    /// the hash of the parts every machine must agree on
    pub fn total(s: *const Sums) u64 {
        var h: u64 = fnv64_basis;
        for (s.part) |p| h = mix64(h, p);
        return h;
    }
};

// ---- the format -----------------------------------------------------------------------------------------------------

/// a minute as the lines start: "year <y> <hh>:<mm>"
pub fn formatWhen(buf: *[32]u8, year: i32, hour: u32, minute: i32) []const u8 {
    // C's "%02d": a negative minute with its sign, not zero-padded (a signed width would write '+')
    const text = if (minute < 0)
        std.fmt.bufPrint(buf, "year {d} {d:0>2}:{d}", .{ year, hour, minute })
    else
        std.fmt.bufPrint(buf, "year {d} {d:0>2}:{d:0>2}", .{ year, hour, @as(u32, @intCast(minute)) });
    return text catch unreachable;
}

/// the minute's summary line; rnd and srnd are the two generators' states
pub fn writeSummary(w: *Writer, when: []const u8, s: *const Sums, rnd: u32, srnd: u32) Writer.Error!void {
    try w.print("{s} total={x:0>16}", .{ when, s.total() });
    for (part_names, s.part) |name, p| try w.print(" {s}={x:0>16}", .{ name, p });
    try w.print(" loc={x:0>16} rnd={x:0>8} srnd={x:0>8} nchars={d} nbld={d} nobj={d} nevt={d} nfight={d}\n", .{
        s.local,                          rnd,                              srnd,
        s.used[@backingInt(Table.chars)], s.used[@backingInt(Table.bld)],   s.used[@backingInt(Table.obj)],
        s.used[@backingInt(Table.evt)],   s.used[@backingInt(Table.fight)],
    });
}

/// value k of a row as the detail file writes it: " name=value" (" ~name=value" when local)
pub fn writeValue(w: *Writer, r: *const Row, k: usize) Writer.Error!void {
    try w.writeAll(if (r.loc[k]) " ~" else " ");
    try w.writeAll(std.mem.span(r.name[k]));
    if (r.index[k] >= 0) try w.print("[{d}]", .{r.index[k]});
    try w.writeByte('=');
    const v = r.v[k];
    switch (r.kind[k]) {
        .int => try w.print("{d}", .{@as(i32, @bitCast(v))}),
        .uint => try w.print("{d}", .{v}),
        .hex => try w.print("0x{x}", .{v}),
        .float => {
            var buf: [float_len]u8 = undefined;
            try w.writeAll(formatFloat(&buf, @bitCast(v)));
        },
        .str => {
            try w.writeByte('"');
            for (r.text[k]) |c| {
                if (c < 0x20 or c == '"' or c == '\\' or c >= 0x7f)
                    try w.print("\\x{x:0>2}", .{c})
                else
                    try w.writeByte(c);
            }
            try w.writeByte('"');
        },
    }
}

/// an entry's previous values, for the detail file: as many as its table's rows hold (Table.rowValues), none for a
/// line that writes every value
pub const Prev = struct {
    v: []u32 = &.{},
    /// the previous row's length, 0: the entry was not in use
    n: u32 = 0,
    /// the key the previous row was written with
    key: u32 = 0,
};

/// the detail file's line for an entry of table t, named by its key (its index, an event's id): the values that
/// changed since the last minute (all of a new entry), "-" for an entry no longer in use (row null or empty), nothing
/// when nothing changed. prev keeps the entry's place (an event's slot): a place that holds another key than before
/// ends the old key's entry and starts the new one
pub fn writeDetail(w: *Writer, when: []const u8, t: Table, key: u32, row: ?*const Row, prev: *Prev) Writer.Error!void {
    const n = if (row) |r| r.n else 0;
    if (prev.n != 0 and (n == 0 or prev.key != key)) {
        try w.print("{s} {s} {d} -\n", .{ when, t.tag(), prev.key });
        prev.n = 0;
    }
    if (n == 0) return;
    if (prev.v.len > 0 and n > prev.v.len)
        std.debug.panic("netsum: a row of table {s} has {d} values, more than its {d}", .{
            @tagName(t), n, prev.v.len,
        });
    const r = row.?;
    var started = false;
    for (0..n) |k| {
        if (prev.n == n and prev.v[k] == r.v[k]) continue;
        if (!started) {
            try w.print("{s} {s} {d}", .{ when, t.tag(), key });
            started = true;
        }
        try writeValue(w, r, k);
        if (k < prev.v.len) prev.v[k] = r.v[k];
    }
    if (started) try w.writeByte('\n');
    prev.n = n;
    prev.key = key;
}

/// formatFloat's longest text ("-1.23456789e-38")
pub const float_len = 16;

/// a float as C's "%.9g" writes it with the Windows C runtime (UCRT): 9 significant digits, correctly rounded (ties
/// to even), so that every float reads back as itself; "inf", "nan", "-nan(ind)" (the default NaN), "-nan"
pub fn formatFloat(buf: *[float_len]u8, x: f32) []const u8 {
    const bits: u32 = @bitCast(x);
    const neg = bits >> 31 != 0;
    const exp: u32 = (bits >> 23) & 0xff;
    const frac: u32 = bits & 0x7fffff;
    var w: Writer = .fixed(buf);
    if (exp == 0xff) {
        // the conversion to double quiets a NaN; UCRT tells only the default one apart
        const s = if (frac == 0)
            (if (neg) "-inf" else "inf")
        else if (!neg) "nan" else if (frac & 0x3fffff == 0) "-nan(ind)" else "-nan";
        w.writeAll(s) catch unreachable;
        return w.buffered();
    }
    if (neg) w.writeByte('-') catch unreachable;
    if (exp == 0 and frac == 0) {
        w.writeByte('0') catch unreachable;
        return w.buffered();
    }
    // the exact value: m * 2^e2 = big / 10^k
    const m: u384 = if (exp == 0) frac else frac | 0x800000;
    const e2: i32 = if (exp == 0) -149 else @as(i32, @intCast(exp)) - 150;
    var big: u384 = m;
    var k: i32 = 0;
    if (e2 >= 0) {
        big <<= @intCast(e2);
    } else {
        k = -e2;
        var p: u384 = 1;
        for (0..@intCast(k)) |_| p *= 5;
        big *= p;
    }
    // its decimal digits, most significant first (5^149 * 2^24 < 10^112)
    var all: [120]u8 = undefined;
    var len: usize = 0;
    {
        var rev: [120]u8 = undefined;
        while (big != 0) {
            var chunk: u64 = @intCast(big % 10_000_000_000_000_000_000);
            big /= 10_000_000_000_000_000_000;
            for (0..19) |_| {
                rev[len] = @intCast('0' + chunk % 10);
                len += 1;
                chunk /= 10;
            }
        }
        while (len > 1 and rev[len - 1] == '0') len -= 1;
        for (0..len) |j| all[j] = rev[len - 1 - j];
    }
    // 9 significant digits, rounded to even
    var d: [9]u8 = @splat('0');
    var x10: i32 = @as(i32, @intCast(len)) - 1 - k; // the decimal exponent
    @memcpy(d[0..@min(len, 9)], all[0..@min(len, 9)]);
    if (len > 9) {
        const next = all[9];
        const rest = for (all[10..len]) |c| {
            if (c != '0') break true;
        } else false;
        if (next > '5' or (next == '5' and (rest or (d[8] - '0') % 2 == 1))) {
            var j: usize = 9;
            while (j > 0) {
                j -= 1;
                if (d[j] != '9') {
                    d[j] += 1;
                    break;
                }
                d[j] = '0';
            } else {
                d[0] = '1';
                x10 += 1;
            }
        }
    }
    var nd: usize = 9; // the digits without trailing zeros
    while (nd > 1 and d[nd - 1] == '0') nd -= 1;
    if (x10 < -4 or x10 >= 9) {
        w.writeByte(d[0]) catch unreachable;
        if (nd > 1) {
            w.writeByte('.') catch unreachable;
            w.writeAll(d[1..nd]) catch unreachable;
        }
        w.print("e{c}{d:0>2}", .{ @as(u8, if (x10 < 0) '-' else '+'), @abs(x10) }) catch unreachable;
    } else if (x10 >= 0) {
        const int_len: usize = @intCast(x10 + 1);
        w.writeAll(d[0..int_len]) catch unreachable;
        if (nd > int_len) {
            w.writeByte('.') catch unreachable;
            w.writeAll(d[int_len..nd]) catch unreachable;
        }
    } else {
        w.writeAll("0.") catch unreachable;
        w.splatByteAll('0', @intCast(-x10 - 1)) catch unreachable;
        w.writeAll(d[0..nd]) catch unreachable;
    }
    return w.buffered();
}

// ---- the ticks (a desync record's netsum-p<k>.ticks, src/zig/netsum_c.zig's tick ring) ------------------------------

/// a town body at a tick: its key (bodyKey) and its place and angles (x y z, rotation x y z) by their bits
pub const TickBody = struct {
    key: u32,
    v: [6]u32,
};

pub const tick_fields = [_][]const u8{ "x", "y", "z", "rx", "ry", "rz" };

/// a body's key at every tick and on every machine: its name's FNV-32 with its rank among the bodies of that name in
/// the step's order (ch.c ch_Order), as a shared script's figures share a name and their slots are each machine's
pub fn bodyKey(name_hash: u32, nth: u32) u32 {
    return name_hash ^ (nth *% 0x9e3779b1);
}

/// the tick's hash of its bodies, in the step's order
pub fn tickHash(bodies: []const TickBody) u64 {
    var h: u64 = fnv64_basis;
    for (bodies) |b| {
        h = mix(h, b.key);
        for (b.v) |v| h = mix(h, v);
    }
    return h;
}

/// "tick <step> year <y> <hh>:<mm> total=<16 hex> bodies=<n>"
pub fn writeTickHead(w: *Writer, step: u32, when: []const u8, total: u64, n: usize) Writer.Error!void {
    try w.print("tick {d} {s} total={x:0>16} bodies={d}\n", .{ step, when, total, n });
}

/// " <key 8 hex> x y z rx ry rz", the floats as %.9g
pub fn writeTickBody(w: *Writer, b: TickBody) Writer.Error!void {
    try w.print(" {x:0>8}", .{b.key});
    for (b.v) |v| {
        var buf: [float_len]u8 = undefined;
        try w.print(" {s}", .{formatFloat(&buf, @bitCast(v))});
    }
    try w.writeByte('\n');
}

/// " <key 8 hex> -": the body is gone
pub fn writeTickGone(w: *Writer, key: u32) Writer.Error!void {
    try w.print(" {x:0>8} -\n", .{key});
}

/// a ticks file's tick: its head and its bodies, all of them (the file writes a tick's changes since the one before)
pub const Tick = struct {
    /// the sim step (src/netsum.c netsum_Tick)
    step: u32,
    when: []const u8,
    total: u64,
    bodies: std.AutoArrayHashMapUnmanaged(u32, [6]u32) = .empty,
};

pub const Ticks = struct {
    ticks: []Tick,
    names: std.AutoHashMapUnmanaged(u32, []const u8),

    pub fn name(t: Ticks, key: u32) []const u8 {
        return t.names.get(key) orelse "?";
    }
};

/// reads a ticks file: its names and its ticks, each with all its bodies (the lines' changes applied)
pub fn parseTicks(arena: std.mem.Allocator, text: []const u8) !Ticks {
    var list: std.ArrayList(Tick) = .empty;
    var names: std.AutoHashMapUnmanaged(u32, []const u8) = .empty;
    var lines = std.mem.splitScalar(u8, text, '\n');
    while (lines.next()) |raw| {
        const line = std.mem.trimEnd(u8, raw, "\r");
        if (std.mem.startsWith(u8, line, "body ")) {
            var it = std.mem.tokenizeScalar(u8, line[5..], ' ');
            const key = std.fmt.parseInt(u32, it.next() orelse continue, 16) catch continue;
            try names.put(arena, key, it.rest());
        } else if (std.mem.startsWith(u8, line, "tick ")) {
            var it = std.mem.tokenizeScalar(u8, line[5..], ' ');
            const n = std.fmt.parseInt(u32, it.next() orelse continue, 10) catch continue;
            const rest = it.rest();
            const sp = std.mem.indexOf(u8, rest, " total=") orelse continue;
            var t: Tick = .{ .step = n, .when = rest[0..sp], .total = 0 };
            var fields = std.mem.tokenizeScalar(u8, rest[sp + 1 ..], ' ');
            const total = fields.next() orelse continue;
            t.total = std.fmt.parseInt(u64, total["total=".len..], 16) catch continue;
            if (list.items.len > 0) t.bodies = try list.items[list.items.len - 1].bodies.clone(arena);
            try list.append(arena, t);
        } else if (std.mem.startsWith(u8, line, " ") and list.items.len > 0) {
            const t = &list.items[list.items.len - 1];
            var it = std.mem.tokenizeScalar(u8, line, ' ');
            const key = std.fmt.parseInt(u32, it.next() orelse continue, 16) catch continue;
            const first = it.next() orelse continue;
            if (std.mem.eql(u8, first, "-")) {
                _ = t.bodies.orderedRemove(key);
                continue;
            }
            var v: [6]u32 = undefined;
            v[0] = @bitCast(std.fmt.parseFloat(f32, first) catch continue);
            for (v[1..]) |*x| x.* = @bitCast(std.fmt.parseFloat(f32, it.next() orelse "0") catch 0);
            try t.bodies.put(arena, key, v);
        }
    }
    return .{ .ticks = list.items, .names = names };
}

// ---- reading the lines (tools/netsum_diff.zig) ----------------------------------------------------------------------

/// a line's minute prefix: "year <y> <hh>:<mm>" and the rest after it; null when the line has none
pub fn splitWhen(line: []const u8) ?struct { when: []const u8, rest: []const u8 } {
    if (!std.mem.startsWith(u8, line, "year ")) return null;
    const sp1 = std.mem.indexOfScalarPos(u8, line, 5, ' ') orelse return null;
    const sp2 = std.mem.indexOfScalarPos(u8, line, sp1 + 1, ' ') orelse line.len;
    if (std.mem.indexOfScalar(u8, line[sp1 + 1 .. sp2], ':') == null) return null;
    return .{ .when = line[0..sp2], .rest = if (sp2 < line.len) line[sp2 + 1 ..] else "" };
}

/// the minute as numbers, for ordering the detail lines (year, hour, minute)
pub fn whenKey(when: []const u8) ?[3]i64 {
    var it = std.mem.tokenizeAny(u8, when, " :");
    if (!std.mem.eql(u8, it.next() orelse return null, "year")) return null;
    var k: [3]i64 = undefined;
    for (&k) |*v| v.* = std.fmt.parseInt(i64, it.next() orelse return null, 10) catch return null;
    return k;
}

/// a field of a line: its name (with "~" for a local one) and its value as written
pub const Field = struct { name: []const u8, value: []const u8 };

/// the fields of a line after its minute (a detail line's after "<table> <index>"): name=value pairs, a value in
/// quotes may hold blanks (writeValue escapes quotes and backslashes in it)
pub fn nextField(s: []const u8, pos: *usize) ?Field {
    var i = pos.*;
    while (i < s.len and s[i] == ' ') i += 1;
    if (i >= s.len) return null;
    const eq = std.mem.indexOfScalarPos(u8, s, i, '=') orelse return null;
    const name = s[i..eq];
    var j = eq + 1;
    if (j < s.len and s[j] == '"') {
        j = (std.mem.indexOfScalarPos(u8, s, j + 1, '"') orelse s.len - 1) + 1;
    } else {
        while (j < s.len and s[j] != ' ') j += 1;
    }
    pos.* = j;
    return .{ .name = name, .value = s[eq + 1 .. j] };
}

// ---- the command line -----------------------------------------------------------------------------------------------

/// the NETSUM flags of a command line (include/netsum.h)
pub const Command = struct {
    on: bool = false,
    detail: bool = false,
    /// NETSUM="prefix" or NETSUM=prefix (to the next blank); may be empty
    prefix: ?[]const u8 = null,
};

pub fn parseCommand(cmd: []const u8) Command {
    if (std.mem.indexOf(u8, cmd, "NETSUM") == null) return .{};
    var c: Command = .{ .on = true, .detail = std.mem.indexOf(u8, cmd, "NETSUMDETAIL") != null };
    if (std.mem.indexOf(u8, cmd, "NETSUM=\"")) |p| {
        const s = cmd[p + 8 ..];
        c.prefix = s[0 .. std.mem.indexOfScalar(u8, s, '"') orelse s.len];
    } else if (std.mem.indexOf(u8, cmd, "NETSUM=")) |p| {
        // unquoted, to the next blank: a program that starts the game cannot pass quotes (Windows escapes them)
        const s = cmd[p + 7 ..];
        c.prefix = s[0 .. std.mem.indexOfScalar(u8, s, ' ') orelse s.len];
    }
    return c;
}

// ---- tests ----------------------------------------------------------------------------------------------------------

const testing = std.testing;

fn floatText(x: f32) []const u8 {
    const S = struct {
        var buf: [float_len]u8 = undefined;
    };
    return formatFloat(&S.buf, x);
}

test "formatFloat writes %.9g" {
    const cases = [_]struct { f32, []const u8 }{
        .{ 0.0, "0" },                          .{ -0.0, "-0" },
        .{ 1.0, "1" },                          .{ 0.5, "0.5" },
        .{ 0.2, "0.200000003" },                .{ -1.5, "-1.5" },
        .{ 1234567.125, "1234567.12" },         .{ 1234567.375, "1234567.38" },
        .{ 1048576.125, "1048576.12" },         .{ 123456789.0, "123456792" },
        .{ 1e9, "1e+09" },                      .{ 1e20, "1.00000002e+20" },
        .{ 1e-5, "9.99999975e-06" },            .{ 0.0001, "9.99999975e-05" },
        .{ 1.401298464e-45, "1.40129846e-45" }, .{ 3.4028235e38, "3.40282347e+38" },
        .{ 999999999.0, "1e+09" },              .{ 99999.9922, "99999.9922" },
    };
    for (cases) |c| try testing.expectEqualStrings(c[1], floatText(c[0]));
    const nans = [_]struct { u32, []const u8 }{
        .{ 0x7f800000, "inf" },       .{ 0xff800000, "-inf" }, .{ 0x7fc00000, "nan" },  .{ 0x7f800001, "nan" },
        .{ 0xffc00000, "-nan(ind)" }, .{ 0xffc00001, "-nan" }, .{ 0xff800001, "-nan" }, .{ 0xffffffff, "-nan" },
    };
    for (nans) |c| try testing.expectEqualStrings(c[1], floatText(@bitCast(c[0])));
}

extern "c" fn snprintf(buf: [*]u8, size: usize, fmt: [*:0]const u8, ...) c_int;

test "formatFloat agrees with the C runtime's %.9g" {
    const builtin = @import("builtin");
    if (builtin.os.tag != .windows or !builtin.link_libc) return error.SkipZigTest; // UCRT's output
    var prng: std.Random.DefaultPrng = .init(0x6e657473);
    const rand = prng.random();
    var c_buf: [64]u8 = undefined;
    for (0..200_000) |i| {
        const bits: u32 = if (i < 2000) @intCast(i) else rand.int(u32);
        const x: f32 = @bitCast(bits);
        if (std.math.isNan(x)) continue;
        const n = snprintf(&c_buf, c_buf.len, "%.9g", @as(f64, x));
        testing.expectEqualStrings(c_buf[0..@intCast(n)], floatText(x)) catch |err| {
            std.debug.print("bits 0x{x:0>8}\n", .{bits});
            return err;
        };
    }
}

test "the row hashes its shared and local values apart" {
    var r: Row = .{};
    r.int("a", -1);
    r.local = true;
    r.uint("b", 7);
    r.local = false;
    r.hex("c", 0x10);
    const h = r.hash();
    try testing.expectEqual(mix(mix(fnv64_basis, 0xffffffff), 0x10), h.shared);
    try testing.expectEqual(mix(fnv64_basis, 7), h.local);
    try testing.expectEqual(@as(u32, 0x811c9dc5), fnv32(""));
    try testing.expectEqual(@as(u32, 0xe40c292c), fnv32("a"));
}

test "a detail line reads back as the row" {
    var r: Row = .{};
    r.int("id", -3);
    r.uint("kind", 4000000000);
    r.hex("flags", 0xabc);
    r.floats("mood", &.{ 0.2, -1.5e-7 });
    r.str("first", "Hans \"P\"\\\xe4\x00junk");
    r.local = true;
    r.ints("ref", &.{ 5, -6 });
    var vals: [16]u32 = undefined;
    var prev: Prev = .{ .v = &vals };
    var buf: [512]u8 = undefined;
    var w: Writer = .fixed(&buf);
    try writeDetail(&w, "year 1 08:05", .chars, 17, &r, &prev);
    const line = w.buffered();
    try testing.expectEqualStrings("year 1 08:05 c 17 id=-3 kind=4000000000 flags=0xabc mood[0]=0.200000003 " ++
        "mood[1]=-1.50000005e-07 first=\"Hans \\x22P\\x22\\x5c\\xe4\" ~ref[0]=5 ~ref[1]=-6\n", line);

    const sw = splitWhen(line[0 .. line.len - 1]).?;
    try testing.expectEqualStrings("year 1 08:05", sw.when);
    try testing.expectEqual([3]i64{ 1, 8, 5 }, whenKey(sw.when).?);
    try testing.expectEqualStrings("c 17 ", sw.rest[0..5]);
    var pos: usize = 5;
    var k: usize = 0;
    while (nextField(sw.rest, &pos)) |f| : (k += 1) {
        const name = if (f.name[0] == '~') f.name[1..] else f.name;
        try testing.expectEqual(r.loc[k], f.name[0] == '~');
        try testing.expect(std.mem.startsWith(u8, name, std.mem.span(r.name[k])));
        const v: u32 = switch (r.kind[k]) {
            .int => @bitCast(try std.fmt.parseInt(i32, f.value, 10)),
            .uint => try std.fmt.parseInt(u32, f.value, 10),
            .hex => try std.fmt.parseInt(u32, f.value[2..], 16),
            .float => @bitCast(try std.fmt.parseFloat(f32, f.value)),
            .str => blk: {
                var text: [32]u8 = undefined;
                var n: usize = 0;
                var j: usize = 1;
                while (j < f.value.len - 1) : (n += 1) {
                    if (f.value[j] == '\\') {
                        text[n] = try std.fmt.parseInt(u8, f.value[j + 2 .. j + 4], 16);
                        j += 4;
                    } else {
                        text[n] = f.value[j];
                        j += 1;
                    }
                }
                break :blk fnv32(text[0..n]);
            },
        };
        try testing.expectEqual(r.v[k], v);
    }
    try testing.expectEqual(@as(usize, r.n), k);

    // the next minute: only the changed value; then the entry gone
    r.v[0] = @bitCast(@as(i32, 9));
    w = .fixed(&buf);
    try writeDetail(&w, "year 1 08:06", .chars, 17, &r, &prev);
    try writeDetail(&w, "year 1 08:07", .chars, 17, &r, &prev);
    try writeDetail(&w, "year 1 08:08", .chars, 17, null, &prev);
    try writeDetail(&w, "year 1 08:09", .chars, 17, null, &prev);
    try testing.expectEqualStrings("year 1 08:06 c 17 id=9\nyear 1 08:08 c 17 -\n", w.buffered());
}

test "a summary line reads back as its sums" {
    var r: Row = .{};
    r.int("year", 1);
    var s: Sums = .{};
    s.add(.time, 0, &r);
    s.add(.chars, 3, &r);
    s.add(.chars, 5, &r);
    s.add(.bld, 1, &r);
    var when_buf: [32]u8 = undefined;
    const when = formatWhen(&when_buf, 1, 8, 5);
    try testing.expectEqualStrings("year 1 08:05", when);
    var neg_buf: [32]u8 = undefined;
    try testing.expectEqualStrings("year -1 23:-5", formatWhen(&neg_buf, -1, 23, -5));
    var buf: [512]u8 = undefined;
    var w: Writer = .fixed(&buf);
    try writeSummary(&w, when, &s, 0x12, 0xabcdef01);
    const line = w.buffered();
    try testing.expect(line[line.len - 1] == '\n');
    const sw = splitWhen(line[0 .. line.len - 1]).?;
    try testing.expectEqualStrings(when, sw.when);
    var pos: usize = 0;
    const Want = struct { []const u8, u64, u8 }; // key, value, its hex digits (0: decimal)
    var want: [table_count + 9]Want = undefined;
    want[0] = .{ "total", s.total(), 16 };
    for (part_names, s.part, 1..) |name, p, k| want[k] = .{ name, p, 16 };
    want[table_count + 1 ..].* = .{
        .{ "loc", s.local, 16 }, .{ "rnd", 0x12, 8 }, .{ "srnd", 0xabcdef01, 8 }, .{ "nchars", 2, 0 },
        .{ "nbld", 1, 0 },       .{ "nobj", 0, 0 },   .{ "nevt", 0, 0 },          .{ "nfight", 0, 0 },
    };
    for (want) |e| {
        const f = nextField(sw.rest, &pos).?;
        try testing.expectEqualStrings(e[0], f.name);
        try testing.expectEqual(e[1], try std.fmt.parseInt(u64, f.value, if (e[2] == 0) 10 else 16));
        if (e[2] != 0) try testing.expectEqual(@as(usize, e[2]), f.value.len);
    }
    try testing.expect(nextField(sw.rest, &pos) == null);
    try testing.expectEqual(fnv64_basis, s.part[@backingInt(Table.off)]);
}

test "the fight is in the total, its count in the line" {
    var r: Row = .{};
    r.int("clock", 5);
    var a: Sums = .{};
    const b: Sums = .{};
    a.add(.fight, 0, &r);
    try testing.expect(b.total() != a.total());
    var buf: [512]u8 = undefined;
    var w: Writer = .fixed(&buf);
    try writeSummary(&w, "year 0 08:00", &a, 0, 0);
    try testing.expect(std.mem.endsWith(u8, w.buffered(), " nfight=1\n"));
}

test "an entry only this machine has goes to loc, not the total, and is counted" {
    var r: Row = .{};
    r.int("id", 7);
    r.local = true;
    r.int("exSlot", 3);
    var a: Sums = .{};
    const b: Sums = .{};
    a.addLocal(.evt, 7, &r);
    try testing.expectEqual(b.total(), a.total());
    try testing.expect(a.local != b.local);
    var buf: [512]u8 = undefined;
    var w: Writer = .fixed(&buf);
    try writeSummary(&w, "year 0 08:00", &a, 0, 0);
    try testing.expect(std.mem.endsWith(u8, w.buffered(), " nevt=1 nfight=0\n"));
}

test "the markets and every table of events are in the total" {
    var r: Row = .{};
    r.int("x", 5);
    for ([_]Table{ .evt, .errand, .sevt, .mkt }) |t| {
        var a: Sums = .{};
        const b: Sums = .{};
        a.add(t, 0, &r);
        try testing.expect(b.total() != a.total());
    }
}

test "a place that holds another key ends the old entry and writes the new one whole" {
    var r: Row = .{};
    r.int("id", 40);
    r.int("stage", 1);
    var vals: [16]u32 = undefined;
    var prev: Prev = .{ .v = &vals };
    var buf: [512]u8 = undefined;
    var w: Writer = .fixed(&buf);
    try writeDetail(&w, "year 1 08:00", .evt, 40, &r, &prev);
    try writeDetail(&w, "year 1 08:01", .evt, 40, &r, &prev);
    r.v[0] = 41;
    try writeDetail(&w, "year 1 08:02", .evt, 41, &r, &prev);
    try writeDetail(&w, "year 1 08:03", .evt, 0, null, &prev);
    try testing.expectEqualStrings("year 1 08:00 e 40 id=40 stage=1\nyear 1 08:02 e 40 -\n" ++
        "year 1 08:02 e 41 id=41 stage=1\nyear 1 08:03 e 41 -\n", w.buffered());
}

test "evtWordOffset names a word's place in the record" {
    try testing.expectEqual(@as(?u32, 0xb8), evtWordOffset("tail[3]"));
    try testing.expectEqual(@as(?u32, 0x14), evtWordOffset("~w14[0]"));
    try testing.expectEqual(@as(?u32, 0x90), evtWordOffset("ids[1]"));
    try testing.expectEqual(@as(?u32, null), evtWordOffset("stage"));
    try testing.expectEqual(@as(?u32, null), evtWordOffset("mood[1]"));
}

test "the objects are in the total, named by objId and kind" {
    var r: Row = .{};
    r.int("objId", 5001);
    r.uint("kind", 12);
    r.hex("flags13", 0x20);
    var a: Sums = .{};
    const b: Sums = .{};
    a.add(.obj, 5001, &r);
    try testing.expect(b.total() != a.total());
    try testing.expectEqual(@as(u32, 1), a.used[@backingInt(Table.obj)]);
    var c: Sums = .{};
    c.add(.obj, 5002, &r);
    try testing.expect(c.total() != a.total());
    try testing.expectEqualStrings("kind", Table.obj.labelField().?);
    var vals: [16]u32 = undefined;
    var prev: Prev = .{ .v = &vals };
    var buf: [512]u8 = undefined;
    var w: Writer = .fixed(&buf);
    try writeDetail(&w, "year 1 08:00", .obj, 5001, &r, &prev);
    r.v[2] = 0;
    try writeDetail(&w, "year 1 08:01", .obj, 5001, &r, &prev);
    try testing.expectEqualStrings("year 1 08:00 obj 5001 objId=5001 kind=12 flags13=0x20\n" ++
        "year 1 08:01 obj 5001 flags13=0x0\n", w.buffered());
}

test "the positions are in the total" {
    var r: Row = .{};
    r.int("x", 5);
    var a: Sums = .{};
    const b: Sums = .{};
    a.add(.pos, 0, &r);
    try testing.expect(b.total() != a.total());
}

test "parseCommand reads the flags and the prefix" {
    try testing.expectEqual(Command{}, parseCommand("DIRECTWINDOW MULTI"));
    const a = parseCommand("MULTI NETSUM");
    try testing.expect(a.on and !a.detail and a.prefix == null);
    const b = parseCommand("NETSUMDETAIL NETSUM=\"C:\\LOGS\\RUN A\" X");
    try testing.expect(b.on and b.detail);
    try testing.expectEqualStrings("C:\\LOGS\\RUN A", b.prefix.?);
    try testing.expectEqualStrings("REPLAY", parseCommand("NETSUMDETAIL NETSUM=REPLAY MULTI").prefix.?);
    try testing.expectEqualStrings("END", parseCommand("NETSUM=END").prefix.?);
    try testing.expectEqualStrings("OPEN", parseCommand("NETSUM=\"OPEN").prefix.?);
}

test "a ticks file reads back as its ticks, each with all its bodies" {
    var buf: [1024]u8 = undefined;
    var w: Writer = .fixed(&buf);
    const a: TickBody = .{ .key = bodyKey(fnv32("sp_1"), 0), .v = @bitCast([6]f32{ 1.5, 2, 3, 0, 1.25, 0 }) };
    const b: TickBody = .{ .key = bodyKey(fnv32("sp_1"), 1), .v = @bitCast([6]f32{ -4, 5, 6, 0, 0.1, 0 }) };
    try w.print("body {x:0>8} sp_1 c3\n", .{a.key});
    try writeTickHead(&w, 7, "year 0 19:37", tickHash(&.{ a, b }), 2);
    try writeTickBody(&w, a);
    try writeTickBody(&w, b);
    try writeTickHead(&w, 8, "year 0 19:37", tickHash(&.{a}), 1);
    try writeTickGone(&w, b.key);
    var arena = std.heap.ArenaAllocator.init(testing.allocator);
    defer arena.deinit();
    const t = try parseTicks(arena.allocator(), w.buffered());
    try testing.expectEqual(@as(usize, 2), t.ticks.len);
    try testing.expectEqual(@as(u32, 8), t.ticks[1].step);
    try testing.expectEqualStrings("year 0 19:37", t.ticks[1].when);
    try testing.expectEqual(tickHash(&.{a}), t.ticks[1].total);
    try testing.expectEqual(@as(usize, 2), t.ticks[0].bodies.count());
    try testing.expectEqualSlices(u32, &b.v, &t.ticks[0].bodies.get(b.key).?);
    try testing.expectEqual(@as(usize, 1), t.ticks[1].bodies.count());
    try testing.expectEqualStrings("sp_1 c3", t.name(a.key));
    try testing.expect(a.key != b.key);
}
