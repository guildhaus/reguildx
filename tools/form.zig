//! The .form files as ZON (src/zig/form.zig):
//!
//!   form decode <file.form> <out.zon>     one form
//!   form unpack <archive> <dir>           every form of an archive (forms.bin0), as <dir>/<entry>.zon
//!   form encode <in.zon> <out.form>
//!   form patch <original.form> <patch.zon> <out.form>
//!   form pack <Resources> <assets> <out dir>    the archives assets/ makes of the install's (forms.bin5)
//!
//! A decoded form starts with comments naming its source and the SHA-256 of its bytes (a patch's `.original`).

const std = @import("std");
const assets = @import("assets");
const form_patch = assets.form_patch;
const form = form_patch.form;
const archive = @import("archive.zig");
const Io = std.Io;
const Dir = Io.Dir;
const Allocator = std.mem.Allocator;

const usage =
    \\usage: form decode <file.form> <out.zon>
    \\       form unpack <archive> <dir>
    \\       form encode <in.zon> <out.form>
    \\       form patch <original.form> <patch.zon> <out.form>
;

pub fn main(init: std.process.Init) !void {
    const io = init.io;
    const arena = init.arena.allocator();
    const args = try init.minimal.args.toSlice(arena);
    const cwd = Dir.cwd();
    if (args.len == 5 and std.mem.eql(u8, args[1], "patch")) {
        const original = cwd.readFileAlloc(io, args[2], arena, .unlimited) catch |err| fatal("cannot read {s}: {t}", .{ args[2], err });
        const source = cwd.readFileAllocOptions(io, args[3], arena, .unlimited, .of(u8), 0) catch |err| fatal("cannot read {s}: {t}", .{ args[3], err });
        var message: []const u8 = "";
        const bytes = form_patch.apply(init.gpa, arena, original, source, args[3], &message) catch |err| switch (err) {
            error.Invalid => fatal("{s}", .{message}),
            else => |e| return e,
        };
        return writeFile(io, cwd, args[4], bytes);
    }
    if (args.len == 5 and std.mem.eql(u8, args[1], "pack")) return pack(init, args[2], args[3], args[4]);
    if (args.len != 4) fatal("{s}", .{usage});
    const cmd, const in, const out = .{ args[1], args[2], args[3] };

    if (std.mem.eql(u8, cmd, "decode")) {
        const bytes = cwd.readFileAlloc(io, in, arena, .unlimited) catch |err| fatal("cannot read {s}: {t}", .{ in, err });
        const zon = try decodeToZon(arena, in, bytes);
        try writeFile(io, cwd, out, zon);
    } else if (std.mem.eql(u8, cmd, "unpack")) {
        const entries = archive.readAll(io, arena, cwd, in) catch |err| fatal("cannot read the archive {s}: {t}", .{ in, err });
        var n: usize = 0;
        for (entries) |e| {
            if (!std.ascii.endsWithIgnoreCase(e.name, ".form")) continue;
            const zon = try decodeToZon(arena, e.name, e.data);
            const path = try std.fmt.allocPrint(arena, "{s}/{s}.zon", .{ out, e.name[0 .. e.name.len - ".form".len] });
            try writeFile(io, cwd, path, zon);
            n += 1;
        }
        std.log.info("{d} forms from {s} in {s}", .{ n, in, out });
    } else if (std.mem.eql(u8, cmd, "encode")) {
        const source = cwd.readFileAllocOptions(io, in, arena, .unlimited, .of(u8), 0) catch |err| fatal("cannot read {s}: {t}", .{ in, err });
        var zdiag: std.zon.parse.Diagnostics = undefined;
        const f = form.parseZon(init.gpa, arena, source, &zdiag) catch |err| switch (err) {
            error.ParseZon => {
                zdiag.log(in);
                std.process.exit(1);
            },
            else => |e| return e,
        };
        var diag: form.Diagnostic = .{};
        const bytes = form.encode(arena, f, &diag) catch |err| switch (err) {
            error.Invalid => fatal("{s}: {f}", .{ in, diag }),
            else => |e| return e,
        };
        try writeFile(io, cwd, out, bytes);
    } else fatal("{s}", .{usage});
}

/// Every file under `assets_path` a patch, the archives of the install's `resources` they name the originals;
/// writes assets.pack's archives to `out`.
fn pack(init: std.process.Init, resources: []const u8, assets_path: []const u8, out: []const u8) !void {
    const io = init.io;
    const arena = init.arena.allocator();
    const cwd = Dir.cwd();

    var patches: std.ArrayList(assets.Patch) = .empty;
    var bases: std.ArrayList([]const u8) = .empty;
    var dir = cwd.openDir(io, assets_path, .{ .iterate = true }) catch |err| fatal("cannot open {s}: {t}", .{ assets_path, err });
    defer dir.close(io);
    var walker = try dir.walk(arena);
    while (try walker.next(io)) |e| {
        if (e.kind != .file) continue;
        const name = try std.mem.replaceOwned(u8, arena, e.path, "\\", "/");
        if (std.mem.indexOfScalar(u8, name, '/')) |slash| try bases.append(arena, name[0..slash]);
        const path = try std.fmt.allocPrint(arena, "{s}/{s}", .{ assets_path, name });
        const source = dir.readFileAllocOptions(io, e.path, arena, .unlimited, .of(u8), 0) catch |err| fatal("cannot read {s}: {t}", .{ path, err });
        try patches.append(arena, .{ .name = name, .path = path, .source = source });
    }

    // the archives the folders name (each read once)
    var originals: std.ArrayList(assets.Archive) = .empty;
    var res = cwd.openDir(io, resources, .{ .iterate = true }) catch |err| fatal("cannot open {s}: {t}", .{ resources, err });
    defer res.close(io);
    var it = res.iterate();
    while (try it.next(io)) |e| {
        if (e.kind != .file) continue;
        for (bases.items) |base| {
            if (assets.rank(e.name, base) == null) continue;
            const path = try std.fs.path.join(arena, &.{ resources, e.name });
            const entries = archive.readAll(io, arena, cwd, path) catch |err| fatal("cannot read the archive {s}: {t}", .{ path, err });
            try originals.append(arena, .{ .name = try arena.dupe(u8, e.name), .entries = entries });
            break;
        }
    }

    var message: []const u8 = "";
    const outputs = assets.pack(init.gpa, arena, originals.items, patches.items, &message) catch |err| switch (err) {
        error.Invalid => fatal("{s}", .{message}),
        else => |e| return e,
    };
    try cwd.createDirPath(io, out);
    for (outputs) |o| try writeFile(io, cwd, try std.fs.path.join(arena, &.{ out, o.name }), o.data);
}

fn decodeToZon(arena: Allocator, name: []const u8, bytes: []const u8) ![]const u8 {
    var diag: form.Diagnostic = .{};
    const f = form.decode(arena, bytes, &diag) catch |err| switch (err) {
        error.Invalid => fatal("{s}: {f}", .{ name, diag }),
        else => |e| return e,
    };
    var out: Io.Writer.Allocating = .init(arena);
    try out.writer.print("// {s}\n// sha256: {s}\n", .{ name, &form.sha256Hex(bytes) });
    try form.writeZon(&out.writer, f);
    return out.written();
}

fn writeFile(io: Io, dir: Dir, path: []const u8, data: []const u8) !void {
    if (std.fs.path.dirname(path)) |parent| try dir.createDirPath(io, parent);
    dir.writeFile(io, .{ .sub_path = path, .data = data }) catch |err| fatal("cannot write {s}: {t}", .{ path, err });
}

fn fatal(comptime fmt: []const u8, args: anytype) noreturn {
    std.log.err(fmt, args);
    std.process.exit(1);
}
