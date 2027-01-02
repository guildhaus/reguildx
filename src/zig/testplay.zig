//! The scripted test player, the port's test hook (include/testplay.h, src/testplay.c). Off unless the command line
//! asks:
//!
//!   TESTPLAYER=<file>    this copy's player issues the script's commands at its game times, through the functions
//!                        the interface calls (include/pcmd.h), so that a network test (tools/netsim.zig
//!                        --testplayer) exercises the player's commands, which AUTOPLAY games never do
//!
//! (a file name without blanks: the command line ends an argument at a blank). The format is meant to be written
//! by a recorder of a game played by hand as well (`format` writes a line): semantic commands at game times, things
//! named by stable identifiers.
//!
//! The script: a text file, one command a line; blank lines and lines starting with '#' are left out.
//!
//!   year <year> <hh>:<mm> <COMMAND> <arguments> [expect <outcome>]
//!
//! The expected outcome is for the netsim (tools/testplay_check.zig), which requires it on every line; the game
//! leaves it out (a malformed one makes the line not parse). On the issuing machine, and on every other machine for
//! a player command that arrives:
//!
//!   expect applied           the player command was applied (its pcmd: outcome line)
//!   expect refused <Error>   the player command was refused with the error <Error> (the name the pcmd: line has)
//!   expect not issued        the pcmd_ function sent nothing (a value it does not take)
//!   expect skipped           the test player did not issue it (it does not fit the game; the trace says why)
//!   expect issued            the test player issued it, a command that is no player command (BUILD, HIRE); a
//!                            dialog's (QUICKSAVE ...) once its waits ended with the answer done
//!   expect unparsed          the line does not parse (another build's command, a typo): the game skips it at load
//!
//! The time is the game clock (ai_Clock, as the checksum log prints it): a command is issued at the first clock
//! minute at or after it; one held past it (behind a step that waited) a minute after the step
//! before it, as a player's next click, commands of one time together. The commands are semantic, the
//! player's intent, never raw messages, and name things by what stays the same between runs and builds: a building as
//! `<type>.<n>`, the player's own n-th building (from 0, in the order they were built, by their ids; the table's order
//! puts a new building into a free slot) of the building type <type> (AIBLD.type), not by its id; where a command says
//! "of any owner", the n-th of all buildings of the type, so that a script can try what the game offers its owner only.
//! Names match in any case.
//!
//!   WAGE <type>.<n> <percent>      the wage of the building, AI_WAGE_RATE_MIN .. AI_WAGE_RATE_MAX (the personnel
//!                                  book's slider)
//!   TREATMENT <type>.<n> <value>   its workers' treatment, 0 very lax .. 4 inhuman (the personnel book's list)
//!   NAME <type>.<n> "<text>"       the building's name (the building window's input)
//!   CREST <n>                      the player's crest, 0 .. AI_CRESTS - 1 (the picture AI_CREST_PICTURE + n)
//!   FEES <type>.<n> <messenger> <exchange>  the bank's fees in percent, AI_BANK_FEE_MIN .. AI_BANK_FEE_MAX (the
//!                                  money lender's fees window)
//!   INTEREST <type>.<n> <percent>  the bank's interest rate, AI_BANK_INTEREST_MIN .. AI_BANK_INTEREST_MAX (the money
//!                                  lender's credit release window)
//!   ESCORT <type>.<n> <k> <kind>   the escort kind of the building's k-th cart (from 0, in the personnel book's cart
//!                                  list's order, at home or on its way), 0 .. AI_CART_ESCORTS - 1 (the transport
//!                                  window's escort picture)
//!   PATROL <type>.<n> <k> <level>  the patrol level of the k-th cart of the building of any owner, 0 ..
//!                                  AI_CART_PATROL_LEVELS - 1 (the route settings' slider)
//!   PATROLON <type>.<n> <k> <on>   whether the patrol of the k-th cart of the building of any owner runs,
//!                                  AI_CART_PATROL_OFF or AI_CART_PATROL_ON (the route settings' toggle)
//!   RESERVE <type>.<n> <k> <quarters>  the reserve of the k-th goods (in its list's order) of the store of the
//!                                  building of any owner, 0 .. AI_GOODS_RESERVE_QUARTERS (the store window's
//!                                  reserve button)
//!   PROFESSION <group>             the player's profession, the title group AI_PROFESSION_FIRST ..
//!                                  AI_PROFESSIONS, for its action points (the privileges panel's "Eure Berufe")
//!   BUILD <kind> <site>            a new building of the building type <kind> on the <site>-th (from 0) free site
//!                                  of the type, in ai_FindBauplaetze's order (the construction window), for its
//!                                  price
//!   WORKORDER <type>.<n> <order> <on>  sets (1) or clears (0) the order flag <order> (AI_WORK_ORDER_ACTIVE ..
//!                                  AI_WORK_ORDER_UPGRADES) of the work settings of the building of any owner and
//!                                  its master (the master letter's checkboxes)
//!   HIRE <type>.<n>                a master for the building, who comes some minutes later and is paid then (the
//!                                  master letter's hire button), unless one is being hired
//!   STOCK <type>.<n> <amount>      the money the bank of any owner holds, in units of the home town's currency
//!                                  (AIOBJ.count), the difference moved between it and its owner (the money lender's
//!                                  credit release window's money slider)
//!   CELLAR <type>.<n> <amount>     the money the wine cellar room of the building of any owner hides, in units of the
//!                                  home town's currency, the difference moved between it and the owner (the wine
//!                                  cellar window's slider); a building without one: its first object, which is no
//!                                  cellar, so that a script can try the refusal
//!   BUDGET <type>.<n> <amount>     the budget of the master of the building of any owner, in the player's currency,
//!                                  AI_MASTER_BUDGET_MIN .. AI_MASTER_BUDGET_MAX (the master letter's budget counter)
//!   BUYOUT <type>.<n>              sells the forest, quarry or mine of any owner to the town (the building window's
//!                                  "Verkaufen")
//!   FEAST <type>.<n> <menu> <music>  the menu and the musicians of the next feast of the home of any owner, 0 the
//!                                  best .. AI_FEAST_PICKS - 1, the least (no musicians), -1 kept (the feast
//!                                  window's rows); a building without a salon: its first object, which is no salon
//!   SETTING <type>.<n> <place> <weight> <factor>  the production setting of the building of any owner, as the
//!                                  master letter sends it at its exit: the goods at <place> (from 0, -1 none) given
//!                                  <weight> percent by the goods slider's spread, the factor slider at <factor>
//!                                  percent, AI_SETTING_FACTOR_MIN .. AI_SETTING_FACTOR_MAX (-1 kept); skipped for
//!                                  a building without goods
//!   JOB <type>.<n> <k> <column>    the production window's move of the building's k-th worker (from 0, in the
//!                                  characters' order) of any owner into the production job of the window's column
//!                                  (from 0, lc.h lc_ProductionGoods), -1 out of his job (the member list's button);
//!                                  skipped for an own building whose master runs it (the window stays shut), and
//!                                  for a column without its running job (PRODUCE orders it)
//!   HIREWORKER <type>.<n> <row>    the personnel book's hire of an apprentice for the applicant row (from 0,
//!                                  below HE_HIRE_ROWS) of the player's building, who walks to its main object: the
//!                                  building's running worker hire asks for the row too, else one starts for it
//!   FIRE <type>.<n> <k>            the personnel book's fire of the k-th worker of the player's building
//!   CART <type>.<n> <kind>         a new cart of the kind, 0 .. LC_CART_KINDS - 1, for the player's building (the
//!                                  new cart window's buy button, confirmed), below LC_CARTS_MAX carts; its price
//!                                  booked on the round report's line (the player command round_spending)
//!   RENOVATE <type>.<n> <part>     the renovation of the player's building below level 100, a quarter, half or all
//!                                  of the missing points (LC_RENOVATE_QUARTER .. LC_RENOVATE_ALL, the renovation
//!                                  window's buttons), paid from the player's money and booked as CART's
//!   UPGRADE <type>.<n> <k>         the k-th upgrade the player's building lacks (its type's slots after their
//!                                  workshop, as its master buys them, ai.c ai_BuyUpgrade), paid in goods (the tech
//!                                  tree's node, confirmed) and booked as CART's; skipped while it is on order or
//!                                  the tree takes action points for it
//!
//! The dialogs' commands run the code of a dialog's button, which waits for the answer to its own message (the waits
//! of docs/network.md's waits for an own message); they are issued at the next frame of the game screen with no window
//! open, as a click is (one due in the same minute waits for them), and the line `testplayer: answered "<line>":
//! <done|refused>` follows once the waits are over:
//!
//!   CANNON <type>.<n> <type>.<n>   the cannon window's fire (svcannon.c ai_CannonExplosion) of one ball from the
//!                                  player's building at the building of any owner: the building's cannon slot
//!                                  loaded first (gv_RequestEffectLoad), the ball aimed as a computer's
//!                                  (aicannon.c ai_AimCannon, the lightest ball, no spread) and paid; answered
//!                                  done once its message is
//!   QUICKSAVE                      the quicksave key (options.c ai_Quicksave): the host's request, then every
//!                                  machine's save; while a fight is built, which refuses it, the host waits up to
//!                                  two hours for its end, and the steps after it with it
//!   STORESLOT <type>.<n> <row>     a storage slot of the player's building, the first row 1 or the second 2 (the store
//!                                  window's first button and ai_NewStorageSlotWindow's choice, lcdom.c
//!                                  lc_BuyStoreSlot), when the window offers it, for LC_STORE_SLOT_PRICE: a player
//!                                  command, answered done once applied
//!   STORECAP <type>.<n>            the store's capacity upgrade (its second button, confirmed: lc_BuyStoreCapacity),
//!                                  as STORESLOT
//!   PRODUCE <type>.<n> <column> <k>  the production window's click on a column (from 0) with the building's k-th
//!                                  worker marked: the player's building's running job of its goods, else its order
//!                                  (lc.h lc_ProductionJob), answered refused when none came; then the worker's move
//!                                  into it (a player command, sv.c sv_SendToJob), in the frame the order came back,
//!                                  as the window's: a job without workers ends at its next runs. Skipped as the
//!                                  window boxes it (no room for a batch, an input short) or stays shut (its master)
//!   COURT <k>                      courts the k-th (from 0) candidate of the courtship list (the courtship order's
//!                                  confirm, lcamt.c lc_SendCourtship), when unmarried and courting nobody
//!   DIVORCE                        divorces the player's spouse (the divorce order's first button, lc_Divorce), for
//!                                  LC_DIVORCE_COST action points and lc_DivorcePrice to the spouse
//!   MEDICUS                        the sick player's medicus (the medicus order's yes, lc_PayMedicus)
//!   INSULT <k>                     an insult letter to the k-th (from 0, in the character table's order) other
//!                                  living player character, human or computer, not in a quarrel (the insult
//!                                  order's letter, lc_SendInsult): the insulted answers the next morning, a
//!                                  computer perhaps with a duel, a scene party the player hosts
//!   EMBEZZLE                       the embezzlement of the player's office (its first button, lc_Embezzle)
//!   DEPOSE <k>                     the deposition of the k-th (from 0) held office of the player's office column
//!                                  whose holder is not the player (amt_GetColumnOfficesOwned's order; the
//!                                  deposition order's pick, lc_DeposeOffice): the council session decides it
//!   APPLYOFFICE <k>                applies for the k-th (from 0) office the town hall's application list offers
//!                                  (amt_GetOfficeCandidates; the applicants window's button, townwin.c
//!                                  lc_ApplyForOffice)
//!   DISMISS <k>                    the dismissal of the holder of the office record k (amt_Offices's index), not
//!                                  the player (the dismissal order of the office kind 0x25, its first button,
//!                                  trialwin.c lc_DismissOfficeHolder): before 14 o'clock the office is open for
//!                                  applications
//!   MARKETBUY <s> <k> <n>          n of the k-th (from 0) goods in store that the inventory takes of the s-th
//!                                  market stand (0 .. 6, the stand panel's buttons' order; the next one that has
//!                                  them in its place) of the home town's market dropped on the player's inventory
//!                                  (the stand's transport window, lcdom.c ai_TransportWindow mode 9:
//!                                  ai_TransportFromLager); the box of its money check, short of the price, clicked
//!                                  away
//!
//! Each dialog runs only where the privileges panel offers its order (ord.c ord_DispatchOrder's list query) and the
//! window would go on (the action points, the money): skipped otherwise. The setups put the player into the dialogs'
//! preconditions. They are player commands (src/zig/sim/cmd/test_setup.zig) no window issues, applied only in a game
//! whose host started with TESTSETUP, which netsim gives a run with a test player (refused NotTesting elsewhere). A
//! dialog's command waits until the last setup sent has arrived, also where a screen held both to the same frame:
//!
//!   LEVEL <n>                      the player's title level, AI_LEVEL_FIRST .. AI_LEVEL_LAST
//!   POINTS <n>                     the player's action points, 0 .. AI_ACTION_POINTS_MAX
//!   SPOUSE <k>                     married to the k-th (from 0) candidate of the courtship list (as COURT's), when
//!                                  unmarried
//!   SICK                           sick by a disease, when not sick
//!   OFFICE <kind>                  holds the first office record of the office kind, 1 .. AMT_KINDS - 1
//!   ROOM <room>                    the room built into the player's residence, as the room upgrade does: the salon
//!                                  ob_SALON (23) or the music room ob_MUSIKZIMMER (24), when it has none
//!   CONDITION <type>.<n> <value>   the condition of the building of any owner (AIBLD.condition), 0 ..
//!                                  AI_BLD_CONDITION_MAX: below a roll of 90 its owner's master renovates it at the
//!                                  round's end
//!   PIECE <type>.<n> <piece>       an upgrade's piece in the building of any owner, as the upgrade adds it, when it
//!                                  has none: a thieves' guild's prison ob_DIEBESGILDE_GEFAENGNIS (101), which its
//!                                  master's kidnapping needs; a graveyard's angel statue ob_ENGELSSTATUE (507),
//!                                  gargoyle head ob_GARGOYLENKOPF (508) or ruins ob_RUINEN (516), which its owner's
//!                                  pact, haunting and decay need; an inn's dark corner ob_DUNKLE_ECKE (300), which
//!                                  its robbery (DARKCORNER) needs
//!   HISTORY <command>              the yearly history's text command, run on every machine: BELAGERUNG_START
//!                                  HST_SIEGE_START (1: the exam offer 0x7f to every human, which at 9 to 12
//!                                  o'clock, or at once past them, asks the question 0x7e for two hours and decides
//!                                  eight hours later), GLAUBENSWECHSEL HST_FAITH_CHANGE (15: a fifth of the
//!                                  faith KATHOLISCH names, in two groups, the conversion 0x81), GILDENSITZE_BRACH
//!                                  HST_BREAK_GUILD_SEATS (17: the guild seats' holders out, the delay 0x80),
//!                                  SPENDE_ANSEHEN HST_DONATION (22: the donation's question 0x54 to the first eight
//!                                  humans from 12 o'clock) or BETEILIGUNG HST_PARTICIPATION (23: the investment's
//!                                  question 0x55 to them from 10 o'clock, its return 0x56 on a yes),
//!                                  FERNHANDEL_RAUBRITTER HST_REMOTE_TRADE_RAIDER (21: the robber knights 0x51 for
//!                                  three rounds), PEST HST_PLAGUE (25: the plague 0x59 at 11 o'clock) or
//!                                  AUFSTAND HST_UPRISING (2: the uprising 0x7d at 8 o'clock)
//!   PEACE                          the player's quarrels end: the insults 0x47 naming it and their duel challenges
//!                                  0x46, at the next minute, as a character's release ends them; a computer's insult
//!                                  the run brings would keep the insult order from the panel for a day
//!   MONEY <amount>                 the player's money in units of the home town's currency, the difference entering
//!                                  or leaving the game
//!   MISSION <type>                 the player's running mission of the type (G13TYPE.type of mission.c
//!                                  ai_MissionTypes), done: the player the mission partner and the mission mode its
//!                                  kind, as the mission check finds a mission done, so that the game asks for the next
//!                                  (MISSIONEND)
//!   SLOTS <type>.<n> <level>       the level of the first row of slots of the store of the building of any owner (the
//!                                  one its store window shows, lcdom.c lc_StoreOf), 0 .. 255
//!   HOSTAGE <type>.<n> <k>         the player held k rounds (0 .. 255) by the thieves' guild of any owner, its ransom
//!                                  made unless it has one of the player; 0 rounds leave a ransom of a character held
//!                                  no more
//!   BLAZE <type>.<n> <k>           the building of any owner on fire for the burning time k (1 .. 255), as a cannon
//!                                  ball's fire
//!   SKILLS <points>                the player's five stored skills (AICHAR.skills), 0 .. 255; 252 is a whole skill
//!
//! The kidnapping room's and the burning building's buttons, player commands (crimewin.c, lcdom.c):
//!
//!   KIDNAPSTART <type>.<n>         the kidnap button of the thieves' guild of any owner: the end of its ransoms whose
//!                                  characters are held no more (ai_KidnapStart), issued only when one comes before any
//!                                  of a character held yet
//!   ESCAPE <type>.<n> <k>          the escape of the player held by the thieves' guild of any owner (ai_HostageEscape,
//!                                  confirmed), issued only while held and with the action points, up to k attempts,
//!                                  each waited for; the line's outcome the first's
//!   EXTINGUISH <type>.<n> <cost> <k>  the fire fighting offer of the cost 1, 2 or 4 action points for the player's
//!                                  burning building (ai_FireFightingWindow), issued only while it burns and with the
//!                                  action points, up to k picks, each waited for; the line's outcome the first's
//!
//! The mission's end asks its player for the next mission (mission.c ai_MissionCompleteSingle), which the test player
//! answers as the script says; its answer is the player command mission_end, whose outcome is the line's:
//!
//!   MISSIONEND <type>              the choice the test player makes at its mission's next end: the mission type
//!                                  (of a kind above the done mission's, below the network's shared one), 0 none or
//!                                  255 the game's end (mission.h AI_MISSION_CHOICE_*), its success dialog and the
//!                                  outro clicked away; once. A MISSION in the same minute before it asks at once
//!
//! A test of the fights needs one at a known time, which a game brings only by chance (an attack's gathering, a
//! raid); this one is no player's command, its scene party goes out as the game's own do (testplay.c tp_Fight):
//!
//!   FIGHT <k>                      half an hour later a fight in the mountain pass, against the k-th (from 0, in the
//!                                  character table's order) other living player character, human or computer (as
//!                                  INSULT's): up to four town guards attack, led by the player from its residence,
//!                                  up to four workers of one building defend, led by the other
//!   HOSTFIGHT <a> <d>              the same fight between the a-th and the d-th other living player characters (as
//!                                  FIGHT's), the attack led by the first: the player hosts it without being in it, as
//!                                  a machine hosts the game's own attacks of a computer; its ready check makes the
//!                                  first human member its host (cmscene.c cm_CheckMaster), without one a computer
//!                                  member; every machine runs it, a fight of computers decided at once
//!   GUARDFIGHT <k>                 FIGHT's fight from the guards' building, its defenders wounded to a twentieth of
//!                                  their life: the guards' fight (CM_FIGHT_PATROL), whose end pays the bounty
//!                                  for the dead and moves those standing out of their building
//!   LOSSFIGHT <a> <d>              HOSTFIGHT's fight, its fighters marked as having fought with a sure weapon loss
//!                                  (AICHAR.weaponWear 10): computers' fight decided at once takes their weapons
//!   BOMBFIGHT <a> <d>              HOSTFIGHT's fight, its first guard's weapons given up for a thrown bomb (a pot,
//!                                  ob_TOPFGRANATE) for good, which he throws at the defenders in a computer's attack
//!                                  (cmfight.c cm_ThrowGrenade, cm_UpdateGrenades: the crater in the fight's floor)
//!   CAPTURE <type>.<n> <choice>    half an hour later the player's attack on the building of any owner but him, its
//!                                  owner defending without fighters (CM_FIGHT_ASSAULT): the attack wins at once,
//!                                  and the player's choice in its end dialog is <choice> (the box's value: 1 the
//!                                  building, 2 the store robbed, 3 a riot, 0 the honour; a wood, mine or quarry offers
//!                                  no building, its values 1 the robbery, 2 the riot)
//!   AICAPTURE                      the same attack on a human's building of the lowest id whose job the title of a
//!                                  computer player character holds (no wood, mine or quarry), by the first such
//!                                  computer from its building of the lowest id, which makes the computer's choice;
//!                                  the script waits up to 2 hours for such a building
//!   DAMAGED <type>.<n> <value>     a check that sends nothing: issued while the condition of the building of any
//!                                  owner (AIBLD.condition) is below the value, skipped otherwise (a riot's end)
//!   OPINION <type>.<n> <value>     each worker's opinion of the player, the owner of his building (gm_ListWorkers'
//!                                  two job ranks, as the round's wages take them), set to the value
//!                                  (cm_SendRelations)
//!   STAYED <type>.<n>              a check that sends nothing: issued while every worker of the last OPINION still
//!                                  works in the building and no event 0x33 (he quits) or 0x34 (he steals) of the
//!                                  building is pending, skipped otherwise (the round's quit roll, main.c
//!                                  main_SettleRound)
//!   SERMON <type>.<n> <k>          the sermon of the player's church against the k-th other living player character
//!                                  (as INSULT's), paid, with its texts, as the sermon window sends it (townwin.c
//!                                  ai_SermonWindow), while the church's service has not begun: the service's
//!                                  collection turns its donors against the target
//!   PREACHED                       a check that sends nothing: issued once the last SERMON's sermon is held (its
//!                                  object reset) and the sum of the other characters' opinions of its target is below
//!                                  what it was at SERMON, skipped otherwise
//!   DUEL <k>                       half an hour later a duel against the k-th other living player character (as
//!                                  FIGHT's), the party an insult's challenge taken up posts (he_person.c
//!                                  he_RunInsult), the player its host and its first duellist; it runs shared
//!                                  (cmscene.c cm_NextDuel), a phase each question: the test players cheat, then
//!                                  shoot every round
//!   OFFICEDUEL <k>                 the same duel against the k-th living citizen or computer player that holds an
//!                                  office, the weakest first, wounded to a twentieth of its life by the message a
//!                                  hit sends, the player's shooting skill the highest: a hit downs it, and it loses
//!                                  the office
//!   WEDDING <k> <m>                m minutes later the wedding of the player and its k-th courtship candidate (as
//!                                  SPOUSE's), the party an accepted courtship posts (he_person.c), the player its
//!                                  host: it runs shared (cmscene.c cm_StepPartyRun), shown on the player's
//!                                  machine, where the test player clicks it away at its first wait, as it does
//!                                  every cutscene shown for presentation alone (testplay.h tp_ClicksCutscene)
//!   SCENE <kind> <k> <m>           m minutes later a party of the scene kind, the player its host, run shared as
//!                                  WEDDING's: 0 the picture show of the player, 5 the execution of its k-th
//!                                  courtship candidate (the player a witness, no notes), 11 the sale of nothing by
//!                                  the player to that candidate; 2 the player's trial without crimes, its accuser
//!                                  that candidate, its judge the first other player character (a human: asked to
//!                                  vote and to sentence), its assessors the candidates k + 1 and k + 2: the test
//!                                  players answer its questions with their first buttons (cmscene.c cm_AskTrial);
//!                                  another kind is skipped
//!   DEATH <k> <ticks> <heir>       the player dies with his k-th courtship candidate as an adult child, so that his
//!                                  death's cutscene asks (cmscene.c cm_RunDeath): heir 0, insured, whether he plays
//!                                  on, which the test player does; 1, not insured, whom he takes over in the family
//!                                  tree: the test player picks that child; 2, insured, he does not play on and
//!                                  picks that child; 3, insured, he does not play on and is done with the family
//!                                  tree without a pick. It answers <ticks> game ticks after each question shows,
//!                                  the answer the death's party takes (cm_ResolveDeath) unless its deadline came
//!                                  first; without an answer the defaults: no revival and an heir the family tree
//!                                  offers (cm_NextDeath)
//!   SPEED <level>                  the network game's speed level 0 .. 4, as the speed keys set it
//!   AUCTION <type>.<n> <price>     30 minutes later the lease auction of the town's forest, mine or quarry for the
//!                                  start price, the party the lease auction's event posts (he_person.c): its
//!                                  bidders the humans who can pay it, then the eight richest computers who can;
//!                                  run shared (cmscene.c cm_NextAuction), a round each phase; another building is
//!                                  skipped
//!   BID <raise>                    from now on the test player bids an auction round's price plus raise when it is
//!                                  asked (cm_AskAuction), 0: it passes
//!
//! The computers' jobs a short run does not bring go out as their own message would, from the issuing machine (no
//! player's command either): a crime master's kidnapping is one pick in some sixty and needs a prison, his attack
//! waits for the year 7 - the difficulty (ai.c ai_CalcMeisterDiebe, ai_CalcAngriff); a graveyard owner's haunting
//! needs two raised dead, which a short run does not raise (am_grave.c ai_DecideGraveyardOwner0), his meeting a
//! necromancer's tower (ai_DecideGraveyardOwner1), a graveyard worker's theft his dislike of his owner, which a short
//! run does not bring (he_grave.c he_RunGraveyardWorkers):
//!
//!   KIDNAP <type>.<n> <type>.<n> <k>  the kidnapping 0x3c of the second building's owner from it by the first
//!                                  building (of any owner, a thieves' guild with its prison and no hostage) with up
//!                                  to k (1 .. 3) of its free people (titled, no job, as its master picks them, but
//!                                  wherever they stand)
//!   ATTACK <type>.<n> <type>.<n> <k>  the attack 0x49 on the second building by the first (of any owner, a thieves'
//!                                  guild or a town guard) with up to k (1 .. 8) of its free people
//!   RAID <type>.<n> <type>.<n> <k>  the raid 0x44 on the second building by the first (of any owner, a town guard)
//!                                  with up to k (1 .. 6) of its free people, then of those on a watch, a country
//!                                  patrol or training in it, as the town guard's raid window sends it (crimewin.c
//!                                  ai_CityWatchCrewWindow, the people the player selected), which only a human's
//!                                  town guard has
//!   HAUNT <type>.<n> <k> <busy>    the haunting 0x88 of the k-th other player character (as INSULT's) at its home by
//!                                  the graveyard of any owner: one of its raised dead haunts, else one of its
//!                                  workers, else another of its people but its owner, not haunting already; with
//!                                  busy 0 one without a job, with 1 one on a job (one of the graveyard's errands: a
//!                                  production, the grave care, a training), which the haunting takes him from,
//!                                  before one of the other kind
//!   MEET <type>.<n> <type>.<n> <radius> <kind>  the meeting 0x90 of the graveyard (of any owner) over the second
//!                                  building, its fog of the radius and the kind (0 .. 2) bringing diseases around it
//!                                  four times, half an hour apart
//!   THEFT <type>.<n>               the theft 0x94 by one of the people of the graveyard (of any owner), the first
//!                                  without a job, else the first but its owner: his opinion of the owner set to -50
//!                                  (at which the graveyard workers' event sends the theft's message by a draw), then
//!                                  that message to the owner: a piece of a good of the graveyard's store is lost
//!   RAISE <type>.<n>               the raising 0x62 of the first dead in the graves of the graveyard (of any owner),
//!                                  as its owner's raise window sends it (grave.c gv_OrderRaiseDead): the dead
//!                                  becomes a living character at the graveyard, its grave cleared
//!   GRAVEMOVE <type>.<n> <from> <to>  the grave move 0x61 of the entry of the size from (0 .. 3) of the graveyard (of
//!                                  any owner) that a living family holds, the one with the most dead, by one of
//!                                  the family, to a free entry of the size to, without a price (gv_OrderMoveGrave):
//!                                  its dead packed into the new entry's graves; the town's dead are a family once
//!                                  RAISE raised one of them
//!   LEVELUP <type>.<n>             the next level of the building of any owner, the message 0x3a the end of its
//!                                  upgrade's work sends (he_b.c he_RunUpgrade): its type the next one, a graveyard's
//!                                  record grown (grave.c gv_GrowGraveyard); skipped at the type's highest level
//!   ROUTE <type>.<n> <type>.<n> <k> <amount>  the route 0x68 of the first cart of the player's building, as the
//!                                  route editor sends it (rt.c rt_EditCartRoute): there it loads up to the amount of
//!                                  the k-th goods of its store, at the second building (of any owner) it unloads
//!                                  them; its patrol on
//!   WATCH <type>.<n> <type>.<n> <k>  the watch 0x43 of the second building (of any owner) by the first (of any
//!                                  owner, a town guard) with up to k (1 .. 4) of its free people, then of those on
//!                                  a watch, a country patrol or training in it, as a human's city watch window
//!                                  sends it (crimewin.c
//!                                  ai_CityWatchWindow)
//!   DEMOLISH <type>.<n>            the demolition 0x20 of the building of any owner, as its owner's building window
//!                                  sends it (lcdom.c): its people are sent home, five minutes later it is gone
//!   SABOTAGE <type>.<n>            the sabotage 0x19 of the building of another owner (of any owner), as the
//!                                  player's sabotage window sends it at its price (lcdom.c ai_SabotageCallback): a
//!                                  saboteur hired at the player's residence walks there and blows it up, unless a
//!                                  watch near it catches him
//!   DARKCORNER <type>.<n>          the robbery 0x74 of the inn's dark corner (of any owner, an inn with one: PIECE),
//!                                  as its owner's dark corner window sends it (lc.c ai_DarkCornerTable): a carrier
//!                                  walks the town and brings the owner proofs of others' crimes
//!   ROBBERY <type>.<n> <type>.<n> <k>  the robbery 0x75 of the second building by the first (of any owner, a robbers'
//!                                  camp) with up to k (1 .. 8) of its free people, then of those on an ambush or
//!                                  training in it but its owner, as the camp's robbery window sends it (lc.c, the
//!                                  people the player selected), which only a human's camp has
//!
//! A graveyard's offers, the seance's pact and a trial's sentence go out as their messages would, from the issuing
//! machine: a lease runs out at a year's turn, a plunder picks its victim by a draw, a seance's sacrifice succeeds by
//! one:
//!
//!   OFFER <type>.<n> <k> <price>   the plunder offer 0x8b of the graveyard's (of any owner) plunder to the k-th other
//!                                  player character (as INSULT's), a human, who is asked to pay the price
//!   LEASE <type>.<n> <k> <price>   the grave lease offer 0x92 of the graveyard (of any owner) to the k-th other player
//!                                  character, a human, for its first free grave of the smallest size: he is asked to
//!                                  extend it for the price
//!   PACT <amount>                  the player's pact 0x8e of a seance's sacrifice: 72 hours later the player pays
//!                                  the amount, or his descendants die
//!   SENTENCE <k> <sentence>        the trial's sentence (gs.c gv_PassSentence) of the k-th other player character
//!                                  (as INSULT's): 0 / 2 the pillory 0x5c of one / three days, 1 / 3 the fine 0x5b
//!                                  of 3% of his worth in one / four daily payments
//!
//! The quarrels and deeds between two characters (docs/events.md) go out as their windows send them, from the
//! issuing machine, where a window would first ask for evidence or a roll:
//!
//!   THREAT <k>                     the threat letter 0x2e to the k-th other player character (as INSULT's), for 2
//!                                  action points: he likes the player less, and two days later the player hears
//!                                  that it ended
//!   DENOUNCE <k> <j>               the denunciation 0x2f of the k-th other player character to the j-th, its judge,
//!                                  for 3 action points: a human judge is asked for a day (ANSWER), a computer
//!                                  decides by a draw
//!   PAMPHLET <k>                   the pamphlet 0x35 about the k-th other player character: for a day it changes
//!                                  his relations with the town's people
//!   BLACKMAIL <k> <variant>        the blackmail 0x45 of the k-th other player character: 0 the blackmail order's
//!                                  (four days; skipped while the player blackmails), 1 / 2 the council's / the
//!                                  church's refused interrogation's (a day)
//!   INTIMIDATE <k>                 the intimidation 0x4b of the k-th other player character, for 2 action points
//!   LOVER <k>                      the mistress window's lover 0x6f, the k-th (from 0, in the character table's
//!                                  order) living townsperson of the other sex whom nobody keeps: the player pays
//!                                  daily
//!   ENDLOVER                       the mistress window's end of the player's first running affair (the player
//!                                  command lover)
//!   AFFAIR                         the mistress window's affair against the lover of the player's first running
//!                                  affair (the player command lover; the relation the window lowers is left out)
//!   GIFT <k>                       the courtship window's gift k (0 .. 2) of the player's courtship, -1 its close
//!                                  button (the player command courtship_gift)
//!   LATEINSULT <k>                 INSULT's letter to the k-th other player character without the panel's check
//!                                  that neither quarrels: one sent before a quarrel began, refused on arrival;
//!                                  held, up to two hours after its time, until one of the two quarrels
//!
//! The trials, feasts and meetings (docs/events.md) go out as their windows send them, from the issuing machine:
//!
//!   TRIAL <k>                      the accusation window's trial 0x2c of the k-th culprit (from 0) of the
//!                                  player's evidence book with open crimes, or, with none in it, of the k-th other
//!                                  player character (as INSULT's), whose trial ends refused; skipped while the
//!                                  player accuses in a trial
//!   CAROUSAL <type>.<n> <amount>   the carousal 0x38 at the mine, forest or quarry of any owner for the amount in the
//!                                  player's currency: four hours later its workers like the player better
//!   HEAL <type>.<n> <k>            the healing 0x6c of the k-th worker of the player's building in it (the training
//!                                  window's healing row): he leaves his job until he is healed
//!   SHOW <k>                       the show 0xa1 of the first gypsy camp of any owner with up to k (1 .. 4) of its
//!                                  people, its owner last, as its owner's begging window sends them: they perform in
//!                                  town for coins
//!
//! The gypsy's curses, the secret room's deeds and the used goods' events (docs/events.md) go out as their windows or
//! a computer's use send them, from the issuing machine:
//!
//!   CURSE <k> <approach>           the gypsy's curse 0x9d on the k-th other player character (as INSULT's): 0 a
//!                                  disease, 1 a rumour, 2 a worker quits, 3 his skills swapped, 4 the curse 0x9e
//!                                  that takes his money twice, 5 a day of slower workshops 0x9f; the next morning
//!                                  the player pays the gypsy's fee, or without the money is struck himself
//!   SECRETROOM <way> <k>           the secret room 0x99 of the player's residence against the k-th other player
//!                                  character, its agent walking to his residence: 1 the poisoning, 2 the forged
//!                                  evidence, 3 the spy hunt, 4 the creeping paralysis 0x9b, whose end both hear two
//!                                  days later; one while the player's runs ends at once
//!   USE <kind> <k>                 the event of a used Domizil good by its kind: 118 the smoke 0x76 on the k-th
//!                                  other player character's residence, 119 its points 0x76 and its people sent home
//!                                  0x77, 130 the skill malus 0x82 of a day on him, 163 the petty loss 0xa3 of him,
//!                                  164 the event good 0xa4 of the player
//!
//! A building's transports, sale, research and rooms go out as their windows send them, from the issuing machine:
//!
//!   TRANSPORT <type>.<n> <k> <type>.<n>  the transport 0xf of the k-th cart of the player's building, standing there
//!                                  without a transport, to the second building (of any owner), as the transport
//!                                  window orders it (lcdom.c ai_SendTransportOrder)
//!   SELL <type>.<n> <percent>      the sale 0x1b of the player's building at 50 .. 150 percent of its value, as the
//!                                  sale window offers it: from its third round a buyer may come (the event 0x6e)
//!   WITHDRAW <type>.<n>            the withdrawal of the player's building's sale, as its window withdraws it
//!   RESEARCH <type>.<n> <k>        the tech tree's research 0xc of the k-th room (goods of type 6) the building (of
//!                                  any owner: a robber baron's fortress has one) lacks, paid in goods by its owner,
//!                                  which its master orders
//!   EXTEND <type>.<n> <k>          the room upgrade 0x1f of the k-th room (goods of type 2 or 6) the player's building
//!                                  lacks, as the room window buys it, while its rooms stay below its type's
//!                                  extensions: five hours later it is built
//!
//! A building's interior is each machine's presentation (docs/simulation.md): the test player shows one on its own
//! machine alone, as a click does, and the run checks that every machine computes the same world meanwhile and after:
//!
//!   VISIT <type>.<n> <minutes>     shows the main room of the building of any owner for the minutes, as the
//!                                  player's click on it does (sv_SelectPanelObject, ai_GameFrame's entry), and
//!                                  leaves it as the right click does; issued at a frame, answered done once left,
//!                                  refused when it was never shown (ai_MayEnterBuilding refuses a closed one)
//!
//! The credits and the staff's events go out as their windows send them, from the issuing machine:
//!
//!   CREDIT <type>.<n> <k>          the credit 0x23 of the k-th offer the bank of another owner makes the player, as
//!                                  the credit window takes it: its sum paid out, the interest due by the round
//!   REPAY <type>.<n>               the payback of the player's first loan at the bank, as the credit list pays it
//!   PROMOTE <type>.<n> <k>         the promotion 0x32 of the k-th worker of the player's building, one of the type's
//!                                  second title, as the personnel book's button sends it (without its four days on
//!                                  the job)
//!   MESSENGER <type>.<n> <slot> <amount>  the money messenger 0x27 of the amount of the player's money from the
//!                                  player's bank (of any owner's numbering) to the town slot (0 .. 3), as the
//!                                  exchange window sends it: a day later the bank gets the slot's money, the fee off
//!   ALCHEMIST <k>                  the hire of the k-th alchemist candidate for the player's domicile, as the
//!                                  candidates window hires him: issued at a frame, answered once he is made
//!   ALCHEMY <what> <k>             the alchemist's research in the player's domicile's laboratory, as its windows send
//!                                  it while none runs: 0 his own research 0x95, 1 the research 0x96 of the k-th place,
//!                                  2 the training 0x97 of the k-th share (0 .. 2); he works in the laboratory by day
//!
//! The offers and the ceremonies go out as their windows send them; each asks a human in a window of the event bar
//! that ANSWER clicks:
//!
//!   BUYOFFER <type>.<n> <percent>  the offer 0x21 for the building of any owner to its master, another character,
//!                                  at the percent (50 .. 1000) of its equipment value: a human master is asked, a
//!                                  computer decides 10 .. 19 minutes later
//!   EXAM                           the master exam 0x26 of the player (4 action points) once his title period is
//!                                  served: two hours later his new job, its ceremony asks him
//!   TALENT <talent>                the training 0x60 of the player's talent (0 .. 4) for its action points: five
//!                                  hours later the talent rises, a new level's ceremony 0x6a asks him
//!
//! The questions (docs/events.md, the questions) come to the player from another's feast or a robbers' camp; the
//! test player brings them as their own messages and answers in the window:
//!
//!   INVITE <type>.<n> <k1> <k2>    the feast window's invitation from the player's building with its salon (lcdom.c
//!                                  ai_FeastWindow's OK): the feast tomorrow at 20:00 with the k1-th and k2-th other
//!                                  player characters (as INSULT's; -1 none) as guests, each invited (the event
//!                                  0x36: a human is asked, a computer's exam decides two hours later), unless the
//!                                  building has its feast planned
//!   PROTECT <type>.<n>             the protection money 0x62 the first robbers' camp no human owns demands of the
//!                                  player's building with one of its free people (ai.c ai_CalcMeisterRaeuber):
//!                                  once the collector is there, the question 0x63 asks the player
//!   ANSWER <kind> <answer>         the click on the window of the question of the event kind (54 the feast
//!                                  invitation 0x36, 99 the protection 0x63, 37 the master exam's announcement
//!                                  0x25, which the title period's check brings; 84 the donation 0x54, 85 the
//!                                  investment 0x55, 126 the exam offer's question 0x7e, which HISTORY brings; 165
//!                                  the election's award 0xa5, which the council's elections bring from the year 6;
//!                                  139 the plunder offer 0x8b and 146 the grave lease offer 0x92, which OFFER and
//!                                  LEASE bring; 62 the ransom demand 0x3e to a kidnapped player; 47 the
//!                                  denunciation 0x2f, which DENOUNCE brings, and 70 the duel challenge 0x46, which
//!                                  a human's INSULT brings; 33 the building offer 0x21, which BUYOFFER brings, 57
//!                                  the bribe 0x39 to a human jailer; 38 the passed exam's ceremony 0x26, which EXAM
//!                                  brings, 105 a title's ceremony 0x69, which the day's rank check brings, and 106
//!                                  a skill level's ceremony 0x6a, which TALENT brings)
//!                                  that asks the player, the first by id: 0 yes, 1 no, 2 another click (HE_ANSWER_*);
//!                                  skipped when none asks. Issued in the minute as the other windows' commands are:
//!                                  no wait, and a scene's frames (a fight's) do not hold it back
//!
//! A text is written in double quotes, as the game's bytes: \" a quote, \\ a backslash, \xHH any other byte (two
//! hex digits, not 00); a byte from space to '~' but the two stands for itself. The game's text is Windows-1252, so
//! an umlaut is a byte such as \xfc (u umlaut). A text has at most max_text bytes.
//!
//! Example:
//!   year 0 07:00 WAGE 4.0 120 expect applied
//!   year 0 09:30 TREATMENT 4.0 4 expect applied
//!   year 0 10:00 NAME 4.0 "Haus M\xfcller" expect applied
//!   year 0 13:00 CREST 5 expect refused Taken
//!   year 0 14:00 FEES 15.0 5 10 expect applied
//!   year 0 14:30 INTEREST 15.0 12 expect applied
//!   year 0 15:00 ESCORT 41.0 0 2 expect applied
//!   year 0 15:30 PATROL 41.0 0 4 expect applied
//!   year 0 15:45 PATROLON 41.0 0 1 expect applied
//!   year 0 16:00 RESERVE 41.0 0 2 expect applied
//!   year 0 16:30 RESERVE 41.0 0 5 expect not issued
//!   year 1 06:20 PROFESSION 9 expect applied
//!   year 1 06:30 BUILD 14 0 expect issued
//!   year 1 06:40 HIRE 41.0 expect issued
//!   year 1 07:00 WAGE 99.0 80 expect skipped
//!   year 1 07:30 FLY 4.0 1 expect unparsed
//!   year 1 08:00 WORKORDER 41.0 2 1 expect applied
//!   year 2 14:45 STOCK 14.2 3200000 expect applied
//!   year 2 15:10 CELLAR 6.0 6400 expect applied
//!   year 2 15:20 BUDGET 41.0 5000 expect applied
//!   year 2 15:30 BUYOUT 32.0 expect applied
//!   year 2 15:35 FEAST 4.0 2 -1 expect applied
//!   year 2 15:37 SETTING 41.0 0 60 120 expect applied
//!   year 2 15:40 QUICKSAVE expect issued
//!   year 2 15:45 STORESLOT 50.0 1 expect applied
//!   year 2 15:50 STORECAP 50.0 expect applied
//!   year 2 16:00 COURT 0 expect issued
//!   year 2 16:20 LEVEL 5 expect applied
//!   year 2 16:25 SPOUSE 0 expect applied
//!   year 2 16:30 DIVORCE expect issued
//!
//! A played-back game does not develop as the recorded one did (the AI, the network's timing), so a command may not
//! fit when it is due (no such building any more): the test player then skips it and traces why. A line that does not
//! parse (another build's command, a typo) is skipped as well, and counted.
//!
//! A new command: its name and argument kinds in `commands` (its number is the index + 1, include/testplay.h's TP_<name>,
//! which a test of testplay_c.zig compares), its case in testplay.c.

const std = @import("std");

/// An argument kind: 'b' a building reference <type>.<n> (two values), 'a' one of any owner, 'v' an integer, 't' a
/// text (Step.text, at most one a command). player: it issues a player command (pcmd.h), not a C path's messages.
/// frame: it runs a dialog's code, which waits for the answer to its own message: issued at a frame of the game
/// screen, as a click is (testplay.c tp_Frame), not in the minute's message, and traced again once answered.
pub const Command = struct { name: []const u8, sig: []const u8, player: bool = true, frame: bool = false };

/// the commands; a step's cmd is the index + 1
pub const commands = [_]Command{
    .{ .name = "WAGE", .sig = "bv" },
    .{ .name = "TREATMENT", .sig = "bv" },
    .{ .name = "NAME", .sig = "bt" },
    .{ .name = "CREST", .sig = "v" },
    .{ .name = "FEES", .sig = "bvv" },
    .{ .name = "INTEREST", .sig = "bv" },
    .{ .name = "ESCORT", .sig = "bvv" },
    .{ .name = "PATROL", .sig = "avv" },
    .{ .name = "PATROLON", .sig = "avv" },
    .{ .name = "RESERVE", .sig = "avv" },
    .{ .name = "PROFESSION", .sig = "v" },
    .{ .name = "BUILD", .sig = "vv", .player = false },
    .{ .name = "WORKORDER", .sig = "avv" },
    .{ .name = "HIRE", .sig = "b", .player = false },
    .{ .name = "STOCK", .sig = "av" },
    .{ .name = "CELLAR", .sig = "av" },
    .{ .name = "BUDGET", .sig = "av" },
    .{ .name = "BUYOUT", .sig = "a" },
    .{ .name = "QUICKSAVE", .sig = "", .player = false, .frame = true },
    .{ .name = "STORESLOT", .sig = "bv", .frame = true },
    .{ .name = "STORECAP", .sig = "b", .frame = true },
    .{ .name = "COURT", .sig = "v", .player = false, .frame = true },
    .{ .name = "LEVEL", .sig = "v" },
    .{ .name = "POINTS", .sig = "v" },
    .{ .name = "SPOUSE", .sig = "v" },
    .{ .name = "SICK", .sig = "" },
    .{ .name = "OFFICE", .sig = "v" },
    .{ .name = "DIVORCE", .sig = "", .player = false, .frame = true },
    .{ .name = "MEDICUS", .sig = "", .player = false, .frame = true },
    .{ .name = "INSULT", .sig = "v", .player = false, .frame = true },
    .{ .name = "EMBEZZLE", .sig = "", .player = false, .frame = true },
    .{ .name = "DEPOSE", .sig = "v", .player = false, .frame = true },
    .{ .name = "APPLYOFFICE", .sig = "v", .player = false, .frame = true },
    .{ .name = "DISMISS", .sig = "v", .player = false, .frame = true },
    .{ .name = "FIGHT", .sig = "v", .player = false },
    .{ .name = "HOSTFIGHT", .sig = "vv", .player = false },
    .{ .name = "FEAST", .sig = "avv" },
    .{ .name = "ROOM", .sig = "v" },
    .{ .name = "CONDITION", .sig = "av" },
    .{ .name = "SETTING", .sig = "avvv" },
    .{ .name = "PRODUCE", .sig = "bvv", .frame = true },
    .{ .name = "JOB", .sig = "avv" },
    .{ .name = "HIREWORKER", .sig = "bv" },
    .{ .name = "FIRE", .sig = "bv", .player = false },
    .{ .name = "CART", .sig = "bv" },
    .{ .name = "RENOVATE", .sig = "bv" },
    .{ .name = "UPGRADE", .sig = "bv" },
    .{ .name = "PIECE", .sig = "av" },
    .{ .name = "HISTORY", .sig = "v" },
    .{ .name = "KIDNAP", .sig = "aav", .player = false },
    .{ .name = "ATTACK", .sig = "aav", .player = false },
    .{ .name = "HAUNT", .sig = "avv", .player = false },
    .{ .name = "INVITE", .sig = "bvv", .player = false },
    .{ .name = "PROTECT", .sig = "b", .player = false },
    .{ .name = "ANSWER", .sig = "vv" },
    .{ .name = "MEET", .sig = "aavv", .player = false },
    .{ .name = "PACT", .sig = "v", .player = false },
    .{ .name = "OFFER", .sig = "avv", .player = false },
    .{ .name = "LEASE", .sig = "avv", .player = false },
    .{ .name = "THEFT", .sig = "a", .player = false },
    .{ .name = "RAID", .sig = "aav", .player = false },
    .{ .name = "WATCH", .sig = "aav", .player = false },
    .{ .name = "DEMOLISH", .sig = "a", .player = false },
    .{ .name = "SABOTAGE", .sig = "a", .player = false },
    .{ .name = "DARKCORNER", .sig = "a", .player = false },
    .{ .name = "ROBBERY", .sig = "aav", .player = false },
    .{ .name = "SENTENCE", .sig = "vv", .player = false },
    .{ .name = "THREAT", .sig = "v", .player = false },
    .{ .name = "DENOUNCE", .sig = "vv", .player = false },
    .{ .name = "PAMPHLET", .sig = "v", .player = false },
    .{ .name = "BLACKMAIL", .sig = "vv", .player = false },
    .{ .name = "INTIMIDATE", .sig = "v", .player = false },
    .{ .name = "LOVER", .sig = "v", .player = false },
    .{ .name = "ENDLOVER", .sig = "" },
    .{ .name = "LATEINSULT", .sig = "v", .player = false },
    .{ .name = "TRIAL", .sig = "v", .player = false },
    .{ .name = "CAROUSAL", .sig = "av", .player = false },
    .{ .name = "HEAL", .sig = "bv", .player = false },
    .{ .name = "SHOW", .sig = "v", .player = false },
    .{ .name = "CURSE", .sig = "vv", .player = false },
    .{ .name = "SECRETROOM", .sig = "vv", .player = false },
    .{ .name = "USE", .sig = "vv", .player = false },
    .{ .name = "PEACE", .sig = "" },
    .{ .name = "TRANSPORT", .sig = "bva", .player = false },
    .{ .name = "SELL", .sig = "bv", .player = false },
    .{ .name = "WITHDRAW", .sig = "b", .player = false },
    .{ .name = "RESEARCH", .sig = "av", .player = false },
    .{ .name = "EXTEND", .sig = "bv", .player = false },
    .{ .name = "VISIT", .sig = "av", .player = false, .frame = true },
    .{ .name = "CREDIT", .sig = "av", .player = false },
    .{ .name = "REPAY", .sig = "a", .player = false },
    .{ .name = "PROMOTE", .sig = "bv", .player = false },
    .{ .name = "MESSENGER", .sig = "avv", .player = false },
    .{ .name = "ALCHEMIST", .sig = "v", .player = false, .frame = true },
    .{ .name = "ALCHEMY", .sig = "vv", .player = false },
    .{ .name = "BUYOFFER", .sig = "av", .player = false },
    .{ .name = "EXAM", .sig = "", .player = false },
    .{ .name = "TALENT", .sig = "v", .player = false },
    .{ .name = "DUEL", .sig = "v", .player = false },
    .{ .name = "AFFAIR", .sig = "" },
    .{ .name = "GIFT", .sig = "v" },
    .{ .name = "WEDDING", .sig = "vv", .player = false },
    .{ .name = "SCENE", .sig = "vvv", .player = false },
    .{ .name = "DEATH", .sig = "vvv", .player = false },
    .{ .name = "SPEED", .sig = "v", .player = false },
    .{ .name = "AUCTION", .sig = "bv", .player = false },
    .{ .name = "BID", .sig = "v", .player = false },
    .{ .name = "OFFICEDUEL", .sig = "v", .player = false },
    .{ .name = "MONEY", .sig = "v" },
    .{ .name = "MARKETBUY", .sig = "vvv", .player = false, .frame = true },
    .{ .name = "GUARDFIGHT", .sig = "v", .player = false },
    .{ .name = "LOSSFIGHT", .sig = "vv", .player = false },
    .{ .name = "CAPTURE", .sig = "av", .player = false },
    .{ .name = "AICAPTURE", .sig = "", .player = false },
    .{ .name = "DAMAGED", .sig = "av", .player = false },
    .{ .name = "OPINION", .sig = "bv", .player = false },
    .{ .name = "STAYED", .sig = "b", .player = false },
    .{ .name = "BOMBFIGHT", .sig = "vv", .player = false },
    .{ .name = "CANNON", .sig = "ba", .player = false, .frame = true },
    .{ .name = "LEVELUP", .sig = "a", .player = false },
    .{ .name = "GRAVEMOVE", .sig = "avv", .player = false },
    .{ .name = "RAISE", .sig = "a", .player = false },
    .{ .name = "ROUTE", .sig = "bavv", .player = false },
    .{ .name = "SERMON", .sig = "bv", .player = false },
    .{ .name = "PREACHED", .sig = "", .player = false },
    .{ .name = "MISSION", .sig = "v" },
    .{ .name = "MISSIONEND", .sig = "v" },
    .{ .name = "SLOTS", .sig = "av" },
    .{ .name = "HOSTAGE", .sig = "av" },
    .{ .name = "BLAZE", .sig = "av" },
    .{ .name = "KIDNAPSTART", .sig = "a" },
    .{ .name = "ESCAPE", .sig = "av", .frame = true },
    .{ .name = "EXTINGUISH", .sig = "bvv", .frame = true },
    .{ .name = "SKILLS", .sig = "v" },
};

pub const max_steps = 256;
pub const max_args = 6;
pub const max_text = 31;
/// a step's script line as testplay.c traces it
pub const line_size = 0x100;

/// one step (TPSTEP in include/testplay.h)
pub const Step = extern struct {
    /// the game time in minutes: year * 1440 + hour * 60 + minute
    time: c_uint,
    cmd: c_int,
    nargs: c_int,
    /// the arguments in the order of the signature, a building reference as two values (type, n)
    args: [max_args]c_int,
    /// the text argument, 0-terminated, 0 to the end
    text: [max_text + 1]u8,
};

const minutes_per_hour = 60;
/// a game year is one day of the clock (ai_Clock: year, hour, minute)
const minutes_per_year = 24 * minutes_per_hour;

pub fn timeKey(year: u32, hour: u32, minute: u32) u32 {
    return year * minutes_per_year + hour * minutes_per_hour + minute;
}

/// `year <year> <hh>:<mm>`, the next tokens of t, as the checksum log prints the clock too; its timeKey
pub fn parseTime(t: *std.mem.TokenIterator(u8, .any)) error{BadTime}!u32 {
    const y = t.next() orelse return error.BadTime;
    if (!std.ascii.eqlIgnoreCase(y, "year")) return error.BadTime;
    const year = std.fmt.parseInt(u32, t.next() orelse return error.BadTime, 10) catch return error.BadTime;
    const clock = t.next() orelse return error.BadTime;
    const colon = std.mem.indexOfScalar(u8, clock, ':') orelse return error.BadTime;
    const hour = std.fmt.parseInt(u32, clock[0..colon], 10) catch return error.BadTime;
    const minute = std.fmt.parseInt(u32, clock[colon + 1 ..], 10) catch return error.BadTime;
    if (hour > 23 or minute > 59 or year > 100000) return error.BadTime;
    return timeKey(year, hour, minute);
}

pub const ParseError = error{ BadTime, UnknownCommand, BadArgument, MissingArgument, ExtraArgument };

/// a line's expected outcome (`expect ...`)
pub const Outcome = union(enum) {
    applied,
    /// the error's name
    refused: []const u8,
    not_issued,
    skipped,
    issued,
    unparsed,
};

pub const Expectation = struct {
    /// the line without its expectation
    command: []const u8,
    outcome: ?Outcome,
};

/// the line's trailing `expect <outcome>`, taken off; outcome null when there is none or it is malformed (the
/// command then keeps it and does not parse)
pub fn splitExpect(line: []const u8) Expectation {
    const keyword = "expect";
    const none: Expectation = .{ .command = line, .outcome = null };
    var t = std.mem.tokenizeAny(u8, line, " \t");
    var at: ?usize = null;
    while (t.next()) |word| {
        if (std.ascii.eqlIgnoreCase(word, keyword)) at = t.index - word.len;
    }
    const start = at orelse return none;
    t = std.mem.tokenizeAny(u8, line[start + keyword.len ..], " \t");
    const first = t.next() orelse return none;
    const second = t.next();
    if (t.next() != null) return none;
    const outcome: Outcome = if (std.ascii.eqlIgnoreCase(first, "refused")) blk: {
        const name = second orelse return none;
        for (name) |ch| if (!std.ascii.isAlphanumeric(ch)) return none;
        break :blk .{ .refused = name };
    } else if (std.ascii.eqlIgnoreCase(first, "not")) blk: {
        if (!std.ascii.eqlIgnoreCase(second orelse return none, "issued")) return none;
        break :blk .not_issued;
    } else blk: {
        if (second != null) return none;
        inline for (.{ Outcome.applied, Outcome.skipped, Outcome.issued, Outcome.unparsed }) |o|
            if (std.ascii.eqlIgnoreCase(first, @tagName(o))) break :blk o;
        return none;
    };
    return .{ .command = std.mem.trimEnd(u8, line[0..start], " \t"), .outcome = outcome };
}

pub const Script = struct {
    steps: [max_steps]Step = undefined,
    len: usize = 0,
    /// the next step to run
    next: usize = 0,
    /// the lines skipped (not parsed, or beyond max_steps), and the first of them (1-based, 0: none)
    bad: u32 = 0,
    first_bad: u32 = 0,

    /// the script's steps in the order of their times (one time's steps in the script's order)
    pub fn parse(text: []const u8) Script {
        var s: Script = .{};
        var lines = std.mem.splitScalar(u8, text, '\n');
        var line_no: u32 = 0;
        while (lines.next()) |raw| {
            line_no += 1;
            const line = std.mem.trim(u8, raw, " \t\r");
            if (line.len == 0 or line[0] == '#') continue;
            const step = parseLine(splitExpect(line).command) catch {
                s.skip(line_no);
                continue;
            };
            if (s.len == max_steps) {
                s.skip(line_no);
                continue;
            }
            s.steps[s.len] = step;
            s.len += 1;
        }
        std.sort.insertion(Step, s.steps[0..s.len], {}, earlier);
        return s;
    }

    fn skip(s: *Script, line_no: u32) void {
        if (s.bad == 0) s.first_bad = line_no;
        s.bad += 1;
    }

    fn earlier(_: void, a: Step, b: Step) bool {
        return a.time < b.time;
    }

    pub fn parseLine(line: []const u8) ParseError!Step {
        var t = std.mem.tokenizeAny(u8, line, " \t");
        const time = try parseTime(&t);
        const name = t.next() orelse return error.UnknownCommand;
        var step: Step = .{ .time = time, .cmd = 0, .nargs = 0, .args = @splat(0), .text = @splat(0) };
        const cmd = for (commands, 0..) |c, i| {
            if (std.ascii.eqlIgnoreCase(c.name, name)) {
                step.cmd = @intCast(i + 1);
                break c;
            }
        } else return error.UnknownCommand;
        for (cmd.sig) |kind| {
            if (kind == 't') {
                const rest = t.rest();
                if (rest.len == 0) return error.MissingArgument;
                const n = try parseText(rest, &step.text);
                t.index = t.buffer.len - rest.len + n;
                continue;
            }
            const a = t.next() orelse return error.MissingArgument;
            switch (kind) {
                'b', 'a' => {
                    const dot = std.mem.indexOfScalar(u8, a, '.') orelse return error.BadArgument;
                    step.args[@intCast(step.nargs)] = std.fmt.parseInt(c_int, a[0..dot], 10) catch return error.BadArgument;
                    step.args[@intCast(step.nargs + 1)] = std.fmt.parseInt(c_int, a[dot + 1 ..], 10) catch return error.BadArgument;
                    step.nargs += 2;
                },
                else => {
                    step.args[@intCast(step.nargs)] = std.fmt.parseInt(c_int, a, 10) catch return error.BadArgument;
                    step.nargs += 1;
                },
            }
        }
        if (t.next() != null) return error.ExtraArgument;
        return step;
    }

    /// the quoted text at the start of s into out (0 to its end); the bytes it takes, up to a blank or the end
    fn parseText(s: []const u8, out: *[max_text + 1]u8) ParseError!usize {
        if (s[0] != '"') return error.BadArgument;
        var len: usize = 0;
        var i: usize = 1;
        while (true) {
            if (i >= s.len) return error.BadArgument;
            var ch = s[i];
            i += 1;
            switch (ch) {
                '"' => break,
                '\\' => {
                    if (i >= s.len) return error.BadArgument;
                    const e = s[i];
                    i += 1;
                    switch (e) {
                        '"', '\\' => ch = e,
                        'x' => {
                            if (i + 2 > s.len) return error.BadArgument;
                            ch = std.fmt.parseInt(u8, s[i .. i + 2], 16) catch return error.BadArgument;
                            if (ch == 0) return error.BadArgument;
                            i += 2;
                        },
                        else => return error.BadArgument,
                    }
                },
                else => if (ch < ' ') return error.BadArgument,
            }
            if (len == max_text) return error.BadArgument;
            out[len] = ch;
            len += 1;
        }
        if (i < s.len and s[i] != ' ' and s[i] != '\t') return error.BadArgument;
        return i;
    }

    /// the next step due by time (its time <= time), taken; null when none is due
    pub fn due(s: *Script, time: u32) ?Step {
        if (s.next >= s.len or s.steps[s.next].time > time) return null;
        s.next += 1;
        return s.steps[s.next - 1];
    }
};

/// a timeKey as `year <year> <hh>:<mm>`
pub fn writeTime(w: *std.Io.Writer, time: u32) std.Io.Writer.Error!void {
    try w.print("year {d} {d:0>2}:{d:0>2}", .{ time / minutes_per_year, time % minutes_per_year / minutes_per_hour, time % minutes_per_hour });
}

/// the script line of a step (without the line end); error.NoSpaceLeft when buf is too short
pub fn format(buf: []u8, step: Step) ![]u8 {
    if (step.cmd < 1 or step.cmd > commands.len) return error.UnknownCommand;
    const cmd = commands[@intCast(step.cmd - 1)];
    var w: std.Io.Writer = .fixed(buf);
    try writeTime(&w, step.time);
    try w.print(" {s}", .{cmd.name});
    var i: usize = 0;
    for (cmd.sig) |kind| {
        switch (kind) {
            'b', 'a' => {
                try w.print(" {d}.{d}", .{ step.args[i], step.args[i + 1] });
                i += 2;
            },
            't' => {
                try w.writeAll(" \"");
                for (std.mem.sliceTo(&step.text, 0)) |ch| switch (ch) {
                    '"', '\\' => try w.print("\\{c}", .{ch}),
                    ' '...'!', '#'...'[', ']'...'~' => try w.writeByte(ch),
                    else => try w.print("\\x{x:0>2}", .{ch}),
                };
                try w.writeByte('"');
            },
            else => {
                try w.print(" {d}", .{step.args[i]});
                i += 1;
            },
        }
    }
    return w.buffered();
}

test "a script parses into steps in time order" {
    var s = Script.parse(
        \\# a test
        \\year 0 09:30 treatment 4.0 4
        \\
        \\year 0 07:00 WAGE 4.0 120
        \\Year 1 06:05 Wage 14.2 70
    );
    try std.testing.expectEqual(@as(usize, 3), s.len);
    try std.testing.expectEqual(@as(u32, 0), s.bad);
    try std.testing.expectEqual(@as(?Step, null), s.due(timeKey(0, 6, 59)));
    const a = s.due(timeKey(0, 7, 0)).?;
    try std.testing.expectEqual(@as(c_int, 1), a.cmd);
    try std.testing.expectEqual(@as(c_int, 3), a.nargs);
    try std.testing.expectEqual([3]c_int{ 4, 0, 120 }, a.args[0..3].*);
    try std.testing.expectEqual(@as(?Step, null), s.due(timeKey(0, 9, 29)));
    try std.testing.expectEqual(@as(c_int, 2), s.due(timeKey(5, 0, 0)).?.cmd);
    const c = s.due(timeKey(5, 0, 0)).?;
    try std.testing.expectEqual(timeKey(1, 6, 5), c.time);
    try std.testing.expectEqual([3]c_int{ 14, 2, 70 }, c.args[0..3].*);
    try std.testing.expectEqual(@as(?Step, null), s.due(timeKey(5, 0, 0)));
}

test "steps of one time keep their order" {
    var s = Script.parse("year 0 10:00 WAGE 4.0 60\nyear 0 08:00 TREATMENT 4.0 1\r\nyear 0 10:00 TREATMENT 4.0 3\n");
    const t = timeKey(0, 10, 0);
    try std.testing.expectEqual(@as(c_int, 2), s.due(t).?.cmd);
    try std.testing.expectEqual(@as(c_int, 1), s.due(t).?.cmd);
    try std.testing.expectEqual(@as(c_int, 3), s.due(t).?.args[2]);
}

test "bad lines are skipped and counted" {
    const s = Script.parse("year 0 10:00 FLY 4.0 3\nyear 0 25:00 WAGE 4.0 1\nyear 0 10:00 WAGE 4 1\n" ++
        "year 0 10:00 WAGE 4.0\nyear 0 10:00 WAGE 4.0 1 2\nyear 0 10:00 WAGE 4.0 100\n10:00 WAGE 4.0 1\n");
    try std.testing.expectEqual(@as(usize, 1), s.len);
    try std.testing.expectEqual(@as(u32, 6), s.bad);
    try std.testing.expectEqual(@as(u32, 1), s.first_bad);
}

test "a formatted step parses back to itself" {
    var buf: [128]u8 = undefined;
    const step: Step = .{ .time = timeKey(2, 7, 5), .cmd = 1, .nargs = 3, .args = .{ 4, 1, 135, 0, 0, 0 }, .text = @splat(0) };
    const line = try format(&buf, step);
    try std.testing.expectEqualStrings("year 2 07:05 WAGE 4.1 135", line);
    try std.testing.expectEqual(step, try Script.parseLine(line));
    try std.testing.expectError(error.UnknownCommand, format(&buf, .{ .time = 0, .cmd = commands.len + 1, .nargs = 0, .args = @splat(0), .text = @splat(0) }));
}

test "a building of any owner: written and read as a building" {
    var buf: [128]u8 = undefined;
    const step = try Script.parseLine("year 0 15:30 patrol 41.2 1 3");
    try std.testing.expectEqual(@as(c_int, 4), step.nargs);
    try std.testing.expectEqual([4]c_int{ 41, 2, 1, 3 }, step.args[0..4].*);
    try std.testing.expectEqualStrings("year 0 15:30 PATROL 41.2 1 3", try format(&buf, step));
    try std.testing.expectError(error.BadArgument, Script.parseLine("year 0 15:30 PATROL 41 1 3"));
}

test "values only: a profession, a building's type and site" {
    var buf: [128]u8 = undefined;
    const step = try Script.parseLine("year 1 06:30 build 14 2");
    try std.testing.expectEqual(@as(c_int, 2), step.nargs);
    try std.testing.expectEqual([2]c_int{ 14, 2 }, step.args[0..2].*);
    try std.testing.expectEqualStrings("year 1 06:30 BUILD 14 2", try format(&buf, step));
    try std.testing.expectEqual(@as(c_int, 1), (try Script.parseLine("year 1 06:20 PROFESSION 9")).nargs);
    try std.testing.expectError(error.BadArgument, Script.parseLine("year 1 06:30 BUILD 14.0 2"));
}

test "a computer's message: two buildings and a count, or one building" {
    var buf: [128]u8 = undefined;
    const watch = try Script.parseLine("year 2 17:10 watch 45.0 71.0 1");
    try std.testing.expectEqual(@as(c_int, 5), watch.nargs);
    try std.testing.expectEqual([5]c_int{ 45, 0, 71, 0, 1 }, watch.args[0..5].*);
    try std.testing.expectEqualStrings("year 2 17:10 WATCH 45.0 71.0 1", try format(&buf, watch));
    const demolish = try Script.parseLine("year 2 17:00 Demolish 50.1");
    try std.testing.expectEqual(@as(c_int, 2), demolish.nargs);
    try std.testing.expect(!commands[@intCast(demolish.cmd - 1)].player);
    try std.testing.expectEqualStrings("year 2 17:00 DEMOLISH 50.1", try format(&buf, demolish));
    try std.testing.expectError(error.ExtraArgument, Script.parseLine("year 2 17:00 DEMOLISH 50.1 1"));
    try std.testing.expectError(error.MissingArgument, Script.parseLine("year 2 17:10 WATCH 45.0 71.0"));
    const robbery = try Script.parseLine("year 2 17:20 robbery 39.0 5.0 2");
    try std.testing.expectEqual([5]c_int{ 39, 0, 5, 0, 2 }, robbery.args[0..5].*);
    try std.testing.expectEqualStrings("year 2 17:20 ROBBERY 39.0 5.0 2", try format(&buf, robbery));
    const sentence = try Script.parseLine("year 0 11:00 sentence 1 3");
    try std.testing.expect(!commands[@intCast(sentence.cmd - 1)].player);
    try std.testing.expectEqualStrings("year 0 11:00 SENTENCE 1 3", try format(&buf, sentence));
    const denounce = try Script.parseLine("year 0 11:10 denounce 1 0");
    try std.testing.expect(!commands[@intCast(denounce.cmd - 1)].player);
    try std.testing.expectEqualStrings("year 0 11:10 DENOUNCE 1 0", try format(&buf, denounce));
    const endlover = try Script.parseLine("year 0 11:20 EndLover");
    try std.testing.expectEqual(@as(c_int, 0), endlover.nargs);
    try std.testing.expectEqualStrings("year 0 11:20 ENDLOVER", try format(&buf, endlover));
    try std.testing.expectError(error.MissingArgument, Script.parseLine("year 0 11:30 BLACKMAIL 1"));
    const sabotage = try Script.parseLine("year 2 17:30 Sabotage 47.0");
    try std.testing.expect(!commands[@intCast(sabotage.cmd - 1)].player);
    try std.testing.expectEqualStrings("year 2 17:30 SABOTAGE 47.0", try format(&buf, sabotage));
    const corner = try Script.parseLine("year 2 17:40 darkcorner 53.0");
    try std.testing.expectEqualStrings("year 2 17:40 DARKCORNER 53.0", try format(&buf, corner));
    try std.testing.expectError(error.BadArgument, Script.parseLine("year 2 17:40 DARKCORNER 53"));
}

test "a dialog's command: without arguments, issued at a frame" {
    var buf: [128]u8 = undefined;
    const step = try Script.parseLine("year 2 15:40 quicksave");
    try std.testing.expectEqual(@as(c_int, 0), step.nargs);
    try std.testing.expectEqualStrings("year 2 15:40 QUICKSAVE", try format(&buf, step));
    try std.testing.expectError(error.ExtraArgument, Script.parseLine("year 2 15:40 QUICKSAVE 1"));
    const slot = try Script.parseLine("year 0 09:30 STORESLOT 50.0 1");
    try std.testing.expect(commands[@intCast(slot.cmd - 1)].frame);
    try std.testing.expect(commands[@intCast(slot.cmd - 1)].player);
    try std.testing.expect(!commands[@intCast((try Script.parseLine("year 0 09:30 WAGE 4.0 1")).cmd - 1)].frame);
}

test "a text: quoted, escaped, its bytes" {
    var s = Script.parse("year 0 10:00 NAME 4.0 \"Haus M\\xfcller\"\n" ++
        "year 0 11:00 name 4.1 \"\"   \n" ++
        "year 0 12:00 NAME 4.2 \"a \\\"b\\\" \\\\ #\"\n");
    try std.testing.expectEqual(@as(usize, 3), s.len);
    try std.testing.expectEqual(@as(u32, 0), s.bad);
    const a = s.due(timeKey(0, 10, 0)).?;
    try std.testing.expectEqual(@as(c_int, 3), a.cmd);
    try std.testing.expectEqual(@as(c_int, 2), a.nargs);
    try std.testing.expectEqualStrings("Haus M\xfcller", std.mem.sliceTo(&a.text, 0));
    try std.testing.expectEqualSlices(u8, &@as([20]u8, @splat(0)), a.text[12..]);
    try std.testing.expectEqualStrings("", std.mem.sliceTo(&s.due(timeKey(0, 11, 0)).?.text, 0));
    try std.testing.expectEqualStrings("a \"b\" \\ #", std.mem.sliceTo(&s.due(timeKey(0, 12, 0)).?.text, 0));
}

test "bad texts are skipped" {
    const s = Script.parse("year 0 10:00 NAME 4.0\n" ++ // missing
        "year 0 10:00 NAME 4.0 Haus\n" ++ // no quotes
        "year 0 10:00 NAME 4.0 \"Haus\n" ++ // no end
        "year 0 10:00 NAME 4.0 \"Haus\"x\n" ++ // no blank after it
        "year 0 10:00 NAME 4.0 \"Haus\" x\n" ++ // an extra argument
        "year 0 10:00 NAME 4.0 \"\\x00\"\n" ++ // a 0
        "year 0 10:00 NAME 4.0 \"\\xg0\"\n" ++ // not hex
        "year 0 10:00 NAME 4.0 \"\\n\"\n" ++ // an unknown escape
        "year 0 10:00 NAME 4.0 \"a\tb\"\n" ++ // a raw control character
        "year 0 10:00 NAME 4.0 \"aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa\"\n" ++ // 32 bytes
        "year 0 10:00 NAME 4.0 \"aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa\"\n"); // 31: taken
    try std.testing.expectEqual(@as(usize, 1), s.len);
    try std.testing.expectEqual(@as(u32, 10), s.bad);
}

test "a formatted text parses back to itself" {
    var buf: [256]u8 = undefined;
    var step: Step = .{ .time = timeKey(0, 8, 30), .cmd = 3, .nargs = 2, .args = .{ 4, 0, 0, 0, 0, 0 }, .text = @splat(0) };
    const texts = [_][]const u8{ "", "Haus M\xfcller", "a \"b\" \\ #~", "\x01\x7f\x80\xff", "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa" };
    for (texts) |t| {
        step.text = @splat(0);
        @memcpy(step.text[0..t.len], t);
        const line = try format(&buf, step);
        try std.testing.expectEqual(step, try Script.parseLine(line));
    }
    step.text = @splat(0);
    @memcpy(step.text[0..15], "Haus M\xfcller \"1\"");
    try std.testing.expectEqualStrings("year 0 08:30 NAME 4.0 \"Haus M\\xfcller \\\"1\\\"\"", try format(&buf, step));
}

test "an expectation is taken off the line's end" {
    const a = splitExpect("year 0 07:00 WAGE 4.0 120 expect applied");
    try std.testing.expectEqualStrings("year 0 07:00 WAGE 4.0 120", a.command);
    try std.testing.expectEqual(Outcome.applied, a.outcome.?);
    const r = splitExpect("year 0 13:00 CREST 1\tEXPECT Refused Taken ");
    try std.testing.expectEqualStrings("year 0 13:00 CREST 1", r.command);
    try std.testing.expectEqualStrings("Taken", r.outcome.?.refused);
    try std.testing.expectEqual(Outcome.not_issued, splitExpect("year 0 13:30 CREST 8 expect not issued").outcome.?);
    try std.testing.expectEqual(Outcome.skipped, splitExpect("year 0 10:00 WAGE 99.3 80 expect skipped").outcome.?);
    try std.testing.expectEqual(Outcome.issued, splitExpect("year 1 06:30 BUILD 14 0 expect issued").outcome.?);
    try std.testing.expectEqual(Outcome.unparsed, splitExpect("year 0 10:30 FLY 4.0 1 expect unparsed").outcome.?);
    const n = splitExpect("year 0 11:00 NAME 4.0 \"expect applied\" expect applied");
    try std.testing.expectEqualStrings("year 0 11:00 NAME 4.0 \"expect applied\"", n.command);
}

test "a missing or malformed expectation stays on the line" {
    const lines = [_][]const u8{
        "year 0 07:00 WAGE 4.0 120",
        "year 0 07:00 WAGE 4.0 120 expect",
        "year 0 07:00 WAGE 4.0 120 expect done",
        "year 0 07:00 WAGE 4.0 120 expect refused",
        "year 0 07:00 WAGE 4.0 120 expect refused Not-Owner",
        "year 0 07:00 WAGE 4.0 120 expect not applied",
        "year 0 07:00 WAGE 4.0 120 expect applied now",
        "year 0 11:00 NAME 4.0 \"x expect applied\"",
    };
    for (lines) |line| {
        const e = splitExpect(line);
        try std.testing.expectEqual(@as(?Outcome, null), e.outcome);
        try std.testing.expectEqualStrings(line, e.command);
    }
    const s = Script.parse("year 0 07:00 WAGE 4.0 120 expect done\nyear 0 08:00 WAGE 4.0 90 expect applied\n");
    try std.testing.expectEqual(@as(usize, 1), s.len);
    try std.testing.expectEqual(@as(u32, 1), s.first_bad);
}

test "a time as the checksum log prints it" {
    var t = std.mem.tokenizeAny(u8, "year 2 19:27 total=7e8c", " ");
    try std.testing.expectEqual(timeKey(2, 19, 27), try parseTime(&t));
    var bad = std.mem.tokenizeAny(u8, "# reguildx netsum 1", " ");
    try std.testing.expectError(error.BadTime, parseTime(&bad));
    var buf: [32]u8 = undefined;
    var w: std.Io.Writer = .fixed(&buf);
    try writeTime(&w, timeKey(2, 7, 5));
    try std.testing.expectEqualStrings("year 2 07:05", w.buffered());
}
