//! The events: the jobs, errands and happenings the AI messages start (he_CreateEvent), each run by its kind's
//! handlers until it frees itself. he_Evts holds two pools: the shared kinds' records, which every machine makes and
//! runs alike, and after them each machine's own (its display: the news boxes, the reaper).

const std = @import("std");
const Clock = @import("clock.zig").Clock;

/// the shared kinds' pool (include/he.h he_KindShared), the first records of he_Evts
pub const shared_count = 0x400;
/// each machine's own kinds' pool after it
pub const local_count = 0x400;
pub const count = shared_count + local_count;

pub const Event = extern struct {
    pub const c_name = "HEEVENT";
    pub const c_anonymous = .{ "message_words", "members", "kind_data" };
    pub const c_includes = .{"he_tail_types.h"};
    /// a record of the local pool takes a slot of each machine's own
    pub const netsum_local = .{"generation"};

    /// the message type it was made from, 0 a free record
    kind: u8,
    /// ai_Ids.next_event_id at its creation, which the messages name it by
    id: i32,
    /// the ai_Chars index of the character it is for, 0xffff none (cm_ExAddCrime: of a kind 0x18 the witness told
    /// of the crime)
    char_id: u16,
    /// that character's netId, -1 none (the message's `to`)
    char_net_id: i32,
    /// the message's fromId
    from_id: i32,
    message_words: MessageWords,
    start: Clock,
    /// the end of the kinds whose length is fixed at the start; of the others when they are due
    end: Clock,
    /// the clock the kind's work was last counted to (gm_WorkMinutesBetween counts from it): of the extraction,
    /// production, renovation, cart repair, training, grave training and market step
    work_clock: Clock,
    /// how far the kind's handlers have run it; the lc units show progress only from a kind's timed stage on
    stage: i32,
    /// the message's options (include/he.h HE_OPT_*)
    opts: u8,
    generation: u16,
    members: Members,
    kind_data: KindData,

    pub fn netsumVariant(_: *const Event, comptime field: []const u8) ?[]const u8 {
        const eql = std.mem.eql;
        return comptime if (eql(u8, field, "message_words"))
            "words"
        else if (eql(u8, field, "members"))
            "ids"
        else if (eql(u8, field, "kind_data"))
            "tail"
        else
            @compileError("Event has no union " ++ field);
    }
};

/// the message's 12 words from its +0x10
pub const MessageWords = extern union {
    pub const c_anonymous = .{"group"};

    words: [12]i32,
    /// of a group job (AICHAR.job): its members counted by the title ranks of their building type
    /// (sv_CountGroupMembers)
    group: extern struct {
        rank1_count: i32,
        rank2_count: i32,
    },
};

/// the message's ids
pub const Members = extern union {
    ids: [8]i32,
    /// of a helper job 0x8c the characters on it, -1 a free place
    helpers: [4]i32,
    /// of a group job (AICHAR.job: sv_AddGroupMember) the members' netIds, -1 a free place
    group_members: [8]i32,
};

/// The message's words from its +0x58: C names each kind's own fields over them (include/he_tail.h), Zig takes
/// them as words until the kinds are its own.
pub const KindData = extern union {
    pub const c_members = "he_tail.h";

    tail: [40]i32,
};
