//! The game's virtual file system: a directory tree built once from the root folder (Resources), with each zip
//! archive (*.bin5 .. *.bin0, *.bin) mounted as a directory named after its base name.
//!
//! The original's quirks are kept, as the game's files rely on them: of two files with one name the newer one
//! wins, or the one of the higher-ranking archive, so the order of the directory scan can decide (`collide`); a
//! directory added after the tree was built is never searched (error.NotInTree).
//!
//! The port's base: a second folder scanned into the same tree below the root (the install's Resources, when
//! reguildx.exe runs from the install with its own folder as the root). Of two files with one name the root's
//! wins, whatever their dates; the game writes into the root only, so the base is never changed.
//!
//! Paths are in the ANSI code page: the Win32 A functions and C stdio are used, as std.Io would read them as WTF-8.

const std = @import("std");
const builtin = @import("builtin");
const zio = @import("zio.zig");
const zip_file = @import("zip.zig");
const Allocator = std.mem.Allocator;

/// By rank: the index is an entry's `ext`, a lower one wins a name collision.
pub const exts = [_][]const u8{ ".BIN5", ".BIN4", ".BIN3", ".BIN2", ".BIN1", ".BIN0", ".BIN" };

pub const date_written: u32 = 0xffff_ffff;

/// Files point back at it: it must not move while files are open.
pub const Vfs = struct {
    gpa: Allocator,
    /// Off (the game's setting): names are upper-cased and compared as they are. On: names keep their case and
    /// compare ignoring it.
    ignore_case: bool = false,
    root: ?*Dir = null,
    files: ?*File = null,

    pub const Options = struct {
        ignore_case: bool = false,
        /// read where the root has no file of the name; never written
        base: ?[]const u8 = null,
    };
    pub const InitError = error{ OutOfMemory, RootNotFound };

    pub fn init(gpa: Allocator, root_path: []const u8, options: Options) InitError!Vfs {
        var v: Vfs = .{ .gpa = gpa, .ignore_case = options.ignore_case };
        try v.load(root_path, options.base);
        return v;
    }

    /// A path that does not end with a slash and has a '.' anywhere is taken for an archive, as the original
    /// did: error.RootNotFound. A base that cannot be read leaves the root alone.
    pub fn load(v: *Vfs, root_path: []const u8, base_path: ?[]const u8) InitError!void {
        std.debug.assert(v.root == null);
        v.root = try v.addRoot(root_path, base_path) orelse return error.RootNotFound;
    }

    pub fn deinit(v: *Vfs) void {
        while (v.files) |f| f.close();
        v.freeDir(v.root);
        v.root = null;
    }

    pub fn find(v: *Vfs, path: []const u8) ?Found {
        return v.findIn(path, v.root);
    }

    /// A name starting with '*' is searched in all the subdirectories of its directory, depth first in the order
    /// they were added, a directory's own files before its subdirectories'.
    pub fn findIn(v: *Vfs, path: []const u8, from: ?*Dir) ?Found {
        const buf = v.gpa.dupe(u8, path) catch return null;
        defer v.gpa.free(buf);
        v.upperCase(buf);
        toSlashes(buf);
        var rest: []const u8 = buf;
        while (rest.len > 0 and rest[0] == '/') rest = rest[1..];
        var dir = from;
        var name = rest;
        if (std.mem.lastIndexOfScalar(u8, rest, '/')) |i| {
            name = rest[i + 1 ..];
            dir = v.findDir(rest[0 .. i + 1], dir) orelse return null;
        }
        if (name.len > 0 and name[0] == '*') return v.findEntry(name[1..], dir, true);
        return v.findEntry(name, dir, false);
    }

    /// Takes '/' only, no leading slash.
    pub fn findDir(v: *const Vfs, path: []const u8, from: ?*Dir) ?*Dir {
        if (path.len == 0) return from;
        var rest = path;
        var dir = from;
        while (dir) |cur| {
            if (rest.len == 0) break;
            const i = std.mem.indexOfScalar(u8, rest, '/') orelse rest.len;
            const comp = rest[0..i];
            rest = rest[@min(i + 1, rest.len)..];
            var it = cur.child;
            dir = while (it) |c| : (it = c.next) {
                const n = c.name;
                if (n.len == comp.len + 1 and n[comp.len] == '/' and v.sameName(comp, n[0..comp.len])) break c;
            } else null;
        }
        return dir;
    }

    pub const OpenOptions = struct {
        write: bool = false,
        /// Read, a file that is not gzip reads as it is.
        gzip: bool = true,
        binary: bool = true,
    };

    pub const OpenError = error{
        OutOfMemory,
        NotFound,
        TextModeInArchive,
        CannotOpen,
        CannotCreateDirectory,
        /// Write: its directory was not in the tree when it was built (it is made, but never searched), or the
        /// path ends with a slash.
        NotInTree,
    };

    pub fn open(v: *Vfs, path: []const u8, options: OpenOptions) OpenError!*File {
        return v.openIn(path, options, v.root orelse return error.NotFound);
    }

    /// Writing makes the real directories in the case given, and turns an archive's entry into a loose file.
    pub fn openIn(v: *Vfs, path: []const u8, options: OpenOptions, dir: *Dir) OpenError!*File {
        const gpa = v.gpa;
        if (!options.write) {
            const found = v.findIn(path, dir) orelse return error.NotFound;
            const e = found.entry;
            if (e.zip) |zdir| {
                if (!options.binary) return error.TextModeInArchive;
                const zip = try v.openEntry(e, found.dir, zdir) orelse return error.CannotOpen;
                return v.register(.read, .{ .zip = zip });
            }
            const p = try entryPath(found, null).allocZ(gpa);
            defer gpa.free(p);
            toBackslashes(p);
            if (options.gzip) return v.register(.read, .{ .gz = openGz(gpa, p, .read) orelse return error.CannotOpen });
            return v.register(.read, .{ .stdio = fopen(p, if (options.binary) "rb" else "rt") orelse return error.CannotOpen });
        }

        var start: usize = 0;
        while (start < path.len and (path[start] == '\\' or path[start] == '/')) start += 1;
        const tmp = try gpa.dupe(u8, path[start..]);
        defer gpa.free(tmp);
        toSlashes(tmp);
        const given = try gpa.dupe(u8, tmp);
        defer gpa.free(given);
        v.upperCase(tmp);
        var found = v.findIn(tmp, dir);
        // the root may lack the directories of an archive's or the base's file
        if (found == null or found.?.entry.zip != null or found.?.entry.base) {
            if (!try makeDirs(gpa, given, dir)) return error.CannotCreateDirectory;
            if (found == null) {
                try v.addFilePath(tmp, dir, .root, null, 0, 0, 0, date_written);
                found = v.findIn(tmp, dir);
            }
        }
        const f = found orelse return error.NotInTree;
        // num and ext stay, as in the original
        f.entry.date = date_written;
        f.entry.zip = null;
        f.entry.pos = 0;
        f.entry.base = false;
        const p = try entryPath(f, null).allocZ(gpa);
        defer gpa.free(p);
        toBackslashes(p);
        if (options.gzip) return v.register(.write, .{ .gz = openGz(gpa, p, .write) orelse return error.CannotOpen });
        return v.register(.write, .{ .stdio = fopen(p, if (options.binary) "wb" else "wt") orelse return error.CannotOpen });
    }

    pub const MemoryOptions = struct {
        write: bool = false,
        /// A deflated buffer is a gzip image: its raw deflate data starts after the 10-byte header.
        compression: enum { detect, deflate, plain } = .detect,
    };

    pub const MemoryError = error{
        OutOfMemory,
        CompressedWrite,
    };

    /// The buffer must stay until the file is closed.
    pub fn openMemory(v: *Vfs, buf: []u8, options: MemoryOptions) MemoryError!*File {
        const plain: File.Kind = .{ .mem = .{ .next = buf.ptr, .avail = @intCast(buf.len), .total = 0 } };
        if (options.write) {
            if (options.compression != .plain) return error.CompressedWrite;
            return v.register(.write, plain);
        }
        const deflated = switch (options.compression) {
            .detect => buf.len > 10 and buf[0] == 0x1f and buf[1] == 0x8b,
            .deflate => true,
            .plain => false,
        };
        if (!deflated) return v.register(.read, plain);
        const m = try zio.Mem.open(v.gpa, buf[@min(10, buf.len)..]);
        return v.register(.read, .{ .inflate = m });
    }

    fn register(v: *Vfs, access: File.Access, kind: File.Kind) Allocator.Error!*File {
        const f = v.gpa.create(File) catch |err| {
            closeKind(kind);
            return err;
        };
        f.* = .{ .vfs = v, .access = access, .kind = kind, .next = v.files };
        if (v.files) |n| n.prev = f;
        v.files = f;
        return f;
    }

    fn order(v: *const Vfs, a: []const u8, b: []const u8) std.math.Order {
        if (!v.ignore_case) return std.mem.order(u8, a, b);
        for (a[0..@min(a.len, b.len)], b[0..@min(a.len, b.len)]) |x, y| {
            const lx = std.ascii.toLower(x);
            const ly = std.ascii.toLower(y);
            if (lx != ly) return std.math.order(lx, ly);
        }
        return std.math.order(a.len, b.len);
    }

    fn eql(v: *const Vfs, a: []const u8, b: []const u8) bool {
        return v.order(a, b) == .eq;
    }

    fn sameName(v: *const Vfs, query: []const u8, stored: []const u8) bool {
        if (query.len != stored.len) return false;
        for (query, stored) |q, s| {
            if (v.ignore_case) {
                if (std.ascii.toLower(q) != std.ascii.toLower(s)) return false;
            } else if (std.ascii.toUpper(q) != s) return false;
        }
        return true;
    }

    fn upperCase(v: *const Vfs, s: []u8) void {
        if (!v.ignore_case) strupr(s);
    }

    const NameQuery = struct { v: *const Vfs, name: []const u8 };

    fn orderEntry(q: NameQuery, e: Entry) std.math.Order {
        return q.v.order(q.name, e.name);
    }

    fn entryLess(v: *const Vfs, a: Entry, b: Entry) bool {
        return v.order(a.name, b.name) == .lt;
    }

    fn getSubDir(v: *Vfs, name: []const u8, parent: ?*Dir) Allocator.Error!*Dir {
        var last: ?*Dir = null;
        if (parent) |p| {
            var it = p.child;
            while (it) |c| : (it = c.next) {
                if (v.eql(name, c.name)) return c;
                last = c;
            }
        }
        const d = try v.gpa.create(Dir);
        errdefer v.gpa.destroy(d);
        d.* = .{ .name = try v.gpa.dupeSentinel(u8, name, 0), .parent = parent };
        if (parent) |p| {
            if (last) |l| l.next = d else p.child = d;
        }
        return d;
    }

    /// Frees its following siblings too.
    fn freeDir(v: *Vfs, first: ?*Dir) void {
        var it = first;
        while (it) |d| {
            it = d.next;
            for (d.entries.items) |e| v.gpa.free(e.name);
            d.entries.deinit(v.gpa);
            v.freeDir(d.child);
            v.gpa.free(d.name);
            if (d.base_name) |n| v.gpa.free(n);
            v.gpa.destroy(d);
        }
    }

    fn findEntry(v: *const Vfs, name: []const u8, d: ?*Dir, recurse: bool) ?Found {
        const dir = d orelse return null;
        if (name.len == 0) return null;
        if (dir.sorted and dir.entries.items.len > 0) {
            if (std.sort.binarySearch(Entry, dir.entries.items, NameQuery{ .v = v, .name = name }, orderEntry)) |i|
                return .{ .entry = &dir.entries.items[i], .dir = dir };
        }
        if (recurse) {
            var it = dir.child;
            while (it) |c| : (it = c.next) if (v.findEntry(name, c, true)) |f| return f;
        }
        return null;
    }

    fn addFile(
        v: *Vfs,
        name: []const u8,
        d: *Dir,
        layer: Layer,
        zip: ?*Dir,
        pos: u32,
        num: u32,
        ext: u32,
        date: u32,
    ) Allocator.Error!void {
        const base = layer == .base;
        if (d.sorted) {
            if (v.findEntry(name, d, false)) |f| return collide(f.entry, base, zip, pos, num, ext, date);
            const at = std.sort.lowerBound(Entry, d.entries.items, NameQuery{ .v = v, .name = name }, orderEntry);
            const owned = try v.gpa.dupeSentinel(u8, name, 0);
            errdefer v.gpa.free(owned);
            try d.entries.insert(v.gpa, at, entryOf(owned, base, zip, pos, num, ext, date));
        } else {
            for (d.entries.items) |*e| {
                if (v.eql(name, e.name)) return collide(e, base, zip, pos, num, ext, date);
            }
            const owned = try v.gpa.dupeSentinel(u8, name, 0);
            errdefer v.gpa.free(owned);
            try d.entries.append(v.gpa, entryOf(owned, base, zip, pos, num, ext, date));
        }
    }

    fn entryOf(name: [:0]u8, base: bool, zip: ?*Dir, pos: u32, num: u32, ext: u32, date: u32) Entry {
        return .{ .name = name, .date = date, .zip = zip, .pos = pos, .num = num, .ext = ext, .base = base };
    }

    /// The new file replaces e when it is newer, was written by the game or comes from a higher-ranking archive
    /// (a loose file ranks highest); with the same date, a loose file takes the place of an archive's. So an
    /// older loose file wins over an archive's only when it is added second. Between the root and the base, the
    /// root's file wins.
    fn collide(e: *Entry, base: bool, zip: ?*Dir, pos: u32, num: u32, ext: u32, date: u32) void {
        if (e.base != base) {
            if (!base) e.* = entryOf(e.name, false, zip, pos, num, ext, date);
            return;
        }
        if (date > e.date or date == date_written or ext < e.ext) {
            e.date = date;
            e.zip = zip;
            e.pos = pos;
            e.num = num;
            e.ext = ext;
        } else if (date == e.date and zip == null) {
            e.zip = null;
            e.pos = 0;
            e.num = 0;
            e.ext = 0;
        }
    }

    /// A path ending with '/' adds nothing.
    fn addFilePath(
        v: *Vfs,
        path: []const u8,
        d: *Dir,
        layer: Layer,
        zip: ?*Dir,
        pos: u32,
        num: u32,
        ext: u32,
        date: u32,
    ) Allocator.Error!void {
        if (path.len > 0 and path[path.len - 1] == '/') return;
        var cur = d;
        var rest = path;
        while (std.mem.indexOfScalar(u8, rest, '/')) |i| {
            cur = try v.getSubDir(rest[0 .. i + 1], cur);
            rest = rest[i + 1 ..];
        }
        try v.addFile(rest, cur, layer, zip, pos, num, ext, date);
    }

    fn finishFiles(v: *const Vfs, first: *Dir) void {
        var it: ?*Dir = first;
        while (it) |d| : (it = d.next) {
            if (!d.sorted) std.mem.sort(Entry, d.entries.items, v, entryLess);
            d.sorted = true;
            if (d.child) |c| v.finishFiles(c);
        }
    }

    /// Named with the whole path; the base's path is kept with it.
    fn addRoot(v: *Vfs, path: []const u8, base_path: ?[]const u8) Allocator.Error!?*Dir {
        const slashed = try v.gpa.dupe(u8, path);
        defer v.gpa.free(slashed);
        toSlashes(slashed);
        if (looksLikeArchive(slashed)) return null;
        const root = try v.addDir(slashed, null, .root) orelse return null;
        errdefer v.freeDir(root);
        if (base_path) |bp| {
            root.base_name = try v.scanPath(bp);
            if (!try v.scanInto(root, root.base_name.?, .base)) {
                v.gpa.free(root.base_name.?);
                root.base_name = null;
            }
        }
        v.finishFiles(root);
        return root;
    }

    /// `path` with '/' and a trailing one, upper-cased as the tree's names.
    fn scanPath(v: *Vfs, path: []const u8) Allocator.Error![:0]u8 {
        const slash: []const u8 = if (std.mem.endsWith(u8, path, "/") or std.mem.endsWith(u8, path, "\\")) "" else "/";
        const dpath = try std.mem.concatWithSentinel(v.gpa, u8, &.{ path, slash }, 0);
        toSlashes(dpath);
        v.upperCase(dpath);
        return dpath;
    }

    /// The files of a directory are added in the order FindFirstFile/FindNextFile give them.
    fn addDir(v: *Vfs, path: []const u8, parent: ?*Dir, layer: Layer) Allocator.Error!?*Dir {
        const dpath = try v.scanPath(path);
        defer v.gpa.free(dpath);
        var scan = try DirScan.open(v.gpa, dpath) orelse return null;
        defer scan.close();
        // a directory of both the root and the base is one
        const d = try v.getSubDir(if (parent != null) lastComponent(dpath) else dpath, parent);
        try v.addAll(d, dpath, &scan, layer);
        return d;
    }

    /// False when the directory cannot be read.
    fn scanInto(v: *Vfs, d: *Dir, dpath: []const u8, layer: Layer) Allocator.Error!bool {
        var scan = try DirScan.open(v.gpa, dpath) orelse return false;
        defer scan.close();
        try v.addAll(d, dpath, &scan, layer);
        return true;
    }

    fn addAll(v: *Vfs, d: *Dir, dpath: []const u8, scan: *DirScan, layer: Layer) Allocator.Error!void {
        var buf: std.ArrayList(u8) = .empty;
        defer buf.deinit(v.gpa);
        while (scan.next()) |fd| try v.addScanned(d, dpath, fd, &buf, layer);
    }

    fn addScanned(
        v: *Vfs,
        d: *Dir,
        dpath: []const u8,
        fd: *const win32.WIN32_FIND_DATAA,
        buf: *std.ArrayList(u8),
        layer: Layer,
    ) Allocator.Error!void {
        buf.clearRetainingCapacity();
        try buf.appendSlice(v.gpa, dpath);
        try buf.appendSlice(v.gpa, std.mem.sliceTo(&fd.cFileName, 0));
        if (fd.dwFileAttributes & win32.FILE_ATTRIBUTE_DIRECTORY != 0) {
            try buf.append(v.gpa, '/');
            _ = try v.addDir(buf.items, d, layer);
            return;
        }
        const file = buf.items[dpath.len..];
        v.upperCase(file);
        if (v.archiveRank(file)) |rank| return v.addZip(buf.items, d, layer, rank);
        try v.addFile(file, d, layer, null, 0, 0, 0, dosDate(fd.ftLastWriteTime));
    }

    fn archiveRank(v: *const Vfs, name: []const u8) ?u32 {
        const dot = std.mem.lastIndexOfScalar(u8, name, '.') orelse return null;
        for (exts, 0..) |x, i| {
            if (v.eql(name[dot..], x)) return @intCast(i);
        }
        return null;
    }

    /// Entries of size 0 are left out.
    fn addZip(v: *Vfs, path: []const u8, d: ?*Dir, layer: Layer, ext: u32) Allocator.Error!void {
        const gpa = v.gpa;
        const zpath = try gpa.dupeSentinel(u8, path, 0);
        defer gpa.free(zpath);
        const zip = openZip(gpa, zpath) orelse return;
        defer closeZip(zip);
        const stem = path[0..std.mem.lastIndexOfScalar(u8, path, '.').?];
        const base = stem[if (std.mem.lastIndexOfScalar(u8, stem, '/')) |i| i + 1 else 0..];
        const sub = try std.mem.concat(gpa, u8, &.{ base, "/" });
        defer gpa.free(sub);
        const r = try v.getSubDir(sub, d);
        var name_buf: [0x100]u8 = undefined;
        while (true) {
            if (zipEntry(zip, &name_buf)) |cur| {
                v.upperCase(cur.name);
                toSlashes(cur.name);
                if (cur.size > 0) {
                    const p = zip.getPos() orelse zio.Zip.Pos{ .pos = 0, .num = 0 };
                    try v.addFilePath(cur.name, r, layer, r, p.pos, p.num, ext, cur.date);
                }
            }
            zip.next() catch break;
        }
    }

    /// As the original: when the entry at the stored position has another name, the archive is returned without
    /// an open entry (every read fails with error.NoEntryOpen).
    fn openEntry(v: *Vfs, e: *const Entry, d: *Dir, zdir: *Dir) Allocator.Error!?*zio.Zip {
        const gpa = v.gpa;
        if (e.ext >= exts.len) return null;
        var archive = archivePath(zdir, e.base);
        archive.b = exts[e.ext];
        const p = try archive.allocZ(gpa);
        defer gpa.free(p);
        toBackslashes(p);
        const zip = openZip(gpa, p) orelse return null;
        var ok = false;
        defer if (!ok) closeZip(zip);
        const want = try entryPath(.{ .entry = @constCast(e), .dir = d }, zdir).allocZ(gpa);
        defer gpa.free(want);
        strupr(want);
        var name_buf: [0x100]u8 = undefined;
        if (e.pos > 0) {
            var failed = if (zip.setPos(.{ .pos = e.pos, .num = e.num })) |_| false else |_| true;
            const cur = zipEntry(zip, &name_buf) orelse return null;
            strupr(cur.name);
            toSlashes(cur.name);
            if (cur.size > 0 and std.mem.eql(u8, want, cur.name)) failed = if (zip.openEntry()) |_| false else |_| true;
            if (failed) return null;
            ok = true;
            return zip;
        }
        while (true) {
            if (zipEntry(zip, &name_buf)) |cur| {
                strupr(cur.name);
                toSlashes(cur.name);
                if (cur.size > 0 and std.mem.eql(u8, want, cur.name)) {
                    zip.openEntry() catch return null;
                    ok = true;
                    return zip;
                }
            }
            zip.next() catch return null;
        }
    }
};

/// Its name ends with '/'; the root's is its whole path.
pub const Dir = struct {
    name: [:0]u8,
    /// the root's: the base's whole path, when it has one
    base_name: ?[:0]u8 = null,
    parent: ?*Dir,
    next: ?*Dir = null,
    child: ?*Dir = null,
    entries: std.ArrayList(Entry) = .empty,
    /// Only a sorted directory's files are found; a directory added after the tree was built never is.
    sorted: bool = false,

    pub fn files(d: *Dir) []Entry {
        return if (d.sorted) d.entries.items else &.{};
    }
};

pub const Entry = struct {
    name: [:0]u8,
    /// DOS date and time
    date: u32,
    /// null for a loose file
    zip: ?*Dir,
    pos: u32,
    num: u32,
    /// index into exts
    ext: u32,
    /// found in the base: its real path starts with the base's
    base: bool = false,
};

/// Where a scanned file was found.
const Layer = enum { root, base };

pub const Found = struct { entry: *Entry, dir: *Dir };

/// The names of `from`'s ancestors below `stop` (all of them, the root's path included, when stop is not an
/// ancestor), then a and b.
pub const Path = struct {
    from: ?*Dir,
    stop: ?*Dir,
    a: []const u8,
    b: []const u8 = "",
    /// the base's path in place of the root's
    base: bool = false,

    pub fn len(p: Path) usize {
        var n = p.a.len + p.b.len;
        var it = p.from;
        while (it) |d| {
            const up = d.parent orelse break;
            if (p.stop == up) break;
            n += p.nameOf(up).len;
            it = up;
        }
        return n;
    }

    pub fn bufPrintZ(p: Path, buf: []u8) error{NoSpaceLeft}![:0]u8 {
        const n = p.len();
        if (n >= buf.len) return error.NoSpaceLeft;
        p.write(buf[0..n]);
        buf[n] = 0;
        return buf[0..n :0];
    }

    pub fn allocZ(p: Path, gpa: Allocator) Allocator.Error![:0]u8 {
        const buf = try gpa.allocSentinel(u8, p.len(), 0);
        p.write(buf);
        return buf;
    }

    fn write(p: Path, out: []u8) void {
        var end = out.len - p.b.len;
        @memcpy(out[end..], p.b);
        end -= p.a.len;
        @memcpy(out[end..][0..p.a.len], p.a);
        var it = p.from;
        while (it) |d| {
            const up = d.parent orelse break;
            if (p.stop == up) break;
            const name = p.nameOf(up);
            end -= name.len;
            @memcpy(out[end..][0..name.len], name);
            it = up;
        }
    }

    fn nameOf(p: Path, d: *const Dir) []const u8 {
        if (p.base and d.parent == null) if (d.base_name) |n| return n;
        return d.name;
    }
};

/// With stop null it starts with the root's path, which makes it the real file's.
pub fn entryPath(f: Found, stop: ?*Dir) Path {
    if (stop == f.dir) return .{ .from = null, .stop = stop, .a = f.entry.name };
    var p: Path = .{ .from = f.dir, .stop = stop, .a = undefined, .b = f.entry.name, .base = f.entry.base };
    p.a = p.nameOf(f.dir);
    return p;
}

pub fn dirPath(d: *Dir, stop: ?*Dir) Path {
    return .{ .from = d, .stop = stop, .a = d.name };
}

/// The archive's real path without its extension, in the base or the root.
fn archivePath(d: *Dir, base: bool) Path {
    return .{ .from = d, .stop = null, .a = d.name[0..d.name.len -| 1], .base = base };
}

fn strupr(s: []u8) void {
    for (s) |*c| c.* = std.ascii.toUpper(c.*);
}

fn toSlashes(s: []u8) void {
    std.mem.replaceScalar(u8, s, '\\', '/');
}

fn toBackslashes(s: []u8) void {
    std.mem.replaceScalar(u8, s, '/', '\\');
}

/// As the original: a '.' anywhere, not only in the last component.
fn looksLikeArchive(path: []const u8) bool {
    return std.mem.indexOfScalar(u8, path, '.') != null and !std.mem.endsWith(u8, path, "/");
}

/// With its trailing '/'.
fn lastComponent(dir_path: []const u8) []const u8 {
    const i = std.mem.lastIndexOfScalar(u8, dir_path[0 .. dir_path.len - 1], '/') orelse return "";
    return dir_path[i + 1 ..];
}

/// The entries of a directory, without "." and "..".
const DirScan = struct {
    handle: win32.HANDLE,
    data: win32.WIN32_FIND_DATAA,
    started: bool = false,

    fn open(gpa: Allocator, dir_path: []const u8) Allocator.Error!?DirScan {
        const pattern = try std.mem.concatWithSentinel(gpa, u8, &.{ dir_path, "*" }, 0);
        defer gpa.free(pattern);
        var scan: DirScan = .{ .handle = undefined, .data = undefined };
        scan.handle = win32.FindFirstFileA(pattern, &scan.data);
        if (scan.handle == win32.INVALID_HANDLE_VALUE) return null;
        return scan;
    }

    fn next(scan: *DirScan) ?*const win32.WIN32_FIND_DATAA {
        while (true) {
            if (scan.started) {
                if (win32.FindNextFileA(scan.handle, &scan.data) == 0) return null;
            }
            scan.started = true;
            const name = std.mem.sliceTo(&scan.data.cFileName, 0);
            if (!std.mem.eql(u8, name, ".") and !std.mem.eql(u8, name, "..")) return &scan.data;
        }
    }

    fn close(scan: *DirScan) void {
        _ = win32.FindClose(scan.handle);
    }
};

fn dosDate(ft: win32.FILETIME) u32 {
    var local: win32.FILETIME = .{ .dwLowDateTime = 0, .dwHighDateTime = 0 };
    var st = std.mem.zeroes(win32.SYSTEMTIME);
    _ = win32.FileTimeToLocalFileTime(&ft, &local);
    _ = win32.FileTimeToSystemTime(&local, &st);
    const hms = (((@as(u32, st.wMonth) << 5 | st.wDay) << 5 | st.wHour) << 6 | st.wMinute) << 5;
    // (wYear - 60) << 25 is (wYear - 1980) << 25 modulo 2^32
    return hms | (@as(u32, st.wYear) -% 60) << 25 | st.wSecond >> 1;
}

const ZipEntry = struct { name: []u8, size: u32, date: u32 };

fn zipEntry(zip: *zio.Zip, buf: *[0x100]u8) ?ZipEntry {
    const info = zip.current() orelse return null;
    const name = zip.name(buf[0 .. buf.len - 1]) catch return null;
    return .{ .name = name, .size = info.size, .date = info.dos_date };
}

/// Every entry of the archive at `path` with its bytes, in `arena`, the names with '/' (entries of size 0 left
/// out, as the tree does); null when it cannot be read.
pub fn readArchive(gpa: Allocator, arena: Allocator, path: [:0]const u8) Allocator.Error!?[]zip_file.Entry {
    const z = openZip(gpa, path) orelse return null;
    defer closeZip(z);
    var entries: std.ArrayList(zip_file.Entry) = .empty;
    var name_buf: [0x100]u8 = undefined;
    while (true) {
        if (zipEntry(z, &name_buf)) |cur| if (cur.size > 0) {
            z.openEntry() catch |err| switch (err) {
                error.OutOfMemory => |e| return e,
                else => return null,
            };
            const data = try arena.alloc(u8, cur.size);
            var got: usize = 0;
            while (got < data.len) got += z.read(data[got..]) catch return null;
            z.closeEntry() catch return null;
            toSlashes(cur.name);
            try entries.append(arena, .{ .name = try arena.dupe(u8, cur.name), .data = data });
        };
        z.next() catch break;
    }
    return entries.items;
}

/// False when a directory cannot be made.
fn makeDirs(gpa: Allocator, name: []const u8, root: *Dir) Allocator.Error!bool {
    if (name.len == 0) return false;
    const last = std.mem.lastIndexOfScalar(u8, name, '/') orelse return true;
    var base: std.ArrayList(u8) = .empty;
    defer base.deinit(gpa);
    const parts = dirPath(root, null);
    try base.resize(gpa, parts.len());
    parts.write(base.items);
    var rest = name[0 .. last + 1];
    while (std.mem.indexOfScalar(u8, rest, '/')) |i| {
        try base.appendSlice(gpa, rest[0 .. i + 1]);
        rest = rest[i + 1 ..];
        const p = try gpa.dupeSentinel(u8, base.items[0..std.mem.lastIndexOfScalar(u8, base.items, '/').?], 0);
        defer gpa.free(p);
        var fd: win32.WIN32_FIND_DATAA = undefined;
        const h = win32.FindFirstFileA(p, &fd);
        if (h == win32.INVALID_HANDLE_VALUE) {
            if (win32.CreateDirectoryA(p, null) == 0) return false;
        } else _ = win32.FindClose(h);
    }
    return true;
}

pub const Whence = enum { set, current, end };

pub const File = struct {
    vfs: *Vfs,
    prev: ?*File = null,
    next: ?*File = null,
    access: Access,
    kind: Kind,

    pub const Access = enum { read, write };

    pub const Kind = union(enum) {
        stdio: *FILE,
        gz: *zio.Gz,
        zip: *zio.Zip,
        mem: struct { next: [*]u8, avail: u32, total: u32 },
        inflate: *zio.Mem,
    };

    pub const ReadError = error{
        WriteOnly,
        ReadFailed,
        NoEntryOpen,
        DataError,
    };

    pub fn read(f: *File, buf: []u8) ReadError!usize {
        if (f.access != .read) return error.WriteOnly;
        switch (f.kind) {
            .mem => |*m| {
                const n: u32 = @intCast(@min(buf.len, m.avail));
                @memcpy(buf[0..n], m.next[0..n]);
                m.next += n;
                m.avail -= n;
                m.total +%= n;
                return n;
            },
            .inflate => |m| return m.read(buf),
            .zip => |zip| return zip.read(buf),
            .gz => |gz| return gz.read(buf),
            .stdio => |fp| {
                const n = fread(buf.ptr, 1, buf.len, fp);
                if (n < buf.len and ferror(fp) != 0) return error.ReadFailed;
                return n;
            },
        }
    }

    pub const WriteError = error{ ReadOnly, WriteFailed };

    /// A memory buffer takes what fits.
    pub fn write(f: *File, bytes: []const u8) WriteError!usize {
        if (f.access != .write) return error.ReadOnly;
        switch (f.kind) {
            .mem => |*m| {
                const n: u32 = @intCast(@min(bytes.len, m.avail));
                @memcpy(m.next[0..n], bytes[0..n]);
                m.next += n;
                m.avail -= n;
                m.total +%= n;
                return n;
            },
            .gz => |gz| {
                gz.write(bytes) catch return error.WriteFailed;
                return bytes.len;
            },
            .stdio => |fp| {
                if (fwrite(bytes.ptr, 1, bytes.len, fp) != bytes.len) return error.WriteFailed;
                return bytes.len;
            },
            .zip, .inflate => return error.ReadOnly,
        }
    }

    pub const SeekError = error{
        Unseekable,
        WriteOnly,
        Unsupported,
        SeekFailed,
    };

    /// An archive's file seeks forward by reading, backward only with .set, by opening its entry again.
    pub fn seek(f: *File, offset: i64, whence: Whence) SeekError!void {
        switch (f.kind) {
            .mem, .inflate => return error.Unseekable,
            else => {},
        }
        if (f.access != .read) return error.WriteOnly;
        switch (f.kind) {
            .zip => |zip| switch (whence) {
                .set => {
                    const cur = zip.tell() orelse return error.SeekFailed;
                    if (cur <= offset) return zipSkip(zip, offset - cur);
                    zip.closeEntry() catch {};
                    zip.openEntry() catch return error.SeekFailed;
                    return zipSkip(zip, offset);
                },
                .current => {
                    if (offset < 0) return error.Unsupported;
                    return zipSkip(zip, offset);
                },
                .end => return error.Unsupported,
            },
            .gz => |gz| {
                const pos = gz.tell() orelse return error.SeekFailed;
                const target: i64 = switch (whence) {
                    .set => offset,
                    .current => @as(i64, pos) + offset,
                    .end => return error.Unsupported,
                };
                // the original's position was a C long
                if (target < 0 or target > std.math.maxInt(i32)) return error.SeekFailed;
                gz.seekTo(@intCast(target)) catch return error.SeekFailed;
            },
            .stdio => |fp| {
                const off = std.math.cast(c_long, offset) orelse return error.SeekFailed;
                if (fseek(fp, off, @backingInt(whence)) != 0) return error.SeekFailed;
            },
            .mem, .inflate => unreachable,
        }
    }

    pub fn tell(f: *const File) ?u32 {
        return switch (f.kind) {
            .mem => |m| m.total,
            .inflate => null,
            .zip => |zip| zip.tell(),
            .gz => |gz| gz.tell(),
            .stdio => |fp| {
                const pos = ftell(fp);
                return if (pos < 0) null else @intCast(pos);
            },
        };
    }

    pub fn close(f: *File) void {
        closeKind(f.kind);
        const v = f.vfs;
        if (f.prev) |p| p.next = f.next else v.files = f.next;
        if (f.next) |n| n.prev = f.prev;
        v.gpa.destroy(f);
    }
};

comptime {
    std.debug.assert(@backingInt(Whence.set) == 0 and @backingInt(Whence.current) == 1 and @backingInt(Whence.end) == 2);
}

fn zipSkip(zip: *zio.Zip, n: i64) File.SeekError!void {
    if (n < 0 or n > std.math.maxInt(u32)) return error.SeekFailed;
    var left: u32 = @intCast(n);
    var buf: [0x1000]u8 = undefined;
    while (left > 0) {
        const want = @min(left, buf.len);
        const got = zip.read(buf[0..want]) catch return error.SeekFailed;
        if (got < want) return error.SeekFailed;
        left -= want;
    }
}

fn closeKind(kind: File.Kind) void {
    switch (kind) {
        .stdio => |fp| _ = fclose(fp),
        .gz => |gz| {
            const fp = fileOf(gz.file);
            gz.close() catch {};
            _ = fclose(fp);
        },
        .zip => |zip| closeZip(zip),
        .mem => {},
        .inflate => |m| m.close(),
    }
}

fn openZip(gpa: Allocator, path: [*:0]const u8) ?*zio.Zip {
    const f = fopen(path, "rb") orelse return null;
    return zio.Zip.open(gpa, stdioFile(f)) catch {
        _ = fclose(f);
        return null;
    };
}

fn closeZip(zip: *zio.Zip) void {
    const f = fileOf(zip.file);
    zip.close();
    _ = fclose(f);
}

fn openGz(gpa: Allocator, path: [*:0]const u8, how: zio.Gz.Mode) ?*zio.Gz {
    const f = fopen(path, if (how == .write) "wb" else "rb") orelse return null;
    return zio.Gz.open(gpa, stdioFile(f), how) catch {
        _ = fclose(f);
        return null;
    };
}

const FILE = std.c.FILE;
const fopen = std.c.fopen;
const fclose = std.c.fclose;
const fread = std.c.fread;
const fwrite = std.c.fwrite;
extern "c" fn fseek(f: *FILE, offset: c_long, origin: c_int) c_int;
extern "c" fn ftell(f: *FILE) c_long;
extern "c" fn ferror(f: *FILE) c_int;

const SEEK_SET = 0;
const SEEK_END = 2;

fn stdioFile(f: *FILE) zio.File {
    return .{ .ptr = f, .vtable = &.{ .readAt = stdioReadAt, .write = stdioWrite, .size = stdioSize } };
}

fn fileOf(file: zio.File) *FILE {
    return @ptrCast(@alignCast(file.ptr));
}

fn stdioReadAt(ptr: *anyopaque, offset: u32, buf: []u8) error{ReadFailed}!usize {
    const f: *FILE = @ptrCast(@alignCast(ptr));
    if (offset > std.math.maxInt(c_long) or fseek(f, @intCast(offset), SEEK_SET) != 0) return error.ReadFailed;
    const n = fread(buf.ptr, 1, buf.len, f);
    if (n < buf.len and ferror(f) != 0) return error.ReadFailed;
    return n;
}

fn stdioWrite(ptr: *anyopaque, bytes: []const u8) error{WriteFailed}!void {
    const f: *FILE = @ptrCast(@alignCast(ptr));
    if (fwrite(bytes.ptr, 1, bytes.len, f) != bytes.len) return error.WriteFailed;
}

fn stdioSize(ptr: *anyopaque) error{ReadFailed}!u32 {
    const f: *FILE = @ptrCast(@alignCast(ptr));
    if (fseek(f, 0, SEEK_END) != 0) return error.ReadFailed;
    const n = ftell(f);
    return if (n < 0) error.ReadFailed else @intCast(n);
}

const win32 = struct {
    const BOOL = c_int;
    const HANDLE = *anyopaque;
    const INVALID_HANDLE_VALUE: HANDLE = @ptrFromInt(std.math.maxInt(usize));
    const FILE_ATTRIBUTE_DIRECTORY = 0x10;

    const FILETIME = extern struct { dwLowDateTime: u32, dwHighDateTime: u32 };
    const SYSTEMTIME = extern struct {
        wYear: u16,
        wMonth: u16,
        wDayOfWeek: u16,
        wDay: u16,
        wHour: u16,
        wMinute: u16,
        wSecond: u16,
        wMilliseconds: u16,
    };
    const WIN32_FIND_DATAA = extern struct {
        dwFileAttributes: u32,
        ftCreationTime: FILETIME,
        ftLastAccessTime: FILETIME,
        ftLastWriteTime: FILETIME,
        nFileSizeHigh: u32,
        nFileSizeLow: u32,
        dwReserved0: u32,
        dwReserved1: u32,
        cFileName: [260]u8,
        cAlternateFileName: [14]u8,
    };

    extern "kernel32" fn FindFirstFileA(name: [*:0]const u8, data: *WIN32_FIND_DATAA) callconv(.winapi) HANDLE;
    extern "kernel32" fn FindNextFileA(h: HANDLE, data: *WIN32_FIND_DATAA) callconv(.winapi) BOOL;
    extern "kernel32" fn FindClose(h: HANDLE) callconv(.winapi) BOOL;
    extern "kernel32" fn FileTimeToLocalFileTime(ft: *const FILETIME, local: *FILETIME) callconv(.winapi) BOOL;
    extern "kernel32" fn FileTimeToSystemTime(ft: *const FILETIME, st: *SYSTEMTIME) callconv(.winapi) BOOL;
    extern "kernel32" fn CreateDirectoryA(path: [*:0]const u8, sa: ?*anyopaque) callconv(.winapi) BOOL;
};

const testing = std.testing;
const expect = testing.expect;
const expectEqual = testing.expectEqual;
const expectEqualStrings = testing.expectEqualStrings;
const expectError = testing.expectError;

/// "hello, world\n"
pub const hello_gz = "\x1f\x8b\x08\x00\x00\x00\x00\x00\x02\xff\xcb\x48\xcd\xc9\xc9\xd7\x51\x28\xcf\x2f\xca\x49\xe1\x02" ++
    "\x00\x53\x74\x24\xf4\x0d\x00\x00\x00";

fn memoryVfs(files: []const []const u8) !Vfs {
    var v: Vfs = .{ .gpa = testing.allocator };
    v.root = try v.getSubDir("R/", null);
    errdefer v.deinit();
    for (files) |p| try v.addFilePath(p, v.root.?, .root, null, 0, 0, 0, 0);
    v.finishFiles(v.root.?);
    return v;
}

test "vfs: of two files with one name, the newer, the written or the higher-ranking one wins" {
    const Add = struct { zip: bool, ext: u32, date: u32 };
    const Case = struct { first: Add, second: Add, zip: bool, ext: u32, date: u32 };
    const cases = [_]Case{
        .{ .first = .{ .zip = true, .ext = 6, .date = 100 }, .second = .{ .zip = true, .ext = 4, .date = 100 }, .zip = true, .ext = 4, .date = 100 },
        // the order of the scan decides
        .{ .first = .{ .zip = true, .ext = 4, .date = 100 }, .second = .{ .zip = true, .ext = 6, .date = 200 }, .zip = true, .ext = 6, .date = 200 },
        .{ .first = .{ .zip = true, .ext = 6, .date = 200 }, .second = .{ .zip = true, .ext = 4, .date = 100 }, .zip = true, .ext = 4, .date = 100 },
        .{ .first = .{ .zip = true, .ext = 6, .date = 200 }, .second = .{ .zip = false, .ext = 0, .date = 100 }, .zip = false, .ext = 0, .date = 100 },
        .{ .first = .{ .zip = false, .ext = 0, .date = 100 }, .second = .{ .zip = true, .ext = 6, .date = 200 }, .zip = true, .ext = 6, .date = 200 },
        .{ .first = .{ .zip = true, .ext = 0, .date = 100 }, .second = .{ .zip = false, .ext = 0, .date = 100 }, .zip = false, .ext = 0, .date = 100 },
        .{ .first = .{ .zip = false, .ext = 0, .date = 100 }, .second = .{ .zip = true, .ext = 0, .date = 100 }, .zip = false, .ext = 0, .date = 100 },
        .{ .first = .{ .zip = false, .ext = 0, .date = date_written }, .second = .{ .zip = true, .ext = 6, .date = date_written }, .zip = true, .ext = 6, .date = date_written },
        // dates compare unsigned
        .{ .first = .{ .zip = true, .ext = 2, .date = 0x8000_0000 }, .second = .{ .zip = true, .ext = 5, .date = 0x7fff_ffff }, .zip = true, .ext = 2, .date = 0x8000_0000 },
    };
    for (cases) |c| {
        var v = try memoryVfs(&.{});
        defer v.deinit();
        const unsorted = try v.getSubDir("D/", v.root);
        const any_archive = v.root;
        try v.addFile("F", unsorted, .root, if (c.first.zip) any_archive else null, 1, 1, c.first.ext, c.first.date);
        try v.addFile("F", unsorted, .root, if (c.second.zip) any_archive else null, 2, 2, c.second.ext, c.second.date);
        const e = unsorted.entries.items[0];
        try expectEqual(1, unsorted.entries.items.len);
        try expectEqual(c.zip, e.zip != null);
        try expectEqual(c.ext, e.ext);
        try expectEqual(c.date, e.date);
    }
}

test "vfs: names are upper-cased, either slash separates, leading slashes are skipped" {
    var v = try memoryVfs(&.{"A/X/FILE.TXT"});
    defer v.deinit();
    for ([_][]const u8{ "a/x/file.txt", "\\\\A\\x\\File.Txt", "/a/X\\file.TXT" }) |p| {
        try expectEqualStrings("FILE.TXT", (v.find(p) orelse return error.TestUnexpectedResult).entry.name);
    }
    try expectEqual(null, v.find("A//X/FILE.TXT"));
    try expect(v.findDir("a/x", v.root) != null);
    try expectEqual(null, v.findDir("A\\X", v.root));
}

test "vfs: a '*' name searches depth first, a directory's own files before its subdirectories'" {
    var buf: [64]u8 = undefined;
    const Case = struct { files: []const []const u8, found: []const u8 };
    for ([_]Case{
        .{ .files = &.{ "A/Q", "B/K", "A/X/K" }, .found = "A/X/K" },
        .{ .files = &.{ "A/X/K", "A/K" }, .found = "A/K" },
        .{ .files = &.{ "A/K", "K" }, .found = "K" },
    }) |c| {
        var v = try memoryVfs(c.files);
        defer v.deinit();
        try expectEqualStrings(c.found, try entryPath(v.find("*k").?, v.root).bufPrintZ(&buf));
    }
}

test "vfs: paths are relative to a stop directory, from the root's path without one" {
    var v = try memoryVfs(&.{"A/X/K"});
    defer v.deinit();
    const r = v.root.?;
    const a = r.child.?;
    const x = a.child.?;
    const k = v.find("A/X/K").?;
    var buf: [64]u8 = undefined;
    try expectEqualStrings("A/X/K", try entryPath(k, r).bufPrintZ(&buf));
    try expectEqualStrings("R/A/X/K", try entryPath(k, null).bufPrintZ(&buf));
    try expectEqualStrings("K", try entryPath(k, x).bufPrintZ(&buf));
    try expectEqualStrings("X/", try dirPath(x, a).bufPrintZ(&buf));
    try expectEqualStrings("R/A/X/", try dirPath(x, null).bufPrintZ(&buf));
    try expectEqualStrings("R/A/X", try archivePath(x, false).bufPrintZ(&buf));
    try expectError(error.NoSpaceLeft, dirPath(x, null).bufPrintZ(buf[0..6]));
}

test "vfs: memory files read and write bytes; a gzip image is detected and inflated" {
    var v: Vfs = .{ .gpa = testing.allocator };
    defer v.deinit();
    var buf: [64]u8 = undefined;
    var gz = hello_gz.*;
    const f = try v.openMemory(&gz, .{});
    try expectEqualStrings("hello, world\n", buf[0..try f.read(&buf)]);
    f.close();
    const raw = try v.openMemory(&gz, .{ .compression = .plain });
    try expectEqual(hello_gz.len, try raw.read(&buf));
    try expectError(error.Unseekable, raw.seek(0, .set));
    raw.close();
    var data: [8]u8 = @splat('.');
    try expectError(error.CompressedWrite, v.openMemory(&data, .{ .write = true }));
    const w = try v.openMemory(&data, .{ .write = true, .compression = .plain });
    try expectEqual(5, try w.write("hello"));
    try expectEqual(3, try w.write("abcdef"));
    try expectError(error.WriteOnly, w.read(&buf));
    try expectEqualStrings("helloabc", &data);
    // left open: deinit closes it
}

fn writeTestFile(path: [:0]const u8, data: []const u8) !void {
    const f = fopen(path, "wb") orelse return error.CannotWrite;
    defer _ = fclose(f);
    if (fwrite(data.ptr, 1, data.len, f) != data.len) return error.CannotWrite;
}

test "vfs: archives mount under their base name, .bin1 over .bin; a file written through the tree overrides" {
    var tmp = testing.tmpDir(.{});
    defer tmp.cleanup();
    var root_buf: [64]u8 = undefined;
    const root = try std.fmt.bufPrintSentinel(&root_buf, ".zig-cache/tmp/{s}/", .{tmp.sub_path}, 0);
    var path: [0x100]u8 = undefined;
    for ([_]struct { name: []const u8, entries: []const zip_file.Entry }{
        .{ .name = "pack.bin", .entries = &.{ .{ .name = "x/y.txt", .data = "bin" }, .{ .name = "empty", .data = "" }, .{ .name = "c.txt", .data = "from bin 0123456789" } } },
        .{ .name = "pack.bin1", .entries = &.{.{ .name = "x/y.txt", .data = "bin1" }} },
    }) |a| {
        var out: std.Io.Writer.Allocating = .init(testing.allocator);
        defer out.deinit();
        try zip_file.write(&out.writer, a.entries);
        try writeTestFile(try std.fmt.bufPrintSentinel(&path, "{s}{s}", .{ root, a.name }, 0), out.written());
    }

    var v = try Vfs.init(testing.allocator, root, .{});
    defer v.deinit();
    var buf: [64]u8 = undefined;
    const y = try v.open("pack/x/y.txt", .{});
    try expectEqualStrings("bin1", buf[0..try y.read(&buf)]);
    y.close();
    try expectEqual(null, v.find("pack/empty"));

    const z = try v.open("pack/c.txt", .{});
    try z.seek(9, .set);
    try expectEqual(9, z.tell());
    try z.seek(3, .current);
    try expectEqual(12, z.tell());
    try expectEqualStrings("345", buf[0..try z.read(buf[0..3])]);
    try z.seek(5, .set);
    try expectEqual(5, z.tell());
    try expectEqualStrings("bin 0", buf[0..try z.read(buf[0..5])]);
    try expectError(error.Unsupported, z.seek(0, .end));
    try expectError(error.Unsupported, z.seek(-1, .current));
    try expectEqual(10, z.tell());
    z.close();

    const w = try v.open("pack/c.txt", .{ .write = true });
    try expectEqual(7, try w.write("loose c"));
    w.close();
    try expectEqual(date_written, v.find("pack/c.txt").?.entry.date);
    const c = try v.open("pack/c.txt", .{});
    try expectEqualStrings("loose c", buf[0..try c.read(&buf)]);
    try c.seek(2, .set);
    try expectEqual(2, c.tell());
    try expectEqualStrings("ose c", buf[0..try c.read(&buf)]);
    c.close();
    try expectError(error.NotInTree, v.open("new/n.sav", .{ .write = true }));

    try expectError(error.RootNotFound, Vfs.init(testing.allocator, try std.fmt.bufPrint(&path, "{s}none/", .{root}), .{}));
}

test "vfs: a base fills in below the root; the root's file wins, and a write goes to the root" {
    var tmp = testing.tmpDir(.{});
    defer tmp.cleanup();
    var root_buf: [64]u8 = undefined;
    var base_buf: [64]u8 = undefined;
    const root = try std.fmt.bufPrintSentinel(&root_buf, ".zig-cache/tmp/{s}/own/", .{tmp.sub_path}, 0);
    const base = try std.fmt.bufPrintSentinel(&base_buf, ".zig-cache/tmp/{s}/base", .{tmp.sub_path}, 0);
    try tmp.dir.createDirPath(testing.io, "own");
    try tmp.dir.createDirPath(testing.io, "base/data");
    var path: [0x100]u8 = undefined;
    for ([_]struct { name: []const u8, entries: []const zip_file.Entry }{
        .{ .name = "base/pack.bin", .entries = &.{
            .{ .name = "a.txt", .data = "base a" },
            .{ .name = "b.txt", .data = "base b" },
        } },
        .{ .name = "own/pack.bin5", .entries = &.{.{ .name = "a.txt", .data = "own a" }} },
    }) |a| {
        var out: std.Io.Writer.Allocating = .init(testing.allocator);
        defer out.deinit();
        try zip_file.write(&out.writer, a.entries);
        const at = try std.fmt.bufPrintSentinel(&path, ".zig-cache/tmp/{s}/{s}", .{ tmp.sub_path, a.name }, 0);
        try writeTestFile(at, out.written());
    }
    try writeTestFile(try std.fmt.bufPrintSentinel(&path, "{s}/data/only.txt", .{base}, 0), "base only");
    try writeTestFile(try std.fmt.bufPrintSentinel(&path, "{s}/data/both.txt", .{base}, 0), "base both");
    try writeTestFile(try std.fmt.bufPrintSentinel(&path, "{s}data.txt", .{root}, 0), "own loose");

    var v = try Vfs.init(testing.allocator, root, .{ .base = base });
    defer v.deinit();
    var buf: [64]u8 = undefined;
    for ([_][2][]const u8{
        .{ "pack/a.txt", "own a" },
        .{ "pack/b.txt", "base b" },
        .{ "data/only.txt", "base only" },
        .{ "data.txt", "own loose" },
    }) |c| {
        const f = try v.open(c[0], .{ .gzip = false });
        defer f.close();
        try expectEqualStrings(c[1], buf[0..try f.read(&buf)]);
    }
    const only = v.find("data/only.txt").?;
    try expect(only.entry.base);
    var real: [0x100]u8 = undefined;
    try expect(std.ascii.endsWithIgnoreCase(try entryPath(only, null).bufPrintZ(&real), "/base/DATA/ONLY.TXT"));

    // written through the tree: the root's from then on, the base's file unchanged
    const w = try v.open("data/both.txt", .{ .write = true, .gzip = false });
    try expectEqual(8, try w.write("own both"));
    w.close();
    try expect(!v.find("data/both.txt").?.entry.base);
    const r = try v.open("data/both.txt", .{ .gzip = false });
    try expectEqualStrings("own both", buf[0..try r.read(&buf)]);
    r.close();
    const kept = fopen(try std.fmt.bufPrintSentinel(&path, "{s}/data/both.txt", .{base}, 0), "rb").?;
    defer _ = fclose(kept);
    try expectEqualStrings("base both", buf[0..fread(&buf, 1, buf.len, kept)]);
}
