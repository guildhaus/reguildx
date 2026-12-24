//! The deterministic math's check on the linked exe (docs/zig-server.md, Foundations): `mathimports <exe>` reads the
//! exe's import table and fails (exit 1) on an import of the C runtime's math other than the allowed ones. Its math
//! (ucrtbase.dll behind `api-ms-win-crt-math`) picks its code by the CPU at run time, so a simulation that called it
//! could compute otherwise on another PC; the game's rounding functions come from dmath (include/dmath.h). The check
//! catches every way to the DLL: a C unit, a Zig unit's @sin or std.math call that the link resolves there, a
//! library. Not caught: a function looked up at run time (GetProcAddress) or loaded by a delay-load table.
//!
//! Part of `zig build` (build.zig): it runs on every link of reguildx.exe.

const std = @import("std");
const Io = std.Io;
const Allocator = std.mem.Allocator;

/// Allowed whatever the DLL: the gamma ramp's pow (tl/d8_vesa.c, presentation, `(pow)(` past dmath.h) and the CRT
/// start's __setusermatherr (mingw's crt, which hooks the math errors)
const allowed = [_][]const u8{ "pow", "__setusermatherr" };

/// The API set of the CRT's math: every import from it is math
const math_api_set = "api-ms-win-crt-math-";

/// The C runtimes that export the math besides other things: only their math functions count
const crt_dlls = [_][]const u8{ "ucrtbase.dll", "msvcrt.dll" };
/// msvcr70.dll ... msvcr120.dll
const crt_dll_prefix = "msvcr";

/// math.h's functions; each also with the suffixes f and l, and as the MSVC intrinsics _CI<name>
const math_names = [_][]const u8{
    "sin",     "cos",    "tan",    "asin",       "acos",    "atan",      "atan2",     "sinh",  "cosh",
    "tanh",    "asinh",  "acosh",  "atanh",      "exp",     "exp2",      "expm1",     "log",   "log2",
    "log10",   "log1p",  "logb",   "ilogb",      "pow",     "sqrt",      "cbrt",      "hypot", "erf",
    "erfc",    "tgamma", "lgamma", "rint",       "lrint",   "llrint",    "nearbyint", "round", "lround",
    "llround", "trunc",  "floor",  "ceil",       "fmod",    "remainder", "remquo",    "fma",   "fabs",
    "frexp",   "ldexp",  "modf",   "scalbn",     "scalbln", "copysign",  "nextafter", "fdim",  "fmax",
    "fmin",    "_ftol",  "_ftol2", "_ftol2_sse",
};

pub const Import = struct { dll: []const u8, name: []const u8 };

pub const Error = error{ NotPe, Truncated, BadRva };

/// The named imports of the PE image (ordinal imports left out: no CRT math is imported by ordinal)
pub fn imports(arena: Allocator, image: []const u8) (Error || Allocator.Error)![]Import {
    const pe_at = try u32At(image, 0x3c);
    if (image.len < 2 or !std.mem.eql(u8, image[0..2], "MZ")) return error.NotPe;
    if (pe_at > image.len or image.len - pe_at < 4 or !std.mem.eql(u8, image[pe_at..][0..4], "PE\x00\x00"))
        return error.NotPe;
    const coff = pe_at + 4;
    const n_sections = try u16At(image, coff + 2);
    const opt_size = try u16At(image, coff + 16);
    const opt = coff + 20;
    const pe32_plus = switch (try u16At(image, opt)) {
        0x10b => false,
        0x20b => true,
        else => return error.NotPe,
    };
    // the data directories: after the optional header's fixed part, 8 bytes each; the import table is the second
    const dirs = opt + @as(usize, if (pe32_plus) 112 else 96);
    const import_dir = dirs + 8;
    if (import_dir + 8 > opt + opt_size) return &.{};
    const import_rva = try u32At(image, import_dir);
    if (import_rva == 0) return &.{};
    const sections = image[0..@min(image.len, opt + opt_size + @as(usize, n_sections) * section_size)];
    if (sections.len < opt + opt_size + @as(usize, n_sections) * section_size) return error.Truncated;
    const pe: Pe = .{ .image = image, .sections = sections[opt + opt_size ..] };

    var list: std.ArrayList(Import) = .empty;
    var desc = try pe.offset(import_rva);
    while (true) : (desc += import_descriptor_size) {
        const lookup_rva = try u32At(image, desc);
        const name_rva = try u32At(image, desc + 12);
        const thunk_rva = try u32At(image, desc + 16);
        if (name_rva == 0) break;
        const dll = try pe.string(name_rva);
        // the lookup table; an old linker's image may have only the address table, which holds it before binding
        var entry = try pe.offset(if (lookup_rva != 0) lookup_rva else thunk_rva);
        while (true) {
            const ordinal_flag: u64 = if (pe32_plus) 1 << 63 else 1 << 31;
            const v: u64 = if (pe32_plus) try u64At(image, entry) else try u32At(image, entry);
            entry += if (pe32_plus) 8 else 4;
            if (v == 0) break;
            if (v & ordinal_flag != 0) continue;
            // a hint (u16), then the name
            const name = try pe.string(@as(u32, @truncate(v)) + 2);
            try list.append(arena, .{ .dll = dll, .name = name });
        }
    }
    return list.items;
}

/// Whether the import is runtime math the game must not call
pub fn forbidden(imp: Import) bool {
    for (allowed) |a| if (std.mem.eql(u8, imp.name, a)) return false;
    if (std.ascii.startsWithIgnoreCase(imp.dll, math_api_set)) return true;
    const crt = for (crt_dlls) |d| {
        if (std.ascii.eqlIgnoreCase(imp.dll, d)) break true;
    } else std.ascii.startsWithIgnoreCase(imp.dll, crt_dll_prefix);
    return crt and isMathName(imp.name);
}

fn isMathName(name: []const u8) bool {
    const base = if (std.mem.startsWith(u8, name, "_CI")) name[3..] else name;
    for (math_names) |m| {
        if (std.mem.eql(u8, base, m)) return true;
        if (base.len == m.len + 1 and std.mem.startsWith(u8, base, m) and (base[m.len] == 'f' or base[m.len] == 'l'))
            return true;
    }
    return false;
}

const section_size = 40;
const import_descriptor_size = 20;

const Pe = struct {
    image: []const u8,
    sections: []const u8,

    /// the file offset of an RVA, by the section that holds it
    fn offset(pe: Pe, rva: u32) Error!usize {
        var at: usize = 0;
        while (at + section_size <= pe.sections.len) : (at += section_size) {
            const s = pe.sections[at..][0..section_size];
            const va = std.mem.readInt(u32, s[12..16], .little);
            const size = @max(std.mem.readInt(u32, s[8..12], .little), std.mem.readInt(u32, s[16..20], .little));
            if (rva >= va and rva - va < size) return std.mem.readInt(u32, s[20..24], .little) + (rva - va);
        }
        return error.BadRva;
    }

    fn string(pe: Pe, rva: u32) Error![]const u8 {
        const at = try pe.offset(rva);
        if (at >= pe.image.len) return error.Truncated;
        const end = std.mem.indexOfScalarPos(u8, pe.image, at, 0) orelse return error.Truncated;
        return pe.image[at..end];
    }
};

fn u16At(b: []const u8, at: usize) Error!u16 {
    if (at > b.len or b.len - at < 2) return error.Truncated;
    return std.mem.readInt(u16, b[at..][0..2], .little);
}

fn u32At(b: []const u8, at: usize) Error!u32 {
    if (at > b.len or b.len - at < 4) return error.Truncated;
    return std.mem.readInt(u32, b[at..][0..4], .little);
}

fn u64At(b: []const u8, at: usize) Error!u64 {
    if (at > b.len or b.len - at < 8) return error.Truncated;
    return std.mem.readInt(u64, b[at..][0..8], .little);
}

pub fn main(init: std.process.Init) !void {
    const io = init.io;
    const arena = init.arena.allocator();
    const args = try init.minimal.args.toSlice(arena);
    var buf: [4096]u8 = undefined;
    var fw = Io.File.stderr().writer(io, &buf);
    const out = &fw.interface;
    if (args.len != 2) {
        try out.print("usage: mathimports <exe>\n", .{});
        try out.flush();
        std.process.exit(2);
    }
    const image = try Io.Dir.cwd().readFileAlloc(io, args[1], arena, .unlimited);
    const list = imports(arena, image) catch |err| {
        try out.print("mathimports: {s}: cannot read its import table: {t}\n", .{ args[1], err });
        try out.flush();
        std.process.exit(2);
    };
    var bad: usize = 0;
    for (list) |imp| if (forbidden(imp)) {
        if (bad == 0) try out.print("mathimports: {s} imports the C runtime's math, which differs between CPUs; " ++
            "the game's rounding functions come from dmath (include/dmath.h, src/zig/dmath/, docs/zig-server.md " ++
            "Foundations):\n", .{args[1]});
        try out.print("  {s} from {s}\n", .{ imp.name, imp.dll });
        bad += 1;
    };
    try out.flush();
    if (bad != 0) std.process.exit(1);
}

/// A PE32 image with one section at RVA 0x1000, file offset 0x200, holding an import table of the given DLLs, each
/// with its names, laid out as a linker would: the descriptors, then per DLL its lookup table, its name and its names
fn testImage(arena: Allocator, dlls: []const struct { dll: []const u8, names: []const []const u8 }) ![]u8 {
    const file_at = 0x200;
    const va = 0x1000;
    var sec: std.ArrayList(u8) = .empty;
    try sec.appendNTimes(arena, 0, (dlls.len + 1) * import_descriptor_size);
    for (dlls, 0..) |d, i| {
        const lookup = sec.items.len;
        try sec.appendNTimes(arena, 0, (d.names.len + 1) * 4);
        const name_at = sec.items.len;
        try sec.appendSlice(arena, d.dll);
        try sec.append(arena, 0);
        for (d.names, 0..) |n, k| {
            std.mem.writeInt(u32, sec.items[lookup + k * 4 ..][0..4], @intCast(va + sec.items.len), .little);
            try sec.appendSlice(arena, &.{ 0, 0 }); // the hint
            try sec.appendSlice(arena, n);
            try sec.append(arena, 0);
        }
        const desc = sec.items[i * import_descriptor_size ..][0..import_descriptor_size];
        std.mem.writeInt(u32, desc[0..4], @intCast(va + lookup), .little);
        std.mem.writeInt(u32, desc[12..16], @intCast(va + name_at), .little);
        std.mem.writeInt(u32, desc[16..20], @intCast(va + lookup), .little);
    }
    const image = try arena.alloc(u8, file_at + sec.items.len);
    @memset(image, 0);
    @memcpy(image[0..2], "MZ");
    const pe_at = 0x40;
    std.mem.writeInt(u32, image[0x3c..0x40], pe_at, .little);
    @memcpy(image[pe_at..][0..4], "PE\x00\x00");
    const coff = pe_at + 4;
    const opt_size = 96 + 16 * 8;
    std.mem.writeInt(u16, image[coff + 2 ..][0..2], 1, .little);
    std.mem.writeInt(u16, image[coff + 16 ..][0..2], opt_size, .little);
    const opt = coff + 20;
    std.mem.writeInt(u16, image[opt..][0..2], 0x10b, .little);
    std.mem.writeInt(u32, image[opt + 96 + 8 ..][0..4], va, .little);
    const s = image[opt + opt_size ..][0..section_size];
    std.mem.writeInt(u32, s[8..12], @intCast(sec.items.len), .little);
    std.mem.writeInt(u32, s[12..16], va, .little);
    std.mem.writeInt(u32, s[16..20], @intCast(sec.items.len), .little);
    std.mem.writeInt(u32, s[20..24], file_at, .little);
    @memcpy(image[file_at..], sec.items);
    return image;
}

test "imports reads a PE32 image's named imports" {
    var arena: std.heap.ArenaAllocator = .init(std.testing.allocator);
    defer arena.deinit();
    const a = arena.allocator();
    const image = try testImage(a, &.{
        .{ .dll = "KERNEL32.dll", .names = &.{ "Sleep", "GetTickCount" } },
        .{ .dll = "api-ms-win-crt-math-l1-1-0.dll", .names = &.{"pow"} },
    });
    const list = try imports(a, image);
    try std.testing.expectEqual(@as(usize, 3), list.len);
    try std.testing.expectEqualStrings("KERNEL32.dll", list[0].dll);
    try std.testing.expectEqualStrings("Sleep", list[0].name);
    try std.testing.expectEqualStrings("GetTickCount", list[1].name);
    try std.testing.expectEqualStrings("api-ms-win-crt-math-l1-1-0.dll", list[2].dll);
    try std.testing.expectEqualStrings("pow", list[2].name);
}

test "imports refuses what is no PE image" {
    var arena: std.heap.ArenaAllocator = .init(std.testing.allocator);
    defer arena.deinit();
    try std.testing.expectError(error.Truncated, imports(arena.allocator(), "MZ"));
    var not_pe: [0x80]u8 = @splat(0);
    try std.testing.expectError(error.NotPe, imports(arena.allocator(), &not_pe));
}

test "forbidden: the math API set but the allowed, and the CRTs' math functions" {
    const set = "api-ms-win-crt-math-l1-1-0.dll";
    try std.testing.expect(!forbidden(.{ .dll = set, .name = "pow" }));
    try std.testing.expect(!forbidden(.{ .dll = set, .name = "__setusermatherr" }));
    try std.testing.expect(forbidden(.{ .dll = set, .name = "acos" }));
    try std.testing.expect(forbidden(.{ .dll = "API-MS-WIN-CRT-MATH-L1-1-0.DLL", .name = "lrintf" }));
    try std.testing.expect(forbidden(.{ .dll = set, .name = "_dclass" }));
    try std.testing.expect(forbidden(.{ .dll = "msvcrt.dll", .name = "sinf" }));
    try std.testing.expect(forbidden(.{ .dll = "ucrtbase.dll", .name = "_CIatan2" }));
    try std.testing.expect(forbidden(.{ .dll = "msvcr120.dll", .name = "log10" }));
    try std.testing.expect(!forbidden(.{ .dll = "msvcrt.dll", .name = "malloc" }));
    try std.testing.expect(!forbidden(.{ .dll = "msvcrt.dll", .name = "signal" }));
    try std.testing.expect(!forbidden(.{ .dll = "KERNEL32.dll", .name = "sin" }));
}
