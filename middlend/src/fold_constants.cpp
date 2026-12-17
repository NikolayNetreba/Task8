#include "fold_constants.h"
#include "array.h"

bool is_num(const Node* node, double val) {
    return node != NULL && node->type == NODE_NUM && node->val == val;
}

bool is_any_num(const Node* node) {
    return node != NULL && node->type == NODE_NUM;
}

void replace_node(Node** node_ptr, Node* new_node) {
    assert(node_ptr);
    assert(new_node);

    node_dtor(*node_ptr);
    *node_ptr = new_node;
}

void keep_only_child(Node** node_ptr, Node* keep_child) {
    assert(node_ptr);
    assert(keep_child);

    Node* node = *node_ptr;
    if (node->left == keep_child) {
        node->left = NULL;
    } else if (node->right == keep_child) {
        node->right = NULL;
    }

    node_dtor(node);
    *node_ptr = keep_child;
}

bool eval_op(int op, double a, double b, double* out) {
    assert(out);

    switch (op) {
    case OP_ADD:
        *out = a + b;
        return true;
    case OP_SUB:
        *out = a - b;
        return true;
    case OP_MUL:
        *out = a * b;
        return true;
    case OP_DIV:
        if (b == 0.0) {
            return false;
        }
        *out = a / b;
        return true;
    case OP_POW:
        *out = pow(a, b);
        return true;
    default:
        return false;
    }
}

bool is_int(double x, double* out_res) {
    if (!isfinite(x))
        return false;

    double nearest = round(x);
    double eps = 1e-12;

    if (fabs(x - nearest) <= eps) {
        *out_res = nearest + 0.0;
        return true;
    }

    return false;
}

bool eval_func_const(int func_code, double arg, bool has_second_arg, double arg2, double* out) {
    assert(out);

    double res = 0.0;

    switch (func_code) {
    case FUNC_SIN:
        res = sin(arg);
        break;
    case FUNC_COS:
        res = cos(arg);
        break;
    case FUNC_TAN:
        res = tan(arg);
        break;
    case FUNC_COT: {
        double t = tan(arg);
        if (t == 0.0)
            return false;
        res = 1.0 / t;
        break;
    }
    case FUNC_ASIN:
        if (fabs(arg) > 1.0)
            return false;
        res = asin(arg);
        break;
    case FUNC_ACOS:
        if (fabs(arg) > 1.0)
            return false;
        res = acos(arg);
        break;
    case FUNC_ATAN:
        res = atan(arg);
        break;
    case FUNC_ACOT:
        res = acos(0.0) - atan(arg);
        break;

    case FUNC_SH:
        res = sinh(arg);
        break;
    case FUNC_CH:
        res = cosh(arg);
        break;
    case FUNC_TH:
        res = tanh(arg);
        break;
    case FUNC_CTH: {
        double th = tanh(arg);
        if (th == 0.0)
            return false;
        res = 1.0 / th;
        break;
    }
    case FUNC_ASH:
        res = asinh(arg);
        break;
    case FUNC_ACH:
        if (arg < 1.0)
            return false;
        res = acosh(arg);
        break;
    case FUNC_ATH:
        if (fabs(arg) >= 1.0)
            return false;
        res = atanh(arg);
        break;
    case FUNC_ACTH:
        if (fabs(arg) <= 1.0)
            return false;
        res = atanh(1.0 / arg);
        break;

    case FUNC_LN:
        if (arg <= 0.0)
            return false;
        res = log(arg);
        break;
    case FUNC_EXP:
        res = exp(arg);
        break;
    case FUNC_SQRT:
        if (arg < 0.0)
            return false;
        res = sqrt(arg);
        break;
    case FUNC_LOG:
        // arg — основание, arg2 — аргумент
        if (!has_second_arg || arg <= 0.0 || arg == 1.0 || arg2 <= 0.0)
            return false;
        res = log(arg2) / log(arg);
        break;

    default:
        return false;
    }

    *out = res;

    return true;
}

bool fold_children(Node* node) {
    bool changed = false;
    if (node->left != NULL) {
        changed |= fold_constants(&node->left);
    }
    if (node->right != NULL) {
        changed |= fold_constants(&node->right);
    }
    return changed;
}

static bool fold_func_node(Node** node_ptr, int func, const Node* first, const Node* second) {
    if (!is_any_num(first) || (second && !is_any_num(second)))
        return false;

    double res = 0.0;
    if (!eval_func_const(func, first->val, second != NULL, second ? second->val : 0.0, &res)
        || !is_int(res, &res))
        return false;

    Node* num = make_num(res);
    if (!num)
        return false;
    replace_node(node_ptr, num);
    return true;
}

bool fold_mul_assoc(Node* node, Node* l, Node* r) {
    Node* num_child = NULL;
    Node* val_child = NULL;

    if (is_any_num(r) && l->type == NODE_OP && l->code == OP_MUL) {
        num_child = r;
        val_child = l;
    } else if (is_any_num(l) && r->type == NODE_OP && r->code == OP_MUL) {
        num_child = l;
        val_child = r;
    }

    if (num_child == NULL) {
        return false;
    }

    bool right_is_num = is_any_num(val_child->right);
    bool left_is_num = is_any_num(val_child->left);
    if (!right_is_num && !left_is_num) {
        return false;
    }

    Node** inner_num = right_is_num ? &val_child->right : &val_child->left;
    Node** inner_var = right_is_num ? &val_child->left : &val_child->right;

    double res = 0.0;
    if (!eval_op(node->code, num_child->val, (*inner_num)->val, &res)) {
        return false;
    }

    Node* u = *inner_var;
    *inner_var = NULL;

    node_dtor(val_child);
    node_dtor(num_child);

    node->left = u;
    node->right = make_num(res);
    return true;
}

bool fold_mul_node(Node** node_ptr, Node* node, Node* l, Node* r) {
    if (is_num(l, 0) || is_num(r, 0)) {
        replace_node(node_ptr, make_num(0));
        return true;
    }
    if (is_num(l, 1) && r != NULL) {
        keep_only_child(node_ptr, r);
        return true;
    }
    if (is_num(r, 1) && l != NULL) {
        keep_only_child(node_ptr, l);
        return true;
    }

    return fold_mul_assoc(node, l, r);
}

bool fold_op_node(Node** node_ptr, Node* node, bool children_changed) {
    Node* l = node->left;
    Node* r = node->right;
    if (l == NULL || r == NULL) {
        return children_changed;
    }

    if (is_any_num(l) && is_any_num(r)) {
        double res = 0.0;
        if (eval_op(node->code, l->val, r->val, &res)) {
            replace_node(node_ptr, make_num(res));
            return true;
        }
    }

    switch (node->code) {
    case OP_DIV:
        if (is_num(l, 0) && !is_num(r, 0)) {
            replace_node(node_ptr, make_num(0));
            return true;
        }
        if (is_num(r, 1)) {
            keep_only_child(node_ptr, l);
            return true;
        }
        break;

    case OP_ADD:
        if (is_num(l, 0)) {
            keep_only_child(node_ptr, r);
            return true;
        }
        if (is_num(r, 0)) {
            keep_only_child(node_ptr, l);
            return true;
        }
        break;

    case OP_SUB:
        if (is_num(r, 0)) {
            keep_only_child(node_ptr, l);
            return true;
        }
        if (is_num(l, 0)) {
            node_dtor(l);
            node->code = OP_MUL;
            node->left = make_num(-1);
            return true;
        }
        break;

    case OP_MUL:
        if (fold_mul_node(node_ptr, node, l, r)) {
            return true;
        }
        break;
    case OP_POW:
        if (is_num(r, 0)) {
            keep_only_child(node_ptr, make_num(1));
            return true;
        }

        if (is_num(r, 1)) {
            keep_only_child(node_ptr, l);
        }

    default:
        break;
    }

    return children_changed;
}

bool fold_constants(Node** node_ptr) {
    assert(node_ptr);

    Node* node = *node_ptr;
    if (node == NULL) {
        return false;
    }

    bool changed = fold_children(node);
    if (node->type == NODE_CALL && node->code != FUNC_NONE) {
        const Node* args = node->right;
        if (!args || (node->code == FUNC_LOG) != (args->right != NULL))
            return changed;
        if (args->right && (!args->right->left || args->right->right))
            return changed;

        const Node* second = args->right ? args->right->left : NULL;
        return fold_func_node(node_ptr, node->code, args->left, second) || changed;
    }

    if (node->type != NODE_OP)
        return changed;

    for (size_t i = 0; i < ARRAY_SIZE(MATH_OPS); i++) {
        if (node->code == MATH_OPS[i].op) {
            const Node* arg = node->code == OP_LN ? node->right : node->left;
            return fold_func_node(node_ptr, MATH_OPS[i].func, arg, NULL) || changed;
        }
    }
    return fold_op_node(node_ptr, node, changed);
}
