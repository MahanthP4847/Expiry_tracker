#include "inventory.h"
#include "date_utils.h"
#include "item.h"
#include <stdarg.h>

static int case_insensitive_compare(const char *s1, const char *s2) {
    while (*s1 && *s2) {
        int c1 = tolower((unsigned char)*s1);
        int c2 = tolower((unsigned char)*s2);
        if (c1 != c2) return c1 - c2;
        s1++;
        s2++;
    }
    return tolower((unsigned char)*s1) - tolower((unsigned char)*s2);
}

void init_inventory(Inventory *inv) {
    inv->count = 0;
    inv->capacity = 16;
    inv->items = (Item *)malloc((size_t)inv->capacity * sizeof(Item));
    inv->budget_count = 0;
    inv->log_count = 0;
    inv->undo.type = OP_NONE;
    inv->undo.index = -1;
    inv->encryption_enabled = false;

    inv->dll = dll_create();
    inv->undo_stack = undo_stack_create(50);
    inv->redo_stack = undo_stack_create(50);
    inv->log_queue = clog_create();
    inv->restock_deque = deque_create();
    inv->id_hash = cht_create();
    inv->name_trie = trie_create();
    inv->access_cache = NULL;
    inv->pairing_graph = graph_create();
}

void free_inventory(Inventory *inv) {
    if (inv->items) {
        free(inv->items);
        inv->items = NULL;
    }
    inv->count = 0;
    inv->capacity = 0;

    dll_free(inv->dll);               inv->dll = NULL;
    undo_stack_free(inv->undo_stack); inv->undo_stack = NULL;
    undo_stack_free(inv->redo_stack); inv->redo_stack = NULL;
    clog_free(inv->log_queue);        inv->log_queue = NULL;
    deque_free(inv->restock_deque);   inv->restock_deque = NULL;
    cht_free(inv->id_hash);           inv->id_hash = NULL;
    trie_free(inv->name_trie);        inv->name_trie = NULL;
    splay_free(inv->access_cache);    inv->access_cache = NULL;
    graph_free(inv->pairing_graph);   inv->pairing_graph = NULL;
}

void rebuild_inventory_indices(Inventory *inv) {
    if (!inv) return;
    Date today = get_current_date();

    if (inv->dll) dll_clear(inv->dll);
    if (inv->id_hash) cht_clear(inv->id_hash);
    if (inv->name_trie) {
        trie_free(inv->name_trie);
        inv->name_trie = trie_create();
    }
    if (inv->restock_deque) deque_clear(inv->restock_deque);

    for (int i = 0; i < inv->count; i++) {
        Item *it = &inv->items[i];
        if (inv->dll) dll_push_back(inv->dll, *it);
        if (inv->id_hash) cht_put(inv->id_hash, it->id, it->name, i);
        if (inv->name_trie) trie_insert(inv->name_trie, it->name, it->id, it->category);
        if (inv->pairing_graph) graph_add_vertex(inv->pairing_graph, it->id, it->name, it->category);

        if (inv->restock_deque) {
            AlertCategory alert = get_alert_category(it, today);
            bool low_stock = (it->qty_purchased > 0 && it->qty_remaining <= it->qty_purchased * 0.15);
            if (alert == ALERT_EXPIRED || alert == ALERT_CRITICAL) {
                deque_push_front(inv->restock_deque, it->id, it->name, 1);
            } else if (alert == ALERT_WARNING || low_stock) {
                deque_push_back(inv->restock_deque, it->id, it->name, 0);
            }
        }
    }
}

static bool ensure_capacity(Inventory *inv) {
    if (inv->count < inv->capacity) return true;
    int new_cap = inv->capacity > 0 ? inv->capacity * 2 : 16;
    Item *temp = (Item *)realloc(inv->items, (size_t)new_cap * sizeof(Item));
    if (!temp) return false;
    inv->items = temp;
    inv->capacity = new_cap;
    return true;
}

bool access_item_in_cache(Inventory *inv, const char *id, bool *was_hit) {
    if (!inv || !id) return false;
    int idx = find_item_index(inv, id);
    if (idx == -1) return false;
    bool hit = false;
    inv->access_cache = splay_access(inv->access_cache, inv->items[idx].id, inv->items[idx].name, inv->items[idx].price_per_unit, &hit);
    if (was_hit) *was_hit = hit;
    return true;
}

bool add_item(Inventory *inv, Item item) {
    if (!ensure_capacity(inv)) return false;

    recalculate_item_financials(&item);
    int idx = inv->count;
    inv->items[idx] = item;
    inv->count++;

    inv->undo.type = OP_ADD;
    inv->undo.prev_item = item;
    inv->undo.index = idx;

    char summary[128];
    snprintf(summary, sizeof(summary), "Added %s (%s)", item.name, item.id);
    undo_stack_push(inv->undo_stack, OP_ADD, item, item, idx, summary);
    undo_stack_clear(inv->redo_stack);

    rebuild_inventory_indices(inv);
    access_item_in_cache(inv, item.id, NULL);
    update_category_spending(inv);
    log_activity(inv, "Added item: %s (%s)", item.name, item.id);
    return true;
}

bool edit_item(Inventory *inv, const char *id, Item new_details) {
    int idx = find_item_index(inv, id);
    if (idx == -1) return false;

    Item before = inv->items[idx];
    strncpy(new_details.id, before.id, ID_LEN - 1);
    new_details.id[ID_LEN - 1] = '\0';
    recalculate_item_financials(&new_details);

    inv->items[idx] = new_details;

    inv->undo.type = OP_EDIT;
    inv->undo.prev_item = before;
    inv->undo.index = idx;

    char summary[128];
    snprintf(summary, sizeof(summary), "Edited %s (%s)", new_details.name, new_details.id);
    undo_stack_push(inv->undo_stack, OP_EDIT, before, new_details, idx, summary);
    undo_stack_clear(inv->redo_stack);

    rebuild_inventory_indices(inv);
    access_item_in_cache(inv, new_details.id, NULL);
    update_category_spending(inv);
    log_activity(inv, "Edited item: %s (%s)", new_details.name, new_details.id);
    return true;
}

bool delete_item(Inventory *inv, const char *id) {
    int idx = find_item_index(inv, id);
    if (idx == -1) return false;

    Item before = inv->items[idx];
    inv->undo.type = OP_DELETE;
    inv->undo.prev_item = before;
    inv->undo.index = idx;

    char summary[128];
    snprintf(summary, sizeof(summary), "Deleted %s (%s)", before.name, before.id);
    undo_stack_push(inv->undo_stack, OP_DELETE, before, before, idx, summary);
    undo_stack_clear(inv->redo_stack);

    log_activity(inv, "Deleted item: %s (%s)", before.name, before.id);

    for (int i = idx; i < inv->count - 1; i++) {
        inv->items[i] = inv->items[i + 1];
    }
    inv->count--;

    inv->access_cache = splay_delete(inv->access_cache, before.id);
    rebuild_inventory_indices(inv);
    update_category_spending(inv);
    return true;
}

bool record_item_consumption(Inventory *inv, const char *id, double qty) {
    int idx = find_item_index(inv, id);
    if (idx == -1) return false;
    if (qty <= 0 || qty > inv->items[idx].qty_remaining + 1e-9) return false;

    Item before = inv->items[idx];
    inv->items[idx].qty_consumed += qty;
    recalculate_item_financials(&inv->items[idx]);
    Item after = inv->items[idx];

    inv->undo.type = OP_CONSUME;
    inv->undo.prev_item = before;
    inv->undo.index = idx;

    char summary[128];
    snprintf(summary, sizeof(summary), "Consumed %.2f %s of %s", qty, get_unit_type_str(after.unit), after.name);
    undo_stack_push(inv->undo_stack, OP_CONSUME, before, after, idx, summary);
    undo_stack_clear(inv->redo_stack);

    rebuild_inventory_indices(inv);
    access_item_in_cache(inv, id, NULL);
    log_activity(inv, "Logged consumption: %.2f %s of %s (%s)", qty, get_unit_type_str(after.unit), after.name, id);
    return true;
}

bool record_item_dispatch(Inventory *inv, const char *id, double qty) {
    int idx = find_item_index(inv, id);
    if (idx == -1) return false;
    if (qty <= 0 || qty > inv->items[idx].qty_remaining + 1e-9) return false;

    Item before = inv->items[idx];
    inv->items[idx].qty_consumed += qty;
    recalculate_item_financials(&inv->items[idx]);
    Item after = inv->items[idx];

    inv->undo.type = OP_CONSUME;
    inv->undo.prev_item = before;
    inv->undo.index = idx;

    char summary[128];
    snprintf(summary, sizeof(summary), "Dispatched %.2f %s of %s", qty, get_unit_type_str(after.unit), after.name);
    undo_stack_push(inv->undo_stack, OP_CONSUME, before, after, idx, summary);
    undo_stack_clear(inv->redo_stack);

    rebuild_inventory_indices(inv);
    access_item_in_cache(inv, id, NULL);
    log_activity(inv, "Dispatched: %.2f %s of %s (%s)", qty, get_unit_type_str(after.unit), after.name, id);
    return true;
}

bool record_item_waste(Inventory *inv, const char *id, double qty) {
    int idx = find_item_index(inv, id);
    if (idx == -1) return false;
    if (qty <= 0 || qty > inv->items[idx].qty_remaining + 1e-9) return false;

    Item before = inv->items[idx];
    inv->items[idx].qty_wasted += qty;
    recalculate_item_financials(&inv->items[idx]);
    Item after = inv->items[idx];

    inv->undo.type = OP_WASTE;
    inv->undo.prev_item = before;
    inv->undo.index = idx;

    char summary[128];
    snprintf(summary, sizeof(summary), "Wasted %.2f %s of %s", qty, get_unit_type_str(after.unit), after.name);
    undo_stack_push(inv->undo_stack, OP_WASTE, before, after, idx, summary);
    undo_stack_clear(inv->redo_stack);

    rebuild_inventory_indices(inv);
    access_item_in_cache(inv, id, NULL);
    log_activity(inv, "Logged waste: %.2f %s of %s (%s)", qty, get_unit_type_str(after.unit), after.name, id);
    return true;
}

bool record_item_sale(Inventory *inv, const char *id, double qty, double discount) {
    int idx = find_item_index(inv, id);
    if (idx == -1) return false;
    if (qty <= 0 || qty > inv->items[idx].qty_remaining + 1e-9) return false;
    if (discount < 0) discount = 0;

    Item before = inv->items[idx];
    inv->items[idx].qty_sold += qty;
    inv->items[idx].discount_amount += discount;
    recalculate_item_financials(&inv->items[idx]);
    Item after = inv->items[idx];

    inv->undo.type = OP_CONSUME;
    inv->undo.prev_item = before;
    inv->undo.index = idx;

    char summary[128];
    snprintf(summary, sizeof(summary), "Sold %.2f %s of %s", qty, get_unit_type_str(after.unit), after.name);
    undo_stack_push(inv->undo_stack, OP_CONSUME, before, after, idx, summary);
    undo_stack_clear(inv->redo_stack);

    rebuild_inventory_indices(inv);
    access_item_in_cache(inv, id, NULL);
    log_activity(inv, "Sold %.2f %s of %s (%s) [Disc: Rs.%.2f]", qty, get_unit_type_str(after.unit), after.name, id, discount);
    return true;
}

bool record_item_restock(Inventory *inv, const char *id, double add_qty, double new_cost_price) {
    int idx = find_item_index(inv, id);
    if (idx == -1 || add_qty <= 0) return false;

    Item before = inv->items[idx];
    inv->items[idx].qty_purchased += add_qty;
    if (new_cost_price >= 0) inv->items[idx].price_per_unit = new_cost_price;
    recalculate_item_financials(&inv->items[idx]);
    Item after = inv->items[idx];

    inv->undo.type = OP_EDIT;
    inv->undo.prev_item = before;
    inv->undo.index = idx;

    char summary[128];
    snprintf(summary, sizeof(summary), "Restocked +%.2f %s of %s", add_qty, get_unit_type_str(after.unit), after.name);
    undo_stack_push(inv->undo_stack, OP_EDIT, before, after, idx, summary);
    undo_stack_clear(inv->redo_stack);

    rebuild_inventory_indices(inv);
    update_category_spending(inv);
    access_item_in_cache(inv, id, NULL);
    log_activity(inv, "Restocked +%.2f %s of %s (%s)", add_qty, get_unit_type_str(after.unit), after.name, id);
    return true;
}

int find_item_index(const Inventory *inv, const char *id) {
    if (!inv || !id || !*id) return -1;
    if (inv->id_hash && inv->id_hash->count == inv->count) {
        int idx = cht_get(inv->id_hash, id, NULL);
        if (idx >= 0 && idx < inv->count && strcmp(inv->items[idx].id, id) == 0) {
            return idx;
        }
    }
    for (int i = 0; i < inv->count; i++) {
        if (strcmp(inv->items[i].id, id) == 0) return i;
    }
    return -1;
}

void generate_unique_id(const Inventory *inv, char *dest, size_t size) {
    int current_num = 1;
    char temp[ID_LEN];
    while (true) {
        snprintf(temp, sizeof(temp), "ITEM%04d", current_num);
        if (find_item_index(inv, temp) == -1) {
            strncpy(dest, temp, size - 1);
            dest[size - 1] = '\0';
            break;
        }
        current_num++;
    }
}

int detect_duplicate_item(const Inventory *inv, const char *name) {
    for (int i = 0; i < inv->count; i++) {
        if (case_insensitive_compare(inv->items[i].name, name) == 0) return i;
    }
    return -1;
}

bool toggle_favorite(Inventory *inv, const char *id) {
    int idx = find_item_index(inv, id);
    if (idx == -1) return false;
    inv->items[idx].is_favorite = inv->items[idx].is_favorite ? 0 : 1;
    rebuild_inventory_indices(inv);
    access_item_in_cache(inv, id, NULL);
    log_activity(inv, "Toggled favorite for %s: now %s", inv->items[idx].name, inv->items[idx].is_favorite ? "FAVORITE" : "NORMAL");
    return true;
}

void sort_inventory(Inventory *inv, const char *by_field, bool ascending) {
    if (!inv || inv->count <= 1) return;
    Date today = get_current_date();
    /* Unit V: O(N log N) Heap Sort */
    heap_sort_items(inv->items, inv->count, by_field, ascending, today);
    rebuild_inventory_indices(inv);
}

void sort_inventory_mergesort(Inventory *inv, const char *by_field, bool ascending) {
    if (!inv || !inv->dll || inv->count <= 1) return;
    Date today = get_current_date();
    /* Unit I: O(N log N) Doubly Linked List Merge Sort */
    dll_merge_sort(inv->dll, by_field, ascending, today);
    DLLNode *cur = inv->dll->head;
    int i = 0;
    while (cur && i < inv->count) {
        inv->items[i++] = cur->data;
        cur = cur->next;
    }
    rebuild_inventory_indices(inv);
}

void set_category_budget(Inventory *inv, const char *category, double limit) {
    int idx = find_budget_index(inv, category);
    if (idx != -1) {
        inv->budgets[idx].budget_limit = limit;
        log_activity(inv, "Updated budget limit for category '%s' to Rs.%.2f", category, limit);
    } else if (inv->budget_count < MAX_BUDGETS) {
        int new_idx = inv->budget_count++;
        strncpy(inv->budgets[new_idx].category, category, MAX_CATEGORY_LEN - 1);
        inv->budgets[new_idx].category[MAX_CATEGORY_LEN - 1] = '\0';
        inv->budgets[new_idx].budget_limit = limit;
        inv->budgets[new_idx].spent_amount = 0;
        log_activity(inv, "Set budget limit for category '%s' to Rs.%.2f", category, limit);
    }
    update_category_spending(inv);
}

int find_budget_index(const Inventory *inv, const char *category) {
    for (int i = 0; i < inv->budget_count; i++) {
        if (case_insensitive_compare(inv->budgets[i].category, category) == 0) return i;
    }
    return -1;
}

void update_category_spending(Inventory *inv) {
    for (int i = 0; i < inv->budget_count; i++) {
        inv->budgets[i].spent_amount = 0;
    }
    for (int i = 0; i < inv->count; i++) {
        int idx = find_budget_index(inv, inv->items[i].category);
        if (idx != -1) {
            inv->budgets[idx].spent_amount += inv->items[i].total_cost;
        } else if (inv->budget_count < MAX_BUDGETS) {
            int new_idx = inv->budget_count++;
            snprintf(inv->budgets[new_idx].category, MAX_CATEGORY_LEN, "%s", inv->items[i].category);
            inv->budgets[new_idx].budget_limit = 0;
            inv->budgets[new_idx].spent_amount = inv->items[i].total_cost;
        }
    }
}

void log_activity(Inventory *inv, const char *fmt, ...) {
    ActivityLog new_log;
    time_t t = time(NULL);
    struct tm *tm_info = localtime(&t);
    strftime(new_log.timestamp, sizeof(new_log.timestamp), "%Y-%m-%d %H:%M:%S", tm_info);

    va_list args;
    va_start(args, fmt);
    vsnprintf(new_log.description, sizeof(new_log.description), fmt, args);
    va_end(args);

    /* Sanitize commas to preserve CSV log formatting */
    for (size_t i = 0; new_log.description[i]; i++) {
        if (new_log.description[i] == ',') new_log.description[i] = ' ';
    }

    if (inv->log_queue) {
        /* True O(1) Array Circular Queue enqueue */
        clog_enqueue(inv->log_queue, new_log);
        inv->log_count = clog_get_chronological(inv->log_queue, inv->logs, MAX_LOGS);
    } else {
        if (inv->log_count < MAX_LOGS) {
            inv->logs[inv->log_count++] = new_log;
        } else {
            for (int i = 0; i < MAX_LOGS - 1; i++) inv->logs[i] = inv->logs[i + 1];
            inv->logs[MAX_LOGS - 1] = new_log;
        }
    }
}

bool undo_last_operation(Inventory *inv) {
    UndoFrame f;
    if (!inv || !undo_stack_pop(inv->undo_stack, &f)) {
        return false;
    }

    switch (f.type) {
        case OP_ADD: {
            int pos = find_item_index(inv, f.after_item.id);
            if (pos == -1) return false;
            for (int i = pos; i < inv->count - 1; i++) inv->items[i] = inv->items[i + 1];
            inv->count--;
            f.index = pos;
            break;
        }
        case OP_EDIT:
        case OP_CONSUME:
        case OP_WASTE: {
            int pos = find_item_index(inv, f.before_item.id);
            if (pos == -1) return false;
            inv->items[pos] = f.before_item;
            f.index = pos;
            break;
        }
        case OP_DELETE: {
            if (!ensure_capacity(inv)) return false;
            int pos = (f.index >= 0 && f.index <= inv->count) ? f.index : inv->count;
            for (int i = inv->count; i > pos; i--) inv->items[i] = inv->items[i - 1];
            inv->items[pos] = f.before_item;
            inv->count++;
            f.index = pos;
            break;
        }
        default:
            return false;
    }

    undo_stack_push(inv->redo_stack, f.type, f.before_item, f.after_item, f.index, f.summary);
    const UndoFrame *next_undo = undo_stack_peek(inv->undo_stack);
    inv->undo.type = next_undo ? next_undo->type : OP_NONE;

    rebuild_inventory_indices(inv);
    update_category_spending(inv);
    log_activity(inv, "Undo: %s", f.summary);
    return true;
}

bool redo_last_operation(Inventory *inv) {
    UndoFrame f;
    if (!inv || !undo_stack_pop(inv->redo_stack, &f)) {
        return false;
    }

    switch (f.type) {
        case OP_ADD: {
            if (!ensure_capacity(inv)) return false;
            int pos = (f.index >= 0 && f.index <= inv->count) ? f.index : inv->count;
            for (int i = inv->count; i > pos; i--) inv->items[i] = inv->items[i - 1];
            inv->items[pos] = f.after_item;
            inv->count++;
            f.index = pos;
            break;
        }
        case OP_EDIT:
        case OP_CONSUME:
        case OP_WASTE: {
            int pos = find_item_index(inv, f.after_item.id);
            if (pos == -1) return false;
            inv->items[pos] = f.after_item;
            f.index = pos;
            break;
        }
        case OP_DELETE: {
            int pos = find_item_index(inv, f.before_item.id);
            if (pos == -1) return false;
            for (int i = pos; i < inv->count - 1; i++) inv->items[i] = inv->items[i + 1];
            inv->count--;
            f.index = pos;
            break;
        }
        default:
            return false;
    }

    undo_stack_push(inv->undo_stack, f.type, f.before_item, f.after_item, f.index, f.summary);
    inv->undo.type = f.type;

    rebuild_inventory_indices(inv);
    update_category_spending(inv);
    log_activity(inv, "Redo: %s", f.summary);
    return true;
}
