#include "backend.h"
#include "fold_constants.h"
#include "serialization.h"

#include <stdio.h>
#include <stdlib.h>

int main(void) {
    Tree tree = { 0 };

    FILE* input = fopen("tree.txt", "rb");
    if (input == NULL) {
        perror("tree.txt");
        return EXIT_FAILURE;
    }

    bool ok = read_tree(input, &tree);
    fclose(input);

    if (!ok) {
        fprintf(stderr, "Не удалось прочитать tree.txt\n");
        return EXIT_FAILURE;
    }

    fold_constants(&tree.root);

    FILE* output = fopen("asm.txt", "w");
    if (output == NULL) {
        perror("asm.txt");
        tree_dtor(&tree);
        return EXIT_FAILURE;
    }

    ok = generate_asm(output, &tree);

    if (fclose(output) != 0)
        ok = false;

    tree_dtor(&tree);
    if (!ok) {
        fprintf(stderr, "Не удалось сгенерировать asm.txt\n");
        remove("asm.txt");
        return EXIT_FAILURE;
    }

    return 0;
}
