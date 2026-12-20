#include "backend.h"
#include "config.h"

#include <math.h>
#include <stdint.h>
#include <stdlib.h>

const size_t NO_OFFSET = SIZE_MAX;

bool compile_expression(Backend* ctx, Node* node);
bool compile_block(Backend* ctx, Node* list);

bool is_op(Node* node, OpType code) {
    return node && node->type == NODE_OP && node->code == code;
}

bool get_offset(const Backend* ctx, Node* var, size_t* offset) {
    if (!var || var->type != NODE_VAR)
        return false;

    *offset = ctx->offsets[var->var_idx];
    if (*offset == NO_OFFSET) {
        fprintf(stderr, "Неизвестная переменная %s\n", NODE_NAME(var));
        return false;
    }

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

bool compile_call_args(Backend* ctx, Node* args) {
    for (Node* arg = args; arg && arg->left; arg = next_arg(arg))
        RUN_COMMAND(compile_expression(ctx, arg->left));

    return true;
}

bool compile_call(Backend* ctx, Node* call) {
    OUT_ASM("PUSH BX\n");
    RUN_COMMAND(compile_call_args(ctx, call->right));

    if (ctx->frame_size) {
        OUT_ASM("PUSH BX\n");
        OUT_ASM("PUSH %zu\n", ctx->frame_size * accuracy);
        OUT_ASM("ADD\n");
        OUT_ASM("POP BX\n");
    }

    OUT_ASM("CALL :func%zu # %s\n", call->var_idx, NODE_NAME(call));
    OUT_ASM("POP BX\n");
    OUT_ASM("PUSH AX\n");

    return true;
}

bool compile_number(Backend* ctx, double value) {
    double scaled = round(value * (double)accuracy);

    OUT_ASM("PUSH %d\n", (elem_t)scaled);

    return true;
}

bool compile_operands(Backend* ctx, Node* node) {
    RUN_COMMAND(compile_expression(ctx, node->left));
    RUN_COMMAND(compile_expression(ctx, node->right));

    return true;
}

bool compile_arithmetic(Backend* ctx, Node* node) {
    RUN_COMMAND(compile_operands(ctx, node));

    switch (node->code) {
    case OP_ADD:
        OUT_ASM("ADD\n");
        break;
    case OP_SUB:
        OUT_ASM("SUB\n");
        break;
    case OP_MUL:
        OUT_ASM("MUL\n");
        break;
    case OP_DIV:
        OUT_ASM("DIV\n");
        break;
    default:
        return false;
    }

    return true;
}

bool is_comparison(Node* node) {
    return is_op(node, OP_LT) || is_op(node, OP_GT) || is_op(node, OP_EQ);
}

bool jump_if_false(Backend* ctx, Node* condition, size_t label) {
    if (!is_comparison(condition)) {
        RUN_COMMAND(compile_expression(ctx, condition));
        OUT_ASM("PUSH 0\n");
        OUT_ASM("JE :skip%zu\n", label);

        return true;
    }

    RUN_COMMAND(compile_operands(ctx, condition));
    switch (condition->code) {
    case OP_LT:
        OUT_ASM("JAE :skip%zu\n", label);
        break;
    case OP_GT:
        OUT_ASM("JBE :skip%zu\n", label);
        break;
    case OP_EQ:
        OUT_ASM("JNE :skip%zu\n", label);
        break;
    default:
        return false;
    }
    return true;
}

bool compile_comparison(Backend* ctx, Node* node) {
    size_t label = ctx->next_label++;
    RUN_COMMAND(jump_if_false(ctx, node, label));

    OUT_ASM("PUSH %d\n", accuracy);
    OUT_ASM("JMP :end%zu\n", label);

    OUT_ASM(":skip%zu\n", label);
    OUT_ASM("PUSH 0\n");
    OUT_ASM(":end%zu\n", label);

    return true;
}

bool compile_expression(Backend* ctx, Node* node) {
    if (!node)
        return false;

    switch ((int)node->type) {
    case NODE_NUM:
        return compile_number(ctx, node->val);
    case NODE_VAR: {
        size_t offset = 0;
        RUN_COMMAND(get_offset(ctx, node, &offset));
        PUSH_LOCAL(offset);
        return true;
    }
    case NODE_CALL:
        return compile_call(ctx, node);
    case NODE_OP:
        if (node->code == OP_SCAN) {
            OUT_ASM("IN\n");

            return true;
        }
        if (is_comparison(node))
            return compile_comparison(ctx, node);

        return compile_arithmetic(ctx, node);
    default:
        return false;
    }
}

bool compile_if(Backend* ctx, Node* node) {
    size_t label = ctx->next_label++;
    Node* body = node->right;
    RUN_COMMAND(jump_if_false(ctx, node->left, label));

    if (!is_op(body, OP_ELSE)) {
        RUN_COMMAND(compile_block(ctx, body));
        OUT_ASM(":skip%zu\n", label);

        return true;
    }

    RUN_COMMAND(compile_block(ctx, body->left));
    OUT_ASM("JMP :end%zu\n", label);
    OUT_ASM(":skip%zu\n", label);

    RUN_COMMAND(compile_block(ctx, body->right));
    OUT_ASM(":end%zu\n", label);

    return true;
}

bool compile_while(Backend* ctx, Node* node) {
    size_t label = ctx->next_label++;
    OUT_ASM(":while%zu\n", label);
    RUN_COMMAND(jump_if_false(ctx, node->left, label));

    RUN_COMMAND(compile_block(ctx, node->right));
    OUT_ASM("JMP :while%zu\n", label);

    OUT_ASM(":skip%zu\n", label);

    return true;
}

bool compile_assignment(Backend* ctx, Node* node) {
    size_t offset = 0;
    RUN_COMMAND(get_offset(ctx, node->left, &offset));

    RUN_COMMAND(compile_expression(ctx, node->right));
    POP_LOCAL(offset);

    return true;
}

bool compile_scan(Backend* ctx, Node* node) {
    size_t offset = 0;
    RUN_COMMAND(get_offset(ctx, node->left, &offset));

    IN_LOCAL(offset);

    return true;
}

bool compile_print(Backend* ctx, Node* node) {
    RUN_COMMAND(compile_expression(ctx, node->left));
    OUT_ASM("OUT\n");

    return true;
}

bool compile_return(Backend* ctx, Node* node) {
    if (node)
        RUN_COMMAND(compile_expression(ctx, node->left));
    else
        OUT_ASM("PUSH 0\n");

    OUT_ASM("POP AX\n");
    OUT_ASM("RET\n");

    return true;
}

bool compile_statement(Backend* ctx, Node* node) {
    if (!node)
        return false;

    if (node->type == NODE_OP) {
        switch (node->code) {
        case OP_ASSIGN:
            return compile_assignment(ctx, node);
        case OP_SCAN:
            return compile_scan(ctx, node);
        case OP_PRINT:
            return compile_print(ctx, node);
        case OP_RETURN:
            return compile_return(ctx, node);
        case OP_IF:
            return compile_if(ctx, node);
        case OP_WHILE:
            return compile_while(ctx, node);
        default:
            break;
        }
    }

    RUN_COMMAND(compile_expression(ctx, node));
    OUT_ASM("POP CX\n");

    return true;
}

bool compile_block(Backend* ctx, Node* list) {
    for (; list; list = list->right) {
        RUN_COMMAND(compile_statement(ctx, list->left));
    }

    return true;
}

void collect_locals(Backend* ctx, Node* node) {
    if (!node || node->type != NODE_OP)
        return;

    if (node->code == OP_ASSIGN || node->code == OP_SCAN) {
        Node* var = node->left;
        if (var && var->type == NODE_VAR && ctx->offsets[var->var_idx] == NO_OFFSET)
            ctx->offsets[var->var_idx] = ctx->frame_size++;

        return;
    }

    collect_locals(ctx, node->left);
    collect_locals(ctx, node->right);
}

bool compile_parameters(Backend* ctx, Node* params) {
    for (Node* arg = params; arg && arg->left; arg = next_arg(arg)) {
        if (arg->left->type != NODE_VAR)
            return false;
        ctx->offsets[arg->left->var_idx] = ctx->frame_size++;
    }

    for (size_t i = ctx->frame_size; i > 0; i--)
        POP_LOCAL(i - 1);
    return true;
}

bool compile_function(Backend* ctx, Node* def) {
    for (size_t i = 0; i < ctx->tree->name_count; i++)
        ctx->offsets[i] = NO_OFFSET;
    ctx->frame_size = 0;

    Node* body = def->left;
    OUT_ASM("\n");

    if (def->type == NODE_DEF) {
        OUT_ASM(":func%zu # %s\n", def->var_idx, NODE_NAME(def));
        RUN_COMMAND(compile_parameters(ctx, def->left));

        body = def->right->left;
    } else {
        OUT_ASM(":main\n");
    }

    collect_locals(ctx, body);

    RUN_COMMAND(compile_block(ctx, body));

    return true;
}

bool collect_functions(Backend* ctx, Node** main_func) {
    Node* root = ctx->tree->root;
    if (!is_op(root, OP_ROOT))
        return false;

    for (Node* list = root; list; list = list->right) {
        Node* node = list->left;
        if (!node || (list != root && !is_op(list, OP_LIST)))
            return false;

        if (node->type == NODE_DEF) {
            size_t id = node->var_idx;
            if (ctx->functions[id]) {
                fprintf(stderr, "Повторное определение функции %s\n", NODE_NAME(node));
                return false;
            }

            ctx->functions[id] = node;
        } else if (is_op(node, OP_MAIN)) {
            if (*main_func)
                return false;
            *main_func = node;
        }
    }

    return true;
}

bool compile_program(Backend* ctx) {
    Node* main_func = NULL;
    RUN_COMMAND(collect_functions(ctx, &main_func));

    OUT_ASM("PUSH 0\n");
    OUT_ASM("POP BX\n");
    if (main_func)
        OUT_ASM("CALL :main\n");
    OUT_ASM("HLT\n");

    for (Node* list = ctx->tree->root; list; list = list->right) {
        if (list->left->type == NODE_DEF)
            RUN_COMMAND(compile_function(ctx, list->left));
    }
    return !main_func || compile_function(ctx, main_func);
}

bool generate_asm(FILE* out, Tree* tree) {
    if (!out || !tree)
        return false;

    Backend ctx = { .out = out, .tree = tree };
    ctx.functions = (Node**)calloc(tree->name_count + 1, sizeof(*ctx.functions));
    ctx.offsets = (size_t*)calloc(tree->name_count + 1, sizeof(*ctx.offsets));

    bool ok = compile_program(&ctx);

    free(ctx.functions);
    free(ctx.offsets);
    return ok;
}
