//! The SDL3 and SDL3_net functions the server's shell and the game's link call (shell.zig, client.zig, srv_c.zig,
//! solo.zig): the clock, the sleeps, the threads and their locks, the sockets. Declared by hand as win.zig declares
//! its kernel32 functions; the link takes them from SDL3.dll and SDL3_net.dll (build.zig). The constants are the
//! headers' of the same name.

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
pub extern fn SDL_GetPerformanceCounter() u64;
pub extern fn SDL_SetError(fmt: [*:0]const u8, ...) bool;

pub const SDL_Mutex = opaque {};
pub const SDL_Condition = opaque {};
pub extern fn SDL_CreateMutex() ?*SDL_Mutex;
pub extern fn SDL_LockMutex(mutex: *SDL_Mutex) void;
pub extern fn SDL_UnlockMutex(mutex: *SDL_Mutex) void;
pub extern fn SDL_DestroyMutex(mutex: ?*SDL_Mutex) void;
pub extern fn SDL_CreateCondition() ?*SDL_Condition;
pub extern fn SDL_BroadcastCondition(cond: *SDL_Condition) void;
pub extern fn SDL_WaitConditionTimeout(cond: *SDL_Condition, mutex: *SDL_Mutex, timeout_ms: i32) bool;
pub extern fn SDL_DestroyCondition(cond: ?*SDL_Condition) void;

pub const NET_Address = opaque {};
pub const NET_DatagramSocket = opaque {};
pub const NET_Status = enum(c_int) { failure = -1, waiting = 0, success = 1, _ };
pub const NET_Datagram = extern struct {
    addr: *NET_Address,
    port: u16,
    buf: [*]u8,
    buflen: c_int,
};

pub const NET_PROP_DATAGRAM_SOCKET_ALLOW_BROADCAST_BOOLEAN = "NET.datagram_socket.allow_broadcast";
pub const NET_PROP_DATAGRAM_SOCKET_REUSEADDR_BOOLEAN = "NET.datagram_socket.reuseaddr";

pub extern fn NET_Init() bool;
pub extern fn NET_Quit() void;
pub extern fn NET_ResolveHostname(host: [*:0]const u8) ?*NET_Address;
pub extern fn NET_WaitUntilResolved(address: *NET_Address, timeout: i32) NET_Status;
pub extern fn NET_UnrefAddress(address: ?*NET_Address) void;
pub extern fn NET_RefAddress(address: *NET_Address) *NET_Address;
pub extern fn NET_CompareAddresses(a: *const NET_Address, b: *const NET_Address) c_int;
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
pub extern fn NET_ReceiveDatagram(sock: *NET_DatagramSocket, dgram: *?*NET_Datagram) bool;
pub extern fn NET_DestroyDatagram(dgram: *NET_Datagram) void;
pub extern fn NET_DestroyDatagramSocket(sock: ?*NET_DatagramSocket) void;
pub extern fn NET_WaitUntilInputAvailable(socks: [*]const *anyopaque, count: c_int, timeout: i32) c_int;

/// The address of the IP literal ip, resolved (SDL3_net resolves on a thread of its own); null when it is none.
pub fn resolve(ip: [*:0]const u8) ?*NET_Address {
    const a = NET_ResolveHostname(ip) orelse return null;
    if (NET_WaitUntilResolved(a, wait_forever) == .success) return a;
    NET_UnrefAddress(a);
    return null;
}

/// LOOPBACK's address (shell.Options.loopback): the sockets bind it, and the announcements go to it
pub const loopback_ip = "127.0.0.1";

/// A datagram socket on port (0: any) of every interface, or with loopback of 127.0.0.1 alone, for which Windows'
/// firewall asks nothing; null when it cannot be opened.
pub fn openDatagram(loopback: bool, port: u16, props: SDL_PropertiesID) ?*NET_DatagramSocket {
    if (!loopback) return NET_CreateDatagramSocket(null, port, props);
    const a = resolve(loopback_ip) orelse return null;
    defer NET_UnrefAddress(a);
    return NET_CreateDatagramSocket(a, port, props);
}

/// SDL3_net's timeout without an end
const wait_forever: i32 = -1;
