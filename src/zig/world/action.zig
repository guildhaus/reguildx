//! The bodies' actions (ch.c): each body's queue of walks, animations, turns and scene changes, run one step a frame
//! from its head. The town's actions are the World's pool ch_Queue; the presentation's (inside a building, the
//! drawing's own figures) take records of the same type from a pool of each machine's own, ch_PresQueue, which
//! neither the save nor netsum reads.

const std = @import("std");
const Vector = @import("vector.zig").Vector;
const Ref = @import("ref.zig").Ref;
const Body = @import("body.zig").Body;

/// the World's pool
pub const count = 2000;

/// a neighbour in the body's queue by its slot in the action's own pool
pub const Slot = enum(i32) {
    pub const c_prefix = "CH_SLOT_";
    none = 0,
    _,

    pub fn index(s: Slot) ?u32 {
        return if (s == .none) null else @intCast(@backingInt(s) - 1);
    }
};

/// the action types (ch_ActDefinitionsTbl) whose data is a variant of KindData
pub const types = struct {
    pub const anim_once = 0x00;
    pub const turn = 0x07;
    pub const play = 0x17;
    pub const walk = 0x2d;
    pub const play_shown = 0x2e;
    pub const sit_down = 0x2f;
    pub const take_object = 0x31;
    pub const drop_object = 0x32;
    pub const move = 0x33;
    pub const gate = 0x34;
    pub const set_visible = 0x37;
    pub const fade = 0x38;
    pub const walk_to_dummy = 0x39;
    pub const walk_cells = 0x3a;
    pub const wait = 0x3b;
};

/// ch_ActionCallbacks (include/ch.h CH_CB_*) whose data is a variant of CallbackData
pub const callbacks = struct {
    pub const sound = 1;
    pub const script = 2;
    pub const script_int = 3;
    pub const hit = 5;
    pub const lay_bomb = 6;
    pub const throw_bomb = 7;
    pub const cheer = 8;
    pub const pick_up = 9;
    pub const duel_shot = 11;
};

pub const Action = extern struct {
    pub const c_name = "CHACTION";
    pub const c_anonymous = .{ "kind_data", "callback_data" };

    /// its update is its type's (ch_ActDefinitionsTbl), the original's function pointer; 0 a free record
    in_use: u8,
    /// the index into ch_ActDefinitionsTbl
    type: u8,
    /// the body's queue it is in, CH_LIST_*
    queue: u8,
    /// a parked walk's scene changes (0x33, 0x34) still ahead of it in the shared queue
    moves_ahead: u8,
    /// CH_CB_*, called when the animation reaches callback_frame
    callback: u8,
    callback_frame: u8,
    /// set once the action's initial wait for a free slot is over (ch_ActStandUp); ch_ActAnim returns it while its
    /// animation runs
    started: u8,
    stop: i8,
    /// updates so far
    count: i32,
    body: Ref(Body),
    prev_slot: Slot,
    next_slot: Slot,
    /// a presentation action's scene: it is dropped once the body left it
    pres_scene: i32,
    /// the animation it plays
    anim_name: [0x88]c_char,
    kind_data: KindData,
    callback_data: CallbackData,

    pub fn netsumVariant(a: *const Action, comptime field: []const u8) ?[]const u8 {
        if (comptime std.mem.eql(u8, field, "callback_data")) return switch (a.callback) {
            callbacks.sound => "sound",
            callbacks.script, callbacks.script_int => "script",
            callbacks.hit => "hit",
            callbacks.lay_bomb => "pot",
            callbacks.throw_bomb => "bomb",
            callbacks.cheer => "cheer",
            callbacks.pick_up => "pick_up",
            callbacks.duel_shot => "shot",
            else => null,
        };
        if (comptime !std.mem.eql(u8, field, "kind_data")) @compileError("Action has no union " ++ field);
        return switch (a.type) {
            types.anim_once => "anim_once",
            types.turn => "turn",
            types.play, types.play_shown => "play",
            types.walk, types.walk_cells => "walk",
            types.sit_down => "sit",
            types.take_object, types.drop_object => "hand_object",
            types.move => "move",
            types.gate => "gate",
            types.set_visible => "visibility",
            types.fade => "fade",
            types.walk_to_dummy => "walk_to_dummy",
            types.wait => "wait",
            else => null,
        };
    }
};

/// A type's own data. The queuing (ch_InsertAction, ch_AddAction) copies its arguments into queued_args, which the
/// variants' first fields take in their order.
pub const KindData = extern union {
    queued_args: [5]i32,
    /// what ch_InsertAction queues for an undeclared type: its number
    anim_once: extern struct {
        type: i32,
    },
    turn: extern struct {
        degrees: i32,
        /// the angle is the world's about the z axis, not the body's own
        absolute: i32,
        /// the final angles
        rot: Vector,
        started: i8,
    },
    play: extern struct {
        /// -1 until stopped
        times: i32,
        /// 0 keeps the slot's
        speed: f32,
    },
    /// a walk to a cell (0x2d), or along cells the caller filled (0x3a)
    walk: Walk,
    sit: extern struct {
        /// set by chc_SitDownAtOnce
        at_once: i32,
    },
    /// the take (0x31) and the drop (0x32) of a hand's object
    hand_object: extern struct {
        /// the animation frame the hand takes or drops it at, 99999999 once it did
        frame: i32,
        /// ch_SetHandObject's hand: 1 the left, 2 the right
        hand: i32,
        /// the object's model
        object: [0x40]c_char,
    },
    /// the move to another scene
    move: extern struct {
        /// its key (ch.c ch_SceneKey)
        scene: i32,
        /// the body's group and script group there
        group: i32,
        script_group: i32,
        /// pos holds the place
        has_pos: i8,
        pos: Vector,
        /// else the dummy it arrives at, "dummy_EINGANG" when empty or not found
        spot: [0x80]c_char,
    },
    /// a gate's use, which queues the move through it
    gate: extern struct {
        /// the gate's name
        name: [0x40]c_char,
        /// the move's scene, by its key (ch.c ch_SceneKey)
        scene: i32,
        group: i32,
        script_group: i32,
        /// the move's spot
        spot: [0x80]c_char,
    },
    visibility: extern struct {
        shown: i32,
    },
    fade: extern struct {
        fade_in: i32,
        /// tb_GameTicks less 1 at its start
        start: f32,
    },
    walk_to_dummy: extern struct {
        /// the scene whose dummies it picks from, by its key (ch.c ch_SceneKey)
        scene: i32,
    },
    wait: extern struct {
        /// ticks
        length: i32,
        /// tb_GameTicks at its start
        start: i32,
    },
};

pub const Walk = extern struct {
    /// the cell walked to, and its scene
    x: i32,
    z: i32,
    scene: i32,
    /// its path, path_len cells of it: searched at its start alone, it is not made again
    path: Ref(WalkPath),
    path_len: i32,
    /// the next path cell
    cur: i32,
    retries: u8,
    started: i32,
    /// the turn still to do; < 0 left, > 0 right
    angle: f32,
    /// the distance to the next path cell when it was taken
    dist: f32,
    /// the body to walk to, found by tname; the save writes it freed
    target: Ref(Body),
    tname: [0x10]c_char,
    /// the angles it turns to
    rot: Vector,
    /// the world position of the next path cell
    end: Vector,
    /// the target's position when the path was made
    tpos: Vector,
    dest: Vector,
    /// tb_GameTicks of the last failed path search, -1 none
    retry_at: i32,
    /// CH_WALK_*
    flags: i32,
};

/// a walk path's cells at most: a search's thinned path (path_Find's 0x200 cells at most) and, when a walk searches
/// anew round the bodies in its way, the rest of its path after it (ch.c ch_GetNewPath, at most 0x400 cells)
pub const path_cells = 0x600;
/// the pool's paths: one a walking body; 5 times the most a long game held at once
pub const path_count = 256;
/// the presentation's pool's
pub const local_path_count = 64;

/// A cell of a walk path on its scene's walk map.
pub const PathCell = extern struct {
    pub const c_name = "CHPATHPT";
    pub const c_by_value = true;

    x: u8,
    z: u8,
};

/// A walk's path cells, a record of the pool ch_WalkPaths, or of the presentation's after it (ch_LocalWalkPaths), by
/// the walk's reference (Walk.path). A free one's cells are zero.
pub const WalkPath = extern struct {
    pub const c_name = "CHWALKPATH";
    /// what netsum names a reference to it by (reflect.zig)
    pub const stable_id = "action";
    pub const netsum_hashed = .{"cells"};

    cells: [path_cells]PathCell,
    /// the slot of the action whose walk holds it, plus 1; 0 free
    action: i32,
    generation: u16,

    pub fn netsumUsed(r: *const WalkPath) bool {
        return r.action != 0;
    }
};

/// The frame callback's own data (CH_CB_*). The fighters are named by netId (cm_FindFighter).
pub const CallbackData = extern union {
    sound: extern struct {
        sample: [0x40]c_char,
    },
    /// an animation script's run (chc.c)
    script: extern struct {
        /// EVTSCRIPT.group
        group: i32,
        arg: i32,
        name: [0x5f]c_char,
    },
    /// a fight's hit, queued on the hitter
    hit: extern struct {
        /// -1 none
        victim: i32,
        hitter: i32,
        /// 0 for a miss
        damage: i32,
        /// the netId of the hitter's side leader (the attacker's: the defenders' pain voices)
        side_id: i32,
    },
    /// the pot laid in a fight
    pot: extern struct {
        thrower: i32,
        /// the place aimed at
        x: i32,
        y: i32,
    },
    /// the bomb thrown in a fight
    bomb: extern struct {
        thrower: i32,
        /// the place aimed at
        x: i32,
        y: i32,
    },
    /// the duel's pistol shot
    shot: extern struct {
        /// 0 the left duellist (cm_DuelLeftPtr), 1 the right: he shoots at the other
        shooter_side: i32,
    },
    cheer: extern struct {
        fighter: i32,
    },
    /// the object: CH_ACTION_OBJECT
    pick_up: extern struct {
        fighter: i32,
    },
};

/// the names and values reflect.putRecordAs puts, for the tests
const TestRow = struct {
    local: bool = false,
    n: usize = 0,
    names: [64][]const u8 = undefined,
    v: [64]u32 = undefined,
    loc: [64]bool = undefined,

    pub fn put(r: *TestRow, name: [*:0]const u8, _: i16, comptime _: enum { int, uint, hex, float, str }, v: u32) void {
        r.names[r.n] = std.mem.span(name);
        r.v[r.n] = v;
        r.loc[r.n] = r.local;
        r.n += 1;
    }

    pub fn str(r: *TestRow, name: [*:0]const u8, _: []const u8) void {
        r.put(name, -1, .str, 0);
    }

    fn value(r: *const TestRow, name: []const u8) ?u32 {
        for (r.names[0..r.n], r.v[0..r.n]) |n, v| if (std.mem.eql(u8, n, name)) return v;
        return null;
    }
};

const test_globals = [_]@import("c_header.zig").Global{
    .{ .c_name = "action_test_Bodies", .T = [2]Body },
    .{ .c_name = "action_test_WalkPaths", .T = [1]WalkPath },
};

comptime {
    if (@import("builtin").is_test) @import("storage.zig").exportAll(&test_globals);
}

fn testRow(a: *const Action) TestRow {
    var r: TestRow = .{};
    @import("reflect.zig").putRecordAs(&r, &test_globals, Action, a, "act.");
    return r;
}

test "the callbacks no scripted run reaches put their variant: a script's with its argument, a pot's, a pick-up's" {
    var a = std.mem.zeroes(Action);
    a.in_use = 1;
    a.type = types.play_shown;
    a.kind_data = .{ .play = .{ .times = 2, .speed = 0 } };

    a.callback = callbacks.script_int;
    a.callback_data = .{ .script = .{ .group = 3, .arg = 77, .name = @splat(0) } };
    var r = testRow(&a);
    try std.testing.expectEqual(@as(?u32, 2), r.value("act.play.times"));
    try std.testing.expectEqual(@as(?u32, 3), r.value("act.script.group"));
    try std.testing.expectEqual(@as(?u32, 77), r.value("act.script.arg"));
    try std.testing.expect(r.value("act.script.name") != null);

    a.callback = callbacks.lay_bomb;
    a.callback_data = .{ .pot = .{ .thrower = 1234, .x = 5, .y = 6 } };
    r = testRow(&a);
    try std.testing.expectEqual(@as(?u32, 1234), r.value("act.pot.thrower"));
    try std.testing.expectEqual(@as(?u32, 6), r.value("act.pot.y"));
    try std.testing.expectEqual(@as(?u32, null), r.value("act.script.arg"));

    a.callback = callbacks.pick_up;
    a.callback_data = .{ .pick_up = .{ .fighter = 4321 } };
    r = testRow(&a);
    try std.testing.expectEqual(@as(?u32, 4321), r.value("act.pickUp.fighter"));
}

test "a stand-up holds its animation alone; a wait's start is shared" {
    var a = std.mem.zeroes(Action);
    a.in_use = 1;
    a.type = 0x30;
    var r = testRow(&a);
    try std.testing.expect(r.value("act.animName") != null);
    try std.testing.expectEqual(@as(?u32, null), r.value("act.play.times"));

    a.type = types.wait;
    a.kind_data = .{ .wait = .{ .length = 500, .start = 99 } };
    r = testRow(&a);
    try std.testing.expectEqual(@as(?u32, 99), r.value("act.wait.start"));
    for (r.loc[0..r.n]) |l| try std.testing.expect(!l);
}

test "an action's body is its record's slot (the body's id), one deleted since names none" {
    const bodies = @import("storage.zig").get(test_globals[0]);
    bodies[1] = std.mem.zeroes(Body);
    bodies[1].id = 1;
    bodies[1].generation = 4;
    var a = std.mem.zeroes(Action);
    a.in_use = 1;
    a.type = types.wait;
    a.body = .of(bodies, &bodies[1]);
    try std.testing.expectEqual(@as(?u32, 1), testRow(&a).value("act.body"));
    bodies[1].generation = @import("ref.zig").nextGeneration(bodies[1].generation);
    try std.testing.expectEqual(@as(?u32, @import("reflect.zig").ref_dead), testRow(&a).value("act.body"));
}

test "a walk's path is named by its action's slot, a free one by none" {
    const paths = @import("storage.zig").get(test_globals[1]);
    paths[0] = std.mem.zeroes(WalkPath);
    paths[0].action = 8;
    paths[0].generation = 2;
    var a = std.mem.zeroes(Action);
    a.in_use = 1;
    a.type = types.walk;
    a.kind_data = .{ .walk = std.mem.zeroes(Walk) };
    a.kind_data.walk.path = .of(paths, &paths[0]);
    var r = testRow(&a);
    try std.testing.expectEqual(@as(?u32, 8), r.value("act.walk.path"));

    a.kind_data.walk.path = .none;
    r = testRow(&a);
    try std.testing.expectEqual(@as(?u32, 0xffff_ffff), r.value("act.walk.path"));
}
