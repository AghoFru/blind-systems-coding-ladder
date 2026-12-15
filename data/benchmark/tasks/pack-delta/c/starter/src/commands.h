#ifndef COMMANDS_H
#define COMMANDS_H

#include "bytes.h"

/* Runs every line of input and appends the text output to out. */
void run_script(const char *input, size_t len, Buf *out);

#endif
