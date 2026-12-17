#include "serialization.h"
#include "array.h"

#include <ctype.h>
#include <float.h>
#include <math.h>
#include <string.h>

IndexedNode* index_tree(const Node* root, size_t* count) {
    if (root == NULL)
        return NULL;
    size_t capacity = 16;
    IndexedNode* rows = (IndexedNode*)calloc(capacity, sizeof(*rows));
    if (rows == NULL)
        return NULL;
    size_t last = 1;
    rows[1].node = root;
    for (size_t i = 1; i <= last; i++) {
        if (capacity - last <= 2) {
            IndexedNode* next = (IndexedNode*)array_grow(rows, &capacity, sizeof(*rows));
            if (next == NULL) {
                free(rows);
                return NULL;
            }
            rows = next;
        }
        const Node* node = rows[i].node;
        if (node->left) {
            rows[i].left = ++last;
            rows[last] = (IndexedNode) { .node = node->left };
        }
        if (node->right) {
            rows[i].right = ++last;
            rows[last] = (IndexedNode) { .node = node->right };
        }
    }
    *count = last;
    return rows;
}

static bool named(NodeType type) {
    return type == NODE_VAR || type == NODE_CALL || type == NODE_DEF;
}

bool write_tree(FILE* out, const Tree* tree) {
    size_t count = 0;
    IndexedNode* rows = index_tree(tree->root, &count);
    if (rows == NULL)
        return false;

    fprintf(out, "TASK8 1\nNAMES %zu\n", tree->name_count);
    for (size_t i = 0; i < tree->name_count; i++)
        fprintf(out, "%s\n", tree->names[i]);
    fprintf(out, "NODES %zu\n", count);

    for (size_t i = 1; i <= count; i++) {
        const Node* node = rows[i].node;
        fprintf(out, "%zu %s ", i, NODE_NAMES[node->type]);
        if (named(node->type)) {
            fprintf(out, "%zu", node->var_idx);
        } else if (node->type == NODE_NUM) {
            fprintf(out, "%.*g", DBL_DECIMAL_DIG, node->val);
        } else if (node->type == NODE_OP) {
            fputs(OPERATIONS[node->code].name, out);
        } else if (node->type == NODE_FUNC) {
            fputs(FUNCTIONS[node->code].name, out);
        } else {
            fputc('-', out);
        }
        fprintf(out, " %zu %zu %zu %zu\n", node->line, node->column, rows[i].left, rows[i].right);
    }
    free(rows);
    return !ferror(out);
}

static bool read_name(FILE* in, Tree* tree) {
    size_t size = 0, capacity = 0;
    char* word = NULL;
    int c = fgetc(in);
    while (isspace(c)) {
        c = fgetc(in);
    }
    while (isalpha(c) || c == '_' || (size && isdigit(c))) {
        if (size == capacity) {
            char* next = (char*)array_grow(word, &capacity, sizeof(*word));
            if (next == NULL) {
                free(word);
                return false;
            }
            word = next;
        }
        word[size++] = (char)c;
        c = fgetc(in);
    }
    bool ok = size && isspace(c) && tree_add_name(tree, word, size);
    free(word);
    return ok;
}

static bool read_value(FILE* in, Node* node, size_t name_count) {
    if (named(node->type))
        return fscanf(in, "%zu", &node->var_idx) == 1 && node->var_idx < name_count;
    if (node->type == NODE_NUM)
        return fscanf(in, "%lf", &node->val) == 1 && isfinite(node->val);

    char tag[32];
    if (fscanf(in, "%31s", tag) != 1)
        return false;
    if (node->type == NODE_OP) {
        for (size_t i = 0; i < ARRAY_SIZE(OPERATIONS); i++) {
            if (strcmp(tag, OPERATIONS[i].name) == 0) {
                node->code = (int)i;
                return true;
            }
        }
        return false;
    }
    if (node->type == NODE_FUNC) {
        for (size_t i = 0; i < ARRAY_SIZE(FUNCTIONS); i++) {
            if (strcmp(tag, FUNCTIONS[i].name) == 0) {
                node->code = (int)i;
                return true;
            }
        }
        return false;
    }
    return strcmp(tag, "-") == 0;
}

static bool read_nodes(FILE* in, Tree* tree, size_t count, Node*** slots) {
    // Очередь адресов будущих узлов исключает циклы и повторные ссылки.
    size_t last = 1;
    slots[1] = &tree->root;
    for (size_t i = 1; i <= count; i++) {
        size_t id = 0, left = 0, right = 0;
        char tag[32];
        if (i > last || fscanf(in, "%zu %31s", &id, tag) != 2 || id != i)
            return false;

        size_t type = 0;
        while (type < ARRAY_SIZE(NODE_NAMES) && strcmp(tag, NODE_NAMES[type]) != 0) {
            ++type;
        }
        if (type == ARRAY_SIZE(NODE_NAMES))
            return false;

        Node* node = make_node((NodeType)type);
        if (node == NULL)
            return false;
        *slots[i] = node;
        if (!read_value(in, node, tree->name_count))
            return false;
        if (fscanf(in, "%zu %zu %zu %zu", &node->line, &node->column, &left, &right) != 4)
            return false;

        if (left) {
            if (left != last + 1 || left > count)
                return false;
            slots[++last] = &node->left;
        }
        if (right) {
            if (right != last + 1 || right > count)
                return false;
            slots[++last] = &node->right;
        }
    }
    int c;
    do {
        c = fgetc(in);
    } while (isspace(c));
    return c == EOF && !ferror(in);
}

static bool read_tree_data(FILE* in, Tree* tree) {
    size_t version = 0;
    size_t name_count = 0;
    size_t node_count = 0;

    if (fscanf(in, " TASK8 %zu NAMES %zu", &version, &name_count) != 2 || version != 1) {
        return false;
    }

    for (size_t i = 0; i < name_count; i++) {
        if (!read_name(in, tree)) {
            return false;
        }
    }

    if (fscanf(in, " NODES %zu", &node_count) != 1 || node_count == 0) {
        return false;
    }

    if (node_count >= SIZE_MAX / sizeof(Node**)) {
        return false;
    }

    Node*** slots = (Node***)calloc(node_count + 1, sizeof(*slots));
    if (slots == NULL) {
        return false;
    }

    bool ok = read_nodes(in, tree, node_count, slots);
    free(slots);

    return ok;
}

bool read_tree(FILE* in, Tree* out) {
    Tree tree = { 0 };

    if (!read_tree_data(in, &tree)) {
        tree_dtor(&tree);
        return false;
    }

    *out = tree;
    return true;
}
