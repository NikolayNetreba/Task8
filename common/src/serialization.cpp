#include "serialization.h"

#include <ctype.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

// У nss- внутри списка параметров может остаться начало блока.
static bool valid_code(int code) {
    return (code >= OP_ROOT && code <= OP_ASSIGN) || code == OP_OPEN_BODY;
}

static bool is_name(NodeType type) {
    return type == NODE_VAR || type == NODE_DEF || type == NODE_CALL;
}

static bool write_node(FILE* out, const Tree* tree, const Node* node, size_t depth) {
    if (!node)
        return fputs("()", out) >= 0;
    if (depth > MAX_TREE_DEPTH)
        return false;

    // Формат nss-: две открывающие скобки, байт типа, значение, дети и одна закрывающая.
    fprintf(out, "((%c", node->type);
    if (is_name(node->type)) {
        if (node->var_idx >= tree->name_count)
            return false;
        fputs(tree->names[node->var_idx], out);
    } else if (node->type == NODE_NUM) {
        if (!isfinite(node->val))
            return false;
        fprintf(out, "%lf", node->val);
    } else {
        if ((node->type != NODE_OP && node->type != NODE_SENT) || !valid_code(node->code))
            return false;
        fprintf(out, "%d", node->code);
    }

    return write_node(out, tree, node->left, depth + 1)
        && write_node(out, tree, node->right, depth + 1)
        && fputc(')', out) != EOF;
}

bool write_tree(FILE* out, const Tree* tree) {
    return out && tree && write_node(out, tree, tree->root, 0) && !ferror(out);
}

static bool read_value(FILE* in, Tree* tree, Node* node) {
    if (node->type == NODE_OP || node->type == NODE_SENT) {
        if (fscanf(in, "%3d", &node->code) != 1)
            return false;
        if (node == tree->root && node->type == NODE_OP && node->code == -1)
            node->code = OP_ROOT;
        return valid_code(node->code);
    }

    // %m выделяет память, скобка остаётся в потоке для read_node.
    char* text = NULL;
    bool ok = false;
    if (node->type == NODE_NUM) {
        if (fscanf(in, "%m[-+0-9.eE]", &text) != 1)
            return false;

        // В glibc %lf принимает даже "1e" или "1e+".
        char last = text[strlen(text) - 1];
        char extra = 0;
        ok = (isdigit((unsigned char)last) || last == '.') && sscanf(text, "%lf%c", &node->val, &extra) == 1 && isfinite(node->val);
    } else {
        if (fscanf(in, "%m[A-Za-z0-9_]", &text) != 1)
            return false;
        if (!isdigit((unsigned char)text[0]))
            ok = tree_set_name(tree, node, text, strlen(text));
    }
    free(text);
    return ok;
}

static bool read_node(FILE* in, Tree* tree, Node** out, size_t depth) {
    if (fgetc(in) != '(')
        return false;
    int marker = fgetc(in);
    if (marker == ')')
        return true;
    if (marker != '(' || depth > MAX_TREE_DEPTH)
        return false;

    int type = fgetc(in);
    if (type < NODE_NUM || type > NODE_CALL)
        return false;

    Node* node = make_node((NodeType)type);
    if (!node)
        return false;
    *out = node;

    return read_value(in, tree, node)
        && read_node(in, tree, &node->left, depth + 1)
        && read_node(in, tree, &node->right, depth + 1)
        && fgetc(in) == ')';
}

bool read_tree(FILE* in, Tree* out) {
    Tree tree = { 0 };
    if (!in || !out || !read_node(in, &tree, &tree.root, 0) || fgetc(in) != EOF || ferror(in)) {
        tree_dtor(&tree);
        return false;
    }
    *out = tree;
    return true;
}
