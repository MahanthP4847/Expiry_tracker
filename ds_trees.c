#include "ds_trees.h"
#include "ds_linear.h"
#include "date_utils.h"
#include "item.h"
#include <math.h>

static void copy_str(char *dst, size_t sz, const char *src) {
    if (!dst || sz == 0) return;
    snprintf(dst, sz, "%s", src ? src : "");
}

static void append_token(char *buf, size_t buf_sz, const char *tok) {
    if (!buf || !tok || buf_sz == 0) return;
    size_t cur = strlen(buf);
    if (cur > 0 && cur + 4 < buf_sz) {
        snprintf(buf + cur, buf_sz - cur, " -> %s", tok);
    } else if (cur == 0) {
        copy_str(buf, buf_sz, tok);
    }
}

static int ci_str_cmp(const char *s1, const char *s2) {
    while (*s1 && *s2) {
        int c1 = tolower((unsigned char)*s1);
        int c2 = tolower((unsigned char)*s2);
        if (c1 != c2) return c1 - c2;
        s1++;
        s2++;
    }
    return tolower((unsigned char)*s1) - tolower((unsigned char)*s2);
}

/* =========================================================================
 * UNIT IV: BINARY SEARCH TREE (BST)
 * ========================================================================= */

static int bst_cmp_key(long k1, const char *id1, long k2, const char *id2) {
    if (k1 < k2) return -1;
    if (k1 > k2) return 1;
    return strcmp(id1 ? id1 : "", id2 ? id2 : "");
}

BSTNode *bst_insert(BSTNode *root, long key, const char *id, const char *name, double cost) {
    if (!root) {
        BSTNode *n = (BSTNode *)malloc(sizeof(BSTNode));
        if (!n) return NULL;
        n->key = key;
        copy_str(n->id, sizeof(n->id), id);
        copy_str(n->name, sizeof(n->name), name);
        n->cost = cost;
        n->left = n->right = NULL;
        return n;
    }
    int c = bst_cmp_key(key, id, root->key, root->id);
    if (c < 0) root->left = bst_insert(root->left, key, id, name, cost);
    else if (c > 0) root->right = bst_insert(root->right, key, id, name, cost);
    else {
        copy_str(root->name, sizeof(root->name), name);
        root->cost = cost;
    }
    return root;
}

static BSTNode *bst_min_node(BSTNode *node) {
    while (node && node->left) node = node->left;
    return node;
}

BSTNode *bst_delete(BSTNode *root, long key, const char *id) {
    if (!root) return NULL;
    int c = bst_cmp_key(key, id, root->key, root->id);
    if (c < 0) {
        root->left = bst_delete(root->left, key, id);
    } else if (c > 0) {
        root->right = bst_delete(root->right, key, id);
    } else {
        if (!root->left) {
            BSTNode *r = root->right;
            free(root);
            return r;
        } else if (!root->right) {
            BSTNode *l = root->left;
            free(root);
            return l;
        }
        BSTNode *succ = bst_min_node(root->right);
        root->key = succ->key;
        copy_str(root->id, sizeof(root->id), succ->id);
        copy_str(root->name, sizeof(root->name), succ->name);
        root->cost = succ->cost;
        root->right = bst_delete(root->right, succ->key, succ->id);
    }
    return root;
}

BSTNode *bst_search_by_id(BSTNode *root, const char *id) {
    if (!root || !id) return NULL;
    if (strcmp(root->id, id) == 0) return root;
    BSTNode *l = bst_search_by_id(root->left, id);
    if (l) return l;
    return bst_search_by_id(root->right, id);
}

BSTNode *bst_search_by_key(BSTNode *root, long key) {
    while (root) {
        if (key == root->key) return root;
        root = (key < root->key) ? root->left : root->right;
    }
    return NULL;
}

void bst_free(BSTNode *root) {
    if (!root) return;
    bst_free(root->left);
    bst_free(root->right);
    free(root);
}

int bst_height(const BSTNode *root) {
    if (!root) return 0;
    int lh = bst_height(root->left);
    int rh = bst_height(root->right);
    return 1 + (lh > rh ? lh : rh);
}

int bst_node_depth(const BSTNode *root, const char *id, int depth) {
    if (!root || !id) return -1;
    if (strcmp(root->id, id) == 0) return depth;
    int ld = bst_node_depth(root->left, id, depth + 1);
    if (ld != -1) return ld;
    return bst_node_depth(root->right, id, depth + 1);
}

int bst_count_nodes(const BSTNode *root) {
    if (!root) return 0;
    return 1 + bst_count_nodes(root->left) + bst_count_nodes(root->right);
}

int bst_count_leaves(const BSTNode *root) {
    if (!root) return 0;
    if (!root->left && !root->right) return 1;
    return bst_count_leaves(root->left) + bst_count_leaves(root->right);
}

int bst_count_internal(const BSTNode *root) {
    if (!root || (!root->left && !root->right)) return 0;
    return 1 + bst_count_internal(root->left) + bst_count_internal(root->right);
}

const BSTNode *bst_lca_by_ids(const BSTNode *root, const char *id1, const char *id2) {
    if (!root) return NULL;
    if (strcmp(root->id, id1) == 0 || strcmp(root->id, id2) == 0) return root;
    const BSTNode *l = bst_lca_by_ids(root->left, id1, id2);
    const BSTNode *r = bst_lca_by_ids(root->right, id1, id2);
    if (l && r) return root;
    return l ? l : r;
}

static void fmt_bst_label(const BSTNode *n, char *buf, size_t sz) {
    snprintf(buf, sz, "%s(%ldd)", n->id, n->key);
}

void bst_preorder(const BSTNode *root, char *out_buf, size_t buf_sz) {
    if (!root) return;
    char lbl[48];
    fmt_bst_label(root, lbl, sizeof(lbl));
    append_token(out_buf, buf_sz, lbl);
    bst_preorder(root->left, out_buf, buf_sz);
    bst_preorder(root->right, out_buf, buf_sz);
}

void bst_inorder(const BSTNode *root, char *out_buf, size_t buf_sz) {
    if (!root) return;
    bst_inorder(root->left, out_buf, buf_sz);
    char lbl[48];
    fmt_bst_label(root, lbl, sizeof(lbl));
    append_token(out_buf, buf_sz, lbl);
    bst_inorder(root->right, out_buf, buf_sz);
}

void bst_postorder(const BSTNode *root, char *out_buf, size_t buf_sz) {
    if (!root) return;
    bst_postorder(root->left, out_buf, buf_sz);
    bst_postorder(root->right, out_buf, buf_sz);
    char lbl[48];
    fmt_bst_label(root, lbl, sizeof(lbl));
    append_token(out_buf, buf_sz, lbl);
}

void bst_level_order(const BSTNode *root, char *out_buf, size_t buf_sz) {
    if (!root || !out_buf) return;
    const BSTNode *q[512];
    int front = 0, rear = 0;
    q[rear++] = root;
    while (front < rear) {
        const BSTNode *cur = q[front++];
        char lbl[48];
        fmt_bst_label(cur, lbl, sizeof(lbl));
        append_token(out_buf, buf_sz, lbl);
        if (cur->left && rear < 512) q[rear++] = cur->left;
        if (cur->right && rear < 512) q[rear++] = cur->right;
    }
}

void bst_morris_inorder(BSTNode *root, char *out_buf, size_t buf_sz) {
    BSTNode *curr = root;
    while (curr) {
        if (!curr->left) {
            char lbl[48];
            fmt_bst_label(curr, lbl, sizeof(lbl));
            append_token(out_buf, buf_sz, lbl);
            curr = curr->right;
        } else {
            BSTNode *pred = curr->left;
            while (pred->right && pred->right != curr) {
                pred = pred->right;
            }
            if (!pred->right) {
                pred->right = curr; /* Create temporary Morris thread */
                curr = curr->left;
            } else {
                pred->right = NULL; /* Restore original tree structure */
                char lbl[48];
                fmt_bst_label(curr, lbl, sizeof(lbl));
                append_token(out_buf, buf_sz, lbl);
                curr = curr->right;
            }
        }
    }
}

/* =========================================================================
 * UNIT IV: EXPRESSION TREE, N-ARY->BINARY LCRS, THREADED BST
 * ========================================================================= */

static bool is_expr_op(const char *tok) {
    return strlen(tok) == 1 && (tok[0] == '+' || tok[0] == '-' || tok[0] == '*' || tok[0] == '/' || tok[0] == '^');
}

ExprTreeNode *expr_tree_build_from_postfix(const char *postfix) {
    if (!postfix) return NULL;
    ExprTreeNode *stack[128];
    int top = -1;

    char copy[512];
    copy_str(copy, sizeof(copy), postfix);
    char *tok = strtok(copy, " ");
    while (tok) {
        ExprTreeNode *node = (ExprTreeNode *)malloc(sizeof(ExprTreeNode));
        if (!node) {
            while (top >= 0) expr_tree_free(stack[top--]);
            return NULL;
        }
        copy_str(node->token, sizeof(node->token), tok);
        node->is_op = is_expr_op(tok);
        node->left = node->right = NULL;

        if (node->is_op) {
            if (top < 1) {
                free(node);
                while (top >= 0) expr_tree_free(stack[top--]);
                return NULL;
            }
            node->right = stack[top--];
            node->left = stack[top--];
        }
        if (top >= 127) {
            expr_tree_free(node);
            while (top >= 0) expr_tree_free(stack[top--]);
            return NULL;
        }
        stack[++top] = node;
        tok = strtok(NULL, " ");
    }

    if (top != 0) {
        while (top >= 0) expr_tree_free(stack[top--]);
        return NULL;
    }
    return stack[0];
}

double expr_tree_eval(const ExprTreeNode *root, bool *ok) {
    if (!root) { if (ok) *ok = false; return 0.0; }
    if (!root->is_op) {
        if (ok) *ok = true;
        return atof(root->token);
    }
    bool ok_l = false, ok_r = false;
    double l = expr_tree_eval(root->left, &ok_l);
    double r = expr_tree_eval(root->right, &ok_r);
    if (!ok_l || !ok_r) { if (ok) *ok = false; return 0.0; }
    if (ok) *ok = true;
    switch (root->token[0]) {
        case '+': return l + r;
        case '-': return l - r;
        case '*': return l * r;
        case '/':
            if (fabs(r) < 1e-12) { if (ok) *ok = false; return 0.0; }
            return l / r;
        case '^': return pow(l, r);
        default: if (ok) *ok = false; return 0.0;
    }
}

void expr_tree_preorder(const ExprTreeNode *root, char *out, size_t sz) {
    if (!root) return;
    size_t cur = strlen(out);
    if (cur > 0 && cur + 2 < sz) strcat(out, " ");
    if (strlen(out) + strlen(root->token) + 1 < sz) strcat(out, root->token);
    expr_tree_preorder(root->left, out, sz);
    expr_tree_preorder(root->right, out, sz);
}

void expr_tree_inorder(const ExprTreeNode *root, char *out, size_t sz) {
    if (!root) return;
    if (root->is_op && strlen(out) + 2 < sz) strcat(out, "(");
    expr_tree_inorder(root->left, out, sz);
    if (strlen(out) + strlen(root->token) + 2 < sz) {
        if (root->is_op) strcat(out, " ");
        strcat(out, root->token);
        if (root->is_op) strcat(out, " ");
    }
    expr_tree_inorder(root->right, out, sz);
    if (root->is_op && strlen(out) + 2 < sz) strcat(out, ")");
}

void expr_tree_postorder(const ExprTreeNode *root, char *out, size_t sz) {
    if (!root) return;
    expr_tree_postorder(root->left, out, sz);
    expr_tree_postorder(root->right, out, sz);
    size_t cur = strlen(out);
    if (cur > 0 && cur + 2 < sz) strcat(out, " ");
    if (strlen(out) + strlen(root->token) + 1 < sz) strcat(out, root->token);
}

void expr_tree_free(ExprTreeNode *root) {
    if (!root) return;
    expr_tree_free(root->left);
    expr_tree_free(root->right);
    free(root);
}

NaryNode *nary_create_node(const char *label, const char *meta) {
    NaryNode *n = (NaryNode *)calloc(1, sizeof(NaryNode));
    if (!n) return NULL;
    copy_str(n->label, sizeof(n->label), label);
    copy_str(n->meta, sizeof(n->meta), meta);
    return n;
}

bool nary_add_child(NaryNode *parent, NaryNode *child) {
    if (!parent || !child || parent->child_count >= MAX_NARY_CHILDREN) return false;
    parent->children[parent->child_count++] = child;
    return true;
}

void nary_free(NaryNode *root) {
    if (!root) return;
    for (int i = 0; i < root->child_count; i++) {
        nary_free(root->children[i]);
    }
    free(root);
}

LCRSNode *nary_to_lcrs_binary(const NaryNode *root) {
    if (!root) return NULL;
    LCRSNode *bnode = (LCRSNode *)calloc(1, sizeof(LCRSNode));
    if (!bnode) return NULL;
    copy_str(bnode->label, sizeof(bnode->label), root->label);
    copy_str(bnode->meta, sizeof(bnode->meta), root->meta);

    if (root->child_count > 0) {
        bnode->first_child = nary_to_lcrs_binary(root->children[0]);
        LCRSNode *cur = bnode->first_child;
        for (int i = 1; i < root->child_count && cur; i++) {
            cur->next_sibling = nary_to_lcrs_binary(root->children[i]);
            cur = cur->next_sibling;
        }
    }
    return bnode;
}

void lcrs_free(LCRSNode *root) {
    if (!root) return;
    lcrs_free(root->first_child);
    lcrs_free(root->next_sibling);
    free(root);
}

ThreadedNode *tbt_insert(ThreadedNode *root, double key, const char *id, const char *name) {
    ThreadedNode *ptr = root;
    ThreadedNode *parent = NULL;
    while (ptr) {
        if (strcmp(id, ptr->id) == 0) return root;
        parent = ptr;
        if (key < ptr->key || (key == ptr->key && strcmp(id, ptr->id) < 0)) {
            ptr = ptr->left;
        } else {
            if (!ptr->right_threaded) ptr = ptr->right;
            else break;
        }
    }

    ThreadedNode *n = (ThreadedNode *)malloc(sizeof(ThreadedNode));
    if (!n) return root;
    n->key = key;
    copy_str(n->id, sizeof(n->id), id);
    copy_str(n->name, sizeof(n->name), name);
    n->left = NULL;
    n->right = NULL;
    n->right_threaded = true;

    if (!parent) {
        return n;
    }
    if (key < parent->key || (key == parent->key && strcmp(id, parent->id) < 0)) {
        parent->left = n;
        n->right = parent;
        n->right_threaded = true;
    } else {
        n->right = parent->right;
        n->right_threaded = parent->right_threaded;
        parent->right = n;
        parent->right_threaded = false;
    }
    return root;
}

void tbt_inorder(const ThreadedNode *root, char *out, size_t sz) {
    if (!root || !out) return;
    const ThreadedNode *curr = root;
    while (curr->left) curr = curr->left;
    while (curr) {
        char tok[48];
        snprintf(tok, sizeof(tok), "%s(₹%.0f)", curr->id, curr->key);
        append_token(out, sz, tok);
        if (curr->right_threaded) {
            curr = curr->right;
        } else {
            curr = curr->right;
            while (curr && curr->left) curr = curr->left;
        }
    }
}

void tbt_free(ThreadedNode *root) {
    if (!root) return;
    tbt_free(root->left);
    if (!root->right_threaded) tbt_free(root->right);
    free(root);
}

/* =========================================================================
 * UNIT V: BINARY HEAP & HEAP SORT
 * ========================================================================= */

BinaryHeap *heap_create(int capacity, bool is_min_heap) {
    BinaryHeap *h = (BinaryHeap *)malloc(sizeof(BinaryHeap));
    if (!h) return NULL;
    h->capacity = capacity > 4 ? capacity : 16;
    h->data = (HeapEntry *)malloc((size_t)h->capacity * sizeof(HeapEntry));
    if (!h->data) { free(h); return NULL; }
    h->size = 0;
    h->is_min_heap = is_min_heap;
    return h;
}

void heap_free(BinaryHeap *h) {
    if (!h) return;
    free(h->data);
    free(h);
}

static bool heap_has_higher_prio(const BinaryHeap *h, const HeapEntry *a, const HeapEntry *b) {
    return h->is_min_heap ? (a->key < b->key) : (a->key > b->key);
}

bool heap_push(BinaryHeap *h, HeapEntry entry) {
    if (!h) return false;
    if (h->size >= h->capacity) {
        int new_cap = h->capacity * 2;
        HeapEntry *tmp = (HeapEntry *)realloc(h->data, (size_t)new_cap * sizeof(HeapEntry));
        if (!tmp) return false;
        h->data = tmp;
        h->capacity = new_cap;
    }
    int i = h->size++;
    h->data[i] = entry;
    while (i > 0) {
        int p = (i - 1) / 2;
        if (heap_has_higher_prio(h, &h->data[i], &h->data[p])) {
            HeapEntry t = h->data[i];
            h->data[i] = h->data[p];
            h->data[p] = t;
            i = p;
        } else {
            break;
        }
    }
    return true;
}

bool heap_pop(BinaryHeap *h, HeapEntry *out) {
    if (!h || h->size <= 0) return false;
    if (out) *out = h->data[0];
    h->data[0] = h->data[--h->size];
    int i = 0;
    while (true) {
        int l = 2 * i + 1;
        int r = 2 * i + 2;
        int best = i;
        if (l < h->size && heap_has_higher_prio(h, &h->data[l], &h->data[best])) best = l;
        if (r < h->size && heap_has_higher_prio(h, &h->data[r], &h->data[best])) best = r;
        if (best != i) {
            HeapEntry t = h->data[i];
            h->data[i] = h->data[best];
            h->data[best] = t;
            i = best;
        } else {
            break;
        }
    }
    return true;
}

bool heap_peek(const BinaryHeap *h, HeapEntry *out) {
    if (!h || h->size <= 0) return false;
    if (out) *out = h->data[0];
    return true;
}

static int compare_items_field(const Item *a, const Item *b, const char *by_field, Date ref_date) {
    if (strcmp(by_field, "Name") == 0) return ci_str_cmp(a->name, b->name);
    if (strcmp(by_field, "Category") == 0) return ci_str_cmp(a->category, b->category);
    if (strcmp(by_field, "ExpiryDate") == 0) return compare_dates(a->expiry_date, b->expiry_date);
    if (strcmp(by_field, "DaysLeft") == 0) {
        long da = get_days_remaining(a, ref_date);
        long db = get_days_remaining(b, ref_date);
        return (da < db) ? -1 : (da > db ? 1 : 0);
    }
    if (strcmp(by_field, "Cost") == 0) {
        return (a->total_cost < b->total_cost) ? -1 : (a->total_cost > b->total_cost ? 1 : 0);
    }
    if (strcmp(by_field, "Quantity") == 0) {
        return (a->qty_remaining < b->qty_remaining) ? -1 : (a->qty_remaining > b->qty_remaining ? 1 : 0);
    }
    return strcmp(a->id, b->id);
}

static void sift_down_items(Item *arr, int n, int i, const char *by_field, bool ascending, Date ref_date) {
    while (true) {
        int extreme = i;
        int l = 2 * i + 1;
        int r = 2 * i + 2;
        if (l < n) {
            int cmp = compare_items_field(&arr[l], &arr[extreme], by_field, ref_date);
            if (ascending ? (cmp > 0) : (cmp < 0)) extreme = l;
        }
        if (r < n) {
            int cmp = compare_items_field(&arr[r], &arr[extreme], by_field, ref_date);
            if (ascending ? (cmp > 0) : (cmp < 0)) extreme = r;
        }
        if (extreme != i) {
            Item tmp = arr[i];
            arr[i] = arr[extreme];
            arr[extreme] = tmp;
            i = extreme;
        } else {
            break;
        }
    }
}

void heap_sort_items(Item *arr, int n, const char *by_field, bool ascending, Date ref_date) {
    if (!arr || n <= 1) return;
    for (int i = n / 2 - 1; i >= 0; i--) {
        sift_down_items(arr, n, i, by_field, ascending, ref_date);
    }
    for (int i = n - 1; i > 0; i--) {
        Item tmp = arr[0];
        arr[0] = arr[i];
        arr[i] = tmp;
        sift_down_items(arr, i, 0, by_field, ascending, ref_date);
    }
}

/* =========================================================================
 * UNIT V: AVL TREE (Self-Balancing with LL, RR, LR, RL Rotations)
 * ========================================================================= */

int avl_height(const AVLNode *n) {
    return n ? n->height : 0;
}

int avl_balance_factor(const AVLNode *n) {
    return n ? (avl_height(n->left) - avl_height(n->right)) : 0;
}

static void avl_update_height(AVLNode *n) {
    if (!n) return;
    int lh = avl_height(n->left);
    int rh = avl_height(n->right);
    n->height = 1 + (lh > rh ? lh : rh);
}

static AVLNode *avl_rotate_right(AVLNode *y) {
    AVLNode *x = y->left;
    AVLNode *T2 = x->right;
    x->right = y;
    y->left = T2;
    avl_update_height(y);
    avl_update_height(x);
    return x;
}

static AVLNode *avl_rotate_left(AVLNode *x) {
    AVLNode *y = x->right;
    AVLNode *T2 = y->left;
    y->left = x;
    x->right = T2;
    avl_update_height(x);
    avl_update_height(y);
    return y;
}

static void append_rot(char *log, size_t log_sz, const char *msg) {
    if (!log || log_sz == 0) return;
    size_t cur = strlen(log);
    if (cur + strlen(msg) + 4 < log_sz) {
        snprintf(log + cur, log_sz - cur, "%s%s", cur > 0 ? "; " : "", msg);
    }
}

AVLNode *avl_insert(AVLNode *node, long key, const char *id, const char *name, char *rot_log, size_t log_sz) {
    if (!node) {
        AVLNode *n = (AVLNode *)malloc(sizeof(AVLNode));
        if (!n) return NULL;
        n->key = key;
        copy_str(n->id, sizeof(n->id), id);
        copy_str(n->name, sizeof(n->name), name);
        n->height = 1;
        n->left = n->right = NULL;
        return n;
    }

    int c = bst_cmp_key(key, id, node->key, node->id);
    if (c < 0) node->left = avl_insert(node->left, key, id, name, rot_log, log_sz);
    else if (c > 0) node->right = avl_insert(node->right, key, id, name, rot_log, log_sz);
    else return node;

    avl_update_height(node);
    int bf = avl_balance_factor(node);

    char msg[64];
    if (bf > 1 && bst_cmp_key(key, id, node->left->key, node->left->id) < 0) {
        snprintf(msg, sizeof(msg), "LL(Right) at %s", node->id);
        append_rot(rot_log, log_sz, msg);
        return avl_rotate_right(node);
    }
    if (bf < -1 && bst_cmp_key(key, id, node->right->key, node->right->id) > 0) {
        snprintf(msg, sizeof(msg), "RR(Left) at %s", node->id);
        append_rot(rot_log, log_sz, msg);
        return avl_rotate_left(node);
    }
    if (bf > 1 && bst_cmp_key(key, id, node->left->key, node->left->id) > 0) {
        snprintf(msg, sizeof(msg), "LR at %s", node->id);
        append_rot(rot_log, log_sz, msg);
        node->left = avl_rotate_left(node->left);
        return avl_rotate_right(node);
    }
    if (bf < -1 && bst_cmp_key(key, id, node->right->key, node->right->id) < 0) {
        snprintf(msg, sizeof(msg), "RL at %s", node->id);
        append_rot(rot_log, log_sz, msg);
        node->right = avl_rotate_right(node->right);
        return avl_rotate_left(node);
    }
    return node;
}

void avl_free(AVLNode *node) {
    if (!node) return;
    avl_free(node->left);
    avl_free(node->right);
    free(node);
}

/* =========================================================================
 * UNIT V: SPLAY TREE (Cache Simulation)
 * ========================================================================= */

static SplayNode *splay_right_rotate(SplayNode *x) {
    SplayNode *y = x->left;
    x->left = y->right;
    y->right = x;
    return y;
}

static SplayNode *splay_left_rotate(SplayNode *x) {
    SplayNode *y = x->right;
    x->right = y->left;
    y->left = x;
    return y;
}

static SplayNode *splay_node(SplayNode *root, const char *id) {
    if (!root) return NULL;
    int cmp = strcmp(id, root->id);
    if (cmp == 0) return root;

    if (cmp < 0) {
        if (!root->left) return root;
        int cmp2 = strcmp(id, root->left->id);
        if (cmp2 < 0) { /* Zig-Zig (Left-Left) */
            root->left->left = splay_node(root->left->left, id);
            root = splay_right_rotate(root);
        } else if (cmp2 > 0) { /* Zig-Zag (Left-Right) */
            root->left->right = splay_node(root->left->right, id);
            if (root->left->right) root->left = splay_left_rotate(root->left);
        }
        return root->left ? splay_right_rotate(root) : root;
    } else {
        if (!root->right) return root;
        int cmp2 = strcmp(id, root->right->id);
        if (cmp2 > 0) { /* Zig-Zig (Right-Right) */
            root->right->right = splay_node(root->right->right, id);
            root = splay_left_rotate(root);
        } else if (cmp2 < 0) { /* Zig-Zag (Right-Left) */
            root->right->left = splay_node(root->right->left, id);
            if (root->right->left) root->right = splay_right_rotate(root->right);
        }
        return root->right ? splay_left_rotate(root) : root;
    }
}

SplayNode *splay_access(SplayNode *root, const char *id, const char *name, double price, bool *was_hit) {
    if (was_hit) *was_hit = false;
    if (!id || !*id) return root;

    if (!root) {
        SplayNode *n = (SplayNode *)malloc(sizeof(SplayNode));
        if (!n) return NULL;
        copy_str(n->id, sizeof(n->id), id);
        copy_str(n->name, sizeof(n->name), name);
        n->price = price;
        n->access_count = 1;
        n->left = n->right = NULL;
        return n;
    }

    root = splay_node(root, id);
    int cmp = strcmp(id, root->id);
    if (cmp == 0) {
        root->access_count++;
        if (name && *name) copy_str(root->name, sizeof(root->name), name);
        root->price = price;
        if (was_hit) *was_hit = true;
        return root;
    }

    SplayNode *n = (SplayNode *)malloc(sizeof(SplayNode));
    if (!n) return root;
    copy_str(n->id, sizeof(n->id), id);
    copy_str(n->name, sizeof(n->name), name);
    n->price = price;
    n->access_count = 1;

    if (cmp < 0) {
        n->right = root;
        n->left = root->left;
        root->left = NULL;
    } else {
        n->left = root;
        n->right = root->right;
        root->right = NULL;
    }
    return n;
}

SplayNode *splay_delete(SplayNode *root, const char *id) {
    if (!root || !id) return root;
    root = splay_node(root, id);
    if (strcmp(root->id, id) != 0) return root;

    SplayNode *new_root;
    if (!root->left) {
        new_root = root->right;
    } else {
        new_root = splay_node(root->left, id);
        new_root->right = root->right;
    }
    free(root);
    return new_root;
}

void splay_free(SplayNode *root) {
    if (!root) return;
    splay_free(root->left);
    splay_free(root->right);
    free(root);
}

/* =========================================================================
 * UNIT V: TRIE (LCRS Prefix Tree for Live Autocomplete)
 * ========================================================================= */

TrieNode *trie_create(void) {
    return (TrieNode *)calloc(1, sizeof(TrieNode));
}

void trie_free(TrieNode *root) {
    if (!root) return;
    trie_free(root->first_child);
    trie_free(root->next_sibling);
    free(root);
}

static TrieNode *trie_find_or_add_child(TrieNode *parent, char ch) {
    char lc = (char)tolower((unsigned char)ch);
    TrieNode *prev = NULL;
    TrieNode *cur = parent->first_child;
    while (cur && cur->ch < lc) {
        prev = cur;
        cur = cur->next_sibling;
    }
    if (cur && cur->ch == lc) return cur;

    TrieNode *n = (TrieNode *)calloc(1, sizeof(TrieNode));
    if (!n) return NULL;
    n->ch = lc;
    n->next_sibling = cur;
    if (prev) prev->next_sibling = n;
    else parent->first_child = n;
    return n;
}

void trie_insert(TrieNode *root, const char *word, const char *item_id, const char *category) {
    if (!root || !word || !*word) return;
    TrieNode *cur = root;
    for (int i = 0; word[i]; i++) {
        cur = trie_find_or_add_child(cur, word[i]);
        if (!cur) return;
    }
    cur->is_end = true;
    copy_str(cur->item_id, sizeof(cur->item_id), item_id);
    copy_str(cur->full_name, sizeof(cur->full_name), word);
    copy_str(cur->category, sizeof(cur->category), category);
}

static void trie_collect(const TrieNode *node, char out_ids[][ID_LEN], char out_names[][MAX_NAME_LEN], char out_cats[][MAX_CATEGORY_LEN], int *count, int max_results) {
    if (!node || *count >= max_results) return;
    if (node->is_end) {
        copy_str(out_ids[*count], ID_LEN, node->item_id);
        copy_str(out_names[*count], MAX_NAME_LEN, node->full_name);
        copy_str(out_cats[*count], MAX_CATEGORY_LEN, node->category);
        (*count)++;
        if (*count >= max_results) return;
    }
    const TrieNode *ch = node->first_child;
    while (ch && *count < max_results) {
        trie_collect(ch, out_ids, out_names, out_cats, count, max_results);
        ch = ch->next_sibling;
    }
}

int trie_autocomplete(const TrieNode *root, const char *prefix, char out_ids[][ID_LEN], char out_names[][MAX_NAME_LEN], char out_cats[][MAX_CATEGORY_LEN], int max_results) {
    if (!root || max_results <= 0) return 0;
    const TrieNode *cur = root;
    if (prefix) {
        for (int i = 0; prefix[i]; i++) {
            char lc = (char)tolower((unsigned char)prefix[i]);
            const TrieNode *ch = cur->first_child;
            while (ch && ch->ch != lc) ch = ch->next_sibling;
            if (!ch) return 0;
            cur = ch;
        }
    }
    int count = 0;
    trie_collect(cur, out_ids, out_names, out_cats, &count, max_results);
    return count;
}

/* =========================================================================
 * UNIT V: B+ TREE (Order 4 Block Index + Leaf Range Scan)
 * ========================================================================= */

static BPlusNode *bp_create_node(bool is_leaf) {
    BPlusNode *n = (BPlusNode *)calloc(1, sizeof(BPlusNode));
    if (n) n->is_leaf = is_leaf;
    return n;
}

BPlusTree *bplus_create(void) {
    BPlusTree *t = (BPlusTree *)malloc(sizeof(BPlusTree));
    if (!t) return NULL;
    t->root = bp_create_node(true);
    t->count = 0;
    return t;
}

static void bp_free_node(BPlusNode *n) {
    if (!n) return;
    if (!n->is_leaf) {
        for (int i = 0; i <= n->num_keys; i++) {
            bp_free_node(n->children[i]);
        }
    }
    free(n);
}

void bplus_free(BPlusTree *tree) {
    if (!tree) return;
    bp_free_node(tree->root);
    free(tree);
}

static bool bp_insert_rec(BPlusNode *node, int key, const char *id, const char *name,
                          int *up_key, char *up_id, char *up_name, BPlusNode **right_child) {
    if (node->is_leaf) {
        int i = node->num_keys - 1;
        for (int k = 0; k < node->num_keys; k++) {
            if (node->keys[k] == key) {
                copy_str(node->ids[k], ID_LEN, id);
                copy_str(node->names[k], MAX_NAME_LEN, name);
                return false;
            }
        }
        while (i >= 0 && node->keys[i] > key) {
            node->keys[i + 1] = node->keys[i];
            copy_str(node->ids[i + 1], ID_LEN, node->ids[i]);
            copy_str(node->names[i + 1], MAX_NAME_LEN, node->names[i]);
            i--;
        }
        node->keys[i + 1] = key;
        copy_str(node->ids[i + 1], ID_LEN, id);
        copy_str(node->names[i + 1], MAX_NAME_LEN, name);
        node->num_keys++;

        if (node->num_keys <= BPLUS_MAX_KEYS) return false;

        /* Split leaf */
        int mid = node->num_keys / 2; /* 2 */
        BPlusNode *r = bp_create_node(true);
        r->num_keys = node->num_keys - mid;
        for (int j = 0; j < r->num_keys; j++) {
            r->keys[j] = node->keys[mid + j];
            copy_str(r->ids[j], ID_LEN, node->ids[mid + j]);
            copy_str(r->names[j], MAX_NAME_LEN, node->names[mid + j]);
        }
        node->num_keys = mid;
        r->next_leaf = node->next_leaf;
        node->next_leaf = r;

        *up_key = r->keys[0];
        copy_str(up_id, ID_LEN, r->ids[0]);
        copy_str(up_name, MAX_NAME_LEN, r->names[0]);
        *right_child = r;
        return true;
    }

    int idx = 0;
    while (idx < node->num_keys && key >= node->keys[idx]) idx++;

    int child_up_key = 0;
    char child_up_id[ID_LEN] = {0};
    char child_up_name[MAX_NAME_LEN] = {0};
    BPlusNode *child_right = NULL;

    bool split = bp_insert_rec(node->children[idx], key, id, name,
                               &child_up_key, child_up_id, child_up_name, &child_right);
    if (!split) return false;

    for (int i = node->num_keys; i > idx; i--) {
        node->keys[i] = node->keys[i - 1];
        copy_str(node->ids[i], ID_LEN, node->ids[i - 1]);
        copy_str(node->names[i], MAX_NAME_LEN, node->names[i - 1]);
        node->children[i + 1] = node->children[i];
    }
    node->keys[idx] = child_up_key;
    copy_str(node->ids[idx], ID_LEN, child_up_id);
    copy_str(node->names[idx], MAX_NAME_LEN, child_up_name);
    node->children[idx + 1] = child_right;
    node->num_keys++;

    if (node->num_keys <= BPLUS_MAX_KEYS) return false;

    /* Split internal node */
    int mid = node->num_keys / 2; /* 2 */
    *up_key = node->keys[mid];
    copy_str(up_id, ID_LEN, node->ids[mid]);
    copy_str(up_name, MAX_NAME_LEN, node->names[mid]);

    BPlusNode *r = bp_create_node(false);
    r->num_keys = node->num_keys - mid - 1;
    for (int j = 0; j < r->num_keys; j++) {
        r->keys[j] = node->keys[mid + 1 + j];
        copy_str(r->ids[j], ID_LEN, node->ids[mid + 1 + j]);
        copy_str(r->names[j], MAX_NAME_LEN, node->names[mid + 1 + j]);
        r->children[j] = node->children[mid + 1 + j];
    }
    r->children[r->num_keys] = node->children[node->num_keys];
    node->num_keys = mid;
    *right_child = r;
    return true;
}

void bplus_insert(BPlusTree *tree, int key, const char *id, const char *name) {
    if (!tree || !tree->root) return;
    int up_key = 0;
    char up_id[ID_LEN] = {0};
    char up_name[MAX_NAME_LEN] = {0};
    BPlusNode *right_child = NULL;

    if (bp_insert_rec(tree->root, key, id, name, &up_key, up_id, up_name, &right_child)) {
        BPlusNode *new_root = bp_create_node(false);
        new_root->keys[0] = up_key;
        copy_str(new_root->ids[0], ID_LEN, up_id);
        copy_str(new_root->names[0], MAX_NAME_LEN, up_name);
        new_root->children[0] = tree->root;
        new_root->children[1] = right_child;
        new_root->num_keys = 1;
        tree->root = new_root;
    }
    tree->count++;
}

int bplus_range_search(const BPlusTree *tree, int min_key, int max_key, int *out_keys, char out_ids[][ID_LEN], char out_names[][MAX_NAME_LEN], int max_out) {
    if (!tree || !tree->root || max_out <= 0) return 0;
    const BPlusNode *cur = tree->root;
    while (!cur->is_leaf) {
        int i = 0;
        while (i < cur->num_keys && min_key >= cur->keys[i]) i++;
        cur = cur->children[i];
    }
    int found = 0;
    while (cur && found < max_out) {
        for (int i = 0; i < cur->num_keys && found < max_out; i++) {
            if (cur->keys[i] >= min_key && cur->keys[i] <= max_key) {
                out_keys[found] = cur->keys[i];
                copy_str(out_ids[found], ID_LEN, cur->ids[i]);
                copy_str(out_names[found], MAX_NAME_LEN, cur->names[i]);
                found++;
            } else if (cur->keys[i] > max_key) {
                return found;
            }
        }
        cur = cur->next_leaf;
    }
    return found;
}
