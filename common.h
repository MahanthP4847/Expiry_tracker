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
    char shelf_life_unit[8];    /* "Days", "Months", "Years" */
    double qty_purchased;
    double qty_remaining;
    double price_per_unit;      /* Cost price per unit */
    double selling_price;       /* Retail selling price per unit */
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
    int is_favorite;            /* 1 = Yes, 0 = No */
} Item;

typedef struct {
    char category[MAX_CATEGORY_LEN];
    double budget_limit;
    double spent_amount;
} CategoryBudget;

typedef struct {
    char timestamp[20];         /* "YYYY-MM-DD HH:MM:SS" */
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

/* Forward declarations of CS233AI Data Structure engines */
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

    /* Integrated CS233AI Data Structures */
    struct DoublyLinkedList *dll;        /* Unit I: Doubly Linked List of Items */
    struct UndoStack *undo_stack;        /* Unit II: Multi-level Undo Stack (Linked) */
    struct UndoStack *redo_stack;        /* Unit II: Multi-level Redo Stack (Linked) */
    struct CircularLogQueue *log_queue;  /* Unit III: O(1) Circular Queue for Audit Logs */
    struct Deque *restock_deque;         /* Unit III: Double-Ended Restock Queue */
    struct ChainHashTable *id_hash;      /* Unit V: Open Hashing O(1) ID Index */
    struct TrieNode *name_trie;          /* Unit V: Trie Prefix Tree for Autocomplete */
    struct SplayNode *access_cache;      /* Unit V: Splay Tree for Frequent Access Cache */
    struct InventoryGraph *pairing_graph;/* Unit V: Item Pairing & Dependency Graph */
} Inventory;

#endif /* COMMON_H */
