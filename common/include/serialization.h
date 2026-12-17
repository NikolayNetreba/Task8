#pragma once

#include "tree.h"

#include <stdio.h>

// Нумерация в ширину. 0 — пустая ссылка, 1 — корень.
typedef struct {
    const Node* node;
    size_t left;
    size_t right;
} IndexedNode;

IndexedNode* index_tree(const Node* root, size_t* count);
bool write_tree(FILE* out, const Tree* tree);
bool read_tree(FILE* in, Tree* out);
