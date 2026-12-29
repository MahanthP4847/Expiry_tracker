#ifndef COMMON_H
#define COMMON_H

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdbool.h>
#include <time.h>
#include <ctype.h>

#ifdef _WIN32
#include <windows.h>
#endif

#define MAX_CATEGORY_LEN 32
#define MAX_NAME_LEN 64
#define MAX_NOTES_LEN 128
#define MAX_BUDGETS 32
#define MAX_LOGS 200
#define ID_LEN 16
#define XOR_KEY 0x5A

static inline void copy_text(char *dst, size_t size, const char *src) {
    if (!dst || size == 0) return;
    size_t i = 0;
    if (src) while (src[i] && i + 1 < size) { dst[i] = src[i]; i++; }
    dst[i] = '\0';
}

static inline void strip_eol(char *s) {
    size_t len = strlen(s);
    while (len > 0 && (s[len - 1] == '\n' || s[len - 1] == '\r')) s[--len] = '\0';
}

static inline int text_case_cmp(const char *a, const char *b) {
    while (*a && *b) {
        int ca = tolower((unsigned char)*a);
        int cb = tolower((unsigned char)*b);
        if (ca != cb) return ca - cb;
        a++;
        b++;
    }
    return tolower((unsigned char)*a) - tolower((unsigned char)*b);
}

static inline void text_to_lower(char *dst, const char *src) {
    while (*src) *dst++ = (char)tolower((unsigned char)*src++);
    *dst = '\0';
}

typedef struct {
    int day;
    int month;
    int year;
} Date;

typedef enum {
    TYPE_SOLID,
    TYPE_LIQUID,
    TYPE_PIECE
} ItemType;

typedef enum {
    UNIT_KG,
    UNIT_G,
    UNIT_L,
    UNIT_ML,
    UNIT_PIECE
} UnitType;

typedef enum {
    ALERT_SAFE,
    ALERT_WARNING,
    ALERT_CRITICAL,
    ALERT_EXPIRED
} AlertCategory;

typedef struct {
    char id[ID_LEN];
    char name[MAX_NAME_LEN];
    char category[MAX_CATEGORY_LEN];
    ItemType type;
    UnitType unit;
    Date purchase_date;
    Date mfg_date;
    Date expiry_date;
    int shelf_life_val;
    char shelf_life_unit[8];
    double qty_purchased;
    double qty_remaining;
    double price_per_unit;
    double selling_price;
    double total_cost;
    double qty_consumed;
    double qty_wasted;
    double qty_sold;
    double discount_amount;
    double money_spent;
    double money_wasted;
    double money_consumed;
    double cogs;
    double net_revenue;
    char notes[MAX_NOTES_LEN];
    int is_favorite;
} Item;

typedef struct {
    char category[MAX_CATEGORY_LEN];
    double budget_limit;
    double spent_amount;
} CategoryBudget;

typedef struct {
    char timestamp[20];
    char description[128];
} ActivityLog;

typedef enum {
    OP_NONE,
    OP_ADD,
    OP_EDIT,
    OP_DELETE,
    OP_CONSUME,
    OP_WASTE
} OpType;

typedef struct {
    OpType type;
    Item prev_item;
    int index;
} UndoState;

struct DoublyLinkedList;
struct UndoStack;
struct CircularLogQueue;
struct Deque;
struct ChainHashTable;
struct TrieNode;
struct SplayNode;
struct InventoryGraph;

typedef struct {
    Item *items;
    int count;
    int capacity;
    CategoryBudget budgets[MAX_BUDGETS];
    int budget_count;
    ActivityLog logs[MAX_LOGS];
    int log_count;
    UndoState undo;
    bool encryption_enabled;

    struct DoublyLinkedList *dll;
    struct UndoStack *undo_stack;
    struct UndoStack *redo_stack;
    struct CircularLogQueue *log_queue;
    struct Deque *restock_deque;
    struct ChainHashTable *id_hash;
    struct TrieNode *name_trie;
    struct SplayNode *access_cache;
    struct InventoryGraph *pairing_graph;
} Inventory;

#endif
