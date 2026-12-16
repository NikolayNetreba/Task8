#pragma once

#include "tree.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>

bool fold_constants(Node** node_ptr);
bool eval_func_const(int func_code, double arg, bool has_second_arg, double arg2, double* out);
bool eval_op(int op, double a, double b, double* out);
