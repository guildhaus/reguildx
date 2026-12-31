//! The notices the sim posts to a player's news: their picture and text, and what a test world keeps of them.

const std = @import("std");
const c = @import("game_c");

const NetId = @import("values.zig").NetId;
const TestWorld = @import("test_world.zig").TestWorld;

/// A news box's picture, he_ShowNews' news id (HEEVENT.msgBoxPic), by the names he.h gives them.
pub const NewsPicture = enum(c_int) {
    office = c.HE_NEWS_OFFICE,
};

/// A notice's text: he.c's buffer holds it with its NUL, and the C copies it up to its first NUL.
pub const NoticeText = struct {
    bytes: []const u8,

    pub const max_len = c.HE_NEWS_TEXT_MAX - 1;

    pub fn fromBytes(s: []const u8) ?NoticeText {
        if (s.len > max_len or std.mem.indexOfScalar(u8, s, 0) != null) return null;
        return .{ .bytes = s };
    }
};

/// What a test world keeps of World.notice: the event ids he_Notice counts and the last notice.
pub const NoticeLog = struct {
    event_id: i32 = 0,
    player: ?NetId = null,
    picture: ?NewsPicture = null,
    text: [NoticeText.max_len]u8 = undefined,
    text_len: usize = 0,

    pub fn lastText(l: *const NoticeLog) []const u8 {
        return l.text[0..l.text_len];
    }
};

test "notice: the test world counts an event id per notice and keeps the last" {
    var t: TestWorld = .{};
    const p = t.addPlayer(1, 77);
    const q = t.addPlayer(2, 78);
    const w = t.world();
    w.notice(p, .office, NoticeText.fromBytes("first").?);
    w.notice(q, .office, NoticeText.fromBytes("second").?);
    try std.testing.expectEqual(2, t.notices.event_id);
    try std.testing.expectEqual(@as(?NetId, q.netId()), t.notices.player);
    try std.testing.expectEqual(@as(?NewsPicture, .office), t.notices.picture);
    try std.testing.expectEqualStrings("second", t.notices.lastText());
}

test "NoticeText: up to max_len bytes, no NUL" {
    const long: [NoticeText.max_len + 1]u8 = @splat('a');
    try std.testing.expect(NoticeText.fromBytes(long[0..NoticeText.max_len]) != null);
    try std.testing.expectEqual(null, NoticeText.fromBytes(&long));
    try std.testing.expectEqual(null, NoticeText.fromBytes("a\x00b"));
    try std.testing.expect(NoticeText.fromBytes("") != null);
}
