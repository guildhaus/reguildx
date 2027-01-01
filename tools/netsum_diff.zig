//! Compares the checksum logs of the machines of one network game (include/netsum.h, src/netsum.c):
//! `zig build netsum-diff -- [--local] [--max N] <netsum-p0.log> <netsum-p1.log> ...`; a desync
//! record's folder (include/desync.h) in place of a log stands for the log in it.
//!
//! The logs are matched minute by minute ("year <y> <hh>:<mm>"). The first minute whose total differs is reported with
//! the parts that differ (time, chars, bld, obj, off, plr, glob, pos, party, evt, errand, sevt, mkt, fight, plant,
//! alch, route). Where a log has its .detail file next to it, both states are rebuilt up to that minute from the field
//! changes and the entries and fields that differ are listed: "c 17" a character (ai_Chars index), "b 5" a building,
//! "obj 5001 kind=12" an object by its objId with its kind (its fields, its container inBld / inChr, the object holding
//! it, the next of its list), "o" an office, "p" a player record, "g" the id counters, "pos 3" a body in the town,
//! "party 2" a scene party record, "e 1234 kind=0xf" an event by its id with its kind (a word of its tail with its
//! place there, as include/he_tail.h counts: "tail[3] +0xc"), "er 1234 kind=0x4" one of the AI's errands, as an event,
//! "se 1234 kind=0x80" an event of a shared kind, "m 87" a market's goods record (its block times 86, then the record
//! + 1), "f 0" the first fight slot's simulation and "f 1" .. "f 32" its fighters' copies, "f 33" the next slot's, "pl
//! 3" a plant map, "al 3" an alchemist record, "rt 3" a route, by slot.
//! Local fields (written ~name: the AI decisions of the owning machine, presentation) may differ by design; they
//! are counted, and listed with --local. An entry whose fields are all local (a news box) is local too.
//!
//! --ignore name[,name...] leaves known differences aside (a field name without its [index], e.g. budget): the
//! detail files are then walked minute by minute and the first minute is reported at which another field differs.
//! A part's name (e.g. plr) leaves the part aside: the minutes are compared by the other parts, and its table's
//! entries are not listed.
//!
//! Exit code: 0 the logs agree, 1 they differ, 2 a usage or read error (or no minute in common).

const std = @import("std");
const Io = std.Io;
const Dir = std.Io.Dir;
const Allocator = std.mem.Allocator;
/// the log's format, as the game writes it (src/zig/netsum.zig)
const netsum = @import("netsum");

/// the parts of the summary line, in its order
pub const shared_parts = netsum.part_names;

/// what is judged: the parts and fields left aside (--ignore)
pub const Options = struct {
    ignore: []const []const u8 = &.{},
};

/// one summary line: its minute ("year <y> <hh>:<mm>", as written) and its key=value pairs
pub const Minute = struct {
    when: []const u8,
    total: []const u8,
    values: std.StringArrayHashMapUnmanaged([]const u8),

    pub fn value(m: Minute, key: []const u8) []const u8 {
        return m.values.get(key) orelse "";
    }
};

pub const splitWhen = netsum.splitWhen;
pub const whenKey = netsum.whenKey;

fn whenOrder(a: netsum.When, b: netsum.When) std.math.Order {
    return std.mem.order(i64, &a, &b);
}

/// the summary lines of a log (notes '#' and other lines skipped)
pub fn parseLog(arena: Allocator, text: []const u8) ![]Minute {
    var list: std.ArrayList(Minute) = .empty;
    var lines = std.mem.tokenizeAny(u8, text, "\r\n");
    while (lines.next()) |line| {
        if (line.len == 0 or line[0] == '#') continue;
        const w = splitWhen(line) orelse continue;
        var m: Minute = .{ .when = w.when, .total = "", .values = .empty };
        var it = std.mem.tokenizeScalar(u8, w.rest, ' ');
        while (it.next()) |kv| {
            const eq = std.mem.indexOfScalar(u8, kv, '=') orelse continue;
            try m.values.put(arena, kv[0..eq], kv[eq + 1 ..]);
        }
        m.total = m.value("total");
        try list.append(arena, m);
    }
    return list.items;
}

pub const Field = netsum.Field;
pub const nextField = netsum.nextField;

pub const Fields = std.StringArrayHashMapUnmanaged([]const u8);

/// a detail line's entry ("c 17") from the line after its minute
pub fn entryKey(rest: []const u8) []const u8 {
    const sp1 = std.mem.indexOfScalar(u8, rest, ' ') orelse return rest;
    const sp2 = std.mem.indexOfScalarPos(u8, rest, sp1 + 1, ' ') orelse rest.len;
    return rest[0..sp2];
}

/// the state rebuilt from a detail file: per entry ("c 17") its fields
pub const State = struct {
    entries: std.StringArrayHashMapUnmanaged(Fields) = .empty,

    /// applies one detail line (after its minute): "<table> <index> -" ends the entry, else the fields change
    pub fn apply(st: *State, arena: Allocator, rest: []const u8) !void {
        if (std.mem.indexOfScalar(u8, rest, ' ') == null) return;
        const key = entryKey(rest);
        const body = if (key.len < rest.len) rest[key.len + 1 ..] else "";
        if (std.mem.eql(u8, std.mem.trim(u8, body, " "), "-")) {
            _ = st.entries.orderedRemove(key);
            return;
        }
        const gop = try st.entries.getOrPut(arena, key);
        if (!gop.found_existing) gop.value_ptr.* = .empty;
        var pos: usize = 0;
        while (nextField(body, &pos)) |f| try gop.value_ptr.put(arena, f.name, f.value);
    }
};

/// the state of a detail file at the end of the minute `until` (its lines up to and with it)
pub fn replay(arena: Allocator, text: []const u8, until: netsum.When) !State {
    var st: State = .{};
    var lines = std.mem.tokenizeAny(u8, text, "\r\n");
    while (lines.next()) |line| {
        const w = splitWhen(line) orelse continue;
        const k = whenKey(w.when) orelse continue;
        if (whenOrder(k, until) == .gt) break;
        try st.apply(arena, w.rest);
    }
    return st;
}

/// a difference of two states: an entry only one has, or a field of an entry
pub const Difference = struct {
    entry: []const u8,
    field: ?[]const u8, // null: the entry is in one state only
    a: []const u8, // the value in the first state ("" when it has none)
    b: []const u8,
    local: bool,
    /// what the entry is (Table.labelField: an event's kind, a market record's goods), "" for none
    label: []const u8 = "",
};

/// whether every field of an entry is local: an entry only one machine has by design (a one-machine event)
fn allLocal(f: Fields) bool {
    for (f.keys()) |name| if (name.len == 0 or name[0] != '~') return false;
    return true;
}

/// the table of an entry ("e 1234"), by its tag
fn tableOf(entry: []const u8) ?netsum.Table {
    const tag = entry[0 .. std.mem.indexOfScalar(u8, entry, ' ') orelse entry.len];
    for (std.enums.values(netsum.Table)) |table| {
        if (std.mem.eql(u8, table.tag(), tag)) return table;
    }
    return null;
}

/// an entry's label field (Table.labelField, shared or local) from either state
fn entryLabel(key: []const u8, fa: ?Fields, fb: ?Fields) []const u8 {
    const table = tableOf(key) orelse return "";
    const name = table.labelField() orelse return "";
    for ([_]?Fields{ fa, fb }) |f| {
        const fields = f orelse continue;
        if (fields.get(name)) |v| return v;
        var local: [32]u8 = undefined;
        if (name.len < local.len) {
            local[0] = '~';
            @memcpy(local[1 .. name.len + 1], name);
            if (fields.get(local[0 .. name.len + 1])) |v| return v;
        }
    }
    return "";
}

/// the differences of one entry in two states (null: not in use there)
fn diffEntry(arena: Allocator, out: *std.ArrayList(Difference), key: []const u8, fa: ?Fields, fb: ?Fields) !void {
    const start = out.items.len;
    defer {
        const label = entryLabel(key, fa, fb);
        for (out.items[start..]) |*d| d.label = label;
    }
    const a = fa orelse {
        const b = fb orelse return;
        return out.append(arena, .{ .entry = key, .field = null, .a = "-", .b = "in use", .local = allLocal(b) });
    };
    const b = fb orelse
        return out.append(arena, .{ .entry = key, .field = null, .a = "in use", .b = "-", .local = allLocal(a) });
    for (a.keys(), a.values()) |name, va| {
        const vb = b.get(name) orelse "";
        if (!std.mem.eql(u8, va, vb)) try out.append(arena, .{ .entry = key, .field = name, .a = va, .b = vb, .local = name.len > 0 and name[0] == '~' });
    }
    for (b.keys(), b.values()) |name, vb| {
        if (!a.contains(name)) try out.append(arena, .{ .entry = key, .field = name, .a = "", .b = vb, .local = name.len > 0 and name[0] == '~' });
    }
}

/// the differences of two states, entries in the first state's order then the second's own
pub fn diffStates(arena: Allocator, a: State, b: State) ![]Difference {
    var out: std.ArrayList(Difference) = .empty;
    for (a.entries.keys(), a.entries.values()) |key, fa| try diffEntry(arena, &out, key, fa, b.entries.get(key));
    for (b.entries.keys(), b.entries.values()) |key, fb| {
        if (!a.entries.contains(key)) try diffEntry(arena, &out, key, null, fb);
    }
    return out.items;
}

/// a field name as --ignore names it: without the local mark and the [index]
pub fn baseName(name: []const u8) []const u8 {
    const n = if (name.len > 0 and name[0] == '~') name[1..] else name;
    return n[0 .. std.mem.indexOfScalar(u8, n, '[') orelse n.len];
}

/// the detail file's table tag of a part of the total named by --ignore, null for a field's name
pub fn partTag(name: []const u8) ?[]const u8 {
    const table = std.meta.stringToEnum(netsum.Table, name) orelse return null;
    return table.tag();
}

fn isPart(name: []const u8) bool {
    return partTag(name) != null;
}

fn ignored(name: []const u8, ignore: []const []const u8) bool {
    for (ignore) |i| if (std.mem.eql(u8, i, name)) return true;
    return false;
}

/// a difference that counts: not local, not of an ignored field or part
pub fn counts(d: Difference, o: Options) bool {
    if (d.local) return false;
    const table = d.entry[0 .. std.mem.indexOfScalar(u8, d.entry, ' ') orelse d.entry.len];
    for (o.ignore) |name| if (partTag(name)) |tag| if (std.mem.eql(u8, table, tag)) return false;
    const f = d.field orelse return true;
    for (o.ignore) |name| if (std.mem.eql(u8, baseName(f), name)) return false;
    return true;
}

/// a detail file read minute by minute: its state, and the entries the last minutes changed
pub const Walker = struct {
    lines: std.mem.TokenIterator(u8, .any),
    pending: ?[]const u8 = null,
    state: State = .{},

    pub fn init(text: []const u8) Walker {
        return .{ .lines = std.mem.tokenizeAny(u8, text, "\r\n") };
    }

    /// applies the lines up to and with the minute `until`, the entries they change added to `touched`
    pub fn advance(
        w: *Walker,
        arena: Allocator,
        until: netsum.When,
        touched: *std.StringArrayHashMapUnmanaged(void),
    ) !void {
        while (true) {
            const line = w.pending orelse (w.lines.next() orelse return);
            w.pending = null;
            const sw = splitWhen(line) orelse continue;
            const k = whenKey(sw.when) orelse continue;
            if (whenOrder(k, until) == .gt) {
                w.pending = line;
                return;
            }
            try w.state.apply(arena, sw.rest);
            try touched.put(arena, entryKey(sw.rest), {});
        }
    }
};

/// firstCounting's finding: the minute, the other log's index and its differences from the first
pub const Counting = struct { when: []const u8, other: usize, diffs: []Difference };

/// the first minute (of `minutes`, in order) at which a counting difference shows between the first detail file and
/// another, with those differences; null when there is none
pub fn firstCounting(arena: Allocator, details: []const []const u8, minutes: []const Minute, o: Options) !?Counting {
    const walkers = try arena.alloc(Walker, details.len);
    for (walkers, details) |*w, d| w.* = Walker.init(d);
    for (minutes) |m| {
        const until = whenKey(m.when) orelse continue;
        var touched: std.StringArrayHashMapUnmanaged(void) = .empty;
        for (walkers) |*w| try w.advance(arena, until, &touched);
        for (walkers[1..], 1..) |w, wi| {
            var all: std.ArrayList(Difference) = .empty;
            for (touched.keys()) |key| try diffEntry(arena, &all, key, walkers[0].state.entries.get(key), w.state.entries.get(key));
            var kept: std.ArrayList(Difference) = .empty;
            for (all.items) |d| if (counts(d, o)) try kept.append(arena, d);
            if (kept.items.len > 0) return .{ .when = m.when, .other = wi, .diffs = kept.items };
        }
    }
    return null;
}

/// the comparison of the summaries: minutes in common, the first one whose total differs, the first local one
pub const Comparison = struct {
    common: usize = 0,
    missing: usize = 0, // minutes of the first log some other log does not have
    first_missing: ?[]const u8 = null,
    first_diff: ?[]const u8 = null,
    first_diff_index: [16]usize = undefined, // per log, the index of that minute
    first_local: ?[]const u8 = null,
};

/// whether two summary lines differ in the parts every machine must agree on, but the ignored ones
fn differs(a: Minute, b: Minute, o: Options) bool {
    const any_part = for (o.ignore) |name| {
        if (isPart(name)) break true;
    } else false;
    if (!any_part) return !std.mem.eql(u8, a.total, b.total);
    for (shared_parts) |part| {
        if (ignored(part, o.ignore)) continue;
        if (!std.mem.eql(u8, a.value(part), b.value(part))) return true;
    }
    return false;
}

pub fn compare(logs: []const []const Minute, o: Options) Comparison {
    var c: Comparison = .{};
    std.debug.assert(logs.len >= 2 and logs.len <= 16);
    // each other log is walked forward with the first (the minutes are in order in every log)
    var cursor: [16]usize = @splat(0);
    outer: for (logs[0], 0..) |m, first_i| {
        var idx: [16]usize = undefined;
        idx[0] = first_i;
        for (logs[1..], 1..) |log, li| {
            var j = cursor[li];
            while (j < log.len and !std.mem.eql(u8, log[j].when, m.when)) j += 1;
            if (j >= log.len) {
                c.missing += 1;
                if (c.first_missing == null) c.first_missing = m.when;
                continue :outer;
            }
            cursor[li] = j;
            idx[li] = j;
        }
        c.common += 1;
        for (logs[1..], 1..) |log, li| {
            const other = log[idx[li]];
            if (c.first_diff == null and differs(other, m, o)) {
                c.first_diff = m.when;
                c.first_diff_index = idx;
            }
            if (c.first_local == null and !std.mem.eql(u8, other.value("loc"), m.value("loc"))) c.first_local = m.when;
        }
    }
    return c;
}

const usage = "usage: netsum-diff [--local] [--max N] [--ignore name,...] " ++
    "<netsum-p0.log | desync folder> <netsum-p1.log | desync folder> ...";

/// A desync record's folder (include/desync.h) stands for the netsum-p<k>.log in it: its log and its detail
/// begin at a key minute of the game's ring, which holds every field, so the states rebuild as from a game's start.
/// null when p is no folder or holds no such log.
fn logInFolder(io: Io, arena: Allocator, p: []const u8) ?[]const u8 {
    var dir = Dir.cwd().openDir(io, p, .{ .iterate = true }) catch return null;
    defer dir.close(io);
    var it = dir.iterate();
    while (it.next(io) catch return null) |e| {
        if (e.kind != .file) continue;
        if (std.ascii.startsWithIgnoreCase(e.name, "netsum-p") and std.ascii.endsWithIgnoreCase(e.name, ".log"))
            return std.fs.path.join(arena, &.{ p, e.name }) catch null;
    }
    return null;
}

pub fn main(init: std.process.Init) !void {
    const io = init.io;
    const arena = init.arena.allocator();
    const args = try init.minimal.args.toSlice(arena);
    var buf: [4096]u8 = undefined;
    var fw = Io.File.stdout().writer(io, &buf);
    const out = &fw.interface;
    const code = run(io, arena, args[1..], out) catch |err| blk: {
        out.print("netsum-diff: {t}\n", .{err}) catch {};
        break :blk 2;
    };
    out.flush() catch {};
    std.process.exit(code);
}

fn run(io: Io, arena: Allocator, args: []const []const u8, out: *Io.Writer) !u8 {
    var show_local = false;
    var max: usize = 40;
    var ignore: std.ArrayList([]const u8) = .empty;
    var paths: std.ArrayList([]const u8) = .empty;
    var i: usize = 0;
    while (i < args.len) : (i += 1) {
        if (std.mem.eql(u8, args[i], "--local")) {
            show_local = true;
        } else if (std.mem.eql(u8, args[i], "--max") and i + 1 < args.len) {
            i += 1;
            max = std.fmt.parseInt(usize, args[i], 10) catch {
                try out.print("{s}\n", .{usage});
                return 2;
            };
        } else if (std.mem.eql(u8, args[i], "--ignore") and i + 1 < args.len) {
            i += 1;
            var it = std.mem.tokenizeScalar(u8, args[i], ',');
            while (it.next()) |name| try ignore.append(arena, name);
        } else try paths.append(arena, logInFolder(io, arena, args[i]) orelse args[i]);
    }
    if (paths.items.len < 2 or paths.items.len > 16) {
        try out.print("{s}\n", .{usage});
        return 2;
    }
    const cwd = Dir.cwd();
    const logs = try arena.alloc([]const Minute, paths.items.len);
    for (paths.items, logs) |p, *l| {
        const text = cwd.readFileAlloc(io, p, arena, .unlimited) catch |err| {
            try out.print("cannot read {s}: {t}\n", .{ p, err });
            return 2;
        };
        l.* = try parseLog(arena, text);
        try out.print("{s}: {d} minutes", .{ p, l.len });
        if (l.len > 0) try out.print(", {s} .. {s}", .{ l.*[0].when, l.*[l.len - 1].when });
        try out.print("\n", .{});
    }
    const opts: Options = .{ .ignore = ignore.items };
    const c = compare(logs, opts);
    try out.print("minutes in all logs: {d}", .{c.common});
    if (c.missing > 0) try out.print("; {d} of the first log's missing in another (first {s})", .{ c.missing, c.first_missing.? });
    try out.print("\n", .{});
    if (c.common == 0) {
        try out.print("no minute in common\n", .{});
        return 2;
    }
    if (c.first_local) |w| try out.print("local fields (loc) first differ at {s} (they may)\n", .{w});
    const when = c.first_diff orelse {
        try out.print("the logs agree\n", .{});
        return 0;
    };
    var fields: std.ArrayList([]const u8) = .empty;
    for (ignore.items) |name| {
        if (!isPart(name)) try fields.append(arena, name);
    }
    if (ignore.items.len > fields.items.len) {
        try out.print("ignored parts:", .{});
        for (ignore.items) |name| if (isPart(name)) try out.print(" {s}", .{name});
        try out.print("\n", .{});
    }
    try out.print("FIRST DIFFERENCE at {s}:", .{when});
    for (shared_parts) |part| {
        if (ignored(part, ignore.items)) continue;
        const m0 = logs[0][c.first_diff_index[0]];
        const v0 = m0.value(part);
        for (logs[1..], 1..) |log, li| {
            const m = log[c.first_diff_index[li]];
            if (!std.mem.eql(u8, m.value(part), v0)) {
                try out.print(" {s}", .{part});
                break;
            }
        }
    }
    try out.print("\n", .{});
    try diffTicksFiles(io, arena, paths.items, max, out);

    if (fields.items.len > 0) {
        const details = try arena.alloc([]const u8, paths.items.len);
        for (paths.items, details) |p, *d| {
            d.* = readDetail(io, arena, p) orelse {
                try out.print("--ignore needs the detail files: none for {s}\n", .{p});
                return 2;
            };
        }
        try out.print("ignored:", .{});
        for (fields.items) |name| try out.print(" {s}", .{name});
        try out.print("\n", .{});
        const first = try firstCounting(arena, details, logs[0], opts) orelse {
            try out.print("apart from those, the logs agree (to {s})\n", .{logs[0][logs[0].len - 1].when});
            return 0;
        };
        try out.print("FIRST OTHER DIFFERENCE at {s}, {s} against {s}:\n", .{ first.when, paths.items[0], paths.items[first.other] });
        for (first.diffs, 0..) |d, k| {
            if (k == max) {
                try out.print("  ... (--max for more)\n", .{});
                break;
            }
            try printDiff(out, d);
        }
        return 1;
    }

    // the entries and fields, from the detail files: each log against the first
    const until = whenKey(when).?;
    var states = try arena.alloc(?State, paths.items.len);
    for (paths.items, states) |p, *st| {
        st.* = null;
        if (!std.mem.endsWith(u8, p, ".log")) continue;
        const text = readDetail(io, arena, p) orelse continue;
        st.* = try replay(arena, text, until);
    }
    const s0 = states[0] orelse {
        try out.print("(no {s}: run the game with NETSUMDETAIL for the entries and fields)\n", .{"detail file of the first log"});
        return 1;
    };
    for (states[1..], paths.items[1..]) |st, p| {
        const s = st orelse {
            try out.print("{s}: no detail file\n", .{p});
            continue;
        };
        const diffs = try diffStates(arena, s0, s);
        var shown: usize = 0;
        var local: usize = 0;
        try out.print("{s} against {s}:\n", .{ paths.items[0], p });
        for (diffs) |d| {
            if (!d.local and !counts(d, opts)) continue;
            if (d.local) local += 1;
            if (d.local and !show_local) continue;
            if (shown == max) {
                try out.print("  ... (--max for more)\n", .{});
                shown += 1;
            }
            if (shown > max) continue;
            shown += 1;
            try printDiff(out, d);
        }
        if (local > 0 and !show_local) try out.print("  ({d} local field(s) differ too, --local lists them)\n", .{local});
    }
    return 1;
}

/// a table of event records (an event's row, src/netsum.c ns_EvtRow)
fn isEvent(table: ?netsum.Table) bool {
    const kind = table orelse return false;
    return kind == .evt or kind == .errand or kind == .sevt;
}

fn printDiff(out: *Io.Writer, d: Difference) !void {
    const table = tableOf(d.entry);
    try out.print("  {s}", .{d.entry});
    if (d.label.len > 0) {
        const name = table.?.labelField().?;
        // an event's kind in hex, as include/ai_types.h's HE_* have it
        const kind = if (isEvent(table)) std.fmt.parseInt(u32, d.label, 10) catch null else null;
        if (kind) |k| try out.print(" {s}=0x{x}", .{ name, k }) else try out.print(" {s}={s}", .{ name, d.label });
    }
    if (d.field) |f| {
        try out.print(" {s}", .{f});
        if (isEvent(table)) if (netsum.tailWordOffset(f)) |off| try out.print(" +0x{x}", .{off});
    }
    try out.print(": {s} / {s}\n", .{ d.a, d.b });
}

/// the .ticks file next to a .log (a desync record's), null when there is none
fn readTicks(io: Io, arena: Allocator, log_path: []const u8) ?[]const u8 {
    if (!std.mem.endsWith(u8, log_path, ".log")) return null;
    const tpath = std.mem.concat(arena, u8, &.{ log_path[0 .. log_path.len - 4], ".ticks" }) catch return null;
    return Dir.cwd().readFileAlloc(io, tpath, arena, .unlimited) catch null;
}

/// each log's ticks against the first's, where both have them
fn diffTicksFiles(io: Io, arena: Allocator, paths: []const []const u8, max: usize, out: *Io.Writer) !void {
    const t0 = readTicks(io, arena, paths[0]) orelse return;
    const a = try netsum.parseTicks(arena, t0);
    for (paths[1..]) |p| {
        const text = readTicks(io, arena, p) orelse continue;
        const b = try netsum.parseTicks(arena, text);
        try out.print("ticks of {s} against {s}:\n", .{ paths[0], p });
        try diffTicks(arena, a, b, max, out);
    }
}

/// A tick's bodies that differ between two machines: a body's key, both its values (null where it is missing)
pub const BodyDiff = struct {
    key: u32,
    a: ?[6]u32,
    b: ?[6]u32,
};

pub const TickComparison = struct {
    common: usize = 0,
    /// the indexes in a and b of the first tick in common whose bodies differ
    first: ?[2]usize = null,
    /// the last tick in common before it whose bodies agree
    last_same: ?usize = null,
    bodies: []BodyDiff = &.{},
};

/// the first tick, by its step, whose bodies differ, and those bodies
pub fn compareTicks(arena: Allocator, a: netsum.Ticks, b: netsum.Ticks) !TickComparison {
    var c: TickComparison = .{};
    var j: usize = 0;
    for (a.ticks, 0..) |ta, i| {
        while (j < b.ticks.len and b.ticks[j].step < ta.step) j += 1;
        if (j == b.ticks.len) break;
        const tb = b.ticks[j];
        if (tb.step != ta.step) continue;
        c.common += 1;
        if (c.first != null) continue;
        if (ta.total == tb.total) {
            c.last_same = i;
            continue;
        }
        c.first = .{ i, j };
        var list: std.ArrayList(BodyDiff) = .empty;
        var it = ta.bodies.iterator();
        while (it.next()) |e| {
            const vb = tb.bodies.get(e.key_ptr.*);
            if (vb != null and std.mem.eql(u32, &vb.?, e.value_ptr)) continue;
            try list.append(arena, .{ .key = e.key_ptr.*, .a = e.value_ptr.*, .b = vb });
        }
        var it2 = tb.bodies.iterator();
        while (it2.next()) |e| {
            if (ta.bodies.contains(e.key_ptr.*)) continue;
            try list.append(arena, .{ .key = e.key_ptr.*, .a = null, .b = e.value_ptr.* });
        }
        c.bodies = list.items;
    }
    return c;
}

fn diffTicks(arena: Allocator, a: netsum.Ticks, b: netsum.Ticks, max: usize, out: *Io.Writer) !void {
    const c = try compareTicks(arena, a, b);
    if (c.common == 0) {
        try out.print("  no tick in common\n", .{});
        return;
    }
    const f = c.first orelse {
        try out.print("  the bodies agree in all {d} ticks in common\n", .{c.common});
        return;
    };
    const ta = a.ticks[f[0]];
    if (c.last_same) |l| {
        try out.print("  agree to step {d} ({s}); ", .{ a.ticks[l].step, a.ticks[l].when });
    } else try out.print("  already apart at the first tick in common; ", .{});
    try out.print("FIRST DIFFERING TICK step {d} ({s}), {d} body(ies):\n", .{ ta.step, ta.when, c.bodies.len });
    for (c.bodies, 0..) |d, k| {
        if (k == max) {
            try out.print("    ... (--max for more)\n", .{});
            break;
        }
        try out.print("    {x:0>8} {s}:", .{ d.key, a.name(d.key) });
        const va = d.a orelse {
            try out.print(" only in the second\n", .{});
            continue;
        };
        const vb = d.b orelse {
            try out.print(" only in the first\n", .{});
            continue;
        };
        for (netsum.tick_fields, va, vb) |name, x, y| {
            if (x == y) continue;
            var ba: [netsum.float_len]u8 = undefined;
            var bb: [netsum.float_len]u8 = undefined;
            const fx: f32 = @bitCast(x);
            const fy: f32 = @bitCast(y);
            const sa = netsum.formatFloat(&ba, fx);
            try out.print(" {s} {s} / {s} ({e:.2})", .{ name, sa, netsum.formatFloat(&bb, fy), fy - fx });
        }
        try out.print("\n", .{});
    }
}

/// the .detail file next to a .log, null when there is none
fn readDetail(io: Io, arena: Allocator, log_path: []const u8) ?[]const u8 {
    if (!std.mem.endsWith(u8, log_path, ".log")) return null;
    const dpath = std.mem.concat(arena, u8, &.{ log_path[0 .. log_path.len - 4], ".detail" }) catch return null;
    return Dir.cwd().readFileAlloc(io, dpath, arena, .unlimited) catch null;
}

// ---- tests ----------------------------------------------------------------------------------------------------

const t = std.testing;

test "splitWhen and whenKey read the minute" {
    const w = splitWhen("year 3 08:14 total=1 chars=2").?;
    try t.expectEqualStrings("year 3 08:14", w.when);
    try t.expectEqualStrings("total=1 chars=2", w.rest);
    try t.expectEqual(netsum.When{ 3, 8, 14, 0 }, whenKey(w.when).?);
    try t.expectEqual(netsum.When{ 0, 6, 30, 12 }, whenKey(splitWhen("year 0 06:30.12 total=1").?.when).?);
    try t.expect(splitWhen("# reguildx netsum 1") == null);
}

test "nextField reads quoted values with blanks" {
    const s = "id=3 first=\"Hans Peter\" ~act=9 mood[7]=0.200000003";
    var pos: usize = 0;
    const expect = [_]Field{ .{ .name = "id", .value = "3" }, .{ .name = "first", .value = "\"Hans Peter\"" }, .{ .name = "~act", .value = "9" }, .{ .name = "mood[7]", .value = "0.200000003" } };
    for (expect) |e| {
        const f = nextField(s, &pos).?;
        try t.expectEqualStrings(e.name, f.name);
        try t.expectEqualStrings(e.value, f.value);
    }
    try t.expect(nextField(s, &pos) == null);
}

test "compare finds the first minute whose total differs, across a missing minute" {
    var arena_state = std.heap.ArenaAllocator.init(t.allocator);
    defer arena_state.deinit();
    const arena = arena_state.allocator();
    const a = try parseLog(arena,
        \\# note
        \\year 1 08:00 total=aa chars=1 loc=x
        \\year 1 08:01 total=bb chars=2 loc=x
        \\year 1 08:02 total=cc chars=3 loc=x
        \\year 1 08:03 total=dd chars=4 loc=y
    );
    const b = try parseLog(arena,
        \\year 1 08:00 total=aa chars=1 loc=x
        \\year 1 08:02 total=cc chars=3 loc=z
        \\year 1 08:03 total=ee chars=5 loc=y
    );
    const c = compare(&.{ a, b }, .{});
    try t.expectEqual(@as(usize, 3), c.common);
    try t.expectEqual(@as(usize, 1), c.missing);
    try t.expectEqualStrings("year 1 08:01", c.first_missing.?);
    try t.expectEqualStrings("year 1 08:03", c.first_diff.?);
    try t.expectEqual(@as(usize, 3), c.first_diff_index[0]);
    try t.expectEqual(@as(usize, 2), c.first_diff_index[1]);
    try t.expectEqualStrings("year 1 08:02", c.first_local.?);
}

test "replay and diffStates name the entry and field, local ones marked" {
    var arena_state = std.heap.ArenaAllocator.init(t.allocator);
    defer arena_state.deinit();
    const arena = arena_state.allocator();
    const d0 =
        \\year 1 08:00 c 3 id=3 money=1000 ~act=1
        \\year 1 08:00 b 5 type=16 owner=3
        \\year 1 08:01 c 3 money=990
        \\year 1 08:02 b 5 -
        \\year 1 08:05 c 3 money=1
    ;
    const d1 =
        \\year 1 08:00 c 3 id=3 money=1000 ~act=1
        \\year 1 08:00 b 5 type=16 owner=3
        \\year 1 08:01 c 3 money=980 ~act=2
        \\year 1 08:01 c 4 id=4
    ;
    const s0 = try replay(arena, d0, .{ 1, 8, 2, 0 });
    const s1 = try replay(arena, d1, .{ 1, 8, 2, 0 });
    const diffs = try diffStates(arena, s0, s1);
    try t.expectEqual(@as(usize, 4), diffs.len);
    try t.expectEqualStrings("c 3", diffs[0].entry);
    try t.expectEqualStrings("money", diffs[0].field.?);
    try t.expectEqualStrings("990", diffs[0].a);
    try t.expectEqualStrings("980", diffs[0].b);
    try t.expect(diffs[1].local); // ~act
    try t.expectEqualStrings("b 5", diffs[2].entry); // freed in the first, still in use in the second
    try t.expect(diffs[2].field == null);
    try t.expectEqualStrings("c 4", diffs[3].entry);
}

test "firstCounting skips ignored and local fields" {
    var arena_state = std.heap.ArenaAllocator.init(t.allocator);
    defer arena_state.deinit();
    const arena = arena_state.allocator();
    const minutes = try parseLog(arena,
        \\year 1 08:00 total=a
        \\year 1 08:01 total=b
        \\year 1 08:02 total=c
    );
    const d0 =
        \\year 1 08:00 c 3 id=3 budget=1 ~act=1
        \\year 1 08:01 c 3 budget=2 ~act=2
        \\year 1 08:02 c 3 money=5
    ;
    const d1 =
        \\year 1 08:00 c 3 id=3 budget=9 ~act=1
        \\year 1 08:01 c 3 ~act=7
        \\year 1 08:02 c 3 money=6
    ;
    const first = (try firstCounting(arena, &.{ d0, d1 }, minutes, .{ .ignore = &.{"budget"} })).?;
    try t.expectEqualStrings("year 1 08:02", first.when);
    try t.expectEqual(@as(usize, 1), first.diffs.len);
    try t.expectEqualStrings("money", first.diffs[0].field.?);
    try t.expect((try firstCounting(arena, &.{ d0, d0 }, minutes, .{ .ignore = &.{"budget"} })) == null);
}

test "an ignored part: the minutes compared by the other parts, its entries not counted" {
    var arena_state = std.heap.ArenaAllocator.init(t.allocator);
    defer arena_state.deinit();
    const arena = arena_state.allocator();
    const a = try parseLog(arena,
        \\year 1 08:00 total=aa chars=1 plr=1 pos=1
        \\year 1 08:01 total=bb chars=2 plr=2 pos=2
        \\year 1 08:02 total=cc chars=3 plr=3 pos=3
    );
    const b = try parseLog(arena,
        \\year 1 08:00 total=ab chars=1 plr=9 pos=1
        \\year 1 08:01 total=bc chars=3 plr=9 pos=9
        \\year 1 08:02 total=cd chars=4 plr=9 pos=9
    );
    const c = compare(&.{ a, b }, .{});
    try t.expectEqualStrings("year 1 08:00", c.first_diff.?);
    try t.expectEqualStrings("year 1 08:01", compare(&.{ a, b }, .{ .ignore = &.{"plr"} }).first_diff.?);
    const at_plr: Difference = .{ .entry = "p 3", .field = "familyId", .a = "1", .b = "2", .local = false };
    try t.expect(!counts(at_plr, .{ .ignore = &.{"plr"} }));
    try t.expect(counts(at_plr, .{ .ignore = &.{"bld"} }));
    try t.expect(counts(.{ .entry = "pos 3", .field = "x", .a = "1", .b = "2", .local = false }, .{}));
}

test "an event is named by its id and kind, a word by its place; a news box only differs locally" {
    var arena_state = std.heap.ArenaAllocator.init(t.allocator);
    defer arena_state.deinit();
    const arena = arena_state.allocator();
    const d0 =
        \\year 1 08:00 e 40 id=40 kind=15 stage=0 tail[3]=7 ~exSlot=2
        \\year 1 08:00 e 41 ~id=41 ~kind=17 ~stage=0
        \\year 1 08:00 m 87 item=12 price=1.5
    ;
    const d1 =
        \\year 1 08:00 e 40 id=40 kind=15 stage=0 tail[3]=8 ~exSlot=4
        \\year 1 08:00 m 87 item=12 price=2
    ;
    const until = whenKey("year 1 08:00").?;
    const diffs = try diffStates(arena, try replay(arena, d0, until), try replay(arena, d1, until));
    try t.expectEqual(@as(usize, 4), diffs.len);
    try t.expect(!diffs[0].local and diffs[1].local and diffs[2].local and !diffs[3].local);
    try t.expect(diffs[2].field == null);
    var buf: [512]u8 = undefined;
    var w: Io.Writer = .fixed(&buf);
    for (diffs) |d| if (counts(d, .{})) try printDiff(&w, d);
    try t.expectEqualStrings("  e 40 kind=0xf tail[3] +0xc: 7 / 8\n  m 87 item=12 price: 1.5 / 2\n", w.buffered());
}

test "an object is named by its objId and kind, its field and its place in its list" {
    var arena_state = std.heap.ArenaAllocator.init(t.allocator);
    defer arena_state.deinit();
    const arena = arena_state.allocator();
    const d0 =
        \\year 1 08:00 obj 5001 objId=5001 kind=29 inBld=53 inChr=-1 parent=-1 next=5002 flags13=0x0 job24=-1
        \\year 1 08:00 obj 5002 objId=5002 kind=12 inBld=53 inChr=-1 parent=-1 next=-1 flags13=0x0
        \\year 1 08:01 obj 5001 next=-1 flags13=0x40 job24=77
        \\year 1 08:01 obj 5002 inBld=8
    ;
    const d1 =
        \\year 1 08:00 obj 5001 objId=5001 kind=29 inBld=53 inChr=-1 parent=-1 next=5002 flags13=0x0 job24=-1
        \\year 1 08:00 obj 5002 objId=5002 kind=12 inBld=53 inChr=-1 parent=-1 next=-1 flags13=0x0
        \\year 1 08:01 obj 5001 next=-1 job24=77
        \\year 1 08:01 obj 5002 inBld=8
    ;
    const minutes = try parseLog(arena,
        \\year 1 08:00 total=a obj=1
        \\year 1 08:01 total=b obj=2
    );
    const first = (try firstCounting(arena, &.{ d0, d1 }, minutes, .{ .ignore = &.{"budget"} })).?;
    try t.expectEqualStrings("year 1 08:01", first.when);
    try t.expectEqual(@as(usize, 1), first.diffs.len);
    var buf: [256]u8 = undefined;
    var w: Io.Writer = .fixed(&buf);
    try printDiff(&w, first.diffs[0]);
    try t.expectEqualStrings("  obj 5001 kind=29 flags13: 0x40 / 0x0\n", w.buffered());
    const until = whenKey("year 1 08:01").?;
    const diffs = try diffStates(arena, try replay(arena, d0, until), try replay(arena, d1, until));
    try t.expectEqual(@as(usize, 1), diffs.len);
    try t.expect(counts(diffs[0], .{}) and !counts(diffs[0], .{ .ignore = &.{"obj"} }));
}

test "compareTicks names the first tick whose bodies differ, and the bodies" {
    var arena = std.heap.ArenaAllocator.init(t.allocator);
    defer arena.deinit();
    const a = try netsum.parseTicks(arena.allocator(), "body 00000001 sp_1 c0\n" ++
        "tick 5 year 0 19:36 total=0000000000000001 bodies=2\n 00000001 1 2 3 0 0 0\n 00000002 1 1 1 0 0 0\n" ++
        "tick 6 year 0 19:36 total=0000000000000002 bodies=2\n 00000001 1 2 4 0 0 0\n");
    const b = try netsum.parseTicks(arena.allocator(), "tick 4 year 0 19:36 total=0000000000000009 bodies=0\n" ++
        "tick 5 year 0 19:36 total=0000000000000001 bodies=2\n 00000001 1 2 3 0 0 0\n 00000002 1 1 1 0 0 0\n" ++
        "tick 6 year 0 19:36 total=0000000000000003 bodies=2\n 00000001 1 2 5 0 0 0\n");
    const c = try compareTicks(arena.allocator(), a, b);
    try t.expectEqual(@as(usize, 2), c.common);
    try t.expectEqual(@as(usize, 0), c.last_same.?);
    try t.expectEqual(@as(usize, 1), c.first.?[0]);
    try t.expectEqual(@as(usize, 1), c.bodies.len);
    try t.expectEqual(@as(u32, 1), c.bodies[0].key);
    try t.expectEqualStrings("sp_1 c0", a.name(1));
}
