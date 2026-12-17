#pragma once

#include <stdbool.h>
#include <stddef.h>

typedef enum {
    NODE_NUM = 1,
    NODE_OP = 2,
    NODE_VAR = 3,
    NODE_SENT = 4,
    NODE_DEF = 5,
    NODE_CALL = 6
} NodeType;

typedef enum {
    OP_UNKNOWN = -1,
    OP_ROOT = 0,
    OP_ADD = 1,
    OP_SUB = 2,
    OP_MUL = 3,
    OP_DIV = 4,
    OP_GT = 5,
    OP_LT = 6,
    OP_EQ = 7,
    OP_ARGS = 12,
    OP_LIST = 14,
    OP_MAIN = 20,
    OP_RETURN = 26,
    OP_FOR = 27,
    OP_WHILE = 28,
    OP_IF = 29,
    OP_ELSE = 30,
    OP_PRINT = 37,
    OP_SCAN = 38,
    OP_ASSIGN = 44,
    OP_OPEN_BODY = 77,
    OP_COUNT = 78
} OpType;

typedef struct Node {
    NodeType type;
    double val;
    int code;
    size_t var_idx;
    size_t line;
    size_t column;

    struct Node* left;
    struct Node* right;
} Node;

typedef struct {
    Node* root;
    char** names;
    size_t name_count;
    size_t name_capacity;
} Tree;

Node* make_node(NodeType type);
Node* make_num(double val);
Node* make_var(size_t var_idx);
Node* make_op(int op, Node* left, Node* right);
Node* copy_node(const Node* node);
void node_dtor(Node* node);

bool tree_set_name(Tree* tree, Node* node, const char* text, size_t length);
void tree_dtor(Tree* tree);
