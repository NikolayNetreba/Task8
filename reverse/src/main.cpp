#include "reverse.h"
#include "serialization.h"

#include <stdio.h>
#include <stdlib.h>
#include <sys/stat.h>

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

    if (fclose(output) != 0)
        ok = false;

    tree_dtor(&tree);

    if (!ok) {
        fprintf(stderr, "Ошибка записи restored.txt\n");
        return EXIT_FAILURE;
    }

    return EXIT_SUCCESS;
}
