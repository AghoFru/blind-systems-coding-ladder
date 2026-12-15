#ifndef COMMANDS_H
#define COMMANDS_H
#include <stddef.h>
#include <stdio.h>

#include "store.h"
#include "wal.h"

typedef struct {
    Wal wal;
    Db db;
} Session;

void session_init(Session *s);
void session_free(Session *s);
/* Runs one command line (no newline) and writes its output lines to out. */
void session_run_line(Session *s, const unsigned char *line, size_t len, FILE *out);

#endif
