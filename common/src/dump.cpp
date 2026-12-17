#include "dump.h"
#include "array.h"

#include <stdlib.h>

typedef struct {
    const Node* node;
    size_t left;
    size_t right;
} IndexedNode;

static IndexedNode* index_tree(const Node* root, size_t* count) {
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

static const char* const OP_NAMES[OP_COUNT] = {
    [OP_ADD] = "+", [OP_SUB] = "-", [OP_MUL] = "*", [OP_DIV] = "/", [OP_GT] = ">", [OP_LT] = "<", [OP_EQ] = "==", [OP_POW] = "^", [OP_ARGS] = "ARGS", [OP_LIST] = "LIST", [OP_MAIN] = "MAIN", [OP_RETURN] = "RETURN", [OP_FOR] = "FOR", [OP_WHILE] = "WHILE", [OP_IF] = "IF", [OP_ELSE] = "ELSE", [OP_LN] = "ln", [OP_SIN] = "sin", [OP_COS] = "cos", [OP_TAN] = "tan", [OP_SCAN] = "SCAN", [OP_PRINT] = "PRINT", [OP_ASSIGN] = "ASSIGN"
};

static void label(FILE* out, const Node* node, const Tree* tree) {
    if (node->type == NODE_OP || node->type == NODE_SENT) {
        int code = node->code;
        if (code == OP_ROOT)
            fputs("ROOT", out);
        else if (code >= 0 && code < OP_COUNT && OP_NAMES[code])
            fputs(OP_NAMES[code], out);
        else
            fprintf(out, "OP %d", code);
    } else if (node->type == NODE_NUM) {
        fprintf(out, "%g", node->val);
    } else {
        const char* tag = node->type == NODE_VAR ? "VAR" : node->type == NODE_CALL ? "CALL"
                                                                                   : "DEF";
        fprintf(out, "%s %s", tag, tree->names[node->var_idx]);
    }
}

static const char* color(const Node* node) {
    if (node->type == NODE_NUM)
        return "#ccf6cf";
    if (node->type == NODE_VAR)
        return "#fff8d9";
    if (node->type == NODE_OP && node->code == OP_LIST)
        return "#f0f3f6";
    if (node->type == NODE_DEF || node->type == NODE_CALL)
        return "#e6defb";
    return "#d9efff";
}

bool dump_dot(FILE* out, const Tree* tree) {
    size_t count = 0;
    IndexedNode* rows = index_tree(tree->root, &count);
    if (!rows)
        return false;

    fputs("digraph Tree {\n"
          "  node [shape=box, style=\"rounded,filled\", fontname=\"Helvetica\"];\n"
          "  edge [color=\"#718298\", fontsize=10];\n",
        out);
    for (size_t i = 1; i <= count; i++) {
        const Node* node = rows[i].node;
        fprintf(out, "  n%zu [label=\"", i);
        label(out, node, tree);
        fprintf(out, "\", fillcolor=\"%s\"];\n", color(node));
        if (rows[i].left) {
            fprintf(out, "  n%zu -> n%zu [label=L];\n", i, rows[i].left);
        }
        if (rows[i].right) {
            fprintf(out, "  n%zu -> n%zu [label=R];\n", i, rows[i].right);
        }
    }
    fputs("}\n", out);
    free(rows);
    return !ferror(out);
}
