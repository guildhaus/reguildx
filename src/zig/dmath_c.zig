//! include/dmath.h: the deterministic math (src/zig/dmath/dmath.zig) for the C half, which include/dmath.h
//! makes every C unit of the game call in place of the C runtime's.

const dmath = @import("dmath");

export fn dm_sin(x: f64) callconv(.c) f64 {
    return dmath.sin(x);
}

export fn dm_cos(x: f64) callconv(.c) f64 {
    return dmath.cos(x);
}

export fn dm_tan(x: f64) callconv(.c) f64 {
    return dmath.tan(x);
}

export fn dm_atan(x: f64) callconv(.c) f64 {
    return dmath.atan(x);
}

export fn dm_atan2(y: f64, x: f64) callconv(.c) f64 {
    return dmath.atan2(y, x);
}

export fn dm_acos(x: f64) callconv(.c) f64 {
    return dmath.acos(x);
}

export fn dm_log10(x: f64) callconv(.c) f64 {
    return dmath.log10(x);
}

export fn dm_sinf(x: f32) callconv(.c) f32 {
    return dmath.sinf(x);
}

export fn dm_cosf(x: f32) callconv(.c) f32 {
    return dmath.cosf(x);
}

export fn dm_tanf(x: f32) callconv(.c) f32 {
    return dmath.tanf(x);
}

export fn dm_lrintf(x: f32) callconv(.c) c_long {
    return dmath.lrintf(x);
}
