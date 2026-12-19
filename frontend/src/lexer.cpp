#include "lexer.h"
#include "array.h"
#include "syntax.h"

#include <math.h>
#include <string.h>

typedef struct {
    const char* source;
    size_t size;
    size_t pos;
    TokenArray tokens;
} Lexer;

const char* lexer_error_text(LexerError error) {
    switch (error) {
    case LEX_OK:
        return "Ошибок нет";
    case LEX_NO_MEMORY:
        return "Не хватает памяти";
    case LEX_UNKNOWN_SYMBOL:
        return "Неизвестный символ";
    case LEX_EXPECTED_DIGIT:
        return "После точки нужна цифра";
    case LEX_INVALID_NUMBER:
        return "Неверный формат числа";
    case LEX_NUMBER_OVERFLOW:
        return "Слишком большое число";
    default:
        return "Неизвестная ошибка";
    }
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

LexerError add_token(Lexer* lex, TokenType type, size_t start, double value) {
    TokenArray* tokens = &lex->tokens;
    if (tokens->size == tokens->capacity) {
        Token* data = (Token*)array_grow(tokens->data, &tokens->capacity, sizeof(*data));
        if (!data)
            return LEX_NO_MEMORY;
        tokens->data = data;
    }

    Token token = { type, lex->source + start, lex->pos - start, value };
    if (type == TOKEN_ID) {
        for (size_t i = 0; i < ARRAY_SIZE(KEYWORDS); i++) {
            if (token_equals(&token, KEYWORDS[i].text)) {
                token.type = KEYWORDS[i].type;
                break;
            }
        }
    }
    tokens->data[tokens->size++] = token;
    return LEX_OK;
}

LexerError number(Lexer* lex) {
    const char* s = lex->source;
    size_t start = lex->pos;
    double val = 0;

    while (lex->pos < lex->size && is_digit(s[lex->pos])) {
        val = val * 10 + (s[lex->pos] - '0');
        lex->pos++;
    }

    if (!isfinite(val))
        return LEX_NUMBER_OVERFLOW;

    if (lex->pos < lex->size && s[lex->pos] == '.') {
        lex->pos++;
        if (lex->pos == lex->size || !is_digit(s[lex->pos]))
            return LEX_EXPECTED_DIGIT;

        double ten_deg = 10;
        while (lex->pos < lex->size && is_digit(s[lex->pos])) {
            int num = s[lex->pos] - '0';
            val += num / ten_deg;
            ten_deg *= 10;
            lex->pos++;
        }
    }

    if (lex->pos < lex->size && (is_letter(s[lex->pos]) || s[lex->pos] == '.'))
        return LEX_INVALID_NUMBER;

    return add_token(lex, TOKEN_NUMBER, start, val);
}

LexerError symbol(Lexer* lex) {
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

    if (!longest)
        return LEX_UNKNOWN_SYMBOL;

    lex->pos += longest;
    return add_token(lex, type, start, 0);
}

LexerError scan_tokens(Lexer* lex) {
    const char* s = lex->source;

    while (lex->pos < lex->size) {
        LexerError error = LEX_OK;
        char c = s[lex->pos];

        if (c == ' ' || c == '\t') {
            ++lex->pos;

        } else if (c == '\n') {
            size_t start = lex->pos++;
            error = add_token(lex, TOKEN_NEWLINE, start, 0);

        } else if (c == '#') {
            while (lex->pos < lex->size && s[lex->pos] != '\n')
                ++lex->pos;

        } else if (is_digit(c)) {
            error = number(lex);

        } else if (is_letter(c)) {
            size_t start = lex->pos++;
            while (lex->pos < lex->size && (is_letter(s[lex->pos]) || is_digit(s[lex->pos]))) {
                ++lex->pos;
            }
            error = add_token(lex, TOKEN_ID, start, 0);
        } else {
            error = symbol(lex);
        }

        if (error != LEX_OK)
            return error;
    }
    return add_token(lex, TOKEN_EOF, lex->pos, 0);
}

LexerError tokenize(const char* source, size_t length, TokenArray* out) {
    Lexer lex = { .source = source, .size = length };
    LexerError error = scan_tokens(&lex);
    if (error != LEX_OK) {
        tokens_dtor(&lex.tokens);
        return error;
    }

    *out = lex.tokens;
    return LEX_OK;
}
