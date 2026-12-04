//! The virtual file system (the original's unit at 0x42eca0..0x4315c0, "vfs_Tfopen", "vfs_init"); vfs_c.zig is
//! its C interface (include/vfs.h). Files are looked up in a directory tree built once from the game's root
//! folder (Resources): its real directories and files, and the contents of its zip archives (*.bin5 .. *.bin0,
//! *.bin), each mounted as a directory named after the archive's base name (scripts.bin and scripts.bin1 share
//! SCRIPTS/). An open file reads from a plain C FILE, a gzip file, an entry of a zip archive or a memory buffer
//! (plain or deflated), through zio.zig.
//!
//! The tree keeps the original's behavior, quirks included (see the doc comments), which the game's files rely
//! on: names upper-cased with '/' as the separator; of two files with one name the newer one wins, or the one of
//! the higher-ranking archive, so the order of the directory scan can decide (`addFile`); a name starting with
//! '*' searches the whole subtree, depth first; a directory added after the tree was built is never searched,
//! so a file written into a directory the tree does not have is not found (error.NotInTree).
//!
//! The paths are in the ANSI code page: the directory scan uses the Win32 A functions and the files are opened
//! with the C runtime's stdio (std.Io would read the names as WTF-8).

const std = @import("std");
const builtin = @import("builtin");
const zio = @import("zio.zig");
const Allocator = std.mem.Allocator;

/// The archive extensions, by rank: the index is an entry's `ext`, a lower one wins a name collision.
pub const exts = [_][]const u8{ ".BIN5", ".BIN4", ".BIN3", ".BIN2", ".BIN1", ".BIN0", ".BIN" };

/// The date of a file the game wrote: newer than any.
pub const date_written: u32 = 0xffff_ffff;

/// A tree and its open files. Files point back at it: it must not move while files are open.
pub const Vfs = struct {
    gpa: Allocator,
    /// Off (the game's setting): names are upper-cased and compared as they are. On, names keep their case and
    /// compare ignoring it (stricmp).
    ignore_case: bool = false,
    /// named with its path, upper-cased, '/' as separator and at the end
    root: ?*Dir = null,
    /// the open files, newest first
    files: ?*File = null,

    pub const Options = struct { ignore_case: bool = false };
    pub const InitError = error{ OutOfMemory, RootNotFound };

    /// The tree of the directory root_path.
    pub fn init(gpa: Allocator, root_path: []const u8, options: Options) InitError!Vfs {
        var v: Vfs = .{ .gpa = gpa, .ignore_case = options.ignore_case };
        try v.load(root_path);
        return v;
    }

    /// Builds the tree of root_path (there must be none). A path that does not end with a slash and has a '.'
    /// anywhere is taken for an archive, as the original did: error.RootNotFound.
    pub fn load(v: *Vfs, root_path: []const u8) InitError!void {
        std.debug.assert(v.root == null);
        v.root = try v.addDir(root_path, null) orelse return error.RootNotFound;
    }

    /// Closes the open files and frees the tree.
    pub fn deinit(v: *Vfs) void {
        while (v.files) |f| f.close();
        v.freeDir(v.root);
        v.root = null;
    }

    /// The file at path below the root (see findIn).
    pub fn find(v: *Vfs, path: []const u8) ?Found {
        return v.findIn(path, v.root);
    }

    /// The file at path below `from`: upper-cased, '\\' as '/', leading slashes skipped. A name starting with
    /// '*' is searched in all the subdirectories of its directory, depth first in the order they were added (a
    /// directory's own files before its subdirectories'): the first found wins.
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

    /// The directory at path ("a/b", "a/b/") below `from`: upper-cased, '/' only (no leading slash); "" is
    /// `from`, null when a directory is missing.
    pub fn findDir(v: *const Vfs, path: []const u8, from: ?*Dir) ?*Dir {
        if (path.len == 0) return from;
        var rest = path;
        var dir = from;
        while (dir) |cur| {
            if (rest.len == 0) break;
            const i = std.mem.indexOfScalar(u8, rest, '/') orelse rest.len;
            const comp = rest[0..i];
            rest = rest[@min(i + 1, rest.len)..];
            // the component with its '/'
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
        /// gzip when written; read, a file that is not gzip reads as it is. Off: C stdio (text mode applies).
        gzip: bool = true,
        /// off: text mode, for plain files; refused for a file in an archive
        binary: bool = true,
    };

    pub const OpenError = error{
        OutOfMemory,
        /// read: not in the tree
        NotFound,
        /// read: a file in an archive, in text mode
        TextModeInArchive,
        /// the file, the archive or its entry cannot be opened
        CannotOpen,
        /// write: a directory of the path cannot be made
        CannotCreateDirectory,
        /// write: the file is not in the tree, and is not found after adding it: its directory was not in the
        /// tree when it was built (it is made, but never searched), or the path ends with a slash
        NotInTree,
    };

    /// Opens the file at path below the root (see openIn).
    pub fn open(v: *Vfs, path: []const u8, options: OpenOptions) OpenError!*File {
        return v.openIn(path, options, v.root orelse return error.NotFound);
    }

    /// Opens the file at path below dir. Writing makes the real directories (below dir's path, in the case
    /// given), adds a missing file to the tree with date_written, and turns an archive's entry into a loose
    /// file: the entry is changed before the file is opened.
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
        const given = try gpa.dupe(u8, tmp); // the directories are made in the case given
        defer gpa.free(given);
        v.upperCase(tmp);
        var found = v.findIn(tmp, dir);
        if (found == null or found.?.entry.zip != null) {
            if (!try makeDirs(gpa, given, dir)) return error.CannotCreateDirectory;
            if (found == null) {
                // found again only when its directory was in the tree already (Dir.sorted)
                try v.addFilePath(tmp, dir, null, 0, 0, 0, date_written);
                found = v.findIn(tmp, dir);
            }
        }
        const f = found orelse return error.NotInTree;
        // an archive's entry becomes the loose file (num and ext stay, as in the original)
        f.entry.date = date_written;
        f.entry.zip = null;
        f.entry.pos = 0;
        const p = try entryPath(f, null).allocZ(gpa);
        defer gpa.free(p);
        toBackslashes(p);
        if (options.gzip) return v.register(.write, .{ .gz = openGz(gpa, p, .write) orelse return error.CannotOpen });
        return v.register(.write, .{ .stdio = fopen(p, if (options.binary) "wb" else "wt") orelse return error.CannotOpen });
    }

    pub const MemoryOptions = struct {
        write: bool = false,
        /// detect: deflated when read and the buffer starts with the gzip magic and is longer than the gzip
        /// header. A deflated buffer is a gzip image: its raw deflate data starts after the 10-byte header.
        compression: enum { detect, deflate, plain } = .detect,
    };

    pub const MemoryError = error{
        OutOfMemory,
        /// writing needs .plain (the original could deflate into the buffer, which the game never did)
        CompressedWrite,
    };

    /// A memory buffer as a file; it must stay until the file is closed.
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

    // ---- names --------------------------------------------------------------------------------------------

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

    /// `query` (any case unless ignore_case, upper-cased here) is the stored name.
    fn sameName(v: *const Vfs, query: []const u8, stored: []const u8) bool {
        if (query.len != stored.len) return false;
        for (query, stored) |q, s| {
            if (v.ignore_case) {
                if (std.ascii.toLower(q) != std.ascii.toLower(s)) return false;
            } else if (std.ascii.toUpper(q) != s) return false;
        }
        return true;
    }

    /// Unless ignore_case. As strupr in the C locale, ASCII only.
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

    // ---- the tree -----------------------------------------------------------------------------------------

    /// The subdirectory `name` of parent, created (last of its children) if missing (vfs_IGetSubDir).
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

    /// Frees d, its following siblings and everything below them.
    fn freeDir(v: *Vfs, first: ?*Dir) void {
        var it = first;
        while (it) |d| {
            it = d.next;
            for (d.entries.items) |e| v.gpa.free(e.name);
            d.entries.deinit(v.gpa);
            v.freeDir(d.child);
            v.gpa.free(d.name);
            v.gpa.destroy(d);
        }
    }

    /// Looks name up in the sorted files of d, with recurse then in its subdirectories, depth first.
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

    /// Adds a file to d: appended while d is being filled, inserted in order once it is sorted. A file of the
    /// same name is replaced when the new one is newer, was written by the game or comes from a higher-ranking
    /// archive (a loose file ranks highest); with the same date, a loose file takes the place of an archive's
    /// (keeping the date). Which of two files is added first can decide: an older loose file wins over an
    /// archive's only when it is added second.
    fn addFile(v: *Vfs, name: []const u8, d: *Dir, zip: ?*Dir, pos: u32, num: u32, ext: u32, date: u32) Allocator.Error!void {
        if (d.sorted) {
            if (v.findEntry(name, d, false)) |f| return collide(f.entry, zip, pos, num, ext, date);
            const at = std.sort.lowerBound(Entry, d.entries.items, NameQuery{ .v = v, .name = name }, orderEntry);
            const owned = try v.gpa.dupeSentinel(u8, name, 0);
            errdefer v.gpa.free(owned);
            try d.entries.insert(v.gpa, at, .{ .name = owned, .date = date, .zip = zip, .pos = pos, .num = num, .ext = ext });
        } else {
            for (d.entries.items) |*e| {
                if (v.eql(name, e.name)) return collide(e, zip, pos, num, ext, date);
            }
            // (the original also formatted a "vfs: name collision" message here, and never showed it)
            const owned = try v.gpa.dupeSentinel(u8, name, 0);
            errdefer v.gpa.free(owned);
            try d.entries.append(v.gpa, .{ .name = owned, .date = date, .zip = zip, .pos = pos, .num = num, .ext = ext });
        }
    }

    fn collide(e: *Entry, zip: ?*Dir, pos: u32, num: u32, ext: u32, date: u32) void {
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

    /// Adds a file by its path below d ("A/B/NAME"), creating the directories on the way. A path ending with
    /// '/' adds nothing.
    fn addFilePath(v: *Vfs, path: []const u8, d: *Dir, zip: ?*Dir, pos: u32, num: u32, ext: u32, date: u32) Allocator.Error!void {
        if (path.len > 0 and path[path.len - 1] == '/') return;
        var cur = d;
        var rest = path;
        while (std.mem.indexOfScalar(u8, rest, '/')) |i| {
            cur = try v.getSubDir(rest[0 .. i + 1], cur);
            rest = rest[i + 1 ..];
        }
        try v.addFile(rest, cur, zip, pos, num, ext, date);
    }

    /// Sorts the files of d, its subdirectories and following siblings (vfs_FinishedFiles).
    fn finishFiles(v: *const Vfs, first: *Dir) void {
        var it: ?*Dir = first;
        while (it) |d| : (it = d.next) {
            if (!d.sorted) std.mem.sort(Entry, d.entries.items, v, entryLess);
            d.sorted = true;
            if (d.child) |c| v.finishFiles(c);
        }
    }

    /// Adds a real directory (recursively), or an archive (a path ending in one of exts), below parent. Without
    /// a parent it makes the root, named with the whole path (backslashes made slashes), and sorts the tree.
    /// The files of a directory are added in the order FindFirstFile/FindNextFile give them.
    fn addDir(v: *Vfs, path: []const u8, parent: ?*Dir) Allocator.Error!?*Dir {
        const gpa = v.gpa;
        var dir: std.ArrayList(u8) = .empty;
        defer dir.deinit(gpa);
        try dir.appendSlice(gpa, path);
        v.upperCase(dir.items);
        if (parent == null) toSlashes(dir.items);
        if (std.mem.lastIndexOfScalar(u8, dir.items, '.')) |dot| {
            const last = if (dir.items.len > 0) dir.items[dir.items.len - 1] else 0;
            if (dir.items.len <= 1 or (last != '/' and last != '\\')) {
                // (an archive as the root: the original read it into a directory it then lost)
                const p = parent orelse return null;
                for (exts, 0..) |x, i| {
                    if (v.eql(dir.items[dot..], x)) try v.addZip(dir.items, p, @intCast(i));
                }
                return null;
            }
        }
        if (dir.items.len == 0 or dir.items[dir.items.len - 1] != '/') try dir.append(gpa, '/');
        const dir_len = dir.items.len;
        try dir.appendSlice(gpa, "*\x00");
        var fd: win32.WIN32_FIND_DATAA = undefined;
        const h = win32.FindFirstFileA(@ptrCast(dir.items.ptr), &fd);
        dir.shrinkRetainingCapacity(dir_len);
        if (h == win32.INVALID_HANDLE_VALUE) return null;
        defer _ = win32.FindClose(h);
        const dpath = dir.items;

        const name: []const u8 = if (parent != null) name: {
            const i = std.mem.lastIndexOfScalar(u8, dpath[0 .. dpath.len - 1], '/') orelse break :name "";
            break :name dpath[i + 1 ..];
        } else dpath;
        const d = try v.getSubDir(name, parent);

        var buf: std.ArrayList(u8) = .empty;
        defer buf.deinit(gpa);
        while (true) {
            const fname = std.mem.sliceTo(&fd.cFileName, 0);
            if (!std.mem.eql(u8, fname, ".") and !std.mem.eql(u8, fname, "..")) {
                buf.clearRetainingCapacity();
                if (fd.dwFileAttributes & win32.FILE_ATTRIBUTE_DIRECTORY != 0) {
                    try buf.appendSlice(gpa, dpath);
                    try buf.appendSlice(gpa, fname);
                    try buf.append(gpa, '/');
                    _ = try v.addDir(buf.items, d);
                } else {
                    try buf.appendSlice(gpa, dpath);
                    try buf.appendSlice(gpa, fname);
                    const file = buf.items[dpath.len..];
                    v.upperCase(file);
                    var archive = false;
                    if (std.mem.lastIndexOfScalar(u8, file, '.')) |dot| {
                        for (exts) |x| {
                            if (v.eql(file[dot..], x)) {
                                _ = try v.addDir(buf.items, d);
                                archive = true;
                            }
                        }
                    }
                    if (!archive) try v.addFile(file, d, null, 0, 0, 0, dosDate(fd.ftLastWriteTime));
                }
            }
            if (win32.FindNextFileA(h, &fd) == 0) break;
        }
        if (parent == null) v.finishFiles(d);
        return d;
    }

    /// Adds the entries of an archive (path upper-cased, with slashes) to a directory of d named after its base
    /// name. Entries of size 0 are left out; names are cut to 255 bytes (the original's buffer).
    fn addZip(v: *Vfs, path: []const u8, d: ?*Dir, ext: u32) Allocator.Error!void {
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
                    try v.addFilePath(cur.name, r, r, p.pos, p.num, ext, cur.date);
                }
            }
            zip.next() catch break;
        }
    }

    /// Opens the archive of e and its entry: at the stored position when its name is e's path, else by a scan
    /// of the archive for that name. As the original: when the entry at the stored position has another name,
    /// the archive is returned without an open entry (every read fails with error.NoEntryOpen).
    fn openEntry(v: *Vfs, e: *const Entry, d: *Dir, zdir: *Dir) Allocator.Error!?*zio.Zip {
        const gpa = v.gpa;
        if (e.ext >= exts.len) return null;
        var archive = archivePath(zdir);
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

/// A directory (VFSDIR): its name ends with '/', the root's is its whole path.
pub const Dir = struct {
    name: [:0]u8,
    parent: ?*Dir,
    next: ?*Dir = null,
    child: ?*Dir = null,
    /// in the order added until `sorted`, then sorted by name (the original's node list, then its array)
    entries: std.ArrayList(Entry) = .empty,
    /// set for every directory of the tree when it is built. Only a sorted directory's files are found; a
    /// directory added later (a file written to a new directory) never is.
    sorted: bool = false,

    /// Its files, in name order (strcmp of the upper-cased names; stricmp with ignore_case); none until sorted
    /// (the original's nentries / entries).
    pub fn files(d: *Dir) []Entry {
        return if (d.sorted) d.entries.items else &.{};
    }
};

/// A file of the tree (VFSENTRY).
pub const Entry = struct {
    name: [:0]u8,
    /// DOS date and time (date in the high half); date_written for a file the game wrote
    date: u32,
    /// the directory of its archive, null for a loose file
    zip: ?*Dir,
    /// its place in the archive (zio.Zip.Pos), 0 when unknown
    pos: u32,
    num: u32,
    /// index into exts; 0 for a loose file
    ext: u32,
};

pub const Found = struct { entry: *Entry, dir: *Dir };

// ---- paths ------------------------------------------------------------------------------------------------------

/// A path as the original built it: the names of `from`'s ancestors below `stop` (all of them, the root's path
/// included, when stop is not an ancestor), then a and b.
pub const Path = struct {
    from: ?*Dir,
    stop: ?*Dir,
    a: []const u8,
    b: []const u8 = "",

    pub fn len(p: Path) usize {
        var n = p.a.len + p.b.len;
        var it = p.from;
        while (it) |d| {
            const up = d.parent orelse break;
            if (p.stop == up) break;
            n += up.name.len;
            it = up;
        }
        return n;
    }

    /// The path in buf, terminated.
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

    /// out.len == len()
    fn write(p: Path, out: []u8) void {
        var end = out.len - p.b.len;
        @memcpy(out[end..], p.b);
        end -= p.a.len;
        @memcpy(out[end..][0..p.a.len], p.a);
        var it = p.from;
        while (it) |d| {
            const up = d.parent orelse break;
            if (p.stop == up) break;
            end -= up.name.len;
            @memcpy(out[end..][0..up.name.len], up.name);
            it = up;
        }
    }
};

/// The path of a file relative to stop (vfs_EntryPath); with stop null it starts with the root's path, which
/// makes it the real file's.
pub fn entryPath(f: Found, stop: ?*Dir) Path {
    if (stop == f.dir) return .{ .from = null, .stop = stop, .a = f.entry.name };
    return .{ .from = f.dir, .stop = stop, .a = f.dir.name, .b = f.entry.name };
}

/// The path of d relative to stop, with its trailing '/' (vfs_DirPath). The original crashed when stop is
/// neither null nor an ancestor of d (d is the root itself, say); this stops at the root.
pub fn dirPath(d: *Dir, stop: ?*Dir) Path {
    return .{ .from = d, .stop = stop, .a = d.name };
}

/// An archive's directory as the archive's real path without its extension (vfs_EntryPath without an entry).
fn archivePath(d: *Dir) Path {
    return .{ .from = d, .stop = null, .a = d.name[0 .. d.name.len -| 1] };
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

/// The local last-write time as a DOS date and time, as the original packed it.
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

/// The current entry of zip, its name cut to 255 bytes (the original's 0x100 buffer).
fn zipEntry(zip: *zio.Zip, buf: *[0x100]u8) ?ZipEntry {
    const info = zip.current() orelse return null;
    const name = zip.name(buf[0 .. buf.len - 1]) catch return null;
    return .{ .name = name, .size = info.size, .date = info.dos_date };
}

/// Creates the real directories of name's directory part below root's path, one level at a time; false when
/// one cannot be made.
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
        // without its last slash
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

// ---- open files -------------------------------------------------------------------------------------------------

pub const Whence = enum { set, current, end };

/// An open file (VFSFILE).
pub const File = struct {
    vfs: *Vfs,
    prev: ?*File = null,
    next: ?*File = null,
    access: Access,
    kind: Kind,

    pub const Access = enum { read, write };

    pub const Kind = union(enum) {
        /// a loose file opened without gzip
        stdio: *FILE,
        /// a loose file: gzip, or read as it is when it is not
        gz: *zio.Gz,
        /// an archive with the file's entry open
        zip: *zio.Zip,
        /// a plain memory buffer
        mem: struct { next: [*]u8, avail: u32, total: u32 },
        /// deflated memory (read only)
        inflate: *zio.Mem,
    };

    pub const ReadError = error{
        WriteOnly,
        /// a read error of a loose file, or damaged gzip data
        ReadFailed,
        /// an archive's file whose entry is not open (see Vfs.openEntry)
        NoEntryOpen,
        /// damaged data in an archive
        DataError,
    };

    /// Reads up to buf.len bytes: how many, fewer at the end, 0 there.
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

    /// Writes bytes: how many, all of them but for a memory buffer, which takes what fits.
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
        /// a memory file
        Unseekable,
        /// a file opened for writing
        WriteOnly,
        /// an archive's file: .end, or backward with .current (a gzip file: .end)
        Unsupported,
        /// out of range, or past the end of an archive's file (which then is at its end)
        SeekFailed,
    };

    /// Moves the position: loose files anywhere (gzip by inflating again from the start when backward); an
    /// archive's file forward by reading, backward with .set by opening its entry again.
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
                // (zio_GzSeek's limit: its position was a C long)
                if (target < 0 or target > std.math.maxInt(i32)) return error.SeekFailed;
                gz.seekTo(@intCast(target)) catch return error.SeekFailed;
            },
            .stdio => |fp| {
                const off = std.math.cast(c_long, offset) orelse return error.SeekFailed;
                if (fseek(fp, off, @intFromEnum(whence)) != 0) return error.SeekFailed;
            },
            .mem, .inflate => unreachable,
        }
    }

    /// The position; null for deflated memory, an archive's file without an open entry, or after an error.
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
    std.debug.assert(@intFromEnum(Whence.set) == 0 and @intFromEnum(Whence.current) == 1 and @intFromEnum(Whence.end) == 2);
}

/// Skips n bytes of the open entry by reading them.
fn zipSkip(zip: *zio.Zip, n: i64) File.SeekError!void {
    if (n < 0 or n > std.math.maxInt(u32)) return error.SeekFailed; // (the original read into a failed allocation)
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

// ---- the C runtime and Win32 ------------------------------------------------------------------------------------

const FILE = std.c.FILE;
const fopen = std.c.fopen;
const fclose = std.c.fclose;
const fread = std.c.fread;
const fwrite = std.c.fwrite;
extern "c" fn fseek(f: *FILE, offset: c_long, origin: c_int) c_int;
extern "c" fn ftell(f: *FILE) c_long;
extern "c" fn ferror(f: *FILE) c_int;

/// A C FILE as zio.File.
fn stdioFile(f: *FILE) zio.File {
    return .{ .ptr = f, .vtable = &.{ .readAt = stdioReadAt, .write = stdioWrite, .size = stdioSize } };
}

fn fileOf(file: zio.File) *FILE {
    return @ptrCast(@alignCast(file.ptr));
}

fn stdioReadAt(ptr: *anyopaque, offset: u32, buf: []u8) error{ReadFailed}!usize {
    const f: *FILE = @ptrCast(@alignCast(ptr));
    if (offset > std.math.maxInt(c_long) or fseek(f, @intCast(offset), 0) != 0) return error.ReadFailed;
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
    if (fseek(f, 0, 2) != 0) return error.ReadFailed; // SEEK_END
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

// ---- tests --------------------------------------------------------------------------------------------------

const testing = std.testing;
const expect = testing.expect;
const expectEqual = testing.expectEqual;
const expectEqualStrings = testing.expectEqualStrings;
const expectError = testing.expectError;

/// For the tests here and in vfs_c.zig: a temporary directory (under .zig-cache/tmp, relative to the current
/// directory) with loose files and two archives:
///   a.txt "loose a", sub/b.txt "bee\r\nline2\n", pack/z.txt "zed",
///   pack.bin: x/y.txt "bin", empty (size 0), c.txt "from bin", Mixed\Case.Txt "mc"; pack.bin1: x/y.txt "bin1"
pub const TestTree = if (builtin.is_test) struct {
    tmp: testing.TmpDir,
    root_buf: [64]u8,
    root_len: usize,

    pub fn create(t: *TestTree) !void {
        t.tmp = testing.tmpDir(.{});
        errdefer t.tmp.cleanup();
        t.root_len = (try std.fmt.bufPrint(&t.root_buf, ".zig-cache/tmp/{s}/", .{t.tmp.sub_path})).len;
        t.root_buf[t.root_len] = 0;
        var buf: [0x100]u8 = undefined;
        try writeFile(try t.path(&buf, "a.txt"), "loose a");
        if (win32.CreateDirectoryA(try t.path(&buf, "sub"), null) == 0) return error.CannotCreate;
        try writeFile(try t.path(&buf, "sub/b.txt"), "bee\r\nline2\n");
        if (win32.CreateDirectoryA(try t.path(&buf, "pack"), null) == 0) return error.CannotCreate;
        try writeFile(try t.path(&buf, "pack/z.txt"), "zed");
        try writeZip(try t.path(&buf, "pack.bin"), &.{
            .{ .name = "x/y.txt", .data = "bin" },
            .{ .name = "empty", .data = "" },
            .{ .name = "c.txt", .data = "from bin" },
            .{ .name = "Mixed\\Case.Txt", .data = "mc" },
        });
        try writeZip(try t.path(&buf, "pack.bin1"), &.{.{ .name = "x/y.txt", .data = "bin1" }});
    }

    pub fn cleanup(t: *TestTree) void {
        t.tmp.cleanup();
    }

    /// "<dir>/", with '/'
    pub fn root(t: *const TestTree) [:0]const u8 {
        return t.root_buf[0..t.root_len :0];
    }

    pub fn path(t: *const TestTree, buf: []u8, p: []const u8) ![:0]u8 {
        return std.fmt.bufPrintSentinel(buf, "{s}{s}", .{ t.root(), p }, 0);
    }

    pub fn exists(p: [:0]const u8) bool {
        var fd: win32.WIN32_FIND_DATAA = undefined;
        const h = win32.FindFirstFileA(p, &fd);
        if (h == win32.INVALID_HANDLE_VALUE) return false;
        _ = win32.FindClose(h);
        return true;
    }

    /// The C runtime: ANSI paths, as the game.
    fn writeFile(p: [:0]const u8, data: []const u8) !void {
        const f = fopen(p, "wb") orelse return error.CannotWrite;
        defer _ = fclose(f);
        if (fwrite(data.ptr, 1, data.len, f) != data.len) return error.CannotWrite;
    }

    fn writeZip(p: [:0]const u8, entries: []const @import("zip.zig").Entry) !void {
        var out: std.Io.Writer.Allocating = .init(testing.allocator);
        defer out.deinit();
        try @import("zip.zig").write(&out.writer, entries);
        try writeFile(p, out.written());
    }
} else void;

const Added = struct { zip: bool, ext: u32, date: u32 };
const Kept = struct { zip: bool, pos: u32, ext: u32, date: u32 };

/// Adds file "F" twice to a directory being filled, or (sorted) to a finished one: what is left.
fn collision(sorted: bool, first: Added, second: Added) !Kept {
    var v: Vfs = .{ .gpa = testing.allocator };
    const d = try v.getSubDir("R/", null);
    defer v.freeDir(d);
    if (sorted) v.finishFiles(d);
    try v.addFile("F", d, if (first.zip) d else null, 1, 1, first.ext, first.date);
    try v.addFile("F", d, if (second.zip) d else null, 2, 2, second.ext, second.date);
    try expectEqual(1, d.entries.items.len);
    const e = d.entries.items[0];
    return .{ .zip = e.zip != null, .pos = e.pos, .ext = e.ext, .date = e.date };
}

test "vfs: a name collision keeps the newer file, the written one or the higher-ranking archive's" {
    const Case = struct { first: Added, second: Added, kept: Kept };
    const cases = [_]Case{
        // the same date: the lower extension index wins, whichever comes first
        .{ .first = .{ .zip = true, .ext = 6, .date = 100 }, .second = .{ .zip = true, .ext = 4, .date = 100 }, .kept = .{ .zip = true, .pos = 2, .ext = 4, .date = 100 } },
        .{ .first = .{ .zip = true, .ext = 4, .date = 100 }, .second = .{ .zip = true, .ext = 6, .date = 100 }, .kept = .{ .zip = true, .pos = 1, .ext = 4, .date = 100 } },
        // newer wins; but so does a lower index when older: the order decides
        .{ .first = .{ .zip = true, .ext = 4, .date = 100 }, .second = .{ .zip = true, .ext = 6, .date = 200 }, .kept = .{ .zip = true, .pos = 2, .ext = 6, .date = 200 } },
        .{ .first = .{ .zip = true, .ext = 6, .date = 200 }, .second = .{ .zip = true, .ext = 4, .date = 100 }, .kept = .{ .zip = true, .pos = 2, .ext = 4, .date = 100 } },
        // a loose file (index 0) over an archive's: older, it wins only when it comes second
        .{ .first = .{ .zip = true, .ext = 6, .date = 200 }, .second = .{ .zip = false, .ext = 0, .date = 100 }, .kept = .{ .zip = false, .pos = 2, .ext = 0, .date = 100 } },
        .{ .first = .{ .zip = false, .ext = 0, .date = 100 }, .second = .{ .zip = true, .ext = 6, .date = 200 }, .kept = .{ .zip = true, .pos = 2, .ext = 6, .date = 200 } },
        // against .bin5 (index 0) no index is lower: the newer wins
        .{ .first = .{ .zip = true, .ext = 0, .date = 200 }, .second = .{ .zip = false, .ext = 0, .date = 100 }, .kept = .{ .zip = true, .pos = 1, .ext = 0, .date = 200 } },
        // the same date and index: a loose file second becomes the file (keeping the date), an archive's not
        .{ .first = .{ .zip = true, .ext = 0, .date = 100 }, .second = .{ .zip = false, .ext = 0, .date = 100 }, .kept = .{ .zip = false, .pos = 0, .ext = 0, .date = 100 } },
        .{ .first = .{ .zip = false, .ext = 0, .date = 100 }, .second = .{ .zip = true, .ext = 0, .date = 100 }, .kept = .{ .zip = false, .pos = 1, .ext = 0, .date = 100 } },
        // written (-1) wins, even over another written one
        .{ .first = .{ .zip = false, .ext = 0, .date = date_written }, .second = .{ .zip = true, .ext = 6, .date = date_written }, .kept = .{ .zip = true, .pos = 2, .ext = 6, .date = date_written } },
        .{ .first = .{ .zip = true, .ext = 0, .date = 300 }, .second = .{ .zip = false, .ext = 0, .date = date_written }, .kept = .{ .zip = false, .pos = 2, .ext = 0, .date = date_written } },
        // dates compare unsigned; older from a lower-ranking archive: kept
        .{ .first = .{ .zip = true, .ext = 2, .date = 0x8000_0000 }, .second = .{ .zip = true, .ext = 5, .date = 0x7fff_ffff }, .kept = .{ .zip = true, .pos = 1, .ext = 2, .date = 0x8000_0000 } },
    };
    for (cases) |c| for ([_]bool{ false, true }) |sorted| {
        try expectEqual(c.kept, try collision(sorted, c.first, c.second));
    };
}

/// A tree R/ with A/ (and A/X/) and B/, and the files at the given paths, sorted.
fn testVfs(files: []const []const u8) !Vfs {
    var v: Vfs = .{ .gpa = testing.allocator };
    const r = try v.getSubDir("R/", null);
    v.root = r;
    errdefer v.deinit();
    _ = try v.getSubDir("X/", try v.getSubDir("A/", r));
    _ = try v.getSubDir("B/", r);
    for (files) |p| try v.addFilePath(p, r, null, 0, 0, 0, 0);
    v.finishFiles(r);
    return v;
}

fn pathOf(v: *Vfs, p: []const u8, stop: ?*Dir, buf: []u8) ![]const u8 {
    const f = v.find(p) orelse return error.NotFound;
    return entryPath(f, stop).bufPrintZ(buf);
}

test "vfs: a '*' name searches the subtree depth first, a directory's own files before its subdirectories'" {
    var buf: [0x100]u8 = undefined;
    const Case = struct { files: []const []const u8, found: []const u8 };
    for ([_]Case{
        .{ .files = &.{ "B/K", "A/X/K" }, .found = "A/X/K" },
        .{ .files = &.{ "A/X/K", "B/K", "A/K" }, .found = "A/K" },
        .{ .files = &.{ "A/X/K", "B/K", "A/K", "K" }, .found = "K" },
    }) |c| {
        var v = try testVfs(c.files);
        defer v.deinit();
        try expectEqualStrings(c.found, try pathOf(&v, "*k", v.root, &buf));
        try expectEqualStrings(c.found, try pathOf(&v, "/*K", v.root, &buf));
    }
    var v = try testVfs(&.{ "A/X/K", "B/K", "K" });
    defer v.deinit();
    try expectEqualStrings("B/K", try pathOf(&v, "b/*K", v.root, &buf));
    try expectEqualStrings("A/X/K", try pathOf(&v, "a\\*K", v.root, &buf));
    try expectEqual(null, v.find("*"));
    try expectEqual(null, v.find("*Q"));
    try expectEqual(null, v.find("Q/*K"));
    try expectEqual(null, v.findIn("*K", null));
}

test "vfs: names are found upper-cased, with either slash, leading slashes skipped" {
    var v = try testVfs(&.{ "A/X/FILE.TXT", "TOP.TXT" });
    defer v.deinit();
    const r = v.root.?;
    for ([_][]const u8{ "a/x/file.txt", "\\\\A\\x\\File.Txt", "//A/X/FILE.TXT", "/a/X\\file.TXT" }) |p| {
        const f = v.find(p) orelse return error.TestUnexpectedResult;
        try expectEqualStrings("FILE.TXT", f.entry.name);
        try expectEqualStrings("X/", f.dir.name);
    }
    try expectEqual(r, v.find("top.txt").?.dir);
    try expectEqual(null, v.find("a/x/"));
    try expectEqual(null, v.find("a/x"));
    try expectEqual(null, v.find(""));
    try expectEqual(null, v.find("A/Y/FILE.TXT"));
    try expectEqual(null, v.find("A//X/FILE.TXT"));

    // findDir: upper-cased, '/' only
    const x = r.child.?.child.?;
    try expectEqual(x, v.findDir("a/x", r).?);
    try expectEqual(x, v.findDir("A/X/", r).?);
    try expectEqual(r, v.findDir("", r).?);
    try expectEqual(null, v.findDir("A\\X", r));
    try expectEqual(null, v.findDir("/A/X", r));
    try expectEqual(null, v.findDir("A/Q", r));
    try expectEqual(null, v.findDir("A", null));
}

test "vfs: with ignore_case names keep their case and compare ignoring it" {
    var v: Vfs = .{ .gpa = testing.allocator, .ignore_case = true };
    v.root = try v.getSubDir("R/", null);
    defer v.deinit();
    try v.addFilePath("Dir/File.txt", v.root.?, null, 0, 0, 0, 1);
    try v.addFilePath("dir/FILE.TXT", v.root.?, null, 0, 0, 0, 2);
    try v.addFilePath("dir/b_", v.root.?, null, 0, 0, 0, 1);
    try v.addFilePath("dir/BA", v.root.?, null, 0, 0, 0, 1);
    v.finishFiles(v.root.?);
    const f = v.find("DIR/file.TXT").?;
    try expectEqualStrings("File.txt", f.entry.name);
    try expectEqual(2, f.entry.date);
    try expectEqualStrings("Dir/", f.dir.name);
    // stricmp order, on the lower-cased names: '_' (0x5f) before 'a' (strcmp of "B_" and "BA": after)
    try expectEqualStrings("b_", f.dir.files()[0].name);
    try expectEqualStrings("BA", f.dir.files()[1].name);
}

test "vfs: paths relative to a directory, the root's path in front without one" {
    var v = try testVfs(&.{"A/X/K"});
    defer v.deinit();
    const r = v.root.?;
    const a = r.child.?;
    const x = a.child.?;
    var buf: [0x100]u8 = undefined;
    try expectEqualStrings("A/X/K", try pathOf(&v, "A/X/K", r, &buf));
    try expectEqualStrings("R/A/X/K", try pathOf(&v, "A/X/K", null, &buf));
    try expectEqualStrings("X/K", try pathOf(&v, "A/X/K", a, &buf));
    try expectEqualStrings("K", try pathOf(&v, "A/X/K", x, &buf));
    try expectEqualStrings("A/X/", try dirPath(x, r).bufPrintZ(&buf));
    try expectEqualStrings("R/A/X/", try dirPath(x, null).bufPrintZ(&buf));
    try expectEqualStrings("X/", try dirPath(x, a).bufPrintZ(&buf));
    try expectEqualStrings("R/", try dirPath(r, null).bufPrintZ(&buf));
    try expectEqualStrings("R/", try dirPath(r, r).bufPrintZ(&buf)); // the original crashed
    try expectError(error.NoSpaceLeft, dirPath(x, null).bufPrintZ(buf[0..6]));
    try expectEqualStrings("R/A/X/", try dirPath(x, null).bufPrintZ(buf[0..7]));
    // an archive's directory as a path: no trailing slash
    var p: [16]u8 = undefined;
    try expectEqualStrings("R/A/X", try archivePath(x).bufPrintZ(&p));
    try expectEqual(1, x.files().len);
    try expectEqualStrings("K", x.files()[0].name);
}

/// "hello, world\n" as a standard gzip file.
pub const hello_gz = "\x1f\x8b\x08\x00\x00\x00\x00\x00\x02\xff\xcb\x48\xcd\xc9\xc9\xd7\x51\x28\xcf\x2f\xca\x49\xe1\x02" ++
    "\x00\x53\x74\x24\xf4\x0d\x00\x00\x00";

test "vfs: memory files read and write bytes, a gzip image inflates" {
    var v: Vfs = .{ .gpa = testing.allocator };
    defer v.deinit();
    var buf: [64]u8 = undefined;
    {
        var data = "0123456789".*;
        const f = try v.openMemory(&data, .{});
        try expectEqual(4, try f.read(buf[0..4]));
        try expectEqualStrings("0123", buf[0..4]);
        try expectEqual(6, try f.read(&buf));
        try expectEqual(0, try f.read(&buf));
        try expectEqual(10, f.tell());
        try expectError(error.Unseekable, f.seek(0, .set));
        try expectError(error.ReadOnly, f.write("x"));
        f.close();
    }
    {
        var data = hello_gz.*;
        const f = try v.openMemory(&data, .{});
        try expectEqual(13, try f.read(&buf));
        try expectEqualStrings("hello, world\n", buf[0..13]);
        try expectEqual(0, try f.read(&buf));
        try expectEqual(null, f.tell());
        f.close();
        const plain = try v.openMemory(&data, .{ .compression = .plain });
        try expectEqual(hello_gz.len, try plain.read(&buf));
        plain.close();
        // 10 bytes or fewer are not a gzip image
        const short = try v.openMemory(data[0..10], .{});
        try expectEqual(10, try short.read(&buf));
        short.close();
    }
    {
        var data: [8]u8 = @splat('.');
        try expectError(error.CompressedWrite, v.openMemory(&data, .{ .write = true }));
        try expectError(error.CompressedWrite, v.openMemory(&data, .{ .write = true, .compression = .deflate }));
        const f = try v.openMemory(&data, .{ .write = true, .compression = .plain });
        try expectEqual(5, try f.write("hello"));
        try expectEqual(3, try f.write("abcdef")); // what fits
        try expectEqual(0, try f.write("x"));
        try expectError(error.WriteOnly, f.read(&buf));
        try expectError(error.Unseekable, f.seek(0, .set));
        try expectEqual(8, f.tell());
        try expectEqualStrings("helloabc", &data);
        // left open: deinit closes it
    }
    try expect(v.files != null);
}

fn readAll(f: *File, buf: []u8) ![]u8 {
    return buf[0..try f.read(buf)];
}

test "vfs: a tree from a directory with archives, read and written through it" {
    var t: TestTree = undefined;
    try t.create();
    defer t.cleanup();
    var v = try Vfs.init(testing.allocator, t.root(), .{});
    defer v.deinit();
    const r = v.root.?;
    var out: [0x100]u8 = undefined;
    var upper_root: [64]u8 = undefined;
    try expectEqualStrings(std.ascii.upperString(&upper_root, t.root()), try dirPath(r, null).bufPrintZ(&out));

    // a loose file's date: its local write time, as DOS packs it
    const a = v.find("a.txt").?.entry;
    try expect(a.zip == null and a.ext == 0 and (a.date >> 25) + 1980 >= 2025);
    try expect(v.find("\\SUB\\B.TXT") != null);
    try expectEqual(null, v.find("pack/empty")); // size 0
    try expect(v.find("pack/mixed/case.txt") != null);
    // the real directory pack/ and the archives share PACK/
    const pack = v.findDir("pack", r).?;
    try expectEqual(2, pack.files().len);
    try expectEqualStrings("C.TXT", pack.files()[0].name);
    try expectEqualStrings("Z.TXT", pack.files()[1].name);
    try expectEqualStrings("PACK/X/Y.TXT", try pathOf(&v, "*y.txt", r, &out));
    const y = v.find("PACK/X/Y.TXT").?.entry;
    try expectEqual(4, y.ext); // .bin1 over .bin
    try expectEqual(@import("zip.zig").dos_date, y.date);

    var buf: [64]u8 = undefined;
    {
        const f = try v.open("pack/x/y.txt", .{});
        defer f.close();
        try expectEqualStrings("bin1", try readAll(f, &buf));
    }
    {
        try expectError(error.TextModeInArchive, v.open("pack/c.txt", .{ .binary = false }));
        try expectError(error.NotFound, v.open("nothing.txt", .{}));
        const f = try v.open("pack/c.txt", .{});
        defer f.close();
        try f.seek(5, .set);
        try expectEqualStrings("bin", try readAll(f, buf[0..3]));
        try expectEqual(8, f.tell());
        try f.seek(0, .set);
        try expectEqualStrings("from", try readAll(f, buf[0..4]));
        try f.seek(1, .current);
        try f.seek(0, .current);
        try expectEqualStrings("bin", try readAll(f, &buf));
        try expectError(error.Unsupported, f.seek(-1, .current));
        try expectError(error.Unsupported, f.seek(0, .end));
        try expectError(error.SeekFailed, f.seek(100, .set)); // past the end
        try expectEqual(0, try f.read(&buf));
    }
    {
        const g = try v.open("a.txt", .{});
        try g.seek(2, .set);
        try expectEqual(2, g.tell());
        try expectEqualStrings("ose a", try readAll(g, &buf));
        try expectError(error.Unsupported, g.seek(0, .end));
        g.close();
        const p = try v.open("a.txt", .{ .gzip = false });
        try expectEqualStrings("loose a", try readAll(p, &buf));
        try p.seek(-2, .end);
        try expectEqualStrings(" a", try readAll(p, &buf));
        try expectError(error.SeekFailed, p.seek(-1, .set));
        p.close();
    }
    {
        // written: gzip by default, the date -1
        const w = try v.open("\\sub\\W.sav", .{ .write = true });
        try expectEqual(5, try w.write("saved"));
        try expectEqual(5, w.tell());
        try expectError(error.WriteOnly, w.read(&buf));
        try expectError(error.WriteOnly, w.seek(0, .set));
        w.close();
        try expectEqual(date_written, v.find("sub/w.sav").?.entry.date);
        const g = try v.open("sub/w.sav", .{});
        try expectEqualStrings("saved", try readAll(g, &buf));
        g.close();
        const n = try v.open("sub/w.sav", .{ .gzip = false });
        try expectEqualStrings("\x1f\x8b", (try readAll(n, &buf))[0..2]);
        n.close();
    }
    {
        // into a directory the tree does not have: made, but the file is not found again
        try expectError(error.NotInTree, v.open("newdir/Deep/n.sav", .{ .write = true }));
        var p: [0x100]u8 = undefined;
        try expect(TestTree.exists(try t.path(&p, "newdir/Deep")));
        try expectError(error.NotInTree, v.open("newdir/Deep/n.sav", .{ .write = true }));
        try expectEqual(0, v.findDir("newdir/deep", r).?.files().len);
        try expectError(error.NotInTree, v.open("sub/", .{ .write = true }));
    }
    {
        // over an archive's entry: a loose file in its place
        const w = try v.open("pack/c.txt", .{ .write = true, .gzip = false });
        try expectEqual(7, try w.write("loose c"));
        w.close();
        try expect(v.find("pack/c.txt").?.entry.zip == null);
        const f = try v.open("pack/c.txt", .{ .binary = false });
        try expectEqualStrings("loose c", try readAll(f, &buf));
        f.close();
    }
    try expectEqual(null, v.files);
    _ = try v.open("a.txt", .{}); // left open: deinit closes it
}

test "vfs: a root that is missing gives no tree" {
    try expectError(error.RootNotFound, Vfs.init(testing.allocator, ".zig-cache/tmp/no such directory/", .{}));
    // no trailing slash and a '.' in the path: taken for an archive (not one: nothing)
    try expectError(error.RootNotFound, Vfs.init(testing.allocator, ".zig-cache", .{}));
}
