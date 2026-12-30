//! The counters the World's new records take their ids from: every machine counts them alike, so that a record made
//! on every machine has the same id everywhere. The field order is netsum's.

pub const Ids = extern struct {
    pub const c_name = "AIIDS";

    /// the objects', the buildings', the characters' (their netId) and the graves' ids: one sequence
    next_object_id: i32 = 1,
    /// the events' (HEEVENT.id) and the messages' event ids
    next_event_id: i32 = 0,
    /// the forests' plants; a load counts it again from the plants it read
    next_plant_id: i32 = 0,
    /// the crime records'
    next_crime_id: i32 = 0,
    /// the scene parties'
    next_party_id: i32 = 1,
    /// the dynasty number (AICHAR.familyId) of a new character of no player family
    next_family_id: i32 = 0,
    /// the player record a new player character takes
    next_player_record: i32 = 0,
};
