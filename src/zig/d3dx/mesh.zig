//! What ID3DXMesh did to its buffers, on plain slices: welding equal vertices, face adjacency, sorting the faces by
//! attribute (subset) with the attribute table that DrawSubset draws from, and compacting the vertices in the order
//! the faces use them. The C layer (d3dx8.zig) locks the vertex and index buffers and passes them here. Indices are
//! u16 or u32 (D3DXMESH_32BIT).

const std = @import("std");
const Allocator = std.mem.Allocator;

/// D3DXATTRIBUTERANGE: the faces of one attribute after sorting, and the range of vertices they use.
pub const AttributeRange = extern struct {
    attrib_id: u32,
    face_start: u32,
    face_count: u32,
    vertex_start: u32,
    vertex_count: u32,
};

/// No neighbour across an edge (adjacency), no vertex (remaps).
pub const none: u32 = 0xffffffff;

/// Merges the vertices whose bytes are equal (D3DXWeldVertices with zero epsilons: every component equal) and
/// points the indices at the first of each. When remove is set the vertices no index uses any more are dropped
/// and the rest moved up in order; the new count is returned. vertex_remap (one per vertex, optional) gets each
/// new vertex's old index.
pub fn weld(comptime I: type, gpa: Allocator, verts: []u8, stride: usize, num_verts: u32, idx: []I, remove: bool, vertex_remap: ?[]u32) Allocator.Error!u32 {
    var first: std.StringHashMapUnmanaged(u32) = .empty;
    defer first.deinit(gpa);
    const to = try gpa.alloc(u32, num_verts);
    defer gpa.free(to);
    for (0..num_verts) |v| {
        const key = verts[v * stride ..][0..stride];
        const got = try first.getOrPut(gpa, key);
        if (!got.found_existing) got.value_ptr.* = @intCast(v);
        to[v] = got.value_ptr.*;
    }
    for (idx) |*i| i.* = @intCast(to[i.*]);
    if (!remove) {
        if (vertex_remap) |r| for (r[0..num_verts], 0..) |*x, v| {
            x.* = @intCast(v);
        };
        return num_verts;
    }
    return compact(I, gpa, verts, stride, num_verts, idx, false, vertex_remap);
}

/// Drops the vertices no index uses and moves the rest up: in their old order, or (by_use) in the order the indices
/// first use them, which keeps each attribute's vertices together after sorting. Returns the new count;
/// vertex_remap gets each new vertex's old index (none past the count).
pub fn compact(comptime I: type, gpa: Allocator, verts: []u8, stride: usize, num_verts: u32, idx: []I, by_use: bool, vertex_remap: ?[]u32) Allocator.Error!u32 {
    const new_of = try gpa.alloc(u32, num_verts);
    defer gpa.free(new_of);
    @memset(new_of, none);
    const old_of = try gpa.alloc(u32, num_verts);
    defer gpa.free(old_of);
    var n: u32 = 0;
    if (by_use) {
        for (idx) |i| {
            if (new_of[i] == none) {
                new_of[i] = n;
                old_of[n] = i;
                n += 1;
            }
        }
    } else {
        const used = try gpa.alloc(bool, num_verts);
        defer gpa.free(used);
        @memset(used, false);
        for (idx) |i| used[i] = true;
        for (used, 0..) |u, v| if (u) {
            new_of[v] = n;
            old_of[n] = @intCast(v);
            n += 1;
        };
    }
    const copy = try gpa.dupe(u8, verts[0 .. @as(usize, num_verts) * stride]);
    defer gpa.free(copy);
    for (old_of[0..n], 0..) |old, v| @memcpy(verts[v * stride ..][0..stride], copy[old * stride ..][0..stride]);
    for (idx) |*i| i.* = @intCast(new_of[i.*]);
    if (vertex_remap) |r| {
        @memcpy(r[0..n], old_of[0..n]);
        @memset(r[n..num_verts], none);
    }
    return n;
}

/// out[3f + k]: the face across face f's edge from its corner k to corner k + 1 (the faces sharing both vertex
/// indices, in either order), or none.
pub fn adjacency(comptime I: type, gpa: Allocator, idx: []const I, out: []u32) Allocator.Error!void {
    const Edge = struct { a: u32, b: u32 };
    var edges: std.AutoHashMapUnmanaged(Edge, u32) = .empty;
    defer edges.deinit(gpa);
    const faces = idx.len / 3;
    for (0..faces) |f| for (0..3) |k| {
        const a: u32 = idx[3 * f + k];
        const b: u32 = idx[3 * f + (k + 1) % 3];
        try edges.put(gpa, .{ .a = a, .b = b }, @intCast(f));
    };
    for (0..faces) |f| for (0..3) |k| {
        const a: u32 = idx[3 * f + k];
        const b: u32 = idx[3 * f + (k + 1) % 3];
        // the neighbour runs the edge the other way (same winding); a face folded back on it the same way
        const n = edges.get(.{ .a = b, .b = a }) orelse edges.get(.{ .a = a, .b = b });
        out[3 * f + k] = if (n) |x| (if (x == f) none else x) else none;
    };
}

/// Sorts the faces by attribute, keeping their order within one (D3DXMESHOPT_ATTRSORT), and builds the attribute
/// table, one range per attribute in rising order. face_remap (one per face, optional) gets each new face's old
/// index; adjacency, when given, is renumbered to the new faces.
pub fn sortByAttribute(comptime I: type, gpa: Allocator, idx: []I, attrs: []u32, face_remap: ?[]u32, adj: ?[]u32) Allocator.Error![]AttributeRange {
    const faces = attrs.len;
    const order = try gpa.alloc(u32, faces);
    defer gpa.free(order);
    for (order, 0..) |*o, f| o.* = @intCast(f);
    std.sort.block(u32, order, attrs, struct {
        fn lt(a: []u32, x: u32, y: u32) bool {
            return a[x] < a[y];
        }
    }.lt);
    const old_idx = try gpa.dupe(I, idx);
    defer gpa.free(old_idx);
    const old_attrs = try gpa.dupe(u32, attrs);
    defer gpa.free(old_attrs);
    for (order, 0..) |old, f| {
        @memcpy(idx[3 * f ..][0..3], old_idx[3 * old ..][0..3]);
        attrs[f] = old_attrs[old];
    }
    if (face_remap) |r| @memcpy(r[0..faces], order);
    if (adj) |a| {
        const new_of = try gpa.alloc(u32, faces);
        defer gpa.free(new_of);
        for (order, 0..) |old, f| new_of[old] = @intCast(f);
        const old_adj = try gpa.dupe(u32, a[0 .. 3 * faces]);
        defer gpa.free(old_adj);
        for (order, 0..) |old, f| for (0..3) |k| {
            const n = old_adj[3 * old + k];
            a[3 * f + k] = if (n == none or n >= faces) none else new_of[n];
        };
    }
    return attributeTable(I, gpa, idx, attrs);
}

/// The attribute table of faces already sorted by attribute: per run of one attribute its faces and the range of
/// vertex indices they use.
pub fn attributeTable(comptime I: type, gpa: Allocator, idx: []const I, attrs: []const u32) Allocator.Error![]AttributeRange {
    var table: std.ArrayList(AttributeRange) = .empty;
    errdefer table.deinit(gpa);
    var f: usize = 0;
    while (f < attrs.len) {
        const id = attrs[f];
        const start = f;
        var lo: u32 = none;
        var hi: u32 = 0;
        while (f < attrs.len and attrs[f] == id) : (f += 1) {
            for (idx[3 * f ..][0..3]) |i| {
                lo = @min(lo, i);
                hi = @max(hi, i);
            }
        }
        try table.append(gpa, .{
            .attrib_id = id,
            .face_start = @intCast(start),
            .face_count = @intCast(f - start),
            .vertex_start = lo,
            .vertex_count = hi - lo + 1,
        });
    }
    return table.toOwnedSlice(gpa);
}

/// The runs of faces with attribute id, for drawing a subset without an attribute table: start face and count.
pub const Run = struct { start: u32, count: u32 };

pub fn nextRun(attrs: []const u32, id: u32, from: u32) ?Run {
    var f = from;
    while (f < attrs.len and attrs[f] != id) f += 1;
    if (f == attrs.len) return null;
    const start = f;
    while (f < attrs.len and attrs[f] == id) f += 1;
    return .{ .start = start, .count = f - start };
}

// ---- tests ---------------------------------------------------------------------------------------------------

const testing = std.testing;

test "weld merges equal vertices and drops the unused ones" {
    const gpa = testing.allocator;
    // vertices of 2 floats: 0 and 2 equal, 3 unused after the merge
    var vf = [_]f32{ 1, 2, 3, 4, 1, 2, 5, 6 };
    const verts = std.mem.sliceAsBytes(&vf);
    var idx = [_]u16{ 0, 1, 2, 2, 1, 3 };
    var remap: [4]u32 = undefined;
    const n = try weld(u16, gpa, verts, 8, 4, &idx, true, &remap);
    try testing.expectEqual(@as(u32, 3), n);
    try testing.expectEqualSlices(u16, &.{ 0, 1, 0, 0, 1, 2 }, &idx);
    try testing.expectEqualSlices(f32, &.{ 1, 2, 3, 4, 5, 6 }, vf[0..6]);
    try testing.expectEqualSlices(u32, &.{ 0, 1, 3, none }, &remap);
}

test "weld keeps the vertex count when told not to remove" {
    const gpa = testing.allocator;
    var vf = [_]f32{ 1, 1, 1, 1 };
    var idx = [_]u32{ 0, 1, 1 };
    const n = try weld(u32, gpa, std.mem.sliceAsBytes(&vf), 4, 4, &idx, false, null);
    try testing.expectEqual(@as(u32, 4), n);
    try testing.expectEqualSlices(u32, &.{ 0, 0, 0 }, &idx);
}

test "adjacency of a quad's two triangles" {
    const gpa = testing.allocator;
    // 0-1-2 and 2-1-3 share the edge 1-2
    const idx = [_]u16{ 0, 1, 2, 2, 1, 3 };
    var adj: [6]u32 = undefined;
    try adjacency(u16, gpa, &idx, &adj);
    try testing.expectEqualSlices(u32, &.{ none, 1, none, 0, none, none }, &adj);
}

test "sort by attribute: stable, with the table, the remap and the adjacency" {
    const gpa = testing.allocator;
    var idx = [_]u16{ 0, 1, 2, 3, 4, 5, 6, 7, 8, 0, 2, 9 };
    var attrs = [_]u32{ 2, 0, 2, 0 };
    var remap: [4]u32 = undefined;
    var adj = [_]u32{ 3, none, none, none, none, none, none, none, none, none, 0, none };
    const table = try sortByAttribute(u16, gpa, &idx, &attrs, &remap, &adj);
    defer gpa.free(table);
    try testing.expectEqualSlices(u32, &.{ 1, 3, 0, 2 }, &remap);
    try testing.expectEqualSlices(u32, &.{ 0, 0, 2, 2 }, &attrs);
    try testing.expectEqualSlices(u16, &.{ 3, 4, 5, 0, 2, 9, 0, 1, 2, 6, 7, 8 }, &idx);
    // old face 0 (now 2) neighboured old face 3 (now 1)
    try testing.expectEqual(@as(u32, 1), adj[3 * 2]);
    try testing.expectEqual(@as(u32, 2), adj[3 * 1 + 1]);
    try testing.expectEqual(@as(usize, 2), table.len);
    try testing.expectEqual(AttributeRange{ .attrib_id = 0, .face_start = 0, .face_count = 2, .vertex_start = 0, .vertex_count = 10 }, table[0]);
    try testing.expectEqual(AttributeRange{ .attrib_id = 2, .face_start = 2, .face_count = 2, .vertex_start = 0, .vertex_count = 9 }, table[1]);
}

test "compact by use keeps each subset's vertices together" {
    const gpa = testing.allocator;
    var vf = [_]f32{ 0, 1, 2, 3, 4, 5 };
    var idx = [_]u16{ 4, 5, 3, 0, 1, 2 };
    const n = try compact(u16, gpa, std.mem.sliceAsBytes(&vf), 4, 6, &idx, true, null);
    try testing.expectEqual(@as(u32, 6), n);
    try testing.expectEqualSlices(u16, &.{ 0, 1, 2, 3, 4, 5 }, &idx);
    try testing.expectEqualSlices(f32, &.{ 4, 5, 3, 0, 1, 2 }, &vf);
}

test "runs of a subset without a table" {
    const attrs = [_]u32{ 1, 1, 0, 1, 2 };
    try testing.expectEqual(Run{ .start = 0, .count = 2 }, nextRun(&attrs, 1, 0).?);
    try testing.expectEqual(Run{ .start = 3, .count = 1 }, nextRun(&attrs, 1, 2).?);
    try testing.expect(nextRun(&attrs, 1, 4) == null);
    try testing.expect(nextRun(&attrs, 7, 0) == null);
}
