//! include/netsumfmt.h: the checksum log's rows, hashes and format (netsum.zig) for src/netsum.c, which reads the
//! game's state into the row and opens the files. One row, one minute's sums and the detail file's previous values,
//! the game thread's.

const std = @import("std");
const netsum = @import("netsum.zig");
const world = @import("world");
const Writer = std.Io.Writer;
const FILE = std.c.FILE;
extern "c" fn fflush(f: *FILE) c_int;

/// a row (netsum.Row) as the C half sees it
const NSROW = opaque {};

fn rowOf(r: *NSROW) *netsum.Row {
    return @ptrCast(@alignCast(r));
}

var row: netsum.Row = .{};
var sums: netsum.Sums = .{};
var when_buf: [32]u8 = undefined;
var when: []const u8 = "";
/// per table, its entries' previous values (the detail lines)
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
export fn ns_MinuteStart(year: c_int, hour: c_uint, min: c_int) callconv(.c) void {
    when = netsum.formatWhen(&when_buf, year, hour, min);
    sums = .{};
    minuteBegin();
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

/// The tables whose entries are World records, entry i the record i of the global: their rows are walked from the
/// records' types (world.putNetsumRow).
const Reflected = struct { table: netsum.Table, global: world.Global };
/// none in the host's tests, which have no game to hold the records
const reflected: []const Reflected = if (@import("builtin").is_test) &.{} else &.{
    .{ .table = .time, .global = world.global("ai_Clock") },
    .{ .table = .off, .global = world.global("amt_Offices") },
    .{ .table = .plr, .global = world.global("gm_PlayerRecords") },
    .{ .table = .plant, .global = world.global("gm_PlantMaps") },
    .{ .table = .alch, .global = world.global("ahm_Alchemists") },
    .{ .table = .route, .global = world.global("rt_Routes") },
};

comptime {
    for (reflected) |x| {
        const T = if (@typeInfo(x.global.T) == .array) @typeInfo(x.global.T).array.child else x.global.T;
        if (world.valueCount(T) > x.table.rowValues())
            @compileError(@typeName(T) ++ ": its netsum row is longer than its table's rows (netsum.Table.rowValues)");
    }
}

/// The World's globals that table glob's row starts with: a single record's fields after its prefix, another global by
/// its name, a hashed one as one value of that name, the hash of its values; C puts the rest (src/netsum.c ns_GlobRow).
const glob_records = [_]struct { global: world.Global, prefix: []const u8, hashed: bool = false }{
    .{ .global = world.global("ai_Ids"), .prefix = "ids." },
    .{ .global = world.global("ahm_CandidateWalk"), .prefix = "walk." },
    .{ .global = world.global("simrng_Generators"), .prefix = "rng." },
    // the history: the historical persons and events in play and the next ones, the election pending (hmt.c), whether
    // the year's history texts show and the picks their commands made (hst.c)
    .{ .global = world.global("hmt_CurrentPerson"), .prefix = "hmtPerson" },
    .{ .global = world.global("hmt_Person"), .prefix = "hmtNextPerson" },
    .{ .global = world.global("hmt_CurrentEvent"), .prefix = "hmtEvent" },
    .{ .global = world.global("hmt_Event"), .prefix = "hmtNextEvent" },
    .{ .global = world.global("hmt_PendingElection"), .prefix = "hmtElection" },
    .{ .global = world.global("hst_TextsOn"), .prefix = "hstTextsOn" },
    .{ .global = world.global("hst_Lists"), .prefix = "hstLists" },
    // the town's statistics: the crime grid (ord.c's counts at the round's start, the crimes' messages), the day's
    // statistics and their rounds (main.c main_DayTurn, the message 0x41 in place), the running rating the minute step
    // moves (ord_AdvanceRatingBase), which the markets' demand reads, the characters' average skills, the disasters'
    // record the day's turn moves (f3gm.c ord_UpdateMessageEvent) and the income sums' histories (main.c
    // main_DayIncomes)
    .{ .global = world.global("ai_Grid"), .prefix = "crimeGrid", .hashed = true },
    .{ .global = world.global("ai_Rating"), .prefix = "rating" },
    .{ .global = world.global("ai_RatingBase"), .prefix = "ratingBase" },
    .{ .global = world.global("ord_RatingRate"), .prefix = "ratingRate" },
    .{ .global = world.global("ord_SkillAverages"), .prefix = "skillAverages" },
    .{ .global = world.global("ord_StatisticsInfo"), .prefix = "statistics", .hashed = true },
    .{ .global = world.global("ord_StatisticsClock"), .prefix = "statisticsClock", .hashed = true },
    .{ .global = world.global("ord_StatisticsHistory"), .prefix = "statisticsRounds", .hashed = true },
    .{ .global = world.global("ord_Disasters"), .prefix = "disasters", .hashed = true },
    .{ .global = world.global("gm_IncomeHistory"), .prefix = "incomeHistory", .hashed = true },
    // the day's weather, which the game reads (sv_RainLevel, sv_SnowLevel) and every machine rolls alike, and the
    // wind rolled with it, which the minute step moves (cm.c cm_ExTime) and a cannon ball takes (shot.c ai_InitShot)
    .{ .global = world.global("sv_WinterWeather"), .prefix = "winterWx" },
    .{ .global = world.global("sv_Weather"), .prefix = "weather", .hashed = true },
    .{ .global = world.global("ai_Wind"), .prefix = "wind", .hashed = true },
    // the computers' cannon shot, aimed by the choice (aicannon.c ai_AimCannon) and fired by the execute
    .{ .global = world.global("ai_CannonShot"), .prefix = "cannonShot", .hashed = true },
    // the cannon balls' slots, which every machine flies and lands alike, and the clock of their last step
    .{ .global = world.global("gv_CannonSlots"), .prefix = "cannonBalls", .hashed = true },
    .{ .global = world.global("gv_CannonClock"), .prefix = "cannonClock" },
    // the mission kind the host sends at the start (cm.c CMSYS_MISSION_MODE) and the running missions: the host of a
    // new network game sends none (f3init.c init_StartNetworkGame), a saved one loads the same on every machine
    .{ .global = world.global("ai_MissionMode"), .prefix = "missionMode" },
    .{ .global = world.global("ai_Missions"), .prefix = "missions", .hashed = true },
    // the slot a new fight looks for a free one from (cmfight.c cm_FightFreeSlot)
    .{ .global = world.global("cm_FightNext"), .prefix = "fightNext" },
    // the first character the goods reserves' walk checks next (lcdom.c lc_UpdateGoodsReserves)
    .{ .global = world.global("lc_ReserveCursor"), .prefix = "reserveCursor" },
    // the walks' paths, which a walk searched at its start; the walking body's row in pos hashes its own (w.path)
    .{ .global = world.global("ch_WalkPaths"), .prefix = "walkPaths", .hashed = true },
    .{ .global = world.global("ai_nSeedMission"), .prefix = "missionSeed" },
    .{ .global = world.global("ai_HomeChars"), .prefix = "homeChars" },
    // the AI's walk over the characters (ai.c ai_UpdateCharacters) and the characters alive
    .{ .global = world.global("ai_UpdateInfo"), .prefix = "updateCycle." },
    .{ .global = world.global("ai_CharCount"), .prefix = "charCount" },
    // the AP events in their slots (the characters' rows sum them)
    .{ .global = world.global("he_ApEvents"), .prefix = "apEvents", .hashed = true },
    // the town's building sites, recorded as its start loads their scenes (f3init.c init_LoadSiteScene)
    .{ .global = world.global("ai_BuildSiteCount"), .prefix = "buildSites" },
    .{ .global = world.global("ai_BuildSites"), .prefix = "buildSiteBoxes", .hashed = true },
    // the avatars a character was made from (gv.c gv_AllocAvatar)
    .{ .global = world.global("gv_AvatarsUsed"), .prefix = "avatarsUsed", .hashed = true },
    // the animals' state but their generator, clock and count (the pos table's row): they step per tick (anm.c)
    .{ .global = world.global("anm_Seeded"), .prefix = "anmSeeded" },
    .{ .global = world.global("anm_LastSpawn"), .prefix = "anmLastSpawn" },
    .{ .global = world.global("anm_NextAnimal"), .prefix = "anmNext" },
    .{ .global = world.global("anm_Animals"), .prefix = "anmRecords", .hashed = true },
    .{ .global = world.global("anm_Live"), .prefix = "anmLive" },
};

var hashed_row: netsum.Row = .{};

/// puts global g into r as one value, the hash of its walked values: a large one, whose values a difference would
/// not name usefully. A table of records more than a row holds is walked record by record, their hashes chained.
fn putHashed(r: *netsum.Row, comptime g: world.Global, comptime name: []const u8) void {
    var h: u64 = 0;
    if (comptime world.valueCount(g.T) > netsum.max_values) {
        const E = @typeInfo(g.T).array.child;
        for (world.read(g)) |*e| {
            hashed_row.clear();
            world.putNetsumRow(&hashed_row, E, e);
            h = (h ^ hashed_row.hash().shared) *% 0x100000001b3;
        }
    } else {
        hashed_row.clear();
        world.putNetsumGlobal(&hashed_row, g, "");
        h = hashed_row.hash().shared;
    }
    r.hex(comptime std.fmt.comptimePrint("{s}", .{name}).ptr, @truncate(h ^ h >> 32));
}

/// a row walked from the World record of entry i of table t; null when t holds no World records or the record is not
/// in use (its type's `netsumUsed`). Table glob's row gets only its World records' part.
fn worldRow(t: netsum.Table, i: usize, r: *netsum.Row) ?void {
    if (t == .glob) {
        if (@import("builtin").is_test) return null;
        inline for (glob_records) |g| {
            if (g.hashed) putHashed(r, g.global, g.prefix) else world.putNetsumGlobal(r, g.global, g.prefix);
        }
        return;
    }
    inline for (reflected) |x| if (x.table == t) {
        // a global of one record is a table of one entry
        const table = if (@typeInfo(x.global.T) == .array) world.read(x.global) else world.read(x.global)[0..1];
        if (i >= table.len) return null;
        const T = @TypeOf(table[0]);
        if (@hasDecl(T, "netsumUsed") and !T.netsumUsed(&table[i])) return null;
        world.putNetsumRow(r, T, &table[i]);
        return;
    };
    return null;
}

/// fills r with entry i of table t from its World record; 0 when t holds none or the record is not in use
export fn ns_WorldRow(t: c_int, i: c_int, r: *NSROW) callconv(.c) c_int {
    worldRow(@fromBackingInt(@intCast(t)), @intCast(i), rowOf(r)) orelse return 0;
    return 1;
}

extern fn netsum_Trace(fmt: [*:0]const u8, ...) callconv(.c) void;

var compare_row: netsum.Row = .{};
/// the differences traced, of compare_limit at most
var compared_apart: u32 = 0;
const compare_limit = 64;

/// Walks the World record of entry i of table t beside old, the row C put together for it, and traces the first
/// value where they part: a record moved to Zig keeps every value netsum hashed, in its order. Table glob's row is
/// compared only as far as its World records' part reaches.
export fn ns_WorldCompare(t: c_int, i: c_int, old: *NSROW) callconv(.c) void {
    const table: netsum.Table = @fromBackingInt(@intCast(t));
    const a = rowOf(old);
    const b = &compare_row;
    b.clear();
    worldRow(table, @intCast(i), b) orelse return;
    if (compared_apart >= compare_limit) return;
    const n = if (table == .glob) b.n else @max(a.n, b.n);
    for (0..n) |k| {
        const same = k < a.n and k < b.n and a.v[k] == b.v[k] and a.loc[k] == b.loc[k] and a.index[k] == b.index[k];
        if (same) continue;
        compared_apart += 1;
        if (!@import("builtin").is_test) netsum_Trace(
            "netsum compare: %s %d value %u: C %s[%d]=%u, Zig %s[%d]=%u",
            @tagName(table).ptr,
            i,
            @as(c_uint, @intCast(k)),
            if (k < a.n) a.name[k] else "-",
            @as(c_int, if (k < a.n) a.index[k] else 0),
            if (k < a.n) a.v[k] else 0,
            if (k < b.n) b.name[k] else "-",
            @as(c_int, if (k < b.n) b.index[k] else 0),
            if (k < b.n) b.v[k] else 0,
        );
        return;
    }
}

/// the fields of the event record in slot into r, on from r's local
fn eventFields(slot: usize, r: *netsum.Row) void {
    // the host's tests have no game to hold the records
    if (@import("builtin").is_test) return;
    const e = if (slot < world.event.shared_count)
        &world.read(world.global("he_Evts"))[slot]
    else
        &world.read(world.global("he_LocalEvts"))[slot - world.event.shared_count];
    world.putNetsumRow(r, world.Event, e);
}

export fn ns_EventFields(r: *NSROW, slot: c_int) callconv(.c) void {
    eventFields(@intCast(slot), rowOf(r));
}

/// the fields of the action a (of ch_Queue or the presentation's pool, both of its type) into r, by their names after
/// "act."
export fn ns_ActionFields(r: *NSROW, a: *const world.Action) callconv(.c) void {
    if (@import("builtin").is_test) return;
    world.putNetsumRowAs(rowOf(r), world.Action, a, "act.");
}

/// the fields of the character c (of ai_Chars) into r
export fn ns_CharFields(r: *NSROW, c: *const world.Character) callconv(.c) void {
    if (@import("builtin").is_test) return;
    world.putNetsumRow(rowOf(r), world.Character, c);
}

/// The minute's lines: its summary line and notes, its detail lines (the field changes since the last minute) and,
/// in a key minute, every field of every entry in use (`key`), which a record can start from. ns_MinuteEnd writes
/// them to the files and keeps them in the ring.
const Lines = struct {
    summary: std.ArrayList(u8) = .empty,
    detail: std.ArrayList(u8) = .empty,
    key: std.ArrayList(u8) = .empty,
    is_key: bool = false,

    fn clear(l: *Lines) void {
        l.summary.clearRetainingCapacity();
        l.detail.clearRetainingCapacity();
        l.key.clearRetainingCapacity();
        l.is_key = false;
    }
};

var minute: Lines = .{};

/// The last minutes' lines, in memory (docs/network.md, the desync record): a network game keeps them without any
/// command line flag, so that a desync can write the minutes around its first differing one (ns_RingDump). A key
/// minute every ring_key_every minutes; the ring holds ring_len, so that it always reaches back to a key minute at
/// least ring_len - ring_key_every minutes ago.
pub const ring_len = 48;
pub const ring_key_every = 16;
var ring: [ring_len]Lines = @splat(.{});
/// the minutes pushed so far; the newest is ring[(pushed - 1) % ring_len]
var pushed: usize = 0;
var ring_on = false;

fn gpa() std.mem.Allocator {
    return std.heap.c_allocator;
}

/// the ring on (on != 0) for this game: its minutes are kept from the next on
export fn ns_RingOn(on: c_int) callconv(.c) void {
    ring_on = on != 0;
}

/// whether the minute being written is a key minute (the ring's: every ring_key_every minutes)
export fn ns_KeyMinute() callconv(.c) c_int {
    return @intFromBool(ring_on and pushed % ring_key_every == 0);
}

/// the minute's summary line
export fn ns_WriteSummary(rnd: c_uint, srnd: c_uint) callconv(.c) void {
    var aw: Writer.Allocating = .fromArrayList(gpa(), &minute.summary);
    defer minute.summary = aw.toArrayList();
    netsum.writeSummary(&aw.writer, when, &sums, rnd, srnd) catch {};
}

fn allocPrev(t: c_int, count: c_int) ?[]netsum.Prev {
    const n: usize = @intCast(count);
    const width = netsum.Table.rowValues(@fromBackingInt(@intCast(t)));
    const p = gpa().alloc(netsum.Prev, n) catch return null;
    const v = gpa().alloc(u32, n * width) catch {
        gpa().free(p);
        return null;
    };
    for (p, 0..) |*e, k| e.* = .{ .v = v[k * width ..][0..width] };
    return p;
}

fn freePrev(set: *[netsum.table_count][]netsum.Prev) void {
    for (set) |*p| {
        if (p.len > 0) {
            gpa().free(p.*[0].v.ptr[0 .. p.len * p.*[0].v.len]);
            gpa().free(p.*);
        }
        p.* = &.{};
    }
}

/// the detail's previous values of table t's count entries; 0 without the memory
export fn ns_DetailInit(t: c_int, count: c_int) callconv(.c) c_int {
    prev[@intCast(t)] = allocPrev(t, count) orelse return 0;
    return 1;
}

/// The points' own previous values (STEPSUM=, src/netsum.c netsum_Point): their detail lines are the changes since
/// the point before, the first point's all fields, and the minutes' lines keep theirs.
var point_prev: [netsum.table_count][]netsum.Prev = @splat(&.{});

/// the points' previous values of table t's count entries; 0 without the memory
export fn ns_PointInit(t: c_int, count: c_int) callconv(.c) c_int {
    point_prev[@intCast(t)] = allocPrev(t, count) orelse return 0;
    return 1;
}

/// a point inside the running minute: as a snapshot (the minute's sums and lines kept aside), its lines named
/// "year <y> <hh>:<mm>.<point>", its detail lines the changes since the point before
export fn ns_PointBegin(year: c_int, hour: c_uint, min: c_int, point: c_uint) callconv(.c) void {
    ns_SnapshotBegin(year, hour, min);
    snapping = false;
    when = netsum.formatPoint(&when_buf, year, hour, min, point);
    std.mem.swap([netsum.table_count][]netsum.Prev, &prev, &point_prev);
}

/// the point's summary line to log and its detail lines to detail, then the minute's sums, lines and previous
/// values back
export fn ns_PointEnd(log: *FILE, detail: *FILE) callconv(.c) void {
    put(log, minute.summary.items);
    put(detail, minute.detail.items);
    _ = fflush(log);
    _ = fflush(detail);
    std.mem.swap([netsum.table_count][]netsum.Prev, &prev, &point_prev);
    snapshotRestore();
}

/// the game's end: the detail's previous values freed and the ring emptied, so that the next game in the process
/// starts its lines afresh (its first minute writes every field, its ring holds none of this game's minutes)
export fn ns_DetailReset() callconv(.c) void {
    freePrev(&prev);
    freePrev(&point_prev);
    for (&ring) |*l| {
        l.summary.clearAndFree(gpa());
        l.detail.clearAndFree(gpa());
        l.key.clearAndFree(gpa());
        l.is_key = false;
    }
    pushed = 0;
    ring_on = false;
    tickReset();
}

/// the detail line for the entry at place i of table t, named key (r 0: the place holds none); in a key minute
/// (ns_KeyMinute) also all its fields into the key lines
export fn ns_WriteDetail(t: c_int, i: c_int, key: c_int, r: ?*NSROW) callconv(.c) void {
    const table: netsum.Table = @fromBackingInt(@intCast(t));
    const x = if (r) |v| rowOf(v) else null;
    if (snapping) {
        var fresh: netsum.Prev = .{};
        var aw: Writer.Allocating = .fromArrayList(gpa(), &minute.detail);
        defer minute.detail = aw.toArrayList();
        netsum.writeDetail(&aw.writer, when, table, @bitCast(key), x, &fresh) catch {};
        return;
    }
    const p = &prev[@intCast(t)][@intCast(i)];
    {
        var aw: Writer.Allocating = .fromArrayList(gpa(), &minute.detail);
        defer minute.detail = aw.toArrayList();
        netsum.writeDetail(&aw.writer, when, table, @bitCast(key), x, p) catch {};
    }
    if (minute.is_key) {
        var fresh: netsum.Prev = .{};
        var aw: Writer.Allocating = .fromArrayList(gpa(), &minute.key);
        defer minute.key = aw.toArrayList();
        netsum.writeDetail(&aw.writer, when, table, @bitCast(key), x, &fresh) catch {};
    }
}

/// a note line ("# text") after the minute's summary line; to the log at once when it is open, and to the newest
/// minute of the ring
export fn ns_Note(log: ?*FILE, text: [*:0]const u8) callconv(.c) void {
    const t = std.mem.span(text);
    if (log) |f| {
        put(f, "# ");
        put(f, t);
        put(f, "\n");
        _ = fflush(f);
    }
    if (!ring_on or pushed == 0) return;
    const l = &ring[(pushed - 1) % ring_len];
    l.summary.appendSlice(gpa(), "# ") catch return;
    l.summary.appendSlice(gpa(), t) catch return;
    l.summary.append(gpa(), '\n') catch return;
}

fn put(f: *FILE, b: []const u8) void {
    if (b.len > 0) _ = std.c.fwrite(b.ptr, 1, b.len, f);
}

/// the memory the ring's minutes hold, in bytes
export fn ns_RingBytes() callconv(.c) c_uint {
    var n: usize = 0;
    for (&ring) |*l| n += l.summary.capacity + l.detail.capacity + l.key.capacity;
    return @intCast(n);
}

/// the minute begun (ns_MinuteStart): its lines emptied, a key minute marked
fn minuteBegin() void {
    minute.clear();
    minute.is_key = ns_KeyMinute() != 0;
    // the key lines' memory (all fields, some 600 KB) stays with the key minutes only; a slot's detail memory
    // with a day start's minute (some 100 KB) is let go too
    if (!minute.is_key) minute.key.clearAndFree(gpa());
    if (minute.detail.capacity > detail_keep) minute.detail.clearAndFree(gpa());
}

/// the detail memory a minute's slot keeps: a common minute's lines fit
const detail_keep = 64 * 1024;

/// A snapshot in progress (ns_SnapshotBegin): the minute's sums, line start and lines wait in their copies, the
/// detail lines hold every field of every entry, and the previous values stay the last minute's.
var snapping = false;
var kept_sums: netsum.Sums = .{};
var kept_when_buf: [32]u8 = undefined;
var kept_when_len: usize = 0;
var kept_minute: Lines = .{};

/// A snapshot of the state at another point than a minute's (src/netsum.c netsum_Snapshot), its line start that of
/// the clock's minute: the minute's sums and lines are kept aside until ns_SnapshotEnd.
export fn ns_SnapshotBegin(year: c_int, hour: c_uint, min: c_int) callconv(.c) void {
    kept_sums = sums;
    @memcpy(kept_when_buf[0..when.len], when);
    kept_when_len = when.len;
    std.mem.swap(Lines, &kept_minute, &minute);
    minute.clear();
    when = netsum.formatWhen(&when_buf, year, hour, min);
    sums = .{};
    snapping = true;
}

/// the snapshot's summary line to log and its detail lines to detail, then the minute's sums and lines back
export fn ns_SnapshotEnd(log: *FILE, detail: *FILE) callconv(.c) void {
    put(log, minute.summary.items);
    put(detail, minute.detail.items);
    snapshotRestore();
}

/// the snapshot's summary line into line, at most size bytes with its 0, then the minute's sums and lines back
export fn ns_SnapshotEndLine(line: [*]u8, size: c_int) callconv(.c) void {
    const n = @min(minute.summary.items.len, @as(usize, @intCast(size)) - 1);
    @memcpy(line[0..n], minute.summary.items[0..n]);
    line[n] = 0;
    snapshotRestore();
}

fn snapshotRestore() void {
    std.mem.swap(Lines, &kept_minute, &minute);
    sums = kept_sums;
    @memcpy(when_buf[0..kept_when_len], kept_when_buf[0..kept_when_len]);
    when = when_buf[0..kept_when_len];
    snapping = false;
}

/// the minute's end: its lines to the files that are open, and into the ring when it is on
export fn ns_MinuteEnd(log: ?*FILE, detail: ?*FILE) callconv(.c) void {
    if (log) |f| {
        put(f, minute.summary.items);
        _ = fflush(f);
    }
    if (detail) |f| {
        put(f, minute.detail.items);
        _ = fflush(f);
    }
    if (!ring_on) return;
    // the slot's buffers swap with the minute's, so that both keep their memory
    const slot = &ring[pushed % ring_len];
    std.mem.swap(Lines, slot, &minute);
    pushed += 1;
}

/// The ring's minutes from its oldest key minute on: the summary lines (after the header line head) to the file at
/// log, the detail lines (the key minute's all fields, the later minutes' changes) to the file at detail. Returns
/// the minutes written, 0 when there is no key minute or a file cannot be written.
export fn ns_RingDump(head: [*:0]const u8, log: [*:0]const u8, detail: [*:0]const u8) callconv(.c) c_int {
    const n = @min(pushed, ring_len);
    var first: ?usize = null;
    for (pushed - n..pushed) |m| {
        if (ring[m % ring_len].is_key) {
            first = m;
            break;
        }
    }
    const start = first orelse return 0;
    const fl = std.c.fopen(log, "wb") orelse return 0;
    defer _ = std.c.fclose(fl);
    const fd = std.c.fopen(detail, "wb") orelse return 0;
    defer _ = std.c.fclose(fd);
    put(fl, std.mem.span(head));
    for (start..pushed, 0..) |m, k| {
        const l = &ring[m % ring_len];
        put(fl, l.summary.items);
        put(fd, if (k == 0) l.key.items else l.detail.items);
    }
    return @intCast(pushed - start);
}

// ---- the tick ring --------------------------------------------------------------------------------------------------

/// The town bodies' places and angles at each of the last ticks (src/netsum.c netsum_Tick), kept with the ring of
/// minutes: a desync record writes them (ns_TickDump), so that it names the tick and the body where the walks
/// parted, which a minute's hashes only bound. At the default speed a minute has 55 ticks.
pub const tick_ring_len = 512;

const TickSlot = struct {
    step: u32 = 0,
    when_buf: [32]u8 = undefined,
    when_len: u8 = 0,
    key: [3]i64 = .{ 0, 0, 0 },
    total: u64 = 0,
    bodies: std.ArrayList(netsum.TickBody) = .empty,

    fn when(s: *const TickSlot) []const u8 {
        return s.when_buf[0..s.when_len];
    }
};

var tick_ring: [tick_ring_len]TickSlot = @splat(.{});
/// the ticks pushed so far; the newest is tick_ring[(ticks_pushed - 1) % tick_ring_len]
var ticks_pushed: usize = 0;
var tick_last_name: u32 = 0;
var tick_nth: u32 = 0;

const BodyName = struct {
    text: [24]u8 = undefined,
    len: u8 = 0,
    chr: i32 = -1,
};

/// the bodies' names by their key, for the record's lines (a key is not a name: the ring keeps no text)
var tick_names: std.AutoHashMapUnmanaged(u32, BodyName) = .empty;

/// a sim step begins its bodies (step: the game's steps counted from its start or its load)
export fn ns_TickBegin(step: c_uint, year: c_int, hour: c_uint, min: c_int) callconv(.c) void {
    if (!ring_on) return;
    const s = &tick_ring[ticks_pushed % tick_ring_len];
    s.step = step;
    s.when_len = @intCast(netsum.formatWhen(&s.when_buf, year, hour, min).len);
    s.key = .{ year, hour, min };
    s.bodies.clearRetainingCapacity();
    tick_last_name = 0;
    tick_nth = 0;
}

/// a town body of the step, in the step's order: its name (the D3OBJECT's), its ai_Chars index (-1 none) and its
/// place and angles (x y z, rotation x y z)
export fn ns_TickBody(name: [*:0]const u8, chr: c_int, v: *const [6]f32) callconv(.c) void {
    if (!ring_on) return;
    const text = std.mem.span(name);
    const h = netsum.fnv32(text);
    tick_nth = if (h == tick_last_name) tick_nth + 1 else 0;
    tick_last_name = h;
    const key = netsum.bodyKey(h, tick_nth);
    const s = &tick_ring[ticks_pushed % tick_ring_len];
    s.bodies.append(gpa(), .{ .key = key, .v = @bitCast(v.*) }) catch return;
    const e = tick_names.getOrPut(gpa(), key) catch return;
    if (!e.found_existing) {
        const n = @min(text.len, e.value_ptr.text.len);
        @memcpy(e.value_ptr.text[0..n], text[0..n]);
        e.value_ptr.len = @intCast(n);
        e.value_ptr.chr = chr;
    }
}

/// the step's bodies done: its hash, the tick into the ring
export fn ns_TickEnd() callconv(.c) void {
    if (!ring_on) return;
    const s = &tick_ring[ticks_pushed % tick_ring_len];
    s.total = netsum.tickHash(s.bodies.items);
    ticks_pushed += 1;
}

fn keyOrder(a: [3]i64, b: [3]i64) std.math.Order {
    return std.mem.order(i64, &a, &b);
}

/// The ring's ticks to the file at path, from those of the minute two before the given one (the first differing
/// minute's: its walks parted in the minute before it) on: the names of the bodies, then per tick its head and the
/// bodies that changed since the tick before (all of the first). Returns the ticks written, 0 for none.
export fn ns_TickDump(
    path: [*:0]const u8,
    head: [*:0]const u8,
    year: c_int,
    hour: c_int,
    min: c_int,
) callconv(.c) c_int {
    const n = @min(ticks_pushed, tick_ring_len);
    if (n == 0) return 0;
    const first_tick = ticks_pushed - n;
    const at: [3]i64 = .{ year, hour, min };
    // the first tick at the given minute, then back over two minutes before it
    var start = first_tick;
    var m = ticks_pushed;
    for (first_tick..ticks_pushed) |t| {
        if (keyOrder(tick_ring[t % tick_ring_len].key, at) != .lt) {
            m = t;
            break;
        }
    }
    if (m < ticks_pushed) {
        var minutes: u32 = 0;
        var t = m;
        while (t > first_tick) : (t -= 1) {
            const before = &tick_ring[(t - 1) % tick_ring_len];
            if (keyOrder(before.key, tick_ring[t % tick_ring_len].key) != .eq) {
                minutes += 1;
                if (minutes > 2) break;
            }
        }
        start = t;
    }
    const f = std.c.fopen(path, "wb") orelse return 0;
    defer _ = std.c.fclose(f);
    var aw: Writer.Allocating = .init(gpa());
    defer aw.deinit();
    const w = &aw.writer;
    w.print("{s}", .{std.mem.span(head)}) catch return 0;
    var it = tick_names.iterator();
    while (it.next()) |e| {
        const b = e.value_ptr;
        w.print("body {x:0>8} {s}", .{ e.key_ptr.*, b.text[0..b.len] }) catch return 0;
        if (b.chr >= 0) w.print(" c{d}", .{b.chr}) catch return 0;
        w.writeByte('\n') catch return 0;
    }
    var last: std.AutoHashMapUnmanaged(u32, [6]u32) = .empty;
    defer last.deinit(gpa());
    var now: std.AutoHashMapUnmanaged(u32, void) = .empty;
    defer now.deinit(gpa());
    for (start..ticks_pushed) |t| {
        const s = &tick_ring[t % tick_ring_len];
        netsum.writeTickHead(w, s.step, s.when(), s.total, s.bodies.items.len) catch return 0;
        now.clearRetainingCapacity();
        for (s.bodies.items) |b| {
            now.put(gpa(), b.key, {}) catch return 0;
            const p = last.getOrPut(gpa(), b.key) catch return 0;
            if (p.found_existing and std.mem.eql(u32, &p.value_ptr.*, &b.v)) continue;
            p.value_ptr.* = b.v;
            netsum.writeTickBody(w, b) catch return 0;
        }
        var gone: std.ArrayList(u32) = .empty;
        defer gone.deinit(gpa());
        var pit = last.keyIterator();
        while (pit.next()) |k| if (!now.contains(k.*)) gone.append(gpa(), k.*) catch return 0;
        for (gone.items) |k| {
            _ = last.remove(k);
            netsum.writeTickGone(w, k) catch return 0;
        }
    }
    put(f, aw.written());
    return @intCast(ticks_pushed - start);
}

/// the memory the tick ring holds, in bytes
export fn ns_TickBytes() callconv(.c) c_uint {
    var n: usize = 0;
    for (&tick_ring) |*s| n += s.bodies.capacity * @sizeOf(netsum.TickBody);
    return @intCast(n);
}

fn tickReset() void {
    for (&tick_ring) |*s| s.bodies.clearAndFree(gpa());
    ticks_pushed = 0;
    tick_names.clearAndFree(gpa());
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
