//! Writes the editor setup: `zig build cdb` runs this as
//!
//!   cdb <zig exe> <project dir> <zls exe, or -> <compile args...> (--group <group args...> -- <sources...>)...
//!
//! A group is one artifact's own sources with its own args (its include paths): each source is listed once, in the
//! first group that compiles it.
//!
//! and writes, into the project directory (both gitignored, with this checkout's absolute paths):
//!
//!   compile_commands.json   one clang command per C source, for clangd (its background index, and so project-wide
//!                           references and symbols, covers the files listed here)
//!   .zed/settings.json      Zed: build.zig.zon's ZLS and the build's zig (ZLS takes only an absolute zig path), clangd's options
//!
//! The commands are `zig cc`'s, spelled for a plain clang: clangd cannot ask zig.exe for its headers, and clang does
//! not parse zig's target name. So they give the target as clang names it, zig's system headers instead of clang's,
//! and the macros zig's driver adds. Settings for clangd itself are in .clangd (committed).

const std = @import("std");
const Dir = std.Io.Dir;
const Allocator = std.mem.Allocator;

const clang_target = "--target=i386-unknown-windows-gnu";

/// zig's own header directories for x86-windows-gnu that exist (`zig cc -###` lists a few more), relative to zig.exe
const system_includes = [_][]const u8{
    "lib/include",
    "lib/libc/include/any-windows-any",
};

/// the macros zig's driver adds for x86-windows-gnu (`zig cc -###`)
const driver_macros = [_][]const u8{
    "__MSVCRT_VERSION__=0xE00",
    "_WIN32_WINNT=0x0a00",
    "__CRT__NO_INLINE",
};

pub fn main(init: std.process.Init) !void {
    const io = init.io;
    const arena = init.arena.allocator();
    const args = try init.minimal.args.toSlice(arena);
    if (args.len < 5) fatal("usage: cdb <zig exe> <project dir> <zls exe, or -> <compile args...> (--group <args...> -- <sources...>)...", .{});
    const zig_exe = try forward(arena, args[1]);
    const rest = args[4..];
    const first_group = for (rest, 0..) |a, i| {
        if (std.mem.eql(u8, a, "--group")) break i;
    } else fatal("cdb: no --group", .{});
    const compile_args = rest[0..first_group];
    const Group = struct { args: []const []const u8, sources: []const []const u8 };
    var groups: std.ArrayList(Group) = .empty;
    {
        var i = first_group;
        while (i < rest.len) {
            if (!std.mem.eql(u8, rest[i], "--group")) fatal("cdb: expected --group at '{s}'", .{rest[i]});
            const args_start = i + 1;
            const sep = for (rest[args_start..], args_start..) |a, j| {
                if (std.mem.eql(u8, a, "--")) break j;
            } else fatal("cdb: no -- after --group", .{});
            const end = for (rest[sep + 1 ..], sep + 1..) |a, j| {
                if (std.mem.eql(u8, a, "--group")) break j;
            } else rest.len;
            try groups.append(arena, .{ .args = rest[args_start..sep], .sources = rest[sep + 1 .. end] });
            i = end;
        }
    }

    const cwd = Dir.cwd();
    const project = try forward(arena, try cwd.realPathFileAlloc(io, args[2], arena));
    var project_dir = try cwd.openDir(io, project, .{});
    defer project_dir.close(io);
    const zig_dir = std.fs.path.dirname(zig_exe) orelse ".";

    // compile_commands.json
    var command: std.ArrayList([]const u8) = .empty;
    try command.appendSlice(arena, &.{ "clang", clang_target, "-nostdinc" });
    for (system_includes) |dir| try command.append(arena, try std.fmt.allocPrint(arena, "-isystem{s}/{s}", .{ zig_dir, dir }));
    for (driver_macros) |m| try command.append(arena, try std.fmt.allocPrint(arena, "-D{s}", .{m}));
    for (compile_args) |a| try command.append(arena, try forward(arena, a));

    var json: std.ArrayList(u8) = .empty;
    try json.appendSlice(arena, "[\n");
    var seen: std.StringHashMapUnmanaged(void) = .empty;
    var first = true;
    for (groups.items) |group| for (group.sources) |src| {
        if ((try seen.getOrPut(arena, try forward(arena, src))).found_existing) continue;
        if (!first) try json.appendSlice(arena, ",\n");
        first = false;
        try json.appendSlice(arena, "  {\"directory\": ");
        try jsonString(arena, &json, project);
        try json.appendSlice(arena, ", \"file\": ");
        try jsonString(arena, &json, try std.fmt.allocPrint(arena, "{s}/{s}", .{ project, try forward(arena, src) }));
        try json.appendSlice(arena, ", \"arguments\": [");
        for (command.items) |a| {
            try jsonString(arena, &json, a);
            try json.appendSlice(arena, ", ");
        }
        for (group.args) |a| {
            try jsonString(arena, &json, try forward(arena, a));
            try json.appendSlice(arena, ", ");
        }
        try json.appendSlice(arena, "\"-c\", ");
        try jsonString(arena, &json, try forward(arena, src));
        try json.appendSlice(arena, "]}");
    };
    try json.appendSlice(arena, "\n]\n");
    try project_dir.writeFile(io, .{ .sub_path = "compile_commands.json", .data = json.items });

    // .zed/settings.json
    var zls_config: std.ArrayList(u8) = .empty;
    try zls_config.appendSlice(arena, "{ \"zig_exe_path\": ");
    try jsonString(arena, &zls_config, zig_exe);
    try zls_config.appendSlice(arena, " }");
    var zed: std.ArrayList(u8) = .empty;
    try zed.appendSlice(arena,
        \\// Generated by `zig build cdb` (tools/cdb.zig), overwritten by every run: change it there.
        \\{
        \\  // zig-out's run directories link into the game install, zig-pkg holds the fetched dependencies
        \\  "file_scan_exclusions": ["**/.git", "**/.svn", "**/.hg", "**/.jj", "**/CVS", "**/.DS_Store", "**/Thumbs.db", "**/.classpath", "**/.settings", "zig-out", "zig-pkg", ".zig-cache"],
        \\  "lsp": {
        \\    "zls": {
        \\
    );
    // build.zig.zon's ZLS, matching this zig (otherwise Zed's Zig extension downloads the latest ZLS)
    if (!std.mem.eql(u8, args[3], "-")) {
        const zls_exe = try forward(arena, try cwd.realPathFileAlloc(io, args[3], arena));
        try zed.appendSlice(arena, "      \"binary\": { \"path\": ");
        try jsonString(arena, &zed, zls_exe);
        try zed.appendSlice(arena, " },\n");
    }
    try zed.print(arena,
        \\      "initialization_options": {s},
        \\      "settings": {s}
        \\    }},
        \\    "clangd": {{
        \\      // include order is declaration order in this code (.clang-format): no automatic #include edits
        \\      "binary": {{ "arguments": ["--background-index", "--header-insertion=never"] }}
        \\    }}
        \\  }}
        \\}}
        \\
    , .{ zls_config.items, zls_config.items });
    try project_dir.createDirPath(io, ".zed");
    try project_dir.writeFile(io, .{ .sub_path = ".zed/settings.json", .data = zed.items });

    std.log.info("wrote compile_commands.json ({d} sources) and .zed/settings.json in {s}", .{ seen.count(), project });
}

/// forward slashes: one spelling, and no doubled backslashes in the JSON
fn forward(arena: Allocator, path: []const u8) ![]const u8 {
    return std.mem.replaceOwned(u8, arena, path, "\\", "/");
}

fn jsonString(arena: Allocator, out: *std.ArrayList(u8), s: []const u8) !void {
    try out.append(arena, '"');
    for (s) |c| switch (c) {
        '"' => try out.appendSlice(arena, "\\\""),
        '\\' => try out.appendSlice(arena, "\\\\"),
        else => try out.append(arena, c),
    };
    try out.append(arena, '"');
}

fn fatal(comptime fmt: []const u8, args: anytype) noreturn {
    std.log.err(fmt, args);
    std.process.exit(1);
}
