#ifndef STORAGE_H
#define STORAGE_H

#include "common.h"

bool load_all(Inventory *inv);
bool save_all(const Inventory *inv);

bool load_inventory(Inventory *inv, const char *filename);
bool save_inventory(const Inventory *inv, const char *filename);

bool load_budgets(Inventory *inv, const char *filename);
bool save_budgets(const Inventory *inv, const char *filename);

bool load_logs(Inventory *inv, const char *filename);
bool save_logs(const Inventory *inv, const char *filename);

bool load_graph_edges(Inventory *inv, const char *filename);
bool save_graph_edges(const Inventory *inv, const char *filename);

bool create_backup(const Inventory *inv);
bool restore_from_backup(Inventory *inv);

bool export_inventory_report(const Inventory *inv, const char *filepath, Date ref_date);
bool export_inventory_bill_md(const Inventory *inv, const char *filepath, const char *status_filter, Date ref_date);

#endif
