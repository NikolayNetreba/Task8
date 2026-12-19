#include "backend.h"
#include "config.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

bool write_expression(Backend* ctx, Node* node);
bool write_block(Backend* ctx, Node* list);

bool is_op(Node* node, int code) {
    return node && node->type == NODE_OP && node->code == code;
}

bool write_var(Backend* ctx, Node* var, const char* command) {
    if (!var || var->type != NODE_VAR)
        return false;

    size_t id = var->var_idx;
    if (!ctx->offsets[id]) {
        fprintf(stderr, "Неизвестная переменная %s\n", ctx->tree->names[id]);
        return false;
    }

    fprintf(ctx->out, "%s [BX+%zu]\n", command, ctx->offsets[id] - 1);
    return true;
}

Node* next_arg(Node* arg) {
    return is_op(arg->right, OP_LIST) ? arg->right : NULL;
}

size_t arg_count(Node* args) {
    size_t count = 0;
    for (Node* arg = args; arg && arg->left; arg = next_arg(arg))
        count++;
    return count;
}

Node* find_function(Tree* tree, size_t id) {
    for (Node* list = tree->root; list; list = list->right) {
        Node* def = list->left;
        if (def && def->type == NODE_DEF && def->var_idx == id)
            return def;
    }

    return NULL;
}

bool write_call(Backend* ctx, Node* node) {
    size_t id = node->var_idx;
    const char* name = ctx->tree->names[id];
    size_t count = arg_count(node->right);

    Node* def = find_function(ctx->tree, id);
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
    for (Node* arg = node->right; arg && arg->left; arg = next_arg(arg)) {
        if (!write_expression(ctx, arg->left))
            return false;
    }

    if (ctx->var_count)
        fprintf(ctx->out, "PUSH BX\nPUSH %zu\nADD\nPOP BX\n", ctx->var_count * accuracy);
    fprintf(ctx->out, "CALL :func%zu # %s\nPOP BX\nPUSH AX\n", id, name);
    return true;
}

bool is_comparison(Node* node) {
    return is_op(node, OP_LT) || is_op(node, OP_GT) || is_op(node, OP_EQ);
}

bool jump_if_false(Backend* ctx, Node* condition, size_t label) {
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

bool write_expression(Backend* ctx, Node* node) {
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

bool write_if(Backend* ctx, Node* node) {
    size_t label = ctx->label_count++;
    Node* body = node->right;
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

bool write_while(Backend* ctx, Node* node) {
    size_t label = ctx->label_count++;
    fprintf(ctx->out, ":while%zu\n", label);
    if (!jump_if_false(ctx, node->left, label))
        return false;
    if (!write_block(ctx, node->right))
        return false;
    fprintf(ctx->out, "JMP :while%zu\n:skip%zu\n", label, label);
    return true;
}

bool write_for(Backend* ctx, Node* node) {
    size_t label = ctx->label_count++;
    if (!write_expression(ctx, node->left))
        return false;
    size_t counter = ctx->var_count++;
    if (ctx->var_count > RAM_SIZE)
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

bool write_statement(Backend* ctx, Node* node) {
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

    if (!write_expression(ctx, node))
        return false;
    fprintf(ctx->out, "POP CX\n");
    return true;
}

bool write_block(Backend* ctx, Node* list) {
    for (; list; list = list->right) {
        if (!is_op(list, OP_LIST) || !write_statement(ctx, list->left))
            return false;
    }
    return true;
}

void collect_vars(Backend* ctx, Node* node) {
    if (!node || node->type != NODE_OP)
        return;
    if (node->code == OP_ASSIGN || node->code == OP_SCAN) {
        if (node->left && node->left->type == NODE_VAR) {
            size_t id = node->left->var_idx;
            if (!ctx->offsets[id])
                ctx->offsets[id] = ++ctx->var_count;
        }
        return;
    }
    collect_vars(ctx, node->left);
    collect_vars(ctx, node->right);
}

bool write_function(Backend* ctx, Node* def) {
    memset(ctx->offsets, 0, ctx->tree->name_count * sizeof(size_t));
    ctx->var_count = 0;
    Node* body = def->left;

    if (def->type == NODE_DEF) {
        if (!is_op(def->right, OP_LIST))
            return false;
        body = def->right->left;
        fprintf(ctx->out, "\n:func%zu # %s\n", def->var_idx, ctx->tree->names[def->var_idx]);
        for (Node* arg = def->left; arg && arg->left; arg = next_arg(arg)) {
            if (arg->left->type != NODE_VAR || ctx->offsets[arg->left->var_idx])
                return false;
            ctx->offsets[arg->left->var_idx] = ++ctx->var_count;
        }
        for (size_t i = ctx->var_count; i > 0; i--)
            fprintf(ctx->out, "POP [BX+%zu]\n", i - 1);
    } else {
        fprintf(ctx->out, "\n:main\n");
    }

    collect_vars(ctx, body);
    if (ctx->var_count > RAM_SIZE) {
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

bool write_program(Backend* ctx) {
    Node* root = ctx->tree->root;
    Node* main_func = NULL;
    if (!is_op(root, OP_ROOT))
        return false;

    for (Node* list = root; list; list = list->right) {
        Node* node = list->left;
        if (!node || (list != root && !is_op(list, OP_LIST)))
            return false;

        if (node->type == NODE_DEF) {
            if (find_function(ctx->tree, node->var_idx) != node) {
                fprintf(stderr, "Повторное определение функции %s\n", ctx->tree->names[node->var_idx]);
                return false;
            }
        } else if (is_op(node, OP_MAIN)) {
            if (main_func)
                return false;
            main_func = node;
        } else {
            fprintf(stderr, "На верхнем уровне разрешены только функции\n");
            return false;
        }
    }

    fprintf(ctx->out, "PUSH 0\nPOP BX\n");
    if (main_func)
        fprintf(ctx->out, "CALL :main\n");
    fprintf(ctx->out, "HLT\n");

    for (Node* list = root; list; list = list->right) {
        if (list->left->type == NODE_DEF && !write_function(ctx, list->left))
            return false;
    }
    return !main_func || write_function(ctx, main_func);
}

bool generate_asm(FILE* out, Tree* tree) {
    if (!out || !tree)
        return false;

    Backend ctx = { .out = out, .tree = tree };
    ctx.offsets = (size_t*)calloc(tree->name_count + 1, sizeof(size_t));

    bool ok = write_program(&ctx);

    free(ctx.offsets);
    return ok;
}
