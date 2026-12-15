#ifndef FORMAT_H
#define FORMAT_H

#include <stdio.h>

#include "exec.h"

/* Writes a result the way the REPL prints it, followed by a newline. */
void format_result(const Result *res, Arena *a, FILE *out);

#endif
