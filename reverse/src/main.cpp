#include "reverse.h"
#include "serialization.h"

#include <stdio.h>
#include <stdlib.h>

int main(int argc, char* argv[]) {
    const char* path = argc > 1 ? argv[1] : "tree.txt";
    FILE* input = fopen(path, "r");
    if (input == NULL) {
        perror(path);
        return EXIT_FAILURE;
    }

    Tree tree = { };
    bool ok = read_tree(input, &tree);
    fclose(input);
    if (!ok) {
        fprintf(stderr, "Не удалось прочитать дерево из %s\n", path);
        return EXIT_FAILURE;
    }

    FILE* output = fopen("restored.txt", "w");
    if (output == NULL) {
        perror("restored.txt");
        tree_dtor(&tree);
        return EXIT_FAILURE;
    }

    ok = write_source(output, &tree);
    bool io_error = ferror(output);
    if (fclose(output) != 0)
        io_error = true;

    tree_dtor(&tree);

    if (io_error) {
        fprintf(stderr, "Ошибка записи restored.txt\n");
        return EXIT_FAILURE;
    }
    if (!ok) {
        fprintf(stderr, "Не удалось восстановить программу из %s\n", path);
        return EXIT_FAILURE;
    }

    return EXIT_SUCCESS;
}
