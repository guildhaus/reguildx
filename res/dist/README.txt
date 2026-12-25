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

Uninstall
---------
Delete reguildx.exe and the reguildx folder.
