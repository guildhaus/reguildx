//! The coat of arms window's command: the issuing player's crest. Only a crest no other player character bears
//! (World.crestBearer), as the window disables the others (lcdom.c ai_ChooseCoatOfArms).

const std = @import("std");
const world = @import("../world.zig");
const wire = @import("../wire.zig");
const ChooseCrest = @This();

crest: world.Crest,

// ---- the wire: [0] the crest ----------------------------------------------------------------------------------

pub const arg_count = 1;

pub fn encode(cc: ChooseCrest, args: *[arg_count]i32) void {
    args[0] = cc.crest.picture();
}

pub fn decode(args: *const [arg_count]i32) wire.DecodeError!ChooseCrest {
    return .{ .crest = world.Crest.fromPicture(args[0]) orelse return error.BadValue };
}

// ---- the rule -------------------------------------------------------------------------------------------------

pub const ApplyError = error{Taken};

pub const Effect = struct {
    player: world.Player,
    before: i32,
};

pub fn apply(cc: ChooseCrest, w: *const world.World, p: world.Player) ApplyError!Effect {
    if (w.crestBearer(cc.crest, p) != null) return error.Taken;
    const effect: Effect = .{ .player = p, .before = p.crest() };
    p.setCrest(cc.crest);
    return effect;
}

// ---- the trace ------------------------------------------------------------------------------------------------

pub fn writeRefused(cc: ChooseCrest, issuer: world.NetId, err: anyerror, out: *std.Io.Writer) std.Io.Writer.Error!void {
    try out.print("pcmd: crest by {d} crest {d} refused: {s}", .{ @backingInt(issuer), cc.crest.picture(), @errorName(err) });
}

pub fn writeApplied(_: ChooseCrest, issuer: world.NetId, e: Effect, out: *std.Io.Writer) std.Io.Writer.Error!void {
    const p = e.player;
    const unchanged = if (e.before == p.crest()) " (unchanged)" else "";
    try out.print("pcmd: crest by {d} (character {d}): crest {d} -> {d}{s}", .{
        @backingInt(issuer), @backingInt(p.id()), e.before, p.crest(), unchanged,
    });
}

// ---- tests ----------------------------------------------------------------------------------------------------

const testing = std.testing;
const command = @import("../command.zig");
const sim_apply = @import("../apply.zig");
const kind = @backingInt(command.Kind.choose_crest);

fn nth(i: u3) world.Crest {
    return @fromBackingInt(i);
}

fn choose(i: u3) command.Command {
    return .{ .choose_crest = .{ .crest = nth(i) } };
}

fn message(i: u3) command.Message {
    return .{ .issuer = @fromBackingInt(@as(u32, 623)), .command = choose(i) };
}

test "encode: the wire layout" {
    const w = command.encode(message(2));
    try testing.expectEqualSlices(i32, &.{ kind, 623, nth(2).picture() }, w[0..3]);
    for (w[3..]) |x| try testing.expectEqual(@as(i32, 0), x);
}

test "encode and decode: a round trip" {
    for (0..world.Crest.count) |i| {
        const m = message(@intCast(i));
        try testing.expectEqualDeep(m, try command.decode(&command.encode(m)));
    }
}

test "decode: refuses garbage" {
    try testing.expectError(error.Truncated, command.decode(&.{ kind, 623 }));
    const below = nth(0).picture() - 1;
    const above = nth(last).picture() + 1;
    for ([_]i32{ 0, -1, below, above, std.math.minInt(i32), std.math.maxInt(i32) }) |v| {
        try testing.expectError(error.BadValue, command.decode(&.{ kind, 623, v }));
    }
}

const last = world.Crest.count - 1;
const p623: world.NetId = @fromBackingInt(@intCast(623));
const p624: world.NetId = @fromBackingInt(@intCast(624));

test "apply: sets the issuer's crest" {
    var t: world.TestWorld = .{};
    const s = sim_apply.testWorld(&t);
    const p = s.w.player(p623).?;
    const q = s.w.player(p624).?;
    t.setStoredCrest(p, nth(0).picture());
    t.setStoredCrest(q, nth(1).picture());
    const e = try sim_apply.apply(&s.w, p623, choose(last));
    try testing.expectEqual(nth(0).picture(), e.choose_crest.before);
    try testing.expectEqual(nth(last).picture(), p.crest());
    try testing.expectEqual(nth(1).picture(), q.crest());
    // the own crest again; the crest given up is free for the other
    _ = try sim_apply.apply(&s.w, p623, choose(last));
    _ = try sim_apply.apply(&s.w, p624, choose(0));
    try testing.expectEqual(nth(0).picture(), q.crest());
}

test "apply: refusals change nothing" {
    var t: world.TestWorld = .{};
    const s = sim_apply.testWorld(&t);
    const p = s.w.player(p623).?;
    const q = s.w.player(p624).?;
    t.setStoredCrest(p, nth(0).picture());
    t.setStoredCrest(q, nth(1).picture());
    t.addComputer(3, nth(2));
    try testing.expectError(error.NoPlayer, sim_apply.apply(&s.w, @fromBackingInt(@intCast(999)), choose(3)));
    try testing.expectError(error.Taken, sim_apply.apply(&s.w, p623, choose(1)));
    try testing.expectError(error.Taken, sim_apply.apply(&s.w, p623, choose(2)));
    try testing.expectEqual(nth(0).picture(), p.crest());
    try testing.expectEqual(nth(1).picture(), q.crest());
}

test "the trace lines" {
    var t: world.TestWorld = .{};
    const s = sim_apply.testWorld(&t);
    t.setStoredCrest(s.w.player(p624).?, nth(1).picture());
    var buf: [256]u8 = undefined;
    var want: [256]u8 = undefined;
    var out: std.Io.Writer = .fixed(&buf);
    const cc = choose(3).choose_crest;
    const e = try cc.apply(&s.w, s.w.player(p623).?);
    try cc.writeApplied(p623, e, &out);
    try testing.expectEqualStrings(try std.fmt.bufPrint(&want, "pcmd: crest by 623 (character 1): crest 0 -> {d}", .{nth(3).picture()}), out.buffered());
    out = .fixed(&buf);
    try cc.writeApplied(p623, try cc.apply(&s.w, s.w.player(p623).?), &out);
    try testing.expectEqualStrings(try std.fmt.bufPrint(&want, "pcmd: crest by 623 (character 1): crest {d} -> {d} (unchanged)", .{ nth(3).picture(), nth(3).picture() }), out.buffered());
    out = .fixed(&buf);
    const taken = choose(1).choose_crest;
    try testing.expectError(error.Taken, taken.apply(&s.w, s.w.player(p623).?));
    try taken.writeRefused(p623, error.Taken, &out);
    try testing.expectEqualStrings(try std.fmt.bufPrint(&want, "pcmd: crest by 623 crest {d} refused: Taken", .{nth(1).picture()}), out.buffered());
}
