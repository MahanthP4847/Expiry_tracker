#include "ui.h"
#include "date_utils.h"
#include "item.h"
#include "analytics.h"
#include "ds_linear.h"
#include "ds_graph_hash.h"

void set_color(int color) {
#ifdef _WIN32
    HANDLE hConsole = GetStdHandle(STD_OUTPUT_HANDLE);
    SetConsoleTextAttribute(hConsole, (WORD)color);
#else
    switch (color) {
        case COLOR_SAFE:     printf("\033[1;32m"); break;
        case COLOR_WARNING:  printf("\033[1;33m"); break;
        case COLOR_CRITICAL: printf("\033[1;91m"); break;
        case COLOR_EXPIRED:  printf("\033[1;31m"); break;
        case COLOR_HEADER:   printf("\033[1;37m"); break;
        case COLOR_INFO:     printf("\033[1;36m"); break;
        case COLOR_FAVORITE: printf("\033[1;35m"); break;
        default:             printf("\033[0m");    break;
    }
#endif
}

void clear_screen(void) {
#ifdef _WIN32
    system("cls");
#else
    system("clear");
#endif
}

void print_banner(const char *title) {
    set_color(COLOR_HEADER);
    printf("\n================================================================================\n");
    printf("     %s\n", title);
    printf("================================================================================\n");
    set_color(COLOR_DEFAULT);
}

void press_any_key(void) {
    printf("\nPress [Enter] to continue...");
    int c;
    while ((c = getchar()) != '\n' && c != EOF);
}

void get_string_input(const char *prompt, char *dest, size_t max_len) {
    printf("%s", prompt);
    char buf[1024];
    if (fgets(buf, sizeof(buf), stdin)) {
        size_t len = strlen(buf);
        if (len > 0 && buf[len - 1] == '\n') buf[len - 1] = '\0';
        for (size_t i = 0; buf[i]; i++) {
            if (buf[i] == ',') buf[i] = ' ';
        }
        strncpy(dest, buf, max_len - 1);
        dest[max_len - 1] = '\0';
    } else {
        dest[0] = '\0';
    }
}

int get_int_input(const char *prompt, int min_val, int max_val) {
    int val;
    char buf[128];
    while (true) {
        printf("%s", prompt);
        if (fgets(buf, sizeof(buf), stdin)) {
            if (sscanf(buf, "%d", &val) == 1 && val >= min_val && val <= max_val) {
                return val;
            }
        }
        set_color(COLOR_CRITICAL);
        printf("Invalid input! Please enter an integer between %d and %d.\n", min_val, max_val);
        set_color(COLOR_DEFAULT);
    }
}

double get_double_input(const char *prompt, double min_val, double max_val) {
    double val;
    char buf[128];
    while (true) {
        printf("%s", prompt);
        if (fgets(buf, sizeof(buf), stdin)) {
            if (sscanf(buf, "%lf", &val) == 1 && val >= min_val && val <= max_val) {
                return val;
            }
        }
        set_color(COLOR_CRITICAL);
        printf("Invalid input! Please enter a number between %.2f and %.2f.\n", min_val, max_val);
        set_color(COLOR_DEFAULT);
    }
}

Date get_date_input(const char *prompt) {
    char buf[128];
    Date d;
    while (true) {
        printf("%s", prompt);
        if (fgets(buf, sizeof(buf), stdin)) {
            size_t len = strlen(buf);
            if (len > 0 && buf[len - 1] == '\n') buf[len - 1] = '\0';
            if (parse_date(buf, &d)) return d;
        }
        set_color(COLOR_CRITICAL);
        printf("Invalid Date Format! Use YYYY-MM-DD (e.g., 2026-12-06).\n");
        set_color(COLOR_DEFAULT);
    }
}

Date get_date_input_or_default(const char *prompt, Date default_val) {
    char buf[128];
    Date d;
    while (true) {
        printf("%s", prompt);
        if (fgets(buf, sizeof(buf), stdin)) {
            size_t len = strlen(buf);
            if (len > 0 && buf[len - 1] == '\n') buf[len - 1] = '\0';
            if (strlen(buf) == 0) return default_val;
            if (parse_date(buf, &d)) return d;
        }
        set_color(COLOR_CRITICAL);
        printf("Invalid Date Format! Press [Enter] for default or enter YYYY-MM-DD.\n");
        set_color(COLOR_DEFAULT);
    }
}

void print_item_row(const Item *item, int index, Date ref_date) {
    AlertCategory alert = get_alert_category(item, ref_date);
    long days = get_days_remaining(item, ref_date);

    int text_color = COLOR_DEFAULT;
    if (alert == ALERT_EXPIRED) text_color = COLOR_EXPIRED;
    else if (alert == ALERT_CRITICAL) text_color = COLOR_CRITICAL;
    else if (alert == ALERT_WARNING) text_color = COLOR_WARNING;
    else if (alert == ALERT_SAFE) text_color = COLOR_SAFE;

    set_color(text_color);

    char exp_str[12];
    format_date(item->expiry_date, exp_str, sizeof(exp_str));

    char days_str[16];
    if (days < 0) strcpy(days_str, "EXPIRED");
    else snprintf(days_str, sizeof(days_str), "%ld d", days);

    char name_fav[MAX_NAME_LEN + 6];
    if (item->is_favorite) snprintf(name_fav, sizeof(name_fav), "[F] %s", item->name);
    else snprintf(name_fav, sizeof(name_fav), "%s", item->name);

    printf("%3d | %-10s | %-22.22s | %-12.12s | %6.2f %-3s | %-12s | %-10s | Rs.%7.2f\n",
           index, item->id, name_fav, item->category, item->qty_remaining,
           get_unit_type_str(item->unit), exp_str, days_str, item->total_cost);

    set_color(COLOR_DEFAULT);
}

void display_inventory(const Inventory *inv, Date ref_date) {
    print_banner("INVENTORY DATABASE (Doubly Linked List + Hash Indexed)");
    if (inv->count == 0) {
        printf("   No items found in the inventory database.\n");
        return;
    }

    printf("%3s | %-10s | %-22s | %-12s | %10s | %-12s | %-10s | %10s\n",
           "No", "Item ID", "Item Name", "Category", "Quantity", "Expiry Date", "Days Left", "Total Cost");
    printf("--------------------------------------------------------------------------------------------------------\n");

    for (int i = 0; i < inv->count; i++) {
        print_item_row(&inv->items[i], i + 1, ref_date);
    }
    printf("--------------------------------------------------------------------------------------------------------\n");
    printf("   Total Items: %d | Hash Collisions: %d | Undo Stack: %d | Redo Stack: %d\n",
           inv->count,
           inv->id_hash ? inv->id_hash->collision_count : 0,
           inv->undo_stack ? inv->undo_stack->size : 0,
           inv->redo_stack ? inv->redo_stack->size : 0);
}

void display_dashboard(const Inventory *inv, Date ref_date) {
    DashboardStats stats = calculate_dashboard_stats(inv, ref_date);

    print_banner("DASHBOARD OVERVIEW");
    printf("   [Financial Valuation]\n");
    printf("   * Current Stock Value       : Rs.%.2f\n", stats.total_value);
    printf("   * Total Money Spent (All)   : Rs.%.2f\n", stats.total_spent);
    printf("   * Total Consumption Value   : Rs.%.2f\n", stats.total_consumed);
    printf("   * Total Wasted Value (Lost) : Rs.%.2f\n", stats.total_wasted);

    printf("\n   [Expiry Alert Stats]\n");
    printf("   * "); set_color(COLOR_SAFE);     printf("SAFE Items (>30 days)       : %d\n", stats.safe_count); set_color(COLOR_DEFAULT);
    printf("   * "); set_color(COLOR_WARNING);  printf("WARNING Items (8-30 days)   : %d\n", stats.warning_count); set_color(COLOR_DEFAULT);
    printf("   * "); set_color(COLOR_CRITICAL); printf("CRITICAL Items (0-7 days)   : %d\n", stats.critical_count); set_color(COLOR_DEFAULT);
    printf("   * "); set_color(COLOR_EXPIRED);  printf("EXPIRED Items (<0 days)     : %d\n", stats.expired_count); set_color(COLOR_DEFAULT);

    if (stats.low_stock_count > 0) {
        printf("\n   * ");
        set_color(COLOR_WARNING);
        printf("LOW STOCK ALERT             : %d items are below 15%% threshold!\n", stats.low_stock_count);
        set_color(COLOR_DEFAULT);
    }
}

void display_expiry_cost_analysis(const Inventory *inv, Date ref_date) {
    print_banner("EXPIRY COST ANALYSIS & FINANCIAL IMPACT");

    double total_spent = 0.0, money_saved = 0.0, logged_waste = 0.0, expired_waste = 0.0;
    for (int i = 0; i < inv->count; i++) {
        const Item *item = &inv->items[i];
        total_spent += item->money_spent;
        money_saved += item->money_consumed;
        logged_waste += item->money_wasted;
        if (get_alert_category(item, ref_date) == ALERT_EXPIRED) {
            expired_waste += item->qty_remaining * item->price_per_unit;
        }
    }

    double total_lost = logged_waste + expired_waste;
    double current_stock_value = total_spent - money_saved - total_lost;
    if (current_stock_value < 0) current_stock_value = 0.0;

    double saved_pct = total_spent > 0 ? (money_saved / total_spent) * 100 : 0;
    double lost_pct = total_spent > 0 ? (total_lost / total_spent) * 100 : 0;
    double stock_pct = total_spent > 0 ? (current_stock_value / total_spent) * 100 : 0;

    printf("   1. Total Investment   : Rs.%.2f\n", total_spent);
    printf("   2. Money Saved        : Rs.%.2f (%.1f%%)\n", money_saved, saved_pct);
    printf("   3. Money Lost (Wasted): Rs.%.2f (%.1f%%)\n", total_lost, lost_pct);
    printf("      - User-Logged Waste  : Rs.%.2f\n", logged_waste);
    printf("      - Expired Stock Loss : Rs.%.2f\n", expired_waste);
    printf("   4. Active Asset Value : Rs.%.2f (%.1f%%)\n\n", current_stock_value, stock_pct);

    printf("   [SAVED vs ACTIVE vs LOST BAR]\n   ");
    int saved_chars = total_spent > 0 ? (int)((money_saved / total_spent) * 30) : 0;
    int lost_chars = total_spent > 0 ? (int)((total_lost / total_spent) * 30) : 0;
    int stock_chars = 30 - saved_chars - lost_chars;
    if (stock_chars < 0) stock_chars = 0;

    set_color(COLOR_SAFE);    for (int i = 0; i < saved_chars; i++) printf("=");
    set_color(COLOR_WARNING); for (int i = 0; i < stock_chars; i++) printf("-");
    set_color(COLOR_EXPIRED); for (int i = 0; i < lost_chars; i++)  printf("*");
    set_color(COLOR_DEFAULT);

    printf("\n   ");
    set_color(COLOR_SAFE);    printf("= Saved (%.0f%%)  ", saved_pct);
    set_color(COLOR_WARNING); printf("- Active (%.0f%%)  ", stock_pct);
    set_color(COLOR_EXPIRED); printf("* Lost (%.0f%%)\n", lost_pct);
    set_color(COLOR_DEFAULT);
}

void display_category_spending(const Inventory *inv) {
    print_banner("CATEGORY BUDGET TRACKER");
    if (inv->budget_count == 0) {
        printf("   No budget categories registered.\n");
        return;
    }

    printf("   %-20s | %-12s | %-12s | %-12s | %s\n",
           "Category", "Spent Amount", "Budget Limit", "Remaining", "Status");
    printf("   ------------------------------------------------------------------------------\n");

    for (int i = 0; i < inv->budget_count; i++) {
        const CategoryBudget *b = &inv->budgets[i];
        double diff = b->budget_limit - b->spent_amount;
        printf("   %-20s | Rs.%9.2f | ", b->category, b->spent_amount);
        if (b->budget_limit <= 0) {
            printf("%-12s | %-12s | UNLIMIT\n", "N/A", "N/A");
        } else {
            printf("Rs.%9.2f | ", b->budget_limit);
            if (diff >= 0) {
                printf("Rs.%9.2f | ", diff);
                set_color(COLOR_SAFE); printf("OK\n");
            } else {
                printf("-Rs.%8.2f | ", -diff);
                set_color(COLOR_CRITICAL); printf("OVER BUDGET!\n");
            }
        }
        set_color(COLOR_DEFAULT);
    }
}

void display_activity_logs(const Inventory *inv) {
    print_banner("AUDIT TRAIL / ACTIVITY LOG (Circular Array Queue)");
    if (inv->log_queue) {
        printf("   Circular Queue State -> front: %d | rear: %d | count: %d/%d | total enqueued: %ld\n\n",
               inv->log_queue->front, inv->log_queue->rear, inv->log_queue->count,
               inv->log_queue->capacity, inv->log_queue->total_enqueued);
    }

    ActivityLog ordered[MAX_LOGS];
    int n = inv->log_queue ? clog_get_chronological(inv->log_queue, ordered, MAX_LOGS) : inv->log_count;
    if (n == 0) {
        printf("   No actions recorded yet.\n");
        return;
    }

    printf("   %-20s | %s\n", "Timestamp", "Activity Description");
    printf("   -----------------------------------------------------------------------------\n");
    for (int i = n - 1; i >= 0; i--) {
        printf("   %-20s | %s\n", ordered[i].timestamp, ordered[i].description);
    }
}
