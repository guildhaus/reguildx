//! The bodies' actions (ch.c): each body's queue of walks, animations, turns and scene changes, run one step a frame
//! from its head. The town's actions are the World's pool ch_Queue; the presentation's (inside a building, the
//! drawing's own figures) take records of the same type from a pool of each machine's own, ch_PresQueue, which
//! neither the save nor netsum reads.

const Vector = @import("vector.zig").Vector;

/// the World's pool
pub const count = 2000;

/// a body by its ch_List index
pub const Body = enum(i32) {
    pub const c_prefix = "CH_BODY_";
    none = 0,
    _,

    pub fn index(b: Body) ?u32 {
        return if (b == .none) null else @intCast(@backingInt(b) - 1);
    }
};

/// a neighbour in the body's queue by its slot in the action's own pool
pub const Slot = enum(i32) {
    pub const c_prefix = "CH_SLOT_";
    none = 0,
    _,

    pub fn index(s: Slot) ?u32 {
        return if (s == .none) null else @intCast(@backingInt(s) - 1);
    }
};

pub const Action = extern struct {
    pub const c_name = "CHACTION";
    pub const c_anonymous = .{ "data", "anim", "cue" };

    /// its update is its type's (ch_ActDefinitionsTbl), the original's function pointer; 0 a free record
    in_use: u8,
    pad01: [3]u8,
    /// the frame callback (CH_CB_*), called when the animation reaches callback_frame
    callback: u8,
    pad05: [3]u8,
    callback_frame: u8,
    /// the index into ch_ActDefinitionsTbl; '-' (0x2d) a walk
    type: u8,
    /// the body's queue it is in, CH_LIST_*
    list: u8,
    /// a parked walk's scene changes queued before it (0x33, 0x34)
    moves: u8,
    /// updates so far
    count: i32,
    /// set once the action's initial wait for a free slot is over (ch_ActStandUp); ch_ActAnim returns it while its
    /// animation runs
    started: u8,
    body: Body,
    /// turn actions: the final angles
    rot: Vector,
    prev_slot: Slot,
    next_slot: Slot,
    /// a presentation action's scene: it is dropped once the body left it
    pres_scene: i32,
    data: Data,
    u: Kind,
    anim: Anim,
    cue: Cue,
    stop: i8,
};

/// ch_InsertAction's varargs, and what some kinds keep past them
pub const Data = extern union {
    pub const c_anonymous = .{ "fade", "reason", "script" };

    args: [0x30]i32,
    fade: extern struct {
        pad30f: [8]i32,
        /// the time the fade (0x38) started
        fstart: f32,
    },
    reason: extern struct {
        pad30w: [0x10]i32,
        /// the reason the action was queued (cm_ExChrGotoBuilding copies its message's G17GOTOMSG.reason: "Unfall",
        /// "Pest", "RndGeselle")
        why: [0x20]c_char,
    },
    script: extern struct {
        pad30: [0x18]i32,
        /// the script an animation-script action runs
        script_name: [0x5f]c_char,
    },
};

pub const Kind = extern union {
    /// the animation
    name: [0x88]c_char,
    turn: extern struct {
        started: i8,
    },
    /// the scene change '3' (0x33): args[1] / args[2] name a building and its object, the load puts their scene
    /// universe into args[0] and here
    scene: extern struct {
        pad0f0: [0x20]i32,
        universe: i32,
    },
    walk: Walk,
    /// the gate and object actions (ch_UseGate, ch_ActTakingObject ..)
    obj: extern struct {
        name: [0x40]c_char,
        /// the object's or the gate's name
        name2: [0x40]c_char,
        /// a gate: the target scene and group of the move it queues
        scene: i32,
        group: i32,
    },
};

pub const Walk = extern struct {
    /// the cells of its path (CH_WALK_PATH)
    path_len: i32,
    pad0f4: i32,
    /// the next path cell
    cur: i32,
    pad0fc: i32,
    /// the walk animation's frame of the last step sound
    lastframe: u8,
    /// the walk animation started
    started: i32,
    /// the turn still to do; < 0 left, > 0 right
    angle: f32,
    /// the distance to the next path cell when it was taken
    dist: f32,
    /// the body to walk to, its ch_List index (-1 none), found by tname
    target: i32,
    /// its name (CH_WALK_TARGET)
    tname: [0x10]c_char,
    /// the world position of the last path cell
    end: Vector,
    pad130: i32,
    /// the target's position when the path was made
    tpos: Vector,
    pad140: i32,
    dest: Vector,
    pad150: i32,
    /// ch_Time of the last failed path search, -1 none
    retry_at: i32,
    retries: u8,
    pad15c: i32,
    /// CH_WALK_*
    flags: i32,
};

pub const Anim = extern union {
    /// a play action's (ch_ActPlay, 0x2e; the fight's hits too) animation speed, 0 keeps the slot's
    speed: f32,
    /// a gate (ch_UseGate): the scriptGroup of the move it queues
    move_script_group: i32,
};

/// the data of the frame callbacks and of the moves
pub const Cue = extern union {
    /// animation-script actions (chc.c)
    script_action: extern struct {
        /// EVTSCRIPT.group of the script it runs
        group: i32,
        arg: i32,
        pad184: [2]i32,
        /// bit 0: set by chc_SitDownAtOnce
        flags: i32,
    },
    /// move actions: where to place the body
    move: extern struct {
        has_pos: i8,
        pos: Vector,
    },
    /// the fight's hit (cm_HitAction, queued on the hitter): the fighters by netId (cm_FindFighter), -1 none
    hit: extern struct {
        victim: i32,
        hitter: i32,
        /// 0 for a miss
        damage: i32,
        /// the netId of the hitter's side leader (the attacker's: the defenders' pain voices)
        side_id: i32,
    },
    /// the pot thrown in a fight (cm_LayBombAction)
    pot: extern struct {
        victim: i32,
        thrower: i32,
        /// the place aimed at
        x: i32,
        y: i32,
    },
    /// the bomb thrown in a fight (cm_ThrowBombAction)
    bomb: extern struct {
        thrower: i32,
        x: i32,
        y: i32,
        side_id: i32,
    },
    /// the duel's pistol shot (cm_DuelShotAction)
    shot: extern struct {
        /// 0 the left duellist (cm_DuelLeftPtr), 1 the right: he shoots at the other
        shooter_side: i32,
    },
    /// a fighter's cheer (cm_CheerAction)
    cheer: extern struct {
        fighter: i32,
    },
    /// the pick-up of a lying object (cm_PickUpAction); the object: CH_ACTION_OBJECT
    pick_up: extern struct {
        fighter: i32,
    },
};

comptime {
    const layout = @import("layout.zig");
    if (layout.sizeOf(Action) != 0x194) @compileError("Action: not the save's 0x194 bytes");
    if (layout.offsetOf(Action, "u") != 0xf0 or layout.offsetOf(Action, "cue") != 0x17c)
        @compileError("Action: not the save's offsets");
}
