//! The port's version check (include/ver.h, docs/network.md): a hash of the build, the running exe's
//! bytes, and one of the game data the simulation reads, which every game's hello carries; the session refuses a
//! game whose hashes differ from the host's. Two machines that run other code or read other tables would compute
//! apart from the first minute on.

const std = @import("std");
const builtin = @import("builtin");

const Hasher = std.hash.Wyhash;
const chunk_len = 0x10000;

/// A file of the game data: the directory it is found in, its name under it.
pub const Base = enum { game, gfx, exe_dir };
pub const DataFile = struct { base: Base, name: []const u8 };

/// The files every machine's simulation reads: the building and object tables (f3gmt.c gm_LoadTables), the AI's
/// action weights and the alchemists' prototypes (amr.c, ahm.c) with the tables made of them and the history's
/// (gamedata\ai, which the vfs root holds), and the archives of the scripts every machine runs (evt.c), the AI's
/// groups (ai_aDataPathname) and the scenes (the town's layout), each archive with the overlays the vfs reads above
/// it (vfs.h: *.bin5 .. *.bin0). Left out: the textures, animations, objects, sounds and texts, which only draw or
/// sound (objects.bin also gives the bodies' shapes: 28 MB, too much for a check at every join), and the city
/// files, which the host's upload carries.
pub const data_files = [_]DataFile{
    .{ .base = .game, .name = "data\\A_Geb.dat" },
    .{ .base = .game, .name = "data\\A_Obj.dat" },
    .{ .base = .exe_dir, .name = "ai_method_addon.ini" },
    .{ .base = .exe_dir, .name = "alchemy_data.ini" },
    .{ .base = .gfx, .name = "gamedata\\ai\\ai_data_2.dfn" },
    .{ .base = .gfx, .name = "gamedata\\ai\\alchemy.dfn" },
    .{ .base = .gfx, .name = "gamedata\\ai\\historical.dfn" },
} ++ archive("scripts") ++ archive("groups") ++ archive("scenes");

const overlays = [_][]const u8{ "", "0", "1", "2", "3", "4", "5" };

fn archive(comptime stem: []const u8) [overlays.len]DataFile {
    var files: [overlays.len]DataFile = undefined;
    for (overlays, &files) |o, *f| f.* = .{ .base = .gfx, .name = stem ++ ".bin" ++ o };
    return files;
}

/// A file's hash; null: it cannot be opened.
pub const Source = struct {
    ctx: *anyopaque,
    hashFile: *const fn (ctx: *anyopaque, path: [:0]const u8) ?u64,
};

const max_path = 0x400;

/// The data's hash: each file's name and its hash, an absent one's marked, in the list's order. Each base is a list
/// of directories, a file taken from the first that has it, as the vfs reads its root above its base; empty ones are
/// left out. Their paths end in a separator (the C's main_GamePath / main_GfxPath and main_BaseGfxPath / the exe's
/// directory).
pub fn dataHash(src: Source, bases: std.enums.EnumArray(Base, []const []const u8)) u64 {
    var h = Hasher.init(0);
    var path: [max_path]u8 = undefined;
    for (data_files) |f| {
        h.update(f.name);
        const mark: Mark, const fh: ?u64 = for (bases.get(f.base)) |dir| {
            if (dir.len == 0) continue;
            const full = std.fmt.bufPrintSentinel(&path, "{s}{s}", .{ dir, f.name }, 0) catch
                break .{ .too_long, null };
            if (src.hashFile(src.ctx, full)) |found| break .{ .present, found };
        } else .{ .absent, null };
        h.update(&.{@backingInt(mark)});
        if (fh) |x| h.update(std.mem.asBytes(&x));
    }
    return h.final();
}

const Mark = enum(u8) { present, absent, too_long };

// ---- the game's (include/ver.h) ---------------------------------------------------------------------------------

const VerHashes = struct { build: u64, data: u64 };
/// computed once, at the first call (the host's server start, a hello): the exe and the data do not change while the
/// game runs
var cached: ?VerHashes = null;

extern var main_GamePath: [264]u8;
extern var main_GfxPath: [264]u8;
extern var main_BaseGfxPath: [264]u8;
extern "kernel32" fn GetModuleFileNameA(module: ?*anyopaque, name: [*]u8, size: u32) callconv(.winapi) u32;

const stdio = struct {
    fn hashFile(_: *anyopaque, path: [:0]const u8) ?u64 {
        const f = std.c.fopen(path, "rb") orelse return null;
        defer _ = std.c.fclose(f);
        var h = Hasher.init(0);
        var buf: [chunk_len]u8 = undefined;
        while (true) {
            const n = std.c.fread(&buf, 1, buf.len, f);
            h.update(buf[0..n]);
            if (n < buf.len) return h.final();
        }
    }
};

fn compute() VerHashes {
    var exe: [max_path]u8 = undefined;
    const n = GetModuleFileNameA(null, &exe, exe.len - 1);
    exe[n] = 0;
    const path = exe[0..n :0];
    var unused: u8 = 0;
    const src: Source = .{ .ctx = &unused, .hashFile = stdio.hashFile };
    const dir_end = if (std.mem.lastIndexOfScalar(u8, path, '\\')) |i| i + 1 else 0;
    return .{
        // an exe that cannot be read hashes as 0: a host that refuses everyone shows the fault
        .build = stdio.hashFile(&unused, path) orelse 0,
        .data = dataHash(src, .init(.{
            .game = &.{std.mem.sliceTo(&main_GamePath, 0)},
            .gfx = &.{ std.mem.sliceTo(&main_GfxPath, 0), std.mem.sliceTo(&main_BaseGfxPath, 0) },
            .exe_dir = &.{path[0..dir_end]},
        })),
    };
}

/// include/ver.h: this game's hashes
fn verGet(build: *u64, data: *u64) callconv(.c) void {
    const v = cached orelse blk: {
        cached = compute();
        break :blk cached.?;
    };
    build.* = v.build;
    data.* = v.data;
}

/// include/ver.h: the hashes if a call of ver_Get computed them, without reading a file
fn verCached(build: *u64, data: *u64) callconv(.c) c_int {
    const v = cached orelse return 0;
    build.* = v.build;
    data.* = v.data;
    return 1;
}

comptime {
    if (!builtin.is_test) {
        @export(&verGet, .{ .name = "ver_Get" });
        @export(&verCached, .{ .name = "ver_Cached" });
    }
}

// ---- tests ------------------------------------------------------------------------------------------------------

const testing = std.testing;

/// files by path: their bytes, or absent
const FakeFiles = struct {
    files: []const struct { []const u8, []const u8 },

    fn hashFile(ctx: *anyopaque, path: [:0]const u8) ?u64 {
        const self: *const FakeFiles = @ptrCast(@alignCast(ctx));
        for (self.files) |f| if (std.mem.eql(u8, f[0], path)) return Hasher.hash(0, f[1]);
        return null;
    }

    fn hash(self: *FakeFiles) u64 {
        return self.hashIn(&.{"R\\"});
    }

    fn hashIn(self: *FakeFiles, gfx: []const []const u8) u64 {
        const bases: std.enums.EnumArray(Base, []const []const u8) =
            .init(.{ .game = &.{"G\\"}, .gfx = gfx, .exe_dir = &.{"E\\"} });
        return dataHash(.{ .ctx = self, .hashFile = hashFile }, bases);
    }
};

test "the data's hash follows the files' bytes, and tells an absent file from an empty one" {
    var base: FakeFiles = .{ .files = &.{ .{ "G\\data\\A_Geb.dat", "geb" }, .{ "R\\scripts.bin", "s" } } };
    var same: FakeFiles = .{ .files = &.{ .{ "G\\data\\A_Geb.dat", "geb" }, .{ "R\\scripts.bin", "s" } } };
    var changed: FakeFiles = .{ .files = &.{ .{ "G\\data\\A_Geb.dat", "geB" }, .{ "R\\scripts.bin", "s" } } };
    var overlay: FakeFiles = .{ .files = &.{
        .{ "G\\data\\A_Geb.dat", "geb" }, .{ "R\\scripts.bin", "s" }, .{ "R\\scripts.bin1", "" },
    } };
    var moved: FakeFiles = .{ .files = &.{ .{ "G\\data\\A_Geb.dat", "geb" }, .{ "R\\groups.bin", "s" } } };
    try testing.expectEqual(base.hash(), same.hash());
    try testing.expect(base.hash() != changed.hash());
    try testing.expect(base.hash() != overlay.hash());
    try testing.expect(base.hash() != moved.hash());
}

test "the data's hash takes a file from the first directory of a base that has it, as the vfs" {
    var flat: FakeFiles = .{ .files = &.{ .{ "G\\data\\A_Geb.dat", "geb" }, .{ "R\\scripts.bin", "s" } } };
    var layered: FakeFiles = .{ .files = &.{ .{ "G\\data\\A_Geb.dat", "geb" }, .{ "B\\scripts.bin", "s" } } };
    var over: FakeFiles = .{ .files = &.{
        .{ "G\\data\\A_Geb.dat", "geb" }, .{ "O\\scripts.bin", "s" }, .{ "B\\scripts.bin", "other" },
    } };
    try testing.expectEqual(flat.hash(), layered.hashIn(&.{ "O\\", "B\\" }));
    try testing.expectEqual(flat.hash(), over.hashIn(&.{ "O\\", "B\\" }));
    try testing.expectEqual(flat.hash(), flat.hashIn(&.{ "R\\", "" }));
    try testing.expect(flat.hash() != over.hashIn(&.{ "B\\", "O\\" }));
}
