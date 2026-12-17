#include "fold_constants.h"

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
    default:
        return false;
    }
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
    if (node->type != NODE_OP)
        return changed;

    return fold_op_node(node_ptr, node, changed);
}
