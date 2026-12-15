#ifndef OUTPUT_H
#define OUTPUT_H

#include "buf.h"
#include "trie.h"

/* Appends "200 handler name=value ..." (no newline). */
void output_match(Buf *out, const Match *m);
/* Appends "405 Allow: ..." (no newline). Adds HEAD when GET is listed. */
void output_allow(Buf *out, StrVec *methods);

#endif
