//! The carts' routes: the stops a cart goes round, what it loads and unloads at each (src/rt.c, rt_cargo.c, the
//! message that sets a route, cm.c cm_ExSetRoute).

/// A building has at most three carts (gm_BuildingCarts), each with one route.
pub const count = 3 * 256;
/// the route editor's marks (rt.c rt_Marks)
pub const max_stops = 8;
/// the goods a stop loads, and those it unloads: the route editor's slots
pub const max_cargo = 3;

pub const Cargo = extern struct {
    pub const c_name = "RTCARGO";

    /// the good's object prototype, 0 none
    good: i32,
    amount: i32,
};

pub const Stop = extern struct {
    pub const c_name = "RTSTOP";

    /// the building's id, -1 none yet
    building: i32,
    load: [max_cargo]Cargo,
    unload: [max_cargo]Cargo,
};

pub const Route = extern struct {
    pub const c_name = "RTROUTE";

    stops: [max_stops]Stop,
    stop_count: u8,
    /// held by a cart; a free route is no state
    used: bool,
    generation: u16,

    /// a slot's generation counts its reuses in this process, which a load does not set back
    pub const netsum_local = .{"generation"};

    pub fn netsumUsed(r: *const Route) bool {
        return r.used;
    }
};
