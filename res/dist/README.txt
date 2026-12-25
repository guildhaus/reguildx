reguildx
========

A port of "The Guild Gold" built on the decompilation project reguild. It needs an installed The Guild Gold:
it reads the game's data from that install and never changes it.

Install
-------
Unzip the archive into the game's install folder (the folder with GildeGold.exe), so that reguildx.exe sits next
to GildeGold.exe and the reguildx folder next to it. Start reguildx.exe.

GildeGold.exe keeps working as before: nothing of the original is replaced or written.

Where reguildx keeps its files
------------------------------
Everything reguildx writes goes into the reguildx folder:

  reguildx\game.INI       its options, a copy of the game's game.ini made at the first start
  reguildx\Resources\     its saves, screenshots, city files and the menus it patches (made at each start from
                          the game's own files)
  reguildx\_*.log         its logs

reguildx reads the game's saves too (Resources\gamedata\saves of the install); a game it saves goes into its own
folder.

Network games: every player needs the same reguildx release and the same game version.

Playing over the internet
-------------------------
The host starts a network game as usual. reguildx asks the host's router by UPnP to forward the game's port
(UDP 7531, Port under [Network] in reguildx\game.INI) while the game runs; the lobby shows the address the others
join at, e.g. 203.0.113.5:7531. The others open the network game search, its direct-connect button ("Direkt
verbinden" in a German install), and type that address.

  - When Windows asks whether reguildx may use the network, allow it, or nobody can join.
  - When the lobby says the router did not forward the port, forward UDP 7531 to the host's PC by hand in the
    router's settings, or allow the PC to open ports by UPnP there. UPnP=0 under [Network] in
    reguildx\game.INI turns the asking off.
  - A router whose own internet address is private (carrier-grade NAT, DS-Lite) cannot be reached by forwarding.

reguildx\miniupnpc-LICENSE.txt is the licence of miniupnpc, which reguildx uses for UPnP.

Uninstall
---------
Delete reguildx.exe and the reguildx folder.
