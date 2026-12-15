#ifndef PATH_H
#define PATH_H

#include "buf.h"

/* Checks that every '%' starts a valid escape that is not %00. */
int path_valid_percent(const char *path);

/* Expands %XX escapes. The input must have passed path_valid_percent. Caller frees. */
char *path_decode_segment(const char *seg);

/* Removes empty and "." segments and resolves ".." on the raw path.
 * Fills kept with the raw segments. Returns the normalized path. Caller frees. */
char *path_normalize(const char *path, StrVec *kept);

#endif
