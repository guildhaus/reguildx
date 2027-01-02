//! The sim's exports for the game, the root of the game's sim object (build.zig): the player's commands
//! (include/pcmd.h), issued by the interface and the scripted test player, and applied by every machine when their
//! message arrives (cm.c cm_ExSysMessage, CMSYS_PLAYER_CMD; arrive.zig). The server only relays them.

const std = @import("std");
const world = @import("world.zig");
const boundary = @import("boundary.zig");
const command = @import("command.zig");
const arrive = @import("arrive.zig");
const WatchBind = @import("cmd/watch_bind.zig");
const PatrolStep = @import("cmd/patrol_step.zig");
const Lover = @import("cmd/lover.zig");
const proto = @import("world").proto;

comptime {
    _ = @import("anim_c.zig");
}

// the sim's object holds the World's globals, which C and the game's other objects read by their names
comptime {
    @import("world").exportGlobals();
    _ = @import("save_c.zig");
}

/// The World's starts that are not zero, before anything reads it (main.c WinMain; world.h WORLD_STORAGE).
export fn world_SetStarts() callconv(.c) void {
    @import("world").setStarts();
}

/// Makes the prototypes of the files' records (f3gmt.c gm_LoadTables).
export fn proto_Load(
    obj: *const [proto.object_bytes]u8,
    bld: *const [proto.building_bytes]u8,
) callconv(.c) void {
    const the_world = @import("world");
    proto.load(the_world.obj_protos, the_world.bld_protos, obj, bld);
}

/// A panic ends in the game's crash record (include/crash.h crash_Panic): the default ends with exit code 3 and
/// leaves none.
pub const panic = if (@import("builtin").is_test)
    std.debug.FullPanic(std.debug.defaultPanic)
else
    std.debug.FullPanic(crashPanic);

fn crashPanic(msg: []const u8, _: ?usize) noreturn {
    crash_Panic(msg.ptr, @intCast(@min(msg.len, 0xffff)));
    unreachable;
}
extern fn crash_Panic(msg: [*]const u8, len: c_uint) callconv(.c) noreturn;

export fn pcmd_SetLabour(bld: ?*boundary.CBuilding, wage: c_int, treatment: c_int) callconv(.c) c_int {
    const b: world.Building = .{ .raw = bld orelse return -1 };
    const id = @backingInt(b.id());
    boundary.trace("pcmd: issue labour building %d wage %d treatment %d", @as(c_int, id), wage, treatment);
    return issue(.{ .labour = .{
        .building = b.id(),
        .wage = requested(world.Wage, wage),
        .treatment = requested(world.Treatment, treatment),
    } });
}

export fn pcmd_RenameBuilding(bld: ?*boundary.CBuilding, name: [*:0]const u8) callconv(.c) c_int {
    const b: world.Building = .{ .raw = bld orelse return -1 };
    const id = @backingInt(b.id());
    boundary.trace("pcmd: issue rename building %d name \"%s\"", @as(c_int, id), name);
    const n = world.BuildingName.fromBytes(std.mem.span(name)) orelse {
        boundary.trace("pcmd: rename building %d not issued: not a building name", @as(c_int, id));
        return -1;
    };
    return issue(.{ .rename_building = .{ .building = b.id(), .name = n } });
}

export fn pcmd_ChooseCrest(crest: c_int) callconv(.c) c_int {
    boundary.trace("pcmd: issue crest %d", crest);
    const v = world.Crest.fromPicture(crest) orelse {
        boundary.trace("pcmd: crest %d not issued: not a crest", crest);
        return -1;
    };
    return issue(.{ .choose_crest = .{ .crest = v } });
}

export fn pcmd_SetBankFees(bld: ?*boundary.CBuilding, messenger_fee: c_int, exchange_fee: c_int) callconv(.c) c_int {
    const b: world.Building = .{ .raw = bld orelse return -1 };
    const id = @backingInt(b.id());
    boundary.trace("pcmd: issue bank fees building %d messenger fee %d exchange fee %d", @as(c_int, id), messenger_fee, exchange_fee);
    return issue(.{ .bank_fees = .{
        .building = b.id(),
        .messenger_fee = world.BankFee.clamp(messenger_fee),
        .exchange_fee = world.BankFee.clamp(exchange_fee),
    } });
}

export fn pcmd_SetBankInterest(bld: ?*boundary.CBuilding, interest: c_int) callconv(.c) c_int {
    const b: world.Building = .{ .raw = bld orelse return -1 };
    const id = @backingInt(b.id());
    boundary.trace("pcmd: issue bank interest building %d interest %d", @as(c_int, id), interest);
    return issue(.{ .bank_interest = .{
        .building = b.id(),
        .interest = world.BankInterest.clamp(interest),
    } });
}

export fn pcmd_SetCartEscort(cart: ?*boundary.CObject, escort: c_int) callconv(.c) c_int {
    const o: world.Object = .{ .raw = cart orelse return -1 };
    const id = @backingInt(o.id());
    boundary.trace("pcmd: issue cart escort object %d escort %d", @as(c_int, id), escort);
    const v = world.CartEscort.fromInt(escort) orelse {
        boundary.trace("pcmd: cart escort object %d not issued: not an escort kind", @as(c_int, id));
        return -1;
    };
    return issue(.{ .cart_escort = .{ .object = o.id(), .escort = v } });
}

export fn pcmd_SetCartPatrolLevel(cart: ?*boundary.CObject, level: c_int) callconv(.c) c_int {
    const o: world.Object = .{ .raw = cart orelse return -1 };
    const id = @backingInt(o.id());
    boundary.trace("pcmd: issue cart patrol level object %d level %d", @as(c_int, id), level);
    const v = world.CartPatrolLevel.fromInt(level) orelse {
        boundary.trace("pcmd: cart patrol level object %d not issued: not a patrol level", @as(c_int, id));
        return -1;
    };
    return issue(.{ .cart_patrol_level = .{ .object = o.id(), .level = v } });
}

export fn pcmd_SetCartPatrolOn(cart: ?*boundary.CObject, on: c_int) callconv(.c) c_int {
    const o: world.Object = .{ .raw = cart orelse return -1 };
    const id = @backingInt(o.id());
    boundary.trace("pcmd: issue cart patrol on object %d on %d", @as(c_int, id), on);
    const v = std.enums.fromInt(world.CartPatrol, on) orelse {
        boundary.trace("pcmd: cart patrol on object %d not issued: neither off nor on", @as(c_int, id));
        return -1;
    };
    return issue(.{ .cart_patrol_on = .{ .object = o.id(), .patrol = v } });
}

export fn pcmd_SetGoodsReserve(goods: ?*boundary.CObject, reserve: c_int) callconv(.c) c_int {
    const o: world.Object = .{ .raw = goods orelse return -1 };
    const id = @backingInt(o.id());
    boundary.trace("pcmd: issue goods reserve object %d reserve %d", @as(c_int, id), reserve);
    const v = world.GoodsReserve.fromInt(reserve) orelse {
        boundary.trace("pcmd: goods reserve object %d not issued: not a reserve", @as(c_int, id));
        return -1;
    };
    return issue(.{ .goods_reserve = .{ .object = o.id(), .reserve = v } });
}

export fn pcmd_SetWorkOrder(bld: ?*boundary.CBuilding, order: c_int, on: c_int) callconv(.c) c_int {
    const b: world.Building = .{ .raw = bld orelse return -1 };
    const id = @backingInt(b.id());
    boundary.trace("pcmd: issue work order building %d order %d on %d", @as(c_int, id), order, on);
    const o = std.enums.fromInt(world.WorkOrder, order) orelse {
        boundary.trace("pcmd: work order building %d not issued: not an order flag", @as(c_int, id));
        return -1;
    };
    const v = std.math.cast(u1, on) orelse {
        boundary.trace("pcmd: work order building %d not issued: neither cleared nor set", @as(c_int, id));
        return -1;
    };
    return issue(.{ .work_order = .{ .building = b.id(), .order = o, .on = v != 0 } });
}

export fn pcmd_ChangeProfession(group: c_int) callconv(.c) c_int {
    boundary.trace("pcmd: issue profession group %d", group);
    const v = world.Profession.fromInt(group) orelse {
        boundary.trace("pcmd: profession group %d not issued: not a profession", group);
        return -1;
    };
    return issue(.{ .change_profession = .{ .profession = v } });
}

export fn pcmd_SetBankStock(bld: ?*boundary.CBuilding, stock: c_int) callconv(.c) c_int {
    const b: world.Building = .{ .raw = bld orelse return -1 };
    const id = @backingInt(b.id());
    boundary.trace("pcmd: issue bank stock building %d stock %d", @as(c_int, id), stock);
    const v = world.Money.fromInt(stock) orelse {
        boundary.trace("pcmd: bank stock building %d not issued: not an amount of money", @as(c_int, id));
        return -1;
    };
    return issue(.{ .bank_stock = .{ .building = b.id(), .stock = v } });
}

export fn pcmd_SetCellarMoney(room: ?*boundary.CObject, money: c_int) callconv(.c) c_int {
    const o: world.Object = .{ .raw = room orelse return -1 };
    const id = @backingInt(o.id());
    boundary.trace("pcmd: issue cellar money object %d money %d", @as(c_int, id), money);
    const v = world.Money.fromInt(money) orelse {
        boundary.trace("pcmd: cellar money object %d not issued: not an amount of money", @as(c_int, id));
        return -1;
    };
    return issue(.{ .cellar_money = .{ .room = o.id(), .money = v } });
}

export fn pcmd_SetFeastMenu(salon: ?*boundary.CObject, menu: c_int, music: c_int) callconv(.c) c_int {
    const o: world.Object = .{ .raw = salon orelse return -1 };
    const id = @backingInt(o.id());
    boundary.trace("pcmd: issue feast menu object %d menu %d music %d", @as(c_int, id), menu, music);
    const m = feastPick(menu) orelse {
        boundary.trace("pcmd: feast menu object %d not issued: not a menu", @as(c_int, id));
        return -1;
    };
    const s = feastPick(music) orelse {
        boundary.trace("pcmd: feast menu object %d not issued: not musicians", @as(c_int, id));
        return -1;
    };
    if (m == null and s == null) {
        boundary.trace("pcmd: feast menu object %d not issued: nothing picked", @as(c_int, id));
        return -1;
    }
    return issue(.{ .feast_menu = .{ .room = o.id(), .menu = m, .music = s } });
}

/// below 0: kept (the inner null); null: no pick
fn feastPick(v: c_int) ??world.FeastPick {
    if (v < 0) return @as(?world.FeastPick, null);
    const p = world.FeastPick.fromInt(v) orelse return null;
    return p;
}

export fn pcmd_SetMasterBudget(bld: ?*boundary.CBuilding, budget: c_int) callconv(.c) c_int {
    const b: world.Building = .{ .raw = bld orelse return -1 };
    boundary.trace("pcmd: issue master budget building %d budget %d", @as(c_int, @backingInt(b.id())), budget);
    return issue(.{ .master_budget = .{ .building = b.id(), .budget = world.MasterBudget.clamp(budget) } });
}

export fn pcmd_SetProductionSetting(
    bld: ?*boundary.CBuilding,
    view: ?*const boundary.CSetting,
    factor: c_int,
) callconv(.c) c_int {
    const b: world.Building = .{ .raw = bld orelse return -1 };
    const v = view orelse return -1;
    const id: c_int = @backingInt(b.id());
    boundary.trace("pcmd: issue production setting building %d next %d factor %d", id, @as(c_int, v.rotate), factor);
    var weights: world.SettingWeights = undefined;
    var locks: world.SettingLocks = .empty;
    for (&weights, v.slots, 0..) |*x, slot, i| {
        x.* = .clamp(slot.weight);
        locks.setValue(i, slot.lock != 0);
    }
    const rotate = world.SettingSlot.fromInt(v.rotate) orelse {
        boundary.trace("pcmd: production setting building %d not issued: no place", id);
        return -1;
    };
    return issue(.{ .production_setting = .{
        .building = b.id(),
        .weights = weights,
        .locks = locks,
        .rotate = rotate,
        .factor = if (factor < 0) null else world.SettingFactor.clamp(factor),
    } });
}

export fn pcmd_TownBuyout(bld: ?*boundary.CBuilding) callconv(.c) c_int {
    const b: world.Building = .{ .raw = bld orelse return -1 };
    boundary.trace("pcmd: issue town buyout building %d", @as(c_int, @backingInt(b.id())));
    return issue(.{ .town_buyout = .{ .building = b.id() } });
}

export fn pcmd_BindWatch(watch: ?*boundary.CEvent, attack: c_int, attacker: c_int) callconv(.c) c_int {
    const e: world.Event = .{ .raw = watch orelse return -1 };
    const id = @backingInt(e.id());
    boundary.trace("pcmd: issue watch bind watch %d attack %d attacker %d", @as(c_int, id), attack, attacker);
    if (attack < 0) {
        boundary.trace("pcmd: watch bind watch %d not issued: no attack", @as(c_int, id));
        return -1;
    }
    return issue(.{ .watch_bind = .{
        .watch = e.id(),
        .attack = @fromBackingInt(attack),
        .attacker = @fromBackingInt(@as(u32, @bitCast(attacker))),
    } });
}

export fn pcmd_PatrolStep(
    watch: ?*boundary.CEvent,
    set: c_int,
    stage: c_int,
    end_from_end: c_int,
    end_minutes: c_int,
    end_seconds: c_int,
    step: c_int,
    round: c_int,
    drop: c_int,
    way: ?[*]const c_int,
) callconv(.c) c_int {
    const e: world.Event = .{ .raw = watch orelse return -1 };
    const id: c_int = @backingInt(e.id());
    boundary.trace(
        "pcmd: issue patrol step watch %d set 0x%x stage %d end %d+%d:%d step %d round %d drop 0x%x",
        id,
        set,
        stage,
        end_from_end,
        end_minutes,
        end_seconds,
        step,
        round,
        drop,
    );
    const scalars = [_]i32{ set, stage, end_from_end, end_minutes, end_seconds, step, round, drop };
    const f = patrolStepOf(e, scalars, way) orelse {
        boundary.trace("pcmd: patrol step watch %d not issued: a value out of its range", id);
        return -1;
    };
    return issue(.{ .patrol_step = f });
}

/// pcmd_PatrolStep's step for a watch of a shared kind, whose run every machine makes at one point (docs/simulation.md,
/// seam C): applied in place by the command's rule. 0: applied, -1: refused or a value out of its range, nothing
/// changed.
export fn sim_PatrolStepHere(
    watch: ?*boundary.CEvent,
    set: c_int,
    stage: c_int,
    end_from_end: c_int,
    end_minutes: c_int,
    end_seconds: c_int,
    step: c_int,
    round: c_int,
    drop: c_int,
    way: ?[*]const c_int,
) callconv(.c) c_int {
    const e: world.Event = .{ .raw = watch orelse return -1 };
    const id: c_int = @backingInt(e.id());
    const scalars = [_]i32{ set, stage, end_from_end, end_minutes, end_seconds, step, round, drop };
    const f = patrolStepOf(e, scalars, way) orelse {
        boundary.trace("pcmd: patrol step here watch %d: a value out of its range", id);
        return -1;
    };
    const w = world.World.game();
    const effect = f.stepHere(&w) catch |err| {
        boundary.trace("pcmd: patrol step here watch %d refused: %s", id, @errorName(err).ptr);
        return -1;
    };
    var buf: [512]u8 = undefined;
    var out: std.Io.Writer = .fixed(buf[0 .. buf.len - 1]);
    f.writeHere(effect, &out) catch {};
    buf[out.end] = 0;
    boundary.trace("%s", &buf);
    return 0;
}

/// The step of the C caller's words (pcmd.h pcmd_PatrolStep's after the watch), computed from the watch's patrolWait
/// now; null: a value out of its range.
fn patrolStepOf(e: world.Event, scalars: [8]i32, way: ?[*]const c_int) ?PatrolStep {
    var values: PatrolStep.Values = @splat(0);
    comptime std.debug.assert(scalars.len + world.patrol_way == values.len);
    @memcpy(values[0..scalars.len], &scalars);
    const way_set: world.PatrolSet = .{ .way = true };
    if (scalars[0] & @as(u6, @bitCast(way_set)) != 0) {
        const w = way orelse return null;
        @memcpy(values[scalars.len..], w[0..world.patrol_way]);
    }
    return PatrolStep.fromValues(e.id(), e.patrolWait(), values) catch null;
}

export fn pcmd_JobMove(worker: ?*boundary.CChar, job: ?*boundary.CEvent) callconv(.c) c_int {
    const q: world.Person = .{ .raw = worker orelse return -1 };
    const e: ?world.Event = if (job) |j| .{ .raw = j } else null;
    const job_id: c_int = if (e) |x| @backingInt(x.id()) else @FieldType(command.Command, "job_move").no_job;
    boundary.trace("pcmd: issue job move worker %u job %d", @as(c_uint, @backingInt(q.netId())), job_id);
    return issue(.{ .job_move = .{ .worker = q.netId(), .job = if (e) |x| x.id() else null } });
}

export fn pcmd_HireWorker(bld: ?*boundary.CBuilding, row: c_int, target: c_int, staff: c_int) callconv(.c) c_int {
    const b: world.Building = .{ .raw = bld orelse return -1 };
    const id: c_int = @backingInt(b.id());
    boundary.trace("pcmd: issue hire worker building %d row %d target %d staff %d", id, row, target, staff);
    const r = world.HireRow.fromInt(row) orelse {
        boundary.trace("pcmd: hire worker building %d not issued: no applicant row", id);
        return -1;
    };
    const k = std.enums.fromInt(world.HireStaff, staff) orelse {
        boundary.trace("pcmd: hire worker building %d not issued: no staff of a book", id);
        return -1;
    };
    const no_target = @FieldType(command.Command, "hire_worker").no_target;
    if (target < no_target) {
        boundary.trace("pcmd: hire worker building %d not issued: no object", id);
        return -1;
    }
    return issue(.{ .hire_worker = .{
        .building = b.id(),
        .row = r,
        .target = if (target == no_target) null else @fromBackingInt(target),
        .staff = k,
    } });
}

export fn pcmd_OrderStore(bld: ?*boundary.CBuilding, store: ?*boundary.CObject, order: c_int) callconv(.c) c_int {
    const b: world.Building = .{ .raw = bld orelse return -1 };
    const o: world.Object = .{ .raw = store orelse return -1 };
    const id: c_int = @backingInt(b.id());
    boundary.trace("pcmd: issue store order building %d store %d order %d", id, @as(c_int, @backingInt(o.id())), order);
    const v = std.enums.fromInt(world.StoreOrder, order) orelse {
        boundary.trace("pcmd: store order building %d not issued: no order of the store window", id);
        return -1;
    };
    return issue(.{ .store_order = .{ .building = b.id(), .store = o.id(), .order = v } });
}

export fn pcmd_EndRansoms(bld: ?*boundary.CBuilding) callconv(.c) c_int {
    const b: world.Building = .{ .raw = bld orelse return -1 };
    boundary.trace("pcmd: issue ransom end guild %d", @as(c_int, @backingInt(b.id())));
    return issue(.{ .ransom_end = .{ .guild = b.id() } });
}

export fn pcmd_EscapeHostage(bld: ?*boundary.CBuilding) callconv(.c) c_int {
    const b: world.Building = .{ .raw = bld orelse return -1 };
    boundary.trace("pcmd: issue hostage escape guild %d", @as(c_int, @backingInt(b.id())));
    return issue(.{ .hostage_escape = .{ .guild = b.id() } });
}

export fn pcmd_FightFire(bld: ?*boundary.CBuilding, cost: c_int) callconv(.c) c_int {
    const b: world.Building = .{ .raw = bld orelse return -1 };
    const id: c_int = @backingInt(b.id());
    boundary.trace("pcmd: issue fire fight building %d cost %d", id, cost);
    const FireFight = @FieldType(command.Command, "fire_fight");
    const effort = std.enums.fromInt(FireFight.Effort, cost) orelse {
        boundary.trace("pcmd: fire fight building %d not issued: no offer of the window", id);
        return -1;
    };
    return issue(.{ .fire_fight = .{ .building = b.id(), .effort = effort } });
}

export fn pcmd_BookSpending(kind: c_int, amount: c_int) callconv(.c) c_int {
    boundary.trace("pcmd: issue round spending kind %d amount %d", kind, amount);
    const k = std.enums.fromInt(world.Spending, kind) orelse {
        boundary.trace("pcmd: round spending kind %d not issued: not a spending line", kind);
        return -1;
    };
    const v = world.Spent.fromInt(amount) orelse {
        boundary.trace("pcmd: round spending kind %d not issued: not above 0", kind);
        return -1;
    };
    return issue(.{ .round_spending = .{ .line = k, .amount = v } });
}

export fn pcmd_EventAnswer(event: ?*boundary.CEvent, stage: c_int, answer: c_int) callconv(.c) c_int {
    const e: world.Event = .{ .raw = event orelse return -1 };
    const id: c_int = @backingInt(e.id());
    boundary.trace("pcmd: issue event answer event %d stage %d answer %d", id, stage, answer);
    const a = std.enums.fromInt(world.Answer, answer) orelse {
        boundary.trace("pcmd: event answer event %d not issued: no answer", id);
        return -1;
    };
    return issue(.{ .event_answer = .{ .event = e.id(), .stage = stage, .answer = a } });
}

export fn pcmd_CourtshipGift(event: ?*boundary.CEvent, gift: c_int) callconv(.c) c_int {
    const e: world.Event = .{ .raw = event orelse return -1 };
    const id: c_int = @backingInt(e.id());
    boundary.trace("pcmd: issue courtship gift event %d gift %d", id, gift);
    const g: ?world.PairGift = if (gift < 0) null else world.PairGift.fromInt(gift) orelse {
        boundary.trace("pcmd: courtship gift event %d not issued: no gift", id);
        return -1;
    };
    return issue(.{ .courtship_gift = .{ .event = e.id(), .gift = g } });
}

export fn pcmd_LoverEnd(event: ?*boundary.CEvent) callconv(.c) c_int {
    return issueLover(event, .end);
}

export fn pcmd_LoverAffair(event: ?*boundary.CEvent) callconv(.c) c_int {
    return issueLover(event, .affair);
}

fn issueLover(event: ?*boundary.CEvent, action: Lover.Action) c_int {
    const e: world.Event = .{ .raw = event orelse return -1 };
    boundary.trace("pcmd: issue lover event %d %s", @as(c_int, @backingInt(e.id())), @tagName(action).ptr);
    return issue(.{ .lover = .{ .event = e.id(), .action = action } });
}

export fn pcmd_TestLevel(level: c_int) callconv(.c) c_int {
    boundary.trace("pcmd: issue test setup level %d", level);
    const v = world.TitleLevel.fromInt(level) orelse {
        boundary.trace("pcmd: test setup level %d not issued: not a title level", level);
        return -1;
    };
    return issue(.{ .test_setup = .{ .setup = .{ .level = v } } });
}

export fn pcmd_TestActionPoints(points: c_int) callconv(.c) c_int {
    boundary.trace("pcmd: issue test setup action points %d", points);
    return issue(.{ .test_setup = .{ .setup = .{ .action_points = .clamp(points) } } });
}

export fn pcmd_TestSpouse(partner: ?*boundary.CChar) callconv(.c) c_int {
    const q: world.Person = .{ .raw = partner orelse return -1 };
    boundary.trace("pcmd: issue test setup spouse %u", @as(c_uint, @backingInt(q.netId())));
    return issue(.{ .test_setup = .{ .setup = .{ .spouse = q.netId() } } });
}

export fn pcmd_TestSickness() callconv(.c) c_int {
    boundary.trace("pcmd: issue test setup sickness");
    return issue(.{ .test_setup = .{ .setup = .sickness } });
}

export fn pcmd_TestOffice(kind: c_int) callconv(.c) c_int {
    boundary.trace("pcmd: issue test setup office %d", kind);
    const v = world.OfficeKind.fromInt(kind) orelse {
        boundary.trace("pcmd: test setup office %d not issued: not an office kind", kind);
        return -1;
    };
    return issue(.{ .test_setup = .{ .setup = .{ .office = v } } });
}

export fn pcmd_TestHomeRoom(room: c_int) callconv(.c) c_int {
    boundary.trace("pcmd: issue test setup home room %d", room);
    const v = std.math.cast(u16, room) orelse 0;
    const r = std.enums.fromInt(world.HomeRoom, v) orelse {
        boundary.trace("pcmd: test setup home room %d not issued: not a room of a home", room);
        return -1;
    };
    return issue(.{ .test_setup = .{ .setup = .{ .home_room = r } } });
}

export fn pcmd_TestBuildingCondition(bld: ?*boundary.CBuilding, condition: c_int) callconv(.c) c_int {
    const b: world.Building = .{ .raw = bld orelse return -1 };
    boundary.trace("pcmd: issue test setup building %d condition %d", @as(c_int, @backingInt(b.id())), condition);
    const v = world.BuildingCondition.fromInt(condition) orelse {
        boundary.trace("pcmd: test setup building condition %d not issued: not a building's condition", condition);
        return -1;
    };
    return issue(.{ .test_setup = .{ .setup = .{ .building_condition = .{ .building = b.id(), .condition = v } } } });
}

export fn pcmd_TestPiece(bld: ?*boundary.CBuilding, piece: c_int) callconv(.c) c_int {
    const b: world.Building = .{ .raw = bld orelse return -1 };
    boundary.trace("pcmd: issue test setup building %d piece %d", @as(c_int, @backingInt(b.id())), piece);
    const v = std.math.cast(u16, piece) orelse 0;
    const p = std.enums.fromInt(world.BuildingPiece, v) orelse {
        boundary.trace("pcmd: test setup piece %d not issued: not an upgrade's piece", piece);
        return -1;
    };
    return issue(.{ .test_setup = .{ .setup = .{ .piece = .{ .building = b.id(), .piece = p } } } });
}

export fn pcmd_TestHistory(cmd: c_int) callconv(.c) c_int {
    boundary.trace("pcmd: issue test setup history command %d", cmd);
    const v = std.math.cast(u8, cmd) orelse 0;
    const k = std.enums.fromInt(world.HistoryCommand, v) orelse {
        boundary.trace("pcmd: test setup history command %d not issued: not one the setup runs", cmd);
        return -1;
    };
    return issue(.{ .test_setup = .{ .setup = .{ .history = k } } });
}

export fn pcmd_TestPeace() callconv(.c) c_int {
    boundary.trace("pcmd: issue test setup peace");
    return issue(.{ .test_setup = .{ .setup = .peace } });
}

export fn pcmd_TestMoney(amount: c_int) callconv(.c) c_int {
    const v = world.Money.fromInt(amount) orelse return -1;
    boundary.trace("pcmd: issue test setup money %d", amount);
    return issue(.{ .test_setup = .{ .setup = .{ .money = v } } });
}

export fn pcmd_TestStoreSlots(store: ?*boundary.CObject, level: c_int) callconv(.c) c_int {
    const o: world.Object = .{ .raw = store orelse return -1 };
    const id: c_int = @backingInt(o.id());
    boundary.trace("pcmd: issue test setup store slots store %d level %d", id, level);
    const v = std.math.cast(u8, level) orelse {
        boundary.trace("pcmd: test setup store slots store %d not issued: no level", id);
        return -1;
    };
    return issue(.{ .test_setup = .{ .setup = .{ .store_slots = .{ .store = o.id(), .level = v } } } });
}

export fn pcmd_TestHostage(guild: ?*boundary.CBuilding, rounds: c_int) callconv(.c) c_int {
    const b: world.Building = .{ .raw = guild orelse return -1 };
    const id: c_int = @backingInt(b.id());
    boundary.trace("pcmd: issue test setup hostage guild %d rounds %d", id, rounds);
    const v = std.math.cast(u8, rounds) orelse {
        boundary.trace("pcmd: test setup hostage guild %d not issued: no rounds", id);
        return -1;
    };
    return issue(.{ .test_setup = .{ .setup = .{ .hostage = .{ .guild = b.id(), .rounds = v } } } });
}

export fn pcmd_TestFire(bld: ?*boundary.CBuilding, duration: c_int) callconv(.c) c_int {
    const b: world.Building = .{ .raw = bld orelse return -1 };
    const id: c_int = @backingInt(b.id());
    boundary.trace("pcmd: issue test setup fire building %d duration %d", id, duration);
    const v = std.math.cast(u8, duration) orelse {
        boundary.trace("pcmd: test setup fire building %d not issued: no burning time", id);
        return -1;
    };
    return issue(.{ .test_setup = .{ .setup = .{ .fire = .{ .building = b.id(), .duration = v } } } });
}

export fn pcmd_TestSkills(points: c_int) callconv(.c) c_int {
    boundary.trace("pcmd: issue test setup skills %d", points);
    const v = std.math.cast(u8, points) orelse {
        boundary.trace("pcmd: test setup skills %d not issued: no stored skill", points);
        return -1;
    };
    return issue(.{ .test_setup = .{ .setup = .{ .skills = v } } });
}

export fn pcmd_TestMission(@"type": c_int) callconv(.c) c_int {
    boundary.trace("pcmd: issue test setup mission %d", @"type");
    const t = std.math.cast(u8, @"type") orelse {
        boundary.trace("pcmd: test setup mission %d not issued: no mission type", @"type");
        return -1;
    };
    return issue(.{ .test_setup = .{ .setup = .{ .mission = @fromBackingInt(t) } } });
}

export fn pcmd_MissionEnd(choice: c_int, @"type": c_int) callconv(.c) c_int {
    boundary.trace("pcmd: issue mission end %d type %d", choice, @"type");
    const ch = std.enums.fromInt(world.MissionEnd, choice) orelse {
        boundary.trace("pcmd: mission end %d not issued: no choice", choice);
        return -1;
    };
    const drawn = world.mission_type_drawn;
    if (@"type" != drawn and ch != .next) {
        boundary.trace("pcmd: mission end %d type %d not issued: a type without a next mission", choice, @"type");
        return -1;
    }
    const t = std.math.cast(u8, @"type") orelse {
        boundary.trace("pcmd: mission end %d type %d not issued: no mission type", choice, @"type");
        return -1;
    };
    return issue(.{ .mission_end = .{ .choice = ch, .next = if (t == drawn) null else @fromBackingInt(t) } });
}

/// World.moveMoney for C that every machine runs alike, in place of the money move (message 0xf) the original sent
/// from there (docs/simulation.md, seam B): from the building's objects to the inventory of the character `to` (an
/// index of ai_Chars). 0: moved, -1: refused, nothing changed.
export fn sim_MoveBuildingMoney(bld: ?*boundary.CBuilding, to: c_int, amount: c_int) callconv(.c) c_int {
    const w = world.World.game();
    const payer: world.MoneyHolder = .{ .building = .{ .raw = bld orelse return -1 } };
    const at = std.math.cast(u16, to) orelse return -1;
    const payee = w.inventory(@fromBackingInt(at)) orelse return -1;
    const n = world.Money.fromInt(amount) orelse return -1;
    w.moveMoney(payer, payee, n) catch return -1;
    return 0;
}

/// watch_bind's rule for an attack, a shared kind, which every machine runs at one point (docs/simulation.md, seam C):
/// the watch bound in place, as the command's arrival binds it. 0: bound, -1: refused, nothing changed.
export fn sim_BindWatchHere(watch: ?*boundary.CEvent, attack: c_int, attacker: c_int) callconv(.c) c_int {
    const e: world.Event = .{ .raw = watch orelse return -1 };
    if (attack < 0) return -1;
    const f: WatchBind = .{
        .watch = e.id(),
        .attack = @fromBackingInt(attack),
        .attacker = @fromBackingInt(@as(u32, @bitCast(attacker))),
    };
    const w = world.World.game();
    const id: c_int = @backingInt(f.watch);
    _ = f.bindHere(&w) catch |err| {
        boundary.trace("pcmd: watch bind here watch %d attack %d refused: %s", id, attack, @errorName(err).ptr);
        return -1;
    };
    boundary.trace("pcmd: watch bind here watch %d attack %d", id, attack);
    return 0;
}

/// Sends the command as this machine's player's: the send slot, -1 before a game.
fn issue(c: command.Command) c_int {
    const me = boundary.localPlayer() orelse return -1;
    return boundary.sendCommand(&command.encode(.{ .issuer = me.netId(), .command = c }));
}

/// below 0: unchanged; the rest taken into the range
fn requested(comptime T: type, v: c_int) ?T {
    return if (v < 0) null else T.clamp(v);
}

/// The handler of CMSYS_PLAYER_CMD (cm.c cm_ExSysMessage).
export fn pcmd_Arrived(msg: *const boundary.CSysMessage) callconv(.c) c_int {
    return arrive.arrived(msg);
}
