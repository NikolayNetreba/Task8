#pragma once

#include <stdbool.h>
#include <stddef.h>

typedef enum {
    LEX_OK = 0,
    LEX_NO_MEMORY,
    LEX_UNKNOWN_SYMBOL,
    LEX_EXPECTED_DIGIT,
    LEX_INVALID_NUMBER,
    LEX_NUMBER_OVERFLOW
} LexerError;

typedef enum {
    TOKEN_NUMBER,
    TOKEN_ID,

    TOKEN_ADD,
    TOKEN_SUB,
    TOKEN_MUL,
    TOKEN_DIV,

    TOKEN_ASSIGN,
    TOKEN_EQ,
    TOKEN_GT,
    TOKEN_LT,

    TOKEN_LPAREN,
    TOKEN_RPAREN,
    TOKEN_LBRACE,
    TOKEN_RBRACE,
    TOKEN_COMMA,

    TOKEN_LET,
    TOKEN_FUNC,
    TOKEN_WHILE,
    TOKEN_IF,
    TOKEN_ELSE,
    TOKEN_RETURN,

    TOKEN_PRINT,
    TOKEN_SCAN,

    TOKEN_NEWLINE,
    TOKEN_EOF
} TokenType;

typedef struct {
    TokenType type;
    const char* text;
    size_t length;
    double value;
} Token;

typedef struct {
    Token* data;
    size_t size;
    size_t capacity;
} TokenArray;

LexerError tokenize(const char* source, size_t length, TokenArray* out);
const char* lexer_error_text(LexerError error);
void tokens_dtor(TokenArray* tokens);
const char* token_name(TokenType type);
bool token_equals(const Token* token, const char* word);
