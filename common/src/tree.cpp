#include "tree.h"
#include "array.h"

#include <string.h>

static Node* node_ctor(NodeType type, double val, int code, size_t var_idx, Node* left, Node* right) {
    Node* node = (Node*)calloc(1, sizeof(*node));
    if (node == NULL) {
        return NULL;
    }

    node->type = type;
    node->val = val;
    node->code = code;
    node->var_idx = var_idx;
    node->left = left;
    node->right = right;

    return node;
}

Node* make_node(NodeType type) {
    return node_ctor(type, 0.0, 0, 0, NULL, NULL);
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

Node* copy_node(const Node* node) {
    if (node == NULL)
        return NULL;
    Node* copy = (Node*)malloc(sizeof(*copy));
    if (copy == NULL)
        return NULL;

    *copy = *node;
    copy->left = copy_node(node->left);
    copy->right = copy_node(node->right);
    if ((node->left && !copy->left) || (node->right && !copy->right)) {
        node_dtor(copy);
        return NULL;
    }
    return copy;
}

// Поворачиваем левое поддерево вверх до узла без левого потомка.
// Освобождение длинных списков и выражений не расходует стек вызовов.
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

static bool tree_add_name(Tree* tree, const char* text, size_t length) {
    if (length == SIZE_MAX)
        return false;
    if (tree->name_count == tree->name_capacity) {
        char** names = (char**)array_grow(tree->names, &tree->name_capacity, sizeof(*names));
        if (names == NULL)
            return false;
        tree->names = names;
    }

    char* copy = (char*)calloc(length + 1, sizeof(*copy));
    if (copy == NULL)
        return false;
    memcpy(copy, text, length);
    tree->names[tree->name_count++] = copy;
    return true;
}

bool tree_set_name(Tree* tree, Node* node, const char* text, size_t length) {
    size_t i = 0;
    while (i < tree->name_count) {
        if (strlen(tree->names[i]) == length && memcmp(tree->names[i], text, length) == 0)
            break;
        i++;
    }
    if (i == tree->name_count && !tree_add_name(tree, text, length))
        return false;
    node->var_idx = i;

    if (node->type == NODE_CALL) {
        node->code = FUNC_NONE;
        for (size_t j = 0; j < ARRAY_SIZE(FUNCTIONS); j++) {
            if (strcmp(tree->names[i], FUNCTIONS[j].name) == 0) {
                node->code = FUNCTIONS[j].type;
                break;
            }
        }
    }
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
