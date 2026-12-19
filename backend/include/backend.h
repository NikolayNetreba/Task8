#pragma once

#include "tree.h"
#include <stdio.h>

typedef struct {
    FILE* out;
    Tree* tree;

    size_t* offsets;
    size_t var_count;
    size_t label_count;
} Backend;

bool generate_asm(FILE* out, Tree* tree);
