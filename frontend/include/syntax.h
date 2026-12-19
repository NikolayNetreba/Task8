#pragma once

#include "lexer.h"

typedef struct {
    TokenType type;
    const char* text;
} Spelling;

static const Spelling KEYWORDS[] = {
    { TOKEN_LET, "ovchose_say" },
    { TOKEN_FUNC, "start_laba" },
    { TOKEN_WHILE, "no_slip_while" },
    { TOKEN_IF, "ded_approve" },
    { TOKEN_ELSE, "na_dopsu" },
    { TOKEN_RETURN, "sday_labu" },
    { TOKEN_PRINT, "pokazhi_dedu" },
    { TOKEN_SCAN, "lovi_signal" },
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
    { TOKEN_LPAREN, "(" },
    { TOKEN_RPAREN, ")" },
    { TOKEN_LBRACE, "{" },
    { TOKEN_RBRACE, "}" },
    { TOKEN_COMMA, "," }
};
