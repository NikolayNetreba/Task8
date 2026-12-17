#include "backend.h"
#include "fold_constants.h"
#include "serialization.h"

#include <stdio.h>
#include <stdlib.h>

int main(void) {
    Tree tree = { 0 };

    FILE* input = fopen("tree.txt", "rb");
    if (input == NULL)
        return EXIT_FAILURE;

    bool ok = read_tree(input, &tree);
    fclose(input);

    if (!ok)
        return EXIT_FAILURE;

    fold_constants(&tree.root);

    FILE* output = fopen("asm.txt", "w");
    if (output == NULL) {
        tree_dtor(&tree);
        return EXIT_FAILURE;
    }

    ok = generate_asm(output, &tree);

    if (fclose(output) != 0)
        ok = false;

    tree_dtor(&tree);
    if (!ok)
        return EXIT_FAILURE;

    return 0;
}
