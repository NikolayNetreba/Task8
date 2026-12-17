#pragma once

#include <stdbool.h>
#include <stddef.h>

typedef enum {
    FUNC_NONE = -1,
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

// Числовые значения совпадают с header/legend_config.h в nss-.
typedef enum {
    NODE_NUM  = 1,
    NODE_OP   = 2,
    NODE_VAR  = 3,
    NODE_SENT = 4,
    NODE_DEF  = 5,
    NODE_CALL = 6
} NodeType;

typedef enum {
    OP_ROOT   = -1,
    OP_ADD    = 1,
    OP_SUB    = 2,
    OP_MUL    = 3,
    OP_DIV    = 4,
    OP_GT     = 5,
    OP_LT     = 6,
    OP_EQ     = 7,
    OP_ARGS   = 12,
    OP_LIST   = 14,
    OP_MAIN   = 20,
    OP_RETURN = 26,
    OP_FOR    = 27,
    OP_WHILE  = 28,
    OP_IF     = 29,
    OP_ELSE   = 30,
    OP_PRINT  = 37,
    OP_SCAN   = 38,
    OP_ASSIGN = 44,
    OP_POW    = 72,
    OP_LN     = 73,
    OP_SIN    = 74,
    OP_COS    = 75,
    OP_TAN    = 76,
    OP_COUNT  = 78
} OpType;

// Встроенные функции с отдельной операцией в дереве nss-.
typedef struct {
    FuncType func;
    OpType op;
} MathOp;

static const MathOp MATH_OPS[] = {
    { FUNC_SIN, OP_SIN },
    { FUNC_COS, OP_COS },
    { FUNC_TAN, OP_TAN },
    { FUNC_LN,  OP_LN  }
};

typedef struct Node {
    NodeType type;
    double val;
    int code; // Код операции, для NODE_CALL — FuncType или FUNC_NONE.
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
Node* copy_node(const Node* node);
void node_dtor(Node* node);

bool tree_set_name(Tree* tree, Node* node, const char* text, size_t length);
void tree_dtor(Tree* tree);
