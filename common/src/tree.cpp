#include "tree.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

Node* node_ctor(NodeType type, double val, int code, int var_idx, Node* left, Node* right) {
    Node* node = (Node*)calloc(1, sizeof(*node));
    assert(node);

    node->type = type;
    node->val = val;
    node->code = code;
    node->var_idx = var_idx;
    node->left = left;
    node->right = right;

    return node;
}

Node* copy_node(Node* node) {
    if (node == NULL) {
        return NULL;
    }

    return node_ctor(
        node->type,
        node->val,
        node->code,
        node->var_idx,
        copy_node(node->left),
        copy_node(node->right));
}

VarTable* var_table_init(size_t size) {
    VarTable* table = (VarTable*)calloc(1, sizeof(*table));
    if (!table) {
        return NULL;
    }
    table->names = (const char**)calloc(size, sizeof(*table->names));
    table->size = 0;
    table->capacity = size;

    return table;
}

void var_table_dtor(VarTable* table) {
    if (table == NULL) {
        return;
    }

    for (size_t i = 0; i < table->size; i++) {
        free((void*)table->names[i]);
    }
    free(table->names);
    free(table);
}

void node_dtorDEF(Node* node, const char* a) {
    if (node == NULL)
        return;

    // fprintf(stderr, "%s\n", a);
    node_dtorDEF(node->left, "");
    node_dtorDEF(node->right, "");
    free(node);
}

Node* make_num(double val) {
    return node_ctor(NODE_NUM, val, 0, 0, NULL, NULL);
}

Node* make_var(size_t var_idx) {
    return node_ctor(NODE_VAR, 0.0, 0, var_idx, NULL, NULL);
}

Node* make_op(int op, Node* left, Node* right) {
    return node_ctor(NODE_OP, 0.0, op, 0, left, right);
}

Node* make_func(int func, Node* left, Node* right) {
    return node_ctor(NODE_FUNC, 0.0, func, 0, left, right);
}

void table_expand(VarTable* table) {
    assert(table);

    size_t new_cap = table->capacity * 2 + 1;
    const char** new_names = (const char**)realloc(table->names, new_cap * sizeof(*new_names));
    assert(new_names != NULL);
    table->capacity = new_cap;
    table->names = new_names;
}

size_t vartable_get_or_add(VarTable* table, const char* name, size_t size) {
    assert(table);
    assert(name);

    for (int i = 0; i < table->size; i++) {
        if (strcmp(table->names[i], name) == 0)
            return i;
    }

    if (table->size >= table->capacity) {
        table_expand(table);
    }

    char* copy = (char*)calloc(size + 1, sizeof(*copy));
    assert(copy);
    memcpy(copy, name, size);

    table->names[table->size] = copy;

    return table->size++;
}
