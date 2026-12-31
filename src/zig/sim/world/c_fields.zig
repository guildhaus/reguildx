//! A record's fields by the names C gives them, for the fields the Zig records do not name yet.

const std = @import("std");
const c = @import("game_c");
const the_world = @import("world");

/// The field `name` of the record at raw as C names it, also one in an anonymous struct or union of the record, and
/// a member's field as "member.field".
pub fn cField(raw: anytype, comptime name: []const u8) *align(1) CFieldType(CFields(@TypeOf(raw.*)), name) {
    if (@TypeOf(raw.*) == the_world.Event) return cField(@as(*c.HEEVENTTAIL, @ptrCast(&raw.kind_data)), name);
    const offset = comptime fieldOffset(@TypeOf(raw.*), name).?;
    return @ptrCast(@as([*]u8, @ptrCast(raw)) + offset);
}

/// an event record of the fields in init, the others 0: for the tests, which make the records C makes
pub fn newEvent(init: anytype) the_world.Event {
    return std.mem.zeroInit(the_world.Event, init);
}

/// the C record whose fields cField names in a T: of an event its kinds' over its tail
fn CFields(comptime T: type) type {
    return if (T == the_world.Event) c.HEEVENTTAIL else T;
}

/// the comptime branches a search of HEEVENT's union of event kinds takes
const field_search_quota = 100_000;

pub fn CFieldType(comptime T: type, comptime name: []const u8) type {
    @setEvalBranchQuota(field_search_quota);
    if (std.mem.indexOfScalar(u8, name, '.')) |dot| return CFieldType(CFieldType(T, name[0..dot]), name[dot + 1 ..]);
    const names, const types = fieldsOf(T) orelse @compileError(@typeName(T) ++ " has no field " ++ name);
    for (names, types) |f, F| {
        if (std.mem.eql(u8, f, name)) return F;
        if (isAnonymous(f) and fieldsOf(F) != null and fieldOffset(F, name) != null) return CFieldType(F, name);
    }
    @compileError(@typeName(T) ++ " has no field " ++ name);
}

/// The offset of T's field `name` as C names it, also of one in an anonymous struct or union of T and of a member's
/// field as "member.field"; null when T has no such field.
pub fn fieldOffset(comptime T: type, name: []const u8) ?usize {
    @setEvalBranchQuota(field_search_quota);
    const names, const types = comptime fieldsOf(T) orelse return null;
    inline for (names, types) |f, F| {
        const offset = if (@typeInfo(T) == .@"struct") @offsetOf(T, f) else 0;
        if (std.mem.eql(u8, f, name)) return offset;
        if (comptime fieldsOf(F) != null) {
            if (std.mem.startsWith(u8, name, f) and name.len > f.len and name[f.len] == '.') {
                if (fieldOffset(F, name[f.len + 1 ..])) |o| return offset + o;
            }
        }
        if (comptime isAnonymous(f)) {
            if (fieldOffset(F, name)) |o| return offset + o;
        }
    }
    return null;
}

fn fieldsOf(comptime T: type) ?struct { []const [:0]const u8, []const type } {
    return switch (@typeInfo(T)) {
        .@"struct" => |s| .{ s.field_names, s.field_types },
        .@"union" => |u| .{ u.field_names, u.field_types },
        else => null,
    };
}

/// translate-c's name for an anonymous struct or union member
fn isAnonymous(field: []const u8) bool {
    return std.mem.startsWith(u8, field, "unnamed_");
}
