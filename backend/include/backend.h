#pragma once

#include "tree.h"
#include <stdio.h>

typedef struct {
    FILE* out;
    Tree* tree;

    Node** functions;
    size_t* offsets;
    size_t frame_size;
    size_t next_label;
} Backend;

#define RUN_COMMAND(command) \
    do {                     \
        if (!(command))      \
            return false;    \
    } while (0)

// #define OUT_ASM(cmd, ...) RUN_COMMAND(fprintf(ctx->out, cmd "\n" __VA_OPT__(, ) __VA_ARGS__) >= 0) // ##__VA_ARGS__

#define OUT_ASM(...) RUN_COMMAND(fprintf(ctx->out, __VA_ARGS__))

#define NODE_NAME(node) (ctx->tree->names[(node)->var_idx].text)

#define PUSH_LOCAL(offset) OUT_ASM("PUSH [BX+%zu]\n", (offset))
#define POP_LOCAL(offset) OUT_ASM("POP [BX+%zu]\n", (offset))
#define IN_LOCAL(offset) OUT_ASM("IN [BX+%zu]\n", (offset))

bool generate_asm(FILE* out, Tree* tree);
