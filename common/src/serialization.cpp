#include "serialization.h"
#include "array.h"

#include <ctype.h>
#include <float.h>
#include <math.h>
#include <string.h>

// Значения из nss-/header/legend_config.h. Они не зависят от порядка наших enum.
enum {
    KONST_CODE = 1,
    OPERA_CODE = 2,
    VARIA_CODE = 3,
    FUNC_CODE = 5,

    ROOT_INTERP = -1,
    OPEN_BRACKET_INTERP = 12,
    COMMA_INTERP = 14,
    MAIN_INTERP = 20,
    ASSIGN_INTERP = 44,

    // Ограничиваем рекурсию при чтении чужих файлов.
    MAX_TREE_DEPTH = 12000
};

static const double LN_BASE = 2.718281828459045;

typedef struct {
    int id;
    NodeType type;
    int code;
} Operation;

static const Operation OPS[] = {
    { ROOT_INTERP, NODE_PROGRAM, 0 },
    { 1, NODE_OP, OP_ADD },
    { 2, NODE_OP, OP_SUB },
    { 3, NODE_OP, OP_MUL },
    { 4, NODE_OP, OP_DIV },
    { 5, NODE_OP, OP_GT },
    { 6, NODE_OP, OP_LT },
    { 7, NODE_OP, OP_EQ },
    { COMMA_INTERP, NODE_LIST, 0 },
    { 26, NODE_RETURN, 0 },
    { 28, NODE_WHILE, 0 },
    { 29, NODE_IF, 0 },
    { 30, NODE_BRANCHES, 0 },
    { 37, NODE_PRINT, 0 },
    { 38, NODE_SCAN, 0 },
    { ASSIGN_INTERP, NODE_ASSIGN, 0 },
    { 72, NODE_OP, OP_POW },
    { 73, NODE_FUNC, FUNC_LN },
    { 74, NODE_FUNC, FUNC_SIN },
    { 75, NODE_FUNC, FUNC_COS },
    { 76, NODE_FUNC, FUNC_TAN }
};

typedef struct {
    FILE* out;
    const Tree* tree;
} Writer;

static bool write_node(Writer* ctx, const Node* node, size_t depth);

static bool open_op(FILE* out, int id) {
    return fprintf(out, "(%d %d ", OPERA_CODE, id) > 0;
}

static bool write_pair(Writer* ctx, const Node* left, const Node* right, size_t depth) {
    return write_node(ctx, left, depth + 1) && fputc(' ', ctx->out) != EOF
        && write_node(ctx, right, depth + 1) && fputc(')', ctx->out) != EOF;
}

static bool is_main(const Tree* tree, const Node* node) {
    return node->type == NODE_DEF && !node->left && node->var_idx < tree->name_count
        && strcmp(tree->names[node->var_idx], "main") == 0;
}

static bool write_global(Writer* ctx, const Node* node, size_t depth) {
    int id = depth == 1 ? ROOT_INTERP : COMMA_INTERP;
    return open_op(ctx->out, id) && write_node(ctx, node, depth)
        && fputc(' ', ctx->out) != EOF;
}

// В nss первый элемент лежит прямо в ROOT.left, а main идёт последним.
static bool write_program(Writer* ctx) {
    const Node* main_func = NULL;
    size_t count = 0;
    for (const Node* link = ctx->tree->root->left; link; link = link->right) {
        if (link->type != NODE_LIST || !link->left)
            return false;
        if (!main_func && is_main(ctx->tree, link->left)) {
            main_func = link->left;
            continue;
        }
        count++;
        if (!write_global(ctx, link->left, count))
            return false;
    }

    if (main_func || count == 0) {
        count++;
        if (!write_global(ctx, main_func, count))
            return false;
    }
    fputs("()", ctx->out);
    for (size_t i = 0; i < count; i++)
        fputc(')', ctx->out);
    return !ferror(ctx->out);
}

// Первый аргумент лежит в узле открывающей скобки, остальные в списке.
static bool write_args(Writer* ctx, const Node* args, size_t depth) {
    if (args && args->type != NODE_LIST)
        return false;
    return open_op(ctx->out, OPEN_BRACKET_INTERP)
        && write_pair(ctx, args ? args->left : NULL, args ? args->right : NULL, depth);
}

static bool write_function(Writer* ctx, const Node* node, size_t depth) {
    if (is_main(ctx->tree, node))
        return open_op(ctx->out, MAIN_INTERP) && write_pair(ctx, node->right, NULL, depth);

    const char* name = ctx->tree->names[node->var_idx];
    if (node->type == NODE_CALL) {
        fprintf(ctx->out, "(%d %s () ", VARIA_CODE, name);
        return write_args(ctx, node->left, depth + 1) && fputc(')', ctx->out) != EOF;
    }

    fprintf(ctx->out, "(%d %s ", FUNC_CODE, name);
    return write_args(ctx, node->left, depth + 1) && fputc(' ', ctx->out) != EOF
        && open_op(ctx->out, COMMA_INTERP) && write_pair(ctx, node->right, NULL, depth + 1)
        && fputc(')', ctx->out) != EOF;
}

static bool write_math(Writer* ctx, const Node* node, size_t depth) {
    if ((size_t)node->code >= ARRAY_SIZE(FUNCTIONS))
        return false;
    // Для встроенных функций без общего кода используем вызов по имени.
    fprintf(ctx->out, "(%d %s () ", VARIA_CODE, FUNCTIONS[node->code].name);
    Node second = { .type = NODE_LIST, .left = node->right };
    return open_op(ctx->out, OPEN_BRACKET_INTERP)
        && write_pair(ctx, node->left, node->right ? &second : NULL, depth + 1)
        && fputc(')', ctx->out) != EOF;
}

static bool write_node(Writer* ctx, const Node* node, size_t depth) {
    if (!node)
        return fputs("()", ctx->out) >= 0;
    if (depth > MAX_TREE_DEPTH)
        return false;

    if (node->type == NODE_NUM)
        return isfinite(node->val)
            && fprintf(ctx->out, "(%d %.*g () ())", KONST_CODE, DBL_DECIMAL_DIG, node->val) > 0;
    if (node->type == NODE_VAR || node->type == NODE_CALL || node->type == NODE_DEF) {
        if (node->var_idx >= ctx->tree->name_count)
            return false;
        if (node->type == NODE_VAR)
            return fprintf(ctx->out, "(%d %s () ())", VARIA_CODE, ctx->tree->names[node->var_idx]) > 0;
        return write_function(ctx, node, depth);
    }
    if (node->type == NODE_BRANCHES && !node->right)
        return write_node(ctx, node->left, depth);

    NodeType type = node->type == NODE_LET ? NODE_ASSIGN : node->type;
    for (size_t i = 0; i < ARRAY_SIZE(OPS); i++) {
        if (OPS[i].type != type || OPS[i].code != node->code)
            continue;
        if (!open_op(ctx->out, OPS[i].id))
            return false;
        // В nss/header/dsl.h натуральный логарифм хранит основание слева.
        if (type == NODE_FUNC && node->code == FUNC_LN) {
            Node e = { .type = NODE_NUM, .val = LN_BASE };
            return write_pair(ctx, &e, node->left, depth);
        }
        return write_pair(ctx, node->left, node->right, depth);
    }
    return type == NODE_FUNC && write_math(ctx, node, depth);
}

bool write_tree(FILE* out, const Tree* tree) {
    if (!out || !tree || !tree->root)
        return false;
    Writer ctx = { out, tree };
    bool ok = tree->root->type == NODE_PROGRAM ? write_program(&ctx) : write_node(&ctx, tree->root, 0);
    return ok && fputc('\n', out) != EOF && !ferror(out);
}

static int next_char(FILE* in) {
    int c = fgetc(in);
    while (isspace(c))
        c = fgetc(in);
    return c;
}

static bool intern_name(Tree* tree, Node* node, const char* name, size_t length) {
    size_t i = 0;
    while (i < tree->name_count && strcmp(name, tree->names[i]) != 0)
        i++;

    if (i == tree->name_count && !tree_add_name(tree, name, length))
        return false;
    node->var_idx = i;
    return true;
}

static bool read_name(FILE* in, Tree* tree, Node* node) {
    int c = next_char(in);
    if (!isalpha(c) && c != '_')
        return false;

    char* word = NULL;
    size_t size = 0, capacity = 0;
    while (isalnum(c) || c == '_') {
        if (size + 1 >= capacity) {
            char* next = (char*)array_grow(word, &capacity, sizeof(*word));
            if (!next) {
                free(word);
                return false;
            }
            word = next;
        }
        word[size++] = (char)c;
        c = fgetc(in);
    }
    word[size] = '\0';
    if (c == '(')
        ungetc(c, in);
    bool ok = (isspace(c) || c == '(') && intern_name(tree, node, word, size);
    free(word);
    return ok;
}

static bool read_value(FILE* in, Tree* tree, Node* node, int type) {
    if (type == KONST_CODE) {
        node->type = NODE_NUM;
        return fscanf(in, "%lf", &node->val) == 1 && isfinite(node->val);
    }
    if (type == VARIA_CODE || type == FUNC_CODE) {
        node->type = type == VARIA_CODE ? NODE_VAR : NODE_DEF;
        return read_name(in, tree, node);
    }

    int id = 0;
    if (type != OPERA_CODE || fscanf(in, "%3d", &id) != 1)
        return false;
    if (id == MAIN_INTERP) {
        node->type = NODE_DEF;
        node->code = MAIN_INTERP;
        return intern_name(tree, node, "main", 4);
    }
    if (id == OPEN_BRACKET_INTERP) {
        node->type = NODE_LIST;
        node->code = OPEN_BRACKET_INTERP;
        return true;
    }
    for (size_t i = 0; i < ARRAY_SIZE(OPS); i++) {
        if (OPS[i].id == id) {
            node->type = OPS[i].type;
            node->code = OPS[i].code;
            return true;
        }
    }
    return false;
}

static bool is_list(const Node* node) {
    return node && node->type == NODE_LIST && node->code == 0;
}

static bool is_args(const Node* node) {
    return node && node->type == NODE_LIST && node->code == OPEN_BRACKET_INTERP;
}

static void restore_args(Node** args) {
    if (!(*args)->left) {
        free(*args);
        *args = NULL;
    } else {
        (*args)->code = 0;
    }
}

static bool restore_call(const Tree* tree, Node* node) {
    if (node->left || !is_args(node->right))
        return false;
    node->type = NODE_CALL;
    node->left = node->right;
    node->right = NULL;
    restore_args(&node->left);

    const char* name = tree->names[node->var_idx];
    for (size_t i = 0; i < ARRAY_SIZE(FUNCTIONS); i++) {
        if (strcmp(name, FUNCTIONS[i].name) != 0)
            continue;
        Node* args = node->left;
        if (!args || (i == FUNC_LOG) != (args->right != NULL))
            return false;
        if (args->right && (!args->right->left || args->right->right))
            return false;
        node->type = NODE_FUNC;
        node->code = (int)i;
        node->left = args->left;
        if (args->right)
            node->right = args->right->left;
        free(args->right);
        free(args);
        return true;
    }
    return true;
}

// Восстанавливаем внутренние узлы Task8 после чтения обоих поддеревьев.
static bool restore_node(Tree* tree, Node* node) {
    Node* left = node->left;
    Node* right = node->right;
    if ((is_args(left) && node->type != NODE_DEF) || (is_args(right) && node->type != NODE_VAR))
        return false;

    switch (node->type) {
    case NODE_PROGRAM: {
        if (!left)
            return !right;
        if (right && !is_list(right))
            return false;
        Node* list = make_node(NODE_LIST);
        if (!list)
            return false;
        list->left = left;
        list->right = right;
        node->left = list;
        node->right = NULL;
        return true;
    }
    case NODE_DEF:
        if (node->code == MAIN_INTERP) {
            if (right || (left && !is_list(left)))
                return false;
            node->code = 0;
            node->right = left;
            node->left = NULL;
            return true;
        }
        if (!is_args(left) || !is_list(right) || right->right || (right->left && !is_list(right->left)))
            return false;
        restore_args(&node->left);
        node->right = right->left;
        free(right);
        return true;
    case NODE_VAR:
        return right ? restore_call(tree, node) : !left;
    case NODE_IF: {
        if (!left)
            return false;
        if (right && right->type == NODE_BRANCHES)
            return true;
        if (right && !is_list(right))
            return false;
        Node* branches = make_node(NODE_BRANCHES);
        if (!branches)
            return false;
        branches->left = right;
        node->right = branches;
        return true;
    }
    case NODE_FUNC:
        if (node->code == FUNC_LN) {
            if (!left || left->type != NODE_NUM || !right || left->val != LN_BASE)
                return false;
            free(left);
            node->left = right;
            node->right = NULL;
        }
        return node->left && !node->right;
    case NODE_LIST:
        return !right || (left && is_list(right));
    case NODE_BRANCHES:
        return (!left || is_list(left)) && is_list(right);
    case NODE_WHILE:
        return left && (!right || is_list(right));
    case NODE_ASSIGN:
        return left && left->type == NODE_VAR && right;
    case NODE_OP:
        return left && right;
    case NODE_PRINT:
    case NODE_RETURN:
        return left && !right;
    case NODE_NUM:
    case NODE_SCAN:
        return !left && !right;
    default:
        return false;
    }
}

static bool read_node(FILE* in, Tree* tree, Node** out, size_t depth) {
    if (next_char(in) != '(')
        return false;
    int type = next_char(in);
    if (type == ')')
        return true;
    if (depth > MAX_TREE_DEPTH || !isdigit(type) || !isspace(fgetc(in)))
        return false;

    Node* node = make_node(NODE_NUM);
    if (!node)
        return false;
    *out = node;
    return read_value(in, tree, node, type - '0')
        && (depth == 0 || node->type != NODE_PROGRAM)
        && read_node(in, tree, &node->left, depth + 1)
        && read_node(in, tree, &node->right, depth + 1)
        && next_char(in) == ')' && restore_node(tree, node);
}

bool read_tree(FILE* in, Tree* out) {
    Tree tree = { 0 };
    if (!in || !out || !read_node(in, &tree, &tree.root, 0) || !tree.root
        || is_args(tree.root) || next_char(in) != EOF || ferror(in)) {
        tree_dtor(&tree);
        return false;
    }
    *out = tree;
    return true;
}
