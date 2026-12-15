#ifndef COMPILER_H
#define COMPILER_H

#include <stddef.h>

#include "parser.h"

typedef enum { I_SET, I_SPLIT, I_JMP, I_BOL, I_EOL, I_MATCH } OpCode;

typedef struct {
    OpCode op;
    int x; /* jump target, or first split target */
    int y; /* second split target */
    const ByteSet *set; /* owned by the AST */
} Inst;

typedef struct {
    Inst *insts;
    size_t count;
    size_t cap;
} Prog;

/* Thompson construction. Returns 0 on success, -1 if the program would be too large. */
int compile_regex(const Node *root, Prog *prog);
void prog_free(Prog *prog);

#endif
