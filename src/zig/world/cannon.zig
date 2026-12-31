//! The cannons: the shot a computer aims (src/aicannon.c ai_AimCannon) in its character's choice and fires in its
//! execute, and the balls in flight (src/gv.c, src/shot.c), which every machine flies and lands alike.

const Vector = @import("vector.zig").Vector;

/// The computer's aimed shot (ai_CannonShot): ai_AimCannon fills it, ai_FireCannon fires it when the shooter and the
/// cannon still match.
pub const AimedShot = extern struct {
    pub const c_name = "G9SHOT";

    /// the shooter's netId, -1 none
    who: i32,
    /// the cannon building's id, -1 none
    bld: i32,
    /// the barrel's mouth the balls start from
    start: Vector,
    /// the barrel's direction
    barrel: Vector,
    /// the barrel's side and up, which spread a salvo's balls
    side: Vector,
    up: Vector,
    /// the elevation in percent of the cannon's range
    elevation: i32,
    /// the cannon type (ai_CannonBalls)
    kind: i32,
    /// the salvo's balls, 1 .. 3
    balls: i32,
    /// what the salvo costs and the goods it takes (gv_CannonCost)
    cost: i32,
    goods: i32,
};

/// the balls of a salvo, a slot's parts
pub const salvo = 3;
/// the effect slots, one per cannon in use
pub const slot_count = 8;

/// A velocity: its direction times its speed, and the speed.
pub const Velocity = extern struct {
    pub const c_name = "SHOTVEL";
    pub const c_by_value = true;

    v: Vector,
    speed: f32,
};

/// The wind on a ball (ai_DefaultEffect at the shot): its direction and strength.
pub const ShotWind = extern struct {
    pub const c_name = "EFFECTREC";
    pub const c_by_value = true;

    pos: Vector,
    /// 25 at the start, clamped to 0 .. 60 for a ball
    scale: f32,
};

/// A cannon ball in flight (ai_InitShot builds it, ai_StepShot moves it). Meters and seconds; the positions are in
/// the world's units, inches.
pub const Shot = extern struct {
    pub const c_name = "SHOTREC";
    pub const c_by_value = true;

    /// the barrel's direction times the speed: charge / mass * 0.1
    vel_start: Velocity,
    vel: Velocity,
    pos_start: Vector,
    pad2c: f32,
    pos: Vector,
    pad3c: f32,
    /// the wind at the shot, its vector scaled by the clamped scale
    wind: ShotWind,
    /// the drag area: the sphere's 2 pi size^2
    area: f32,
    /// volume * density
    mass: f32,
    /// 0.5 * mass * v^2 at the landing, 0 when it left the map
    energy: f32,
    /// 0 free, 1 in flight, 2 landed, 3 left the height map
    state: i32,
    /// the flight steps made; ai_ScatterShot works only before the first
    steps: u32,
};

/// A cannon's effect slot (gv_Effects): its balls in flight and what its salvos have left to fire.
pub const EffectSlot = extern struct {
    pub const c_name = "GVEFFECT";

    /// the cannon building's id, -1 free
    id: i32,
    /// 2 balls in flight, 4 to be released when they are down
    flags: i32,
    /// by the salvo's balls (1 .. 3): what a salvo takes off, back up to 1.0 by the minute
    charge: [salvo]f32,
    /// the slow flight step (ai_StepShotSlow); only a save sets it
    slow: i32,
    parts: [salvo]Shot,
    /// nonzero while a part holds a ball, cleared when it is down
    busy: [salvo]i32,
};
