# reguildx

A port of "The Guild Gold" German Edition thats built on the decompilation project [reguild](https://github.com/guildhaus/reguild). It fixes bugs, adds improvements and provides a modern build toolchain.

## Setup

Windows only, with The Guild Gold German Edition installed. From the repository root, with the path of your install:

```bat
tools\bootstrap.cmd "C:\Program Files\GOG Galaxy\Games\The Guild Gold"
```

This installs the complete toolchain into `.toolchain` and saves the game's path in `.toolchain/game-dir` (no admin rights,
nothing outside the repository; the install is only read).

To use another install, run the bootstrap again with its path.

## Build

```bat
.toolchain\zig\zig build                          :: zig-out/bin/reguildx.exe (docs/lockstep.md)
.toolchain\zig\zig build run                      :: stage into zig-out/run and start
.toolchain\zig\zig build test                     :: unit tests
.toolchain\zig\zig build dist                     :: the release zip in zig-out/dist (needs no game install)
.toolchain\zig\zig build netsim -- --minutes 600  :: a 2-player network game on this PC, logs compared
.toolchain\zig\zig build netsim -- --jitter 0=1 --jitter 1=2 ... :: the same, each frame 1 to 8 ticks: a frame-rate check
.toolchain\zig\zig build netsim -- --ini 1=Gfx.details=0 ... :: the same, player 1's options file with that value
.toolchain\zig\zig build netsim -- --record ...   :: the same, each player's messages in netrec-p<k>.rec
.toolchain\zig\zig build netreplay -- netrec-p1.rec :: replays player 1's recording, its log compared
.toolchain\zig\zig build netbisect                  :: a recorded desync's first differing step and field
.toolchain\zig\zig build upnp -- 47531          :: forwards a UDP port by UPnP on this PC's router, lists it, removes it
.toolchain\zig\zig build netsim -- --testplayer 0=tp.txt ... :: player 0 issues the commands of the script tp.txt (src/zig/testplay.zig)
.toolchain\zig\zig build netsim -- --desync-state 1=30 ... :: a real desync at player 1's 30th minute
.toolchain\zig\zig build netsim -- --desync-state 1=30 --resync ... :: the same, then the host resyncs the games
.toolchain\zig\zig build netsum-diff -- desync\A_p0 desync\B_p1 :: two desync records compared
.toolchain\zig\zig build dump -- 1234 [file]        :: a full minidump of the running game with pid 1234
.toolchain\zig\zig build stacks -- reguildx-1234.dmp :: its threads' stacks and source lines by cdb (or a pid)
.toolchain\zig\zig build netsim -- --crash-test 1=30 :: player 1 crashes at its 30th minute: a crash\ record
```
