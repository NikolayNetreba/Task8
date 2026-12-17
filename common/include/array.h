#pragma once

#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>

static inline void* array_grow(void* data, size_t* capacity, size_t element_size) {
    size_t next = *capacity ? *capacity * 2 : 16;

    void* buffer = realloc(data, next * element_size);
    if (buffer != NULL) {
        *capacity = next;
    }
    return buffer;
}

#define ARRAY_SIZE(array) (sizeof(array) / sizeof((array)[0]))
