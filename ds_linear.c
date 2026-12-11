#include "ds_linear.h"
#include "date_utils.h"
#include "item.h"
#include <math.h>

static int ci_cmp(const char *s1, const char *s2) {
    while (*s1 && *s2) {
        int c1 = tolower((unsigned char)*s1);
        int c2 = tolower((unsigned char)*s2);
        if (c1 != c2) return c1 - c2;
        s1++;
        s2++;
    }
    return tolower((unsigned char)*s1) - tolower((unsigned char)*s2);
}

static void safe_copy(char *dst, size_t dst_sz, const char *src) {
    if (!dst || dst_sz == 0) return;
    snprintf(dst, dst_sz, "%s", src ? src : "");
}

/* =========================================================================
 * UNIT I: DOUBLY LINKED LIST
 * ========================================================================= */

DoublyLinkedList *dll_create(void) {
    DoublyLinkedList *list = (DoublyLinkedList *)malloc(sizeof(DoublyLinkedList));
    if (!list) return NULL;
    list->head = NULL;
    list->tail = NULL;
    list->size = 0;
    return list;
}

void dll_clear(DoublyLinkedList *list) {
    if (!list) return;
    DLLNode *curr = list->head;
    while (curr) {
        DLLNode *nxt = curr->next;
        free(curr);
        curr = nxt;
    }
    list->head = NULL;
    list->tail = NULL;
    list->size = 0;
}

void dll_free(DoublyLinkedList *list) {
    if (!list) return;
    dll_clear(list);
    free(list);
}

bool dll_push_back(DoublyLinkedList *list, Item item) {
    if (!list) return false;
    DLLNode *node = (DLLNode *)malloc(sizeof(DLLNode));
    if (!node) return false;
    node->data = item;
    node->prev = list->tail;
    node->next = NULL;
    if (list->tail) {
        list->tail->next = node;
    } else {
        list->head = node;
    }
    list->tail = node;
    list->size++;
    return true;
}

bool dll_push_front(DoublyLinkedList *list, Item item) {
    if (!list) return false;
    DLLNode *node = (DLLNode *)malloc(sizeof(DLLNode));
    if (!node) return false;
    node->data = item;
    node->prev = NULL;
    node->next = list->head;
    if (list->head) {
        list->head->prev = node;
    } else {
        list->tail = node;
    }
    list->head = node;
    list->size++;
    return true;
}

DLLNode *dll_search_by_id(const DoublyLinkedList *list, const char *id) {
    if (!list || !id) return NULL;
    DLLNode *curr = list->head;
    while (curr) {
        if (strcmp(curr->data.id, id) == 0) {
            return curr;
        }
        curr = curr->next;
    }
    return NULL;
}

bool dll_delete_by_id(DoublyLinkedList *list, const char *id) {
    DLLNode *node = dll_search_by_id(list, id);
    if (!node) return false;
    if (node->prev) node->prev->next = node->next;
    else list->head = node->next;

    if (node->next) node->next->prev = node->prev;
    else list->tail = node->prev;

    free(node);
    list->size--;
    return true;
}

void dll_reverse_iterative(DoublyLinkedList *list) {
    if (!list || list->size <= 1) return;
    DLLNode *curr = list->head;
    DLLNode *tmp = NULL;
    while (curr) {
        tmp = curr->prev;
        curr->prev = curr->next;
        curr->next = tmp;
        curr = curr->prev;
    }
    tmp = list->head;
    list->head = list->tail;
    list->tail = tmp;
}

static DLLNode *dll_rev_rec_helper(DLLNode *node) {
    if (!node) return NULL;
    DLLNode *tmp = node->prev;
    node->prev = node->next;
    node->next = tmp;
    if (!node->prev) return node; /* New head */
    return dll_rev_rec_helper(node->prev);
}

void dll_reverse_recursive(DoublyLinkedList *list) {
    if (!list || list->size <= 1) return;
    DLLNode *old_head = list->head;
    list->head = dll_rev_rec_helper(list->head);
    list->tail = old_head;
}

static int dll_compare_items(const Item *a, const Item *b, const char *by_field, bool ascending, Date ref_date) {
    int cmp = 0;
    if (strcmp(by_field, "Name") == 0) {
        cmp = ci_cmp(a->name, b->name);
    } else if (strcmp(by_field, "Category") == 0) {
        cmp = ci_cmp(a->category, b->category);
    } else if (strcmp(by_field, "ExpiryDate") == 0) {
        cmp = compare_dates(a->expiry_date, b->expiry_date);
    } else if (strcmp(by_field, "DaysLeft") == 0) {
        long da = get_days_remaining(a, ref_date);
        long db = get_days_remaining(b, ref_date);
        cmp = (da < db) ? -1 : (da > db ? 1 : 0);
    } else if (strcmp(by_field, "Cost") == 0) {
        cmp = (a->total_cost < b->total_cost) ? -1 : (a->total_cost > b->total_cost ? 1 : 0);
    } else if (strcmp(by_field, "Quantity") == 0) {
        cmp = (a->qty_remaining < b->qty_remaining) ? -1 : (a->qty_remaining > b->qty_remaining ? 1 : 0);
    } else {
        cmp = strcmp(a->id, b->id);
    }
    return ascending ? cmp : -cmp;
}

static DLLNode *dll_split_nodes(DLLNode *head) {
    DLLNode *slow = head;
    DLLNode *fast = head;
    while (fast->next && fast->next->next) {
        slow = slow->next;
        fast = fast->next->next;
    }
    DLLNode *second = slow->next;
    slow->next = NULL;
    if (second) second->prev = NULL;
    return second;
}

static DLLNode *dll_merge_nodes(DLLNode *a, DLLNode *b, const char *by_field, bool ascending, Date ref_date) {
    if (!a) return b;
    if (!b) return a;
    if (dll_compare_items(&a->data, &b->data, by_field, ascending, ref_date) <= 0) {
        a->next = dll_merge_nodes(a->next, b, by_field, ascending, ref_date);
        if (a->next) a->next->prev = a;
        a->prev = NULL;
        return a;
    } else {
        b->next = dll_merge_nodes(a, b->next, by_field, ascending, ref_date);
        if (b->next) b->next->prev = b;
        b->prev = NULL;
        return b;
    }
}

static DLLNode *dll_merge_sort_nodes(DLLNode *head, const char *by_field, bool ascending, Date ref_date) {
    if (!head || !head->next) return head;
    DLLNode *second = dll_split_nodes(head);
    head = dll_merge_sort_nodes(head, by_field, ascending, ref_date);
    second = dll_merge_sort_nodes(second, by_field, ascending, ref_date);
    return dll_merge_nodes(head, second, by_field, ascending, ref_date);
}

void dll_merge_sort(DoublyLinkedList *list, const char *by_field, bool ascending, Date ref_date) {
    if (!list || list->size <= 1) return;
    list->head = dll_merge_sort_nodes(list->head, by_field, ascending, ref_date);
    DLLNode *curr = list->head;
    while (curr && curr->next) {
        curr = curr->next;
    }
    list->tail = curr;
}

void dll_split_halves(DoublyLinkedList *src, DoublyLinkedList *first_half, DoublyLinkedList *second_half) {
    if (!src || !first_half || !second_half) return;
    dll_clear(first_half);
    dll_clear(second_half);
    int mid = (src->size + 1) / 2;
    DLLNode *curr = src->head;
    int idx = 0;
    while (curr) {
        if (idx < mid) dll_push_back(first_half, curr->data);
        else dll_push_back(second_half, curr->data);
        curr = curr->next;
        idx++;
    }
}

/* =========================================================================
 * UNIT I: SINGLY LINKED LIST + FLOYD'S CYCLE DETECTION
 * ========================================================================= */

SinglyLinkedList *sll_create(void) {
    SinglyLinkedList *list = (SinglyLinkedList *)malloc(sizeof(SinglyLinkedList));
    if (!list) return NULL;
    list->head = NULL;
    list->size = 0;
    return list;
}

void sll_free(SinglyLinkedList *list) {
    if (!list) return;
    SLLNode *curr = list->head;
    int visited = 0;
    while (curr && visited <= list->size + 2) {
        SLLNode *nxt = curr->next;
        free(curr);
        curr = nxt;
        visited++;
    }
    free(list);
}

bool sll_push_back(SinglyLinkedList *list, const char *id, const char *name, long days_left) {
    if (!list) return false;
    SLLNode *node = (SLLNode *)malloc(sizeof(SLLNode));
    if (!node) return false;
    safe_copy(node->id, sizeof(node->id), id);
    safe_copy(node->name, sizeof(node->name), name);
    node->days_left = days_left;
    node->next = NULL;
    if (!list->head) {
        list->head = node;
    } else {
        SLLNode *curr = list->head;
        while (curr->next) curr = curr->next;
        curr->next = node;
    }
    list->size++;
    return true;
}

SLLNode *sll_search(const SinglyLinkedList *list, const char *key) {
    if (!list || !key) return NULL;
    SLLNode *curr = list->head;
    int steps = 0;
    while (curr && steps < list->size + 2) {
        if (ci_cmp(curr->id, key) == 0 || ci_cmp(curr->name, key) == 0) {
            return curr;
        }
        curr = curr->next;
        steps++;
    }
    return NULL;
}

void sll_reverse_iterative(SinglyLinkedList *list) {
    if (!list || !list->head || !list->head->next) return;
    SLLNode *prev = NULL, *curr = list->head, *nxt = NULL;
    while (curr) {
        nxt = curr->next;
        curr->next = prev;
        prev = curr;
        curr = nxt;
    }
    list->head = prev;
}

static SLLNode *sll_rev_rec_helper(SLLNode *node) {
    if (!node || !node->next) return node;
    SLLNode *new_head = sll_rev_rec_helper(node->next);
    node->next->next = node;
    node->next = NULL;
    return new_head;
}

void sll_reverse_recursive(SinglyLinkedList *list) {
    if (!list || !list->head) return;
    list->head = sll_rev_rec_helper(list->head);
}

bool sll_detect_cycle(const SinglyLinkedList *list, char *loop_node_id, size_t id_sz) {
    if (loop_node_id && id_sz > 0) loop_node_id[0] = '\0';
    if (!list || !list->head) return false;

    SLLNode *slow = list->head;
    SLLNode *fast = list->head;
    while (fast && fast->next) {
        slow = slow->next;
        fast = fast->next->next;
        if (slow == fast) {
            slow = list->head;
            while (slow != fast) {
                slow = slow->next;
                fast = fast->next;
            }
            if (loop_node_id) safe_copy(loop_node_id, id_sz, slow->id);
            return true;
        }
    }
    return false;
}

/* =========================================================================
 * UNIT I & III: CIRCULAR LINKED LIST & JOSEPHUS AUDIT ROTATION
 * ========================================================================= */

CircularLinkedList *cll_create(void) {
    CircularLinkedList *list = (CircularLinkedList *)malloc(sizeof(CircularLinkedList));
    if (!list) return NULL;
    list->tail = NULL;
    list->size = 0;
    return list;
}

void cll_free(CircularLinkedList *list) {
    if (!list) return;
    if (list->tail) {
        CLLNode *head = list->tail->next;
        list->tail->next = NULL;
        CLLNode *curr = head;
        while (curr) {
            CLLNode *nxt = curr->next;
            free(curr);
            curr = nxt;
        }
    }
    free(list);
}

bool cll_insert(CircularLinkedList *list, const char *label) {
    if (!list) return false;
    CLLNode *node = (CLLNode *)malloc(sizeof(CLLNode));
    if (!node) return false;
    safe_copy(node->label, sizeof(node->label), label);
    if (!list->tail) {
        node->next = node;
        list->tail = node;
    } else {
        node->next = list->tail->next;
        list->tail->next = node;
        list->tail = node;
    }
    list->size++;
    return true;
}

void cll_josephus_audit(CircularLinkedList *list, int k, char *trace_out, size_t trace_sz, char *survivor_out, size_t surv_sz) {
    if (trace_out && trace_sz > 0) trace_out[0] = '\0';
    if (survivor_out && surv_sz > 0) survivor_out[0] = '\0';
    if (!list || !list->tail || k < 1) return;

    CLLNode *prev = list->tail;
    CLLNode *curr = list->tail->next;
    size_t pos = 0;

    while (list->size > 1) {
        for (int step = 1; step < k; step++) {
            prev = curr;
            curr = curr->next;
        }
        if (trace_out && pos + strlen(curr->label) + 6 < trace_sz) {
            pos += (size_t)snprintf(trace_out + pos, trace_sz - pos, "%s%s", pos > 0 ? " -> " : "", curr->label);
        }
        prev->next = curr->next;
        if (curr == list->tail) {
            list->tail = prev;
        }
        free(curr);
        curr = prev->next;
        list->size--;
    }

    if (survivor_out && curr) {
        safe_copy(survivor_out, surv_sz, curr->label);
    }
}

/* =========================================================================
 * UNIT I: SPARSE MATRIX (Linked Triplet Representation)
 * ========================================================================= */

SparseMatrix *sparse_create(int rows, int cols) {
    SparseMatrix *sm = (SparseMatrix *)malloc(sizeof(SparseMatrix));
    if (!sm) return NULL;
    sm->rows = rows;
    sm->cols = cols;
    sm->non_zero_count = 0;
    sm->head = NULL;
    return sm;
}

void sparse_free(SparseMatrix *sm) {
    if (!sm) return;
    SparseNode *curr = sm->head;
    while (curr) {
        SparseNode *nxt = curr->next;
        free(curr);
        curr = nxt;
    }
    free(sm);
}

bool sparse_add_value(SparseMatrix *sm, int row, int col, const char *row_label, double val) {
    if (!sm || val == 0.0) return false;
    SparseNode *curr = sm->head;
    SparseNode *prev = NULL;
    while (curr) {
        if (curr->row == row && curr->col == col) {
            curr->value += val;
            return true;
        }
        prev = curr;
        curr = curr->next;
    }
    SparseNode *node = (SparseNode *)malloc(sizeof(SparseNode));
    if (!node) return false;
    node->row = row;
    node->col = col;
    safe_copy(node->row_label, sizeof(node->row_label), row_label);
    node->value = val;
    node->next = NULL;
    if (prev) prev->next = node;
    else sm->head = node;
    sm->non_zero_count++;
    return true;
}

/* =========================================================================
 * UNIT II: STACKS (Linked Undo/Redo, Array, MinMax, Expr, Tower of Hanoi)
 * ========================================================================= */

UndoStack *undo_stack_create(int max_depth) {
    UndoStack *st = (UndoStack *)malloc(sizeof(UndoStack));
    if (!st) return NULL;
    st->top = NULL;
    st->size = 0;
    st->max_depth = max_depth > 0 ? max_depth : 50;
    return st;
}

void undo_stack_clear(UndoStack *st) {
    if (!st) return;
    UndoFrame *curr = st->top;
    while (curr) {
        UndoFrame *nxt = curr->next;
        free(curr);
        curr = nxt;
    }
    st->top = NULL;
    st->size = 0;
}

void undo_stack_free(UndoStack *st) {
    if (!st) return;
    undo_stack_clear(st);
    free(st);
}

bool undo_stack_push(UndoStack *st, OpType type, Item before_item, Item after_item, int index, const char *summary) {
    if (!st) return false;
    UndoFrame *frame = (UndoFrame *)malloc(sizeof(UndoFrame));
    if (!frame) return false;
    frame->type = type;
    frame->before_item = before_item;
    frame->after_item = after_item;
    frame->index = index;
    safe_copy(frame->summary, sizeof(frame->summary), summary);
    frame->next = st->top;
    st->top = frame;
    st->size++;

    /* Trim bottom if exceeding max_depth */
    if (st->size > st->max_depth) {
        UndoFrame *curr = st->top;
        for (int i = 1; i < st->max_depth && curr->next; i++) {
            curr = curr->next;
        }
        if (curr && curr->next) {
            UndoFrame *to_del = curr->next;
            curr->next = NULL;
            while (to_del) {
                UndoFrame *nxt = to_del->next;
                free(to_del);
                st->size--;
                to_del = nxt;
            }
        }
    }
    return true;
}

bool undo_stack_pop(UndoStack *st, UndoFrame *out_frame) {
    if (!st || !st->top) return false;
    UndoFrame *top = st->top;
    if (out_frame) *out_frame = *top;
    st->top = top->next;
    free(top);
    st->size--;
    return true;
}

const UndoFrame *undo_stack_peek(const UndoStack *st) {
    return (st && st->top) ? st->top : NULL;
}

void astack_init(ArrayStack *s) { s->top = -1; }
bool astack_is_empty(const ArrayStack *s) { return s->top < 0; }
bool astack_is_full(const ArrayStack *s) { return s->top >= ARRAY_STACK_CAP - 1; }
bool astack_push(ArrayStack *s, double val) {
    if (astack_is_full(s)) return false;
    s->data[++s->top] = val;
    return true;
}
bool astack_pop(ArrayStack *s, double *out) {
    if (astack_is_empty(s)) return false;
    if (out) *out = s->data[s->top];
    s->top--;
    return true;
}
bool astack_peek(const ArrayStack *s, double *out) {
    if (astack_is_empty(s)) return false;
    if (out) *out = s->data[s->top];
    return true;
}

void mmstack_init(MinMaxStack *s) { s->top = -1; }
bool mmstack_push(MinMaxStack *s, double val) {
    if (s->top >= ARRAY_STACK_CAP - 1) return false;
    double new_min = (s->top < 0 || val < s->mins[s->top]) ? val : s->mins[s->top];
    double new_max = (s->top < 0 || val > s->maxs[s->top]) ? val : s->maxs[s->top];
    s->top++;
    s->values[s->top] = val;
    s->mins[s->top] = new_min;
    s->maxs[s->top] = new_max;
    return true;
}
bool mmstack_pop(MinMaxStack *s, double *out) {
    if (s->top < 0) return false;
    if (out) *out = s->values[s->top];
    s->top--;
    return true;
}
bool mmstack_get_min(const MinMaxStack *s, double *out) {
    if (s->top < 0) return false;
    if (out) *out = s->mins[s->top];
    return true;
}
bool mmstack_get_max(const MinMaxStack *s, double *out) {
    if (s->top < 0) return false;
    if (out) *out = s->maxs[s->top];
    return true;
}

bool check_balanced_parentheses(const char *expr, char *detail, size_t detail_sz) {
    if (!expr) {
        if (detail) safe_copy(detail, detail_sz, "Empty input");
        return false;
    }
    char stack[256];
    int top = -1;
    for (int i = 0; expr[i]; i++) {
        char c = expr[i];
        if (c == '(' || c == '[' || c == '{') {
            if (top >= 255) {
                if (detail) safe_copy(detail, detail_sz, "Stack overflow: nesting too deep");
                return false;
            }
            stack[++top] = c;
        } else if (c == ')' || c == ']' || c == '}') {
            if (top < 0) {
                if (detail) snprintf(detail, detail_sz, "Unmatched closing '%c' at index %d", c, i);
                return false;
            }
            char open = stack[top--];
            if ((c == ')' && open != '(') || (c == ']' && open != '[') || (c == '}' && open != '{')) {
                if (detail) snprintf(detail, detail_sz, "Mismatched '%c' with '%c' at index %d", open, c, i);
                return false;
            }
        }
    }
    if (top >= 0) {
        if (detail) snprintf(detail, detail_sz, "Unclosed '%c' remaining on stack", stack[top]);
        return false;
    }
    if (detail) safe_copy(detail, detail_sz, "Balanced: all brackets matched via LIFO stack");
    return true;
}

static int op_precedence(char op) {
    if (op == '^') return 3;
    if (op == '*' || op == '/') return 2;
    if (op == '+' || op == '-') return 1;
    return 0;
}

static bool is_operator(char c) {
    return c == '+' || c == '-' || c == '*' || c == '/' || c == '^';
}

bool infix_to_postfix(const char *infix, char *postfix, size_t postfix_sz, char *err, size_t err_sz) {
    if (!infix || !postfix || postfix_sz < 4) return false;
    char bal_detail[128];
    if (!check_balanced_parentheses(infix, bal_detail, sizeof(bal_detail))) {
        if (err) safe_copy(err, err_sz, bal_detail);
        return false;
    }

    char op_stack[256];
    int top = -1;
    size_t out_pos = 0;
    size_t len = strlen(infix);
    bool expect_operand = true;

    for (size_t i = 0; i < len; i++) {
        char c = infix[i];
        if (isspace((unsigned char)c)) continue;

        if (isdigit((unsigned char)c) || c == '.' || (c == '-' && expect_operand && i + 1 < len && (isdigit((unsigned char)infix[i + 1]) || infix[i + 1] == '.'))) {
            if (out_pos > 0 && out_pos < postfix_sz - 1) postfix[out_pos++] = ' ';
            if (c == '-') {
                if (out_pos < postfix_sz - 1) postfix[out_pos++] = c;
                i++;
            }
            while (i < len && (isdigit((unsigned char)infix[i]) || infix[i] == '.')) {
                if (out_pos < postfix_sz - 1) postfix[out_pos++] = infix[i];
                i++;
            }
            i--;
            expect_operand = false;
        } else if (c == '(') {
            if (top >= 255) {
                if (err) safe_copy(err, err_sz, "Operator stack overflow");
                return false;
            }
            op_stack[++top] = c;
            expect_operand = true;
        } else if (c == ')') {
            while (top >= 0 && op_stack[top] != '(') {
                if (out_pos + 2 < postfix_sz) {
                    postfix[out_pos++] = ' ';
                    postfix[out_pos++] = op_stack[top--];
                } else {
                    top--;
                }
            }
            if (top >= 0 && op_stack[top] == '(') top--;
            expect_operand = false;
        } else if (is_operator(c)) {
            if (expect_operand) {
                if (err) snprintf(err, err_sz, "Unexpected operator '%c' at index %zu", c, i);
                return false;
            }
            while (top >= 0 && op_stack[top] != '(') {
                char top_op = op_stack[top];
                int p_top = op_precedence(top_op);
                int p_cur = op_precedence(c);
                if ((c != '^' && p_top >= p_cur) || (c == '^' && p_top > p_cur)) {
                    if (out_pos + 2 < postfix_sz) {
                        postfix[out_pos++] = ' ';
                        postfix[out_pos++] = op_stack[top--];
                    } else {
                        top--;
                    }
                } else {
                    break;
                }
            }
            op_stack[++top] = c;
            expect_operand = true;
        } else {
            if (err) snprintf(err, err_sz, "Unsupported token '%c' in formula", c);
            return false;
        }
    }

    if (expect_operand && out_pos > 0) {
        if (err) safe_copy(err, err_sz, "Expression ends with an operator");
        return false;
    }

    while (top >= 0) {
        if (out_pos + 2 < postfix_sz) {
            postfix[out_pos++] = ' ';
            postfix[out_pos++] = op_stack[top--];
        } else {
            top--;
        }
    }
    postfix[out_pos] = '\0';
    if (out_pos == 0) {
        if (err) safe_copy(err, err_sz, "Empty expression");
        return false;
    }
    return true;
}

bool evaluate_postfix(const char *postfix, double *result, char *err, size_t err_sz) {
    if (!postfix || !result) return false;
    ArrayStack st;
    astack_init(&st);

    char copy[512];
    safe_copy(copy, sizeof(copy), postfix);
    char *tok = strtok(copy, " ");
    while (tok) {
        if (strlen(tok) == 1 && is_operator(tok[0])) {
            double b = 0, a = 0;
            if (!astack_pop(&st, &b) || !astack_pop(&st, &a)) {
                if (err) safe_copy(err, err_sz, "Malformed expression (insufficient operands)");
                return false;
            }
            double res = 0;
            switch (tok[0]) {
                case '+': res = a + b; break;
                case '-': res = a - b; break;
                case '*': res = a * b; break;
                case '/':
                    if (fabs(b) < 1e-12) {
                        if (err) safe_copy(err, err_sz, "Division by zero");
                        return false;
                    }
                    res = a / b;
                    break;
                case '^': res = pow(a, b); break;
                default: break;
            }
            astack_push(&st, res);
        } else {
            char *endp = NULL;
            double v = strtod(tok, &endp);
            if (endp == tok || *endp != '\0') {
                if (err) snprintf(err, err_sz, "Invalid number '%s'", tok);
                return false;
            }
            astack_push(&st, v);
        }
        tok = strtok(NULL, " ");
    }

    double final_val = 0;
    if (!astack_pop(&st, &final_val) || !astack_is_empty(&st)) {
        if (err) safe_copy(err, err_sz, "Malformed expression (extra operands)");
        return false;
    }
    *result = final_val;
    return true;
}

void solve_tower_of_hanoi(int n, char from_peg, char to_peg, char aux_peg, HanoiMove *moves, int max_moves, int *move_count) {
    if (n <= 0 || !moves || !move_count) return;
    if (n == 1) {
        if (*move_count < max_moves) {
            moves[*move_count].disk = 1;
            moves[*move_count].from_peg = from_peg;
            moves[*move_count].to_peg = to_peg;
            (*move_count)++;
        }
        return;
    }
    solve_tower_of_hanoi(n - 1, from_peg, aux_peg, to_peg, moves, max_moves, move_count);
    if (*move_count < max_moves) {
        moves[*move_count].disk = n;
        moves[*move_count].from_peg = from_peg;
        moves[*move_count].to_peg = to_peg;
        (*move_count)++;
    }
    solve_tower_of_hanoi(n - 1, aux_peg, to_peg, from_peg, moves, max_moves, move_count);
}

typedef struct {
    int n;
    char from, to, aux;
    int stage;
} HanoiFrame;

void solve_tower_of_hanoi_iterative(int n, char from_peg, char to_peg, char aux_peg, HanoiMove *moves, int max_moves, int *move_count) {
    if (n <= 0 || !moves || !move_count) return;
    HanoiFrame stack[256];
    int top = -1;
    stack[++top] = (HanoiFrame){n, from_peg, to_peg, aux_peg, 0};

    while (top >= 0) {
        HanoiFrame cur = stack[top--];
        if (cur.n == 1) {
            if (*move_count < max_moves) {
                moves[*move_count] = (HanoiMove){1, cur.from, cur.to};
                (*move_count)++;
            }
        } else if (cur.stage == 0) {
            if (top + 3 < 256) {
                stack[++top] = (HanoiFrame){cur.n - 1, cur.aux, cur.to, cur.from, 0};
                stack[++top] = (HanoiFrame){cur.n, cur.from, cur.to, cur.aux, 1};
                stack[++top] = (HanoiFrame){cur.n - 1, cur.from, cur.aux, cur.to, 0};
            }
        } else {
            if (*move_count < max_moves) {
                moves[*move_count] = (HanoiMove){cur.n, cur.from, cur.to};
                (*move_count)++;
            }
        }
    }
}

/* =========================================================================
 * UNIT III: QUEUES (Circular Queue, Linked Queue, Deque, Dual Adapters)
 * ========================================================================= */

CircularLogQueue *clog_create(void) {
    CircularLogQueue *q = (CircularLogQueue *)malloc(sizeof(CircularLogQueue));
    if (!q) return NULL;
    clog_clear(q);
    return q;
}

void clog_free(CircularLogQueue *q) { free(q); }

void clog_clear(CircularLogQueue *q) {
    if (!q) return;
    q->front = 0;
    q->rear = -1;
    q->count = 0;
    q->capacity = MAX_LOGS;
    q->total_enqueued = 0;
}

void clog_enqueue(CircularLogQueue *q, ActivityLog log_entry) {
    if (!q) return;
    if (q->count == q->capacity) {
        /* Circular overwrite of oldest entry in O(1) */
        q->front = (q->front + 1) % q->capacity;
        q->count--;
    }
    q->rear = (q->rear + 1) % q->capacity;
    q->buffer[q->rear] = log_entry;
    q->count++;
    q->total_enqueued++;
}

int clog_get_chronological(const CircularLogQueue *q, ActivityLog *out, int max_out) {
    if (!q || !out || max_out <= 0) return 0;
    int to_copy = q->count < max_out ? q->count : max_out;
    for (int i = 0; i < to_copy; i++) {
        int idx = (q->front + i) % q->capacity;
        out[i] = q->buffer[idx];
    }
    return to_copy;
}

LinkedQueue *lq_create(void) {
    LinkedQueue *q = (LinkedQueue *)malloc(sizeof(LinkedQueue));
    if (!q) return NULL;
    q->front = NULL;
    q->rear = NULL;
    q->size = 0;
    return q;
}

void lq_free(LinkedQueue *q) {
    if (!q) return;
    LQNode *curr = q->front;
    while (curr) {
        LQNode *nxt = curr->next;
        free(curr);
        curr = nxt;
    }
    free(q);
}

bool lq_is_empty(const LinkedQueue *q) {
    return !q || q->size == 0;
}

bool lq_enqueue(LinkedQueue *q, int int_val, const char *id, const char *label) {
    if (!q) return false;
    LQNode *node = (LQNode *)malloc(sizeof(LQNode));
    if (!node) return false;
    node->int_val = int_val;
    safe_copy(node->id, sizeof(node->id), id);
    safe_copy(node->label, sizeof(node->label), label);
    node->next = NULL;
    if (!q->rear) {
        q->front = node;
        q->rear = node;
    } else {
        q->rear->next = node;
        q->rear = node;
    }
    q->size++;
    return true;
}

bool lq_dequeue(LinkedQueue *q, int *out_int, char *out_id, size_t id_sz, char *out_label, size_t label_sz) {
    if (!q || !q->front) return false;
    LQNode *tmp = q->front;
    if (out_int) *out_int = tmp->int_val;
    if (out_id) safe_copy(out_id, id_sz, tmp->id);
    if (out_label) safe_copy(out_label, label_sz, tmp->label);
    q->front = tmp->next;
    if (!q->front) q->rear = NULL;
    free(tmp);
    q->size--;
    return true;
}

Deque *deque_create(void) {
    Deque *dq = (Deque *)malloc(sizeof(Deque));
    if (!dq) return NULL;
    dq->front = NULL;
    dq->rear = NULL;
    dq->size = 0;
    return dq;
}

void deque_clear(Deque *dq) {
    if (!dq) return;
    DequeNode *curr = dq->front;
    while (curr) {
        DequeNode *nxt = curr->next;
        free(curr);
        curr = nxt;
    }
    dq->front = NULL;
    dq->rear = NULL;
    dq->size = 0;
}

void deque_free(Deque *dq) {
    if (!dq) return;
    deque_clear(dq);
    free(dq);
}

bool deque_push_front(Deque *dq, const char *id, const char *name, int priority_tag) {
    if (!dq) return false;
    DequeNode *node = (DequeNode *)malloc(sizeof(DequeNode));
    if (!node) return false;
    safe_copy(node->id, sizeof(node->id), id);
    safe_copy(node->name, sizeof(node->name), name);
    node->priority_tag = priority_tag;
    node->prev = NULL;
    node->next = dq->front;
    if (dq->front) dq->front->prev = node;
    else dq->rear = node;
    dq->front = node;
    dq->size++;
    return true;
}

bool deque_push_back(Deque *dq, const char *id, const char *name, int priority_tag) {
    if (!dq) return false;
    DequeNode *node = (DequeNode *)malloc(sizeof(DequeNode));
    if (!node) return false;
    safe_copy(node->id, sizeof(node->id), id);
    safe_copy(node->name, sizeof(node->name), name);
    node->priority_tag = priority_tag;
    node->next = NULL;
    node->prev = dq->rear;
    if (dq->rear) dq->rear->next = node;
    else dq->front = node;
    dq->rear = node;
    dq->size++;
    return true;
}

bool deque_pop_front(Deque *dq, char *out_id, size_t id_sz, char *out_name, size_t name_sz) {
    if (!dq || !dq->front) return false;
    DequeNode *tmp = dq->front;
    if (out_id) safe_copy(out_id, id_sz, tmp->id);
    if (out_name) safe_copy(out_name, name_sz, tmp->name);
    dq->front = tmp->next;
    if (dq->front) dq->front->prev = NULL;
    else dq->rear = NULL;
    free(tmp);
    dq->size--;
    return true;
}

bool deque_pop_back(Deque *dq, char *out_id, size_t id_sz, char *out_name, size_t name_sz) {
    if (!dq || !dq->rear) return false;
    DequeNode *tmp = dq->rear;
    if (out_id) safe_copy(out_id, id_sz, tmp->id);
    if (out_name) safe_copy(out_name, name_sz, tmp->name);
    dq->rear = tmp->prev;
    if (dq->rear) dq->rear->next = NULL;
    else dq->front = NULL;
    free(tmp);
    dq->size--;
    return true;
}

StackViaTwoQueues *s2q_create(void) {
    StackViaTwoQueues *s = (StackViaTwoQueues *)malloc(sizeof(StackViaTwoQueues));
    if (!s) return NULL;
    s->q1 = lq_create();
    s->q2 = lq_create();
    return s;
}

void s2q_free(StackViaTwoQueues *s) {
    if (!s) return;
    lq_free(s->q1);
    lq_free(s->q2);
    free(s);
}

bool s2q_push(StackViaTwoQueues *s, int val, const char *label) {
    if (!s) return false;
    if (!lq_enqueue(s->q2, val, "", label)) return false;
    int v = 0;
    char lbl[MAX_NAME_LEN];
    while (!lq_is_empty(s->q1)) {
        lq_dequeue(s->q1, &v, NULL, 0, lbl, sizeof(lbl));
        lq_enqueue(s->q2, v, "", lbl);
    }
    LinkedQueue *tmp = s->q1;
    s->q1 = s->q2;
    s->q2 = tmp;
    return true;
}

bool s2q_pop(StackViaTwoQueues *s, int *out_val, char *out_label, size_t lsz) {
    if (!s) return false;
    return lq_dequeue(s->q1, out_val, NULL, 0, out_label, lsz);
}

void q2s_init(QueueViaTwoStacks *q) {
    astack_init(&q->s_in);
    astack_init(&q->s_out);
}

bool q2s_enqueue(QueueViaTwoStacks *q, double val) {
    return astack_push(&q->s_in, val);
}

bool q2s_dequeue(QueueViaTwoStacks *q, double *out) {
    if (astack_is_empty(&q->s_out)) {
        double v;
        while (astack_pop(&q->s_in, &v)) {
            astack_push(&q->s_out, v);
        }
    }
    return astack_pop(&q->s_out, out);
}
