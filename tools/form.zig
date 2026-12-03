//! The .form files as ZON (src/zig/form.zig):
//!
//!   form decode <file.form> <out.zon>     one form
//!   form unpack <archive> <dir>           every form of an archive (forms.bin0), as <dir>/<entry>.zon
//!   form encode <in.zon> <out.form>
//!   form patch <original.form> <patch.zon> <out.form>
//!
//! A decoded form starts with comments naming its source and the SHA-256 of its bytes (a patch's `.original`).

const std = @import("std");
const form_patch = @import("form_patch");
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
