# reguildx

A port of "The Guild Gold" thats built on the decompilation project [reguild](https://github.com/guildhaus/reguild). It fixes bugs, adds improvements and provides a modern build toolchain.

## Setup

Windows only, with The Guild Gold installed. From the repository root, with the path of your install:

```bat
tools\bootstrap.cmd "C:\Program Files\GOG Galaxy\Games\The Guild Gold"
```

This installs the pinned Zig into `.toolchain/zig` and saves the game's path in `.toolchain/game-dir` (no admin
rights, nothing outside the repository; the install is only read).

## Build

```bat
.toolchain\zig\zig build                          :: zig-out/bin/reguildx.exe (its network server: docs/zig-server.md)
.toolchain\zig\zig build run -- DIRECTWINDOW      :: stage into zig-out/run and start windowed
.toolchain\zig\zig build test                     :: unit tests
.toolchain\zig\zig build netsim -- --minutes 600  :: a 2-player network game on this PC, logs compared
.toolchain\zig\zig build netsim -- --jitter 0=1 --jitter 1=2 ... :: the same, each frame 1 to 8 ticks: a frame-rate check
.toolchain\zig\zig build netsim -- --record ...   :: the same, each player's messages in netrec-p<k>.rec
.toolchain\zig\zig build netreplay -- netrec-p1.rec :: replays player 1's recording, its log compared
.toolchain\zig\zig build netsim -- --testplayer 0=tp.txt ... :: player 0 issues the commands of the script tp.txt (src/zig/testplay.zig)
```

To use another install, run the bootstrap again with its path.
