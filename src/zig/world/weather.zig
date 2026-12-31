//! The day's weather and the wind (src/sv.c sv_SetupWeather, src/shot.c): the hours' clouds, thunder and wind rose
//! the day's roll gives every machine alike, and the wind state the cannon balls fly through. The save keeps both
//! (ls.c ls_WriteEnvironment, shot.c ai_SaveWind).

pub const hours = 24;

/// The day's weather by the hour (sv_Weather).
pub const Weather = extern struct {
    pub const c_name = "SVWEATHER";

    /// 0, 0x95 / 0x96, 499 / 500 or 999 / 1000; the low bit halves the rain under snow
    clouds: [hours]u32,
    /// the thunder (0 .. 2, 3 frequent): only at 999 / 1000 clouds out of winter weather
    storm: [hours]u32,
    /// the wind's direction, sin of its angle; ai_InitWind turns it round in place, the rain and snow lean with it
    wind_x: [hours]f32,
    /// cos of the angle
    wind_y: [hours]f32,
};

/// The wind (ai_EffectState): ai_InitWind rolls it with the day's weather, ai_UpdateWind moves it at the minute step
/// and makes the wind a cannon ball takes (ai_DefaultEffect) from it.
pub const Wind = extern struct {
    pub const c_name = "EFFECTSTATE";

    /// the clock of the last update, an AITIME spread to ints
    year: i32,
    hour: i32,
    min: i32,
    /// the hour's direction, x and z: the day's wind rose as sv_SetupWeather rolled it
    dir_x: [hours]f32,
    dir_z: [hours]f32,
    /// the hour's least strength
    base: [hours]f32,
    /// the hour's gusts, which the angle's sine scales
    gust: [hours]f32,
    /// how fast the angle turns in the hour, per hour
    phase: [hours]f32,
    angle: f32,
};
