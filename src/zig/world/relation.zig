//! The characters' relations: what each character thinks of each other (f3gmt_Relations_tbl) and remembers of him
//! (ai_RelationMem_arr), both by [subject][viewer], -127 .. 127. The relation messages (cm.c cm_ExRelations) move
//! them in place on every machine.

/// a table's side: the characters of ai_Chars
pub const characters = 0x300;

/// [subject][viewer]: the viewer's opinion of the subject, or what he remembers of him
pub const Table = [characters][characters]i8;
