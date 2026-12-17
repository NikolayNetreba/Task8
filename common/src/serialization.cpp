#include "serialization.h"
#include "array.h"

#include <ctype.h>
#include <float.h>
#include <math.h>

const size_t MAX_TREE_DEPTH = 12000;

bool is_name(NodeType type) {
    return type == NODE_VAR || type == NODE_DEF || type == NODE_CALL;
}

bool write_number(FILE* out, double val) {
    // nss- печатает %lf. Сохраняем больше знаков, если шести недостаточно.
    char text[DBL_MAX_10_EXP + 16];
    int length = snprintf(text, sizeof(text), "%f", val);
    if (length < 0)
        return false;
    if ((size_t)length < sizeof(text) && strtod(text, NULL) == val)
        return fputs(text, out) >= 0;
    return fprintf(out, "%.*g", DBL_DECIMAL_DIG, val) > 0;
}

bool write_value(FILE* out, const Tree* tree, const Node* node) {
    if (is_name(node->type))
        return node->var_idx < tree->name_count && fputs(tree->names[node->var_idx], out) >= 0;
    if (node->type == NODE_NUM)
        return isfinite(node->val) && write_number(out, node->val);
    if (node->type == NODE_OP || node->type == NODE_SENT)
        return node->code >= OP_ROOT && node->code < OP_COUNT && fprintf(out, "%d", node->code) > 0;
    return false;
}

// cross/write.cpp открывает скобку дважды, но закрывает только один раз.
// Тип — один байт со значением 1..6. В файле нет разделителей и конечного LF.
bool write_node(FILE* out, const Tree* tree, const Node* node, size_t depth) {
    if (!node)
        return fputs("()", out) >= 0;
    if (depth > MAX_TREE_DEPTH || fprintf(out, "((%c", node->type) < 0)
        return false;

    return write_value(out, tree, node)
        && write_node(out, tree, node->left, depth + 1)
        && write_node(out, tree, node->right, depth + 1)
        && fputc(')', out) != EOF;
}

bool write_tree(FILE* out, const Tree* tree) {
    return out && tree && write_node(out, tree, tree->root, 0) && !ferror(out);
}

bool parse_value(Tree* tree, Node* node, const char* text, size_t length) {
    if (is_name(node->type)) {
        if (!isalpha((unsigned char)text[0]) && text[0] != '_')
            return false;
        for (size_t i = 1; i < length; i++) {
            if (!isalnum((unsigned char)text[i]) && text[i] != '_')
                return false;
        }
        return tree_set_name(tree, node, text, length);
    }

    char* end = NULL;
    if (node->type == NODE_NUM) {
        node->val = strtod(text, &end);
        return end == text + length && isfinite(node->val);
    }

    long code = strtol(text, &end, 10);
    if (end != text + length || code < OP_ROOT || code >= OP_COUNT)
        return false;
    node->code = (int)code;
    return true;
}

bool read_value(FILE* in, Tree* tree, Node* node) {
    char* text = NULL;
    size_t size = 0, capacity = 0;
    int c = fgetc(in);
    while (c != '(' && c != ')' && c != EOF && c != '\0') {
        if (size + 1 >= capacity) {
            char* next = (char*)array_grow(text, &capacity, sizeof(*text));
            if (!next) {
                free(text);
                return false;
            }
            text = next;
        }
        text[size++] = (char)c;
        c = fgetc(in);
    }

    bool ok = false;
    if (size && c == '(' && ungetc(c, in) != EOF) {
        text[size] = '\0';
        ok = parse_value(tree, node, text, size);
    }
    free(text);
    return ok;
}

bool read_node(FILE* in, Tree* tree, Node** out, size_t depth) {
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
