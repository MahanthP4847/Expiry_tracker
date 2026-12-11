#include "analytics.h"
#include "date_utils.h"
#include "item.h"

DashboardStats calculate_dashboard_stats(const Inventory *inv, Date ref_date) {
    DashboardStats stats;
    memset(&stats, 0, sizeof(DashboardStats));

    for (int i = 0; i < inv->count; i++) {
        const Item *item = &inv->items[i];

        stats.total_spent += item->money_spent;
        stats.net_revenue += item->net_revenue;
        stats.cogs += item->cogs;
        stats.total_consumed += item->money_consumed;
        stats.total_wasted += item->money_wasted;

        double current_val = item->qty_remaining * item->price_per_unit;
        double current_retail = item->qty_remaining * item->selling_price;
        AlertCategory cat = get_alert_category(item, ref_date);

        if (cat == ALERT_EXPIRED) {
            stats.expired_count++;
            stats.total_wasted += current_val;
        } else {
            stats.total_value += current_val;
            stats.net_stock_value_retail += current_retail;
            if (cat == ALERT_CRITICAL) {
                stats.critical_count++;
                stats.near_expiry_count++;
                stats.at_risk_value += current_val;
            } else if (cat == ALERT_WARNING) {
                stats.warning_count++;
                stats.near_expiry_count++;
                stats.at_risk_value += current_val;
            } else {
                stats.safe_count++;
            }
        }

        if (item->qty_purchased > 0 && item->qty_remaining <= item->qty_purchased * 0.15 && item->qty_remaining > 0) {
            stats.low_stock_count++;
        }

        /* Dead/slow-moving stock: >14 days since purchase with 0 consumed/sold and still has remaining stock */
        long days_held = days_between(item->purchase_date, ref_date);
        if (days_held > 14 && (item->qty_consumed + item->qty_sold) <= 0.0001 && item->qty_remaining > 0 && cat != ALERT_EXPIRED) {
            stats.dead_stock_count++;
        }
    }

    stats.total_amount_used = stats.cogs + stats.total_consumed;
    stats.wastage_pct = stats.total_spent > 0.0 ? (stats.total_wasted / stats.total_spent) * 100.0 : 0.0;
    stats.gross_profit = stats.net_revenue - stats.cogs;
    stats.net_operating_profit = stats.gross_profit - stats.total_wasted;
    stats.gross_margin_pct = stats.net_revenue > 0.0 ? (stats.gross_profit / stats.net_revenue) * 100.0 : 0.0;
    stats.net_margin_pct = stats.net_revenue > 0.0 ? (stats.net_operating_profit / stats.net_revenue) * 100.0 : 0.0;

    return stats;
}

void analyze_categories(const Inventory *inv, double *cat_spending, double *cat_wastage, char categories[][MAX_CATEGORY_LEN], int *num_categories) {
    *num_categories = 0;
    Date today = get_current_date();

    for (int i = 0; i < inv->count; i++) {
        const Item *item = &inv->items[i];
        int cat_idx = -1;
        for (int j = 0; j < *num_categories; j++) {
            if (strcmp(categories[j], item->category) == 0) {
                cat_idx = j;
                break;
            }
        }
        if (cat_idx == -1) {
            if (*num_categories < 50) {
                cat_idx = *num_categories;
                strcpy(categories[cat_idx], item->category);
                cat_spending[cat_idx] = 0.0;
                cat_wastage[cat_idx] = 0.0;
                (*num_categories)++;
            } else {
                continue;
            }
        }
        cat_spending[cat_idx] += item->money_spent;
        cat_wastage[cat_idx] += item->money_wasted;
        if (get_alert_category(item, today) == ALERT_EXPIRED) {
            cat_wastage[cat_idx] += (item->qty_remaining * item->price_per_unit);
        }
    }
}

void analyze_monthly_spending(const Inventory *inv, int target_year, double monthly_totals[12]) {
    for (int i = 0; i < 12; i++) monthly_totals[i] = 0.0;
    for (int i = 0; i < inv->count; i++) {
        const Item *item = &inv->items[i];
        if (item->purchase_date.year == target_year) {
            int m = item->purchase_date.month - 1;
            if (m >= 0 && m < 12) monthly_totals[m] += item->money_spent;
        }
    }
}

int get_top_k_fefo(const Inventory *inv, int k, Date ref_date, HeapEntry *out_entries) {
    if (!inv || inv->count == 0 || k <= 0 || !out_entries) return 0;
    BinaryHeap *min_h = heap_create(inv->count, true);
    if (!min_h) return 0;

    for (int i = 0; i < inv->count; i++) {
        long days = get_days_remaining(&inv->items[i], ref_date);
        HeapEntry e;
        e.item_idx = i;
        strncpy(e.id, inv->items[i].id, ID_LEN - 1); e.id[ID_LEN - 1] = '\0';
        strncpy(e.name, inv->items[i].name, MAX_NAME_LEN - 1); e.name[MAX_NAME_LEN - 1] = '\0';
        e.days_left = days;
        e.key = (double)days;
        heap_push(min_h, e);
    }

    int count = 0;
    while (count < k && heap_pop(min_h, &out_entries[count])) {
        count++;
    }
    heap_free(min_h);
    return count;
}

int get_top_k_wasted(const Inventory *inv, int k, Date ref_date, HeapEntry *out_entries) {
    if (!inv || inv->count == 0 || k <= 0 || !out_entries) return 0;
    BinaryHeap *max_h = heap_create(inv->count, false);
    if (!max_h) return 0;

    for (int i = 0; i < inv->count; i++) {
        const Item *item = &inv->items[i];
        double exp_val = (get_alert_category(item, ref_date) == ALERT_EXPIRED)
                             ? (item->qty_remaining * item->price_per_unit)
                             : 0.0;
        double waste_val = item->money_wasted + exp_val;
        HeapEntry e;
        e.item_idx = i;
        strncpy(e.id, item->id, ID_LEN - 1); e.id[ID_LEN - 1] = '\0';
        strncpy(e.name, item->name, MAX_NAME_LEN - 1); e.name[MAX_NAME_LEN - 1] = '\0';
        e.days_left = get_days_remaining(item, ref_date);
        e.key = waste_val;
        heap_push(max_h, e);
    }

    int count = 0;
    while (count < k && heap_pop(max_h, &out_entries[count])) {
        count++;
    }
    heap_free(max_h);
    return count;
}

int get_top_k_expensive(const Inventory *inv, int k, HeapEntry *out_entries) {
    if (!inv || inv->count == 0 || k <= 0 || !out_entries) return 0;
    BinaryHeap *max_h = heap_create(inv->count, false);
    if (!max_h) return 0;

    Date today = get_current_date();
    for (int i = 0; i < inv->count; i++) {
        const Item *item = &inv->items[i];
        HeapEntry e;
        e.item_idx = i;
        strncpy(e.id, item->id, ID_LEN - 1); e.id[ID_LEN - 1] = '\0';
        strncpy(e.name, item->name, MAX_NAME_LEN - 1); e.name[MAX_NAME_LEN - 1] = '\0';
        e.days_left = get_days_remaining(item, today);
        e.key = item->total_cost;
        heap_push(max_h, e);
    }

    int count = 0;
    while (count < k && heap_pop(max_h, &out_entries[count])) {
        count++;
    }
    heap_free(max_h);
    return count;
}

int get_top_k_profitable(const Inventory *inv, int k, Date ref_date, HeapEntry *out_entries) {
    if (!inv || inv->count == 0 || k <= 0 || !out_entries) return 0;
    BinaryHeap *max_h = heap_create(inv->count, false);
    if (!max_h) return 0;

    for (int i = 0; i < inv->count; i++) {
        const Item *item = &inv->items[i];
        double exp_val = (get_alert_category(item, ref_date) == ALERT_EXPIRED)
                             ? (item->qty_remaining * item->price_per_unit)
                             : 0.0;
        double net_profit = (item->net_revenue - item->cogs) - (item->money_wasted + exp_val);
        HeapEntry e;
        e.item_idx = i;
        strncpy(e.id, item->id, ID_LEN - 1); e.id[ID_LEN - 1] = '\0';
        strncpy(e.name, item->name, MAX_NAME_LEN - 1); e.name[MAX_NAME_LEN - 1] = '\0';
        e.days_left = get_days_remaining(item, ref_date);
        e.key = net_profit;
        heap_push(max_h, e);
    }

    int count = 0;
    while (count < k && heap_pop(max_h, &out_entries[count])) {
        count++;
    }
    heap_free(max_h);
    return count;
}

SparseMatrix *build_waste_sparse_matrix(const Inventory *inv, Date ref_date, char categories[][MAX_CATEGORY_LEN], int *num_categories) {
    *num_categories = 0;
    if (!inv) return sparse_create(0, 12);

    for (int i = 0; i < inv->count; i++) {
        int found = -1;
        for (int j = 0; j < *num_categories; j++) {
            if (strcmp(categories[j], inv->items[i].category) == 0) {
                found = j;
                break;
            }
        }
        if (found == -1 && *num_categories < MAX_BUDGETS) {
            snprintf(categories[*num_categories], MAX_CATEGORY_LEN, "%s", inv->items[i].category);
            (*num_categories)++;
        }
    }

    SparseMatrix *sm = sparse_create(*num_categories, 12);
    if (!sm) return NULL;

    for (int i = 0; i < inv->count; i++) {
        const Item *item = &inv->items[i];
        double exp_val = (get_alert_category(item, ref_date) == ALERT_EXPIRED)
                             ? (item->qty_remaining * item->price_per_unit)
                             : 0.0;
        double waste_val = item->money_wasted + exp_val;
        if (waste_val <= 0.0) continue;

        int row = -1;
        for (int j = 0; j < *num_categories; j++) {
            if (strcmp(categories[j], item->category) == 0) { row = j; break; }
        }
        int col = item->expiry_date.month - 1;
        if (row >= 0 && col >= 0 && col < 12) {
            sparse_add_value(sm, row, col, categories[row], waste_val);
        }
    }
    return sm;
}

void print_most_wasted_items(const Inventory *inv, int limit) {
    if (inv->count == 0) {
        printf("No items in inventory.\n");
        return;
    }
    Date today = get_current_date();
    int k = inv->count < limit ? inv->count : limit;
    HeapEntry *top = (HeapEntry *)malloc((size_t)k * sizeof(HeapEntry));
    if (!top) return;

    int extracted = get_top_k_wasted(inv, k, today, top);

    printf("\n%2s | %-10s | %-20s | %-12s | %-12s\n", "No", "Item ID", "Item Name", "Wasted Qty", "Money Lost");
    printf("------------------------------------------------------------------------\n");
    for (int i = 0; i < extracted; i++) {
        if (top[i].key <= 0.0) continue;
        const Item *item = &inv->items[top[i].item_idx];
        double total_waste_qty = item->qty_wasted;
        if (get_alert_category(item, today) == ALERT_EXPIRED) {
            total_waste_qty += item->qty_remaining;
        }
        printf("%2d | %-10s | %-20.20s | %8.2f %-3s | Rs.%.2f\n",
               i + 1, item->id, item->name, total_waste_qty, get_unit_type_str(item->unit), top[i].key);
    }
    free(top);
}

void print_most_expensive_items(const Inventory *inv, int limit) {
    if (inv->count == 0) {
        printf("No items in inventory.\n");
        return;
    }
    int k = inv->count < limit ? inv->count : limit;
    HeapEntry *top = (HeapEntry *)malloc((size_t)k * sizeof(HeapEntry));
    if (!top) return;

    int extracted = get_top_k_expensive(inv, k, top);

    printf("\n%2s | %-10s | %-20s | %-12s | %-12s | %-12s\n", "No", "Item ID", "Item Name", "Purchased Qty", "Unit Price", "Total Cost");
    printf("------------------------------------------------------------------------------------\n");
    for (int i = 0; i < extracted; i++) {
        const Item *item = &inv->items[top[i].item_idx];
        printf("%2d | %-10s | %-20.20s | %8.2f %-3s | Rs.%8.2f | Rs.%8.2f\n",
               i + 1, item->id, item->name, item->qty_purchased, get_unit_type_str(item->unit), item->price_per_unit, item->total_cost);
    }
    free(top);
}

void print_soonest_expiring_items(const Inventory *inv, int limit, Date ref_date) {
    if (inv->count == 0) {
        printf("No items in inventory.\n");
        return;
    }
    int k = inv->count < limit ? inv->count : limit;
    HeapEntry *top = (HeapEntry *)malloc((size_t)k * sizeof(HeapEntry));
    if (!top) return;

    int extracted = get_top_k_fefo(inv, k, ref_date, top);

    printf("\n%2s | %-10s | %-20s | %-12s | %-12s | %-10s\n", "No", "Item ID", "Item Name", "Remaining Qty", "Expiry Date", "Days Left");
    printf("-----------------------------------------------------------------------------------------\n");
    for (int i = 0; i < extracted; i++) {
        const Item *item = &inv->items[top[i].item_idx];
        long days = top[i].days_left;
        char exp_str[16];
        format_date(item->expiry_date, exp_str, sizeof(exp_str));
        printf("%2d | %-10s | %-20.20s | %8.2f %-3s | %-12s | ",
               i + 1, item->id, item->name, item->qty_remaining, get_unit_type_str(item->unit), exp_str);
        if (days < 0) printf("%-10s (EXPIRED)\n", "Expired");
        else printf("%-10ld\n", days);
    }
    free(top);
}

void print_low_stock_alerts(const Inventory *inv) {
    bool found = false;
    for (int i = 0; i < inv->count; i++) {
        const Item *item = &inv->items[i];
        if (item->qty_remaining <= item->qty_purchased * 0.15 && item->qty_remaining > 0) {
            if (!found) {
                printf("\n--- LOW STOCK ALERTS ---\n");
                printf("%-10s | %-20s | %-12s | %-12s\n", "Item ID", "Item Name", "Remaining", "Purchased");
                printf("-----------------------------------------------------------------\n");
                found = true;
            }
            printf("%-10s | %-20.20s | %6.2f %-3s | %6.2f %-3s\n",
                   item->id, item->name, item->qty_remaining, get_unit_type_str(item->unit),
                   item->qty_purchased, get_unit_type_str(item->unit));
        }
    }
    if (!found) {
        printf("\nNo low stock alerts. All items are sufficiently stocked.\n");
    }
}

bool calculate_depletion_date(const Item *item, Date ref_date, Date *depletion_date, long *days_left) {
    long days_since_purchase = days_between(item->purchase_date, ref_date);
    if (days_since_purchase <= 0) days_since_purchase = 1;
    if (item->qty_consumed <= 0.0) return false;
    double daily_consumption = item->qty_consumed / (double)days_since_purchase;
    if (daily_consumption <= 0.0001) return false;
    double days = item->qty_remaining / daily_consumption;
    *days_left = (long)days;
    *depletion_date = add_shelf_life(ref_date, (int)*days_left, "Days");
    return true;
}
