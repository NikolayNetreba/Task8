#pragma once

#include "lexer.h"
#include "tree.h"

bool parse_program(const TokenArray* tokens, Tree* out);
