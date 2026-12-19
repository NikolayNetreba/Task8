#include "reverse.h"
#include "lexer.h"

#include <float.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    const char* name;
    bool global;
    bool declared;
} Variable;

typedef struct {
    TokenType token;
    int priority;
} operation_t;

static const operation_t OPERATIONS[] = {
    { TOKEN_EOF, 0 }, // OP_ROOT
    { TOKEN_ADD, 1 },
    { TOKEN_SUB, 1 },
    { TOKEN_MUL, 2 },
    { TOKEN_DIV, 2 },
    { TOKEN_GT, 0 },
    { TOKEN_LT, 0 },
    { TOKEN_EQ, 0 }
};

static bool print_node(FILE* out, const Node* node, const Node* parent, Variable* table);
static bool print_statement(FILE* out, const Node* node, Variable* table, int level);

static bool is_op(const Node* node, int code) {
    return node && node->type == NODE_OP && node->code == code;
}

static bool is_unary_minus(const Node* node) {
    return is_op(node, OP_SUB) && node->left->type == NODE_NUM && fpclassify(node->left->val) == FP_ZERO;
}

static bool need_brackets(const Node* node, const Node* parent) {
    if (!parent)
        return false;
    if (is_unary_minus(parent))
        return true;

    int node_priority = OPERATIONS[node->code].priority;
    int parent_priority = OPERATIONS[parent->code].priority;

    if (node_priority != parent_priority)
        return node_priority < parent_priority;

    return parent->right == node || parent_priority == 0;
}

static void print_num(FILE* out, double value) {
    char number[DBL_MAX_10_EXP + 16] = { 0 };
    int len = snprintf(number, sizeof(number), "%f", value);
    while (number[len - 1] == '0')
        len--;
    if (number[len - 1] == '.')
        len--;
    number[len] = '\0';
    fprintf(out, "%s", number);
}

static bool print_args(FILE* out, const Node* args, Variable* table, bool parameters) {
    if (!is_op(args, OP_ARGS))
        return false;

    fprintf(out, "(");
    for (const Node* arg = args; arg && arg->left; arg = arg->right) {
        if (arg != args)
            fprintf(out, ", ");
        if (parameters) {
            if (arg->left->type != NODE_VAR)
                return false;
            table[arg->left->var_idx].declared = true;
        }
        if (!print_node(out, arg->left, NULL, table))
            return false;
        if (!is_op(arg->right, OP_LIST))
            break;
    }
    fprintf(out, ")");
    return true;
}

static bool print_op(FILE* out, const Node* node, const Node* parent, Variable* table) {
    if (node->code < OP_ADD || node->code > OP_EQ || !node->left || !node->right) {
        fprintf(stderr, "Не удалось восстановить выражение с кодом %d\n", node->code);
        return false;
    }

    // Парсер хранит -x как 0 - x.
    if (is_unary_minus(node)) {
        fprintf(out, "-");
        return print_node(out, node->right, node, table);
    }

    bool brackets = need_brackets(node, parent);
    if (brackets)
        fprintf(out, "(");

    if (!print_node(out, node->left, node, table))
        return false;
    fprintf(out, " %s ", token_name(OPERATIONS[node->code].token));
    if (!print_node(out, node->right, node, table))
        return false;

    if (brackets)
        fprintf(out, ")");
    return true;
}

static bool print_node(FILE* out, const Node* node, const Node* parent, Variable* table) {
    if (!node)
        return false;

    switch ((int)node->type) {
    case NODE_NUM:
        print_num(out, node->val);
        return true;
    case NODE_VAR:
        fprintf(out, "%s", table[node->var_idx].name);
        return true;
    case NODE_OP:
        return print_op(out, node, parent, table);
    case NODE_CALL:
        fprintf(out, "%s", table[node->var_idx].name);
        return print_args(out, node->right, table, false);
    default:
        return false;
    }
}

static bool print_statements(FILE* out, const Node* list, Variable* table, int level) {
    for (; list; list = list->right) {
        fprintf(out, "%*s", level * 4, "");
        if (!is_op(list, OP_LIST) || !print_statement(out, list->left, table, level))
            return false;
        fprintf(out, "\n");
    }
    return true;
}

static bool print_block(FILE* out, const Node* list, Variable* table, int level) {
    fprintf(out, " {\n");
    if (!print_statements(out, list, table, level + 1))
        return false;
    fprintf(out, "%*s}", level * 4, "");
    return true;
}

static bool name_taken(const Variable* table, const char* name) {
    for (size_t i = 0; table[i].name; i++) {
        if (strcmp(name, table[i].name) == 0)
            return true;
    }
    return false;
}

static bool print_for(FILE* out, const Node* node, Variable* table, int level) {
    char counter[64] = { };
    snprintf(counter, sizeof(counter), "_repeat%d", level);
    for (size_t i = 1; name_taken(table, counter); i++)
        snprintf(counter, sizeof(counter), "_repeat%d_%zu", level, i);

    fprintf(out, "%s %s = ", token_name(TOKEN_LET), counter);
    if (!print_node(out, node->left, NULL, table))
        return false;

    // Как в write_for: выходим, когда осталось меньше одной итерации.
    fprintf(out, "\n%*s%s ((%s < 1) == 0) {\n", level * 4, "", token_name(TOKEN_WHILE), counter);
    if (!print_statements(out, node->right, table, level + 1))
        return false;
    fprintf(out, "%*s%s = %s - 1\n", (level + 1) * 4, "", counter, counter);
    fprintf(out, "%*s}", level * 4, "");
    return true;
}

static bool print_statement(FILE* out, const Node* node, Variable* table, int level) {
    if (!node)
        return false;
    if (node->type == NODE_CALL)
        return print_node(out, node, NULL, table);
    if (node->type != NODE_OP || !node->left)
        return false;

    const Node* left = node->left;
    const Node* right = node->right;
    int code = node->code;
    // В старых деревьях ввод записан как x = scan().
    if (code == OP_ASSIGN && is_op(right, OP_SCAN) && !right->left && !right->right)
        code = OP_SCAN;

    switch (code) {
    case OP_ASSIGN: {
        if (left->type != NODE_VAR)
            return false;
        Variable* var = &table[left->var_idx];
        if (level == 0 || !var->declared)
            fprintf(out, "%s ", token_name(TOKEN_LET));
        var->declared = true;
        fprintf(out, "%s = ", var->name);
        return print_node(out, right, NULL, table);
    }

    case OP_RETURN:
        fprintf(out, "%s ", token_name(TOKEN_RETURN));
        return print_node(out, left, NULL, table);

    case OP_SCAN:
        if (left->type != NODE_VAR)
            return false;
        table[left->var_idx].declared = true;
        fprintf(out, "%s(%s)", token_name(TOKEN_SCAN), table[left->var_idx].name);
        return true;

    case OP_PRINT:
        fprintf(out, "%s(", token_name(TOKEN_PRINT));
        if (!print_node(out, left, NULL, table))
            return false;
        fprintf(out, ")");
        return true;

    case OP_FOR:
        return print_for(out, node, table, level);

    case OP_IF:
    case OP_WHILE:
        fprintf(out, "%s (", token_name(node->code == OP_IF ? TOKEN_IF : TOKEN_WHILE));
        if (!print_node(out, left, NULL, table))
            return false;
        fprintf(out, ")");
        if (node->code == OP_IF && is_op(right, OP_ELSE)) {
            if (!print_block(out, right->left, table, level))
                return false;
            fprintf(out, " %s", token_name(TOKEN_ELSE));
            right = right->right;
        }
        return print_block(out, right, table, level);

    default:
        fprintf(stderr, "Неизвестная команда с кодом %d\n", node->code);
        return false;
    }
}

static bool print_function(FILE* out, const Node* node, Variable* table) {
    fprintf(out, "%s ", token_name(TOKEN_FUNC));
    if (is_op(node, OP_MAIN)) {
        fprintf(out, "main()");
        return print_block(out, node->left, table, 0);
    }

    if (node->type != NODE_DEF || !is_op(node->right, OP_LIST))
        return false;

    fprintf(out, "%s", table[node->var_idx].name);
    if (!print_args(out, node->left, table, true))
        return false;
    return print_block(out, node->right->left, table, 0);
}

bool write_source(FILE* out, const Tree* tree) {
    if (!is_op(tree->root, OP_ROOT))
        return false;

    Variable* table = (Variable*)calloc(tree->name_count + 1, sizeof(Variable));
    if (!table)
        return false;

    for (size_t i = 0; i < tree->name_count; i++)
        table[i].name = tree->names[i];
    for (const Node* list = tree->root; list; list = list->right) {
        const Node* node = list->left;
        if (is_op(node, OP_ASSIGN) && node->left && node->left->type == NODE_VAR)
            table[node->left->var_idx].global = true;
    }

    bool ok = true;
    for (const Node* list = tree->root; list && ok; list = list->right) {
        const Node* node = list->left;
        if (!node || (list != tree->root && !is_op(list, OP_LIST))) {
            ok = false;
            break;
        }

        if (is_op(node, OP_ASSIGN)) {
            ok = print_statement(out, node, table, 0);
        } else {
            if (list != tree->root)
                fprintf(out, "\n");
            for (size_t i = 0; i < tree->name_count; i++)
                table[i].declared = table[i].global;
            ok = print_function(out, node, table);
        }
        fprintf(out, "\n");
    }

    free(table);
    return ok && !ferror(out);
}
