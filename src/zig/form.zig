//! The .form files of the 2D GUI (d2_OpenForm, src/d2.c): a view's windows and their items, as the original
//! editor wrote them. `decode` turns the bytes into a `Form`, `encode` turns a `Form` back into the same bytes,
//! `writeZon` writes a `Form` as ZON and `parseZon` reads it back.
//!
//! The file: version 2 is "FRM2", an i32 count and count records of 0x101c bytes (D2FORM2, include/d2.h);
//! version 0 has no magic, an i32 count and records of 0xed4 bytes (D2FORM0). A record holds up to 48 items in
//! parallel arrays; the unused slots and all padding are zero in every original file. `decode` refuses
//! anything `encode` would not write back byte for byte, so a decoded form is the whole file.

const std = @import("std");
const builtin = @import("builtin");
const Allocator = std.mem.Allocator;
const Writer = std.Io.Writer;

comptime {
    std.debug.assert(builtin.cpu.arch.endian() == .little); // the records are read in place
}

pub const max_items = 48;
pub const max_windows = 96; // d2_Forms2 / d2_Forms0
pub const name_len = 64; // with its terminating zero

pub const Form = struct {
    /// 2 or 0
    version: u8 = 2,
    windows: []const Window,
};

pub const Window = struct {
    /// screen coordinates, also for a child window
    x: i16,
    y: i16,
    w: i16,
    h: i16,
    /// bit 0: sprite window (alpha 0 becomes 0.65), bit 2: framed; the rest unknown
    flags: u32 = 0,
    /// the index of the window this one is in (stored + 1, 0 for none); always an earlier window
    parent: ?u8 = null,
    /// text key of the window's text
    key: []const u8 = "",
    /// text margins: left, right, top, bottom
    margins: [4]i16 = .{ 0, 0, 0, 0 },
    /// version 2: font picture ("" is _FONT)
    font: []const u8 = "",
    /// version 2: window picture
    pic: []const u8 = "",
    /// version 2: background texture
    bg: []const u8 = "",
    /// version 2: frame picture (flags bit 2)
    frame: []const u8 = "",
    /// version 2: opacity
    alpha: f32 = 0,
    /// version 0: font picture number
    font_id: i32 = 0,
    /// version 0: background picture number
    bgpic: i32 = 0,
    /// in the order the code counts them (d2_GetWinObj)
    items: []const Item = &.{},
};

pub const Item = union(enum) {
    picture: Picture,
    anchor: Anchor,
    input: Input,
    text: Text,
    slider: Slider,

    /// stored type below 0x40
    pub const Picture = struct {
        x: i16,
        y: i16,
        pic: []const u8,
        /// the stored type, 0 .. 0x3f
        type: u8,
        /// 0x12: checkable, 8: a button; other values are not used by the game
        kind: u32 = 0,
    };

    /// type 0x40: where the editor put a child window; the game skips it
    pub const Anchor = struct {
        x: i16,
        y: i16,
        /// the child window's number
        window: u32,
    };

    /// type 0x41: a text input (d2_WinOpenInput)
    pub const Input = struct {
        x: i16,
        y: i16,
        flags: u8,
        w: u8,
        h: u8,
    };

    /// type 0x43: a text of the text table
    pub const Text = struct {
        x: i16,
        y: i16,
        key: []const u8,
        /// an address the editor left in the record; the game does not read it
        editor_junk: u32 = 0,
    };

    /// type 0x45: a slider (d2_WinOpenSlider), also the on/off and list controls
    pub const Slider = struct {
        x: i16,
        y: i16,
        pic: []const u8,
        length: u8,
        flags: u32,
    };

    fn pos(item: Item) [2]i16 {
        return switch (item) {
            inline else => |v| .{ v.x, v.y },
        };
    }
};

const type_anchor = 0x40;
const type_input = 0x41;
const type_text = 0x43;
const type_slider = 0x45;

const Name = [name_len]u8;

const Head = extern struct {
    x: i16,
    y: i16,
    w: i16,
    h: i16,
    flags: u32,
    ix: [max_items]i16,
    iy: [max_items]i16,
    n: i16,
    pad0ce: i16,
    type: [max_items]i32,
    name: [max_items]Name,
    kind: [max_items]u32,
    key: Name,
};

const Raw2 = extern struct {
    h: Head,
    font: Name,
    parent: i32,
    pic: Name,
    margins: [4]i16,
    slen: [max_items]u8,
    bg: Name,
    alpha: f32,
    frame: Name,
    pad: [0x4c]u8,
};

const Raw0 = extern struct {
    h: Head,
    font: i32,
    parent: i32,
    bgpic: i32,
    margins: [4]i16,
    pad: [0x30]u8,
};

comptime {
    std.debug.assert(@sizeOf(Head) == 0xe90);
    std.debug.assert(@offsetOf(Head, "kind") == 0xd90);
    std.debug.assert(@sizeOf(Raw2) == 0x101c);
    std.debug.assert(@offsetOf(Raw2, "alpha") == 0xf8c);
    std.debug.assert(@sizeOf(Raw0) == 0xed4);
}

const magic2 = "FRM2";

/// What `decode` or `encode` refused, and where.
pub const Diagnostic = struct {
    window: ?usize = null,
    item: ?usize = null,
    reason: []const u8 = "",

    pub fn format(d: Diagnostic, w: *Writer) Writer.Error!void {
        if (d.window) |i| try w.print("window {d}: ", .{i});
        if (d.item) |i| try w.print("item {d}: ", .{i});
        try w.writeAll(d.reason);
    }
};

pub const Error = error{Invalid} || Allocator.Error;

fn fail(diag: *Diagnostic, window: ?usize, item: ?usize, reason: []const u8) error{Invalid} {
    diag.* = .{ .window = window, .item = item, .reason = reason };
    return error.Invalid;
}

/// The bytes of a .form file as a `Form`; its strings point into `arena`. error.Invalid (with `diag` set) for
/// a file `encode` could not reproduce exactly.
pub fn decode(arena: Allocator, bytes: []const u8, diag: *Diagnostic) Error!Form {
    const version: u8, const off: usize, const size: usize =
        if (bytes.len >= 4 and std.mem.eql(u8, bytes[0..4], magic2)) .{ 2, 8, @sizeOf(Raw2) } else .{ 0, 4, @sizeOf(Raw0) };
    if (bytes.len < off) return fail(diag, null, null, "shorter than its header");
    const count = std.mem.readInt(i32, bytes[off - 4 ..][0..4], .little);
    if (count < 0 or count > max_windows) return fail(diag, null, null, "window count out of range");
    const n: usize = @intCast(count);
    if (bytes.len != off + n * size) return fail(diag, null, null, "size does not match the window count");

    const windows = try arena.alloc(Window, n);
    for (windows, 0..) |*win, i| {
        const rec = bytes[off + i * size ..][0..size];
        if (version == 2) {
            var r: Raw2 = undefined;
            @memcpy(std.mem.asBytes(&r), rec);
            win.* = try decodeHead(arena, &r.h, r.slen, i, diag);
            win.parent = try decodeParent(r.parent, i, diag);
            win.margins = r.margins;
            win.font = try decodeName(arena, &r.font, i, null, diag);
            win.pic = try decodeName(arena, &r.pic, i, null, diag);
            win.bg = try decodeName(arena, &r.bg, i, null, diag);
            win.frame = try decodeName(arena, &r.frame, i, null, diag);
            win.alpha = r.alpha;
            if (!allZero(&r.pad)) return fail(diag, i, null, "padding at 0xfd0 is not zero");
        } else {
            var r: Raw0 = undefined;
            @memcpy(std.mem.asBytes(&r), rec);
            win.* = try decodeHead(arena, &r.h, @splat(0), i, diag);
            win.parent = try decodeParent(r.parent, i, diag);
            win.margins = r.margins;
            win.font_id = r.font;
            win.bgpic = r.bgpic;
            if (!allZero(&r.pad)) return fail(diag, i, null, "padding at 0xea4 is not zero");
        }
    }
    return .{ .version = version, .windows = windows };
}

fn decodeHead(arena: Allocator, h: *const Head, slen: [max_items]u8, w: usize, diag: *Diagnostic) Error!Window {
    if (h.n < 0 or h.n > max_items) return fail(diag, w, null, "item count out of range");
    if (h.pad0ce != 0) return fail(diag, w, null, "padding at 0xce is not zero");
    const n: usize = @intCast(h.n);
    const items = try arena.alloc(Item, n);
    for (items, 0..) |*item, k| {
        const x = h.ix[k];
        const y = h.iy[k];
        const kind = h.kind[k];
        const name = try decodeName(arena, &h.name[k], w, k, diag);
        const t = h.type[k];
        if (t != type_slider and slen[k] != 0) return fail(diag, w, k, "slider length on an item that is not a slider");
        item.* = switch (t) {
            0...type_anchor - 1 => .{ .picture = .{ .x = x, .y = y, .pic = name, .type = @intCast(t), .kind = kind } },
            type_anchor => blk: {
                if (name.len != 0) return fail(diag, w, k, "anchor with a name");
                break :blk .{ .anchor = .{ .x = x, .y = y, .window = kind } };
            },
            type_input => blk: {
                if (name.len != 0) return fail(diag, w, k, "input with a name");
                if (kind >> 24 != 0) return fail(diag, w, k, "input kind has a fourth byte");
                break :blk .{ .input = .{ .x = x, .y = y, .flags = @truncate(kind), .w = @truncate(kind >> 8), .h = @truncate(kind >> 16) } };
            },
            type_text => .{ .text = .{ .x = x, .y = y, .key = name, .editor_junk = kind } },
            type_slider => .{ .slider = .{ .x = x, .y = y, .pic = name, .length = slen[k], .flags = kind } },
            else => return fail(diag, w, k, "unknown item type"),
        };
    }
    for (n..max_items) |k| {
        if (h.ix[k] != 0 or h.iy[k] != 0 or h.type[k] != 0 or h.kind[k] != 0 or slen[k] != 0 or !allZero(&h.name[k]))
            return fail(diag, w, k, "unused item slot is not zero");
    }
    return .{
        .x = h.x,
        .y = h.y,
        .w = h.w,
        .h = h.h,
        .flags = h.flags,
        .key = try decodeName(arena, &h.key, w, null, diag),
        .items = items,
    };
}

fn decodeParent(parent: i32, w: usize, diag: *Diagnostic) error{Invalid}!?u8 {
    if (parent == 0) return null;
    if (parent < 0 or parent > w) return fail(diag, w, null, "parent is not an earlier window");
    return @intCast(parent - 1);
}

/// The string up to the zero; the bytes after it must be zero too.
fn decodeName(arena: Allocator, name: *const Name, w: usize, item: ?usize, diag: *Diagnostic) Error![]const u8 {
    const len = std.mem.indexOfScalar(u8, name, 0) orelse return fail(diag, w, item, "name without a terminating zero");
    if (!allZero(name[len..])) return fail(diag, w, item, "bytes after a name's terminating zero");
    return arena.dupe(u8, name[0..len]);
}

fn allZero(bytes: []const u8) bool {
    return std.mem.allEqual(u8, bytes, 0);
}

/// The .form file of `form`, allocated with `gpa`. error.Invalid (with `diag` set) for a form the file cannot
/// hold: too many windows or items, a name of 64 bytes or more, a field of the other version.
pub fn encode(gpa: Allocator, form: Form, diag: *Diagnostic) Error![]u8 {
    if (form.version != 0 and form.version != 2) return fail(diag, null, null, "version is not 0 or 2");
    if (form.windows.len > max_windows) return fail(diag, null, null, "more than 96 windows");
    const v2 = form.version == 2;
    const off: usize = if (v2) 8 else 4;
    const size: usize = if (v2) @sizeOf(Raw2) else @sizeOf(Raw0);
    const out = try gpa.alloc(u8, off + form.windows.len * size);
    errdefer gpa.free(out);
    if (v2) @memcpy(out[0..4], magic2);
    std.mem.writeInt(i32, out[off - 4 ..][0..4], @intCast(form.windows.len), .little);

    for (form.windows, 0..) |win, i| {
        const rec = out[off + i * size ..][0..size];
        const parent: i32 = if (win.parent) |p| blk: {
            if (p >= i) return fail(diag, i, null, "parent is not an earlier window");
            break :blk @as(i32, p) + 1;
        } else 0;
        if (v2) {
            if (win.font_id != 0 or win.bgpic != 0) return fail(diag, i, null, "font_id / bgpic are version 0 fields");
            var r = std.mem.zeroes(Raw2);
            try encodeHead(&r.h, &r.slen, win, i, diag);
            r.parent = parent;
            r.margins = win.margins;
            try encodeName(&r.font, win.font, i, null, diag);
            try encodeName(&r.pic, win.pic, i, null, diag);
            try encodeName(&r.bg, win.bg, i, null, diag);
            try encodeName(&r.frame, win.frame, i, null, diag);
            r.alpha = win.alpha;
            @memcpy(rec, std.mem.asBytes(&r));
        } else {
            if (win.font.len != 0 or win.pic.len != 0 or win.bg.len != 0 or win.frame.len != 0 or win.alpha != 0)
                return fail(diag, i, null, "font / pic / bg / frame / alpha are version 2 fields");
            var r = std.mem.zeroes(Raw0);
            var slen: [max_items]u8 = @splat(0);
            try encodeHead(&r.h, &slen, win, i, diag);
            for (win.items, 0..) |item, k|
                if (item == .slider and item.slider.length != 0) return fail(diag, i, k, "version 0 has no slider lengths");
            r.parent = parent;
            r.margins = win.margins;
            r.font = win.font_id;
            r.bgpic = win.bgpic;
            @memcpy(rec, std.mem.asBytes(&r));
        }
    }
    return out;
}

fn encodeHead(h: *Head, slen: *[max_items]u8, win: Window, w: usize, diag: *Diagnostic) error{Invalid}!void {
    if (win.items.len > max_items) return fail(diag, w, null, "more than 48 items");
    h.x = win.x;
    h.y = win.y;
    h.w = win.w;
    h.h = win.h;
    h.flags = win.flags;
    h.n = @intCast(win.items.len);
    try encodeName(&h.key, win.key, w, null, diag);
    for (win.items, 0..) |item, k| {
        h.ix[k], h.iy[k] = item.pos();
        switch (item) {
            .picture => |p| {
                if (p.type >= type_anchor) return fail(diag, w, k, "picture type is not below 0x40");
                h.type[k] = p.type;
                h.kind[k] = p.kind;
                try encodeName(&h.name[k], p.pic, w, k, diag);
            },
            .anchor => |a| {
                h.type[k] = type_anchor;
                h.kind[k] = a.window;
            },
            .input => |in| {
                h.type[k] = type_input;
                h.kind[k] = @as(u32, in.flags) | @as(u32, in.w) << 8 | @as(u32, in.h) << 16;
            },
            .text => |t| {
                h.type[k] = type_text;
                h.kind[k] = t.editor_junk;
                try encodeName(&h.name[k], t.key, w, k, diag);
            },
            .slider => |s| {
                h.type[k] = type_slider;
                h.kind[k] = s.flags;
                slen[k] = s.length;
                try encodeName(&h.name[k], s.pic, w, k, diag);
            },
        }
    }
}

fn encodeName(dst: *Name, s: []const u8, w: usize, item: ?usize, diag: *Diagnostic) error{Invalid}!void {
    if (s.len >= name_len) return fail(diag, w, item, "name of 64 bytes or more");
    if (std.mem.indexOfScalar(u8, s, 0) != null) return fail(diag, w, item, "name with a zero byte");
    @memcpy(dst[0..s.len], s);
}

/// SHA-256 of a form file, as lowercase hex (what a patch names as its original).
pub fn sha256Hex(bytes: []const u8) [64]u8 {
    var digest: [32]u8 = undefined;
    std.crypto.hash.sha2.Sha256.hash(bytes, &digest, .{});
    return std.fmt.bytesToHex(digest, .lower);
}

/// `form` as ZON that `parseZon` reads back: fields left at their default are left out, flags in hex, every
/// window and item with its index as a comment (the index the code and the patches use).
pub fn writeZon(w: *Writer, form: Form) Writer.Error!void {
    try w.print(".{{\n    .version = {d},\n    .windows = .{{\n", .{form.version});
    for (form.windows, 0..) |win, i| {
        try w.print("        // window {d}\n        .{{\n", .{i});
        try w.print("            .x = {d}, .y = {d}, .w = {d}, .h = {d},\n", .{ win.x, win.y, win.w, win.h });
        if (win.flags != 0) try w.print("            .flags = 0x{x},\n", .{win.flags});
        if (win.parent) |p| try w.print("            .parent = {d},\n", .{p});
        try zonString(w, "key", win.key);
        if (!std.mem.eql(i16, &win.margins, &.{ 0, 0, 0, 0 }))
            try w.print("            .margins = .{{ {d}, {d}, {d}, {d} }},\n", .{ win.margins[0], win.margins[1], win.margins[2], win.margins[3] });
        try zonString(w, "font", win.font);
        try zonString(w, "pic", win.pic);
        try zonString(w, "bg", win.bg);
        try zonString(w, "frame", win.frame);
        if (win.alpha != 0) try w.print("            .alpha = {d},\n", .{win.alpha});
        if (win.font_id != 0) try w.print("            .font_id = {d},\n", .{win.font_id});
        if (win.bgpic != 0) try w.print("            .bgpic = {d},\n", .{win.bgpic});
        if (win.items.len != 0) {
            try w.writeAll("            .items = .{\n");
            for (win.items, 0..) |item, k| {
                try w.writeAll("                .{ ");
                try zonItem(w, item);
                try w.print(" }}, // {d}\n", .{k});
            }
            try w.writeAll("            },\n");
        }
        try w.writeAll("        },\n");
    }
    try w.writeAll("    },\n}\n");
}

fn zonString(w: *Writer, field: []const u8, s: []const u8) Writer.Error!void {
    if (s.len != 0) try w.print("            .{s} = \"{f}\",\n", .{ field, std.zig.fmtString(s) });
}

fn zonItem(w: *Writer, item: Item) Writer.Error!void {
    switch (item) {
        .picture => |p| {
            try w.print(".picture = .{{ .x = {d}, .y = {d}, .pic = \"{f}\", .type = {d}", .{ p.x, p.y, std.zig.fmtString(p.pic), p.type });
            if (p.kind != 0) try w.print(", .kind = 0x{x}", .{p.kind});
            try w.writeAll(" }");
        },
        .anchor => |a| try w.print(".anchor = .{{ .x = {d}, .y = {d}, .window = {d} }}", .{ a.x, a.y, a.window }),
        .input => |in| try w.print(".input = .{{ .x = {d}, .y = {d}, .flags = 0x{x}, .w = {d}, .h = {d} }}", .{ in.x, in.y, in.flags, in.w, in.h }),
        .text => |t| {
            try w.print(".text = .{{ .x = {d}, .y = {d}, .key = \"{f}\"", .{ t.x, t.y, std.zig.fmtString(t.key) });
            if (t.editor_junk != 0) try w.print(", .editor_junk = 0x{x}", .{t.editor_junk});
            try w.writeAll(" }");
        },
        .slider => |s| try w.print(".slider = .{{ .x = {d}, .y = {d}, .pic = \"{f}\", .length = {d}, .flags = 0x{x} }}", .{ s.x, s.y, std.zig.fmtString(s.pic), s.length, s.flags }),
    }
}

/// A `Form` from ZON; its slices are allocated in `arena`. On error.ParseZon, `diag` describes it.
pub fn parseZon(gpa: Allocator, arena: Allocator, source: [:0]const u8, diag: *std.zon.parse.Diagnostics) error{ OutOfMemory, ParseZon }!Form {
    return std.zon.parse.fromSlice(Form, .{ .gpa = gpa, .arena = arena, .source = source, .diagnostics = diag });
}

// ---- tests --------------------------------------------------------------------------------------------------
// The files are built by hand from the records, so decode is checked against the layout and not only against
// encode.

const testing = std.testing;

fn fileOf2(records: []const Raw2) ![]u8 {
    const out = try testing.allocator.alloc(u8, 8 + records.len * @sizeOf(Raw2));
    @memcpy(out[0..4], magic2);
    std.mem.writeInt(i32, out[4..8], @intCast(records.len), .little);
    @memcpy(out[8..], std.mem.sliceAsBytes(records));
    return out;
}

fn fileOf0(records: []const Raw0) ![]u8 {
    const out = try testing.allocator.alloc(u8, 4 + records.len * @sizeOf(Raw0));
    std.mem.writeInt(i32, out[0..4], @intCast(records.len), .little);
    @memcpy(out[4..], std.mem.sliceAsBytes(records));
    return out;
}

fn setName(dst: *Name, s: []const u8) void {
    @memcpy(dst[0..s.len], s);
}

/// A top-level version 2 window without items.
fn topRaw2() Raw2 {
    var r = std.mem.zeroes(Raw2);
    r.h.x = 104;
    r.h.y = 120;
    r.h.w = 575;
    r.h.h = 449;
    return r;
}

const top_window2: Window = .{ .x = 104, .y = 120, .w = 575, .h = 449 };

/// A framed version 2 child window of window 0 with a slider, a picture, an anchor and a text.
fn sampleRaw2() Raw2 {
    var r = std.mem.zeroes(Raw2);
    r.h.x = 136;
    r.h.y = 168;
    r.h.w = 508;
    r.h.h = 344;
    r.h.flags = 0x15;
    setName(&r.h.key, "K_TITLE");
    r.h.n = 4;
    r.h.ix[0..4].* = .{ 208, 72, 32, -3 };
    r.h.iy[0..4].* = .{ 8, 56, 48, 4 };
    r.h.type[0..4].* = .{ 0x45, 5, 0x40, 0x43 };
    r.h.kind[0..4].* = .{ 2, 0x12, 1, 0x1cffd18 };
    setName(&r.h.name[0], "_SLIDER");
    setName(&r.h.name[1], "_LINE+1");
    setName(&r.h.name[3], "K_TEXT");
    r.slen[0] = 140;
    r.parent = 1;
    setName(&r.font, "_FONT");
    setName(&r.pic, "_TIP");
    setName(&r.bg, "_STONE");
    setName(&r.frame, "_BORDER");
    r.margins = .{ 4, 5, 6, 7 };
    r.alpha = 0.69;
    return r;
}

const sample_window2: Window = .{
    .x = 136,
    .y = 168,
    .w = 508,
    .h = 344,
    .flags = 0x15,
    .parent = 0,
    .key = "K_TITLE",
    .margins = .{ 4, 5, 6, 7 },
    .font = "_FONT",
    .pic = "_TIP",
    .bg = "_STONE",
    .frame = "_BORDER",
    .alpha = 0.69,
    .items = &.{
        .{ .slider = .{ .x = 208, .y = 8, .pic = "_SLIDER", .length = 140, .flags = 2 } },
        .{ .picture = .{ .x = 72, .y = 56, .pic = "_LINE+1", .type = 5, .kind = 0x12 } },
        .{ .anchor = .{ .x = 32, .y = 48, .window = 1 } },
        .{ .text = .{ .x = -3, .y = 4, .key = "K_TEXT", .editor_junk = 0x1cffd18 } },
    },
};

fn expectDecodes(bytes: []const u8, want: Form) !void {
    var arena: std.heap.ArenaAllocator = .init(testing.allocator);
    defer arena.deinit();
    var diag: Diagnostic = .{};
    const got = decode(arena.allocator(), bytes, &diag) catch |err| {
        std.debug.print("decode: {f}\n", .{diag});
        return err;
    };
    try testing.expectEqualDeep(want, got);
}

fn expectEncodes(form: Form, want: []const u8) !void {
    var diag: Diagnostic = .{};
    const got = try encode(testing.allocator, form, &diag);
    defer testing.allocator.free(got);
    try testing.expectEqualSlices(u8, want, got);
}

fn expectDecodeRefuses(bytes: []const u8, reason: []const u8, window: ?usize, item: ?usize) !void {
    var arena: std.heap.ArenaAllocator = .init(testing.allocator);
    defer arena.deinit();
    var diag: Diagnostic = .{};
    try testing.expectError(error.Invalid, decode(arena.allocator(), bytes, &diag));
    try testing.expectEqualStrings(reason, diag.reason);
    try testing.expectEqual(window, diag.window);
    try testing.expectEqual(item, diag.item);
}

fn expectEncodeRefuses(form: Form, reason: []const u8, window: ?usize, item: ?usize) !void {
    var diag: Diagnostic = .{};
    try testing.expectError(error.Invalid, encode(testing.allocator, form, &diag));
    try testing.expectEqualStrings(reason, diag.reason);
    try testing.expectEqual(window, diag.window);
    try testing.expectEqual(item, diag.item);
}

fn zonOf(form: Form) ![]u8 {
    var out: Writer.Allocating = .init(testing.allocator);
    errdefer out.deinit();
    try writeZon(&out.writer, form);
    return out.toOwnedSlice();
}

fn parseZonText(arena: Allocator, text: []const u8) !Form {
    const source = try arena.dupeSentinel(u8, text, 0);
    var diag: std.zon.parse.Diagnostics = undefined;
    return parseZon(testing.allocator, arena, source, &diag);
}

test "version 2: FRM2, the count, then records of 0x101c bytes; every field from its offset" {
    const bytes = try fileOf2(&.{ topRaw2(), sampleRaw2() });
    defer testing.allocator.free(bytes);
    const form: Form = .{ .windows = &.{ top_window2, sample_window2 } };
    try expectDecodes(bytes, form);
    try expectEncodes(form, bytes);
}

test "version 0: no magic, the count, then records of 0xed4 bytes with numbers for font and background" {
    var r = std.mem.zeroes(Raw0);
    r.h.x = 10;
    r.h.y = 20;
    r.h.w = 300;
    r.h.h = 200;
    r.h.n = 1;
    r.h.ix[0] = 5;
    r.h.iy[0] = 6;
    r.h.type[0] = 8;
    r.h.kind[0] = 8;
    setName(&r.h.name[0], "_BUTTON");
    r.font = 3;
    r.bgpic = -1;
    r.margins = .{ 1, 2, 3, 4 };
    const bytes = try fileOf0(&.{r});
    defer testing.allocator.free(bytes);
    const form: Form = .{ .version = 0, .windows = &.{.{
        .x = 10,
        .y = 20,
        .w = 300,
        .h = 200,
        .margins = .{ 1, 2, 3, 4 },
        .font_id = 3,
        .bgpic = -1,
        .items = &.{.{ .picture = .{ .x = 5, .y = 6, .pic = "_BUTTON", .type = 8, .kind = 8 } }},
    }} };
    try expectDecodes(bytes, form);
    try expectEncodes(form, bytes);
}

test "a parent is the index of an earlier window, stored plus one; none is 0" {
    var child = topRaw2();
    child.parent = 2;
    const bytes = try fileOf2(&.{ topRaw2(), topRaw2(), child });
    defer testing.allocator.free(bytes);
    var want_child = top_window2;
    want_child.parent = 1;
    const form: Form = .{ .windows = &.{ top_window2, top_window2, want_child } };
    try expectDecodes(bytes, form);
    try expectEncodes(form, bytes);
}

test "an input packs flags, width and height into its kind" {
    var r = topRaw2();
    r.h.n = 1;
    r.h.ix[0] = 12;
    r.h.iy[0] = 34;
    r.h.type[0] = 0x41;
    r.h.kind[0] = 0x163001;
    const bytes = try fileOf2(&.{r});
    defer testing.allocator.free(bytes);
    var want = top_window2;
    want.items = &.{.{ .input = .{ .x = 12, .y = 34, .flags = 1, .w = 0x30, .h = 0x16 } }};
    try expectDecodes(bytes, .{ .windows = &.{want} });
    try expectEncodes(.{ .windows = &.{want} }, bytes);
}

test "an item appended to a window takes the next slot and leaves the others as they were" {
    var win = sample_window2;
    win.items = sample_window2.items ++ [_]Item{.{ .slider = .{ .x = 208, .y = 328, .pic = "_SLIDER", .length = 140, .flags = 2 } }};
    var want = sampleRaw2();
    want.h.n = 5;
    want.h.ix[4] = 208;
    want.h.iy[4] = 328;
    want.h.type[4] = 0x45;
    want.h.kind[4] = 2;
    setName(&want.h.name[4], "_SLIDER");
    want.slen[4] = 140;
    const bytes = try fileOf2(&.{ topRaw2(), want });
    defer testing.allocator.free(bytes);
    try expectEncodes(.{ .windows = &.{ top_window2, win } }, bytes);
}

test "ZON: defaults left out, flags in hex, indices as comments, strings escaped" {
    const zon = try zonOf(.{ .windows = &.{
        .{ .x = 1, .y = 2, .w = 3, .h = 4 },
        .{ .x = 5, .y = 6, .w = 7, .h = 8, .flags = 0x110, .parent = 0, .key = "K_\"Q\"\xe4", .alpha = 0.69, .items = &.{
            .{ .anchor = .{ .x = 9, .y = 10, .window = 1 } },
            .{ .slider = .{ .x = 11, .y = 12, .pic = "_S", .length = 140, .flags = 2 } },
        } },
    } });
    defer testing.allocator.free(zon);
    try testing.expectEqualStrings(
        \\.{
        \\    .version = 2,
        \\    .windows = .{
        \\        // window 0
        \\        .{
        \\            .x = 1, .y = 2, .w = 3, .h = 4,
        \\        },
        \\        // window 1
        \\        .{
        \\            .x = 5, .y = 6, .w = 7, .h = 8,
        \\            .flags = 0x110,
        \\            .parent = 0,
        \\            .key = "K_\"Q\"\xe4",
        \\            .alpha = 0.69,
        \\            .items = .{
        \\                .{ .anchor = .{ .x = 9, .y = 10, .window = 1 } }, // 0
        \\                .{ .slider = .{ .x = 11, .y = 12, .pic = "_S", .length = 140, .flags = 0x2 } }, // 1
        \\            },
        \\        },
        \\    },
        \\}
        \\
    , zon);
}

test "ZON reads back to the same form, the alpha to the same bits" {
    var arena: std.heap.ArenaAllocator = .init(testing.allocator);
    defer arena.deinit();
    for ([_]Form{
        .{ .windows = &.{ top_window2, sample_window2 } },
        .{ .version = 0, .windows = &.{.{ .x = 0, .y = 0, .w = 1, .h = 1, .font_id = 3, .bgpic = 7, .items = &.{
            .{ .input = .{ .x = 1, .y = 2, .flags = 1, .w = 48, .h = 22 } },
        } }} },
    }) |form| {
        const zon = try zonOf(form);
        defer testing.allocator.free(zon);
        try testing.expectEqualDeep(form, try parseZonText(arena.allocator(), zon));
    }
    for ([_]f32{ 0.69, 0.65, 0.1, 0.07, 1.0 }) |alpha| {
        var win = top_window2;
        win.alpha = alpha;
        const zon = try zonOf(.{ .windows = &.{win} });
        defer testing.allocator.free(zon);
        const back = try parseZonText(arena.allocator(), zon);
        try testing.expectEqual(@as(u32, @bitCast(alpha)), @as(u32, @bitCast(back.windows[0].alpha)));
    }
}

test "ZON: a field the form does not have is an error" {
    var arena: std.heap.ArenaAllocator = .init(testing.allocator);
    defer arena.deinit();
    try testing.expectError(error.ParseZon, parseZonText(arena.allocator(),
        \\.{ .windows = .{ .{ .x = 0, .y = 0, .w = 1, .h = 1, .colour = 3 } } }
    ));
}

fn padFd0(r: *Raw2) void {
    r.pad[0] = 1;
}
fn pad0ce(r: *Raw2) void {
    r.h.pad0ce = 1;
}
fn unusedSlot(r: *Raw2) void {
    r.h.kind[10] = 1;
}
fn nameTail(r: *Raw2) void {
    r.h.name[0][60] = 'A';
}
fn unterminatedFont(r: *Raw2) void {
    r.font = @splat('A');
}
fn slenOnPicture(r: *Raw2) void {
    r.slen[1] = 7;
}
fn unknownType(r: *Raw2) void {
    r.h.type[1] = 0x47;
}
fn namedAnchor(r: *Raw2) void {
    setName(&r.h.name[2], "X");
}
fn tooManyItems(r: *Raw2) void {
    r.h.n = 49;
}
fn laterParent(r: *Raw2) void {
    r.parent = 2;
}

test "decode refuses what encode would not write back, and says where" {
    const Case = struct { edit: *const fn (*Raw2) void, reason: []const u8, item: ?usize = null };
    for ([_]Case{
        .{ .edit = padFd0, .reason = "padding at 0xfd0 is not zero" },
        .{ .edit = pad0ce, .reason = "padding at 0xce is not zero" },
        .{ .edit = unusedSlot, .reason = "unused item slot is not zero", .item = 10 },
        .{ .edit = nameTail, .reason = "bytes after a name's terminating zero", .item = 0 },
        .{ .edit = unterminatedFont, .reason = "name without a terminating zero" },
        .{ .edit = slenOnPicture, .reason = "slider length on an item that is not a slider", .item = 1 },
        .{ .edit = unknownType, .reason = "unknown item type", .item = 1 },
        .{ .edit = namedAnchor, .reason = "anchor with a name", .item = 2 },
        .{ .edit = tooManyItems, .reason = "item count out of range" },
        .{ .edit = laterParent, .reason = "parent is not an earlier window" },
    }) |c| {
        var r = sampleRaw2();
        c.edit(&r);
        const bytes = try fileOf2(&.{ topRaw2(), r });
        defer testing.allocator.free(bytes);
        try expectDecodeRefuses(bytes, c.reason, 1, c.item);
    }

    const good = try fileOf2(&.{topRaw2()});
    defer testing.allocator.free(good);
    try expectDecodeRefuses(good[0 .. good.len - 1], "size does not match the window count", null, null);
    try expectDecodeRefuses(good[0..2], "shorter than its header", null, null);
}

test "encode refuses what the file cannot hold, and says where" {
    const long: [64]u8 = @splat('x');
    const many: [49]Item = @splat(.{ .anchor = .{ .x = 0, .y = 0, .window = 1 } });
    try expectEncodeRefuses(.{ .windows = &.{.{ .x = 0, .y = 0, .w = 1, .h = 1, .font = &long }} }, "name of 64 bytes or more", 0, null);
    try expectEncodeRefuses(.{ .windows = &.{.{ .x = 0, .y = 0, .w = 1, .h = 1, .key = "a\x00b" }} }, "name with a zero byte", 0, null);
    try expectEncodeRefuses(.{ .windows = &.{.{ .x = 0, .y = 0, .w = 1, .h = 1, .items = &many }} }, "more than 48 items", 0, null);
    try expectEncodeRefuses(.{ .windows = &.{.{ .x = 0, .y = 0, .w = 1, .h = 1, .parent = 0 }} }, "parent is not an earlier window", 0, null);
    try expectEncodeRefuses(.{ .windows = &.{ top_window2, .{ .x = 0, .y = 0, .w = 1, .h = 1, .items = &.{
        .{ .picture = .{ .x = 0, .y = 0, .pic = "", .type = 0x40 } },
    } } } }, "picture type is not below 0x40", 1, 0);
    try expectEncodeRefuses(.{ .version = 0, .windows = &.{.{ .x = 0, .y = 0, .w = 1, .h = 1, .font = "_FONT" }} }, "font / pic / bg / frame / alpha are version 2 fields", 0, null);
    try expectEncodeRefuses(.{ .windows = &.{.{ .x = 0, .y = 0, .w = 1, .h = 1, .font_id = 3 }} }, "font_id / bgpic are version 0 fields", 0, null);
    try expectEncodeRefuses(.{ .version = 1, .windows = &.{} }, "version is not 0 or 2", null, null);
}

test "sha256Hex is the lowercase hex of the SHA-256" {
    try testing.expectEqualStrings("ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad", &sha256Hex("abc"));
}
