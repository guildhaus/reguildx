//! Writes a full minidump of a running process, the "dump" step: `zig build dump -- <pid> [file]` (default
//! reguildx-<pid>.dmp in the current directory). `zig build stacks -- <file>` reads it (tools/stacks.zig).
//!
//! Built for 32-bit like the game: a 64-bit writer would dump a WoW64 process as a 64-bit one, whose threads show
//! the WoW64 layer instead of the game's frames. It runs as the current user, so the file needs no elevation to
//! read (the process must be the user's own).

const std = @import("std");
const Io = std.Io;
const windows = std.os.windows;
const HANDLE = windows.HANDLE;
const BOOL = windows.BOOL;

extern "kernel32" fn OpenProcess(access: u32, inherit: BOOL, pid: u32) callconv(.winapi) ?HANDLE;
extern "kernel32" fn CloseHandle(h: HANDLE) callconv(.winapi) BOOL;
extern "kernel32" fn GetLastError() callconv(.winapi) u32;
extern "dbghelp" fn MiniDumpWriteDump(
    process: HANDLE,
    pid: u32,
    file: HANDLE,
    dump_type: u32,
    exception: ?*anyopaque,
    user_stream: ?*anyopaque,
    callback: ?*anyopaque,
) callconv(.winapi) BOOL;

const PROCESS_VM_READ = 0x0010;
const PROCESS_DUP_HANDLE = 0x0040;
const PROCESS_QUERY_INFORMATION = 0x0400;

// MINIDUMP_TYPE: the memory for the locals and globals, the handles, the threads' times and states, the memory map
const MiniDumpWithFullMemory = 0x2;
const MiniDumpWithHandleData = 0x4;
const MiniDumpWithUnloadedModules = 0x20;
const MiniDumpWithFullMemoryInfo = 0x800;
const MiniDumpWithThreadInfo = 0x1000;
const dump_type = MiniDumpWithFullMemory | MiniDumpWithHandleData | MiniDumpWithUnloadedModules |
    MiniDumpWithFullMemoryInfo | MiniDumpWithThreadInfo;

pub fn main(init: std.process.Init) !void {
    const io = init.io;
    const arena = init.arena.allocator();
    const args = try init.minimal.args.toSlice(arena);
    if (args.len < 2 or args.len > 3) {
        std.debug.print("usage: dump <pid> [file]\n", .{});
        std.process.exit(2);
    }
    const pid = std.fmt.parseInt(u32, args[1], 10) catch {
        std.debug.print("dump: not a process id: {s}\n", .{args[1]});
        std.process.exit(2);
    };
    const path = if (args.len == 3) args[2] else try std.fmt.allocPrint(arena, "reguildx-{d}.dmp", .{pid});
    write(io, pid, path) catch |err| {
        std.debug.print("dump: {t}\n", .{err});
        std.process.exit(1);
    };
    std.debug.print("dump: process {d} written to {s}\n", .{ pid, path });
}

fn write(io: Io, pid: u32, path: []const u8) !void {
    const process = OpenProcess(PROCESS_QUERY_INFORMATION | PROCESS_VM_READ | PROCESS_DUP_HANDLE, .FALSE, pid) orelse {
        std.debug.print("dump: cannot open process {d} (error {d})\n", .{ pid, GetLastError() });
        return error.OpenProcess;
    };
    defer _ = CloseHandle(process);
    const file = try Io.Dir.cwd().createFile(io, path, .{});
    errdefer Io.Dir.cwd().deleteFile(io, path) catch {};
    defer file.close(io);
    if (MiniDumpWriteDump(process, pid, file.handle, dump_type, null, null, null) == .FALSE) {
        // an HRESULT: 0x8007012b a partial copy, the process ended or is 64-bit
        std.debug.print("dump: MiniDumpWriteDump failed (0x{x})\n", .{GetLastError()});
        return error.MiniDumpWriteDump;
    }
}
