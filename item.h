#ifndef ITEM_H
#define ITEM_H

#include "common.h"

// Recalculates money spent, wasted, consumed, and remaining quantities
void recalculate_item_financials(Item *item);

// Get days remaining until expiry relative to reference date
long get_days_remaining(const Item *item, Date ref_date);

// Get alert category for an item
AlertCategory get_alert_category(const Item *item, Date ref_date);

// Type/Unit helpers for string representation
const char* get_item_type_str(ItemType type);
const char* get_unit_type_str(UnitType unit);
const char* get_alert_str(AlertCategory category);

// Helper function to map strings back to enum
bool parse_item_type(const char *str, ItemType *type);
bool parse_unit_type(const char *str, UnitType *unit);

#endif // ITEM_H
