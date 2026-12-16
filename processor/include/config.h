#pragma once
#include <stdint.h>

#define DEBUG

typedef int32_t elem_t;
typedef int64_t intermediate_t;

const int accuracy = 1000;

#define ELEM_PRINT(elem) fprintf(stderr, "%lg\n", (float)elem)
#define ELEM_POISON 666777 // Im filling data with this default value
