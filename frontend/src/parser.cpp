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
    OpType op;
} BinaryOp;

static const BinaryOp BINARY_OPS[] = {
    { TOKEN_ASSIGN, OP_EQ },
    { TOKEN_EQ, OP_EQ },
    { TOKEN_GT, OP_GT },
    { TOKEN_LT, OP_LT },
    { TOKEN_ADD, OP_ADD },
    { TOKEN_SUB, OP_SUB },
    { TOKEN_MUL, OP_MUL },
    { TOKEN_DIV, OP_DIV },
    { TOKEN_DEG, OP_POW }
};

static bool parse_expression(Parser* ctx, Node** out, int min_priority);
static bool parse_statement(Parser* ctx, Node** out);

static const Token* current(const Parser* ctx) {
    return &ctx->tokens[ctx->pos];
}

static bool at(const Parser* ctx, TokenType type) {
    return current(ctx)->type == type;
}

static bool fail(Parser* ctx, const char* message) {
    const Token* token = current(ctx);
    return report_error(ctx->error, token->line, token->column, "%s", message);
}

static void newlines(Parser* ctx) {
    while (at(ctx, TOKEN_NEWLINE)) {
        ++ctx->pos;
    }
}

static const Token* advance(Parser* ctx) {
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

static bool take(Parser* ctx, TokenType type) {
    if (!at(ctx, type))
        return false;
    advance(ctx);
    return true;
}

static bool expect(Parser* ctx, TokenType type) {
    if (take(ctx, type))
        return true;
    const Token* token = current(ctx);
    return report_error(ctx->error, token->line, token->column, "ожидалось '%s'", token_name(type));
}

static bool end_statement(Parser* ctx) {
    if (!at(ctx, TOKEN_NEWLINE) && !at(ctx, TOKEN_RBRACE) && !at(ctx, TOKEN_EOF))
        return fail(ctx, "после инструкции нужен перевод строки");
    newlines(ctx);
    return true;
}

// Узел сразу принадлежит дереву. Если разбор оборвётся, tree_dtor освободит
// и недостроенные ветви. Для бинарной операции прежнее *out становится слева.
static Node* add_node(Parser* ctx, Node** out, NodeType type, const Token* token) {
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

static Node* add_named_node(Parser* ctx, Node** out, NodeType type, const Token* id) {
    Node* node = add_node(ctx, out, type, id);
    if (!node)
        return NULL;

    Tree* tree = ctx->tree;
    size_t i = 0;
    while (i < tree->name_count && !token_equals(id, tree->names[i])) {
        ++i;
    }
    if (i == tree->name_count && !tree_add_name(tree, id->text, id->length)) {
        fail(ctx, "не хватает памяти");
        return NULL;
    }
    node->var_idx = i;
    return node;
}

static bool parse_identifier(Parser* ctx, Node** out, NodeType type) {
    const Token* id = current(ctx);
    return expect(ctx, TOKEN_ID) && add_named_node(ctx, out, type, id);
}

static bool parse_arguments(Parser* ctx, Node** tail, bool parameters) {
    if (at(ctx, TOKEN_RPAREN))
        return true;
    do {
        if (parameters) {
            take(ctx, TOKEN_LET);
        }
        Node* link = add_node(ctx, tail, NODE_LIST, current(ctx));
        if (!link)
            return false;
        if (parameters) {
            if (!parse_identifier(ctx, &link->left, NODE_VAR))
                return false;
        } else {
            if (!parse_expression(ctx, &link->left, 0))
                return false;
            link->line = link->left->line;
            link->column = link->left->column;
        }
        tail = &link->right;
    } while (take(ctx, TOKEN_COMMA));
    return true;
}

static bool parse_call(Parser* ctx, Node** out, const Token* id) {
    if (!expect(ctx, TOKEN_LPAREN))
        return false;
    for (size_t i = 0; i < ARRAY_SIZE(FUNCTIONS); i++) {
        if (!token_equals(id, FUNCTIONS[i].name))
            continue;
        Node* math = add_node(ctx, out, NODE_FUNC, id);
        if (!math)
            return false;
        math->code = (int)FUNCTIONS[i].type;
        if (!parse_expression(ctx, &math->left, 0))
            return false;
        if (math->code == FUNC_LOG) {
            if (!expect(ctx, TOKEN_COMMA) || !parse_expression(ctx, &math->right, 0))
                return false;
        }
        return expect(ctx, TOKEN_RPAREN);
    }

    Node* node = add_named_node(ctx, out, NODE_CALL, id);
    return node && parse_arguments(ctx, &node->left, false) && expect(ctx, TOKEN_RPAREN);
}

static bool parse_primary(Parser* ctx, Node** out) {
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
            && add_node(ctx, out, NODE_SCAN, token);
    }
    if (take(ctx, TOKEN_LPAREN))
        return parse_expression(ctx, out, 0) && expect(ctx, TOKEN_RPAREN);

    // Степень сильнее унарного знака. -x^2 читается как 0 - (x^2).
    if (take(ctx, TOKEN_ADD))
        return parse_expression(ctx, out, OPERATIONS[OP_POW].priority);
    if (take(ctx, TOKEN_SUB)) {
        Node* neg = add_node(ctx, out, NODE_OP, token);
        if (!neg)
            return false;
        neg->code = OP_SUB;
        return add_node(ctx, &neg->left, NODE_NUM, token)
            && parse_expression(ctx, &neg->right, OPERATIONS[OP_POW].priority);
    }
    return fail(ctx, "ожидалось выражение");
}

static const operation_t* binary_op(TokenType type) {
    for (size_t i = 0; i < ARRAY_SIZE(BINARY_OPS); i++)
        if (BINARY_OPS[i].token == type)
            return &OPERATIONS[BINARY_OPS[i].op];
    return NULL;
}

static bool parse_expression(Parser* ctx, Node** out, int min_priority) {
    if (++ctx->depth > 256)
        return fail(ctx, "слишком глубокая вложенность");
    if (!parse_primary(ctx, out))
        return false;
    bool compared = false;
    const operation_t* op = NULL;
    while ((op = binary_op(current(ctx)->type)) && op->priority >= min_priority) {
        if (op->priority == 0 && compared)
            return fail(ctx, "цепочка сравнений требует скобок");
        compared = op->priority == 0;
        Node* node = add_node(ctx, out, NODE_OP, advance(ctx));
        if (!node)
            return false;
        node->code = (int)op->type;
        // Из операций одинакового приоритета только степень группируется справа.
        int next = op->priority + (op->type != OP_POW);
        if (!parse_expression(ctx, &node->right, next))
            return false;
    }
    --ctx->depth;
    return true;
}

static bool parse_declaration(Parser* ctx, Node** out) {
    const Token* start = advance(ctx);
    Node* def = add_node(ctx, out, NODE_LET, start);
    if (!def || !parse_identifier(ctx, &def->left, NODE_VAR))
        return false;
    if (take(ctx, TOKEN_ASSIGN))
        return parse_expression(ctx, &def->right, 0);
    return add_node(ctx, &def->right, NODE_NUM, start) != NULL;
}

static bool parse_block(Parser* ctx, Node** tail) {
    if (++ctx->depth > 256)
        return fail(ctx, "слишком глубокая вложенность");
    newlines(ctx);
    if (!expect(ctx, TOKEN_LBRACE))
        return false;
    newlines(ctx);
    while (!at(ctx, TOKEN_RBRACE)) {
        if (at(ctx, TOKEN_EOF))
            return fail(ctx, "незакрытый блок, ожидалось '}'");
        Node* link = add_node(ctx, tail, NODE_LIST, current(ctx));
        if (!link || !parse_statement(ctx, &link->left) || !end_statement(ctx))
            return false;
        tail = &link->right;
    }
    advance(ctx);
    --ctx->depth;
    return true;
}

static bool parse_control(Parser* ctx, Node** out) {
    const Token* start = advance(ctx);
    NodeType type = start->type == TOKEN_WHILE ? NODE_WHILE : NODE_IF;
    Node* node = add_node(ctx, out, type, start);
    if (!node || !expect(ctx, TOKEN_LPAREN) || !parse_expression(ctx, &node->left, 0)
        || !expect(ctx, TOKEN_RPAREN))
        return false;
    if (type == NODE_WHILE)
        return parse_block(ctx, &node->right);

    Node* branches = add_node(ctx, &node->right, NODE_BRANCHES, start);
    if (!branches || !parse_block(ctx, &branches->left))
        return false;
    size_t after_block = ctx->pos;
    newlines(ctx);
    if (take(ctx, TOKEN_ELSE))
        return parse_block(ctx, &branches->right);
    ctx->pos = after_block; // перевод строки завершает if
    return true;
}

static bool parse_statement(Parser* ctx, Node** out) {
    const Token* start = current(ctx);
    if (at(ctx, TOKEN_LET))
        return parse_declaration(ctx, out);
    if (at(ctx, TOKEN_IF) || at(ctx, TOKEN_WHILE))
        return parse_control(ctx, out);
    if (take(ctx, TOKEN_PRINT)) {
        Node* node = add_node(ctx, out, NODE_PRINT, start);
        return node && expect(ctx, TOKEN_LPAREN) && parse_expression(ctx, &node->left, 0)
            && expect(ctx, TOKEN_RPAREN);
    }
    if (take(ctx, TOKEN_RETURN)) {
        Node* node = add_node(ctx, out, NODE_RETURN, start);
        if (!node)
            return false;
        if (at(ctx, TOKEN_NEWLINE) || at(ctx, TOKEN_RBRACE) || at(ctx, TOKEN_EOF))
            return add_node(ctx, &node->left, NODE_NUM, start) != NULL;
        return parse_expression(ctx, &node->left, 0);
    }
    if (take(ctx, TOKEN_ID)) {
        if (at(ctx, TOKEN_LPAREN))
            return parse_call(ctx, out, start);
        Node* node = add_node(ctx, out, NODE_ASSIGN, start);
        return node && expect(ctx, TOKEN_ASSIGN) && add_named_node(ctx, &node->left, NODE_VAR, start)
            && parse_expression(ctx, &node->right, 0);
    }
    return fail(ctx, "ожидалась инструкция");
}

static bool parse_function(Parser* ctx, Node** out) {
    advance(ctx);
    if (!parse_identifier(ctx, out, NODE_DEF))
        return false;
    return expect(ctx, TOKEN_LPAREN) && parse_arguments(ctx, &(*out)->left, true)
        && expect(ctx, TOKEN_RPAREN) && parse_block(ctx, &(*out)->right);
}

static bool parse_globals(Parser* ctx, Node** root) {
    newlines(ctx);
    if (!add_node(ctx, root, NODE_PROGRAM, current(ctx)))
        return false;
    Node** tail = &(*root)->left;
    while (!at(ctx, TOKEN_EOF)) {
        Node* link = add_node(ctx, tail, NODE_LIST, current(ctx));
        if (!link)
            return false;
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
        link->line = link->left->line;
        link->column = link->left->column;
        tail = &link->right;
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
