#ifndef PARSER_H
#define PARSER_H

#include <stdint.h>

#define MAX_KEY_LEN 64
#define MAX_VALUE_LEN 256
#define MAX_NUMBER 1000000000LL

typedef enum {
    CMD_BLANK,
    CMD_BAD,
    CMD_CAP,
    CMD_TICK,
    CMD_SET,
    CMD_GET,
    CMD_TOUCH,
    CMD_DEL,
    CMD_STATS,
    CMD_DUMP
} CommandKind;

typedef struct {
    CommandKind kind;
    char key[MAX_KEY_LEN + 1];
    char value[MAX_VALUE_LEN + 1];
    int64_t num_a;
    int64_t num_b;
} Command;

void parse_line(const char *line, Command *out);

#endif
