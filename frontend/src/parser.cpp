#include "parser.h"

#include <assert.h>
#include <ctype.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>

typedef struct {
    const char* s;
    int pos;
    VarTable* table;
} Parser;

Node* parse_n(Parser* ctx);
Node* parse_trig(Parser* ctx);
Node* parse_parens(Parser* ctx);
Node* parse_var(Parser* ctx);
Node* parse_p(Parser* ctx);
Node* parse_d(Parser* ctx);
Node* parse_t(Parser* ctx);
Node* parse_e(Parser* ctx);

Node* parse_n(Parser* ctx) {
    double val = 0.0;
    int old_pos = ctx->pos;

    while (isspace(ctx->s[ctx->pos])) {
        ctx->pos++;
    }

    while (isdigit(ctx->s[ctx->pos])) {
        val = val * 10.0 + (double)(ctx->s[ctx->pos] - '0');
        ctx->pos++;
    }

    if (ctx->s[ctx->pos] == ',') {
        ctx->pos++;
        double ten_deg = 10.0;
        while (isdigit(ctx->s[ctx->pos])) {
            val += (double)(ctx->s[ctx->pos] - '0') / ten_deg;
            ten_deg *= 10.0;
            ctx->pos++;
        }
    }

    assert(old_pos != ctx->pos);
    return make_num(val);
}

Node* parse_trig(Parser* ctx) {
    assert(ctx);
    assert(ctx->s);

    size_t count = sizeof(FUNCTIONS) / sizeof(FUNCTIONS[0]);

    for (size_t i = 0; i < count; ++i) {
        size_t len = strlen(FUNCTIONS[i].name);

        if (strncmp(&ctx->s[ctx->pos], FUNCTIONS[i].name, len) == 0) {
            ctx->pos += (int)len;

            if (FUNCTIONS[i].type == FUNC_LOG) {
                Node* base = parse_parens(ctx);
                Node* arg = parse_p(ctx);
                return make_func(FUNC_LOG, base, arg);
            }

            Node* arg = parse_p(ctx);
            return make_func(FUNCTIONS[i].type, arg, NULL);
        }
    }

    return NULL;
}

Node* parse_parens(Parser* ctx) {
    assert(ctx->s[ctx->pos++] == '(');
    Node* val = parse_e(ctx);
    assert(ctx->s[ctx->pos++] == ')');
    return val;
}

Node* parse_var(Parser* ctx) {
    char input_buff[128] = { 0 };
    size_t size = 0;

    while (isalpha((unsigned char)ctx->s[ctx->pos]) || isdigit((unsigned char)ctx->s[ctx->pos]) || ctx->s[ctx->pos] == '_') {
        if (size >= sizeof(input_buff) - 1) {
            assert(0 && "the input buffer was overflowed");
        }
        input_buff[size++] = ctx->s[ctx->pos++];
    }
    input_buff[size] = '\0';

    size_t var_idx = vartable_get_or_add(ctx->table, input_buff, size++);
    // fprintf(stderr, "\n%s, %d\n", input_buff, var_idx);
    return make_var(var_idx);
}

Node* parse_p(Parser* ctx) {
    Node* val = NULL;

    bool neg_flag = false;
    if (ctx->s[ctx->pos] == '-') {
        neg_flag = true;
        ctx->pos++;
    }

    if (ctx->s[ctx->pos] == '(') {
        val = parse_parens(ctx);
    } else if (isalpha((unsigned char)ctx->s[ctx->pos])) {
        val = parse_trig(ctx);
        if (val == NULL) {
            val = parse_var(ctx);
        }
    } else {
        val = parse_n(ctx);
    }

    if (neg_flag) {
        Node* neg = make_num(-1.0);
        val = make_op(OP_MUL, neg, val);
    }

    return val;
}

Node* parse_d(Parser* ctx) {
    Node* val = parse_p(ctx);
    while (ctx->s[ctx->pos] == '^') {
        ctx->pos++;
        Node* val2 = parse_p(ctx);
        val = make_op(OP_POW, val, val2);
    }
    return val;
}

Node* parse_t(Parser* ctx) {
    Node* val = parse_d(ctx);
    while (ctx->s[ctx->pos] == '*' || ctx->s[ctx->pos] == '/') {
        char op = ctx->s[ctx->pos++];
        Node* val2 = parse_d(ctx);
        if (op == '*') {
            val = make_op(OP_MUL, val, val2);
        } else {
            val = make_op(OP_DIV, val, val2);
        }
    }
    return val;
}

Node* parse_e(Parser* ctx) {
    Node* val = parse_t(ctx);
    while (ctx->s[ctx->pos] == '+' || ctx->s[ctx->pos] == '-') {
        char op = ctx->s[ctx->pos++];
        Node* val2 = parse_t(ctx);
        if (op == '+') {
            val = make_op(OP_ADD, val, val2);
        } else {
            val = make_op(OP_SUB, val, val2);
        }
    }
    return val;
}

Node* get_g(const char* str, VarTable* var_table) {
    Parser ctx = {
        .s = str,
        .pos = 0,
        .table = var_table
    };

    Node* val = parse_e(&ctx);
    assert(ctx.s[ctx.pos] == '$');

    return val;
}
