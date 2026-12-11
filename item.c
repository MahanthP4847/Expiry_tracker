#include "item.h"
#include "date_utils.h"

void recalculate_item_financials(Item *item) {
    if (item->qty_purchased < 0) item->qty_purchased = 0;
    if (item->qty_consumed < 0) item->qty_consumed = 0;
    if (item->qty_wasted < 0) item->qty_wasted = 0;
    if (item->qty_sold < 0) item->qty_sold = 0;
    if (item->price_per_unit < 0) item->price_per_unit = 0;
    if (item->selling_price <= 0) item->selling_price = item->price_per_unit * 1.20;
    if (item->discount_amount < 0) item->discount_amount = 0;

    if (item->qty_consumed > item->qty_purchased) {
        item->qty_consumed = item->qty_purchased;
    }
    if (item->qty_consumed + item->qty_sold > item->qty_purchased) {
        item->qty_sold = item->qty_purchased - item->qty_consumed;
    }
    if (item->qty_consumed + item->qty_sold + item->qty_wasted > item->qty_purchased) {
        item->qty_wasted = item->qty_purchased - item->qty_consumed - item->qty_sold;
    }
    item->qty_remaining = item->qty_purchased - item->qty_consumed - item->qty_sold - item->qty_wasted;
    if (item->qty_remaining < 1e-9) item->qty_remaining = 0.0;

    item->money_spent = item->qty_purchased * item->price_per_unit;
    item->money_consumed = item->qty_consumed * item->price_per_unit;
    item->money_wasted = item->qty_wasted * item->price_per_unit;
    item->cogs = item->qty_sold * item->price_per_unit;
    double gross_sales = item->qty_sold * item->selling_price;
    item->net_revenue = gross_sales > item->discount_amount ? (gross_sales - item->discount_amount) : 0.0;
    item->total_cost = item->money_spent;
}

long get_days_remaining(const Item *item, Date ref_date) {
    return days_between(ref_date, item->expiry_date);
}

AlertCategory get_alert_category(const Item *item, Date ref_date) {
    long days = get_days_remaining(item, ref_date);
    if (days < 0) {
        return ALERT_EXPIRED;
    } else if (days <= 7) {
        return ALERT_CRITICAL;
    } else if (days <= 30) {
        return ALERT_WARNING;
    } else {
        return ALERT_SAFE;
    }
}

const char* get_item_type_str(ItemType type) {
    switch (type) {
        case TYPE_SOLID:  return "Solid";
        case TYPE_LIQUID: return "Liquid";
        case TYPE_PIECE:  return "Piece";
    }
    return "Unknown";
}

const char* get_unit_type_str(UnitType unit) {
    switch (unit) {
        case UNIT_KG:    return "kg";
        case UNIT_G:     return "g";
        case UNIT_L:     return "L";
        case UNIT_ML:    return "ml";
        case UNIT_PIECE: return "Piece";
    }
    return "Unknown";
}

const char* get_alert_str(AlertCategory category) {
    switch (category) {
        case ALERT_SAFE:     return "Safe";
        case ALERT_WARNING:  return "Warning";
        case ALERT_CRITICAL: return "Critical";
        case ALERT_EXPIRED:  return "Expired";
    }
    return "Unknown";
}

bool parse_item_type(const char *str, ItemType *type) {
    if (strcmp(str, "Solid") == 0 || strcmp(str, "solid") == 0) {
        *type = TYPE_SOLID;
        return true;
    } else if (strcmp(str, "Liquid") == 0 || strcmp(str, "liquid") == 0) {
        *type = TYPE_LIQUID;
        return true;
    } else if (strcmp(str, "Piece") == 0 || strcmp(str, "piece") == 0) {
        *type = TYPE_PIECE;
        return true;
    }
    return false;
}

bool parse_unit_type(const char *str, UnitType *unit) {
    if (strcmp(str, "kg") == 0) {
        *unit = UNIT_KG;
        return true;
    } else if (strcmp(str, "g") == 0) {
        *unit = UNIT_G;
        return true;
    } else if (strcmp(str, "L") == 0) {
        *unit = UNIT_L;
        return true;
    } else if (strcmp(str, "ml") == 0) {
        *unit = UNIT_ML;
        return true;
    } else if (strcmp(str, "Piece") == 0 || strcmp(str, "piece") == 0) {
        *unit = UNIT_PIECE;
        return true;
    }
    return false;
}
