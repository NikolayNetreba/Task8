#pragma once

#include <stdio.h>
#include <stdlib.h>

typedef enum {
    TOKEN_NUMBER,
    TOKEN_ID,

    TOKEN_ADD,
    TOKEN_SUB,
    TOKEN_MUL,
    TOKEN_DIV,
    TOKEN_DEG,

    TOKEN_ASSIGN,

    TOKEN_LPAREN,
    TOKEN_RPAREN,
    TOKEN_SEMICOLON,

    TOKEN_LET,
    TOKEN_PRINT,

    TOKEN_EOF,
    TOKEN_ERROR
} TokenType;

typedef struct {
    TokenType type;

    double value;

    const char* text;
    size_t length;

    size_t line;
    size_t column;
} Token;

typedef struct {
    Token* data;

    size_t size;
    size_t capacity;
} TokenArray;
