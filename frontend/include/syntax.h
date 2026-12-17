#pragma once

#include "lexer.h"

typedef struct {
    TokenType type;
    const char* text;
} Spelling;

static const Spelling KEYWORDS[] = {
    { TOKEN_LET, "let" },
    { TOKEN_FUNC, "func" },
    { TOKEN_WHILE, "while" },
    { TOKEN_IF, "if" },
    { TOKEN_ELSE, "else" },
    { TOKEN_RETURN, "return" },
    { TOKEN_PRINT, "print" },
    { TOKEN_SCAN, "scan" }
};

static const Spelling SYMBOLS[] = {
    { TOKEN_ASSIGN, "=" },
    { TOKEN_EQ, "==" },
    { TOKEN_LT, "<" },
    { TOKEN_GT, ">" },
    { TOKEN_ADD, "+" },
    { TOKEN_SUB, "-" },
    { TOKEN_MUL, "*" },
    { TOKEN_DIV, "/" },
    { TOKEN_DEG, "^" },
    { TOKEN_LPAREN, "(" },
    { TOKEN_RPAREN, ")" },
    { TOKEN_LBRACE, "{" },
    { TOKEN_RBRACE, "}" },
    { TOKEN_COMMA, "," }
};
