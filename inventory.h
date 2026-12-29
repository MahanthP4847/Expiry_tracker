#ifndef INVENTORY_H
#define INVENTORY_H

#include "common.h"
#include "ds_linear.h"
#include "ds_trees.h"
#include "ds_graph_hash.h"

void init_inventory(Inventory *inv);
void free_inventory(Inventory *inv);

void rebuild_inventory_indices(Inventory *inv);

bool add_item(Inventory *inv, Item item);
bool edit_item(Inventory *inv, const char *id, Item new_details);
bool delete_item(Inventory *inv, const char *id);
bool record_item_consumption(Inventory *inv, const char *id, double qty);
bool record_item_dispatch(Inventory *inv, const char *id, double qty);
bool record_item_waste(Inventory *inv, const char *id, double qty);
bool record_item_sale(Inventory *inv, const char *id, double qty, double discount);
bool record_item_restock(Inventory *inv, const char *id, double add_qty, double new_cost_price);

int find_item_index(const Inventory *inv, const char *id);

bool access_item_in_cache(Inventory *inv, const char *id, bool *was_hit);

void generate_unique_id(const Inventory *inv, char *dest, size_t size);
int detect_duplicate_item(const Inventory *inv, const char *name);
bool toggle_favorite(Inventory *inv, const char *id);

void sort_inventory(Inventory *inv, const char *by_field, bool ascending);
void sort_inventory_mergesort(Inventory *inv, const char *by_field, bool ascending);

void set_category_budget(Inventory *inv, const char *category, double limit);
int find_budget_index(const Inventory *inv, const char *category);
void update_category_spending(Inventory *inv);

void log_activity(Inventory *inv, const char *fmt, ...);

bool undo_last_operation(Inventory *inv);
bool redo_last_operation(Inventory *inv);

#endif
