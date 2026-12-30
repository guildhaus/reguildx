/* ai.h's records other units need without the rest of ai.h: the game time (mission_types.h's MISSION)
   and the offer row (f3gm.c's gm_Offers_xx7), the goods list AIGOODSLIST f3gm.c fills: types only. ai.h includes it. */
#ifndef AI_TYPES_H
#define AI_TYPES_H

#include <stddef.h>
/* the offset of member m in record T, as the network field messages (cm_SendSetField, cm_AddFieldDelta...) name a
   field */
#define AI_FIELD(T, m) ((unsigned int)offsetof(T, m))
#include "d3_types.h" /* D3VECTOR */
#include "world.h"    /* AITIME */
#include "he_tail_types.h" /* AITRIALAT, G14MSG, HEWALKSLOT */
/* the AI's desires, by their names in ai_method_addon.ini (amt_ai.c ai_GetDesireByName): AICHAR.desires, the
   avatar's GVAVATAR.desires, the actions' weights (AIACT.w1 .. w3) */
#define AI_DESIRE_APS 0
#define AI_DESIRE_UNVERSEHRTHEIT 1
#define AI_DESIRE_WOHNUNG 2
#define AI_DESIRE_GELD 3
#define AI_DESIRE_BERUF 4
#define AI_DESIRE_VERGNUEGEN 5
#define AI_DESIRE_ANSEHEN 6
#define AI_DESIRE_AMT 7
#define AI_DESIRE_BILDUNG 8
#define AI_DESIRE_RECHTSCHAFFENHEIT 9
#define AI_DESIRE_GEMEINHEIT 10
#define AI_DESIRE_SICHERHEIT 11
#define AI_DESIRE_FORTPFLANZUNG 12
#define AI_DESIRE_TRAEGHEIT 13 /* the inertia: it holds the current desire against a stronger one (ai_GrowDesires) */
#define AI_DESIRES 14
/* a desire of a character: each step value = value + growth - decay * value, kept in 0 .. 1000 (ai_GrowDesires);
   growth also stands for the character's bent (the laws' callbacks weigh growth - 2) */
typedef struct AIDESIRE {
  float growth;
  float decay; /* growth * 0.001 for an avatar's (gv_AllocAvatar) */
  float value;
} AIDESIRE;
/* the object prototypes (the goods, rooms, carts, devices ..: an AIOBJ.id / ai_Goods index), one define per record
   of Data/A_Obj.dat (0x2dc records of 0x41 bytes, gm_LoadTables; the record's index is the id). The names are the
   game's own: "ob_" and the record's name (+0x01) upper-cased, as its scene objects ("ob_BOMBE", f3init.c), the
   alchemist file ("ob_NULL", ahm.c) and the history scripts (ob_GOLDKETTE) write them; that the original's sources
   had them as these defines is ours. They stand here and not in a header of their own: one more included file moves
   VC6's code in units that do not use them (tutchap.c's ai_TutorialInitChapter3; a define costs nothing). */
#define ob_NULL                             0x000
#define ob_KANALISATION                     0x001
#define ob_BRENNESSELN                      0x002
#define ob_EISENTUER                        0x003
#define ob_OFFENES_FEUER                    0x004
#define ob_KAMIN                            0x005
#define ob_VERTAEFELUNG                     0x006
#define ob_TAPETEN                          0x007
#define ob_PORTAL                           0x008
#define ob_SEKRETARIAT                      0x009
#define ob_WINTERGARTEN                     0x00a
#define ob_PERSONALTRAKT                    0x00b
#define ob_EINFRIEDUNG                      0x00c
#define ob_RASEN                            0x00d
#define ob_HECKEN                           0x00e
#define ob_STATUEN                          0x00f
#define ob_SPRINGBRUNNEN                    0x010
#define ob_PAVILLON                         0x011
#define ob_WOHN_UND_SCHLAFRAUM              0x012
#define ob_ARBEITSZIMMER                    0x013
#define ob_HINTERZIMMER                     0x014
#define ob_BIBLIOTHEK                       0x015
#define ob_WEINKELLER                       0x016
#define ob_SALON                            0x017
#define ob_MUSIKZIMMER                      0x018
#define ob_STROHMATTE                       0x019
#define ob_HOLZBETT                         0x01a
#define ob_SCHREIBPULT                      0x01b
#define ob_KERZE                            0x01c
#define ob_OELLAMPE                         0x01d
#define ob_SCRIPTORIUMSLEUCHTER             0x01e
#define ob_LAGERHAUS_ARBEITSRAUM            0x01f
#define ob_FLASCHENZUG                      0x020
#define ob_PEITSCHE                         0x021
#define ob_STOCK_MIT_KAROTTE                0x022
#define ob_DEICHSEL_EINSPAENNIG             0x023
#define ob_DEICHSEL_ZWEISPAENNIG            0x024
#define ob_DEICHSEL_VIERSPAENNIG            0x025
#define ob_AXTSTAENDER                      0x026
#define ob_SAEGEWERK                        0x027
#define ob_WURZELHACKE                      0x028
#define ob_ZWEIMANNSAEGE                    0x029
#define ob_LAGERFLAECHE                     0x02a
#define ob_PLANE                            0x02b
#define ob_ARBEITERHUETTE                   0x02c
#define ob_VORARBEITERHUETTE                0x02d
#define ob_GELDSCHRANK                      0x02e
#define ob_STEINKARRE                       0x02f
#define ob_BAUGERUEST                       0x030
#define ob_HEBEKRAN                         0x031
#define ob_PERSONALBUCH                     0x032
#define ob_SOELDNERHUETTE                   0x033
#define ob_ZIELSCHEIBE                      0x034
#define ob_STROHPUPPE                       0x035
#define ob_GRUBENBELEUCHTUNG                0x036
#define ob_MINENSTOLLEN                     0x037
#define ob_STUETZBALKEN                     0x038
#define ob_GRUBENHUNDEKAEFIG                0x039
#define ob_LORE                             0x03a
#define ob_ZIEGELFORM                       0x03b
#define ob_ZIEGELBRENNOFEN                  0x03c
#define ob_KOELNISCHE_MARK                  0x03d
#define ob_TALER                            0x03e
#define ob_GULDEN                           0x03f
#define ob_DUKAT                            0x040
#define ob_PFUND_PFENNIGE                   0x041
#define ob_LIVRE_TOURNOIS                   0x042
#define ob_FRANC                            0x043
#define ob_MARK_LUEBISCH                    0x044
#define ob_PFUND                            0x045
#define ob_FLORINT                          0x046
#define ob_SOVEREIGN                        0x047
#define ob_UNITE                            0x048
#define ob_GUINEE                           0x049
#define ob_LIRA_GROSSORUM                   0x04a
#define ob_VENEZISCHER_DUKAT                0x04b
#define ob_DOLLAR                           0x04c
#define ob_DIEBESGILDE_GANGSYSTEM           0x04d
#define ob_ABSTUETZBALKEN                   0x04e
#define ob_VERMAUERUNG                      0x04f
#define ob_HORCHPOSTEN                      0x050
#define ob_TAEUSCHUNGS_TRUHE                0x051
#define ob_ILLUSIONSWAND                    0x052
#define ob_FALLE                            0x053
#define ob_DIEBESGILDE_AUFENTHALTSRAUM      0x054
#define ob_WEINFASS                         0x055
#define ob_LAGERFEUER                       0x056
#define ob_VORHANG_FUER_CHEF                0x057
#define ob_MITARBEITER_DES_MONATS           0x058
#define ob_SEKRETAER_AUFSATZ                0x059
#define ob_DIEBES_BRIEFPAPIER               0x05a
#define ob_INFORMATIONSPERGAMENT            0x05b
#define ob_DIEBESGILDE_LAGERRAUM            0x05c
#define ob_INNENRAUM_BRUNNEN                0x05d
#define ob_HEILBRUNNEN                      0x05e
#define ob_SCHATZTRUHE                      0x05f
#define ob_DIEBESGILDE_TRAININGSRAUM        0x060
#define ob_KUGEL_UND_PULVER_SAECKCHEN       0x061
#define ob_PULVERFASS                       0x062
#define ob_KOSTUEMTRUHE                     0x063
#define ob_REGAL_GEDICHTBAENDE              0x064
#define ob_DIEBESGILDE_GEFAENGNIS           0x065
#define ob_PATRIZIERBETT                    0x066
#define ob_WACHTISCH                        0x067
#define ob_GITTER                           0x068
#define ob_KETTENFESSEL                     0x069
#define ob_FELDBETT                         0x06a
#define ob_WASCHSCHUESSEL                   0x06b
#define ob_FLUCHTGANG                       0x06c
#define ob_MEISTERBRIEF                     0x06d
#define ob_STROHLAGER                       0x06e
#define ob_SCHILD_DIEBESGILDE               0x06f
#define ob_SCHILD_GEFAENGNIS                0x070
#define ob_SCHILD_LAGERHAUS                 0x071
#define ob_SCHILD_STADTWACHE                0x072
#define ob_SCHILD_SCHMIEDE                  0x073
#define ob_SCHMIEDE_ARBEITSRAUM             0x074
#define ob_AMBOSS                           0x075
#define ob_SCHMIEDEHAMMER                   0x076
#define ob_ESSE                             0x077
#define ob_WASSERBOTTICH                    0x078
#define ob_SCHUERZE                         0x079
#define ob_ZANGE                            0x07a
#define ob_GUSSFORM                         0x07b
#define ob_GIESSKELLE                       0x07c
#define ob_ENTGRATER                        0x07d
#define ob_BESEN                            0x07e
#define ob_BLASEBALG                        0x07f
#define ob_SCHMIEDEOFEN                     0x080
#define ob_EISENSCHWAMM                     0x081
#define ob_EISENSCHNEIDER                   0x082
#define ob_VERSIEGELER                      0x083
#define ob_SCHILD_TISCHLER                  0x084
#define ob_TISCHLEREI_ARBEITSRAUM           0x085
#define ob_MESSER                           0x086
#define ob_TISCHLERHAMMER                   0x087
#define ob_SAEGE                            0x088
#define ob_HOBEL                            0x089
#define ob_LEIMTOPF                         0x08a
#define ob_SCHRAUBZWINGE                    0x08b
#define ob_HOBELBANK                        0x08c
#define ob_ZOLLSTOCK                        0x08d
#define ob_LOT                              0x08e
#define ob_FEILE                            0x08f
#define ob_MECHANISCHE_SAEGE                0x090
#define ob_MARKTPLATZ_ARBEITSRAUM           0x091
#define ob_MARKTSTAND_TISCHLER_SCHMIEDE     0x092
#define ob_MARKTSTAND_STEINMETZ_WIRT        0x093
#define ob_MARKTSTAND_PARFUM_KRAEUTER       0x094
#define ob_MARKTSTAND_ROHSTOFFE             0x095
#define ob_MARKTSTAND_IMPORTEUR             0x096
#define ob_MARKTSTAND_KIRCHE                0x097
#define ob_SCHWARZES_BRETT                  0x098
#define ob_TRIBUENE                         0x099
#define ob_SCHILD_STEINMETZ                 0x09a
#define ob_STEINMETZ_ARBEITSRAUM            0x09b
#define ob_HAMMER_UND_MEISSEL               0x09c
#define ob_MAURERKELLE                      0x09d
#define ob_LEITER                           0x09e
#define ob_WASSEREIMER                      0x09f
#define ob_SCHUBKARRE                       0x0a0
#define ob_EISENBUERSTE                     0x0a1
#define ob_DRAHTSAEGE                       0x0a2
#define ob_KUEHLZUFLUSS                     0x0a3
#define ob_SCHILD_GELDLEIHE                 0x0a4
#define ob_GELDLEIHE_ARBEITSRAUM            0x0a5
#define ob_FENSTERGITTER                    0x0a6
#define ob_GARDINE                          0x0a7
#define ob_BESUCHERSTUHL                    0x0a8
#define ob_BESUCHERSESSEL                   0x0a9
#define ob_WEINFLASCHE_UND_GLAESER          0x0aa
#define ob_KASSE                            0x0ab
#define ob_EISENSCHRANK                     0x0ac
#define ob_WANDGEMAELDE                     0x0ad
#define ob_RICHTSCHWERT                     0x0ae
#define ob_RICHTAXT                         0x0af
#define ob_GALGEN                           0x0b0
#define ob_KREUZ                            0x0b1
#define ob_SCHEITERHAUFEN                   0x0b2
#define ob_EXEKUTIONSKANONE                 0x0b3
#define ob_GUILLOTINE                       0x0b4
#define ob_LOGE                             0x0b5
#define ob_WAAGE                            0x0b6
#define ob_GEFAENGNIS_WACHRAUM              0x0b7
#define ob_GEFANGENENLITERATUR              0x0b8
#define ob_KERKERPLAN                       0x0b9
#define ob_GEFAENGNIS_ZELLE                 0x0ba
#define ob_GEFAENGNIS_FOLTERKAMMER          0x0bb
#define ob_DAUMENSCHRAUBEN                  0x0bc
#define ob_SPANISCHE_STIEFEL                0x0bd
#define ob_NEUNSCHWAENZIGE_PEITSCHE         0x0be
#define ob_ESSE_UND_BRANDEISEN              0x0bf
#define ob_EISWASSERTROPFER                 0x0c0
#define ob_HAENGENDER_KAEFIG                0x0c1
#define ob_STRECKBANK                       0x0c2
#define ob_BRUNNENEIMER_NORMAL              0x0c3
#define ob_BRUNNENEIMER_EISEN               0x0c4
#define ob_SCHWEINEMAGEN                    0x0c5
#define ob_KUHMAGEN                         0x0c6
#define ob_BRUNNENSEIL                      0x0c7
#define ob_BRUNNENKETTE                     0x0c8
#define ob_HEILIGENFIGUR                    0x0c9
#define ob_WEIHPLAKETTE_1                   0x0ca
#define ob_WEIHPLAKETTE_2                   0x0cb
#define ob_WEIHPLAKETTE_3                   0x0cc
#define ob_WEIHPLAKETTE_4                   0x0cd
#define ob_SCHILD_KRAEUTERLADEN             0x0ce
#define ob_KRAEUTERLADEN_ARBEITSRAUM        0x0cf
#define ob_KRAEUTERREGAL                    0x0d0
#define ob_SCHWERER_VORHANG                 0x0d1
#define ob_MEDIZINFAESSCHEN                 0x0d2
#define ob_VITRINE                          0x0d3
#define ob_TROCKENBUCH                      0x0d4
#define ob_MOERSER_UND_STEMPEL              0x0d5
#define ob_KRAEUTERLADEN_LABOR              0x0d6
#define ob_GIFTFAESSCHEN                    0x0d7
#define ob_SCHRAUBPRESSE                    0x0d8
#define ob_SUDERHITZER                      0x0d9
#define ob_CHEMIKALIENKASTEN                0x0da
#define ob_DESTILLIERKOLBEN                 0x0db
#define ob_GEHEIMFACH                       0x0dc
#define ob_KRAEUTERLADEN_MODRIGER_KELLER    0x0dd
#define ob_TEICH                            0x0de
#define ob_FLIEGENGLAS                      0x0df
#define ob_KLOAKENZUGANG                    0x0e0
#define ob_PILZKULTUR                       0x0e1
#define ob_DACHBALKEN                       0x0e2
#define ob_TERRARIUM                        0x0e3
#define ob_SCHILD_KIRCHE                    0x0e4
#define ob_KIRCHE_ARBEITSRAUM               0x0e5
#define ob_KATHEDRALE_ARBEITSRAUM           0x0e6
#define ob_KIRCHENKREUZ                     0x0e7
#define ob_SPENDENKAESTCHEN                 0x0e8
#define ob_WEIHWASSERBECKEN                 0x0e9
#define ob_HOLZBANK                         0x0ea
#define ob_POLSTERBANK                      0x0eb
#define ob_KANZEL                           0x0ec
#define ob_ALTAR                            0x0ed
#define ob_ORGEL                            0x0ee
#define ob_LICHTGADEN                       0x0ef
#define ob_KIRCHE_ALTARRAUM                 0x0f0
#define ob_MARIENBILD                       0x0f1
#define ob_KIRCHE_BEICHTSTUHLRAUM           0x0f2
#define ob_KIRCHE_GLOCKENTURMRAUM           0x0f3
#define ob_GLOCKE                           0x0f4
#define ob_EISENAUFHAENGUNG                 0x0f5
#define ob_GROSSE_GLOCKE                    0x0f6
#define ob_KIRCHE_SCRIPTORIUM               0x0f7
#define ob_BUCHVITRINE                      0x0f8
#define ob_FARBENKASTEN                     0x0f9
#define ob_SETZKASTEN                       0x0fa
#define ob_MUSTERBUCH                       0x0fb
#define ob_DRUCKERPRESSE                    0x0fc
#define ob_AUSSEN_RAUM                      0x0fd
#define ob_ROHSTOFFVORKOMMEN                0x0fe
#define ob_POTENTIAL                        0x0ff
#define ob_WILDSCHWEINSPIESS                0x100
#define ob_RUMFASS                          0x101
#define ob_AUSGUCK                          0x102
#define ob_TARNUNG_ABZWEIGUNG               0x103
#define ob_TARNUNG_TORBOGEN                 0x104
#define ob_ABWEHRSTELLUNG                   0x105
#define ob_AUSGUCK_UPGRADE                  0x106
#define ob_CHEFZELT                         0x107
#define ob_MASKE_DES_ZORRO                  0x108
#define ob_RAEUBERZELT                      0x109
#define ob_FLUCHTHUETTE                     0x10a
#define ob_FLUCHTSEIL                       0x10b
#define ob_SPROSSEN                         0x10c
#define ob_RUTSCHE                          0x10d
#define ob_RATHAUS_HALLE                    0x10e
#define ob_MARMORWAPPEN                     0x10f
#define ob_RATHAUS_SEKRETARIAT              0x110
#define ob_GESETZBUCH_STRAFRECHT            0x111
#define ob_GESETZBUCH_STEUERN               0x112
#define ob_GESETZBUCH_VERFASSUNG            0x113
#define ob_RATHAUS_SITZUNGSSAAL             0x114
#define ob_STADTKASSE                       0x115
#define ob_LAGERFLAECHE_ALLGEMEIN           0x116
#define ob_SCHILD_PARFUMEUR                 0x117
#define ob_PARFUMERIE_ARBEITSRAUM           0x118
#define ob_PARFUMREGAL                      0x119
#define ob_MISCHGEFAESS                     0x11a
#define ob_MESSBECHER                       0x11b
#define ob_MOERSER                          0x11c
#define ob_SPATEL                           0x11d
#define ob_PIPETTE                          0x11e
#define ob_SCHILD_WIRTSHAUS                 0x11f
#define ob_WIRTSHAUS_ARBEITSRAUM            0x120
#define ob_URKUNDE_SCHANKRECHT              0x121
#define ob_URKUNDE_BRAURECHT                0x122
#define ob_URKUNDE_DESTILLIERRECHT          0x123
#define ob_LANGE_TISCHE                     0x124
#define ob_EINZELTISCHE                     0x125
#define ob_STUEHLE                          0x126
#define ob_SCHOENE_STUEHLE                  0x127
#define ob_HOLZGESCHIRR                     0x128
#define ob_EISENGESCHIRR                    0x129
#define ob_SILBERGESCHIRR                   0x12a
#define ob_SPIELTISCH                       0x12b
#define ob_DUNKLE_ECKE                      0x12c
#define ob_STAMMTISCH                       0x12d
#define ob_WIRTSHAUS_KELLER                 0x12e
#define ob_BIERFASS                         0x12f
#define ob_WEINREGAL                        0x130
#define ob_SCHNAPPSFAESSCHEN                0x131
#define ob_BRAUANLAGE                       0x132
#define ob_DESTILLIERANLAGE                 0x133
#define ob_KARREN                           0x134
#define ob_KARREN_MITTEL                    0x135
#define ob_KARREN_GROSS                     0x136
#define ob_ZUNFTHAUS_HALLE                  0x137
#define ob_ZUNFTHAUS_SEKRETARIAT            0x138
#define ob_ZUNFTHAUS_SITZUNGSSAAL           0x139
#define ob_ZUNFTWAPPEN_PARFUMEURE           0x13a
#define ob_ZUNFTWAPPEN_SCHMIEDE             0x13b
#define ob_ZUNFTWAPPEN_STEINMETZ            0x13c
#define ob_ZUNFTWAPPEN_TISCHLER             0x13d
#define ob_ROTER_TEPPICH                    0x13e
#define ob_SAEULEN                          0x13f
#define ob_KARTENTISCH                      0x140
#define ob_GESETZ                           0x141
#define ob_ZUNFTKASSE                       0x142
#define ob_ZUNFTVITRINE                     0x143
#define ob_ZUNFTMEISTERBILD                 0x144
#define ob_STADTWACHE_MANNSCHAFTSRAUM       0x145
#define ob_STADTWACHE_WACHZIMMER            0x146
#define ob_ZOLLKASSE                        0x147
#define ob_ZOLLKASSE_MIT_GEHEIMFACH         0x148
#define ob_SCHLACHTENGEMAELDE               0x149
#define ob_WACHPLAN                         0x14a
#define ob_SCHNAPPSVORRAT                   0x14b
#define ob_STADTWACHE_WAFFENKAMMER          0x14c
#define ob_SCHWERTERREGAL                   0x14d
#define ob_PISTOLENREGAL                    0x14e
#define ob_KUGELSAECKCHEN                   0x14f
#define ob_PULVERFASS_2                     0x150
#define ob_KANONENKUGELKISTE                0x151
#define ob_KANONENHALTERUNG                 0x152
#define ob_GITTERSTANGEN_FENSTER            0x153
#define ob_DOLCH                            0x154
#define ob_SILBERRING                       0x155
#define ob_RAPIER                           0x156
#define ob_SILBERKETTE                      0x157
#define ob_GROSSSCHWERT                     0x158
#define ob_GOLDKETTE                        0x159
#define ob_GUERTEL_DER_METAPHYSIK           0x15a
#define ob_GEHSTOCK                         0x15b
#define ob_SCHUTZKREUZ                      0x15c
#define ob_KAMM                             0x15d
#define ob_PISTOLE                          0x15e
#define ob_STAB_DES_EDELMANNS               0x15f
#define ob_ARMBRUST                         0x160
#define ob_SCHLEIFSTEIN                     0x161
#define ob_STEINKREISEL                     0x162
#define ob_STEINSOLDAT                      0x163
#define ob_SCHIEFERTAFEL                    0x164
#define ob_DIAMANT                          0x165
#define ob_GLUECKSSTEIN                     0x166
#define ob_GEDICHT                          0x167
#define ob_UEBER_TALENTE_I                  0x168
#define ob_HASSTIRADE                       0x169
#define ob_BRIEF_AUS_ROM                    0x16a
#define ob_LAGERPLAN                        0x16b
#define ob_UEBER_TALENTE_II                 0x16c
#define ob_BLUME_DER_ZWIETRACHT             0x16d
#define ob_GIFTDOLCH                        0x16e
#define ob_DARTAGNANS_DUFT                  0x16f
#define ob_MOSCHUSDUFT                      0x170
#define ob_HEILGENDUFT                      0x171
#define ob_SCHATTENDOLCH                    0x172
#define ob_AUSDAUERTRANK                    0x173
#define ob_BOMBE                            0x174
#define ob_LEBENSELEXIR                     0x175
#define ob_TOPFGRANATE                      0x176
#define ob_KROETENSCHLEIM                   0x177
#define ob_UNKENDUNK                        0x178
#define ob_KOERNERMAHZEIT                   0x179
#define ob_DUENNBIER                        0x17a
#define ob_STARKBIER                        0x17b
#define ob_FAHNENBRAEU_PILSENER             0x17c
#define ob_SCHAEDELBRAND                    0x17d
#define ob_KRAEUTERSCHNAPPS                 0x17e
#define ob_VERHANDELN_MUENZE                0x17f
#define ob_VERHANDELN_MUENZSTAPEL           0x180
#define ob_VERHANDELN_LEDERBEUTEL           0x181
#define ob_VERHANDELN_DICKER_LEDERBEUTEL    0x182
#define ob_VERHANDELN_EINFACHE_SCHATULLE    0x183
#define ob_VERHANDELN_EDELSTEIN_SCHATULLE   0x184
#define ob_HANDWERK_EINFACHER_HAMMER        0x185
#define ob_HANDWERK_HOLZLINEAL              0x186
#define ob_HANDWERK_LOT                     0x187
#define ob_HANDWERK_SCHOENE_WAAGE           0x188
#define ob_HANDWERK_EDLE_BAUSKIZZE          0x189
#define ob_HANDWERK_VERZIERTER_ZIRKEL       0x18a
#define ob_BNUN_SONNENSCHEIN                0x18b
#define ob_BNUN_NACHMITTAG                  0x18c
#define ob_BNUN_DAEMMERUNG                  0x18d
#define ob_BNUN_REGEN_DAEMMERUNG            0x18e
#define ob_BNUN_NACHT                       0x18f
#define ob_BNUN_GEWITTER_NACHT              0x190
#define ob_KAMPF_ROSTIGES_MESSER            0x191
#define ob_KAMPF_DOLCH                      0x192
#define ob_KAMPF_VERZIERTER_DOLCH           0x193
#define ob_KAMPF_EINFACHES_SCHWERT          0x194
#define ob_KAMPF_VERZIERTER_RAPIER          0x195
#define ob_KAMPF_RAPIER_EDELSTEIN           0x196
#define ob_RHETORIK_NIEMAND                 0x197
#define ob_RHETORIK_EIN                     0x198
#define ob_RHETORIK_DREI                    0x199
#define ob_RHETORIK_EINIGE                  0x19a
#define ob_RHETORIK_VIELE                   0x19b
#define ob_RHETORIK_MASSEN                  0x19c
#define ob_TALENTBUCH_VERHANDELN_1          0x19d
#define ob_TALENTBUCH_VERHANDELN_2          0x19e
#define ob_TALENTBUCH_VERHANDELN_3          0x19f
#define ob_TALENTBUCH_HANDWERK_1            0x1a0
#define ob_TALENTBUCH_HANDWERK_2            0x1a1
#define ob_TALENTBUCH_HANDWERK_3            0x1a2
#define ob_TALENTBUCH_BNUN_1                0x1a3
#define ob_TALENTBUCH_BNUN_2                0x1a4
#define ob_TALENTBUCH_BNUN_3                0x1a5
#define ob_TALENTBUCH_KAMPF_1               0x1a6
#define ob_TALENTBUCH_KAMPF_2               0x1a7
#define ob_TALENTBUCH_KAMPF_3               0x1a8
#define ob_TALENTBUCH_RHETORIK_1            0x1a9
#define ob_TALENTBUCH_RHETORIK_2            0x1aa
#define ob_TALENTBUCH_RHETORIK_3            0x1ab
#define ob_AMTSTRAEGER                      0x1ac
#define ob_RAT                              0x1ad
#define ob_GESETZ_AENDERN                   0x1ae
#define ob_MITGLIED_ANKLAGEN                0x1af
#define ob_MITGLIED_ABSETZEN                0x1b0
#define ob_AMT_NIEDERLEGEN                  0x1b1
#define ob_AUSSCHUETTUNG_VORNEHMEN          0x1b2
#define ob_FREIES_AMT                       0x1b3
#define ob_BEWERBUNG_AMT                    0x1b4
#define ob_THEMA_PREDIGT                    0x1b5
#define ob_MANUSKRIPT                       0x1b6
#define ob_KIEFER                           0x1b7
#define ob_BUCHE                            0x1b8
#define ob_EICHE                            0x1b9
#define ob_LEHM                             0x1ba
#define ob_GRANIT_ROH                       0x1bb
#define ob_SCHIEFER_ROH                     0x1bc
#define ob_EISENERZ_ROH                     0x1bd
#define ob_SILBERERZ_ROH                    0x1be
#define ob_GOLDERZ_ROH                      0x1bf
#define ob_EDELSTEINE_ROH                   0x1c0
#define ob_KROETENAUGE                      0x1c1
#define ob_FLEDERMAUSBLUT                   0x1c2
#define ob_SPINNENBEIN                      0x1c3
#define ob_LAVENDEL                         0x1c4
#define ob_JASMIN                           0x1c5
#define ob_ROSE                             0x1c6
#define ob_MOSCHUS                          0x1c7
#define ob_GERSTE                           0x1c8
#define ob_ROGGEN                           0x1c9
#define ob_KIEFERNBRETT                     0x1ca
#define ob_BUCHENBRETT                      0x1cb
#define ob_EICHENBRETT                      0x1cc
#define ob_ZIEGEL                           0x1cd
#define ob_GRANIT                           0x1ce
#define ob_SCHIEFER                         0x1cf
#define ob_EISEN                            0x1d0
#define ob_SILBER                           0x1d1
#define ob_GOLD                             0x1d2
#define ob_EDELSTEIN                        0x1d3
#define ob_BESCHLAG                         0x1d4
#define ob_ZAPFEN                           0x1d5
#define ob_SCHLEIFPAPIER                    0x1d6
#define ob_POLITUR                          0x1d7
#define ob_FARBE                            0x1d8
#define ob_WEINGEIST                        0x1d9
#define ob_PAPIER                           0x1da
#define ob_IMPORTLAGER                      0x1db
#define ob_EXPORTLAGER                      0x1dc
#define ob_LAGERFLAECHE_TRANSPORT           0x1dd
#define ob_STOLPERSEIL                      0x1de
#define ob_FENSTERLAEDEN                    0x1df
#define ob_DORNENHECKE                      0x1e0
#define ob_ROSENSTRAUCH                     0x1e1
#define ob_FALLGRUBE                        0x1e2
#define ob_ROSTNAEGEL                       0x1e3
#define ob_TUERRIEGEL                       0x1e4
#define ob_VERGISSMICH_KRAUT                0x1e5
#define ob_DUFT_DER_WEITEN_WELT             0x1e6
#define ob_HELLEBARDE_UND_SCHEMEL           0x1e7
#define ob_HOLZSPLITTER                     0x1e8
#define ob_INSTABILE_STEINHAUFEN            0x1e9
#define ob_SCHARFE_EISENTEILE               0x1ea
#define ob_KNOBLAUCHZEHEN                   0x1eb
#define ob_GIFTSTRAUCH                      0x1ec
#define ob_WACHHUND                         0x1ed
#define ob_SCHWARZE_KATZE                   0x1ee
#define ob_WACHHUNDTRAINING                 0x1ef
#define ob_KATZENDRESSUR                    0x1f0
#define ob_FINGER_DES_HERRN                 0x1f1
#define ob_HANDWERKSSCHILD_FRIEDHOF         0x1f2
#define ob_GRAEBERFELD                      0x1f3
#define ob_STEINKREIS                       0x1f4
#define ob_LIEGEPLAN                        0x1f5
#define ob_GRABHUEGEL                       0x1f6
#define ob_FRIEDHOFSHECKEN                  0x1f7
#define ob_KOMPOSTHAUFEN                    0x1f8
#define ob_GRAEBER_KLEIN                    0x1f9
#define ob_FRIEDHOFSTOR                     0x1fa
#define ob_ENGELSSTATUE                     0x1fb
#define ob_GARGOYLENKOPF                    0x1fc
#define ob_GRAEBER_MITTEL                   0x1fd
#define ob_FRIEDHOFSSTATUEN                 0x1fe
#define ob_STEINKREIS_DRUDENFUSS            0x1ff
#define ob_KNORRIGER_BAUM                   0x200
#define ob_GRUFT                            0x201
#define ob_FRIEDHOFSBANK                    0x202
#define ob_GEHILFENKONTROLLE                0x203
#define ob_RUINEN                           0x204
#define ob_FRIEDHOFSKAPELLE                 0x205
#define ob_FRIEDHOFSSCHAUFEL_UND_EIMER      0x206
#define ob_KNOCHENHAMMER                    0x207
#define ob_SANDUHR                          0x208
#define ob_SEZIERMESSER                     0x209
#define ob_URNEN                            0x20a
#define ob_OPFERSTEIN                       0x20b
#define ob_IKONENSCHREIN                    0x20c
#define ob_KAPELLENALTAR                    0x20d
#define ob_ABGEHAENGTES_KREUZ               0x20e
#define ob_SANDRELIEF                       0x20f
#define ob_FRIEDHOFSLEUCHTER                0x210
#define ob_NEKROMANTENTURM                  0x211
#define ob_EXPERIMENTIERTISCH               0x212
#define ob_LEDERGURTE                       0x213
#define ob_BILDNIS_DES_LEBENS               0x214
#define ob_GEWITTER_FOKUSSIERER             0x215
#define ob_BALSAMIERKIT                     0x216
#define ob_LIEBESGESTIRNE                   0x217
#define ob_OKULAR                           0x218
#define ob_BLUME_IN_STEINMUND               0x219
#define ob_RABENFIGURINE                    0x21a
#define ob_KRYPTA                           0x21b
#define ob_SEANCEKREIS                      0x21c
#define ob_KOHLEBECKEN                      0x21d
#define ob_URNENREGAL                       0x21e
#define ob_SCHUTZZEICHEN                    0x21f
#define ob_SPINNENNETZ                      0x220
#define ob_VERSTEINERTER_GEHILFE            0x221
#define ob_MECHANISCHER_GEIST               0x222
#define ob_BILDNIS_DES_VATERS               0x223
#define ob_GEHEIMES_GRAB                    0x224
#define ob_KNOCHEN                          0x225
#define ob_SCHAEDEL                         0x226
#define ob_LEICHENHEMD                      0x227
#define ob_ECTOPLASMA                       0x228
#define ob_KNOCHENARMREIF                   0x229
#define ob_SCHAEDELKERZE                    0x22a
#define ob_HEXERDOKUMENT_I                  0x22b
#define ob_DUNKLER_VERFALL                  0x22c
#define ob_HEXERDOKUMENT_II                 0x22d
#define ob_NEKROMANTENROBE                  0x22e
#define ob_STALLUNGEN                       0x22f
#define ob_EISENTUEREN                      0x230
#define ob_SPIESSE                          0x231
#define ob_REGENTONNE                       0x232
#define ob_WACHHAUS                         0x233
#define ob_EISENBAENDER                     0x234
#define ob_HOFBRUNNEN                       0x235
#define ob_SCHLOSSFALLEN                    0x236
#define ob_FUNDAMENTVERSTAERKUNG            0x237
#define ob_ZISTERNE                         0x238
#define ob_WEHRGANG                         0x239
#define ob_MAUERVORBAUTEN                   0x23a
#define ob_SCHAUFELAUFZUG                   0x23b
#define ob_KONTOR                           0x23c
#define ob_KAMINSTELLE                      0x23d
#define ob_JOURNAL                          0x23e
#define ob_DER_KNOGGE                       0x23f
#define ob_STEINGEWICHTE_AM_BAND            0x240
#define ob_WANNENBAD                        0x241
#define ob_ERFOLGSCHART                     0x242
#define ob_WAPPENSAMMLUNG                   0x243
#define ob_EISENGEWICHTESTANGE              0x244
#define ob_WANNENVORLEGER                   0x245
#define ob_SCHIFFSMODELL_AUS_VENEDIG        0x246
#define ob_KAMPFMASCHINE                    0x247
#define ob_WANDTEPPICHE                     0x248
#define ob_INTRIGENABWEHR_I_BIS_IV          0x249
#define ob_DUFTOELZULEITUNG                 0x24a
#define ob_ALCHIMISTENKAMMER                0x24b
#define ob_ALCHIMISTENVERTRAG               0x24c
#define ob_OHRENSESSEL                      0x24d
#define ob_SCHUTZBRILLE                     0x24e
#define ob_SCHMUSEKATZE                     0x24f
#define ob_FUSSBANK                         0x250
#define ob_VENTILKONSTRUKTION               0x251
#define ob_SUESSWERKKISTE                   0x252
#define ob_WASSERPFEIFE                     0x253
#define ob_RAUCHABZUG                       0x254
#define ob_ZUBERSPUELUNG                    0x255
#define ob_KANONENTURM                      0x256
#define ob_STEINKUGEL                       0x257
#define ob_EINFACHE_KANONE                  0x258
#define ob_SCHWARZPULVERLADUNG              0x259
#define ob_EISENKUGEL                       0x25a
#define ob_LANGES_ROHR                      0x25b
#define ob_KIMME_UND_KORN                   0x25c
#define ob_KANLLGASBEHAELTER                0x25d
#define ob_SCHRAPPNELL                      0x25e
#define ob_GEZOGENER_LAUF                   0x25f
#define ob_FADENKREUZ                       0x260
#define ob_MELONITLADUNG                    0x261
#define ob_HUNDERT_PFUENDER                 0x262
#define ob_DOPPELKANONE                     0x263
#define ob_KARTAESCHE                       0x264
#define ob_DREIFACHKANONE                   0x265
#define ob_GEHEIMKABINETT                   0x266
#define ob_TANZBAERENKAEFIG                 0x267
#define ob_WEINVORRAT                       0x268
#define ob_LEIER                            0x269
#define ob_TANZBAER                         0x26a
#define ob_SCHLINGENFALLE                   0x26b
#define ob_LAGERFEUER_DER_ZIGEUNER          0x26c
#define ob_GEDICHTLESUNG_TRIBUENE           0x26d
#define ob_HUNDEZWINGER                     0x26e
#define ob_INNEREIENFASS                    0x26f
#define ob_HOCHSEIL                         0x270
#define ob_TRAUMFAENGER                     0x271
#define ob_NETZFALLE                        0x272
#define ob_BALDACHIN                        0x273
#define ob_STEIN_DER_STRAFE                 0x274
#define ob_FRATZENGESICHTER                 0x275
#define ob_AELTESTENWAGEN                   0x276
#define ob_ZIGEUNERSCHATULLE                0x277
#define ob_SIPPENTEPPICH                    0x278
#define ob_BLUTDOLCH                        0x279
#define ob_SIPPENBILDNIS                    0x27a
#define ob_SIPPENCHRONIK                    0x27b
#define ob_AELTESTENHAUT                    0x27c
#define ob_GLASAUGE_AUF_PODEST              0x27d
#define ob_SPUCKNAPF                        0x27e
#define ob_ZIRKUSZELT                       0x27f
#define ob_ZELTBUEHNE                       0x280
#define ob_SCHMINKTOEPFE                    0x281
#define ob_POKERTISCH                       0x282
#define ob_JONGLIERBAELLE                   0x283
#define ob_MANUSKRIPTSAMMLUNG               0x284
#define ob_ZIGEUNER_SCHEMEL                 0x285
#define ob_TASCHENSPIELERKASTEN             0x286
#define ob_KOSTUEMFUNDUS                    0x287
#define ob_LIEGEKISSEN                      0x288
#define ob_BUECHERSTAPEL                    0x289
#define ob_WAHRSAGERWAGEN                   0x28a
#define ob_FEUERSTELLE                      0x28b
#define ob_AUSGESTOPFTER_BAER               0x28c
#define ob_GLASKUGEL                        0x28d
#define ob_FAULIGES_GEBISS                  0x28e
#define ob_STERNENKARTE                     0x28f
#define ob_KRISTALLKUGEL                    0x290
#define ob_KNOCHENFEUER                     0x291
#define ob_GIFTDOLCHSAMMLUNG                0x292
#define ob_WEIDENHOLZ                       0x293
#define ob_HASE                             0x294
#define ob_VOGELBEERE                       0x295
#define ob_LEDER                            0x296
#define ob_FLOETE                           0x297
#define ob_WEIDENRUTE                       0x298
#define ob_HYPNOSEPENDEL                    0x299
#define ob_DORNROESCHENSPINDEL              0x29a
#define ob_KRISTALLKUGEL_OBJEKT             0x29b
#define ob_VOODOOPUPPE                      0x29c
#define ob_SCHILD_SCHNEIDER                 0x29d
#define ob_SCHNEIDEREI_ARBEITSRAUM          0x29e
#define ob_KLEIDERSCHRANK                   0x29f
#define ob_SICHEL                           0x2a0
#define ob_SCHNITTMUSTERKATALOG             0x2a1
#define ob_FINGERHUT                        0x2a2
#define ob_SITZECKE                         0x2a3
#define ob_ZUTATENREGAL                     0x2a4
#define ob_WALKTROMMEL                      0x2a5
#define ob_NADELKISSEN                      0x2a6
#define ob_UMKLEIDEKABINE                   0x2a7
#define ob_WEBSTUHL                         0x2a8
#define ob_NAEHMASCHINE                     0x2a9
#define ob_CATWALK                          0x2aa
#define ob_ANZIEHPUPPE                      0x2ab
#define ob_WEINREGAL_SCHNEIDER              0x2ac
#define ob_SPIEGEL                          0x2ad
#define ob_WOLLE                            0x2ae
#define ob_FLACHS                           0x2af
#define ob_PFLANZENFARBSTOFF                0x2b0
#define ob_TUCH                             0x2b1
#define ob_WARME_SOCKEN                     0x2b2
#define ob_WOLLUMHANG                       0x2b3
#define ob_LEDERWAMS                        0x2b4
#define ob_WAFFENROCK                       0x2b5
#define ob_GOLDGEWIRKTE_SCHAERPE            0x2b6
#define ob_ZAUBERHUT                        0x2b7
#define ob_TRAUMGIFT                        0x2b8
#define ob_WAFFENGIFT                       0x2b9
#define ob_TRUNK_DER_ARBEITSFREUDE          0x2ba
#define ob_BRODEM_DER_VERGESSLICHKEIT       0x2bb
#define ob_BRODEM_DER_BERSERKERWUT          0x2bc
#define ob_BRODEM_DER_FAEULNIS              0x2bd
#define ob_DUFT_DER_WILLFAEHRIGKEIT         0x2be
#define ob_DUFT_DER_BLINDEN_EIFERSUCHT      0x2bf
#define ob_DUFT_DER_MANIPULATION            0x2c0
#define ob_SCHLAFTRUNK                      0x2c1
#define ob_LAEHMUNGSGIFT                    0x2c2
#define ob_ANGSTGIFT                        0x2c3
#define ob_ANTIDOT                          0x2c4
#define ob_MAGISCHE_TINTE                   0x2c5
#define ob_TRUNK_DES_7_SINNS                0x2c6
#define ob_HOLZSPLITTER_VOM_KREUZ_JESU      0x2c7
#define ob_SIEBENMEILENSTIEFEL              0x2c8
#define ob_RING_DER_NIBELUNGEN              0x2c9
#define ob_SCHWURDOLCH_HERZOG_WIDUKINDS     0x2ca
#define ob_SPEER_DES_HAGEN_VON_TRONJE       0x2cb
#define ob_SIEGEL_DER_TEMPELHERREN          0x2cc
#define ob_BUCH_DER_WEISHEITEN              0x2cd
#define ob_EISENHANDSCHUH_DES_SHERIFFS      0x2ce
#define ob_KRISTALLKUGEL_DER_HELLSICHT      0x2cf
#define ob_KRIEGSBANNER_KARLS_DES_GROSSEN   0x2d0
#define ob_DUELLPISTOLE_DES_HL_ZURRIO       0x2d1
#define ob_AMULET_DER_INTUITION             0x2d2
#define ob_CHARISMA_AMULET                  0x2d3
#define ob_BALMUNG_SIEGFRIEDS_SCHWERT       0x2d4
#define ob_RECHENSCHIEBER_VON_JACOB_FUGGER  0x2d5
#define ob_TARNKAPPE_DER_NIBELUNGEN         0x2d6
#define ob_REISSBRETT_DES_LEONARDO_DA_VINCI 0x2d7
#define ob_AMULET_DES_GLUECKS               0x2d8
#define ob_ROBE_DES_LEONARDO_DA_VINCI       0x2d9
#define ob_STERN_VON_BETHLEHEM              0x2da
#define ob_MARKTSTAND_OKKULT                0x2db
/* the building types (AIBLD.type, an ai_BTypesPtr index), one define per record of Data/A_Geb.dat (0x58 records of
   0x24d bytes, gm_LoadTables; the record's index is the type). The names are the game's own: "gb_" and the record's
   name (+0x01) upper-cased, as the building scenes ("gb_%s", f3init.c's init_NameSceneObject; gb_SCHMIEDE ..) write
   them; that the original's sources had them as these defines is ours. */
#define gb_NULL                      0x00
#define gb_ARBEITERUNTERKUNFT        0x01
#define gb_ARBEITERUNTERKUNFT_MITTEL 0x02
#define gb_ARBEITERUNTERKUNFT_GROSS  0x03
#define gb_HAUS                      0x04
#define gb_BUERGERHAUS               0x05
#define gb_VILLA                     0x06
#define gb_PALAZZO                   0x07
#define gb_SCHOEPFSTELLE             0x08
#define gb_BRUNNEN                   0x09
#define gb_HEBEBRUNNEN               0x0a
#define gb_SCHMUGGLERLOCH            0x0b
#define gb_UNTERSCHLUPF              0x0c
#define gb_DIEBESGILDE               0x0d
#define gb_WECHSELSTUBE              0x0e
#define gb_GELDLEIHE                 0x0f
#define gb_BANKHAUS                  0x10
#define gb_GEFAENGNIS                0x11
#define gb_SCHULDTURM                0x12
#define gb_KERKER                    0x13
#define gb_KIRCHE                    0x14
#define gb_DOM                       0x15
#define gb_KATHEDRALE                0x16
#define gb_TINKTUREI                 0x17
#define gb_KRAEUTERLADEN             0x18
#define gb_ALCHIMISTENSTUBE          0x19
#define gb_LAGERSCHUPPEN             0x1a
#define gb_LAGERHAUS                 0x1b
#define gb_LAGERHALLE                0x1c
#define gb_MARKTPLATZ                0x1d
#define gb_WALDSTUECK                0x1e
#define gb_STEINBRUCH                0x1f
#define gb_MINE                      0x20
#define gb_SIEDEREI                  0x21
#define gb_DUFTWERKSTATT             0x22
#define gb_PARFUMERIE                0x23
#define gb_VERWALTUNGSHAUS           0x24
#define gb_RATSSITZ                  0x25
#define gb_RATHAUS                   0x26
#define gb_RAUBRITTERFESTE           0x27
#define gb_GALGENBERG                0x28
#define gb_GIESSEREI                 0x29
#define gb_SCHMIEDE                  0x2a
#define gb_GOLDSCHMIEDE              0x2b
#define gb_STADTWACHE_KLEIN          0x2c
#define gb_STADTWACHE_MITTEL         0x2d
#define gb_STADTWACHE_GROSS          0x2e
#define gb_MAUREREI                  0x2f
#define gb_STEINSCHNEIDEREI          0x30
#define gb_STEINMETZHUETTE           0x31
#define gb_TISCHLEREI                0x32
#define gb_DRECHSLEREI               0x33
#define gb_SAEGEWERK                 0x34
#define gb_SCHAENKE                  0x35
#define gb_WIRTSHAUS                 0x36
#define gb_GASTHAUS                  0x37
#define gb_HANDWERKSHAUS_PARFUMEURE  0x38
#define gb_ZUNFTHAUS_PARFUMEURE      0x39
#define gb_GILDENSITZ_PARFUMEURE     0x3a
#define gb_HANDWERKSHAUS_SCHMIEDE    0x3b
#define gb_ZUNFTHAUS_SCHMIEDE        0x3c
#define gb_GILDENSITZ_SCHMIEDE       0x3d
#define gb_HANDWERKSHAUS_STEINMETZ   0x3e
#define gb_ZUNFTHAUS_STEINMETZ       0x3f
#define gb_GILDENSITZ_STEINMETZ      0x40
#define gb_HANDWERKSHAUS_TISCHLER    0x41
#define gb_ZUNFTHAUS_TISCHLER        0x42
#define gb_GILDENSITZ_TISCHLER       0x43
#define gb_TRANSPORT_STADT           0x44
#define gb_TRANSPORT_UMLAND          0x45
#define gb_TRANSPORT_FERN            0x46
#define gb_KONTOR                    0x47
#define gb_TOTENFELD                 0x48
#define gb_GOTTESACKER               0x49
#define gb_FRIEDHOF                  0x4a
#define gb_DOMIZIL                   0x4b
#define gb_BURG                      0x4c
#define gb_SCHLOSS                   0x4d
#define gb_VAGABUNDENLAGER           0x4e
#define gb_ZIGEUNERLAGER             0x4f
#define gb_LAGER_DER_FAHRENSLEUTE    0x50
#define gb_NAEHSTUBE                 0x51
#define gb_SCHNEIDEREI               0x52
#define gb_GEWANDSCHNEIDEREI         0x53
#define gb_STATUE_KLEIN              0x54
#define gb_STATUE_MITTEL             0x55
#define gb_STATUE_GROSS              0x56
#define gb_MARKTFLECK                0x57
/* the building classes (AIBTYPE.kind, the byte +0x00 of an A_Geb.dat record: the sizes of one building share
   it). The names are the game's: Text_D_Gebaeude.res lists them in this order (gt_ALLGEMEIN .. gt_SCHNEIDEREI,
   each the class of the types named after it); that the sources had them as these defines is ours. */
#define gt_ALLGEMEIN                 0x00
#define gt_PERSONALWOHNUNG           0x01
#define gt_WOHNUNG                   0x02
#define gt_BRUNNEN                   0x03
#define gt_DIEBESGILDE               0x04
#define gt_GELDLEIHE                 0x05
#define gt_GEFAENGNIS                0x06
#define gt_KIRCHE                    0x07
#define gt_KRAEUTERLADEN             0x08
#define gt_LAGERHAUS                 0x09
#define gt_MARKTPLATZ                0x0a
#define gt_WALDSTUECK                0x0b
#define gt_STEINBRUCH                0x0c
#define gt_MINE                      0x0d
#define gt_PARFUMERIE                0x0e
#define gt_RATHAUS                   0x0f
#define gt_RAEUBERLAGER              0x10
#define gt_RICHTPLATZ                0x11
#define gt_SCHMIEDE                  0x12
#define gt_STADTWACHE                0x13
#define gt_STEINMETZ                 0x14
#define gt_TISCHLER                  0x15
#define gt_WIRTSHAUS                 0x16
#define gt_ZUNFTHAUS_PARFUMEURE      0x17
#define gt_ZUNFTHAUS_SCHMIEDE        0x18
#define gt_ZUNFTHAUS_STEINMETZ       0x19
#define gt_ZUNFTHAUS_TISCHLER        0x1a
#define gt_TRANSPORT                 0x1b
#define gt_KONTOR                    0x1c /* ours: Text_D_Gebaeude.res has no gt_ name for the Kontor */
#define gt_FRIEDHOF                  0x1d
#define gt_DOMIZIL                   0x1e
#define gt_ZIGEUNERLAGER             0x1f
#define gt_SCHNEIDEREI               0x20
#define gt_STATUE                    0x21 /* ours: no gt_ name for the statues either */
#define GM_BUILDING_CLASSES (gt_STATUE + 1) /* the port's: gm_BuildingJobs' entries */
/* the event types (AIMSG.type, copied into HEEVENT.kind by he_CreateEvent; he_SetEventHandlers registers the
   handlers of 0xa7 types). The names are the original's: the exe holds them as cm_EventNames (0x625820, he.c,
   indexed by the type; cm.c sends cm_EventNames[ev->kind]), which suggests the sources had these defines (and
   made the table from them); the defines themselves are ours. The types 0x73 .. 0xa6 (the add-on's) have no
   name in the table: their names below are ours, made in the table's manner from what the handlers do (the game's
   own words where it has them: "Dunkle Ecke", "Raubzug", "Sensenmann", "PAKT MIT DEM TOD", _H2_AUFRUHR). */
/* he_FindEvent's keys: the kind (HEEVENT.kind), the event id, the character index, the sending building */
#define HE_FIND_KIND 0
#define HE_FIND_ID 1
#define HE_FIND_CHR 2
#define HE_FIND_FROM 3
#define HE_NULL                         0x00
#define HE_HISTORIE                     0x01
#define HE_UPGRADE_DUMMY                0x02
#define HE_ABBAU                        0x03
#define HE_PRODUKTION                   0x04
#define HE_PRODUKTION_FERTIG_MSG        0x05
#define HE_ARBEITER_EINSTELLEN          0x06
#define HE_MEISTER_EINSTELLEN           0x07
#define HE_VORKOMMEN_SUCHEN             0x08
#define HE_NEUE_VORKOMMEN_SUCHEN        0x09
#define HE_NEUE_VORKOMMEN_SUCHEN_MSG    0x0a
#define HE_AI_WATCH_TRANSPORT           0x0b
#define HE_OBJEKT_BAUEN                 0x0c
#define HE_GEBAEUDE_BAUEN               0x0d
#define HE_MAUER_BAUEN                  0x0e
#define HE_TRANSPORT                    0x0f
#define HE_REPARATUR                    0x10
#define HE_MESSAGEBOX                   0x11
#define HE_LAGERSLOTS_BAUEN             0x12
#define HE_LAGER_ERWEITERN              0x13
#define HE_KRAEUTER_SAMMELN             0x14
#define HE_GETIER_FANGEN                0x15
#define HE_SPIELER_TRAINIEREN           0x16
#define HE_GEHEIM_TREFFEN               0x17
#define HE_SPIONAGE                     0x18
#define HE_SABOTAGE                     0x19
#define HE_PRUEGEL                      0x1a
#define HE_GEB_VERKAUFEN                0x1b
#define HE_GEB_RENOVIEREN               0x1c
#define HE_GEB_VERMIETEN_DUMMY          0x1d
#define HE_GEB_UPGRADEN                 0x1e
#define HE_GEB_RAUM_UPGRADEN            0x1f
#define HE_GEB_ABREISSEN                0x20
#define HE_GEB_KAUFANGEBOT              0x21
#define HE_SITZUNG                      0x22
#define HE_KREDIT                       0x23
#define HE_MEISTER_PRUEFUNG             0x24
#define HE_MEISTER_PRUEFUNG_MSG         0x25
#define HE_MEISTER_BESTANDEN            0x26
#define HE_GELDBOTE                     0x27
#define HE_ERNTEN                       0x28
#define HE_STAMMTISCH_MSG               0x29
#define HE_STAMMTISCH                   0x2a
#define HE_GOTTESDIENST                 0x2b
#define HE_PROZESS                      0x2c
#define HE_DROHEN_MSG                   0x2d
#define HE_DROHEN                       0x2e
#define HE_ANSCHWAERZEN_MSG             0x2f
#define HE_BUCH_SCHREIBEN               0x30
#define HE_ENTLASSEN                    0x31
#define HE_BEFOERDERN                   0x32
#define HE_PERSONAL_KUENDIGEN           0x33
#define HE_PERSONAL_STEHLEN             0x34
#define HE_PAMPHLET                     0x35
#define HE_FEST_MSG                     0x36
#define HE_FEST                         0x37
#define HE_GELAGE                       0x38
#define HE_KERKER_MEISTER_BESTECHEN     0x39
#define HE_SIM_PERSONAL                 0x3a
#define HE_MARKT_SUPERVISOR             0x3b
#define HE_ENTFUEHREN                   0x3c
#define HE_SPIELER_ENTFUEHRT            0x3d
#define HE_LOESEGELD                    0x3e
#define HE_EINBRUCH                     0x3f
#define HE_GEB_SPIONAGE                 0x40
#define HE_WERBUNG                      0x41
#define HE_RANDOM_EVENT                 0x42
#define HE_STREIFE                      0x43
#define HE_RAZZIA                       0x44
#define HE_ERPRESSUNG                   0x45
#define HE_BELEIDIGUNG_MSG              0x46
#define HE_BELEIDIGUNG                  0x47
#define HE_UEBERFALL                    0x48
#define HE_ANGRIFF                      0x49
#define HE_RANDOM_GESELLE               0x4a
#define HE_FURCHT_EINFLOESSEN           0x4b
#define HE_MISSION_SUPERVISOR           0x4c
#define HE_MISSION_DONE_MSG             0x4d
#define HE_EVT_GROSS_BRAND              0x4e
#define HE_EVT_BRAND                    0x4f
#define HE_EVT_WIRBELSTURM              0x50
#define HE_EVT_RAUBRITTER               0x51
#define HE_EVT_KOMMENTARE               0x52
#define HE_EVT_STADTFEST                0x53
#define HE_EVT_SPENDE                   0x54
#define HE_EVT_BETEILIGUNG_MSG          0x55
#define HE_EVT_BETEILIGUNG              0x56
#define HE_EVT_SOELDNER_PLUENDERN       0x57
#define HE_EVT_SOELDNER_MARODIEREN      0x58
#define HE_EVT_PEST                     0x59
#define HE_ESKORTE_VERHINDERN           0x5a
#define HE_GELDSTRAFE                   0x5b
#define HE_PRANGER                      0x5c
#define HE_NACHWUCHS                    0x5d
#define HE_BERUFSAUSBILDUNG             0x5e
#define HE_UNI                          0x5f
#define HE_TALENT_SPIELER               0x60
#define HE_TASCHENDIEB                  0x61
#define HE_SCHUTZGELD                   0x62
#define HE_SCHUTZGELD_MSG               0x63
#define HE_BETRIEBS_PRUEFUNG            0x64
#define HE_UMLAND_PATROL                0x65
#define HE_SIM_UNFALL                   0x66
#define HE_PACHT                        0x67
#define HE_SIM_WIRTSHAUS                0x68
#define HE_TITEL_VERGABE                0x69
#define HE_AMT_VERGABE                  0x6a
#define HE_BARDE                        0x6b
#define HE_HEILEN                       0x6c
#define HE_SIM_EINWANDERUNG             0x6d
#define HE_INIT_BETRIEB                 0x6e
#define HE_GELIEBTE                     0x6f
#define HE_SIM_KRANKHEITEN              0x70
#define HE_DIE_PLAYER                   0x71
#define HE_KILL_PLAYER                  0x72
#define HE_NACHTWAECHTER                0x73 /* ours: the night watchman (he_RunNightWatch) */
#define HE_DUNKLE_ECKE                  0x74 /* ours: the "Dunkle Ecke" robbery (he_RunDarkCorner) */
#define HE_RAUBZUG                      0x75 /* ours: the "Raubzug" robbery, the burglary's twin (he_RunRobbery) */
#define HE_EFFEKT                       0x76 /* ours: a building effect: smoke / points (he_RunEffectEvent) */
#define HE_HEIMSCHICKEN                 0x77 /* ours: sends the characters of a building home (he_RunSendHomeEvent) */
#define HE_SENSENMANN                   0x78 /* ours: the reaper, "Sensenmann" (he_RunReaper) */
#define HE_RANGLISTE                    0x79 /* ours: ranks the players hourly (he_RunRanking) */
#define HE_SPAZIERGANG                  0x7a /* ours: a walk (he_RunWalk) */
#define HE_DUMMY_7B                     0x7b /* ours: no handler of its own (he_FreeEventNow both); the game drops it */
#define HE_TITEL_FRIST                  0x7c /* ours: the title period (he_RunTitleDue) */
#define HE_AUFRUHR                      0x7d /* ours: riot / uprising: its news are the groups _H2_AUFRUHR / _H2_AUFSTAND (he_RunSixGroupEvent) */
#define HE_MEISTER_PRUEFUNG_FRAGE       0x7e /* ours: the master exam question, "Berufe\Messagebox_Meisterpruefung" (he_RunExamQuestion) */
#define HE_MEISTER_PRUEFUNG_ANGEBOT     0x7f /* ours: offers the master exam (he_RunExamOffer) */
#define HE_VERZOEGERUNG                 0x80 /* ours: a delay of days (he_RunDelay) */
#define HE_BEKEHRUNG                    0x81 /* ours: turns characters to the other faith (he_RunConversion) */
#define HE_TALENT_BONUS                 0x82 /* ours: a skill bonus for a time (he_RunSkillBonus) */
#define HE_TUTORIAL_HINWEIS             0x83 /* ours: the tutorial hints (he_RunHint) */
#define HE_TIPP                         0x84 /* ours: the tips (he_RunTip) */
#define HE_TUTORIAL_RUNDGANG            0x85 /* ours: the tutorial's building tour (he_RunTutorialBuildingTour) */
#define HE_BEWERBER                     0x86 /* ours: the applicants for an office (he_RunApplicants) */
#define HE_TUTORIAL_INTRO               0x87 /* ours: the tutorial intro (he_RunTutorialIntro) */
#define HE_SPUK                         0x88 /* ours: the graveyard owner's haunting (he_RunHaunting) */
#define HE_HAUCH_DES_VERFALLS           0x89 /* ours: the graveyard owner's "breath of decay" (he_RunDecay) */
#define HE_PAKT_MIT_DEM_TOD             0x8a /* ours: the plunder, "PAKT MIT DEM TOD" (he_RunPlunder) */
#define HE_PAKT_ANGEBOT                 0x8b /* ours: the plunder offer to a player victim (he_RunPlunderOffer) */
#define HE_MEISTER_PRODUKTION           0x8c /* ours: a master's production at a graveyard / gypsy camp (he_RunMasterWork) */
#define HE_GRABPFLEGE                   0x8d /* ours: the grave care job (he_RunGraveCare) */
#define HE_PAKT_FRIST                   0x8e /* ours: due 72 hours on, a reasoned guess: the pact's due day (he_RunPactDue) */
#define HE_FRIEDHOF_TRAINIEREN          0x8f /* ours: the graveyard's training job (he_RunGraveTraining) */
#define HE_TREFFEN                      0x90 /* ours: a meeting (he_RunMeeting) */
#define HE_TREFFEN_SZENE                0x91 /* ours: the meeting's scene object (he_RunMeetingScene) */
#define HE_GRABPACHT                    0x92 /* ours: the grave lease offer (he_RunGraveLease) */
#define HE_FRIEDHOF_ARBEITER            0x93 /* ours: the graveyard workers' cycle (he_RunGraveyardWorkers) */
#define HE_FRIEDHOF_DIEBSTAHL           0x94 /* ours: a graveyard worker's theft (he_RunGraveyardTheft) */
#define HE_ALCHIMIST_NEUES_REZEPT       0x95 /* ours: the alchemist finds a recipe (he_RunRecipeResearch) */
#define HE_ALCHIMIST_REZEPT_VERBESSERN  0x96 /* ours: the alchemist improves a recipe (he_RunResearchRecipe) */
#define HE_ALCHIMIST_TRAINIEREN         0x97 /* ours: the alchemist's training (he_RunTrainShare) */
#define HE_ALCHIMIST_LABOR              0x98 /* ours: the alchemist's laboratory day (he_RunAlchemistDay) */
#define HE_GEHEIMRAUM                   0x99 /* ours: the secret room (he_RunSecretRoom) */
#define HE_GEHEIMRAUM_SPERRE            0x9a /* ours: a 24-hour mark per building and character, in the secret room's unit; a guess (he_AllocEvent9a) */
#define HE_DOMIZIL                      0x9b /* ours: the domicile news (he_RunDomizilEvent) */
#define HE_DUMMY_9C                     0x9c /* ours: no handlers registered */
#define HE_ZIGEUNER_BESUCH              0x9d /* ours: the gypsy's approach (he_RunGypsyApproach) */
#define HE_ZIGEUNER_FLUCH               0x9e /* ours: the gypsy's curse (he_RunGypsyCurse) */
#define HE_ZIGEUNER_TRAEGHEIT           0x9f /* ours: 24 hours of workshops at 0.9 of their rate, a gypsy curse (he_RunGypsySlowdown) */
#define HE_THEATERSTUECK                0xa0 /* ours: the circus tent's theatre play (he_RunTheaterPlay) */
#define HE_GAUKLER_VORSTELLUNG          0xa1 /* ours: a show of up to four figures (he_RunCircusShow) */
#define HE_HANSE_POLITIK                0xa2 /* ours: the daily Hanseatic League politics (he_RunCouncil) */
#define HE_KLEINER_VERLUST              0xa3 /* ours: a petty loss of money (he_RunPettyLoss) */
#define HE_EREIGNIS_WARE                0xa4 /* ours: the event good's outcome (he_RunEventGood) */
#define HE_REICHSAMT_VERGABE            0xa5 /* ours: the imperial office award (he_RunOfficeAward) */
#define HE_STADTWACHE_STREIFE           0xa6 /* ours: the guard patrol (he_RunPatrolEvent) */

typedef struct AISTORE { /* 24 bytes, a stock list per building, gm_Offers_xx7[] */
  struct AIBLD *bld;     /* 0x00 */
  int market; /* 0x04, the market / stall object holding the goods (f3gm.c gm_CollectOffers) */
  int goodsObj; /* 0x08, the goods object of the offer (the f3gm.c note of 0x7e4b20) */
  int count; /* 0x0c, the supply: the stall's amount less a quarter of its stock times the goods' +0x1c, not below 0 */
  float
      price; /* 0x10, the goods price times the building's price factor; gm_CollectOffers sorts by it, highest first */
  int stored; /* 0x14, 1 when the building's store object (0xff) holds the goods */
} AISTORE;

/* the kinds' own fields over an event's tail (HEEVENT.tail), for the sim, which sees HEEVENT only by its tag */
typedef union HEEVENTTAIL {
#include "he_tail.h"
} HEEVENTTAIL;
_Static_assert(sizeof(HEEVENTTAIL) <= sizeof(int[40]), "HEEVENTTAIL");

/* the title numbers 0 .. GM_TITLES - 1 (AICHAR.professionTitle, AIBTYPE.jobs) gm_TitleGroup maps to their group, one of
   0 .. GM_TITLE_GROUPS - 1 */
#define GM_TITLES 0x5f
#define GM_TITLE_GROUPS 0x11
/* gm_TitleNumber's rank of a group's lowest title, the one a newcomer to the group gets */
#define GM_TITLE_FIRST_RANK 1
/* the professions ai_ChangeProfessionWindow offers, the title groups AI_PROFESSION_FIRST .. AI_PROFESSIONS, and the
   action points a change costs: to a group whose title the character holds, to another */
#define AI_PROFESSION_FIRST 1
#define AI_PROFESSIONS 15
#define AI_PROFESSION_COST_HELD 4
#define AI_PROFESSION_COST_NEW 8
/* the titles of the town guard (the title group 10) */
#define GM_TITLE_GUARD_FIRST 0x34
#define GM_TITLE_GUARD_LAST 0x39
/* the totals of AIPLAYERREC.missionMoney, by the round's figures rolled into them (main.c main_CloseRoundFigures) */
#define AI_MISSION_MONEY_THEFT 0  /* burglaryTakings + gangTakings */
#define AI_MISSION_MONEY_LOOT 1   /* lootTakings */
#define AI_MISSION_MONEY_RANSOM 2 /* ransomTakings */
#define AI_MISSION_MONEY_MADE 3   /* madeValue */
#define AI_MISSION_MONEY_TRADE 4  /* the character's AICHAR.kontorTrade + kontorTradeReverse */
#define AI_MISSION_MONEYS 5
/* a player record's (AIPLAYERREC, src/zig/world/player_record.zig) state that is its player's machine's alone: the
   camera the view restores, and the odds of the dice and poker games, which the round change sets on that machine and
   only its games read (gm_PlayerViews, gm_PlayerView) */
typedef struct GMPLAYERVIEW {
  float camAngle;   /* the camera angle factor (sv_CameraAngleFactor), -1 none */
  D3VECTOR4 camPos; /* the camera position */
  D3VECTOR camRot;  /* its rotation */
  float duelBias;   /* who starts a dice duel (ai_DuelStart) */
  float tavernChance; /* the chance of an invitation to the tavern dice game (ai_TavernDiceWindow) */
  float pokerChance;  /* the chance of sitting down to the gypsy poker game (ai_PokerGame) */
} GMPLAYERVIEW;

/* the port's: the round report's lines a player's windows book in his record by the player command round_spending
   (pcmd.h pcmd_BookSpending) */
#define AI_SPENT_UPGRADE 0    /* upgradeSpent */
#define AI_SPENT_RENOVATION 1 /* renovationSpent */
#define AI_SPENT_REPAID 2     /* loansRepaid */
#define AI_SPENT_DARK 3       /* spyPaid */
#define AI_SPENT_OTHER 4      /* cartSpent */
#define AI_SPENT_KINDS 5

typedef struct
    AIGOODSLIST { /* 0xb8 bytes, a goods list: filled by gm_CartGoodsList / gm_BuildingGoodsList
                  / gm_BuildingGoodsList17 (f3gm.c, which clear and fill it as 0x2e ints) */
  int capacity; /* 0x00, the store's capacity (its cap / lvl1c); ai.c walks the entries up to it */
  int count; /* 0x04, the number of entries filled */
  int limit
      [16]; /* 0x08, per entry the most of it the store takes (gm_ListStock): ai.c takes limit - amount as the room
               left */
  unsigned short item[16]; /* 0x48, per entry the goods id */
  int amount
      [16]; /* 0x68, per entry its amount (gm_ListAmount; the object's count in a cart's store) */
  int stockSum;  /* 0xa8, gm_CartGoodsList: the sum of the stocks */
  int amountSum; /* 0xac, gm_CartGoodsList: the sum of the amounts */
  int value; /* 0xb0, gm_CartGoodsList: the goods' value (gm_ItemPrice at 100 times the count) */
  struct AIOBJ *store; /* 0xb4, all three fillers: the store object (LAGERFLAECHE, _ALLGEMEIN or _TRANSPORT) */
} AIGOODSLIST;

#pragma pack(push, 1)
typedef struct
    AISERMON { /* 7 bytes, a church's sermon settings: its sermon object's +0x1c (AIOBJ.sermon),
                  sent whole as a G17B7 (cm_SendCreateSermon, ai_SermonWindow); the object
                  holds its hired helper here (he_AllocChurchService / he_RunChurchService: priest = the
                  helper, enabled = hired) */
  signed char
      text1; /* 0x00, the sermon's first text 0x1990 + it (0 .. 7), -1: none */
  signed char text2; /* 0x01, its second text 0x1998 + it (0 .. 7), -1: none */
  int priest;        /* 0x02, the netId of the priest who preaches, -1: none */
  unsigned char
      enabled; /* 0x06, nonzero once the owner paid for the sermons (reasoned name) */
} AISERMON;

typedef char ai_AssertAISERMON[sizeof(AISERMON) == 7 ? 1 : -1];

typedef struct
    HESPYREPORT { /* 0x1c bytes, the words 0x1c .. 0x37 of a spy report (AIOBJ kind 0xca, AIOBJ.report) that message
                     0x5e (cm_SendSpyReport) sends for a building (he.c's report) */
  AITIME when;    /* 0x00 (0x1c), the time of the report */
  int bld;        /* 0x0e (0x2a, AIOBJ.report.bld), the building it reports on */
  int worth; /* 0x12 (0x2e), a tenth of the owner's worth (at most 1.6 million) */
  int goodsValue; /* 0x16 (0x32), the price of the goods of the building's store */
  unsigned char burglaryProtection; /* 0x1a (0x36), the building's skill 7, "Einbruchschutz" in the thieves' guild's
                                       report window (TXT_MN_DIEBESGILDE_INFORMATIONEN_MENUE) */
  unsigned char
      know; /* 0x1b (0x37, AIOBJ.report.know), how much it knows, 2 .. 100 percent */
} HESPYREPORT;

typedef char ai_AssertHESPYREPORT[sizeof(HESPYREPORT) == 0x1c ? 1 : -1];
/* a cart's escort kinds (AIOBJ.cart.escort): 0 .. AI_CART_ESCORTS - 1, the transport window's escort picture cycles
   them (lcdom.c ai_TransportWindow) */
#define AI_CART_ESCORTS 3
/* a cart's patrol levels (AIOBJ.cart.patrolLevel): 0 .. AI_CART_PATROL_LEVELS - 1, the steps of the route settings'
   slider (rt.c rt_CartSettingsDialog) and of he_PatrolStep's waits */
#define AI_CART_PATROL_LEVELS 5
/* a cart's patrol switch (AIOBJ.cart.patrolOn): the route settings' toggle flips it between the two, the texts
   TXT_ROUTING_SETTINGS_ACTIVE and TXT_ROUTING_SETTINGS_ACTIVE_BUTTONS are indexed by it (rt.c rt_CartSettingsDialog) */
#define AI_CART_PATROL_OFF 0
#define AI_CART_PATROL_ON 1
/* the reserve of goods in a store (AIOBJ.reserve) counts quarters of the store's stock: up to all of them, the last
   step of the reserve button's cycle (lc.c ai_UpdateProdGoodsList, ai_UpdateStoreGoods) */
#define AI_GOODS_RESERVE_QUARTERS 4
/* a feast's menu and musicians (AIOBJ.feast.essen / musik, AIGRP's): 0 the best .. AI_FEAST_PICKS - 1 the least, the
   rows of the feast window (lcdom.c ai_FeastWindow); the least musicians are none, which a home without its music
   room gets (amr.c ai_EvalFest prices both by AI_FEAST_PICKS - 1 less the pick) */
#define AI_FEAST_PICKS 6
/* the original's upgrade mark in AIOBJ.flags13 of an object other than a cart (he_RunObjectUpgrade set it, the room's
   scene played the upgrade effect and cleared it, init_SyncSceneObjects); the port's: kept by this machine's screen
   (f3init.h init_MarkUpgrade), only the saves hold it in flags13 still (ls.c) */
#define AI_OBJ_UPGRADE_MARK 0xa0
typedef struct
    AIOBJ { /* 0x43 bytes, an object (table behind ai_Objects): carts, stores, the
               goods in a store, a workshop's level object; what gm_Query finds */
  unsigned short id; /* 0x00, the object's kind: the goods id (index into ai_Goods) or the gm_Query kind
                        (0x1d a cart, 0x116 ..., 300 a dark corner) */
  int objId; /* 0x02, the object's own id (0x500190 gives a new one; messages name the
                object by it, 0x4fea50 finds it by it) */
  int ownerId; /* 0x06, the id of the building / object / character holding it (gv.h AIOBJ.ownerId) */
  int holderId; /* 0x0a, set at creation (gm_CreateObject): the holder's building id, the holding
                   object's holderId or the holding character's netId (a cart: its owner
                   character's netId); a good shown as a fight scene's "WARE_" object: the id (AICHAR.id)
                   of the fight side's leader holding it (cm.c: cm_CheckDeath hands it to the defender) */
  int count; /* 0x0e */
  unsigned char
      fill; /* 0x12, how full the cart is in percent (msg.n = 100 - fill; below 0x21 a cart is free for a load, ai_MeisterTrade / ai_UnloadCarts) */
  signed char
      flags13; /* 0x13, flags: of a cart 0x20 (under repair: the guard patrol 0xa6 skips such a cart) and 0x40
                  (on a transport); of another object the original's 0xa0 (AI_OBJ_UPGRADE_MARK) */
  union { /* 0x1c .. 0x3a, the per-kind data */
    unsigned char
        kindData[0x1f]; /* 0x1c, the per-kind data that gm_CreateObject clears before it sets them by kind */
    struct
    { /* a workshop's level object; a stall (its capacity), a cargo (its slots) */
      unsigned char
          lvl1c; /* 0x1c, a workshop's levels, compared with AIENTRY need1c / need20 */
      unsigned char lvl1d; /* 0x1d */
    } level;
    unsigned char cap
        [2]; /* 0x1c, of the objects 0x2a / 0x116: two capacities from the building
                kind (gm_SetCapacities) */
    unsigned int
        reserve; /* 0x1c, of goods in a store: the quarters of the store's stock (gm_ListStock)
                    kept from buyers other than its owner (cm.c 0x4c70b0), 0 .. AI_GOODS_RESERVE_QUARTERS;
                    AI_GOODS_RESERVE_QUARTERS when created there for a character of kind 6 / 7; lc.c
                    ai_UpdateProdGoodsList and ai_UpdateStoreGoods set it, the port's: by the player command
                    pcmd_SetGoodsReserve */
    struct
    { /* of a cart (gm_Query kind 0x1d) */
      int bldId; /* 0x1c, the id of its building (main_EndRound looks it up with gm_BuildQuery(1, 1, id)) */
      unsigned int
          flags20; /* 0x20, bit 0: a master of its building works on an order, the cart is his (sv_MarkMasterCarts
                      sets it each minute): its transport's escorts come from the goods' value, a market goal is
                      the nearest market, no arrival news, no patrol, and the transport window keeps the player's
                      escort, route and sending off it (he_c.c, lcdom.c); no other bit is set */
      struct HEEVENT *
          job24; /* 0x24, a job whose cartBld names a building (sv_RefreshPanel prints that building's kind; reasoned: the job the cart runs) */
      signed char
          escort; /* 0x28, its escort kind 0 .. AI_CART_ESCORTS - 1 (he_AllocTransport picks it by the goods'
                     value, gm_LevelPayout prices it; lcdom.c ai_TransportWindow sets it, the port's: by the
                     player command pcmd_SetCartEscort) */
      RTROUTE_REF route; /* 0x29, its route (rt_Routes, rt.c rt_Route; message 0x68 sets it) */
      int routeIdx; /* 0x2d, the index of its current point in that route (rt_PointAt; he_RunTransport, rt.c) */
      unsigned char
          patrolLevel; /* 0x31, of a guard cart: picks the steps it waits at its route's start, 12, 8, 4, 2, 0
                          for 0 .. AI_CART_PATROL_LEVELS - 1 (he_PatrolStep; reasoned: a level; rt.c
                          rt_CartSettingsDialog sets it, the port's: by the player command pcmd_SetCartPatrolLevel) */
      unsigned char
          patrolWait; /* 0x32, of a guard cart: the steps waited so far at its route's start (he_PatrolStep) */
      unsigned char
          patrolOn; /* 0x33, of a guard cart: AI_CART_PATROL_ON for the carts the patrol event 0xa6 steps
                       (he_RunPatrolEvent: those not AI_CART_PATROL_OFF); rt.c rt_EditCartRoute and
                       rt_CartSettingsDialog set it, the port's: by the player command pcmd_SetCartPatrolOn */
    } cart;
    struct
    { /* of a weapon item (kind 5 in a character's inventory) */
      int unk1c; /* 0x1c */
      int usesLeft; /* 0x20, the uses left of a kind 1 / 2 weapon (cm_CharWeapon refuses it at 0; the portrait
                       box shows it) */
    } weapon;
    struct
    { /* of a good held in a character's inventory (ai_InventoryHas, ai_BuildingHasItem,
         the inventory window, the Domizil goods' clock lc_UpdateGoodsReserves) */
      int minutesLeft; /* 0x1c, of a Domizil good in use: the minutes its effect still runs
                          (lc_UpdateGoodsReserves counts it down from G9DOMIZIL.minutes) */
      signed char
          inUse; /* 0x20, of a Domizil good: set to 1 by ai_UseGood with minutesLeft (the name is
                    a reasoned guess) */
      int active; /* 0x21, nonzero when the object counts as held, of a Domizil good while its
                     effect runs (ai_InventoryHas tests it; lc_UpdateGoodsReserves clears it
                     when minutesLeft runs out; the name is a reasoned guess) */
      int placeBldId; /* 0x25, the id of the building the object stands in (reasoned guess:
                         ai_BuildingHasItem compares it with AIBLD.id) */
      int unk29; /* 0x29 */
      AITIME
      since; /* 0x2d, of a Domizil good in use: when minutesLeft was last counted down */
    } good;
    struct
    { /* of a dark corner (gm_Query kind 300 in a shop / a tavern room) */
      int recs
          [3]; /* 0x1c .. 0x27, three record ids for gv_EvidencePrice (0x4ab080 tries them in turn), the three
                  evidence offers */
      int cornerYear; /* 0x28, the dark-corner menu offers its order 0x74 (0x18a7) only while this is below
                         ai_Clock.year (ai_DarkCornerMenu; reasoned: the year of the last order) */
    } corner;
    struct
    { /* of a room of a building (the objects of AIBLD.objList the enter-building driver walks) */
      int locked; /* 0x1c, nonzero: the room's contacts open ai_UnlockRoomWindow, which clears it when paid */
      int unlockPrice; /* 0x20, the money ai_UnlockRoomWindow asks; cleared with locked */
    } room;
    struct
    { /* of an alchemist's laboratory device (kinds 0x24b / 0x256 / 0x266 in the
         building's objList, he_LabIncident) */
      int broken; /* 0x1c, 0 while it works; the laboratory incident adds 1 (reasoned name) */
      int repair; /* 0x20, the incident adds 3 .. 6 (reasoned guess: the repair time) */
    } lab;
    AISERMON
    sermon; /* 0x1c .. 0x22, of a church's sermon object (gm_Query kind 0x1b5 in its
               objList; cm_SendCreateSermon makes it) */
    HESPYREPORT
    report; /* 0x1c .. 0x37, of a spy report (gm_Query kind 0xca in a building) its record as message 0x5e
               sends it (the cm_ExSpyReport handler writes it): when is the record the reports window passes
               (text 0x19fc), bld the building it reports on (ai.c 0x4817a0, he.c's raid 0x5461c0), skill
               (reasoned: the guard level it found: the AI burgles only when know reaches util_Random(20) +
               twice it, ai.c 0x481ef0), know how much it knows, in percent (ai.c spies again below a random
               50 .. 99; the round settlement lowers it by twice the building's rank and drops the report at 5
               or less, main.c; the raid adds it to its chance) */
    int seats
        [4]; /* 0x1c .. 0x2b, of a table (kind 0x12d in a building): the ids of the characters at its
                four seats, -1 free (message 0x54 'join' / 'leav' / 'cler', cm_SendTableRequest) */
    struct
    { /* of a feast table object (gm_Query kind 0x17 in a building, he.c 0x5437c0) */
      int guests
          [4]; /* 0x1c .. 0x2b, the guests' netIds (gm_FindChar; ai_FeastWindow writes them), -1: none */
      unsigned char essen; /* 0x2c, the menu pick (AIGRP.essen), below AI_FEAST_PICKS */
      unsigned char musik; /* 0x2d, the musician pick (AIGRP.musik), below AI_FEAST_PICKS */
    } feast;
  };
} AIOBJ;
#pragma pack(pop)

typedef char ai_AssertAIOBJ[sizeof(AIOBJ) == 0x33 ? 1 : -1];

#pragma pack(push, 8) /* naturally aligned (the including units may be inside pack(1)) */
/* what each machine keeps of an object for its scene, by its place in ai_Objects */
typedef struct AIOBJVIEW {
  struct D3OBJECT *obj;        /* the scene object that shows it (sv_DrawItemNames draws its name above it) */
  struct CHARACTER *sceneObj; /* of a cart, the cart man or the horse that shows it (gm_CreateObject, ch_Create) */
} AIOBJVIEW;

/* an object's place among the lists, by its place in ai_Objects: rebuilt from the holders on load
   (ls.c ls_FixupAfterLoad) */
typedef struct AIOBJLINKS {
  struct AIOBJ *list; /* the head of the objects it holds */
  struct AIOBJ *next; /* the next object of the list that holds it (an inventory, a building's, an object's) */
} AIOBJLINKS;
#pragma pack(pop)

#pragma pack(push, 8) /* naturally aligned (the including units may be inside pack(1)) */
typedef struct AIMSG { /* 0xf8 bytes, given to cm_SendLongMessage */
  int unk00;
  unsigned char type; /* 0x04 */
  char pad05[3];
  int to;         /* 0x08, the receiving player's netId (every sender
                     writes the building owner's netId) */
  int fromId;     /* 0x0c, the sending building's id */
  int nIds;       /* 0x10, how many of ids[] are set (msg.ids[msg.nIds]++) */
  int reserved14; /* 0x14, only ever written 0 (hst.c: -1), no reader names it (f3init.c's view names it so) */
  char pad18[0x10];
  AITIME time; /* 0x28 */
  unsigned char
      flags; /* 0x36, the message flags (1 / 2 / 9; he.md's message record) */
  char pad37;
  int ids[8]; /* 0x38 */
  union {       /* 0x58..0xf7: the kinds' words, each kind's record from 0x58 (the event takes them over 0x54
                   further on, HEEVENT 0xac..) */
    struct {    /* the generic record: the word kinds (news, AI orders, fire) fill arg[], the cart and trade kinds
                   name the same words; the flag bytes and ids behind them */
      union {
        int arg[11]; /* 0x58 */
        struct {       /* the cart and trade kinds */
          int cart;    /* 0x58, the cart's (or the store's) objId */
          int startBld; /* 0x5c, the building the cart starts at: of the move 0xf the transport's start
                           (HEEVENT.transport.start), of the trade 0xb the first building it trades at
                           (HEEVENT.trade.building) */
          int target; /* 0x60, of the move 0xf the goal building or route point (HEEVENT.transport.goal), of the trade
                         0xb the trading character's netId (HEEVENT.trade.trader) */
          int dst[6]; /* 0x64, 0..2 sold, 3..5 bought */
          unsigned short item[6]; /* 0x7c */
          int amount[3]; /* 0x88, of the bought goods */
        };
      };
      char pad94[8];
      unsigned char
          textFlags; /* 0x9c, of a note with a text (cm_SendPartyNote): 0xc, 0xe with the party's
                        building, | 0x10 when a second text follows the first */
      unsigned char
          deferTrade; /* 0x9d, 1 in the trade message 11 when the AI is over its work limit
                         (ai_WorkLoad > ai_WorkLimit); the event keeps it at +0xf1 (HEEVENT.flags,
                         nonzero defers the posting) */
      unsigned char
          flag9e; /* 0x9e, 1 in the guard cart's message 0xf (he_PatrolStep); the meaning is
                     not known */
      char pad9f;
      int postingEvent; /* 0xa0, of the move message 0xf the id of the event that posted it (the trade
                    event's, he_AllocTrade); -1 from the lost cart (ai_MeisterCollectTrans), 0 from
                    the patrol (he_PatrolStep) */
      int srcEvent; /* 0xa4, of the explosion message 0x4f from a fire (he_RunFire): the fire
                       event's id (the burning event 0x4f keeps it at +0xf8) */
      char pada8[8];
      unsigned char
          ownerNews; /* 0xb0, 1 in the explosion message 0x4f (gv_ExplodeShot): the burning event keeps it as
                        burning.news, the owner gets the message box */
      char padb1[0x47];
    };
    AITIME
    inviteWhen; /* 0x58, of the feast invitation 0x36 (he.c 0x5436a0): the time the feast
                   starts, the event's end clock */
    unsigned short
        itemId; /* 0x58, the good a buy / move message is about (the 16-bit stores) */
    unsigned char
        thiefClass; /* 0x58, of the thief message 0x16 (ai_SendFreeThieves): 3 when the
                       candidate's skills[3] is below its skills[2], else 2 */
    struct
    { /* the countdown message 0x51 (hst.c's FERNHANDEL_RAUBRITTER command,
         ai_CommandRemoteTradeRaider); the event keeps the words 0x54 further on
         (HEEVENT.countdownRuns) */
      unsigned char
          countdownRuns; /* 0x58, the runs the countdown event lasts */
      char
          countdownDir; /* 0x59, the command's direction letter N / S / O / W / A */
    };
    struct
    { /* the hire requests of the personnel book (ai_PersonnelBook): 6 a worker for
         a row, 7 the building's master; the event keeps the words 0x54 further on
         (HEEVENT.workerHire, masterHire) */
      unsigned char
          hireTitle; /* 0x58, of 6 the staff kind hired (AIBTYPE.apprenticeKind), of 7 0 */
      unsigned char hireFlag; /* 0x59, of 6: 1 */
      union {
        struct {
          int hireRows
              [HE_HIRE_ROWS];     /* 0x5c, of 6: 1 for the row the worker is hired for */
          int hireRoom; /* 0x8c, of 6: the objId of the room the panel shows (sv_PanelShown), -1 at home */
        };
        struct {
          int hireMaster;     /* 0x5c, of 7: 1 */
          int hireMasterRoom; /* 0x60, of 7: as hireRoom */
        };
      };
    };
    struct
    { /* the repair message (HE_REPARATUR) of a worn cart (ai.c, he_c.c's cart check, lcdom.c's repair
         window) */
      int car;  /* 0x58, the cart's objId */
      int n;    /* 0x5c, the fill to repair: 100 - AIOBJ.fill */
      int pad60;
      int mode; /* 0x64, 5 from the AI and the cart check, 4 from the player's window */
      char pad68[0x1c];
      int cost; /* 0x84, 0 from the AI and the cart check, 1 from the player's window */
    } repair;
    struct
    { /* the beat-up message 0x1a (HE_PRUEGEL; ai_DecideBeatUp's order, lcdom.c ai_BeatingWindow) */
      int obj; /* 0x58, a random object of the victim (ord_RandomObjectId) */
      int pad5c;
      int ch; /* 0x60, the netId of the victim */
      char pad64[0x20];
      int cost; /* 0x84, the amount the decide callback (ai_DecideBeatUp's worth estimate) or the
                   window puts on the brawl (ai_ExecuteBeatUp) */
    } beatUp;
    struct
    { /* the patrol message 0x43 (HE_STREIFE, ai_CalcMeisterWache) */
      int target; /* 0x58, the building patrolled to */
      int bld;    /* 0x5c, the guard house */
      int pad60[4];
      int guards[4]; /* 0x70, the netIds of up to four idle guards, -1 the rest */
      char pad80[9];
      signed char
          roll; /* 0x89, a random 2 .. 5; it lands at the event's +0xdd, after patrolRound; no
                   reader known */
    } patrol;
    struct
    { /* the timed fire and storm messages 0x4e / 0x50 (ord_UpdateMessageEvent; hst.c's BRAND /
         WIRBELSTURM commands) */
      int target; /* 0x58, -1 */
      char pad5c[0x40];
      int radius; /* 0x9c, 1000; the event keeps it at +0xf0 (HEEVENT.fire.radius, storm.radius) */
    } disaster;
    struct
    { /* the free-object message 0x4a of the AI message 0x2e (rmsg.c
         ai_MsgFreeBuildingObjectType2e) */
      int chr; /* 0x58, the netId of the character it names */
      int bld; /* 0x5c, the sending building's id (fromId) */
      int obj; /* 0x60, the objId of the building's main object */
      unsigned short
          textId; /* 0x64, the news text (0x12e7 + the AI message type) */
    } freeBuilding;
    struct
    { /* the skill-bonus message 0x82 (its event's words HEEVENT.skillBonus*, 0x54
         further; he_StartSkillBonus) */
      unsigned char
          skill1; /* 0x58, the first skill number (HEEVENT.skillBonusSkill1) */
      unsigned char skill2; /* 0x59, the second skill number */
      float bonus1; /* 0x5c, the bonus for skill1 (negative: a malus) */
      float bonus2; /* 0x60, the bonus for skill2 */
      int hours;    /* 0x64, how long it lasts (HEEVENT.skillBonusHours) */
    } skillBonus;
    struct
    { /* the effect message 0x76 of a Domizil good used on a target (the event
         keeps these words 0x54 further: HEEVENT.effectGood at 0xc2) and
         the send-home message 0x77 of the good 0x178 (target only) */
      int target; /* 0x58, the id of the target (a building) */
      char pad5c[0x12];
      unsigned short good; /* 0x6e, the Domizil good (G9DOMIZIL.id) */
    } effect;
    struct
    { /* the AI message 0x42 (ai_PostRandomMessages): the record a G14MSG view points
         at (id at 0x58, type at 0x5c) */
      int chr; /* 0x58, the character the message is for (G14MSG.id) */
      unsigned short
          type; /* 0x5c, the message type 0 .. 0x44 (G14MSG.type) */
    } aiMsg;
    struct
    { /* the goods orders 0x14 / 0x15 (ai_SendJobOrders, lc.c's herb and search windows) */
      unsigned char
          count; /* 0x58, how many workers the order names (its nIds) */
      unsigned short item; /* 0x5a, the good to make (AIENTRY.item) */
      int obj; /* 0x5c, the objId of the workshop of 0x14 (the order event's word at 0xb0) */
      int room; /* 0x60, of 0x15 the objId of the workshop or room (-1: none) */
    } goodsOrder;
    struct {              /* the rank message 0x69 (gv_CheckRankUp) */
      unsigned char rank; /* 0x58, the new rank (AICHAR.titleLevel) */
      int ch; /* 0x5c, the netId of the character who rose */
    } rankUp;
    struct {       /* the pamphlet message 0x35 (0x4aa940) */
      AITIME when; /* 0x58, the game time it was sent */
      int about; /* 0x68, the netId of the character it is about */
      char pad6c;
      unsigned char variant; /* 0x6d, a random text variant 0..0x1c */
    } pamphlet;
    struct
    { /* the church service message 0x2b (HE_GOTTESDIENST; he_PostChurchServices, one per church) */
      int w58; /* 0x58, not written by the senders */
      unsigned char
          mode; /* 0x5c, posted 0; the event keeps it at +0xb0 (a reasoned guess: a mode byte, its
                   reader is not read yet) */
    } service;
    struct
    { /* the grave lease offer 0x92 to a player (gv_GraveyardTurn; he_AnswerGraveLease answers it with gv_OrderExtendGrave) */
      int bld;             /* 0x58, the graveyard building's id */
      int size;            /* 0x5c, the grave size */
      unsigned char entry; /* 0x60, the entry of that size */
      int price; /* 0x64, the lease price (gv_LeasePrice) */
      int years; /* 0x68, the years the lease is extended by (10) */
    } lease;
    struct
    { /* the graveyard work 0x8d on a grave (ai_GraveCare; he_HasGraveWork finds its event) */
      int w58;             /* 0x58, not written by the senders */
      int size;            /* 0x5c, the grave's size (list) */
      unsigned char index; /* 0x60, its index in that list */
    } graveWork;
    struct
    { /* the payment message 0x27 (lc.c ai_MoneyMessengerWindow); the payment
         event keeps its words 0x54 further on (HEEVENT.moneyMessenger) */
      int bld; /* 0x58, the bank the money goes out from (AIBLD.id) */
      unsigned char
          town; /* 0x5c (reguild: player), the town slot (ai_Towns) whose money it pays out */
      int amount; /* 0x60, the amount paid out, the messenger's fee taken */
    } payment;
    struct
    { /* the apprenticeship message 0x5e (lc.c ai_ChooseProfessionWindow; am.c's
         ai_ExecuteApprenticeship) */
      int parent; /* 0x58, the netId of the parent who pays */
      unsigned char
          bldClass; /* 0x5c, the building class the child learns in (gm_TitleNumber) */
      int price; /* 0x60, the fee */
    } apprenticeship;
    struct {      /* the university message 0x5f ("Studium", ai_ExecuteStudy, trialwin.c's university window) */
      int parent; /* 0x58, the netId of the parent who pays (HEEVENT.universityParent) */
      int pad5c;
      int price; /* 0x60, the offer's price (trialwin.c offers[i].price; the decide callback's s1->arg2) */
      unsigned char subject; /* 0x64, the offer chosen (s2->ref) */
      unsigned char level;   /* 0x65, the offer's second value (s2->arg2) */
    } study;
    struct { /* the talent training message 0x60 (lc.c ai_TalentWindow, am.c
                ai_ExecuteTrainSkill / ai_ExecuteTrainJobSkill) */
      unsigned char base;  /* 0x58, not written by the senders: the event's alloc (he_StartTraining) sets
                              its trainBase there */
      unsigned char range; /* 0x59, as base: the event's trainRange */
      unsigned char
          talent; /* 0x5a, the talent (AICHAR.skills index) the training raises */
    } training;
    struct { /* the sabotage message 0x19 (lc.c ai_SabotageCallback) */
      int bld; /* 0x58, the building sabotaged (AIBLD.id; the player's sabotage
                  event 0x19 keeps it at +0xac, HEEVENT.bldId) */
      char pad5c[0x20];
      int price; /* 0x7c, the price paid for it */
    } sabotage;
    struct
    { /* the room upgrade message 0x1f (lc.c ai_RoomUpgradeWindow); the event
         keeps the words 0x54 further on (HEEVENT.roomUpgrade) */
      int bld; /* 0x58, the building upgraded (AIBLD.id) */
      unsigned short
          good; /* 0x5c, the upgrade good built in (ai_Goods type 2 or 6) */
    } roomUpgrade;
    struct
    { /* the blackmail contact's letter 0x47 (lc.c ai_BlackmailContactWindow,
         ai_BlackmailContact) */
      int from;   /* 0x58, the netId of the sender */
      int victim; /* 0x5c, the netId of the character it is sent to */
      unsigned short
          text1; /* 0x60, its first text, 0x1d6d + a roll 0 .. 8 */
      unsigned short
          text2; /* 0x62, its second text, 0x1d76 + a roll 0 .. 8 */
    } letter;
    struct
    { /* the master exam question 0x7e (he_RunExamOffer); the question event keeps
         the words 0x54 further on (he.c HEEVENT.examBox*) */
      int chr;    /* 0x58, the netId of the character asked */
      int examId; /* 0x5c, the id of the exam offer event 0x7f that asks (he.c HEEVENT.examOffer*) */
      AITIME due; /* 0x60, the answer is due: now + 2 hours */
    } exam;
    struct
    { /* the investment's return 0x56 (he_RunInvestmentOffer posts it) */
      unsigned char
          wait; /* 0x58, the runs it waits before it pays (HE_INVESTMENT_RETURN_WAIT; HEEVENT.investmentWait) */
      int amount; /* 0x5c, the sum invested (HEEVENT.investmentStake) */
    } investment;
    struct
    { /* the AI message 0x6a he_RunTraining posts when a player's skill reaches a
         new level; the event 0x6a takes the words over at +0xac (he.c HEEVENT.skillUp*) */
      unsigned char skill; /* 0x58, the skill (AICHAR.skills index) */
      int level; /* 0x5c, its new level: the value / 42 */
    } skillLevel;
    struct
    { /* the AI message 0x78 he_BeginPlague posts to every player character */
      int bld;    /* 0x58, the start building's id */
      int target; /* 0x5c, the target building's id: the start building */
      int next;   /* 0x60, -1 */
      int walk;   /* 0x64, the event's walk index */
      int step;   /* 0x68, the event's walk step */
      int left;   /* 0x6c, the event's countdown */
    } plague;
    struct
    { /* the AI credit message 0x23 (a bank's offer, ai_ExecuteTakeCredit) */
      int bld;  /* 0x58, the bank building's id */
      int from; /* 0x5c, the netId of the character who takes the credit */
      int amount; /* 0x60, the sum lent (ORDCREDIT.amount) */
      int term;   /* 0x64, the term in rounds, 2 .. 7 (ORDCREDIT.term) */
      int pad68;
      int interest; /* 0x6c, the rate (ORDCREDIT.interest) */
    } credit;
    struct { /* the build message 0xd (ai_ExecBuildBuilding 0x4a5320, amt.c, lc.c's build window) */
      int owner; /* 0x58, the netId of the character who builds */
      int kind;  /* 0x5c, the building type */
      int cost;  /* 0x60, its price (gm_BuildingKindCost; amt.c: 0) */
      char pad64[0x1c];
      D3VECTOR4
      pos; /* 0x80, the plot's world position (ai_ObjectPosition, a 0x10-byte vector) */
      float rot
          [3]; /* 0x90, the plot's angles (ai_ObjectAngle: [1] the turn) */
      char path
          [0x5c]; /* 0x9c, the path of the building's model group ("...gebaeude/" "*gb_<NAME>.ogr");
                     the size is reasoned: up to the record's end */
    } build;
    struct
    { /* the espionage message 0x18 (lc.c ai_EspionageAmountCB); the event keeps
         the words 0x54 further on (HEEVENT.spying.victim is the target) */
      int bld; /* 0x58, the spying player's own building (AICHAR.residence's id), -1: none */
      char pad5c[0x14];
      int target; /* 0x70, the netId of the character spied on */
      char pad74[0x1c];
      int price;  /* 0x90, the price paid */
      int length; /* 0x94, the length picked on the slider, 0 .. 2 */
    } espionage;
  };
} AIMSG;
#pragma pack(pop)

typedef char ai_AssertAIMSG[sizeof(AIMSG) == 0xf8 ? 1 : -1];

/* AIGOOD.type of the carts, the kind gm_Query's criterion 4 names them by */
#define AI_GOODS_CART 0x1d
/* AIGOOD.type of the stores: a workshop's (ob_LAGERFLAECHE: the production window, lc.c ai_UpdateProdGoodsList) and
   the others (ob_LAGERFLAECHE_ALLGEMEIN, ob_IMPORTLAGER, ob_EXPORTLAGER: the store window, ai_UpdateStoreGoods); the
   transport window finds a room's store by them (lcdom.c ai_TransportWindow) */
#define AI_GOODS_PRODUCTION_STORE 5
#define AI_GOODS_STORE 0x11
/* AIGOOD.type of the currencies, whose objects count a holder's money (gm_SumSlotAmounts, gm_Query's criterion 4 9);
   a town slot's money good (GMTOWN.moneyGood) is one */
#define AI_GOODS_MONEY 9
/* AIOBJ.fill of a new object (gm_CreateObject): full */
#define AI_OBJ_FULL 100
#pragma pack(push, 1)
typedef struct AIGOOD { /* 0x41 bytes, ai_Goods[] */
  signed char type;     /* 0x00, the goods' kind (AI_GOODS_CART ..; gm_Query's criterion 4) */
  char name[0x20]; /* 0x01 */
  unsigned char cls; /* 0x21, the goods class (gm_ClassBuildingTbl's index) */
  unsigned int
      workTime; /* 0x22, reasoned: the production time of one unit (the item tooltip shows it, in a building divided by the staff factor; ai_CalcEntryCost divides the margin by it) */
  unsigned short need[4]; /* 0x26 */
  unsigned short in[4];   /* 0x2e, the goods it is made of */
  unsigned short
      batch; /* 0x36, the amount one production run makes (the store needs room for
                it and the market that much plus the stock; he.c 0x5690c0 hands it out) */
  int price; /* 0x38, the cached price of 100 pieces / 32 (gm_ItemPrice), 0: not computed yet */
  char pad3c[4];
  unsigned char
      noSale; /* 0x40, nonzero: shown in the item tooltip instead of the price (text 0x21,
                 ai_OpenItemTooltip; reasoned: not for sale, ai_DecideProduceGood never produces such a good) */
} AIGOOD;
#pragma pack(pop)

typedef char ai_AssertAIGOOD[sizeof(AIGOOD) == 0x41 ? 1 : -1];

#endif
