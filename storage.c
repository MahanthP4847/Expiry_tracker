#include "storage.h"
#include "date_utils.h"
#include "item.h"
#include "inventory.h"
#include "ds_linear.h"
#include "ds_graph_hash.h"

static void copy_tok(char *dst, size_t sz, const char *src) {
    if (!dst || sz == 0) return;
    size_t i = 0;
    if (src) {
        while (src[i] && i + 1 < sz) {
            dst[i] = src[i];
            i++;
        }
    }
    dst[i] = '\0';
}

static char* next_token(char **str) {
    if (*str == NULL || **str == '\0') return NULL;
    char *start = *str;
    char *comma = strchr(start, ',');
    if (comma) {
        *comma = '\0';
        *str = comma + 1;
    } else {
        *str = strchr(start, '\0');
    }
    return start;
}

static void strip_newline(char *s) {
    size_t len = strlen(s);
    while (len > 0 && (s[len - 1] == '\n' || s[len - 1] == '\r')) {
        s[len - 1] = '\0';
        len--;
    }
}

static bool xor_file_stream(FILE *in, FILE *out) {
    int ch;
    while ((ch = fgetc(in)) != EOF) {
        if (fputc(ch ^ XOR_KEY, out) == EOF) return false;
    }
    return true;
}

bool load_inventory(Inventory *inv, const char *filename) {
    FILE *f = fopen(filename, "rb");
    if (!f) {
        rebuild_inventory_indices(inv);
        return true;
    }

    char header[5] = {0};
    size_t bytes_read = fread(header, 1, 4, f);
    FILE *parse_file = NULL;
    bool is_encrypted = false;

    if (bytes_read == 4 && strcmp(header, "ENC:") == 0) {
        is_encrypted = true;
        inv->encryption_enabled = true;
        FILE *temp_f = tmpfile();
        if (!temp_f) { fclose(f); return false; }
        if (!xor_file_stream(f, temp_f)) { fclose(f); fclose(temp_f); return false; }
        rewind(temp_f);
        parse_file = temp_f;
    } else {
        inv->encryption_enabled = false;
        rewind(f);
        parse_file = f;
    }

    char line[1024];
    inv->count = 0;

    if (fgets(line, sizeof(line), parse_file)) {
        if (strncmp(line, "ID,Name", 7) != 0) {
            rewind(parse_file);
        }
    }

    while (fgets(line, sizeof(line), parse_file)) {
        strip_newline(line);
        if (strlen(line) == 0) continue;

        char *line_ptr = line;
        Item item;
        memset(&item, 0, sizeof(Item));
        char *token;

        token = next_token(&line_ptr); if (!token) continue; copy_tok(item.id, ID_LEN, token);
        token = next_token(&line_ptr); if (!token) continue; copy_tok(item.name, MAX_NAME_LEN, token);
        token = next_token(&line_ptr); if (!token) continue; copy_tok(item.category, MAX_CATEGORY_LEN, token);
        token = next_token(&line_ptr); if (!token) continue; item.type = (ItemType)atoi(token);
        token = next_token(&line_ptr); if (!token) continue; item.unit = (UnitType)atoi(token);
        token = next_token(&line_ptr); if (!token) continue; parse_date(token, &item.purchase_date);
        token = next_token(&line_ptr); if (!token) continue; parse_date(token, &item.mfg_date);
        token = next_token(&line_ptr); if (!token) continue; parse_date(token, &item.expiry_date);
        token = next_token(&line_ptr); if (!token) continue; item.shelf_life_val = atoi(token);
        token = next_token(&line_ptr); if (!token) continue; copy_tok(item.shelf_life_unit, sizeof(item.shelf_life_unit), token);
        token = next_token(&line_ptr); if (!token) continue; item.qty_purchased = atof(token);
        token = next_token(&line_ptr); if (!token) continue; item.qty_remaining = atof(token);
        token = next_token(&line_ptr); if (!token) continue; item.price_per_unit = atof(token);
        token = next_token(&line_ptr); if (!token) continue; item.qty_consumed = atof(token);
        token = next_token(&line_ptr); if (!token) continue; item.qty_wasted = atof(token);
        token = next_token(&line_ptr); if (!token) continue; item.is_favorite = atoi(token);
        token = next_token(&line_ptr);
        copy_tok(item.notes, MAX_NOTES_LEN, token ? token : "");

        recalculate_item_financials(&item);

        if (inv->count >= inv->capacity) {
            int new_cap = inv->capacity > 0 ? inv->capacity * 2 : 16;
            Item *temp = (Item *)realloc(inv->items, (size_t)new_cap * sizeof(Item));
            if (!temp) {
                fclose(f);
                if (is_encrypted) fclose(parse_file);
                return false;
            }
            inv->items = temp;
            inv->capacity = new_cap;
        }
        inv->items[inv->count++] = item;
    }

    fclose(f);
    if (is_encrypted) fclose(parse_file);

    rebuild_inventory_indices(inv);
    update_category_spending(inv);
    return true;
}

bool save_inventory(const Inventory *inv, const char *filename) {
    FILE *out_f = NULL;
    FILE *temp_f = NULL;

    if (inv->encryption_enabled) {
        temp_f = tmpfile();
        if (!temp_f) return false;
        out_f = temp_f;
    } else {
        out_f = fopen(filename, "wb");
        if (!out_f) return false;
    }

    fprintf(out_f, "ID,Name,Category,Type,Unit,PurchaseDate,MfgDate,ExpiryDate,ShelfLifeVal,ShelfLifeUnit,QtyPurchased,QtyRemaining,PricePerUnit,QtyConsumed,QtyWasted,IsFavorite,Notes\n");

    for (int i = 0; i < inv->count; i++) {
        const Item *item = &inv->items[i];
        char p_date[12], m_date[12], e_date[12];
        format_date(item->purchase_date, p_date, sizeof(p_date));
        format_date(item->mfg_date, m_date, sizeof(m_date));
        format_date(item->expiry_date, e_date, sizeof(e_date));

        fprintf(out_f, "%s,%s,%s,%d,%d,%s,%s,%s,%d,%s,%.4f,%.4f,%.4f,%.4f,%.4f,%d,%s\n",
                item->id, item->name, item->category, (int)item->type, (int)item->unit,
                p_date, m_date, e_date, item->shelf_life_val, item->shelf_life_unit,
                item->qty_purchased, item->qty_remaining, item->price_per_unit,
                item->qty_consumed, item->qty_wasted, item->is_favorite, item->notes);
    }

    if (inv->encryption_enabled) {
        rewind(temp_f);
        FILE *real_f = fopen(filename, "wb");
        if (!real_f) { fclose(temp_f); return false; }
        fwrite("ENC:", 1, 4, real_f);
        if (!xor_file_stream(temp_f, real_f)) {
            fclose(temp_f);
            fclose(real_f);
            return false;
        }
        fclose(temp_f);
        fclose(real_f);
    } else {
        fclose(out_f);
    }
    return true;
}

bool load_budgets(Inventory *inv, const char *filename) {
    FILE *f = fopen(filename, "r");
    if (!f) return true;

    char line[256];
    inv->budget_count = 0;

    while (fgets(line, sizeof(line), f) && inv->budget_count < MAX_BUDGETS) {
        strip_newline(line);
        char *line_ptr = line;
        char *cat = next_token(&line_ptr); if (!cat) continue;
        char *limit_str = next_token(&line_ptr); if (!limit_str) continue;

        CategoryBudget b;
        snprintf(b.category, MAX_CATEGORY_LEN, "%s", cat);
        b.budget_limit = atof(limit_str);
        b.spent_amount = 0.0;
        inv->budgets[inv->budget_count++] = b;
    }
    fclose(f);
    update_category_spending(inv);
    return true;
}

bool save_budgets(const Inventory *inv, const char *filename) {
    FILE *f = fopen(filename, "w");
    if (!f) return false;
    for (int i = 0; i < inv->budget_count; i++) {
        fprintf(f, "%s,%.2f\n", inv->budgets[i].category, inv->budgets[i].budget_limit);
    }
    fclose(f);
    return true;
}

bool load_logs(Inventory *inv, const char *filename) {
    FILE *f = fopen(filename, "r");
    if (!f) return true;

    char line[256];
    inv->log_count = 0;
    if (inv->log_queue) clog_clear(inv->log_queue);

    while (fgets(line, sizeof(line), f)) {
        strip_newline(line);
        char *line_ptr = line;
        char *timestamp = next_token(&line_ptr); if (!timestamp) continue;
        char *desc = line_ptr; if (!desc || !*desc) continue;

        ActivityLog log;
        snprintf(log.timestamp, sizeof(log.timestamp), "%s", timestamp);
        snprintf(log.description, sizeof(log.description), "%s", desc);

        if (inv->log_queue) {
            clog_enqueue(inv->log_queue, log);
        } else if (inv->log_count < MAX_LOGS) {
            inv->logs[inv->log_count++] = log;
        }
    }
    if (inv->log_queue) {
        inv->log_count = clog_get_chronological(inv->log_queue, inv->logs, MAX_LOGS);
    }
    fclose(f);
    return true;
}

bool save_logs(const Inventory *inv, const char *filename) {
    FILE *f = fopen(filename, "w");
    if (!f) return false;
    ActivityLog ordered[MAX_LOGS];
    int n = 0;
    if (inv->log_queue) {
        n = clog_get_chronological(inv->log_queue, ordered, MAX_LOGS);
    } else {
        n = inv->log_count < MAX_LOGS ? inv->log_count : MAX_LOGS;
        for (int i = 0; i < n; i++) ordered[i] = inv->logs[i];
    }
    for (int i = 0; i < n; i++) {
        fprintf(f, "%s,%s\n", ordered[i].timestamp, ordered[i].description);
    }
    fclose(f);
    return true;
}

bool load_graph_edges(Inventory *inv, const char *filename) {
    if (!inv || !inv->pairing_graph) return false;
    graph_clear(inv->pairing_graph);
    for (int i = 0; i < inv->count; i++) {
        graph_add_vertex(inv->pairing_graph, inv->items[i].id, inv->items[i].name, inv->items[i].category);
    }

    FILE *f = fopen(filename, "r");
    if (!f) {
        /* Auto-seed sensible pairing edges between items in same category or first items */
        for (int i = 0; i < inv->count; i++) {
            for (int j = i + 1; j < inv->count; j++) {
                if (strcmp(inv->items[i].category, inv->items[j].category) == 0) {
                    graph_add_edge(inv->pairing_graph, inv->items[i].id, inv->items[j].id, "Same Category");
                    break;
                }
            }
        }
        if (inv->count >= 3) {
            graph_add_edge(inv->pairing_graph, inv->items[0].id, inv->items[1].id, "Meal Pairing");
            graph_add_edge(inv->pairing_graph, inv->items[1].id, inv->items[2].id, "Meal Pairing");
        }
        return true;
    }

    char line[256];
    while (fgets(line, sizeof(line), f)) {
        strip_newline(line);
        if (!*line) continue;
        char *ptr = line;
        char *u = next_token(&ptr);
        char *v = next_token(&ptr);
        char *rel = next_token(&ptr);
        if (u && v) {
            graph_add_edge(inv->pairing_graph, u, v, rel ? rel : "Paired");
        }
    }
    fclose(f);
    return true;
}

bool save_graph_edges(const Inventory *inv, const char *filename) {
    if (!inv || !inv->pairing_graph) return false;
    FILE *f = fopen(filename, "w");
    if (!f) return false;
    const InventoryGraph *g = inv->pairing_graph;
    for (int u = 0; u < g->num_vertices; u++) {
        GraphAdjNode *cur = g->adj_list[u];
        while (cur) {
            if (u < cur->dest) {
                fprintf(f, "%s,%s,%s\n", g->vertices[u].id, g->vertices[cur->dest].id, cur->relation);
            }
            cur = cur->next;
        }
    }
    fclose(f);
    return true;
}

bool create_backup(const Inventory *inv) {
    bool ok1 = save_inventory(inv, "inventory.bak");
    bool ok2 = save_budgets(inv, "budgets.bak");
    bool ok3 = save_logs(inv, "audit.bak");
    bool ok4 = save_graph_edges(inv, "graph_edges.bak");
    return ok1 && ok2 && ok3 && ok4;
}

bool restore_from_backup(Inventory *inv) {
    bool ok1 = load_inventory(inv, "inventory.bak");
    bool ok2 = load_budgets(inv, "budgets.bak");
    bool ok3 = load_logs(inv, "audit.bak");
    load_graph_edges(inv, "graph_edges.bak");

    if (ok1 && ok2 && ok3) {
        save_inventory(inv, "inventory.csv");
        save_budgets(inv, "budgets.csv");
        save_logs(inv, "audit.log");
        save_graph_edges(inv, "graph_edges.csv");
        return true;
    }
    return false;
}

bool export_inventory_report(const Inventory *inv, const char *filepath, Date ref_date) {
    FILE *f = fopen(filepath, "w");
    if (!f) return false;

    fprintf(f, "Ultimate Expiry Tracker and Inventory Report\n");
    char d_str[12];
    format_date(ref_date, d_str, sizeof(d_str));
    fprintf(f, "Reference Date: %s\n\n", d_str);
    fprintf(f, "ID,Name,Category,Type,Remaining Qty,Unit,Days Left,Status,Money Spent,Money Wasted,Money Consumed,Notes\n");

    double total_value = 0.0, total_spent = 0.0, total_wasted = 0.0, total_consumed = 0.0;
    int expired_count = 0;

    for (int i = 0; i < inv->count; i++) {
        const Item *item = &inv->items[i];
        long days = get_days_remaining(item, ref_date);
        AlertCategory alert = get_alert_category(item, ref_date);

        char days_str[32];
        if (days < 0) strcpy(days_str, "EXPIRED");
        else snprintf(days_str, sizeof(days_str), "%ld", days);

        fprintf(f, "%s,%s,%s,%s,%.2f,%s,%s,%s,%.2f,%.2f,%.2f,%s\n",
                item->id, item->name, item->category, get_item_type_str(item->type),
                item->qty_remaining, get_unit_type_str(item->unit), days_str,
                get_alert_str(alert), item->money_spent, item->money_wasted,
                item->money_consumed, item->notes);

        total_spent += item->money_spent;
        total_consumed += item->money_consumed;
        total_wasted += item->money_wasted;
        if (alert == ALERT_EXPIRED) {
            expired_count++;
            total_wasted += (item->qty_remaining * item->price_per_unit);
        } else {
            total_value += (item->qty_remaining * item->price_per_unit);
        }
    }

    fprintf(f, "\nSummary Statistics\n");
    fprintf(f, "Total Spent,Rs.%.2f\n", total_spent);
    fprintf(f, "Total Consumed Value,Rs.%.2f\n", total_consumed);
    fprintf(f, "Total Wasted Value,Rs.%.2f\n", total_wasted);
    fprintf(f, "Current Stock Value,Rs.%.2f\n", total_value);
    fprintf(f, "Expired Items Count,%d\n", expired_count);
    fclose(f);
    return true;
}

bool export_inventory_bill_md(const Inventory *inv, const char *filepath, const char *status_filter, Date ref_date) {
    FILE *f = fopen(filepath, "w");
    if (!f) return false;

    char d_str[12];
    format_date(ref_date, d_str, sizeof(d_str));
    fprintf(f, "# Expiry Tracker & Inventory Management System\n");
    fprintf(f, "## INVENTORY ACCOUNTING & VALUATION BILL\n");
    fprintf(f, "**Date Generated:** %s\n", d_str);
    fprintf(f, "**Filter:** %s\n\n", status_filter && *status_filter ? status_filter : "All");
    fprintf(f, "| Item ID | Item Name | Category | Status | Purchased | Remaining | Price/Unit | Total Invested | Consumed | Wasted/Expired | Active Value |\n");
    fprintf(f, "|---|---|---|---|---|---|---|---|---|---|---|\n");

    int billed = 0;
    double sum_invested = 0.0, sum_consumed = 0.0, sum_wasted = 0.0, sum_active = 0.0;

    for (int i = 0; i < inv->count; i++) {
        const Item *it = &inv->items[i];
        AlertCategory alert = get_alert_category(it, ref_date);
        const char *st = get_alert_str(alert);
        bool include = (!status_filter || strcmp(status_filter, "All") == 0) ||
                       (strcmp(status_filter, "Favorites") == 0 && it->is_favorite) ||
                       (strcmp(status_filter, st) == 0);
        if (!include) continue;

        double rem_val = it->qty_remaining * it->price_per_unit;
        double active_val = (alert == ALERT_EXPIRED) ? 0.0 : rem_val;
        double wasted_val = it->money_wasted + ((alert == ALERT_EXPIRED) ? rem_val : 0.0);

        sum_invested += it->money_spent;
        sum_consumed += it->money_consumed;
        sum_wasted += wasted_val;
        sum_active += active_val;
        billed++;

        fprintf(f, "| %s | %s | %s | %s | %.2f %s | %.2f %s | Rs.%.2f | Rs.%.2f | Rs.%.2f | Rs.%.2f | Rs.%.2f |\n",
                it->id, it->name, it->category, st,
                it->qty_purchased, get_unit_type_str(it->unit),
                it->qty_remaining, get_unit_type_str(it->unit),
                it->price_per_unit, it->money_spent, it->money_consumed, wasted_val, active_val);
    }

    fprintf(f, "\n---\n");
    fprintf(f, "### Accounting Summary\n");
    fprintf(f, "- **Distinct Items Billed:** %d\n", billed);
    fprintf(f, "- **Total Invested (Purchased):** Rs.%.2f\n", sum_invested);
    fprintf(f, "- **Total Consumed (Saved):** Rs.%.2f\n", sum_consumed);
    fprintf(f, "- **Total Wasted / Expired Loss:** Rs.%.2f\n", sum_wasted);
    fprintf(f, "- **Active Unexpired Stock Value:** **Rs.%.2f**\n", sum_active);
    fprintf(f, "- **Accounting Balance Check:** Rs.%.2f (Consumed + Wasted + Active) == Rs.%.2f (Invested)\n",
            sum_consumed + sum_wasted + sum_active, sum_invested);
    fclose(f);
    return true;
}
