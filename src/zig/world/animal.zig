//! The animals of the town (src/anm.c): dogs, cats, birds and the farm animals that walk between the buildings. Every
//! machine steps them alike per tick on a generator and a clock of their own; their bodies are beside the records by
//! their place (anm.c anm_Bodies), as a character's.

const Vector = @import("vector.zig").Vector;

/// the records of anm_Animals (anm.h ANM_MAX)
pub const count = 32;

/// An animal (anm_Animals).
pub const Animal = extern struct {
    pub const c_name = "ANMREC";

    /// 0 .. 7, anm.c anm_KindNames
    kind: i32,
    /// of a bird: the coordinates collected, 3 per building; -1 none yet
    n_points: i32,
    /// 1: to be removed (anm_RemoveAnimal)
    remove: u8,
    /// 1 once its fade out is queued (anm_Update)
    fading: u8,
    /// where it was created
    pos: Vector,
    /// anm_Clock at its creation (anm_NewAnimal)
    birth: u32,
};
