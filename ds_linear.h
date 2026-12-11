#ifndef DS_LINEAR_H
#define DS_LINEAR_H

#include "common.h"

/* =========================================================================
 * UNIT I: LINKED LISTS (Doubly, Singly, Circular, Sparse Matrix)
 * ========================================================================= */

typedef struct DLLNode {
    Item data;
    struct DLLNode *prev;
    struct DLLNode *next;
} DLLNode;

typedef struct DoublyLinkedList {
    DLLNode *head;
    DLLNode *tail;
    int size;
} DoublyLinkedList;

DoublyLinkedList *dll_create(void);
void dll_free(DoublyLinkedList *list);
void dll_clear(DoublyLinkedList *list);
bool dll_push_back(DoublyLinkedList *list, Item item);
bool dll_push_front(DoublyLinkedList *list, Item item);
bool dll_delete_by_id(DoublyLinkedList *list, const char *id);
DLLNode *dll_search_by_id(const DoublyLinkedList *list, const char *id);
void dll_reverse_iterative(DoublyLinkedList *list);
void dll_reverse_recursive(DoublyLinkedList *list);
void dll_merge_sort(DoublyLinkedList *list, const char *by_field, bool ascending, Date ref_date);
void dll_split_halves(DoublyLinkedList *src, DoublyLinkedList *first_half, DoublyLinkedList *second_half);

typedef struct SLLNode {
    char id[ID_LEN];
    char name[MAX_NAME_LEN];
    long days_left;
    struct SLLNode *next;
} SLLNode;

typedef struct SinglyLinkedList {
    SLLNode *head;
    int size;
} SinglyLinkedList;

SinglyLinkedList *sll_create(void);
void sll_free(SinglyLinkedList *list);
bool sll_push_back(SinglyLinkedList *list, const char *id, const char *name, long days_left);
SLLNode *sll_search(const SinglyLinkedList *list, const char *key);
void sll_reverse_iterative(SinglyLinkedList *list);
void sll_reverse_recursive(SinglyLinkedList *list);
bool sll_detect_cycle(const SinglyLinkedList *list, char *loop_node_id, size_t id_sz);

typedef struct CLLNode {
    char label[MAX_NAME_LEN];
    struct CLLNode *next;
} CLLNode;

typedef struct CircularLinkedList {
    CLLNode *tail;
    int size;
} CircularLinkedList;

CircularLinkedList *cll_create(void);
void cll_free(CircularLinkedList *list);
bool cll_insert(CircularLinkedList *list, const char *label);
void cll_josephus_audit(CircularLinkedList *list, int k, char *trace_out, size_t trace_sz, char *survivor_out, size_t surv_sz);

typedef struct SparseNode {
    int row;
    int col;
    char row_label[MAX_CATEGORY_LEN];
    double value;
    struct SparseNode *next;
} SparseNode;

typedef struct SparseMatrix {
    int rows;
    int cols;
    int non_zero_count;
    SparseNode *head;
} SparseMatrix;

SparseMatrix *sparse_create(int rows, int cols);
void sparse_free(SparseMatrix *sm);
bool sparse_add_value(SparseMatrix *sm, int row, int col, const char *row_label, double val);

/* =========================================================================
 * UNIT II: STACKS (Linked Undo/Redo, Array Stack, MinMax, Expressions, Hanoi)
 * ========================================================================= */

typedef struct UndoFrame {
    OpType type;
    Item before_item;
    Item after_item;
    int index;
    char summary[128];
    struct UndoFrame *next;
} UndoFrame;

typedef struct UndoStack {
    UndoFrame *top;
    int size;
    int max_depth;
} UndoStack;

UndoStack *undo_stack_create(int max_depth);
void undo_stack_free(UndoStack *st);
void undo_stack_clear(UndoStack *st);
bool undo_stack_push(UndoStack *st, OpType type, Item before_item, Item after_item, int index, const char *summary);
bool undo_stack_pop(UndoStack *st, UndoFrame *out_frame);
const UndoFrame *undo_stack_peek(const UndoStack *st);

#define ARRAY_STACK_CAP 256

typedef struct {
    double data[ARRAY_STACK_CAP];
    int top;
} ArrayStack;

void astack_init(ArrayStack *s);
bool astack_is_empty(const ArrayStack *s);
bool astack_is_full(const ArrayStack *s);
bool astack_push(ArrayStack *s, double val);
bool astack_pop(ArrayStack *s, double *out);
bool astack_peek(const ArrayStack *s, double *out);

typedef struct {
    double values[ARRAY_STACK_CAP];
    double mins[ARRAY_STACK_CAP];
    double maxs[ARRAY_STACK_CAP];
    int top;
} MinMaxStack;

void mmstack_init(MinMaxStack *s);
bool mmstack_push(MinMaxStack *s, double val);
bool mmstack_pop(MinMaxStack *s, double *out);
bool mmstack_get_min(const MinMaxStack *s, double *out);
bool mmstack_get_max(const MinMaxStack *s, double *out);

bool check_balanced_parentheses(const char *expr, char *detail, size_t detail_sz);
bool infix_to_postfix(const char *infix, char *postfix, size_t postfix_sz, char *err, size_t err_sz);
bool evaluate_postfix(const char *postfix, double *result, char *err, size_t err_sz);

typedef struct {
    int disk;
    char from_peg;
    char to_peg;
} HanoiMove;

void solve_tower_of_hanoi(int n, char from_peg, char to_peg, char aux_peg, HanoiMove *moves, int max_moves, int *move_count);
void solve_tower_of_hanoi_iterative(int n, char from_peg, char to_peg, char aux_peg, HanoiMove *moves, int max_moves, int *move_count);

/* =========================================================================
 * UNIT III: QUEUES (Circular Array Queue, Linked Queue, Deque, Dual Adapters)
 * ========================================================================= */

typedef struct CircularLogQueue {
    ActivityLog buffer[MAX_LOGS];
    int front;
    int rear;
    int count;
    int capacity;
    long total_enqueued;
} CircularLogQueue;

CircularLogQueue *clog_create(void);
void clog_free(CircularLogQueue *q);
void clog_clear(CircularLogQueue *q);
void clog_enqueue(CircularLogQueue *q, ActivityLog log_entry);
int clog_get_chronological(const CircularLogQueue *q, ActivityLog *out, int max_out);

typedef struct LQNode {
    int int_val;
    char id[ID_LEN];
    char label[MAX_NAME_LEN];
    struct LQNode *next;
} LQNode;

typedef struct LinkedQueue {
    LQNode *front;
    LQNode *rear;
    int size;
} LinkedQueue;

LinkedQueue *lq_create(void);
void lq_free(LinkedQueue *q);
bool lq_enqueue(LinkedQueue *q, int int_val, const char *id, const char *label);
bool lq_dequeue(LinkedQueue *q, int *out_int, char *out_id, size_t id_sz, char *out_label, size_t label_sz);
bool lq_is_empty(const LinkedQueue *q);

typedef struct DequeNode {
    char id[ID_LEN];
    char name[MAX_NAME_LEN];
    int priority_tag; /* 1 = Urgent/Front, 0 = Routine/Back */
    struct DequeNode *prev;
    struct DequeNode *next;
} DequeNode;

typedef struct Deque {
    DequeNode *front;
    DequeNode *rear;
    int size;
} Deque;

Deque *deque_create(void);
void deque_free(Deque *dq);
void deque_clear(Deque *dq);
bool deque_push_front(Deque *dq, const char *id, const char *name, int priority_tag);
bool deque_push_back(Deque *dq, const char *id, const char *name, int priority_tag);
bool deque_pop_front(Deque *dq, char *out_id, size_t id_sz, char *out_name, size_t name_sz);
bool deque_pop_back(Deque *dq, char *out_id, size_t id_sz, char *out_name, size_t name_sz);

/* Part A: Stack using Two Queues & Queue using Two Stacks */
typedef struct {
    LinkedQueue *q1;
    LinkedQueue *q2;
} StackViaTwoQueues;

StackViaTwoQueues *s2q_create(void);
void s2q_free(StackViaTwoQueues *s);
bool s2q_push(StackViaTwoQueues *s, int val, const char *label);
bool s2q_pop(StackViaTwoQueues *s, int *out_val, char *out_label, size_t lsz);

typedef struct {
    ArrayStack s_in;
    ArrayStack s_out;
} QueueViaTwoStacks;

void q2s_init(QueueViaTwoStacks *q);
bool q2s_enqueue(QueueViaTwoStacks *q, double val);
bool q2s_dequeue(QueueViaTwoStacks *q, double *out);

#endif /* DS_LINEAR_H */
