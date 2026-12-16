#pragma once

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
    OP_POW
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
    { OP_POW, "^", 3 }
};

typedef enum {
    NODE_NUM,
    NODE_VAR,
    NODE_OP,
    NODE_FUNC
} NodeType;

typedef struct Node {
    NodeType type;
    double val;
    int code;
    int var_idx;

    struct Node* left;
    struct Node* right;
} Node;

typedef struct {
    const char** names;
    size_t size;
    size_t capacity;
} VarTable;

Node* make_num(double val);
Node* make_var(size_t var_idx);
Node* make_op(int op, Node* left, Node* right);
Node* make_func(int func, Node* left, Node* right);

size_t vartable_get_or_add(VarTable* table, const char* name, size_t size);
VarTable* var_table_init(size_t size);
void var_table_dtor(VarTable* table);

Node* copy_node(Node* node);
#define node_dtor(node)                   \
    do {                                  \
        node_dtorDEF(node, __FUNCTION__); \
        (node) = NULL;                    \
    } while (0)

void node_dtorDEF(Node* node, const char* a);
