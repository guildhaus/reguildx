//! The frame against the C: the records' layouts and the defines as the C compiler sees them (layout_test.c), and
//! the size table against the server's cm_MessageSize (src/srv/cm.c), both compiled into the test.

const std = @import("std");
const frame = @import("frame.zig");
const session = @import("session.zig");

const Msg = frame.Msg;

const LayoutEntry = extern struct { name: [*:0]const u8, value: c_uint };
extern const srv_layout: LayoutEntry;
extern const srv_layout_count: c_uint;
extern fn cm_MessageSize(m: *anyopaque) c_int;
extern const cm_SpeedTicks: [frame.speed_ticks.len]c_int;
extern const cm_SpeedTick: c_int;

/// The Zig value of each C name of layout_test.c besides the CMMSG_* (which are `frame.Type`'s fields).
const zig_values = .{
    .{ "G17MSG", @sizeOf(Msg) + 2 * @sizeOf(u32) }, // the C record has the queue links after the wire bytes
    .{ "G17MSG.type", @offsetOf(Msg, "type") },
    .{ "G17MSG.size", @offsetOf(Msg, "size") },
    .{ "G17MSG.sender", @offsetOf(Msg, "sender") },
    .{ "G17MSG.idx", @offsetOf(Msg, "idx") },
    .{ "G17MSG.seq", @offsetOf(Msg, "seq") },
    .{ "G17MSG.next7", @offsetOf(Msg, "next7") },
    .{ "G17MSG.data", @offsetOf(Msg, "data") },
    .{ "G17MSG.prev", Msg.max_len },
    .{ "G17HELLOMSG", @sizeOf(frame.HelloMsg) },
    .{ "G17HELLOMSG.magic", @offsetOf(frame.HelloMsg, "magic") },
    .{ "G17HELLOMSG.lobbyId", @offsetOf(frame.HelloMsg, "lobby_id") },
    .{ "G17HELLOMSG.value", @offsetOf(frame.HelloMsg, "value") },
    .{ "G17LOADSIZEMSG", @sizeOf(frame.LoadSizeMsg) },
    .{ "G17LOADSIZEMSG.size", @offsetOf(frame.LoadSizeMsg, "size") },
    .{ "G17SYSMSG", @sizeOf(frame.SysMsg) },
    .{ "G17SYSMSG.kind", @offsetOf(frame.SysMsg, "kind") },
    .{ "G17SYSMSG.arg", @offsetOf(frame.SysMsg, "arg") },
    .{ "G17FIELDS", @sizeOf(frame.Fields) },
    .{ "G17FIELDS.id", @offsetOf(frame.Fields, "id") },
    .{ "G17FIELDS.n", @offsetOf(frame.Fields, "n") },
    .{ "G17FIELDS.buf", @offsetOf(frame.Fields, "buf") },
    .{ "CMLOBBYPLAYER", @sizeOf(frame.LobbyPlayer) },
    .{ "CMLOBBYPLAYER.id", @offsetOf(frame.LobbyPlayer, "id") },
    .{ "CMLOBBYPLAYER.ready", @offsetOf(frame.LobbyPlayer, "ready") },
    .{ "CMLOBBYPLAYER.status", @offsetOf(frame.LobbyPlayer, "status") },
    .{ "CMLOBBYPLAYER.job", @offsetOf(frame.LobbyPlayer, "job") },
    .{ "CMLOBBYPLAYER.coat", @offsetOf(frame.LobbyPlayer, "coat") },
    .{ "CMLOBBYPLAYER.sex", @offsetOf(frame.LobbyPlayer, "sex") },
    .{ "CMLOBBYPLAYER.faith", @offsetOf(frame.LobbyPlayer, "faith") },
    .{ "CMLOBBYPLAYER.firstName", @offsetOf(frame.LobbyPlayer, "first_name") },
    .{ "CMLOBBYPLAYER.familyName", @offsetOf(frame.LobbyPlayer, "family_name") },
    .{ "CMLOBBYPLAYER.reserved", @offsetOf(frame.LobbyPlayer, "reserved") },
    .{ "CMLOBBYPLAYER.talents", @offsetOf(frame.LobbyPlayer, "talents") },
    .{ "CMLOBBYPLAYER.pad3b", @offsetOf(frame.LobbyPlayer, "pad3b") },
    .{ "G17LOBBYCHAT", @sizeOf(frame.LobbyChat) },
    .{ "G17LOBBYCHAT.from", @offsetOf(frame.LobbyChat, "from") },
    .{ "G17LOBBYCHAT.to", @offsetOf(frame.LobbyChat, "to") },
    .{ "G17LOBBYCHAT.text", @offsetOf(frame.LobbyChat, "text") },
    .{ "G17LOBBYMSG", @sizeOf(frame.LobbyMsg) },
    .{ "G17LOBBYMSG.kind", @offsetOf(frame.LobbyMsg, "kind") },
    .{ "G17LOBBYMSG.list", @offsetOf(frame.LobbyMsg, "u") },
    .{ "G17LOBBYMSG.state.id", @offsetOf(frame.LobbyMsg, "u") + @offsetOf(frame.LobbyState, "id") },
    .{ "G17LOBBYMSG.state.value", @offsetOf(frame.LobbyMsg, "u") + @offsetOf(frame.LobbyState, "value") },
    .{ "G17LOBBYMSG.player", @offsetOf(frame.LobbyMsg, "u") },
    .{ "G17LOBBYMSG.chat", @offsetOf(frame.LobbyMsg, "u") },
    .{ "AITIME", @sizeOf(frame.Time) },
    .{ "AITIME.year", @offsetOf(frame.Time, "year") },
    .{ "AITIME.hour", @offsetOf(frame.Time, "hour") },
    .{ "AITIME.min", @offsetOf(frame.Time, "min") },
    .{ "AITIME.sec", @offsetOf(frame.Time, "sec") },
    .{ "AITIME.align", @alignOf(frame.Time) },
    .{ "NETHDR", @sizeOf(frame.NetHdr) },
    .{ "NETHDR.type", @offsetOf(frame.NetHdr, "type") },
    .{ "NETHDR.version", @offsetOf(frame.NetHdr, "version") },
    .{ "NETHDR.size", @offsetOf(frame.NetHdr, "size") },
    .{ "NETHDR.name", @offsetOf(frame.NetHdr, "name") },
    .{ "NETHDR.players", @offsetOf(frame.NetHdr, "players") },
    .{ "NETHDR.joined", @offsetOf(frame.NetHdr, "joined") },
    .{ "NETHDR.port", @offsetOf(frame.NetHdr, "port") },
    .{ "NETHDR.save", @offsetOf(frame.NetHdr, "save") },
    .{ "NETHDR.party", @offsetOf(frame.NetHdr, "party") },
    .{ "LSHDR.version", @offsetOf(frame.SaveHead, "version") },
    .{ "LSHDR.flags", @offsetOf(frame.SaveHead, "flags") },
    .{ "LSHDR.player", @offsetOf(frame.SaveHead, "player") },
    .{ "LSHDR.playerWords", @offsetOf(frame.SaveHead, "player_words") },
    .{ "LSHDR.playerByte", @offsetOf(frame.SaveHead, "player_byte") },
    .{ "LSHDR.players", @offsetOf(frame.SaveHead, "players") },
    .{ "LSHDR.time", @offsetOf(frame.SaveHead, "time") },
    .{ "CMMSG_COUNT", frame.type_count },
    .{ "CMSYS_ARGS", frame.sys_args },
    .{ "CMSYS_END_ROUND", @backingInt(frame.Sys.end_round) },
    .{ "CMSYS_DAY_END", @backingInt(frame.Sys.day_end) },
    .{ "CMSYS_NET_PLAYER", @backingInt(frame.Sys.net_player) },
    .{ "CMSYS_SYNC", @backingInt(frame.Sys.sync) },
    .{ "CMSYS_SPEED", @backingInt(frame.Sys.speed) },
    .{ "CMLOBBY_LIST", @backingInt(frame.Lobby.list) },
    .{ "CMLOBBY_READY", @backingInt(frame.Lobby.ready) },
    .{ "CMLOBBY_JOIN", @backingInt(frame.Lobby.join) },
    .{ "CMLOBBY_LEAVE", @backingInt(frame.Lobby.leave) },
    .{ "CMLOBBY_CHANGED", @backingInt(frame.Lobby.changed) },
    .{ "CMLOBBY_REQUEST", @backingInt(frame.Lobby.request) },
    .{ "CMLOBBY_CHAT", @backingInt(frame.Lobby.chat) },
    .{ "CM_NET_HOST", frame.net.host },
    .{ "CM_NET_JOINED", frame.net.joined },
    .{ "CM_NET_STARTED", frame.net.started },
    .{ "CM_NET_MASTER", frame.net.master },
    .{ "CM_NET_NOT_MASTER", frame.net.not_master },
    .{ "CM_SENDER_SERVER", frame.sender_server },
    .{ "CM_UNSEQUENCED", @as(u32, @bitCast(frame.unsequenced)) },
    .{ "CM_BLOCK", frame.block_len },
    .{ "CM_RX_RECORDS", frame.rx_records },
    .{ "CM_HELLO_MAGIC", frame.hello_magic },
    .{ "CM_HELLO_HOST", frame.hello_host },
    .{ "CM_HELLO_JOINED", frame.hello_joined },
    .{ "NETHDR_TYPE", frame.NetHdr.type_game },
    .{ "NETHDR_NEW", frame.NetHdr.version_new },
    .{ "NETHDR_SAVED", frame.NetHdr.version_saved },
    .{ "NETHDR_SIZE", @sizeOf(frame.NetHdr) },
    .{ "SRV_USED", flagBit("used") },
    .{ "SRV_HELLO", flagBit("hello") },
    .{ "SRV_SENDGAME", flagBit("send_game") },
    .{ "SRV_LOADER", flagBit("loader") },
    .{ "SRV_LOADING", flagBit("loading") },
    .{ "SRV_LOBBY_READY", flagBit("lobby_ready") },
    .{ "SRV_SYNC", flagBit("sync") },
    .{ "SRV_LOBBY", flagBit("lobby") },
    .{ "SRV_HOST", flagBit("host") },
    .{ "SRV_JOINED", flagBit("joined") },
    .{ "SRV_CLOSING", flagBit("closing") },
    .{ "SRV_NEW", flagBit("new") },
    .{ "SRV_GAME", flagBit("game") },
    .{ "SRV_CONNS", session.conn_count },
    .{ "SRV_ANNOUNCE_MS", session.announce_ms },
};

fn flagBit(comptime name: []const u8) u32 {
    var f: session.Flags = .{};
    @field(f, name) = true;
    return @bitCast(f);
}

/// "CMMSG_" and the upper-case field name of a `frame.Type`
fn typeOfName(name: []const u8) ?u8 {
    const prefix = "CMMSG_";
    if (!std.mem.startsWith(u8, name, prefix)) return null;
    inline for (@typeInfo(frame.Type).@"enum".field_names) |f| {
        var upper: [f.len]u8 = undefined;
        _ = std.ascii.upperString(&upper, f);
        if (std.mem.eql(u8, name[prefix.len..], &upper)) return @backingInt(@field(frame.Type, f));
    }
    return null;
}

test "the records, the defines and the message types are the C's" {
    const entries = @as([*]const LayoutEntry, @ptrCast(&srv_layout))[0..srv_layout_count];
    var checked: usize = 0;
    var types: usize = 0;
    for (entries) |e| {
        const name = std.mem.span(e.name);
        const zig_value: ?u32 = inline for (zig_values) |z| {
            if (std.mem.eql(u8, name, z[0])) break z[1];
        } else if (typeOfName(name)) |t| blk: {
            types += 1;
            break :blk t;
        } else null;
        if (zig_value != e.value) {
            std.debug.print("{s}: C {d}, Zig {?d}\n", .{ name, e.value, zig_value });
            return error.LayoutMismatch;
        }
        checked += 1;
    }
    try std.testing.expectEqual(zig_values.len + @typeInfo(frame.Type).@"enum".field_names.len, checked);
    try std.testing.expectEqual(@typeInfo(frame.Type).@"enum".field_names.len, types);
}

test "the game speeds are the C's" {
    for (frame.speed_ticks, cm_SpeedTicks) |z, c| try std.testing.expectEqual(c, @as(c_int, @intCast(z)));
    try std.testing.expectEqual(cm_SpeedTick, @as(c_int, @intCast(frame.speed_ticks[frame.speed_default])));
}

/// cm_MessageSize of m in a record with room behind it, as the C reads a field list's records past its end
fn cSize(m: *const Msg) u32 {
    var buf: [0x400]u8 align(4) = @splat(0);
    @memcpy(buf[0..Msg.max_len], m.bytes());
    return @intCast(cm_MessageSize(&buf));
}

test "the size table is the server's cm_MessageSize for every type" {
    var prng: std.Random.DefaultPrng = .init(0x5eed);
    const random = prng.random();
    for (0..256) |t| {
        // the fixed sizes, the system message by its kind byte, the mood list by its count
        for (0..256) |b| {
            var m: Msg = .zero;
            m.type = @intCast(t);
            m.data[0] = @intCast(b);
            m.data[@offsetOf(frame.Fields, "n")] = @intCast(b);
            const z = frame.messageSize(&m, Msg.max_len) orelse continue;
            try std.testing.expectEqual(cSize(&m), z);
        }
    }
    // the field lists: random records, compared where their heads lie within the record
    var compared: usize = 0;
    for (0..20000) |_| {
        var m: Msg = .zero;
        random.bytes(std.mem.asBytes(&m));
        m.type = @backingInt(if (random.boolean()) frame.Type.field_deltas else frame.Type.field_values);
        m.data[@offsetOf(frame.Fields, "n")] = random.uintAtMost(u8, 4);
        // small records, so that several fit
        for (m.data[@offsetOf(frame.Fields, "buf")..]) |*byte| byte.* &= 0x7;
        const z = frame.messageSize(&m, Msg.max_len) orelse continue;
        try std.testing.expectEqual(cSize(&m), z);
        compared += 1;
    }
    try std.testing.expect(compared > 1000);
}
