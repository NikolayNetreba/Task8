#include "parser.h"

typedef struct {
    const Token* tokens;
    Tree* tree;
    size_t pos;
    size_t depth;
} Parser;

bool parse_comparison(Parser* ctx, Node** out);
bool parse_p(Parser* ctx, Node** out);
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
    if (token->type != TOKEN_EOF)
        ++ctx->pos;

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
        } else if (!parse_comparison(ctx, &link->left)) {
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

bool parse_minus(Parser* ctx, Node** out) {
    Node* neg = add_op(out, OP_SUB);
    if (!neg)
        return false;
    neg->left = make_num(0);
    if (!neg->left)
        return false;
    return parse_p(ctx, &neg->right);
}

bool parse_operand(Parser* ctx, Node** out) {
    const Token* token = advance(ctx);

    switch ((int)token->type) {
    case TOKEN_NUMBER:
        *out = make_num(token->value);
        return *out != NULL;

    case TOKEN_ID:
        if (at(ctx, TOKEN_LPAREN))
            return parse_call(ctx, out, token);
        return add_named_node(ctx, out, NODE_VAR, token) != NULL;

    case TOKEN_LPAREN:
        if (!parse_comparison(ctx, out))
            return false;
        return take(ctx, TOKEN_RPAREN);

    case TOKEN_ADD:
        return parse_p(ctx, out);
    case TOKEN_SUB:
        return parse_minus(ctx, out);
    default:
        return false;
    }
}

bool parse_p(Parser* ctx, Node** out) {
    if (ctx->depth >= 256)
        return false;

    ++ctx->depth;
    bool ok = parse_operand(ctx, out);
    --ctx->depth;

    return ok;
}

bool parse_t(Parser* ctx, Node** out) {
    if (!parse_p(ctx, out))
        return false;

    while (at(ctx, TOKEN_MUL) || at(ctx, TOKEN_DIV)) {
        TokenType op = advance(ctx)->type;
        Node* node = add_op(out, op == TOKEN_MUL ? OP_MUL : OP_DIV);
        if (!node || !parse_p(ctx, &node->right))
            return false;
    }
    return true;
}

bool parse_e(Parser* ctx, Node** out) {
    if (!parse_t(ctx, out))
        return false;

    while (at(ctx, TOKEN_ADD) || at(ctx, TOKEN_SUB)) {
        TokenType op = advance(ctx)->type;
        Node* node = add_op(out, op == TOKEN_ADD ? OP_ADD : OP_SUB);
        if (!node || !parse_t(ctx, &node->right))
            return false;
    }
    return true;
}

bool parse_comparison(Parser* ctx, Node** out) {
    if (!parse_e(ctx, out))
        return false;

    OpType op = OP_UNKNOWN;
    if (take(ctx, TOKEN_LT))
        op = OP_LT;
    else if (take(ctx, TOKEN_GT))
        op = OP_GT;
    else if (take(ctx, TOKEN_EQ) || take(ctx, TOKEN_ASSIGN))
        op = OP_EQ;
    else
        return true;

    Node* node = add_op(out, op);
    return node && parse_e(ctx, &node->right);
}

bool parse_declaration(Parser* ctx, Node** out) {
    advance(ctx);

    Node* def = add_op(out, OP_ASSIGN);
    if (!def || !parse_identifier(ctx, &def->left, NODE_VAR))
        return false;

    if (take(ctx, TOKEN_ASSIGN))
        return parse_comparison(ctx, &def->right);

    return add_node(&def->right, NODE_NUM) != NULL;
}

bool parse_block(Parser* ctx, Node** tail) {
    if (++ctx->depth > 256)
        return false;

    newlines(ctx);
    if (!take(ctx, TOKEN_LBRACE)) // {
        return false;

    newlines(ctx);
    while (!at(ctx, TOKEN_RBRACE)) { // }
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

    if (!node || !take(ctx, TOKEN_LPAREN) || !parse_comparison(ctx, &node->left)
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

bool parse_io(Parser* ctx, Node** out) {
    OpType op = advance(ctx)->type == TOKEN_SCAN ? OP_SCAN : OP_PRINT;
    if (!take(ctx, TOKEN_LPAREN))
        return false;

    Node* node = add_op(out, op);
    if (!node)
        return false;

    if (op == OP_SCAN) {
        if (!parse_identifier(ctx, &node->left, NODE_VAR))
            return false;
    } else if (!parse_comparison(ctx, &node->left)) {
        return false;
    }
    return take(ctx, TOKEN_RPAREN);
}

bool parse_return(Parser* ctx, Node** out) {
    advance(ctx);

    Node* node = add_op(out, OP_RETURN);
    if (!node)
        return false;

    if (at(ctx, TOKEN_NEWLINE) || at(ctx, TOKEN_RBRACE) || at(ctx, TOKEN_EOF))
        return add_node(&node->left, NODE_NUM) != NULL;

    return parse_comparison(ctx, &node->left);
}

bool parse_assignment_or_call(Parser* ctx, Node** out) {
    const Token* id = advance(ctx);

    if (at(ctx, TOKEN_LPAREN))
        return parse_call(ctx, out, id);

    if (!take(ctx, TOKEN_ASSIGN))
        return false;

    Node* node = add_op(out, OP_ASSIGN);
    return node && add_named_node(ctx, &node->left, NODE_VAR, id)
        && parse_comparison(ctx, &node->right);
}

bool parse_statement(Parser* ctx, Node** out) {
    switch ((int)current(ctx)->type) {
    case TOKEN_LET:
        return parse_declaration(ctx, out);
    case TOKEN_IF:
    case TOKEN_WHILE:
        return parse_control(ctx, out);
    case TOKEN_SCAN:
    case TOKEN_PRINT:
        return parse_io(ctx, out);
    case TOKEN_RETURN:
        return parse_return(ctx, out);
    case TOKEN_ID:
        return parse_assignment_or_call(ctx, out);
    default:
        return false;
    }
}

bool parse_function(Parser* ctx, Node** out) {
    advance(ctx);

    const Token* id = current(ctx);
    if (!take(ctx, TOKEN_ID))
        return false;

    if (!take(ctx, TOKEN_LPAREN))
        return false;

    if (token_equals(id, MAIN_NAME) && take(ctx, TOKEN_RPAREN)) {
        Node* main_func = add_op(out, OP_MAIN);
        return main_func && tree_set_name(ctx->tree, main_func, id->text, id->length)
            && parse_block(ctx, &main_func->left);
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
