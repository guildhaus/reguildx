//! The frame against the C: the records' layouts and the defines as the C compiler sees them (layout_test.c),
//! compiled into the test.

const std = @import("std");
const frame = @import("frame.zig");
const link = @import("link.zig");
const shell = @import("shell.zig");

const Msg = frame.Msg;

const LayoutEntry = extern struct { name: [*:0]const u8, value: c_uint };
extern const srv_layout: LayoutEntry;
extern const srv_layout_count: c_uint;

/// The Zig value of each C name of layout_test.c besides the CMMSG_* (which are `frame.Type`'s fields).
const zig_values = .{
    .{ "LNKSTATS", @sizeOf(link.Stats) },
    .{ "LNKSTATS.rttMs", @offsetOf(link.Stats, "rtt_ms") },
    .{ "LNKSTATS.resent", @offsetOf(link.Stats, "resent") },
    .{ "LNKSTATS.sentBytes", @offsetOf(link.Stats, "sent_bytes") },
    .{ "LNKSTATS.receivedBytes", @offsetOf(link.Stats, "received_bytes") },
    .{ "LNKSTATS.silentMs", @offsetOf(link.Stats, "silent_ms") },
    .{ "LNKSTATS.window", @offsetOf(link.Stats, "window") },
    .{ "SRVOVERVIEW", @sizeOf(shell.Overview) },
    .{ "SRVOVERVIEW.players[1].index", @sizeOf(shell.Overview.Player) },
    .{ "SRVOVERVIEW.players[0].host", @offsetOf(shell.Overview.Player, "host") },
    .{ "SRVOVERVIEW.players[0].lost", @offsetOf(shell.Overview.Player, "lost") },
    .{ "SRVOVERVIEW.players[0].name", @offsetOf(shell.Overview.Player, "name") },
    .{ "SRVOVERVIEW.players[0].link", @offsetOf(shell.Overview.Player, "link") },
    .{ "SRVOVERVIEW.judged", @offsetOf(shell.Overview, "judged") },
    .{ "SRVOVERVIEW.year", @offsetOf(shell.Overview, "year") },
    .{ "SRVOVERVIEW.hour", @offsetOf(shell.Overview, "hour") },
    .{ "SRVOVERVIEW.min", @offsetOf(shell.Overview, "min") },
    .{ "SRVOVERVIEW.apart", @offsetOf(shell.Overview, "apart") },
    .{ "SRV_PLAYERS", @import("session.zig").conn_count },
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
    .{ "G17HELLOMSG.build", @offsetOf(frame.HelloMsg, "version") + @offsetOf(frame.Version, "build") },
    .{ "G17HELLOMSG.data", @offsetOf(frame.HelloMsg, "version") + @offsetOf(frame.Version, "data") },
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
    .{ "LS_SAVE_START", @sizeOf(frame.SaveHead) - @sizeOf(@FieldType(frame.SaveHead, "pad25")) },
    .{ "CMMSG_COUNT", frame.type_count },
    .{ "CMSYS_ARGS", frame.sys_args },
    .{ "CMSYS_END_ROUND", @backingInt(frame.Sys.end_round) },
    .{ "CMSYS_DAY_END", @backingInt(frame.Sys.day_end) },
    .{ "CMSYS_CLOCK", @backingInt(frame.Sys.clock) },
    .{ "CMSYS_NET_PLAYER", @backingInt(frame.Sys.net_player) },
    .{ "CMSYS_NET_PLAYER_INDEX", frame.net_player_arg.index },
    .{ "CMSYS_NET_PLAYER_FLAGS", frame.net_player_arg.flags },
    .{ "CM_GAME_TEST_SETUPS", frame.game_flag.test_setups },
    .{ "CM_GAME_EXACT_POSITIONS", frame.game_flag.exact_positions },
    .{ "CMSYS_SYNC", @backingInt(frame.Sys.sync) },
    .{ "CMSYS_SPEED", @backingInt(frame.Sys.speed) },
    .{ "CMSYS_PLAYER_LEFT", @backingInt(frame.Sys.player_left) },
    .{ "CMSYS_PLAYER_LEFT_CHAR", frame.player_left_arg.char },
    .{ "CMSYS_PLAYER_LEFT_LOST", @as(u32, @bitCast(@as(i32, frame.player_left_arg.char_lost))) },
    .{ "CMSYS_TURN_DONE", @backingInt(frame.Sys.turn_done) },
    .{ "CMSYS_TURN", @backingInt(frame.Sys.turn) },
    .{ "CMSYS_TURN_TICKS", frame.turn_arg.ticks },
    .{ "CMSYS_TURN_INDEX", frame.turn_arg.index },
    .{ "CMSYS_TURN_COUNT", frame.turn_arg.count },
    .{ "CMSYS_TURN_UNITS", frame.turn_arg.units },
    .{ "CMSYS_TURN_SECONDS", frame.turn_arg.seconds },
    .{ "CMSYS_TURN_LOOKAHEAD", frame.turn_arg.lookahead },
    .{ "CMSYS_CLOCK_UNITS", frame.clock_arg.units },
    .{ "CMSYS_TURN_IDLE", frame.turn_count_idle },
    .{ "CMSYS_SOLO_CLOCK", @backingInt(frame.Sys.solo_clock) },
    .{ "CMSYS_SOLO_CLOCK_SECONDS", frame.solo_clock_arg.seconds },
    .{ "CMSYS_SOLO_CLOCK_UPDATE_TICKS", frame.solo_clock_arg.update_ticks },
    .{ "CMSYS_SOLO_CLOCK_DAY_END", frame.solo_clock_arg.day_end },
    .{ "TB_FRAME_TICKS", frame.frame_ticks },
    .{ "CMSYS_STATE_HASH", @backingInt(frame.Sys.state_hash) },
    .{ "CMSYS_HASH_YEAR", frame.hash_arg.year },
    .{ "CMSYS_HASH_HOUR", frame.hash_arg.hour },
    .{ "CMSYS_HASH_MIN", frame.hash_arg.min },
    .{ "CMSYS_HASH_LOW", frame.hash_arg.low },
    .{ "CMSYS_HASH_HIGH", frame.hash_arg.high },
    .{ "CMSYS_DESYNC", @backingInt(frame.Sys.desync) },
    .{ "CMSYS_DESYNC_APART", frame.desync_arg.apart },
    .{ "CMSYS_SYNC_LATE", @backingInt(frame.Sys.sync_late) },
    .{ "CMSYS_SYNC_LATE_INDEXES", frame.sync_late_arg.indexes },
    .{ "CM_SPEED_LEVELS", frame.speed_ticks.len },
    .{ "CM_SPEED_DEFAULT", frame.speed_default },
    .{ "TB_TICK_MS", frame.tick_ms },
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
    .{ "CM_HELLO_OTHER_VERSION", frame.hello_other_version },
    .{ "NETHDR_TYPE", frame.NetHdr.type_game },
    .{ "NETHDR_NEW", frame.NetHdr.version_new },
    .{ "NETHDR_SAVED", frame.NetHdr.version_saved },
    .{ "NETHDR_SIZE", @sizeOf(frame.NetHdr) },
};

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
