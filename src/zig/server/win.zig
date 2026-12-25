//! The Win32 functions the server's shell calls (shell.zig, srv_c.zig, solo.zig) where SDL3 has none: the command line,
//! the process id and the trace file. Declared here as tools/netsim.zig declares its kernel32 functions; the
//! constants are the Windows SDK's of the same name.

const std = @import("std");

pub const BOOL = c_int;
pub const HANDLE = *anyopaque;

pub const INVALID_HANDLE_VALUE: HANDLE = @ptrFromInt(std.math.maxInt(usize));

pub const GENERIC_WRITE = 0x40000000;
pub const FILE_SHARE_READ = 0x00000001;
pub const CREATE_ALWAYS = 2;
pub const FILE_ATTRIBUTE_NORMAL = 0x80;

pub extern "kernel32" fn GetCommandLineA() callconv(.winapi) [*:0]const u8;
pub extern "kernel32" fn GetCurrentProcessId() callconv(.winapi) u32;
pub extern "kernel32" fn CreateFileA(
    name: [*:0]const u8,
    access: u32,
    share: u32,
    security: ?*anyopaque,
    disposition: u32,
    flags: u32,
    template: ?HANDLE,
) callconv(.winapi) HANDLE;
pub extern "kernel32" fn WriteFile(
    h: HANDLE,
    buf: [*]const u8,
    len: u32,
    written: ?*u32,
    overlapped: ?*anyopaque,
) callconv(.winapi) BOOL;
pub extern "kernel32" fn CloseHandle(h: HANDLE) callconv(.winapi) BOOL;
