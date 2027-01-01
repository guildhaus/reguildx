//! The bodies (ch.c): the figures of the people and animals that walk and act in the town, its buildings and the
//! fights, each the record of its slot in ch_List. Two tables whose slots run on from one to the other: ch_Bodies,
//! the shared slots' records, which every machine creates, moves and deletes alike (World), and ch_LocalBodies, the
//! slots of each machine's own figures (View: a display script's figures, a stand-in, a cutscene's copies, a shown
//! fight's copies after its end). A body's drawing, its engine objects and animations, is its puppet, beside it by
//! the slot (ch.c ch_Puppet).

const Ref = @import("ref.zig").Ref;
const Vector = @import("vector.zig").Vector;
const action = @import("action.zig");

/// the shared slots, the original's ch_List
pub const shared_count = 768;
/// each machine's own slots, after the shared ones
pub const local_count = 256;
pub const count = shared_count + local_count;

/// a walk's contacts at most
pub const contact_count = 16;

/// A body met on the way, which a walk goes round.
pub const Contact = extern struct {
    pub const c_name = "CHCONTACT";
    pub const c_by_value = true;

    /// none ends the table
    body: Ref(Body),
    /// ch_GetNewPath's result for it
    flags: i32,
};

/// What a body's walk and actions keep from tick to tick. A presentation runs on the puppet's copy of it (ch.c
/// ch_Walk).
pub const WalkState = extern struct {
    pub const c_name = "CHWALKSTATE";
    pub const c_by_value = true;

    /// the animation frame (the slot's flags.b[0]) the action's frame callback last ran for, -1 none yet
    last_action_frame: i8,
    /// the path cells the contacts stay valid for: a path built round them sets 4, each cell walked takes one, and
    /// the contacts are cleared at 0; no new path is searched while it is above 0
    contact_steps: u8,
    /// the walk animation's speed factor, 0.4 .. 1: lowered the closer a blocking body is, raised by 0.01 each walk
    /// update
    speed_scale: f32,
    contacts: [contact_count]Contact,
};

pub const Body = extern struct {
    pub const c_name = "CHARACTER";
    /// what netsum names a reference to it by (reflect.zig)
    pub const stable_id = "id";

    /// its slot, -1 once deleted
    id: i32,
    generation: u16,
    /// 1 a person, 2 an animal, | 8 a horse
    kind: i32,
    /// the model it was created of
    model: [0x20]c_char,
    /// the model's name before its last '_'
    model_stem: [0x30]c_char,
    /// the model's name after its last '_': the folder and suffix of its animations' files
    anim_set: [0x40]c_char,
    /// the group of the building it is in, compared with a script's group; -1 none
    group: i32,
    /// the group of the script that created or moved it
    script_group: i32,
    /// its scene by its key, alike on every machine (ch.c ch_SceneKey): ch_Scene, ch_SetScene
    scene_key: i32,
    /// the place a load gave it, zero after a move; a walk to it reads it
    load_pos: Vector,
    /// its place and angles as the shared code set them (ch.c ch_TakePlace) and, in the town and in a fight, as the
    /// engine's root motion took it (ch_TakeMotion). Inside a building only its engine object moves further, each
    /// machine's presentation
    pos: Vector,
    rot: Vector,
    /// the CH_* bits (include/ch.h): ch_Flag, ch_SetFlag
    flags: u16,
    walk: WalkState,
    /// the first action of its queue (ch.c ch_Head): a local body's in the presentation's pool
    head: action.Slot,
    /// a factor of its walk animation's speed: 1 at the creation, a fighter's weapon speed * 2/7
    walk_speed: f32,
    /// path_Find's unit type, which selects its terrain costs
    path_type: u8,
    /// the model in its right hand a load gave it
    hand_object: [0x40]c_char,
    /// the names of the objects in its left and right hand and on its head, "" none, as the shared code put them
    /// (ch.c ch_SetHandObject); the puppet holds the objects, which a presentation changes for a while
    hands: [3][0x40]c_char,
    /// where in its building the shared code last sent it (ch.c ch_SendToSpot): the scene object of that name, or
    /// for "" the scene's dummy that spot_key draws; spot_scene is the scene's key, 0 none (the town's). A machine
    /// that shows the building places it there
    spot: [0x40]c_char,
    spot_key: u32,
    spot_scene: i32,
};
