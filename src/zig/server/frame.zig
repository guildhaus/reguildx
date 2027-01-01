//! The server's wire records and the message size table, for the Zig server (docs/network.md). Each record is
//! its C original byte for byte (include/cm_types.h, ls_types.h, ai_types.h; layout_test.zig compares them with the
//! C compiler's), each constant the C define of the same name: `Type` the CMMSG_*, `Sys` the CMSYS_*, `Lobby` the
//! CMLOBBY_*, `net` the CM_NET_*, the rest named after their define without its CM_ / SRV_ prefix.
//!
//! A message on the wire is its G17MSG without the queue links: `Msg.size` bytes, of which the receiver reads the
//! type and the size first (`Msg.size_head_len`, net.c net_Recv, the C server's srv_RecvPacket).
//!
//! The size table is also the game's: its cm_MessageSize, with which the players size every message they send, is
//! `messageSize` (srv_c.zig; docs/network.md, the server). The original's two copies disagreed on one type: the
//! server.dll's gave `chr_set_pos` 0x34, the game's 0x30. No machine sends that type, and its handler reads 0x20
//! bytes (cm_ExChrSetPos, CMPOSMSG), so the senders' 0x30 is the table's.

const std = @import("std");

/// CMMSG_*: G17MSG.type, the index of the players' handlers
pub const Type = enum(u8) {
    none = 0x00,
    group_ok = 0x01,
    refused = 0x02,
    hello = 0x03,
    netflags = 0x04,
    group_begin = 0x05,
    group_end = 0x06,
    split = 0x07,
    load_size = 0x08,
    load_block = 0x09,
    create_building = 0x0a,
    create_character = 0x0b,
    create_named_character = 0x0c,
    take_over_character = 0x0d,
    delete_object = 0x0e,
    move_goods = 0x0f,
    move_goods_unchecked = 0x10,
    sell_objekt = 0x11,
    make_goods = 0x12,
    move_object = 0x13,
    remove_goods = 0x14,
    create_object = 0x15,
    field_deltas = 0x16,
    field_values = 0x17,
    desire_deltas = 0x18,
    set_field = 0x19,
    float_delta = 0x1a,
    relations = 0x1b,
    long_message = 0x1c,
    set_he = 0x1d,
    time = 0x1e,
    game_over = 0x1f,
    sys = 0x20,
    kill_character = 0x21,
    add_straftat = 0x22,
    retire_crime = 0x23,
    proof_executed = 0x24,
    drop_evidence = 0x25,
    member_state = 0x26,
    new_party = 0x27,
    alloc_cutscene = 0x28,
    add_party_member = 0x29,
    leave_party = 0x2a,
    remove_owned = 0x2b,
    set_plant = 0x2c,
    create_sermon = 0x2d,
    chr_walk_to = 0x2e,
    chr_walk_to_dummy = 0x2f,
    chr_move_to_universe = 0x30,
    chr_stop = 0x31,
    chr_set_pos = 0x32,
    cart_state = 0x33,
    place_on_stage = 0x34,
    chr_goto_building = 0x35,
    chr_use_gates = 0x36,
    chr_anim = 0x37,
    ownership = 0x38,
    set_home = 0x39,
    geb_upgrade = 0x3a,
    building_destroyed = 0x3b,
    hand_over_crimes = 0x3c,
    hire = 0x3d,
    char_model = 0x3e,
    goods_record = 0x3f,
    goods_delta = 0x40,
    load_statistics = 0x41,
    update_smoke = 0x42,
    skills_changed = 0x43,
    application = 0x44,
    office_message = 0x45,
    decision_value = 0x46,
    change_player_he = 0x47,
    set_job = 0x48,
    spawn_character = 0x49,
    free_object = 0x4a,
    chat = 0x4b,
    create_geb = 0x4c,
    char_halt = 0x4d,
    obj_cell = 0x4e,
    walk_path = 0x4f,
    fight_order = 0x50,
    fight_order_update = 0x51,
    damage = 0x52,
    dark_corner = 0x53,
    table_request = 0x54,
    fight_command = 0x55,
    message_record = 0x56,
    chr_delete = 0x57,
    cancel_party = 0x58,
    cutscene_ready = 0x59,
    ap_delta = 0x5a,
    held_rounds = 0x5b,
    office_swap = 0x5c,
    add_skill = 0x5d,
    spy_report = 0x5e,
    lobby = 0x5f,
    grave_order = 0x60,
    grave_move = 0x61,
    raise_dead = 0x62,
    create_alchemist = 0x63,
    alchemist_order = 0x64,
    master_change = 0x65,
    effect = 0x66,
    shots = 0x67,
    set_route = 0x68,
    clear_route = 0x69,
    _,
};

/// CMMSG_COUNT: the types the players' machines have a handler for; the server drops the others
pub const type_count = 0x6a;

/// CMSYS_*: G17SYSMSG.kind, the kinds of the system message the server reads or makes
pub const Sys = enum(u8) {
    end_round = 1,
    day_end = 2,
    /// sets the game clock, its args a `Time` (single player's, session.zig `Solo`)
    clock = 3,
    net_player = 7,
    sync = 14,
    speed = 18,
    /// a player left the game, args `player_left_arg`; the port's session makes one for a connection lost in the game
    player_left = 19,
    /// the port's LOCKSTEP: the sender used the last turn's ticks (session.zig)
    turn_done = 0x42,
    /// the port's LOCKSTEP, the server's: a turn's start, args `turn_arg` (session.zig)
    turn = 0x43,
    /// the port's single player on the session core: the game's clock, args `solo_clock_arg` (session.zig `Solo`)
    solo_clock = 0x44,
    /// the port's desync check: a game's state hash of a minute, args `hash_arg` (session.zig)
    state_hash = 0x49,
    /// the port's desync check, the server's: the players' hashes of a minute differ or agree again, args
    /// `hash_arg`'s minute and `desync_arg`
    desync = 0x4a,
    /// the port's, the server's: the players a partial SYNC barrier waits for, to the games waiting at it, args
    /// `sync_late_arg`
    sync_late = 0x4e,
    /// the port's resync (session.zig `Resync`), the host's: every game is to take the host's state
    resync_request = 0x50,
    /// the server's: every game closes its views, then answers `resync_ready`
    resync_close = 0x51,
    /// a game's: its views are closed, it waits
    resync_ready = 0x52,
    /// the server's, after the last turn it sent: the host uploads its state, every game loads it there
    resync = 0x53,
    /// the host's answer to `resync` while a fight is built, which no save holds: the turns go on a while
    resync_later = 0x54,
    /// a game's: it loaded the host's state
    resync_done = 0x55,
    _,
};

/// CMSYS_ARGS: the int arguments of a system message as the players send it
pub const sys_args = 0x1f;

/// CMLOBBY_*: G17LOBBYMSG.kind
pub const Lobby = enum(i32) {
    list = 0,
    ready = 1,
    join = 2,
    leave = 3,
    changed = 4,
    request = 5,
    chat = 6,
    _,
};

/// CM_NET_*: the bits of the net flags message (data[0])
pub const net = struct {
    pub const host: u8 = 0x01;
    pub const joined: u8 = 0x02;
    pub const started: u8 = 0x04;
    pub const master: u8 = 0x08;
    pub const not_master: u8 = 0x10;
};

pub const sender_server: u8 = 0xff;
pub const unsequenced: i32 = -1;
/// CM_BLOCK: the save game's bytes per load block
pub const block_len = 0x80;
/// CM_RX_RECORDS: the records of a connection's receive and send queues (SRVCLIENT.rxPool / txPool)
pub const rx_records = 0x2000;
pub const hello_magic: u32 = 0xa03ef57c;
pub const hello_host: i32 = 1;
pub const hello_joined: i32 = 2;
/// the port's: the hello's answer to a game whose build or game data differ from the host's, which is closed then
pub const hello_other_version: i32 = 3;

/// cm_SpeedTicks: the ms of a game minute at each CMSYS_SPEED level
pub const speed_ticks = [_]u32{ 1155, 937, 770, 577, 385 };
/// the level cm_SpeedTick starts at
pub const speed_default = 2;
/// TB_TICK_MS: the ms of wall time a tick of the game's time base stands for
pub const tick_ms = 14;
/// the port's LOCKSTEP: the ticks a turn of a minute aims at (some 28 ms at real time). A frame runs on into the
/// turns a game holds already (netrec.c netrec_NextTurn, TB_FRAME_TICKS in all), so a short turn costs no frame rate
/// with a lookahead; each turn costs its CMSYS_TURN and every game's TURN_DONE on the wire
pub const turn_ticks = 2;
/// the port's: the wall time of the turns a network game's server keeps in flight beyond the next ([Network]
/// Lookahead, LOOKAHEAD=; docs/lockstep.md, turns), in ms: stall-free while L turns cover the round trip and a
/// frame, and an input waits L turns more (`lookaheadTurns`)
pub const lookahead_default_ms = 112;
/// beyond it an input's wait would be longer than any round trip it saves
pub const lookahead_max_ms = 1000;
/// without a turn in flight every turn runs in one frame and then the clock stands, even without a network delay,
/// and a round trip longer than the lookahead slows the game down: 56 ms cover a LAN's or a near server's round trip
/// and a frame
pub const lookahead_min_ms = 56;

/// the lookahead's ms as whole turns L, rounded up, between lookahead_min_ms' and lookahead_max_ms'
pub fn lookaheadTurns(ms: u32) u32 {
    const turn_ms = turn_ticks * tick_ms;
    const clamped: u32 = std.math.clamp(ms, lookahead_min_ms, lookahead_max_ms);
    return (clamped + turn_ms - 1) / turn_ms;
}

/// CMSYS_TURN_*: the args of the port's CMSYS_TURN
pub const turn_arg = struct {
    pub const ticks = 0;
    pub const index = 1;
    pub const count = 2;
    /// single player's (session.zig `Solo`): the minute's clock units before the turn and those a tick of it adds,
    /// so that a save can keep its place in the minute; 0 in a network game and in a turn without a minute
    pub const units = 3;
    pub const seconds = 4;
    /// the session's lookahead L in turns (`lookaheadTurns`): with one the game's clock stands while it waits for a
    /// turn (netrec.c), so that it holds the turns in flight again after the wait
    pub const lookahead = 5;
};
/// CMSYS_TURN_COUNT of a turn without a minute: the start's and the day end's, while the server's clock stands
pub const turn_count_idle = 0;

/// CMSYS_CLOCK_*: the args of CMSYS_CLOCK after its `Time`
pub const clock_arg = struct {
    /// the port's: a loaded game's place in its minute, where its session's clock starts: single player's in clock
    /// units (`turn_arg.units`), a network game's in the ticks its minute ran (the host's); 0 the minute's start
    pub const units = 4;
};
comptime {
    std.debug.assert(@sizeOf(Time) <= clock_arg.units * @sizeOf(i32));
}

/// TB_FRAME_TICKS: the ticks a frame of the game takes at most
pub const frame_ticks = 8;

/// CMSYS_SOLO_CLOCK_*: the args of the port's CMSYS_SOLO_CLOCK, single player's clock as its game runs it
pub const solo_clock_arg = struct {
    /// the game seconds one clock update adds at the game's speed (sv_ClockSeconds); 0: the clock stands
    pub const seconds = 0;
    /// the ticks between two clock updates (SV_CLOCK_TICKS)
    pub const update_ticks = 1;
    /// 1: the day ends at day_end_hour; 0: the clock runs on past it (the tutorial)
    pub const day_end = 2;
};

/// CMSYS_HASH_*: the args of the port's CMSYS_STATE_HASH, and the minute of its CMSYS_DESYNC
pub const hash_arg = struct {
    pub const year = 0;
    pub const hour = 1;
    pub const min = 2;
    pub const low = 3;
    pub const high = 4;
};

/// CMSYS_PLAYER_LEFT_*: the args of CMSYS_PLAYER_LEFT
pub const player_left_arg = struct {
    /// the leaver's character, its netId (the game's own, options.c's quit)
    pub const char = 0;
    /// the port's: `char` of the session's own for a lost connection, which knows no netId; every game takes the
    /// sender's (its player index's) human character instead (cm.c)
    pub const char_lost = -2;
};

/// CMSYS_NET_PLAYER_*: the args of CMSYS_NET_PLAYER
pub const net_player_arg = struct {
    pub const index = 0;
    /// the port's: the game's flags (`game_flag`), the host's, the same for every machine
    pub const flags = 1;
};

/// CM_GAME_*: the bits of the game's flags (`net_player_arg.flags`)
pub const game_flag = struct {
    /// the test player's setups apply (TESTSETUP on the host's command line; testplay.h tp_SetupsOn)
    pub const test_setups: i32 = 1;
    /// netsum hashes the bodies' positions by their bits (EXACTPOS on the host's command line or its [Network]
    /// ExactPositions; include/netsum.h netsum_ExactPositions)
    pub const exact_positions: i32 = 2;
};

/// CMSYS_DESYNC_*: the args of the port's CMSYS_DESYNC after its minute
pub const desync_arg = struct {
    /// 1: the hashes differ, 0: they agree again
    pub const apart = 3;
};

/// CMSYS_SYNC_LATE_*: the args of the port's CMSYS_SYNC_LATE
pub const sync_late_arg = struct {
    /// the late players' index bits
    pub const indexes = 0;
};

pub const data_len = 0x81;

/// G17MSG without its queue links (prev / next)
pub const Msg = extern struct {
    type: u8,
    size: u16 align(1),
    sender: u8,
    idx: i32 align(1),
    seq: u32 align(1),
    next7: u32 align(1),
    data: [data_len]u8,

    /// SRV_RX_HEAD: the type and the size, which the receiver reads before the rest
    pub const size_head_len = @offsetOf(Msg, "sender");
    /// SRV_MSG_MIN
    pub const head_len = @offsetOf(Msg, "data");
    /// SRV_MSG_MAX
    pub const max_len = @sizeOf(Msg);

    pub const zero: Msg = std.mem.zeroes(Msg);

    pub fn kind(m: *const Msg) Type {
        return @fromBackingInt(m.type);
    }

    /// The data as the record T of its type (HelloMsg, LobbyMsg, SysMsg, LoadSizeMsg, Time, Fields).
    pub fn view(m: *Msg, comptime T: type) *align(1) T {
        comptime std.debug.assert(@sizeOf(T) <= data_len);
        return @ptrCast(&m.data);
    }

    pub fn peek(m: *const Msg, comptime T: type) *align(1) const T {
        comptime std.debug.assert(@sizeOf(T) <= data_len);
        return @ptrCast(&m.data);
    }

    pub fn bytes(m: *const Msg) *const [max_len]u8 {
        return @ptrCast(m);
    }

    /// The bytes on the wire: the first `size`.
    pub fn wire(m: *const Msg) []const u8 {
        return m.bytes()[0..m.size];
    }

    /// The message of the wire bytes b (at most max_len), zero after them.
    pub fn fromWire(b: []const u8) Msg {
        std.debug.assert(b.len <= max_len);
        var m: Msg = .zero;
        @memcpy(@as(*[max_len]u8, @ptrCast(&m))[0..b.len], b);
        return m;
    }

    /// A message the server makes: sender CM_SENDER_SERVER, unsequenced, its size the table's, zero where not set.
    pub fn server(t: Type) Msg {
        var m: Msg = .zero;
        m.type = @backingInt(t);
        m.sender = sender_server;
        m.idx = unsequenced;
        return m;
    }
};

/// G17HELLOMSG, message 3
pub const HelloMsg = extern struct {
    magic: u32 align(1),
    lobby_id: i32 align(1),
    value: i32 align(1),
    /// the port's: the sender's build and the game data it reads (include/ver.h); the answer echoes them
    version: Version align(1),
};

/// VERVERSION (include/ver.h): hashes of a game's build and of the game data its simulation reads
pub const Version = extern struct {
    build: u64 align(1),
    data: u64 align(1),

    pub fn eql(a: Version, b: Version) bool {
        return a.build == b.build and a.data == b.data;
    }
};

/// G17LOADSIZEMSG, message 8
pub const LoadSizeMsg = extern struct {
    size: u32 align(1),
};

/// G17SYSMSG, message 0x20
pub const SysMsg = extern struct {
    kind: u8,
    arg: [sys_args + 1]i32 align(1),
};

/// G17FIELDS, the data of the lists 0x16 / 0x17 / 0x18: per record a head of CMFIELD's size, count and offset,
/// then size * count bytes of values (0x16 / 0x17), or 5-byte records (0x18)
pub const Fields = extern struct {
    id: i32 align(1),
    n: u8,
    buf: [0x77]u8,
};

/// CMLOBBYPLAYER, a player of the network lobby
pub const LobbyPlayer = extern struct {
    id: i32 align(1),
    ready: i32 align(1),
    pad08: [2]u8,
    status: u8,
    job: u8,
    coat: i32 align(1),
    sex: u8,
    faith: u8,
    first_name: [0x10]u8,
    family_name: [0x10]u8,
    reserved: i32 align(1),
    talents: [5]u8,
    pad3b: [0x1c]u8,
};

/// G17LOBBYCHAT
pub const LobbyChat = extern struct {
    from: i32 align(1),
    to: i32 align(1),
    text: [0x40]u8,
};

/// G17LOBBYSTATE
pub const LobbyState = extern struct {
    id: i32 align(1),
    value: i32 align(1),
};

pub const lobby_list_len = 9;

/// G17LOBBYMSG, message 0x5f
pub const LobbyMsg = extern struct {
    kind: i32 align(1),
    u: extern union {
        /// kind 0: the count, then the ids
        list: [lobby_list_len]u32 align(1),
        state: LobbyState,
        player: LobbyPlayer,
        chat: LobbyChat,
    },
};

/// AITIME, the game clock (pack 2)
pub const Time = extern struct {
    year: i32 align(2),
    hour: u16,
    min: i32 align(2),
    sec: i32 align(2),
};

/// NETHDR, the network game record the game passes to srv_Start and the server announces (pack 2)
pub const NetHdr = extern struct {
    type: i16,
    version: i16,
    size: i16,
    name: [0x20]u8,
    players: u8,
    joined: u8,
    port: i16,
    save: [0x20]u8,
    party: [8]i32 align(2),

    pub const type_game = 1; // NETHDR_TYPE
    pub const version_new = 1; // NETHDR_NEW
    pub const version_saved = 4; // NETHDR_SAVED
};

/// LSHDR up to the clock, the part of the save game header the server reads. The file has the fields back to back,
/// without pad25 (ls.c ls_WriteSaveHeader writes them one by one): `SaveHead.read` in session.zig.
pub const SaveHead = extern struct {
    version: i32,
    flags: u8,
    player: [0x20]u8,
    pad25: [3]u8,
    player_words: [2]i32,
    player_byte: u8,
    players: u8,
    time: Time,
};

comptime {
    const assert = std.debug.assert;
    assert(@sizeOf(Msg) == 0x91 and @offsetOf(Msg, "data") == 0x10 and @alignOf(Msg) == 1);
    assert(@sizeOf(HelloMsg) == 0x1c and @sizeOf(SysMsg) == 0x81 and @sizeOf(Fields) == 0x7c);
    assert(@sizeOf(LobbyPlayer) == 0x57 and @sizeOf(LobbyMsg) == 0x5b and @sizeOf(LobbyChat) == 0x48);
    assert(@sizeOf(Time) == 14 and @offsetOf(Time, "min") == 6);
    assert(@sizeOf(NetHdr) == 0x6a and @offsetOf(NetHdr, "party") == 0x4a);
    assert(@offsetOf(SaveHead, "time") == 0x32 and @offsetOf(SaveHead, "player_words") == 0x28);
}

/// SRV_FIELD_HEAD: the head of a record of the lists 0x16 / 0x17 (CMFIELD's size, count, offset)
pub const field_head_len = 4;
/// the bytes of a record of the list 0x18
pub const desire_len = 5;
/// the head of the lists 0x16 / 0x17 / 0x18 up to their first record
pub const fields_head_len = Msg.head_len + @offsetOf(Fields, "buf");
/// a sync (CMSYS_SYNC) is its kind byte alone
pub const sys_sync_len = Msg.head_len + @offsetOf(SysMsg, "arg");
pub const sys_len = sys_sync_len + sys_args * @sizeOf(i32);

/// cm_MessageSize's fixed sizes; any other type below `type_count` but the variable ones is `Msg.max_len`
const fixed_sizes = [_]struct { Type, u16 }{
    .{ .hello, 0x2c },                .{ .move_object, 0x1c },            .{ .float_delta, 0x1c },
    .{ .drop_evidence, 0x1c },        .{ .remove_owned, 0x1c },           .{ .place_on_stage, 0x1c },
    .{ .chr_use_gates, 0x1c },        .{ .ownership, 0x1c },              .{ .change_player_he, 0x1c },
    .{ .damage, 0x1c },               .{ .table_request, 0x1c },          .{ .held_rounds, 0x1c },
    .{ .add_skill, 0x1c },            .{ .netflags, 0x11 },               .{ .load_size, 0x14 },
    .{ .long_message, 0x14 },         .{ .alloc_cutscene, 0x14 },         .{ .chr_stop, 0x14 },
    .{ .building_destroyed, 0x14 },   .{ .update_smoke, 0x14 },           .{ .skills_changed, 0x14 },
    .{ .free_object, 0x14 },          .{ .char_halt, 0x14 },              .{ .chr_delete, 0x14 },
    .{ .cancel_party, 0x14 },         .{ .clear_route, 0x14 },            .{ .create_building, 0x50 },
    .{ .create_character, 0x2a },     .{ .create_named_character, 0x49 }, .{ .move_goods, 0x1d },
    .{ .set_plant, 0x21 },            .{ .sell_objekt, 0x23 },            .{ .hire, 0x27 },
    .{ .make_goods, 0x1e },           .{ .time, 0x1e },                   .{ .remove_goods, 0x16 },
    .{ .create_object, 0x39 },        .{ .set_field, 0x24 },              .{ .dark_corner, 0x24 },
    .{ .set_he, 0x5f },               .{ .add_straftat, 0x3d },           .{ .take_over_character, 0x18 },
    .{ .kill_character, 0x18 },       .{ .retire_crime, 0x18 },           .{ .proof_executed, 0x18 },
    .{ .member_state, 0x18 },         .{ .new_party, 0x18 },              .{ .add_party_member, 0x18 },
    .{ .leave_party, 0x18 },          .{ .cart_state, 0x18 },             .{ .set_home, 0x18 },
    .{ .geb_upgrade, 0x18 },          .{ .ap_delta, 0x18 },               .{ .effect, 0x18 },
    .{ .set_route, 0x18 },            .{ .create_sermon, 0x1f },          .{ .office_message, 0x1f },
    .{ .chr_walk_to, 0x20 },          .{ .hand_over_crimes, 0x20 },       .{ .chr_walk_to_dummy, 0x3c },
    .{ .chr_move_to_universe, 0x3c }, .{ .chr_set_pos, 0x30 },            .{ .chr_goto_building, 0x5d },
    .{ .chr_anim, 0x45 },             .{ .char_model, 0x34 },             .{ .walk_path, 0x34 },
    .{ .spy_report, 0x34 },           .{ .create_alchemist, 0x34 },       .{ .goods_delta, 0x23 },
    .{ .grave_order, 0x2f },          .{ .load_statistics, 0x4a },        .{ .application, 0x17 },
    .{ .decision_value, 0x19 },       .{ .set_job, 0x15 },                .{ .spawn_character, 0x36 },
    .{ .chat, 0x90 },                 .{ .shots, 0x90 },                  .{ .create_geb, 0x35 },
    .{ .obj_cell, 0x40 },             .{ .fight_order, 0x44 },            .{ .fight_order_update, 0x44 },
    .{ .fight_command, 0x61 },        .{ .message_record, 0x38 },         .{ .office_swap, 0x1a },
    .{ .grave_move, 0x29 },           .{ .raise_dead, 0x29 },             .{ .relations, 0x28 },
    .{ .alchemist_order, 0x28 },      .{ .lobby, 0x80 },
};

const size_table: [256]u16 = blk: {
    var t: [256]u16 = @splat(Msg.max_len);
    for (fixed_sizes) |e| t[@backingInt(e[0])] = e[1];
    break :blk t;
};

/// The size of message m by its type (cm_MessageSize), at most 0x510 (a list 0x18 of 255 records): more than
/// `Msg.max_len` is a message no record holds. The lists 0x16 / 0x17 are walked only within the first `within`
/// bytes (srv_TypeSize): null when a record's head lies beyond them, where cm_MessageSize reads on past the record.
pub fn messageSize(m: *const Msg, within: usize) ?u32 {
    switch (m.kind()) {
        .field_deltas, .field_values => {
            const b = m.bytes();
            var n: u32 = fields_head_len;
            for (0..m.peek(Fields).n) |_| {
                if (n + field_head_len > @min(within, Msg.max_len)) return null;
                n += @as(u32, b[n + 1]) * b[n] + field_head_len;
            }
            return n;
        },
        .desire_deltas => return fields_head_len + @as(u32, m.peek(Fields).n) * desire_len,
        .sys => return if (m.peek(SysMsg).kind == @backingInt(Sys.sync)) sys_sync_len else sys_len,
        else => return size_table[m.type],
    }
}

/// The wire length of the message whose type and size are `head` (the first `Msg.size_head_len` bytes), null for a
/// size no message can have (srv_RecvPacket: below the head or beyond the record).
pub fn wireLength(head: *const [Msg.size_head_len]u8) ?u16 {
    const size = std.mem.readInt(u16, head[1..3], .little);
    return if (size < Msg.head_len or size > Msg.max_len) null else size;
}

/// A connection's stream cut into messages as srv_RecvPacket reads it: the type and size first, then the rest up to
/// the size. Each recv goes into `free()`, its count to `received`.
pub const Framer = struct {
    buf: [Msg.max_len]u8 = undefined,
    len: u16 = 0,

    pub const Frame = union(enum) {
        /// more bytes are needed
        partial,
        /// a whole message, valid until the next recv into `free()`
        whole: []const u8,
        /// the head of a message whose size wireLength refuses: nothing after it can be framed
        refused: *const [Msg.size_head_len]u8,
    };

    /// Where the next recv goes: the rest of the head, then the rest of the message, never beyond it.
    pub fn free(f: *Framer) []u8 {
        if (f.len < Msg.size_head_len) return f.buf[f.len..Msg.size_head_len];
        return f.buf[f.len..wireLength(f.buf[0..Msg.size_head_len]).?];
    }

    /// n bytes were received into `free()`.
    pub fn received(f: *Framer, n: usize) Frame {
        std.debug.assert(n > 0 and n <= f.free().len);
        f.len += @intCast(n);
        if (f.len < Msg.size_head_len) return .partial;
        const head = f.buf[0..Msg.size_head_len];
        const size = wireLength(head) orelse {
            f.len = 0;
            return .{ .refused = head };
        };
        if (f.len < size) return .partial;
        f.len = 0;
        return .{ .whole = f.buf[0..size] };
    }
};

const testing = std.testing;

test "a server message is unsequenced, from the server, zero but its type" {
    const m = Msg.server(.netflags);
    try testing.expectEqual(sender_server, m.sender);
    try testing.expectEqual(unsequenced, m.idx);
    try testing.expectEqual(0, m.seq);
    try testing.expect(std.mem.allEqual(u8, &m.data, 0));
}

test "the wire length is the head's size within the record's bounds" {
    try testing.expectEqual(null, wireLength(&.{ 0x20, Msg.head_len - 1, 0 }));
    try testing.expectEqual(Msg.head_len, wireLength(&.{ 0x20, Msg.head_len, 0 }));
    try testing.expectEqual(Msg.max_len, wireLength(&.{ 0x20, Msg.max_len, 0 }));
    try testing.expectEqual(null, wireLength(&.{ 0x20, Msg.max_len + 1, 0 }));
    try testing.expectEqual(null, wireLength(&.{ 0x20, 0x11, 1 }));
}

test "the field lists are walked within the received bytes only" {
    var m = Msg.server(.field_deltas);
    m.view(Fields).n = 2;
    m.data[@offsetOf(Fields, "buf")] = 4; // a record of 3 ints
    m.data[@offsetOf(Fields, "buf") + 1] = 3;
    const second = fields_head_len + field_head_len + 3 * 4;
    try testing.expectEqual(null, messageSize(&m, second + field_head_len - 1));
    try testing.expectEqual(second + field_head_len, messageSize(&m, second + field_head_len));
    try testing.expectEqual(null, messageSize(&m, Msg.head_len));
}

test "the framer: the head, then the rest, in pieces of any length; a refused size ends it" {
    var f: Framer = .{};
    var m = Msg.server(.time);
    m.size = @intCast(messageSize(&m, Msg.max_len).?);
    const wire_bytes = m.wire();
    var at: usize = 0;
    for ([_]usize{ 1, 2, 4 }) |n| {
        const into = f.free();
        try testing.expect(into.len >= n);
        @memcpy(into[0..n], wire_bytes[at..][0..n]);
        at += n;
        try testing.expectEqual(Framer.Frame.partial, f.received(n));
    }
    // the free part stops at the message's end: the next message's bytes stay in the stream
    try testing.expectEqual(wire_bytes.len - at, f.free().len);
    const rest = f.free();
    @memcpy(rest, wire_bytes[at..]);
    try testing.expectEqualSlices(u8, wire_bytes, f.received(rest.len).whole);
    try testing.expectEqual(Msg.size_head_len, f.free().len);
    @memcpy(f.free(), &[_]u8{ 0x20, Msg.max_len + 1, 0 });
    const refused = f.received(Msg.size_head_len).refused;
    try testing.expectEqual(Msg.max_len + 1, std.mem.readInt(u16, refused[1..3], .little));
}
