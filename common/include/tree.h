#pragma once

#include <stdbool.h>
#include <stddef.h>

typedef enum {
    FUNC_SIN,
    FUNC_COS,
    FUNC_TAN,
    FUNC_COT,
    FUNC_ASIN,
    FUNC_ACOS,
    FUNC_ATAN,
    FUNC_ACOT,
    FUNC_SH,
    FUNC_CH,
    FUNC_TH,
    FUNC_CTH,
    FUNC_ASH,
    FUNC_ACH,
    FUNC_ATH,
    FUNC_ACTH,
    FUNC_LN,
    FUNC_LOG,
    FUNC_EXP,
    FUNC_SQRT
} FuncType;

typedef struct {
    FuncType type;
    const char* name;
    const char* tex_name;
} function_t;

static const function_t FUNCTIONS[] = {
    { FUNC_SIN, "sin", "\\sin" },
    { FUNC_COS, "cos", "\\cos" },
    { FUNC_TAN, "tan", "\\tan" },
    { FUNC_COT, "cot", "\\cot" },
    { FUNC_ASIN, "asin", "\\arcsin" },
    { FUNC_ACOS, "acos", "\\arccos" },
    { FUNC_ATAN, "atan", "\\arctan" },
    { FUNC_ACOT, "acot", "\\operatorname{arccot}" },
    { FUNC_SH, "sh", "\\sinh" },
    { FUNC_CH, "ch", "\\cosh" },
    { FUNC_TH, "th", "\\tanh" },
    { FUNC_CTH, "cth", "\\coth" },
    { FUNC_ASH, "ash", "\\operatorname{arsinh}" },
    { FUNC_ACH, "ach", "\\operatorname{arcosh}" },
    { FUNC_ATH, "ath", "\\operatorname{artanh}" },
    { FUNC_ACTH, "acth", "\\operatorname{arcoth}" },
    { FUNC_LN, "ln", "\\ln" },
    { FUNC_LOG, "log", "\\log" },
    { FUNC_EXP, "exp", "\\exp" },
    { FUNC_SQRT, "sqrt", "\\sqrt" }
};

typedef enum {
    OP_ADD,
    OP_MUL,
    OP_SUB,
    OP_DIV,
    OP_POW,
    OP_EQ,
    OP_LT,
    OP_GT
} OpType;

typedef struct
{
    OpType type;
    const char* name;
    int priority;
} operation_t;

static const operation_t OPERATIONS[] = {
    { OP_ADD, "+", 1 },
    { OP_MUL, "*", 2 },
    { OP_SUB, "-", 1 },
    { OP_DIV, "/", 2 },
    { OP_POW, "^", 3 },
    { OP_EQ, "==", 0 },
    { OP_LT, "<", 0 },
    { OP_GT, ">", 0 }
};

typedef enum {
    NODE_NUM,
    NODE_VAR,
    NODE_OP,
    NODE_FUNC, // FUNC — встроенная математика
    NODE_PROGRAM,
    NODE_LIST,
    NODE_DEF,
    NODE_CALL,
    NODE_LET,
    NODE_ASSIGN,
    NODE_IF,
    NODE_BRANCHES,
    NODE_WHILE,
    NODE_RETURN,
    NODE_PRINT,
    NODE_SCAN
} NodeType;

static const char* const NODE_NAMES[] = {
    "NUM", "VAR", "OP", "FUNC", "PROGRAM", "LIST", "DEF", "CALL", "LET", "ASSIGN",
    "IF", "BRANCHES", "WHILE", "RETURN", "PRINT", "SCAN"
};

typedef struct Node {
    NodeType type;
    double val;
    int code; // Индекс в OPERATIONS или FUNCTIONS
    size_t var_idx; // Индекс строки в таблице имён для VAR, DEF и CALL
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
Node* make_func(int func, Node* left, Node* right);
Node* copy_node(const Node* node);
void node_dtor(Node* node);

bool tree_add_name(Tree* tree, const char* text, size_t length);
void tree_dtor(Tree* tree);
