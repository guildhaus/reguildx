# A Zig server: decisions

The plan for replacing server.dll with Zig, as decided on 2026-12-22. Steps 1 to 5 are done: server.dll is the Zig
one (src/zig/server/), the only server; the C server is deleted (its code is in the history before step 5). Step 6
is next.

## Starting point

What the C server was when the plan was made. Since B3 (f87fd10b6), server.dll keeps no game state. It:

- accepts the connections
- runs the lobby (src/lb.c)
- relays the host's save
- reads the save header's clock
- steps the game clock, with a SYNC barrier, speed ticks and the day end with its master role
- holds a message group until its end
- relays every message to every connection
- traces what it drops

About 900 lines of C do real work: src/server_main.c, src/lb.c, src/srv/cm.c, src/srv/udp.c and src/srv/srv_net.c.

The game loads the server by `LoadLibraryA` and calls `Init(NETHDR *)` (main.c ~4892-4916). The server runs as one
thread inside the host's process.

The estimate is about a week including verification. The bulk is matching the wire format and the clock's timing.

## Decisions

1. **Form: first (a), then (b).**
   - (a): a Zig server.dll behind the same `Init`/`Exit` exports, so the game is unchanged.
   - (b): then link the Zig server into the game and drop `LoadLibrary`, server.def and the stage's server folder.
     This also removes two problems: `FreeLibrary` unloading the code under the running server thread, and the
     server's process-wide crash filter (`err_Init`) replacing the game's.
   - Rejected for now: a separate server process (c).
2. **A/B during the switch.** A build option (`-Dserver=zig|c`) keeps the C server buildable for comparing netsim
   runs. The C server and its `REGUILD_TARGET_server` branches are deleted once the Zig server passes a series of
   clean runs.
3. **Fix the transport bugs while porting**, not 1:1 first:
   - One failing connection drops only that connection, not the whole server.
   - Refusal replies are sent clean; the C server sends an uninitialised `G17MSG` (server_main.c ~848, ~871).
   - The speed index of `CMSYS_SPEED` is clamped at both ends; today a negative value reads outside
     `cm_SpeedTicks`.

   The receive-length bug and the 5-minute wait on a closed peer in `srv_RecvPacket` are fixed in the C server
   already, as part of the server size check.
4. **The port comes from the game.** The server takes the port the game uses (`[Network] Port`, passed in
   `NETHDR.port`). It no longer reads its own `game.ini [Config] Port`, which can disagree today.
5. **One message size table.** The Zig size table also replaces the game's `cm_MessageSize` (cm.c), so the game and
   the server cannot disagree about a message's size. The two originals disagreed on one type: the server's copy gave
   `CMMSG_CHR_SET_POS` (0x32) 0x34 bytes, the game's 0x30. No machine sends that type and its handler reads 0x20
   bytes (cm_ExChrSetPos: the head and a `CMPOSMSG`), so the game's 0x30, which a sender would use, is the table's
   (step 5). Until step 6 a test compares the Zig table with the game's function for every type
   (src/zig/server/layout_test.zig), and the server takes a message only at its type's exact size.

Open: when single player goes through the same orderer (option d, the earlier B4). That gives single player the
server's clock, which changes its behaviour. It is the larger lockstep step, and it reuses the core below.

## Step plan

1. **Frame module.** The G17MSG header (type u8, size u16, sender u8, idx i32, seq u32, next7 u32, data 0x81, at most
   0x91 bytes on the wire) and the size table in Zig. Comptime asserts, a C-compiled layout test like
   src/zig/sim/world_test.c, and a test that the table equals the C one for every type below `CMMSG_COUNT`.
2. **A pure session core**, with no sockets and no clock reads: events in, per-connection outputs. It covers:
   - connections and the hello
   - the lobby's kinds 0..6, with their quirks (a coat already taken, own-id-only changes, the host leaving)
   - the save upload and fan-out, and the header clock read through src/zig/zio.zig
   - the start flags and the ready gate
   - the SYNC barrier, ticks, speed, and the day end with its master
   - group holding
   - the relay: the sender's echo keeps `idx`, the others get `idx = -1`, and `sender` is the slot
   - drop events

   Each rule gets a unit test. The core is written so the single-player orderer (open point above) can use it.
3. **The shell.** ws2_32 externs (the pattern of tools/netsim.zig's kernel32 externs), with non-blocking
   accept/recv/send and correct partial reads. Also the UDP announce, the 15/TIMESCALE ms loop, and the
   `nettrace-server-<pid>.log` trace with the same `drops:` lines tools/netsim.zig parses. `Init`/`Exit` exports,
   where `Exit` joins the thread.
4. **Build.** A Zig server.dll target behind `-Dserver=zig|c`. Run netsim with 2 and 3 players, `--timescale` and the
   test scripts, several runs each, compared with the C server; then `--record` and netreplay.
5. **Delete the C server** (done): src/server_main.c, src/lb.c, src/srv/*, include/server_main.h, the
   `REGUILD_TARGET_server` blocks in cm.h, udp.h, err.c and mem.c, and the build's `-Dserver` option. The size
   tables agree (decision 5). The test player finds a cart by its home building wherever it is (src/testplay.c
   tp_Cart), so that the scripts' cart lines no longer depend on when a cart leaves.
6. **(b): link it into the game.** What is left:
   - main.c (~4892-4916) calls the Zig server's start and stop directly instead of `LoadLibraryA`, `GetProcAddress`
     and `FreeLibrary` on game.ini's `[Network] Server`; the server becomes part of the Zig half's object (or an
     object of its own linked into reguildx.exe), on the game's thread model.
   - dll.zig's library reference (`FreeLibraryAndExitThread`) goes; Exit's join stays.
   - src/server.def, the server artifact in build.zig, and tools/stage.zig's server.dll and server folder go.
   - The game's `cm_MessageSize` (src/cm.c) becomes frame.zig's `messageSize` (an export the C calls), and the
     table comparison in layout_test.zig with it (build.zig `gameMessageSize`).
