#include "tree.h"
#include "array.h"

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
    for (size_t i = 0; i < tree->name_count; i++) {
        if (strlen(tree->names[i]) == length && memcmp(tree->names[i], text, length) == 0) {
            node->var_idx = i;
            return true;
        }
    }

    if (tree->name_count == tree->name_capacity) {
        char** names = (char**)array_grow(tree->names, &tree->name_capacity, sizeof(char*));
        if (!names)
            return false;
        tree->names = names;
    }

    char* name = strndup(text, length);
    if (!name)
        return false;

    node->var_idx = tree->name_count;
    tree->names[tree->name_count++] = name;
    return true;
}

void tree_dtor(Tree* tree) {
    if (tree == NULL)
        return;
    node_dtor(tree->root);
    for (size_t i = 0; i < tree->name_count; i++)
        free(tree->names[i]);
    free(tree->names);
    *tree = (Tree) { 0 };
}
