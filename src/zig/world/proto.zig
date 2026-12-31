//! The prototypes: the object prototypes of Data/A_Obj.dat (the goods, rooms, carts, devices ..: an Object's proto)
//! and the building types of Data/A_Geb.dat (a Building's type). Assets: read once per process by gm_LoadTables
//! (src/f3gmt.c), never changed by play, neither saved nor in netsum. The objects' prices are Derived from them at the
//! same time (f3gmt.c gm_ComputePrices).

const std = @import("std");

/// the records read of A_Obj.dat; the file holds more, which nothing reads
pub const object_count = 0x2dc;
/// the records read of A_Geb.dat; the file holds more, which nothing reads
pub const building_count = 0x58;
/// the entries of a building type's tech tree
pub const tree_size = 0x40;

pub const ObjectProto = extern struct {
    pub const c_name = "AIOBJPROTO";

    /// the kind (include/ai_types.h AI_GOODS_CART ..; gm_Query's criterion 4)
    type: i8,
    /// the record's name, as its ob_ define and its scene objects have it upper-cased
    name: [0x20]c_char,
    /// the goods class (gm_ClassBuildingTbl's index)
    cls: u8,
    /// the production time of one run: the item tooltip shows it, divided in a building by the staff factor
    work_time: u32,
    /// of each of the goods in, the amount a run needs
    need: [4]u16,
    /// the goods it is made of, 0 ends the list
    in: [4]u16,
    /// the amount one production run makes
    batch: u16,
    /// the price of 100 pieces / 32; 0: the price is computed from the parts and the work (gm_ComputePrices)
    base_price: i32,
    /// nonzero: not for sale, the item tooltip says so instead of a price and the AI never produces it
    no_sale: u8,
};

pub const BuildingProto = extern struct {
    pub const c_name = "AIBLDPROTO";

    /// the building class (gm_BuildingClass)
    kind: u8,
    /// its models "gb_<NAME>[_A..].ogr" and its ground plan "riss_<name>.bmp"
    name: [0x20]c_char,
    /// the most rooms a building of the type holds: the file's value plus the tree's rooms present from the start
    max_rooms: u8,
    /// the entries of tree_objects used
    obj_count: u8,
    /// the tech tree's objects, prototypes' ids; bit 15: present from the start (gm_CreateBuilding, gm_AllocRaum)
    tree_objects: [tree_size]u16,
    /// the two goods each of tree_objects needs first
    tree_needs: [tree_size][2]u16,
    /// per tree object the skill or effect it raises (gm_BuildingSkill; 3: the action points)
    tree_skill: [tree_size]u8,
    /// per tree object the amount it adds to that skill
    tree_skill_value: [tree_size]u8,
    /// the job ids of the kind, 0-terminated
    jobs: [6]u8,
    /// per job its wage factor (gm_JobWage)
    job_wage: [6]u8,
    /// the staff kind of the type's journeymen (AICHAR.staffKind)
    journeyman_kind: u8,
    /// the staff kind of its apprentices: a hire asks for one, one with 4 years served is promoted
    apprentice_kind: u8,
    /// the staff places; the file's two counts, which no reader tells apart
    staff_places: u16,
    /// the wage factors of the journeymen [0] and the apprentices [1] (gm_JobWage); their sum is the base of the
    /// goods' value (gm_ObjectValue, gm_ItemPrice)
    staff_wage: [2]u8,
    /// the store's two capacities (the store object's cap[0], cap[1]; gm_AllocRaum, gm_SetCapacities)
    store_cap: [2]u8,
    /// the general store's one capacity, when both of store_cap are 0
    general_store_cap: u8,
    /// the highest levels of the store's two slots (AIOBJ.slots.first, .second; he_RunSlotOrder)
    store_level_max: [2]u8,
    /// the limit of both slot levels for a general store (ob_LAGERFLAECHE_ALLGEMEIN)
    general_store_level_max: u8,
    /// the build time in days (the tooltip; the construction and upgrade times)
    build_days: i32,
    /// the type's level 1 .. 3; main_EndRound weighs a building's budget share 2 / 4 / 8 by it
    level: u8,
    /// the highest level of the type's line: the AI builds the next type only while level is below it
    max_level: u8,
    /// the type's own value, x 0xf00 the base of gm_EquipmentValue
    base_value: i32,
};

pub const PriceForm = enum(u8) {
    pub const c_prefix = "AI_PRICE_";
    /// (per_32 << 5) * n / 100, x 1.5 for the class 3
    per_32 = 0,
    /// n * value / 100 * 2.2: a price that truncates to 0 in 32nds
    small = 1,
    /// value * 2.2 whatever the count: the kind 0x17
    flat = 2,
};

/// An object prototype's price of n pieces (gm_ItemPrice), Derived from the prototypes.
pub const ObjectPrice = extern struct {
    pub const c_name = "AIOBJPRICE";

    form: PriceForm,
    /// of per_32: the price of 100 pieces / 32
    per_32: i32,
    /// of small and flat: the value of the work and the parts
    value: f32,
};

/// A record of A_Obj.dat as the file lays it out.
const ObjectRecord = extern struct {
    type: i8,
    name: [0x20]u8,
    cls: u8,
    work_time: u32 align(1),
    need: [4]u16 align(1),
    in: [4]u16 align(1),
    batch: u16 align(1),
    base_price: i32 align(1),
    unused: [4]u8,
    no_sale: u8,
};

/// A record of A_Geb.dat as the file lays it out.
const BuildingRecord = extern struct {
    kind: u8,
    name: [0x20]u8,
    max_rooms: u8,
    obj_count: u8,
    tree_objects: [tree_size]u16 align(1),
    tree_needs: [tree_size][2]u16 align(1),
    tree_skill: [tree_size]u8,
    tree_skill_value: [tree_size]u8,
    jobs: [6]u8,
    job_wage: [6]u8,
    journeyman_kind: u8,
    apprentice_kind: u8,
    staff_places: [2]u8,
    staff_wage: [2]u8,
    unused: [8]u8,
    store_cap: [2]u8,
    general_store_cap: u8,
    store_level_max: [2]u8,
    general_store_level_max: u8,
    build_days: i32 align(1),
    level: u8,
    max_level: u8,
    base_value: i32 align(1),
};

comptime {
    std.debug.assert(@sizeOf(ObjectRecord) == 0x41);
    std.debug.assert(@offsetOf(ObjectRecord, "base_price") == 0x38);
    std.debug.assert(@sizeOf(BuildingRecord) == 0x24d);
    std.debug.assert(@offsetOf(BuildingRecord, "staff_places") == 0x231);
    std.debug.assert(@offsetOf(BuildingRecord, "build_days") == 0x243);
}

/// the bytes of the two files' records read
pub const object_bytes = object_count * @sizeOf(ObjectRecord);
pub const building_bytes = building_count * @sizeOf(BuildingRecord);

/// Fills objects and buildings from the files' bytes.
pub fn load(
    objects: *[object_count]ObjectProto,
    buildings: *[building_count]BuildingProto,
    obj_file: *const [object_bytes]u8,
    bld_file: *const [building_bytes]u8,
) void {
    const obj_recs: *align(1) const [object_count]ObjectRecord = @ptrCast(obj_file);
    for (objects, obj_recs) |*o, *r| o.* = .{
        .type = r.type,
        .name = @bitCast(r.name),
        .cls = r.cls,
        .work_time = r.work_time,
        .need = r.need,
        .in = r.in,
        .batch = r.batch,
        .base_price = r.base_price,
        .no_sale = r.no_sale,
    };
    const bld_recs: *align(1) const [building_count]BuildingRecord = @ptrCast(bld_file);
    for (buildings, bld_recs) |*b, *r| b.* = .{
        .kind = r.kind,
        .name = @bitCast(r.name),
        .max_rooms = r.max_rooms +% roomsAtStart(objects, r),
        .obj_count = r.obj_count,
        .tree_objects = r.tree_objects,
        .tree_needs = r.tree_needs,
        .tree_skill = r.tree_skill,
        .tree_skill_value = r.tree_skill_value,
        .jobs = r.jobs,
        .job_wage = r.job_wage,
        .journeyman_kind = r.journeyman_kind,
        .apprentice_kind = r.apprentice_kind,
        .staff_places = @as(u16, r.staff_places[0]) + r.staff_places[1],
        .staff_wage = r.staff_wage,
        .store_cap = r.store_cap,
        .general_store_cap = r.general_store_cap,
        .store_level_max = r.store_level_max,
        .general_store_level_max = r.general_store_level_max,
        .build_days = r.build_days,
        .level = r.level,
        .max_level = r.max_level,
        .base_value = r.base_value,
    };
}

/// the tree's rooms present from the start, the objects of the kinds 2 and 6 but 0xfd, which max_rooms leaves out
fn roomsAtStart(objects: *const [object_count]ObjectProto, r: *align(1) const BuildingRecord) u8 {
    var n: u8 = 0;
    for (r.tree_objects) |u| {
        if (u == 0xffff or u & 0x8000 == 0) continue;
        const id = u & 0x7fff;
        const t = objects[id].type;
        if ((t == 2 or t == 6) and id != 0xfd) n += 1;
    }
    return n;
}

test "load: a record's fields, the rooms at the start and the staff places" {
    var obj_file: [object_bytes]u8 = @splat(0);
    var bld_file: [building_bytes]u8 = @splat(0);
    const objs: *align(1) [object_count]ObjectRecord = @ptrCast(&obj_file);
    const blds: *align(1) [building_count]BuildingRecord = @ptrCast(&bld_file);
    objs[5].type = 2;
    objs[5].work_time = 1234;
    objs[5].base_price = 300;
    objs[6].type = 6;
    objs[0xfd].type = 2;
    blds[1].max_rooms = 3;
    blds[1].tree_objects = @splat(0xffff);
    blds[1].tree_objects[0] = 0x8005;
    blds[1].tree_objects[1] = 0x0006;
    blds[1].tree_objects[2] = 0x8006;
    blds[1].tree_objects[3] = 0x80fd;
    blds[1].staff_places = .{ 4, 3 };
    blds[1].build_days = 7;
    var objects: [object_count]ObjectProto = undefined;
    var buildings: [building_count]BuildingProto = undefined;
    load(&objects, &buildings, &obj_file, &bld_file);
    try std.testing.expectEqual(@as(u32, 1234), objects[5].work_time);
    try std.testing.expectEqual(@as(i32, 300), objects[5].base_price);
    try std.testing.expectEqual(@as(u8, 5), buildings[1].max_rooms);
    try std.testing.expectEqual(@as(u16, 7), buildings[1].staff_places);
    try std.testing.expectEqual(@as(i32, 7), buildings[1].build_days);
}
