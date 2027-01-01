//! The C header of the World's records, written from their Zig types: C includes it and declares none of them
//! itself. For each record the typedef with C's field names (a Zig field `holder_net_id` is C's `holderNetId`), a
//! `_Static_assert` of its size and of every field's offset in the game target's layout (layout.zig), so that the C
//! compiler checks the Zig types' layout field by field; the globals' `extern` declarations; the defines of the enums
//! that name a C prefix; and for the records that a Ref can name, the reference type and its accessors.
//!
//! What a record declares for the header:
//! - `c_name`: its C type name (also the struct tag, which C's forward declarations name);
//! - `c_anonymous`: the names of its union or struct fields that C reaches without their name (`o->cart.bldId` for
//!   a Zig `o.kind_data.cart.bld_id`);
//! - a field `generation: u16`, when it is the element of a global table: a Ref can name it (ref.zig), and C gets
//!   `<prefix><Type>Of(ref)` (the record or null), `<prefix><Type>Ref(p)` (none for null) and `<prefix><Type>Retire(p)`
//!   (a freed record's slot: its references stop resolving), the prefix the table's up to its first '_'.
//! - `c_pack`: C's `#pragma pack` of its typedef, the layout its Zig fields' `align` gives (layout.zig);
//! - `c_by_value`: C records outside the World hold it by value, so that their translation for Zig needs its fields;
//! - `c_includes`: the C headers of the types its `c_members` name, which the header includes before the records;
//! - `c_members`, of an inline union: a C header whose members C names over its bytes besides its Zig fields, which
//!   the header includes in the union (a raw Zig field, whose parts C still names).
//! An enum declares `c_prefix` for its values' defines.
//!
//! With WORLD_OPAQUE defined (the translation of C's headers for Zig, which takes the records from the Zig types
//! themselves) the header declares the record types only by their tags, but for those held by value.

const std = @import("std");
const layout = @import("layout.zig");
const ref = @import("ref.zig");
const Writer = std.Io.Writer;

/// A global of the World: its C name and its type (a record or a table of records).
pub const Global = struct {
    c_name: [:0]const u8,
    T: type,
    /// C reads it only: its writer is Zig
    c_const: bool = false,
    /// its value at the program's start, a `*const T`, where that is not zero (as the C original's initialised
    /// global); null: zero
    initial: ?*const anyopaque = null,
    /// not of the World (an Asset's, a Derived value): outside the World's guarded section (include/worldguard.h)
    unguarded: bool = false,
    /// the table whose slots this one's continue: a reference's slot past that table's end names a record here
    continues: ?[:0]const u8 = null,

    /// in the World's guarded section, whose storage is C's (world.h WORLD_STORAGE): zero bytes in the exe; a start
    /// of other values is set at the program's start (storage.zig setStarts)
    pub fn guarded(comptime g: Global) bool {
        return !g.c_const and !g.unguarded;
    }
};

/// Writes the header of the World whose globals are `globals`; `source` names where its Zig types are.
pub fn write(w: *Writer, comptime source: []const u8, comptime globals: []const Global) Writer.Error!void {
    @setEvalBranchQuota(100_000);
    const records = comptime blk: {
        @setEvalBranchQuota(100 * globals.len + 1000);
        var list: []const type = &.{};
        for (globals) |g| list = collect(g.T, list);
        break :blk list;
    };
    try w.writeAll("/* The World's records, written by the build from the Zig types of " ++ source ++
        " (src/zig/world/c_header.zig): change them there. */\n");
    try w.writeAll("#ifndef WORLD_H\n#define WORLD_H\n\n");
    try w.writeAll("#define WORLD_REF_NONE 0u\n#define WORLD_REF_FREED 0xffffffffu\n");
    // the read-only face of a unit compiled with WORLD_READONLY (docs/world.md, the fence)
    try w.writeAll("#include \"world_ro.h\"\n");
    inline for (records) |T| if (comptime referable(T, globals) != null)
        try w.print("typedef unsigned int {s}_REF;\n", .{T.c_name});
    // the records' natural layout, also where an includer has a narrower packing in force
    try w.writeAll("\n#include <stdbool.h>\n#include <stddef.h>\n#pragma pack(push, 8)\n");
    inline for (records) |T| if (comptime byValue(T)) try writeRecord(w, T, false);
    try w.writeAll("#pragma pack(pop)\n");
    try w.writeAll("\n#ifdef WORLD_OPAQUE\n");
    inline for (records) |T| if (comptime isRecord(T) and !byValue(T))
        try w.print("typedef {s} {s} {s};\n", .{ keyword(T), T.c_name, T.c_name });
    try w.writeAll("#else\n");
    inline for (records) |T| if (@hasDecl(T, "c_includes")) inline for (T.c_includes) |inc|
        try w.print("#include \"{s}\"\n", .{inc});
    try w.writeAll("#pragma pack(push, 8)\n");
    inline for (records) |T| switch (@typeInfo(T)) {
        .@"enum" => |e| {
            try w.writeByte('\n');
            inline for (e.field_names, e.field_values) |name, value|
                try w.print("#define {s}{s} {d}\n", .{ T.c_prefix, comptime upper(name), value });
        },
        else => if (comptime byValue(T)) try writeAsserts(w, T) else try writeRecord(w, T, true),
    };
    try w.writeAll("#pragma pack(pop)\n\n");
    inline for (globals) |g| {
        if (comptime g.guarded())
            try w.print("extern WORLD_RO {s} {s}{s} WORLD_RO_SYMBOL({s});\n", .{
                comptime cBase(g.T), g.c_name, comptime cDims(g.T), g.c_name,
            })
        else {
            const qualifier = if (g.c_const) "const " else "";
            try w.print("extern {s}{s} {s}{s};\n", .{ qualifier, comptime cBase(g.T), g.c_name, comptime cDims(g.T) });
        }
        try w.print("_Static_assert(sizeof({s}) == {d}, \"{s}\");\n", .{ g.c_name, layout.sizeOf(g.T), g.c_name });
    }
    inline for (globals) |g| if (comptime tableRecord(g.T)) |T| if (comptime g.continues == null and
        referable(T, globals) != null)
        try writeAccessors(w, T, g, comptime continuation(g, globals));
    try writeStorage(w, globals);
    try w.writeAll("#endif\n\n#endif\n");
}

/// The guarded globals' storage for the one C file that defines WORLD_STORAGE (src/worldguard.c): in the section's
/// zeroed part, which clang's bss pragma makes (a named section's variable is initialised data else), and their
/// table: name, address, size and the size of an element.
fn writeStorage(w: *Writer, comptime globals: []const Global) Writer.Error!void {
    try w.writeAll("\n#ifdef WORLD_STORAGE\n#pragma clang section bss=\".world$m\"\n");
    inline for (globals) |g| if (comptime g.guarded()) {
        try w.print("{s} {s}{s};\n", .{ comptime cBase(g.T), g.c_name, comptime cDims(g.T) });
    };
    try w.writeAll("#pragma clang section bss=\"\"\n");
    inline for (globals) |g| if (comptime g.guarded()) try w.print("WORLD_RO_ALIAS({s});\n", .{g.c_name});
    try w.writeAll("const WORLDGUARDSYM worldguard_ZigGlobals[] = {\n");
    inline for (globals) |g| if (comptime g.guarded())
        try w.print("    {{\"{s}\", &{s}, {d}, {d}}},\n", .{
            g.c_name, g.c_name, layout.sizeOf(g.T), layout.sizeOf(elementType(g.T)),
        });
    try w.writeAll("    {0, 0, 0, 0}};\n#endif\n");
}

/// T's start (std.mem.zeroInit, storage.zig) is all zero: no field's default is other than zero
pub fn zeroStart(comptime T: type) bool {
    @setEvalBranchQuota(1_000_000);
    return switch (@typeInfo(T)) {
        .array => |a| zeroStart(a.child),
        .@"struct" => |st| for (st.field_types, st.field_attrs) |F, attrs| {
            if (attrs.default_value_ptr) |v| if (!zeroValue(F, @as(*const F, @ptrCast(@alignCast(v))).*)) break false;
            if (!zeroStart(F)) break false;
        } else true,
        else => true,
    };
}

fn zeroValue(comptime T: type, comptime v: T) bool {
    return switch (@typeInfo(T)) {
        .array => for (v) |e| {
            if (!zeroValue(@TypeOf(e), e)) break false;
        } else true,
        .@"struct" => |st| for (st.field_names, st.field_types) |name, F| {
            if (!zeroValue(F, @field(v, name))) break false;
        } else true,
        .@"union" => false,
        else => std.mem.eql(u8, std.mem.asBytes(&v), std.mem.asBytes(&std.mem.zeroes(T))),
    };
}

/// the typedef of the record T, with its asserts when `asserts`
fn writeRecord(w: *Writer, comptime T: type, asserts: bool) Writer.Error!void {
    if (@hasDecl(T, "c_pack")) try w.print("#pragma pack(push, {d})\n", .{T.c_pack});
    try w.print("\ntypedef {s} {s} {{\n", .{ keyword(T), T.c_name });
    try writeFields(w, T, 1);
    try w.print("}} {s};\n", .{T.c_name});
    if (@hasDecl(T, "c_pack")) try w.writeAll("#pragma pack(pop)\n");
    if (asserts) try writeAsserts(w, T);
}

fn writeAsserts(w: *Writer, comptime T: type) Writer.Error!void {
    try w.print("_Static_assert(sizeof({s}) == {d}, \"{s}\");\n", .{ T.c_name, layout.sizeOf(T), T.c_name });
    try writeOffsetAsserts(w, T, T, "", 0);
}

/// a record whose full typedef the translation for Zig sees too; what it holds must be so too
fn byValue(comptime T: type) bool {
    if (!named(T) or !@hasDecl(T, "c_by_value")) return false;
    for (collect(T, &.{})) |F| if (F != T and isRecord(F) and !byValue(F))
        @compileError(@typeName(T) ++ " is held by value, so is " ++ @typeName(F));
    return true;
}

fn isRecord(comptime T: type) bool {
    return switch (@typeInfo(T)) {
        .@"struct" => |s| s.layout == .@"extern",
        .@"union" => |u| u.layout == .@"extern",
        else => false,
    };
}

fn named(comptime T: type) bool {
    return isRecord(T) and @hasDecl(T, "c_name");
}

fn keyword(comptime T: type) []const u8 {
    return if (@typeInfo(T) == .@"union") "union" else "struct";
}

/// The named records and prefixed enums T reaches, appended to list after the ones each needs first.
fn collect(comptime T: type, comptime list: []const type) []const type {
    for (list) |L| if (L == T) return list;
    return switch (@typeInfo(T)) {
        .array => |a| collect(a.child, list),
        .@"enum" => if (@hasDecl(T, "c_prefix")) list ++ &[_]type{T} else list,
        .@"struct", .@"union" => blk: {
            if (!isRecord(T)) break :blk list;
            var l = list;
            for (fieldTypes(T)) |F| l = collect(F, l);
            break :blk if (named(T)) l ++ &[_]type{T} else l;
        },
        else => list,
    };
}

fn fieldNames(comptime T: type) []const [:0]const u8 {
    return switch (@typeInfo(T)) {
        .@"struct" => |s| s.field_names,
        .@"union" => |u| u.field_names,
        else => unreachable,
    };
}

fn fieldTypes(comptime T: type) []const type {
    return switch (@typeInfo(T)) {
        .@"struct" => |s| s.field_types,
        .@"union" => |u| u.field_types,
        else => unreachable,
    };
}

/// the element record of a table global, null for another type
fn tableRecord(comptime T: type) ?type {
    return switch (@typeInfo(T)) {
        .array => |a| if (isRecord(a.child)) a.child else null,
        else => null,
    };
}

/// the table global whose records a Ref can name, null when T is none
fn referable(comptime T: type, comptime globals: []const Global) ?Global {
    if (!named(T) or !@hasField(T, "generation")) return null;
    if (@FieldType(T, "generation") != u16) @compileError(@typeName(T) ++ ".generation is a u16");
    for (globals) |g| if (tableRecord(g.T) == T) return g;
    return null;
}

fn anonymous(comptime T: type, comptime field: []const u8) bool {
    if (!@hasDecl(T, "c_anonymous")) return false;
    for (T.c_anonymous) |a| if (std.mem.eql(u8, a, field)) return true;
    return false;
}

/// a Zig field name as C's: `holder_net_id` is `holderNetId`
pub fn camel(comptime name: []const u8) []const u8 {
    comptime {
        @setEvalBranchQuota(100_000);
        var out: []const u8 = "";
        var up = false;
        for (name) |ch| {
            if (ch == '_') {
                up = out.len > 0;
                continue;
            }
            out = out ++ &[_]u8{if (up) std.ascii.toUpper(ch) else ch};
            up = false;
        }
        return out;
    }
}

fn upper(comptime name: []const u8) []const u8 {
    comptime {
        @setEvalBranchQuota(10 * name.len + 1000);
        var out: [name.len]u8 = undefined;
        for (&out, name) |*o, ch| o.* = std.ascii.toUpper(ch);
        const final = out;
        return &final;
    }
}

/// a type's C name, without an array's dimensions
fn cBase(comptime T: type) []const u8 {
    if (T == c_char) return "char";
    if (T == bool) return "bool";
    _ = layout.sizeOf(T);
    return switch (@typeInfo(T)) {
        .int => |i| (if (i.signedness == .unsigned) "unsigned " else if (i.bits == 8) "signed " else "") ++
            switch (i.bits) {
                8 => "char",
                16 => "short",
                32 => "int",
                64 => "long long",
                else => unreachable,
            },
        .float => |f| if (f.bits == 32) "float" else "double",
        .@"enum" => |e| if (ref.isRef(T)) T.Target.c_name ++ "_REF" else cBase(e.tag_type),
        .array => |a| cBase(a.child),
        .@"struct" => |s| if (s.layout == .@"packed") cBase(s.backing_integer.?) else T.c_name,
        .@"union" => |u| if (u.layout == .@"packed") cBase(u.backing_integer.?) else T.c_name,
        else => unreachable,
    };
}

/// an array type's dimensions in C ("[4][2]"), "" for another type
fn cDims(comptime T: type) []const u8 {
    return switch (@typeInfo(T)) {
        .array => |a| std.fmt.comptimePrint("[{d}]", .{a.len}) ++ cDims(a.child),
        else => "",
    };
}

fn elementType(comptime T: type) type {
    return switch (@typeInfo(T)) {
        .array => |a| elementType(a.child),
        else => T,
    };
}

fn writeIndent(w: *Writer, depth: usize) Writer.Error!void {
    try w.splatByteAll(' ', 2 * depth);
}

fn writeFields(w: *Writer, comptime T: type, depth: usize) Writer.Error!void {
    inline for (comptime fieldNames(T), comptime fieldTypes(T)) |name, F| {
        const E = elementType(F);
        const c_field = if (comptime anonymous(T, name)) "" else comptime camel(name);
        try writeIndent(w, depth);
        if (comptime isRecord(E) and !named(E)) {
            try w.print("{s} {{\n", .{keyword(E)});
            try writeFields(w, E, depth + 1);
            if (@hasDecl(E, "c_members")) try w.print("#include \"{s}\"\n", .{E.c_members});
            try writeIndent(w, depth);
            try w.print("}}{s}{s}{s};\n", .{ if (c_field.len > 0) " " else "", c_field, comptime cDims(F) });
        } else {
            if (comptime anonymous(T, name))
                @compileError(@typeName(T) ++ "." ++ name ++ ": only an inline type is anonymous");
            try w.print("{s} {s}{s};\n", .{ comptime cBase(F), c_field, comptime cDims(F) });
        }
    }
}

/// the offsets of R's fields that T holds at base, by their C paths from prefix on
fn writeOffsetAsserts(
    w: *Writer,
    comptime R: type,
    comptime T: type,
    comptime prefix: []const u8,
    comptime base: comptime_int,
) Writer.Error!void {
    inline for (comptime fieldNames(T), comptime fieldTypes(T)) |name, F| {
        const anon = comptime anonymous(T, name);
        const path = if (anon) prefix else prefix ++ comptime camel(name);
        const offset = base + layout.offsetOf(T, name);
        if (!anon)
            try w.print("_Static_assert(offsetof({0s}, {1s}) == {2d}, \"{0s}.{1s}\");\n", .{ R.c_name, path, offset });
        if (comptime isRecord(F) and !named(F))
            try writeOffsetAsserts(w, R, F, if (anon) prefix else path ++ ".", offset);
    }
}

fn shortName(comptime T: type) []const u8 {
    const full = @typeName(T);
    return full[if (std.mem.lastIndexOfScalar(u8, full, '.')) |d| d + 1 else 0..];
}

fn writeAccessors(w: *Writer, comptime T: type, comptime g: Global, comptime cont: ?Global) Writer.Error!void {
    const fn_name = comptime blk: {
        const k = std.mem.indexOfScalar(u8, g.c_name, '_') orelse
            @compileError(g.c_name ++ ": a table's C name has a prefix");
        break :blk g.c_name[0 .. k + 1] ++ shortName(T);
    };
    const n = @typeInfo(g.T).array.len;
    if (cont) |c| {
        try w.print(
            \\
            \\static inline WORLD_RO {0s} *{1s}At(unsigned int slot) {{
            \\  return slot < {3d}u ? &{2s}[slot] : &{4s}[slot - {3d}u];
            \\}}
            \\static inline unsigned int {1s}Slot(const {0s} *p) {{
            \\  return p >= {2s} && p < {2s} + {3d} ? (unsigned int)(p - {2s}) : {3d}u + (unsigned int)(p - {4s});
            \\}}
            \\
        , .{ T.c_name, fn_name, g.c_name, n, c.c_name });
    }
    const all = n + if (cont) |c| @typeInfo(c.T).array.len else 0;
    const at = if (cont != null) fn_name ++ "At(slot)" else "&" ++ g.c_name ++ "[slot]";
    const slot = if (cont != null) fn_name ++ "Slot(p)" else "(unsigned int)(p - " ++ g.c_name ++ ")";
    try w.print(
        \\
        \\static inline WORLD_RO {0s} *{1s}Of({0s}_REF ref) {{
        \\  unsigned int slot = ref & 0xffffu;
        \\
        \\  if (ref == WORLD_REF_NONE || ref == WORLD_REF_FREED || slot >= {3d}u ||
        \\      ({2s})->generation + 1u != ref >> 16)
        \\    return 0;
        \\  return {2s};
        \\}}
        \\static inline {0s}_REF {1s}Ref(const {0s} *p) {{
        \\  return p == 0 ? WORLD_REF_NONE : (p->generation + 1u) << 16 | {5s};
        \\}}
        \\#ifndef WORLD_READONLY
        \\static inline void {1s}Retire({0s} *p) {{ p->generation = p->generation >= {4d} ? 0 : p->generation + 1; }}
        \\#endif
        \\
    , .{ T.c_name, fn_name, at, all, ref.max_generation, slot });
}

/// the global whose slots continue g's (Global.continues)
fn continuation(comptime g: Global, comptime globals: []const Global) ?Global {
    for (globals) |c| if (c.continues) |name| if (std.mem.eql(u8, name, g.c_name)) return c;
    return null;
}

test "camel: C's names of the Zig fields" {
    try std.testing.expectEqualStrings("holderNetId", comptime camel("holder_net_id"));
    try std.testing.expectEqualStrings("kind", comptime camel("kind"));
    try std.testing.expectEqualStrings("word14", comptime camel("word_14"));
}

test "write: a record, its asserts, its table and accessors" {
    const Rec = extern struct {
        pub const c_name = "TESTREC";
        pub const c_anonymous = .{"data"};
        id: i32,
        name: [4]c_char,
        generation: u16,
        data: extern union { a: extern struct { x: u8 }, words: [2]u32 },
    };
    var buf: [8192]u8 = undefined;
    var w: Writer = .fixed(&buf);
    try write(&w, "the test", &.{.{ .c_name = "t_Recs", .T = [3]Rec }});
    const h = w.buffered();
    for ([_][]const u8{
        "typedef unsigned int TESTREC_REF;",
        "typedef struct TESTREC TESTREC;",
        "  char name[4];\n",
        "  union {\n    struct {\n      unsigned char x;\n    } a;\n    unsigned int words[2];\n  };\n",
        "_Static_assert(sizeof(TESTREC) == 20, \"TESTREC\");",
        "_Static_assert(offsetof(TESTREC, a.x) == 12, \"TESTREC.a.x\");",
        "_Static_assert(offsetof(TESTREC, words) == 12, \"TESTREC.words\");",
        "extern WORLD_RO TESTREC t_Recs[3] WORLD_RO_SYMBOL(t_Recs);",
        "static inline WORLD_RO TESTREC *t_RecOf(TESTREC_REF ref)",
    }) |part| {
        if (std.mem.indexOf(u8, h, part) == null) {
            std.debug.print("missing:\n{s}\nin:\n{s}\n", .{ part, h });
            return error.TestUnexpectedResult;
        }
    }
}

test "write: a union's members named by a C header, and the header of their types" {
    const Rec = extern struct {
        pub const c_name = "TESTTAIL";
        pub const c_anonymous = .{"data"};
        pub const c_includes = .{"t_types.h"};
        id: i32,
        data: extern union {
            pub const c_members = "t_members.h";
            words: [2]u32,
        },
    };
    var buf: [4096]u8 = undefined;
    var w: Writer = .fixed(&buf);
    try write(&w, "the test", &.{.{ .c_name = "t_Tails", .T = [2]Rec }});
    const h = w.buffered();
    const types_at = std.mem.indexOf(u8, h, "#else\n#include \"t_types.h\"\n").?;
    const union_at = std.mem.indexOf(
        u8,
        h,
        "  union {\n    unsigned int words[2];\n#include \"t_members.h\"\n  };\n",
    ).?;
    try std.testing.expect(types_at < union_at);
}

test "write: a record of C's pack, held by value outside the World" {
    const Clock = extern struct {
        pub const c_name = "TESTCLOCK";
        pub const c_pack = 2;
        pub const c_by_value = true;
        a: i32 align(2),
        b: u16,
        c: i32 align(2),
    };
    var buf: [4096]u8 = undefined;
    var w: Writer = .fixed(&buf);
    try write(&w, "the test", &.{.{ .c_name = "t_Clock", .T = Clock }});
    const h = w.buffered();
    const opaque_at = std.mem.indexOf(u8, h, "#ifdef WORLD_OPAQUE").?;
    const typedef_at = std.mem.indexOf(u8, h, "#pragma pack(push, 2)\n\ntypedef struct TESTCLOCK {").?;
    try std.testing.expect(typedef_at < opaque_at);
    const assert_c = "_Static_assert(offsetof(TESTCLOCK, c) == 6, \"TESTCLOCK.c\");";
    try std.testing.expect(std.mem.indexOf(u8, h, assert_c) != null);
    try std.testing.expect(std.mem.indexOf(u8, h, "typedef struct TESTCLOCK TESTCLOCK;") == null);
}
