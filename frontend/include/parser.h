#pragma once

#include "lexer.h"
#include "tree.h"

// При успехе дерево владеет всеми именами и узлами. Освобождается tree_dtor().
bool parse_program(const TokenArray* tokens, Tree* out, Diagnostic* error);
