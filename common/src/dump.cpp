#include "dump.h"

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

static void label(FILE* out, const Tree* tree, const Node* node) {
    if (node->type == NODE_NUM) {
        fprintf(out, "%g", node->val);
    } else if (node->type == NODE_OP || node->type == NODE_SENT) {
        const char* name = op_name(node->code);
        if (name)
            fputs(name, out);
        else
            fprintf(out, "OP %d", node->code);
    } else {
        const char* tag = "VAR";
        if (node->type == NODE_CALL)
            tag = "CALL";
        if (node->type == NODE_DEF)
            tag = "DEF";
        fprintf(out, "%s %s", tag, tree->names[node->var_idx].text);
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

static bool dump_node(FILE* out, const Tree* tree, const Node* node, size_t* count, size_t depth) {
    if (depth > MAX_TREE_DEPTH)
        return false;

    size_t id = ++(*count);
    fprintf(out, "  n%zu [label=\"", id);
    label(out, tree, node);
    fprintf(out, "\", fillcolor=\"%s\"];\n", color(node));

    if (node->left) {
        fprintf(out, "  n%zu -> n%zu [label=L];\n", id, *count + 1);
        if (!dump_node(out, tree, node->left, count, depth + 1))
            return false;
    }
    if (node->right) {
        fprintf(out, "  n%zu -> n%zu [label=R];\n", id, *count + 1);
        if (!dump_node(out, tree, node->right, count, depth + 1))
            return false;
    }
    return !ferror(out);
}

bool dump_dot(FILE* out, const Tree* tree) {
    if (!out || !tree || !tree->root)
        return false;

    fputs("digraph Tree {\n"
          "  node [shape=box, style=\"rounded,filled\", fontname=\"Helvetica\"];\n"
          "  edge [color=\"#718298\", fontsize=10];\n",
        out);

    size_t count = 0;
    if (!dump_node(out, tree, tree->root, &count, 0))
        return false;
    return fputs("}\n", out) >= 0;
}
