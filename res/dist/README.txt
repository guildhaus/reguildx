Install
-------
Unzip the archive into the game's install folder (the folder with GildeGold.exe), so that reguildx.exe sits next
to GildeGold.exe and the reguildx folder next to it. Start reguildx.exe.

Windows may block execution of the unsigned reguildx.exe.
Either trust this release download and start anyway or build it yourself.

GildeGold.exe keeps working as before: nothing of the original is replaced or written.

Where reguildx keeps its files
------------------------------
Everything reguildx writes goes into the reguildx folder:

  reguildx\game.INI       its options, a copy of the game's game.ini made at the first start
  reguildx\Resources\     its saves, screenshots, city files and the menus it patches (made at each start from
                          the game's own files)
  reguildx\_*.log         its logs
  reguildx\crash\         a record of each of its last 5 crashes, if it crashed

reguildx reads the game's saves too (Resources\gamedata\saves of the install); a game it saves goes into its own
folder.

Network games: every player needs the same reguildx release and the same game version.

If the players' games stop agreeing (a "desync"), a box says so and the game plays on. Each player's reguildx then
holds a folder reguildx\desync\<date>_<time>_p<player> with what is needed to find the cause. Please zip the
folders of all players and send them with a short description of what happened.

If reguildx crashes, a box names the folder reguildx\crash\<date>_<time> (with _p<player> in a network game) it
wrote: a report (crash.txt) and a memory dump of the game (reguildx.dmp, some 20 MB). Please zip the folder and send
it with a short description of what happened.

Uninstall
---------
Delete reguildx.exe and the reguildx folder.
