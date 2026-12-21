//! include/dx8/d3dx8.h: the part of D3DX 8 the game calls, in place of the DirectX 8.1 SDK's static library
//! (d3dx8.lib). The exports keep the SDK's names, stdcall convention and types, and the objects (ID3DXMesh,
//! ID3DXRenderToSurface, ID3DXFont, ID3DXBuffer) the SDK's vtable layout, so the C sources call them unchanged.
//! The work is in d3dx/: math.zig (matrices, vectors, planes), image.zig (pixel formats, scaling, colour key, mip
//! levels), dxt.zig (DXT1/3/5 compression), bmp.zig (the texture files) and mesh.zig (weld, attribute sort).
//! This file locks the Direct3D 8 surfaces and buffers for them and speaks COM.
//!
//! Linked into the game only (the server has no Direct3D). Where D3DX did more than the game asks of it, this does
//! the part the game uses; what it leaves out returns E_NOTIMPL (see the functions).

const std = @import("std");
const c = @import("d3dx8_c");
const d3dx = @import("d3dx/d3dx.zig");
const math = d3dx.math;
const image = d3dx.image;
const mesh = d3dx.mesh;
const Image = image.Image;

const gpa = std.heap.c_allocator;
const winapi: std.builtin.CallingConvention = .winapi;

// ---- results --------------------------------------------------------------------------------------------------

const HRESULT = c.HRESULT;
const S_OK: HRESULT = 0;
fn hr(comptime v: u32) HRESULT {
    return @bitCast(v);
}
const E_NOTIMPL = hr(0x80004001);
const E_NOINTERFACE = hr(0x80004002);
const E_OUTOFMEMORY = hr(0x8007000E);
const D3DERR_INVALIDCALL = hr(0x8876086C);
const D3DXERR_INVALIDDATA = hr(0x88760B59);

fn failed(r: HRESULT) bool {
    return r < 0;
}

/// A Zig error as the HRESULT D3DX returned for it.
fn fromError(err: anyerror) HRESULT {
    return switch (err) {
        error.OutOfMemory => E_OUTOFMEMORY,
        error.InvalidData, error.Unsupported => D3DXERR_INVALIDDATA,
        else => D3DERR_INVALIDCALL,
    };
}

/// A failed Direct3D call, its HRESULT kept for the caller.
const D3dError = error{D3d};
var last_hr: HRESULT = S_OK;
fn check(r: HRESULT) D3dError!void {
    if (failed(r)) {
        last_hr = r;
        return error.D3d;
    }
}
fn result(err: anyerror) HRESULT {
    return if (err == error.D3d) last_hr else fromError(err);
}

// ---- COM calls ------------------------------------------------------------------------------------------------

/// The return type of method name of the COM object type Obj.
fn Ret(comptime Obj: type, comptime name: []const u8) type {
    const Vtbl = @typeInfo(@FieldType(Obj, "lpVtbl")).pointer.child;
    const F = @typeInfo(@FieldType(Vtbl, name)).optional.child;
    return @typeInfo(@typeInfo(F).pointer.child).@"fn".return_type.?;
}

/// obj->lpVtbl->name(obj, args...)
fn call(obj: anytype, comptime name: []const u8, args: anytype) Ret(@typeInfo(@TypeOf(obj)).pointer.child, name) {
    return @call(.auto, @field(obj.*.lpVtbl.*, name).?, .{obj} ++ args);
}

/// obj->lpVtbl->Release(obj), when obj is not null.
fn release(obj: anytype) void {
    switch (@typeInfo(@TypeOf(obj))) {
        .optional => if (obj) |o| release(o),
        .pointer => |p| if (p.size != .c or obj != null) {
            _ = call(obj, "Release", .{});
        },
        else => @compileError("not a COM object pointer"),
    }
}

// ---- math (d3dx8math.h) -----------------------------------------------------------------------------------------

const Matrix = math.Matrix;
const Vec3 = math.Vec3;
const Plane = math.Plane;

export fn D3DXMatrixMultiply(out: *Matrix, m1: *const Matrix, m2: *const Matrix) callconv(winapi) *Matrix {
    out.* = math.multiply(m1.*, m2.*);
    return out;
}

export fn D3DXMatrixTranspose(out: *Matrix, m: *const Matrix) callconv(winapi) *Matrix {
    out.* = math.transpose(m.*);
    return out;
}

/// NULL (out untouched, the determinant 0) when m has no inverse.
export fn D3DXMatrixInverse(out: *Matrix, determinant: ?*f32, m: *const Matrix) callconv(winapi) ?*Matrix {
    const inv = math.inverse(m.*) orelse {
        if (determinant) |d| d.* = 0;
        return null;
    };
    if (determinant) |d| d.* = inv.determinant;
    out.* = inv.matrix;
    return out;
}

export fn D3DXMatrixTranslation(out: *Matrix, x: f32, y: f32, z: f32) callconv(winapi) *Matrix {
    out.* = math.translation(x, y, z);
    return out;
}

export fn D3DXMatrixRotationX(out: *Matrix, angle: f32) callconv(winapi) *Matrix {
    out.* = math.rotationX(angle);
    return out;
}

export fn D3DXMatrixPerspectiveFovLH(out: *Matrix, fovy: f32, aspect: f32, zn: f32, zf: f32) callconv(winapi) *Matrix {
    out.* = math.perspectiveFovLH(fovy, aspect, zn, zf);
    return out;
}

export fn D3DXMatrixOrthoOffCenterLH(out: *Matrix, l: f32, r: f32, b: f32, t: f32, zn: f32, zf: f32) callconv(winapi) *Matrix {
    out.* = math.orthoOffCenterLH(l, r, b, t, zn, zf);
    return out;
}

export fn D3DXMatrixShadow(out: *Matrix, light: *const math.Vec4, plane: *const Plane) callconv(winapi) *Matrix {
    out.* = math.shadow(light.*, plane.*);
    return out;
}

export fn D3DXMatrixReflect(out: *Matrix, plane: *const Plane) callconv(winapi) *Matrix {
    out.* = math.reflect(plane.*);
    return out;
}

export fn D3DXVec3TransformCoord(out: *Vec3, v: *const Vec3, m: *const Matrix) callconv(winapi) *Vec3 {
    out.* = math.vec3TransformCoord(v.*, m.*);
    return out;
}

export fn D3DXVec3TransformNormal(out: *Vec3, v: *const Vec3, m: *const Matrix) callconv(winapi) *Vec3 {
    out.* = math.vec3TransformNormal(v.*, m.*);
    return out;
}

export fn D3DXVec3Project(out: *Vec3, v: *const Vec3, viewport: ?*const math.Viewport, projection: ?*const Matrix, view: ?*const Matrix, world: ?*const Matrix) callconv(winapi) *Vec3 {
    out.* = math.vec3Project(
        v.*,
        if (viewport) |p| p.* else null,
        if (projection) |p| p.* else null,
        if (view) |p| p.* else null,
        if (world) |p| p.* else null,
    );
    return out;
}

export fn D3DXPlaneNormalize(out: *Plane, p: *const Plane) callconv(winapi) *Plane {
    out.* = math.planeNormalize(p.*);
    return out;
}

export fn D3DXPlaneFromPointNormal(out: *Plane, point: *const Vec3, normal: *const Vec3) callconv(winapi) *Plane {
    out.* = math.planeFromPointNormal(point.*, normal.*);
    return out;
}

export fn D3DXPlaneFromPoints(out: *Plane, v1: *const Vec3, v2: *const Vec3, v3: *const Vec3) callconv(winapi) *Plane {
    out.* = math.planeFromPoints(v1.*, v2.*, v3.*);
    return out;
}

export fn D3DXPlaneTransform(out: *Plane, p: *const Plane, m: *const Matrix) callconv(winapi) *Plane {
    out.* = math.planeTransform(p.*, m.*);
    return out;
}

// ---- surfaces ---------------------------------------------------------------------------------------------------

const Device = c.IDirect3DDevice8;
const Surface = c.IDirect3DSurface8;
const Texture = c.IDirect3DTexture8;

const D3DX_DEFAULT: u32 = 0xffffffff;
const D3DLOCK_READONLY: u32 = 0x10;
const D3DUSAGE_RENDERTARGET: u32 = 1;
const D3DRTYPE_TEXTURE: u32 = 3;
const D3DPOOL_SYSTEMMEM: u32 = 2;
const D3DX_FILTER_NONE: u32 = 1;

fn formatOf(f: c.D3DFORMAT) image.Format {
    return @fromBackingInt(@intCast(@as(u32, @intCast(f))));
}

fn d3dFormat(f: image.Format) c.D3DFORMAT {
    return @intCast(@backingInt(f));
}

fn surfaceDesc(s: *Surface) D3dError!c.D3DSURFACE_DESC {
    var desc: c.D3DSURFACE_DESC = .{};
    try check(call(s, "GetDesc", .{&desc}));
    return desc;
}

/// A surface locked whole for the pixel work: the surface itself where it can be locked, else (a render target, a
/// back buffer without D3DPRESENTFLAG_LOCKABLE_BACKBUFFER) a system memory copy through CopyRects, read from it
/// before and, when written, copied back after.
const Locked = struct {
    surface: *Surface,
    staging: ?*Surface = null,
    pixels: image.Surface,
    write: bool,

    fn open(s: *Surface, write: bool) D3dError!Locked {
        const desc = try surfaceDesc(s);
        if (!formatOf(desc.Format).supported()) {
            last_hr = D3DERR_INVALIDCALL;
            return error.D3d;
        }
        var lr: c.D3DLOCKED_RECT = .{};
        if (!failed(call(s, "LockRect", .{ &lr, null, if (write) 0 else D3DLOCK_READONLY }))) {
            return .{ .surface = s, .pixels = pixelsOf(lr, desc), .write = write };
        }
        var dev: [*c]Device = null;
        try check(call(s, "GetDevice", .{&dev}));
        defer release(dev);
        var staging: [*c]Surface = null;
        try check(call(dev, "CreateImageSurface", .{ desc.Width, desc.Height, desc.Format, &staging }));
        errdefer release(staging);
        try check(call(dev, "CopyRects", .{ s, null, 0, staging, null }));
        try check(call(staging, "LockRect", .{ &lr, null, 0 }));
        return .{ .surface = s, .staging = staging, .pixels = pixelsOf(lr, desc), .write = write };
    }

    fn pixelsOf(lr: c.D3DLOCKED_RECT, desc: c.D3DSURFACE_DESC) image.Surface {
        return .{
            .bits = @ptrCast(lr.pBits.?),
            .pitch = @intCast(lr.Pitch),
            .w = desc.Width,
            .h = desc.Height,
            .format = formatOf(desc.Format),
        };
    }

    fn close(l: Locked) D3dError!void {
        if (l.staging) |st| {
            defer release(st);
            _ = call(st, "UnlockRect", .{});
            if (l.write) {
                var dev: [*c]Device = null;
                try check(call(l.surface, "GetDevice", .{&dev}));
                defer release(dev);
                try check(call(dev, "CopyRects", .{ st, null, 0, l.surface, null }));
            }
        } else {
            _ = call(l.surface, "UnlockRect", .{});
        }
    }
};

fn rectOf(r: ?*const c.RECT, w: u32, h: u32) D3dError!image.Rect {
    const rect: image.Rect = if (r) |p| .{
        .left = @intCast(p.left),
        .top = @intCast(p.top),
        .right = @intCast(p.right),
        .bottom = @intCast(p.bottom),
    } else .{ .left = 0, .top = 0, .right = w, .bottom = h };
    if (rect.left >= rect.right or rect.top >= rect.bottom or rect.right > w or rect.bottom > h) {
        last_hr = D3DERR_INVALIDCALL;
        return error.D3d;
    }
    return rect;
}

/// Copies src_rect of src into dst_rect of dst, converting the format and scaling (a triangle filter; D3DX's
/// dithering is left out), the colour key's pixels made transparent black. Palettes are not supported (no
/// palettized format is).
export fn D3DXLoadSurfaceFromSurface(dst: *Surface, dst_palette: ?*const anyopaque, dst_rect: ?*const c.RECT, src: *Surface, src_palette: ?*const anyopaque, src_rect: ?*const c.RECT, filter: u32, colour_key: u32) callconv(winapi) HRESULT {
    _ = dst_palette;
    _ = src_palette;
    _ = filter;
    loadSurface(dst, dst_rect, src, src_rect, colour_key) catch |err| return result(err);
    return S_OK;
}

fn loadSurface(dst: *Surface, dst_rect: ?*const c.RECT, src: *Surface, src_rect: ?*const c.RECT, key: u32) !void {
    const from = try Locked.open(src, false);
    const img = blk: {
        defer from.close() catch {};
        const r = try rectOf(src_rect, from.pixels.w, from.pixels.h);
        break :blk try image.read(gpa, from.pixels, r);
    };
    defer img.deinit(gpa);
    image.applyColourKey(img, key);
    try writeSurface(dst, dst_rect, img);
}

/// img into rect of dst (all of it when null), scaled to the rectangle.
fn writeSurface(dst: *Surface, dst_rect: ?*const c.RECT, img: Image) !void {
    const to = try Locked.open(dst, true);
    defer to.close() catch {};
    const r = try rectOf(dst_rect, to.pixels.w, to.pixels.h);
    const scaled = try image.resize(gpa, img, r.width(), r.height());
    defer scaled.deinit(gpa);
    try image.write(gpa, to.pixels, r.left, r.top, scaled);
}

/// Saves rect of surf (all of it when null) as a 24-bit .bmp; D3DXIFF_BMP and D3DXIFF_DIB only (the game saves its
/// screenshots as BMP).
export fn D3DXSaveSurfaceToFileA(file: [*:0]const u8, format: c_uint, surf: *Surface, palette: ?*const anyopaque, rect: ?*const c.RECT) callconv(winapi) HRESULT {
    _ = palette;
    if (format != 0 and format != 6) return E_NOTIMPL;
    saveBmp(file, surf, rect) catch |err| return result(err);
    return S_OK;
}

extern "c" fn fopen(path: [*:0]const u8, mode: [*:0]const u8) ?*anyopaque;
extern "c" fn fwrite(p: [*]const u8, size: usize, n: usize, f: *anyopaque) usize;
extern "c" fn fclose(f: *anyopaque) c_int;

fn saveBmp(file: [*:0]const u8, surf: *Surface, rect: ?*const c.RECT) !void {
    const from = try Locked.open(surf, false);
    const img = blk: {
        defer from.close() catch {};
        break :blk try image.read(gpa, from.pixels, try rectOf(rect, from.pixels.w, from.pixels.h));
    };
    defer img.deinit(gpa);
    const stride = (img.w * 3 + 3) / 4 * 4;
    const size = 54 + stride * img.h;
    const buf = try gpa.alloc(u8, size);
    defer gpa.free(buf);
    @memset(buf, 0);
    @memcpy(buf[0..2], "BM");
    std.mem.writeInt(u32, buf[2..6], size, .little);
    std.mem.writeInt(u32, buf[10..14], 54, .little);
    std.mem.writeInt(u32, buf[14..18], 40, .little);
    std.mem.writeInt(u32, buf[18..22], img.w, .little);
    std.mem.writeInt(u32, buf[22..26], img.h, .little);
    std.mem.writeInt(u16, buf[26..28], 1, .little);
    std.mem.writeInt(u16, buf[28..30], 24, .little);
    std.mem.writeInt(u32, buf[34..38], stride * img.h, .little);
    for (0..img.h) |y| {
        const row = buf[54 + (img.h - 1 - y) * stride ..];
        for (0..img.w) |x| {
            const p = img.px[y * img.w + x];
            row[3 * x] = @truncate(p);
            row[3 * x + 1] = @truncate(p >> 8);
            row[3 * x + 2] = @truncate(p >> 16);
        }
    }
    const f = fopen(file, "wb") orelse return error.Unsupported;
    defer _ = fclose(f);
    if (fwrite(buf.ptr, 1, buf.len, f) != buf.len) return error.Unsupported;
}

// ---- textures ---------------------------------------------------------------------------------------------------

const D3DPTEXTURECAPS_POW2: u32 = 0x2;
const D3DPTEXTURECAPS_SQUAREONLY: u32 = 0x20;
const D3DPTEXTURECAPS_MIPMAP: u32 = 0x4000;

fn nextPow2(v: u32) u32 {
    return if (v <= 1) 1 else std.math.ceilPowerOfTwoAssert(u32, v);
}

/// The formats tried, in order, in place of one the device cannot take as a texture.
fn fallbacks(f: image.Format) []const image.Format {
    return switch (f) {
        .dxt1 => &.{ .a8r8g8b8, .a1r5g5b5, .a4r4g4b4, .x8r8g8b8, .r5g6b5 },
        else => if (f.hasAlpha())
            &.{ .a8r8g8b8, .a4r4g4b4, .a1r5g5b5, .x8r8g8b8, .r5g6b5 }
        else
            &.{ .x8r8g8b8, .r5g6b5, .x1r5g5b5, .a8r8g8b8 },
    };
}

/// D3DXCheckTextureRequirements, which D3DXCreateTexture applies: the size (D3DX_DEFAULT or 0: 256) made a power of
/// two and square where the device needs it, within its maximum, a multiple of 4 for the block formats; the format
/// one the device takes (the nearest of fallbacks); the levels (0 or D3DX_DEFAULT: the whole chain) no more than
/// the size allows, 1 without mip map support.
fn createTexture(dev: *Device, width: u32, height: u32, levels: u32, usage: u32, format: c.D3DFORMAT, pool: c.D3DPOOL, out: *[*c]Texture) !void {
    var caps: c.D3DCAPS8 = undefined;
    try check(call(dev, "GetDeviceCaps", .{&caps}));
    var w = if (width == 0 or width == D3DX_DEFAULT) 256 else width;
    var h = if (height == 0 or height == D3DX_DEFAULT) 256 else height;
    if (caps.TextureCaps & D3DPTEXTURECAPS_POW2 != 0) {
        w = nextPow2(w);
        h = nextPow2(h);
    }
    if (caps.TextureCaps & D3DPTEXTURECAPS_SQUAREONLY != 0) {
        w = @max(w, h);
        h = w;
    }
    if (caps.MaxTextureWidth != 0) w = @min(w, caps.MaxTextureWidth);
    if (caps.MaxTextureHeight != 0) h = @min(h, caps.MaxTextureHeight);

    var fmt = formatOf(format);
    if (@backingInt(fmt) == 0) fmt = .a8r8g8b8;
    if (!try formatSupported(dev, usage, fmt)) {
        fmt = for (fallbacks(fmt)) |f| {
            if (try formatSupported(dev, usage, f)) break f;
        } else {
            last_hr = D3DERR_INVALIDCALL;
            return error.D3d;
        };
    }
    if (fmt.block() != null) {
        w = (w + 3) / 4 * 4;
        h = (h + 3) / 4 * 4;
    }
    const chain = std.math.log2_int(u32, @max(w, h)) + 1;
    var n = if (levels == 0 or levels == D3DX_DEFAULT) chain else @min(levels, chain);
    if (caps.TextureCaps & D3DPTEXTURECAPS_MIPMAP == 0) n = 1;
    try check(call(dev, "CreateTexture", .{ w, h, n, usage, d3dFormat(fmt), pool, out }));
}

fn formatSupported(dev: *Device, usage: u32, f: image.Format) !bool {
    if (!f.supported()) return false;
    var d3d: [*c]c.IDirect3D8 = null;
    try check(call(dev, "GetDirect3D", .{&d3d}));
    defer release(d3d);
    var params: c.D3DDEVICE_CREATION_PARAMETERS = .{};
    try check(call(dev, "GetCreationParameters", .{&params}));
    var mode: c.D3DDISPLAYMODE = .{};
    try check(call(dev, "GetDisplayMode", .{&mode}));
    return !failed(call(d3d, "CheckDeviceFormat", .{ params.AdapterOrdinal, params.DeviceType, mode.Format, usage, D3DRTYPE_TEXTURE, d3dFormat(f) }));
}

export fn D3DXCreateTexture(dev: *Device, width: c_uint, height: c_uint, levels: c_uint, usage: c.DWORD, format: c.D3DFORMAT, pool: c.D3DPOOL, out: *[*c]Texture) callconv(winapi) HRESULT {
    out.* = null;
    createTexture(dev, width, height, levels, usage, format, pool, out) catch |err| return result(err);
    return S_OK;
}

/// A texture from an image file in memory: a .bmp (the game's textures), scaled to width x height (D3DX_DEFAULT or 0:
/// the file's size), the colour key's pixels transparent black, in format (D3DFMT_UNKNOWN: A8R8G8B8, X8R8G8B8
/// without a key), every level below the first made by halving the one above (mip_filter D3DX_FILTER_NONE leaves
/// them). info, when given, gets the file's description; palette is not filled (no palettized format is made).
export fn D3DXCreateTextureFromFileInMemoryEx(dev: *Device, data: [*]const u8, size: c_uint, width: c_uint, height: c_uint, levels: c_uint, usage: c.DWORD, format: c.D3DFORMAT, pool: c.D3DPOOL, filter: c.DWORD, mip_filter: c.DWORD, colour_key: c.D3DCOLOR, info: ?*c.D3DXIMAGE_INFO, palette: ?*anyopaque, out: *[*c]Texture) callconv(winapi) HRESULT {
    _ = filter;
    _ = palette;
    out.* = null;
    textureFromFile(dev, data[0..size], width, height, levels, usage, format, pool, mip_filter, colour_key, info, out) catch |err| {
        release(out.*);
        out.* = null;
        return result(err);
    };
    return S_OK;
}

fn textureFromFile(dev: *Device, data: []const u8, width: u32, height: u32, levels: u32, usage: u32, format: c.D3DFORMAT, pool: c.D3DPOOL, mip_filter: u32, key: u32, info: ?*c.D3DXIMAGE_INFO, out: *[*c]Texture) !void {
    const file = try d3dx.bmp.decode(gpa, data);
    defer file.deinit(gpa);
    if (info) |i| i.* = .{
        .Width = file.w,
        .Height = file.h,
        .Depth = 1,
        .MipLevels = 1,
        .Format = d3dFormat(if (data.len > 29 and data[28] <= 8) @fromBackingInt(@intCast(41)) else .r8g8b8), // P8 or R8G8B8
        .ResourceType = D3DRTYPE_TEXTURE,
        .ImageFileFormat = 0, // D3DXIFF_BMP
    };
    image.applyColourKey(file, key);
    const w = if (width == 0 or width == D3DX_DEFAULT) file.w else width;
    const h = if (height == 0 or height == D3DX_DEFAULT) file.h else height;
    var fmt = format;
    if (fmt == 0) fmt = d3dFormat(if (key != 0) .a8r8g8b8 else .x8r8g8b8);
    try createTexture(dev, w, h, levels, usage, fmt, pool, out);
    const tex = out.*.?;
    const count = call(tex, "GetLevelCount", .{});
    var level = try levelSize(tex, 0, file);
    defer level.deinit(gpa);
    for (0..count) |i| {
        if (i > 0) {
            if (mip_filter & 0xff == D3DX_FILTER_NONE) break;
            const next = try image.halve(gpa, level);
            level.deinit(gpa);
            level = next;
        }
        try writeLevel(tex, @intCast(i), level);
    }
}

/// img scaled to the size of tex's level.
fn levelSize(tex: *Texture, level: u32, img: Image) !Image {
    var desc: c.D3DSURFACE_DESC = .{};
    try check(call(tex, "GetLevelDesc", .{ level, &desc }));
    return image.resize(gpa, img, desc.Width, desc.Height);
}

fn writeLevel(tex: *Texture, level: u32, img: Image) !void {
    var s: [*c]Surface = null;
    try check(call(tex, "GetSurfaceLevel", .{ level, &s }));
    defer release(s);
    try writeSurface(s.?, null, img);
}

/// Fills the levels below src_level (D3DX_DEFAULT: 0) of a texture, each the one above halved (D3DX_FILTER_BOX, the
/// default; the other filters are taken as it). Textures only, no cube or volume textures.
export fn D3DXFilterTexture(base: *c.IDirect3DBaseTexture8, palette: ?*const anyopaque, src_level: c_uint, filter: c.DWORD) callconv(winapi) HRESULT {
    _ = palette;
    _ = filter;
    if (call(base, "GetType", .{}) != D3DRTYPE_TEXTURE) return D3DERR_INVALIDCALL;
    filterTexture(@ptrCast(base), if (src_level == D3DX_DEFAULT) 0 else src_level) catch |err| return result(err);
    return S_OK;
}

fn filterTexture(tex: *Texture, first: u32) !void {
    const count = call(tex, "GetLevelCount", .{});
    if (first >= count) {
        last_hr = D3DERR_INVALIDCALL;
        return error.D3d;
    }
    var s: [*c]Surface = null;
    try check(call(tex, "GetSurfaceLevel", .{ first, &s }));
    var level = blk: {
        defer release(s);
        const from = try Locked.open(s.?, false);
        defer from.close() catch {};
        break :blk try image.read(gpa, from.pixels, .{ .left = 0, .top = 0, .right = from.pixels.w, .bottom = from.pixels.h });
    };
    defer level.deinit(gpa);
    var i = first + 1;
    while (i < count) : (i += 1) {
        const next = try image.halve(gpa, level);
        level.deinit(gpa);
        level = next;
        try writeLevel(tex, i, level);
    }
}

// ---- COM objects ------------------------------------------------------------------------------------------------

/// The IUnknown part every object here shares: a reference count, the object freed at 0.
fn Com(comptime Self: type, comptime Iface: type) type {
    return struct {
        fn self(this: [*c]Iface) *Self {
            return @fieldParentPtr("iface", @as(*Iface, this));
        }
        fn queryInterface(this: [*c]Iface, iid: [*c]const c.IID, ppv: [*c]c.LPVOID) callconv(winapi) HRESULT {
            _ = this;
            _ = iid;
            if (ppv != null) ppv.* = null;
            return E_NOINTERFACE;
        }
        fn addRef(this: [*c]Iface) callconv(winapi) c.ULONG {
            const s = self(this);
            s.refs += 1;
            return s.refs;
        }
        fn release(this: [*c]Iface) callconv(winapi) c.ULONG {
            const s = self(this);
            s.refs -= 1;
            if (s.refs != 0) return s.refs;
            s.destroy();
            return 0;
        }
    };
}

// ---- ID3DXBuffer --------------------------------------------------------------------------------------------------

const Buffer = struct {
    iface: c.ID3DXBuffer,
    refs: c.ULONG,
    data: []u8,

    const com = Com(Buffer, c.ID3DXBuffer);
    const vtbl: c.ID3DXBufferVtbl = .{
        .QueryInterface = com.queryInterface,
        .AddRef = com.addRef,
        .Release = com.release,
        .GetBufferPointer = getBufferPointer,
        .GetBufferSize = getBufferSize,
    };

    fn create(data: []const u8) !*Buffer {
        const b = try gpa.create(Buffer);
        errdefer gpa.destroy(b);
        b.* = .{ .iface = .{ .lpVtbl = &vtbl }, .refs = 1, .data = try gpa.dupe(u8, data) };
        return b;
    }
    fn destroy(b: *Buffer) void {
        gpa.free(b.data);
        gpa.destroy(b);
    }
    fn getBufferPointer(this: [*c]c.ID3DXBuffer) callconv(winapi) c.LPVOID {
        return com.self(this).data.ptr;
    }
    fn getBufferSize(this: [*c]c.ID3DXBuffer) callconv(winapi) c.DWORD {
        return @intCast(com.self(this).data.len);
    }
};

/// A remap as an ID3DXBuffer of DWORDs, when the caller asked for one.
fn remapBuffer(out: [*c]c.LPD3DXBUFFER, remap: []const u32) !void {
    if (out == null) return;
    out.* = null;
    const b = try Buffer.create(std.mem.sliceAsBytes(remap));
    out.* = &b.iface;
}

// ---- ID3DXFont ----------------------------------------------------------------------------------------------------

/// The game makes one (d8_vesa.c) but never draws with it: an object with the lifetime calls only, drawing nothing.
const Font = struct {
    iface: c.ID3DXFont,
    refs: c.ULONG,
    dev: *Device,
    font: c.HFONT,

    const com = Com(Font, c.ID3DXFont);
    const vtbl: c.ID3DXFontVtbl = .{
        .QueryInterface = com.queryInterface,
        .AddRef = com.addRef,
        .Release = com.release,
        .GetDevice = getDevice,
        .GetLogFont = getLogFont,
        .Begin = nothing,
        .DrawTextA = drawTextA,
        .DrawTextW = drawTextW,
        .End = nothing,
        .OnLostDevice = nothing,
        .OnResetDevice = nothing,
    };

    fn destroy(f: *Font) void {
        _ = call(f.dev, "Release", .{});
        gpa.destroy(f);
    }
    fn getDevice(this: [*c]c.ID3DXFont, out: [*c]c.LPDIRECT3DDEVICE8) callconv(winapi) HRESULT {
        const f = com.self(this);
        _ = call(f.dev, "AddRef", .{});
        out.* = f.dev;
        return S_OK;
    }
    fn getLogFont(this: [*c]c.ID3DXFont, out: [*c]c.LOGFONTA) callconv(winapi) HRESULT {
        _ = this;
        _ = out;
        return E_NOTIMPL;
    }
    fn nothing(this: [*c]c.ID3DXFont) callconv(winapi) HRESULT {
        _ = this;
        return S_OK;
    }
    fn drawTextA(this: [*c]c.ID3DXFont, s: c.LPCSTR, n: c.INT, r: c.LPRECT, format: c.DWORD, colour: c.D3DCOLOR) callconv(winapi) c.INT {
        _ = .{ this, s, n, r, format, colour };
        return 0;
    }
    fn drawTextW(this: [*c]c.ID3DXFont, s: c.LPCWSTR, n: c.INT, r: c.LPRECT, format: c.DWORD, colour: c.D3DCOLOR) callconv(winapi) c.INT {
        _ = .{ this, s, n, r, format, colour };
        return 0;
    }
};

export fn D3DXCreateFont(dev: *Device, font: c.HFONT, out: *[*c]c.ID3DXFont) callconv(winapi) HRESULT {
    out.* = null;
    const f = gpa.create(Font) catch return E_OUTOFMEMORY;
    f.* = .{ .iface = .{ .lpVtbl = &Font.vtbl }, .refs = 1, .dev = dev, .font = font };
    _ = call(dev, "AddRef", .{});
    out.* = &f.iface;
    return S_OK;
}

// ---- ID3DXRenderToSurface -----------------------------------------------------------------------------------------

/// Draws into a surface between BeginScene and EndScene: the surface made the render target (no depth buffer
/// unless asked for), the old target, depth buffer and viewport put back after. A surface that cannot be a render
/// target (a texture the device takes only as a plain one: d3s's shadows without render target support) is drawn
/// in a lockable render target of the object's size and format, copied into it at EndScene.
const RenderToSurface = struct {
    iface: c.ID3DXRenderToSurface,
    refs: c.ULONG,
    dev: *Device,
    desc: c.D3DXRTS_DESC,
    /// the lockable render target and the depth buffer, made when needed (released on a lost device)
    own_target: [*c]Surface = null,
    own_depth: [*c]Surface = null,
    /// during a scene: the caller's surface, the one drawn into, what to put back
    target: [*c]Surface = null,
    drawn: [*c]Surface = null,
    old_target: [*c]Surface = null,
    old_depth: [*c]Surface = null,
    old_viewport: c.D3DVIEWPORT8 = .{},
    restore_viewport: bool = false,
    began_scene: bool = false,

    const com = Com(RenderToSurface, c.ID3DXRenderToSurface);
    const vtbl: c.ID3DXRenderToSurfaceVtbl = .{
        .QueryInterface = com.queryInterface,
        .AddRef = com.addRef,
        .Release = com.release,
        .GetDevice = getDevice,
        .GetDesc = getDesc,
        .BeginScene = beginScene,
        .EndScene = endScene,
        .OnLostDevice = onLostDevice,
        .OnResetDevice = onResetDevice,
    };

    fn destroy(r: *RenderToSurface) void {
        r.lose();
        _ = call(r.dev, "Release", .{});
        gpa.destroy(r);
    }
    fn lose(r: *RenderToSurface) void {
        release(r.own_target);
        release(r.own_depth);
        r.own_target = null;
        r.own_depth = null;
    }
    fn getDevice(this: [*c]c.ID3DXRenderToSurface, out: [*c]c.LPDIRECT3DDEVICE8) callconv(winapi) HRESULT {
        const r = com.self(this);
        _ = call(r.dev, "AddRef", .{});
        out.* = r.dev;
        return S_OK;
    }
    fn getDesc(this: [*c]c.ID3DXRenderToSurface, out: [*c]c.D3DXRTS_DESC) callconv(winapi) HRESULT {
        out.* = com.self(this).desc;
        return S_OK;
    }
    fn onLostDevice(this: [*c]c.ID3DXRenderToSurface) callconv(winapi) HRESULT {
        com.self(this).lose();
        return S_OK;
    }
    fn onResetDevice(this: [*c]c.ID3DXRenderToSurface) callconv(winapi) HRESULT {
        _ = this;
        return S_OK;
    }

    fn beginScene(this: [*c]c.ID3DXRenderToSurface, surface: c.LPDIRECT3DSURFACE8, viewport: [*c]const c.D3DVIEWPORT8) callconv(winapi) HRESULT {
        const r = com.self(this);
        if (r.target != null or surface == null) return D3DERR_INVALIDCALL;
        r.begin(surface, viewport) catch |err| {
            r.unwind();
            return result(err);
        };
        return S_OK;
    }

    fn begin(r: *RenderToSurface, surface: *Surface, viewport: [*c]const c.D3DVIEWPORT8) !void {
        const dev = r.dev;
        _ = call(surface, "AddRef", .{});
        r.target = surface;
        try check(call(dev, "GetRenderTarget", .{&r.old_target}));
        // no depth buffer is no error
        if (failed(call(dev, "GetDepthStencilSurface", .{&r.old_depth}))) r.old_depth = null;
        // a pure device has no Get* for state: then the viewport is left to the caller
        r.restore_viewport = !failed(call(dev, "GetViewport", .{&r.old_viewport}));
        const desc = try surfaceDesc(surface);
        if (desc.Usage & D3DUSAGE_RENDERTARGET != 0) {
            r.drawn = surface;
        } else {
            if (r.own_target == null)
                try check(call(dev, "CreateRenderTarget", .{ r.desc.Width, r.desc.Height, r.desc.Format, 0, 1, &r.own_target }));
            r.drawn = r.own_target;
        }
        var depth: [*c]Surface = null;
        if (r.desc.DepthStencil != 0) {
            if (r.own_depth == null)
                try check(call(dev, "CreateDepthStencilSurface", .{ r.desc.Width, r.desc.Height, r.desc.DepthStencilFormat, 0, &r.own_depth }));
            depth = r.own_depth;
        }
        try check(call(dev, "SetRenderTarget", .{ r.drawn, depth }));
        // inside the caller's own scene already: draw within it
        r.began_scene = !failed(call(dev, "BeginScene", .{}));
        if (viewport != null) try check(call(dev, "SetViewport", .{viewport}));
    }

    /// Back to the old render target and viewport, the references dropped.
    fn unwind(r: *RenderToSurface) void {
        if (r.old_target != null) _ = call(r.dev, "SetRenderTarget", .{ r.old_target, r.old_depth });
        if (r.restore_viewport) _ = call(r.dev, "SetViewport", .{&r.old_viewport});
        release(r.old_target);
        release(r.old_depth);
        release(r.target);
        r.old_target = null;
        r.old_depth = null;
        r.target = null;
        r.drawn = null;
        r.restore_viewport = false;
    }

    fn endScene(this: [*c]c.ID3DXRenderToSurface) callconv(winapi) HRESULT {
        const r = com.self(this);
        if (r.target == null) return D3DERR_INVALIDCALL;
        var res = S_OK;
        if (r.began_scene) res = call(r.dev, "EndScene", .{});
        r.began_scene = false;
        if (r.drawn != r.target) {
            copyBack(r.drawn.?, r.target.?) catch |err| {
                res = result(err);
            };
        }
        r.unwind();
        return res;
    }

    /// The drawn render target into the caller's surface (as much as both hold).
    fn copyBack(from: *Surface, to: *Surface) !void {
        const src = try Locked.open(from, false);
        const td = try surfaceDesc(to);
        const img = blk: {
            defer src.close() catch {};
            break :blk try image.read(gpa, src.pixels, .{ .left = 0, .top = 0, .right = @min(src.pixels.w, td.Width), .bottom = @min(src.pixels.h, td.Height) });
        };
        defer img.deinit(gpa);
        const rect = c.RECT{ .left = 0, .top = 0, .right = @intCast(img.w), .bottom = @intCast(img.h) };
        try writeSurface(to, &rect, img);
    }
};

export fn D3DXCreateRenderToSurface(dev: *Device, width: c_uint, height: c_uint, format: c.D3DFORMAT, depth_stencil: c.WINBOOL, depth_format: c.D3DFORMAT, out: *[*c]c.ID3DXRenderToSurface) callconv(winapi) HRESULT {
    out.* = null;
    const r = gpa.create(RenderToSurface) catch return E_OUTOFMEMORY;
    r.* = .{
        .iface = .{ .lpVtbl = &RenderToSurface.vtbl },
        .refs = 1,
        .dev = dev,
        .desc = .{ .Width = width, .Height = height, .Format = format, .DepthStencil = depth_stencil, .DepthStencilFormat = depth_format },
    };
    _ = call(dev, "AddRef", .{});
    out.* = &r.iface;
    return S_OK;
}

// ---- ID3DXMesh ----------------------------------------------------------------------------------------------------

const D3DXMESH_32BIT: u32 = 0x001;
const D3DXMESHOPT_COMPACT: u32 = 0x01000000;
const D3DXMESHOPT_ATTRSORT: u32 = 0x02000000;
const D3DXMESHOPT_VERTEXCACHE: u32 = 0x04000000;
const D3DXMESHOPT_STRIPREORDER: u32 = 0x08000000;
const D3DXMESHOPT_IGNOREVERTS: u32 = 0x10000000;
const D3DXWELDEPSILONS_DONOTREMOVEVERTICES: u32 = 0x4;
const D3DPT_TRIANGLELIST: u32 = 4;
const D3DFMT_INDEX16: u32 = 101;
const D3DFMT_INDEX32: u32 = 102;

/// The bytes of a vertex of an FVF code: the position (with blend weights), normal, point size, colours and texture
/// coordinates (each set 1 to 4 floats, D3DFVF_TEXCOORDSIZE).
fn fvfSize(fvf: u32) u32 {
    var n: u32 = switch (fvf & 0xe) {
        0x2 => 12, // XYZ
        0x4 => 16, // XYZRHW
        0x6, 0x8, 0xa, 0xc, 0xe => 12 + 4 * ((fvf & 0xe) / 2 - 2), // XYZB1..5
        else => 0,
    };
    if (fvf & 0x10 != 0) n += 12; // NORMAL
    if (fvf & 0x20 != 0) n += 4; // PSIZE
    if (fvf & 0x40 != 0) n += 4; // DIFFUSE
    if (fvf & 0x80 != 0) n += 4; // SPECULAR
    const sets = (fvf >> 8) & 0xf;
    for (0..sets) |i| {
        n += switch ((fvf >> @intCast(16 + 2 * i)) & 3) {
            0 => 8,
            1 => 12,
            2 => 16,
            else => 4,
        };
    }
    return n;
}

/// D3DXMESH_* to the buffers' usage and pool: the vertex buffer's flags in the low bits, the index buffer's the same
/// shifted by 4 (VB_SYSTEMMEM 0x10 / IB_SYSTEMMEM 0x100, ...); DONOTCLIP, POINTS and the patches go to both.
fn bufferUsage(options: u32, comptime index: bool) struct { usage: u32, pool: u32 } {
    const shift: u5 = if (index) 4 else 0;
    const o = options >> shift;
    var usage: u32 = 0;
    if (o & 0x40 != 0) usage |= 0x8; // WRITEONLY
    if (o & 0x80 != 0) usage |= 0x200; // DYNAMIC
    if (options & (if (index) @as(u32, 0x10000) else 0x8000) != 0) usage |= 0x10; // SOFTWAREPROCESSING
    if (options & 0x2 != 0) usage |= 0x20; // DONOTCLIP
    if (options & 0x4 != 0) usage |= 0x40; // POINTS
    if (options & 0x8 != 0) usage |= 0x80; // RTPATCHES
    if (options & 0x4000 != 0) usage |= 0x100; // NPATCHES
    const pool: u32 = if (o & 0x10 != 0) D3DPOOL_SYSTEMMEM else if (o & 0x20 != 0) 1 else 0;
    return .{ .usage = usage, .pool = pool };
}

const Mesh = struct {
    iface: c.ID3DXMesh,
    refs: c.ULONG,
    dev: *Device,
    options: u32,
    fvf: u32,
    stride: u32,
    num_faces: u32,
    num_verts: u32,
    vb: [*c]c.IDirect3DVertexBuffer8 = null,
    ib: [*c]c.IDirect3DIndexBuffer8 = null,
    /// a DWORD per face, in system memory as D3DX kept it
    attrs: []u32,
    /// after OptimizeInplace's attribute sort; null until then (DrawSubset scans the attributes)
    table: ?[]mesh.AttributeRange = null,

    const com = Com(Mesh, c.ID3DXMesh);
    const vtbl: c.ID3DXMeshVtbl = .{
        .QueryInterface = com.queryInterface,
        .AddRef = com.addRef,
        .Release = com.release,
        .DrawSubset = drawSubset,
        .GetNumFaces = getNumFaces,
        .GetNumVertices = getNumVertices,
        .GetFVF = getFVF,
        .GetDeclaration = getDeclaration,
        .GetOptions = getOptions,
        .GetDevice = getDevice,
        .CloneMeshFVF = cloneMeshFVF,
        .CloneMesh = cloneMesh,
        .GetVertexBuffer = getVertexBuffer,
        .GetIndexBuffer = getIndexBuffer,
        .LockVertexBuffer = lockVertexBuffer,
        .UnlockVertexBuffer = unlockVertexBuffer,
        .LockIndexBuffer = lockIndexBuffer,
        .UnlockIndexBuffer = unlockIndexBuffer,
        .GetAttributeTable = getAttributeTable,
        .ConvertPointRepsToAdjacency = convertPointRepsToAdjacency,
        .ConvertAdjacencyToPointReps = convertAdjacencyToPointReps,
        .GenerateAdjacency = generateAdjacency,
        .LockAttributeBuffer = lockAttributeBuffer,
        .UnlockAttributeBuffer = unlockAttributeBuffer,
        .Optimize = optimize,
        .OptimizeInplace = optimizeInplace,
    };

    fn create(dev: *Device, faces: u32, verts: u32, options: u32, fvf: u32) !*Mesh {
        const stride = fvfSize(fvf);
        if (faces == 0 or verts == 0 or stride == 0) return error.Invalid;
        const wide = options & D3DXMESH_32BIT != 0;
        if (!wide and verts > 0xffff) return error.Invalid;
        const m = try gpa.create(Mesh);
        errdefer gpa.destroy(m);
        const attrs = try gpa.alloc(u32, faces);
        errdefer gpa.free(attrs);
        @memset(attrs, 0);
        m.* = .{ .iface = .{ .lpVtbl = &vtbl }, .refs = 1, .dev = dev, .options = options, .fvf = fvf, .stride = stride, .num_faces = faces, .num_verts = verts, .attrs = attrs };
        errdefer {
            release(m.vb);
            release(m.ib);
        }
        const vbu = bufferUsage(options, false);
        try check(call(dev, "CreateVertexBuffer", .{ verts * stride, vbu.usage, fvf, vbu.pool, &m.vb }));
        const ibu = bufferUsage(options, true);
        try check(call(dev, "CreateIndexBuffer", .{ faces * 3 * m.indexSize(), ibu.usage, if (wide) D3DFMT_INDEX32 else D3DFMT_INDEX16, ibu.pool, &m.ib }));
        _ = call(dev, "AddRef", .{});
        return m;
    }

    fn destroy(m: *Mesh) void {
        release(m.vb);
        release(m.ib);
        if (m.table) |t| gpa.free(t);
        gpa.free(m.attrs);
        _ = call(m.dev, "Release", .{});
        gpa.destroy(m);
    }

    fn indexSize(m: *const Mesh) u32 {
        return if (m.options & D3DXMESH_32BIT != 0) 4 else 2;
    }

    fn setTable(m: *Mesh, table: ?[]mesh.AttributeRange) void {
        if (m.table) |t| gpa.free(t);
        m.table = table;
    }

    /// The vertex and index buffers locked for the work in mesh.zig, as bytes.
    const Buffers = struct {
        m: *Mesh,
        verts: []u8,
        indices: []u8,

        fn open(m: *Mesh, flags: u32) !Buffers {
            var v: [*c]u8 = null;
            try check(call(m.vb, "Lock", .{ 0, 0, &v, flags }));
            errdefer _ = call(m.vb, "Unlock", .{});
            var i: [*c]u8 = null;
            try check(call(m.ib, "Lock", .{ 0, 0, &i, flags }));
            return .{ .m = m, .verts = v[0 .. m.num_verts * m.stride], .indices = i[0 .. m.num_faces * 3 * m.indexSize()] };
        }
        fn close(b: Buffers) void {
            _ = call(b.m.ib, "Unlock", .{});
            _ = call(b.m.vb, "Unlock", .{});
        }
    };

    fn drawSubset(this: [*c]c.ID3DXMesh, id: c.DWORD) callconv(winapi) HRESULT {
        const m = com.self(this);
        const dev = m.dev;
        var r = call(dev, "SetVertexShader", .{m.fvf});
        if (!failed(r)) r = call(dev, "SetStreamSource", .{ 0, m.vb, m.stride });
        if (!failed(r)) r = call(dev, "SetIndices", .{ m.ib, 0 });
        if (failed(r)) return r;
        if (m.table) |table| {
            for (table) |a| {
                if (a.attrib_id != id or a.face_count == 0) continue;
                r = call(dev, "DrawIndexedPrimitive", .{ D3DPT_TRIANGLELIST, a.vertex_start, a.vertex_count, a.face_start * 3, a.face_count });
                if (failed(r)) return r;
            }
            return S_OK;
        }
        var from: u32 = 0;
        while (mesh.nextRun(m.attrs, id, from)) |run| : (from = run.start + run.count) {
            r = call(dev, "DrawIndexedPrimitive", .{ D3DPT_TRIANGLELIST, 0, m.num_verts, run.start * 3, run.count });
            if (failed(r)) return r;
        }
        return S_OK;
    }

    fn getNumFaces(this: [*c]c.ID3DXMesh) callconv(winapi) c.DWORD {
        return com.self(this).num_faces;
    }
    fn getNumVertices(this: [*c]c.ID3DXMesh) callconv(winapi) c.DWORD {
        return com.self(this).num_verts;
    }
    fn getFVF(this: [*c]c.ID3DXMesh) callconv(winapi) c.DWORD {
        return com.self(this).fvf;
    }
    fn getOptions(this: [*c]c.ID3DXMesh) callconv(winapi) c.DWORD {
        return com.self(this).options;
    }
    /// Not used by the game (a vertex shader declaration of the FVF).
    fn getDeclaration(this: [*c]c.ID3DXMesh, decl: [*c]c.DWORD) callconv(winapi) HRESULT {
        _ = .{ this, decl };
        return E_NOTIMPL;
    }
    fn getDevice(this: [*c]c.ID3DXMesh, out: [*c]c.LPDIRECT3DDEVICE8) callconv(winapi) HRESULT {
        const m = com.self(this);
        _ = call(m.dev, "AddRef", .{});
        out.* = m.dev;
        return S_OK;
    }
    fn getVertexBuffer(this: [*c]c.ID3DXMesh, out: [*c]c.LPDIRECT3DVERTEXBUFFER8) callconv(winapi) HRESULT {
        const m = com.self(this);
        _ = call(m.vb, "AddRef", .{});
        out.* = m.vb;
        return S_OK;
    }
    fn getIndexBuffer(this: [*c]c.ID3DXMesh, out: [*c]c.LPDIRECT3DINDEXBUFFER8) callconv(winapi) HRESULT {
        const m = com.self(this);
        _ = call(m.ib, "AddRef", .{});
        out.* = m.ib;
        return S_OK;
    }
    fn lockVertexBuffer(this: [*c]c.ID3DXMesh, flags: c.DWORD, out: [*c][*c]c.BYTE) callconv(winapi) HRESULT {
        return call(com.self(this).vb, "Lock", .{ 0, 0, out, flags });
    }
    fn unlockVertexBuffer(this: [*c]c.ID3DXMesh) callconv(winapi) HRESULT {
        return call(com.self(this).vb, "Unlock", .{});
    }
    fn lockIndexBuffer(this: [*c]c.ID3DXMesh, flags: c.DWORD, out: [*c][*c]c.BYTE) callconv(winapi) HRESULT {
        return call(com.self(this).ib, "Lock", .{ 0, 0, out, flags });
    }
    fn unlockIndexBuffer(this: [*c]c.ID3DXMesh) callconv(winapi) HRESULT {
        return call(com.self(this).ib, "Unlock", .{});
    }
    /// A writable lock drops the attribute table (the attributes may change): DrawSubset scans them until the next
    /// attribute sort.
    fn lockAttributeBuffer(this: [*c]c.ID3DXMesh, flags: c.DWORD, out: [*c][*c]c.DWORD) callconv(winapi) HRESULT {
        const m = com.self(this);
        if (flags & D3DLOCK_READONLY == 0) m.setTable(null);
        out.* = m.attrs.ptr;
        return S_OK;
    }
    fn unlockAttributeBuffer(this: [*c]c.ID3DXMesh) callconv(winapi) HRESULT {
        _ = this;
        return S_OK;
    }
    fn getAttributeTable(this: [*c]c.ID3DXMesh, out: [*c]c.D3DXATTRIBUTERANGE, size: [*c]c.DWORD) callconv(winapi) HRESULT {
        const m = com.self(this);
        const table = m.table orelse &.{};
        if (out == null) {
            if (size != null) size.* = @intCast(table.len);
            return S_OK;
        }
        const n = if (size != null) @min(size.*, table.len) else table.len;
        for (table[0..n], 0..) |a, i| out[i] = .{ .AttribId = a.attrib_id, .FaceStart = a.face_start, .FaceCount = a.face_count, .VertexStart = a.vertex_start, .VertexCount = a.vertex_count };
        return S_OK;
    }
    /// Point representatives are not used by the game.
    fn convertPointRepsToAdjacency(this: [*c]c.ID3DXMesh, preps: [*c]const c.DWORD, adj: [*c]c.DWORD) callconv(winapi) HRESULT {
        _ = .{ this, preps, adj };
        return E_NOTIMPL;
    }
    fn convertAdjacencyToPointReps(this: [*c]c.ID3DXMesh, adj: [*c]const c.DWORD, preps: [*c]c.DWORD) callconv(winapi) HRESULT {
        _ = .{ this, adj, preps };
        return E_NOTIMPL;
    }
    /// Faces are neighbours where they share two vertex indices (the epsilon is not used: vertices are welded
    /// exactly).
    fn generateAdjacency(this: [*c]c.ID3DXMesh, epsilon: f32, adj: [*c]c.DWORD) callconv(winapi) HRESULT {
        _ = epsilon;
        const m = com.self(this);
        if (adj == null) return D3DERR_INVALIDCALL;
        m.adjacency(adj[0 .. 3 * m.num_faces]) catch |err| return result(err);
        return S_OK;
    }

    fn adjacency(m: *Mesh, out: []u32) !void {
        var i: [*c]u8 = null;
        try check(call(m.ib, "Lock", .{ 0, 0, &i, D3DLOCK_READONLY }));
        defer _ = call(m.ib, "Unlock", .{});
        const bytes = i[0 .. m.num_faces * 3 * m.indexSize()];
        if (m.indexSize() == 4) try mesh.adjacency(u32, gpa, indices(u32, bytes), out) else try mesh.adjacency(u16, gpa, indices(u16, bytes), out);
    }

    /// A copy in other buffers (options) and on another device: the same FVF only (the game clones to its own).
    fn cloneMeshFVF(this: [*c]c.ID3DXMesh, options: c.DWORD, fvf: c.DWORD, dev: c.LPDIRECT3DDEVICE8, out: [*c]c.LPD3DXMESH) callconv(winapi) HRESULT {
        const m = com.self(this);
        if (out == null) return D3DERR_INVALIDCALL;
        out.* = null;
        if (fvf != m.fvf) return E_NOTIMPL;
        const copy = m.clone(options, dev orelse m.dev) catch |err| return result(err);
        out.* = &copy.iface;
        return S_OK;
    }

    fn clone(m: *Mesh, options: u32, dev: *Device) !*Mesh {
        const n = try create(dev, m.num_faces, m.num_verts, options, m.fvf);
        errdefer n.destroy();
        if (n.indexSize() != m.indexSize()) return error.Invalid;
        const from = try Buffers.open(m, D3DLOCK_READONLY);
        defer from.close();
        const to = try Buffers.open(n, 0);
        defer to.close();
        @memcpy(to.verts, from.verts);
        @memcpy(to.indices, from.indices);
        @memcpy(n.attrs, m.attrs);
        if (m.table) |t| n.table = try gpa.dupe(mesh.AttributeRange, t);
        return n;
    }

    /// Not used by the game (a clone to a vertex shader declaration).
    fn cloneMesh(this: [*c]c.ID3DXMesh, options: c.DWORD, decl: [*c]const c.DWORD, dev: c.LPDIRECT3DDEVICE8, out: [*c]c.LPD3DXMESH) callconv(winapi) HRESULT {
        _ = .{ this, options, decl, dev };
        if (out != null) out.* = null;
        return E_NOTIMPL;
    }

    /// OptimizeInplace on a clone with options.
    fn optimize(this: [*c]c.ID3DXMesh, flags: c.DWORD, adj_in: [*c]const c.DWORD, adj_out: [*c]c.DWORD, face_remap: [*c]c.DWORD, vertex_remap: [*c]c.LPD3DXBUFFER, out: [*c]c.LPD3DXMESH) callconv(winapi) HRESULT {
        const m = com.self(this);
        if (out == null) return D3DERR_INVALIDCALL;
        out.* = null;
        const copy = m.clone(m.options, m.dev) catch |err| return result(err);
        const r = optimizeInplace(&copy.iface, flags, adj_in, adj_out, face_remap, vertex_remap);
        if (failed(r)) {
            copy.destroy();
            return r;
        }
        out.* = &copy.iface;
        return S_OK;
    }

    /// The faces sorted by attribute with an attribute table (ATTRSORT; VERTEXCACHE and STRIPREORDER imply it), and
    /// the vertices no face uses dropped (COMPACT and those three, unless IGNOREVERTS), in the order the faces use
    /// them for VERTEXCACHE (so each subset's are together). VERTEXCACHE does not reorder the faces within a
    /// subset for the cache (the draw is the same, only its speed could differ).
    fn optimizeInplace(this: [*c]c.ID3DXMesh, flags: c.DWORD, adj_in: [*c]const c.DWORD, adj_out: [*c]c.DWORD, face_remap: [*c]c.DWORD, vertex_remap: [*c]c.LPD3DXBUFFER) callconv(winapi) HRESULT {
        const m = com.self(this);
        if (vertex_remap != null) vertex_remap.* = null;
        if (m.indexSize() == 4)
            m.optimizeWith(u32, flags, adj_in, adj_out, face_remap, vertex_remap) catch |err| return result(err)
        else
            m.optimizeWith(u16, flags, adj_in, adj_out, face_remap, vertex_remap) catch |err| return result(err);
        return S_OK;
    }

    fn optimizeWith(m: *Mesh, comptime I: type, flags: u32, adj_in: [*c]const c.DWORD, adj_out: [*c]c.DWORD, face_remap: [*c]c.DWORD, vertex_remap: [*c]c.LPD3DXBUFFER) !void {
        const sort = flags & (D3DXMESHOPT_ATTRSORT | D3DXMESHOPT_VERTEXCACHE | D3DXMESHOPT_STRIPREORDER) != 0;
        const compact = (sort or flags & D3DXMESHOPT_COMPACT != 0) and flags & D3DXMESHOPT_IGNOREVERTS == 0;
        const b = try Buffers.open(m, 0);
        defer b.close();
        const idx = indices(I, b.indices);
        const faces = m.num_faces;
        const adj: ?[]u32 = if (adj_out != null) adj_out[0 .. 3 * faces] else null;
        if (adj) |a| {
            if (adj_in != null) @memcpy(a, adj_in[0 .. 3 * faces]) else try mesh.adjacency(I, gpa, idx, a);
        }
        const fr: ?[]u32 = if (face_remap != null) face_remap[0..faces] else null;
        if (sort) {
            gpa.free(try mesh.sortByAttribute(I, gpa, idx, m.attrs, fr, adj));
        } else if (fr) |r| for (r, 0..) |*x, f| {
            x.* = @intCast(f);
        };
        const vr = try gpa.alloc(u32, m.num_verts);
        defer gpa.free(vr);
        if (compact) {
            m.num_verts = try mesh.compact(I, gpa, b.verts, m.stride, m.num_verts, idx, flags & D3DXMESHOPT_VERTEXCACHE != 0, vr);
        } else for (vr, 0..) |*x, v| {
            x.* = @intCast(v);
        }
        if (sort) m.setTable(try mesh.attributeTable(I, gpa, idx, m.attrs));
        try remapBuffer(vertex_remap, vr);
    }
};

fn indices(comptime I: type, bytes: []u8) []I {
    return @alignCast(std.mem.bytesAsSlice(I, bytes));
}

export fn D3DXCreateMeshFVF(faces: c.DWORD, verts: c.DWORD, options: c.DWORD, fvf: c.DWORD, dev: *Device, out: *[*c]c.ID3DXMesh) callconv(winapi) HRESULT {
    out.* = null;
    const m = Mesh.create(dev, faces, verts, options, fvf) catch |err| return result(err);
    out.* = &m.iface;
    return S_OK;
}

/// Merges the vertices whose every component is equal, the indices pointed at the first of each, and drops the ones
/// no longer used (unless D3DXWELDEPSILONS_DONOTREMOVEVERTICES). The game welds with all epsilons 0, which is
/// what this does for any: equal means equal bytes. adj_in is not needed; adj_out gets the adjacency after.
export fn D3DXWeldVertices(m_iface: *c.ID3DXMesh, eps: ?*const c.D3DXWELDEPSILONS, adj_in: [*c]const c.DWORD, adj_out: [*c]c.DWORD, face_remap: [*c]c.DWORD, vertex_remap: [*c]c.LPD3DXBUFFER) callconv(winapi) HRESULT {
    _ = adj_in;
    const m = Mesh.com.self(m_iface);
    if (vertex_remap != null) vertex_remap.* = null;
    const remove = if (eps) |e| e.Flags & D3DXWELDEPSILONS_DONOTREMOVEVERTICES == 0 else true;
    if (m.indexSize() == 4)
        weldWith(u32, m, remove, adj_out, face_remap, vertex_remap) catch |err| return result(err)
    else
        weldWith(u16, m, remove, adj_out, face_remap, vertex_remap) catch |err| return result(err);
    return S_OK;
}

fn weldWith(comptime I: type, m: *Mesh, remove: bool, adj_out: [*c]c.DWORD, face_remap: [*c]c.DWORD, vertex_remap: [*c]c.LPD3DXBUFFER) !void {
    const b = try Mesh.Buffers.open(m, 0);
    defer b.close();
    const idx = indices(I, b.indices);
    const vr = try gpa.alloc(u32, m.num_verts);
    defer gpa.free(vr);
    m.num_verts = try mesh.weld(I, gpa, b.verts, m.stride, m.num_verts, idx, remove, vr);
    if (face_remap != null) for (face_remap[0..m.num_faces], 0..) |*x, f| {
        x.* = @intCast(f);
    };
    if (adj_out != null) try mesh.adjacency(I, gpa, idx, adj_out[0 .. 3 * m.num_faces]);
    // the attribute table's vertex ranges moved with the vertices
    if (m.table != null) m.setTable(try mesh.attributeTable(I, gpa, idx, m.attrs));
    try remapBuffer(vertex_remap, vr);
}
