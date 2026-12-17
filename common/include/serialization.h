#pragma once

#include "tree.h"

#include <stdio.h>

bool write_tree(FILE* out, const Tree* tree);
bool read_tree(FILE* in, Tree* out);
