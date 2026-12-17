#pragma once

#include "tree.h"
#include <stdio.h>

typedef struct {
    FILE* out;
    const Tree* tree;

    size_t* globals;
    size_t* offsets;
    const Node** functions;

    size_t global_count;
    size_t var_count;
    size_t label_count;
} Backend;

bool generate_asm(FILE* out, const Tree* tree);
