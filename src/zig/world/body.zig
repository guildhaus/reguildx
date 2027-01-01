//! The bodies (ch.c): the figures of the people and animals that walk and act in the town, its buildings and the
//! fights, each the record of its slot. Two tables whose slots run on from one to the other: ch_Bodies,
//! the shared slots' records, which every machine creates, moves and deletes alike (World), and ch_LocalBodies, the
//! slots of each machine's own figures (View: a display script's figures, a stand-in, a cutscene's copies, a shown
//! fight's copies after its end). A body's drawing, its engine objects and animations, is its puppet, beside it by
//! the slot (ch.c ch_Puppet).

const Ref = @import("ref.zig").Ref;
const Vector = @import("vector.zig").Vector;
const action = @import("action.zig");

/// the shared slots, the original's list of bodies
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

/// An animation's name as the engine's cache knows it, "" none.
pub const AnimName = [0x40]c_char;

/// Where an animation stands: its key frame, the one it blends to and the ticks into the key frame, its blend
/// weight's fade and the flags that loop, reverse, stop and play it. The engine's slot holds the same (D3ANIMSLOT),
/// the animation's data by the name.
pub const AnimClock = extern struct {
    pub const c_name = "CHANIMCLOCK";
    pub const c_by_value = true;

    name: AnimName,
    frame: i32,
    next_frame: i32,
    sub_frame: i32,
    /// the frame and sub-frame the root motion was last applied at
    last_frame: i32,
    last_sub: i32,
    /// the fraction of a tick the last step carried over
    frame_time: f32,
    /// the ticks a step moves on
    speed: f32,
    weight: f32,
    /// the weight's fade from fade_from at fade_start to fade_to at fade_end, in the engine's ms (d3_Time); none
    /// while the two times are equal
    fade_start: i32,
    fade_end: i32,
    fade_from: f32,
    fade_to: f32,
    /// the root's place within stop_radius of which a walk's animation stops
    stop_pos: Vector,
    stop_radius: f32,
    /// the loops left, the direction and loop bits, as the engine's slot keeps them (D3ANIMFLAGS' first word)
    flags: u32,
    /// the root motion it applies (D3ANIMFLAGS' second word)
    root_flags: u32,
    /// whether it plays, stops at stop_pos and has stopped there (D3ANIMFLAGS' third word)
    play_flags: u32,
};

/// the animation slots of a body's model: the engine starts an animation in the first free one
pub const anim_slot_count = 3;

/// Where a turn's path stands: the key it left, the one it goes to and the ticks since the key.
pub const TurnClock = extern struct {
    pub const c_name = "CHTURNCLOCK";
    pub const c_by_value = true;

    key: i32,
    next: i32,
    time: i32,
    frame_time: f32,
    /// the ticks a step moves on
    speed: f32,
    /// the loops left, the direction and loop bits (D3ANIMFLAGS' first word)
    flags: u32,
    /// whether it plays, and its tangents' bits (D3ANIMFLAGS' third word)
    play_flags: u32,
};

/// What a turn's path was made of, which a load makes it again from (ch.c ch_PutAnims): its two keys' time in
/// frames, the angles its last key turns by, and the body's place and angles at its start, which the keys are
/// relative to.
pub const TurnPath = extern struct {
    pub const c_name = "CHTURNPATH";
    pub const c_by_value = true;

    frames: i32,
    end_rot: Vector,
    pos: Vector,
    rot: Vector,
};

/// What a blend from one animation into the next was made of, which a load makes it again from (ch.c
/// ch_PutAnims): the animation and key frame it starts at, the one it ends at ("" the mesh's rest pose) and its
/// length in ticks.
pub const Blend = extern struct {
    pub const c_name = "CHBLEND";
    pub const c_by_value = true;

    from: AnimName,
    from_frame: i32,
    to: AnimName,
    to_frame: i32,
    length: i32,
};

/// The place of the cart a body draws in the town.
pub const CartPlace = extern struct {
    pub const c_name = "CHCARTPLACE";
    pub const c_by_value = true;

    pos: Vector,
    rot: Vector,
    /// the body's place at the cart's last move
    body_pos: Vector,
};

/// What a body's animations and the things they move stand at after a step, in the town and in a fight: the
/// shared code writes them and the engine's step of the objects steps them in the record (ch.c, anim_clock.zig).
/// Elsewhere all of it is none: inside a building the animations are each machine's presentation.
pub const Animation = extern struct {
    pub const c_name = "CHANIMATION";
    pub const c_by_value = true;

    /// the model's slots by their index, a free one's name ""
    slots: [anim_slot_count]AnimClock,
    /// the slot + 1 of the animation that moves the body, 0 none
    main: u8,
    /// the slot + 1 of the blend from the last animation into main, 0 none
    morph: u8,
    /// the slot + 1 of the sitting animation, 0 none
    sit: u8,
    /// the animation to start when main ends
    next: AnimName,
    /// the times next plays: its start's loop count, 1 once
    next_loops: i8,
    turning: bool,
    turn: TurnClock,
    turn_path: TurnPath,
    carting: bool,
    cart: CartPlace,
    /// what the blend in morph was made of: its length delays main's next animation, and the turns and walk ends
    /// that wait for it
    blend: Blend,
};

pub const Body = extern struct {
    pub const c_name = "CHARACTER";
    /// what netsum names a reference to it by (reflect.zig)
    pub const stable_id = "id";

    /// its slot while the record is a body (ch.h ch_Listed), -1 free
    id: i32 = -1,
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
    /// its place and angles as the shared code set them (ch.c ch_MoveBody, ch_TurnBody) and, in the town and in a
    /// fight, as its animations' root motion and its turn moved them in the objects' step (anim_clock.zig); its engine
    /// object follows. Inside a building only its engine object moves further, each machine's presentation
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
    anim: Animation,
};
