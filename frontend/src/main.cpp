#include "dump.h"
#include "parser.h"
#include "serialization.h"

#include <fcntl.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

static void print_error(const char* path, const char* text, const Diagnostic* error) {
    fprintf(stderr, "%s:%zu:%zu: %s\n", path, error->line, error->column, error->message);
    const char* start = text;
    for (size_t line = 1; line < error->line; ++line) {
        start += strcspn(start, "\n");
        if (!*start)
            return;
        ++start;
    }
    size_t length = strcspn(start, "\n");
    fwrite(start, 1, length, stderr);
    fputc('\n', stderr);
    for (size_t i = 0; i + 1 < error->column && i < length; i++)
        fputc(start[i] == '\t' ? '\t' : ' ', stderr);
    fputs("^\n", stderr);
}

static char* read_source(const char* path, size_t* length) {
    int fd = open(path, O_RDONLY);
    if (fd < 0)
        return NULL;

    struct stat info;
    if (fstat(fd, &info) < 0 || !S_ISREG(info.st_mode) || info.st_size < 0 || (uintmax_t)info.st_size >= SIZE_MAX) {
        close(fd);
        return NULL;
    }

    size_t size = (size_t)info.st_size;
    char* data = (char*)calloc(size + 1, sizeof(*data));
    if (!data) {
        close(fd);
        return NULL;
    }

    ssize_t bytes = read(fd, data, size);
    close(fd);
    if (bytes != info.st_size) {
        free(data);
        return NULL;
    }

    *length = size;
    return data;
}

static bool save(const char* path, const Tree* tree, bool (*write)(FILE*, const Tree*)) {
    FILE* out = fopen(path, "w");
    if (!out) {
        perror(path);
        return false;
    }
    bool ok = write(out, tree);
    if (fclose(out) != 0) {
        ok = false;
    }
    if (!ok) {
        fprintf(stderr, "Ошибка записи %s\n", path);
    }
    return ok;
}

static void print_tokens(const TokenArray* tokens) {
    for (size_t i = 0; i < tokens->size; i++) {
        const Token* token = &tokens->data[i];
        printf("%zu:%zu\t%s", token->line, token->column, token_name(token->type));
        if (token->type == TOKEN_NUMBER || token->type == TOKEN_ID) {
            putchar('\t');
            fwrite(token->text, 1, token->length, stdout);
        }
        putchar('\n');
    }
}

int main(int argc, char* argv[]) {
    const char* input = argc > 1 ? argv[1] : "input.txt";
    const char* output = argc > 2 ? argv[2] : "tree.txt";
    const char* dot = argc > 3 ? argv[3] : NULL;

    size_t length = 0;
    char* source = read_source(input, &length);
    if (!source) {
        fprintf(stderr, "Не удалось прочитать %s\n", input);
        return 1;
    }

    TokenArray tokens = { 0 };
    Tree tree = { 0 };
    Diagnostic error = { 0 };
    bool ok = tokenize(source, length, &tokens, &error);
    if (ok && dot) {
        print_tokens(&tokens);
    }
    if (ok) {
        ok = parse_program(&tokens, &tree, &error);
    }
    if (!ok) {
        print_error(input, source, &error);
    }
    tokens_dtor(&tokens);
    free(source);

    if (ok && dot) {
        ok = save(dot, &tree, dump_dot);
    }
    if (ok) {
        ok = save(output, &tree, write_tree);
    }
    tree_dtor(&tree);
    return ok ? 0 : 1;
}
