//! The windows' move of a worker into a job of his building or out of his job (sv.c sv_SendToJob; the member list,
//! the selection's orders, the training: sv.c, lcdom.c). The original moved him in place on the player's machine
//! (sv_MoveToGroup), and the others learnt only the job kind by its field message: the job and its group stayed that
//! machine's. Now every machine moves him at the command's arrival.
//!
//! The rule is the windows': a character the issuer leads, whose building (AICHAR.workplace) he owns (f3gmt.c
//! gm_PermissionBits' 0x800, without which he cannot select him), into a job of a building the issuer owns of the
//! kinds the windows give (world.WindowJob), unless its master runs it: the windows that join stay shut then (sv.c
//! sv_CheckCharacterFlag). A job waiting for its first workers starts work in the same move, as the windows set its
//! stage after their moves: on its own the job's next run would find it without workers and end it.

const std = @import("std");
const world = @import("../world.zig");
const wire = @import("../wire.zig");
const JobMove = @This();

worker: world.NetId,
/// null: out of his job
job: ?world.EventId,

// ---- the wire: [0] the worker, [1] the job, no_job none -----------------------------------------------------------

pub const arg_count = 2;

pub const no_job: i32 = -1;

pub fn encode(f: JobMove, args: *[arg_count]i32) void {
    args[0] = @bitCast(@backingInt(f.worker));
    args[1] = if (f.job) |j| @backingInt(j) else no_job;
}

pub fn decode(args: *const [arg_count]i32) wire.DecodeError!JobMove {
    if (args[1] < no_job) return error.BadValue;
    return .{
        .worker = @fromBackingInt(@as(u32, @bitCast(args[0]))),
        .job = if (args[1] == no_job) null else @fromBackingInt(args[1]),
    };
}

// ---- the rule -------------------------------------------------------------------------------------------------

pub const ApplyError = error{ NoWorker, NotLed, NoJob, NotWindowJob, NotOwner, MasterRuns };

pub const Effect = struct {
    worker: world.Person,
    kind: u8,
    /// the job's stage before; null: a leave
    stage: ?i32,
};

pub fn apply(f: JobMove, w: *const world.World, p: world.Player) ApplyError!Effect {
    const q = w.person(f.worker) orelse return error.NoWorker;
    const place = q.workplace(w.*) orelse return error.NotLed;
    if (!place.isOwnedBy(p)) return error.NotLed;
    const effect: Effect = .{ .worker = q, .kind = q.jobKind(), .stage = null };
    const id = f.job orelse {
        w.moveToJob(q, null);
        return effect;
    };
    const e = w.event(id) orelse return error.NoJob;
    const kind = e.windowJob() orelse return error.NotWindowJob;
    const b = w.building(e.from()) orelse return error.NotOwner;
    if (!b.isOwnedBy(p)) return error.NotOwner;
    if (w.buildingMaster(b)) |m| {
        if (m.workOrder(.active)) return error.MasterRuns;
    }
    w.moveToJob(q, e);
    return .{ .worker = q, .kind = effect.kind, .stage = if (kind.waitsForWorkers()) e.startWork() else e.stage() };
}

// ---- the trace ------------------------------------------------------------------------------------------------

pub fn writeRefused(f: JobMove, issuer: world.NetId, err: anyerror, out: *std.Io.Writer) std.Io.Writer.Error!void {
    try out.print("pcmd: job move by {d} worker {d} job ", .{ @backingInt(issuer), @backingInt(f.worker) });
    try writeJob(f.job, out);
    try out.print(" refused: {s}", .{@errorName(err)});
}

pub fn writeApplied(f: JobMove, issuer: world.NetId, e: Effect, out: *std.Io.Writer) std.Io.Writer.Error!void {
    try out.print("pcmd: job move by {d} worker {d} job ", .{ @backingInt(issuer), @backingInt(f.worker) });
    try writeJob(f.job, out);
    try out.print(": kind {d} -> {d}", .{ e.kind, e.worker.jobKind() });
    if (e.stage) |s| try out.print(", stage {d}", .{s});
}

fn writeJob(job: ?world.EventId, out: *std.Io.Writer) std.Io.Writer.Error!void {
    if (job) |j| try out.print("{d}", .{@backingInt(j)}) else try out.writeAll("none");
}

// ---- tests ----------------------------------------------------------------------------------------------------

const testing = std.testing;
const command = @import("../command.zig");
const sim_apply = @import("../apply.zig");
const kind_word = @backingInt(command.Kind.job_move);

fn move(worker: u32, job: ?i32) command.Command {
    return .{ .job_move = .{
        .worker = @fromBackingInt(worker),
        .job = if (job) |j| @fromBackingInt(j) else null,
    } };
}

test "encode: the wire layout" {
    const w = command.encode(.{ .issuer = @fromBackingInt(623), .command = move(900, 57) });
    try testing.expectEqualSlices(i32, &.{ kind_word, 623, 900, 57 }, w[0..4]);
    for (w[4..]) |x| try testing.expectEqual(@as(i32, 0), x);
    const out = command.encode(.{ .issuer = @fromBackingInt(623), .command = move(900, null) });
    try testing.expectEqual(no_job, out[3]);
}

test "encode and decode: a round trip" {
    for ([_]?i32{ 57, 0, null }) |j| {
        const m: command.Message = .{ .issuer = @fromBackingInt(623), .command = move(0xffff_ffff, j) };
        try testing.expectEqualDeep(m, try command.decode(&command.encode(m)));
    }
}

test "decode: refuses garbage" {
    try testing.expectError(error.Truncated, command.decode(&.{ kind_word, 623, 900 }));
    for ([_]i32{ no_job - 1, std.math.minInt(i32) }) |v| {
        try testing.expectError(error.BadValue, command.decode(&.{ kind_word, 623, 900, v }));
    }
}

const p623: world.NetId = @fromBackingInt(623);
const p624: world.NetId = @fromBackingInt(624);

const Setup = struct { w: world.World, worker: world.Person, job: world.Event, attack: world.Event };

/// worker 900 of building 420 (player 623's), its production job 57 and attack 58; 59 a job of 428 (player 624's)
fn jobWorld(t: *world.TestWorld) Setup {
    const s = sim_apply.testWorld(t);
    const worker = t.addWorker(0, 900, s.b420);
    const job = t.addJob(0, 57, .production, s.b420);
    const attack = t.addJob(1, 58, .attack, s.b420);
    _ = t.addJob(2, 59, .mining, s.b428);
    return .{ .w = t.world(), .worker = worker, .job = job, .attack = attack };
}

test "apply: into a job, which starts work, and out again" {
    var t: world.TestWorld = .{};
    const s = jobWorld(&t);
    const into = try sim_apply.apply(&s.w, p623, move(900, 57));
    try testing.expectEqual(@as(?i32, world.TestWorld.job_waiting), into.job_move.stage);
    try testing.expectEqual(@as(?world.EventId, @fromBackingInt(57)), t.jobOf(s.worker));
    try testing.expectEqual(@backingInt(world.WindowJob.production), s.worker.jobKind());
    try testing.expectEqual(world.TestWorld.job_working, s.job.stage());
    // a second worker finds it working: the stage stays
    _ = try sim_apply.apply(&s.w, p623, move(900, 57));
    try testing.expectEqual(world.TestWorld.job_working, s.job.stage());
    _ = try sim_apply.apply(&s.w, p623, move(900, null));
    try testing.expectEqual(@as(?world.EventId, null), t.jobOf(s.worker));
    try testing.expectEqual(@as(u8, 0), s.worker.jobKind());
}

test "apply: an attack keeps its stage" {
    var t: world.TestWorld = .{};
    const s = jobWorld(&t);
    _ = try sim_apply.apply(&s.w, p623, move(900, 58));
    try testing.expectEqual(world.TestWorld.job_waiting, s.attack.stage());
    try testing.expectEqual(@backingInt(world.WindowJob.attack), s.worker.jobKind());
}

test "apply: refusals change nothing" {
    var t: world.TestWorld = .{};
    const s = jobWorld(&t);
    _ = t.addAttack(3, 60, 623);
    const chars = t.buildingsAndCharsBytes();
    const events = t.eventsBytes();
    try testing.expectError(error.NoPlayer, sim_apply.apply(&s.w, @fromBackingInt(999), move(900, 57)));
    try testing.expectError(error.NoWorker, sim_apply.apply(&s.w, p623, move(901, 57)));
    try testing.expectError(error.NotLed, sim_apply.apply(&s.w, p624, move(900, null)));
    try testing.expectError(error.NoJob, sim_apply.apply(&s.w, p623, move(900, 99)));
    try testing.expectError(error.NotWindowJob, sim_apply.apply(&s.w, p623, move(900, 60)));
    try testing.expectError(error.NotOwner, sim_apply.apply(&s.w, p623, move(900, 59)));
    try testing.expectEqualSlices(u8, &chars, &t.buildingsAndCharsBytes());
    try testing.expectEqualSlices(u8, &events, &t.eventsBytes());
}

test "apply: a master who runs the building keeps its jobs shut, not the leave" {
    var t: world.TestWorld = .{};
    const s = jobWorld(&t);
    const m = t.addMaster(3, s.worker.workplace(s.w).?);
    const events = t.eventsBytes();
    try testing.expectError(error.MasterRuns, sim_apply.apply(&s.w, p623, move(900, 57)));
    try testing.expectEqual(@as(?world.EventId, null), t.jobOf(s.worker));
    try testing.expectEqualSlices(u8, &events, &t.eventsBytes());
    m.setWorkOrder(.active, false);
    _ = try sim_apply.apply(&s.w, p623, move(900, 57));
    m.setWorkOrder(.active, true);
    _ = try sim_apply.apply(&s.w, p623, move(900, null));
    try testing.expectEqual(@as(?world.EventId, null), t.jobOf(s.worker));
}

test "the trace lines" {
    var t: world.TestWorld = .{};
    const s = jobWorld(&t);
    var buf: [256]u8 = undefined;
    var out: std.Io.Writer = .fixed(&buf);
    const p = s.w.player(p623).?;
    const into = move(900, 57).job_move;
    try into.writeApplied(p623, try into.apply(&s.w, p), &out);
    var want: [128]u8 = undefined;
    const production = @backingInt(world.WindowJob.production);
    const waiting = world.TestWorld.job_waiting;
    const in_line = "pcmd: job move by 623 worker 900 job 57: kind 0 -> {d}, stage {d}";
    try testing.expectEqualStrings(try std.fmt.bufPrint(&want, in_line, .{ production, waiting }), out.buffered());
    out = .fixed(&buf);
    const leave = move(900, null).job_move;
    try leave.writeApplied(p623, try leave.apply(&s.w, p), &out);
    const out_line = "pcmd: job move by 623 worker 900 job none: kind {d} -> 0";
    try testing.expectEqualStrings(try std.fmt.bufPrint(&want, out_line, .{production}), out.buffered());
    out = .fixed(&buf);
    try leave.writeRefused(p624, error.NotLed, &out);
    try testing.expectEqualStrings("pcmd: job move by 624 worker 900 job none refused: NotLed", out.buffered());
}
