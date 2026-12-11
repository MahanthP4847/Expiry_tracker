#ifndef DS_TREES_H
#define DS_TREES_H

#include "common.h"

/* =========================================================================
 * UNIT IV: BINARY SEARCH TREE (BST), METRICS, TRAVERSALS, LCA
 * ========================================================================= */

typedef struct BSTNode {
    long key;                    /* Primary key (e.g., days remaining) */
    char id[ID_LEN];
    char name[MAX_NAME_LEN];
    double cost;
    struct BSTNode *left;
    struct BSTNode *right;
} BSTNode;

BSTNode *bst_insert(BSTNode *root, long key, const char *id, const char *name, double cost);
BSTNode *bst_delete(BSTNode *root, long key, const char *id);
BSTNode *bst_search_by_id(BSTNode *root, const char *id);
BSTNode *bst_search_by_key(BSTNode *root, long key);
void bst_free(BSTNode *root);

int bst_height(const BSTNode *root);
int bst_node_depth(const BSTNode *root, const char *id, int depth);
int bst_count_nodes(const BSTNode *root);
int bst_count_leaves(const BSTNode *root);
int bst_count_internal(const BSTNode *root);
const BSTNode *bst_lca_by_ids(const BSTNode *root, const char *id1, const char *id2);

void bst_preorder(const BSTNode *root, char *out_buf, size_t buf_sz);
void bst_inorder(const BSTNode *root, char *out_buf, size_t buf_sz);
void bst_postorder(const BSTNode *root, char *out_buf, size_t buf_sz);
void bst_level_order(const BSTNode *root, char *out_buf, size_t buf_sz);
void bst_morris_inorder(BSTNode *root, char *out_buf, size_t buf_sz);

/* =========================================================================
 * UNIT IV: EXPRESSION TREE, N-ARY->BINARY (LCRS), THREADED BST
 * ========================================================================= */

typedef struct ExprTreeNode {
    char token[32];
    bool is_op;
    struct ExprTreeNode *left;
    struct ExprTreeNode *right;
} ExprTreeNode;

ExprTreeNode *expr_tree_build_from_postfix(const char *postfix);
double expr_tree_eval(const ExprTreeNode *root, bool *ok);
void expr_tree_preorder(const ExprTreeNode *root, char *out, size_t sz);
void expr_tree_inorder(const ExprTreeNode *root, char *out, size_t sz);
void expr_tree_postorder(const ExprTreeNode *root, char *out, size_t sz);
void expr_tree_free(ExprTreeNode *root);

#define MAX_NARY_CHILDREN 16

typedef struct NaryNode {
    char label[MAX_NAME_LEN];
    char meta[32];
    struct NaryNode *children[MAX_NARY_CHILDREN];
    int child_count;
} NaryNode;

typedef struct LCRSNode {
    char label[MAX_NAME_LEN];
    char meta[32];
    struct LCRSNode *first_child;   /* Left child in binary tree */
    struct LCRSNode *next_sibling;  /* Right child in binary tree */
} LCRSNode;

NaryNode *nary_create_node(const char *label, const char *meta);
bool nary_add_child(NaryNode *parent, NaryNode *child);
void nary_free(NaryNode *root);
LCRSNode *nary_to_lcrs_binary(const NaryNode *root);
void lcrs_free(LCRSNode *root);

typedef struct ThreadedNode {
    double key;
    char id[ID_LEN];
    char name[MAX_NAME_LEN];
    struct ThreadedNode *left;
    struct ThreadedNode *right;
    bool right_threaded;
} ThreadedNode;

ThreadedNode *tbt_insert(ThreadedNode *root, double key, const char *id, const char *name);
void tbt_inorder(const ThreadedNode *root, char *out, size_t sz);
void tbt_free(ThreadedNode *root);

/* =========================================================================
 * UNIT V: BINARY HEAP (Min-Heap FEFO & Max-Heap Cost/Waste) + HEAP SORT
 * ========================================================================= */

typedef struct {
    int item_idx;
    char id[ID_LEN];
    char name[MAX_NAME_LEN];
    double key;
    long days_left;
} HeapEntry;

typedef struct {
    HeapEntry *data;
    int size;
    int capacity;
    bool is_min_heap;
} BinaryHeap;

BinaryHeap *heap_create(int capacity, bool is_min_heap);
void heap_free(BinaryHeap *h);
bool heap_push(BinaryHeap *h, HeapEntry entry);
bool heap_pop(BinaryHeap *h, HeapEntry *out);
bool heap_peek(const BinaryHeap *h, HeapEntry *out);
void heap_sort_items(Item *arr, int n, const char *by_field, bool ascending, Date ref_date);

/* =========================================================================
 * UNIT V: AVL TREE (Self-Balancing BST with Rotations)
 * ========================================================================= */

typedef struct AVLNode {
    long key;
    char id[ID_LEN];
    char name[MAX_NAME_LEN];
    int height;
    struct AVLNode *left;
    struct AVLNode *right;
} AVLNode;

AVLNode *avl_insert(AVLNode *node, long key, const char *id, const char *name, char *rot_log, size_t log_sz);
int avl_height(const AVLNode *n);
int avl_balance_factor(const AVLNode *n);
void avl_free(AVLNode *node);

/* =========================================================================
 * UNIT V: SPLAY TREE (Cache Simulation for Frequently Accessed Items)
 * ========================================================================= */

typedef struct SplayNode {
    char id[ID_LEN];
    char name[MAX_NAME_LEN];
    double price;
    int access_count;
    struct SplayNode *left;
    struct SplayNode *right;
} SplayNode;

SplayNode *splay_access(SplayNode *root, const char *id, const char *name, double price, bool *was_hit);
SplayNode *splay_delete(SplayNode *root, const char *id);
void splay_free(SplayNode *root);

/* =========================================================================
 * UNIT V: TRIE (Prefix Tree for Dictionary & Live Autocomplete)
 * ========================================================================= */

typedef struct TrieNode {
    char ch;
    bool is_end;
    char item_id[ID_LEN];
    char full_name[MAX_NAME_LEN];
    char category[MAX_CATEGORY_LEN];
    struct TrieNode *first_child;
    struct TrieNode *next_sibling;
} TrieNode;

TrieNode *trie_create(void);
void trie_free(TrieNode *root);
void trie_insert(TrieNode *root, const char *word, const char *item_id, const char *category);
int trie_autocomplete(const TrieNode *root, const char *prefix, char out_ids[][ID_LEN], char out_names[][MAX_NAME_LEN], char out_cats[][MAX_CATEGORY_LEN], int max_results);

/* =========================================================================
 * UNIT V: B+ TREE (Order 4 Block Index + Linked Leaf Range Queries)
 * ========================================================================= */

#define BPLUS_ORDER 4
#define BPLUS_MAX_KEYS (BPLUS_ORDER - 1)

typedef struct BPlusNode {
    bool is_leaf;
    int num_keys;
    int keys[BPLUS_ORDER];                 /* Up to 3 keys, 1 temp slot during split */
    char ids[BPLUS_ORDER][ID_LEN];
    char names[BPLUS_ORDER][MAX_NAME_LEN];
    struct BPlusNode *children[BPLUS_ORDER + 1];
    struct BPlusNode *next_leaf;
} BPlusNode;

typedef struct {
    BPlusNode *root;
    int count;
} BPlusTree;

BPlusTree *bplus_create(void);
void bplus_free(BPlusTree *tree);
void bplus_insert(BPlusTree *tree, int key, const char *id, const char *name);
int bplus_range_search(const BPlusTree *tree, int min_key, int max_key, int *out_keys, char out_ids[][ID_LEN], char out_names[][MAX_NAME_LEN], int max_out);

#endif /* DS_TREES_H */
