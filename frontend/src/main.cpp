#include "dump.h"
#include "parser.h"
#include "serialization.h"

#include <fcntl.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/stat.h>
#include <unistd.h>

char* read_source(const char* path, size_t* length) {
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

bool save(const char* path, const Tree* tree, bool (*write)(FILE*, const Tree*)) {
    FILE* out = fopen(path, "wb");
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

int main(int argc, char* argv[]) {
    const char* input = argc > 1 ? argv[1] : "input.txt";
    const char* output = argc > 2 ? argv[2] : "tree.txt";
    const char* dot = argc > 3 ? argv[3] : NULL;

    size_t length = 0;
    char* source = read_source(input, &length);
    if (!source) {
        fprintf(stderr, "Error reading %s\n", input);
        return 1;
    }

    TokenArray tokens = { 0 };
    LexerError error = tokenize(source, length, &tokens);
    if (error != LEX_OK) {
        fprintf(stderr, "Error: %s\n", lexer_error_text(error));
        free(source);
        return 1;
    }

    Tree tree = { 0 };
    bool ok = parse_program(&tokens, &tree);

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
