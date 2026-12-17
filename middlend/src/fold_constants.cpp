#include "fold_constants.h"
#include "config.h"

#include <math.h>

static bool to_fixed(double value, int64_t* out) {
    double scaled = round(value * (double)accuracy);
    if (!isfinite(scaled) || scaled < INT32_MIN || scaled > INT32_MAX)
        return false;

    *out = (int64_t)scaled;
    return true;
}

// Те же операции в тысячных, что и в процессоре.
bool eval_op(int op, double a, double b, double* out) {
    int64_t x = 0, y = 0;
    if (!to_fixed(a, &x) || !to_fixed(b, &y))
        return false;

    int64_t result = 0;
    switch (op) {
    case OP_ADD:
        result = x + y;
        break;
    case OP_SUB:
        result = x - y;
        break;
    case OP_MUL:
        result = x * y / accuracy;
        break;
    case OP_DIV:
        if (y == 0)
            return false;
        result = x * accuracy / y;
        break;
    default:
        return false;
    }

    if (result < INT32_MIN || result > INT32_MAX)
        return false;
    *out = (double)result / (double)accuracy;
    return true;
}

static bool is_num(const Node* node, int value) {
    int64_t scaled = 0;
    return node->type == NODE_NUM && to_fixed(node->val, &scaled) && scaled == value * accuracy;
}

bool fold_constants(Node** root) {
    if (!root || !*root)
        return false;

    Node* node = *root;
    bool changed = fold_constants(&node->left);
    changed |= fold_constants(&node->right);

    Node* left = node->left;
    Node* right = node->right;
    if (node->type != NODE_OP || !left || !right)
        return changed;

    int op = node->code;
    if (op == OP_SUB && is_num(left, 0) && right->type == NODE_NUM) {
        // Парсер записывает -число как 0 - число. Знак нужен до проверки диапазона.
        right->val = -right->val;
        *root = right;
        node->right = NULL;
    } else if (left->type == NODE_NUM && right->type == NODE_NUM) {
        double value = 0;
        if (!eval_op(op, left->val, right->val, &value))
            return changed;
        Node* num = make_num(value);
        if (!num)
            return changed;
        *root = num;
    } else if ((op == OP_ADD || op == OP_SUB) && is_num(right, 0)) {
        *root = left;
        node->left = NULL;
    } else if ((op == OP_MUL || op == OP_DIV) && is_num(right, 1)) {
        *root = left;
        node->left = NULL;
    } else if ((op == OP_ADD && is_num(left, 0)) || (op == OP_MUL && is_num(left, 1))) {
        *root = right;
        node->right = NULL;
    } else {
        return changed;
    }

    node_dtor(node);
    return true;
}
