# world.zig: rules

## Purpose

`world.zig` is the sim's access to the game state. Every rule in Zig reads and changes the game state through it, and
only through it. It has four jobs:

1. **The vocabulary**: the ids and value sets the rest of the sim names things by.
2. **Typed, checked access**: handles and lookups.
3. **Hiding where the state lives**: today in C arrays, later in Zig. Users of `World` do not know which.
4. **The seam for tests**: the same `World` runs on the game's state or on a small test world.

Not its job:

- the rules (`apply.zig`)
- what a player wants and how it travels (`command.zig`)
- sending, slots, the local player, exports (`boundary.zig`, `sim_c.zig`)

## How it changes over time

The interface stays stable while the inside changes.

| Phase | Inside | What grows |
|---|---|---|
| 1. Now | A view of the C records: handles wrap C pointers | Accessors, one field at a time, as the rules need them |
| 2. More of the state | Still C | More records (goods, offices, events); netsum's row readers hash the `World` |
| 3. Ownership moves | Records move into Zig structs, one table at a time; C reaches them through exports | Nothing changes for `apply` and `command` |
| 4. Lockstep | `World` is the whole simulation state, apart from what is displayed | `step(world, inputs)`; the whole `World` can be hashed and saved; whatever differs between machines leaves it |

## Rules

### C stays inside

1. Only `world.zig` and `boundary.zig` import the C translation (`game_c`).
2. The public interface has no C types and no `c_int`. It hands out Zig ids, enums and handles.
3. Public doc comments do not mention C. Where the C side matters (which C function a lookup follows, which field a
   handle reads), say so in a plain `//` comment in the body.
4. A comment is only written when the interface does not already say it. No comment that repeats a name or a type.

### Ids

5. Every kind of id has its own type: an open enum, `enum(T) { _ }`, with `T` the width of the C field. The compiler
   then refuses one id where another is expected.
6. A special value of an id (no character, a free slot) is a named value of the id type (`CharId.none`), not a loose
   constant. Outward it becomes `null`: accessors return `?CharId`.

### Value sets

7. A fixed set of values (building types, character kinds) is a closed enum with English names in snake_case. Zig is
   the source of the values.
8. Only the first value has an explicit number; the rest count up. A gap in C's values is filled with a placeholder
   `unknown_<n>`, documented as unknown.
9. A private `cName()` maps each value to its C define (`null` for the placeholders). A test compares every value with
   its C constant and counts the C defines, so a missing, extra or moved value fails.

### Sizes and numbers

10. Sizes and limits come from C constants (`AI_MAX_CHARS`, `AI_MAX_BUILDINGS`), which C uses for its own arrays too.
11. Numbers are written in decimal. A marker value is written by what it is (`std.math.maxInt(u16)`), not as a magic
    number.

### Handles and access

12. A record is handed out as a handle, `struct { raw: *c.RECORD }`, with typed accessors. Accessors are added one
    field at a time, only when a rule needs the field. Every field a handle reads goes into the layout table
    (`world_test.c`).
13. Reading returns the value as stored: a save game, C memory or a message may hold anything. A value read as an enum
    goes through a checked conversion (`std.enums.fromInt`) and is `null` (or `unknown_<n>`) when it is no value of
    the set.
14. Writing takes only types that can hold valid values (`u8`, `u3`, an enum), never a raw C integer.
15. A value from outside the sim is never converted without a check. No unchecked enum cast of foreign data.
16. A lookup follows the C rule it replaces exactly (what counts as used, which match wins). A body comment names the
    C function.

### World

17. `World` owns no data. It holds slices: `World.game()` points at the game's state, `TestWorld` at arrays of a test.
18. `World.game()` is safe outside a game (no buildings before a game).
19. Tests use `TestWorld` and never touch C types outside `world.zig`.

### Checks

20. The record sizes are asserted at compile time on the game's target.
21. A test compares the sizes and field offsets with the C compiler's (`world_test.c`, compiled with the game's
    flags). An entry the test does not know fails.
22. The sim's tests run as the game's 32-bit target, so the layouts are the game's.
