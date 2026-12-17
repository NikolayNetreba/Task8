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

static const char* op_name(int code) {
    switch (code) {
    case OP_ROOT:
        return "ROOT";
    case OP_ADD:
        return "+";
    case OP_SUB:
        return "-";
    case OP_MUL:
        return "*";
    case OP_DIV:
        return "/";
    case OP_GT:
        return ">";
    case OP_LT:
        return "<";
    case OP_EQ:
        return "==";
    case OP_ARGS:
        return "ARGS";
    case OP_LIST:
        return "LIST";
    case OP_MAIN:
        return "MAIN";
    case OP_RETURN:
        return "RETURN";
    case OP_FOR:
        return "FOR";
    case OP_WHILE:
        return "WHILE";
    case OP_IF:
        return "IF";
    case OP_ELSE:
        return "ELSE";
    case OP_SCAN:
        return "SCAN";
    case OP_PRINT:
        return "PRINT";
    case OP_ASSIGN:
        return "ASSIGN";
    default:
        return NULL;
    }
}

static void label(FILE* out, const Node* node, const Tree* tree) {
    if (node->type == NODE_OP || node->type == NODE_SENT) {
        int code = node->code;
        const char* name = op_name(code);
        if (name)
            fputs(name, out);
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
