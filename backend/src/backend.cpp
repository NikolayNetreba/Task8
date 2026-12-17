#include "backend.h"
#include "config.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

static bool write_expression(Backend* ctx, const Node* node);
static bool write_block(Backend* ctx, const Node* list);

static bool is_op(const Node* node, int code) {
    return node && node->type == NODE_OP && node->code == code;
}

// Ноль в таблице означает, что ячейка ещё не выделена.
static bool write_var(Backend* ctx, const Node* var, const char* command) {
    if (!var || var->type != NODE_VAR)
        return false;

    size_t id = var->var_idx;
    if (ctx->offsets[id])
        fprintf(ctx->out, "%s [BX+%zu]\n", command, ctx->offsets[id] - 1);
    else if (ctx->globals[id])
        fprintf(ctx->out, "%s [%zu]\n", command, ctx->globals[id] - 1);
    else {
        fprintf(stderr, "Неизвестная переменная %s\n", ctx->tree->names[id]);
        return false;
    }
    return true;
}

// В дереве nss- за последним аргументом иногда остаётся закрывающая скобка.
static const Node* next_arg(const Node* arg) {
    return is_op(arg->right, OP_LIST) ? arg->right : NULL;
}

static size_t arg_count(const Node* args) {
    size_t count = 0;
    for (const Node* arg = args; arg && arg->left; arg = next_arg(arg))
        count++;
    return count;
}

static bool write_call(Backend* ctx, const Node* node) {
    size_t id = node->var_idx;
    const char* name = ctx->tree->names[id];
    size_t count = arg_count(node->right);

    const Node* def = ctx->functions[id];
    if (!def && strcmp(name, "sqrt") == 0) {
        if (count != 1 || !write_expression(ctx, node->right->left))
            return false;
        fprintf(ctx->out, "SQRT\n");
        return true;
    }
    if (!def) {
        fprintf(stderr, "Неизвестная функция %s\n", name);
        return false;
    }
    if (count != arg_count(def->left)) {
        fprintf(stderr, "Неверное число аргументов у %s\n", name);
        return false;
    }

    fprintf(ctx->out, "PUSH BX\n");
    for (const Node* arg = node->right; arg && arg->left; arg = next_arg(arg)) {
        if (!write_expression(ctx, arg->left))
            return false;
    }

    // Аргументы вычислены в старом кадре. Теперь сдвигаем BX за его конец.
    if (ctx->var_count)
        fprintf(ctx->out, "PUSH BX\nPUSH %zu\nADD\nPOP BX\n", ctx->var_count * accuracy);
    fprintf(ctx->out, "CALL :func%zu # %s\nPOP BX\nPUSH AX\n", id, name);
    return true;
}

static bool is_comparison(const Node* node) {
    return is_op(node, OP_LT) || is_op(node, OP_GT) || is_op(node, OP_EQ);
}

static bool jump_if_false(Backend* ctx, const Node* condition, size_t label) {
    if (!is_comparison(condition)) {
        if (!write_expression(ctx, condition))
            return false;
        fprintf(ctx->out, "PUSH 0\nJE :skip%zu\n", label);
        return true;
    }

    if (!write_expression(ctx, condition->left) || !write_expression(ctx, condition->right))
        return false;

    const char* jump = "JNE";
    if (condition->code == OP_LT)
        jump = "JAE";
    if (condition->code == OP_GT)
        jump = "JBE";
    fprintf(ctx->out, "%s :skip%zu\n", jump, label);
    return true;
}

// Каждое выражение оставляет на стеке одно значение.
static bool write_expression(Backend* ctx, const Node* node) {
    if (!node)
        return false;

    if (node->type == NODE_NUM) {
        double value = round(node->val * accuracy);
        if (!isfinite(value) || value < INT32_MIN || value > INT32_MAX) {
            fprintf(stderr, "Число %g не помещается в процессор\n", node->val);
            return false;
        }
        fprintf(ctx->out, "PUSH %d\n", (elem_t)value);
        return true;
    }
    if (node->type == NODE_VAR)
        return write_var(ctx, node, "PUSH");
    if (node->type == NODE_CALL)
        return write_call(ctx, node);
    if (node->type != NODE_OP)
        return false;

    if (node->code == OP_SCAN) {
        fprintf(ctx->out, "IN\n");
        return true;
    }

    if (is_comparison(node)) {
        size_t label = ctx->label_count++;
        if (!jump_if_false(ctx, node, label))
            return false;
        fprintf(ctx->out, "PUSH %d\nJMP :end%zu\n", accuracy, label);
        fprintf(ctx->out, ":skip%zu\nPUSH 0\n:end%zu\n", label, label);
        return true;
    }

    if (!write_expression(ctx, node->left) || !write_expression(ctx, node->right))
        return false;

    switch (node->code) {
    case OP_ADD:
        fprintf(ctx->out, "ADD\n");
        break;
    case OP_SUB:
        fprintf(ctx->out, "SUB\n");
        break;
    case OP_MUL:
        fprintf(ctx->out, "MUL\n");
        break;
    case OP_DIV:
        fprintf(ctx->out, "DIV\n");
        break;
    default:
        return false;
    }
    return true;
}

static bool write_if(Backend* ctx, const Node* node) {
    size_t label = ctx->label_count++;
    const Node* body = node->right;
    if (!jump_if_false(ctx, node->left, label))
        return false;

    if (is_op(body, OP_ELSE)) {
        if (!write_block(ctx, body->left))
            return false;
        fprintf(ctx->out, "JMP :end%zu\n:skip%zu\n", label, label);
        if (!write_block(ctx, body->right))
            return false;
        fprintf(ctx->out, ":end%zu\n", label);
    } else {
        if (!write_block(ctx, body))
            return false;
        fprintf(ctx->out, ":skip%zu\n", label);
    }
    return true;
}

static bool write_while(Backend* ctx, const Node* node) {
    size_t label = ctx->label_count++;
    fprintf(ctx->out, ":while%zu\n", label);
    if (!jump_if_false(ctx, node->left, label))
        return false;
    if (!write_block(ctx, node->right))
        return false;
    fprintf(ctx->out, "JMP :while%zu\n:skip%zu\n", label, label);
    return true;
}

// У Тимофея FOR выполняет тело заданное число раз.
static bool write_for(Backend* ctx, const Node* node) {
    size_t label = ctx->label_count++;
    if (!write_expression(ctx, node->left))
        return false;
    size_t counter = ctx->var_count++;
    if (ctx->global_count + ctx->var_count > RAM_SIZE)
        return false;
    fprintf(ctx->out, "POP [BX+%zu]\n:for%zu\n", counter, label);
    fprintf(ctx->out, "PUSH [BX+%zu]\nPUSH %d\nJB :end%zu\n", counter, accuracy, label);
    if (!write_block(ctx, node->right))
        return false;
    fprintf(ctx->out, "PUSH [BX+%zu]\nPUSH %d\nSUB\nPOP [BX+%zu]\n", counter, accuracy, counter);
    fprintf(ctx->out, "JMP :for%zu\n:end%zu\n", label, label);
    ctx->var_count--;
    return true;
}

static bool write_statement(Backend* ctx, const Node* node) {
    if (!node)
        return false;
    if (node->type == NODE_OP) {
        switch (node->code) {
        case OP_ASSIGN:
            return write_expression(ctx, node->right) && write_var(ctx, node->left, "POP");
        case OP_SCAN:
            return write_var(ctx, node->left, "IN");
        case OP_PRINT:
            if (!write_expression(ctx, node->left))
                return false;
            fprintf(ctx->out, "OUT\n");
            return true;
        case OP_RETURN:
            if (!write_expression(ctx, node->left))
                return false;
            fprintf(ctx->out, "POP AX\nRET\n");
            return true;
        case OP_IF:
            return write_if(ctx, node);
        case OP_WHILE:
            return write_while(ctx, node);
        case OP_FOR:
            return write_for(ctx, node);
        default:
            break;
        }
    }

    // Вызов отдельной строкой. Результат не нужен.
    if (!write_expression(ctx, node))
        return false;
    fprintf(ctx->out, "POP CX\n");
    return true;
}

static bool write_block(Backend* ctx, const Node* list) {
    for (; list; list = list->right) {
        if (!is_op(list, OP_LIST) || !write_statement(ctx, list->left))
            return false;
    }
    return true;
}

// Размер кадра нужен уже при первом вызове функции, даже внутри цикла.
static void collect_vars(Backend* ctx, const Node* node) {
    if (!node || node->type != NODE_OP)
        return;
    if (node->code == OP_ASSIGN || node->code == OP_SCAN) {
        if (node->left && node->left->type == NODE_VAR) {
            size_t id = node->left->var_idx;
            if (!ctx->globals[id] && !ctx->offsets[id])
                ctx->offsets[id] = ++ctx->var_count;
        }
        return;
    }
    collect_vars(ctx, node->left);
    collect_vars(ctx, node->right);
}

static bool write_function(Backend* ctx, const Node* def) {
    memset(ctx->offsets, 0, ctx->tree->name_count * sizeof(size_t));
    ctx->var_count = 0;
    const Node* body = def->left;

    if (def->type == NODE_DEF) {
        if (!is_op(def->right, OP_LIST))
            return false;
        body = def->right->left;
        fprintf(ctx->out, "\n:func%zu # %s\n", def->var_idx, ctx->tree->names[def->var_idx]);
        for (const Node* arg = def->left; arg && arg->left; arg = next_arg(arg)) {
            if (arg->left->type != NODE_VAR || ctx->offsets[arg->left->var_idx])
                return false;
            ctx->offsets[arg->left->var_idx] = ++ctx->var_count;
        }
        // Последний аргумент лежит на вершине стека.
        for (size_t i = ctx->var_count; i > 0; i--)
            fprintf(ctx->out, "POP [BX+%zu]\n", i - 1);
    } else {
        fprintf(ctx->out, "\n:main\n");
    }

    collect_vars(ctx, body);
    if (ctx->global_count + ctx->var_count > RAM_SIZE) {
        fprintf(stderr, "Недостаточно оперативной памяти\n");
        return false;
    }
    if (!write_block(ctx, body))
        return false;
    while (body && body->right)
        body = body->right;
    if (!body || !is_op(body->left, OP_RETURN))
        fprintf(ctx->out, "PUSH 0\nPOP AX\nRET\n");
    return true;
}

static bool write_program(Backend* ctx) {
    const Node* root = ctx->tree->root;
    const Node* main_func = NULL;
    if (!is_op(root, OP_ROOT))
        return false;

    for (const Node* list = root; list; list = list->right) {
        const Node* node = list->left;
        if (!node || (list != root && !is_op(list, OP_LIST)))
            return false;
        if (node->type == NODE_DEF) {
            if (ctx->functions[node->var_idx])
                return false;
            ctx->functions[node->var_idx] = node;
        } else if (is_op(node, OP_MAIN)) {
            if (main_func)
                return false;
            main_func = node;
        } else if (is_op(node, OP_ASSIGN) && node->left && node->left->type == NODE_VAR) {
            size_t id = node->left->var_idx;
            if (!ctx->globals[id])
                ctx->globals[id] = ++ctx->global_count;
        } else {
            return false;
        }
    }

    if (ctx->global_count > RAM_SIZE)
        return false;
    fprintf(ctx->out, "PUSH %zu\nPOP BX\n", ctx->global_count * accuracy);
    for (const Node* list = root; list; list = list->right) {
        if (is_op(list->left, OP_ASSIGN) && !write_statement(ctx, list->left))
            return false;
    }
    if (main_func)
        fprintf(ctx->out, "CALL :main\n");
    fprintf(ctx->out, "HLT\n");

    for (const Node* list = root; list; list = list->right) {
        if (list->left->type == NODE_DEF && !write_function(ctx, list->left))
            return false;
    }
    return !main_func || write_function(ctx, main_func);
}

bool generate_asm(FILE* out, const Tree* tree) {
    if (!out || !tree)
        return false;

    Backend ctx = { .out = out, .tree = tree };
    size_t count = tree->name_count + 1;
    ctx.globals = (size_t*)calloc(count, sizeof(size_t));
    ctx.offsets = (size_t*)calloc(count, sizeof(size_t));
    ctx.functions = (const Node**)calloc(count, sizeof(*ctx.functions));

    bool ok = ctx.globals && ctx.offsets && ctx.functions && write_program(&ctx) && !ferror(out);

    free(ctx.globals);
    free(ctx.offsets);
    free(ctx.functions);
    return ok;
}
