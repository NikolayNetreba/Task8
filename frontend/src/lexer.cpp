#include "lexer.h"
#include "array.h"
#include "syntax.h"

#include <float.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

typedef struct {
    const char* source;
    size_t size;
    size_t pos;
    size_t line;
    size_t line_start;
    TokenArray tokens;
    Diagnostic* error;
} Lexer;

bool report_error(Diagnostic* error, size_t line, size_t column, const char* format, ...) {
    error->line = line;
    error->column = column;
    va_list args;
    va_start(args, format);
    vsnprintf(error->message, sizeof(error->message), format, args);
    va_end(args);
    return false;
}

const char* token_name(TokenType type) {
    for (size_t i = 0; i < ARRAY_SIZE(KEYWORDS); i++)
        if (KEYWORDS[i].type == type)
            return KEYWORDS[i].text;
    for (size_t i = 0; i < ARRAY_SIZE(SYMBOLS); i++)
        if (SYMBOLS[i].type == type)
            return SYMBOLS[i].text;
    if (type == TOKEN_NUMBER)
        return "NUMBER";
    if (type == TOKEN_ID)
        return "ID";
    if (type == TOKEN_NEWLINE)
        return "NEWLINE";
    return "EOF";
}

bool token_equals(const Token* token, const char* word) {
    return token->length == strlen(word) && memcmp(token->text, word, token->length) == 0;
}

void tokens_dtor(TokenArray* tokens) {
    free(tokens->data);
    *tokens = (TokenArray) { 0 };
}

bool is_digit(char c) {
    return '0' <= c && c <= '9';
}

bool is_letter(char c) {
    return ('a' <= c && c <= 'z') || ('A' <= c && c <= 'Z') || c == '_';
}

static bool fail(Lexer* lex, size_t pos, const char* message) {
    return report_error(lex->error, lex->line, pos - lex->line_start + 1, "%s", message);
}

bool add_token(Lexer* lex, TokenType type, size_t start, double value) {
    TokenArray* tokens = &lex->tokens;
    if (tokens->size == tokens->capacity) {
        Token* data = (Token*)array_grow(tokens->data, &tokens->capacity, sizeof(*data));
        if (!data)
            return fail(lex, start, "allocation error");
        tokens->data = data;
    }

    Token token = { type, lex->source + start, lex->pos - start,
        lex->line, start - lex->line_start + 1, value };
    if (type == TOKEN_ID) {
        for (size_t i = 0; i < ARRAY_SIZE(KEYWORDS); i++) {
            if (token_equals(&token, KEYWORDS[i].text)) {
                token.type = KEYWORDS[i].type;
                break;
            }
        }
    }
    tokens->data[tokens->size++] = token;
    return true;
}

bool newline(Lexer* lex) {
    size_t start = lex->pos++;
    if (!add_token(lex, TOKEN_NEWLINE, start, 0))
        return false;
    ++lex->line;
    lex->line_start = lex->pos;
    return true;
}

bool number(Lexer* lex) {
    const char* s = lex->source;
    size_t start = lex->pos;
    double val = 0;

    while (is_digit(s[lex->pos])) {
        val = val * 10 + (s[lex->pos] - '0');
        lex->pos++;
    }

    if (s[lex->pos] == '.') {
        lex->pos++;
        if (!is_digit(s[lex->pos]))
            return fail(lex, lex->pos, "a digit was expected");

        double ten_deg = 10;
        while (is_digit(s[lex->pos])) {
            int num = s[lex->pos] - '0';
            val += num / ten_deg;
            ten_deg *= 10;
            lex->pos++;
        }
    }

    if (is_letter(s[lex->pos]) || s[lex->pos] == '.')
        return fail(lex, lex->pos, "incorrect number format");

    return add_token(lex, TOKEN_NUMBER, start, val);
}

bool symbol(Lexer* lex) {
    size_t start = lex->pos;
    size_t longest = 0;
    TokenType type = TOKEN_EOF;
    for (size_t i = 0; i < ARRAY_SIZE(SYMBOLS); i++) {
        size_t length = strlen(SYMBOLS[i].text);
        if (length > longest && length <= lex->size - start && memcmp(lex->source + start, SYMBOLS[i].text, length) == 0) {
            longest = length;
            type = SYMBOLS[i].type;
        }
    }
    if (!longest) {
        return fail(lex, start, "invalid character");
    }
    lex->pos += longest;
    return add_token(lex, type, start, 0);
}

bool scan_tokens(Lexer* lex) {
    const char* s = lex->source;
    while (lex->pos < lex->size) {
        char c = s[lex->pos];
        if (c == ' ' || c == '\t') {
            ++lex->pos;
        } else if (c == '\n') {
            if (!newline(lex))
                return false;
        } else if (c == '#') {
            while (lex->pos < lex->size && s[lex->pos] != '\n')
                ++lex->pos;
        } else if (is_digit(c)) {
            if (!number(lex))
                return false;
        } else if (is_letter(c)) {
            size_t start = lex->pos++;
            while (is_letter(s[lex->pos]) || is_digit(s[lex->pos])) {
                ++lex->pos;
            }
            if (!add_token(lex, TOKEN_ID, start, 0))
                return false;
        } else if (!symbol(lex)) {
            return false;
        }
    }
    return add_token(lex, TOKEN_EOF, lex->pos, 0);
}

bool tokenize(const char* source, size_t length, TokenArray* out, Diagnostic* error) {
    Lexer lex = { .source = source, .size = length, .line = 1, .error = error };
    if (!scan_tokens(&lex)) {
        tokens_dtor(&lex.tokens);
        return false;
    }
    *out = lex.tokens;
    return true;
}
