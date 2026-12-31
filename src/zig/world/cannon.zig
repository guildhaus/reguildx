//! The cannons: the shot a computer aims (src/aicannon.c ai_AimCannon) in its character's choice and fires in its
//! execute, on every machine.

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
