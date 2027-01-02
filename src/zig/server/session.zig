//! The server's session core (docs/network.md, the server): the rules of the server's thread (the C server's
//! server_main.c and lb.c, deleted) without sockets or clock reads. The shell (shell.zig) feeds it events
//! and carries out its outputs:
//!
//!   events   `acceptSlot` / `connect` (a connection accepted), `receive` (a whole message, as `frame.wireLength`
//!            frames the stream), `lose` (the peer closed, fell silent, the socket failed), `step` (one iteration of
//!            the server's loop, at the current ms)
//!   outputs  per slot a send queue (`nextSend`), and in `out`: connections to close, the announcement due, trace
//!            lines (the `nettrace-server-<pid>.log` text, `drops:` as tools/netsim.zig parses it), the sleep before
//!            the next step, the server's end
//!
//! A shell's iteration: accept while `acceptSlot` gives a slot (`connect`); read every connection, `receive` each
//! whole message and `lose` on an end; `step(now)`; carry out `out.closes` (send a flushed one's queue first), the
//! announcement, the trace; send the queues; stop on `out.stop`; `clearOutput`; sleep `out.sleep_ms`.
//!
//! Events are buffered: `step` runs the C's iteration in its order and takes what arrived at the point where the C
//! read it (srv_Receive), so each phase is the C's loop:
//!
//!   lobby      the closing of the last iteration's leavers, the count of the connections (without the ones
//!              accepted since the last step: the C counts before srv_Accept), the start check, the announcement,
//!              then the received messages (the hello, the lobby); the lobby ends at the step after the start check
//!              passed, after that iteration's closing, as the C's do-while; then the net flags go out
//!   upload     the check for the host's whole game, then the received messages (the host's blocks)
//!   send_game  the game's next messages to each connection, its queue filled to `fanout_ahead`, then the received
//!              messages
//!   loading    the check that every connection has sent its first message, then the received messages
//!   game       the SYNC barrier (a sync relayed in the last step is released now), the ready gate and the clock's
//!              tick, then the received messages into the queues, then the relay (srv_Exec): the relay's messages
//!              come after this step's sync and time in the send queues, as in the C, where srv_Exec's queue
//!              entries are sent in the next iteration after its barrier and tick. The port's LOCKSTEP ticks at the
//!              step's end instead, the turn batches and the turns in turn, as far as the games' TURN_DONEs and the
//!              lookahead allow (docs/lockstep.md)
//!
//! Single player (`initSolo`, the port's: docs/network.md, the in-process transport) is a session of one
//! connection that the game's own thread drives (solo.zig): no lobby, its own clock rules (`Solo`).
//!
//! Where it deliberately differs from the C:
//! - A connection that fails (a closed peer, a socket error, a wrong size, a full queue) is closed alone and the
//!   server goes on (decision 3); the C shuts the whole server down. The host is the exception until its game is
//!   in: without it nobody can upload, so the server stops, as the C does when the host leaves the lobby.
//! - A refusal is sent clean: srv_Receive's own refusals (the surplus connection, a message during the game's
//!   fan-out) are server messages, sender CM_SENDER_SERVER, unsequenced, zero data (the C's uninitialised local);
//!   a lobby refusal is the received message with type CMMSG_REFUSED, zero beyond the bytes received.
//! - Every message is zero beyond the bytes it was made with: the C's server messages carry the leftovers of the
//!   local record it builds them in.
//! - A message's size is its type's exactly (frame.zig's table, the game's); the C let a shorter one pass and relayed
//!   it at its own table's size with its record's earlier bytes behind it (0x32: 0x30 sent, 0x34 relayed).
//! - A refusal followed by a close (the surplus, a full lobby) is sent before the close (`Close.flush`); the C
//!   closes before srv_Send and the refusal never leaves.
//! - CMSYS_SPEED's level is clamped at both ends; the C reads cm_SpeedTicks[-n] for a negative one.
//! - A joined player's connection lost in the lobby without its LEAVE gets one made for it, which the others' lobbies
//!   need to drop its record (cmlobby.c cm_ExLobby); the C's lobby kept the player as a ghost.
//! - A closed connection's system messages still in its queue mark nothing (the C sets SYNC / LOBBY_READY on the
//!   empty slot, which then counts as a connection). The C never got there: any close ended its server.
//! - The clock is the shell's 64-bit ms (the C's GetTickCount compare breaks at its wrap after 49.7 days).
//! - The fan-out of a game with no size (another message of the host ended its upload first) sends a zero block;
//!   the C copies it from its null buffer.
//! - The fan-out fills each connection's queue with blocks every iteration and sleeps only a pump's time, so the
//!   city goes at its links' rate; the C sent one block per connection and iteration and slept 15 ms every 16.
//! - The port in the trace is the game's (NETHDR.port, decision 4), not game.ini's [Config] Port.
//! - The trace has lines the C lacks (a failed socket, a full queue, no memory for the game), and its flags lack
//!   the C's transfer bits SRV_RXDONE / SRV_TXFREE, which are the shell's.
//! - Inside the turns the relay holds a turn's messages and sends them on by slot when the turn closes (`relay`,
//!   `release`); the C relayed each as it came, in the network's order.
//! - A hello of another build or other game data than the host's is answered as such and closed (`refuseVersion`).
//! - A connection lost in the game without its CMSYS_PLAYER_LEFT gets one made for it (`announceLeave`), so that
//!   every game knows the departure as a quit's; the C sent none and the others never heard of it.
//! - The net player carries the game's flags, the host's (`game_flags`).
//! - The net flags go right after the lobby. The C slept 2 s before them: its games cleared their flags once their
//!   lobby had closed, and a flag that came sooner was lost. The port's games clear them before the lobby (main.c
//!   main_GameLoop).

const std = @import("std");
const zio = @import("zio");
const frame = @import("frame.zig");

const Allocator = std.mem.Allocator;
const Msg = frame.Msg;
const Time = frame.Time;
const NetHdr = frame.NetHdr;
const LobbyPlayer = frame.LobbyPlayer;

/// SRV_CONNS
pub const conn_count = 8;
/// the slot of a connection beyond the eight (srv_Surplus): refused at its first message
pub const surplus = conn_count;
pub const Slot = u8;

/// SRV_ANNOUNCE_MS (divided by the TIMESCALE: a joiner's scan is as much shorter, main.c main_FindDirectGame)
pub const announce_ms = 3000;
/// srv_Main's Sleep per iteration (divided by the TIMESCALE in the upload's and loading's loops)
pub const loop_ms = 15;
/// the game loop's sleep: the port's turns go as soon as the games' TURN_DONEs allow (LOCKSTEP)
pub const game_loop_ms = 1;
/// The port's: a SYNC barrier of games that differ (Hashes.ever_apart) is released after this long without all its
/// syncs. Games apart can run different scenes (cmscene.c: other votes, each with a sync of its own), so one game
/// can wait at a barrier for a sync the other never sends, and both stand for good: the clock waits for the barrier,
/// the other game for the clock. Never in games that agree
pub const apart_sync_ms = 10_000;
/// The port's: a partial SYNC barrier tells the games waiting at it whom it waits for after this long, once the
/// game's own waiting box shows (sv.c sv_NetworkSyncWait, 1.5 s)
pub const late_sync_ms = 2000;
/// the game's upload and loading loops sleep only every this many iterations
pub const pace_every = 16;
/// the load blocks a connection's send queue holds ahead in the fan-out: more than its link's buffer takes
/// (shell.zig checks it against link.capacity), so that each iteration fills the link and the city goes at the link's
/// rate
pub const fanout_ahead = 2048;
/// the fan-out loop's sleep: the shell's rest pumps the links throughout, and a filled link's buffer holds more than a
/// window, far more than a link sends in a ms (link.burst_packets)
pub const fanout_loop_ms = 1;

/// The save game header's flags and versions (server_main.c SRV_SAVE_*, ls.c ls_ReadSaveHeader)
pub const save = struct {
    /// a network start, a new game's city: the original's ls_ReceiveGame read the game only with it. Without it the
    /// game is a saved one, whose games load it at the start flag (f3init.c init_JoinNetworkGame), which goes out
    /// once it is sent on
    pub const network = 2;
    pub const oldest = 0x10013;
    /// include/ls.h LS_VERSION: a save of a newer version than the server knows would start the clock at year 0
    pub const newest = @import("save_format").ls_version;
    /// the header holds the clock from this version on, and the player count before it from has_players on
    pub const has_clock = 0x10028;
    pub const has_players = 0x10033;
};

/// server_main.c SRV_DAY_*: the day ends at day_end_hour, the next starts at day_start_hour
pub const day_end_hour = 23;
pub const day_start_hour = 6;
const minutes_per_hour = 60;
const hours_per_day = 24;
const seconds_per_minute = 60;

/// netrec.c NR_CATCHUP_MS: single player's turns drop the wall time of a stall beyond this, as its game's ticks do
pub const solo_catchup_ms = 250;

/// SRVCLIENT.flags (SRV_*); the bits of the C's transfer state (SRV_RXDONE, SRV_TXFREE) are the shell's
pub const Flags = packed struct(u32) {
    used: bool = false,
    hello: bool = false,
    send_game: bool = false,
    loader: bool = false,
    loading: bool = false,
    lobby_ready: bool = false,
    sync: bool = false,
    rx_done: bool = false,
    tx_free: bool = false,
    lobby: bool = false,
    host: bool = false,
    joined: bool = false,
    closing: bool = false,
    new: bool = false,
    game: bool = false,
    reserved: u17 = 0,

    fn live(f: Flags) bool {
        return @as(u32, @bitCast(f)) != 0;
    }

    fn bits(f: Flags) u32 {
        return @bitCast(f);
    }
};

/// How the clock goes, the port's LOCKSTEP (docs/lockstep.md): turn k + lookahead + 1 once every connection has
/// acknowledged turn k; paced (not the port's UNPACED) also not before it is `lookahead` turns from its wall time
/// (its ticks' share of the speed tick, over timescale, the port's TIMESCALE: 1 real time)
pub const Pace = struct {
    timescale: u32 = 1,
    paced: bool = true,
    /// the turns in flight beyond the next, L (frame.lookaheadTurns of the host's setting in a game); single
    /// player's session has none
    lookahead: u32 = 0,
};

/// how a connection was lost: the peer closed it, nothing came from it for the link's timeout (a crashed or
/// unplugged machine), or a send failed
pub const Loss = enum { ended, silent, failed };

pub const Close = struct {
    slot: Slot,
    /// send what is queued for it first
    flush: bool,
};

/// The port's LOCKSTEP: the minute's turns, the points where the games run the inputs (docs/lockstep.md)
const Minute = struct {
    /// the shell's ms its first turn was due
    start: u64 = 0,
    /// its wall time (over the timescale)
    ms: u32 = 0,
    /// in ticks of the game's time base: its ms at the speed over TB_TICK_MS
    ticks: u32 = 0,
    turns: u32 = 0,
    sent: u32 = 0,
    /// the ms below a tick, carried to the next minute
    carry_ms: u32 = 0,

    fn begin(m: *Minute, start: u64, speed_tick: u32, timescale: u32) void {
        m.start = start;
        m.ms = speed_tick / timescale;
        m.carry_ms += speed_tick;
        m.ticks = m.carry_ms / frame.tick_ms;
        m.carry_ms %= frame.tick_ms;
        m.turns = @max(1, (m.ticks + frame.turn_ticks / 2) / frame.turn_ticks);
        m.sent = 0;
    }

    /// the ticks of turn k: the minute's spread evenly
    fn turnTicks(m: *const Minute, k: u32) u32 {
        return m.ticks * (k + 1) / m.turns - m.ticks * k / m.turns;
    }

    /// when the turn after k is due
    fn due(m: *const Minute, k: u32) u64 {
        return m.start + @as(u64, m.ms) * (k + 1) / m.turns;
    }

    /// the minute begun without its first `run` ticks, which the game ran before it was saved; its time shrinks with
    /// them. False when no tick is left: the minute is then due at once
    fn skip(m: *Minute, run: u32) bool {
        if (run >= m.ticks) return false;
        m.ms = @intCast(@as(u64, m.ms) * (m.ticks - run) / m.ticks);
        m.ticks -= run;
        m.turns = @max(1, (m.ticks + frame.turn_ticks / 2) / frame.turn_ticks);
        return true;
    }
};

/// The port's single player on the session core (docs/network.md, the in-process transport): one connection,
/// in the game's process (solo.zig). Where its rules differ from a network game's:
/// - No lobby, upload or fan-out: the hello's answer is followed by the start flags (host, master, started) and the
///   net player 0, and the game runs.
/// - The time is the game's: its settings set the clock (a CMSYS_CLOCK; the game's own CMMSG_TIME when later: the
///   new game's 6:00, the night to the next day's 6:00, a loaded game's clock), as single player's clock was its own.
/// - A minute takes the ticks the game's clock update needs at its speed, as the game reports it (CMSYS_SOLO_CLOCK:
///   the speed slider and keys, the advance to the day end), and none while the game reports its clock standing (the
///   pause, the menus, the clock switched off for a scene or a cutscene). Its CMMSG_TIME follows its ticks, before
///   the next turn. The day ends at day_end_hour unless the game reports a clock that runs on (the tutorial).
/// - A turn carries the ticks whose wall time has passed since the last (one, unpaced), at most a frame's, and ends
///   where its minute does: the game runs an input at its next frame's turn, as the original ran it at its next frame.
pub const Solo = struct {
    /// CMSYS_SOLO_CLOCK's args, as last reported
    seconds: u32 = 0,
    update_ticks: u32 = 1,
    day_end: bool = true,
    /// the minute begun in the clock update's units: a tick adds `seconds`, a minute has seconds_per_minute *
    /// update_ticks
    units: u64 = 0,
    /// the minute's ticks are sent: its CMMSG_TIME goes before the next turn
    minute_due: bool = false,
    /// paced: the wall time the ticks sent so far stand for, in ms times the timescale; null before the first turn
    sent_at: ?u64 = null,
    /// the turns of the minute begun (those while the clock stands: idle_turns)
    turn: u32 = 0,
    /// where the clock starts in its minute, in units: a loaded game's place when it was saved (CMSYS_CLOCK's
    /// `clock_arg.units`), so that it does not run the saved minute's ticks again; 0 the minute's start
    resume_units: u64 = 0,

    fn minuteUnits(o: *const Solo) u64 {
        return @as(u64, seconds_per_minute) * o.update_ticks;
    }

    /// the ticks of the minute begun not yet sent, at least 1
    fn minuteTicks(o: *const Solo) u64 {
        return std.math.divCeil(u64, o.minuteUnits() - o.units, o.seconds) catch unreachable;
    }

    /// the units a turn ran; a minute's worth makes its CMMSG_TIME due, the rest goes on in the next
    fn addUnits(o: *Solo, n: u64) void {
        o.units += n;
        if (o.units >= o.minuteUnits()) {
            o.units = @min(o.units - o.minuteUnits(), o.minuteUnits() - 1);
            o.minute_due = true;
        }
    }
};

pub const Phase = enum { lobby, upload, send_game, loading, game, stopped };

pub const Output = struct {
    closes: std.ArrayList(Close) = .empty,
    /// the record to broadcast on UDP_PORT
    announce: ?NetHdr = null,
    /// lines, each ending in '\n', without the time the shell puts before them
    trace: std.ArrayList(u8) = .empty,
    sleep_ms: u32 = 0,
    /// the server ends: close every connection and the listener
    stop: bool = false,
};

const Inbound = union(enum) {
    /// a received message, zero after its `len` bytes
    msg: struct { m: Msg, len: u16 },
    lost: Loss,
};

const Queue = std.Deque(Msg);

const Conn = struct {
    flags: Flags = .{},
    id: i32 = 0,
    player: LobbyPlayer = std.mem.zeroes(LobbyPlayer),
    /// the port's: the game's player index of the connection (CMSYS_NET_PLAYER's), from the lobby's end; its
    /// messages in the game are relayed with it as their sender, so that every game knows whose a message is in the
    /// numbers its AI shares the characters by (src/aishared.c, the home machine). A lobby leaver's slot left a gap
    /// that the indexes close
    index: ?u8 = null,
    sync: Msg = .zero,
    inbox: std.Deque(Inbound) = .empty,
    /// received, to be relayed (SRVCLIENT.rxq)
    rxq: Queue = .empty,
    /// to be sent (SRVCLIENT.txq)
    txq: Queue = .empty,
    /// the port's turn order (`Session.relay`): the TURN_DONEs the relay took, the k-th when its game has used
    /// turn k - 1. A message the connection sent after its k-th belongs to turn batch k; batch 0, before its town is
    /// loaded, lies outside the turns
    turns_done: u32 = 0,
    /// the SYNCs of batch 0 the relay took, and the messages received before the start flag not yet taken
    /// (`Session.startOrder`)
    start_syncs: u32 = 0,
    start_queued: usize = 0,
    /// the groups the relay is inside of, and the batch of their outermost GROUP_BEGIN, which the whole group keeps
    group_depth: u32 = 0,
    group_batch: u32 = 0,
    /// the messages of the batches not yet released, in the connection's order
    held: std.Deque(Held) = .empty,
    /// its game sent its CMSYS_PLAYER_LEFT (a quit)
    left: bool = false,
    /// closed in the game without one: the player index whose CMSYS_PLAYER_LEFT the session makes, after the
    /// connection's last messages (`announceLeave`)
    leave_due: ?u8 = null,

    const Held = struct { batch: u32, m: Msg };

    fn deinit(c: *Conn, gpa: Allocator) void {
        c.inbox.deinit(gpa);
        c.rxq.deinit(gpa);
        c.txq.deinit(gpa);
        c.held.deinit(gpa);
    }
};

fn clearQueue(q: anytype) void {
    q.head = 0;
    q.len = 0;
}

/// The port's desync check (docs/lockstep.md): every game sends its state hash of each minute
/// (CMSYS_STATE_HASH, netsum's total), the session compares a minute's once every game's is in. The hashes of a
/// minute come before the sender's TURN_DONE of the minute's first turn, so in a network game a minute is judged
/// once every game has used that turn; a single player's has nothing to differ from.
const Hashes = struct {
    /// the minutes whose hashes are not all in, oldest first
    pending: std.ArrayList(Entry) = .empty,
    /// the first minute of the hashes differing, null while they agree
    apart_since: ?Time = null,
    /// the minutes judged apart since apart_since
    apart_minutes: u32 = 0,
    /// the latest minute judged, apart or not (the host's network overview, shell.zig Overview)
    judged: ?Time = null,
    /// set at the first minute apart and kept: games that agree again can still differ where the hash does not look
    ever_apart: bool = false,

    /// more minutes waiting means a game sends no hashes: the oldest is given up
    const max_pending = 8;

    const Entry = struct {
        when: Time,
        /// by slot
        hash: [conn_count]?u64 = @splat(null),
    };
};

/// The port's resync (docs/network.md): the host asks from its desync box (`resync_request`), every game closes
/// its views and says so (`resync_ready`); then the turns stop after the last one sent and no batch goes, the
/// games get `resync`, and the host uploads its state as at the start (load_size, load_block), which goes to every
/// other game. Each loads it at that point of the stream and says so (`resync_done`), and the turns go on. A host
/// in a fight answers `resync_later`: the turns go on a minute's turns, and it is asked again.
const Resync = struct {
    stage: Stage = .none,
    /// the slots' bits: their views closed
    ready: u32 = 0,
    /// the slots' bits: the host's state loaded
    done: u32 = 0,
    /// closing: the turns stop once this many are sent
    not_before: u32 = 0,

    const Stage = enum { none, closing, standing, upload, fanout, loading };

    /// the turns and the batches wait
    fn stopped(r: Resync) bool {
        return r.stage != .none and r.stage != .closing;
    }
};

/// a minute as the traces write it: "year <y> <hh>:<mm>"
const When = struct {
    t: Time,

    pub fn format(w: When, writer: *std.Io.Writer) std.Io.Writer.Error!void {
        const sign = if (w.t.min < 0) "-" else "";
        try writer.print("year {d} {d:0>2}:{s}{d:0>2}", .{ w.t.year, w.t.hour, sign, @abs(w.t.min) });
    }
};

fn sameMinute(a: Time, b: Time) bool {
    return a.year == b.year and a.hour == b.hour and a.min == b.min;
}

/// srv_Load.sendPos of a connection the game's size has not gone to yet
const not_started = std.math.maxInt(u32);

pub const Session = struct {
    gpa: Allocator,
    conns: [conn_count + 1]Conn = @splat(.{}),
    hdr: NetHdr,
    max_conns: u32,
    timescale: u32,
    paced: bool,
    phase: Phase = .lobby,
    next_id: i32 = 0,
    accepted_since_step: u32 = 0,
    last_announce: ?u64 = null,
    lobby_done: bool = false,
    iteration: u32 = 0,
    traced_wait: [conn_count]u32 = @splat(0),
    traced_game: [conn_count]u32 = @splat(0),
    load: struct {
        size: u32 = 0,
        received: u32 = 0,
        send_pos: [conn_count]u32 = @splat(0),
        buf: ?[]u8 = null,
    } = .{},
    save_flags: u8 = 0,
    /// the host's game is a saved one: a header without the network start (`save.network`)
    saved_game: bool = false,
    clock: Time = std.mem.zeroes(Time),
    ready: bool = false,
    next_clock: u64 = 0,
    speed_tick: u32 = frame.speed_ticks[frame.speed_default],
    minute: Minute = .{},
    /// the turns without a minute since the clock stopped (idleTurn)
    idle_turns: u32 = 0,
    /// a loaded network game's place in its minute when it was saved, in ticks (the host's CMSYS_CLOCK
    /// `clock_arg.units`): the ready gate runs the minute's rest before the next minute; 0 the minute's start
    resume_ticks: u32 = 0,
    /// single player's session (initSolo)
    solo: ?Solo = null,
    /// the port's desync check (`Hashes`)
    hashes: Hashes = .{},
    /// the port's resync (`Resync`)
    resync: Resync = .{},
    /// since when a SYNC barrier waits for a game's sync (apart_sync_ms)
    sync_wait_since: ?u64 = null,
    /// the player index bits the games at the barrier were last told it waits for (tellLate), 0 none
    late_told: u32 = 0,
    /// the port's turn order: the next turn batch to release (`release`); batch 0 is relayed as it comes
    next_batch: u32 = 1,
    /// the turns sent since the game began, the idle ones too: turn n follows batch n - 1 - lookahead
    turns_sent: u32 = 0,
    /// Pace.lookahead, at most frame.lookahead_max_ms' turns
    lookahead: u32 = 0,
    /// the port's: the host's build and game data (its process's, srv_c.zig); a hello with others is refused. null:
    /// none checked (single player, the tests that do not set it)
    version: ?frame.Version = null,
    /// the port's: the game's flags (frame.game_flag), the host's command line's, handed to every machine with its
    /// net player
    game_flags: i32 = 0,
    out: Output = .{},

    /// srv_Main's start on the game's record hdr. The port is hdr.port, the game's (decision 4).
    pub fn init(gpa: Allocator, hdr: NetHdr, clock_pace: Pace) Allocator.Error!Session {
        var s: Session = .{
            .gpa = gpa,
            .hdr = hdr,
            .max_conns = 2,
            .timescale = @max(clock_pace.timescale, 1),
            .paced = clock_pace.paced,
            .lookahead = @min(clock_pace.lookahead, frame.lookaheadTurns(frame.lookahead_max_ms)),
        };
        if (hdr.version == NetHdr.version_new or hdr.version == NetHdr.version_saved) {
            s.hdr.joined = 0;
            s.max_conns = hdr.players;
        }
        try s.trace("start: port {d}, waits for {d} connection(s), header version 0x{x}", .{
            @as(u16, @bitCast(hdr.port)), s.max_conns, @as(u16, @bitCast(hdr.version)),
        });
        try s.trace("the turns: {d} in flight beyond the next", .{s.lookahead});
        return s;
    }

    /// The port's single player (`Solo`): a session for one connection, which the in-process transport accepts at
    /// once. Its clock is LOCKSTEP's, paced and scaled as `clock_pace` says, without turns in flight: its game has no
    /// round trip to cover, and an input runs at its next frame's turn.
    pub fn initSolo(gpa: Allocator, clock_pace: Pace) Allocator.Error!Session {
        var hdr = std.mem.zeroes(NetHdr);
        hdr.type = NetHdr.type_game;
        hdr.version = NetHdr.version_new;
        hdr.size = @sizeOf(NetHdr);
        hdr.players = 1;
        var pace_solo = clock_pace;
        pace_solo.lookahead = 0;
        var s = try init(gpa, hdr, pace_solo);
        s.solo = .{};
        try s.trace("single player: in process, the turns {s}", .{if (s.paced) "paced" else "unpaced"});
        return s;
    }

    pub fn deinit(s: *Session) void {
        for (&s.conns) |*c| c.deinit(s.gpa);
        if (s.load.buf) |b| s.gpa.free(b);
        s.out.closes.deinit(s.gpa);
        s.out.trace.deinit(s.gpa);
        s.hashes.pending.deinit(s.gpa);
    }

    pub fn clearOutput(s: *Session) void {
        s.out.closes.clearRetainingCapacity();
        s.out.trace.clearRetainingCapacity();
        s.out.announce = null;
    }

    // ---- events ---------------------------------------------------------------------------------------------

    /// The slot a connection accepted now takes (srv_Accept): the first free one (slot 0 is the host's), else the
    /// surplus; null: accept none, it waits in the listener's backlog. Only the lobby accepts.
    pub fn acceptSlot(s: *const Session) ?Slot {
        if (s.phase != .lobby) return null;
        for (s.conns[0..conn_count], 0..) |c, i| if (!c.flags.live()) return @intCast(i);
        if (!s.conns[surplus].flags.live()) return surplus;
        return null;
    }

    /// A connection accepted into `slot`, which acceptSlot gave. The shell has carried out the closes of the
    /// last step first: the slot's queues start empty.
    pub fn connect(s: *Session, slot: Slot) void {
        std.debug.assert(s.acceptSlot() == slot);
        const c = &s.conns[slot];
        clearQueue(&c.inbox);
        clearQueue(&c.rxq);
        clearQueue(&c.txq);
        clearQueue(&c.held);
        c.turns_done = 0;
        c.group_depth = 0;
        c.group_batch = 0;
        c.left = false;
        c.leave_due = null;
        s.next_id += 1;
        c.flags = .{ .new = true, .hello = true, .used = true, .host = slot == 0 };
        c.id = s.next_id;
        c.player = std.mem.zeroes(LobbyPlayer);
        c.player.id = c.id;
        if (slot != surplus) s.accepted_since_step += 1;
    }

    /// A message received from `slot`: its `Msg.size` bytes, or only its first `Msg.size_head_len` when
    /// frame.wireLength refused its size (the connection is closed for it).
    pub fn receive(s: *Session, slot: Slot, bytes: []const u8) Allocator.Error!void {
        std.debug.assert(bytes.len >= Msg.size_head_len and bytes.len <= Msg.max_len);
        const c = &s.conns[slot];
        if (!c.flags.used or s.phase == .stopped) return;
        try c.inbox.pushBack(s.gpa, .{ .msg = .{ .m = .fromWire(bytes), .len = @intCast(bytes.len) } });
    }

    /// The connection of `slot` ended: its peer closed it or fell silent, or its socket failed. Taken after what it
    /// received.
    pub fn lose(s: *Session, slot: Slot, why: Loss) Allocator.Error!void {
        const c = &s.conns[slot];
        if (!c.flags.used or s.phase == .stopped) return;
        try c.inbox.pushBack(s.gpa, .{ .lost = why });
    }

    /// The next message to send to `slot`, taken out of its queue.
    pub fn nextSend(s: *Session, slot: Slot) ?Msg {
        return s.conns[slot].txq.popFront();
    }

    /// One iteration of the server's loop at the shell's clock `now` (ms).
    pub fn step(s: *Session, now: u64) Allocator.Error!void {
        defer s.accepted_since_step = 0;
        s.out.sleep_ms = loop_ms;
        while (true) {
            const go_on = switch (s.phase) {
                .lobby => try s.lobbyStep(now),
                .upload => try s.uploadStep(),
                .send_game => try s.sendGameStep(),
                .loading => try s.loadingStep(),
                .game => try s.gameStep(now),
                .stopped => false,
            };
            if (!go_on) return;
        }
    }

    // ---- the phases (srv_Main) --------------------------------------------------------------------------------

    fn lobbyStep(s: *Session, now: u64) Allocator.Error!bool {
        for (s.conns[0..conn_count], 0..) |*c, i| {
            if (!c.flags.closing) continue;
            if (c.flags.host) {
                try s.stop();
                return false;
            }
            try s.close(@intCast(i), true);
        }
        if (s.lobby_done) {
            try s.endLobby();
            return s.phase != .stopped;
        }
        var count: u32 = 0;
        for (s.conns[0..conn_count]) |c| count += @intFromBool(c.flags.live());
        count -|= s.accepted_since_step;
        try s.traceChanges(&s.traced_wait, "wait");
        var done = count == s.max_conns;
        if (done) for (s.conns[0..conn_count]) |c| {
            if (c.flags.live() and !c.flags.joined) done = false;
        };
        if (s.last_announce == null or now -| s.last_announce.? > announce_ms / s.timescale or done) {
            var h = s.hdr;
            h.joined = @truncate(count);
            s.out.announce = h;
            s.last_announce = now;
        }
        try s.receiveAll();
        s.lobby_done = done;
        return false;
    }

    /// After srv_Main's waiting loop: the connections go from the lobby into the game, each gets its net flags and
    /// player index, the host uploads.
    fn endLobby(s: *Session) Allocator.Error!void {
        for (s.conns[0..conn_count]) |*c| {
            if (c.flags.used) {
                c.flags.lobby = false;
                c.flags.game = true;
                c.flags.send_game = true;
            }
        }
        const host = for (s.conns[0..conn_count]) |*c| {
            if (c.flags.host) break c;
        } else {
            // the C shuts down and runs on with its sockets closed
            return s.stop();
        };
        host.flags.loader = true;
        try s.traceConns("all joined, sends the net flags");
        var j: i32 = 0;
        for (s.conns[0..conn_count], 0..) |c, i| {
            if (!c.flags.live()) continue;
            var m = Msg.server(.netflags);
            m.data[0] = if (c.flags.loader) frame.net.host | frame.net.master else frame.net.joined;
            try s.push(@intCast(i), &m);
            m = s.netPlayer(j);
            s.conns[i].index = @intCast(j);
            j += 1;
            try s.push(@intCast(i), &m);
        }
        s.phase = .upload;
        s.iteration = 0;
    }

    fn uploadStep(s: *Session) Allocator.Error!bool {
        const done = !s.anyConn("loader", true);
        try s.receiveAll();
        s.pace();
        if (!done or s.phase == .stopped) return false;
        try s.trace("the host's game is in ({d} bytes)", .{s.load.size});
        try s.readSaveStart();
        s.iteration = 0;
        s.phase = .send_game;
        return true;
    }

    fn sendGameStep(s: *Session) Allocator.Error!bool {
        var done = true;
        for (s.conns[0..conn_count], 0..) |*c, i| {
            if (!c.flags.send_game) continue;
            const pos = &s.load.send_pos[i];
            if (pos.* == not_started) {
                var m = Msg.server(.load_size);
                m.view(frame.LoadSizeMsg).size = s.load.size;
                try s.push(@intCast(i), &m);
                pos.* = 0;
            }
            while (c.flags.send_game and c.txq.len < fanout_ahead) {
                var m = Msg.server(.load_block);
                if (s.load.buf) |b| {
                    if (pos.* < b.len) {
                        const n = @min(frame.block_len, b.len - pos.*);
                        @memcpy(m.data[0..n], b[pos.*..][0..n]);
                    }
                }
                if (!try s.pushOrWait(@intCast(i), &m)) break;
                pos.* +|= frame.block_len;
                if (pos.* >= s.load.size) c.flags.send_game = false;
            }
            done = false;
        }
        try s.receiveAll();
        s.out.sleep_ms = fanout_loop_ms;
        if (!done) return false;
        try s.endSendGame();
        return false;
    }

    fn endSendGame(s: *Session) Allocator.Error!void {
        try s.trace("the game is sent on (header flags 0x{x})", .{s.save_flags});
        if (s.load.buf) |b| s.gpa.free(b);
        s.load.buf = null;
        s.load.size = 0;
        s.load.received = 0;
        if (s.saved_game) return s.startGame();
        for (s.conns[0..conn_count]) |*c| {
            if (c.flags.used) {
                c.flags.loading = true;
            }
        }
        s.phase = .loading;
    }

    fn loadingStep(s: *Session) Allocator.Error!bool {
        const done = !s.anyConn("loading", true);
        try s.receiveAll();
        s.pace();
        if (done) try s.startGame();
        return false;
    }

    fn startGame(s: *Session) Allocator.Error!void {
        try s.traceConns("all loaded, sends the start flag");
        // what came before the flag goes ahead of it, so that a game past the flag has run every other game's
        // messages of before it, and the start's order (`startOrder`) holds back all after it
        for (s.conns[0..conn_count]) |*c| c.start_queued = c.rxq.len;
        try s.relay();
        for (s.conns[0..conn_count], 0..) |*c, i| {
            if (c.flags.used) {
                var m = Msg.server(.netflags);
                m.data[0] = frame.net.started;
                try s.push(@intCast(i), &m);
            }
        }
        s.phase = .game;
    }

    fn gameStep(s: *Session, now: u64) Allocator.Error!bool {
        s.out.sleep_ms = game_loop_ms;
        if (!s.ready) try s.traceChanges(&s.traced_game, "game");
        const partial = s.anyConn("sync", true) and s.anyConn("sync", false);
        if (!partial) {
            s.sync_wait_since = null;
            s.late_told = 0;
        }
        const wait = partial and !try s.syncGivenUp(now);
        if (wait) try s.tellLate(now);
        if (!wait) for (s.conns[0..conn_count], 0..) |*c, i| {
            if (c.flags.live() and c.flags.sync) {
                c.flags.sync = false;
                const m = c.sync;
                try s.push(@intCast(i), &m);
            }
        };
        try s.receiveAll();
        try s.relay();
        // the batches and the turns alternate, turn n right after batch n - lookahead - 1, so that the stream's order
        // follows from the games' messages alone, whatever the timing (the pacing's too)
        while (true) {
            try s.resyncStep();
            try s.release();
            // A barrier whose syncs are all in keeps the clock until its release at the next step, so that it is
            // released before the next turn. One still waiting for a sync does not: a game runs messages only at
            // turns, and the missing sync can be the answer to one, which would wait for a turn the barrier
            // withholds. The C's wall clock stood for any held sync, its games ran messages as they came.
            const complete = s.anyConn("sync", true) and !s.anyConn("sync", false);
            if (complete or !s.turnDue()) break;
            if (s.solo != null) {
                try s.soloTurn(now);
                break;
            }
            const sent = s.turns_sent;
            if (s.paced and s.next_clock > now + s.lead()) {
                break;
            } else if (s.ready) {
                if (s.minute.sent < s.minute.turns) try s.turn() else try s.tick(now);
            } else if (!s.anyConn("sync", true) and !s.anyConn("lobby_ready", false)) {
                try s.startClock(now);
            } else {
                try s.idleTurn(now);
            }
            if (s.turns_sent == sent) break;
        }
        // a minute that waited only for the hash of a connection closed since is complete now
        try s.compareHashes();
        return false;
    }

    /// The port's CMSYS_SYNC_LATE: a partial SYNC barrier that has waited late_sync_ms names the players it waits for
    /// to the games at it, again when they change. It is only shown: the barrier waits for them, and a lost
    /// connection's game leaves (announceLeave)
    fn tellLate(s: *Session, now: u64) Allocator.Error!void {
        const since = s.sync_wait_since orelse return;
        if (now - since < late_sync_ms) return;
        var late: u32 = 0;
        for (s.conns[0..conn_count]) |c| {
            if (!c.flags.live() or c.flags.sync) continue;
            if (c.index) |k| late |= @as(u32, 1) << @intCast(k);
        }
        if (late == s.late_told) return;
        s.late_told = late;
        try s.trace("sync: the barrier waits for the player indexes {x}", .{late});
        for (s.conns[0..conn_count], 0..) |c, i| {
            if (!c.flags.used or !c.flags.game or !c.flags.sync) continue;
            var m = Msg.server(.sys);
            const sys = m.view(frame.SysMsg);
            sys.kind = @backingInt(frame.Sys.sync_late);
            sys.arg[frame.sync_late_arg.indexes] = @bitCast(late);
            try s.push(@intCast(i), &m);
        }
    }

    /// A partial SYNC barrier of games apart that has waited apart_sync_ms: it is released as complete
    fn syncGivenUp(s: *Session, now: u64) Allocator.Error!bool {
        const since = s.sync_wait_since orelse {
            s.sync_wait_since = now;
            return false;
        };
        if (!s.hashes.ever_apart or now - since < apart_sync_ms) return false;
        try s.trace("desync: the games differ, a sync barrier released after {d} ms without every game's sync", .{
            now - since,
        });
        return true;
    }

    /// The next turn may go: every game has its town (its first TURN_DONE), and fewer than lookahead + 1 turns
    /// are in flight, those whose batch before is not released yet (`release`)
    fn turnDue(s: *const Session) bool {
        if (s.resync.stopped()) return false;
        var any = false;
        for (s.conns[0..conn_count]) |c| {
            if (!c.flags.live()) continue;
            if (c.turns_done == 0) return false;
            any = true;
        }
        return any and s.turns_sent < s.next_batch + s.lookahead;
    }

    /// paced, how far ahead of its wall time a turn may go: the lookahead's turns, so that the games hold them
    /// before they need them
    fn lead(s: *const Session) u64 {
        return @as(u64, s.lookahead) * frame.turn_ticks * frame.tick_ms / s.timescale;
    }

    /// The ready gate: every connection's END_ROUND is in and no SYNC barrier waits; the minutes start, the first now.
    /// A loaded game's first comes after the rest of the minute it was saved in, as in the saved game.
    fn startClock(s: *Session, now: u64) Allocator.Error!void {
        s.ready = true;
        try s.traceConns("all ready, the clock starts");
        for (s.conns[0..conn_count]) |*c| c.flags.lobby_ready = false;
        s.next_clock = now;
        s.minute.carry_ms = 0;
        const run = s.resume_ticks;
        s.resume_ticks = 0;
        if (run > 0) {
            s.minute.begin(now, s.speed_tick, s.timescale);
            if (s.minute.skip(run)) {
                try s.trace("the saved minute's rest: {d} ticks in {d} turns", .{ s.minute.ticks, s.minute.turns });
                return s.turn();
            }
            s.minute.carry_ms = 0;
        }
        try s.tick(now);
    }

    /// The port's LOCKSTEP while the clock stands (the start, the day end): a turn of ticks without a minute, so
    /// that every machine moves the same ticks there too (docs/network.md, idle turns). The
    /// first comes once every game has its town (its first TURN_DONE): the loading lies outside the turns.
    fn idleTurn(s: *Session, now: u64) Allocator.Error!void {
        s.turns_sent += 1;
        for (s.conns[0..conn_count], 0..) |c, i| {
            if (c.flags.live()) {
                var m = Msg.server(.sys);
                const sys = m.view(frame.SysMsg);
                sys.kind = @backingInt(frame.Sys.turn);
                sys.arg[frame.turn_arg.ticks] = frame.turn_ticks;
                sys.arg[frame.turn_arg.index] = @intCast(s.idle_turns);
                sys.arg[frame.turn_arg.count] = frame.turn_count_idle;
                sys.arg[frame.turn_arg.lookahead] = @intCast(s.lookahead);
                try s.push(@intCast(i), &m);
            }
        }
        s.idle_turns +%= 1;
        // as a minute's turns: on schedule while on time, one a whole turn late is not caught up
        const ms = frame.turn_ticks * frame.tick_ms / s.timescale;
        s.next_clock = (if (s.next_clock + ms <= now) now else s.next_clock) + ms;
    }

    /// The port's LOCKSTEP: the minute's next turn to every connection. A game runs what came before it once its
    /// clock has used the turns before (netrec.h), so every machine runs an input at the same tick.
    fn turn(s: *Session) Allocator.Error!void {
        s.turns_sent += 1;
        const k = s.minute.sent;
        for (s.conns[0..conn_count], 0..) |c, i| {
            if (c.flags.live()) {
                var m = Msg.server(.sys);
                const sys = m.view(frame.SysMsg);
                sys.kind = @backingInt(frame.Sys.turn);
                sys.arg[frame.turn_arg.ticks] = @intCast(s.minute.turnTicks(k));
                sys.arg[frame.turn_arg.index] = @intCast(k);
                sys.arg[frame.turn_arg.count] = @intCast(s.minute.turns);
                sys.arg[frame.turn_arg.lookahead] = @intCast(s.lookahead);
                try s.push(@intCast(i), &m);
            }
        }
        s.minute.sent += 1;
        s.next_clock = s.minute.due(k);
    }

    /// A game minute: the time to every connection, at the day's end the day end, the first connection the
    /// day's master, and the wait for every connection's END_ROUND.
    fn tick(s: *Session, now: u64) Allocator.Error!void {
        try s.sendMinute(true);
        const minute = s.speed_tick / s.timescale;
        // the day end's minute has a turn without a minute: the day end runs in such turns until the ready gate
        if (!s.ready) {
            s.idle_turns = 0;
            return s.idleTurn(now);
        }
        // everyone waits for the slowest: a lockstep minute that came a whole minute late (a game kept it) is not
        // caught up, it starts now
        s.minute.begin(if (s.next_clock + minute <= now) now else s.next_clock, s.speed_tick, s.timescale);
        try s.turn();
    }

    /// The next minute's time to every connection; at day_end_hour, unless `day_end` is off, the day end (the first
    /// connection the day's master), the clock at the next day's start and the wait for every END_ROUND.
    fn sendMinute(s: *Session, day_end: bool) Allocator.Error!void {
        addMinute(&s.clock);
        for (s.conns[0..conn_count], 0..) |c, i| {
            if (c.flags.live()) {
                var m = Msg.server(.time);
                m.view(Time).* = s.clock;
                try s.push(@intCast(i), &m);
            }
        }
        if (day_end and s.clock.hour >= day_end_hour) {
            var first = true;
            for (s.conns[0..conn_count], 0..) |c, i| {
                if (c.flags.live()) {
                    var m = Msg.server(.sys);
                    m.view(frame.SysMsg).kind = @backingInt(frame.Sys.day_end);
                    m.view(frame.SysMsg).arg[0] = @intFromBool(first);
                    first = false;
                    try s.push(@intCast(i), &m);
                    s.ready = false;
                }
            }
            s.clock.year +%= 1;
            s.clock.hour = day_start_hour;
            s.clock.min = 0;
            s.clock.sec = 0;
        }
    }

    /// Single player's next turn (`Solo`), once its game has used the last: first the due minute's time, then a turn
    /// of the ticks whose wall time has passed, at most a frame's, ending where the running minute does. None while
    /// no tick's time has passed: out.sleep_ms is the wait for it.
    fn soloTurn(s: *Session, now: u64) Allocator.Error!void {
        const o = &s.solo.?;
        if (!s.ready and !s.anyConn("sync", true) and !s.anyConn("lobby_ready", false)) {
            s.ready = true;
            try s.traceConns("all ready, the clock starts");
            for (s.conns[0..conn_count]) |*c| c.flags.lobby_ready = false;
            o.units = 0;
            o.minute_due = false;
            o.turn = 0;
            o.addUnits(o.resume_units);
            o.resume_units = 0;
        }
        var ticks: u64 = 1;
        const scaled = now * s.timescale;
        if (s.paced) {
            const catchup = solo_catchup_ms / frame.tick_ms * frame.tick_ms;
            const sent = o.sent_at orelse scaled;
            const at = if (scaled -| sent > catchup) scaled - catchup else sent;
            o.sent_at = at;
            ticks = @min((scaled -| at) / frame.tick_ms, frame.frame_ticks);
            if (ticks == 0) {
                const rest = frame.tick_ms - (scaled -| at);
                s.out.sleep_ms = @intCast(@max(1, std.math.divCeil(u64, rest, s.timescale) catch unreachable));
                return;
            }
        }
        if (o.minute_due) {
            o.minute_due = false;
            o.turn = 0;
            try s.sendMinute(o.day_end);
        }
        const running = s.ready and o.seconds > 0;
        if (running) ticks = @min(ticks, o.minuteTicks());
        if (o.sent_at) |*at| at.* += ticks * frame.tick_ms;
        s.turns_sent += 1;
        for (s.conns[0..conn_count], 0..) |c, i| {
            if (c.flags.live()) {
                var m = Msg.server(.sys);
                const sys = m.view(frame.SysMsg);
                sys.kind = @backingInt(frame.Sys.turn);
                sys.arg[frame.turn_arg.ticks] = @intCast(ticks);
                sys.arg[frame.turn_arg.index] = @intCast(if (running) o.turn else s.idle_turns);
                sys.arg[frame.turn_arg.count] = if (running) @intCast(o.turn + 1) else frame.turn_count_idle;
                if (running) {
                    sys.arg[frame.turn_arg.units] = @intCast(o.units);
                    sys.arg[frame.turn_arg.seconds] = @intCast(o.seconds);
                }
                try s.push(@intCast(i), &m);
            }
        }
        if (!running) {
            s.idle_turns +%= 1;
            return;
        }
        s.idle_turns = 0;
        o.turn +%= 1;
        o.addUnits(ticks * o.seconds);
    }

    /// CMSYS_NET_PLAYER: the receiver's player index and the game's flags
    fn netPlayer(s: *const Session, index: i32) Msg {
        var m = Msg.server(.sys);
        const sys = m.view(frame.SysMsg);
        sys.kind = @backingInt(frame.Sys.net_player);
        sys.arg[frame.net_player_arg.index] = index;
        sys.arg[frame.net_player_arg.flags] = s.game_flags;
        return m;
    }

    /// After the hello, single player's game goes straight into the game: the start flags of a host that is the
    /// master and has started, and the net player 0.
    fn startSolo(s: *Session, slot: Slot) Allocator.Error!void {
        const c = &s.conns[slot];
        c.flags.lobby = false;
        c.flags.game = true;
        var m = Msg.server(.netflags);
        m.data[0] = frame.net.host | frame.net.master | frame.net.started;
        try s.push(slot, &m);
        m = s.netPlayer(0);
        c.index = 0;
        try s.push(slot, &m);
        s.phase = .game;
        try s.traceConns("single player: the game starts");
    }

    /// Single player's clock set by its game: a CMSYS_CLOCK always, its own CMMSG_TIME when later; whole minutes
    fn setSoloClock(s: *Session, t: Time, always: bool) void {
        var clock = t;
        clock.sec = 0;
        if (always or earlier(s.clock, clock)) s.clock = clock;
    }

    // ---- receiving (srv_Receive, lb.c) ------------------------------------------------------------------------

    fn receiveAll(s: *Session) Allocator.Error!void {
        for (0..conn_count + 1) |i| {
            const c = &s.conns[i];
            while (c.inbox.popFront()) |in| {
                if (s.phase == .stopped) return;
                if (!c.flags.used) break;
                switch (in) {
                    .lost => |why| try s.lost(@intCast(i), why),
                    .msg => |r| {
                        var m = r.m;
                        if (!try s.sizeOk(@intCast(i), &m, r.len)) continue;
                        if (i == surplus) {
                            var refused = Msg.server(.refused);
                            try s.push(surplus, &refused);
                            try s.close(surplus, true);
                        } else try s.dispatch(@intCast(i), &m);
                    },
                }
            }
            clearQueue(&c.inbox);
        }
    }

    /// srv_RecvPacket's size check (b0cd18a0d): a size below the head or beyond the record, or other than the
    /// type's, closes the connection; the size frames the stream, so nothing after it can be read. The C let a
    /// shorter one pass, for its table's longer 0x32; the players size every message with this table's sizes.
    fn sizeOk(s: *Session, slot: Slot, m: *Msg, len: u16) Allocator.Error!bool {
        const why: []const u8 = if (len < Msg.head_len or len != m.size)
            "an impossible"
        else if (frame.messageSize(m, m.size)) |need|
            if (need > Msg.max_len or m.size != need) "a wrong" else return true
        else
            "a wrong";
        try s.trace("closes: the connection of id {d}, its message of type {d} has {s} size {d}", .{
            s.conns[slot].id, m.type, why, m.size,
        });
        try s.close(slot, false);
        return false;
    }

    fn lost(s: *Session, slot: Slot, why: Loss) Allocator.Error!void {
        switch (why) {
            .ended => try s.trace("closes: the connection of id {d}, it ended", .{s.conns[slot].id}),
            .silent => try s.trace("closes: the connection of id {d}, it fell silent", .{s.conns[slot].id}),
            .failed => try s.trace("closes: the connection of id {d}, its socket failed", .{s.conns[slot].id}),
        }
        try s.close(slot, false);
    }

    fn dispatch(s: *Session, slot: Slot, m: *Msg) Allocator.Error!void {
        const c = &s.conns[slot];
        if (c.flags.hello) {
            if (m.kind() == .hello) {
                const h = m.view(frame.HelloMsg);
                h.lobby_id = c.id;
                if (s.version) |v| if (!v.eql(h.version)) return s.refuseVersion(slot, m);
                h.value = if (c.flags.host) frame.hello_host else frame.hello_joined;
                try s.push(slot, m);
            }
            c.flags.hello = false;
            c.flags.lobby = true;
            if (s.solo != null) try s.startSolo(slot);
        } else if (c.flags.lobby) {
            if (m.kind() == .lobby) try s.lobbyCommand(slot, m);
        } else if (c.flags.loader) {
            try s.loadMessage(slot, m);
        } else if (c.flags.send_game) {
            var refused = Msg.server(.refused);
            try s.push(slot, &refused);
        } else if (c.flags.host and s.resyncUpload(m.kind())) {
            try s.resyncBlock(slot, m);
        } else {
            c.flags.loading = false;
            m.sender = c.index orelse slot;
            if (m.kind() == .sys and m.peek(frame.SysMsg).kind == @backingInt(frame.Sys.player_left)) c.left = true;
            try s.pushReceived(slot, m);
        }
    }

    /// The port's: a game whose build or game data differ from the host's would compute apart from it; its hello is
    /// answered with hello_other_version and it is closed.
    fn refuseVersion(s: *Session, slot: Slot, m: *Msg) Allocator.Error!void {
        const h = m.view(frame.HelloMsg);
        const v = s.version.?;
        try s.trace("closes: the connection of id {d}, its build {x:0>16} / data {x:0>16} are not the host's " ++
            "{x:0>16} / {x:0>16}", .{ s.conns[slot].id, h.version.build, h.version.data, v.build, v.data });
        h.value = frame.hello_other_version;
        try s.push(slot, m);
        try s.close(slot, true);
    }

    /// The host's game into whole blocks (srv_Load), the last block's copy filling the last one.
    fn loadMessage(s: *Session, slot: Slot, m: *Msg) Allocator.Error!void {
        const ld = &s.load;
        switch (m.kind()) {
            .load_size => {
                ld.size = m.view(frame.LoadSizeMsg).size;
                ld.received = 0;
                ld.send_pos = @splat(not_started);
                if (ld.buf) |b| s.gpa.free(b);
                ld.buf = null;
                const whole = (std.math.divCeil(u64, ld.size, frame.block_len) catch unreachable) * frame.block_len;
                const b = s.gpa.alloc(u8, std.math.cast(usize, whole) orelse std.math.maxInt(usize)) catch {
                    try s.trace("closes: the connection of id {d}, no memory for its game of {d} bytes", .{
                        s.conns[slot].id, ld.size,
                    });
                    return s.close(slot, false);
                };
                @memset(b, 0);
                ld.buf = b;
            },
            .load_block => {
                const b = if (ld.received < ld.size) ld.buf else null;
                if (b == null) {
                    try s.trace("closes: the connection of id {d}, a load block beyond the game's {d} bytes", .{
                        s.conns[slot].id, ld.size,
                    });
                    return s.close(slot, false);
                }
                @memcpy(b.?[ld.received..][0..frame.block_len], m.data[0..frame.block_len]);
                ld.received += frame.block_len;
            },
            else => {},
        }
        // any other message of the host ends the upload too when no size came yet (both 0)
        if (ld.received >= ld.size) s.conns[slot].flags.loader = false;
    }

    /// lb_ExLobbyServerCommand: the lobby message m of the connection in `slot`, by its kind; another kind does
    /// nothing.
    fn lobbyCommand(s: *Session, slot: Slot, m: *Msg) Allocator.Error!void {
        const c = &s.conns[slot];
        const l = m.view(frame.LobbyMsg);
        const kind: frame.Lobby = @fromBackingInt(l.kind);
        const unknown = switch (kind) {
            .list, .ready, .join, .leave, .changed, .request, .chat => false,
            _ => true,
        };
        if (unknown) return;
        if (c.flags.game or (kind != .join and c.flags.new) or (kind == .join and !c.flags.new))
            return s.refuse(slot, m);
        switch (kind) {
            .list => {
                var list: [frame.lobby_list_len]u32 = @splat(0);
                for (s.conns[0..conn_count]) |o| {
                    if (o.flags.used and o.flags.lobby) {
                        list[0] += 1;
                        list[list[0]] = @bitCast(o.id);
                    }
                }
                l.u.list = list;
                try s.push(slot, m);
            },
            .ready => {
                const st = &l.u.state;
                if (c.id != st.id or @as(u32, @bitCast(st.value)) > 1) return s.refuse(slot, m);
                c.player.ready = st.value;
                c.flags.joined = st.value != 0;
                try s.toLobby(m);
            },
            .join => {
                var n: u32 = 0;
                for (s.conns[0..conn_count]) |o| {
                    if (o.flags.used and o.flags.lobby and !o.flags.new) {
                        n += 1;
                    }
                }
                if (n >= s.max_conns) {
                    try s.refuse(slot, m);
                    return s.close(slot, true);
                }
                const p = &l.u.player;
                p.ready = 0;
                if (s.coatTaken(slot, p.coat)) {
                    // lb_ExPlayerHasJoined marks the slots of the other lobby connections with a coat in 0..7, not
                    // the coats: the new coat is the first slot index not so marked
                    var marked: [conn_count]bool = @splat(false);
                    for (s.conns[0..conn_count], 0..) |o, i| {
                        if (i != slot and o.flags.used and o.flags.lobby and o.player.coat >= 0 and
                            o.player.coat < conn_count) marked[i] = true;
                    }
                    for (marked, 0..) |taken, i| {
                        if (!taken) {
                            p.coat = @intCast(i);
                            break;
                        }
                    }
                }
                c.player = p.*;
                c.flags.new = false;
                try s.toLobby(m);
            },
            .leave => {
                c.flags.closing = true;
                c.flags.new = true;
                l.u.state.id = c.id;
                l.u.state.value = @intFromBool(c.flags.host);
                try s.toLobby(m);
            },
            .changed => {
                const p = &l.u.player;
                if (c.id != p.id) return s.refuse(slot, m);
                if (s.coatTaken(slot, p.coat)) p.coat = c.player.coat;
                p.ready = c.player.ready;
                c.player = p.*;
                try s.toLobby(m);
            },
            .request => {
                const p = &l.u.player;
                // every slot, a closed one too: its id is 0
                for (s.conns[0..conn_count]) |o| {
                    if (o.id == p.id) {
                        p.* = o.player;
                        return s.push(slot, m);
                    }
                }
                try s.refuse(slot, m);
            },
            .chat => {
                const to = l.u.chat.to;
                if (to == 0) return s.toLobby(m);
                for (s.conns[0..conn_count], 0..) |o, i| {
                    if (o.id == to) {
                        try s.push(@intCast(i), m);
                        if (o.id != c.id) try s.push(slot, m);
                        return;
                    }
                }
                try s.refuse(slot, m);
            },
            _ => unreachable,
        }
    }

    /// Whether a connection has the flag `name` set to `value`; connections are the slots with any flag, as the
    /// C's loops count them
    fn anyConn(s: *const Session, comptime name: []const u8, value: bool) bool {
        for (s.conns[0..conn_count]) |c| {
            if (c.flags.live() and @field(c.flags, name) == value) return true;
        }
        return false;
    }

    fn coatTaken(s: *const Session, slot: Slot, coat: i32) bool {
        for (s.conns[0..conn_count], 0..) |o, i| {
            if (i != slot and o.flags.used and o.flags.lobby and o.player.coat == coat) return true;
        }
        return false;
    }

    fn refuse(s: *Session, slot: Slot, m: *Msg) Allocator.Error!void {
        m.type = @backingInt(frame.Type.refused);
        try s.push(slot, m);
    }

    fn toLobby(s: *Session, m: *const Msg) Allocator.Error!void {
        for (0..conn_count) |i| {
            const f = s.conns[i].flags;
            if (f.used and f.lobby) try s.push(@intCast(i), m);
        }
    }

    // ---- the relay (srv_Exec) ---------------------------------------------------------------------------------

    /// Each connection's received messages in order, into their turn batches. A GROUP_BEGIN waits until a GROUP_END
    /// follows it, and holds everything after it: the group goes on whole (cm_CheckGroup's rule on the players'
    /// side).
    ///
    /// The port's turn order: the C relayed each message to every connection as it came, so which player's message
    /// came first in a turn was the network's timing. A message of a connection's turn batch k (sent after its k-th
    /// TURN_DONE, while its game runs turn k) is held until every connection has sent its (k+1)-th, and the batch
    /// goes on by slot, each connection's in its order, right before turn k + lookahead + 1 (`release`): every game
    /// runs it once it has used turn k + lookahead. Without a lookahead the hold costs no time (a game runs a turn's
    /// messages only once it has the next turn); each turn of lookahead delays an input by a turn and keeps a turn
    /// more in the games' hands, so that none waits for its next turn while the TURN_DONEs and the turn are on the
    /// way. Taken at once: the TURN_DONE, which closes the batch, and the messages the server consumes without
    /// relaying them; also every message of batch 0 (the loading, whose waits for an own message poll without
    /// turns).
    fn relay(s: *Session) Allocator.Error!void {
        for (0..conn_count) |i| {
            const c = &s.conns[i];
            const q = &c.rxq;
            while (q.len > 0) {
                if (q.at(0).kind() == .group_begin) {
                    const ended = for (1..q.len) |k| {
                        if (q.at(k).kind() == .group_end) break true;
                    } else false;
                    if (!ended) break;
                }
                if (c.start_queued > 0) {
                    c.start_queued -= 1;
                } else if (s.startOrder(i)) break;
                var t = q.popFront().?;
                const batch = if (c.group_depth > 0) c.group_batch else c.turns_done;
                if (batch == 0 and t.kind() == .sys and t.peek(frame.SysMsg).kind == @backingInt(frame.Sys.sync))
                    c.start_syncs += 1;
                switch (t.kind()) {
                    .group_begin => {
                        if (c.group_depth == 0) c.group_batch = c.turns_done;
                        c.group_depth += 1;
                    },
                    .group_end => c.group_depth -|= 1,
                    else => {},
                }
                if (batch == 0 or consumed(&t)) {
                    if (t.kind() == .sys and t.peek(frame.SysMsg).kind == @backingInt(frame.Sys.turn_done))
                        c.turns_done += 1;
                    try s.relayOne(@intCast(i), &t);
                } else if (c.held.len >= frame.rx_records) {
                    try s.trace("closes: the connection of id {d}, its turn's messages are too many", .{c.id});
                    try s.close(@intCast(i), false);
                    break;
                } else try c.held.pushBack(s.gpa, .{ .batch = batch, .m = t });
            }
            if (!c.flags.used) if (c.leave_due) |index| try s.announceLeave(@intCast(i), index);
        }
    }

    /// The start's order: batch 0 (the start, before the town is loaded) has no turns, and its messages came as the
    /// network's timing had them, so that the ids its creations take differed from run to run. What came before the
    /// start flag (each game's character) goes ahead of the flag, by slot (`startGame`). After it each connection's
    /// batch 0 goes in parts ended by its SYNCs, and its part j waits until every connection before it by slot has
    /// sent its j-th SYNC or its first TURN_DONE: the parts of a barrier go by slot. A game's waits for its own
    /// message there wait for no other game's part, and a game sends nothing at a barrier.
    fn startOrder(s: *const Session, slot: usize) bool {
        const c = &s.conns[slot];
        if ((if (c.group_depth > 0) c.group_batch else c.turns_done) != 0) return false;
        for (s.conns[0..slot]) |e| {
            if (e.flags.live() and e.turns_done == 0 and e.start_syncs <= c.start_syncs) return true;
        }
        return false;
    }

    /// The port's: a closed connection's CMSYS_PLAYER_LEFT, made by the session after the messages it sent, in their
    /// turn batch (the one its game never closed), so that every game takes the departure at the same point, as a
    /// quit's (cm.c: ai_HomesLeft, cm_LeftPlayerId). A group it left unfinished never ends: dropped, as nothing
    /// would relay it.
    fn announceLeave(s: *Session, slot: Slot, index: u8) Allocator.Error!void {
        const c = &s.conns[slot];
        if (c.rxq.len > 0) {
            try s.trace("the lost connection of index {d} left a group unfinished: its {d} message(s) not relayed", .{
                index, c.rxq.len,
            });
            clearQueue(&c.rxq);
        }
        c.leave_due = null;
        var m = Msg.server(.sys);
        m.sender = index;
        const sys = m.view(frame.SysMsg);
        sys.kind = @backingInt(frame.Sys.player_left);
        sys.arg[frame.player_left_arg.char] = frame.player_left_arg.char_lost;
        try s.trace("player index {d} lost in the game: its leave is made", .{index});
        if (c.turns_done == 0) return s.relayOne(slot, &m);
        try c.held.pushBack(s.gpa, .{ .batch = c.turns_done, .m = m });
    }

    /// The turn batches every live connection has closed with its TURN_DONE, each by slot and then in its
    /// connection's order, to every connection, batch k once turn k + lookahead has gone: right before turn
    /// k + lookahead + 1. A closed connection's held messages go with their batch.
    fn release(s: *Session) Allocator.Error!void {
        if (s.resync.stopped()) return;
        var all_done: ?u32 = null;
        for (s.conns[0..conn_count]) |c| {
            if (c.flags.live()) all_done = @min(all_done orelse c.turns_done, c.turns_done);
        }
        const upto = all_done orelse return;
        while (s.next_batch < upto and s.next_batch + s.lookahead <= s.turns_sent) : (s.next_batch += 1) {
            for (0..conn_count) |i| {
                const held = &s.conns[i].held;
                while (held.len > 0 and held.at(0).batch <= s.next_batch) {
                    var t = held.popFront().?.m;
                    try s.relayOne(@intCast(i), &t);
                }
            }
        }
    }

    /// a message the server takes without relaying it, which needs no turn's order: the TURN_DONE, the desync
    /// check's hash, single player's clock
    fn consumed(t: *const Msg) bool {
        if (t.kind() != .sys) return false;
        return switch (@as(frame.Sys, @fromBackingInt(t.peek(frame.SysMsg).kind))) {
            .turn_done, .state_hash, .solo_clock, .resync_request, .resync_ready, .resync_later, .resync_done => true,
            else => false,
        };
    }

    fn relayOne(s: *Session, slot: Slot, t: *Msg) Allocator.Error!void {
        if (t.type >= frame.type_count) {
            return s.trace("drops: type {d} of connection {d}, no handler", .{ t.type, t.sender });
        }
        if (t.kind() == .sys) {
            const c = &s.conns[slot];
            // A connection holds one sync. Games that differ can pair their syncs apart, so that a game's day
            // barrier (cm.c cm_SendDayBarrier, which does not wait) follows its own sync still held; the next
            // replacing it would leave that game waiting for its answer for good. Never in games that agree
            const is_sync = @as(frame.Sys, @fromBackingInt(t.peek(frame.SysMsg).kind)) == .sync;
            if (is_sync and c.flags.used and c.flags.sync and s.hashes.ever_apart) {
                try s.trace("desync: the games differ, connection {d}'s held sync released by its next", .{slot});
                const m = c.sync;
                try s.push(slot, &m);
            }
            s.noteSys(slot, t);
            switch (@as(frame.Sys, @fromBackingInt(t.peek(frame.SysMsg).kind))) {
                .sync => {
                    c.sync = t.*;
                    return;
                },
                .turn_done, .solo_clock => return,
                .state_hash => return s.stateHash(slot, t),
                .resync_request, .resync_ready, .resync_later, .resync_done => {
                    return s.resyncSys(slot, @fromBackingInt(t.peek(frame.SysMsg).kind));
                },
                else => {},
            }
        }
        if (s.solo != null and t.kind() == .time) s.setSoloClock(t.peek(Time).*, false);
        try s.push(slot, t);
        t.idx = frame.unsequenced;
        for (0..conn_count) |j| if (j != slot) try s.push(@intCast(j), t);
    }

    /// The server's share of cm_ExSysMessage: the sender's END_ROUND, SYNC and TURN_DONE, the game speed; single
    /// player's clock and its settings; a loaded network game's place in its minute, before the ready gate.
    fn noteSys(s: *Session, slot: Slot, t: *const Msg) void {
        const c = &s.conns[slot];
        if (!c.flags.used) return;
        const sys = t.peek(frame.SysMsg);
        switch (@as(frame.Sys, @fromBackingInt(sys.kind))) {
            .end_round => c.flags.lobby_ready = true,
            .sync => c.flags.sync = true,
            .speed => {
                const level = std.math.clamp(sys.arg[0], 0, frame.speed_ticks.len - 1);
                s.speed_tick = frame.speed_ticks[@intCast(level)];
            },
            .solo_clock => if (s.solo) |*o| {
                const a = frame.solo_clock_arg;
                o.seconds = @intCast(@max(sys.arg[a.seconds], 0));
                o.update_ticks = @intCast(@max(sys.arg[a.update_ticks], 1));
                o.day_end = sys.arg[a.day_end] != 0;
            },
            .clock => if (s.solo) |*o| {
                s.setSoloClock(std.mem.bytesToValue(Time, t.data[1..][0..@sizeOf(Time)]), true);
                o.resume_units = @intCast(@max(sys.arg[frame.clock_arg.units], 0));
            } else if (!s.ready) {
                s.resume_ticks = @intCast(@max(sys.arg[frame.clock_arg.units], 0));
            },
            else => {},
        }
    }

    // ---- the desync check (the port's) ------------------------------------------------------------------------

    /// A game's state hash of a minute (CMSYS_STATE_HASH), taken and compared once every game's is in.
    fn stateHash(s: *Session, slot: Slot, t: *const Msg) Allocator.Error!void {
        const a = t.peek(frame.SysMsg).arg;
        const when: Time = .{
            .year = a[frame.hash_arg.year],
            .hour = @truncate(@as(u32, @bitCast(a[frame.hash_arg.hour]))),
            .min = a[frame.hash_arg.min],
            .sec = 0,
        };
        const hash = @as(u64, @as(u32, @bitCast(a[frame.hash_arg.high]))) << 32 |
            @as(u32, @bitCast(a[frame.hash_arg.low]));
        const p = &s.hashes.pending;
        const entry = for (p.items) |*e| {
            if (sameMinute(e.when, when)) break e;
        } else blk: {
            if (p.items.len == Hashes.max_pending) {
                const old = p.orderedRemove(0);
                try s.trace("desync: {f} unchecked, a game's hash is missing", .{When{ .t = old.when }});
            }
            try p.append(s.gpa, .{ .when = when });
            break :blk &p.items[p.items.len - 1];
        };
        entry.hash[slot] = hash;
        try s.compareHashes();
    }

    /// The minutes whose hashes are in from every game, oldest first: a later one waits for an earlier one, so
    /// that the verdicts come in the minutes' order.
    fn compareHashes(s: *Session) Allocator.Error!void {
        const p = &s.hashes.pending;
        while (p.items.len > 0) {
            const e = p.items[0];
            for (s.conns[0..conn_count], e.hash) |c, h| {
                if (c.flags.used and c.flags.game and h == null) return;
            }
            _ = p.orderedRemove(0);
            try s.judge(e);
        }
    }

    /// A minute's hashes: a game that left after it sent its own still counts. The first minute they differ in and
    /// the first they agree in again are traced and told every game; the minutes between are counted.
    fn judge(s: *Session, e: Hashes.Entry) Allocator.Error!void {
        var first: ?u64 = null;
        const agree = for (e.hash) |h| {
            const v = h orelse continue;
            if (first) |f| {
                if (v != f) break false;
            } else first = v;
        } else true;
        const h = &s.hashes;
        h.judged = e.when;
        if (agree) {
            const since = h.apart_since orelse return;
            try s.trace("desync: {f} the hashes agree again, after {d} minute(s) apart from {f}", .{
                When{ .t = e.when }, h.apart_minutes, When{ .t = since },
            });
            h.apart_since = null;
            return s.tellDesync(e.when, false);
        }
        h.apart_minutes += 1;
        if (h.apart_since != null) return;
        h.apart_since = e.when;
        h.apart_minutes = 1;
        h.ever_apart = true;
        try s.out.trace.print(s.gpa, "desync: {f} the hashes differ:", .{When{ .t = e.when }});
        for (e.hash, 0..) |x, i| {
            if (x) |v| try s.out.trace.print(s.gpa, " [{d}] {x:0>16}", .{ i, v });
        }
        try s.out.trace.append(s.gpa, '\n');
        try s.tellDesync(e.when, true);
    }

    /// CMSYS_DESYNC to every game
    fn tellDesync(s: *Session, when: Time, apart: bool) Allocator.Error!void {
        for (s.conns[0..conn_count], 0..) |c, i| {
            if (!c.flags.used or !c.flags.game) continue;
            var m = Msg.server(.sys);
            const sys = m.view(frame.SysMsg);
            sys.kind = @backingInt(frame.Sys.desync);
            sys.arg[frame.hash_arg.year] = when.year;
            sys.arg[frame.hash_arg.hour] = when.hour;
            sys.arg[frame.hash_arg.min] = when.min;
            sys.arg[frame.desync_arg.apart] = @intFromBool(apart);
            try s.push(@intCast(i), &m);
        }
    }

    // ---- the resync (the port's) ------------------------------------------------------------------------------

    fn resyncSys(s: *Session, slot: Slot, kind: frame.Sys) Allocator.Error!void {
        const r = &s.resync;
        const c = &s.conns[slot];
        const bit = @as(u32, 1) << @intCast(slot);
        switch (kind) {
            .resync_request => {
                if (!c.flags.host or r.stage != .none) return;
                r.* = .{ .stage = .closing };
                try s.trace("resync: asked by the host, the games close their views", .{});
                try s.tellGames(.resync_close);
            },
            .resync_ready => if (r.stage == .closing) {
                r.ready |= bit;
            },
            .resync_later => if (c.flags.host and r.stage == .standing) {
                r.stage = .closing;
                r.not_before = s.turns_sent + @max(s.minute.turns, 1);
                const turns = r.not_before - s.turns_sent;
                try s.trace("resync: the host is in a fight, asked again after {d} turns", .{turns});
            },
            .resync_done => if (r.stage == .fanout or r.stage == .loading) {
                r.done |= bit;
            },
            else => {},
        }
    }

    /// every game connection's bit is in `bits`
    fn allGames(s: *const Session, bits: u32) bool {
        for (s.conns[0..conn_count], 0..) |c, i| {
            if (c.flags.live() and c.flags.game and bits & (@as(u32, 1) << @intCast(i)) == 0) return false;
        }
        return true;
    }

    fn resyncStep(s: *Session) Allocator.Error!void {
        const r = &s.resync;
        switch (r.stage) {
            .closing => if (s.allGames(r.ready) and s.turns_sent >= r.not_before and s.minuteEnd()) {
                r.stage = .standing;
                const last = s.turns_sent;
                try s.trace("resync: every game is ready, the turns stop at a minute's end, after turn {d}", .{last});
                try s.tellGames(.resync);
            },
            .fanout => try s.resyncFanout(),
            .loading => if (s.allGames(r.done)) {
                r.* = .{};
                try s.trace("resync: every game loaded the host's state, the turns go on", .{});
            },
            else => {},
        }
    }

    /// the clock runs and its minute's turns are all sent: its ticks are all the games run before the stop
    fn minuteEnd(s: *const Session) bool {
        return s.ready and s.minute.sent >= s.minute.turns;
    }

    /// the host's load_size and load_block are its state's upload while the turns wait
    fn resyncUpload(s: *const Session, kind: Type) bool {
        const st = s.resync.stage;
        return (st == .standing or st == .upload) and (kind == .load_size or kind == .load_block);
    }

    fn resyncBlock(s: *Session, slot: Slot, m: *Msg) Allocator.Error!void {
        if (m.kind() == .load_size) s.resync.stage = .upload;
        if (s.resync.stage != .upload) return;
        try s.loadMessage(slot, m);
        if (s.load.buf != null and s.load.received >= s.load.size) {
            try s.trace("resync: the host's state is in ({d} bytes)", .{s.load.size});
            s.resync.stage = .fanout;
        }
    }

    /// the host's state to every other game, a window at a time as at the start (`sendGameStep`)
    fn resyncFanout(s: *Session) Allocator.Error!void {
        const b = s.load.buf orelse return;
        var done = true;
        for (s.conns[0..conn_count], 0..) |*c, i| {
            if (!c.flags.live() or !c.flags.game or c.flags.host) continue;
            const pos = &s.load.send_pos[i];
            if (pos.* == not_started) {
                var m = Msg.server(.load_size);
                m.view(frame.LoadSizeMsg).size = s.load.size;
                try s.push(@intCast(i), &m);
                pos.* = 0;
            }
            while (pos.* < s.load.size and c.txq.len < fanout_ahead) {
                var m = Msg.server(.load_block);
                const n = @min(frame.block_len, b.len - pos.*);
                @memcpy(m.data[0..n], b[pos.*..][0..n]);
                if (!try s.pushOrWait(@intCast(i), &m)) break;
                pos.* += frame.block_len;
            }
            if (pos.* < s.load.size) done = false;
        }
        if (!done) {
            s.out.sleep_ms = fanout_loop_ms;
            return;
        }
        s.gpa.free(b);
        s.load = .{};
        s.resync.stage = .loading;
        try s.trace("resync: the host's state is sent on", .{});
        try s.resyncStep();
    }

    /// a sys message of `kind` from the server to every game
    fn tellGames(s: *Session, kind: frame.Sys) Allocator.Error!void {
        for (s.conns[0..conn_count], 0..) |c, i| {
            if (!c.flags.used or !c.flags.game) continue;
            var m = Msg.server(.sys);
            m.view(frame.SysMsg).kind = @backingInt(kind);
            try s.push(@intCast(i), &m);
        }
    }

    // ---- queues and closing -----------------------------------------------------------------------------------

    /// srv_PushSend: a copy of m, its size the table's, to the send queue of `slot`; a closed slot's is dropped
    /// (the C queues it where nothing sends it). A full queue closes the connection.
    fn push(s: *Session, slot: Slot, m: *const Msg) Allocator.Error!void {
        if (!try s.pushOrWait(slot, m)) {
            try s.trace("closes: the connection of id {d}, its send queue is full", .{s.conns[slot].id});
            try s.close(slot, false);
        }
    }

    /// push, but a full queue is false and changes nothing (the load blocks wait for room, srv_Main).
    fn pushOrWait(s: *Session, slot: Slot, m: *const Msg) Allocator.Error!bool {
        const c = &s.conns[slot];
        if (!c.flags.used) return true;
        if (c.txq.len >= frame.rx_records) return false;
        var copy = m.*;
        copy.size = @intCast(frame.messageSize(&copy, Msg.max_len).?);
        std.debug.assert(copy.size <= Msg.max_len);
        try c.txq.pushBack(s.gpa, copy);
        return true;
    }

    /// srv_PushRecv: m to the receive queue of `slot`, its size the table's; a full queue closes the connection.
    fn pushReceived(s: *Session, slot: Slot, m: *const Msg) Allocator.Error!void {
        const c = &s.conns[slot];
        if (c.rxq.len >= frame.rx_records) {
            try s.trace("closes: the connection of id {d}, its receive queue is full", .{c.id});
            return s.close(slot, false);
        }
        var copy = m.*;
        copy.size = @intCast(frame.messageSize(&copy, Msg.max_len).?);
        try c.rxq.pushBack(s.gpa, copy);
    }

    /// srv_Close. Its received messages stay and are relayed (srv_Exec walks every slot's queue); its send queue
    /// stays for the shell when flushed. The host before its game is in ends the server.
    fn close(s: *Session, slot: Slot, flush: bool) Allocator.Error!void {
        const c = &s.conns[slot];
        if (!c.flags.used) return;
        const was_host_needed = c.flags.host and switch (s.phase) {
            .lobby, .upload => true,
            else => false,
        };
        // a joined player lost without its LEAVE: the others' lobbies drop its record only on a LEAVE (cmlobby.c
        // cm_ExLobby), so it is sent for it; the C sent none and its player stayed in their lobbies
        const unannounced = s.phase == .lobby and c.flags.lobby and !c.flags.new and !c.flags.host;
        if (s.solo == null and (s.phase == .loading or s.phase == .game) and !c.left) c.leave_due = c.index;
        const id = c.id;
        c.flags = .{};
        c.id = 0;
        c.index = null;
        c.player = std.mem.zeroes(LobbyPlayer);
        clearQueue(&c.inbox);
        if (!flush) clearQueue(&c.txq);
        try s.out.closes.append(s.gpa, .{ .slot = slot, .flush = flush });
        if (was_host_needed) return s.stop();
        if (unannounced) {
            var m = Msg.server(.lobby);
            const l = m.view(frame.LobbyMsg);
            l.kind = @backingInt(frame.Lobby.leave);
            l.u.state = .{ .id = id, .value = 0 };
            try s.toLobby(&m);
        }
    }

    fn stop(s: *Session) Allocator.Error!void {
        try s.traceConns("fails, shuts down");
        s.phase = .stopped;
        s.out.stop = true;
    }

    /// the sleep of the upload and loading loops: every pace_every-th iteration, TIMESCALE times shorter
    fn pace(s: *Session) void {
        s.out.sleep_ms = if (s.iteration % pace_every == 0) loop_ms / s.timescale else 0;
        s.iteration +%= 1;
    }

    // ---- the save game's header (srv_ReadSaveStart) -----------------------------------------------------------

    /// The header's flags and clock from the host's game, gzip or plain (zio tells them apart, as vfs_MemOpen).
    /// Without a clock (an older version, not a network save, too short) the clock starts at 0.
    fn readSaveStart(s: *Session) Allocator.Error!void {
        const data = if (s.load.buf) |b| b[0..@min(b.len, s.load.size)] else &.{};
        var mem: MemFile = .{ .data = data };
        const gz = if (data.len == 0) null else zio.Gz.open(s.gpa, mem.file(), .read) catch |err| switch (err) {
            error.OutOfMemory => return error.OutOfMemory,
            else => null,
        };
        const g = gz orelse return s.trace("the host's game cannot be opened", .{});
        defer g.close() catch {};
        const head = readSaveHead(g);
        s.save_flags = head.flags;
        s.saved_game = head.version != 0 and head.flags & save.network == 0;
        if (head.clock) |t| s.clock = t;
        try s.trace("the host's game: version 0x{x}, flags 0x{x}, {s} year {d} {d}:{s}{d:0>2}", .{
            @as(u32, @bitCast(head.version)),
            head.flags,
            if (head.clock != null) "the clock at" else "no clock, starts at",
            s.clock.year,
            s.clock.hour,
            if (s.clock.min < 0) "-" else "",
            @abs(s.clock.min),
        });
    }

    // ---- the trace --------------------------------------------------------------------------------------------

    fn trace(s: *Session, comptime fmt: []const u8, args: anytype) Allocator.Error!void {
        try s.out.trace.print(s.gpa, fmt ++ "\n", args);
    }

    /// srv_TraceConns: the connections' flags
    fn traceConns(s: *Session, what: []const u8) Allocator.Error!void {
        try s.out.trace.print(s.gpa, "{s}:", .{what});
        for (s.conns[0..conn_count], 0..) |c, i| {
            if (c.flags.live()) {
                try s.out.trace.print(s.gpa, " [{d}] id={d} flags=0x{x}", .{ i, c.id, c.flags.bits() });
            }
        }
        try s.out.trace.append(s.gpa, '\n');
    }

    fn traceChanges(s: *Session, traced: *[conn_count]u32, what: []const u8) Allocator.Error!void {
        var changed = false;
        for (traced, s.conns[0..conn_count]) |*t, c| {
            if (t.* != c.flags.bits()) {
                t.* = c.flags.bits();
                changed = true;
            }
        }
        if (changed) try s.traceConns(what);
    }
};

/// a is before b (gm_CompareTime)
fn earlier(a: Time, b: Time) bool {
    if (a.year != b.year) return a.year < b.year;
    if (a.hour != b.hour) return a.hour < b.hour;
    if (a.min != b.min) return a.min < b.min;
    return a.sec < b.sec;
}

/// gm_AddTime (f3gmt.c) of one minute, with the C's int arithmetic and its hour truncated to 16 bits
pub fn addMinute(t: *Time) void {
    t.min +%= @divTrunc(t.sec, minutes_per_hour);
    t.sec = @rem(t.sec, minutes_per_hour);
    t.min +%= 1;
    t.hour = @truncate(@as(u32, @bitCast(@as(i32, t.hour) +% @divTrunc(t.min, minutes_per_hour))));
    t.min = @rem(t.min, minutes_per_hour);
    while (t.hour >= hours_per_day) {
        t.hour -= hours_per_day;
        t.year +%= 1;
    }
}

const SaveStart = struct { version: i32 = 0, flags: u8 = 0, clock: ?Time = null };

/// The header fields up to the clock as ls_WriteSaveHeader wrote them, one after the other.
fn readSaveHead(g: *zio.Gz) SaveStart {
    const H = frame.SaveHead;
    var r: SaveStart = .{};
    var version: [@sizeOf(@FieldType(H, "version"))]u8 = undefined;
    if (!readAll(g, &version)) return r;
    r.version = std.mem.readInt(i32, &version, .little);
    var flags: [@sizeOf(@FieldType(H, "flags"))]u8 = undefined;
    if (!readAll(g, &flags)) return r;
    r.flags = flags[0];
    if (r.version < save.oldest or r.version > save.newest or r.version < save.has_clock) return r;
    var skip: [
        @sizeOf(@FieldType(H, "player")) + @sizeOf(@FieldType(H, "player_words")) +
            @sizeOf(@FieldType(H, "player_byte")) + @sizeOf(@FieldType(H, "players"))
    ]u8 = undefined;
    const players_len: usize = if (r.version >= save.has_players) @sizeOf(@FieldType(H, "players")) else 0;
    if (!readAll(g, skip[0 .. skip.len - @sizeOf(@FieldType(H, "players")) + players_len])) return r;
    var time: [@sizeOf(Time)]u8 = undefined;
    if (!readAll(g, &time)) return r;
    r.clock = std.mem.bytesToValue(Time, &time);
    return r;
}

fn readAll(g: *zio.Gz, buf: []u8) bool {
    var i: usize = 0;
    while (i < buf.len) {
        const n = g.read(buf[i..]) catch return false;
        if (n == 0) return false;
        i += n;
    }
    return true;
}

/// The host's game in memory as a zio file.
const MemFile = struct {
    data: []const u8,

    fn file(m: *MemFile) zio.File {
        return .{ .ptr = m, .vtable = &.{ .readAt = readAt, .write = write, .size = size } };
    }

    fn readAt(ptr: *anyopaque, offset: u32, buf: []u8) error{ReadFailed}!usize {
        const m: *MemFile = @ptrCast(@alignCast(ptr));
        if (offset >= m.data.len) return 0;
        const n = @min(buf.len, m.data.len - offset);
        @memcpy(buf[0..n], m.data[offset..][0..n]);
        return n;
    }

    fn write(_: *anyopaque, _: []const u8) error{WriteFailed}!void {
        return error.WriteFailed;
    }

    fn size(ptr: *anyopaque) error{ReadFailed}!u32 {
        const m: *MemFile = @ptrCast(@alignCast(ptr));
        return @intCast(m.data.len);
    }
};

// ---- tests ------------------------------------------------------------------------------------------------------

const testing = std.testing;
const Type = frame.Type;

/// A session driven as a shell drives it, the clock advanced by the test
const Test = struct {
    s: Session,
    now: u64 = 1000,

    fn init(players: u8) !Test {
        var h = std.mem.zeroes(NetHdr);
        h.type = NetHdr.type_game;
        h.version = NetHdr.version_new;
        h.size = @sizeOf(NetHdr);
        h.players = players;
        return .{ .s = try .init(testing.allocator, h, .{}) };
    }

    fn deinit(t: *Test) void {
        t.s.deinit();
    }

    fn connect(t: *Test) Slot {
        const k = t.s.acceptSlot().?;
        t.s.connect(k);
        return k;
    }

    fn send(t: *Test, slot: Slot, m: Msg) !void {
        var x = m;
        x.size = @intCast(frame.messageSize(&x, Msg.max_len).?);
        try t.s.receive(slot, x.wire());
    }

    fn step(t: *Test) !void {
        t.s.clearOutput();
        t.now += loop_ms;
        try t.s.step(t.now);
    }

    fn next(t: *Test, slot: Slot, ty: Type) !Msg {
        const m = t.s.nextSend(slot) orelse return error.NothingSent;
        if (m.kind() != ty) {
            std.debug.print("slot {d}: {t} sent, {t} expected\n", .{ slot, m.kind(), ty });
            return error.WrongType;
        }
        return m;
    }

    fn nothing(t: *Test, slot: Slot) !void {
        if (t.s.nextSend(slot)) |m| {
            std.debug.print("slot {d}: {t} sent, nothing expected\n", .{ slot, m.kind() });
            return error.Sent;
        }
    }

    /// the next message to `slot` is a CMSYS_TURN
    fn nextTurn(t: *Test, slot: Slot) !frame.SysMsg {
        const m = (try t.next(slot, .sys)).peek(frame.SysMsg).*;
        try testing.expectEqual(@backingInt(frame.Sys.turn), m.kind);
        return m;
    }

    /// the first n connections' TURN_DONE, and a step
    fn turnDone(t: *Test, n: usize) !void {
        for (0..n) |i| try t.send(@intCast(i), sysMsg(.turn_done, 0));
        try t.step();
    }

    fn drain(t: *Test) void {
        for (0..conn_count + 1) |i| while (t.s.nextSend(@intCast(i))) |_| {};
    }

    fn traced(t: *const Test, text: []const u8) bool {
        if (std.mem.indexOf(u8, t.s.out.trace.items, text) != null) return true;
        std.debug.print("not traced: {s}\nthe trace:\n{s}", .{ text, t.s.out.trace.items });
        return false;
    }

    fn closed(t: *const Test, slot: Slot, flush: bool) bool {
        for (t.s.out.closes.items) |c| if (c.slot == slot and c.flush == flush) return true;
        return false;
    }

    /// n connections in the lobby, joined with coat = slot, not ready
    fn lobby(t: *Test, n: usize) !void {
        for (0..n) |_| _ = t.connect();
        for (0..n) |i| try t.send(@intCast(i), hello());
        try t.step();
        for (0..n) |i| try t.send(@intCast(i), joinMsg(t, @intCast(i)));
        try t.step();
        t.drain();
    }

    fn ready(t: *Test, slot: Slot) !void {
        var m = lobbyMsg(.ready);
        m.view(frame.LobbyMsg).u.state = .{ .id = t.s.conns[slot].id, .value = 1 };
        try t.send(slot, m);
    }

    /// The lobby of n connections ready, the net flags sent
    fn started(t: *Test, n: usize) !void {
        try t.lobby(n);
        for (0..n) |i| try t.ready(@intCast(i));
        try t.step();
        try t.step();
        try t.step();
        try testing.expectEqual(Phase.upload, t.s.phase);
    }

    /// The host uploads `game`, every connection gets it, loads it and sends its END_ROUND: the game runs, the
    /// clock not yet, nothing queued
    fn inGame(t: *Test, n: usize, game: []const u8) !void {
        try t.started(n);
        try t.upload(game);
        for (0..100) |_| {
            if (t.s.phase == .loading) break;
            try t.step();
        }
        for (0..n) |i| try t.send(@intCast(i), sysMsg(.end_round, 0));
        try t.step();
        try t.step();
        try testing.expectEqual(Phase.game, t.s.phase);
        // the END_ROUNDs relayed, which mark the connections ready
        try t.step();
        t.drain();
    }

    fn upload(t: *Test, game: []const u8) !void {
        var size = Msg.zero;
        size.type = @backingInt(Type.load_size);
        size.view(frame.LoadSizeMsg).size = @intCast(game.len);
        try t.send(0, size);
        var i: usize = 0;
        while (i < game.len) : (i += frame.block_len) {
            var b = Msg.zero;
            b.type = @backingInt(Type.load_block);
            const n = @min(frame.block_len, game.len - i);
            @memcpy(b.data[0..n], game[i..][0..n]);
            try t.send(0, b);
        }
        try t.step();
    }

    /// The game running with every connection's END_ROUND in: the clock started. LOCKSTEP: with every game's
    /// first TURN_DONE, its town loaded
    fn running(t: *Test, n: usize) !void {
        try t.inGame(n, &saveGame(save.newest, 1, 10, 0));
        for (0..n) |i| try t.send(@intCast(i), sysMsg(.turn_done, 0));
        try t.step();
        try testing.expect(t.s.ready);
        t.drain();
    }
};

fn client(ty: Type) Msg {
    var m = Msg.zero;
    m.type = @backingInt(ty);
    m.idx = 7;
    m.seq = 9;
    return m;
}

fn hello() Msg {
    var m = client(.hello);
    m.view(frame.HelloMsg).magic = frame.hello_magic;
    return m;
}

/// the join of the connection in `slot`, with the slot as its coat
fn joinMsg(t: *const Test, slot: Slot) Msg {
    var m = lobbyMsg(.join);
    m.view(frame.LobbyMsg).u.player.id = t.s.conns[slot].id;
    m.view(frame.LobbyMsg).u.player.coat = @intCast(slot);
    return m;
}

fn lobbyMsg(kind: frame.Lobby) Msg {
    var m = client(.lobby);
    m.view(frame.LobbyMsg).kind = @backingInt(kind);
    return m;
}

fn sysMsg(kind: frame.Sys, arg0: i32) Msg {
    var m = client(.sys);
    m.view(frame.SysMsg).kind = @backingInt(kind);
    m.view(frame.SysMsg).arg[0] = arg0;
    return m;
}

/// A save game's header, as ls_WriteSaveHeader writes it, up to the clock at year 1 `hour`:`min`
fn saveGame(version: i32, year: i32, hour: u16, min: i32) [@sizeOf(frame.SaveHead) - 3]u8 {
    var b: [@sizeOf(frame.SaveHead) - 3]u8 = @splat(0);
    std.mem.writeInt(i32, b[0..4], version, .little);
    b[4] = save.network;
    const time: Time = .{ .year = year, .hour = hour, .min = min, .sec = 0 };
    const at = b.len - @sizeOf(Time);
    @memcpy(b[at..], std.mem.asBytes(&time));
    return b;
}

test "a connection takes the first free slot, the host the first; then the surplus, then none" {
    var t = try Test.init(2);
    defer t.deinit();
    for (0..conn_count) |i| try testing.expectEqual(@as(Slot, @intCast(i)), t.connect());
    try testing.expect(t.s.conns[0].flags.host and !t.s.conns[1].flags.host);
    try testing.expectEqual(1, t.s.conns[0].id);
    try testing.expectEqual(conn_count, t.s.conns[conn_count - 1].id);
    try testing.expectEqual(surplus, t.connect());
    try testing.expectEqual(null, t.s.acceptSlot());
}

test "the surplus connection's first message gets a clean refusal, then it is closed" {
    var t = try Test.init(2);
    defer t.deinit();
    for (0..conn_count) |_| _ = t.connect();
    try testing.expectEqual(surplus, t.connect());
    try t.send(surplus, hello());
    try t.step();
    try testing.expect(t.closed(surplus, true));
    const m = try t.next(surplus, .refused);
    try testing.expectEqual(frame.sender_server, m.sender);
    try testing.expectEqual(frame.unsequenced, m.idx);
    try testing.expect(std.mem.allEqual(u8, &m.data, 0));
    try testing.expectEqual(surplus, t.s.acceptSlot());
}

test "the hello is answered with the connection's id, host or joined; any first message enters the lobby" {
    var t = try Test.init(2);
    defer t.deinit();
    _ = t.connect();
    _ = t.connect();
    try t.send(0, hello());
    try t.send(1, client(.chat));
    try t.step();
    const m = try t.next(0, .hello);
    try testing.expectEqual(1, m.peek(frame.HelloMsg).lobby_id);
    try testing.expectEqual(frame.hello_host, m.peek(frame.HelloMsg).value);
    try testing.expectEqual(frame.hello_magic, m.peek(frame.HelloMsg).magic);
    try testing.expectEqual(7, m.idx);
    try t.nothing(1);
    try testing.expect(t.s.conns[1].flags.lobby and !t.s.conns[1].flags.hello);
    _ = t.connect();
    try t.send(2, hello());
    try t.step();
    try testing.expectEqual(frame.hello_joined, (try t.next(2, .hello)).peek(frame.HelloMsg).value);
}

test "the hello of another build or other game data than the host's is answered as such and closed" {
    var t = try Test.init(3);
    defer t.deinit();
    const host: frame.Version = .{ .build = 0x1111, .data = 0x2222 };
    t.s.version = host;
    for (0..3) |_| _ = t.connect();
    for ([_]frame.Version{ host, .{ .build = 0x1112, .data = 0x2222 }, .{ .build = 0x1111, .data = 0 } }, 0..) |v, i| {
        var m = hello();
        m.view(frame.HelloMsg).version = v;
        try t.send(@intCast(i), m);
    }
    try t.step();
    const ok = (try t.next(0, .hello)).peek(frame.HelloMsg);
    try testing.expectEqual(frame.hello_host, ok.value);
    try testing.expect(ok.version.eql(host));
    try testing.expect(t.s.conns[0].flags.lobby);
    for ([_]Slot{ 1, 2 }) |k| {
        try testing.expectEqual(frame.hello_other_version, (try t.next(k, .hello)).peek(frame.HelloMsg).value);
        try testing.expect(t.closed(k, true));
        try testing.expect(!t.s.conns[k].flags.used);
    }
    try testing.expect(t.traced("closes: the connection of id 2, its build 0000000000001112 / data " ++
        "0000000000002222 are not the host's 0000000000001111 / 0000000000002222"));
    try testing.expectEqual(Phase.lobby, t.s.phase);
}

test "lobby kind 0: the ids of the lobby back to the asker, refused before its join" {
    var t = try Test.init(3);
    defer t.deinit();
    try t.lobby(2);
    _ = t.connect();
    try t.send(2, hello());
    try t.step();
    t.drain();
    try t.send(2, lobbyMsg(.list));
    try t.send(1, lobbyMsg(.list));
    try t.step();
    try testing.expectEqual(lobbyMsg(.list).data, (try t.next(2, .refused)).data);
    const l = (try t.next(1, .lobby)).peek(frame.LobbyMsg).u.list;
    try testing.expectEqualSlices(u32, &.{ 3, 1, 2, 3, 0, 0, 0, 0, 0 }, &l);
    try t.nothing(0);
}

test "lobby kind 1: the ready flag of the sender's own id, 0 or 1, to the whole lobby" {
    var t = try Test.init(2);
    defer t.deinit();
    try t.lobby(2);
    var m = lobbyMsg(.ready);
    m.view(frame.LobbyMsg).u.state = .{ .id = 2, .value = 1 };
    try t.send(0, m); // another's id
    m.view(frame.LobbyMsg).u.state = .{ .id = 1, .value = 2 };
    try t.send(0, m);
    try t.step();
    _ = try t.next(0, .refused);
    _ = try t.next(0, .refused);
    try t.nothing(1);
    try t.ready(0);
    try t.step();
    try testing.expect(t.s.conns[0].flags.joined);
    try testing.expectEqual(1, t.s.conns[0].player.ready);
    _ = try t.next(0, .lobby);
    _ = try t.next(1, .lobby);
    m.view(frame.LobbyMsg).u.state = .{ .id = 1, .value = 0 };
    try t.send(0, m);
    try t.step();
    try testing.expect(!t.s.conns[0].flags.joined);
}

test "lobby kind 2: a join once, refused and closed in a full lobby, its ready flag cleared" {
    var t = try Test.init(2);
    defer t.deinit();
    try t.lobby(2);
    var m = lobbyMsg(.join);
    m.view(frame.LobbyMsg).u.player.id = 1;
    try t.send(0, m);
    _ = t.connect();
    try t.send(2, hello());
    try t.step();
    _ = try t.next(0, .refused);
    t.drain();
    m.view(frame.LobbyMsg).u.player.ready = 1;
    m.view(frame.LobbyMsg).u.player.coat = 7;
    try t.send(2, m);
    try t.step();
    _ = try t.next(2, .refused);
    try testing.expect(t.closed(2, true));
    try t.nothing(0);

    var u = try Test.init(3);
    defer u.deinit();
    try u.lobby(2);
    _ = u.connect();
    try u.send(2, hello());
    try u.step();
    u.drain();
    try u.send(2, m);
    try u.step();
    for (0..3) |i| {
        const p = (try u.next(@intCast(i), .lobby)).peek(frame.LobbyMsg).u.player;
        try testing.expectEqual(0, p.ready);
        try testing.expectEqual(7, p.coat);
    }
    try testing.expect(!u.s.conns[2].flags.new);
    try testing.expectEqual(7, u.s.conns[2].player.coat);
}

test "lobby kind 2: a coat another has becomes the first slot whose connection has no coat 0..7" {
    var t = try Test.init(3);
    defer t.deinit();
    try t.lobby(2);
    t.s.conns[0].player.coat = 5;
    t.s.conns[1].player.coat = 0;
    _ = t.connect();
    try t.send(2, hello());
    try t.step();
    t.drain();
    var m = lobbyMsg(.join);
    m.view(frame.LobbyMsg).u.player.coat = 5;
    try t.send(2, m);
    try t.step();
    // the coats 0 and 5 are taken; the C's marks are slots 0 and 1, so slot 2's index, not coat 1
    try testing.expectEqual(2, t.s.conns[2].player.coat);
}

test "lobby kind 3: a leaver goes to the lobby with its id, is closed at the next step; the host's ends it" {
    var t = try Test.init(3);
    defer t.deinit();
    try t.lobby(3);
    try t.send(2, lobbyMsg(.leave));
    try t.step();
    for (0..3) |i| {
        const st = (try t.next(@intCast(i), .lobby)).peek(frame.LobbyMsg).u.state;
        try testing.expectEqual(3, st.id);
        try testing.expectEqual(0, st.value);
    }
    try testing.expect(t.s.conns[2].flags.closing);
    try t.step();
    try testing.expect(t.closed(2, true));
    try testing.expect(!t.s.conns[2].flags.live());
    try t.send(0, lobbyMsg(.leave));
    try t.step();
    try testing.expectEqual(1, (try t.next(1, .lobby)).peek(frame.LobbyMsg).u.state.value);
    try testing.expectEqual(Phase.lobby, t.s.phase);
    try t.step();
    try testing.expect(t.s.out.stop);
    try testing.expectEqual(Phase.stopped, t.s.phase);
}

test "lobby: a joined player lost without its LEAVE gets one made for it; one that left or never joined none" {
    var t = try Test.init(4);
    defer t.deinit();
    try t.lobby(3);
    try t.s.lose(2, .ended);
    try t.step();
    try testing.expect(t.closed(2, false));
    for (0..2) |i| {
        const m = try t.next(@intCast(i), .lobby);
        try testing.expectEqual(frame.sender_server, m.sender);
        try testing.expectEqual(frame.unsequenced, m.idx);
        const l = m.peek(frame.LobbyMsg);
        try testing.expectEqual(@backingInt(frame.Lobby.leave), l.kind);
        try testing.expectEqual(3, l.u.state.id);
        try testing.expectEqual(0, l.u.state.value);
        try t.nothing(@intCast(i));
    }
    // a player that sent its LEAVE: that one only
    try t.send(1, lobbyMsg(.leave));
    try t.step();
    t.drain();
    try t.step();
    try testing.expect(t.closed(1, true));
    try t.nothing(0);
    // a connection that has not joined is in nobody's lobby
    const k = t.connect();
    try t.send(k, hello());
    try t.step();
    t.drain();
    try t.s.lose(k, .failed);
    try t.step();
    try testing.expect(t.closed(k, false));
    try t.nothing(0);
}

test "lobby kind 4: a change of the sender's own record, a taken coat and the ready flag kept" {
    var t = try Test.init(2);
    defer t.deinit();
    try t.lobby(2);
    try t.ready(0);
    try t.step();
    t.drain();
    var m = lobbyMsg(.changed);
    m.view(frame.LobbyMsg).u.player.id = 2;
    try t.send(0, m);
    try t.step();
    _ = try t.next(0, .refused);
    m.view(frame.LobbyMsg).u.player = .{
        .id = 1,
        .ready = 0,
        .pad08 = @splat(0),
        .status = 0,
        .job = 3,
        .coat = 1,
        .sex = 1,
        .faith = 0,
        .first_name = @splat(0),
        .family_name = @splat(0),
        .reserved = 0,
        .talents = @splat(0),
        .pad3b = @splat(0),
    };
    try t.send(0, m);
    try t.step();
    const p = (try t.next(1, .lobby)).peek(frame.LobbyMsg).u.player;
    try testing.expectEqual(0, p.coat);
    try testing.expectEqual(1, p.ready);
    try testing.expectEqual(3, t.s.conns[0].player.job);
}

test "lobby kind 5: the record of the id asked for, refused for an unknown one" {
    var t = try Test.init(2);
    defer t.deinit();
    try t.lobby(2);
    var m = lobbyMsg(.request);
    m.view(frame.LobbyMsg).u.player.id = 2;
    try t.send(0, m);
    m.view(frame.LobbyMsg).u.player.id = 9;
    try t.send(0, m);
    try t.step();
    try testing.expectEqual(1, (try t.next(0, .lobby)).peek(frame.LobbyMsg).u.player.coat);
    _ = try t.next(0, .refused);
    try t.nothing(1);
}

test "lobby kind 6: a chat to one id and back to the sender, to the lobby for 0, refused for an unknown id" {
    var t = try Test.init(3);
    defer t.deinit();
    try t.lobby(3);
    var m = lobbyMsg(.chat);
    m.view(frame.LobbyMsg).u.chat.to = 2;
    try t.send(0, m);
    try t.step();
    _ = try t.next(1, .lobby);
    _ = try t.next(0, .lobby);
    try t.nothing(2);
    m.view(frame.LobbyMsg).u.chat.to = 0;
    try t.send(0, m);
    m.view(frame.LobbyMsg).u.chat.to = 9;
    try t.send(0, m);
    try t.step();
    for (0..3) |i| _ = try t.next(@intCast(i), .lobby);
    _ = try t.next(0, .refused);
}

test "lobby: another kind, and another type than the lobby's, do nothing" {
    var t = try Test.init(2);
    defer t.deinit();
    try t.lobby(2);
    var m = lobbyMsg(.chat);
    m.view(frame.LobbyMsg).kind = 7;
    try t.send(0, m);
    try t.send(0, client(.chat));
    try t.step();
    try t.nothing(0);
    try t.nothing(1);
}

test "the start: all the game's connections in and joined, the announcement every 3 s and then" {
    var t = try Test.init(2);
    defer t.deinit();
    try t.step();
    try testing.expectEqual(0, t.s.out.announce.?.joined);
    try t.step();
    try testing.expectEqual(null, t.s.out.announce);
    try t.lobby(2);
    try t.ready(0);
    try t.step();
    t.now += announce_ms;
    try t.step();
    try testing.expectEqual(2, t.s.out.announce.?.joined);
    try testing.expect(!t.s.lobby_done);
    // a connection accepted in this iteration is not counted yet (the C counts before srv_Accept)
    try t.ready(1);
    try t.step();
    _ = t.connect();
    t.now += announce_ms;
    try t.step();
    try testing.expectEqual(2, t.s.out.announce.?.joined);
    try testing.expect(!t.s.lobby_done);
    try t.send(2, hello());
    try t.send(2, lobbyMsg(.join));
    try t.step();
    try testing.expect(t.closed(2, true));
    try t.step();
    try testing.expectEqual(2, t.s.out.announce.?.joined);
    try testing.expect(t.s.lobby_done);
    try t.step();
    try testing.expectEqual(Phase.upload, t.s.phase);
    try testing.expect(t.traced("all joined, sends the net flags"));
    try testing.expectEqual(null, t.s.acceptSlot());
}

test "at the lobby's end the net flags: host and master to the host, joined to the others, the players numbered" {
    var t = try Test.init(3);
    defer t.deinit();
    // the host's flags, every machine's
    t.s.game_flags = frame.game_flag.test_setups;
    try t.lobby(3);
    for (0..3) |i| try t.ready(@intCast(i));
    try t.step();
    try t.step();
    try testing.expect(t.s.lobby_done);
    t.drain();
    try t.step();
    for (0..3) |i| {
        const flags = (try t.next(@intCast(i), .netflags)).data[0];
        try testing.expectEqual(if (i == 0) frame.net.host | frame.net.master else frame.net.joined, flags);
        const p = try t.next(@intCast(i), .sys);
        try testing.expectEqual(@backingInt(frame.Sys.net_player), p.peek(frame.SysMsg).kind);
        try testing.expectEqual(@as(i32, @intCast(i)), p.peek(frame.SysMsg).arg[frame.net_player_arg.index]);
        try testing.expectEqual(frame.game_flag.test_setups, p.peek(frame.SysMsg).arg[frame.net_player_arg.flags]);
        try testing.expectEqual(frame.sender_server, p.sender);
    }
    try testing.expect(t.s.conns[0].flags.loader and t.s.conns[1].flags.send_game);
}

test "the player indexes close the gap of a lobby leaver's slot, in the order of the slots" {
    // a game of two: a third connected, the second left, then the third joined, so slots 0 and 2 play
    var t = try Test.init(2);
    defer t.deinit();
    for (0..3) |_| _ = t.connect();
    for (0..3) |i| try t.send(@intCast(i), hello());
    try t.step();
    for ([_]Slot{ 0, 1 }) |i| try t.send(i, joinMsg(&t, i));
    try t.step();
    try t.send(1, lobbyMsg(.leave));
    try t.step();
    try t.step();
    try testing.expect(!t.s.conns[1].flags.live());
    try t.send(2, joinMsg(&t, 2));
    try t.step();
    t.drain();
    for ([_]Slot{ 0, 2 }) |i| try t.ready(i);
    for (0..2) |_| try t.step();
    t.drain();
    try t.step();
    try testing.expectEqual(Phase.upload, t.s.phase);
    for ([_]Slot{ 0, 2 }, 0..) |i, k| {
        _ = try t.next(i, .netflags);
        const p = try t.next(i, .sys);
        try testing.expectEqual(@as(i32, @intCast(k)), p.peek(frame.SysMsg).arg[frame.net_player_arg.index]);
        try testing.expectEqual(@as(?u8, @intCast(k)), t.s.conns[i].index);
    }
    try testing.expectEqual(null, t.s.conns[1].index);
}

test "the upload: whole blocks, a block beyond the game's size closes the host and ends the server" {
    var t = try Test.init(2);
    defer t.deinit();
    try t.started(2);
    const game = saveGame(save.newest, 3, 10, 0);
    try t.upload(&game);
    try testing.expect(!t.s.conns[0].flags.loader);
    try testing.expectEqual(frame.block_len, t.s.load.buf.?.len);
    try testing.expectEqualSlices(u8, &game, t.s.load.buf.?[0..game.len]);
    var b = Msg.zero;
    b.type = @backingInt(Type.load_block);
    t.s.conns[0].flags.loader = true;
    try t.send(0, b);
    try t.step();
    try testing.expect(t.traced("a load block beyond the game's"));
    try testing.expect(t.s.out.stop);
}

test "the upload: a message of the host before the game's size ends it with an empty game" {
    var t = try Test.init(2);
    defer t.deinit();
    try t.started(2);
    try t.send(0, client(.chat));
    try t.step();
    try testing.expect(!t.s.conns[0].flags.loader);
    try t.step();
    try testing.expect(t.traced("the host's game cannot be opened"));
    try testing.expectEqual(Phase.send_game, t.s.phase);
}

test "the header's clock, from a plain and a gzip game; none before its version" {
    var t = try Test.init(2);
    defer t.deinit();
    try t.started(2);
    try t.upload(&saveGame(save.newest, 3, 10, 30));
    try t.step();
    try testing.expectEqual(Time{ .year = 3, .hour = 10, .min = 30, .sec = 0 }, t.s.clock);
    try testing.expect(t.traced("the clock at year 3 10:30"));

    var g = try Test.init(2);
    defer g.deinit();
    try g.started(2);
    var gz: GzFile = .{};
    defer gz.data.deinit(testing.allocator);
    const w = try zio.Gz.open(testing.allocator, gz.file(), .write);
    try w.write(&saveGame(save.has_players, 4, 7, 5));
    try w.close();
    try g.upload(gz.data.items);
    try g.step();
    try testing.expectEqual(Time{ .year = 4, .hour = 7, .min = 5, .sec = 0 }, g.s.clock);

    // before has_players the header has no player count before the clock
    var p = try Test.init(2);
    defer p.deinit();
    try p.started(2);
    const full = saveGame(save.has_clock, 5, 8, 6);
    const players_at = full.len - @sizeOf(Time) - 1;
    try p.upload(full[0..players_at] ++ full[players_at + 1 ..]);
    try p.step();
    try testing.expectEqual(Time{ .year = 5, .hour = 8, .min = 6, .sec = 0 }, p.s.clock);

    var o = try Test.init(2);
    defer o.deinit();
    try o.started(2);
    try o.upload(&saveGame(save.has_clock - 1, 4, 7, 5));
    try o.step();
    try testing.expectEqual(std.mem.zeroes(Time), o.s.clock);
    try testing.expect(o.traced("no clock, starts at year 0 0:00"));
}

test "the fan-out: the size, then blocks to every connection, the host too, fanout_ahead queued; a message refused" {
    var t = try Test.init(2);
    defer t.deinit();
    try t.started(2);
    t.drain();
    // the size and fanout_ahead - 1 blocks in the first step, the rest as the queues empty
    var game: [(fanout_ahead + 1) * frame.block_len + 1]u8 = undefined;
    for (&game, 0..) |*b, i| b.* = @truncate(i *% 7 +% i / frame.block_len);
    game[0 .. @sizeOf(frame.SaveHead) - 3].* = saveGame(save.newest, 3, 10, 0);
    const blocks = (game.len + frame.block_len - 1) / frame.block_len;
    try t.upload(&game);
    try t.step();
    try testing.expectEqual(Phase.send_game, t.s.phase);
    var got: [2][blocks * frame.block_len]u8 = undefined;
    var n: [2]usize = @splat(0);
    for (0..2) |i| {
        try testing.expectEqual(game.len, (try t.next(@intCast(i), .load_size)).peek(frame.LoadSizeMsg).size);
        try testing.expectEqual(fanout_ahead - 1, t.s.conns[i].txq.len);
    }
    // the host's queue taken, player 1's not: the host's is filled again, player 1's by one block, behind which its
    // message is refused
    while (t.s.nextSend(0)) |m| : (n[0] += 1) {
        try testing.expectEqual(Type.load_block, m.kind());
        @memcpy(got[0][n[0] * frame.block_len ..][0..frame.block_len], m.data[0..frame.block_len]);
    }
    try t.send(1, client(.chat));
    try t.step();
    try testing.expectEqual(blocks - n[0], t.s.conns[0].txq.len);
    try testing.expectEqual(fanout_ahead + 1, t.s.conns[1].txq.len);
    try testing.expectEqual(Phase.send_game, t.s.phase);
    for (0..2) |i| while (t.s.nextSend(@intCast(i))) |m| {
        if (m.kind() == .refused) {
            try testing.expectEqual(1, i);
            try testing.expectEqual(fanout_ahead, n[i]);
            try testing.expectEqual(frame.unsequenced, m.idx);
            continue;
        }
        try testing.expectEqual(Type.load_block, m.kind());
        @memcpy(got[i][n[i] * frame.block_len ..][0..frame.block_len], m.data[0..frame.block_len]);
        n[i] += 1;
    };
    try testing.expectEqual(blocks, n[0]);
    try testing.expectEqual(fanout_ahead, n[1]);
    try testing.expectEqual(fanout_loop_ms, t.s.out.sleep_ms);
    try t.step();
    try testing.expectEqual(Phase.send_game, t.s.phase);
    while (t.s.nextSend(1)) |m| : (n[1] += 1) {
        @memcpy(got[1][n[1] * frame.block_len ..][0..frame.block_len], m.data[0..frame.block_len]);
    }
    try testing.expectEqual(blocks, n[1]);
    for (got) |g| {
        try testing.expectEqualSlices(u8, &game, g[0..game.len]);
        try testing.expect(std.mem.allEqual(u8, g[game.len..], 0));
    }
    try t.step();
    try testing.expectEqual(Phase.loading, t.s.phase);
    try testing.expect(t.s.conns[0].flags.loading and t.s.conns[1].flags.loading);
}

test "the fan-out of a game with no size: a zero block to every connection" {
    var t = try Test.init(2);
    defer t.deinit();
    try t.started(2);
    t.drain();
    // a message of the host before its game's size ends the upload with no game
    try t.send(0, client(.chat));
    try t.step();
    try t.step();
    try testing.expectEqual(Phase.send_game, t.s.phase);
    for (0..2) |i| {
        const b = try t.next(@intCast(i), .load_block);
        try testing.expect(std.mem.allEqual(u8, b.data[0..frame.block_len], 0));
        try t.nothing(@intCast(i));
    }
    try t.step();
    try testing.expectEqual(Phase.loading, t.s.phase);
}

test "a saved game (no network start in its header) is sent on, the start flag behind it, not waited for" {
    var t = try Test.init(2);
    defer t.deinit();
    try t.started(2);
    t.drain();
    var game: [frame.block_len]u8 = @splat(0);
    game[0 .. @sizeOf(frame.SaveHead) - 3].* = saveGame(save.newest, 3, 10, 0);
    game[4] = 5;
    try t.upload(&game);
    for (0..3) |_| try t.step();
    try testing.expectEqual(Phase.game, t.s.phase);
    try testing.expectEqual(Time{ .year = 3, .hour = 10, .min = 0, .sec = 0 }, t.s.clock);
    for (0..2) |i| {
        try testing.expectEqual(frame.block_len, (try t.next(@intCast(i), .load_size)).peek(frame.LoadSizeMsg).size);
        try testing.expectEqualSlices(u8, &game, (try t.next(@intCast(i), .load_block)).data[0..frame.block_len]);
        try testing.expectEqual(frame.net.started, (try t.next(@intCast(i), .netflags)).data[0]);
    }
}

test "loading: the start flag once every connection sent a message, which goes ahead of the flag" {
    var t = try Test.init(2);
    defer t.deinit();
    try t.started(2);
    try t.upload(&saveGame(save.newest, 3, 10, 0));
    for (0..4) |_| try t.step();
    try testing.expectEqual(Phase.loading, t.s.phase);
    t.drain();
    try t.send(0, client(.chat));
    try t.step();
    try t.step();
    try testing.expectEqual(Phase.loading, t.s.phase);
    try t.send(1, client(.chat));
    try t.step();
    try t.step();
    try testing.expectEqual(Phase.game, t.s.phase);
    _ = try t.next(0, .chat);
    _ = try t.next(0, .chat);
    _ = try t.next(0, .netflags);
}

test "LOCKSTEP (UNPACED): a turn once every connection's TURN_DONE is in, at the step's end; none is relayed" {
    var t = try Test.init(2);
    defer t.deinit();
    t.s.paced = false;
    try t.running(2);
    t.now += 10 * frame.speed_ticks[0];
    try t.step();
    try t.nothing(0);
    try testing.expectEqual(game_loop_ms, t.s.out.sleep_ms);
    try t.send(0, sysMsg(.turn_done, 0));
    try t.step();
    try t.nothing(0);
    try t.nothing(1);
    try t.send(1, client(.chat));
    try t.send(1, sysMsg(.turn_done, 0));
    try t.step();
    _ = try t.next(0, .chat);
    try testing.expectEqual(1, (try t.nextTurn(0)).arg[frame.turn_arg.index]);
    try t.nothing(0);
    _ = try t.next(1, .chat);
    _ = try t.nextTurn(1);
    try t.nothing(1);
    try t.step();
    try t.nothing(0);
}

test "LOCKSTEP (UNPACED): a minute's ticks spread over its turns, the remainder carried; then the next minute" {
    var t = try Test.init(2);
    defer t.deinit();
    t.s.paced = false;
    try t.running(2);
    // relayed with its turn's batch, before the second turn; it sets the next minute's length
    try t.send(1, sysMsg(.speed, 0));
    // 770 ms at the default speed: 55 ticks in 28 turns
    for ([_]u32{ 55, 82, 83 }, [_]u32{ 28, 41, 42 }, 0..) |ticks, turns, minute| {
        try testing.expectEqual(turns, t.s.minute.turns);
        var sum = t.s.minute.turnTicks(0);
        for (1..turns) |k| {
            try t.turnDone(2);
            if (minute == 0 and k == 1) _ = try t.next(0, .sys);
            const turn = try t.nextTurn(0);
            try testing.expectEqual(@as(i32, @intCast(k)), turn.arg[frame.turn_arg.index]);
            try testing.expectEqual(@as(i32, @intCast(turns)), turn.arg[frame.turn_arg.count]);
            const n: u32 = @intCast(turn.arg[frame.turn_arg.ticks]);
            try testing.expect(n == ticks / turns or n == ticks / turns + 1);
            sum += n;
        }
        try testing.expectEqual(ticks, sum);
        t.drain();
        try t.turnDone(2);
        _ = try t.next(0, .time);
        try testing.expectEqual(0, (try t.nextTurn(0)).arg[frame.turn_arg.index]);
        t.drain();
    }
}

test "LOCKSTEP (UNPACED): a complete SYNC barrier keeps the clock until its release, before the turn" {
    var t = try Test.init(2);
    defer t.deinit();
    t.s.paced = false;
    try t.running(2);
    try t.send(0, sysMsg(.sync, 0));
    try t.send(1, sysMsg(.sync, 0));
    try t.send(0, sysMsg(.turn_done, 0));
    try t.send(1, sysMsg(.turn_done, 0));
    try t.step();
    try t.nothing(0);
    try t.step();
    try testing.expectEqual(@backingInt(frame.Sys.sync), (try t.next(0, .sys)).peek(frame.SysMsg).kind);
    _ = try t.nextTurn(0);
    try t.nothing(0);
}

test "LOCKSTEP (UNPACED): a SYNC barrier still waiting keeps no turn: the missing sync may need one" {
    var t = try Test.init(2);
    defer t.deinit();
    t.s.paced = false;
    try t.running(2);
    // game 0 waits at a scene party's sync; game 1 answers its notice only once a turn ran it
    try t.send(0, client(.chat));
    try t.send(0, sysMsg(.sync, 0));
    try t.send(0, sysMsg(.turn_done, 0));
    try t.send(1, sysMsg(.turn_done, 0));
    try t.step();
    _ = try t.next(1, .chat);
    _ = try t.nextTurn(1);
    _ = try t.next(0, .chat);
    _ = try t.nextTurn(0);
    try t.send(1, sysMsg(.sync, 0));
    try t.send(0, sysMsg(.turn_done, 0));
    try t.send(1, sysMsg(.turn_done, 0));
    try t.step();
    try t.nothing(0);
    try t.step();
    try testing.expectEqual(@backingInt(frame.Sys.sync), (try t.next(0, .sys)).peek(frame.SysMsg).kind);
    _ = try t.nextTurn(0);
    try testing.expectEqual(@backingInt(frame.Sys.sync), (try t.next(1, .sys)).peek(frame.SysMsg).kind);
    _ = try t.nextTurn(1);
}

test "LOCKSTEP (UNPACED): a held group holds the TURN_DONE in it; a closed connection holds nothing" {
    var t = try Test.init(2);
    defer t.deinit();
    t.s.paced = false;
    try t.running(2);
    try t.send(0, client(.group_begin));
    try t.send(0, sysMsg(.turn_done, 0));
    try t.send(1, sysMsg(.turn_done, 0));
    try t.step();
    try t.nothing(1);
    try t.send(0, client(.group_end));
    try t.step();
    _ = try t.next(1, .group_begin);
    _ = try t.next(1, .group_end);
    _ = try t.nextTurn(1);
    try t.s.lose(1, .ended);
    try t.step();
    t.drain();
    try t.send(0, sysMsg(.turn_done, 0));
    try t.step();
    try expectLeave(&t, 0, 1);
    _ = try t.nextTurn(0);
}

test "LOCKSTEP (UNPACED): no turn before every game's first TURN_DONE (its town loaded); then the ready gate" {
    var t = try Test.init(2);
    defer t.deinit();
    try t.inGame(2, &saveGame(save.newest, 3, 10, 0));
    t.s.paced = false;
    try t.step();
    try t.nothing(0);
    try t.send(0, sysMsg(.turn_done, 0));
    try t.step();
    try t.nothing(0);
    try testing.expect(!t.s.ready);
    try t.send(1, sysMsg(.turn_done, 0));
    try t.step();
    try testing.expect(t.s.ready);
    try testing.expect(t.traced("all ready, the clock starts"));
    const m = try t.next(0, .time);
    try testing.expectEqual(Time{ .year = 3, .hour = 10, .min = 1, .sec = 0 }, m.peek(Time).*);
    try testing.expectEqual(frame.unsequenced, m.idx);
    try testing.expectEqual(0, (try t.nextTurn(0)).arg[frame.turn_arg.index]);
    _ = try t.next(1, .time);
}

test "LOCKSTEP (UNPACED): a loaded game's first minute comes after the rest of the minute it was saved in" {
    var t = try Test.init(2);
    defer t.deinit();
    t.s.paced = false;
    try t.started(2);
    try t.upload(&saveGame(save.newest, 3, 10, 0));
    for (0..100) |_| {
        if (t.s.phase == .loading) break;
        try t.step();
    }
    var clock = sysMsg(.clock, 0);
    clock.view(frame.SysMsg).arg[frame.clock_arg.units] = 20;
    try t.send(0, clock);
    for (0..2) |i| try t.send(@intCast(i), sysMsg(.end_round, 0));
    for (0..3) |_| try t.step();
    try testing.expectEqual(Phase.game, t.s.phase);
    t.drain();
    try t.turnDone(2);
    try testing.expect(t.s.ready);
    try testing.expect(t.traced("the saved minute's rest: 35 ticks in 18 turns"));
    var ticks: i32 = 0;
    for (0..18) |k| {
        if (k > 0) try t.turnDone(2);
        const turn = try t.nextTurn(0);
        try testing.expectEqual(18, turn.arg[frame.turn_arg.count]);
        ticks += turn.arg[frame.turn_arg.ticks];
        try t.nothing(0);
    }
    try testing.expectEqual(55 - 20, ticks);
    try t.turnDone(2);
    try testing.expectEqual(Time{ .year = 3, .hour = 10, .min = 1, .sec = 0 }, (try t.next(0, .time)).peek(Time).*);
    try testing.expectEqual(0, (try t.nextTurn(0)).arg[frame.turn_arg.index]);
    try testing.expectEqual(0, t.s.resume_ticks);
}

test "LOCKSTEP (UNPACED): a loaded game saved with its minute's ticks all run starts the next minute at once" {
    var t = try Test.init(2);
    defer t.deinit();
    t.s.paced = false;
    try t.started(2);
    try t.upload(&saveGame(save.newest, 3, 10, 0));
    for (0..100) |_| {
        if (t.s.phase == .loading) break;
        try t.step();
    }
    var clock = sysMsg(.clock, 0);
    clock.view(frame.SysMsg).arg[frame.clock_arg.units] = 55;
    try t.send(0, clock);
    for (0..2) |i| try t.send(@intCast(i), sysMsg(.end_round, 0));
    for (0..3) |_| try t.step();
    t.drain();
    try t.turnDone(2);
    try testing.expect(t.s.ready);
    try testing.expectEqual(Time{ .year = 3, .hour = 10, .min = 1, .sec = 0 }, (try t.next(0, .time)).peek(Time).*);
    const first = try t.nextTurn(0);
    try testing.expectEqual(0, first.arg[frame.turn_arg.index]);
    try testing.expectEqual(28, first.arg[frame.turn_arg.count]);
}

test "LOCKSTEP (UNPACED): the day end runs in turns without a minute until the ready gate starts the next" {
    var t = try Test.init(2);
    defer t.deinit();
    t.s.paced = false;
    try t.running(2);
    t.s.clock = .{ .year = 3, .hour = 22, .min = 59, .sec = 0 };
    while (t.s.minute.sent < t.s.minute.turns) try t.turnDone(2);
    t.drain();
    try t.turnDone(2);
    for (0..2) |i| {
        try testing.expectEqual(day_end_hour, (try t.next(@intCast(i), .time)).peek(Time).hour);
        const d = (try t.next(@intCast(i), .sys)).peek(frame.SysMsg);
        try testing.expectEqual(@backingInt(frame.Sys.day_end), d.kind);
        try testing.expectEqual(@intFromBool(i == 0), d.arg[0]);
    }
    try testing.expectEqual(Time{ .year = 4, .hour = day_start_hour, .min = 0, .sec = 0 }, t.s.clock);
    for (0..3) |k| {
        if (k > 0) try t.turnDone(2);
        const turn = try t.nextTurn(0);
        try testing.expectEqual(frame.turn_count_idle, turn.arg[frame.turn_arg.count]);
        try testing.expectEqual(@as(i32, @intCast(k)), turn.arg[frame.turn_arg.index]);
        try testing.expectEqual(frame.turn_ticks, turn.arg[frame.turn_arg.ticks]);
        try t.nothing(0);
    }
    try testing.expect(!t.s.ready);
    // a SYNC barrier waiting keeps the gate shut, the turns go on
    try t.send(0, sysMsg(.end_round, 0));
    try t.send(1, sysMsg(.end_round, 0));
    try t.send(0, sysMsg(.sync, 0));
    try t.turnDone(2);
    for (0..2) |_| {
        try testing.expectEqual(@backingInt(frame.Sys.end_round), (try t.next(0, .sys)).peek(frame.SysMsg).kind);
    }
    try testing.expectEqual(frame.turn_count_idle, (try t.nextTurn(0)).arg[frame.turn_arg.count]);
    try t.send(1, sysMsg(.sync, 0));
    try t.turnDone(2);
    try t.nothing(0);
    try t.step();
    try testing.expectEqual(@backingInt(frame.Sys.sync), (try t.next(0, .sys)).peek(frame.SysMsg).kind);
    try testing.expect(t.s.ready);
    const day: Time = .{ .year = 4, .hour = day_start_hour, .min = 1, .sec = 0 };
    try testing.expectEqual(day, (try t.next(0, .time)).peek(Time).*);
    const first = try t.nextTurn(0);
    try testing.expectEqual(0, first.arg[frame.turn_arg.index]);
    try testing.expect(first.arg[frame.turn_arg.count] != frame.turn_count_idle);
}

test "LOCKSTEP paced: a turn without a minute every turn's ticks of wall time, not caught up when late" {
    var t = try Test.init(2);
    defer t.deinit();
    t.s.timescale = 5;
    try t.inGame(2, &saveGame(save.newest, 3, 10, 0));
    t.s.conns[0].flags.lobby_ready = false;
    try t.send(0, sysMsg(.turn_done, 0));
    try t.send(1, sysMsg(.turn_done, 0));
    try t.step();
    _ = try t.nextTurn(0);
    const ms = frame.turn_ticks * frame.tick_ms / 5;
    try testing.expectEqual(t.now + ms, t.s.next_clock);
    const due = t.s.next_clock;
    try t.send(0, sysMsg(.turn_done, 0));
    try t.send(1, sysMsg(.turn_done, 0));
    t.now = due - loop_ms - 1;
    try t.step();
    try t.nothing(0);
    t.now = due - loop_ms;
    try t.step();
    _ = try t.nextTurn(0);
    try testing.expectEqual(due + ms, t.s.next_clock);
    t.now += 3 * ms;
    try t.turnDone(2);
    _ = try t.nextTurn(0);
    try testing.expectEqual(t.now + ms, t.s.next_clock);
}

test "LOCKSTEP paced: a turn once every TURN_DONE is in and its wall time has passed, whichever is later" {
    var t = try Test.init(2);
    defer t.deinit();
    t.s.timescale = 5;
    try t.running(2);
    const due = t.s.next_clock;
    try t.send(0, sysMsg(.turn_done, 0));
    try t.send(1, sysMsg(.turn_done, 0));
    t.now = due - loop_ms - 1;
    try t.step();
    try t.nothing(0);
    t.now = due - loop_ms;
    try t.step();
    _ = try t.nextTurn(0);
    _ = try t.nextTurn(1);
    // late by more than a minute: the minute's turns come as the games are done, the next minute starts then
    const minute = frame.speed_ticks[frame.speed_default] / 5;
    t.now += 2 * minute;
    try t.step();
    try t.nothing(0);
    while (t.s.minute.sent < t.s.minute.turns) try t.turnDone(2);
    t.drain();
    try t.turnDone(2);
    _ = try t.next(0, .time);
    _ = try t.nextTurn(0);
    try t.nothing(0);
    try testing.expectEqual(t.now, t.s.minute.start);
    try testing.expectEqual(t.now + minute / t.s.minute.turns, t.s.next_clock);
}

test "LOCKSTEP paced: on time, the turns and minutes keep their schedule; the speed sets the next one's length" {
    var t = try Test.init(2);
    defer t.deinit();
    try t.running(2);
    const start = t.s.minute.start;
    const ms = frame.speed_ticks[frame.speed_default];
    try t.send(1, sysMsg(.speed, 0));
    while (t.s.minute.sent < t.s.minute.turns) {
        try testing.expectEqual(start + ms * t.s.minute.sent / t.s.minute.turns, t.s.next_clock);
        t.now = t.s.next_clock - loop_ms;
        try t.turnDone(2);
    }
    try testing.expectEqual(start + ms, t.s.next_clock);
    t.now = t.s.next_clock - loop_ms;
    try t.turnDone(2);
    try testing.expectEqual(start + ms, t.s.minute.start);
    try testing.expectEqual(frame.speed_ticks[0], t.s.minute.ms);
    try testing.expectEqual(start + ms + frame.speed_ticks[0] / t.s.minute.turns, t.s.next_clock);
}

/// the next message to `slot` is a turn of the minute, its index k
fn expectTurn(t: *Test, slot: Slot, k: i32) !void {
    const turn = try t.nextTurn(slot);
    try testing.expect(turn.arg[frame.turn_arg.count] != frame.turn_count_idle);
    try testing.expectEqual(k, turn.arg[frame.turn_arg.index]);
}

test "lookahead: the ms as whole turns, rounded up; the setting is clamped; single player's session keeps none" {
    const turn_ms = frame.turn_ticks * frame.tick_ms;
    try testing.expectEqual(2, frame.lookaheadTurns(0));
    try testing.expectEqual(2, frame.lookaheadTurns(turn_ms));
    try testing.expectEqual(frame.lookaheadTurns(frame.lookahead_min_ms), frame.lookaheadTurns(0));
    try testing.expectEqual(2, frame.lookaheadTurns(2 * turn_ms));
    try testing.expectEqual(3, frame.lookaheadTurns(2 * turn_ms + 1));
    try testing.expectEqual(4, frame.lookaheadTurns(frame.lookahead_default_ms));
    try testing.expectEqual(frame.lookaheadTurns(frame.lookahead_max_ms), frame.lookaheadTurns(60000));
    var t = try Test.init(2);
    defer t.deinit();
    var far = try Session.init(testing.allocator, t.s.hdr, .{ .lookahead = 1000 });
    defer far.deinit();
    try testing.expectEqual(frame.lookaheadTurns(frame.lookahead_max_ms), far.lookahead);
    try testing.expect(std.mem.indexOf(u8, far.out.trace.items, "the turns: 36 in flight beyond the next") != null);
    var solo = try Session.initSolo(testing.allocator, .{ .lookahead = 2 });
    defer solo.deinit();
    try testing.expectEqual(0, solo.lookahead);
}

test "lookahead (UNPACED): lookahead + 1 turns go at the start, then each turn's TURN_DONE brings one more" {
    var t = try Test.init(2);
    defer t.deinit();
    t.s.lookahead = 2;
    try t.inGame(2, &saveGame(save.newest, 3, 10, 0));
    t.s.paced = false;
    try t.send(0, sysMsg(.turn_done, 0));
    try t.step();
    // no turn before every game has its town, however many may be in flight
    try t.nothing(0);
    try t.send(1, sysMsg(.turn_done, 0));
    try t.step();
    for (0..2) |i| {
        _ = try t.next(@intCast(i), .time);
        // each tells the games the lookahead (netrec.c's clock stands while it waits for a turn)
        try testing.expectEqual(2, (try t.nextTurn(@intCast(i))).arg[frame.turn_arg.lookahead]);
        for (1..3) |k| try expectTurn(&t, @intCast(i), @intCast(k));
        try t.nothing(@intCast(i));
    }
    // a game a turn ahead holds nothing back; the slowest one's TURN_DONE brings the next turn
    try t.send(0, sysMsg(.turn_done, 0));
    try t.send(0, sysMsg(.turn_done, 0));
    try t.step();
    try t.nothing(0);
    try t.send(1, sysMsg(.turn_done, 0));
    try t.step();
    try expectTurn(&t, 0, 3);
    try t.nothing(0);
    try t.send(1, sysMsg(.turn_done, 0));
    try t.step();
    try expectTurn(&t, 0, 4);
    try t.nothing(0);
}

test "lookahead (UNPACED): batch k goes right before turn k + lookahead + 1, alike whenever the TURN_DONEs came" {
    // the same games' messages, the TURN_DONEs one step at a time and all in one step: the same stream
    var streams: [2][16]Msg = undefined;
    var lens: [2]usize = .{ 0, 0 };
    for (0..2) |run| {
        var t = try Test.init(2);
        defer t.deinit();
        t.s.paced = false;
        t.s.lookahead = 1;
        try t.running(2);
        // batch 1: game 0's chat 1; batch 2: game 1's chat 12, game 0's chat 2
        try t.send(0, seqMsg(.chat, 1));
        try t.send(0, sysMsg(.turn_done, 0));
        try t.send(0, seqMsg(.chat, 2));
        if (run == 0) try t.step();
        try t.send(1, sysMsg(.turn_done, 0));
        if (run == 0) try t.step();
        try t.send(1, seqMsg(.chat, 12));
        try t.send(1, sysMsg(.turn_done, 0));
        if (run == 0) try t.step();
        try t.send(0, sysMsg(.turn_done, 0));
        try t.step();
        while (t.s.nextSend(1)) |m| : (lens[run] += 1) streams[run][lens[run]] = m;
    }
    for (streams, lens) |stream, len| {
        try testing.expectEqual(5, len);
        try testing.expectEqual(1, stream[0].seq);
        try testing.expectEqual(@backingInt(frame.Sys.turn), stream[1].peek(frame.SysMsg).kind);
        try testing.expectEqual(2, stream[1].peek(frame.SysMsg).arg[frame.turn_arg.index]);
        try testing.expectEqual(2, stream[2].seq);
        try testing.expectEqual(12, stream[3].seq);
        try testing.expectEqual(3, stream[4].peek(frame.SysMsg).arg[frame.turn_arg.index]);
    }
    for (streams[0][0..lens[0]], streams[1][0..lens[1]]) |a, b| try testing.expectEqualSlices(u8, a.wire(), b.wire());
}

test "lookahead (UNPACED): a complete SYNC barrier is answered right after its batch, before the next turn" {
    var t = try Test.init(2);
    defer t.deinit();
    t.s.paced = false;
    t.s.lookahead = 1;
    try t.running(2);
    try t.send(0, sysMsg(.sync, 0));
    try t.send(1, sysMsg(.sync, 0));
    // turn 2 is due with this batch, but the barrier keeps it
    try t.turnDone(2);
    try t.nothing(0);
    // a game ahead: its TURN_DONE of turn 2 brings no batch before the answer
    try t.send(0, sysMsg(.turn_done, 0));
    try t.step();
    try testing.expectEqual(@backingInt(frame.Sys.sync), (try t.next(0, .sys)).peek(frame.SysMsg).kind);
    try expectTurn(&t, 0, 2);
    try t.nothing(0);
}

test "lookahead (UNPACED): a lost game holds no turn back, its leave goes with its batch" {
    var t = try Test.init(2);
    defer t.deinit();
    t.s.paced = false;
    t.s.lookahead = 1;
    try t.running(2);
    try t.send(1, seqMsg(.chat, 10));
    try t.s.lose(1, .ended);
    try t.step();
    try t.nothing(0);
    try t.send(0, sysMsg(.turn_done, 0));
    try t.step();
    try expectSeq(&t, 0, .chat, 10);
    try expectLeave(&t, 0, 1);
    try expectTurn(&t, 0, 2);
    try t.nothing(0);
}

test "lookahead paced: a turn goes lookahead turns ahead of its wall time, once its TURN_DONEs allow" {
    var t = try Test.init(2);
    defer t.deinit();
    t.s.timescale = 5;
    t.s.lookahead = 1;
    try t.running(2);
    // the start's two turns: the second's wall time lies within the lead
    try testing.expectEqual(2, t.s.turns_sent);
    const lead = frame.turn_ticks * frame.tick_ms / 5;
    const start = t.s.minute.start;
    try testing.expectEqual(t.s.minute.due(1), t.s.next_clock);
    try t.send(0, sysMsg(.turn_done, 0));
    try t.send(1, sysMsg(.turn_done, 0));
    t.now = t.s.next_clock - lead - loop_ms - 1;
    try t.step();
    try t.nothing(0);
    t.now = t.s.next_clock - lead - loop_ms;
    try t.step();
    try expectTurn(&t, 0, 2);
    try t.nothing(0);
    // its wall time come, a turn still waits for the TURN_DONEs of the turn lookahead + 1 before it
    t.now = t.s.minute.due(3);
    try t.step();
    try t.nothing(0);
    try t.turnDone(2);
    try expectTurn(&t, 0, 3);
    try t.nothing(0);
    try testing.expectEqual(start, t.s.minute.start);
}

test "lookahead paced: after a stall a turn goes as its TURN_DONEs come, the next within the lead again" {
    var t = try Test.init(2);
    defer t.deinit();
    t.s.timescale = 5;
    t.s.lookahead = 1;
    try t.inGame(2, &saveGame(save.newest, 3, 10, 0));
    t.s.conns[0].flags.lobby_ready = false;
    try t.turnDone(2);
    const ms = frame.turn_ticks * frame.tick_ms / 5;
    for (0..2) |k| try testing.expectEqual(@as(i32, @intCast(k)), (try t.nextTurn(0)).arg[frame.turn_arg.index]);
    try t.nothing(0);
    // a game stalled for many turns: the late turn now, and the one after it within the lead
    t.now += 10 * ms;
    try t.turnDone(2);
    try testing.expectEqual(2, (try t.nextTurn(0)).arg[frame.turn_arg.index]);
    try t.nothing(0);
    try t.turnDone(2);
    try testing.expectEqual(3, (try t.nextTurn(0)).arg[frame.turn_arg.index]);
    try t.nothing(0);
    try testing.expect(t.s.next_clock > t.now);
}

test "the speed: CMSYS_SPEED's level, clamped at both ends" {
    var t = try Test.init(2);
    defer t.deinit();
    t.s.paced = false;
    try t.running(2);
    for ([_]i32{ 0, 4, 9, -3 }, [_]u32{ 1155, 385, 385, 1155 }) |level, ms| {
        try t.send(1, sysMsg(.speed, level));
        try t.turnDone(2);
        try testing.expectEqual(ms, t.s.speed_tick);
    }
}

test "the SYNC barrier: each sync held until every connection's is in, released at the next step to its sender" {
    var t = try Test.init(2);
    defer t.deinit();
    t.s.paced = false;
    try t.running(2);
    var s0 = sysMsg(.sync, 0);
    s0.idx = 41;
    try t.send(0, s0);
    try t.step();
    // taken with its turn's batch
    try testing.expect(!t.s.conns[0].flags.sync);
    try t.turnDone(2);
    try testing.expect(t.s.conns[0].flags.sync);
    for (0..2) |i| {
        _ = try t.nextTurn(@intCast(i));
        try t.nothing(@intCast(i));
    }
    try t.send(1, sysMsg(.sync, 0));
    try t.turnDone(2);
    try t.nothing(0);
    try t.step();
    const m = try t.next(0, .sys);
    try testing.expectEqual(41, m.idx);
    try testing.expectEqual(frame.sys_sync_len, m.size);
    _ = try t.nextTurn(0);
    try t.nothing(0);
    _ = try t.next(1, .sys);
    try testing.expect(!t.s.conns[0].flags.sync);
}

test "a group waits until its end is in, then goes on whole in its begin's batch; a stray end goes on alone" {
    var t = try Test.init(2);
    defer t.deinit();
    t.s.paced = false;
    try t.running(2);
    try t.send(0, client(.chat));
    try t.send(0, client(.group_begin));
    try t.send(0, client(.ap_delta));
    try t.send(0, client(.group_begin));
    // the first game's TURN_DONE waits in the group, the turn with it
    try t.turnDone(2);
    try t.nothing(1);
    try t.send(0, client(.group_end));
    try t.send(0, client(.group_end));
    try t.send(0, client(.group_begin));
    try t.send(0, client(.cart_state));
    try t.step();
    const first = [_]Type{ .chat, .group_begin, .ap_delta, .group_begin, .group_end, .group_end };
    for (0..2) |i| {
        for (first) |ty| _ = try t.next(@intCast(i), ty);
        _ = try t.nextTurn(@intCast(i));
        try t.nothing(@intCast(i));
    }
    try t.send(1, client(.group_end));
    try t.send(0, client(.group_end));
    try t.turnDone(2);
    for (0..2) |i| {
        for ([_]Type{ .group_begin, .cart_state, .group_end, .group_end }) |ty| _ = try t.next(@intCast(i), ty);
        _ = try t.nextTurn(@intCast(i));
    }
}

/// a message of `ty` whose seq marks it
fn seqMsg(ty: Type, seq: u32) Msg {
    var m = client(ty);
    m.seq = seq;
    return m;
}

/// the next message to `slot` is of `ty` and marked `seq`
fn expectSeq(t: *Test, slot: Slot, ty: Type, seq: u32) !void {
    try testing.expectEqual(seq, (try t.next(slot, ty)).seq);
}

test "the turn order: a turn's messages go on by slot, each connection's in its order, whenever they came" {
    var t = try Test.init(3);
    defer t.deinit();
    t.s.paced = false;
    try t.running(3);
    // the third connection's first, the first's last, over several steps
    try t.send(2, seqMsg(.chat, 20));
    try t.step();
    try t.send(1, seqMsg(.ap_delta, 10));
    try t.send(2, seqMsg(.ap_delta, 21));
    try t.step();
    try t.send(0, seqMsg(.chat, 1));
    try t.send(1, seqMsg(.chat, 11));
    try t.step();
    for (0..3) |i| try t.nothing(@intCast(i));
    try t.turnDone(3);
    for (0..3) |i| {
        const k: Slot = @intCast(i);
        try expectSeq(&t, k, .chat, 1);
        try expectSeq(&t, k, .ap_delta, 10);
        try expectSeq(&t, k, .chat, 11);
        try expectSeq(&t, k, .chat, 20);
        try expectSeq(&t, k, .ap_delta, 21);
        _ = try t.nextTurn(k);
        try t.nothing(k);
    }
}

test "the turn order: a message after its sender's TURN_DONE goes with the turn after the next" {
    var t = try Test.init(2);
    defer t.deinit();
    t.s.paced = false;
    try t.running(2);
    try t.send(0, seqMsg(.chat, 1));
    try t.send(0, sysMsg(.turn_done, 0));
    // sent while the first game waits for the next turn
    try t.send(0, seqMsg(.chat, 2));
    try t.step();
    try t.nothing(1);
    try t.send(1, sysMsg(.turn_done, 0));
    try t.step();
    try expectSeq(&t, 1, .chat, 1);
    _ = try t.nextTurn(1);
    try t.nothing(1);
    try t.turnDone(2);
    try expectSeq(&t, 1, .chat, 2);
    _ = try t.nextTurn(1);
}

test "the turn order: paced too, the loading's part of a game waits for the SYNC of the games before it" {
    var t = try Test.init(2);
    defer t.deinit();
    try t.inGame(2, &saveGame(save.newest, 3, 10, 0));
    try t.send(1, seqMsg(.chat, 10));
    try t.step();
    try t.nothing(0);
    try t.send(0, sysMsg(.sync, 0));
    try t.step();
    try expectSeq(&t, 0, .chat, 10);
}

test "the SYNC barrier: games apart get one released after apart_sync_ms without the missing sync, others never" {
    for ([_]bool{ false, true }) |apart| {
        var t = try Test.init(2);
        defer t.deinit();
        t.s.paced = false;
        try t.running(2);
        t.s.hashes.ever_apart = apart;
        try t.send(0, sysMsg(.sync, 0));
        try t.step();
        try t.turnDone(2);
        try t.step();
        try testing.expect(t.s.conns[0].flags.sync);
        t.now += apart_sync_ms - loop_ms;
        try t.step();
        try testing.expectEqual(!apart, t.s.conns[0].flags.sync);
        const line = "desync: the games differ, a sync barrier released after 10000 ms without every game's sync\n";
        try testing.expectEqual(apart, std.mem.indexOf(u8, t.s.out.trace.items, line) != null);
    }
}

test "the SYNC barrier: after late_sync_ms the games at it are told whom it waits for, and it still waits" {
    var t = try Test.init(2);
    defer t.deinit();
    t.s.paced = false;
    try t.running(2);
    try t.send(0, sysMsg(.sync, 0));
    try t.step();
    try t.turnDone(2);
    // the barrier's wait starts at the step after its first sync is in
    try t.step();
    t.drain();
    t.now += late_sync_ms;
    try t.step();
    var told: ?frame.SysMsg = null;
    while (t.s.nextSend(0)) |m| {
        const sys = m.peek(frame.SysMsg).*;
        if (sys.kind == @backingInt(frame.Sys.sync_late)) told = sys;
    }
    const late = told orelse return error.NotTold;
    try testing.expectEqual(@as(i32, 1) << @intCast(t.s.conns[1].index.?), late.arg[frame.sync_late_arg.indexes]);
    while (t.s.nextSend(1)) |m| try testing.expect(m.peek(frame.SysMsg).kind != @backingInt(frame.Sys.sync_late));
    try testing.expect(t.traced("sync: the barrier waits for the player indexes 2\n"));
    // told once, and the barrier holds
    t.now += late_sync_ms;
    try t.step();
    while (t.s.nextSend(0)) |m| try testing.expect(m.peek(frame.SysMsg).kind != @backingInt(frame.Sys.sync_late));
    try testing.expect(t.s.conns[0].flags.sync);
    try t.send(1, sysMsg(.sync, 0));
    try t.turnDone(2);
    try t.step();
    try testing.expect(!t.s.conns[0].flags.sync);
    try testing.expectEqual(0, t.s.late_told);
}

test "the SYNC barrier: games apart answer a held sync when its connection sends the next" {
    var t = try Test.init(2);
    defer t.deinit();
    t.s.paced = false;
    try t.running(2);
    t.s.hashes.ever_apart = true;
    var s0 = sysMsg(.sync, 0);
    s0.idx = 41;
    try t.send(0, s0);
    try t.step();
    try t.turnDone(2);
    for (0..2) |i| {
        _ = try t.nextTurn(@intCast(i));
        try t.nothing(@intCast(i));
    }
    var s1 = sysMsg(.sync, 0);
    s1.idx = 42;
    try t.send(0, s1);
    try t.turnDone(2);
    const m = try t.next(0, .sys);
    try testing.expectEqual(41, m.idx);
    try testing.expect(t.s.conns[0].flags.sync);
    try testing.expectEqual(42, t.s.conns[0].sync.idx);
    try testing.expect(t.traced("desync: the games differ, connection 0's held sync released by its next\n"));
}

test "the turn order (UNPACED): the loading's parts of a barrier go by slot; then the turns' batches" {
    var t = try Test.init(2);
    defer t.deinit();
    try t.inGame(2, &saveGame(save.newest, 3, 10, 0));
    t.s.paced = false;
    // the second game's part waits for the first's SYNC, its next part for the first's TURN_DONE
    try t.send(1, seqMsg(.chat, 10));
    try t.send(1, sysMsg(.sync, 0));
    try t.send(1, seqMsg(.chat, 11));
    try t.step();
    try t.nothing(0);
    try t.send(0, seqMsg(.chat, 1));
    try t.step();
    try expectSeq(&t, 0, .chat, 1);
    try expectSeq(&t, 1, .chat, 1);
    try t.nothing(0);
    try t.send(0, sysMsg(.sync, 0));
    try t.step();
    try expectSeq(&t, 0, .chat, 10);
    try t.step();
    try testing.expectEqual(@backingInt(frame.Sys.sync), (try t.next(0, .sys)).peek(frame.SysMsg).kind);
    try t.nothing(0);
    // the first game's town is there: its messages wait for the first turn's batch to close
    try t.send(0, sysMsg(.turn_done, 0));
    try t.send(0, seqMsg(.chat, 2));
    try t.step();
    try expectSeq(&t, 0, .chat, 11);
    try t.nothing(0);
    try t.send(1, seqMsg(.chat, 12));
    try t.step();
    try expectSeq(&t, 0, .chat, 12);
    try t.nothing(0);
    try t.send(1, sysMsg(.turn_done, 0));
    try t.step();
    _ = try t.next(0, .time);
    _ = try t.nextTurn(0);
    try t.turnDone(2);
    try expectSeq(&t, 0, .chat, 2);
    _ = try t.nextTurn(0);
}

test "the relay: the sender's echo keeps idx and seq, the others get idx -1, the sender is the player index" {
    var t = try Test.init(3);
    defer t.deinit();
    try t.running(3);
    var m = client(.ap_delta);
    m.sender = 0x42;
    try t.send(1, m);
    try t.turnDone(3);
    const echo = try t.next(1, .ap_delta);
    try testing.expectEqual(7, echo.idx);
    try testing.expectEqual(9, echo.seq);
    try testing.expectEqual(1, echo.sender);
    for ([_]Slot{ 0, 2 }) |k| {
        const o = try t.next(k, .ap_delta);
        try testing.expectEqual(frame.unsequenced, o.idx);
        try testing.expectEqual(9, o.seq);
        try testing.expectEqual(1, o.sender);
    }
}

test "a type without a handler is dropped and traced as tools/netsim.zig reads it" {
    var t = try Test.init(2);
    defer t.deinit();
    t.s.paced = false;
    try t.running(2);
    var m = Msg.zero;
    m.type = frame.type_count;
    try t.send(1, m);
    try t.turnDone(2);
    for (0..2) |i| {
        _ = try t.nextTurn(@intCast(i));
        try t.nothing(@intCast(i));
    }
    try testing.expect(t.traced("drops: type 106 of connection 1, no handler\n"));
}

test "a size other than its type's closes that connection alone" {
    var t = try Test.init(3);
    defer t.deinit();
    try t.running(3);
    var m = client(.chr_set_pos);
    m.size = @intCast(frame.messageSize(&m, Msg.max_len).?);
    m.data[0] = 0xab;
    try t.s.receive(0, m.wire());
    m.size -= 4;
    try t.s.receive(1, m.wire());
    try t.s.receive(2, &.{ @backingInt(Type.chat), Msg.max_len + 1, 0 });
    try t.step();
    try testing.expect(t.traced("closes: the connection of id 2, its message of type 50 has a wrong size 44"));
    try testing.expect(t.traced("closes: the connection of id 3, its message of type 75 has an impossible size 146"));
    try testing.expect(t.closed(1, false) and t.closed(2, false));
    try testing.expectEqual(Phase.game, t.s.phase);
    t.now = t.s.next_clock;
    try t.turnDone(1);
    const r = try t.next(0, .chr_set_pos);
    try testing.expectEqual(frame.messageSize(&m, Msg.max_len).?, r.size);
    try testing.expectEqual(0xab, r.data[0]);
    for (1..3) |k| try expectLeave(&t, 0, @intCast(k));
    _ = try t.nextTurn(0);
}

test "a silent peer is closed as a closed one" {
    var t = try Test.init(3);
    defer t.deinit();
    t.s.paced = false;
    try t.running(3);
    try t.s.lose(2, .silent);
    try t.step();
    try testing.expect(t.traced("closes: the connection of id 3, it fell silent"));
    try testing.expect(t.closed(2, false));
}

test "a closed peer closes that connection alone, the game goes on without it" {
    var t = try Test.init(3);
    defer t.deinit();
    t.s.paced = false;
    try t.running(3);
    try t.send(2, client(.chat));
    try t.s.lose(2, .ended);
    try t.send(2, client(.chat));
    try t.step();
    try testing.expect(t.traced("closes: the connection of id 3, it ended"));
    try testing.expect(t.closed(2, false));
    // what it sent before goes with its turn's batch, then its leave, made for it
    try t.turnDone(2);
    _ = try t.next(0, .chat);
    try expectLeave(&t, 0, 2);
    _ = try t.nextTurn(0);
    try t.nothing(0);
    try t.send(0, sysMsg(.sync, 0));
    try t.send(1, sysMsg(.sync, 0));
    try t.turnDone(2);
    try t.step();
    _ = try t.next(0, .sys);
    _ = try t.nextTurn(0);
}

/// the next message to `slot` is the session's CMSYS_PLAYER_LEFT for player index `index`
fn expectLeave(t: *Test, slot: Slot, index: u8) !void {
    const m = try t.next(slot, .sys);
    const sys = m.peek(frame.SysMsg);
    try testing.expectEqual(@backingInt(frame.Sys.player_left), sys.kind);
    try testing.expectEqual(frame.player_left_arg.char_lost, sys.arg[frame.player_left_arg.char]);
    try testing.expectEqual(index, m.sender);
    try testing.expectEqual(frame.unsequenced, m.idx);
}

test "a connection lost in the game gets its leave made, in its turn batch after what it sent, to every game" {
    var t = try Test.init(3);
    defer t.deinit();
    t.s.paced = false;
    try t.running(3);
    // the lost game's own message of the batch, and one of a game that goes on, after it by slot order
    try t.send(1, seqMsg(.chat, 10));
    try t.s.lose(1, .ended);
    try t.send(2, seqMsg(.chat, 20));
    try t.step();
    try testing.expect(t.traced("player index 1 lost in the game: its leave is made"));
    for ([_]Slot{ 0, 2 }) |k| try t.nothing(k);
    for ([_]Slot{ 0, 2 }) |k| try t.send(k, sysMsg(.turn_done, 0));
    try t.step();
    for ([_]Slot{ 0, 2 }) |k| {
        try expectSeq(&t, k, .chat, 10);
        try expectLeave(&t, k, 1);
        try expectSeq(&t, k, .chat, 20);
        _ = try t.nextTurn(k);
        try t.nothing(k);
    }
    // made once: the next batches carry none
    for ([_]Slot{ 0, 2 }) |k| try t.send(k, sysMsg(.turn_done, 0));
    try t.step();
    _ = try t.nextTurn(0);
    try t.nothing(0);
}

test "a quit's own leave is relayed and none made for its close; a lost game's leave in loading goes at once" {
    var t = try Test.init(3);
    defer t.deinit();
    t.s.paced = false;
    try t.running(3);
    var quit = sysMsg(.player_left, 0x123);
    quit.idx = 7;
    try t.send(1, quit);
    try t.s.lose(1, .ended);
    try t.step();
    for ([_]Slot{ 0, 2 }) |k| try t.send(k, sysMsg(.turn_done, 0));
    try t.step();
    const m = try t.next(0, .sys);
    try testing.expectEqual(@backingInt(frame.Sys.player_left), m.peek(frame.SysMsg).kind);
    try testing.expectEqual(0x123, m.peek(frame.SysMsg).arg[frame.player_left_arg.char]);
    _ = try t.nextTurn(0);
    try t.nothing(0);
    try testing.expect(std.mem.indexOf(u8, t.s.out.trace.items, "its leave is made") == null);

    // before its first TURN_DONE (its town loading) the batch is 0: the leave goes on as its messages do, at once
    var u = try Test.init(2);
    defer u.deinit();
    u.s.paced = false;
    try u.inGame(2, &saveGame(save.newest, 3, 10, 0));
    try u.s.lose(1, .failed);
    try u.step();
    try expectLeave(&u, 0, 1);
}

test "a full send queue closes that connection" {
    var t = try Test.init(2);
    defer t.deinit();
    try t.running(2);
    for (0..frame.rx_records) |_| try t.s.conns[1].txq.pushBack(testing.allocator, Msg.zero);
    try t.send(0, client(.chat));
    try t.turnDone(2);
    try testing.expect(t.traced("its send queue is full"));
    try testing.expect(t.closed(1, false));
    try testing.expectEqual(0, t.s.conns[1].txq.len);
    _ = try t.next(0, .chat);
}

test "a minute as gm_AddTime adds it" {
    var c: Time = .{ .year = 1, .hour = 23, .min = 59, .sec = 75 };
    addMinute(&c);
    try testing.expectEqual(Time{ .year = 2, .hour = 0, .min = 1, .sec = 15 }, c);
}

// ---- the desync check ----

/// a game's CMSYS_STATE_HASH of year 1 10:`min`
fn hashMsg(min: i32, hash: u64) Msg {
    var m = sysMsg(.state_hash, 1);
    const a = &m.view(frame.SysMsg).arg;
    a[frame.hash_arg.hour] = 10;
    a[frame.hash_arg.min] = min;
    a[frame.hash_arg.low] = @bitCast(@as(u32, @truncate(hash)));
    a[frame.hash_arg.high] = @bitCast(@as(u32, @truncate(hash >> 32)));
    return m;
}

/// the CMSYS_DESYNC queued for `slot` (the other messages skipped), null without
fn nextDesync(t: *Test, slot: Slot) ?frame.SysMsg {
    while (t.s.nextSend(slot)) |m| {
        if (m.kind() != .sys) continue;
        const sys = m.peek(frame.SysMsg).*;
        if (sys.kind == @backingInt(frame.Sys.desync)) return sys;
    }
    return null;
}

/// the next CMSYS_DESYNC to `slot` is of year 1 10:`min`, apart or agreeing again
fn expectDesync(t: *Test, slot: Slot, min: i32, apart: bool) !void {
    const sys = nextDesync(t, slot) orelse return error.NoDesync;
    try testing.expectEqual(@as(i32, 1), sys.arg[frame.hash_arg.year]);
    try testing.expectEqual(@as(i32, 10), sys.arg[frame.hash_arg.hour]);
    try testing.expectEqual(min, sys.arg[frame.hash_arg.min]);
    try testing.expectEqual(@intFromBool(apart), sys.arg[frame.desync_arg.apart]);
}

test "the desync check: hashes that agree are neither relayed nor reported" {
    var t = try Test.init(2);
    defer t.deinit();
    try t.running(2);
    for (0..2) |i| try t.send(@intCast(i), hashMsg(1, 0x1234_5678_9abc_def0));
    try t.step();
    for (0..2) |i| try t.nothing(@intCast(i));
    try testing.expect(std.mem.indexOf(u8, t.s.out.trace.items, "desync") == null);
    try testing.expectEqual(@as(usize, 0), t.s.hashes.pending.items.len);
}

test "the desync check: the first minute apart and the first agreeing again are told every game" {
    var t = try Test.init(2);
    defer t.deinit();
    try t.running(2);
    try t.send(0, hashMsg(1, 0xa));
    try t.send(1, hashMsg(1, 0xb));
    try t.step();
    try testing.expect(t.traced("desync: year 1 10:01 the hashes differ: [0] 000000000000000a [1] 000000000000000b\n"));
    for (0..2) |i| try expectDesync(&t, @intCast(i), 1, true);
    // still apart: counted, not told again
    try t.send(0, hashMsg(2, 0xc));
    try t.send(1, hashMsg(2, 0xd));
    try t.step();
    for (0..2) |i| try testing.expect(nextDesync(&t, @intCast(i)) == null);
    try testing.expect(std.mem.indexOf(u8, t.s.out.trace.items, "desync") == null);
    try t.send(0, hashMsg(3, 0xe));
    try t.send(1, hashMsg(3, 0xe));
    try t.step();
    try testing.expect(t.traced("desync: year 1 10:03 the hashes agree again, after 2 minute(s) apart from year 1 " ++
        "10:01\n"));
    for (0..2) |i| try expectDesync(&t, @intCast(i), 3, false);
}

test "the desync check: a minute waits for a late game's hash, and its verdict for the earlier minutes'" {
    var t = try Test.init(2);
    defer t.deinit();
    try t.running(2);
    try t.send(0, hashMsg(1, 0xa));
    try t.send(0, hashMsg(2, 0xb));
    try t.step();
    try t.send(1, hashMsg(2, 0xc));
    try t.step();
    for (0..2) |i| try testing.expect(nextDesync(&t, @intCast(i)) == null);
    try testing.expectEqual(@as(usize, 2), t.s.hashes.pending.items.len);
    try t.send(1, hashMsg(1, 0xa));
    try t.step();
    // minute 1 agrees, then minute 2, which was complete already, differs
    try testing.expect(t.traced("desync: year 1 10:02 the hashes differ"));
    for (0..2) |i| try expectDesync(&t, @intCast(i), 2, true);
    try testing.expectEqual(@as(usize, 0), t.s.hashes.pending.items.len);
}

test "the desync check: a game that sends no hashes holds Hashes.max_pending minutes, then the oldest is given up" {
    var t = try Test.init(2);
    defer t.deinit();
    try t.running(2);
    for (0..Hashes.max_pending + 1) |k| try t.send(0, hashMsg(@intCast(k), 0xa));
    try t.step();
    try testing.expect(t.traced("desync: year 1 10:00 unchecked, a game's hash is missing\n"));
    try testing.expectEqual(@as(usize, Hashes.max_pending), t.s.hashes.pending.items.len);
    for (0..2) |i| try testing.expect(nextDesync(&t, @intCast(i)) == null);
}

test "the desync check: a game that left is not waited for, a hash it sent before still counts" {
    var t = try Test.init(3);
    defer t.deinit();
    try t.running(3);
    // minute 1: the third game sent its differing hash and left
    try t.send(2, hashMsg(1, 0xb));
    try t.s.lose(2, .ended);
    try t.send(0, hashMsg(1, 0xa));
    try t.step();
    try testing.expectEqual(@as(usize, 1), t.s.hashes.pending.items.len);
    try t.send(1, hashMsg(1, 0xa));
    try t.step();
    try testing.expect(t.traced("[2] 000000000000000b"));
    for (0..2) |i| try expectDesync(&t, @intCast(i), 1, true);
    // minute 2: the two left agree; the closed one's slot is not waited for
    try t.send(0, hashMsg(2, 0xc));
    try t.send(1, hashMsg(2, 0xc));
    try t.step();
    for (0..2) |i| try expectDesync(&t, @intCast(i), 2, false);
    // minute 3: the second game leaves before its hash, the first's alone is complete once the leave is known
    try t.send(0, hashMsg(3, 0xd));
    try t.step();
    try testing.expectEqual(@as(usize, 1), t.s.hashes.pending.items.len);
    try t.s.lose(1, .ended);
    try t.step();
    try testing.expectEqual(@as(usize, 0), t.s.hashes.pending.items.len);
    try testing.expect(nextDesync(&t, 0) == null);
}

// ---- single player (Solo) ----

/// The default speed's report: 100 game seconds per clock update of 71 ticks, a minute of 42.6 ticks
const solo_seconds = 100;
const solo_update_ticks = 0x47;

/// Single player's session with its game connected and past the hello, at ms 1000
fn soloTest(paced: bool) !Test {
    var t: Test = .{ .s = try .initSolo(testing.allocator, .{ .paced = paced }) };
    errdefer t.deinit();
    _ = t.connect();
    try t.send(0, hello());
    try t.s.step(t.now);
    _ = try t.next(0, .hello);
    try testing.expectEqual(frame.net.host | frame.net.master | frame.net.started, (try t.next(0, .netflags)).data[0]);
    const p = (try t.next(0, .sys)).peek(frame.SysMsg);
    try testing.expectEqual(@backingInt(frame.Sys.net_player), p.kind);
    try testing.expectEqual(0, p.arg[0]);
    try t.nothing(0);
    try testing.expectEqual(Phase.game, t.s.phase);
    return t;
}

fn soloClockMsg(seconds: i32, day_end: bool) Msg {
    var m = sysMsg(.solo_clock, seconds);
    m.view(frame.SysMsg).arg[frame.solo_clock_arg.update_ticks] = solo_update_ticks;
    m.view(frame.SysMsg).arg[frame.solo_clock_arg.day_end] = @intFromBool(day_end);
    return m;
}

fn clockMsg(time: Time) Msg {
    var m = sysMsg(.clock, 0);
    @memcpy(m.data[1..][0..@sizeOf(Time)], std.mem.asBytes(&time));
    return m;
}

/// At ms `at`: the game's TURN_DONE, and a step; the messages before the turn it brings (none: null)
fn soloAck(t: *Test, at: u64) !void {
    t.now = at;
    try t.send(0, sysMsg(.turn_done, 0));
    t.s.clearOutput();
    try t.s.step(t.now);
}

/// The game's clock at 6:00 of year 1, the speed reported, its END_ROUND in, its town there (the first TURN_DONE):
/// the clock runs from then on
fn soloRunning(t: *Test, paced_from: u64) !void {
    try t.send(0, clockMsg(.{ .year = 1, .hour = 6, .min = 0, .sec = 0 }));
    try t.send(0, soloClockMsg(solo_seconds, true));
    try t.send(0, sysMsg(.end_round, 0));
    try soloAck(t, paced_from);
    try testing.expect(t.s.ready);
    t.drain();
}

test "single player: after the hello the start flags and the net player, no lobby; a turn waits for the town" {
    var t = try soloTest(true);
    defer t.deinit();
    try t.step();
    try t.nothing(0);
    try testing.expect(t.s.conns[0].flags.game and !t.s.conns[0].flags.lobby);
}

test "single player: the clock stands until END_ROUND, its turns carry no minute" {
    var t = try soloTest(false);
    defer t.deinit();
    try t.send(0, soloClockMsg(solo_seconds, true));
    try soloAck(&t, t.now);
    const turn = try t.nextTurn(0);
    try testing.expectEqual(1, turn.arg[frame.turn_arg.ticks]);
    try testing.expectEqual(frame.turn_count_idle, turn.arg[frame.turn_arg.count]);
    try testing.expect(!t.s.ready);
    try t.nothing(0);
}

test "single player unpaced: a turn of one tick per TURN_DONE, the minute's time after its ticks" {
    var t = try soloTest(false);
    defer t.deinit();
    try soloRunning(&t, t.now);
    const minute_ticks = try std.math.divCeil(u32, seconds_per_minute * solo_update_ticks, solo_seconds);
    // the minute's first turn came with the clock's start
    for (1..minute_ticks) |i| {
        try soloAck(&t, t.now);
        const turn = try t.nextTurn(0);
        try testing.expectEqual(1, turn.arg[frame.turn_arg.ticks]);
        try testing.expectEqual(@as(i32, @intCast(i + 1)), turn.arg[frame.turn_arg.count]);
        try t.nothing(0);
    }
    try soloAck(&t, t.now);
    const time = (try t.next(0, .time)).peek(Time).*;
    try testing.expectEqual(Time{ .year = 1, .hour = 6, .min = 1, .sec = 0 }, time);
    try testing.expectEqual(0, (try t.nextTurn(0)).arg[frame.turn_arg.index]);
}

test "single player: a loaded game's clock starts at its place in the minute, which the turns tell" {
    var t = try soloTest(false);
    defer t.deinit();
    const minute_units = seconds_per_minute * solo_update_ticks;
    const ticks_left = 2;
    var clock = clockMsg(.{ .year = 1, .hour = 6, .min = 0, .sec = 0 });
    clock.view(frame.SysMsg).arg[frame.clock_arg.units] = minute_units - ticks_left * solo_seconds;
    try t.send(0, clock);
    try t.send(0, soloClockMsg(solo_seconds, true));
    try t.send(0, sysMsg(.end_round, 0));
    try soloAck(&t, t.now);
    try testing.expect(t.s.ready);
    // the game's clock and END_ROUND come back before the turn
    try testing.expectEqual(@backingInt(frame.Sys.clock), (try t.next(0, .sys)).peek(frame.SysMsg).kind);
    try testing.expectEqual(@backingInt(frame.Sys.end_round), (try t.next(0, .sys)).peek(frame.SysMsg).kind);
    for (0..ticks_left) |i| {
        if (i > 0) try soloAck(&t, t.now);
        const turn = try t.nextTurn(0);
        const units: i32 = @intCast(minute_units - (ticks_left - i) * solo_seconds);
        try testing.expectEqual(units, turn.arg[frame.turn_arg.units]);
        try testing.expectEqual(solo_seconds, turn.arg[frame.turn_arg.seconds]);
    }
    try soloAck(&t, t.now);
    try testing.expectEqual(Time{ .year = 1, .hour = 6, .min = 1, .sec = 0 }, (try t.next(0, .time)).peek(Time).*);
    // the next day's clock starts at its minute's start
    try t.send(0, clockMsg(.{ .year = 2, .hour = 6, .min = 0, .sec = 0 }));
    try testing.expectEqual(0, t.s.solo.?.resume_units);
}

test "single player: a game saved after its minute's last tick, before the minute's time, gets the time first" {
    const minute_units = seconds_per_minute * solo_update_ticks;
    for ([_]u32{ 0, 40 }) |beyond| {
        var t = try soloTest(false);
        defer t.deinit();
        var clock = clockMsg(.{ .year = 1, .hour = 6, .min = 0, .sec = 0 });
        clock.view(frame.SysMsg).arg[frame.clock_arg.units] = @intCast(minute_units + beyond);
        try t.send(0, clock);
        try t.send(0, soloClockMsg(solo_seconds, true));
        try t.send(0, sysMsg(.end_round, 0));
        try soloAck(&t, t.now);
        try testing.expect(t.s.ready);
        _ = try t.next(0, .sys);
        _ = try t.next(0, .sys);
        try testing.expectEqual(Time{ .year = 1, .hour = 6, .min = 1, .sec = 0 }, (try t.next(0, .time)).peek(Time).*);
        const turn = try t.nextTurn(0);
        try testing.expectEqual(0, turn.arg[frame.turn_arg.index]);
        try testing.expectEqual(@as(i32, @intCast(beyond)), turn.arg[frame.turn_arg.units]);
        try t.nothing(0);
    }
}

test "single player paced: a turn carries the ticks whose time has passed, at most a frame's, ending at the minute" {
    var t = try soloTest(true);
    defer t.deinit();
    try soloRunning(&t, 1000);
    // the first turn: no tick's time has passed since the clock started
    try testing.expectEqual(0, t.s.conns[0].txq.len);
    try testing.expectEqual(frame.tick_ms, t.s.out.sleep_ms);
    try soloAck(&t, 1000 + 3 * frame.tick_ms + 5);
    try testing.expectEqual(3, (try t.nextTurn(0)).arg[frame.turn_arg.ticks]);
    try soloAck(&t, t.now + 20 * frame.tick_ms);
    try testing.expectEqual(frame.frame_ticks, (try t.nextTurn(0)).arg[frame.turn_arg.ticks]);
    // 3 + 8 of 43 ticks sent: a long wait gives the rest of the minute's in turns of a frame's
    var sent: i32 = 3 + frame.frame_ticks;
    while (t.s.solo.?.minute_due == false) {
        try soloAck(&t, t.now + 100 * frame.tick_ms);
        sent += (try t.nextTurn(0)).arg[frame.turn_arg.ticks];
    }
    try testing.expectEqual(43, sent);
}

test "single player paced: a stall longer than the catch-up is not caught up" {
    var t = try soloTest(true);
    defer t.deinit();
    try soloRunning(&t, 1000);
    var ticks: i32 = 0;
    try soloAck(&t, 1000 + 10 * solo_catchup_ms);
    while (t.s.conns[0].txq.len != 0) {
        ticks += (try t.nextTurn(0)).arg[frame.turn_arg.ticks];
        try soloAck(&t, t.now);
    }
    try testing.expectEqual(solo_catchup_ms / frame.tick_ms, ticks);
}

test "single player: while the game reports its clock standing (the pause) the turns go on without a minute" {
    var t = try soloTest(false);
    defer t.deinit();
    try soloRunning(&t, t.now);
    try t.send(0, soloClockMsg(0, true));
    for (0..200) |_| {
        try soloAck(&t, t.now);
        try testing.expectEqual(frame.turn_count_idle, (try t.nextTurn(0)).arg[frame.turn_arg.count]);
        try t.nothing(0);
    }
    try t.send(0, soloClockMsg(solo_seconds, true));
    try soloAck(&t, t.now);
    // the minute's second turn: its first came with the clock's start
    try testing.expectEqual(2, (try t.nextTurn(0)).arg[frame.turn_arg.count]);
}

test "single player: the speed sets the minute's ticks at once" {
    var t = try soloTest(false);
    defer t.deinit();
    try soloRunning(&t, t.now);
    // the advance to the day end's speed: 518 game seconds an update, a minute of 9 ticks
    try t.send(0, soloClockMsg(518, true));
    var turns: u32 = 0;
    while (!t.s.solo.?.minute_due) : (turns += 1) {
        try soloAck(&t, t.now);
        t.drain();
    }
    try testing.expectEqual(9, turns);
}

test "single player: the day ends at 23:00 with the master's day end, the clock waits for END_ROUND" {
    var t = try soloTest(false);
    defer t.deinit();
    try soloRunning(&t, t.now);
    // the clock at 22:59 and a minute of one tick
    try t.send(0, clockMsg(.{ .year = 1, .hour = 22, .min = 59, .sec = 0 }));
    try t.send(0, soloClockMsg(seconds_per_minute * solo_update_ticks, true));
    try soloAck(&t, t.now);
    t.drain();
    try soloAck(&t, t.now);
    try testing.expectEqual(23, (try t.next(0, .time)).peek(Time).hour);
    const end = (try t.next(0, .sys)).peek(frame.SysMsg);
    try testing.expectEqual(@backingInt(frame.Sys.day_end), end.kind);
    try testing.expectEqual(1, end.arg[0]);
    try testing.expectEqual(frame.turn_count_idle, (try t.nextTurn(0)).arg[frame.turn_arg.count]);
    try testing.expect(!t.s.ready);
    try testing.expectEqual(Time{ .year = 2, .hour = day_start_hour, .min = 0, .sec = 0 }, t.s.clock);
    // the night (the game's own time) and the next day's END_ROUND
    var night = Msg.zero;
    night.type = @backingInt(Type.time);
    night.view(Time).* = .{ .year = 2, .hour = 6, .min = 0, .sec = 0 };
    try t.send(0, night);
    try t.send(0, sysMsg(.end_round, 0));
    try soloAck(&t, t.now);
    t.drain();
    try testing.expect(t.s.ready);
}

test "single player: in the tutorial the clock runs on past 23:00" {
    var t = try soloTest(false);
    defer t.deinit();
    try soloRunning(&t, t.now);
    try t.send(0, clockMsg(.{ .year = 1, .hour = 22, .min = 59, .sec = 0 }));
    try t.send(0, soloClockMsg(seconds_per_minute * solo_update_ticks, false));
    for (0..3) |_| {
        try soloAck(&t, t.now);
        t.drain();
    }
    try testing.expect(t.s.ready);
    try testing.expectEqual(Time{ .year = 1, .hour = 23, .min = 1, .sec = 0 }, t.s.clock);
}

test "single player: the game's own time moves the clock when later, a CMSYS_CLOCK always" {
    var t = try soloTest(false);
    defer t.deinit();
    try soloRunning(&t, t.now);
    var m = Msg.zero;
    m.type = @backingInt(Type.time);
    m.view(Time).* = .{ .year = 1, .hour = 9, .min = 30, .sec = 12 };
    try t.send(0, m);
    try soloAck(&t, t.now);
    try testing.expectEqual(Time{ .year = 1, .hour = 9, .min = 30, .sec = 0 }, t.s.clock);
    m.view(Time).* = .{ .year = 1, .hour = 8, .min = 0, .sec = 0 };
    try t.send(0, m);
    try soloAck(&t, t.now);
    try testing.expectEqual(9, t.s.clock.hour);
    try t.send(0, clockMsg(.{ .year = 1, .hour = 7, .min = 0, .sec = 0 }));
    try soloAck(&t, t.now);
    try testing.expectEqual(7, t.s.clock.hour);
    // relayed back, the report consumed
    t.drain();
    try t.send(0, soloClockMsg(solo_seconds, true));
    try t.step();
    try t.nothing(0);
}

/// A gzip file written into memory
const GzFile = struct {
    data: std.ArrayList(u8) = .empty,

    fn file(m: *GzFile) zio.File {
        return .{ .ptr = m, .vtable = &.{ .readAt = readAt, .write = write, .size = size } };
    }

    fn readAt(_: *anyopaque, _: u32, _: []u8) error{ReadFailed}!usize {
        return error.ReadFailed;
    }

    fn write(ptr: *anyopaque, bytes: []const u8) error{WriteFailed}!void {
        const m: *GzFile = @ptrCast(@alignCast(ptr));
        m.data.appendSlice(testing.allocator, bytes) catch return error.WriteFailed;
    }

    fn size(ptr: *anyopaque) error{ReadFailed}!u32 {
        const m: *GzFile = @ptrCast(@alignCast(ptr));
        return @intCast(m.data.items.len);
    }
};

test "the resync: the views close, the turns stop at a minute's end, the host's state goes to the others" {
    var t = try Test.init(2);
    defer t.deinit();
    try t.running(2);
    try t.send(1, sysMsg(.resync_request, 0)); // not the host's: nothing
    try t.step();
    try testing.expectEqual(Resync.Stage.none, t.s.resync.stage);
    t.drain();
    try t.send(0, sysMsg(.resync_request, 0));
    try t.step();
    try testing.expectEqual(Resync.Stage.closing, t.s.resync.stage);
    var closes: [2]usize = @splat(0);
    for (0..2) |i| while (t.s.nextSend(@intCast(i))) |m| {
        if (m.kind() == .sys and m.peek(frame.SysMsg).kind == @backingInt(frame.Sys.resync_close)) closes[i] += 1;
    };
    try testing.expectEqual([2]usize{ 1, 1 }, closes);
    for (0..2) |i| try t.send(@intCast(i), sysMsg(.resync_ready, 0));
    // the turns run on to the minute's end
    var stop: ?[2]usize = null;
    for (0..2000) |_| {
        try t.turnDone(2);
        var resyncs: [2]usize = @splat(0);
        for (0..2) |i| while (t.s.nextSend(@intCast(i))) |m| {
            if (m.kind() == .sys and m.peek(frame.SysMsg).kind == @backingInt(frame.Sys.resync)) resyncs[i] += 1;
        };
        if (resyncs[0] + resyncs[1] > 0) {
            stop = resyncs;
            break;
        }
    }
    try testing.expectEqual([2]usize{ 1, 1 }, stop.?);
    try testing.expectEqual(Resync.Stage.standing, t.s.resync.stage);
    try testing.expectEqual(t.s.minute.turns, t.s.minute.sent);
    try testing.expect(t.traced("resync: every game is ready"));
    const sent = t.s.turns_sent;
    try t.turnDone(2);
    try t.step();
    try testing.expectEqual(sent, t.s.turns_sent);
    try t.nothing(0);
    try t.nothing(1);
    // the host's state, two blocks and a part
    const state: [2 * frame.block_len + 5]u8 = @splat(7);
    try t.upload(&state);
    try testing.expectEqual(Resync.Stage.loading, t.s.resync.stage);
    try t.nothing(0);
    try testing.expectEqual(state.len, (try t.next(1, .load_size)).peek(frame.LoadSizeMsg).size);
    for (0..3) |_| try testing.expectEqual(7, (try t.next(1, .load_block)).data[0]);
    try t.nothing(1);
    try t.send(0, sysMsg(.resync_done, 0));
    try t.step();
    try testing.expectEqual(Resync.Stage.loading, t.s.resync.stage);
    try t.send(1, sysMsg(.resync_done, 0));
    try t.step();
    try testing.expectEqual(Resync.Stage.none, t.s.resync.stage);
    try testing.expect(t.traced("resync: every game loaded the host's state, the turns go on"));
    for (0..50) |_| {
        try t.turnDone(2);
        if (t.s.turns_sent > sent) break;
    }
    try testing.expect(t.s.turns_sent > sent);
}

test "the resync: a host in a fight answers later, the turns go on a minute and it is asked again" {
    var t = try Test.init(2);
    defer t.deinit();
    try t.running(2);
    try t.send(0, sysMsg(.resync_request, 0));
    for (0..2) |i| try t.send(@intCast(i), sysMsg(.resync_ready, 0));
    for (0..2000) |_| {
        try t.turnDone(2);
        if (t.s.resync.stage == .standing) break;
    }
    try testing.expectEqual(Resync.Stage.standing, t.s.resync.stage);
    const sent = t.s.turns_sent;
    try t.send(0, sysMsg(.resync_later, 0));
    try t.step();
    try testing.expectEqual(Resync.Stage.closing, t.s.resync.stage);
    for (0..4000) |_| {
        try t.turnDone(2);
        if (t.s.resync.stage == .standing) break;
    }
    try testing.expectEqual(Resync.Stage.standing, t.s.resync.stage);
    try testing.expect(t.s.turns_sent >= sent + t.s.minute.turns);
}
