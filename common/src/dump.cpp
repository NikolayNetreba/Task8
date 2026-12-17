#include "dump.h"
#include "serialization.h"

#include <stdlib.h>

static void label(FILE* out, const Node* node, const Tree* tree) {
    if (node->type == NODE_OP) {
        fputs(OPERATIONS[node->code].name, out);
    } else if (node->type == NODE_FUNC) {
        fputs(FUNCTIONS[node->code].name, out);
    } else if (node->type == NODE_NUM) {
        fprintf(out, "%g", node->val);
    } else {
        fputs(NODE_NAMES[node->type], out);
        if (node->type == NODE_VAR || node->type == NODE_DEF || node->type == NODE_CALL)
            fprintf(out, " %s #%zu", tree->names[node->var_idx], node->var_idx);
    }
}

static const char* color(NodeType type) {
    if (type == NODE_NUM)
        return "#ccf6cf";
    if (type == NODE_VAR)
        return "#fff8d9";
    if (type == NODE_LIST)
        return "#f0f3f6";
    if (type == NODE_DEF || type == NODE_CALL)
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
        fprintf(out, "\", fillcolor=\"%s\"];\n", color(node->type));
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
