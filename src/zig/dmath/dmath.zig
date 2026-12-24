//! The port's deterministic math: the transcendental functions the game calls, compiled into the exe, so that
//! every machine of a network game gets the same bits from the same arguments.
//!
//! Plain float arithmetic is the same everywhere: the build's target is pentium4 (SSE2, no FMA), clang and zig
//! compute float and double in SSE registers, round each operation to its type and never fuse a multiply and an
//! add (build.zig's C flags: -ffp-contract=off; zig's float mode is strict). Direct3D's x87 precision setting
//! touches none of it. What is not the same everywhere is a function from a DLL: Windows' C runtime
//! (api-ms-win-crt-math, ucrtbase.dll) picks its code by the CPU and changes with the Windows version, and mingw's
//! float variants (asinf, atan2f) are x87 code under Direct3D's precision. zig's own compiler_rt (musl's
//! algorithms) gave the game sin, cos and log10 by the link, but which library wins a name is the toolchain's
//! choice, and acos and atan2 came from the DLL.
//!
//! So the game's C calls these under its own names (include/dmath.h maps sin, cos, ... to dm_*, dmath_c.zig
//! exports them), and the Zig sim imports this module. The code is musl's, as zig 0.17.1 ports it (compiler_rt
//! and std.math), copied here: pure SSE arithmetic, integer bit operations and @sqrt (correctly rounded), no
//! CPU dispatch, no libcall but floor (exact in any library) in the reduction of huge angles. A function the game
//! does not call is not here; include/dmath.h turns a call of the others into a compile error.

const std = @import("std");
const builtin = @import("builtin");
const math = std.math;
const trig = @import("trig.zig");
const rem_pio2 = @import("rem_pio2.zig").rem_pio2;
const rem_pio2f = @import("rem_pio2f.zig").rem_pio2f;

comptime {
    if (builtin.cpu.arch == .x86 and !std.Target.x86.featureSetHas(builtin.cpu.features, .sse2))
        @compileError("dmath: f32 and f64 arithmetic must be SSE2's, not the x87's (its precision setting)");
}

// zig 0.17.1's lib/compiler_rt/sin.zig sin_f64 (musl's sin.c); compiler_rt's float-exception touches left out
pub fn sin(x: f64) f64 {
    var ix = @as(u64, @bitCast(x)) >> 32;
    ix &= 0x7fffffff;

    // |x| ~< pi/4
    if (ix <= 0x3fe921fb) {
        if (ix < 0x3e500000) { // |x| < 2**-26
            return x;
        }
        return trig.sin(x, 0.0, 0);
    }

    // sin(Inf or NaN) is NaN
    if (ix >= 0x7ff00000) {
        return x - x;
    }

    var y: [2]f64 = undefined;
    const n = rem_pio2(x, &y);
    return switch (n & 3) {
        0 => trig.sin(y[0], y[1], 1),
        1 => trig.cos(y[0], y[1]),
        2 => -trig.sin(y[0], y[1], 1),
        else => -trig.cos(y[0], y[1]),
    };
}

// zig 0.17.1's lib/compiler_rt/cos.zig cos_f64 (musl's cos.c)
pub fn cos(x: f64) f64 {
    var ix = @as(u64, @bitCast(x)) >> 32;
    ix &= 0x7fffffff;

    // |x| ~< pi/4
    if (ix <= 0x3fe921fb) {
        if (ix < 0x3e46a09e) { // |x| < 2**-27 * sqrt(2)
            return 1.0;
        }
        return trig.cos(x, 0);
    }

    // cos(Inf or NaN) is NaN
    if (ix >= 0x7ff00000) {
        return x - x;
    }

    var y: [2]f64 = undefined;
    const n = rem_pio2(x, &y);
    return switch (n & 3) {
        0 => trig.cos(y[0], y[1]),
        1 => -trig.sin(y[0], y[1], 1),
        2 => -trig.cos(y[0], y[1]),
        else => trig.sin(y[0], y[1], 1),
    };
}

// zig 0.17.1's lib/compiler_rt/tan.zig tan_f64 (musl's tan.c)
pub fn tan(x: f64) f64 {
    var ix = @as(u64, @bitCast(x)) >> 32;
    ix &= 0x7fffffff;

    // |x| ~< pi/4
    if (ix <= 0x3fe921fb) {
        if (ix < 0x3e400000) { // |x| < 2**-27
            return x;
        }
        return trig.tan(x, 0.0, false);
    }

    // tan(Inf or NaN) is NaN
    if (ix >= 0x7ff00000) {
        return x - x;
    }

    var y: [2]f64 = undefined;
    const n = rem_pio2(x, &y);
    return trig.tan(y[0], y[1], n & 1 != 0);
}

// Small multiples of pi/2 rounded to double precision (sinf, cosf, tanf).
const pio2_1x: f64 = 1.0 * math.pi / 2.0; // 0x3FF921FB, 0x54442D18
const pio2_2x: f64 = 2.0 * math.pi / 2.0; // 0x400921FB, 0x54442D18
const pio2_3x: f64 = 3.0 * math.pi / 2.0; // 0x4012D97C, 0x7F3321D2
const pio2_4x: f64 = 4.0 * math.pi / 2.0; // 0x401921FB, 0x54442D18

// zig 0.17.1's lib/compiler_rt/sin.zig sin_f32 (musl's sinf.c)
pub fn sinf(x: f32) f32 {
    var ix: u32 = @bitCast(x);
    const sign = ix >> 31 != 0;
    ix &= 0x7fffffff;

    if (ix <= 0x3f490fda) { // |x| ~<= pi/4
        if (ix < 0x39800000) { // |x| < 2**-12
            return x;
        }
        return trig.sindf(x);
    }
    if (ix <= 0x407b53d1) { // |x| ~<= 5*pi/4
        if (ix <= 0x4016cbe3) { // |x| ~<= 3pi/4
            if (sign) {
                return -trig.cosdf(x + pio2_1x);
            } else {
                return trig.cosdf(x - pio2_1x);
            }
        }
        return trig.sindf(if (sign) -(x + pio2_2x) else -(x - pio2_2x));
    }
    if (ix <= 0x40e231d5) { // |x| ~<= 9*pi/4
        if (ix <= 0x40afeddf) { // |x| ~<= 7*pi/4
            if (sign) {
                return trig.cosdf(x + pio2_3x);
            } else {
                return -trig.cosdf(x - pio2_3x);
            }
        }
        return trig.sindf(if (sign) x + pio2_4x else x - pio2_4x);
    }

    // sin(Inf or NaN) is NaN
    if (ix >= 0x7f800000) {
        return x - x;
    }

    var y: f64 = undefined;
    const n = rem_pio2f(x, &y);
    return switch (n & 3) {
        0 => trig.sindf(y),
        1 => trig.cosdf(y),
        2 => trig.sindf(-y),
        else => -trig.cosdf(y),
    };
}

// zig 0.17.1's lib/compiler_rt/cos.zig cos_f32 (musl's cosf.c)
pub fn cosf(x: f32) f32 {
    var ix: u32 = @bitCast(x);
    const sign = ix >> 31 != 0;
    ix &= 0x7fffffff;

    if (ix <= 0x3f490fda) { // |x| ~<= pi/4
        if (ix < 0x39800000) { // |x| < 2**-12
            return 1.0;
        }
        return trig.cosdf(x);
    }
    if (ix <= 0x407b53d1) { // |x| ~<= 5*pi/4
        if (ix > 0x4016cbe3) { // |x|  ~> 3*pi/4
            return -trig.cosdf(if (sign) x + pio2_2x else x - pio2_2x);
        } else {
            if (sign) {
                return trig.sindf(x + pio2_1x);
            } else {
                return trig.sindf(pio2_1x - x);
            }
        }
    }
    if (ix <= 0x40e231d5) { // |x| ~<= 9*pi/4
        if (ix > 0x40afeddf) { // |x| ~> 7*pi/4
            return trig.cosdf(if (sign) x + pio2_4x else x - pio2_4x);
        } else {
            if (sign) {
                return trig.sindf(-x - pio2_3x);
            } else {
                return trig.sindf(x - pio2_3x);
            }
        }
    }

    // cos(Inf or NaN) is NaN
    if (ix >= 0x7f800000) {
        return x - x;
    }

    var y: f64 = undefined;
    const n = rem_pio2f(x, &y);
    return switch (n & 3) {
        0 => trig.cosdf(y),
        1 => trig.sindf(-y),
        2 => -trig.cosdf(y),
        else => trig.sindf(y),
    };
}

// zig 0.17.1's lib/compiler_rt/tan.zig tan_f32 (musl's tanf.c)
pub fn tanf(x: f32) f32 {
    var ix: u32 = @bitCast(x);
    const sign = ix >> 31 != 0;
    ix &= 0x7fffffff;

    if (ix <= 0x3f490fda) { // |x| ~<= pi/4
        if (ix < 0x39800000) { // |x| < 2**-12
            return x;
        }
        return trig.tandf(x, false);
    }
    if (ix <= 0x407b53d1) { // |x| ~<= 5*pi/4
        if (ix <= 0x4016cbe3) { // |x| ~<= 3pi/4
            return trig.tandf((if (sign) x + pio2_1x else x - pio2_1x), true);
        } else {
            return trig.tandf((if (sign) x + pio2_2x else x - pio2_2x), false);
        }
    }
    if (ix <= 0x40e231d5) { // |x| ~<= 9*pi/4
        if (ix <= 0x40afeddf) { // |x| ~<= 7*pi/4
            return trig.tandf((if (sign) x + pio2_3x else x - pio2_3x), true);
        } else {
            return trig.tandf((if (sign) x + pio2_4x else x - pio2_4x), false);
        }
    }

    // tan(Inf or NaN) is NaN
    if (ix >= 0x7f800000) {
        return x - x;
    }

    var y: f64 = undefined;
    const n = rem_pio2f(x, &y);
    return trig.tandf(y, n & 1 != 0);
}

// zig 0.17.1's lib/std/math/atan.zig atanBinary64 (musl's atan.c); its underflow touch left out
pub fn atan(x: f64) f64 {
    const atanhi = [_]f64{
        4.63647609000806093515e-01, // atan(0.5)hi 0x3FDDAC67, 0x0561BB4F
        7.85398163397448278999e-01, // atan(1.0)hi 0x3FE921FB, 0x54442D18
        9.82793723247329054082e-01, // atan(1.5)hi 0x3FEF730B, 0xD281F69B
        1.57079632679489655800e+00, // atan(inf)hi 0x3FF921FB, 0x54442D18
    };
    const atanlo = [_]f64{
        2.26987774529616870924e-17, // atan(0.5)lo 0x3C7A2B7F, 0x222F65E2
        3.06161699786838301793e-17, // atan(1.0)lo 0x3C81A626, 0x33145C07
        1.39033110312309984516e-17, // atan(1.5)lo 0x3C700788, 0x7AF0CBBD
        6.12323399573676603587e-17, // atan(inf)lo 0x3C91A626, 0x33145C07
    };
    const aT = [_]f64{
        3.33333333333329318027e-01, // 0x3FD55555, 0x5555550D
        -1.99999999998764832476e-01, // 0xBFC99999, 0x9998EBC4
        1.42857142725034663711e-01, // 0x3FC24924, 0x920083FF
        -1.11111104054623557880e-01, // 0xBFBC71C6, 0xFE231671
        9.09088713343650656196e-02, // 0x3FB745CD, 0xC54C206E
        -7.69187620504482999495e-02, // 0xBFB3B0F2, 0xAF749A6D
        6.66107313738753120669e-02, // 0x3FB10D66, 0xA0D03D51
        -5.83357013379057348645e-02, // 0xBFADDE2D, 0x52DEFD9A
        4.97687799461593236017e-02, // 0x3FA97B4B, 0x24760DEB
        -3.65315727442169155270e-02, // 0xBFA2B444, 0x2C6A6C2F
        1.62858201153657823623e-02, // 0x3F90AD3A, 0xE322DA11
    };

    const hx: u64 = @bitCast(x);
    const ix: u32 = @truncate((hx >> 32) & 0x7fffffff);
    const sign = (hx >> 63) != 0;
    // if |x| >= 2^66
    if (ix >= 0x44100000) {
        if (math.isNan(x)) {
            return x;
        }
        const z = atanhi[3] + 0x1p-120;
        return if (sign) -z else z;
    }
    const x_, const id: ?usize = blk: {
        // |x| < 0.4375
        if (ix < 0x3fdc_0000) {
            // |x| < 2^(-27)
            if (ix < 0x3e40_0000) {
                return x;
            }
            break :blk .{ x, null };
        } else {
            const x_ = @abs(x);
            // |x| < 1.1875
            if (ix < 0x3ff3_0000) {
                // 7/16 <= |x| < 11/16
                if (ix < 0x3fe6_0000) {
                    break :blk .{ (2.0 * x_ - 1.0) / (2.0 + x_), 0 };
                }
                // 11/16 <= |x| < 19/16
                else {
                    break :blk .{ (x_ - 1.0) / (x_ + 1.0), 1 };
                }
            } else {
                // |x| < 2.4375
                if (ix < 0x4003_8000) {
                    break :blk .{ (x_ - 1.5) / (1.0 + 1.5 * x_), 2 };
                }
                // 2.4375 <= |x| < 2^66
                else {
                    break :blk .{ -1.0 / x_, 3 };
                }
            }
        }
    };
    // end of argument reduction
    const z = x_ * x_;
    const w = z * z;
    // break sum from i=0 to 10 aT[i]z^(i+1) into odd and even poly
    const s1 = z * (aT[0] + w * (aT[2] + w * (aT[4] + w * (aT[6] + w * (aT[8] + w * aT[10])))));
    const s2 = w * (aT[1] + w * (aT[3] + w * (aT[5] + w * (aT[7] + w * aT[9]))));
    if (id) |id_| {
        const z_ = atanhi[id_] - (x_ * (s1 + s2) - atanlo[id_] - x_);
        return if (sign) -z_ else z_;
    } else {
        return x_ - x_ * (s1 + s2);
    }
}

// zig 0.17.1's lib/std/math/atan2.zig atan2_64 (musl's atan2.c)
pub fn atan2(y: f64, x: f64) f64 {
    const pi: f64 = 3.1415926535897931160E+00;
    const pi_lo: f64 = 1.2246467991473531772E-16;

    if (math.isNan(x) or math.isNan(y)) {
        return x + y;
    }

    const ux: u64 = @bitCast(x);
    var ix: u32 = @intCast(ux >> 32);
    const lx: u32 = @intCast(ux & 0xFFFFFFFF);

    const uy: u64 = @bitCast(y);
    var iy: u32 = @intCast(uy >> 32);
    const ly: u32 = @intCast(uy & 0xFFFFFFFF);

    // x = 1.0
    if ((ix -% 0x3FF00000) | lx == 0) {
        return atan(y);
    }

    // 2 * sign(x) + sign(y)
    const m = ((iy >> 31) & 1) | ((ix >> 30) & 2);
    ix &= 0x7FFFFFFF;
    iy &= 0x7FFFFFFF;

    if (iy | ly == 0) {
        switch (m) {
            0, 1 => return y, // atan(+-0, +...)
            2 => return pi, // atan(+0, -...)
            3 => return -pi, // atan(-0, -...)
            else => unreachable,
        }
    }

    if (ix | lx == 0) {
        if (m & 1 != 0) {
            return -pi / 2;
        } else {
            return pi / 2;
        }
    }

    if (ix == 0x7FF00000) {
        if (iy == 0x7FF00000) {
            switch (m) {
                0 => return pi / 4, // atan(+inf, +inf)
                1 => return -pi / 4, // atan(-inf, +inf)
                2 => return 3 * pi / 4, // atan(+inf, -inf)
                3 => return -3 * pi / 4, // atan(-inf, -inf)
                else => unreachable,
            }
        } else {
            switch (m) {
                0 => return 0.0, // atan(+..., +inf)
                1 => return -0.0, // atan(-..., +inf)
                2 => return pi, // atan(+..., -inf)
                3 => return -pi, // atan(-...f, -inf)
                else => unreachable,
            }
        }
    }

    // |y / x| > 0x1p64
    if (ix +% (64 << 20) < iy or iy == 0x7FF00000) {
        if (m & 1 != 0) {
            return -pi / 2;
        } else {
            return pi / 2;
        }
    }

    // z = atan(|y / x|) with correct underflow
    const z = z: {
        if ((m & 2) != 0 and iy +% (64 << 20) < ix) {
            break :z 0.0;
        } else {
            break :z atan(@abs(y / x));
        }
    };

    switch (m) {
        0 => return z, // atan(+, +)
        1 => return -z, // atan(-, +)
        2 => return pi - (z - pi_lo), // atan(+, -)
        3 => return (z - pi_lo) - pi, // atan(-, -)
        else => unreachable,
    }
}

// zig 0.17.1's lib/std/math/acos.zig rationalApproxBinary64 and acosBinary64 (musl's acos.c)
fn acosRational(z: f64) f64 {
    const pS0: f64 = 1.66666666666666657415e-01;
    const pS1: f64 = -3.25565818622400915405e-01;
    const pS2: f64 = 2.01212532134862925881e-01;
    const pS3: f64 = -4.00555345006794114027e-02;
    const pS4: f64 = 7.91534994289814532176e-04;
    const pS5: f64 = 3.47933107596021167570e-05;
    const qS1: f64 = -2.40339491173441421878e+00;
    const qS2: f64 = 2.02094576023350569471e+00;
    const qS3: f64 = -6.88283971605453293030e-01;
    const qS4: f64 = 7.70381505559019352791e-02;

    const p = z * (pS0 + z * (pS1 + z * (pS2 + z * (pS3 + z * (pS4 + z * pS5)))));
    const q = 1.0 + z * (qS1 + z * (qS2 + z * (qS3 + z * qS4)));
    return p / q;
}

pub fn acos(x: f64) f64 {
    const pio2_hi: f64 = 1.57079632679489655800e+00;
    const pio2_lo: f64 = 6.12323399573676603587e-17;

    const hx: u32 = @intCast(@as(u64, @bitCast(x)) >> 32);
    const ix: u32 = hx & 0x7fff_ffff;

    // |x| >= 1 or nan
    if (ix >= 0x3ff0_0000) {
        const lx: u32 = @truncate(@as(u64, @bitCast(x)));
        if ((ix - 0x3ff0_0000 | lx) == 0) {
            if (hx >> 31 != 0) {
                return 2.0 * pio2_hi + 0x1.0p-120;
            }
            return 0.0;
        }
        return 0.0 / (x - x);
    }

    // |x| < 0.5
    if (ix < 0x3fe0_0000) {
        // |x| < 2^(-57)
        if (ix <= 0x3c60_0000) {
            return pio2_hi + 0x1.0p-120;
        }
        return pio2_hi - (x - (pio2_lo - x * acosRational(x * x)));
    }

    // x < -0.5
    if (hx >> 31 != 0) {
        const z = (1.0 + x) * 0.5;
        const s = @sqrt(z);
        const w = acosRational(z) * s - pio2_lo;
        return 2 * (pio2_hi - (s + w));
    }

    // x > 0.5
    const z = (1.0 - x) * 0.5;
    const s = @sqrt(z);
    const df: f64 = @bitCast(@as(u64, @bitCast(s)) & 0xffff_ffff_0000_0000);
    const c = (z - df * df) / (s + df);
    const w = acosRational(z) * s + c;
    return 2.0 * (df + w);
}

// zig 0.17.1's lib/compiler_rt/log10.zig log10_f64 (musl's log10.c), its float-exception results kept: -inf of
// 0, NaN (x86's default, negative) of a negative x
pub fn log10(x_: f64) f64 {
    const ivln10hi: f64 = 4.34294481878168880939e-01;
    const ivln10lo: f64 = 2.50829467116452752298e-11;
    const log10_2hi: f64 = 3.01029995663611771306e-01;
    const log10_2lo: f64 = 3.69423907715893078616e-13;
    const Lg1: f64 = 6.666666666666735130e-01;
    const Lg2: f64 = 3.999999999940941908e-01;
    const Lg3: f64 = 2.857142874366239149e-01;
    const Lg4: f64 = 2.222219843214978396e-01;
    const Lg5: f64 = 1.818357216161805012e-01;
    const Lg6: f64 = 1.531383769920937332e-01;
    const Lg7: f64 = 1.479819860511658591e-01;

    var x = x_;
    var ix: u64 = @bitCast(x);
    var hx: u32 = @intCast(ix >> 32);
    var k: i32 = 0;

    if (hx < 0x00100000 or hx >> 31 != 0) {
        // log(+-0) = -inf
        if (ix << 1 == 0) {
            return -1 / (x * x);
        }
        // log(-#) = nan
        if (hx >> 31 != 0) {
            return (x - x) / 0.0;
        }

        // subnormal, scale x
        k -= 54;
        x *= 0x1.0p54;
        hx = @intCast(@as(u64, @bitCast(x)) >> 32);
    } else if (hx >= 0x7FF00000) {
        return x;
    } else if (hx == 0x3FF00000 and ix << 32 == 0) {
        return 0;
    }

    // x into [sqrt(2) / 2, sqrt(2)]
    hx += 0x3FF00000 - 0x3FE6A09E;
    k += @as(i32, @intCast(hx >> 20)) - 0x3FF;
    hx = (hx & 0x000FFFFF) + 0x3FE6A09E;
    ix = (@as(u64, hx) << 32) | (ix & 0xFFFFFFFF);
    x = @bitCast(ix);

    const f = x - 1.0;
    const hfsq = 0.5 * f * f;
    const s = f / (2.0 + f);
    const z = s * s;
    const w = z * z;
    const t1 = w * (Lg2 + w * (Lg4 + w * Lg6));
    const t2 = z * (Lg1 + w * (Lg3 + w * (Lg5 + w * Lg7)));
    const R = t2 + t1;

    // hi + lo = f - hfsq + s * (hfsq + R) ~ log(1 + f)
    var hi = f - hfsq;
    var hii: u64 = @bitCast(hi);
    hii &= @as(u64, math.maxInt(u64)) << 32;
    hi = @bitCast(hii);
    const lo = f - hi - hfsq + s * (hfsq + R);

    // val_hi + val_lo ~ log10(1 + f) + k * log10(2)
    var val_hi = hi * ivln10hi;
    const dk: f64 = @floatFromInt(k);
    const y = dk * log10_2hi;
    var val_lo = dk * log10_2lo + (lo + hi) * ivln10lo + lo * ivln10hi;

    // Extra precision multiplication
    const ww = y + val_hi;
    val_lo += (y - ww) + val_hi;
    val_hi = ww;

    return val_lo + val_hi;
}

/// x rounded to the nearest integer, a tie to the even one: the original's fistp under the default rounding mode
/// (d3_FtoI), which lrintf follows only while nothing changes the mode. NaN and a value outside i32 give
/// minInt(i32), as fistp and cvtss2si do.
pub fn lrintf(x: f32) i32 {
    const two_pow_31: f32 = 0x1p31;
    if (!(@abs(x) < two_pow_31)) return math.minInt(i32);
    const t: i32 = @intFromFloat(x);
    // exact: t and x are within 1 of each other
    const frac = x - @as(f32, @floatFromInt(t));
    const away: i32 = if (x < 0) -1 else 1;
    if (@abs(frac) > 0.5 or (@abs(frac) == 0.5 and t & 1 != 0)) return t + away;
    return t;
}

const testing = std.testing;

fn bits64(x: f64) u64 {
    return @bitCast(x);
}

fn bits32(x: f32) u32 {
    return @bitCast(x);
}

// The ulps between two finite doubles of one sign.
fn ulps(a: f64, b: f64) u64 {
    const ia: i64 = @bitCast(a);
    const ib: i64 = @bitCast(b);
    return @abs(ia - ib);
}

test "known values" {
    try testing.expectEqual(bits64(0.0), bits64(sin(0.0)));
    try testing.expectEqual(bits64(-0.0), bits64(sin(-0.0)));
    try testing.expectEqual(1.0, cos(0.0));
    try testing.expectEqual(1.0, sin(math.pi / 2.0));
    try testing.expectEqual(-1.0, cos(math.pi));
    try testing.expect(ulps(sin(math.pi / 6.0), 0.5) <= 1);
    try testing.expect(ulps(cos(math.pi / 3.0), 0.5) <= 2);
    try testing.expect(ulps(tan(math.pi / 4.0), 1.0) <= 1);
    // sin(1e22), the classic test of the reduction of a huge argument (rem_pio2_large)
    try testing.expectEqual(-0.8522008497671888, sin(1e22));
    try testing.expectEqual(math.pi / 4.0, atan2(1, 1));
    try testing.expectEqual(math.pi, atan2(0, -1));
    try testing.expectEqual(-math.pi / 2.0, atan2(-1, 0));
    try testing.expectEqual(bits64(-0.0), bits64(atan2(-0.0, 1)));
    try testing.expectEqual(0.0, acos(1));
    try testing.expectEqual(math.pi, acos(-1));
    try testing.expectEqual(math.pi / 2.0, acos(0));
    try testing.expect(math.isNan(acos(1.0000001)));
    try testing.expectEqual(3.0, log10(1000));
    try testing.expectEqual(0.0, log10(1));
    try testing.expectEqual(-math.inf(f64), log10(0));
    try testing.expect(math.isNan(log10(-1)));
    try testing.expectEqual(@as(f32, 1.0), sinf(math.pi / 2.0));
    try testing.expectEqual(@as(f32, 1.0), cosf(0));
    try testing.expect(@abs(tanf(math.pi / 4.0) - 1.0) <= math.floatEps(f32));
}

test "symmetry" {
    var x: f64 = -20.0;
    while (x <= 20.0) : (x += 0.0137) {
        try testing.expectEqual(-sin(x), sin(-x));
        try testing.expectEqual(cos(x), cos(-x));
        try testing.expectEqual(-tan(x), tan(-x));
        try testing.expectEqual(-atan(x), atan(-x));
        try testing.expectEqual(-atan2(x, 3.5), atan2(-x, 3.5));
        const xf: f32 = @floatCast(x);
        try testing.expectEqual(-sinf(xf), sinf(-xf));
        try testing.expectEqual(cosf(xf), cosf(-xf));
    }
}

// The game's ranges: angles of a turn and a camera (-2 pi to 2 pi after fmod, a few turns before it), dot products
// of unit vectors for acos, prices and fortunes for log10.
test "the ranges the game uses" {
    var x: f64 = -8.0 * math.pi;
    while (x <= 8.0 * math.pi) : (x += 0.001) {
        const s = sin(x);
        const c = cos(x);
        try testing.expect(@abs(s * s + c * c - 1.0) <= 4 * math.floatEps(f64));
        try testing.expect(@abs(atan2(s, c) - math.atan2(s, c)) <= 2 * math.floatEps(f64));
        const xf: f32 = @floatCast(x);
        const sf = sinf(xf);
        const cf = cosf(xf);
        try testing.expect(@abs(sf * sf + cf * cf - 1.0) <= 4 * math.floatEps(f32));
    }
    var d: f64 = -1.0;
    while (d <= 1.0) : (d += 0.0001) {
        try testing.expect(@abs(cos(acos(d)) - d) <= 4 * math.floatEps(f64));
    }
    var p: f64 = 1.0;
    while (p < 1e9) : (p *= 1.37) {
        try testing.expect(@abs(log10(p) * math.ln10 - @log(p)) <= 1e-14 * @max(1.0, @log(p)));
    }
    var k: f64 = 1.0;
    var e: f64 = 0.0;
    while (e <= 15.0) : (e += 1) {
        try testing.expectEqual(e, log10(k));
        k *= 10.0;
    }
}

test "lrintf: ties to even, x86's integer indefinite outside" {
    try testing.expectEqual(@as(i32, 0), lrintf(0.5));
    try testing.expectEqual(@as(i32, 2), lrintf(1.5));
    try testing.expectEqual(@as(i32, 2), lrintf(2.5));
    try testing.expectEqual(@as(i32, 3), lrintf(2.5000002));
    try testing.expectEqual(@as(i32, 0), lrintf(-0.5));
    try testing.expectEqual(@as(i32, -2), lrintf(-1.5));
    try testing.expectEqual(@as(i32, -2), lrintf(-2.5));
    try testing.expectEqual(@as(i32, -1), lrintf(-0.7));
    try testing.expectEqual(@as(i32, 7), lrintf(6.6));
    try testing.expectEqual(@as(i32, 16777216), lrintf(16777216.0));
    try testing.expectEqual(@as(i32, 2147483520), lrintf(2147483520.0));
    try testing.expectEqual(math.minInt(i32), lrintf(-2147483648.0));
    try testing.expectEqual(math.minInt(i32), lrintf(2147483648.0));
    try testing.expectEqual(math.minInt(i32), lrintf(math.nan(f32)));
    try testing.expectEqual(math.minInt(i32), lrintf(-math.inf(f32)));
}

// The bits of a few results, the same on every CPU and target (the test runs on the game's 32-bit target and on
// the host): a change of the code or of its compilation that changes a result shows here.
test "pinned results" {
    try testing.expectEqual(@as(u64, 0x3FEAED548F090CEE), bits64(sin(1.0)));
    try testing.expectEqual(@as(u64, 0x3FE14A280FB5068C), bits64(cos(1.0)));
    try testing.expectEqual(@as(u64, 0x3FF8EB245CBEE3A6), bits64(tan(1.0)));
    try testing.expectEqual(@as(u64, 0x3FDDAC670561BB4F), bits64(atan2(1, 2)));
    try testing.expectEqual(@as(u64, 0x3FF441F5ECBEEF59), bits64(acos(0.3)));
    try testing.expectEqual(@as(u64, 0x3FEB0B0B0B78CC3F), bits64(log10(7)));
    try testing.expectEqual(@as(u32, 0x3F576AA4), bits32(sinf(1.0)));
    try testing.expectEqual(@as(u32, 0x3F0A5140), bits32(cosf(1.0)));
}
