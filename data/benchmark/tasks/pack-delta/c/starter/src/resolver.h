#ifndef RESOLVER_H
#define RESOLVER_H

#include "pack.h"

#define MAX_CHAIN_DEPTH 50

/* Resolves object idx to its content. The result replaces the content of out. */
Status resolve_object(const Pack *p, int idx, Buf *out);
/* Number of delta links between object idx and its raw root. */
int resolve_depth(const Pack *p, int idx);
/* Resolves every object in insertion order. On failure bad_idx names the object. */
Status resolve_verify(const Pack *p, int *bad_idx);

#endif
