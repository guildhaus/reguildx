//! The town markets: per town slot, and one more, the town's inhabitants at the date and a record of each goods the
//! market knows, with its demand, stock and price (src/f3gmt.c gm_UpdateMarket, gm_SyncMarket).

/// one per town slot and one more
pub const count = 5;
/// the goods records of a market, as many as the template's (gm_DefaultStock)
pub const goods_count = 0x55;

/// A production group of a goods: one of its buildings adds to the town's stock (gm_GoodsStock).
pub const StockGroup = extern struct {
    pub const c_name = "GMSTOCKGROUP";

    /// the building group (gm_BuildQuery(1, 5, group)), 0 none
    group: u8,
    /// the amount one building of the group adds
    factor: f32,
};

/// A market's record of one goods; the goods record message (cm_SendGoodsRecord) carries it whole.
pub const Stock = extern struct {
    pub const c_name = "GMSTOCK";

    /// the goods prototype, 0 an unused record
    item: u16,
    /// 1 while the market trades the goods: the home town's while one of its buildings holds the goods in its store
    /// or needs it, another town's while its offer counter is up to 0x80; the market supervisor trades only these
    traded: i32,
    /// the demand per unit of the rating (town 0) or of the market's inhabitants (gm_GoodsDemand)
    rate: f32,
    v00c: i32,
    /// the goods made and the goods used, cleared every day
    daily: [2]i32,
    pad18: [8]u8,
    /// the amount the market wants (gm_GoodsDemand)
    demand: f32,
    /// the demand of the day: the price follows current_demand / demand (gm_StockPrice), a raw material's stock too
    current_demand: f32,
    /// another town's offer counter: up to 0x80 the goods are offered (gm_SyncMarket)
    offer: u8,
    /// the fraction of a unit of the demand the market supervisor carries to its next run
    demand_carry: f32,
    /// the default stock, which the towns but the home town keep (gm_UpdateMarket)
    base_stock: i32,
    stock: i32,
    price: f32,
    /// the market object's prototype that holds the goods
    market_kind: u16,
    /// the goods' production groups; with a first one the stock is the demand (gm_UpdateMarket)
    groups: [4]StockGroup,
    pad60: [0x20]u8,
};

pub const Market = extern struct {
    pub const c_name = "GMMARKET";

    /// the town's inhabitants at the date, interpolated from its yearly table and scaled by inhabitants_factor
    inhabitants: i32,
    /// permille
    inhabitants_factor: i32,
    /// the town's splendour at the date, as the inhabitants
    splendour: i32,
    /// permille
    splendour_factor: i32,
    goods: [goods_count]Stock,
};
