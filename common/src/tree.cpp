#include "tree.h"
#include "array.h"

#include <stdio.h>
#include <string.h>

Node* make_node(NodeType type) {
    Node* node = (Node*)calloc(1, sizeof(Node));
    if (node)
        node->type = type;

    return node;
}

Node* make_num(double val) {
    Node* node = make_node(NODE_NUM);
    if (node)
        node->val = val;

    return node;
}

void node_dtor(Node* node) {
    while (node) {
        if (node->left) {
            Node* left = node->left;
            node->left = left->right;
            left->right = node;
            node = left;
        } else {
            Node* next = node->right;
            free(node);
            node = next;
        }
    }
}

bool tree_set_name(Tree* tree, Node* node, const char* text, size_t length) {
    NameKind kind;
    if (node->type == NODE_VAR)
        kind = NAME_VARIABLE;
    else if (node->type == NODE_DEF || node->type == NODE_CALL || (node->type == NODE_OP && node->code == OP_MAIN))
        kind = NAME_FUNCTION;
    else
        return false;

    for (size_t i = 0; i < tree->name_count; i++) {
        NameTable* entry = &tree->names[i];

        if (strlen(entry->text) != length || memcmp(entry->text, text, length) != 0)
            continue;

        if (entry->kind != kind) {
            fprintf(stderr, "%s нельзя использовать и для функции, и для переменной\n", entry->text);
            return false;
        }

        node->var_idx = i;
        return true;
    }

    if (tree->name_count == tree->name_capacity) {
        NameTable* names = (NameTable*)array_grow(tree->names, &tree->name_capacity, sizeof(NameTable));
        if (!names)
            return false;
        tree->names = names;
    }

    char* name = strndup(text, length);
    if (!name)
        return false;

    node->var_idx = tree->name_count;
    tree->names[tree->name_count++] = { name, kind };
    return true;
}

void tree_dtor(Tree* tree) {
    if (tree == NULL)
        return;
    node_dtor(tree->root);
    for (size_t i = 0; i < tree->name_count; i++)
        free(tree->names[i].text);
    free(tree->names);
    *tree = (Tree) { 0 };
}
