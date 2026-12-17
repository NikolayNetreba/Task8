#include "parser.h"
#include "array.h"

typedef struct {
    const Token* tokens;
    Tree* tree;
    size_t pos;
    size_t parens;
    size_t depth;
    Diagnostic* error;
} Parser;

typedef struct {
    TokenType token;
    OpType code;
    int priority;
} BinaryOp;

enum { POW_PRIORITY = 3 };

const BinaryOp BINARY_OPS[] = {
    { TOKEN_ASSIGN, OP_EQ, 0 },
    { TOKEN_EQ, OP_EQ, 0 },
    { TOKEN_GT, OP_GT, 0 },
    { TOKEN_LT, OP_LT, 0 },
    { TOKEN_ADD, OP_ADD, 1 },
    { TOKEN_SUB, OP_SUB, 1 },
    { TOKEN_MUL, OP_MUL, 2 },
    { TOKEN_DIV, OP_DIV, 2 },
    { TOKEN_DEG, OP_POW, POW_PRIORITY }
};

bool parse_expression(Parser* ctx, Node** out, int min_priority);
bool parse_statement(Parser* ctx, Node** out);

const Token* current(const Parser* ctx) {
    return &ctx->tokens[ctx->pos];
}

bool at(const Parser* ctx, TokenType type) {
    return current(ctx)->type == type;
}

static bool fail(Parser* ctx, const char* message) {
    const Token* token = current(ctx);
    return report_error(ctx->error, token->line, token->column, "%s", message);
}

void newlines(Parser* ctx) {
    while (at(ctx, TOKEN_NEWLINE)) {
        ++ctx->pos;
    }
}

const Token* advance(Parser* ctx) {
    const Token* token = current(ctx);
    ++ctx->pos;
    if (token->type == TOKEN_LPAREN) {
        ++ctx->parens;
    }
    if (token->type == TOKEN_RPAREN) {
        --ctx->parens;
    }
    if (ctx->parens) {
        newlines(ctx);
    }
    return token;
}

bool take(Parser* ctx, TokenType type) {
    if (!at(ctx, type))
        return false;
    advance(ctx);
    return true;
}

bool expect(Parser* ctx, TokenType type) {
    if (take(ctx, type))
        return true;
    const Token* token = current(ctx);
    return report_error(ctx->error, token->line, token->column, "ожидалось '%s'", token_name(type));
}

bool end_statement(Parser* ctx) {
    if (!at(ctx, TOKEN_NEWLINE) && !at(ctx, TOKEN_RBRACE) && !at(ctx, TOKEN_EOF))
        return fail(ctx, "после инструкции нужен перевод строки");
    newlines(ctx);
    return true;
}

Node* add_node(Parser* ctx, Node** out, NodeType type, const Token* token) {
    Node* node = make_node(type);
    if (!node) {
        fail(ctx, "не хватает памяти");
        return NULL;
    }
    node->line = token->line;
    node->column = token->column;
    node->left = *out;
    *out = node;
    return node;
}

Node* add_op(Parser* ctx, Node** out, OpType code, const Token* token) {
    Node* node = add_node(ctx, out, NODE_OP, token);
    if (node)
        node->code = code;
    return node;
}

Node* add_named_node(Parser* ctx, Node** out, NodeType type, const Token* id) {
    Node* node = add_node(ctx, out, type, id);
    if (!node)
        return NULL;
    if (!tree_set_name(ctx->tree, node, id->text, id->length)) {
        fail(ctx, "не хватает памяти");
        return NULL;
    }
    return node;
}

bool parse_identifier(Parser* ctx, Node** out, NodeType type) {
    const Token* id = current(ctx);
    return expect(ctx, TOKEN_ID) && add_named_node(ctx, out, type, id);
}

bool parse_arguments(Parser* ctx, Node** out, const Token* start, bool parameters) {
    Node* link = add_op(ctx, out, OP_ARGS, start);
    if (!link)
        return false;
    if (take(ctx, TOKEN_RPAREN))
        return true;

    while (true) {
        if (parameters) {
            take(ctx, TOKEN_LET);
            if (!parse_identifier(ctx, &link->left, NODE_VAR))
                return false;
        } else if (!parse_expression(ctx, &link->left, 0)) {
            return false;
        }

        if (!take(ctx, TOKEN_COMMA))
            return expect(ctx, TOKEN_RPAREN);
        link = add_op(ctx, &link->right, OP_LIST, current(ctx));
        if (!link)
            return false;
    }
}

bool parse_call(Parser* ctx, Node** out, const Token* id) {
    const Token* start = current(ctx);
    if (!expect(ctx, TOKEN_LPAREN))
        return false;

    for (size_t i = 0; i < ARRAY_SIZE(MATH_OPS); i++) {
        if (!token_equals(id, FUNCTIONS[MATH_OPS[i].func].name))
            continue;

        Node* math = add_op(ctx, out, MATH_OPS[i].op, id);
        if (!math)
            return false;
        Node** arg = &math->left;
        if (math->code == OP_LN) {
            Node* base = add_node(ctx, &math->left, NODE_NUM, id);
            if (!base)
                return false;
            base->val = 2.718281828459045;
            arg = &math->right;
        }
        return parse_expression(ctx, arg, 0) && expect(ctx, TOKEN_RPAREN);
    }

    Node* call = add_named_node(ctx, out, NODE_CALL, id);
    if (!call || !parse_arguments(ctx, &call->right, start, false))
        return false;
    if (call->code == FUNC_NONE)
        return true;

    Node* args = call->right;
    if (call->code == FUNC_LOG)
        return (args->right && !args->right->right) || fail(ctx, "log ожидает два аргумента");
    return (args->left && !args->right) || fail(ctx, "ожидался один аргумент");
}

bool parse_primary(Parser* ctx, Node** out) {
    const Token* token = current(ctx);
    if (take(ctx, TOKEN_NUMBER)) {
        Node* num = add_node(ctx, out, NODE_NUM, token);
        if (!num)
            return false;
        num->val = token->value;
        return true;
    }
    if (take(ctx, TOKEN_ID)) {
        if (at(ctx, TOKEN_LPAREN))
            return parse_call(ctx, out, token);
        return add_named_node(ctx, out, NODE_VAR, token) != NULL;
    }
    if (take(ctx, TOKEN_SCAN)) {
        return expect(ctx, TOKEN_LPAREN) && expect(ctx, TOKEN_RPAREN)
            && add_op(ctx, out, OP_SCAN, token);
    }
    if (take(ctx, TOKEN_LPAREN))
        return parse_expression(ctx, out, 0) && expect(ctx, TOKEN_RPAREN);

    if (take(ctx, TOKEN_ADD))
        return parse_expression(ctx, out, POW_PRIORITY);
    if (take(ctx, TOKEN_SUB)) {
        Node* neg = add_op(ctx, out, OP_SUB, token);
        if (!neg)
            return false;
        return add_node(ctx, &neg->left, NODE_NUM, token)
            && parse_expression(ctx, &neg->right, POW_PRIORITY);
    }
    return fail(ctx, "ожидалось выражение");
}

const BinaryOp* binary_op(TokenType type) {
    for (size_t i = 0; i < ARRAY_SIZE(BINARY_OPS); i++)
        if (BINARY_OPS[i].token == type)
            return &BINARY_OPS[i];
    return NULL;
}

bool parse_expression(Parser* ctx, Node** out, int min_priority) {
    if (++ctx->depth > 256)
        return fail(ctx, "слишком глубокая вложенность");
    if (!parse_primary(ctx, out))
        return false;
    bool compared = false;
    const BinaryOp* op = NULL;
    while ((op = binary_op(current(ctx)->type)) && op->priority >= min_priority) {
        if (op->priority == 0 && compared)
            return fail(ctx, "цепочка сравнений требует скобок");
        compared = op->priority == 0;
        Node* node = add_op(ctx, out, op->code, advance(ctx));
        if (!node)
            return false;

        int next = op->priority + (op->code != OP_POW);
        if (!parse_expression(ctx, &node->right, next))
            return false;
    }
    --ctx->depth;
    return true;
}

bool parse_declaration(Parser* ctx, Node** out) {
    const Token* start = advance(ctx);
    Node* def = add_op(ctx, out, OP_ASSIGN, start);
    if (!def || !parse_identifier(ctx, &def->left, NODE_VAR))
        return false;
    if (take(ctx, TOKEN_ASSIGN))
        return parse_expression(ctx, &def->right, 0);
    return add_node(ctx, &def->right, NODE_NUM, start) != NULL;
}

bool parse_block(Parser* ctx, Node** tail) {
    if (++ctx->depth > 256)
        return fail(ctx, "слишком глубокая вложенность");
    newlines(ctx);
    if (!expect(ctx, TOKEN_LBRACE))
        return false;
    newlines(ctx);
    while (!at(ctx, TOKEN_RBRACE)) {
        if (at(ctx, TOKEN_EOF))
            return fail(ctx, "незакрытый блок, ожидалось '}'");
        Node* link = add_op(ctx, tail, OP_LIST, current(ctx));
        if (!link || !parse_statement(ctx, &link->left) || !end_statement(ctx))
            return false;
        tail = &link->right;
    }
    advance(ctx);
    --ctx->depth;
    return true;
}

bool parse_control(Parser* ctx, Node** out) {
    const Token* start = advance(ctx);
    OpType op = start->type == TOKEN_WHILE ? OP_WHILE : OP_IF;
    Node* node = add_op(ctx, out, op, start);
    if (!node || !expect(ctx, TOKEN_LPAREN) || !parse_expression(ctx, &node->left, 0)
        || !expect(ctx, TOKEN_RPAREN) || !parse_block(ctx, &node->right))
        return false;
    if (op == OP_WHILE)
        return true;

    size_t after_block = ctx->pos;
    newlines(ctx);
    if (at(ctx, TOKEN_ELSE)) {
        Node* branches = add_op(ctx, &node->right, OP_ELSE, advance(ctx));
        return branches && parse_block(ctx, &branches->right);
    }
    ctx->pos = after_block;
    return true;
}

bool parse_statement(Parser* ctx, Node** out) {
    const Token* start = current(ctx);
    if (at(ctx, TOKEN_LET))
        return parse_declaration(ctx, out);
    if (at(ctx, TOKEN_IF) || at(ctx, TOKEN_WHILE))
        return parse_control(ctx, out);
    if (take(ctx, TOKEN_PRINT)) {
        Node* node = add_op(ctx, out, OP_PRINT, start);
        return node && expect(ctx, TOKEN_LPAREN) && parse_expression(ctx, &node->left, 0)
            && expect(ctx, TOKEN_RPAREN);
    }
    if (take(ctx, TOKEN_RETURN)) {
        Node* node = add_op(ctx, out, OP_RETURN, start);
        if (!node)
            return false;
        if (at(ctx, TOKEN_NEWLINE) || at(ctx, TOKEN_RBRACE) || at(ctx, TOKEN_EOF))
            return add_node(ctx, &node->left, NODE_NUM, start) != NULL;
        return parse_expression(ctx, &node->left, 0);
    }
    if (take(ctx, TOKEN_ID)) {
        if (at(ctx, TOKEN_LPAREN))
            return parse_call(ctx, out, start);
        Node* node = add_op(ctx, out, OP_ASSIGN, start);
        return node && expect(ctx, TOKEN_ASSIGN) && add_named_node(ctx, &node->left, NODE_VAR, start)
            && parse_expression(ctx, &node->right, 0);
    }
    return fail(ctx, "ожидалась инструкция");
}

bool parse_function(Parser* ctx, Node** out) {
    advance(ctx);
    const Token* id = current(ctx);
    if (!expect(ctx, TOKEN_ID))
        return false;

    const Token* start = current(ctx);
    if (!expect(ctx, TOKEN_LPAREN))
        return false;
    if (token_equals(id, "main") && take(ctx, TOKEN_RPAREN)) {
        Node* main_func = add_op(ctx, out, OP_MAIN, id);
        return main_func && parse_block(ctx, &main_func->left);
    }

    Node* def = add_named_node(ctx, out, NODE_DEF, id);
    if (!def || !parse_arguments(ctx, &def->left, start, true))
        return false;
    Node* body = add_op(ctx, &def->right, OP_LIST, current(ctx));
    return body && parse_block(ctx, &body->left);
}

bool parse_globals(Parser* ctx, Node** root) {
    newlines(ctx);
    Node* link = add_op(ctx, root, OP_ROOT, current(ctx));
    if (!link)
        return false;

    Node* main_link = NULL;
    while (!at(ctx, TOKEN_EOF)) {
        if (link->left) {
            link = add_op(ctx, &link->right, OP_LIST, current(ctx));
            if (!link)
                return false;
        }
        if (at(ctx, TOKEN_FUNC)) {
            if (!parse_function(ctx, &link->left))
                return false;
        } else if (at(ctx, TOKEN_LET)) {
            if (!parse_declaration(ctx, &link->left))
                return false;
        } else {
            return fail(ctx, "на верхнем уровне ожидается объявление функции или переменной");
        }
        if (!end_statement(ctx))
            return false;

        if (main_link) {
            Node* main_func = main_link->left;
            main_link->left = link->left;
            link->left = main_func;
        }
        if (link->left->type == NODE_OP && link->left->code == OP_MAIN)
            main_link = link;
    }
    return true;
}

bool parse_program(const TokenArray* tokens, Tree* out, Diagnostic* error) {
    if (!tokens->size || tokens->data[tokens->size - 1].type != TOKEN_EOF)
        return report_error(error, 1, 1, "отсутствует TOKEN_EOF");

    Tree tree = { 0 };
    Parser parser = { .tokens = tokens->data, .tree = &tree, .error = error };
    if (!parse_globals(&parser, &tree.root)) {
        tree_dtor(&tree);
        return false;
    }
    *out = tree;
    return true;
}
