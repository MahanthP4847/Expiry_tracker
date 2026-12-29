#ifndef ITEM_H
#define ITEM_H

#include "common.h"

void recalculate_item_financials(Item *item);

long get_days_remaining(const Item *item, Date ref_date);

AlertCategory get_alert_category(const Item *item, Date ref_date);

const char* get_item_type_str(ItemType type);
const char* get_unit_type_str(UnitType unit);
const char* get_alert_str(AlertCategory category);

bool parse_item_type(const char *str, ItemType *type);
bool parse_unit_type(const char *str, UnitType *unit);

#endif
