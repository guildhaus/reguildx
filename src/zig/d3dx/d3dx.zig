//! D3DX 8's work without Direct3D: what d3dx8.zig (the C layer, the game's only) calls. Each file is tested on the
//! host by `zig build test`.

/// Matrices, vectors and planes (d3dx8math.h).
pub const math = @import("math.zig");
/// Surfaces' pixels: the formats, scaling, colour key, mip levels.
pub const image = @import("image.zig");
/// DXT1 / DXT3 / DXT5 blocks.
pub const dxt = @import("dxt.zig");
/// .bmp files.
pub const bmp = @import("bmp.zig");
/// ID3DXMesh's buffer work: weld, adjacency, attribute sort.
pub const mesh = @import("mesh.zig");

test {
    @import("std").testing.refAllDecls(@This());
}
