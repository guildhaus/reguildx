//! The SDL3 and SDL3_net functions the server's shell calls (shell.zig, srv_c.zig, solo.zig): the clock, the sleeps,
//! the thread, the sockets. Declared by hand as win.zig declares its kernel32 functions; the link takes them from
//! SDL3.dll and SDL3_net.dll (build.zig). The constants are the headers' of the same name.

pub const SDL_Thread = opaque {};
pub const SDL_ThreadFunction = *const fn (data: ?*anyopaque) callconv(.c) c_int;
pub const SDL_PropertiesID = u32;
pub const no_properties: SDL_PropertiesID = 0;
pub const SDL_ThreadPriority = enum(c_int) { low, normal, high, time_critical };

pub const SDL_NS_PER_MS: u64 = 1_000_000;

pub extern fn SDL_GetTicks() u64;
pub extern fn SDL_GetTicksNS() u64;
pub extern fn SDL_DelayNS(ns: u64) void;
pub extern fn SDL_CreateThreadRuntime(
    func: SDL_ThreadFunction,
    name: [*:0]const u8,
    data: ?*anyopaque,
    begin_thread: ?*const anyopaque,
    end_thread: ?*const anyopaque,
) ?*SDL_Thread;
pub extern fn SDL_WaitThread(thread: *SDL_Thread, status: ?*c_int) void;
pub extern fn SDL_SetCurrentThreadPriority(priority: SDL_ThreadPriority) bool;
pub extern fn SDL_CreateProperties() SDL_PropertiesID;
pub extern fn SDL_SetBooleanProperty(props: SDL_PropertiesID, name: [*:0]const u8, value: bool) bool;
pub extern fn SDL_DestroyProperties(props: SDL_PropertiesID) void;

pub const NET_Address = opaque {};
pub const NET_StreamSocket = opaque {};
pub const NET_Server = opaque {};
pub const NET_DatagramSocket = opaque {};
pub const NET_Status = enum(c_int) { failure = -1, waiting = 0, success = 1, _ };

pub const NET_PROP_DATAGRAM_SOCKET_ALLOW_BROADCAST_BOOLEAN = "NET.datagram_socket.allow_broadcast";

pub extern fn NET_Init() bool;
pub extern fn NET_Quit() void;
pub extern fn NET_ResolveHostname(host: [*:0]const u8) ?*NET_Address;
pub extern fn NET_WaitUntilResolved(address: *NET_Address, timeout: i32) NET_Status;
pub extern fn NET_UnrefAddress(address: ?*NET_Address) void;
pub extern fn NET_CreateServer(address: ?*NET_Address, port: u16, props: SDL_PropertiesID) ?*NET_Server;
pub extern fn NET_AcceptClient(server: *NET_Server, client: *?*NET_StreamSocket) bool;
pub extern fn NET_DestroyServer(server: ?*NET_Server) void;
pub extern fn NET_WriteToStreamSocket(sock: *NET_StreamSocket, buf: [*]const u8, len: c_int) bool;
pub extern fn NET_GetStreamSocketPendingWrites(sock: *NET_StreamSocket) c_int;
pub extern fn NET_WaitUntilStreamSocketDrained(sock: *NET_StreamSocket, timeout: i32) c_int;
pub extern fn NET_ReadFromStreamSocket(sock: *NET_StreamSocket, buf: [*]u8, len: c_int) c_int;
pub extern fn NET_DestroyStreamSocket(sock: ?*NET_StreamSocket) void;
pub extern fn NET_CreateDatagramSocket(
    address: ?*NET_Address,
    port: u16,
    props: SDL_PropertiesID,
) ?*NET_DatagramSocket;
pub extern fn NET_SendDatagram(
    sock: *NET_DatagramSocket,
    address: *NET_Address,
    port: u16,
    buf: [*]const u8,
    len: c_int,
) bool;
pub extern fn NET_DestroyDatagramSocket(sock: ?*NET_DatagramSocket) void;

/// The address of the IP literal ip, resolved (SDL3_net resolves on a thread of its own); null when it is none.
pub fn resolve(ip: [*:0]const u8) ?*NET_Address {
    const a = NET_ResolveHostname(ip) orelse return null;
    if (NET_WaitUntilResolved(a, wait_forever) == .success) return a;
    NET_UnrefAddress(a);
    return null;
}

/// SDL3_net's timeout without an end
const wait_forever: i32 = -1;
