//! The Win32 functions the server's shell calls (shell.zig, dll.zig): Winsock as the C server used it (src/srv/udp.c,
//! server_main.c srv_Open), the clock, the waits, the thread and the trace file. Declared here as tools/netsim.zig
//! declares its kernel32 functions; the constants are the Windows SDK's of the same name.

const std = @import("std");

pub const BOOL = c_int;
pub const HANDLE = *anyopaque;
pub const HMODULE = *anyopaque;
pub const SOCKET = usize;

pub const INVALID_SOCKET: SOCKET = std.math.maxInt(SOCKET);
pub const SOCKET_ERROR = -1;
pub const INVALID_HANDLE_VALUE: HANDLE = @ptrFromInt(std.math.maxInt(usize));

pub const AF_INET = 2;
pub const SOCK_STREAM = 1;
pub const SOCK_DGRAM = 2;
pub const IPPROTO_TCP = 6;
pub const SOL_SOCKET = 0xffff;
pub const SO_REUSEADDR = 0x0004;
pub const SO_BROADCAST = 0x0020;
pub const SO_LINGER = 0x0080;
pub const SO_DONTLINGER = ~@as(c_int, SO_LINGER);
pub const SO_SNDBUF = 0x1001;
pub const SO_RCVBUF = 0x1002;
pub const FIONBIO: c_long = @bitCast(@as(c_ulong, 0x8004667e));
pub const SD_SEND = 1;
pub const SD_BOTH = 2;
pub const INADDR_ANY: u32 = 0;
pub const INADDR_BROADCAST: u32 = 0xffffffff;
pub const WSAEWOULDBLOCK = 10035;
/// MAKEWORD(1, 1): WinSock 1.1, as srv_Open asked for
pub const winsock_version: u16 = 0x0101;

/// WSADATA's size on x86 (wVersion, wHighVersion, the two strings, iMaxSockets, iMaxUdpDg, lpVendorInfo)
pub const wsadata_len = 2 + 2 + 257 + 129 + 2 + 2 + 4;
pub const WSADATA = [wsadata_len]u8;

pub const sockaddr_in = extern struct {
    family: u16 = AF_INET,
    /// network byte order
    port: u16,
    /// network byte order
    addr: u32,
    zero: [8]u8 = @splat(0),

    pub fn of(addr: u32, port: u16) sockaddr_in {
        return .{ .port = std.mem.nativeToBig(u16, port), .addr = std.mem.nativeToBig(u32, addr) };
    }
};

pub extern "ws2_32" fn WSAStartup(version: u16, data: *WSADATA) callconv(.winapi) c_int;
pub extern "ws2_32" fn WSACleanup() callconv(.winapi) c_int;
pub extern "ws2_32" fn WSAGetLastError() callconv(.winapi) c_int;
pub extern "ws2_32" fn socket(af: c_int, kind: c_int, protocol: c_int) callconv(.winapi) SOCKET;
pub extern "ws2_32" fn setsockopt(
    s: SOCKET,
    level: c_int,
    name: c_int,
    value: *const anyopaque,
    len: c_int,
) callconv(.winapi) c_int;
pub extern "ws2_32" fn ioctlsocket(s: SOCKET, cmd: c_long, arg: *c_ulong) callconv(.winapi) c_int;
pub extern "ws2_32" fn bind(s: SOCKET, addr: *const sockaddr_in, len: c_int) callconv(.winapi) c_int;
pub extern "ws2_32" fn listen(s: SOCKET, backlog: c_int) callconv(.winapi) c_int;
pub extern "ws2_32" fn accept(s: SOCKET, addr: ?*sockaddr_in, len: ?*c_int) callconv(.winapi) SOCKET;
pub extern "ws2_32" fn recv(s: SOCKET, buf: [*]u8, len: c_int, flags: c_int) callconv(.winapi) c_int;
pub extern "ws2_32" fn send(s: SOCKET, buf: [*]const u8, len: c_int, flags: c_int) callconv(.winapi) c_int;
pub extern "ws2_32" fn sendto(
    s: SOCKET,
    buf: [*]const u8,
    len: c_int,
    flags: c_int,
    to: *const sockaddr_in,
    to_len: c_int,
) callconv(.winapi) c_int;
pub extern "ws2_32" fn shutdown(s: SOCKET, how: c_int) callconv(.winapi) c_int;
pub extern "ws2_32" fn closesocket(s: SOCKET) callconv(.winapi) c_int;

pub const GENERIC_WRITE = 0x40000000;
pub const FILE_SHARE_READ = 0x00000001;
pub const CREATE_ALWAYS = 2;
pub const FILE_ATTRIBUTE_NORMAL = 0x80;
pub const INFINITE: u32 = 0xffffffff;
pub const WAIT_OBJECT_0 = 0;
pub const CREATE_WAITABLE_TIMER_HIGH_RESOLUTION = 0x00000002;
pub const TIMER_ALL_ACCESS = 0x001f0003;
pub const THREAD_PRIORITY_HIGHEST = 2;
pub const GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS = 0x00000004;

pub const ThreadProc = *const fn (param: ?*anyopaque) callconv(.winapi) u32;

pub extern "kernel32" fn GetCommandLineA() callconv(.winapi) [*:0]const u8;
pub extern "kernel32" fn GetCurrentProcessId() callconv(.winapi) u32;
pub extern "kernel32" fn QueryPerformanceCounter(count: *i64) callconv(.winapi) BOOL;
pub extern "kernel32" fn QueryPerformanceFrequency(freq: *i64) callconv(.winapi) BOOL;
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
pub extern "kernel32" fn CreateEventW(
    security: ?*anyopaque,
    manual_reset: BOOL,
    initial: BOOL,
    name: ?[*:0]const u16,
) callconv(.winapi) ?HANDLE;
pub extern "kernel32" fn SetEvent(h: HANDLE) callconv(.winapi) BOOL;
pub extern "kernel32" fn CreateWaitableTimerExW(
    security: ?*anyopaque,
    name: ?[*:0]const u16,
    flags: u32,
    access: u32,
) callconv(.winapi) ?HANDLE;
pub extern "kernel32" fn SetWaitableTimer(
    h: HANDLE,
    due: *const i64,
    period: c_long,
    routine: ?*anyopaque,
    arg: ?*anyopaque,
    resume_system: BOOL,
) callconv(.winapi) BOOL;
pub extern "kernel32" fn WaitForSingleObject(h: HANDLE, ms: u32) callconv(.winapi) u32;
pub extern "kernel32" fn WaitForMultipleObjects(
    n: u32,
    handles: [*]const HANDLE,
    all: BOOL,
    ms: u32,
) callconv(.winapi) u32;
pub extern "kernel32" fn Sleep(ms: u32) callconv(.winapi) void;
pub extern "kernel32" fn CreateThread(
    security: ?*anyopaque,
    stack: usize,
    start: ThreadProc,
    param: ?*anyopaque,
    flags: u32,
    id: ?*u32,
) callconv(.winapi) ?HANDLE;
pub extern "kernel32" fn GetCurrentThread() callconv(.winapi) HANDLE;
pub extern "kernel32" fn SetThreadPriority(h: HANDLE, priority: c_int) callconv(.winapi) BOOL;
pub extern "kernel32" fn GetModuleHandleExW(
    flags: u32,
    name: ?*const anyopaque,
    module: *?HMODULE,
) callconv(.winapi) BOOL;
pub extern "kernel32" fn FreeLibrary(module: HMODULE) callconv(.winapi) BOOL;
pub extern "kernel32" fn FreeLibraryAndExitThread(module: HMODULE, code: u32) callconv(.winapi) noreturn;
