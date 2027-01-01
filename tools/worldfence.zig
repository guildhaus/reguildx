//! The World's fence in C (docs/world.md, the fence): `worldfence <archive>` reads the game's C units' objects (a
//! static library of them, built for the check with the game's flags) and fails (exit 1) on a unit outside `writers`
//! that names a World global by its writable symbol. The World's globals are the symbols the objects define in the
//! World's section (.world, include/worldguard.h), whatever their record: a global added to the World is fenced
//! without a change here. A unit outside `writers` is compiled with WORLD_READONLY (build.zig): world.h gives it the
//! globals const, by their read-only symbols (`<name>$ro`), so that a write through one fails its compile, and a
//! writable symbol in its object is one it declared itself. A unit in `writers` that names none fails the check too:
//! the list keeps to today's writers.
//!
//! Not seen: a pointer to a World record that a writer's function hands out; the World's guard (include/worldguard.h)
//! catches a write through one at run time.
//!
//! Part of `zig build` (build.zig): it runs on every build of reguildx.exe.

const std = @import("std");
const Io = std.Io;
const Allocator = std.mem.Allocator;

/// The C units compiled with the World writable, by their file names, each with why: the simulation (the message
/// points' shared code), or a unit that mixes it with presentation, or presentation that hands World records to
/// functions taking them writable (the C API is not yet const-correct).
pub const writers = [_]struct { []const u8, []const u8 }{
    .{ "ahm.c", "simulation: the alchemists and their recipes" },
    .{ "ahm_net.c", "simulation: the alchemists' messages and values" },
    .{ "ai.c", "simulation: the AI's characters, desires and masters; defines ai_UpdateInfo" },
    .{ "aicannon.c", "simulation: the AI's cannon aiming and firing" },
    .{ "aip.c", "simulation: the AI's social actions" },
    .{ "aishared.c", "simulation: the home machine and the shared region; defines ai_HomeChars" },
    .{ "am.c", "simulation: the AI's building decisions and the decision table's callbacks" },
    .{ "am_grave.c", "simulation: the AI's graveyard actions" },
    .{ "amr.c", "simulation: the AI's action table, duels and torture" },
    .{ "amr_b.c", "simulation: the AI's action callbacks" },
    .{ "amt.c", "simulation: offices and guilds; defines amt_Flip" },
    .{ "amt_ai.c", "simulation: the AI's helpers (searches, prices, desires)" },
    .{ "anm.c", "simulation: the animals; defines anm_Animals" },
    .{ "cabinet.c", "presentation: the cabinet's windows, World records to writable parameters" },
    .{ "ch.c", "simulation: the bodies' action queue and walks in the town" },
    .{ "chwalk.c", "simulation: the bodies' actions and walking" },
    .{ "cm.c", "simulation: the game messages' handlers" },
    .{ "cmfight.c", "mixed: the fights' rules and their windows" },
    .{ "cmscene.c", "mixed: the parties' shared runs and their cutscenes" },
    .{ "contacts2.c", "presentation: the contacts' windows, World records to writable parameters" },
    .{ "crimewin.c", "presentation: the crime windows, World records to writable parameters" },
    .{ "f3gm.c", "mixed: characters' creation, homes and statistics, and the income screen" },
    .{ "f3gmt.c", "simulation: the clock and the game's tables; defines ai_CharCount, ai_TownChar" },
    .{ "f3init.c", "simulation: the town's start; defines the judges" },
    .{ "f3snd.c", "presentation: the sounds, World records to writable parameters" },
    .{ "grave.c", "simulation: the graveyards, graves and seances" },
    .{ "gs.c", "simulation: laws, crimes and evidence; defines gv_Decisions" },
    .{ "gv.c", "simulation: the graveyard module, avatars and cannon salvos; defines gv_Avatars" },
    .{ "he.c", "simulation: the event records and handlers" },
    .{ "he_b.c", "simulation: the income, production, trade and research events" },
    .{ "he_c.c", "simulation: the upgrade, hiring, transport and order events" },
    .{ "he_errand.c", "simulation: the AI's errands and crews" },
    .{ "he_grave.c", "simulation: the graveyard and meeting events" },
    .{ "he_gypsy.c", "simulation: the gypsy, curse, trial and circus events" },
    .{ "he_person.c", "simulation: the person events" },
    .{ "he_recipe.c", "simulation: the alchemist events" },
    .{ "he_secret.c", "simulation: the secret room and Domizil events" },
    .{ "hmt.c", "simulation: the historical events and the elections" },
    .{ "hst.c", "mixed: the history's rules and its texts and dialogs" },
    .{ "lc.c", "presentation: the production and trade windows, World records to writable parameters" },
    .{ "lcamt.c", "presentation: the amount lists and panels, World records to writable parameters" },
    .{ "lcdom.c", "presentation: the Domizil's windows, World records to writable parameters" },
    .{ "lcmap.c", "presentation: the town map and news, World records to writable parameters" },
    .{ "ls.c", "simulation: the save games' reading (a load writes the World)" },
    .{ "main.c", "mixed: the round loop and the main menu; defines gm_CarryRecords, he_ApEvents" },
    .{ "mission.c", "simulation: the missions" },
    .{ "mission_io.c", "simulation: the missions' saving and loading" },
    .{ "netsum.c", "check: its desync test changes a player record on purpose" },
    .{ "ord.c", "simulation: the characters' order handlers" },
    .{ "ordgrid.c", "simulation: the crime grid's counts" },
    .{ "pokerwin.c", "presentation: the poker windows, World records to writable parameters" },
    .{ "rd.c", "simulation: the vegetation map and roads" },
    .{ "rdroad.c", "simulation: the roads and building sites; defines ai_NSites, ai_Bauplaetze" },
    .{ "rmsg.c", "simulation: the AI's message callbacks" },
    .{ "rt.c", "mixed: the carts' routes and their dialogs" },
    .{ "shot.c", "simulation: the wind and the cannon balls" },
    .{ "sndclick.c", "presentation: the click sounds, World records to writable parameters" },
    .{ "sv.c", "mixed: the screen's panels and the frame's write point" },
    .{ "sv_t.c", "presentation: the tutorial and tooltips, World records to writable parameters" },
    .{ "svcannon.c", "presentation: the cannon scene, World records to writable parameters" },
    .{ "svgrave.c", "presentation: the graveyard windows, World records to writable parameters" },
    .{ "svtip.c", "presentation: the tooltips and bookmarks, World records to writable parameters" },
    .{ "tb.c", "simulation: the game's ticks; defines tb_GameTicks" },
    .{ "testplay.c", "test: the test player's setups and checks, World records to writable parameters" },
    .{ "townwin.c", "presentation: the town windows, World records to writable parameters" },
    .{ "usegood.c", "mixed: the goods' use callbacks and the trial steps" },
    .{ "viewchaos.c", "test: the view's changes, World records to writable parameters" },
    .{ "worldguard.c", "the World's storage (world.h WORLD_STORAGE) and its guard" },
};

/// whether the unit of the file `name` (a path or a file name) is compiled with the World writable
pub fn writes(name: []const u8) bool {
    const base = std.fs.path.basename(name);
    for (writers) |w| if (std.mem.eql(u8, w[0], base)) return true;
    return false;
}

pub const Error = error{ NotArchive, Truncated, BadObject };

/// An object's external symbols: those it defines in the World's section, those it names undefined.
pub const Symbols = struct {
    world: []const []const u8,
    undefined: []const []const u8,
};

const read_only_suffix = "$ro";

/// The external symbols of the COFF object obj (regular or bigobj); its World symbols without their read-only aliases.
pub fn symbols(arena: Allocator, obj: []const u8) (Error || Allocator.Error)!Symbols {
    const big = obj.len >= 4 and std.mem.readInt(u16, obj[0..2], .little) == 0 and
        std.mem.readInt(u16, obj[2..4], .little) == 0xffff;
    const h: struct { sections: u32, section_at: usize, symtab: u32, n_syms: u32, sym_size: usize } = if (big) .{
        .sections = try u32At(obj, 44),
        .section_at = 56,
        .symtab = try u32At(obj, 48),
        .n_syms = try u32At(obj, 52),
        .sym_size = 20,
    } else .{
        .sections = try u16At(obj, 2),
        .section_at = 20 + @as(usize, try u16At(obj, 16)),
        .symtab = try u32At(obj, 8),
        .n_syms = try u32At(obj, 12),
        .sym_size = 18,
    };
    const strtab = @as(usize, h.symtab) + @as(usize, h.n_syms) * h.sym_size;
    if (strtab > obj.len) return error.Truncated;

    // the sections of the World (.world, .world$m, ...), by their 1-based numbers
    var world_sections: std.DynamicBitSetUnmanaged = try .initEmpty(arena, h.sections + 1);
    for (0..h.sections) |i| {
        const at = h.section_at + i * 40;
        if (at + 40 > obj.len) return error.Truncated;
        const name = try longName(obj, strtab, obj[at..][0..8]);
        if (std.mem.eql(u8, name, ".world") or std.mem.startsWith(u8, name, ".world$"))
            world_sections.set(i + 1);
    }

    var world: std.ArrayList([]const u8) = .empty;
    var undef: std.ArrayList([]const u8) = .empty;
    var i: usize = 0;
    while (i < h.n_syms) {
        const at = h.symtab + i * h.sym_size;
        if (at + h.sym_size > obj.len) return error.Truncated;
        const e = obj[at..][0..h.sym_size];
        const section: i32 = if (big)
            std.mem.readInt(i32, e[12..16], .little)
        else
            std.mem.readInt(i16, e[12..14], .little);
        const class = e[h.sym_size - 2];
        const aux = e[h.sym_size - 1];
        i += 1 + aux;
        if (class != 2) continue;
        const name = try symbolName(obj, strtab, e[0..8]);
        if (section == 0) {
            try undef.append(arena, name);
        } else if (section > 0 and section <= h.sections and world_sections.isSet(@intCast(section)) and
            !std.mem.endsWith(u8, name, read_only_suffix))
        {
            try world.append(arena, name);
        }
    }
    return .{ .world = world.items, .undefined = undef.items };
}

fn symbolName(obj: []const u8, strtab: usize, raw: *const [8]u8) Error![]const u8 {
    if (std.mem.readInt(u32, raw[0..4], .little) == 0)
        return cString(obj, strtab + std.mem.readInt(u32, raw[4..8], .little));
    return raw[0 .. std.mem.indexOfScalar(u8, raw, 0) orelse 8];
}

/// a section's name: its 8 bytes, or `/<offset>` into the string table
fn longName(obj: []const u8, strtab: usize, raw: *const [8]u8) Error![]const u8 {
    const short = raw[0 .. std.mem.indexOfScalar(u8, raw, 0) orelse 8];
    if (short.len < 2 or short[0] != '/') return short;
    const off = std.fmt.parseInt(u32, short[1..], 10) catch return short;
    return cString(obj, strtab + off);
}

fn cString(b: []const u8, at: usize) Error![]const u8 {
    if (at >= b.len) return error.Truncated;
    const end = std.mem.indexOfScalarPos(u8, b, at, 0) orelse return error.Truncated;
    return b[at..end];
}

pub const Member = struct { name: []const u8, data: []const u8 };

/// The objects of an ar archive (GNU or COFF naming), without its symbol and name tables.
pub fn members(arena: Allocator, archive: []const u8) (Error || Allocator.Error)![]Member {
    const magic = "!<arch>\n";
    if (!std.mem.startsWith(u8, archive, magic)) return error.NotArchive;
    var list: std.ArrayList(Member) = .empty;
    var names: []const u8 = "";
    var at: usize = magic.len;
    while (at + 60 <= archive.len) {
        const hdr = archive[at..][0..60];
        const size = std.fmt.parseInt(usize, std.mem.trim(u8, hdr[48..58], " "), 10) catch return error.NotArchive;
        const start = at + 60;
        if (start + size > archive.len) return error.Truncated;
        const data = archive[start..][0..size];
        at = start + size + (size & 1);
        const raw = std.mem.trimEnd(u8, hdr[0..16], " ");
        if (std.mem.eql(u8, raw, "/") or std.mem.eql(u8, raw, "/SYM64/") or std.mem.eql(u8, raw, "__.SYMDEF")) continue;
        if (std.mem.eql(u8, raw, "//")) {
            names = data;
            continue;
        }
        const name = if (raw.len > 1 and raw[0] == '/') blk: {
            const off = std.fmt.parseInt(usize, raw[1..], 10) catch return error.NotArchive;
            if (off >= names.len) return error.Truncated;
            const end = std.mem.indexOfAnyPos(u8, names, off, "/\n\x00") orelse names.len;
            break :blk names[off..end];
        } else std.mem.trimEnd(u8, raw, "/");
        try list.append(arena, .{ .name = name, .data = data });
    }
    return list.items;
}

/// the unit's file name of an object's member name (`ai.obj`, `ai.o`): `ai.c`
fn unitName(arena: Allocator, member: []const u8) Allocator.Error![]const u8 {
    const base = std.fs.path.basename(member);
    const stem = if (std.mem.lastIndexOfScalar(u8, base, '.')) |d| base[0..d] else base;
    return std.fmt.allocPrint(arena, "{s}.c", .{stem});
}

pub const Finding = union(enum) {
    /// a unit outside `writers` names the World global writably
    writes: struct { unit: []const u8, symbol: []const u8 },
    /// a unit in `writers` names no World global writably
    stale: []const u8,
};

/// The check on the objects: the units' writable references to the World, against `writers`.
pub fn check(arena: Allocator, objects: []const Member) (Error || Allocator.Error)![]Finding {
    var world: std.StringHashMapUnmanaged(void) = .empty;
    const syms = try arena.alloc(Symbols, objects.len);
    for (objects, syms) |m, *s| {
        s.* = try symbols(arena, m.data);
        for (s.world) |name| try world.put(arena, name, {});
    }
    var found: std.ArrayList(Finding) = .empty;
    var writing: std.StringHashMapUnmanaged(void) = .empty;
    for (objects, syms) |m, s| {
        const unit = try unitName(arena, m.name);
        // a unit that defines World storage writes it; else its first undefined World symbol
        const named: ?[]const u8 = if (s.world.len > 0) s.world[0] else for (s.undefined) |name| {
            if (world.contains(name)) break name;
        } else null;
        const name = named orelse continue;
        try writing.put(arena, unit, {});
        if (!writes(unit)) try found.append(arena, .{ .writes = .{ .unit = unit, .symbol = name } });
    }
    for (writers) |w| if (!writing.contains(w[0])) try found.append(arena, .{ .stale = w[0] });
    return found.items;
}

pub fn main(init: std.process.Init) !void {
    const io = init.io;
    const arena = init.arena.allocator();
    const args = try init.minimal.args.toSlice(arena);
    var buf: [4096]u8 = undefined;
    var fw = Io.File.stderr().writer(io, &buf);
    const out = &fw.interface;
    if (args.len != 2) {
        try out.print("usage: worldfence <archive of the game's C objects>\n", .{});
        try out.flush();
        std.process.exit(2);
    }
    const archive = try Io.Dir.cwd().readFileAlloc(io, args[1], arena, .unlimited);
    const found = check(arena, members(arena, archive) catch |err| {
        try out.print("worldfence: {s}: cannot read the archive: {t}\n", .{ args[1], err });
        try out.flush();
        std.process.exit(2);
    }) catch |err| {
        try out.print("worldfence: {s}: cannot read an object: {t}\n", .{ args[1], err });
        try out.flush();
        std.process.exit(2);
    };
    for (found) |f| switch (f) {
        .writes => |x| try out.print("worldfence: {s} names the World's {s} writably: it writes the World outside " ++
            "the simulation; make it read it const (world.h WORLD_READONLY), or list it in tools/worldfence.zig " ++
            "writers with why\n", .{ x.unit, x.symbol }),
        .stale => |u| try out.print("worldfence: {s} names no World global writably: take it off " ++
            "tools/worldfence.zig writers\n", .{u}),
    };
    try out.flush();
    if (found.len != 0) std.process.exit(1);
}

fn u16At(b: []const u8, at: usize) Error!u16 {
    if (at > b.len or b.len - at < 2) return error.Truncated;
    return std.mem.readInt(u16, b[at..][0..2], .little);
}

fn u32At(b: []const u8, at: usize) Error!u32 {
    if (at > b.len or b.len - at < 4) return error.Truncated;
    return std.mem.readInt(u32, b[at..][0..4], .little);
}

// ---- tests ----------------------------------------------------------------------------------------------------

const testing = std.testing;

/// a COFF object of sections and external symbols: (name, section number: 0 undefined)
fn testObject(arena: Allocator, sections: []const []const u8, syms: []const struct { []const u8, i16 }) ![]u8 {
    var strtab: std.ArrayList(u8) = .empty;
    try strtab.appendNTimes(arena, 0, 4);
    var out: std.ArrayList(u8) = .empty;
    const symtab: u32 = @intCast(20 + 40 * sections.len);
    var hdr: [20]u8 = @splat(0);
    std.mem.writeInt(u16, hdr[0..2], 0x14c, .little);
    std.mem.writeInt(u16, hdr[2..4], @intCast(sections.len), .little);
    std.mem.writeInt(u32, hdr[8..12], symtab, .little);
    std.mem.writeInt(u32, hdr[12..16], @intCast(syms.len), .little);
    try out.appendSlice(arena, &hdr);
    for (sections) |name| {
        var s: [40]u8 = @splat(0);
        if (name.len <= 8) @memcpy(s[0..name.len], name) else {
            _ = try std.fmt.bufPrint(&s, "/{d}", .{strtab.items.len});
            try strtab.appendSlice(arena, name);
            try strtab.append(arena, 0);
        }
        try out.appendSlice(arena, &s);
    }
    for (syms) |sym| {
        var e: [18]u8 = @splat(0);
        if (sym[0].len <= 8) @memcpy(e[0..sym[0].len], sym[0]) else {
            std.mem.writeInt(u32, e[4..8], @intCast(strtab.items.len), .little);
            try strtab.appendSlice(arena, sym[0]);
            try strtab.append(arena, 0);
        }
        std.mem.writeInt(i16, e[12..14], sym[1], .little);
        e[16] = 2;
        try out.appendSlice(arena, &e);
    }
    std.mem.writeInt(u32, strtab.items[0..4], @intCast(strtab.items.len), .little);
    try out.appendSlice(arena, strtab.items);
    return out.items;
}

fn testArchive(arena: Allocator, objs: []const Member) ![]u8 {
    var out: std.ArrayList(u8) = .empty;
    try out.appendSlice(arena, "!<arch>\n");
    var names: std.ArrayList(u8) = .empty;
    for (objs) |m| {
        try names.appendSlice(arena, m.name);
        try names.appendSlice(arena, "/\n");
    }
    var hdr: [60]u8 = @splat(' ');
    _ = try std.fmt.bufPrint(&hdr, "//", .{});
    _ = try std.fmt.bufPrint(hdr[48..], "{d}", .{names.items.len});
    hdr[58] = '`';
    hdr[59] = '\n';
    try out.appendSlice(arena, &hdr);
    try out.appendSlice(arena, names.items);
    if (names.items.len & 1 != 0) try out.append(arena, '\n');
    var off: usize = 0;
    for (objs) |m| {
        hdr = @splat(' ');
        _ = try std.fmt.bufPrint(&hdr, "/{d}", .{off});
        _ = try std.fmt.bufPrint(hdr[48..], "{d}", .{m.data.len});
        hdr[58] = '`';
        hdr[59] = '\n';
        off += m.name.len + 2;
        try out.appendSlice(arena, &hdr);
        try out.appendSlice(arena, m.data);
        if (m.data.len & 1 != 0) try out.append(arena, '\n');
    }
    return out.items;
}

test "check: a unit outside writers that names a World global writably is found, the read-only one not" {
    var a: std.heap.ArenaAllocator = .init(testing.allocator);
    defer a.deinit();
    const arena = a.allocator();
    const storage = try testObject(arena, &.{ ".text", ".world$m" }, &.{
        .{ "_ai_Chars", 2 }, .{ "_ai_Chars$ro", 2 }, .{ "_main_Local", 1 },
    });
    const reader = try testObject(arena, &.{".text"}, &.{ .{ "_ai_Chars$ro", 0 }, .{ "_main_Local", 0 } });
    const sneak = try testObject(arena, &.{".text"}, &.{.{ "_ai_Chars", 0 }});
    const defines = try testObject(arena, &.{ ".text", ".world" }, &.{.{ "_my_WorldCounterWithALongName", 2 }});
    const archive = try testArchive(arena, &.{
        .{ .name = "worldguard.obj", .data = storage },
        .{ .name = "lobby.obj", .data = reader },
        .{ .name = "desync.obj", .data = sneak },
        .{ .name = "evt.obj", .data = defines },
    });
    const found = try check(arena, try members(arena, archive));
    var writes_found: usize = 0;
    for (found) |f| switch (f) {
        .writes => |x| {
            writes_found += 1;
            try testing.expect(std.mem.eql(u8, x.unit, "desync.c") or std.mem.eql(u8, x.unit, "evt.c"));
            if (std.mem.eql(u8, x.unit, "desync.c")) try testing.expectEqualStrings("_ai_Chars", x.symbol);
            if (std.mem.eql(u8, x.unit, "evt.c"))
                try testing.expectEqualStrings("_my_WorldCounterWithALongName", x.symbol);
        },
        // every writer but worldguard.c is missing from this archive
        .stale => |u| try testing.expect(!std.mem.eql(u8, u, "worldguard.c")),
    };
    try testing.expectEqual(2, writes_found);
}

test "writers: each a unit of src/, listed once" {
    for (writers, 0..) |w, i| {
        try testing.expect(std.mem.endsWith(u8, w[0], ".c"));
        try testing.expect(w[1].len > 0);
        for (writers[i + 1 ..]) |v| try testing.expect(!std.mem.eql(u8, w[0], v[0]));
    }
}
