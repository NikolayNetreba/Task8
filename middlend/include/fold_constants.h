#pragma once

#include "tree.h"
#include <assert.h>

bool fold_constants(Node** node_ptr);
bool eval_op(int op, double a, double b, double* out);
