//! The town's building sites (f3init.c init_LoadSiteScene): the bounds of each site scene's objects, recorded once by
//! its name as the town's start loads it, where the roads and the buildings' foundations go (rdroad.c).

const Vector = @import("vector.zig").Vector;

/// the sites a town can have, one per site group of init_LoadSiteScene's callers, whatever the town's scene
pub const count = 16;

/// A building site (ai_BuildSites).
pub const BuildSite = extern struct {
    pub const c_name = "BUILDSITE";

    /// the site scene's name ("bk_..." or "!bk_...")
    name: [0x40]c_char,
    /// the corners of the box round its objects
    min: Vector,
    max: Vector,
};
