//! The region's towns: slot 0 the home town (ai_TownSlot), 1 .. 3 the others of the market hall's map, as the city
//! file gives them at a game's setup (src/f3init.c init_LoadCityINI). Their yearly inhabitants are Assets beside them
//! (f3gmt.c gm_TownInhabitants).

pub const count = 4;

pub const Town = extern struct {
    pub const c_name = "GMTOWN";

    /// the city file's "Stadtname"; empty: no town in the slot
    name: [0x20]c_char,
    /// the name the datelines and the news print, the home town's from the texts (ls.c ls_ReadCityTowns)
    town_name: [0x20]c_char,
    /// its place on the region's map, which the distances between the towns measure (gm_MapDistance)
    map_x: i32,
    map_y: i32,
    /// the players a game in it takes, signed (init_SetupNewGame)
    max_players: i8,
    /// the good the town's money is counted in
    money_good: u16,
    /// per season, percent
    rain_chance: [4]i32,
    snow_chance: [4]i32,
    /// the goods of its Kontor's import and export stores, object prototypes, 0 none (init_StockMarketStalls)
    imports: [16]u16,
    exports: [16]u16,
    /// where the town lies on the town map's bitmap: its scene cells are drawn around it (lc.c ai_BuildTownMap)
    map_offset_x: i32,
    map_offset_y: i32,
};
