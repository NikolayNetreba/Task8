#include "parser.h"
#include "array.h"

typedef struct {
    const Token* tokens;
    Tree* tree;
    size_t pos;
    size_t parens;
    size_t depth;
} Parser;

typedef struct {
    TokenType token;
    OpType code;
    int priority;
} BinaryOp;

enum { UNARY_PRIORITY = 3 };

const BinaryOp BINARY_OPS[] = {
    { TOKEN_ASSIGN, OP_EQ, 0 },
    { TOKEN_EQ, OP_EQ, 0 },
    { TOKEN_GT, OP_GT, 0 },
    { TOKEN_LT, OP_LT, 0 },
    { TOKEN_ADD, OP_ADD, 1 },
    { TOKEN_SUB, OP_SUB, 1 },
    { TOKEN_MUL, OP_MUL, 2 },
    { TOKEN_DIV, OP_DIV, 2 }
};

bool parse_expression(Parser* ctx, Node** out, int min_priority);
bool parse_statement(Parser* ctx, Node** out);

const Token* current(const Parser* ctx) {
    return &ctx->tokens[ctx->pos];
}

bool at(const Parser* ctx, TokenType type) {
    return current(ctx)->type == type;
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

bool end_statement(Parser* ctx) {
    if (!at(ctx, TOKEN_NEWLINE) && !at(ctx, TOKEN_RBRACE) && !at(ctx, TOKEN_EOF))
        return false;
    newlines(ctx);
    return true;
}

Node* add_node(Node** out, NodeType type) {
    Node* node = make_node(type);
    if (!node)
        return NULL;
    node->left = *out;
    *out = node;
    return node;
}

Node* add_op(Node** out, OpType code) {
    Node* node = add_node(out, NODE_OP);
    if (node)
        node->code = code;
    return node;
}

Node* add_named_node(Parser* ctx, Node** out, NodeType type, const Token* id) {
    Node* node = add_node(out, type);
    if (!node)
        return NULL;
    if (!tree_set_name(ctx->tree, node, id->text, id->length))
        return NULL;
    return node;
}

bool parse_identifier(Parser* ctx, Node** out, NodeType type) {
    const Token* id = current(ctx);
    return take(ctx, TOKEN_ID) && add_named_node(ctx, out, type, id);
}

bool parse_arguments(Parser* ctx, Node** out, bool parameters) {
    Node* link = add_op(out, OP_ARGS);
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
            return take(ctx, TOKEN_RPAREN);
        link = add_op(&link->right, OP_LIST);
        if (!link)
            return false;
    }
}

bool parse_call(Parser* ctx, Node** out, const Token* id) {
    if (!take(ctx, TOKEN_LPAREN))
        return false;

    Node* call = add_named_node(ctx, out, NODE_CALL, id);
    return call && parse_arguments(ctx, &call->right, false);
}

bool parse_primary(Parser* ctx, Node** out) {
    const Token* token = current(ctx);
    if (take(ctx, TOKEN_NUMBER)) {
        Node* num = add_node(out, NODE_NUM);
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
        return take(ctx, TOKEN_LPAREN) && take(ctx, TOKEN_RPAREN)
            && add_op(out, OP_SCAN);
    }
    if (take(ctx, TOKEN_LPAREN))
        return parse_expression(ctx, out, 0) && take(ctx, TOKEN_RPAREN);

    if (take(ctx, TOKEN_ADD))
        return parse_expression(ctx, out, UNARY_PRIORITY);
    if (take(ctx, TOKEN_SUB)) {
        Node* neg = add_op(out, OP_SUB);
        if (!neg)
            return false;
        return add_node(&neg->left, NODE_NUM)
            && parse_expression(ctx, &neg->right, UNARY_PRIORITY);
    }
    return false;
}

const BinaryOp* binary_op(TokenType type) {
    for (size_t i = 0; i < ARRAY_SIZE(BINARY_OPS); i++)
        if (BINARY_OPS[i].token == type)
            return &BINARY_OPS[i];
    return NULL;
}

bool parse_expression(Parser* ctx, Node** out, int min_priority) {
    if (++ctx->depth > 256)
        return false;
    if (!parse_primary(ctx, out))
        return false;
    bool compared = false;
    const BinaryOp* op = NULL;
    while ((op = binary_op(current(ctx)->type)) && op->priority >= min_priority) {
        if (op->priority == 0 && compared)
            return false;
        compared = op->priority == 0;
        advance(ctx);
        Node* node = add_op(out, op->code);
        if (!node)
            return false;

        if (!parse_expression(ctx, &node->right, op->priority + 1))
            return false;
    }
    --ctx->depth;
    return true;
}

bool parse_declaration(Parser* ctx, Node** out) {
    advance(ctx);
    Node* def = add_op(out, OP_ASSIGN);
    if (!def || !parse_identifier(ctx, &def->left, NODE_VAR))
        return false;
    if (take(ctx, TOKEN_ASSIGN))
        return parse_expression(ctx, &def->right, 0);
    return add_node(&def->right, NODE_NUM) != NULL;
}

bool parse_block(Parser* ctx, Node** tail) {
    if (++ctx->depth > 256)
        return false;
    newlines(ctx);
    if (!take(ctx, TOKEN_LBRACE))
        return false;
    newlines(ctx);
    while (!at(ctx, TOKEN_RBRACE)) {
        if (at(ctx, TOKEN_EOF))
            return false;
        Node* link = add_op(tail, OP_LIST);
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
    Node* node = add_op(out, op);
    if (!node || !take(ctx, TOKEN_LPAREN) || !parse_expression(ctx, &node->left, 0)
        || !take(ctx, TOKEN_RPAREN) || !parse_block(ctx, &node->right))
        return false;
    if (op == OP_WHILE)
        return true;

    size_t after_block = ctx->pos;
    newlines(ctx);
    if (take(ctx, TOKEN_ELSE)) {
        Node* branches = add_op(&node->right, OP_ELSE);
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
        Node* node = add_op(out, OP_PRINT);
        return node && take(ctx, TOKEN_LPAREN) && parse_expression(ctx, &node->left, 0)
            && take(ctx, TOKEN_RPAREN);
    }
    if (take(ctx, TOKEN_RETURN)) {
        Node* node = add_op(out, OP_RETURN);
        if (!node)
            return false;
        if (at(ctx, TOKEN_NEWLINE) || at(ctx, TOKEN_RBRACE) || at(ctx, TOKEN_EOF))
            return add_node(&node->left, NODE_NUM) != NULL;
        return parse_expression(ctx, &node->left, 0);
    }
    if (take(ctx, TOKEN_ID)) {
        if (at(ctx, TOKEN_LPAREN))
            return parse_call(ctx, out, start);
        Node* node = add_op(out, OP_ASSIGN);
        return node && take(ctx, TOKEN_ASSIGN) && add_named_node(ctx, &node->left, NODE_VAR, start)
            && parse_expression(ctx, &node->right, 0);
    }
    return false;
}

bool parse_function(Parser* ctx, Node** out) {
    advance(ctx);
    const Token* id = current(ctx);
    if (!take(ctx, TOKEN_ID))
        return false;

    if (!take(ctx, TOKEN_LPAREN))
        return false;
    if (token_equals(id, "main") && take(ctx, TOKEN_RPAREN)) {
        Node* main_func = add_op(out, OP_MAIN);
        return main_func && parse_block(ctx, &main_func->left);
    }

    Node* def = add_named_node(ctx, out, NODE_DEF, id);
    if (!def || !parse_arguments(ctx, &def->left, true))
        return false;
    Node* body = add_op(&def->right, OP_LIST);
    return body && parse_block(ctx, &body->left);
}

bool parse_globals(Parser* ctx, Node** root) {
    newlines(ctx);
    Node* link = add_op(root, OP_ROOT);
    if (!link)
        return false;

    Node* main_link = NULL;
    while (!at(ctx, TOKEN_EOF)) {
        if (link->left) {
            link = add_op(&link->right, OP_LIST);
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
            return false;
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

bool parse_program(const TokenArray* tokens, Tree* out) {
    if (!tokens->size || tokens->data[tokens->size - 1].type != TOKEN_EOF)
        return false;

    Tree tree = { 0 };
    Parser parser = { .tokens = tokens->data, .tree = &tree };
    if (!parse_globals(&parser, &tree.root)) {
        tree_dtor(&tree);
        return false;
    }
    *out = tree;
    return true;
}
