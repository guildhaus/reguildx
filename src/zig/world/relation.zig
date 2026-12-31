//! The characters' opinions of each other (ai_Opinions) and the memory of what each did to the other
//! (ai_OpinionMemory), both -127 .. 127. The relation messages (cm.c cm_ExRelations) move them in place on every
//! machine: a deed adds to the opinion and, for some, to the memory, the memory fades, and a feud starts against the
//! character remembered worst (ai.c ai_StepFeud).

/// a table's side: the characters of ai_Chars
pub const characters = 0x300;

/// [subject][viewer]: the viewer's opinion of the subject, or the viewer's memory of the subject's deeds
pub const Table = [characters][characters]i8;
