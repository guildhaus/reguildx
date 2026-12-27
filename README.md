# reguildx

A port of "The Guild Gold" thats built on the decompilation project [reguild](https://github.com/guildhaus/reguild). It fixes bugs, adds improvements and provides a modern build toolchain.

## Install a release

Download `reguildx-<version>.zip` from the [releases](https://github.com/guildhaus/reguildx/releases) and unzip it
into the folder of your The Guild Gold install (the one with GildeGold.exe), then start `reguildx.exe`. It reads
the game's data from the install and writes only into its own `reguildx` folder (its options, saves, screenshots
and logs), so GildeGold.exe keeps working as before. To uninstall, delete `reguildx.exe` and the `reguildx` folder.

The game is drawn at the display's frame rate: people, carts, animals, their animations, the camera, water, weather and
smoke move smoothly between the simulation's steps. `Interpolate=0` under `[Gfx]` in `reguildx\game.INI` draws them
at the steps instead, as the original did.

### Play over the internet

The host starts a network game as usual. Its router is asked by UPnP to forward the game's port (UDP 7531, the
`[Network] Port` of `reguildx\game.INI`) while the game runs, and the lobby shows the address the others join at,
e.g. `203.0.113.5:7531`. The others open the network game search, its direct-connect button ("Direkt verbinden"
in a German install), and type that address.

- When Windows asks whether reguildx may use the network, allow it (on private and public networks for the
  internet), or nobody can join.
- When the lobby says the router did not forward the port, forward UDP 7531 to the host's PC by hand in the
  router's settings, or allow the PC to open ports by UPnP there (a FRITZ!Box: "allow independent port sharing" for
  the device). `UPnP=0` under `[Network]` in `reguildx\game.INI` turns the asking off.
- A router whose own internet address is private (carrier-grade NAT, DS-Lite) cannot be reached from the internet
  by forwarding.
- The game runs every player's actions on all machines a moment after they are made, so that a network delay does
  not halt it. `Lookahead=` under `[Network]` in the host's `reguildx\game.INI` sets that moment in ms (112 by
  default, at least 56, in steps of 28 ms): it covers a round trip about as long, and every action waits as long.

## Setup

Windows only, with The Guild Gold installed. From the repository root, with the path of your install:

```bat
tools\bootstrap.cmd "C:\Program Files\GOG Galaxy\Games\The Guild Gold"
```

This installs the pinned Zig into `.toolchain/zig`, the pinned cdb (Microsoft's console debugger, a 44 MB download;
`-NoDebugger` skips it) into `.toolchain/cdb` and saves the game's path in `.toolchain/game-dir` (no admin rights,
nothing outside the repository; the install is only read).

## Build

```bat
.toolchain\zig\zig build                          :: zig-out/bin/reguildx.exe (docs/lockstep.md)
.toolchain\zig\zig build run -- DIRECTWINDOW      :: stage into zig-out/run and start windowed
.toolchain\zig\zig build test                     :: unit tests
.toolchain\zig\zig build dist                     :: the release zip in zig-out/dist (needs no game install)
.toolchain\zig\zig build netsim -- --minutes 600  :: a 2-player network game on this PC, logs compared
.toolchain\zig\zig build netsim -- --jitter 0=1 --jitter 1=2 ... :: the same, each frame 1 to 8 ticks: a frame-rate check
.toolchain\zig\zig build netsim -- --record ...   :: the same, each player's messages in netrec-p<k>.rec
.toolchain\zig\zig build netreplay -- netrec-p1.rec :: replays player 1's recording, its log compared
.toolchain\zig\zig build upnp -- 47531          :: forwards a UDP port by UPnP on this PC's router, lists it, removes it
.toolchain\zig\zig build netsim -- --testplayer 0=tp.txt ... :: player 0 issues the commands of the script tp.txt (src/zig/testplay.zig)
.toolchain\zig\zig build dump -- 1234 [file]        :: a full minidump of the running game with pid 1234
.toolchain\zig\zig build stacks -- reguildx-1234.dmp :: its threads' stacks and source lines by cdb (or a pid)
```

A pushed tag `v*` builds the zip on GitHub and attaches it to the tag's release (`.github/workflows/release.yml`).

To use another install, run the bootstrap again with its path.

## License

reguildx's own code is under the MIT license ([LICENSE](LICENSE)). It covers only the contributors' own work: The
Guild Gold, its data, names and all other rights in it belong to their owners, and reguildx ships none of the game's
files. Third-party code keeps its own license (SDL3 and SDL3_net: zlib, miniupnpc: BSD-3-Clause, pl_mpeg: MIT,
dr_mp3: public domain or MIT No Attribution); the release zip carries the notices they require.
